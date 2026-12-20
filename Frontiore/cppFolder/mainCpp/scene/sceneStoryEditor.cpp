#include "../../../headerFolder/textUtility/Scenario/NovelJsonTypes.h"   //★一番先に読む★（中で glaze を読む。後に Windows.h の min/max マクロが入ると glaze が壊れるため）
#include "../../../headerFolder/mainHeader/scene/sceneStoryEditor.h"
#include "../../../headerFolder/mainHeader/scene/sceneItemTalk.h"           //テスト再生の頼み（RequestTestPlay）
#include "../../../headerFolder/mainHeader/scene/sceneBoneAnim.h"           //【表情の導線】表情の動きを骨アニメで作る（RequestOpenTalk）
#include "../../../headerFolder/mainHeader/TuningParamRegistration.h"       //GetCharaKeyName()（キャラの名前の候補）
#include "../../../headerFolder/mainHeader/BoneMotion.h"                    //会話の動きの名前（表情の候補）
#include "../../../headerFolder/textUtility/Scenario/NovelLoader.h"         //JSON → ゲーム用のノード（ゲームと同じ変換）
#include "../../../headerFolder/textUtility/Scenario/ScenarioValidator.h"   //検証（ゲームと同じ検証）
#include "../../../headerFolder/textUtility/Scenario/ScenarioCompiler.h"    //.beve の書き出し
#include "../../../headerFolder/textUtility/Scenario/NovelTypes.h"
#include "../../../headerFolder/textUtility/UiSystem.h"                     //プレビューの会話の窓
#include "../../../headerFolder/System/ConsoleLogger.h"
#include "../../../headerFolder/System/ToastNotification.h"
#include <nlohmann/json.hpp>  //保存する時の文字のエスケープ（台詞の " や改行を正しく書く）
#include <filesystem>
#include <fstream>
#include <sstream>
#include <algorithm>
#include <set>

namespace {
	constexpr const char* kJsonFolder = "asset/bin/scenario/json/";
	constexpr const char* kBeveFolder = "asset/bin/scenario/";
	constexpr const char* kBackgroundFolder = "asset/image/background/";

	//ノードの種類（Runner が知っている物）。表示名と JSON の名前
	struct TypeChoice { const char* label; const char* name; };
	constexpr TypeChoice kNodeTypes[] = {
		{ "台詞（Dialogue）", "Dialogue" },
		{ "選択肢（Choice）", "Choice" },
		{ "条件（Condition：フラグが立っていれば次へ）", "Condition" },
		{ "移動（Jump：すぐ次へ）", "Jump" },
	};

	//イベントの種類（会話の演出。値の意味は種類ごと）
	struct EventChoice { const char* label; const char* name; const char* hint; };
	constexpr EventChoice kEventTypes[] = {
		{ "暗くする（FadeOut）", "FadeOut", "秒（0 ならすぐ真っ暗）" },
		{ "明るくする（FadeIn）", "FadeIn", "秒" },
		{ "待つ（Wait）", "Wait", "秒" },
		{ "フラグを立てる（SetFlag）", "SetFlag", "フラグの名前" },
		{ "BGM（PlayBgm）", "PlayBgm", "asset/sound/bgm/ のファイル名。\"曲.wav,2\" で2秒かけて入れ替え。- で止める" },
		{ "効果音（PlaySe）", "PlaySe", "asset/sound/se/ のファイル名" },
	};

	//UTF-8 の文字列を、頭から count 文字だけにする（一覧の表示用。文字の途中で切らない）
	std::string HeadChars(const std::string& s, std::size_t count)
	{
		std::size_t i = 0, chars = 0;
		while (i < s.size() && chars < count) {
			const unsigned char c = static_cast<unsigned char>(s[i]);
			const std::size_t len = (c < 0x80) ? 1 : (c < 0xE0) ? 2 : (c < 0xF0) ? 3 : 4;
			i += len;
			++chars;
		}
		std::string out = s.substr(0, (std::min)(i, s.size()));
		if (i < s.size()) out += "…";
		for (char& ch : out) if (ch == '\n') ch = ' ';
		return out;
	}

	//ImGui の入力欄で std::string を伸ばす
	int ResizeCallback(ImGuiInputTextCallbackData* data)
	{
		if (data->EventFlag == ImGuiInputTextFlags_CallbackResize) {
			std::string* str = static_cast<std::string*>(data->UserData);
			str->resize(static_cast<std::size_t>(data->BufTextLen));
			data->Buf = str->data();
		}
		return 0;
	}

	//JSON の文字列として書く（" ・改行・\ をエスケープ。日本語はそのまま）
	std::string Quote(const std::string& s) { return nlohmann::json(s).dump(); }
}

//--------------------------------------------------------------------------------------
// 作る・壊す（JSON の型の実体が要るので cpp で書く）
//--------------------------------------------------------------------------------------
sceneStoryEditor::sceneStoryEditor() : m_scenario(std::make_unique<JsonScenario>()) {}
sceneStoryEditor::~sceneStoryEditor() = default;

void sceneStoryEditor::Init(void) {}

void sceneStoryEditor::Uninit(void) {
	SceneTrans_After();
}

//--------------------------------------------------------------------------------------
// 入ってきた時：中身はそのまま（T で出て戻っても続きから）。初めてならファイルの一覧から最初の物を開く
//--------------------------------------------------------------------------------------
void sceneStoryEditor::SceneTrans(void) {
	RootGameData::camera.Reset();
	RefreshFileList();

	//背景の候補
	m_backgrounds.clear();
	std::error_code ec;
	for (const auto& e : std::filesystem::directory_iterator(kBackgroundFolder, ec)) {
		if (e.is_regular_file()) m_backgrounds.push_back(e.path().filename().string());
	}
	std::sort(m_backgrounds.begin(), m_backgrounds.end());

	//【会話の音】BGM・効果音の候補（WAV）
	auto listWav = [&](const char* folder, std::vector<std::string>& out) {
		out.clear();
		for (const auto& e : std::filesystem::directory_iterator(folder, ec)) {
			if (e.is_regular_file() && e.path().extension() == ".wav") out.push_back(e.path().filename().string());
		}
		std::sort(out.begin(), out.end());
	};
	listWav("asset/sound/bgm/", m_bgmFiles);
	listWav("asset/sound/se/", m_seFiles);

	if (m_name.empty() && !m_files.empty()) LoadScenario(m_files[0]);

	//【表情の導線】骨アニメから戻ってきた時に、新しく作った会話の動きが表情の候補に出るよう、覚えていた候補を捨てる
	//（立ち絵の骨組み・動きは、下の m_stage.Begin() が読み直す）
	m_talkMotions.clear();

	m_stage.Begin();
	m_stageBegun = true;
	m_previewDirty = true;

	//これが最後に必須となる
	RootGameData::gloInt_oldSceneID = RootGameData::gloInt_nowSceneID;
}

