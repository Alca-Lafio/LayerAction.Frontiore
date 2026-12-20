#include "../../headerFolder/mainHeader/TuningEditorWindow.h"
#include "../../headerFolder/mainHeader/RootGameData.h"            //RootGameData::tuningRegistry・playableDataを使うために必要
#include "../../headerFolder/mainHeader/TuningParamRegistration.h" //GetCharaKeyName()を使うために必要
#include "../../headerFolder/System/TuningRegistry.h"              //TuningRegistry・TuningEntryを使うために必要
#include "../../headerFolder/System/ToastNotification.h"           //保存・読み直しの結果をトーストで出すために必要
#include "../../headerFolder/System/constantFile.h"                //TUNING_CSV_PATH・MAX_PROJECTILE_SHOT_COUNTを使うために必要
#include "../../headerFolder/mainHeader/Effect/EffectTable.h"      //【AL-3 10A1】P2の演出の一覧を出すために必要
#include "../../headerFolder/System/Renderer.h"                    //【AL-7 A2】プレビュー再生の画像を作るデバイス（Renderer::GetDevice()）を使うために必要
#include "../../headerFolder/System/Texture.h"                     //【AL-7 A2】TryLoadTextureFromFile()（失敗してもダイアログを出さない画像の読み込み）を使うために必要
#include "../../headerFolder/System/ConsoleLogger.h"               //【AL-7 A2】プレビューのシートが読めなかった時のログに使う
#include "../../headerFolder/mainHeader/StepTimeline.h"            //【骨アニメ-4】段のタイミング（MakeStepTimelineInfo）は骨アニメの時間軸と共通の関数へ移した

#include <format>    //std::format（C++20）：表示する文字列を組み立てるのに使う
#include <algorithm> //std::max・std::minを使うために必要

namespace
{
	//値の文字の色
	const ImVec4 COLOR_CHANGED = ImVec4(1.0f, 0.86f, 0.3f, 1.0f);      //既定値から変えた値：黄
	const ImVec4 COLOR_OUT_OF_RANGE = ImVec4(1.0f, 0.35f, 0.35f, 1.0f); //範囲の目安の外：赤

	//右側の項目の行で、入力欄を置き始める位置（表示名の列の幅）
	constexpr float ENTRY_NAME_COLUMN_X = 180.0f;

	//右側の項目の行の、入力欄の幅
	constexpr float ENTRY_INPUT_WIDTH = 150.0f;

	//左の木の幅
	constexpr float TREE_PANE_WIDTH = 260.0f;

	//対象種別の、木に出す日本語の名前
	const char* ToTreeLabel(TuningTargetKind kind) {
		switch (kind) {
		case TuningTargetKind::Common: return "共通";
		case TuningTargetKind::Player: return "プレイヤー";
		case TuningTargetKind::Enemy:  return "敵";
		}
		return "?";
	}

	//キャラ名からキャラの番号を探す（見つからなければ -1）
	int FindCharaIndexByKeyName(const std::string& name) {
		for (int i = 0; i < Character::RandomCharaID; ++i) {
			if (name == GetCharaKeyName(static_cast<Character::CharactersID>(i))) {
				return i;
			}
		}
		return -1;
	}

	//キャラ番号から段データを取り出す（範囲外ならnullptr。参照先が空の状態で読まない）
	const ComboStepData* FindStepData(int charaIndex, int stepIndex) {
		if (charaIndex < 0 || charaIndex >= static_cast<int>(RootGameData::playableData.size())) {
			return nullptr;
		}
		const std::vector<ComboStepData>& steps = RootGameData::playableData[charaIndex].comboData.steps;
		if (stepIndex < 0 || stepIndex >= static_cast<int>(steps.size())) {
			return nullptr;
		}
		return &steps[stepIndex];
	}

	//【AL-3 10A1】キャラ番号からスマッシュの段データを取り出す（範囲外ならnullptr）
	const ComboStepData* FindSmashStepData(int charaIndex) {
		if (charaIndex < 0 || charaIndex >= static_cast<int>(RootGameData::playableData.size())) {
			return nullptr;
		}
		return &RootGameData::playableData[charaIndex].smash.step;
	}

	//【AL-5 11A1】キャラ番号からチェイスの段データを取り出す（範囲外ならnullptr）
	const ComboStepData* FindChaseStepData(int charaIndex) {
		if (charaIndex < 0 || charaIndex >= static_cast<int>(RootGameData::playableData.size())) {
			return nullptr;
		}
		return &RootGameData::playableData[charaIndex].chase.step;
	}

	//【AL-5 11A1】キャラ番号から、今の値でのチェイスの移動フレーム数を求める（ゲームのチェイス開始と同じ上書きの組。範囲外なら共通値）
	int ResolveChaseTravelFramesForChara(int charaIndex) {
		const ActionTuning& tuning = RootGameData::actionTuning;
		if (charaIndex < 0 || charaIndex >= static_cast<int>(RootGameData::playableData.size())) {
			return tuning.defaultChaseTravelFrames;
		}
		const ChaseData& chase = RootGameData::playableData[charaIndex].chase;
		return ResolveTuning(chase.overrideTravelFrames, chase.travelFrames, tuning.defaultChaseTravelFrames);
	}

	//【骨アニメ-4】段のタイミング（StepTimelineInfo・MakeStepTimelineInfo()）は StepTimeline.h へ移した（骨アニメの時間軸と同じ1つの計算を使うため。中身は今まで通り）

	//【AL-7 A2】キャラ番号・種類・段番号から、アニメーション1件を引く（範囲外・無ければ nullptr）
	//窓は RootGameData::animationSets を直接引く（Act17の登録簿と同じく、窓は表しか知らない形）
	AnimationClip* FindAnimationClip(int charaIndex, PlayerActionKind kind, int step) {
		if (charaIndex < 0 || charaIndex >= static_cast<int>(RootGameData::animationSets.size())) {
			return nullptr;
		}
		return RootGameData::animationSets[static_cast<size_t>(charaIndex)].Find(kind, step);
	}

	//【AL-7 A2】プレビュー再生の1フレームの長さ（秒）。ゲームの固定更新（1/60秒）と同じ
	constexpr float PREVIEW_FRAME_SECONDS = 1.0f / 60.0f;

	//【AL-7 A2】プレビュー再生の画像を出す枠の大きさ（ピクセル。コマがこれより大きい時は縮めて収める）
	constexpr float PREVIEW_BOX_SIZE = 160.0f;

	//【AL-7 A2】プレビュー再生の速さ（m_previewSpeedIndex の番号に対応）
	constexpr float PREVIEW_SPEEDS[] = { 1.0f, 0.5f, 0.25f };
}

//========================================
// 窓全体
//========================================
TuningWindowRequests TuningEditorWindow::Draw(const TuningWindowContext& context) {
	TuningWindowRequests requests;

	//【AL-7 A2】前のフレームで読み直したプレビュー再生の画像を、ここで後始末する（前のフレームの描く命令は、もう描き終わっている）
	if (m_requestPreviewTextureRelease) {
		ReleasePreviewTextures();
		m_requestPreviewTextureRelease = false;
	}

	//閉じていれば何もしない（次に開いた瞬間を見つけられるよう、前のフレームの状態も閉じたことにする）
	if (!m_isOpen) {
		m_wasOpen = false;
		return requests;
	}

	//木は最初に開いた時に1回だけ作る（登録の締め切り後なので、項目の数はもう変わらない）
	if (!m_isTreeBuilt) {
		BuildTree();
	}

	//開いた瞬間（閉→開）は「プレイヤー → 今のキャラ」を選んだ状態にする
	if (!m_wasOpen) {
		SelectCharaNode(context.currentCharaIndex);
		m_wasOpen = true;
	}

	//木の各所の「変えた数」を数え直す（1フレームに1回）
	CountChanges();

	//題名：未保存の変更がある間は「（未保存の変更あり）」をつける
	//### 以降だけで窓のIDが決まるので、題名が変わっても同じ窓として扱われる（位置・大きさが飛ばない）
	//【AL-7 A2】アニメーションの未保存（Act17のCSVとは別の印）がある間は「（アニメーション未保存）」も足す
	std::string title = "パラメータ調整";
	if (m_hasUnsavedChanges) {
		title += "（未保存の変更あり）";
	}
	if (HasAnyAnimationUnsaved()) {
		title += "（アニメーション未保存）";
	}
	title += "###TuningEditor";

	//初回だけ位置・大きさを決め、以後はユーザーが動かせる
	ImGui::SetNextWindowPos(ImVec2(320.0f, 80.0f), ImGuiCond_FirstUseEver);
	ImGui::SetNextWindowSize(ImVec2(980.0f, 620.0f), ImGuiCond_FirstUseEver);

	//第2引数に m_isOpen のアドレスを渡すと、×ボタンで閉じられる（押すと自動でfalseになる）
	if (!ImGui::Begin(title.c_str(), &m_isOpen)) {
		//折りたたまれている間は中身を描かない
		ImGui::End();
		return requests;
	}

	//上の操作ボタンと検索欄、その下に実行中の1行
	DrawToolbar(context, requests);
	DrawRunningLine(context);

	//【AL-3】開発用の欄（折りたたみ。既定は閉じている）
	DrawDevTools(requests);

	//確認の小窓（ボタンと同じID階層で開く）
	DrawConfirmPopups();

	ImGui::Separator();

	//左：木
	ImGui::BeginChild("TuningTree", ImVec2(TREE_PANE_WIDTH, 0.0f), ImGuiChildFlags_Borders);
	for (int childIndex : m_nodes[0].children) {
		DrawTreeNode(childIndex);
	}
	ImGui::EndChild();

	//選んだ節までの道筋を開く要求は、木を1回描いたら済み
	m_requestOpenSelectedPath = false;

	//右：選んだ所の項目（検索中は一致した項目の一覧）
	ImGui::SameLine();
	ImGui::BeginChild("TuningItems", ImVec2(0.0f, 0.0f), ImGuiChildFlags_Borders);
	if (m_filter.IsActive()) {
		DrawSearchResults();
	}
	else {
		DrawSelectedNode(context, requests);
	}
	ImGui::EndChild();

	ImGui::End();
	return requests;
}

