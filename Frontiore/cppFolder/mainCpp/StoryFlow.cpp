#include "glaze/glaze.hpp"                               //章の JSON を読む（★一番先に読む★：後に Windows.h の min/max マクロが入ると glaze が壊れるため）
#include "../../headerFolder/mainHeader/StoryFlow.h"
#include "../../headerFolder/System/ConsoleLogger.h"     //ログはコンソールへ
#include "../../headerFolder/System/ToastNotification.h" //【St6】セーブした・できなかった知らせ
#include "../../headerFolder/mainHeader/StoryParty.h"     //【キャラ選択】選べる子
#include <fstream>
#include <sstream>
#include <map>        //【St6】セーブのフラグ（名前の順に並べる）
#include <filesystem> //【St6】別の名前で書いてから置き換える

//--------------------------------------------------------------------------------------
// 章の JSON の形（読み込み専用。ゲーム側の Step に直してから使う）
//--------------------------------------------------------------------------------------
namespace {
	//1つの段（"type" は "talk" か "stage"）
	struct StoryStepJson
	{
		std::string type;
		std::string name;
		std::string path;
		std::string comment; //メモ（読むだけで使わない。無いと glaze が「知らないキー」で止まる）
		std::vector<std::string> charas; //【キャラ選択】ステージで選べる子（無ければ空＝絞らない）
	};

	//章全体
	struct StoryChapterJson
	{
		std::string chapter;
		std::vector<StoryStepJson> steps;
	};
}

//glaze に「JSON のキー名 ↔ メンバ」の対応を教える
template <>
struct glz::meta<StoryStepJson>
{
	using T = StoryStepJson;
	static constexpr auto value = object("type", &T::type, "name", &T::name, "path", &T::path, "comment", &T::comment, "charas", &T::charas);
};

template <>
struct glz::meta<StoryChapterJson>
{
	using T = StoryChapterJson;
	static constexpr auto value = object("chapter", &T::chapter, "steps", &T::steps);
};

//--------------------------------------------------------------------------------------
// static メンバの実体
//--------------------------------------------------------------------------------------
std::vector<StoryFlow::Step> StoryFlow::s_steps;
std::size_t StoryFlow::s_index = 0;
bool StoryFlow::s_active = false;
std::string StoryFlow::s_chapterName;
int StoryFlow::s_chosenChara = -1; //【キャラ選択】
std::set<int> StoryFlow::s_clearedMapNodes;
int StoryFlow::s_mapNodeId = -1;
bool StoryFlow::s_returnToMap = false;
int StoryFlow::s_lastClearedMapNode = -1;
NovelFlagSystem StoryFlow::s_flags;                                  //【St6】
std::unordered_map<std::string, bool> StoryFlow::s_flagsAtChapterStart; //【St6】
std::map<std::string, std::set<int>> StoryFlow::s_readNodes;              //【既読】

//--------------------------------------------------------------------------------------
//【St6】セーブの形（JSON）
//  例：{ "version": 1, "clearedNodes": [1, 2], "lastCleared": 2, "flags": { "met_argento": true } }
//--------------------------------------------------------------------------------------
namespace {
	constexpr const char* kStorySavePath = "asset/bin/data/SaveDataFolder/StorySave.json";
	constexpr int kStorySaveVersion = 1;

	struct StorySaveJson
	{
		int version = kStorySaveVersion;
		std::vector<int> clearedNodes;     //クリアしたノードID
		int lastCleared = -1;              //最後にクリアしたノード
		std::map<std::string, bool> flags; //ストーリーのフラグ（std::map＝名前の順に並ぶので、ファイルの差分が読みやすい）
		std::map<std::string, std::vector<int>> read; //【既読】シナリオ名 → 読んだノードID（無いセーブは空のまま読める）
	};
}
template <>
struct glz::meta<StorySaveJson>
{
	using T = StorySaveJson;
	static constexpr auto value = object("version", &T::version, "clearedNodes", &T::clearedNodes, "lastCleared", &T::lastCleared, "flags", &T::flags, "read", &T::read);
};