void sceneStoryEditor::SceneTrans_After(void) {
	if (m_stageBegun) { m_stage.End(); m_stageBegun = false; }
	g_UiSystem.CloseDialogue();
	g_UiSystem.ClearDialogueFinished();
}

//--------------------------------------------------------------------------------------
// 更新（固定ステップ）：キー操作（文字の入力中は読まない）
//--------------------------------------------------------------------------------------
void sceneStoryEditor::Update(void) {
	if (RootGameData::input.IsGameInputBlockedByUI(UIInputDevice::Keyboard)) return;

	//Tab：窓を隠してプレビューを全面で見る
	if (RootGameData::input.GetKeyTriggerInFixedStep(VK_TAB)) m_hideEditor = !m_hideEditor;
}

//--------------------------------------------------------------------------------------
// 描く
//--------------------------------------------------------------------------------------
void sceneStoryEditor::Draw(void) {
	//【マップ・章のエディタ】マップのタブでは、舞台の代わりに見取り図を出す
	if (m_mode == 1) {
		if (!m_hideEditor) DrawEditorWindow();
		DrawMapPreview();
		return;
	}

	//プレビュー（本物の舞台）
	if (m_previewDirty) {
		RebuildPreview();
		m_previewDirty = false;
	}
	if (m_stageBegun) {
		m_stage.SetSpeakerTyping(!g_UiSystem.IsDialogueTypewriterFinished());
		m_stage.Draw(0.0f);
	}

	//左の窓
	if (!m_hideEditor) DrawEditorWindow();

	//画面の右上：操作の案内
	const ImGuiIO& io = ImGui::GetIO();
	ImGui::GetForegroundDrawList()->AddText(ImVec2(io.DisplaySize.x - 330.0f, 8.0f), IM_COL32(255, 255, 255, 220),
		m_hideEditor ? "Tab：窓を出す" : "Tab：窓を隠してプレビューを全面で見る");
}

//--------------------------------------------------------------------------------------
// 左の窓
//--------------------------------------------------------------------------------------
void sceneStoryEditor::DrawEditorWindow() {
	const ImGuiIO& io = ImGui::GetIO();
	ImGui::SetNextWindowPos(ImVec2(0.0f, 0.0f), ImGuiCond_Always);
	ImGui::SetNextWindowSize(ImVec2(io.DisplaySize.x * kEditorWidthRatio, io.DisplaySize.y), ImGuiCond_Always);
	const std::string title = "ストーリーエディタ - " + (m_name.empty() ? std::string("（未選択）") : m_name) + (m_dirty ? " *" : "") + "###StoryEditor";
	if (!ImGui::Begin(title.c_str(), nullptr, ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse)) { ImGui::End(); return; }

	//【マップ・章のエディタ】タブ：会話／マップ・章
	if (ImGui::BeginTabBar("##StoryEditorModes")) {
		if (ImGui::BeginTabItem("会話（シナリオ）")) {
			if (m_mode != 0) { m_mode = 0; m_previewDirty = true; }
			ImGui::EndTabItem();
		}
		const std::string mapTab = std::string("マップ・章") + (m_mapDirty ? " *" : "") + "###MapTab";
		if (ImGui::BeginTabItem(mapTab.c_str())) {
			if (m_mode != 1) {
				m_mode = 1;
				g_UiSystem.CloseDialogue(); //見取り図の上に会話の窓を残さない
				if (!m_mapLoaded) LoadMap();
				RefreshChapterAndStageFiles();
			}
			ImGui::EndTabItem();
		}
		ImGui::EndTabBar();
	}
	if (m_mode == 1) {
		DrawMapTab();
		ImGui::End();
		return;
	}

	//Ctrl+S・Ctrl+Z・Ctrl+Y（この窓に注目している時）
	if (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && io.KeyCtrl) {
		if (ImGui::IsKeyPressed(ImGuiKey_S)) SaveScenario();
		if (ImGui::IsKeyPressed(ImGuiKey_Z)) Undo();
		if (ImGui::IsKeyPressed(ImGuiKey_Y)) Redo();
	}

	DrawFilePanel();
	ImGui::Separator();

	if (!m_name.empty()) {
		//上：台詞の一覧と操作／下：選んだ台詞の中身
		const float listHeight = io.DisplaySize.y * 0.28f;
		if (ImGui::BeginChild("##NodeList", ImVec2(0.0f, listHeight), ImGuiChildFlags_Borders)) DrawNodeList();
		ImGui::EndChild();
		DrawNodeButtons();
		ImGui::Separator();

		if (ImGui::BeginChild("##NodeDetail", ImVec2(0.0f, -110.0f), ImGuiChildFlags_None)) {
			if (JsonNode* node = SelectedNode()) DrawNodeDetail(*node);
			else ImGui::TextDisabled("台詞を選んでください");
		}
		ImGui::EndChild();

		//検証の結果
		ImGui::Separator();
		if (m_errors.empty()) {
			ImGui::TextColored(ImVec4(0.5f, 1.0f, 0.6f, 1.0f), "検証：問題なし（保存すると .beve も書き出します）");
		}
		else {
			ImGui::TextColored(ImVec4(1.0f, 0.5f, 0.4f, 1.0f), "検証：%d 件（直すまで .beve は書き出しません）", static_cast<int>(m_errors.size()));
			if (ImGui::BeginChild("##Errors", ImVec2(0.0f, 0.0f), ImGuiChildFlags_Borders)) {
				for (const std::string& e : m_errors) ImGui::TextWrapped("%s", e.c_str());
			}
			ImGui::EndChild();
		}
	}

	ImGui::End();
}

