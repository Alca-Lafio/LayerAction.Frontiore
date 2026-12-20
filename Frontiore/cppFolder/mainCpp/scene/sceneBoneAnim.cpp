#include "../../../headerFolder/mainHeader/scene/sceneBoneAnim.h"
#include "../../../headerFolder/mainHeader/PlayableCharacter.h"       //PlayableCharacter::s_bonePreview（エディタが選んだ動き・フレーム）
#include "../../../headerFolder/mainHeader/TuningParamRegistration.h" //GetCharaKeyName()（キャラ番号 → "CAESIUS" 等）
#include "../../../headerFolder/System/constantFile.h"                //SCREEN_WIDTH / SCREEN_HEIGHT
#include "../../../headerFolder/System/ConsoleLogger.h"
#include "../../../headerFolder/System/ToastNotification.h"           //【骨アニメ-1.6】骨組みを保存した知らせ
#include "imgui/imgui.h"
#include <cmath> //【骨アニメ-1.6】std::round・std::atan2（関節のドラッグ）
#include <algorithm> //【プレビューの拡大・移動】std::clamp（倍率を 1〜8 に収める）
#include "../../../headerFolder/System/ShadowLight.h" //Debug の窓「開発用の調整」の「影」「光」「空」タブ（光の向きを専用シーンでも試す）
#include "../../../headerFolder/System/ToolUi.h"      //【ツールの共通の土台】タブ付きの窓「開発用の調整」

//入る前に決める値（ステージ・タイトルが RequestOpen() で入れる）
int sceneBoneAnim::s_requestedChara = -1;
std::string sceneBoneAnim::s_requestedTalk; //【表情の導線】
SceneID sceneBoneAnim::s_returnScene = TITLE;

void sceneBoneAnim::Init(void) {}

void sceneBoneAnim::Uninit(void) {
	SceneTrans_After();
}

//--------------------------------------------------------------------------------------
// 入ってきた時
//--------------------------------------------------------------------------------------
void sceneBoneAnim::SceneTrans(void) {

	//カメラは原点（プレビューは画面の座標で描くので、カメラに左右されない）
	RootGameData::camera.Reset();

	//背景・足元の線に使う白い板
	if (!m_panelLoaded && SUCCEEDED(m_panel.Init("asset/image/ui/panel.png"))) m_panelLoaded = true;

	//開く子（頼まれていなければ CAESIUS）
	const int chara = (s_requestedChara >= 0 && s_requestedChara < Character::RandomCharaID) ? s_requestedChara : static_cast<int>(Character::CAESIUS);
	s_requestedChara = -1;
	LoadChara(chara);

	//【表情の導線】会話の動きを頼まれていれば、動きのエディタ（骨組みモードでなく）でそれを開く
	if (!s_requestedTalk.empty()) {
		m_rigMode = false;
		m_editor.RequestTalkMotion(s_requestedTalk);
		s_requestedTalk.clear();
	}

	//エディタは、専用シーンの形（左に固定・「詳細」ボタン無し）で開いておく
	m_editor.SetDedicatedScene(true);
	if (!m_editor.IsOpen()) m_editor.ToggleOpen();

	//これが最後に必須となる
	RootGameData::gloInt_oldSceneID = RootGameData::gloInt_nowSceneID;
}

//--------------------------------------------------------------------------------------
// 出て行く時
//--------------------------------------------------------------------------------------
void sceneBoneAnim::SceneTrans_After(void) {
	SaveRigIfDirty(); //【骨アニメ-1.6】T でタイトルへ抜けた時なども、直した関節は保存する
	m_rigDragButton = -1;

	//【表情の導線】動きを直していれば保存してから出る（戻った先＝会話・ストーリーエディタ・ステージが、すぐ新しい動きで描けるように）
	if (m_editor.IsDirty() && !m_charaKey.empty()) {
		if (m_motions.Save(m_charaKey)) {
			m_editor.MarkSaved();
			ToastNotification::ShowSuccess("骨アニメの動きを保存しました");
		}
		else {
			ToastNotification::ShowFailure("骨アニメの動きを保存できませんでした");
		}
	}
	m_editor.Close();
	m_skeleton.Release();
	m_motions.motions.clear();
	if (m_panelLoaded) { m_panel.Uninit(); m_panelLoaded = false; }
}

//--------------------------------------------------------------------------------------
// キャラを読み直す
//--------------------------------------------------------------------------------------
void sceneBoneAnim::LoadChara(int charaIndex) {
	SaveRigIfDirty(); //【骨アニメ-1.6】前の子の関節を直していれば保存してから替える
	m_rigSelected.clear();
	m_rigDragButton = -1;
	m_panX = m_panY = 0.0f; //【プレビューの拡大・移動】子を替えたら位置は中央へ（倍率はそのまま）
	m_panDragging = false;
	m_charaIndex = charaIndex;
	m_charaKey = GetCharaKeyName(static_cast<Character::CharactersID>(charaIndex));
	m_skeleton.Load(m_charaKey); //骨組みが無い子は読めないだけ（窓が「骨組みがありません」と出す）
	m_motions.Load(m_charaKey);
}