//========================================
// 木
//========================================
void TuningEditorWindow::BuildTree(void) {
	const TuningRegistry& registry = RootGameData::tuningRegistry;

	//根（0番）だけの状態から作る
	m_nodes.clear();
	m_nodes.push_back(TreeNode{});
	m_entryNodeIndex.assign(registry.GetEntryCount(), 0);

	//全項目を見て、対象種別 → 対象ID → アクション種別 → 段番号 の順に節をたどる（無ければ作る）
	for (size_t i = 0; i < registry.GetEntryCount(); ++i) {
		const TuningEntry& entry = registry.GetEntry(i);

		//対象種別の節
		std::string path = ToKeyName(entry.kind);
		int node = FindOrCreateChild(0, ToTreeLabel(entry.kind), path);

		//対象IDの節（共通は対象IDの段を飛ばす）
		if (entry.kind != TuningTargetKind::Common) {
			path += "/" + entry.targetID;
			node = FindOrCreateChild(node, entry.targetID, path);

			//プレイヤーの節には、そのキャラの番号を覚えさせる（子の節にも引き継がれる）
			if (entry.kind == TuningTargetKind::Player) {
				m_nodes[node].charaIndex = FindCharaIndexByKeyName(entry.targetID);
			}
		}

		//アクション種別の節
		path += "/" + entry.actionKind;
		node = FindOrCreateChild(node, entry.actionKind, path);

		//【AL-3 10A1】スマッシュの節には印を付ける（段番号なしで登録されているので、P1・P3・P4を出すのに使う）
		if (entry.kind == TuningTargetKind::Player && entry.actionKind == "Smash") {
			m_nodes[node].isSmash = true;
		}
		//【AL-5 11A1】チェイスの節にも印を付ける（P1・P3・P4を出すのに使う）
		if (entry.kind == TuningTargetKind::Player && entry.actionKind == "Chase") {
			m_nodes[node].isChase = true;
		}

		//段の節（通常攻撃のみ）
		if (entry.stepIndex >= 0) {
			path += "/" + std::to_string(entry.stepIndex);
			node = FindOrCreateChild(node, std::format("{}段目", entry.stepIndex + 1), path);
			m_nodes[node].stepIndex = entry.stepIndex;
		}

		//一番下の節に項目の番号を足す
		m_nodes[node].entryIndices.push_back(i);
		m_entryNodeIndex[i] = node;
	}

	m_isTreeBuilt = true;
}

int TuningEditorWindow::FindOrCreateChild(int parentIndex, const std::string& label, const std::string& pathText) {
	//既にある子を道筋で探す
	for (int childIndex : m_nodes[parentIndex].children) {
		if (m_nodes[childIndex].pathText == pathText) {
			return childIndex;
		}
	}

	//無ければ作る（キャラの番号は親から引き継ぐ）
	TreeNode child;
	child.label = label;
	child.pathText = pathText;
	child.parent = parentIndex;
	child.charaIndex = m_nodes[parentIndex].charaIndex;

	//★push_back で m_nodes の住所が変わりうるので、参照を持ったまま足さない（番号で扱う）★
	int newIndex = static_cast<int>(m_nodes.size());
	m_nodes.push_back(std::move(child));
	m_nodes[parentIndex].children.push_back(newIndex);
	return newIndex;
}

void TuningEditorWindow::SelectCharaNode(int charaIndex) {
	//「Player/キャラ名」の節を探して選ぶ
	std::string path = std::string("Player/") + GetCharaKeyName(static_cast<Character::CharactersID>(charaIndex));
	for (int i = 0; i < static_cast<int>(m_nodes.size()); ++i) {
		if (m_nodes[i].pathText == path) {
			m_selectedNode = i;
			m_requestOpenSelectedPath = true; //次に木を描く時、その節までの道筋を開く
			return;
		}
	}
}

void TuningEditorWindow::CountChanges(void) {
	const TuningRegistry& registry = RootGameData::tuningRegistry;

	//全部の節を0に戻す
	for (TreeNode& node : m_nodes) {
		node.changedCount = 0;
	}

	//変わっている項目ごとに、ぶら下がる節から根までの全部に1ずつ足す
	for (size_t i = 0; i < registry.GetEntryCount(); ++i) {
		if (!registry.IsChanged(i)) {
			continue;
		}
		for (int node = m_entryNodeIndex[i]; node >= 0; node = m_nodes[node].parent) {
			m_nodes[node].changedCount++;
		}
	}
}

void TuningEditorWindow::DrawTreeNode(int nodeIndex) {
	const TreeNode& node = m_nodes[nodeIndex];

	//節の見た目：矢印かダブルクリックで開閉、クリックで選択。子が無い節は葉
	ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_OpenOnDoubleClick
		| ImGuiTreeNodeFlags_SpanAvailWidth;
	if (node.children.empty()) {
		flags |= ImGuiTreeNodeFlags_Leaf;
	}
	if (nodeIndex == m_selectedNode) {
		flags |= ImGuiTreeNodeFlags_Selected;
	}

	//選んだ節までの道筋（選んだ節自身も含む）を開く要求があれば、この節を開いた状態にする
	if (m_requestOpenSelectedPath) {
		for (int n = m_selectedNode; n >= 0; n = m_nodes[n].parent) {
			if (n == nodeIndex) {
				ImGui::SetNextItemOpen(true);
				break;
			}
		}
	}

	//名前の後ろに、この下で変えた項目の数を [3] の形で出す（0なら出さない）
	//### 以降（道筋）だけでIDが決まるので、数が変わっても開閉の状態は保たれる
	std::string label = (node.changedCount > 0)
		? std::format("{} [{}]###{}", node.label, node.changedCount, node.pathText)
		: std::format("{}###{}", node.label, node.pathText);

	bool isOpen = ImGui::TreeNodeEx(label.c_str(), flags);

	//クリックされた節を選ぶ（矢印での開閉の時は選ばない）
	if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen()) {
		m_selectedNode = nodeIndex;
	}

	//開いていれば子を描く
	if (isOpen) {
		for (int childIndex : node.children) {
			DrawTreeNode(childIndex);
		}
		ImGui::TreePop();
	}
}

//========================================
// 上の行
//========================================
void TuningEditorWindow::DrawToolbar(const TuningWindowContext& context, TuningWindowRequests& requests) {
	TuningRegistry& registry = RootGameData::tuningRegistry;

	//保存：差分をCSVへ書く。成功したら未保存の印を消す
	if (ImGui::Button("保存")) {
		if (registry.SaveCsv(TUNING_CSV_PATH)) {
			m_hasUnsavedChanges = false;
			ToastNotification::ShowSuccess("パラメータを保存しました");
		}
		else {
			ToastNotification::ShowFailure("パラメータの保存に失敗しました");
		}
	}

	//読み直し：未保存の変更がある時だけ確認を出す
	ImGui::SameLine();
	if (ImGui::Button("読み直し")) {
		if (m_hasUnsavedChanges) {
			m_requestReloadConfirm = true;
		}
		else {
			TuningLoadResult result = registry.LoadCsv(TUNING_CSV_PATH);
			m_hasUnsavedChanges = false;
			ToastNotification::ShowSuccess(std::format("パラメータを読み直しました（反映{}行・飛ばした{}行）", result.appliedLines, result.skippedLines));
		}
	}

	//全部既定へ：必ず確認を出す
	ImGui::SameLine();
	if (ImGui::Button("全部既定へ")) {
		m_requestResetAllConfirm = true;
	}

	//今のキャラへ：開いた時と同じ所へ戻る
	ImGui::SameLine();
	if (ImGui::Button("今のキャラへ")) {
		SelectCharaNode(context.currentCharaIndex);
	}

	//一時停止の切り替え（一時停止中は「再開」）。### 以降でIDを固定し、文字が変わっても同じボタンにする
	ImGui::SameLine();
	if (ImGui::Button(context.isPaused ? "再開 F7###TuningPause" : "一時停止 F7###TuningPause")) {
		requests.togglePause = true;
	}

	//1F送り：一時停止中だけ押せる
	ImGui::SameLine();
	ImGui::BeginDisabled(!context.isPaused);
	if (ImGui::Button("1F送り")) {
		requests.stepOneFrame = true;
	}
	ImGui::EndDisabled();

	//検索欄（文字がある間は、右側が一致した項目の一覧になる）
	ImGui::SameLine();
	m_filter.Draw("検索", 200.0f);
}