//--------------------------------------------------------------------------------------
// 章を読み込んで始める
//--------------------------------------------------------------------------------------
bool StoryFlow::Start(const std::string& chapterName, int mapNodeId)
{
	//前のストーリーが残っていれば捨てる
	Abort();

	//ファイルを丸ごと読む
	const std::string path = "asset/bin/scenario/story/" + chapterName + ".json";
	std::ifstream file(path);
	if (!file) {
		ConsoleLogger::LogF("[Story] chapter file not found: {}", path);
		return false;
	}
	std::stringstream ss;
	ss << file.rdbuf();
	const std::string json = ss.str();

	//JSON を読む（壊れていたらログを出して始めない）
	StoryChapterJson chapter{};
	if (const auto err = glz::read_json(chapter, json)) {
		ConsoleLogger::LogF("[Story] chapter json error: {}\n{}", path, glz::format_error(err, json));
		return false;
	}

	//ゲーム側の段に直しながら確かめる
	std::vector<Step> steps;
	for (std::size_t i = 0; i < chapter.steps.size(); ++i) {
		const StoryStepJson& src = chapter.steps[i];
		Step step{};
		if (src.type == "talk") {
			//会話：シナリオ名が要る
			if (src.name.empty()) {
				ConsoleLogger::LogF("[Story] step {}: talk needs \"name\"", i);
				return false;
			}
			step.type = StepType::Talk;
			step.name = src.name;
		}
		else if (src.type == "stage") {
			//ステージ：ファイルが要る
			if (src.path.empty()) {
				ConsoleLogger::LogF("[Story] step {}: stage needs \"path\"", i);
				return false;
			}
			//ステージが2つ続くと、同じシーン（MAIN_GAME）のまま入り直す手段が無いので、間に会話を挟む決まり
			if (!steps.empty() && steps.back().type == StepType::Stage) {
				ConsoleLogger::LogF("[Story] step {}: two stages in a row. put a talk between them", i);
				return false;
			}
			step.type = StepType::Stage;
			step.stagePath = src.path;
			step.charas = src.charas; //【キャラ選択】このステージで選べる子
		}
		else {
			//知らない種類
			ConsoleLogger::LogF("[Story] step {}: unknown type \"{}\"", i, src.type);
			return false;
		}
		steps.push_back(step);
	}

	//段が1つも無ければ始めない
	if (steps.empty()) {
		ConsoleLogger::LogF("[Story] chapter has no steps: {}", path);
		return false;
	}

	//始める
	s_steps = std::move(steps);
	s_index = 0;
	s_active = true;
	s_chapterName = chapterName;
	s_mapNodeId = mapNodeId; //【St3】どのノードから始めたか（-1＝マップ外）
	s_flagsAtChapterStart = s_flags.GetAll(); //【St6】途中でやめたら、ここへ戻す
	ConsoleLogger::LogF("[Story] start: {} ({} steps)", s_chapterName, s_steps.size());
	LogCurrentStep();
	return true;
}

//--------------------------------------------------------------------------------------
// 次の段へ
//--------------------------------------------------------------------------------------
void StoryFlow::Advance()
{
	//ストーリー中でなければ何もしない
	if (!s_active) return;

	//次へ。最後の段の次は、章の終わり（行き先は GetSceneToGo() が TITLE、マップから来ていれば STORY_MAP を返す）
	++s_index;
	if (s_index >= s_steps.size()) {
		ConsoleLogger::LogF("[Story] chapter end: {}", s_chapterName);

		//【St3】マップから始めた章なら、そのノードをクリア済みにして、マップへ戻る
		//【St6】最後まで終えたので、この章で立てたフラグは残す（Abort() ではなく ResetChapter()＝フラグを戻さない）
		const int clearedNode = s_mapNodeId;
		ResetChapter();
		if (clearedNode >= 0) {
			s_clearedMapNodes.insert(clearedNode);
			s_lastClearedMapNode = clearedNode;
			s_returnToMap = true;
			ConsoleLogger::LogF("[Story] map node cleared: {}", clearedNode);
		}

		//【St6】章を終えたら自動で書く（マップ外から始めた章でも、立てたフラグは残す）
		SaveProgress();
		return;
	}
	LogCurrentStep();
}