//--------------------------------------------------------------------------------------
// 更新（固定ステップ）
//--------------------------------------------------------------------------------------
void sceneBoneAnim::Update(void) {
	//F3：入ってきたシーンへ戻る（ImGui の入力欄に文字を打っている間は読まない）
	if (!RootGameData::input.IsGameInputBlockedByUI(UIInputDevice::Keyboard) && RootGameData::input.GetKeyTriggerInFixedStep(VK_F3)) {
		GoBack();
	}
}

void sceneBoneAnim::GoBack(void) {
	SaveRigIfDirty(); //【骨アニメ-1.6】関節を直していれば保存してから戻る（ステージの子が、直した骨組みで読み直される）
	RootGameData::gloInt_nowSceneID = s_returnScene; //【表情の導線】動きの保存は、出る時（SceneTrans_After）にまとめて行う
}

void sceneBoneAnim::SaveRigIfDirty(void) {
	if (!m_rigDirty) return;
	m_rigDirty = false;
	if (m_skeleton.SaveRig()) ToastNotification::ShowSuccess("骨組み（関節の位置）を保存しました");
	else ToastNotification::ShowFailure("骨組み（関節の位置）を保存できませんでした");
}

//--------------------------------------------------------------------------------------
// 描画
//--------------------------------------------------------------------------------------
void sceneBoneAnim::Draw(void) {

	//2D の正射影・深度なし
	Renderer::SetProjectionMode(Projection_Ortho2D);
	Renderer::SetDepthMode(DepthMode_None);

	//画面の座標（中心が原点・上が＋）でのプレビューの範囲：エディタの窓の右側
	const float leftX = -SCREEN_WIDTH * 0.5f + SCREEN_WIDTH * kEditorWidthRatio;
	const float rightX = SCREEN_WIDTH * 0.5f;
	const float centerX = (leftX + rightX) * 0.5f;
	const float baseFootY = -SCREEN_HEIGHT * 0.5f + 90.0f;

	//【プレビューの拡大・移動】ホイール・右ドラッグを読んで、倍率と足元のずれを決める（描く前に＝その場で絵と当たりがそろう）
	UpdatePreviewCamera(centerX, baseFootY);
	const float footX = centerX + m_panX; //キャラの足元（ふだんの位置＋ずれ）
	const float footY = baseFootY + m_panY;

	if (m_panelLoaded) {
		//画面全体を暗く → プレビューの範囲を少し明るく（ドットが見やすい無地）
		m_panel.SetAngle(0.0f);
		m_panel.SetPos(MakeFloat3(0.0f, 0.0f, 0.0f));
		m_panel.SetSize(MakeFloat3(SCREEN_WIDTH, SCREEN_HEIGHT, 0.0f));
		m_panel.SetColor(Vector4{ 0.06f, 0.06f, 0.08f, 1.0f });
		m_panel.Draw();
		m_panel.SetPos(MakeFloat3(centerX, 0.0f, 0.0f));
		m_panel.SetSize(MakeFloat3(rightX - leftX, SCREEN_HEIGHT, 0.0f));
		m_panel.SetColor(Vector4{ 0.16f, 0.17f, 0.21f, 1.0f });
		m_panel.Draw();

		//足元の線（地面）と、足元を通る縦の線（左右の向きを見る目安）。【プレビューの拡大・移動】キャラと一緒に動かす
		m_panel.SetPos(MakeFloat3(centerX, footY - 1.0f, 0.0f));
		m_panel.SetSize(MakeFloat3(rightX - leftX, 2.0f, 0.0f));
		m_panel.SetColor(Vector4{ 0.55f, 0.6f, 0.7f, 1.0f });
		m_panel.Draw();
		m_panel.SetPos(MakeFloat3(footX, 0.0f, 0.0f));
		m_panel.SetSize(MakeFloat3(1.0f, SCREEN_HEIGHT, 0.0f));
		m_panel.SetColor(Vector4{ 0.3f, 0.33f, 0.4f, 1.0f });
		m_panel.Draw();
	}

	//キャラ：エディタが選んだ動き・フレーム（PlayableCharacter::s_bonePreview に入っている）で、画面の座標のまま拡大して描く
	//【骨アニメ-1.6】骨組みモードは、PSD から組み立てた子だけ（それ以外の子に替えたら、動きのエディタへ戻す）
	if (m_rigMode && !m_skeleton.IsRigEditable()) m_rigMode = false;

	if (m_skeleton.IsLoaded()) {
		const Vector3 foot = MakeFloat3(footX, footY, 0.0f); //【プレビューの拡大・移動】ずれを足した足元
		const float scale = static_cast<float>(m_scale);

		if (m_rigMode) {
			//【骨アニメ-1.6】骨組みモード：止まった形（動きを当てない）を、少し薄くして関節の点を見やすく
			m_skeleton.Draw(foot, m_facingRight, scale, Vector4{ 1.0f, 1.0f, 1.0f, 0.8f }, nullptr, 0, true);
		}
		else {
			const PlayableCharacter::BonePreview& pv = PlayableCharacter::s_bonePreview;
			const BoneMotion* motion = (pv.motionIndex >= 0 && pv.motionIndex < static_cast<int>(m_motions.motions.size())) ? &m_motions.motions[pv.motionIndex] : nullptr;

			//【骨アニメ-追加②】エディタで隠した枠を、描く間だけ隠す（★最後に必ず空に戻す★）
			m_skeleton.SetSlotHidden(pv.hiddenSlots);

			//オニオンスキン（前は赤み・後ろは青み）を先に、今の姿をその上に（【骨アニメ-追加②】「絵」を切っている時は描かない）
			if (pv.showImages && pv.onionPrevFrame >= 0) m_skeleton.Draw(foot, m_facingRight, scale, Vector4{ 1.0f, 0.55f, 0.55f, 0.35f }, motion, pv.onionPrevFrame, true);
			if (pv.showImages && pv.onionNextFrame >= 0) m_skeleton.Draw(foot, m_facingRight, scale, Vector4{ 0.55f, 0.75f, 1.0f, 0.35f }, motion, pv.onionNextFrame, true);
			//【骨アニメ-3c】揺れもの（再生すると髪・裾が遅れて揺れる。絵を描かない時も進める）
			//【プレビューの拡大・移動の直し】揺れには「画面を動かす前の足元」と「倍率 1」を渡す
			//（揺れは足元の動きを「キャラが動いた」として受け取るので、画面を動かす・拡大するだけで髪が暴れていた。
			//　ゲームのステージは倍率 1 で揺らしているので、それと同じ揺れ方になる）
			//【あらぶりモード】入の時だけ、今まで通り「描く足元・倍率」を渡す（右ドラッグで振り回すと、その勢いで髪が暴れる）
			if (m_wildSway) m_skeleton.StepSway(foot, m_facingRight, scale, motion, pv.frame);
			else m_skeleton.StepSway(MakeFloat3(centerX, baseFootY, 0.0f), m_facingRight, 1.0f, motion, pv.frame);
			if (pv.showImages) m_skeleton.Draw(foot, m_facingRight, scale, Vector4{ 1.0f, 1.0f, 1.0f, pv.imageAlpha }, motion, pv.frame, true); //【骨アニメ-追加②】絵の濃さ

			//【骨アニメ-追加②】隠す一覧を空に戻す
			m_skeleton.ClearSlotHidden();
		}
	}

	//----- ImGui -----
	if (m_rigMode) {
		//【骨アニメ-1.6】骨組みモード：左は関節の窓、右は関節の点をドラッグ
		DrawRigPanel();
		UpdateRigMouse();
	}
	else {
		//エディタの窓（左に固定）。このシーンにはゲームの入力が無いので、画面の骨はいつでもクリックで選べる（isPaused＝true）
		PlayableCharacter::BoneEditTarget target;
		target.skeleton = m_skeleton.IsLoaded() ? &m_skeleton : nullptr;
		target.motions = &m_motions;
		target.charaKey = m_charaKey;
		target.facingRight = m_facingRight;
		target.charaIndex = m_charaIndex; //【骨アニメ-4】判定の帯・4点
		m_editor.Draw(target, true);
	}

	//窓の×で閉じたら、入ってきたシーンへ戻る
	if (!m_editor.IsOpen()) {
		GoBack();
		m_editor.ToggleOpen(); //次に入った時のために開いた状態へ戻す
	}

	//右側の操作
	DrawPreviewControls();

#ifdef _DEBUG
	//【ツールの共通の土台】Debug の窓「開発用の調整」を専用シーンでも出す（落ち影の光の向きを、ここでも試せるように）
	//音はステージの中だけで鳴らすので、ここでは「影」「光」「空」だけ
	{
		const ToolUi::ToolTab tabs[] = {
			{ "影", ShadowLight::DrawShadowTab },
			{ "光", ShadowLight::DrawLightTab },
			{ "空", ShadowLight::DrawSkyTab },
		};
		ToolUi::DrawTabWindow("開発用の調整###DevTuning", tabs);
	}
#endif
}