//--------------------------------------------------------------------------------------
// ファイル（開く・新規・保存・テスト再生・戻る）
//--------------------------------------------------------------------------------------
void sceneStoryEditor::DrawFilePanel() {
	ImGui::SetNextItemWidth(260.0f);
	if (ImGui::BeginCombo("シナリオ", m_name.empty() ? "（選ぶ）" : m_name.c_str())) {
		for (const std::string& f : m_files) {
			if (ImGui::Selectable(f.c_str(), f == m_name)) {
				if (m_dirty) SaveScenario(); //替える前に、直した分を保存する（消えないように）
				LoadScenario(f);
			}
		}
		ImGui::EndCombo();
	}
	ImGui::SameLine();
	if (ImGui::Button("保存（Ctrl+S）")) SaveScenario();
	ImGui::SameLine();
	if (ImGui::Button("読み直し") && !m_name.empty()) LoadScenario(m_name);

	//新規
	ImGui::SetNextItemWidth(260.0f);
	ImGui::InputTextWithHint("##newScenario", "新しいシナリオの名前（英数字。例 Ch2_01_Meet）", m_newName, sizeof(m_newName));
	ImGui::SameLine();
	if (ImGui::Button("新規") && m_newName[0] != '\0') {
		if (std::find(m_files.begin(), m_files.end(), std::string(m_newName)) != m_files.end()) {
			ToastNotification::ShowFailure("その名前のシナリオは、もうあります");
		}
		else {
			if (m_dirty) SaveScenario();
			NewScenario(m_newName);
			m_newName[0] = '\0';
		}
	}

	//テスト再生・戻る
	if (!m_name.empty()) {
		const JsonNode* sel = SelectedNode();
		const int from = (sel != nullptr) ? sel->id : kStartNodeId;
		const std::string playLabel = "選んだ台詞（#" + std::to_string(from) + "）からテスト再生";
		if (ImGui::Button(playLabel.c_str())) {
			//保存して .beve を書き出してから流す（流すのは本物の会話シーン）
			if (SaveScenario() && m_errors.empty()) {
				sceneItemTalk::RequestTestPlay(m_name, from, STORY_EDITOR);
				RootGameData::gloInt_nowSceneID = ITEM_TALK;
			}
			else {
				ToastNotification::ShowFailure("検証で問題があるので、テスト再生できません");
			}
		}
		ImGui::SameLine();
		if (ImGui::Button("最初からテスト再生")) {
			if (SaveScenario() && m_errors.empty()) {
				sceneItemTalk::RequestTestPlay(m_name, kStartNodeId, STORY_EDITOR);
				RootGameData::gloInt_nowSceneID = ITEM_TALK;
			}
			else {
				ToastNotification::ShowFailure("検証で問題があるので、テスト再生できません");
			}
		}
	}
	ImGui::SameLine();
	if (ImGui::Button("タイトルへ")) {
		if (m_dirty) SaveScenario();
		RootGameData::gloInt_nowSceneID = TITLE;
	}
}

//--------------------------------------------------------------------------------------
// 台詞の一覧
//--------------------------------------------------------------------------------------
void sceneStoryEditor::DrawNodeList() {
	auto& nodes = m_scenario->nodes;
	for (int i = 0; i < static_cast<int>(nodes.size()); ++i) {
		const JsonNode& n = nodes[static_cast<std::size_t>(i)];
		ImGui::PushID(i);
		//種類ごとに色を変える（台詞＝白・選択肢＝黄・条件＝水色・移動＝灰）
		ImVec4 color(1.0f, 1.0f, 1.0f, 1.0f);
		if (n.type == "Choice") color = ImVec4(1.0f, 0.85f, 0.4f, 1.0f);
		else if (n.type == "Condition") color = ImVec4(0.5f, 0.85f, 1.0f, 1.0f);
		else if (n.type == "Jump") color = ImVec4(0.7f, 0.7f, 0.7f, 1.0f);
		ImGui::PushStyleColor(ImGuiCol_Text, color);
		if (ImGui::Selectable(NodeLabel(n).c_str(), i == m_selected)) {
			m_selected = i;
			m_previewDirty = true;
		}
		ImGui::PopStyleColor();
		ImGui::PopID();
	}
}

//--------------------------------------------------------------------------------------
// 台詞の操作（足す・複製・消す・並べ替え）
//--------------------------------------------------------------------------------------
void sceneStoryEditor::DrawNodeButtons() {
	if (ImGui::Button("台詞を足す")) {
		JsonNode n{};
		n.type = "Dialogue";
		if (const JsonNode* sel = SelectedNode()) n.speaker = sel->speaker.empty() ? "" : sel->speaker; //続けて同じ子が話すことが多いので、話し手は引き継ぐ
		InsertAfterSelected(n);
	}
	ImGui::SameLine();
	if (ImGui::Button("選択肢を足す")) {
		JsonNode n{};
		n.type = "Choice";
		n.choices.push_back(JsonChoice{ "はい", -1, "" });
		n.choices.push_back(JsonChoice{ "いいえ", -1, "" });
		InsertAfterSelected(n);
	}
	ImGui::SameLine();
	if (ImGui::Button("複製") && SelectedNode() != nullptr) {
		JsonNode n = *SelectedNode();
		InsertAfterSelected(n);
	}
	ImGui::SameLine();
	if (ImGui::Button("消す") && SelectedNode() != nullptr) DeleteSelected();
	ImGui::SameLine();
	auto& nodes = m_scenario->nodes;
	if (ImGui::ArrowButton("##up", ImGuiDir_Up) && m_selected > 0) {
		PushUndo();
		std::swap(nodes[static_cast<std::size_t>(m_selected)], nodes[static_cast<std::size_t>(m_selected - 1)]);
		--m_selected;
		MarkChanged();
	}
	ImGui::SameLine();
	if (ImGui::ArrowButton("##down", ImGuiDir_Down) && m_selected >= 0 && m_selected + 1 < static_cast<int>(nodes.size())) {
		PushUndo();
		std::swap(nodes[static_cast<std::size_t>(m_selected)], nodes[static_cast<std::size_t>(m_selected + 1)]);
		++m_selected;
		MarkChanged();
	}
	ImGui::SameLine();
	ImGui::TextDisabled("（並べ替えはファイルの中の順だけ。流れは「次」で決まる）");
}