//--------------------------------------------------------------------------------------
// やめる
//--------------------------------------------------------------------------------------
void StoryFlow::Abort()
{
	//【St6】章の途中でやめた：この章で立てたフラグを、章の始めに戻す（セーブに半端な章を残さない）
	if (s_active) {
		s_flags.SetAll(s_flagsAtChapterStart);
		ConsoleLogger::LogF("[Story] chapter aborted: {} (flags restored)", s_chapterName);
	}
	ResetChapter();
}

//--------------------------------------------------------------------------------------
//【St6】章の段の並び・今の段を片付ける（フラグは触らない）
//--------------------------------------------------------------------------------------
void StoryFlow::ResetChapter()
{
	s_steps.clear();
	s_index = 0;
	s_active = false;
	s_chapterName.clear();
	s_mapNodeId = -1;
	s_returnToMap = false; //【St3】マップへ戻る印も下ろす（マップに入った時・タイトルに戻った時に呼ばれる）
	s_chosenChara = -1;    //【キャラ選択】選んだ子も忘れる（次の章は選び直す）
}

//--------------------------------------------------------------------------------------
// 今の段
//--------------------------------------------------------------------------------------
const StoryFlow::Step* StoryFlow::GetCurrentStep()
{
	if (!s_active || s_index >= s_steps.size()) return nullptr;
	return &s_steps[s_index];
}

//--------------------------------------------------------------------------------------
// 今の段の行き先のシーン
//--------------------------------------------------------------------------------------
SceneID StoryFlow::GetSceneToGo()
{
	const Step* step = GetCurrentStep();

	//ストーリー外（終わった・始まっていない）はタイトルへ。【St3】マップから始めた章を終えた直後はマップへ
	if (step == nullptr) return s_returnToMap ? STORY_MAP : TITLE;

	//※会話から会話へ続く時は、シーンが同じ（ITEM_TALK）なので切り替えは起きない。sceneItemTalk が自分で次の会話を始める
	if (step->type == StepType::Talk) return ITEM_TALK;

	//【キャラ選択】ステージ：選べる子が2人以上なら選ぶ画面へ。1人ならその子に決めて、そのままステージへ
	//（0人＝合流もステージの指定も合わない時は、ログを出して今の子のまま始める＝止まらない）
	const std::vector<int> choices = StoryParty::GetChoices(step->charas);
	if (choices.size() >= 2) return CHARA_SELECT;
	if (choices.size() == 1) {
		s_chosenChara = choices.front();
	}
	else {
		ConsoleLogger::Log("[Story] 選べる子がいません（マップの合流とステージの選べる子を確かめてください）。今の子で始めます");
	}
	return MAIN_GAME;
}

//--------------------------------------------------------------------------------------
// 今の段をログに出す
//--------------------------------------------------------------------------------------
void StoryFlow::LogCurrentStep()
{
	const Step* step = GetCurrentStep();
	if (step == nullptr) return;
	if (step->type == StepType::Talk) {
		ConsoleLogger::LogF("[Story] step {}: talk {}", s_index, step->name);
	}
	else {
		ConsoleLogger::LogF("[Story] step {}: stage {}", s_index, step->stagePath);
	}
}