//--------------------------------------------------------------------------------------
//【プレビューの拡大・移動】ホイール＝マウスの所を中心に拡大（整数倍 1〜8）・右ドラッグ＝画面を動かす
//--------------------------------------------------------------------------------------
//描く位置と倍率を変えるだけ。画面の骨・判定・関節の当たりは、描いた時の行列から求めているので、自動でそろう（ピラー③）
void sceneBoneAnim::UpdatePreviewCamera(float baseFootX, float baseFootY)
{
	const ImGuiIO& io = ImGui::GetIO();
	if (io.DisplaySize.x <= 0.0f || io.DisplaySize.y <= 0.0f) return;

	//マウスの位置（画面のピクセル。左上が原点・下が＋）→ 描く座標（真ん中が原点・上が＋。SCREEN_WIDTH×SCREEN_HEIGHT）
	const float mouseX = (io.MousePos.x / io.DisplaySize.x - 0.5f) * static_cast<float>(SCREEN_WIDTH);
	const float mouseY = (0.5f - io.MousePos.y / io.DisplaySize.y) * static_cast<float>(SCREEN_HEIGHT);
	const bool overPreview = !io.WantCaptureMouse && io.MousePos.x >= io.DisplaySize.x * kEditorWidthRatio; //窓の上・左の窓の所では効かせない

	//ホイール：1目盛りで1倍ずつ。マウスの下の点が動かないように、足元をずらす
	//（キャラの中の点 ＝（マウス − 足元）÷ 倍率。新しい倍率でも同じ点がマウスの下に来るように、足元 ＝ マウス −（マウス − 足元）× 新÷旧）
	if (overPreview && io.MouseWheel != 0.0f) {
		const int newScale = std::clamp(m_scale + (io.MouseWheel > 0.0f ? 1 : -1), 1, 8);
		if (newScale != m_scale) {
			const float footX = baseFootX + m_panX, footY = baseFootY + m_panY;
			const float ratio = static_cast<float>(newScale) / static_cast<float>(m_scale);
			const float newFootX = mouseX - (mouseX - footX) * ratio;
			const float newFootY = mouseY - (mouseY - footY) * ratio;
			//足元をドットの粒にそろえる（半端な位置にすると、ドットの縁がにじむため）
			m_panX = std::round(newFootX - baseFootX);
			m_panY = std::round(newFootY - baseFootY);
			m_scale = newScale;
		}
	}

	//右ドラッグ：押した所がプレビューの上なら始め、離すまで画面を動かす（マウスが動いた分だけ、描く座標に直して足す）
	if (overPreview && ImGui::IsMouseClicked(ImGuiMouseButton_Right)) m_panDragging = true;
	if (m_panDragging) {
		if (!ImGui::IsMouseDown(ImGuiMouseButton_Right)) {
			m_panDragging = false;
		}
		else {
			m_panX += io.MouseDelta.x * static_cast<float>(SCREEN_WIDTH) / io.DisplaySize.x;
			m_panY -= io.MouseDelta.y * static_cast<float>(SCREEN_HEIGHT) / io.DisplaySize.y; //画面は下が＋、描く座標は上が＋
		}
	}
	//動かし終えたら、足元をドットの粒にそろえる
	if (!m_panDragging) {
		m_panX = std::round(m_panX);
		m_panY = std::round(m_panY);
	}
}