//--------------------------------------------------------------------------------------
// 選んだ台詞の中身
//--------------------------------------------------------------------------------------
void sceneStoryEditor::DrawNodeDetail(JsonNode& node) {
	ImGui::Text("#%d", node.id);
	ImGui::SameLine();

	//種類
	const char* typeLabel = node.type.c_str();
	for (const TypeChoice& t : kNodeTypes) if (node.type == t.name) typeLabel = t.label;
	ImGui::SetNextItemWidth(320.0f);
	if (ImGui::BeginCombo("種類", typeLabel)) {
		for (const TypeChoice& t : kNodeTypes) {
			if (ImGui::Selectable(t.label, node.type == t.name) && node.type != t.name) {
				PushUndo();
				node.type = t.name;
				if (node.type == "Choice" && node.choices.empty()) node.choices.push_back(JsonChoice{ "はい", -1, "" });
				MarkChanged();
			}
		}
		ImGui::EndCombo();
	}

	//メモ（ゲームでは使わない）
	if (InputString("メモ", node.comment)) MarkChanged();
	if (ImGui::IsItemActivated()) PushUndo();

	const bool isDialogue = (node.type == "Dialogue");
	const bool isChoice = (node.type == "Choice");

	//----- 話し手・本文（台詞・選択肢） -----
	if (isDialogue || isChoice) {
		ImGui::SeparatorText("話し手・本文");
		if (DrawCharaCombo("話し手", node.speaker, true, "（ナレーション・名前なし）")) MarkChanged();
		ImGui::SameLine();
		ImGui::SetNextItemWidth(160.0f);
		if (InputString("##speakerFree", node.speaker)) MarkChanged();
		if (ImGui::IsItemActivated()) PushUndo();
		ImGui::SameLine();
		ImGui::TextDisabled("(?)");
		if (ImGui::IsItemHovered()) ImGui::SetTooltip("キャラ名（CAESIUS など）にすると、その子の立ち絵が出ます。\nそれ以外の名前は、窓に名前だけ出ます（立ち絵なし）。");

		//【本文の入力を軽く】本文は舞台（立ち絵・背景）に関係しないので、舞台は作り直さず、会話の窓の文字だけを差し替える
		//（今までは1文字打つたびに舞台を最初から組み直し、立ち絵の出入り・文字送り・口パクが毎回動いて重かった）
		if (InputMultiline("本文", node.body, ImVec2(-1.0f, 90.0f))) MarkBodyChanged(node);
		if (ImGui::IsItemActivated()) PushUndo();
	}

	//----- 見せ方（台詞・選択肢） -----
	if (isDialogue || isChoice) {
		ImGui::SeparatorText("見せ方");

		//表情（話し手の会話の動き）
		const std::string who = node.portrait.empty() ? node.speaker : node.portrait;
		const std::vector<std::string>& talks = TalkMotionNames(who);
		ImGui::SetNextItemWidth(200.0f);
		if (ImGui::BeginCombo("表情", node.expression.empty() ? "（前のまま）" : node.expression.c_str())) {
			if (ImGui::Selectable("（前のまま）", node.expression.empty())) { PushUndo(); node.expression.clear(); MarkChanged(); }
			for (const std::string& t : talks) {
				if (ImGui::Selectable(t.c_str(), node.expression == t)) { PushUndo(); node.expression = t; MarkChanged(); }
			}
			ImGui::EndCombo();
		}
		ImGui::SameLine();
		ImGui::SetNextItemWidth(140.0f);
		if (InputString("##exprFree", node.expression)) MarkChanged();
		if (ImGui::IsItemActivated()) PushUndo();
		ImGui::SameLine();
		ImGui::TextDisabled(talks.empty() ? "(会話の動きなし)" : "(?)");
		if (ImGui::IsItemHovered()) ImGui::SetTooltip("骨アニメの会話の動き（_Motion.json の Talk_<名前>）の名前。\n骨組みのある子だけ効きます。次に表情を指定するまで続きます。");

		//【表情の導線】この表情の動きを、骨アニメの専用シーンで作る・直す（無ければ足して開く。直したら戻る時に保存され、ここへ帰ってくる）
		int whoIndex = -1;
		for (int i = 0; i < Character::RandomCharaID; ++i) {
			if (who == GetCharaKeyName(static_cast<Character::CharactersID>(i))) { whoIndex = i; break; }
		}
		if (whoIndex >= 0) {
			ImGui::SameLine();
			const std::string talkName = node.expression.empty() ? std::string("Normal") : node.expression;
			const std::string label = "「" + talkName + "」の動きを作る・直す";
			if (ImGui::SmallButton(label.c_str())) {
				if (m_dirty) SaveScenario(); //行く前に台詞を保存する（消えないように）
				sceneBoneAnim::RequestOpenTalk(whoIndex, talkName, STORY_EDITOR);
				RootGameData::gloInt_nowSceneID = BONE_ANIM;
			}
			if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s の骨アニメの専用シーンへ移り、会話の動き Talk_%s を開きます（無ければ足します）。\nF3・戻るでここへ戻ります。直した動きは戻る時に保存されます。", who.c_str(), talkName.c_str());
		}

		//立ち絵（話し手と別の子を出したい時・"-" で立ち絵なし）
		if (DrawCharaCombo("立ち絵", node.portrait, true, "（話し手と同じ）")) MarkChanged();
		ImGui::SameLine();
		if (ImGui::SmallButton("立ち絵なし（-）")) { PushUndo(); node.portrait = "-"; MarkChanged(); }

		//背景
		ImGui::SetNextItemWidth(320.0f);
		if (ImGui::BeginCombo("背景", node.background.empty() ? "（変えない）" : node.background.c_str())) {
			if (ImGui::Selectable("（変えない）", node.background.empty())) { PushUndo(); node.background.clear(); MarkChanged(); }
			for (const std::string& b : m_backgrounds) {
				if (ImGui::Selectable(b.c_str(), node.background == b)) { PushUndo(); node.background = b; MarkChanged(); }
			}
			ImGui::EndCombo();
		}
		ImGui::SameLine();
		ImGui::TextDisabled("(?)");
		if (ImGui::IsItemHovered()) ImGui::SetTooltip("別の背景に変わると、場面転換として全員いったん下がります。");

		//左右の並び
		DrawSide("左", node.left);
		DrawSide("右", node.right);
	}

	//----- 流れ -----
	ImGui::SeparatorText("流れ");
	if (node.type == "Condition") {
		if (InputString("フラグ", node.condition)) MarkChanged();
		if (ImGui::IsItemActivated()) PushUndo();
		ImGui::SameLine();
		ImGui::TextDisabled("(?)");
		if (ImGui::IsItemHovered()) ImGui::SetTooltip("このフラグが立っていれば「次」へ進みます。立っていなければ止まります（else はありません）。");
	}
	if (!isChoice) {
		if (DrawNodeIdCombo("次", node.next)) MarkChanged();
	}
	else {
		DrawChoices(node);
	}

	//----- 演出 -----
	ImGui::SeparatorText("演出（この台詞に入った時に、上から順に）");
	DrawEvents(node);
}

