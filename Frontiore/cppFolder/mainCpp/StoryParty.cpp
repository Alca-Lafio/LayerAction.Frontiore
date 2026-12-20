#include "glaze/glaze.hpp" //マップの JSON を読む（★一番先に読む★：後に Windows.h の min/max マクロが入ると glaze が壊れるため）
#include "../../headerFolder/mainHeader/StoryParty.h"
#include "../../headerFolder/mainHeader/StoryFlow.h"               //クリア済みのノード
#include "../../headerFolder/mainHeader/Character.h"               //Character::RandomCharaID（キャラの数）
#include "../../headerFolder/mainHeader/TuningParamRegistration.h" //GetCharaKeyName()（キャラ番号 → 名前）
#include "../../headerFolder/System/ConsoleLogger.h"               //ログはコンソールへ
#include <fstream>
#include <sstream>
#include <set>
#include <algorithm>

namespace {
	//マップの JSON のうち、合流に使う所だけ（ほかのキーは読み飛ばす＝ノードの名前・位置などは sceneStoryMap が読む）
	struct PartyNodeJson
	{
		int id = -1;
		std::vector<std::string> joins; //このノードをクリアすると合流する子
	};
	struct PartyMapJson
	{
		std::vector<std::string> startParty; //最初から居る子
		std::vector<PartyNodeJson> nodes;
	};

	constexpr const char* kMapPath = "asset/bin/scenario/story/Map.json";
}

template <>
struct glz::meta<PartyNodeJson>
{
	using T = PartyNodeJson;
	static constexpr auto value = object("id", &T::id, "joins", &T::joins);
};

template <>
struct glz::meta<PartyMapJson>
{
	using T = PartyMapJson;
	static constexpr auto value = object("startParty", &T::startParty, "nodes", &T::nodes);
};

//--------------------------------------------------------------------------------------
// キャラ名 → キャラ番号
//--------------------------------------------------------------------------------------
int StoryParty::FindCharaIndex(const std::string& charaKey) {
	for (int i = 0; i < Character::RandomCharaID; ++i) {
		if (charaKey == GetCharaKeyName(static_cast<Character::CharactersID>(i))) return i;
	}
	return -1;
}

//--------------------------------------------------------------------------------------
// 合流済みの子：最初から居る子 ＋ クリア済みのノードの合流する子
//--------------------------------------------------------------------------------------
std::vector<int> StoryParty::GetUnlocked() {
	//マップを読む（読めなければ CAESIUS だけ＝今まで通り遊べる）
	PartyMapJson map{};
	std::ifstream file(kMapPath);
	if (file) {
		std::stringstream ss;
		ss << file.rdbuf();
		const std::string json = ss.str();
		if (const auto err = glz::read<glz::opts{ .error_on_unknown_keys = false }>(map, json)) {
			ConsoleLogger::LogF("[StoryParty] マップを読めませんでした：\n{}", glz::format_error(err, json));
			map = PartyMapJson{};
		}
	}
	if (map.startParty.empty()) {
		map.startParty.push_back("CAESIUS"); //書いていなければリーダー1人から
	}

	//名前を番号に直して集める（知らない名前はログを出して飛ばす。並びは番号順＝std::set）
	std::set<int> unlocked;
	auto add = [&unlocked](const std::string& key) {
		const int index = FindCharaIndex(key);
		if (index >= 0) unlocked.insert(index);
		else ConsoleLogger::LogF("[StoryParty] 知らないキャラ名です（飛ばします）：{}", key);
	};
	for (const std::string& key : map.startParty) add(key);
	for (const PartyNodeJson& node : map.nodes) {
		if (!StoryFlow::IsMapNodeCleared(node.id)) continue; //クリアしていないノードの合流はまだ
		for (const std::string& key : node.joins) add(key);
	}
	return std::vector<int>(unlocked.begin(), unlocked.end());
}

//--------------------------------------------------------------------------------------
// このステージで選べる子：合流済み ∩ ステージの選べる子（空なら絞らない）
//--------------------------------------------------------------------------------------
std::vector<int> StoryParty::GetChoices(const std::vector<std::string>& stageCharas) {
	std::vector<int> choices = GetUnlocked();
	if (stageCharas.empty()) return choices;

	//ステージの選べる子の番号
	std::set<int> allowed;
	for (const std::string& key : stageCharas) {
		const int index = FindCharaIndex(key);
		if (index >= 0) allowed.insert(index);
		else ConsoleLogger::LogF("[StoryParty] ステージの選べる子に知らないキャラ名があります（飛ばします）：{}", key);
	}

	//合流済みのうち、ステージの選べる子に入っている子だけ残す
	std::erase_if(choices, [&allowed](int index) { return !allowed.contains(index); }); //C++20：erase_if・contains
	return choices;
}