//--------------------------------------------------------------------------------------
// 右側の操作（キャラ選び・向き・拡大・戻る）
//--------------------------------------------------------------------------------------
void sceneBoneAnim::DrawPreviewControls(void) {
	const ImGuiIO& io = ImGui::GetIO();
	ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x * kEditorWidthRatio + 10.0f, 10.0f), ImGuiCond_Always);
	ImGui::SetNextWindowBgAlpha(0.85f);
	const ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings;
	if (!ImGui::Begin("##BoneAnimPreviewControls", nullptr, flags)) { ImGui::End(); return; }

	ImGui::TextUnformatted("骨アニメ 詳細（F3・戻るで元のシーンへ）");

	//キャラ選び（26人）
	ImGui::SetNextItemWidth(200.0f);
	if (ImGui::BeginCombo("キャラ", m_charaKey.c_str())) {
		for (int i = 0; i < Character::RandomCharaID; ++i) {
			const char* name = GetCharaKeyName(static_cast<Character::CharactersID>(i));
			if (ImGui::Selectable(name, i == m_charaIndex)) LoadChara(i);
		}
		ImGui::EndCombo();
	}

	//向き
	ImGui::SameLine();
	if (ImGui::RadioButton("右向き", m_facingRight)) m_facingRight = true;
	ImGui::SameLine();
	if (ImGui::RadioButton("左向き", !m_facingRight)) m_facingRight = false;

	//拡大率（整数）【プレビューの拡大・移動】ホイールでも変えられる
	ImGui::SetNextItemWidth(200.0f);
	ImGui::SliderInt("拡大", &m_scale, 1, 8, "%d 倍");
	ImGui::SameLine();
	if (ImGui::Button("中央に戻す")) { m_panX = 0.0f; m_panY = 0.0f; } //位置だけ戻す（倍率はそのまま）
	ImGui::TextDisabled("ホイール：拡大／縮小　右ドラッグ：画面を動かす");
	ImGui::SameLine();
	ImGui::Checkbox("あらぶりモード", &m_wildSway); //【あらぶりモード】右ドラッグで振り回すと、揺れものがその勢いで揺れる
	if (ImGui::IsItemHovered()) ImGui::SetTooltip("入：画面を動かした勢いも、髪・裾などの揺れものに伝わります。\n右ドラッグでキャラを振り回して、揺れの強さ（_Template.json の sway）を確かめる時にも使えます。");

	ImGui::SameLine();
	if (ImGui::Button("戻る")) GoBack();

	//【骨アニメ-1.6】動きのエディタ ⇔ 骨組み（関節の位置）の切り替え。PSD から組み立てた子だけ
	if (m_skeleton.IsRigEditable()) {
		if (ImGui::RadioButton("動き", !m_rigMode)) m_rigMode = false;
		ImGui::SameLine();
		if (ImGui::RadioButton("骨組み（関節の位置を直す）", m_rigMode)) m_rigMode = true;
	}
	else if (m_skeleton.IsLoaded()) {
		ImGui::TextDisabled("骨組みの手直しは PSD から組み立てた子だけ");
	}

	//【PSD の確認】気付いたことの数を出して、窓を開け閉めする
	if (m_skeleton.GetPsdReport().fromPsd) {
		const BoneSkeleton::PsdReport& r = m_skeleton.GetPsdReport();
		const int problems = static_cast<int>(r.unboundSlots.size() + r.oddNames.size() + r.jointWarnings.size()) + (r.footFound ? 0 : 1);
		const std::string label = "PSD の確認（直す所 " + std::to_string(problems) + " 件）";
		ImGui::Checkbox(label.c_str(), &m_showPsdReport);
	}

	ImGui::End();

	if (m_showPsdReport) DrawPsdReportWindow();
}