//--------------------------------------------------------------------------------------
//【St6】セーブを読む（起動時に1回）
//--------------------------------------------------------------------------------------
void StoryFlow::LoadProgress()
{
	s_clearedMapNodes.clear();
	s_lastClearedMapNode = -1;
	s_flags.Clear();
	s_readNodes.clear();

	//無いのは正常（まだ遊んでいない）
	std::ifstream file(kStorySavePath);
	if (!file) {
		ConsoleLogger::LogF("[Story] no save yet ({}). start from the beginning", kStorySavePath);
		return;
	}
	std::stringstream ss;
	ss << file.rdbuf();
	const std::string json = ss.str();

	//壊れていたら、最初からとして続ける（ファイルは消さない＝直せば戻る。次に章を終えた時に上書きされる）
	StorySaveJson save{};
	if (const auto err = glz::read_json(save, json)) {
		ConsoleLogger::LogF("[Story] broken save: {}\n{}\n(start from the beginning)", kStorySavePath, glz::format_error(err, json));
		ToastNotification::ShowFailure("ストーリーのセーブが読めませんでした（最初からになります）");
		return;
	}
	if (save.version != kStorySaveVersion) {
		ConsoleLogger::LogF("[Story] save version {} (expected {}). read as is", save.version, kStorySaveVersion);
	}

	for (int id : save.clearedNodes) s_clearedMapNodes.insert(id);
	s_lastClearedMapNode = save.lastCleared;
	for (const auto& [name, value] : save.flags) s_flags.SetFlag(name, value);
	for (const auto& [scenario, ids] : save.read) s_readNodes[scenario].insert(ids.begin(), ids.end()); //【既読】
	ConsoleLogger::LogF("[Story] save loaded: {} cleared nodes, {} flags", s_clearedMapNodes.size(), save.flags.size());
}

//--------------------------------------------------------------------------------------
//【St6】セーブに書く
//--------------------------------------------------------------------------------------
bool StoryFlow::SaveProgress()
{
	StorySaveJson save{};
	save.clearedNodes.assign(s_clearedMapNodes.begin(), s_clearedMapNodes.end());
	save.lastCleared = s_lastClearedMapNode;
	for (const auto& [name, value] : s_flags.GetAll()) save.flags[name] = value;
	for (const auto& [scenario, ids] : s_readNodes) save.read[scenario].assign(ids.begin(), ids.end()); //【既読】

	std::string json;
	if (const auto err = glz::write<glz::opts{ .prettify = true }>(save, json)) {
		ConsoleLogger::LogF("[Story] save failed (write json)");
		ToastNotification::ShowFailure("ストーリーのセーブを書けませんでした");
		return false;
	}

	//いったん別の名前で書いてから置き換える（書いている途中で落ちても、前のセーブが壊れないように）
	const std::filesystem::path path(kStorySavePath);
	const std::filesystem::path temp = path.string() + ".tmp";
	std::error_code ec;
	std::filesystem::create_directories(path.parent_path(), ec);
	{
		std::ofstream out(temp, std::ios::binary | std::ios::trunc);
		if (!out) {
			ConsoleLogger::LogF("[Story] save failed (open {})", temp.string());
			ToastNotification::ShowFailure("ストーリーのセーブを書けませんでした");
			return false;
		}
		out << json;
	}
	std::filesystem::rename(temp, path, ec);
	if (ec) {
		ConsoleLogger::LogF("[Story] save failed (rename): {}", ec.message());
		ToastNotification::ShowFailure("ストーリーのセーブを書けませんでした");
		return false;
	}
	ConsoleLogger::LogF("[Story] saved: {} cleared nodes, {} flags -> {}", save.clearedNodes.size(), save.flags.size(), kStorySavePath);
	ToastNotification::ShowSuccess("ストーリーの進みをセーブしました");
	return true;
}

//--------------------------------------------------------------------------------------
//【St6】最初からにする
//--------------------------------------------------------------------------------------
void StoryFlow::ResetProgress()
{
	ResetChapter();
	s_clearedMapNodes.clear();
	s_lastClearedMapNode = -1;
	s_flags.Clear();
	s_flagsAtChapterStart.clear();
	s_readNodes.clear(); //【既読】
	SaveProgress();
	ConsoleLogger::LogF("[Story] progress reset");
}