//--------------------------------------------------------------------------------------
// 選択肢
//--------------------------------------------------------------------------------------
void sceneStoryEditor::DrawChoices(JsonNode& node) {
	for (std::size_t i = 0; i < node.choices.size(); ++i) {
		JsonChoice& c = node.choices[i];
		ImGui::PushID(static_cast<int>(i));
		ImGui::SetNextItemWidth(220.0f);
		if (InputString("##text", c.text)) MarkChanged();
		if (ImGui::IsItemActivated()) PushUndo();
		ImGui::SameLine();
		ImGui::SetNextItemWidth(200.0f);
		if (DrawNodeIdCombo("##next", c.next)) MarkChanged();
		ImGui::SameLine();
		ImGui::SetNextItemWidth(110.0f);
		if (InputString("##cond", c.condition, 0)) MarkChanged();
		if (ImGui::IsItemActivated()) PushUndo();
		if (ImGui::IsItemHovered()) ImGui::SetTooltip("条件のフラグ（空＝いつでも出る）");
		ImGui::SameLine();
		const bool remove = ImGui::SmallButton("消す");
		ImGui::PopID();
		if (remove) {
			PushUndo();
			node.choices.erase(node.choices.begin() + static_cast<std::ptrdiff_t>(i));
			MarkChanged();
			break;
		}
	}
	if (ImGui::SmallButton("選択肢を1つ足す")) {
		PushUndo();
		node.choices.push_back(JsonChoice{ "", -1, "" });
		MarkChanged();
	}
	ImGui::SameLine();
	ImGui::TextDisabled("（本文・行き先・条件のフラグ）");
}

//--------------------------------------------------------------------------------------
// 演出
//--------------------------------------------------------------------------------------
void sceneStoryEditor::DrawEvents(JsonNode& node) {
	for (std::size_t i = 0; i < node.events.size(); ++i) {
		JsonEvent& e = node.events[i];
		ImGui::PushID(static_cast<int>(i) + 1000);
		const EventChoice* current = nullptr;
		for (const EventChoice& ec : kEventTypes) if (e.type == ec.name) current = &ec;
		ImGui::SetNextItemWidth(220.0f);
		if (ImGui::BeginCombo("##type", current ? current->label : e.type.c_str())) {
			for (const EventChoice& ec : kEventTypes) {
				if (ImGui::Selectable(ec.label, e.type == ec.name)) { PushUndo(); e.type = ec.name; MarkChanged(); }
			}
			ImGui::EndCombo();
		}
		ImGui::SameLine();
		ImGui::SetNextItemWidth(140.0f);
		if (InputString("##value", e.value)) MarkChanged();
		if (ImGui::IsItemActivated()) PushUndo();
		if (current != nullptr && ImGui::IsItemHovered()) ImGui::SetTooltip("%s", current->hint);
		ImGui::SameLine();

		//【会話の音】BGM・効果音は、フォルダの中の WAV から選べる
		if (e.type == "PlayBgm" || e.type == "PlaySe") {
			const std::vector<std::string>& files = (e.type == "PlayBgm") ? m_bgmFiles : m_seFiles;
			ImGui::SetNextItemWidth(28.0f);
			if (ImGui::BeginCombo("##soundFile", "", ImGuiComboFlags_NoPreview)) {
				if (e.type == "PlayBgm" && ImGui::Selectable("（止める：-）")) { PushUndo(); e.value = "-"; MarkChanged(); }
				if (files.empty()) ImGui::TextDisabled(e.type == "PlayBgm" ? "asset/sound/bgm/ に WAV がありません" : "asset/sound/se/ に WAV がありません");
				for (const std::string& f : files) {
					if (ImGui::Selectable(f.c_str(), e.value == f)) { PushUndo(); e.value = f; MarkChanged(); }
				}
				ImGui::EndCombo();
			}
			ImGui::SameLine();
		}
		bool up = false, down = false, remove = false;
		up = ImGui::ArrowButton("##eup", ImGuiDir_Up);
		ImGui::SameLine();
		down = ImGui::ArrowButton("##edown", ImGuiDir_Down);
		ImGui::SameLine();
		remove = ImGui::SmallButton("消す");
		ImGui::PopID();
		if (up && i > 0) { PushUndo(); std::swap(node.events[i], node.events[i - 1]); MarkChanged(); break; }
		if (down && i + 1 < node.events.size()) { PushUndo(); std::swap(node.events[i], node.events[i + 1]); MarkChanged(); break; }
		if (remove) { PushUndo(); node.events.erase(node.events.begin() + static_cast<std::ptrdiff_t>(i)); MarkChanged(); break; }
	}
	if (ImGui::SmallButton("演出を1つ足す")) {
		PushUndo();
		node.events.push_back(JsonEvent{ "FadeIn", "0.5" });
		MarkChanged();
	}
	ImGui::SameLine();
	if (ImGui::SmallButton("場面転換のひな形（暗く→待つ→明るく）")) {
		PushUndo();
		node.events.push_back(JsonEvent{ "FadeOut", "0.6" });
		node.events.push_back(JsonEvent{ "Wait", "0.3" });
		node.events.push_back(JsonEvent{ "FadeIn", "0.6" });
		MarkChanged();
	}
}

//--------------------------------------------------------------------------------------
// 左右の並び（空＝変えない／["-"]＝その側を空にする／名前を最大3人）
//--------------------------------------------------------------------------------------
void sceneStoryEditor::DrawSide(const char* label, std::vector<std::string>& side) {
	ImGui::PushID(label);
	bool specify = !side.empty();
	const std::string checkLabel = std::string(label) + "の並びを決める";
	if (ImGui::Checkbox(checkLabel.c_str(), &specify)) {
		PushUndo();
		if (specify) side = { "-" };
		else side.clear();
		MarkChanged();
	}
	if (ImGui::IsItemHovered()) ImGui::SetTooltip("切：前の並びのまま（話し手は空いた側に自動で入る）\n入：この台詞で並びを決め直す（先に書いた子ほど中央寄り・最大3人・誰も選ばなければ空にする）");
	if (specify) {
		//3人分の枠（"-" は空として扱う）
		std::vector<std::string> members;
		for (const std::string& s : side) if (s != "-") members.push_back(s);
		members.resize(3);
		bool changed = false;
		for (int i = 0; i < 3; ++i) {
			ImGui::SameLine();
			ImGui::PushID(i);
			ImGui::SetNextItemWidth(130.0f);
			if (DrawCharaCombo("##m", members[static_cast<std::size_t>(i)], true, "（なし）")) changed = true;
			ImGui::PopID();
		}
		if (changed) {
			std::vector<std::string> out;
			for (const std::string& m : members) if (!m.empty()) out.push_back(m);
			if (out.empty()) out.push_back("-");
			side = out;
			MarkChanged();
		}
	}
	ImGui::PopID();
}