//--------------------------------------------------------------------------------------
//【PSD の確認】PSD を読んだ時に気付いたこと
//--------------------------------------------------------------------------------------
void sceneBoneAnim::DrawPsdReportWindow(void) {
	const BoneSkeleton::PsdReport& r = m_skeleton.GetPsdReport();
	if (!r.fromPsd) return;
	const ImGuiIO& io = ImGui::GetIO();
	const float left = io.DisplaySize.x * kEditorWidthRatio + 10.0f;
	ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x - 10.0f, io.DisplaySize.y - 10.0f), ImGuiCond_Always, ImVec2(1.0f, 1.0f));
	ImGui::SetNextWindowSize(ImVec2((io.DisplaySize.x - left) * 0.62f, io.DisplaySize.y * 0.55f), ImGuiCond_Always);
	ImGui::SetNextWindowBgAlpha(0.9f);
	const std::string title = "PSD の確認 - " + m_charaKey + "###PsdReport";
	if (!ImGui::Begin(title.c_str(), &m_showPsdReport, ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse)) { ImGui::End(); return; }

	const ImVec4 bad(1.0f, 0.55f, 0.45f, 1.0f), info(0.6f, 0.8f, 1.0f, 1.0f), good(0.5f, 1.0f, 0.6f, 1.0f);

	//あらまし
	ImGui::Text("キャンバス %d x %d ／ パーツ %d 枚 ／ 右向き（反転）の差し替え（R_）%d 枚", r.canvasWidth, r.canvasHeight, r.partCount, r.mirrorCount);
	if (r.footFound) ImGui::TextColored(good, "足元：origin のレイヤー（%.1f, %.1f）", r.footX, r.footY);
	else ImGui::TextColored(bad, "足元：origin のレイヤーがありません（キャンバスの下の真ん中を足元にしました）");
	ImGui::Separator();

	//関節の位置
	if (ImGui::CollapsingHeader(("関節の位置があやしい骨（" + std::to_string(r.jointWarnings.size()) + "）").c_str(), ImGuiTreeNodeFlags_DefaultOpen)) {
		if (r.jointWarnings.empty()) ImGui::TextColored(good, "ありません");
		else ImGui::TextDisabled("行を押すと、骨組みモードでその骨を選びます（右の画面で関節をドラッグして直せます）");
		for (std::size_t i = 0; i < r.jointWarnings.size(); ++i) {
			const auto& w = r.jointWarnings[i];
			ImGui::PushID(static_cast<int>(i));
			ImGui::PushStyleColor(ImGuiCol_Text, bad);
			if (ImGui::Selectable((w.bone + "：" + w.message).c_str(), m_rigMode && m_rigSelected == w.bone)) {
				m_rigMode = true;
				m_rigSelected = w.bone;
			}
			ImGui::PopStyleColor();
			ImGui::PopID();
		}
	}

	//骨に付かなかったパーツ
	if (ImGui::CollapsingHeader(("骨に付かなかったパーツ（" + std::to_string(r.unboundSlots.size()) + "）").c_str(), ImGuiTreeNodeFlags_DefaultOpen)) {
		if (r.unboundSlots.empty()) ImGui::TextColored(good, "ありません（全部のパーツが骨に付きました）");
		else ImGui::TextWrapped("足元（root）に付いたので、体と一緒に動きません。_Template.json の slotBones に「枠の名前: 骨の名前」を足すか、レイヤーの名前の番号の後ろを骨の名前にしてください（例 08-20_arm_front_upper）。");
		for (const std::string& s : r.unboundSlots) ImGui::TextColored(bad, "・%s", s.c_str());
	}

	//名前の形
	if (ImGui::CollapsingHeader(("決まりの形でない名前（" + std::to_string(r.oddNames.size()) + "）").c_str())) {
		if (r.oddNames.empty()) ImGui::TextColored(good, "ありません");
		else ImGui::TextWrapped("レイヤーの名前は「NN-NN_名前」（例 05-30_mouth）。絵は左向きで描き、右向き（反転）用は「NN-NNR__名前」、差分は後ろに「@open」など。");
		for (const std::string& s : r.oddNames) ImGui::TextColored(bad, "・%s", s.c_str());
	}

	//口パク・まばたき
	if (ImGui::CollapsingHeader(("口パク・まばたきの差分（無くても動きます：" + std::to_string(r.faceHints.size()) + "）").c_str())) {
		for (const std::string& v : r.variants) ImGui::TextColored(good, "あり：%s", v.c_str());
		for (const std::string& s : r.faceHints) ImGui::TextColored(info, "・%s", s.c_str());
	}

	//空のレイヤー
	if (ImGui::CollapsingHeader(("空のレイヤー（使われない：" + std::to_string(r.emptyLayers.size()) + "）").c_str())) {
		if (r.emptyLayers.empty()) ImGui::TextColored(good, "ありません");
		else ImGui::TextDisabled("中身が空なので作られません（右向き＝反転の側で消す印は R_ の空のレイヤーだけです）");
		for (const std::string& s : r.emptyLayers) ImGui::TextColored(info, "・%s", s.c_str());
	}

	ImGui::End();
}

