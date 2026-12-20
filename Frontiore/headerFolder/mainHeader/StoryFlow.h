#pragma once
#include <string>
#include <vector>
#include <cstddef>
#include <set>     //【St3】クリア済みのノードID
#include "RootGameData.h" //SceneID（行き先のシーン）
#include <unordered_map>  //【St6】章の始めのフラグ
#include <map>            //【既読】シナリオ名 → 読んだノード
#include "../textUtility/Scenario/NovelFlagSystem.h" //【St6】ストーリーのフラグ

//【St2】ストーリーの流れ（会話 → ステージ → 会話 …）を管理する
//章の並びは asset/bin/scenario/story/<章の名前>.json に書く（コードを触らずに会話・ステージを足せる）
//  例：{ "chapter": "Chapter1", "steps": [ { "type": "talk", "name": "Ch1_01" }, { "type": "stage", "path": "asset/bin/data/SaveDataFolder/xxx.bin" } ] }
//StoryFlow は「今の段」と「行き先のシーン」を答えるだけ。シーンの切り替えは各シーンが
//  RootGameData::gloInt_nowSceneID = StoryFlow::GetSceneToGo();
//の形で行う（シーン番号はシーン側の持ち物なので、ここからは触らない）
class StoryFlow
{
public:
	//段の種類
	enum class StepType
	{
		Talk,  //会話（sceneItemTalk で流す）
		Stage, //ステージ（sceneMainGame で遊ぶ）
	};

	//1つの段
	struct Step
	{
		StepType type = StepType::Talk; //種類
		std::string name;               //会話：シナリオ名（asset/bin/scenario/<name>.beve）
		std::string stagePath;          //ステージ：ステージのファイル（.bin）
		std::vector<std::string> charas; //【キャラ選択】ステージ：このステージで選べる子（キャラ名。空＝合流済みの全員＝絞らない）
	};

	//章を読み込んで、最初の段にする。読めなければ false（ストーリーは始まらない）
	//【St3】mapNodeId：ノードマップから始めた時のノードID（-1＝マップ外から）。章を最後まで終えると、そのノードをクリア済みにしてマップへ戻る
	static bool Start(const std::string& chapterName, int mapNodeId = -1);

	//今の段を終えて、次の段へ。最後の段の次は、ストーリーが終わる（IsActive() が false になる）
	static void Advance();

	//ストーリーをやめる（タイトルに戻った時など）
	static void Abort();

	//ストーリーの途中か
	static bool IsActive() { return s_active; }

	//今の段（IsActive() の時だけ意味がある。範囲外なら nullptr）
	static const Step* GetCurrentStep();

	//今の段の行き先のシーン（会話 → ITEM_TALK、ステージ → MAIN_GAME、ストーリー外 → TITLE。マップから始めた章を終えた直後は STORY_MAP）
	//【キャラ選択】ステージの段は、選べる子が2人以上なら CHARA_SELECT。1人なら、その子を選んだことにして MAIN_GAME
	static SceneID GetSceneToGo();

	//【キャラ選択】このステージで操作する子（Character::CharactersID の番号。-1＝決めていない＝インゲームの今の子のまま）
	//キャラ選択のシーンが決め、インゲームに入る時に読む。章をやめる・終える時に -1 に戻る
	static void SetChosenChara(int charaIndex) { s_chosenChara = charaIndex; }
	static int GetChosenChara() { return s_chosenChara; }

	//【St3】ノードマップのノードをクリア済みか（【St6】セーブに残る）
	static bool IsMapNodeCleared(int mapNodeId) { return s_clearedMapNodes.contains(mapNodeId); }

	//【St3】最後にクリアしたノード（マップに戻った時、カーソルをそこに置くため。-1＝まだ無い）
	static int GetLastClearedMapNode() { return s_lastClearedMapNode; }

	//----- 【St6】セーブ（ストーリーの進み：クリアしたノード・ストーリーのフラグ） -----
	//置き場所：asset/bin/data/SaveDataFolder/StorySave.json（人が読める JSON。消せば最初から）
	//★章を最後まで終えた時に自動で書く★（章の途中でやめた時は、その章で立てたフラグを章の始めに戻す＝セーブに半端な章が残らない）

	//ストーリーのフラグ（会話の SetFlag・条件が使う。会話のシーンが TalkController に渡す）
	static NovelFlagSystem& GetFlags() { return s_flags; }

	//【既読】読んだ台詞（シナリオ名 → ノードID）。会話のスキップ（Ctrl）が「読んだ所だけ飛ばす」のに使う。セーブに残る
	static std::map<std::string, std::set<int>>& GetReadNodes() { return s_readNodes; }

	//セーブを読む（起動時に1回。無ければ最初から＝正常）
	static void LoadProgress();

	//セーブに書く（書けなければ false。ログとトーストを出す）
	static bool SaveProgress();

	//進みを全部消して最初からにする（セーブも書き直す）
	static void ResetProgress();

private:
	//【St6】ストーリーのフラグと、今の章を始めた時のフラグ（章を途中でやめたら、これに戻す）
	static NovelFlagSystem s_flags;
	static std::unordered_map<std::string, bool> s_flagsAtChapterStart;

	//【既読】読んだ台詞（章を途中でやめても戻さない＝読んだことは本当なので）
	static std::map<std::string, std::set<int>> s_readNodes;

	//【St6】章の段の並び・今の段だけを片付ける（フラグは触らない。章を終えた時と、やめた時の共通部分）
	static void ResetChapter();

private:
	//【St3】クリア済みのノードID
	static std::set<int> s_clearedMapNodes;

	//【St3】今の章を始めたノードID（-1＝マップ外から）
	static int s_mapNodeId;

	//【St3】マップから始めた章を終えたところか（行き先を STORY_MAP にする）
	static bool s_returnToMap;

	//【St3】最後にクリアしたノード
	static int s_lastClearedMapNode;

	//今の段をログに出す
	static void LogCurrentStep();

	//読み込んだ段の並び
	static std::vector<Step> s_steps;

	//今の段の番号
	static std::size_t s_index;

	//ストーリーの途中か
	static bool s_active;

	//今の章の名前（ログ用）
	static std::string s_chapterName;

	//【キャラ選択】このステージで操作する子（-1＝決めていない）
	static int s_chosenChara;
};