//--------------------------------------------------------------------------------------
// 行き先のノードを選ぶ
//--------------------------------------------------------------------------------------
bool sceneStoryEditor::DrawNodeIdCombo(const char* label, int& id) {
	std::string current = "（終わり）";
	if (id >= 0) {
		const int idx = FindIndex(id);
		current = (idx >= 0) ? NodeLabel(m_scenario->nodes[static_cast<std::size_t>(idx)]) : ("#" + std::to_string(id) + "（無いノード）");
	}
	bool changed = false;
	if (ImGui::BeginCombo(label, current.c_str())) {
		if (ImGui::Selectable("（終わり）", id < 0)) { PushUndo(); id = -1; changed = true; }
		for (const JsonNode& n : m_scenario->nodes) {
			ImGui::PushID(n.id);
			if (ImGui::Selectable(NodeLabel(n).c_str(), n.id == id)) { PushUndo(); id = n.id; changed = true; }
			ImGui::PopID();
		}
		ImGui::EndCombo();
	}
	return changed;
}

//--------------------------------------------------------------------------------------
// キャラを選ぶ（26人）
//--------------------------------------------------------------------------------------
bool sceneStoryEditor::DrawCharaCombo(const char* label, std::string& value, bool allowNone, const char* noneLabel) {
	bool changed = false;
	ImGui::SetNextItemWidth(ImGui::CalcItemWidth() > 0 ? ImGui::CalcItemWidth() : 160.0f);
	if (ImGui::BeginCombo(label, value.empty() ? noneLabel : value.c_str())) {
		if (allowNone && ImGui::Selectable(noneLabel, value.empty())) { PushUndo(); value.clear(); changed = true; }
		for (int i = 0; i < Character::RandomCharaID; ++i) {
			const char* name = GetCharaKeyName(static_cast<Character::CharactersID>(i));
			if (ImGui::Selectable(name, value == name)) { PushUndo(); value = name; changed = true; }
		}
		ImGui::EndCombo();
	}
	return changed;
}

//--------------------------------------------------------------------------------------
// 台詞の操作
//--------------------------------------------------------------------------------------
JsonNode* sceneStoryEditor::SelectedNode() {
	if (m_selected < 0 || m_selected >= static_cast<int>(m_scenario->nodes.size())) return nullptr;
	return &m_scenario->nodes[static_cast<std::size_t>(m_selected)];
}

int sceneStoryEditor::FindIndex(int id) const {
	for (std::size_t i = 0; i < m_scenario->nodes.size(); ++i) if (m_scenario->nodes[i].id == id) return static_cast<int>(i);
	return -1;
}

int sceneStoryEditor::NextFreeId() const {
	int maxId = 0;
	for (const JsonNode& n : m_scenario->nodes) maxId = (std::max)(maxId, n.id);
	return maxId + 1;
}

void sceneStoryEditor::InsertAfterSelected(JsonNode node) {
	PushUndo();
	auto& nodes = m_scenario->nodes;
	node.id = nodes.empty() ? kStartNodeId : NextFreeId();
	JsonNode* sel = SelectedNode();
	if (sel != nullptr) {
		//流れの間に入れる：選んだ台詞 → 新しい台詞 → 選んだ台詞の元の次（選択肢は流れを持たないので、つながない）
		if (sel->type != "Choice") {
			if (node.type != "Choice") node.next = sel->next;
			else node.next = -1;
			sel->next = node.id;
		}
		else {
			node.next = -1;
		}
		nodes.insert(nodes.begin() + m_selected + 1, node);
		++m_selected;
	}
	else {
		node.next = -1;
		nodes.push_back(node);
		m_selected = static_cast<int>(nodes.size()) - 1;
	}
	MarkChanged();
}

void sceneStoryEditor::DeleteSelected() {
	JsonNode* sel = SelectedNode();
	if (sel == nullptr) return;
	PushUndo();
	const int removedId = sel->id;
	const int removedNext = (sel->type == "Choice") ? -1 : sel->next;
	auto& nodes = m_scenario->nodes;
	nodes.erase(nodes.begin() + m_selected);

	//消した台詞へ向いていた流れは、消した台詞の次へつなぎ直す（選択肢は -1 から）
	for (JsonNode& n : nodes) {
		if (n.next == removedId) n.next = removedNext;
		for (JsonChoice& c : n.choices) if (c.next == removedId) c.next = removedNext;
	}
	if (m_selected >= static_cast<int>(nodes.size())) m_selected = static_cast<int>(nodes.size()) - 1;
	MarkChanged();
}

std::string sceneStoryEditor::NodeLabel(const JsonNode& n) const {
	std::string s = "#" + std::to_string(n.id) + " ";
	if (n.type == "Choice") s += "[選択肢] ";
	else if (n.type == "Condition") s += "[条件 " + n.condition + "] ";
	else if (n.type == "Jump") s += "[移動] ";
	if (!n.speaker.empty()) s += n.speaker + "：";
	s += n.body.empty() ? (n.events.empty() ? std::string("（空）") : std::string("（演出だけ）")) : HeadChars(n.body, 18);
	return s;
}

//--------------------------------------------------------------------------------------
// 元に戻す
//--------------------------------------------------------------------------------------
void sceneStoryEditor::PushUndo() {
	m_undo.push_back(m_scenario->nodes);
	if (m_undo.size() > kMaxUndo) m_undo.erase(m_undo.begin());
	m_redo.clear();
}