//--------------------------------------------------------------------------------------
//【骨アニメ-1.6】骨組みモード：左の窓（骨の一覧と、選んだ関節の値）
//--------------------------------------------------------------------------------------
void sceneBoneAnim::DrawRigPanel(void) {
	const ImGuiIO& io = ImGui::GetIO();
	ImGui::SetNextWindowPos(ImVec2(0.0f, 0.0f), ImGuiCond_Always);
	ImGui::SetNextWindowSize(ImVec2(io.DisplaySize.x * kEditorWidthRatio, io.DisplaySize.y), ImGuiCond_Always);
	const std::string title = "骨組み（関節の位置） - " + m_charaKey + (m_rigDirty ? " *" : "") + "###BoneRigPanel";
	const ImGuiWindowFlags flags = ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse;
	if (!ImGui::Begin(title.c_str(), nullptr, flags)) { ImGui::End(); return; }

	const BoneSkeletonSetup& setup = m_skeleton.GetSetup(true);
	const std::vector<BoneSkeleton::RigJoint>& joints = m_skeleton.GetRigJoints();

	ImGui::TextWrapped("右の画面で、関節の点を 左ドラッグ＝位置、中ボタンドラッグ＝向き（骨を向ける先）で直します。右ドラッグ＝画面を動かす・ホイール＝拡大。"
		"直した関節はオレンジ。子の関節を動かすと、親の骨はその子の方へ向き直ります（向きを直した骨はそのまま）。"
		"座標は絵のまま（左向き）の足元から見た位置（ピクセル・上が＋）。右向きは絵を反転して作ります。");

	//保存・読み直し・全部戻す
	if (ImGui::Button("保存")) {
		m_rigDirty = true;
		SaveRigIfDirty();
	}
	ImGui::SameLine();
	if (ImGui::Button("読み直し（保存した状態へ）")) {
		m_skeleton.ReloadRig();
		m_rigDirty = false;
	}
	ImGui::SameLine();
	if (ImGui::Button("全部を推し量った値に戻す")) {
		m_skeleton.ClearAllRigJoints();
		m_rigDirty = true;
	}
	ImGui::Separator();

	//選んだ関節の値
	const auto sel = setup.boneByName.find(m_rigSelected);
	if (sel != setup.boneByName.end() && sel->second > 0 && sel->second < static_cast<int>(joints.size())) {
		const BoneSkeleton::RigJoint& j = joints[sel->second];
		ImGui::Text("選んでいる骨：%s（親：%s）", m_rigSelected.c_str(), setup.bones[sel->second].parent >= 0 ? setup.bones[setup.bones[sel->second].parent].name.c_str() : "-");
		float pos[2] = { j.x, j.y };
		if (ImGui::DragFloat2(j.posOverridden ? "位置（直した）" : "位置（推し量り）", pos, 0.5f, -2000.0f, 2000.0f, "%.1f")) {
			m_skeleton.SetRigJointPosition(m_rigSelected, pos[0], pos[1]);
			m_rigDirty = true;
		}
		float ang = j.angle;
		if (ImGui::DragFloat(j.angleOverridden ? "向き（直した）" : "向き（推し量り・子へ向く）", &ang, 0.5f, -360.0f, 360.0f, "%.1f 度")) {
			m_skeleton.SetRigJointAngle(m_rigSelected, ang);
			m_rigDirty = true;
		}
		if (ImGui::Button("この関節を推し量った値に戻す")) {
			m_skeleton.ClearRigJoint(m_rigSelected);
			m_rigDirty = true;
		}
	}
	else {
		ImGui::TextDisabled("骨を選んでください（一覧か、右の画面の点をクリック）");
	}
	ImGui::Separator();

	//骨の一覧（パーツのある骨だけ。直した骨は ● を付ける）
	std::vector<bool> hasPart(setup.bones.size(), false);
	for (const BoneSlot& s : setup.slots) if (s.region >= 0 && s.bone >= 0) hasPart[s.bone] = true;
	if (ImGui::BeginChild("##RigBoneList", ImVec2(0.0f, 0.0f), ImGuiChildFlags_Borders)) {
		for (std::size_t i = 1; i < setup.bones.size() && i < joints.size(); ++i) {
			if (!hasPart[i]) continue;
			const bool adjusted = joints[i].posOverridden || joints[i].angleOverridden;
			const std::string label = std::string(adjusted ? "● " : "　 ") + setup.bones[i].name;
			if (ImGui::Selectable(label.c_str(), setup.bones[i].name == m_rigSelected)) m_rigSelected = setup.bones[i].name;
		}
	}
	ImGui::EndChild();

	ImGui::End();
}