void TuningEditorWindow::DrawRunningLine(const TuningWindowContext& context) {
	//【AL-5 11A2】行の最後に、今どちらの無敵か（被弾後／アクション／なし）を付ける。両方なら両方を並べる
	std::string invincibleText;
	if (context.isPostHitInvincible && context.isActionInvincible) {
		invincibleText = " 無敵：被弾後＋アクション";
	}
	else if (context.isPostHitInvincible) {
		invincibleText = " 無敵：被弾後";
	}
	else if (context.isActionInvincible) {
		invincibleText = " 無敵：アクション";
	}
	else {
		invincibleText = " 無敵：なし";
	}

	//【AL-3 10A1】スマッシュ実行中：スマッシュの段で表示する（クールダウンの残りも出す）
	if (context.isAttacking && context.executingKind == PlayerActionKind::Smash) {
		const ComboStepData* smashStep = FindSmashStepData(context.currentCharaIndex);
		if (smashStep != nullptr) {
			std::string text = std::format("実行中：{} スマッシュ 経過{}F（判定{}F・受付{}〜{}F）クールダウン残り{:.1f}秒{}",
				GetCharaKeyName(static_cast<Character::CharactersID>(context.currentCharaIndex)),
				context.currentStepFrameCount, ResolveHitStartFrame(*smashStep),
				(std::max)(smashStep->cancelWindowStartFrame, ResolveHitStartFrame(*smashStep)), smashStep->cancelWindowEndFrame,
				context.smashCooldownRemainingSeconds, invincibleText);
			ImGui::TextUnformatted(text.c_str());
			return;
		}
	}

	//【AL-5 11A1】チェイス実行中：補正後の値（ゲームと同じ ResolveChaseStepTiming()）と移動フレーム数を出す
	if (context.isAttacking && context.executingKind == PlayerActionKind::Chase) {
		const ComboStepData* chaseStep = FindChaseStepData(context.currentCharaIndex);
		if (chaseStep != nullptr) {
			const ChaseStepTiming timing = ResolveChaseStepTiming(*chaseStep, context.chaseTravelFrames);
			std::string text = std::format("実行中：{} チェイス 経過{}F（移動{}F・判定{}F・受付{}〜{}F）{}",
				GetCharaKeyName(static_cast<Character::CharactersID>(context.currentCharaIndex)),
				context.currentStepFrameCount, context.chaseTravelFrames, timing.hitStartFrame,
				timing.cancelWindowStartFrame, timing.cancelWindowEndFrame, invincibleText);
			ImGui::TextUnformatted(text.c_str());
			return;
		}
	}

	//【AL-6 13A2】必殺技の余韻中：段のデータは無いので、種類だけを出す（無敵の内訳にも「必殺技の余韻中」）
	if (context.isAttacking && context.executingKind == PlayerActionKind::Ougi) {
		const std::string text = std::format("実行中：{} 必殺技の余韻中{}（必殺技の余韻中）",
			GetCharaKeyName(static_cast<Character::CharactersID>(context.currentCharaIndex)), invincibleText);
		ImGui::TextUnformatted(text.c_str());
		return;
	}

	//攻撃していなければ「なし」
	const ComboStepData* step = FindStepData(context.currentCharaIndex, context.currentStepIndex);
	if (!context.isAttacking || step == nullptr) {
		const std::string text = "実行中：なし" + invincibleText;
		ImGui::TextUnformatted(text.c_str());
		return;
	}

	//書式：実行中：（キャラ名）通常攻撃・（段）段目 経過○F（判定○F・受付○〜○F）
	//判定は、その段で最初に判定が出るフレーム（【AL-3 10A1】使う判定フレーム＝段の長さに収めた hitStartFrame）
	std::string text = std::format("実行中：{} 通常攻撃・{}段目 経過{}F（判定{}F・受付{}〜{}F）{}",
		GetCharaKeyName(static_cast<Character::CharactersID>(context.currentCharaIndex)),
		context.currentStepIndex + 1, context.currentStepFrameCount,
		ResolveHitStartFrame(*step), step->cancelWindowStartFrame, step->cancelWindowEndFrame, invincibleText);
	ImGui::TextUnformatted(text.c_str());
}

void TuningEditorWindow::DrawDevTools(TuningWindowRequests& requests) {
	//折りたたみの見出し（閉じている間は中身を描かない。木と項目の欄を狭めないため）
	if (!ImGui::CollapsingHeader("開発用")) {
		return;
	}

	//全体ストップ：フレーム数の入力欄＋ボタン（押したら要求の印を立てるだけ。効くのは次の固定更新の最初から）
	ImGui::SetNextItemWidth(ENTRY_INPUT_WIDTH);
	ImGui::DragInt("##DevGlobalStopFrames", &m_devGlobalStopFrames, 1.0f, 1, 1200);
	ImGui::SameLine();
	if (ImGui::Button(std::format("全体ストップ（{}F）###DevGlobalStop", m_devGlobalStopFrames).c_str())) {
		requests.globalStopFrames = m_devGlobalStopFrames;
	}

	//【AL-3 10A3】一番近い敵を、隣のレイヤーへ飛ばす（押したら要求の印を立てるだけ。次の固定更新で飛ぶ）
	if (ImGui::Button("一番近い敵を奥へ飛ばす")) {
		requests.debugLaunchDirection = 1;
	}
	ImGui::SameLine();
	if (ImGui::Button("一番近い敵を手前へ飛ばす")) {
		requests.debugLaunchDirection = -1;
	}

	//【AL-3 10A1】スマッシュのクールダウンを0にする
	if (ImGui::Button("クールダウンを0にする")) {
		requests.resetSmashCooldown = true;
	}

	//【AL-6 13A1】必殺技のゲージを満タンにする（押したら要求の印を立てるだけ）
	ImGui::SameLine();
	if (ImGui::Button("ゲージを満タンにする")) {
		requests.fillOugiGauge = true;
	}

	//【AL-3 10A1】P2：演出のプレビュー再生
	DrawEffectPreview(requests);
}

void TuningEditorWindow::DrawEffectPreview(TuningWindowRequests& requests) {
	const std::vector<EffectDefinition>& table = GetEffectTable();
	if (table.empty()) {
		ImGui::TextDisabled("演出の表が空です");
		return;
	}

	//選んでいる番号を表の範囲に収める（表は起動後に変わらないが念のため）
	m_selectedEffectIndex = std::clamp(m_selectedEffectIndex, 0, static_cast<int>(table.size()) - 1);

	ImGui::TextUnformatted("[P2 演出のプレビュー]");

	//一覧（ID・名前）から選ぶ
	const EffectDefinition& selected = table[m_selectedEffectIndex];
	const std::string preview = std::format("{}：{}", selected.id, selected.name);
	ImGui::SetNextItemWidth(ENTRY_INPUT_WIDTH * 1.5f);
	if (ImGui::BeginCombo("##EffectPreviewCombo", preview.c_str())) {
		for (int i = 0; i < static_cast<int>(table.size()); ++i) {
			const std::string label = std::format("{}：{}", table[i].id, table[i].name);
			if (ImGui::Selectable(label.c_str(), i == m_selectedEffectIndex)) {
				m_selectedEffectIndex = i;
			}
		}
		ImGui::EndCombo();
	}

	//再生：プレイヤーの位置で再生したい要求を立てる
	ImGui::SameLine();
	if (ImGui::Button("再生（P2）")) {
		requests.playEffectID = selected.id;
	}
}