void sceneStoryEditor::Undo() {
	if (m_undo.empty()) return;
	m_redo.push_back(m_scenario->nodes);
	m_scenario->nodes = std::move(m_undo.back());
	m_undo.pop_back();
	if (m_selected >= static_cast<int>(m_scenario->nodes.size())) m_selected = static_cast<int>(m_scenario->nodes.size()) - 1;
	MarkChanged();
}

void sceneStoryEditor::Redo() {
	if (m_redo.empty()) return;
	m_undo.push_back(m_scenario->nodes);
	m_scenario->nodes = std::move(m_redo.back());
	m_redo.pop_back();
	if (m_selected >= static_cast<int>(m_scenario->nodes.size())) m_selected = static_cast<int>(m_scenario->nodes.size()) - 1;
	MarkChanged();
}

//--------------------------------------------------------------------------------------
// 変わった時
//--------------------------------------------------------------------------------------
void sceneStoryEditor::MarkChanged() {
	m_dirty = true;
	m_previewDirty = true;
	Revalidate();
}

//【本文の入力を軽く】本文だけが変わった時：保存していない印・確かめ直しは今まで通り。舞台は作り直さず、窓の文字だけ替えて一度に出す
void sceneStoryEditor::MarkBodyChanged(const JsonNode& node) {
	m_dirty = true;
	Revalidate();
	//舞台がまだ無い・作り直しを待っている時は、作り直しの方に任せる（その時に新しい本文で出る）
	if (!m_stageBegun || m_previewDirty) return;
	g_UiSystem.SetDialogueBody(node.body.empty() ? std::string("（本文なし）") : node.body);
	g_UiSystem.SkipDialogueTypewriter(); //文字送りをせず全部出す（打つたびに1文字目から流れて口パクが動かないように）
}

void sceneStoryEditor::Revalidate() {
	m_errors.clear();
	std::vector<NovelNode> nodes;
	if (!NovelLoader::Convert(*m_scenario, nodes)) {
		m_errors.push_back("ゲーム用のノードに直せませんでした（種類・演出の名前の書き間違い）。コンソールの [Scenario] を見てください");
		return;
	}
	m_errors = ScenarioValidator::Validate(nodes, kStartNodeId);
}

//--------------------------------------------------------------------------------------
// プレビュー：最初の台詞から、選んだ台詞まで流れをたどって舞台に当てる（並び・背景・表情は前の台詞から引き継ぐため）
//--------------------------------------------------------------------------------------
void sceneStoryEditor::RebuildPreview() {
	if (!m_stageBegun) return;
	m_stage.Begin();
	const JsonNode* sel = SelectedNode();
	if (sel == nullptr) { g_UiSystem.CloseDialogue(); return; }

	std::vector<NovelNode> nodes;
	if (!NovelLoader::Convert(*m_scenario, nodes)) return;
	auto find = [&](int id) -> const NovelNode* { for (const NovelNode& n : nodes) if (n.id == id) return &n; return nullptr; };

	//流れをたどる（選択肢は1つ目の行き先・条件は立っているとみなす。同じ所に2回来たら止める）
	std::vector<const NovelNode*> path;
	std::set<int> visited;
	int id = kStartNodeId;
	bool reached = false;
	while (id >= 0 && !visited.contains(id)) {
		const NovelNode* n = find(id);
		if (n == nullptr) break;
		visited.insert(id);
		path.push_back(n);
		if (id == sel->id) { reached = true; break; }
		id = (n->type == NovelNodeType::Choice) ? (n->choices.empty() ? -1 : n->choices[0].nextNodeId) : n->nextNodeId;
	}
	if (!reached) {
		//最初からたどり着けない台詞（選択肢の2つ目の先など）は、その台詞だけ当てる
		path.clear();
		if (const NovelNode* n = find(sel->id)) path.push_back(n);
	}
	for (const NovelNode* n : path) m_stage.Apply(*n);

	//会話の窓：選んだ台詞の名前と本文（テスト再生から戻った直後は「読み終えた」印が残っているので、先に下ろす）
	g_UiSystem.ClearDialogueFinished();
	g_UiSystem.SetDialogueSpeaker(sel->speaker);
	g_UiSystem.SetDialogueBody(sel->body.empty() ? std::string("（本文なし）") : sel->body);
}

//--------------------------------------------------------------------------------------
// ファイル
//--------------------------------------------------------------------------------------
void sceneStoryEditor::RefreshFileList() {
	m_files.clear();
	std::error_code ec;
	for (const auto& e : std::filesystem::directory_iterator(kJsonFolder, ec)) {
		if (e.is_regular_file() && e.path().extension() == ".json") m_files.push_back(e.path().stem().string());
	}
	std::sort(m_files.begin(), m_files.end());
}

bool sceneStoryEditor::LoadScenario(const std::string& name) {
	const std::string path = std::string(kJsonFolder) + name + ".json";
	std::ifstream file(path, std::ios::binary);
	if (!file) { ToastNotification::ShowFailure("シナリオを開けませんでした"); return false; }
	std::stringstream ss;
	ss << file.rdbuf();
	std::string json = ss.str();
	if (json.size() >= 3 && static_cast<unsigned char>(json[0]) == 0xEF && static_cast<unsigned char>(json[1]) == 0xBB && static_cast<unsigned char>(json[2]) == 0xBF) json.erase(0, 3); //BOM

	JsonScenario loaded{};
	if (const auto err = glz::read<glz::opts{ .error_on_unknown_keys = false }>(loaded, json)) {
		ConsoleLogger::LogF("[StoryEditor] json error: {}\n{}", path, glz::format_error(err, json));
		ToastNotification::ShowFailure("シナリオの JSON が読めませんでした（コンソールを見てください）");
		return false;
	}
	*m_scenario = std::move(loaded);
	if (m_scenario->scenario.empty()) m_scenario->scenario = name;
	m_name = name;
	m_selected = m_scenario->nodes.empty() ? -1 : 0;
	m_dirty = false;
	m_undo.clear();
	m_redo.clear();
	m_previewDirty = true;
	Revalidate();
	ConsoleLogger::LogF("[StoryEditor] opened {} ({} nodes)", name, m_scenario->nodes.size());
	return true;
}

void sceneStoryEditor::NewScenario(const std::string& name) {
	*m_scenario = JsonScenario{};
	m_scenario->version = 1;
	m_scenario->scenario = name;
	JsonNode first{};
	first.id = kStartNodeId;
	first.type = "Dialogue";
	first.body = "";
	m_scenario->nodes.push_back(first);
	m_name = name;
	m_selected = 0;
	m_undo.clear();
	m_redo.clear();
	MarkChanged();
	SaveScenario();
	RefreshFileList();
}