//--------------------------------------------------------------------------------------
//【骨アニメ-1.6】骨組みモード：関節の点を出し、ドラッグで直す
//--------------------------------------------------------------------------------------
void sceneBoneAnim::UpdateRigMouse(void) {
	const ImGuiIO& io = ImGui::GetIO();
	const BoneSkeletonSetup& setup = m_skeleton.GetSetup(m_facingRight);
	const std::vector<BoneSkeleton::RigJoint>& joints = m_skeleton.GetRigJoints();

	//骨の画面での位置（止まった形）
	std::vector<BoneSkeleton::ScreenBone> bones;
	if (!m_skeleton.ComputeScreenBones(m_facingRight, nullptr, 0, io.DisplaySize.x, io.DisplaySize.y, bones)) return;

	//パーツのある骨だけを対象にする（パーツの無い骨は描かれないので、直しても見た目が変わらない）
	std::vector<bool> hasPart(setup.bones.size(), false);
	for (const BoneSlot& s : setup.slots) if (s.region >= 0 && s.bone >= 0 && s.bone < static_cast<int>(hasPart.size())) hasPart[s.bone] = true;

	//点と線を描く（窓の下に描く＝左の窓には重ならない）
	ImDrawList* dl = ImGui::GetBackgroundDrawList();
	for (std::size_t i = 1; i < bones.size() && i < joints.size(); ++i) {
		if (!hasPart[i]) continue;
		const bool selected = (setup.bones[i].name == m_rigSelected);
		const bool adjusted = joints[i].posOverridden || joints[i].angleOverridden;
		const ImU32 color = selected ? IM_COL32(255, 235, 60, 255) : (adjusted ? IM_COL32(255, 150, 40, 255) : IM_COL32(80, 220, 255, 220));
		dl->AddLine(ImVec2(bones[i].x0, bones[i].y0), ImVec2(bones[i].x1, bones[i].y1), color, selected ? 3.0f : 1.5f);
		dl->AddCircleFilled(ImVec2(bones[i].x0, bones[i].y0), selected ? 6.0f : 4.0f, color);
		dl->AddCircle(ImVec2(bones[i].x0, bones[i].y0), selected ? 6.0f : 4.0f, IM_COL32(0, 0, 0, 200), 0, 1.5f);
	}
	//選んだ骨の名前を点の横に
	const auto sel = setup.boneByName.find(m_rigSelected);
	if (sel != setup.boneByName.end() && sel->second < static_cast<int>(bones.size())) {
		dl->AddText(ImVec2(bones[sel->second].x0 + 10.0f, bones[sel->second].y0 - 8.0f), IM_COL32(255, 235, 60, 255), m_rigSelected.c_str());
	}

	//ドラッグ中：マウスの位置を足元から見た位置に直して当てる
	if (m_rigDragButton >= 0) {
		if (!ImGui::IsMouseDown(m_rigDragButton)) { m_rigDragButton = -1; return; } //離した
		float fx = 0.0f, fy = 0.0f;
		//【絵の基準の向き】関節は絵の座標で持つので、向きには「絵のままか」を渡す（反転して見ている時は x を戻してから当てる）
		if (!m_skeleton.ScreenToFoot(io.MousePos.x, io.MousePos.y, io.DisplaySize.x, io.DisplaySize.y, BoneSkeleton::IsDrawnAsIs(m_facingRight), fx, fy)) return;
		const auto it = setup.boneByName.find(m_rigSelected);
		if (it == setup.boneByName.end() || it->second >= static_cast<int>(joints.size())) return;
		const BoneSkeleton::RigJoint& j = joints[it->second];
		if (m_rigDragButton == 0) {
			//位置：つかんだ時のずれを保つ。整数のピクセルにそろえる（ドット絵なので半端な位置にしない）
			const float nx = std::round(fx - m_rigGrabDX), ny = std::round(fy - m_rigGrabDY);
			if (nx != j.x || ny != j.y) { m_skeleton.SetRigJointPosition(m_rigSelected, nx, ny); m_rigDirty = true; }
		}
		else {
			//向き：関節からマウスへの向き（1度ずつ）
			const float dx = fx - j.x, dy = fy - j.y;
			if (dx * dx + dy * dy > 4.0f) {
				const float a = std::round(std::atan2(dy, dx) * 180.0f / 3.14159265f);
				if (a != j.angle) { m_skeleton.SetRigJointAngle(m_rigSelected, a); m_rigDirty = true; }
			}
		}
		return;
	}

	//押した瞬間：窓の上でなければ、一番近い点（12 ピクセル以内）を選んでドラッグを始める
	//【プレビューの拡大・移動】向きは中ボタンドラッグに移した（右ドラッグは、どのモードでも「画面を動かす」にそろえたため）
	//（下の変数名 right は「向きを直すボタン」の意味のまま残す）
	if (io.WantCaptureMouse) return;
	const bool left = ImGui::IsMouseClicked(ImGuiMouseButton_Left), right = ImGui::IsMouseClicked(ImGuiMouseButton_Middle);
	if (!left && !right) return;
	int best = -1;
	float bestD = 12.0f * 12.0f;
	for (std::size_t i = 1; i < bones.size(); ++i) {
		if (!hasPart[i]) continue;
		const float dx = bones[i].x0 - io.MousePos.x, dy = bones[i].y0 - io.MousePos.y;
		//選んでいる骨は少し選ばれやすく（重なった点の中から、選んだ骨をつかみ直せるように）
		const float d = (dx * dx + dy * dy) * ((setup.bones[i].name == m_rigSelected) ? 0.5f : 1.0f);
		if (d < bestD) { bestD = d; best = static_cast<int>(i); }
	}
	//中ボタンドラッグは、点の上でなくても「選んでいる骨」の向きを直せる（【プレビューの拡大・移動】右ドラッグから移した）
	if (best < 0 && right && !m_rigSelected.empty()) best = setup.boneByName.contains(m_rigSelected) ? setup.boneByName.at(m_rigSelected) : -1;
	if (best < 0 || best >= static_cast<int>(joints.size())) return;
	m_rigSelected = setup.bones[best].name;
	m_rigDragButton = left ? 0 : 2; //【プレビューの拡大・移動】2＝中ボタン（ImGuiMouseButton_Middle）
	float fx = 0.0f, fy = 0.0f;
	if (m_skeleton.ScreenToFoot(io.MousePos.x, io.MousePos.y, io.DisplaySize.x, io.DisplaySize.y, BoneSkeleton::IsDrawnAsIs(m_facingRight), fx, fy)) { //【絵の基準の向き】絵の座標で受け取る
		m_rigGrabDX = fx - joints[best].x;
		m_rigGrabDY = fy - joints[best].y;
	}
	else {
		m_rigGrabDX = m_rigGrabDY = 0.0f;
	}
}
