#pragma once
#include <string>
#include <vector>
#include <map>
#include "../RootGameData.h"
#include "../TalkStageView.h"                          //プレビュー：本物の会話と同じ舞台（背景・立ち絵）
#include <memory>
#include "../StoryMapEditTypes.h"                      //【マップ・章のエディタ】マップと章の形（glaze なし）

//会話の JSON の形（NovelJsonTypes.h）。★ここでは前方宣言だけ★（glaze は Windows.h より先に読む決まりなので、シーンの一覧から読まれるヘッダーには入れない）
struct JsonScenario;
struct JsonNode;
#include "imgui/imgui.h"

//【ストーリーエディタ】会話の JSON（asset/bin/scenario/json/<名前>.json）をゲームの中で組むシーン（開発用）
//・左：ファイル（開く・新規・保存）、台詞の一覧（足す・複製・消す・並べ替え）、選んだ台詞の中身
//・右：プレビュー（本物の TalkStageView と会話の窓で、選んだ台詞の場面を出す。Tab で窓を隠して全面で見る）
//・保存：今と同じ形の JSON を書き、検証して通れば .beve も書き出す（Release でもすぐ使える）
//・テスト再生：選んだ台詞から本物の会話シーンで流し、終わったらここへ戻る（ストーリーのフラグには混ぜない）
//入口：タイトルの F7（Debug）。中身はシーンが持ったままなので、T でタイトルへ出ても、また入れば続きから
class sceneStoryEditor : public RootGameData {

public:
	sceneStoryEditor();           //★cpp で定義★（JSON の型の実体が要るため）
	~sceneStoryEditor() override;
	void Init(void);
	void Update(void);
	void Draw(void);
	void Uninit(void);

	void SceneTrans(void);
	void SceneTrans_After(void) override;

private:
	//----- 【マップ・章のエディタ】（sceneStoryEditor_Map.cpp） -----
	//左の窓の「マップ・章」タブ：マップのノード（名前・説明・位置・解放の条件・章）と、章の中身（会話・ステージの並び）
	//右側：マップの見取り図（ノードと線。ドラッグで動かす・クリックで選ぶ）
	void DrawMapTab();
	void DrawMapNodeDetail(StoryMapNodeEdit& node);
	void DrawChapterEditor(const std::string& chapterName);
	void DrawMapPreview();                        //右側の見取り図（ImGui の下に描く）
	bool LoadMap();
	bool SaveMapAndChapters();                    //マップと、直した章を全部保存する
	StoryChapterEdit* GetChapter(const std::string& name); //章を読む（初めてなら読む。無ければ nullptr）
	void RefreshChapterAndStageFiles();
	void RevalidateMap();                         //マップ・章の問題を集める
	void MarkMapChanged() { m_mapDirty = true; RevalidateMap(); }

	int m_mode = 0;                               //0＝会話・1＝マップ・章（左の窓のタブ）
	StoryMapEdit m_map;
	bool m_mapLoaded = false;
	bool m_mapDirty = false;
	int m_mapSelected = -1;                       //選んでいるマップのノード（番号）
	int m_mapDragging = -1;                       //見取り図でドラッグ中のノード（-1＝無し）
	std::map<std::string, StoryChapterEdit> m_chapters; //読んだ章（名前 → 中身）
	std::vector<std::string> m_chapterFiles;      //章の一覧（story フォルダ・Map.json 以外）
	std::vector<std::string> m_stageFiles;        //ステージの一覧（SaveDataFolder の .bin）
	std::vector<std::string> m_mapErrors;         //マップ・章の検証の結果
	char m_newChapterName[64] = "";

	//----- ファイル -----
	void RefreshFileList();                       //json フォルダのシナリオ名を集め直す
	bool LoadScenario(const std::string& name);   //開く
	bool SaveScenario();                          //保存（JSON → 検証 → 通れば .beve）
	void NewScenario(const std::string& name);    //新規（台詞1つから）
	std::string SerializeScenario() const;        //今の形（1台詞1行・空の項目は書かない）の JSON 文字列