void TuningEditorWindow::DrawConfirmPopups(void) {
	TuningRegistry& registry = RootGameData::tuningRegistry;

	//ボタンで立てた印を見て、確認の小窓を開く（OpenPopup と BeginPopupModal は同じ名前・同じID階層で呼ぶ）
	if (m_requestReloadConfirm) {
		ImGui::OpenPopup("読み直しの確認");
		m_requestReloadConfirm = false;
	}
	if (m_requestResetAllConfirm) {
		ImGui::OpenPopup("全部既定へ戻す確認");
		m_requestResetAllConfirm = false;
	}

	//読み直しの確認
	if (ImGui::BeginPopupModal("読み直しの確認", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
		ImGui::TextUnformatted("変更を捨てて読み直しますか");
		if (ImGui::Button("はい")) {
			//中で全部既定へ戻してからCSVを読む
			TuningLoadResult result = registry.LoadCsv(TUNING_CSV_PATH);
			m_hasUnsavedChanges = false;
			ToastNotification::ShowSuccess(std::format("パラメータを読み直しました（反映{}行・飛ばした{}行）", result.appliedLines, result.skippedLines));
			ImGui::CloseCurrentPopup();
		}
		ImGui::SameLine();
		if (ImGui::Button("いいえ")) {
			ImGui::CloseCurrentPopup();
		}
		ImGui::EndPopup();
	}

	//全部既定へ戻す確認
	if (ImGui::BeginPopupModal("全部既定へ戻す確認", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
		ImGui::TextUnformatted("全部既定値へ戻しますか（ファイルは保存するまで変わりません）");
		if (ImGui::Button("はい")) {
			registry.ResetAll();
			m_hasUnsavedChanges = true; //ファイルとは違う状態になるので「未保存」にする
			ImGui::CloseCurrentPopup();
		}
		ImGui::SameLine();
		if (ImGui::Button("いいえ")) {
			ImGui::CloseCurrentPopup();
		}
		ImGui::EndPopup();
	}
}

//========================================
// 右側
//========================================
void TuningEditorWindow::DrawSelectedNode(const TuningWindowContext& context, TuningWindowRequests& requests) {
	//何も選んでいなければ案内だけ
	if (m_selectedNode < 0 || m_selectedNode >= static_cast<int>(m_nodes.size())) {
		ImGui::TextDisabled("左の木から選んでください");
		return;
	}

	//【AL-7 A2】選んでいる節が変わったら、プレビュー再生を最初から（止めた状態）にする
	if (m_previewNodeIndex != m_selectedNode) {
		m_previewNodeIndex = m_selectedNode;
		m_previewFrame = 0;
		m_isPreviewPlaying = false;
		m_previewTimeAccumulator = 0.0f;
	}

	//どこの節かを薄い色で出す
	const TreeNode& node = m_nodes[m_selectedNode];
	ImGui::TextDisabled("%s", node.pathText.c_str());

	//この節の項目（子の節の項目も見出しつきで並べる）
	DrawNodeEntries(m_selectedNode, false);

	//通常攻撃の段を選んでいる時だけ、P1・P3・P4を出す
	if (node.stepIndex >= 0 && node.charaIndex >= 0) {
		const ComboStepData* step = FindStepData(node.charaIndex, node.stepIndex);
		if (step != nullptr) {
			ImGui::Separator();
			//選んでいる段を今まさに実行中か（同じキャラ・通常攻撃・同じ段）
			const bool isRunning = context.isAttacking && context.executingKind == PlayerActionKind::NormalAttack &&
				context.currentCharaIndex == node.charaIndex && context.currentStepIndex == node.stepIndex;
			//【AL-7 A2】この段のアニメーションがあれば、P1に「コマ」の行とプレビューの位置の縦線を足す
			const AnimationClip* clip = FindAnimationClip(node.charaIndex, PlayerActionKind::NormalAttack, node.stepIndex);
			const int previewFrame = (clip != nullptr && !clip->frames.empty()) ? m_previewFrame : -1;
			DrawStepTimeline(*step, false, isRunning, context.currentStepFrameCount, 0, clip, previewFrame);
			DrawStepPreviewControls(node, context, requests);
			//【AL-7 A2】P1の下に「アニメーション」の欄
			DrawAnimationPanel(node, PlayerActionKind::NormalAttack, node.stepIndex, *step, false, isRunning, 0, context, requests);
		}
	}

	//【AL-3 10A1】スマッシュの節でも、P1・P3・P4を出す
	if (node.isSmash && node.charaIndex >= 0) {
		const ComboStepData* smashStep = FindSmashStepData(node.charaIndex);
		if (smashStep != nullptr) {
			ImGui::Separator();
			//スマッシュを今まさに実行中か（同じキャラ・スマッシュ）
			const bool isRunning = context.isAttacking && context.executingKind == PlayerActionKind::Smash &&
				context.currentCharaIndex == node.charaIndex;
			//【AL-7 A2】スマッシュのアニメーション（段番号は0）
			const AnimationClip* clip = FindAnimationClip(node.charaIndex, PlayerActionKind::Smash, 0);
			const int previewFrame = (clip != nullptr && !clip->frames.empty()) ? m_previewFrame : -1;
			DrawStepTimeline(*smashStep, true, isRunning, context.currentStepFrameCount, 0, clip, previewFrame);
			DrawSmashPreviewControls(node, context, requests);
			DrawAnimationPanel(node, PlayerActionKind::Smash, 0, *smashStep, true, isRunning, 0, context, requests);
		}
	}

	//【AL-5 11A1】チェイスの節でも、P1・P3・P4を出す
	if (node.isChase && node.charaIndex >= 0) {
		const ComboStepData* chaseStep = FindChaseStepData(node.charaIndex);
		if (chaseStep != nullptr) {
			ImGui::Separator();
			//チェイスを今まさに実行中か（同じキャラ・チェイス）。実行中は始めた時の移動フレーム数、それ以外は今の値で描く
			const bool isRunning = context.isAttacking && context.executingKind == PlayerActionKind::Chase &&
				context.currentCharaIndex == node.charaIndex;
			const int travelFrames = isRunning ? context.chaseTravelFrames : ResolveChaseTravelFramesForChara(node.charaIndex);
			//【AL-7 A2】チェイスのアニメーション（段番号は0。start は段の0フレーム目＝移動開始から数える）
			const AnimationClip* clip = FindAnimationClip(node.charaIndex, PlayerActionKind::Chase, 0);
			const int previewFrame = (clip != nullptr && !clip->frames.empty()) ? m_previewFrame : -1;
			DrawStepTimeline(*chaseStep, false, isRunning, context.currentStepFrameCount, travelFrames, clip, previewFrame);
			DrawChasePreviewControls(node, context, requests);
			DrawAnimationPanel(node, PlayerActionKind::Chase, 0, *chaseStep, false, isRunning, travelFrames, context, requests);
		}
	}
}

void TuningEditorWindow::DrawNodeEntries(int nodeIndex, bool showHeading) {
	const TreeNode& node = m_nodes[nodeIndex];

	//子の節は、どこの項目かが分かるよう見出しをつける
	if (showHeading) {
		ImGui::SeparatorText(node.pathText.c_str());
	}

	//この節に直接ぶら下がる項目
	for (size_t entryIndex : node.entryIndices) {
		DrawEntryRow(entryIndex);
	}

	//子の節の項目
	for (int childIndex : node.children) {
		DrawNodeEntries(childIndex, true);
	}
}

void TuningEditorWindow::DrawSearchResults(void) {
	const TuningRegistry& registry = RootGameData::tuningRegistry;

	//表示名またはキー名（パラメータ名）に一致した項目を、道筋つきで並べる
	int shownCount = 0;
	for (size_t i = 0; i < registry.GetEntryCount(); ++i) {
		const TuningEntry& entry = registry.GetEntry(i);
		if (!m_filter.PassFilter(entry.displayName.c_str()) && !m_filter.PassFilter(entry.paramName.c_str())) {
			continue;
		}

		//どこの項目かの道筋（薄い色）→ 項目の行
		ImGui::TextDisabled("%s", m_nodes[m_entryNodeIndex[i]].pathText.c_str());
		DrawEntryRow(i);
		shownCount++;
	}

	if (shownCount == 0) {
		ImGui::TextDisabled("一致する項目はありません");
	}
}

void TuningEditorWindow::DrawEntryRow(size_t entryIndex) {
	TuningRegistry& registry = RootGameData::tuningRegistry;
	const TuningEntry& entry = registry.GetEntry(entryIndex);

	//入力欄のIDは連結キーで区別する（同じ表示名が別の段にあっても混ざらない）
	ImGui::PushID(entry.keyString.c_str());

	//【AL-2 敵基盤1】上書きの印に従う値の行は、字下げして並べる
	//印が外れている間は薄く表示する（BeginDisabled と違い、編集はできる＝先に値を作っておける）
	const bool hasOverrideFlag = entry.overrideFlagIndex.has_value();
	bool isAlphaPushed = false;
	if (hasOverrideFlag) {
		ImGui::Indent();
		const TuningEntry& flagEntry = registry.GetEntry(*entry.overrideFlagIndex);
		if (!*flagEntry.pBool) {
			//ImGuiStyleVar_Alpha：この間に描く部品が全部薄くなる（今の不透明度の半分にする）
			ImGui::PushStyleVar(ImGuiStyleVar_Alpha, ImGui::GetStyle().Alpha * 0.5f);
			isAlphaPushed = true;
		}
	}

	//表示名
	ImGui::AlignTextToFramePadding();
	ImGui::TextUnformatted(entry.displayName.c_str());
	ImGui::SameLine(ENTRY_NAME_COLUMN_X);

	//文字の色：範囲の目安の外は赤、既定値から変えた値は黄（両方なら赤を優先）
	bool isOutOfRange = registry.IsOutOfRange(entryIndex);
	bool isChanged = registry.IsChanged(entryIndex);
	bool isColorPushed = false;
	if (isOutOfRange) {
		ImGui::PushStyleColor(ImGuiCol_Text, COLOR_OUT_OF_RANGE);
		isColorPushed = true;
	}
	else if (isChanged) {
		ImGui::PushStyleColor(ImGuiCol_Text, COLOR_CHANGED);
		isColorPushed = true;
	}

	//入力欄：float・intはドラッグ（Ctrl＋クリックで直接入力。直接入力では範囲の目安の外も入る）、boolはチェックボックス
	//ポインタを直接渡すので、元データがその場で書き換わる＝即時反映
	bool isEdited = false;
	ImGui::SetNextItemWidth(ENTRY_INPUT_WIDTH);
	switch (entry.type) {
	case TuningValueType::Float: {
		float speed = (std::max)((entry.sliderMax - entry.sliderMin) / 300.0f, 0.0001f);
		isEdited = ImGui::DragFloat("##value", entry.pFloat, speed, entry.sliderMin, entry.sliderMax, "%.3f");
		break;
	}
	case TuningValueType::Int: {
		float speed = (std::max)((entry.sliderMax - entry.sliderMin) / 200.0f, 0.05f);
		isEdited = ImGui::DragInt("##value", entry.pInt, speed,
			static_cast<int>(entry.sliderMin), static_cast<int>(entry.sliderMax));
		break;
	}
	case TuningValueType::Bool:
		isEdited = ImGui::Checkbox("##value", entry.pBool);
		break;
	}

	if (isColorPushed) {
		ImGui::PopStyleColor();
	}

	//入力欄にマウスを乗せると、キー名・既定値・範囲の目安を出す
	if (ImGui::IsItemHovered()) {
		std::string tooltip = std::format("キー：{}\n既定値：{}", entry.keyString, registry.FormatDefaultValue(entryIndex));
		if (entry.type != TuningValueType::Bool) {
			tooltip += std::format("\n範囲の目安：{}〜{}", entry.sliderMin, entry.sliderMax);
		}
		//【AL-2 敵基盤1】上書きの組：上書きしない時に何を使うかを出す（印の行・従う値の行の両方）
		if (entry.isOverrideFlag) {
			tooltip += std::format("\n上書きしない時は共通値（{}）を使う", entry.overrideCommonNote);
		}
		else if (hasOverrideFlag) {
			const TuningEntry& flagEntry = registry.GetEntry(*entry.overrideFlagIndex);
			tooltip += std::format("\n「{}」がオフの時は、この値ではなく共通値（{}）を使う",
				flagEntry.displayName, flagEntry.overrideCommonNote);
		}
		ImGui::SetTooltip("%s", tooltip.c_str());
	}

	//単位（無ければ出さない）
	if (!entry.unit.empty()) {
		ImGui::SameLine();
		ImGui::TextUnformatted(entry.unit.c_str());
	}

	//値が変わった瞬間に「未保存の変更あり」にする
	if (isEdited) {
		m_hasUnsavedChanges = true;
	}

	//変えていれば、個別に既定値へ戻すボタン「戻」を出す
	if (registry.IsChanged(entryIndex)) {
		ImGui::SameLine();
		if (ImGui::SmallButton("戻")) {
			registry.ResetToDefault(entryIndex);
			m_hasUnsavedChanges = true;
		}
	}

	//【AL-2 敵基盤1】薄い表示・字下げを、入れた順の逆に戻す
	if (isAlphaPushed) {
		ImGui::PopStyleVar();
	}
	if (hasOverrideFlag) {
		ImGui::Unindent();
	}

	ImGui::PopID();
}

//========================================
// P1・P3・P4
//========================================
void TuningEditorWindow::DrawStepTimeline(const ComboStepData& stepData, bool isSmash, bool isRunning, int runningFrameCount, int chaseTravelFrames,
	const AnimationClip* clip, int previewFrame) {
	//【AL-3 10A1】段のデータは呼ぶ側が引いて渡す（通常攻撃の段・スマッシュの段の両方）。下の処理は今まで通りポインタで読む
	const ComboStepData* step = &stepData;

	//【AL-5 11A1】チェイスの段か（移動フレーム数が渡された時）。チェイスは補正後のタイミング（ゲームと同じ関数）で描く
	const bool isChase = (chaseTravelFrames > 0);

	ImGui::TextUnformatted(isChase ? "[P1 タイムライン：チェイス]" : (isSmash ? "[P1 タイムライン：スマッシュ]" : "[P1 タイムライン]"));

	//【AL-7 A2】段の長さ・判定フレーム・判定が出るフレームの一覧・受付開始は、プレビュー再生と共通の関数で求める（中身は今まで通り）
	const StepTimelineInfo info = MakeStepTimelineInfo(*step, isSmash, chaseTravelFrames);
	const int hitStartFrame = info.hitStartFrame;
	const int duration = info.duration;
	const std::vector<int>& hitFrames = info.hitFrames;

	//【AL-3】ヒットストップの帯：判定フレームから hitStopFrames の長さ
	const int hitStopStartFrame = hitStartFrame;
	const int hitStopEndFrame = hitStopStartFrame + step->hitStopFrames - 1; //0Fなら開始より手前になり、描かれない

	//横軸はフレーム。幅は「段の長さ」「受付終了」「ヒットストップの終わり」の一番大きい方＋1フレーム分（0F〜一番大きい方F のマス）
	const int totalCells = (std::max)((std::max)((std::max)(duration, step->cancelWindowEndFrame), hitStopEndFrame) + 1, 1);

	//【AL-7 A2】段の長さより後ろにあるコマ（段の外）の数。あれば帯の右端の外に「（段の外）」の印を出す場所を空ける
	int outsideFrameCount = 0;
	if (clip != nullptr) {
		for (const AnimationFrame& frame : clip->frames) {
			if (frame.start > duration) {
				outsideFrameCount++;
			}
		}
	}
	const char* OUTSIDE_MARK_TEXT = "（段の外）";
	const float outsideMarkWidth = (outsideFrameCount > 0) ? ImGui::CalcTextSize(OUTSIDE_MARK_TEXT).x + 6.0f : 0.0f;

	//描き始めの位置・使える幅・1フレームの幅
	ImDrawList* drawList = ImGui::GetWindowDrawList();
	const ImVec2 origin = ImGui::GetCursorScreenPos();
	//【AL-3】行の名前の列の幅：一番長い名前（「ヒットストップ」）が収まる幅にする（48pxでは帯に重なるため）
	const float labelWidth = (std::max)(48.0f, ImGui::CalcTextSize("ヒットストップ").x + 8.0f);
	//【AL-7 A2】「（段の外）」の印の分だけ帯を短くする
	const float barWidth = (std::max)(ImGui::GetContentRegionAvail().x - labelWidth - outsideMarkWidth, 50.0f);
	const float cellWidth = barWidth / static_cast<float>(totalCells);
	const float rowHeight = ImGui::GetTextLineHeight();
	const float rowGap = 4.0f;
	const float barLeft = origin.x + labelWidth;

	//行の上端のY座標
	auto rowTop = [&](int row) { return origin.y + static_cast<float>(row) * (rowHeight + rowGap); };

	//指定した行の、from〜to（両端を含む）のマスを塗る（帯の外ははみ出させない）
	auto fillCells = [&](int row, int from, int to, ImU32 color) {
		from = (std::max)(from, 0);
		to = (std::min)(to, totalCells - 1);
		if (from > to) {
			return;
		}
		float y = rowTop(row);
		drawList->AddRectFilled(
			ImVec2(barLeft + cellWidth * static_cast<float>(from), y),
			ImVec2(barLeft + cellWidth * static_cast<float>(to + 1), y + rowHeight),
			color);
	};

	//行の名前と下地
	//【AL-1 14A2】「踏み込み」の行を足した
	//【AL-3】「ヒットストップ」の行を足した（判定開始フレームの帯は10A1で足す）
	//【AL-5 11A1】チェイスの時だけ「移動」の行を足す
	//【AL-7 A2】アニメーションがある時は「コマ」の行を一番下に足す（行の名前を並べて持ち、行の数はその数にした）
	std::vector<const char*> rowLabels = { "全体", "判定", "受付", "踏み込み", "ヒットストップ" };
	if (isChase) {
		rowLabels.push_back("移動"); //5行目（今まで通り）
	}
	const int frameRow = (clip != nullptr) ? static_cast<int>(rowLabels.size()) : -1; //「コマ」の行の番号（無ければ -1）
	if (clip != nullptr) {
		rowLabels.push_back("コマ");
	}
	const int rowCount = static_cast<int>(rowLabels.size());
	for (int row = 0; row < rowCount; ++row) {
		drawList->AddText(ImVec2(origin.x, rowTop(row)), IM_COL32(220, 220, 220, 255), rowLabels[row]);
		drawList->AddRectFilled(ImVec2(barLeft, rowTop(row)), ImVec2(barLeft + barWidth, rowTop(row) + rowHeight), IM_COL32(45, 45, 50, 255));
	}

	//全体：0 〜 段の長さ
	fillCells(0, 0, duration, IM_COL32(110, 150, 220, 255));

	//判定：判定が出るフレームに1フレーム幅の四角（段の長さを過ぎた分は実際には出ないので描かない）
	for (int frame : hitFrames) {
		if (frame <= duration) {
			fillCells(1, frame, frame, IM_COL32(230, 80, 80, 255));
		}
	}

	//受付：受付開始 〜 受付終了
	//【AL-3 10A1】スマッシュ・【AL-5 11A1】チェイスは補正後の受付開始（MakeStepTimelineInfo() で求めた値）
	fillCells(2, info.cancelStartFrame, step->cancelWindowEndFrame, IM_COL32(90, 200, 120, 255));

	//【AL-1 14A2】踏み込み：0 〜 段の長さ−1（踏み込み距離が0でない時だけ）
	//段の長さが0以下なら1として扱う（PlayerActor::ApplyAttackStepIn() と同じ補正）
	if (step->attackMoveDistance != 0.0f) {
		const int usedDuration = (duration <= 0) ? 1 : duration;
		fillCells(3, 0, usedDuration - 1, IM_COL32(220, 170, 60, 255));
	}

	//【AL-3】ヒットストップ：判定フレームから hitStopFrames の長さ（0なら描かない）
	//※実際には止まっている間、段の経過は進まない。ここは「どのくらい止まるか」の長さの目安
	if (step->hitStopFrames > 0) {
		fillCells(4, hitStopStartFrame, hitStopEndFrame, IM_COL32(190, 110, 220, 255));
	}

	//【AL-5 11A1】移動（チェイスだけ）：0 〜 移動フレーム数−1（この間は消えて移動している。移動フレーム数のフレームで着く）
	if (isChase) {
		fillCells(5, 0, chaseTravelFrames - 1, IM_COL32(120, 200, 230, 255));
	}

	//【AL-7 A2】コマ：コマの切り替わりごとに区切り、区切りの中にコマの番号を書く
	//★各フレームのコマは、ゲームの描画と同じ SelectAnimationFrame() で選ぶ★（帯で見た通りにゲームで描かれる）
	//段の長さ（duration）までを描く。段の長さより後ろにある start は、帯の右端の外に「（段の外）」の印だけ出す
	if (clip != nullptr && !clip->frames.empty()) {
		const int cellCount = clip->sheet.splitX * clip->sheet.splitY;
		const int lastFrame = (std::min)(duration, totalCells - 1);
		int segmentStart = 0;   //今の区切りの始まりのフレーム
		int segmentIndex = 0;   //何番目の区切りか（色を交互にするため）
		const AnimationFrame* segmentFrame = SelectAnimationFrame(*clip, 0); //今の区切りのコマ
		for (int frame = 1; frame <= lastFrame + 1; ++frame) {
			//次のフレームのコマ（最後の1つ先は「区切りの終わり」として nullptr 扱い）
			const AnimationFrame* nextFrame = (frame <= lastFrame) ? SelectAnimationFrame(*clip, frame) : nullptr;
			if (nextFrame == segmentFrame) {
				continue; //同じコマが続いている
			}
			//区切り1つ分を塗る（交互の2色。コマの番号が範囲外なら赤）
			const bool isCellOutOfRange = (segmentFrame->cell < 0 || segmentFrame->cell >= cellCount);
			const ImU32 color = isCellOutOfRange ? IM_COL32(200, 60, 60, 255)
				: ((segmentIndex % 2 == 0) ? IM_COL32(150, 130, 200, 255) : IM_COL32(110, 95, 160, 255));
			fillCells(frameRow, segmentStart, frame - 1, color);

			//区切りの中にコマの番号を書く（幅に収まる時だけ）
			const std::string cellText = std::to_string(segmentFrame->cell);
			const float segmentLeft = barLeft + cellWidth * static_cast<float>(segmentStart);
			const float segmentWidth = cellWidth * static_cast<float>(frame - segmentStart);
			const float textWidth = ImGui::CalcTextSize(cellText.c_str()).x;
			if (textWidth + 2.0f <= segmentWidth) {
				drawList->AddText(ImVec2(segmentLeft + (segmentWidth - textWidth) * 0.5f, rowTop(frameRow)),
					IM_COL32(255, 255, 255, 255), cellText.c_str());
			}

			//次の区切りへ
			segmentStart = frame;
			segmentFrame = nextFrame;
			segmentIndex++;
		}

		//段の外のコマがあれば、帯の右端の外に印を出す
		if (outsideFrameCount > 0) {
			drawList->AddText(ImVec2(barLeft + barWidth + 4.0f, rowTop(frameRow)), IM_COL32(240, 200, 90, 255), OUTSIDE_MARK_TEXT);
		}
	}

	//選んでいる段を今まさに実行中なら、今の経過フレームに縦線を引く（実行中かは呼ぶ側が決めて渡す）
	//【AL-7 A2】「コマ」の行がある時は、その行にも通る（一番下の行まで引くため）
	if (isRunning) {
		float x = barLeft + cellWidth * (static_cast<float>(runningFrameCount) + 0.5f);
		drawList->AddLine(ImVec2(x, origin.y), ImVec2(x, rowTop(rowCount - 1) + rowHeight), IM_COL32(255, 255, 255, 255), 2.0f);
	}

	//【AL-7 A2】プレビュー再生の位置に、別の色（黄）の縦線を引く
	if (previewFrame >= 0 && previewFrame < totalCells) {
		float x = barLeft + cellWidth * (static_cast<float>(previewFrame) + 0.5f);
		drawList->AddLine(ImVec2(x, origin.y), ImVec2(x, rowTop(rowCount - 1) + rowHeight), IM_COL32(255, 220, 60, 255), 2.0f);
	}

	//描画リストで描いた分は「場所を取った」ことにならないので、同じ大きさの見えない部品で場所を取る
	ImGui::Dummy(ImVec2(labelWidth + barWidth + outsideMarkWidth, rowTop(rowCount) - origin.y));
	ImGui::TextDisabled("横軸：フレーム（0〜%dF）", totalCells - 1);
}

void TuningEditorWindow::DrawStepPreviewControls(const TreeNode& node, const TuningWindowContext& context, TuningWindowRequests& requests) {
	//P3・P4は、今操作しているキャラの段の時だけ使える（別のキャラの段を今のキャラで出すことはできないため）
	const bool isCurrentChara = (node.charaIndex == context.currentCharaIndex);
	if (!isCurrentChara) {
		ImGui::TextDisabled("今のキャラの段ではないため、実行・判定の表示は使えません");
	}

	//P3：この段を実行（攻撃中は押せない＝普通の入力で攻撃を「始める」時と同じ条件）
	ImGui::BeginDisabled(context.isAttacking || !isCurrentChara);
	if (ImGui::Button("この段を実行（P3）")) {
		requests.executeStep = node.stepIndex;
	}
	ImGui::EndDisabled();

	//P4：判定を常に表示
	ImGui::SameLine();
	ImGui::Checkbox("判定を常に表示（P4）", &m_isHitboxPreviewEnabled);
	if (m_isHitboxPreviewEnabled && isCurrentChara) {
		requests.previewStep = node.stepIndex;
	}
}

void TuningEditorWindow::DrawSmashPreviewControls(const TreeNode& node, const TuningWindowContext& context, TuningWindowRequests& requests) {
	//P3・P4は、今操作しているキャラのスマッシュの時だけ使える
	const bool isCurrentChara = (node.charaIndex == context.currentCharaIndex);
	if (!isCurrentChara) {
		ImGui::TextDisabled("今のキャラのスマッシュではないため、実行・判定の表示は使えません");
	}

	//P3：この技を実行（出せる条件は普通の入力と同じ：何もしていない・クールダウンが明けている）
	const bool isCoolingDown = (context.smashCooldownRemainingSeconds > 0.0f);
	ImGui::BeginDisabled(context.isAttacking || isCoolingDown || !isCurrentChara);
	if (ImGui::Button("この技を実行（P3）")) {
		requests.executeSmash = true;
	}
	ImGui::EndDisabled();

	//P4：判定を常に表示（通常攻撃の段と同じチェックを共有する）
	ImGui::SameLine();
	ImGui::Checkbox("判定を常に表示（P4）", &m_isHitboxPreviewEnabled);
	if (m_isHitboxPreviewEnabled && isCurrentChara) {
		requests.previewSmash = true;
	}

	//クールダウン中は残りを出す（押せない理由が分かるように）
	if (isCoolingDown) {
		ImGui::TextDisabled("クールダウン残り %.1f 秒", context.smashCooldownRemainingSeconds);
	}
}

void TuningEditorWindow::DrawChasePreviewControls(const TreeNode& node, const TuningWindowContext& context, TuningWindowRequests& requests) {
	//P3・P4は、今操作しているキャラのチェイスの時だけ使える
	const bool isCurrentChara = (node.charaIndex == context.currentCharaIndex);
	if (!isCurrentChara) {
		ImGui::TextDisabled("今のキャラのチェイスではないため、実行・判定の表示は使えません");
	}

	//P3：この技を実行（候補がいて、今チェイスを出せる時だけ。押した瞬間の処理は本番と同じ）
	ImGui::BeginDisabled(!context.hasChaseCandidate || !isCurrentChara);
	if (ImGui::Button("この技を実行（P3）###ChaseExecute")) {
		requests.executeChase = true;
	}
	ImGui::EndDisabled();

	//P4：判定を常に表示（通常攻撃の段・スマッシュと同じチェックを共有する）
	ImGui::SameLine();
	ImGui::Checkbox("判定を常に表示（P4）", &m_isHitboxPreviewEnabled);
	if (m_isHitboxPreviewEnabled && isCurrentChara) {
		requests.previewChase = true;
	}

	//候補がいない時は理由を出す
	if (!context.hasChaseCandidate) {
		ImGui::TextDisabled("飛んでいる敵（候補）がいない・今は出せないため、実行できません");
	}
}

//========================================
// 【AL-7 A2】アニメーション（P1の下の欄）
//========================================
void TuningEditorWindow::DrawAnimationPanel(const TreeNode& node, PlayerActionKind kind, int step, const ComboStepData& stepData, bool isSmash,
	bool isRunning, int chaseTravelFrames, const TuningWindowContext& context, TuningWindowRequests& requests) {
	ImGui::SeparatorText("アニメーション");

	//入力欄・ボタンのIDは「段の連結キー（節の道筋）＋行番号」で区別する（別の段の欄と混ざらない）
	ImGui::PushID(node.pathText.c_str());

	//編集するのは「今操作しているキャラ」のアニメーションだけ（P3・P4と同じ）
	const bool isCurrentChara = (node.charaIndex == context.currentCharaIndex);

	//この段のアニメーション（描く時と同じく、毎回表を引く）
	AnimationClip* clip = FindAnimationClip(node.charaIndex, kind, step);
	if (clip == nullptr) {
		//アニメーションが無い段（A2では作らない。ファイルに書いて「読み直し」する）
		ImGui::TextDisabled("アニメーションがありません。ファイルに書いて『読み直し』してください");
		ImGui::TextDisabled("ファイル：%s", MakeAnimationFilePath(GetCharaKeyName(static_cast<Character::CharactersID>(node.charaIndex))).c_str());
	}
	else {
		//シートのパス・分割数（A2では変えない。変える時はファイルを手で書き換えて「読み直し」）
		ImGui::TextDisabled("シート：%s（横%d×縦%d）", clip->sheet.imagePath.c_str(), clip->sheet.splitX, clip->sheet.splitY);

		//プレビュー再生（違うキャラの段でも見られる）
		const StepTimelineInfo info = MakeStepTimelineInfo(stepData, isSmash, chaseTravelFrames);
		DrawAnimationPreview(*clip, info.duration, info.hitFrames, chaseTravelFrames);

		//コマの列の編集（今のキャラの段の時だけ）
		if (isCurrentChara) {
			DrawAnimationFrameEditor(*clip, node.charaIndex, isRunning, context);
		}
		else {
			ImGui::TextDisabled("今のキャラの段ではないため、コマの編集はできません（プレビュー再生は使えます）");
		}
	}

	//保存・読み直し（今のキャラの分だけ。アニメーションが無い段でも、ファイルに書いた後の「読み直し」に使う）
	//★clip はこの後で使わない（読み直すと表の中身が作り直され、ポインタが古い場所を指すため）★
	if (isCurrentChara) {
		DrawAnimationFileButtons(node.charaIndex, requests);
	}

	ImGui::PopID();
}

void TuningEditorWindow::DrawAnimationPreview(const AnimationClip& clip, int duration, const std::vector<int>& hitFrames, int chaseTravelFrames) {
	ImGui::TextUnformatted("[プレビュー再生]");
	ImGui::SameLine();
	ImGui::TextDisabled("（窓の中だけで再生。ゲームの描画・時計には効かない）");

	//プレビューの範囲：0F 〜 段の長さ（P1の「全体」の帯と同じ範囲）
	const int lastFrame = (std::max)(duration, 0);
	m_previewFrame = std::clamp(m_previewFrame, 0, lastFrame);

	//----- 位置を進める（1F＝1/60秒。速さを掛ける） -----
	if (m_isPreviewPlaying) {
		//窓が止まっていた後などに一度に大きく進まないよう、1回に足す時間は0.25秒までにする
		m_previewTimeAccumulator += (std::min)(ImGui::GetIO().DeltaTime, 0.25f) * PREVIEW_SPEEDS[m_previewSpeedIndex];
		while (m_previewTimeAccumulator >= PREVIEW_FRAME_SECONDS) {
			m_previewTimeAccumulator -= PREVIEW_FRAME_SECONDS;
			if (m_previewFrame < lastFrame) {
				m_previewFrame++;
			}
			else if (m_isPreviewLooping) {
				m_previewFrame = 0; //最後まで来たら最初へ（繰り返し）
			}
			else {
				//繰り返さない時は、最後で止める
				m_isPreviewPlaying = false;
				m_previewTimeAccumulator = 0.0f;
				break;
			}
		}
	}

	//----- 操作の行 -----
	//再生・停止の切り替え（### 以降でIDを固定し、文字が変わっても同じボタンにする）
	if (ImGui::Button(m_isPreviewPlaying ? "停止###AnimPreviewPlay" : "再生###AnimPreviewPlay")) {
		//繰り返さない設定で最後に止まっている時は、最初から再生し直す
		if (!m_isPreviewPlaying && !m_isPreviewLooping && m_previewFrame >= lastFrame) {
			m_previewFrame = 0;
		}
		m_isPreviewPlaying = !m_isPreviewPlaying;
		m_previewTimeAccumulator = 0.0f;
	}
	ImGui::SameLine();
	ImGui::Checkbox("繰り返し", &m_isPreviewLooping);
	ImGui::SameLine();
	ImGui::SetNextItemWidth(90.0f);
	//Combo の選択肢は「\0」で区切って並べる（並べた文字列リテラルは1つにつながる）
	ImGui::Combo("速さ", &m_previewSpeedIndex, "1倍\0" "1/2倍\0" "1/4倍\0");
	ImGui::SameLine();
	ImGui::Checkbox("左向きで見る", &m_isPreviewFacingLeft);

	//位置のつまみ（動かしたら再生を止める＝その位置で見る）
	ImGui::SetNextItemWidth(ENTRY_INPUT_WIDTH * 2.0f);
	if (ImGui::SliderInt("位置##AnimPreviewFrame", &m_previewFrame, 0, lastFrame, "%dF")) {
		m_isPreviewPlaying = false;
	}

	//----- 今の位置の情報 -----
	//★コマはゲームの描画と同じ SelectAnimationFrame() で選ぶ★
	const AnimationFrame* frame = SelectAnimationFrame(clip, m_previewFrame);
	const bool isHitFrame = std::find(hitFrames.begin(), hitFrames.end(), m_previewFrame) != hitFrames.end();
	//チェイスの移動中（段の0フレーム目〜移動フレーム数の手前）は、ゲームではプレイヤーを描かない
	const bool isTraveling = (chaseTravelFrames > 0 && m_previewFrame < chaseTravelFrames);
	if (frame != nullptr) {
		ImGui::Text("経過 %dF / %dF　コマ %d", m_previewFrame, lastFrame, frame->cell);
	}
	else {
		ImGui::Text("経過 %dF / %dF　コマ なし", m_previewFrame, lastFrame);
	}
	if (isHitFrame) {
		ImGui::SameLine();
		ImGui::TextColored(COLOR_OUT_OF_RANGE, "判定");
	}

	//----- 絵の枠 -----
	ImDrawList* drawList = ImGui::GetWindowDrawList();
	const ImVec2 boxMin = ImGui::GetCursorScreenPos();
	const ImVec2 boxMax(boxMin.x + PREVIEW_BOX_SIZE, boxMin.y + PREVIEW_BOX_SIZE);
	drawList->AddRectFilled(boxMin, boxMax, IM_COL32(45, 45, 50, 255)); //下地（透明な所が分かるように）
	drawList->AddRect(boxMin, boxMax, IM_COL32(90, 90, 100, 255));      //枠線

	//枠の中に文字を1行出す（絵を出せない時の理由）
	auto drawBoxMessage = [&](const char* message) {
		drawList->AddText(ImVec2(boxMin.x + 6.0f, boxMin.y + 6.0f), IM_COL32(200, 200, 200, 255), message);
	};

	if (isTraveling) {
		drawBoxMessage("（移動中：見えない）");
	}
	else if (frame == nullptr) {
		drawBoxMessage("（コマがありません）");
	}
	else {
		int sheetWidth = 0;
		int sheetHeight = 0;
		ID3D11ShaderResourceView* srv = GetPreviewTexture(clip.sheet.imagePath, sheetWidth, sheetHeight);
		if (srv == nullptr) {
			drawBoxMessage("（シートが読めません）");
		}
		else {
			//コマの番号の補正はゲームの描画と同じ（範囲外・負は0）
			const int splitX = clip.sheet.splitX;
			const int splitY = clip.sheet.splitY;
			const int cell = ResolveAnimationCell(frame->cell, splitX * splitY);

			//コマの列・行から、シートの中のコマの範囲（UV：0〜1の割合）を求める
			const int column = cell % splitX;
			const int row = cell / splitX;
			ImVec2 uv0(static_cast<float>(column) / splitX, static_cast<float>(row) / splitY);
			ImVec2 uv1(static_cast<float>(column + 1) / splitX, static_cast<float>(row + 1) / splitY);
			//左向きで見る時は、左右の端を入れ替えて反転する（ゲームと同じく、シートは右向きだけを描く約束）
			if (m_isPreviewFacingLeft) {
				std::swap(uv0.x, uv1.x);
			}

			//コマのピクセルの大きさ × 倍率（ゲームと同じ）。枠より大きければ、縦横の比を保って枠に収まるよう縮める
			const float cellWidth = static_cast<float>(sheetWidth) / splitX * clip.drawScale;
			const float cellHeight = static_cast<float>(sheetHeight) / splitY * clip.drawScale;
			const float fitScale = (std::min)({ 1.0f, PREVIEW_BOX_SIZE / (std::max)(cellWidth, 1.0f), PREVIEW_BOX_SIZE / (std::max)(cellHeight, 1.0f) });
			const ImVec2 imageSize(cellWidth * fitScale, cellHeight * fitScale);

			//枠の真ん中に出す
			const ImVec2 imageMin(boxMin.x + (PREVIEW_BOX_SIZE - imageSize.x) * 0.5f, boxMin.y + (PREVIEW_BOX_SIZE - imageSize.y) * 0.5f);
			const ImVec2 imageMax(imageMin.x + imageSize.x, imageMin.y + imageSize.y);
			//画像の指定はSRVのポインタを整数にして渡す（このプロジェクトのImGuiのDirectX11版の約束。sceneEditor の ImGui::Image() と同じ）
			drawList->AddImage((ImTextureID)(intptr_t)srv, imageMin, imageMax, uv0, uv1);

			//範囲外のコマは理由を出す
			if (cell != frame->cell) {
				drawBoxMessage("cell が範囲外（0で表示）");
			}
		}
	}

	//描画リストで描いた分は場所を取らないので、枠の大きさの見えない部品で場所を取る
	ImGui::Dummy(ImVec2(PREVIEW_BOX_SIZE, PREVIEW_BOX_SIZE));
}

void TuningEditorWindow::DrawAnimationFrameEditor(AnimationClip& clip, int charaIndex, bool isRunning, const TuningWindowContext& context) {
	ImGui::TextUnformatted("[コマの列]");

	const int cellCount = clip.sheet.splitX * clip.sheet.splitY; //コマの番号の範囲（0〜cellCount−1）
	int removeIndex = -1;      //消すボタンが押された行（ループが終わってから消す）
	bool needSort = false;     //開始フレームの編集が終わったので並べ直す
	bool isEdited = false;     //何か変えた（未保存の印を付ける）

	//----- 一覧（開始フレーム・コマの番号・消すボタン） -----
	for (int i = 0; i < static_cast<int>(clip.frames.size()); ++i) {
		AnimationFrame& frame = clip.frames[static_cast<size_t>(i)];
		ImGui::PushID(i); //行番号でIDを区別する

		//開始フレーム（0以上。AlwaysClamp：直接入力でも範囲の外に出さない）
		ImGui::AlignTextToFramePadding();
		ImGui::TextUnformatted("開始");
		ImGui::SameLine();
		ImGui::SetNextItemWidth(80.0f);
		if (ImGui::DragInt("##start", &frame.start, 0.2f, 0, 9999, "%dF", ImGuiSliderFlags_AlwaysClamp)) {
			isEdited = true;
		}
		//★ドラッグの最中に並べ直すと、行の順番が入れ替わって、つかんでいる行が別の行になる★
		//ドラッグ・直接入力が終わった時（IsItemDeactivatedAfterEdit）に並べ直す
		if (ImGui::IsItemDeactivatedAfterEdit()) {
			needSort = true;
		}

		//コマの番号（0〜分割数−1。直接入力で範囲の外も入る＝赤で警告）
		ImGui::SameLine();
		ImGui::TextUnformatted("コマ");
		ImGui::SameLine();
		const bool isCellOutOfRange = (frame.cell < 0 || frame.cell >= cellCount);
		if (isCellOutOfRange) {
			ImGui::PushStyleColor(ImGuiCol_Text, COLOR_OUT_OF_RANGE);
		}
		ImGui::SetNextItemWidth(80.0f);
		if (ImGui::DragInt("##cell", &frame.cell, 0.1f, 0, cellCount - 1)) {
			isEdited = true;
			frame.invalidCellLogged = false; //番号を変えたので、また範囲外になったらログを出す
		}
		if (isCellOutOfRange) {
			ImGui::PopStyleColor();
			ImGui::SameLine();
			ImGui::TextColored(COLOR_OUT_OF_RANGE, "範囲外（0〜%d）", cellCount - 1);
		}

		//消すボタン（押された行を覚えておく。★ループの中で消すと、後ろの行の番号がずれる★）
		ImGui::SameLine();
		if (ImGui::SmallButton("消す")) {
			removeIndex = i;
		}

		ImGui::PopID();
	}

	//ループが終わってから消す
	if (removeIndex >= 0) {
		clip.frames.erase(clip.frames.begin() + removeIndex);
		isEdited = true;
	}
	//開始フレームの編集が終わったら並べ直す（描く時の選び方は、並んでいることを前提にしている）
	if (needSort) {
		SortAnimationFrames(clip.frames);
	}

	//----- 今のフレームに足す -----
	//実行中ならゲームの経過フレーム、実行中でなければプレビュー再生の位置。その位置に既にコマがあれば、最後の開始フレーム＋1
	int addStart = isRunning ? context.currentStepFrameCount : m_previewFrame;
	const bool isStartTaken = std::any_of(clip.frames.begin(), clip.frames.end(),
		[addStart](const AnimationFrame& frame) { return frame.start == addStart; });
	if (isStartTaken) {
		addStart = clip.frames.back().start + 1; //並んでいるので、最後が一番大きい start
	}
	//コマの番号は「足す位置で今出ているコマ」＋1（コマが無ければ0）
	const AnimationFrame* shownFrame = SelectAnimationFrame(clip, addStart);
	const int addCell = (shownFrame != nullptr) ? shownFrame->cell + 1 : 0;
	if (ImGui::Button(std::format("今のフレームに足す（{}F・コマ{}）###AnimAddFrame", addStart, addCell).c_str())) {
		//指示付き初期化子（.start = …）：構造体の項目を名前で指定して作る書き方（C++20）。書かなかった項目は既定値のまま
		clip.frames.push_back(AnimationFrame{ .start = addStart, .cell = addCell });
		SortAnimationFrames(clip.frames);
		isEdited = true;
	}
	ImGui::SameLine();
	ImGui::TextDisabled(isRunning ? "（実行中の経過フレーム）" : "（プレビューの位置）");

	//----- 倍率・足元のずれ -----
	ImGui::SetNextItemWidth(ENTRY_INPUT_WIDTH);
	if (ImGui::DragFloat("倍率（drawScale）", &clip.drawScale, 0.01f, 0.01f, 10.0f, "%.2f", ImGuiSliderFlags_AlwaysClamp)) {
		isEdited = true;
	}
	ImGui::SetNextItemWidth(ENTRY_INPUT_WIDTH);
	if (ImGui::DragFloat("足元のずれ（footOffsetY）", &clip.footOffsetY, 0.5f, -500.0f, 500.0f, "%.1f px")) {
		isEdited = true;
	}

	//変えたら「アニメーションの未保存」の印（Act17のCSVの未保存とは別）
	//★表を直接書き換えているので、ゲームの描画にはその場で効く（描く時に毎回表を引くため）★
	if (isEdited) {
		SetAnimationUnsaved(charaIndex, true);
	}
}

void TuningEditorWindow::DrawAnimationFileButtons(int charaIndex, TuningWindowRequests& requests) {
	const char* charaName = GetCharaKeyName(static_cast<Character::CharactersID>(charaIndex));
	const std::string path = MakeAnimationFilePath(charaName);

	//読み直しの中身（確認なし・確認ありの両方から使う）
	auto reloadAnimation = [&]() {
		//ファイルを読み直す（無い・壊れている時は空＝アニメーション無しになる。ログは読む関数が出す）
		const bool isLoaded = LoadAnimationSet(path, RootGameData::animationSets[static_cast<size_t>(charaIndex)]);
		SetAnimationUnsaved(charaIndex, false);
		//プレイヤーのシートも読み直す（シートのパスを変えた時のため）。実際に読むのは sceneMainGame → StageData → PlayableCharacter
		requests.reloadAnimationSheets = true;
		//プレビューの画像も読み直す（★次のフレームの頭で後始末する★）
		m_requestPreviewTextureRelease = true;
		if (isLoaded) {
			ToastNotification::ShowSuccess(std::format("アニメーションを読み直しました（{}件）",
				RootGameData::animationSets[static_cast<size_t>(charaIndex)].clips.size()));
		}
		else {
			ToastNotification::ShowFailure("アニメーションのファイルが読めませんでした（アニメーション無し）。ログを見てください");
		}
	};

	//保存：今のキャラのアニメーションをファイルへ書く。成功したら未保存の印を消す（確認なし）
	if (ImGui::Button("アニメーションを保存")) {
		if (SaveAnimationSet(path, RootGameData::animationSets[static_cast<size_t>(charaIndex)])) {
			SetAnimationUnsaved(charaIndex, false);
			ToastNotification::ShowSuccess(std::format("アニメーションを保存しました（{}）", charaName));
		}
		else {
			ToastNotification::ShowFailure("アニメーションの保存に失敗しました");
		}
	}

	//読み直し：未保存がある時だけ確認を出す
	ImGui::SameLine();
	if (ImGui::Button("アニメーションを読み直し")) {
		if (IsAnimationUnsaved(charaIndex)) {
			m_requestAnimationReloadConfirm = true;
		}
		else {
			reloadAnimation();
		}
	}

	//今のキャラに未保存がある時は印を出す
	if (IsAnimationUnsaved(charaIndex)) {
		ImGui::SameLine();
		ImGui::TextColored(COLOR_CHANGED, "（アニメーション未保存）");
	}

	//他のキャラに未保存が残っていれば、名前を出す（保存・読み直しは今のキャラの分だけのため）
	std::string otherUnsavedNames;
	for (int i = 0; i < Character::RandomCharaID; ++i) {
		if (i != charaIndex && IsAnimationUnsaved(i)) {
			otherUnsavedNames += std::string(otherUnsavedNames.empty() ? "" : "・") + GetCharaKeyName(static_cast<Character::CharactersID>(i));
		}
	}
	if (!otherUnsavedNames.empty()) {
		ImGui::TextColored(COLOR_CHANGED, "他のキャラに未保存のアニメーションがあります：%s", otherUnsavedNames.c_str());
	}

	//読み直しの確認の小窓（OpenPopup と BeginPopupModal は同じ名前・同じID階層で呼ぶ）
	if (m_requestAnimationReloadConfirm) {
		ImGui::OpenPopup("アニメーションの読み直しの確認");
		m_requestAnimationReloadConfirm = false;
	}
	if (ImGui::BeginPopupModal("アニメーションの読み直しの確認", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
		ImGui::TextUnformatted("変更を捨てて読み直しますか");
		if (ImGui::Button("はい")) {
			reloadAnimation();
			ImGui::CloseCurrentPopup();
		}
		ImGui::SameLine();
		if (ImGui::Button("いいえ")) {
			ImGui::CloseCurrentPopup();
		}
		ImGui::EndPopup();
	}
}

bool TuningEditorWindow::IsAnimationUnsaved(int charaIndex) const {
	//範囲外・まだ印を付けたことが無いキャラは「未保存なし」
	return charaIndex >= 0 && charaIndex < static_cast<int>(m_animationUnsaved.size()) && m_animationUnsaved[static_cast<size_t>(charaIndex)];
}

void TuningEditorWindow::SetAnimationUnsaved(int charaIndex, bool isUnsaved) {
	if (charaIndex < 0 || charaIndex >= Character::RandomCharaID) {
		return;
	}
	//初めて使う時に26人分へ広げる（ヘッダーでキャラの数を知らないため）
	if (m_animationUnsaved.size() != static_cast<size_t>(Character::RandomCharaID)) {
		m_animationUnsaved.assign(static_cast<size_t>(Character::RandomCharaID), false);
	}
	m_animationUnsaved[static_cast<size_t>(charaIndex)] = isUnsaved;
}

bool TuningEditorWindow::HasAnyAnimationUnsaved(void) const {
	//どれか1人でも未保存ならtrue
	return std::any_of(m_animationUnsaved.begin(), m_animationUnsaved.end(), [](bool isUnsaved) { return isUnsaved; });
}

ID3D11ShaderResourceView* TuningEditorWindow::GetPreviewTexture(const std::string& path, int& outWidth, int& outHeight) {
	//まだ読んでいなければ読む（読めなかったことも覚えておき、毎フレーム読み直さない）
	auto found = m_previewSheets.find(path);
	if (found == m_previewSheets.end()) {
		PreviewSheet sheet;
		int width = -1;
		int height = -1;
		//失敗してもダイアログを出さない読み込み（外部画像用の関数）
		const HRESULT hr = TryLoadTextureFromFile(Renderer::GetDevice(), path, &sheet.srv, width, height);
		if (FAILED(hr) || sheet.srv == nullptr) {
			sheet.srv = nullptr;
			ConsoleLogger::LogF("[Animation] プレビュー用にシート {} が読めませんでした", path);
		}
		else {
			sheet.pixelWidth = width;
			sheet.pixelHeight = height;
		}
		found = m_previewSheets.emplace(path, sheet).first;
	}

	outWidth = found->second.pixelWidth;
	outHeight = found->second.pixelHeight;
	return found->second.srv;
}

void TuningEditorWindow::ReleasePreviewTextures(void) {
	//窓が自分で読んだプレビューの画像を全部後始末して、表を空にする（次に見る時に読み直す）
	for (auto& [path, sheet] : m_previewSheets) {
		if (sheet.srv != nullptr) {
			sheet.srv->Release();
			sheet.srv = nullptr;
		}
	}
	m_previewSheets.clear();
}