std::string sceneStoryEditor::SerializeScenario() const {
	//今の手書きの JSON と同じ見た目：1台詞1行（長い時は折り返さない）・空の項目は書かない・項目の順は読みやすい順
	std::ostringstream out;
	out << "{\n";
	out << "    \"version\": " << m_scenario->version << ",\n";
	out << "    \"scenario\": " << Quote(m_scenario->scenario.empty() ? m_name : m_scenario->scenario) << ",\n";
	out << "    \"nodes\":\n    [\n";
	for (std::size_t i = 0; i < m_scenario->nodes.size(); ++i) {
		const JsonNode& n = m_scenario->nodes[i];
		std::vector<std::string> parts;
		parts.push_back("\"id\": " + std::to_string(n.id));
		parts.push_back("\"type\": " + Quote(n.type));
		if (!n.comment.empty()) parts.push_back("\"comment\": " + Quote(n.comment));
		if (!n.events.empty()) {
			std::string ev = "\"events\": [ ";
			for (std::size_t k = 0; k < n.events.size(); ++k) {
				ev += (k > 0 ? ", " : "") + std::string("{ \"type\": ") + Quote(n.events[k].type) + ", \"value\": " + Quote(n.events[k].value) + " }";
			}
			parts.push_back(ev + " ]");
		}
		if (!n.background.empty()) parts.push_back("\"background\": " + Quote(n.background));
		auto side = [&](const char* key, const std::vector<std::string>& v) {
			if (v.empty()) return;
			std::string s = "\"" + std::string(key) + "\": [";
			for (std::size_t k = 0; k < v.size(); ++k) s += (k > 0 ? ", " : "") + Quote(v[k]);
			parts.push_back(s + "]");
		};
		side("left", n.left);
		side("right", n.right);
		if (!n.portrait.empty()) parts.push_back("\"portrait\": " + Quote(n.portrait));
		if (!n.expression.empty()) parts.push_back("\"expression\": " + Quote(n.expression));
		if (!n.speaker.empty()) parts.push_back("\"speaker\": " + Quote(n.speaker));
		if (!n.body.empty() || n.type == "Dialogue") parts.push_back("\"body\": " + Quote(n.body));
		if (!n.condition.empty()) parts.push_back("\"condition\": " + Quote(n.condition));
		if (!n.choices.empty()) {
			std::string ch = "\"choices\": [ ";
			for (std::size_t k = 0; k < n.choices.size(); ++k) {
				const JsonChoice& c = n.choices[k];
				ch += (k > 0 ? ", " : "") + std::string("{ \"text\": ") + Quote(c.text) + ", \"next\": " + std::to_string(c.next);
				if (!c.condition.empty()) ch += ", \"condition\": " + Quote(c.condition);
				ch += " }";
			}
			parts.push_back(ch + " ]");
		}
		if (!n.bgm.empty()) parts.push_back("\"bgm\": " + Quote(n.bgm));
		if (!n.voice.empty()) parts.push_back("\"voice\": " + Quote(n.voice));
		if (n.type != "Choice") parts.push_back("\"next\": " + std::to_string(n.next));

		out << "        { ";
		for (std::size_t k = 0; k < parts.size(); ++k) out << (k > 0 ? ", " : "") << parts[k];
		out << " }" << (i + 1 < m_scenario->nodes.size() ? "," : "") << "\n";
	}
	out << "    ]\n}\n";
	return out.str();
}

bool sceneStoryEditor::SaveScenario() {
	if (m_name.empty()) return false;
	const std::filesystem::path jsonPath = std::string(kJsonFolder) + m_name + ".json";
	const std::filesystem::path bevePath = std::string(kBeveFolder) + m_name + ".beve";

	//JSON：別の名前で書いてから置き換える（書いている途中で落ちても、前のファイルが壊れないように）
	const std::filesystem::path temp = jsonPath.string() + ".tmp";
	{
		std::ofstream out(temp, std::ios::binary | std::ios::trunc);
		if (!out) { ToastNotification::ShowFailure("シナリオを保存できませんでした"); return false; }
		out << SerializeScenario();
	}
	std::error_code ec;
	std::filesystem::rename(temp, jsonPath, ec);
	if (ec) { ToastNotification::ShowFailure("シナリオを保存できませんでした"); return false; }
	m_dirty = false;

	//検証して、通れば .beve も書き出す（Release はこちらを読む）
	Revalidate();
	if (m_errors.empty()) {
		if (CompileScenarioFile(jsonPath, bevePath, kStartNodeId)) ToastNotification::ShowSuccess("シナリオを保存しました（.beve も書き出しました）");
		else ToastNotification::ShowFailure("JSON は保存しましたが、.beve を書き出せませんでした");
	}
	else {
		ToastNotification::ShowFailure("JSON は保存しました（検証の問題を直すまで .beve は書き出しません）");
	}
	ConsoleLogger::LogF("[StoryEditor] saved {} ({} nodes, {} problems)", m_name, m_scenario->nodes.size(), m_errors.size());
	return true;
}

//--------------------------------------------------------------------------------------
// 入力欄
//--------------------------------------------------------------------------------------
bool sceneStoryEditor::InputString(const char* label, std::string& value, ImGuiInputTextFlags flags) {
	flags |= ImGuiInputTextFlags_CallbackResize;
	return ImGui::InputText(label, value.data(), value.capacity() + 1, flags, ResizeCallback, &value);
}

bool sceneStoryEditor::InputMultiline(const char* label, std::string& value, const ImVec2& size) {
	return ImGui::InputTextMultiline(label, value.data(), value.capacity() + 1, size, ImGuiInputTextFlags_CallbackResize, ResizeCallback, &value);
}

const std::vector<std::string>& sceneStoryEditor::TalkMotionNames(const std::string& charaKey) {
	auto it = m_talkMotions.find(charaKey);
	if (it != m_talkMotions.end()) return it->second;
	std::vector<std::string> names;
	if (!charaKey.empty() && charaKey != "-") {
		BoneMotionSet set;
		if (set.Load(charaKey)) {
			for (const BoneMotion& m : set.motions) if (!m.talkName.empty()) names.push_back(m.talkName);
		}
	}
	return m_talkMotions.emplace(charaKey, std::move(names)).first->second;
}