	//----- 画面 -----
	void DrawEditorWindow();                      //左の窓（全部）
	void DrawFilePanel();
	void DrawNodeList();
	void DrawNodeButtons();
	void DrawNodeDetail(JsonNode& node);
	void DrawChoices(JsonNode& node);
	void DrawEvents(JsonNode& node);
	void DrawSide(const char* label, std::vector<std::string>& side);
	bool DrawNodeIdCombo(const char* label, int& id); //行き先のノードを選ぶ（-1＝終わり）
	bool DrawCharaCombo(const char* label, std::string& value, bool allowNone, const char* noneLabel);

	//----- 台詞の操作 -----
	JsonNode* SelectedNode();
	int FindIndex(int id) const;
	int NextFreeId() const;
	void InsertAfterSelected(JsonNode node);      //選んだ台詞の後ろに入れ、流れ（next）もつなぐ
	void DeleteSelected();                        //消し、そこへ向いていた流れを、消した台詞の次へつなぎ直す
	std::string NodeLabel(const JsonNode& node) const; //一覧・行き先の表示（#1 CAESIUS: 本文の頭）

	//----- 元に戻す -----
	void PushUndo();
	void Undo();
	void Redo();

	//----- 変わった時 -----
	void MarkChanged();                           //保存していない印・プレビューと検証のやり直し
	void MarkBodyChanged(const JsonNode& node);   //【本文の入力を軽く】本文だけ変わった時（舞台は作り直さず、窓の文字だけ替える）
	void Revalidate();                            //検証（ゲームと同じ変換・検証の関数）
	void RebuildPreview();                        //プレビュー：最初の台詞から選んだ台詞まで流れをたどって舞台に当てる

	//入力欄（std::string をそのまま書き換える。ImGui の文字の長さに合わせて伸ばす）
	static bool InputString(const char* label, std::string& value, ImGuiInputTextFlags flags = 0);
	static bool InputMultiline(const char* label, std::string& value, const ImVec2& size);

	//その子の会話の動きの名前（_Motion.json の Talk_<名前>）。表情の候補に出す
	const std::vector<std::string>& TalkMotionNames(const std::string& charaKey);

	std::unique_ptr<JsonScenario> m_scenario;     //編集中のシナリオ（JSON の形のまま。実体は cpp で作る）
	std::string m_name;                           //ファイルの名前（拡張子なし。空＝まだ開いていない）
	std::vector<std::string> m_files;             //開けるシナリオ
	std::vector<std::string> m_backgrounds;       //背景の候補（asset/image/background）
	std::vector<std::string> m_bgmFiles;          //【会話の音】BGM の候補（asset/sound/bgm の WAV）
	std::vector<std::string> m_seFiles;           //【会話の音】効果音の候補（asset/sound/se の WAV）
	std::map<std::string, std::vector<std::string>> m_talkMotions; //キャラ名 → 会話の動きの名前
	int m_selected = -1;                          //選んでいる台詞（m_scenario.nodes の番号）
	bool m_dirty = false;                         //保存していない変更があるか
	bool m_previewDirty = true;                   //プレビューを作り直すか
	bool m_hideEditor = false;                    //Tab：窓を隠してプレビューを全面で見る
	std::vector<std::string> m_errors;            //検証の結果
	std::vector<std::vector<JsonNode>> m_undo, m_redo;
	char m_newName[64] = "";                      //新規の名前

	TalkStageView m_stage;                        //プレビューの舞台
	bool m_stageBegun = false;

	static constexpr float kEditorWidthRatio = 0.46f;
	static constexpr std::size_t kMaxUndo = 100;
	static constexpr int kStartNodeId = 1;        //会話は id=1 から始まる決まり（TalkController と同じ）
};
