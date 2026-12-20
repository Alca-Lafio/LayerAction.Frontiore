#include "../../headerFolder/mainHeader/BoneAnimEditorWindow.h"
#include "../../headerFolder/mainHeader/AnimationData.h"     //GetAnimationActionKeyName() 等（動きの鍵の名前）
#include "../../headerFolder/System/ToastNotification.h"     //保存・読み直しの結果を知らせる
#include "../../headerFolder/System/ConsoleLogger.h"         //ログはコンソールへ
#include "../../headerFolder/mainHeader/RootGameData.h"      //【骨アニメ-4】playableData（足元合わせ）・charaData（立ち絵の大きさ）
#include "../../headerFolder/System/constantFile.h"          //【骨アニメ-4】GRID_CELL_SIZE（判定の4点＝マス → ピクセル）
#include "imgui/imgui.h"

#include <algorithm>
#include <cmath>
#include <filesystem> //【骨アニメ-3b】取り込める子を探す
#include <format>     //【骨アニメ-追加④】ドラッグ中の量の文字（std::format）
#include <cctype>     //【骨アニメ-追加②】名前で絞る時の小文字化（std::tolower）
#include <iterator> //std::size（配列の数）
#include <set>

namespace {
	//「新しい動き」で選べる鍵（表示名と中身）
	struct ActionChoice
	{
		const char* label;
		bool isIdle;
		PlayerActionKind kind;
		PlayerVisualState state;
		bool hasStep;
	};
	const ActionChoice kActionChoices[] = {
		{ "Idle（止まっている時）", true,  PlayerActionKind::None,         PlayerVisualState::None, false },
		{ "Walk（歩き）",           false, PlayerActionKind::None,         PlayerVisualState::Walk, false },
		{ "NormalAttack（通常攻撃）", false, PlayerActionKind::NormalAttack, PlayerVisualState::None, true },
		{ "Smash（スマッシュ）",     false, PlayerActionKind::Smash,        PlayerVisualState::None, false },
		{ "Chase（チェイス）",       false, PlayerActionKind::Chase,        PlayerVisualState::None, false },
	};

	const char* kCurveLabels[] = { "直線", "段", "ゆっくり始まりゆっくり終わる" };

	//今のフレームにキーを打つ（同じフレームにあれば値を書き換え、無ければフレーム順の位置に足す）
	void SetKey1(std::vector<BoneKey1>& keys, int frame, float value, BoneCurve curve)
	{
		for (BoneKey1& k : keys) if (k.frame == frame) { k.value = value; return; }
		keys.push_back({ frame, value, curve });
		std::stable_sort(keys.begin(), keys.end(), [](const BoneKey1& a, const BoneKey1& b) { return a.frame < b.frame; });
	}
	void SetKey2(std::vector<BoneKey2>& keys, int frame, float x, float y, BoneCurve curve)
	{
		for (BoneKey2& k : keys) if (k.frame == frame) { k.x = x; k.y = y; return; }
		keys.push_back({ frame, x, y, curve });
		std::stable_sort(keys.begin(), keys.end(), [](const BoneKey2& a, const BoneKey2& b) { return a.frame < b.frame; });
	}

	//その骨のキーがあるフレームの一覧（回転・移動・大きさのどれか）
	std::set<int> KeyFrames(const BoneTimeline& t)
	{
		std::set<int> frames;
		for (const auto& k : t.rotate) frames.insert(k.frame);
		for (const auto& k : t.translate) frames.insert(k.frame);
		for (const auto& k : t.scale) frames.insert(k.frame);
		return frames;
	}

	//あるフレームのキーを消す
	void RemoveKeysAt(BoneTimeline& t, int frame)
	{
		auto pred = [frame](const auto& k) { return k.frame == frame; };
		t.rotate.erase(std::remove_if(t.rotate.begin(), t.rotate.end(), pred), t.rotate.end());
		t.translate.erase(std::remove_if(t.translate.begin(), t.translate.end(), pred), t.translate.end());
		t.scale.erase(std::remove_if(t.scale.begin(), t.scale.end(), pred), t.scale.end());
	}

	//【骨アニメ-追加①】枠のあるフレームのキー（絵・表示順）を消す（RemoveKeysAt の枠版。枠の欄・時間軸の右クリックの両方から使う）
	void RemoveSlotKeysAt(SlotTimeline& t, int frame)
	{
		auto pred = [frame](const auto& k) { return k.frame == frame; };
		t.attachment.erase(std::remove_if(t.attachment.begin(), t.attachment.end(), pred), t.attachment.end());
		t.order.erase(std::remove_if(t.order.begin(), t.order.end(), pred), t.order.end());
	}

	//【骨アニメ-追加①】ある骨の、あるフレームの値（回転・移動・大きさ）を求める（キーが無ければ補間した値。無い骨は 回転0・移動0・大きさ1）
	//ゲームと同じ関数（SampleBoneKey1／2）で求めるので、エディタで見えている値と同じになる
	void SampleBonePose(const BoneMotion& m, const std::string& name, int frame, float& rot, float& moveX, float& moveY, float& scaleX, float& scaleY)
	{
		BoneTimeline empty{};
		const auto it = m.bones.find(name);
		const BoneTimeline& t = (it != m.bones.end()) ? it->second : empty;
		rot = SampleBoneKey1(t.rotate, frame, 0.0f);
		SampleBoneKey2(t.translate, frame, 0.0f, 0.0f, moveX, moveY);
		SampleBoneKey2(t.scale, frame, 1.0f, 1.0f, scaleX, scaleY);
	}

	//----- 【骨アニメ-追加⑤】選択の共通の関数（主の名前と名前の並びを受け取って書き換える。骨か枠かに関係しない）-----
	//引数を参照（&）で受け取るのは、呼んだ側の持ち物（m_selectedSlot など）をそのまま書き換えるため
	bool IsNameSelected(const std::vector<std::string>& list, const std::string& name)
	{
		return std::ranges::find(list, name) != list.end();
	}
	void SelectOnlyName(std::string& primary, std::vector<std::string>& list, const std::string& name)
	{
		list.clear();
		list.push_back(name);
		primary = name;
	}
	void MakePrimaryName(std::string& primary, std::vector<std::string>& list, const std::string& name)
	{
		if (!IsNameSelected(list, name)) return;
		std::erase(list, name);  //並びの一番後ろへ移す（最後に選んだ順を保つ）
		list.push_back(name);
		primary = name;
	}
	void ToggleName(std::string& primary, std::vector<std::string>& list, const std::string& name)
	{
		if (IsNameSelected(list, name)) {
			std::erase(list, name);
			if (primary == name) primary = list.empty() ? std::string() : list.back(); //主を外したら残りの最後を主に
			return;
		}
		list.push_back(name);
		primary = name;
	}
	void SelectNameRange(std::string& primary, std::vector<std::string>& list, const std::vector<std::string>& order, const std::string& name)
	{
		const auto a = std::ranges::find(order, primary);
		const auto b = std::ranges::find(order, name);
		if (primary.empty() || a == order.end() || b == order.end()) { SelectOnlyName(primary, list, name); return; }
		const auto from = (std::min)(a, b), to = (std::max)(a, b);
		for (auto it = from; it <= to; ++it) {
			if (!IsNameSelected(list, *it)) list.push_back(*it);
		}
		MakePrimaryName(primary, list, name); //クリックした名前を主にする
	}
	void ClearNames(std::string& primary, std::vector<std::string>& list)
	{
		list.clear();
		primary.clear();
	}

	//【骨アニメ-追加③】範囲のキーを写す：from〜to（両端を含む）のキーを、フレームを from から数えた値にして積む（値と補間はそのまま）
	template <class T>
	void CopyKeyRange(std::vector<T>& dst, const std::vector<T>& src, int from, int to)
	{
		for (const T& k : src) {
			if (k.frame < from || k.frame > to) continue;
			T c = k;
			c.frame -= from;
			dst.push_back(c);
		}
	}

	//【骨アニメ-追加③】範囲のキーを貼る：貼る範囲（from〜to）のキーを先に消し、コピーのキーを ＋from して足し、フレーム順に並べ直す
	template <class T>
	void PasteKeyList(std::vector<T>& dst, const std::vector<T>& src, int from, int to)
	{
		//C++20：std::erase_if は「条件に合う要素を全部消す」（erase(remove_if(...)) の1行版）
		std::erase_if(dst, [&](const T& k) { return from <= k.frame && k.frame <= to; });
		for (const T& k : src) {
			T c = k;
			c.frame += from;
			dst.push_back(c);
		}
		//C++20：ranges の stable_sort に「frame で比べる」（射影）を渡す。同じフレームの順番は入れ替えない
		std::ranges::stable_sort(dst, {}, &T::frame);
	}

	//あるフレームのキーを、別のフレームへ動かす（行き先にあったキーは上書き）
	template <class T>
	void MoveKeyList(std::vector<T>& keys, int from, int to)
	{
		auto src = std::find_if(keys.begin(), keys.end(), [from](const T& k) { return k.frame == from; });
		if (src == keys.end()) return;
		T moved = *src;
		moved.frame = to;
		keys.erase(src);
		keys.erase(std::remove_if(keys.begin(), keys.end(), [to](const T& k) { return k.frame == to; }), keys.end());
		keys.push_back(moved);
		std::stable_sort(keys.begin(), keys.end(), [](const T& a, const T& b) { return a.frame < b.frame; });
	}

	//あるフレームのキーの補間を替える
	void SetCurveAt(BoneTimeline& t, int frame, BoneCurve curve)
	{
		for (auto& k : t.rotate) if (k.frame == frame) k.curve = curve;
		for (auto& k : t.translate) if (k.frame == frame) k.curve = curve;
		for (auto& k : t.scale) if (k.frame == frame) k.curve = curve;
	}

	//点 (px, py) と線分 (x0, y0)-(x1, y1) の距離
	float DistanceToSegment(float px, float py, float x0, float y0, float x1, float y1)
	{
		const float dx = x1 - x0, dy = y1 - y0;
		const float len2 = dx * dx + dy * dy;
		float t = (len2 > 0.0f) ? ((px - x0) * dx + (py - y0) * dy) / len2 : 0.0f;
		t = std::clamp(t, 0.0f, 1.0f);
		const float cx = x0 + dx * t - px, cy = y0 + dy * t - py;
		return std::sqrt(cx * cx + cy * cy);
	}

	//【骨アニメ-3b】その枠のキーがあるフレームの一覧（絵・表示順のどちらか）
	std::set<int> SlotKeyFrames(const SlotTimeline& t)
	{
		std::set<int> frames;
		for (const auto& k : t.attachment) frames.insert(k.frame);
		for (const auto& k : t.order) frames.insert(k.frame);
		return frames;
	}

	//【骨アニメ-3b】段だけのキー：その時点までで一番新しいキー（無ければ nullptr）。ゲーム側の ComputePose() と同じ決まり
	template <class T>
	const T* LatestKeyAt(const std::vector<T>& keys, int frame)
	{
		const T* found = nullptr;
		for (const T& k : keys) {
			if (k.frame <= frame) found = &k;
			else break;
		}
		return found;
	}

	//【骨アニメ-3b】絵・表示順のキーを今のフレームに打つ（同じフレームにあれば書き換え）
	void SetAttachmentKey(std::vector<BoneAttachmentKey>& keys, int frame, const std::string& name)
	{
		for (auto& k : keys) if (k.frame == frame) { k.name = name; return; }
		keys.push_back({ frame, name });
		std::stable_sort(keys.begin(), keys.end(), [](const auto& a, const auto& b) { return a.frame < b.frame; });
	}
	void SetOrderKey(std::vector<BoneOrderKey>& keys, int frame, int index)
	{
		for (auto& k : keys) if (k.frame == frame) { k.index = index; return; }
		keys.push_back({ frame, index });
		std::stable_sort(keys.begin(), keys.end(), [](const auto& a, const auto& b) { return a.frame < b.frame; });
	}

	//動きの一覧での表示名（"NormalAttack 2" など）
	std::string MotionLabel(const BoneMotion& m)
	{
		if (!m.talkName.empty()) return "会話：" + m.talkName; //【St7 骨の立ち絵】会話の動き
		std::string s = GetBoneMotionKeyName(m);
		if (m.actionKind == PlayerActionKind::NormalAttack) s += " " + std::to_string(m.step);
		return s;
	}
}

//--------------------------------------------------------------------------------------
// 開閉
//--------------------------------------------------------------------------------------
void BoneAnimEditorWindow::ToggleOpen()
{
	m_open = !m_open;
	if (!m_open) Close();
}

void BoneAnimEditorWindow::Close()
{
	m_open = false;
	m_playing = false;
	m_draggingKey = false;
	PlayableCharacter::s_bonePreview = {}; //プレビューを止める（ゲームの時計に戻す。【骨アニメ-追加②】隠す枠・絵・濃さもふだんに戻る）
	ResetViewState(); //【骨アニメ-追加②】表示の状態もふだんに戻す（開き直すと全部見える）
}

//--------------------------------------------------------------------------------------
// 小さな道具
//--------------------------------------------------------------------------------------
BoneMotion* BoneAnimEditorWindow::CurrentMotion(BoneMotionSet& set)
{
	if (m_motionIndex < 0 || m_motionIndex >= static_cast<int>(set.motions.size())) return nullptr;
	return &set.motions[m_motionIndex];
}

int BoneAnimEditorWindow::MotionLength(const BoneMotion& m)
{
	if (m.length > 0) return m.length;
	int last = 0;
	for (const auto& [name, t] : m.bones) for (int f : KeyFrames(t)) last = (std::max)(last, f);
	return (std::max)(last + 10, 30);
}

void BoneAnimEditorWindow::PushUndo(const BoneMotionSet& set)
{
	m_undo.push_back(set.motions);
	if (m_undo.size() > kMaxUndo) m_undo.erase(m_undo.begin());
	m_redo.clear();
	m_dirty = true;
}

void BoneAnimEditorWindow::Undo(BoneMotionSet& set)
{
	if (m_undo.empty()) return;
	m_redo.push_back(set.motions);
	set.motions = std::move(m_undo.back());
	m_undo.pop_back();
	m_dirty = true;
}

void BoneAnimEditorWindow::Redo(BoneMotionSet& set)
{
	if (m_redo.empty()) return;
	m_undo.push_back(set.motions);
	set.motions = std::move(m_redo.back());
	m_redo.pop_back();
	m_dirty = true;
}

//--------------------------------------------------------------------------------------
// 窓
//--------------------------------------------------------------------------------------
void BoneAnimEditorWindow::Draw(const PlayableCharacter::BoneEditTarget& target, bool isPaused)
{
	if (!m_open) return;

	//エディタが開いている間は、プレビューで描く
	PlayableCharacter::s_bonePreview.active = true;

	//【骨アニメ-4】Act17 の段を引くキャラ番号と、判定を合わせる時に使う骨組み
	m_charaIndex = target.charaIndex;
	m_skeleton = target.skeleton;

	//キャラが替わったら（F6）、選択と元に戻すの記録を捨てる
	if (target.charaKey != m_charaKey) {
		m_charaKey = target.charaKey;
		m_motionIndex = (target.motions != nullptr && !target.motions->motions.empty()) ? 0 : -1;
		ClearBoneSelection(); //【骨アニメ-追加①】主の骨と、選んでいる骨の並びを両方消す
		ClearSlotSelection(); //【骨アニメ-追加⑤】枠の選択も消す
		ResetViewState();     //【骨アニメ-追加②】表示の状態もふだんに戻す（骨の名前は子ごとに違うかもしれないため）
		m_undo.clear();
		m_redo.clear();
		m_dirty = false;
		m_frame = 0;
		m_playing = false;
	}

	ImGuiWindowFlags windowFlags = ImGuiWindowFlags_None;
	if (m_inDedicatedScene) {
		//【詳細シーン】画面の左に、縦いっぱいで固定（右はプレビュー）。ステージの窓とは別の名前にして、位置の記録を混ぜない
		const ImGuiIO& io = ImGui::GetIO();
		ImGui::SetNextWindowPos(ImVec2(0.0f, 0.0f), ImGuiCond_Always);
		ImGui::SetNextWindowSize(ImVec2(io.DisplaySize.x * kDedicatedWidthRatio, io.DisplaySize.y), ImGuiCond_Always);
		windowFlags = ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse;
	}
	else {
		ImGui::SetNextWindowSize(ImVec2(620.0f, 720.0f), ImGuiCond_FirstUseEver);
	}
	const std::string title = "骨アニメ エディタ - " + m_charaKey + (m_dirty ? " *" : "") + (m_inDedicatedScene ? "###BoneAnimEditorDetail" : "###BoneAnimEditor");
	bool open = true;
	if (!ImGui::Begin(title.c_str(), &open, windowFlags)) {
		ImGui::End();
		if (!open) Close();
		return;
	}

	//骨組みが無い子
	if (target.skeleton == nullptr || target.motions == nullptr) {
		ImGui::TextWrapped("このキャラには骨組み（asset/bin/data/Animation/Bone/%s_Setup.json）がありません。", m_charaKey.c_str());
		PlayableCharacter::s_bonePreview.motionIndex = -1;
		ImGui::End();
		if (!open) Close();
		return;
	}

	BoneMotionSet& set = *target.motions;
	if (m_motionIndex >= static_cast<int>(set.motions.size())) m_motionIndex = set.motions.empty() ? -1 : 0;

	//【表情の導線】頼まれた会話の動きを選ぶ（無ければ足す。足した時は保存していない印が付く）
	if (!m_requestedTalk.empty()) {
		int found = -1;
		for (int i = 0; i < static_cast<int>(set.motions.size()); ++i) {
			if (set.motions[static_cast<std::size_t>(i)].talkName == m_requestedTalk) { found = i; break; }
		}
		if (found < 0) {
			PushUndo(set);
			BoneMotion m{};
			m.talkName = m_requestedTalk;
			m.loop = true;
			m.length = 60;
			set.motions.push_back(std::move(m));
			found = static_cast<int>(set.motions.size()) - 1;
			ToastNotification::ShowSuccess("会話の動き「" + m_requestedTalk + "」を足しました（保存すると残ります）");
		}
		m_motionIndex = found;
		m_frame = 0;
		m_playing = true; //開いたらすぐ動きが見えるように再生する
		m_requestedTalk.clear();
	}

	//元に戻す／やり直し（この窓に注目している時だけ）
	//【骨アニメ-追加④】画面をドラッグしている間は読まない（ドラッグの途中で動きの一覧が作り直されないように）
	//【Ctrl+Z の取りこぼしの直し】止めている時だけ（Ctrl+A と同じ条件）。ステージでは文字入力中以外のキーがゲームにも届くので、
	//動いている最中に押すと Z（通常攻撃）・Y もゲームの入力になっていた。ボタンの「元に戻す」「やり直し」はいつでも使える。専用シーンは isPaused が常に true
	if (isPaused && ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && ImGui::GetIO().KeyCtrl && !IsToolDragging()) {
		if (ImGui::IsKeyPressed(ImGuiKey_Z)) Undo(set);
		if (ImGui::IsKeyPressed(ImGuiKey_Y)) Redo(set);
	}

	//【骨アニメ-追加④】道具の並び（窓の一番上。キー 1〜5 でも切り替える）
	DrawToolBar(CurrentMotion(set), isPaused);

	//① 動きを選ぶ・足す・消す
	DrawMotionSelector(set);
	BoneMotion* motion = CurrentMotion(set);

	//② 再生
	DrawPlayback(motion);
	ImGui::Separator();

	const BoneSkeletonSetup& setup = target.skeleton->GetSetup(target.facingRight);

	//【骨アニメ-追加①】Ctrl+A：全部の骨を選ぶ
	//窓に注目していて、文字を打っておらず（数値の欄の Ctrl+A＝文字の全選択とぶつけない）、止めている時だけ
	//（ステージでは文字入力中以外のキーがゲームにも届くので、動いている最中は A が移動にもなるため。専用シーンは isPaused が常に true）
	if (isPaused && ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && ImGui::GetIO().KeyCtrl &&
		!ImGui::GetIO().WantTextInput && ImGui::IsKeyPressed(ImGuiKey_A)) {
		SelectAllBones(setup);
	}

	//③【骨アニメ-3b】タブ：骨（回転・移動・大きさ）／枠（絵の差し替え・表示順）／道具
	if (ImGui::BeginTabBar("##boneEditorTabs")) {
		if (ImGui::BeginTabItem("骨")) {
			DrawBoneList(setup, motion);
			motion = CurrentMotion(set);
			if (motion != nullptr && !m_selectedBone.empty()) {
				DrawBoneValues(set, *motion);
			}
			ImGui::EndTabItem();
		}
		if (ImGui::BeginTabItem("枠（絵・表示順）")) {
			motion = CurrentMotion(set);
			if (motion != nullptr) DrawSlotPanel(set, *motion, setup);
			ImGui::EndTabItem();
		}
		if (ImGui::BeginTabItem("道具")) {
			motion = CurrentMotion(set);
			if (motion != nullptr) DrawToolsPanel(set, *motion, setup);
			ImGui::EndTabItem();
		}
		ImGui::EndTabBar();
	}
	ImGui::Separator();

	//④ 時間軸（骨の行と枠の行）
	motion = CurrentMotion(set);
	if (motion != nullptr) {
		DrawTimeline(set, *motion, setup);
	}
	ImGui::Separator();

	//⑤ 保存・読み直し・元に戻す
	DrawFileButtons(set);

	ImGui::End();

	//⑥ 画面に骨の線を重ねる（一時停止中ならクリックで選ぶ）
	motion = CurrentMotion(set); //元に戻す等で作り直されているかもしれないので、引き直す
	UpdateBoneTool(target, isPaused); //【骨アニメ-追加④】画面のクリック・ドラッグ（先に動かしてから描く＝ドラッグに遅れない）
	motion = CurrentMotion(set);      //ドラッグで写しを取ると作り直されるので、引き直す
	DrawBoneOverlay(target, motion, isPaused);
	if (motion != nullptr) {
		UpdateHitboxEdit(target, *motion, isPaused); //【骨アニメ-4】判定を画面で編集する（先に動かしてから描く＝ドラッグに遅れない）
		DrawHitboxOverlay(target, *motion);          //【骨アニメ-4】判定の4点を重ねる
	}

	//⑦ プレビューに渡す（番号とフレーム。描くのは次の描画）
	PlayableCharacter::s_bonePreview.motionIndex = m_motionIndex;
	PlayableCharacter::s_bonePreview.frame = m_frame;

	//【骨アニメ-追加②】表示の切り替えも毎フレーム渡す（隠す枠・絵の入切・絵の濃さ）
	PlayableCharacter::s_bonePreview.hiddenSlots.assign(m_hiddenSlots.begin(), m_hiddenSlots.end());
	PlayableCharacter::s_bonePreview.showImages = m_showImages;
	PlayableCharacter::s_bonePreview.imageAlpha = m_imageAlpha;

	//【骨アニメ-3b】オニオンスキン：前後のフレーム（ループする動きは1周の中で回し込む。しない動きは端で止める）
	PlayableCharacter::s_bonePreview.onionPrevFrame = -1;
	PlayableCharacter::s_bonePreview.onionNextFrame = -1;
	if (m_onion && motion != nullptr) {
		const int len = MotionLength(*motion);
		int prev = m_frame - m_onionFrames;
		int next = m_frame + m_onionFrames;
		if (motion->loop && len > 0) {
			prev = ((prev % len) + len) % len;
			next = next % len;
		}
		PlayableCharacter::s_bonePreview.onionPrevFrame = std::clamp(prev, 0, len);
		PlayableCharacter::s_bonePreview.onionNextFrame = std::clamp(next, 0, len);
	}

	if (!open) Close();
}

//--------------------------------------------------------------------------------------
// ① 動きを選ぶ・足す・消す
//--------------------------------------------------------------------------------------
void BoneAnimEditorWindow::DrawMotionSelector(BoneMotionSet& set)
{
	//今の動き
	const std::string current = (m_motionIndex >= 0) ? MotionLabel(set.motions[m_motionIndex]) : std::string("（動きがありません）");
	if (ImGui::BeginCombo("動き", current.c_str())) {
		for (int i = 0; i < static_cast<int>(set.motions.size()); ++i) {
			if (ImGui::Selectable(MotionLabel(set.motions[i]).c_str(), i == m_motionIndex)) {
				m_motionIndex = i;
				m_frame = 0;
			}
		}
		ImGui::EndCombo();
	}

	//新しい動き：鍵を選んで足す（同じ鍵が既にあれば、そちらを選ぶだけ）
	ImGui::SetNextItemWidth(220.0f);
	if (ImGui::BeginCombo("##newAction", kActionChoices[m_newActionIndex].label)) {
		for (int i = 0; i < static_cast<int>(std::size(kActionChoices)); ++i) {
			if (ImGui::Selectable(kActionChoices[i].label, i == m_newActionIndex)) m_newActionIndex = i;
		}
		ImGui::EndCombo();
	}
	const ActionChoice& choice = kActionChoices[m_newActionIndex];
	if (choice.hasStep) {
		ImGui::SameLine();
		ImGui::SetNextItemWidth(90.0f);
		ImGui::InputInt("段", &m_newStep);
		m_newStep = (std::max)(m_newStep, 0);
	}
	ImGui::SameLine();
	if (ImGui::Button("新しい動きを足す")) {
		const int step = choice.hasStep ? m_newStep : 0;
		int found = -1;
		for (int i = 0; i < static_cast<int>(set.motions.size()); ++i) {
			const BoneMotion& m = set.motions[i];
			if (m.talkName.empty() && m.isIdle == choice.isIdle && m.actionKind == choice.kind && m.visualState == choice.state && m.step == step) { found = i; break; }
		}
		if (found >= 0) {
			m_motionIndex = found;
			ToastNotification::ShowSuccess("その動きは、もうあります（選びました）");
		}
		else {
			PushUndo(set);
			BoneMotion m{};
			m.isIdle = choice.isIdle;
			m.actionKind = choice.kind;
			m.visualState = choice.state;
			m.step = step;
			m.loop = choice.isIdle || choice.state != PlayerVisualState::None; //止まっている時・歩きはループ
			m.length = 60;
			set.motions.push_back(std::move(m));
			m_motionIndex = static_cast<int>(set.motions.size()) - 1;
		}
		m_frame = 0;
	}

	//【St7 骨の立ち絵】会話の動き：名前を打って足す（会話の JSON の "expression" にこの名前を書くと、話す時にこの動きになる）
	ImGui::SetNextItemWidth(220.0f);
	ImGui::InputTextWithHint("##newTalk", "会話の動きの名前（例：Normal・Surprised）", m_newTalkName, sizeof(m_newTalkName));
	ImGui::SameLine();
	if (ImGui::Button("会話の動きを足す") && m_newTalkName[0] != '\0') {
		const std::string name = m_newTalkName;
		int found = -1;
		for (int i = 0; i < static_cast<int>(set.motions.size()); ++i) {
			if (set.motions[i].talkName == name) { found = i; break; }
		}
		if (found >= 0) {
			m_motionIndex = found;
			ToastNotification::ShowSuccess("その会話の動きは、もうあります（選びました）");
		}
		else {
			PushUndo(set);
			BoneMotion m{};
			m.talkName = name;
			m.loop = true; //会話の動きは、話している間ずっと回す
			m.length = 60;
			set.motions.push_back(std::move(m));
			m_motionIndex = static_cast<int>(set.motions.size()) - 1;
		}
		m_frame = 0;
	}
	ImGui::SameLine();
	ImGui::TextDisabled("(?)");
	if (ImGui::IsItemHovered()) ImGui::SetTooltip("Normal は話していない時・表情の指定が無い時の動き。\n会話の JSON に \"expression\": \"Surprised\" と書くと、その台詞から Surprised の動きになります。");

	//今の動きの設定（ループ・長さ）と、消す
	if (BoneMotion* m = CurrentMotion(set)) {
		bool loop = m->loop;
		if (ImGui::Checkbox("ループ", &loop)) { PushUndo(set); m = CurrentMotion(set); m->loop = loop; }
		ImGui::SameLine();
		int length = m->length;
		ImGui::SetNextItemWidth(120.0f);
		if (ImGui::InputInt("長さ（フレーム。0＝最後のキーまで）", &length)) {
			PushUndo(set);
			m = CurrentMotion(set);
			m->length = std::clamp(length, 0, 600);
		}
		if (ImGui::Button("この動きを消す")) {
			PushUndo(set);
			set.motions.erase(set.motions.begin() + m_motionIndex);
			m_motionIndex = set.motions.empty() ? -1 : (std::min)(m_motionIndex, static_cast<int>(set.motions.size()) - 1);
			m_frame = 0;
		}
	}
}

//--------------------------------------------------------------------------------------
// ② 再生
//--------------------------------------------------------------------------------------
void BoneAnimEditorWindow::DrawPlayback(BoneMotion* motion)
{
	if (motion == nullptr) {
		m_playing = false;
		return;
	}
	const int len = MotionLength(*motion);

	//再生中は、ゲームと同じ速さ（1秒に60フレーム）で進める（ループしない動きは最後で止まる）
	//★窓を描くたびに1フレーム進めると、描き替えの速い PC ほど速く再生されてしまうので、経過時間で数える★
	if (m_playing) {
		m_playTime += ImGui::GetIO().DeltaTime;
		while (m_playTime >= kFrameSeconds) {
			m_playTime -= kFrameSeconds;
			++m_frame;
			if (m_frame > len) {
				if (motion->loop) m_frame = 0;
				else { m_frame = len; m_playing = false; m_playTime = 0.0f; break; }
			}
		}
	}
	else {
		m_playTime = 0.0f;
	}

	if (ImGui::Button(m_playing ? "停止" : "再生")) m_playing = !m_playing;
	ImGui::SameLine();
	if (ImGui::Button("◀ 1コマ")) { m_playing = false; m_frame = (std::max)(m_frame - 1, 0); }
	ImGui::SameLine();
	if (ImGui::Button("1コマ ▶")) { m_playing = false; m_frame = (std::min)(m_frame + 1, len); }
	ImGui::SameLine();
	ImGui::SetNextItemWidth(-1.0f);
	if (ImGui::SliderInt("##frame", &m_frame, 0, len, "フレーム %d")) m_playing = false;
	m_frame = std::clamp(m_frame, 0, len);
}

//--------------------------------------------------------------------------------------
//【骨アニメ-追加①】骨の選択（主の骨 m_selectedBone と、選んでいる骨の並び m_selectedBones）
//★決まり：並びが空 ⇔ 主が空。主は必ず並びの中にある。2つを書き換えるのは、ここの小関数の中だけ★
//--------------------------------------------------------------------------------------
bool BoneAnimEditorWindow::IsBoneSelected(const std::string& name) const
{
	//C++20：std::ranges::find は、begin／end を書かずに入れ物をそのまま渡せる find
	return std::ranges::find(m_selectedBones, name) != m_selectedBones.end();
}

void BoneAnimEditorWindow::SelectOnlyBone(const std::string& name)
{
	//並びを空にしてその骨だけを入れ、主にする
	m_selectedBones.clear();
	m_selectedBones.push_back(name);
	m_selectedBone = name;
}

void BoneAnimEditorWindow::ToggleBone(const std::string& name)
{
	if (IsBoneSelected(name)) {
		//入っていれば外す（C++20：std::erase は、vector からその値と同じ要素を全部消す）
		std::erase(m_selectedBones, name);
		//外したのが主なら、残りの最後に選んだ骨を主にする（残りが無ければ主も空）
		if (m_selectedBone == name) {
			m_selectedBone = m_selectedBones.empty() ? std::string() : m_selectedBones.back();
		}
		return;
	}
	//入っていなければ後ろに足して主にする
	m_selectedBones.push_back(name);
	m_selectedBone = name;
}

void BoneAnimEditorWindow::MakePrimary(const std::string& name)
{
	//選ばれていない骨は何もしない（選択の中身は変えない）
	if (!IsBoneSelected(name)) return;
	//並びの一番後ろへ移して主にする（「最後に選んだ順」を保つため）
	std::erase(m_selectedBones, name);
	m_selectedBones.push_back(name);
	m_selectedBone = name;
}

void BoneAnimEditorWindow::SelectBoneRange(const BoneSkeletonSetup& setup, const std::string& name)
{
	//主が無ければ、その骨1本だけ
	const auto a = setup.boneByName.find(m_selectedBone);
	const auto b = setup.boneByName.find(name);
	if (m_selectedBone.empty() || a == setup.boneByName.end() || b == setup.boneByName.end()) {
		SelectOnlyBone(name);
		return;
	}
	//主とクリックした骨の番号の間（一覧の並び順）を、まだ入っていなければ足していく（今の選択は消さない）
	const int from = (std::min)(a->second, b->second);
	const int to = (std::max)(a->second, b->second);
	for (int i = from; i <= to; ++i) {
		const std::string& n = setup.bones[static_cast<std::size_t>(i)].name;
		if (IsBoneHidden(n) && n != name) continue; //【骨アニメ-追加②】範囲の中の隠した骨は足さない（クリックした骨そのものは足す）
		if (!IsBoneSelected(n)) m_selectedBones.push_back(n);
	}
	//クリックした骨を主にする（隠していても、一覧でクリックできているので足しておく）
	if (!IsBoneSelected(name)) m_selectedBones.push_back(name);
	MakePrimary(name);
}

void BoneAnimEditorWindow::SelectAllBones(const BoneSkeletonSetup& setup)
{
	//一覧の並び順で、入っていない骨を足す（【骨アニメ-追加②】隠した骨は足さない＝見えない骨が勝手に動く事故を防ぐ）
	std::string firstVisible;
	for (const BoneSetup& bone : setup.bones) {
		if (IsBoneHidden(bone.name)) continue;
		if (firstVisible.empty()) firstVisible = bone.name;
		if (!IsBoneSelected(bone.name)) m_selectedBones.push_back(bone.name);
	}
	//主はそのまま。主が無ければ、隠していない最初の骨を主にする
	if (m_selectedBone.empty() && !firstVisible.empty()) MakePrimary(firstVisible);
	else if (!m_selectedBone.empty()) MakePrimary(m_selectedBone);
}

void BoneAnimEditorWindow::AddChildBones(const BoneSkeletonSetup& setup)
{
	//骨は「親が子より前に並ぶ」（Spine の決まり）ので、上から1回なめて「親が選ばれている骨」を足せば、孫より下まで全部そろう
	const std::string primary = m_selectedBone;
	for (const BoneSetup& bone : setup.bones) {
		if (bone.parent < 0 || bone.parent >= static_cast<int>(setup.bones.size())) continue;
		if (IsBoneHidden(bone.name)) continue; //【骨アニメ-追加②】隠した骨は足さない
		if (IsBoneSelected(setup.bones[static_cast<std::size_t>(bone.parent)].name) && !IsBoneSelected(bone.name)) {
			m_selectedBones.push_back(bone.name);
		}
	}
	//主は変えない（足した骨が後ろに来たので、主を一番後ろへ戻す）
	if (!primary.empty()) MakePrimary(primary);
}

void BoneAnimEditorWindow::ClearBoneSelection()
{
	m_selectedBones.clear();
	m_selectedBone.clear();
}

void BoneAnimEditorWindow::ClickBone(const BoneSkeletonSetup& setup, const std::string& name, bool allowRange)
{
	const ImGuiIO& io = ImGui::GetIO();
	if (io.KeyCtrl) ToggleBone(name);                              //Ctrl：足す／外す
	else if (allowRange && io.KeyShift) SelectBoneRange(setup, name); //Shift（一覧だけ）：範囲
	else SelectOnlyBone(name);                                     //何も押さない：1本だけ（今と同じ）
}

//--------------------------------------------------------------------------------------
//【骨アニメ-追加②】表示の状態（保存しない。閉じた時・キャラが替わった時にふだんへ戻す）
//--------------------------------------------------------------------------------------
void BoneAnimEditorWindow::ResetViewState()
{
	m_hiddenBones.clear();
	m_hiddenSlots.clear();
	m_showBoneLines = true;
	m_showImages = true;
	m_imageAlpha = 1.0f;
	m_treeFilter[0] = '\0';
}

bool BoneAnimEditorWindow::IsBoneHidden(const std::string& name) const
{
	//C++20：contains で「入っているか」を1回で聞ける
	return m_hiddenBones.contains(name);
}

//--------------------------------------------------------------------------------------
//【骨アニメ-追加②】絵の目：隠す／出すを切り替える
//--------------------------------------------------------------------------------------
void BoneAnimEditorWindow::ToggleSlotVisible(const std::string& key)
{
	if (m_hiddenSlots.contains(key)) m_hiddenSlots.erase(key);
	else m_hiddenSlots.insert(key);
}

//--------------------------------------------------------------------------------------
//【骨アニメ-追加②】骨の目：クリック＝その骨だけ切り替え／Shift＋クリック＝その骨より下の骨と絵を、押した骨の新しい状態にそろえる
//--------------------------------------------------------------------------------------
void BoneAnimEditorWindow::ToggleBoneVisible(const BoneSkeletonSetup& setup, int index, bool withChildren)
{
	const std::string& name = setup.bones[static_cast<std::size_t>(index)].name;
	const bool hide = !IsBoneHidden(name); //新しい状態（今見えていれば隠す）

	//その骨（Shift なら下につながる骨も）の印を立てる。骨は「親が子より前」なので、上から1回なめれば孫より下まで届く
	std::vector<bool> under(setup.bones.size(), false);
	under[static_cast<std::size_t>(index)] = true;
	if (withChildren) {
		for (std::size_t i = 0; i < setup.bones.size(); ++i) {
			const int p = setup.bones[i].parent;
			if (p >= 0 && p < static_cast<int>(setup.bones.size()) && under[static_cast<std::size_t>(p)]) under[i] = true;
		}
	}

	//印の付いた骨を、新しい状態にそろえる（1つずつ反転させない＝混ざっていてもまとめて隠れる／出る）
	for (std::size_t i = 0; i < setup.bones.size(); ++i) {
		if (!under[i]) continue;
		const std::string& n = setup.bones[i].name;
		if (hide) {
			m_hiddenBones.insert(n);
			//★隠した骨が選ばれていれば、選択から外す★（見えない骨が「まとめて動かす」等で勝手に動く事故を防ぐ。主の付け替えは ToggleBone の決まり通り）
			if (IsBoneSelected(n)) ToggleBone(n);
		}
		else {
			m_hiddenBones.erase(n);
		}
	}

	//Shift の時は、印の付いた骨に付いている絵もそろえる
	if (withChildren) {
		for (const BoneSlot& slot : setup.slots) {
			if (slot.bone < 0 || slot.bone >= static_cast<int>(under.size()) || !under[static_cast<std::size_t>(slot.bone)]) continue;
			const std::string key = StripMirrorMark(slot.name);
			if (hide) m_hiddenSlots.insert(key);
			else m_hiddenSlots.erase(key);
		}
	}
}

//--------------------------------------------------------------------------------------
// ③ 骨の一覧（【骨アニメ-追加②】骨と絵の木に作り直した）
//--------------------------------------------------------------------------------------
void BoneAnimEditorWindow::DrawBoneList(const BoneSkeletonSetup& setup, const BoneMotion* motion)
{
	ImGui::TextUnformatted("骨と絵（◆＝キーあり。Ctrl：足す／外す・Shift：範囲。●／・＝見える／隠す、Shift＋目＝下も全部）");

	//【骨アニメ-追加①】まとめて選ぶボタンと、選んでいる数
	if (ImGui::Button("全部選ぶ（Ctrl+A）")) SelectAllBones(setup);
	ImGui::SameLine();
	if (ImGui::Button("子の骨も選ぶ")) AddChildBones(setup);
	ImGui::SameLine();
	if (ImGui::Button("選択を外す")) ClearBoneSelection();
	ImGui::SameLine();
	if (m_selectedBones.empty()) ImGui::TextUnformatted("選んでいる骨：なし");
	else ImGui::Text("選んでいる骨：%d 本（主：%s）", static_cast<int>(m_selectedBones.size()), m_selectedBone.c_str());

	//【骨アニメ-追加②】表示の欄（作業中の見た目だけ。保存しない・ゲームには出ない）
	ImGui::Checkbox("骨の線", &m_showBoneLines);
	ImGui::SameLine();
	ImGui::Checkbox("絵", &m_showImages);
	ImGui::SameLine();
	ImGui::SetNextItemWidth(160.0f);
	ImGui::SliderFloat("絵の濃さ", &m_imageAlpha, 0.1f, 1.0f, "%.1f");

	//名前で絞る欄
	ImGui::SetNextItemWidth(-1.0f);
	ImGui::InputTextWithHint("##treeFilter", "名前で絞る（大文字・小文字は問わない）", m_treeFilter, IM_ARRAYSIZE(m_treeFilter));

	//----- 木の下ごしらえ（毎フレーム骨組みから作る。85本・99枚なので軽い）-----
	const std::size_t boneCount = setup.bones.size();
	m_treeChildren.assign(boneCount, {});
	m_treeSlots.assign(boneCount, {});
	for (std::size_t i = 0; i < boneCount; ++i) {
		const int p = setup.bones[i].parent;
		if (p >= 0 && p < static_cast<int>(boneCount)) m_treeChildren[static_cast<std::size_t>(p)].push_back(static_cast<int>(i));
	}
	for (std::size_t s = 0; s < setup.slots.size(); ++s) {
		const int b = setup.slots[s].bone;
		if (b >= 0 && b < static_cast<int>(boneCount)) m_treeSlots[static_cast<std::size_t>(b)].push_back(static_cast<int>(s));
	}

	//小文字にそろえる（C++20：ranges 版の transform。tolower は unsigned char に直してから呼ぶ＝日本語などの負の値で未定義にしない）
	auto lower = [](std::string s) {
		std::ranges::transform(s, s.begin(), [](char c) { return static_cast<char>(std::tolower(static_cast<unsigned char>(c))); });
		return s;
		};
	const std::string filter = lower(m_treeFilter);
	m_treeFiltering = !filter.empty();
	m_treeSlotOrderBuild.clear(); //【骨アニメ-追加⑤】木を描きながら、見えている絵の行を集め直す（Shift の範囲は、前のフレームで集め終えた並びを使う）
	m_treeVisible.assign(boneCount, !m_treeFiltering);
	m_treeSlotVisible.assign(setup.slots.size(), !m_treeFiltering);
	if (m_treeFiltering) {
		//骨の名前に文字を含む骨、絵の名前か付いている骨の名前に文字を含む絵
		//（C++20 には std::string::contains が無い（C++23）ので find で調べる）
		for (std::size_t i = 0; i < boneCount; ++i) {
			const bool boneHit = lower(setup.bones[i].name).find(filter) != std::string::npos;
			if (boneHit) m_treeVisible[i] = true;
			for (int s : m_treeSlots[i]) {
				const bool slotHit = boneHit || lower(StripMirrorMark(setup.slots[static_cast<std::size_t>(s)].name)).find(filter) != std::string::npos;
				if (slotHit) { m_treeSlotVisible[static_cast<std::size_t>(s)] = true; m_treeVisible[i] = true; }
			}
		}
		//下から上へ：出る骨の親も出す（親が子より前に並ぶので、1回で root まで届く）
		for (std::size_t i = boneCount; i-- > 0;) {
			const int p = setup.bones[i].parent;
			if (m_treeVisible[i] && p >= 0 && p < static_cast<int>(boneCount)) m_treeVisible[static_cast<std::size_t>(p)] = true;
		}
	}

	//----- 木を描く（親の無い骨から順に）-----
	if (ImGui::BeginChild("##boneTree", ImVec2(0.0f, 260.0f), ImGuiChildFlags_Borders)) {
		for (std::size_t i = 0; i < boneCount; ++i) {
			if (setup.bones[i].parent < 0) DrawBoneTreeNode(setup, motion, static_cast<int>(i), 0);
		}
	}
	ImGui::EndChild();
	m_treeSlotOrder = m_treeSlotOrderBuild; //【骨アニメ-追加⑤】集め終えた並びを、次のフレームの Shift の範囲に使う
}

//--------------------------------------------------------------------------------------
//【骨アニメ-追加②】木の骨1つの行（先に付いている絵の行、次に子の骨の行を描く。子へは自分を呼ぶ＝再帰）
//--------------------------------------------------------------------------------------
void BoneAnimEditorWindow::DrawBoneTreeNode(const BoneSkeletonSetup& setup, const BoneMotion* motion, int index, int depth)
{
	const std::size_t i = static_cast<std::size_t>(index);
	if (!m_treeVisible[i]) return; //絞っていて出さない骨
	const std::string& name = setup.bones[i].name;

	//★行ごとに違う ID を積む★（目のボタンはどの行も同じ字なので、積まないと別の行が反応する）
	ImGui::PushID(index);

	//目のマーク（Shift＋クリックで、下の骨と絵もそろえる）
	if (ImGui::SmallButton(IsBoneHidden(name) ? "・" : "●")) ToggleBoneVisible(setup, index, ImGui::GetIO().KeyShift);
	ImGui::SameLine();

	//開き具合：絞っている時は全部開く／ふだんは深さ 0・1 だけ最初に開く
	if (m_treeFiltering) ImGui::SetNextItemOpen(true, ImGuiCond_Always);
	else ImGui::SetNextItemOpen(depth < 2, ImGuiCond_Once);

	//行（キーがあれば ◆。選んでいる骨はハイライト。子も絵も無ければ葉）
	bool hasKey = false;
	if (motion != nullptr) {
		const auto it = motion->bones.find(name);
		hasKey = (it != motion->bones.end() && !KeyFrames(it->second).empty());
	}
	const std::string label = (hasKey ? "◆ " : "") + name;
	ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_SpanAvailWidth;
	if (IsBoneSelected(name)) flags |= ImGuiTreeNodeFlags_Selected;
	if (m_treeChildren[i].empty() && m_treeSlots[i].empty()) flags |= ImGuiTreeNodeFlags_Leaf;
	const bool open = ImGui::TreeNodeEx(label.c_str(), flags);

	//クリックで選ぶ（三角で開いた時は選ばない）。Ctrl／Shift は追加①と同じ
	if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen()) ClickBone(setup, name, true);

	if (open) {
		//先に絵の行
		for (int s : m_treeSlots[i]) {
			if (!m_treeSlotVisible[static_cast<std::size_t>(s)]) continue;
			const std::string key = StripMirrorMark(setup.slots[static_cast<std::size_t>(s)].name); //R_ を外した名前（左右で同じ名前にする）
			ImGui::PushID(10000 + s); //骨の番号とぶつからない ID
			if (ImGui::SmallButton(m_hiddenSlots.contains(key) ? "・" : "●")) ToggleSlotVisible(key);
			ImGui::SameLine();
			bool slotKey = false;
			if (motion != nullptr) {
				const auto it = motion->slots.find(key);
				slotKey = (it != motion->slots.end() && !SlotKeyFrames(it->second).empty());
			}
			const std::string slotLabel = std::string(slotKey ? "◆ " : "") + "絵: " + key;
			ImGuiTreeNodeFlags slotFlags = ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen | ImGuiTreeNodeFlags_SpanAvailWidth;
			if (IsSlotSelected(key)) slotFlags |= ImGuiTreeNodeFlags_Selected; //【骨アニメ-追加⑤】選んでいる枠は全部ハイライト
			ImGui::TreeNodeEx(slotLabel.c_str(), slotFlags); //NoTreePushOnOpen なので TreePop は呼ばない
			m_treeSlotOrderBuild.push_back(key); //【骨アニメ-追加⑤】見えている絵の行の並び（Shift の範囲に使う）
			//絵の行のクリック：何も押さない＝付いている骨を1本と、その枠を1枚選ぶ
			//【骨アニメ-追加⑤】（追加②からの変更）Ctrl／Shift は枠だけに効き、骨の選択は変えない
			if (ImGui::IsItemClicked()) {
				const ImGuiIO& io = ImGui::GetIO();
				if (io.KeyCtrl) ToggleSlot(key);
				else if (io.KeyShift) SelectSlotRange(m_treeSlotOrder, key);
				else {
					SelectOnlyBone(name);
					SelectOnlySlot(key);
				}
			}
			ImGui::PopID();
		}
		//次に子の骨の行（1段深く）
		for (int c : m_treeChildren[i]) DrawBoneTreeNode(setup, motion, c, depth + 1);
		ImGui::TreePop();
	}

	ImGui::PopID();
}

//--------------------------------------------------------------------------------------
// ③ 選んだ骨の値（つまみを動かすと、今のフレームにキーが打たれる）
//--------------------------------------------------------------------------------------
void BoneAnimEditorWindow::DrawBoneValues(BoneMotionSet& set, BoneMotion& motionRef)
{
	BoneMotion* motion = &motionRef;
	BoneTimeline empty{};
	const auto it = motion->bones.find(m_selectedBone);
	const BoneTimeline& t = (it != motion->bones.end()) ? it->second : empty;

	//今のフレームの値（止まった形からの差。ゲームと同じ関数で求める）
	float rot = 0.0f;
	float move[2]{};
	float scale[2]{};
	SampleBonePose(*motion, m_selectedBone, m_frame, rot, move[0], move[1], scale[0], scale[1]); //【骨アニメ-追加①】小関数にまとめた（値は今までと同じ）
	const bool hasKeyHere = KeyFrames(t).contains(m_frame);

	ImGui::Text("選んだ骨：%s　（フレーム %d に%s）", m_selectedBone.c_str(), m_frame, hasKeyHere ? "キーあり" : "キー無し");

	//【骨アニメ-追加①】つまみの切り替え（切＝主の骨だけ／入＝動かした量を、選んだ骨それぞれに配る）
	const bool multi = (m_selectedBones.size() >= 2);
	ImGui::Checkbox("選んだ骨をまとめて動かす", &m_moveTogether);
	ImGui::SameLine();
	ImGui::TextDisabled("※子の骨も選んでいると、曲がりが重なります");
	const bool together = m_moveTogether && multi;

	//【骨アニメ-追加①】主以外の選んだ骨に、動かした量を配る（kind：0＝回転・1＝移動・2＝大きさ）
	//「動かす前の値」と「今の値」の差（大きさは比）を、それぞれの骨の今の値に足す（掛ける）。つまみは毎フレーム少しずつ動くので、毎フレームの差を配れば同じ速さでついて来る
	auto spread = [&](int kind, const float* before, const float* after) {
		if (!together) return;
		for (const std::string& name : m_selectedBones) {
			if (name == m_selectedBone) continue; //主の骨は、つまみの値をそのまま打ってある
			float r = 0.0f, mx = 0.0f, my = 0.0f, sx = 1.0f, sy = 1.0f;
			SampleBonePose(*motion, name, m_frame, r, mx, my, sx, sy);
			BoneTimeline& w = motion->bones[name];
			if (kind == 0) {
				SetKey1(w.rotate, m_frame, r + (after[0] - before[0]), m_keyCurve);
			}
			else if (kind == 1) {
				SetKey2(w.translate, m_frame, mx + (after[0] - before[0]), my + (after[1] - before[1]), m_keyCurve);
			}
			else {
				//大きさは「掛ける」値なので比で配る（元が 0 に近いと比が求められないので、その時だけ差を足す）
				auto apply = [](float now, float b, float a) { return (std::fabs(b) >= 0.0001f) ? now * (a / b) : now + (a - b); };
				SetKey2(w.scale, m_frame, apply(sx, before[0], after[0]), apply(sy, before[1], after[1]), m_keyCurve);
			}
		}
		};

	//つまみを掴んだ瞬間に「元に戻す」用の写しを取り（★書き換える前に★）、動かしている間はキーを書き換える
	//（ImGui は、つまみを描いた後でないと「今掴んだか」が分からないので、値は一度ローカルで受けてから順番に処理する）
	m_playing = m_playing && !ImGui::IsAnyItemActive();

	const float rot0 = rot; //【骨アニメ-追加①】動かす前の値（まとめて動かす時の差に使う）
	bool changed = ImGui::DragFloat("回転（度・足す）", &rot, 0.5f);
	if (ImGui::IsItemActivated()) PushUndo(set);
	if (changed) { motion = CurrentMotion(set); SetKey1(motion->bones[m_selectedBone].rotate, m_frame, rot, m_keyCurve); spread(0, &rot0, &rot); }

	const float move0[2] = { move[0], move[1] };
	changed = ImGui::DragFloat2("移動（ピクセル・足す）", move, 0.25f);
	if (ImGui::IsItemActivated()) PushUndo(set);
	if (changed) { motion = CurrentMotion(set); SetKey2(motion->bones[m_selectedBone].translate, m_frame, move[0], move[1], m_keyCurve); spread(1, move0, move); }

	const float scale0[2] = { scale[0], scale[1] };
	changed = ImGui::DragFloat2("大きさ（倍・掛ける）", scale, 0.01f);
	if (ImGui::IsItemActivated()) PushUndo(set);
	if (changed) { motion = CurrentMotion(set); SetKey2(motion->bones[m_selectedBone].scale, m_frame, scale[0], scale[1], m_keyCurve); spread(2, scale0, scale); }

	//新しく打つキーの補間（と、このフレームのキーの補間を替える）
	//【骨アニメ-追加①】選んでいる骨のうち、今のフレームにキーがある骨すべての補間を替える（写しは1回だけ）
	int curve = static_cast<int>(m_keyCurve);
	ImGui::SetNextItemWidth(260.0f);
	if (ImGui::Combo("補間", &curve, kCurveLabels, IM_ARRAYSIZE(kCurveLabels))) {
		m_keyCurve = static_cast<BoneCurve>(curve);
		std::vector<std::string> keyed; //今のフレームにキーがある、選んでいる骨
		for (const std::string& name : m_selectedBones) {
			const auto k = motion->bones.find(name);
			if (k != motion->bones.end() && KeyFrames(k->second).contains(m_frame)) keyed.push_back(name);
		}
		if (!keyed.empty()) {
			PushUndo(set);
			motion = CurrentMotion(set);
			for (const std::string& name : keyed) SetCurveAt(motion->bones[name], m_frame, m_keyCurve);
		}
	}

	//今の値でキーを打つ・このフレームのキーを消す（主の骨1本）
	if (ImGui::Button("今の値でキーを打つ")) {
		PushUndo(set);
		motion = CurrentMotion(set);
		BoneTimeline& w = motion->bones[m_selectedBone];
		SetKey1(w.rotate, m_frame, rot, m_keyCurve);
		SetKey2(w.translate, m_frame, move[0], move[1], m_keyCurve);
		SetKey2(w.scale, m_frame, scale[0], scale[1], m_keyCurve);
	}
	ImGui::SameLine();
	if (ImGui::Button("このフレームのキーを消す") && hasKeyHere) {
		PushUndo(set);
		motion = CurrentMotion(set);
		RemoveKeysAt(motion->bones[m_selectedBone], m_frame);
	}

	//【骨アニメ-追加①】2本以上選んでいる時だけ：まとめてキーを打つ・消す（写しは押す前に1回だけ）
	if (multi) {
		const int count = static_cast<int>(m_selectedBones.size());
		const std::string keyLabel = "選んだ " + std::to_string(count) + " 本に、今の姿でキーを打つ###keyAllSelected";
		if (ImGui::Button(keyLabel.c_str())) {
			PushUndo(set);
			motion = CurrentMotion(set);
			for (const std::string& name : m_selectedBones) {
				//その骨の今の値で、回転・移動・大きさの3つにキーを打つ（姿は変わらない＝印を打って固定するだけ）
				float r = 0.0f, mx = 0.0f, my = 0.0f, sx = 1.0f, sy = 1.0f;
				SampleBonePose(*motion, name, m_frame, r, mx, my, sx, sy);
				BoneTimeline& w = motion->bones[name];
				SetKey1(w.rotate, m_frame, r, m_keyCurve);
				SetKey2(w.translate, m_frame, mx, my, m_keyCurve);
				SetKey2(w.scale, m_frame, sx, sy, m_keyCurve);
			}
		}
		ImGui::SameLine();
		const std::string delLabel = "選んだ " + std::to_string(count) + " 本の、このフレームのキーを消す###delAllSelected";
		if (ImGui::Button(delLabel.c_str())) {
			//消すキーが1つも無ければ、写しも取らない
			bool any = false;
			for (const std::string& name : m_selectedBones) {
				const auto k = motion->bones.find(name);
				if (k != motion->bones.end() && KeyFrames(k->second).contains(m_frame)) { any = true; break; }
			}
			if (any) {
				PushUndo(set);
				motion = CurrentMotion(set);
				for (const std::string& name : m_selectedBones) {
					//★[] でなく find で引く★（[] は無い骨の空の行を作り、保存のファイルにも空の骨が書かれてしまう）
					const auto k = motion->bones.find(name);
					if (k != motion->bones.end()) RemoveKeysAt(k->second, m_frame);
				}
			}
		}
	}
}

//--------------------------------------------------------------------------------------
// ④ 時間軸
//--------------------------------------------------------------------------------------
void BoneAnimEditorWindow::DrawTimeline(BoneMotionSet& set, BoneMotion& motion, const BoneSkeletonSetup& setup)
{
	//【骨アニメ-3b】行は「骨」と「枠」の2種類。骨の行：キーのある骨と選んでいる骨／枠の行：キーのある枠と選んでいる枠
	struct Row { bool isSlot; std::string name; };
	std::vector<Row> rows;
	for (const BoneSetup& bone : setup.bones) {
		const auto it = motion.bones.find(bone.name);
		const bool hasKey = (it != motion.bones.end() && !KeyFrames(it->second).empty());
		if (hasKey || IsBoneSelected(bone.name)) rows.push_back({ false, bone.name }); //【骨アニメ-追加①】選んでいる骨は全部、キーが無くても行を出す
	}
	for (const BoneSlot& slot : setup.slots) {
		const std::string key = StripMirrorMark(slot.name);
		const auto it = motion.slots.find(key);
		const bool hasKey = (it != motion.slots.end() && !SlotKeyFrames(it->second).empty());
		if (hasKey || IsSlotSelected(key)) rows.push_back({ true, key }); //【骨アニメ-追加⑤】選んでいる枠は全部、キーが無くても行を出す
	}

	//その行のキーのあるフレーム
	auto rowFrames = [&](const BoneMotion& m, const Row& row) {
		if (row.isSlot) {
			const auto it = m.slots.find(row.name);
			return (it != m.slots.end()) ? SlotKeyFrames(it->second) : std::set<int>{};
		}
		const auto it = m.bones.find(row.name);
		return (it != m.bones.end()) ? KeyFrames(it->second) : std::set<int>{};
	};

	const int len = MotionLength(motion);

	//【骨アニメ-追加③】範囲を 0〜長さに収め、始め＞終わりなら入れ替える（動きを替えた時・欄に範囲外を打った時も、ここで毎フレーム収まる）
	m_rangeStart = std::clamp(m_rangeStart, 0, len);
	m_rangeEnd = std::clamp(m_rangeEnd, 0, len);
	if (m_rangeStart > m_rangeEnd) std::swap(m_rangeStart, m_rangeEnd);
	const float labelW = 170.0f, rowH = 18.0f, headerH = 18.0f;
	const float width = (std::max)(ImGui::GetContentRegionAvail().x, labelW + 60.0f);

	//【骨アニメ-4】Act17 の段がある動き（通常攻撃・スマッシュ・チェイス）は、目盛りの下に「判定・受付」の帯の行を足す
	StepTimelineInfo bandInfo;
	const bool hasBand = (CurrentStepData(motion, bandInfo) != nullptr);
	const float bandH = hasBand ? 16.0f : 0.0f;

	ImGui::TextUnformatted("時間軸（クリック：そのフレームへ／◆ をドラッグ：キーを前後に動かす／右クリック：消す／Shift+ドラッグ：範囲。黄＝骨、緑＝枠）");
	const ImVec2 top = ImGui::GetCursorScreenPos();
	const float gridX = top.x + labelW;
	const float gridW = width - labelW - 6.0f;
	const float px = gridW / static_cast<float>((std::max)(len, 1));
	const float rowsTop = top.y + headerH + bandH; //【骨アニメ-4】骨・枠の行が始まる高さ
	const float height = headerH + bandH + rowH * static_cast<float>((std::max)(rows.size(), std::size_t(1))) + 4.0f;
	ImGui::InvisibleButton("##timeline", ImVec2(width, height));
	const bool activated = ImGui::IsItemActivated();
	const bool active = ImGui::IsItemActive();
	const bool deactivated = ImGui::IsItemDeactivated();

	//マウスの位置 → フレーム・行
	const ImVec2 mouse = ImGui::GetIO().MousePos;
	const int frameAtMouse = std::clamp(static_cast<int>(std::lround((mouse.x - gridX) / px)), 0, len);
	const int rowAtMouse = static_cast<int>(std::floor((mouse.y - rowsTop) / rowH));
	auto frameX = [&](int f) { return gridX + px * static_cast<float>(f); };

	//【骨アニメ-追加①】マウスの下の行の ◆（横 5 ピクセル以内）のフレーム。無ければ -1（左のつかみ・右クリックの両方で使う）
	auto keyAtMouse = [&](const Row& row) {
		for (int f : rowFrames(motion, row)) {
			if (std::fabs(frameX(f) - mouse.x) <= 5.0f) return f;
		}
		return -1;
		};

	//【骨アニメ-追加③】押した瞬間に Shift（Ctrl なし）なら、範囲を引き始める（★一番上で分ける★：行の選択・◆・今のフレームは変えない）
	//（追加①までの「時間軸の行の Shift＝何も押さないのと同じ」は、ここで「範囲を引く」に変わった）
	if (activated && ImGui::GetIO().KeyShift && !ImGui::GetIO().KeyCtrl) {
		m_playing = false;
		m_rangeDragging = true;
		m_rangeAnchor = frameAtMouse;
		m_rangeStart = m_rangeEnd = frameAtMouse;
		m_rangeVisible = true;
	}
	//押した瞬間：◆ の上ならドラッグ開始、そうでなければそのフレームへ（行の骨・枠を選ぶ）
	else if (activated) {
		m_playing = false;
		bool grabbed = false;
		if (rowAtMouse >= 0 && rowAtMouse < static_cast<int>(rows.size())) {
			const Row& row = rows[rowAtMouse];
			const bool ctrl = ImGui::GetIO().KeyCtrl;
			//【骨アニメ-追加⑤】枠の行も骨の行と同じ決まり（Ctrl：足す／外す・選ばれている枠は主だけ替える・ほかは1枚だけ）
			if (row.isSlot) {
				if (ctrl) ToggleSlot(row.name);
				else if (IsSlotSelected(row.name)) MakePrimarySlot(row.name);
				else SelectOnlySlot(row.name);
			}
			//【骨アニメ-追加①】骨の行：Ctrl なら足す／外す。そうでなければ、もう選ばれている骨は選択を崩さず主だけ替え（◆ をまとめて掴めるように）、選ばれていない骨は1本だけにする
			else if (ctrl) ClickBone(setup, row.name, false);
			else if (IsBoneSelected(row.name)) MakePrimary(row.name);
			else SelectOnlyBone(row.name);

			//【骨アニメ-追加①】Ctrl を押している時は ◆ をつかまない（選択の足す／外すだけ）
			const int f = ctrl ? -1 : keyAtMouse(row);
			if (f >= 0) {
				m_draggingKey = true; m_dragIsSlot = row.isSlot; m_dragBone = row.name; m_dragFromFrame = f; grabbed = true;
				//【骨アニメ-追加①】選んでいる骨の行で、2本以上選んでいれば、選んだ骨のキーをまとめて動かす（つかんだ時に決める）
				m_dragGroup = row.isSlot ? (IsSlotSelected(row.name) && m_selectedSlots.size() >= 2)  //【骨アニメ-追加⑤】枠の行も同じ
					: (IsBoneSelected(row.name) && m_selectedBones.size() >= 2);
			}
		}
		if (!grabbed) m_frame = frameAtMouse;
	}

	//【骨アニメ-追加①】右クリック：◆ の上ならメニューを出す（選択も今のフレームも変えない）
	if (ImGui::IsItemHovered() && ImGui::IsMouseClicked(ImGuiMouseButton_Right) &&
		rowAtMouse >= 0 && rowAtMouse < static_cast<int>(rows.size())) {
		const Row& row = rows[rowAtMouse];
		const int f = keyAtMouse(row);
		if (f >= 0) {
			m_contextIsSlot = row.isSlot;
			m_contextName = row.name;
			m_contextFrame = f;
			ImGui::OpenPopup("##keyMenu");
		}
	}
	if (ImGui::BeginPopup("##keyMenu")) {
		ImGui::Text("%s　フレーム %d", m_contextName.c_str(), m_contextFrame);
		ImGui::Separator();
		if (ImGui::MenuItem("このキーを消す")) {
			PushUndo(set);
			m_playing = false;
			BoneMotion* m = CurrentMotion(set);
			//★[] でなく find で引く★（メニューを出している間に元に戻す等で消えているかもしれない・空の行を作らないため）
			if (m_contextIsSlot) {
				const auto s = m->slots.find(m_contextName);
				if (s != m->slots.end()) RemoveSlotKeysAt(s->second, m_contextFrame);
			}
			else {
				const auto b = m->bones.find(m_contextName);
				if (b != m->bones.end()) RemoveKeysAt(b->second, m_contextFrame);
			}
		}
		if (!m_contextIsSlot && IsBoneSelected(m_contextName) && m_selectedBones.size() >= 2) {
			if (ImGui::MenuItem("選んだ骨の、このフレームのキーを消す")) {
				PushUndo(set);
				m_playing = false;
				BoneMotion* m = CurrentMotion(set);
				for (const std::string& name : m_selectedBones) {
					const auto b = m->bones.find(name);
					if (b != m->bones.end()) RemoveKeysAt(b->second, m_contextFrame);
				}
			}
		}
		//【骨アニメ-追加⑤】枠の行で、選んでいる枠が2枚以上なら、選んだ枠のまとめ消し（骨とは混ぜない）
		if (m_contextIsSlot && IsSlotSelected(m_contextName) && m_selectedSlots.size() >= 2) {
			if (ImGui::MenuItem("選んだ枠の、このフレームのキーを消す")) {
				PushUndo(set);
				m_playing = false;
				BoneMotion* m = CurrentMotion(set);
				for (const std::string& name : m_selectedSlots) {
					const auto s = m->slots.find(name);
					if (s != m->slots.end()) RemoveSlotKeysAt(s->second, m_contextFrame);
				}
			}
		}
		ImGui::EndPopup();
	}
	//押している間：ドラッグでなければ、フレームをなぞる
	//【骨アニメ-追加③】範囲を引いている間は、フレームを動かさず範囲を伸ばす（押した時に決めた m_rangeDragging で見る＝途中で Shift を離しても続く）
	if (active && m_rangeDragging) {
		m_rangeStart = (std::min)(m_rangeAnchor, frameAtMouse);
		m_rangeEnd = (std::max)(m_rangeAnchor, frameAtMouse);
	}
	else if (active && !m_draggingKey) m_frame = frameAtMouse;
	if (deactivated && m_rangeDragging) m_rangeDragging = false; //範囲はそのまま残る
	//離した瞬間：◆ を動かす（その行のそのフレームのキーをまとめて）
	if (deactivated && m_draggingKey) {
		if (frameAtMouse != m_dragFromFrame) {
			PushUndo(set);
			BoneMotion* m = CurrentMotion(set);
			if (m_dragIsSlot && m_dragGroup) {
				//【骨アニメ-追加⑤】選んでいる枠のうち、元のフレームにキーがある枠すべてを、同じ行き先へ（find で引く＝空の行を作らない）
				for (const std::string& name : m_selectedSlots) {
					const auto s = m->slots.find(name);
					if (s == m->slots.end() || !SlotKeyFrames(s->second).contains(m_dragFromFrame)) continue;
					MoveKeyList(s->second.attachment, m_dragFromFrame, frameAtMouse);
					MoveKeyList(s->second.order, m_dragFromFrame, frameAtMouse);
				}
			}
			else if (m_dragIsSlot) {
				SlotTimeline& t = m->slots[m_dragBone];
				MoveKeyList(t.attachment, m_dragFromFrame, frameAtMouse);
				MoveKeyList(t.order, m_dragFromFrame, frameAtMouse);
			}
			else if (m_dragGroup) {
				//【骨アニメ-追加①】選んでいる骨のうち、元のフレームにキーがある骨すべてを、同じ行き先へ動かす（find で引く＝空の行を作らない）
				for (const std::string& name : m_selectedBones) {
					const auto b = m->bones.find(name);
					if (b == m->bones.end() || !KeyFrames(b->second).contains(m_dragFromFrame)) continue;
					MoveKeyList(b->second.rotate, m_dragFromFrame, frameAtMouse);
					MoveKeyList(b->second.translate, m_dragFromFrame, frameAtMouse);
					MoveKeyList(b->second.scale, m_dragFromFrame, frameAtMouse);
				}
			}
			else {
				BoneTimeline& t = m->bones[m_dragBone];
				MoveKeyList(t.rotate, m_dragFromFrame, frameAtMouse);
				MoveKeyList(t.translate, m_dragFromFrame, frameAtMouse);
				MoveKeyList(t.scale, m_dragFromFrame, frameAtMouse);
			}
			m_frame = frameAtMouse;
		}
		m_draggingKey = false;
		m_dragGroup = false;
	}

	//【骨アニメ-追加①】ドラッグで動いている行か（つかんだ行、まとめて動かす時は「選んでいる骨で、元のフレームにキーがある行」すべて）
	//描く所の2か所（元の ◆ を飛ばす・行き先に橙の ◆ を描く）で使う
	auto isMovingRow = [&](const Row& row) {
		if (!m_draggingKey) return false;
		if (m_dragGroup) {
			//【骨アニメ-追加⑤】つかんだ行と同じ種類（骨／枠）の、選んでいて元のフレームにキーがある行
			if (row.isSlot != m_dragIsSlot) return false;
			const bool selectedRow = row.isSlot ? IsSlotSelected(row.name) : IsBoneSelected(row.name);
			return selectedRow && rowFrames(motion, row).contains(m_dragFromFrame);
		}
		return row.isSlot == m_dragIsSlot && row.name == m_dragBone;
		};

	//----- 描く -----
	ImDrawList* dl = ImGui::GetWindowDrawList();
	dl->AddRectFilled(top, ImVec2(top.x + width, top.y + height), IM_COL32(25, 25, 30, 255));

	//目盛り（10フレームごとに数字）
	for (int f = 0; f <= len; ++f) {
		const float x = frameX(f);
		const bool major = (f % 10 == 0);
		dl->AddLine(ImVec2(x, top.y + (major ? 2.0f : 10.0f)), ImVec2(x, top.y + headerH), IM_COL32(120, 120, 130, 255));
		if (major) dl->AddText(ImVec2(x + 2.0f, top.y), IM_COL32(180, 180, 190, 255), std::to_string(f).c_str());
	}

	//【骨アニメ-4】判定・受付の帯（読むだけ）
	if (hasBand) DrawStepBand(motion, dl, top.x, gridX, top.x + width, top.y + headerH, bandH, px, len);

	//行（名前と ◆。枠の行は「枠:」を付け、◆ を緑にする）
	const BoneMotion& view = *CurrentMotion(set);
	for (std::size_t r = 0; r < rows.size(); ++r) {
		const Row& row = rows[r];
		const float y = rowsTop + rowH * static_cast<float>(r);
		const bool selected = row.isSlot ? (row.name == m_selectedSlot) : (row.name == m_selectedBone);
		const bool subSelected = !selected && (row.isSlot ? IsSlotSelected(row.name) : IsBoneSelected(row.name)); //【骨アニメ-追加①⑤】主以外の選んでいる骨・枠
		if (selected) dl->AddRectFilled(ImVec2(top.x, y), ImVec2(top.x + width, y + rowH), IM_COL32(60, 60, 90, 255));
		else if (subSelected) dl->AddRectFilled(ImVec2(top.x, y), ImVec2(top.x + width, y + rowH), IM_COL32(48, 48, 70, 255)); //主より少し薄い色
		else if (r % 2 == 1) dl->AddRectFilled(ImVec2(top.x, y), ImVec2(top.x + width, y + rowH), IM_COL32(35, 35, 42, 255));
	}

	//【骨アニメ-追加③】範囲の帯（行の背景の後・名前と ◆ の前に描く＝◆ が帯の色に染まらない）
	if (m_rangeVisible) {
		const float x0 = frameX(m_rangeStart), x1 = frameX(m_rangeEnd);
		dl->AddRectFilled(ImVec2(x0, top.y), ImVec2(x1, top.y + height), IM_COL32(120, 180, 255, 40));
		dl->AddLine(ImVec2(x0, top.y), ImVec2(x0, top.y + height), IM_COL32(120, 180, 255, 160));
		dl->AddLine(ImVec2(x1, top.y), ImVec2(x1, top.y + height), IM_COL32(120, 180, 255, 160));
	}

	//【骨アニメ-追加③】行の名前と ◆（帯の上に描くため、背景のループと分けた）
	for (std::size_t r = 0; r < rows.size(); ++r) {
		const Row& row = rows[r];
		const float y = rowsTop + rowH * static_cast<float>(r);
		const std::string label = row.isSlot ? ("枠:" + row.name) : row.name;
		dl->PushClipRect(ImVec2(top.x, y), ImVec2(gridX - 4.0f, y + rowH), true);
		dl->AddText(ImVec2(top.x + 4.0f, y + 1.0f), row.isSlot ? IM_COL32(170, 240, 170, 255) : IM_COL32(220, 220, 230, 255), label.c_str());
		dl->PopClipRect();

		const ImU32 keyColor = row.isSlot ? IM_COL32(110, 230, 120, 255) : IM_COL32(255, 210, 80, 255);
		for (int f : rowFrames(view, row)) {
			if (isMovingRow(row) && f == m_dragFromFrame) continue; //ドラッグ中の ◆ は、下で動かした先に描く（【骨アニメ-追加①】まとめて動かす行も全部）
			const float cx = frameX(f), cy = y + rowH * 0.5f;
			dl->AddQuadFilled(ImVec2(cx, cy - 5), ImVec2(cx + 5, cy), ImVec2(cx, cy + 5), ImVec2(cx - 5, cy), keyColor);
		}
	}

	//ドラッグ中の ◆
	if (m_draggingKey) {
		for (std::size_t r = 0; r < rows.size(); ++r) {
			if (!isMovingRow(rows[r])) continue; //【骨アニメ-追加①】まとめて動かす時は、動く行すべてに描く
			const float cx = frameX(frameAtMouse), cy = rowsTop + rowH * (static_cast<float>(r) + 0.5f);
			dl->AddQuadFilled(ImVec2(cx, cy - 6), ImVec2(cx + 6, cy), ImVec2(cx, cy + 6), ImVec2(cx - 6, cy), IM_COL32(255, 120, 80, 255));
		}
	}

	//今のフレームの縦線
	const float nowX = frameX(m_frame);
	dl->AddLine(ImVec2(nowX, top.y), ImVec2(nowX, top.y + height), IM_COL32(255, 80, 80, 255), 2.0f);
}

//--------------------------------------------------------------------------------------
// ⑤ 保存・読み直し・元に戻す
//--------------------------------------------------------------------------------------
void BoneAnimEditorWindow::DrawFileButtons(BoneMotionSet& set)
{
	//【詳細シーン】ステージの中では、専用シーンへ移るボタンを出す（変更が消えないように、保存してから移る）
	if (!m_inDedicatedScene) {
		if (ImGui::Button("アニメーション設定：詳細（保存して専用シーンへ）")) {
			if (!m_dirty || set.Save(m_charaKey)) {
				m_dirty = false;
				m_requestDetail = true;
			}
			else {
				ToastNotification::ShowFailure("保存できなかったので、専用シーンへ移りませんでした");
			}
		}
	}

	if (ImGui::Button("元に戻す（Ctrl+Z）")) Undo(set);
	ImGui::SameLine();
	if (ImGui::Button("やり直し（Ctrl+Y）")) Redo(set);
	ImGui::SameLine();
	if (ImGui::Button("保存")) {
		if (set.Save(m_charaKey)) {
			m_dirty = false;
			ToastNotification::ShowSuccess("骨アニメの動きを保存しました");
		}
		else {
			ToastNotification::ShowFailure("骨アニメの動きを保存できませんでした");
		}
	}
	ImGui::SameLine();
	if (ImGui::Button("読み直し")) {
		//保存していない変更は消える（元に戻すの記録も捨てる）
		set.Load(m_charaKey);
		m_undo.clear();
		m_redo.clear();
		m_dirty = false;
		if (m_motionIndex >= static_cast<int>(set.motions.size())) m_motionIndex = set.motions.empty() ? -1 : 0;
		ToastNotification::ShowSuccess("骨アニメの動きを読み直しました");
	}
}

//--------------------------------------------------------------------------------------
// ⑥ 画面に骨の線を重ね、一時停止中ならクリックで選ぶ
//--------------------------------------------------------------------------------------
void BoneAnimEditorWindow::DrawBoneOverlay(const PlayableCharacter::BoneEditTarget& target, const BoneMotion* motion, bool isPaused)
{
	const ImGuiIO& io = ImGui::GetIO();
	std::vector<BoneSkeleton::ScreenBone> bones;
	if (!target.skeleton->ComputeScreenBones(target.facingRight, motion, m_frame, io.DisplaySize.x, io.DisplaySize.y, bones)) return;

	const BoneSkeletonSetup& setup = target.skeleton->GetSetup(target.facingRight);
	ImDrawList* dl = ImGui::GetForegroundDrawList();

	//選んでいない骨は細い水色、選んだ骨は黄色で描く（根元に点）
	//【骨アニメ-追加①】主の骨は少し橙に寄せて一番太く、最後に描く（ほかの線の下に隠れないように）
	//【骨アニメ-追加②】「骨の線」を切っていれば1本も描かず、画面のクリックでも選ばない（描く条件と当たる条件をそろえる）
	if (!m_showBoneLines) return;

	int primaryIndex = -1;
	for (std::size_t i = 0; i < bones.size(); ++i) {
		const std::string& name = setup.bones[i].name;
		if (IsBoneHidden(name)) continue; //【骨アニメ-追加②】隠した骨は描かない
		if (name == m_selectedBone) { primaryIndex = static_cast<int>(i); continue; }
		const bool selected = IsBoneSelected(name);
		const ImU32 color = selected ? IM_COL32(255, 230, 60, 255) : IM_COL32(120, 220, 255, 160);
		dl->AddLine(ImVec2(bones[i].x0, bones[i].y0), ImVec2(bones[i].x1, bones[i].y1), color, selected ? 2.5f : 1.5f);
		dl->AddCircleFilled(ImVec2(bones[i].x0, bones[i].y0), selected ? 3.0f : 2.0f, color);
	}
	if (primaryIndex >= 0) {
		const std::size_t i = static_cast<std::size_t>(primaryIndex);
		const ImU32 color = IM_COL32(255, 200, 40, 255);
		dl->AddLine(ImVec2(bones[i].x0, bones[i].y0), ImVec2(bones[i].x1, bones[i].y1), color, 3.5f);
		dl->AddCircleFilled(ImVec2(bones[i].x0, bones[i].y0), 3.5f, color);
	}

	//【骨アニメ-追加④】画面の骨のクリックは UpdateBoneTool() の1か所に移した（ここは描くだけ。1回のクリックで選択が二重に変わらないように）
	(void)isPaused;
}

//--------------------------------------------------------------------------------------
//【骨アニメ-3b】姿勢のコピー（static：動き・キャラを替えても貼れる）
//--------------------------------------------------------------------------------------
std::unordered_map<std::string, BoneAnimEditorWindow::PoseValue> BoneAnimEditorWindow::s_poseClipboard;
BoneAnimEditorWindow::RangeClipboard BoneAnimEditorWindow::s_rangeClipboard; //【骨アニメ-追加③】範囲のコピー（static の中身はここに置く）

//【骨アニメ-追加③】写す骨：選んでいれば選んだ骨、何も選んでいなければキーのある骨全部（今までの姿勢のコピーと同じ）
std::vector<std::string> BoneAnimEditorWindow::CopyTargetBones(const BoneMotion& motion) const
{
	if (!m_selectedBones.empty()) return m_selectedBones;
	std::vector<std::string> names;
	for (const auto& [name, t] : motion.bones) {
		if (!KeyFrames(t).empty()) names.push_back(name);
	}
	return names;
}

//--------------------------------------------------------------------------------------
//【骨アニメ-3b】枠（絵の差し替え・表示順）の欄
//--------------------------------------------------------------------------------------
void BoneAnimEditorWindow::DrawSlotPanel(BoneMotionSet& set, BoneMotion& motionRef, const BoneSkeletonSetup& setup)
{
	//枠の一覧（描く順番。先頭が一番奥。◆＝キーあり）
	ImGui::TextUnformatted("枠（上ほど奥に描く。◆＝キーあり。Ctrl：足す／外す・Shift：範囲）");

	//【骨アニメ-追加⑤】まとめて選ぶボタンと、選んでいる数
	if (ImGui::Button("全部選ぶ###slotAll")) SelectAllSlots(setup);
	ImGui::SameLine();
	if (ImGui::Button("選択を外す###slotClear")) ClearSlotSelection();
	ImGui::SameLine();
	if (m_selectedSlots.empty()) ImGui::TextUnformatted("選んでいる枠：なし");
	else ImGui::Text("選んでいる枠：%d 枚（主：%s）", static_cast<int>(m_selectedSlots.size()), m_selectedSlot.c_str());

	//一覧の並び順の名前（R_ を外した形。Shift の範囲に使う）
	std::vector<std::string> slotOrder;
	for (const BoneSlot& slot : setup.slots) slotOrder.push_back(StripMirrorMark(slot.name));

	if (ImGui::BeginListBox("##slots", ImVec2(-1.0f, 150.0f))) {
		for (const BoneSlot& slot : setup.slots) {
			const std::string key = StripMirrorMark(slot.name);
			const auto it = motionRef.slots.find(key);
			const bool hasKey = (it != motionRef.slots.end() && !SlotKeyFrames(it->second).empty());
			const std::string label = (hasKey ? "◆ " : "　 ") + slot.name;
			//【骨アニメ-追加⑤】選んでいる枠は全部ハイライト。Ctrl：足す／外す・Shift：範囲・なし：1枚だけ
			if (ImGui::Selectable(label.c_str(), IsSlotSelected(key))) {
				const ImGuiIO& io = ImGui::GetIO();
				if (io.KeyCtrl) ToggleSlot(key);
				else if (io.KeyShift) SelectSlotRange(slotOrder, key);
				else SelectOnlySlot(key);
			}
		}
		ImGui::EndListBox();
	}
	if (m_selectedSlot.empty()) return;

	//選んでいる枠の番号（この向きの骨組みでの）
	const auto s = setup.slotByKey.find(m_selectedSlot);
	if (s == setup.slotByKey.end()) {
		ImGui::TextUnformatted("この向きの骨組みには、この枠がありません。");
		return;
	}
	const int slotIndex = s->second;
	const int slotCount = static_cast<int>(setup.slots.size());

	BoneMotion* motion = &motionRef;
	const auto tIt = motion->slots.find(m_selectedSlot);
	const SlotTimeline empty{};
	const SlotTimeline& t = (tIt != motion->slots.end()) ? tIt->second : empty;

	//----- 絵の差し替え -----
	//今のフレームで出ている絵：キーがあればその絵（"" は非表示）、無ければ止まった形の絵
	std::string currentName;
	bool hidden = false;
	if (const BoneAttachmentKey* k = LatestKeyAt(t.attachment, m_frame)) {
		hidden = k->name.empty();
		currentName = k->name;
	}
	else {
		const int region = setup.slots[slotIndex].region;
		hidden = (region < 0);
		if (region >= 0) currentName = StripMirrorMark(setup.regions[region].name);
	}

	//選べる絵（この枠に入っている絵。R_ を外した名前）
	std::vector<std::string> names;
	for (const auto& [name, region] : setup.slotAttachments[slotIndex]) names.push_back(name);
	std::sort(names.begin(), names.end());

	ImGui::Text("選んだ枠：%s　（フレーム %d）", m_selectedSlot.c_str(), m_frame);
	if (m_selectedSlots.size() >= 2) ImGui::TextDisabled("（絵の名前・表示順は、主の枠だけに効きます）"); //【骨アニメ-追加⑤】絵の名前は枠ごとに違うため
	const std::string preview = hidden ? std::string("（非表示）") : currentName;
	if (ImGui::BeginCombo("絵（選ぶとキーを打つ）", preview.c_str())) {
		if (ImGui::Selectable("（非表示）", hidden)) {
			PushUndo(set);
			motion = CurrentMotion(set);
			SetAttachmentKey(motion->slots[m_selectedSlot].attachment, m_frame, "");
		}
		for (const std::string& name : names) {
			if (ImGui::Selectable(name.c_str(), !hidden && name == currentName)) {
				PushUndo(set);
				motion = CurrentMotion(set);
				SetAttachmentKey(motion->slots[m_selectedSlot].attachment, m_frame, name);
			}
		}
		ImGui::EndCombo();
	}

	//----- 表示順 -----
	//今の位置：キーがあればその値、無ければ止まった形の並びの位置
	int order = slotIndex;
	if (const BoneOrderKey* k = LatestKeyAt(t.order, m_frame)) order = k->index;
	ImGui::SetNextItemWidth(140.0f);
	const std::string orderLabel = "何番目に描くか（0＝一番奥・" + std::to_string(slotCount - 1) + "＝一番手前）";
	if (ImGui::InputInt(orderLabel.c_str(), &order)) {
		PushUndo(set);
		motion = CurrentMotion(set);
		SetOrderKey(motion->slots[m_selectedSlot].order, m_frame, std::clamp(order, 0, slotCount - 1));
	}
	if (ImGui::Button("一番奥へ（キー）")) {
		PushUndo(set);
		motion = CurrentMotion(set);
		SetOrderKey(motion->slots[m_selectedSlot].order, m_frame, 0);
	}
	ImGui::SameLine();
	if (ImGui::Button("一番手前へ（キー）")) {
		PushUndo(set);
		motion = CurrentMotion(set);
		SetOrderKey(motion->slots[m_selectedSlot].order, m_frame, slotCount - 1);
	}

	//このフレームのキーを消す
	const bool hasKeyHere = SlotKeyFrames(t).contains(m_frame);
	if (ImGui::Button("このフレームの枠のキーを消す") && hasKeyHere) {
		PushUndo(set);
		motion = CurrentMotion(set);
		RemoveSlotKeysAt(motion->slots[m_selectedSlot], m_frame); //【骨アニメ-追加①】時間軸の右クリックと同じ消し方を、1つの関数にまとめた
	}

	//【骨アニメ-追加⑤】2枚以上選んでいる時だけ：まとめて非表示・止まった形の絵に戻す・このフレームのキーを消す（写しはどれも1回だけ）
	if (m_selectedSlots.size() >= 2) {
		ImGui::Text("選んだ %d 枚に：", static_cast<int>(m_selectedSlots.size()));
		ImGui::SameLine();
		if (ImGui::Button("非表示にする###slotHideAll")) {
			PushUndo(set);
			motion = CurrentMotion(set);
			for (const std::string& name : m_selectedSlots) SetAttachmentKey(motion->slots[name].attachment, m_frame, ""); //"" ＝非表示
		}
		ImGui::SameLine();
		if (ImGui::Button("止まった形の絵に戻す###slotRestoreAll")) {
			PushUndo(set);
			motion = CurrentMotion(set);
			for (const std::string& name : m_selectedSlots) {
				const auto s = setup.slotByKey.find(name);
				if (s == setup.slotByKey.end()) continue; //今の向きの骨組みに無い枠は飛ばす
				const int region = setup.slots[static_cast<std::size_t>(s->second)].region;
				//止まった形の絵の名前（R_ を外す＝反対の向きでも同じ名前で引ける）。空の枠は "" ＝非表示。表示順は触らない
				const std::string attach = (region >= 0) ? StripMirrorMark(setup.regions[static_cast<std::size_t>(region)].name) : std::string();
				SetAttachmentKey(motion->slots[name].attachment, m_frame, attach);
			}
		}
		ImGui::SameLine();
		if (ImGui::Button("このフレームのキーを消す###slotDelAll")) {
			//先に、今のフレームにキーがある枠を集める（★find で引く★：空の枠の行を作らない）
			std::vector<std::string> keyed;
			for (const std::string& name : m_selectedSlots) {
				const auto k = motion->slots.find(name);
				if (k != motion->slots.end() && SlotKeyFrames(k->second).contains(m_frame)) keyed.push_back(name);
			}
			if (!keyed.empty()) {
				PushUndo(set);
				motion = CurrentMotion(set);
				for (const std::string& name : keyed) {
					const auto k = motion->slots.find(name);
					if (k != motion->slots.end()) RemoveSlotKeysAt(k->second, m_frame);
				}
			}
		}
	}
	ImGui::TextWrapped("※絵の名前は R_ を外した形で持ちます。左向き（絵のまま）で打ったキーが、右向き（反転）の R_ の絵にも効きます。");
}

//--------------------------------------------------------------------------------------
//【骨アニメ-3b】道具の欄
//--------------------------------------------------------------------------------------
void BoneAnimEditorWindow::DrawToolsPanel(BoneMotionSet& set, BoneMotion& motionRef, const BoneSkeletonSetup& setup)
{
	//----- オニオンスキン -----
	ImGui::Checkbox("オニオンスキン（前は赤み・後ろは青みで薄く重ねる）", &m_onion);
	ImGui::SetNextItemWidth(220.0f);
	ImGui::SliderInt("前後のフレーム数", &m_onionFrames, 1, 30);
	ImGui::Separator();

	//----- 【骨アニメ-3c】揺れもの -----
	//髪・裾・飾りが、根元の動きに遅れて揺れる（キーは打たなくてよい。揺れる骨と強さは _Template.json の "sway"）
	//キーを細かく合わせる時は切ると、キーの通りの姿だけが見える
	ImGui::Checkbox("揺れもの（髪・裾・飾りを遅れて揺らす。全キャラ共通）", &BoneSkeleton::s_swayEnabled);

	//----- 【骨アニメ-5】ドットを崩さない描き方 -----
	ImGui::Checkbox("ドットを崩さない描き方（原寸で描いてから点のまま拡大。全キャラ共通）", &BoneSkeleton::s_pixelPerfect);
	ImGui::Separator();

	//----- 【骨アニメ-4】判定を骨に合わせる -----
	DrawHitboxAssist(motionRef);
	ImGui::Separator();

	//----- 姿勢のコピー・貼り付け -----
	ImGui::TextUnformatted("姿勢のコピー・貼り付け（決めポーズの使い回し。動き・キャラを替えても貼れます）");
	//【骨アニメ-追加③】ボタンの名前を選択で変える（### の後ろは変わらない ID。文字が変わっても同じボタンのまま）
	const std::string targetText = m_selectedBones.empty() ? std::string("キーのある骨を全部") : ("選んだ " + std::to_string(m_selectedBones.size()) + " 本");
	const std::string poseCopyLabel = "今のフレームの姿勢をコピー（" + targetText + "）###poseCopy";
	if (ImGui::Button(poseCopyLabel.c_str())) {
		//写す骨：選んでいれば選んだ骨（キーの無い骨は 回転0・移動0・大きさ1）／何も選んでいなければキーのある骨全部（今まで通り）
		s_poseClipboard.clear();
		for (const std::string& name : CopyTargetBones(motionRef)) {
			PoseValue v{};
			SampleBonePose(motionRef, name, m_frame, v.rotate, v.moveX, v.moveY, v.scaleX, v.scaleY); //find で引く（空の骨の行を作らない）
			s_poseClipboard[name] = v;
		}
	}
	ImGui::SameLine();
	ImGui::BeginDisabled(s_poseClipboard.empty());
	if (ImGui::Button("今のフレームに貼り付け")) {
		PushUndo(set);
		BoneMotion* motion = CurrentMotion(set);
		int pasted = 0;
		for (const auto& [name, v] : s_poseClipboard) {
			if (!setup.boneByName.contains(name)) continue; //この子に無い骨は飛ばす（名前で対応させる）
			BoneTimeline& t = motion->bones[name];
			SetKey1(t.rotate, m_frame, v.rotate, m_keyCurve);
			SetKey2(t.translate, m_frame, v.moveX, v.moveY, m_keyCurve);
			SetKey2(t.scale, m_frame, v.scaleX, v.scaleY, m_keyCurve);
			++pasted;
		}
		ConsoleLogger::LogF("[BoneEditor] pasted pose: {} bones at frame {}", pasted, m_frame);
	}
	ImGui::EndDisabled();
	ImGui::SameLine();
	ImGui::Text("コピー中：%d 本の骨", static_cast<int>(s_poseClipboard.size()));
	ImGui::Separator();

	//----- 【骨アニメ-追加③】範囲のコピー・貼り付け（動きの一部分の使い回し・ループ） -----
	ImGui::TextUnformatted("範囲のコピー・貼り付け（範囲の中の実際のキーだけを写します）");
	ImGui::SetNextItemWidth(100.0f);
	if (ImGui::InputInt("始め", &m_rangeStart)) m_rangeVisible = true;
	ImGui::SameLine();
	ImGui::SetNextItemWidth(100.0f);
	if (ImGui::InputInt("終わり", &m_rangeEnd)) m_rangeVisible = true;
	ImGui::SameLine();
	if (ImGui::Button("範囲を消す")) m_rangeVisible = false;
	ImGui::SameLine();
	ImGui::TextDisabled("※時間軸で Shift+ドラッグでも引けます");

	//コピー（データは変えないので、元に戻すの写しは取らない）
	ImGui::BeginDisabled(!m_rangeVisible);
	const std::string rangeCopyLabel = "範囲のキーをコピー（" + targetText + "）###rangeCopy";
	if (ImGui::Button(rangeCopyLabel.c_str())) {
		s_rangeClipboard.bones.clear();
		s_rangeClipboard.length = m_rangeEnd - m_rangeStart;
		for (const std::string& name : CopyTargetBones(motionRef)) {
			const auto it = motionRef.bones.find(name); //★find で引く★（[] は空の骨の行を作る）
			if (it == motionRef.bones.end()) continue;
			BoneTimeline part;
			CopyKeyRange(part.rotate, it->second.rotate, m_rangeStart, m_rangeEnd);
			CopyKeyRange(part.translate, it->second.translate, m_rangeStart, m_rangeEnd);
			CopyKeyRange(part.scale, it->second.scale, m_rangeStart, m_rangeEnd);
			//範囲の中にキーが1つも無い骨は入れない（入れると、貼った時に消すだけの骨になる）。端にキーが無くても作らない
			if (part.rotate.empty() && part.translate.empty() && part.scale.empty()) continue;
			s_rangeClipboard.bones[name] = std::move(part);
		}
		//【骨アニメ-追加⑤】枠は、選んでいる時だけ写す（何も選んでいなければ写さない＝表示順が全部の枠に貼られて描く順が崩れるのを防ぐ）
		s_rangeClipboard.slots.clear();
		for (const std::string& name : m_selectedSlots) {
			const auto it = motionRef.slots.find(name);
			if (it == motionRef.slots.end()) continue;
			SlotTimeline part;
			CopyKeyRange(part.attachment, it->second.attachment, m_rangeStart, m_rangeEnd);
			CopyKeyRange(part.order, it->second.order, m_rangeStart, m_rangeEnd);
			if (part.attachment.empty() && part.order.empty()) continue; //範囲の中にキーが無い枠は入れない
			s_rangeClipboard.slots[name] = std::move(part);
		}
		ConsoleLogger::LogF("[BoneEditor] copied range: {} bones, frames {}-{}", s_rangeClipboard.bones.size(), m_rangeStart, m_rangeEnd);
	}
	ImGui::EndDisabled();
	ImGui::SameLine();

	//貼り付け（範囲の先頭を今のフレームに合わせる。写しは1回だけ）
	ImGui::BeginDisabled(s_rangeClipboard.bones.empty() && s_rangeClipboard.slots.empty()); //【骨アニメ-追加⑤】枠だけのコピーでも貼れる
	if (ImGui::Button("今のフレームに貼り付け###rangePaste")) {
		PushUndo(set);
		BoneMotion* motion = CurrentMotion(set);
		const int from = m_frame;
		const int to = m_frame + s_rangeClipboard.length;
		int pasted = 0;
		for (const auto& [name, src] : s_rangeClipboard.bones) {
			if (!setup.boneByName.contains(name)) continue; //この子に無い骨は飛ばす（名前で対応させる）
			BoneTimeline& t = motion->bones[name];         //貼るキーが必ずあるので [] でよい
			PasteKeyList(t.rotate, src.rotate, from, to);   //消してから貼り、並べ直す
			PasteKeyList(t.translate, src.translate, from, to);
			PasteKeyList(t.scale, src.scale, from, to);
			++pasted;
		}
		//【骨アニメ-追加⑤】枠：この子に無い枠は飛ばし、貼る範囲の絵・表示順のキーを消してから貼る（写しは骨と合わせて1回）
		const int slotCount = static_cast<int>(setup.slots.size());
		for (const auto& [name, src] : s_rangeClipboard.slots) {
			if (!setup.slotByKey.contains(name)) continue;
			SlotTimeline& t = motion->slots[name];
			PasteKeyList(t.attachment, src.attachment, from, to);
			PasteKeyList(t.order, src.order, from, to);
			//表示順は「何番目に描くか」なので、枠の数が違う子に貼った時のために 0〜枠の数−1 にそろえる
			for (BoneOrderKey& k : t.order) k.index = std::clamp(k.index, 0, (std::max)(slotCount - 1, 0));
		}
		//長さを決めている動きで、はみ出したら延ばす（length が 0 の動きは、最後のキー＋10 で自然に延びる）
		if (motion->length > 0 && to > motion->length) motion->length = to;
		ConsoleLogger::LogF("[BoneEditor] pasted range: {} bones at frame {} (length {})", pasted, from, s_rangeClipboard.length);
	}
	ImGui::EndDisabled();
	ImGui::SameLine();
	if (s_rangeClipboard.bones.empty() && s_rangeClipboard.slots.empty()) ImGui::TextUnformatted("コピー中：なし");
	else ImGui::Text("コピー中：骨 %d 本・枠 %d 枚・長さ %d フレーム", static_cast<int>(s_rangeClipboard.bones.size()), static_cast<int>(s_rangeClipboard.slots.size()), s_rangeClipboard.length); //【骨アニメ-追加⑤】枠の数も
	ImGui::Separator();

	//----- 他のキャラの動きの取り込み -----
	ImGui::TextWrapped("他のキャラの動きの取り込み（骨は名前で対応させます。回転はそのまま使えます。移動は体格が違うので、取り込んだ後に直す前提です）");
	if (ImGui::Button("取り込める子を探す")) RefreshImportList();
	if (!m_importCharas.empty()) {
		const char* charaLabel = (m_importCharaIndex >= 0) ? m_importCharas[m_importCharaIndex].c_str() : "（選んでください）";
		ImGui::SetNextItemWidth(200.0f);
		if (ImGui::BeginCombo("子", charaLabel)) {
			for (int i = 0; i < static_cast<int>(m_importCharas.size()); ++i) {
				if (ImGui::Selectable(m_importCharas[i].c_str(), i == m_importCharaIndex)) {
					m_importCharaIndex = i;
					m_importSet.Load(m_importCharas[i]);
					m_importMotionIndex = 0;
				}
			}
			ImGui::EndCombo();
		}
	}
	if (m_importCharaIndex >= 0 && !m_importSet.motions.empty()) {
		m_importMotionIndex = std::clamp(m_importMotionIndex, 0, static_cast<int>(m_importSet.motions.size()) - 1);
		ImGui::SetNextItemWidth(200.0f);
		if (ImGui::BeginCombo("取り込む動き", MotionLabel(m_importSet.motions[m_importMotionIndex]).c_str())) {
			for (int i = 0; i < static_cast<int>(m_importSet.motions.size()); ++i) {
				if (ImGui::Selectable(MotionLabel(m_importSet.motions[i]).c_str(), i == m_importMotionIndex)) m_importMotionIndex = i;
			}
			ImGui::EndCombo();
		}
		if (ImGui::Button("取り込む（同じ動きがあれば置き換え）")) {
			PushUndo(set);
			const BoneMotion& src = m_importSet.motions[m_importMotionIndex];
			int found = -1;
			for (int i = 0; i < static_cast<int>(set.motions.size()); ++i) {
				const BoneMotion& m = set.motions[i];
				if (m.isIdle == src.isIdle && m.actionKind == src.actionKind && m.visualState == src.visualState && m.step == src.step) { found = i; break; }
			}
			if (found >= 0) set.motions[found] = src;
			else { set.motions.push_back(src); found = static_cast<int>(set.motions.size()) - 1; }
			m_motionIndex = found;
			m_frame = 0;

			//この子に無い骨・枠の名前を数えて知らせる（名前が違うとつながらないため）
			int missing = 0;
			for (const auto& [name, t] : src.bones) if (!setup.boneByName.contains(name)) ++missing;
			for (const auto& [name, t] : src.slots) if (!setup.slotByKey.contains(name)) ++missing;
			ToastNotification::ShowSuccess(missing == 0 ? std::string("動きを取り込みました") : "動きを取り込みました（名前の合わない骨・枠：" + std::to_string(missing) + "）");
		}
	}
	else if (m_importCharaIndex >= 0) {
		ImGui::TextUnformatted("この子には動きがありません。");
	}
}

//--------------------------------------------------------------------------------------
//【骨アニメ-3b】取り込める子（<キャラ名>_Motion.json がある子。自分は除く）を探し直す
//--------------------------------------------------------------------------------------
void BoneAnimEditorWindow::RefreshImportList()
{
	m_importCharas.clear();
	m_importCharaIndex = -1;
	m_importSet.motions.clear();

	std::error_code ec;
	const std::string suffix = "_Motion.json";
	for (const auto& entry : std::filesystem::directory_iterator("asset/bin/data/Animation/Bone", ec)) {
		if (!entry.is_regular_file()) continue;
		const std::string file = entry.path().filename().string();
		if (file.size() <= suffix.size() || file.compare(file.size() - suffix.size(), suffix.size(), suffix) != 0) continue;
		const std::string chara = file.substr(0, file.size() - suffix.size());
		if (chara == m_charaKey) continue;
		m_importCharas.push_back(chara);
	}
	std::sort(m_importCharas.begin(), m_importCharas.end());
	if (m_importCharas.empty()) ToastNotification::ShowSuccess("取り込める子（_Motion.json がある子）がいません");
}

//======================================================================================
//【骨アニメ-4】Act17 との結び付け（判定・受付の帯／判定の4点を重ねる／判定を骨に合わせる）
//★判定のしくみは変えない★：読むのは Act17 の段のデータ（RootGameData::playableData）そのまま。書き換えるのは「合わせる」ボタンの4点だけ
//======================================================================================
namespace {
	//判定の4点（マス・自機の位置から）と、骨の足元（ピクセル）の高さのずれ
	//骨の足元 ＝ 自機の位置×マス ＋ 足元合わせ ＋ 2 − 立ち絵の高さ÷2（PlayableCharacter::CalcDrawPixelPos() と、骨で描く時の足元と同じ式）
	//→ 判定の点 (x, y) の「足元から見た位置」は (x×マス, y×マス − このずれ)
	float FootOffsetFromActorY(int charaIndex)
	{
		if (charaIndex < 0 || charaIndex >= static_cast<int>(RootGameData::playableData.size()) || charaIndex >= static_cast<int>(RootGameData::charaData.size())) return 0.0f;
		return RootGameData::playableData[static_cast<size_t>(charaIndex)].footAlignOffsetY + 2.0f
			- RootGameData::charaData[static_cast<size_t>(charaIndex)].GetDefaultSize().y * 0.5f;
	}

	//【骨アニメ-4】凸の四角形か（4つの角で曲がる向きがすべて同じ・面積がある）。へこんだ形・ねじれた形・つぶれた形は false
	//当たりの計算（HitboxCollision の SAT）が正しく働くのは凸の四角形だけなので、エディタはこれ以外を作らせない
	bool IsConvexQuad(const std::array<Vector2, 4>& q)
	{
		int positive = 0, negative = 0;
		for (int i = 0; i < 4; ++i) {
			const Vector2& a = q[static_cast<size_t>(i)];
			const Vector2& b = q[static_cast<size_t>((i + 1) % 4)];
			const Vector2& c = q[static_cast<size_t>((i + 2) % 4)];
			const float cross = (b.x - a.x) * (c.y - b.y) - (b.y - a.y) * (c.x - b.x);
			if (cross > 1e-6f) ++positive;
			else if (cross < -1e-6f) ++negative;
			else return false; //角で真っ直ぐ＝つぶれている（3点が一直線）
		}
		return positive == 4 || negative == 4;
	}

	//【骨アニメ-4】2つの角から、縦横の長方形を作る（並びは TL→TR→BR→BL・右向き基準・上が＋）
	std::array<Vector2, 4> MakeAxisRect(const Vector2& p, const Vector2& q)
	{
		const float left = (std::min)(p.x, q.x), right = (std::max)(p.x, q.x);
		const float bottom = (std::min)(p.y, q.y), top = (std::max)(p.y, q.y);
		return { MakeFloat2(left, top), MakeFloat2(right, top), MakeFloat2(right, bottom), MakeFloat2(left, bottom) };
	}

	//【骨アニメ-4】縦横の長方形なら、並びを TL→TR→BR→BL に整える（斜めの長方形はそのまま）
	void NormalizeAxisRect(std::array<Vector2, 4>& q)
	{
		auto same = [](float a, float b) { return std::fabs(a - b) < 1e-5f; };
		const bool axisAligned =
			(same(q[0].y, q[1].y) && same(q[1].x, q[2].x) && same(q[2].y, q[3].y) && same(q[3].x, q[0].x)) ||
			(same(q[0].x, q[1].x) && same(q[1].y, q[2].y) && same(q[2].x, q[3].x) && same(q[3].y, q[0].y));
		if (axisAligned) q = MakeAxisRect(q[0], q[2]);
	}

	//【骨アニメ-4】縦横の長方形か（数値の欄を「左・右・上・下」で出せるか）
	bool IsAxisRect(const std::array<Vector2, 4>& q)
	{
		auto same = [](float a, float b) { return std::fabs(a - b) < 1e-5f; };
		return same(q[0].y, q[1].y) && same(q[1].x, q[2].x) && same(q[2].y, q[3].y) && same(q[3].x, q[0].x) && q[1].x > q[0].x && q[0].y > q[3].y;
	}

	//判定が出るフレームの一覧を "12, 18, 24" の形に
	std::string JoinFrames(const std::vector<int>& frames)
	{
		std::string s;
		for (std::size_t i = 0; i < frames.size(); ++i) s += (i > 0 ? ", " : "") + std::to_string(frames[i]);
		return s;
	}
}

//--------------------------------------------------------------------------------------
// 今の動きに対応する Act17 の段
//--------------------------------------------------------------------------------------
ComboStepData* BoneAnimEditorWindow::CurrentStepData(const BoneMotion& motion, StepTimelineInfo& outInfo) const
{
	//段を持つのは、通常攻撃・スマッシュ・チェイスの動きだけ（会話・止まっている時・見た目の状態は持たない）
	if (!motion.talkName.empty() || motion.isIdle || motion.actionKind == PlayerActionKind::None) return nullptr;
	bool isSmash = false;
	int chaseTravelFrames = 0;
	ComboStepData* step = FindStepDataForAction(m_charaIndex, motion.actionKind, motion.step, isSmash, chaseTravelFrames);
	if (step == nullptr) return nullptr;
	outInfo = MakeStepTimelineInfo(*step, isSmash, chaseTravelFrames); //Act17 の P1 の帯と同じ1つの計算
	return step;
}

//--------------------------------------------------------------------------------------
// 時間軸の上の「判定・受付」の帯
//--------------------------------------------------------------------------------------
void BoneAnimEditorWindow::DrawStepBand(const BoneMotion& motion, ImDrawList* dl, float left, float gridX, float right, float y, float height, float pxPerFrame, int length) const
{
	StepTimelineInfo info;
	const ComboStepData* step = CurrentStepData(motion, info);
	if (step == nullptr) return;
	auto frameX = [&](int f) { return gridX + pxPerFrame * static_cast<float>(std::clamp(f, 0, length)); };

	//下地と名前
	dl->AddRectFilled(ImVec2(left, y), ImVec2(right, y + height), IM_COL32(34, 30, 26, 255));
	dl->AddText(ImVec2(left + 4.0f, y), IM_COL32(255, 190, 120, 255), "Act17 判定・受付");

	//受付（青）：受付開始〜受付終了
	const int cancelStart = info.cancelStartFrame, cancelEnd = step->cancelWindowEndFrame;
	if (cancelEnd > cancelStart) {
		dl->AddRectFilled(ImVec2(frameX(cancelStart), y + 4.0f), ImVec2(frameX(cancelEnd), y + height - 4.0f), IM_COL32(70, 130, 230, 190));
	}

	//判定（赤）：判定が出るフレームごとに縦の棒（多段・連続発射は複数）
	for (int f : info.hitFrames) {
		if (f < 0 || f > length) continue;
		const float x = frameX(f);
		dl->AddRectFilled(ImVec2(x - 2.0f, y + 1.0f), ImVec2(x + 2.0f, y + height - 1.0f), IM_COL32(240, 70, 70, 255));
	}

	//段の終わり（白い線）。段が動きより長い時は、右端に知らせる
	if (info.duration >= 0 && info.duration <= length) {
		const float x = frameX(info.duration);
		dl->AddLine(ImVec2(x, y), ImVec2(x, y + height), IM_COL32(255, 255, 255, 200), 2.0f);
	}
	else if (info.duration > length) {
		const std::string text = "段 " + std::to_string(info.duration) + "F →";
		dl->AddText(ImVec2(right - 70.0f, y), IM_COL32(255, 255, 255, 220), text.c_str());
	}

	//帯の上にマウスを置くと、値を出す
	if (ImGui::IsMouseHoveringRect(ImVec2(left, y), ImVec2(right, y + height))) {
		ImGui::SetTooltip("判定：%s F（赤）\n受付：%d-%d F（青）\n段の長さ：%d F（白い線）\nAct17 の値をそのまま読んでいます（ここでは変えられません）",
			JoinFrames(info.hitFrames).c_str(), cancelStart, cancelEnd, info.duration);
	}
}

//--------------------------------------------------------------------------------------
// 画面に判定の4点を重ねる
//--------------------------------------------------------------------------------------
void BoneAnimEditorWindow::DrawHitboxOverlay(const PlayableCharacter::BoneEditTarget& target, const BoneMotion& motion) const
{
	if (target.skeleton == nullptr) return;
	StepTimelineInfo info;
	const ComboStepData* step = CurrentStepData(motion, info);
	if (step == nullptr) return;

	//4点（マス・自機から）→ 足元から見た位置（ピクセル）→ 画面（骨を最後に描いた時の置き方。拡大・左右の反転も込み）
	const ImGuiIO& io = ImGui::GetIO();
	const float offsetY = FootOffsetFromActorY(m_charaIndex);
	ImVec2 points[4];
	for (int i = 0; i < 4; ++i) {
		const Vector2& p = step->hitboxPoints[static_cast<size_t>(i)];
		float sx = 0.0f, sy = 0.0f;
		if (!target.skeleton->FootToScreen(p.x * GRID_CELL_SIZE, p.y * GRID_CELL_SIZE - offsetY, io.DisplaySize.x, io.DisplaySize.y, target.facingRight, sx, sy)) return;
		points[i] = ImVec2(sx, sy);
	}

	//判定が出ているフレーム（判定フレームちょうど）は濃く塗る。それ以外は枠だけ（どこに出るかの目安）
	const bool active = std::find(info.hitFrames.begin(), info.hitFrames.end(), m_frame) != info.hitFrames.end();
	ImDrawList* dl = ImGui::GetForegroundDrawList();
	if (active) dl->AddQuadFilled(points[0], points[1], points[2], points[3], IM_COL32(255, 60, 60, 90));
	dl->AddQuad(points[0], points[1], points[2], points[3], active ? IM_COL32(255, 80, 80, 255) : IM_COL32(255, 130, 130, 150), active ? 2.5f : 1.5f);

	//【骨アニメ-4】画面で編集中：角に つまみ（四角）を出す。新しく四角を引いている間は、引いている四角を点線ふうに出す
	if (IsHitboxTool()) { //【骨アニメ-追加④】判定の道具の時（今までの「判定を画面で編集する」の入）
		for (const ImVec2& p : points) {
			dl->AddRectFilled(ImVec2(p.x - 4.0f, p.y - 4.0f), ImVec2(p.x + 4.0f, p.y + 4.0f), IM_COL32(255, 255, 255, 230));
			dl->AddRect(ImVec2(p.x - 4.0f, p.y - 4.0f), ImVec2(p.x + 4.0f, p.y + 4.0f), IM_COL32(200, 40, 40, 255));
		}
		//へこむ・ねじれる形にしようとした時は、マウスの横に知らせる（形は前のまま）
		if (m_hitboxRejected && m_hitboxDrag >= 0) {
			dl->AddText(ImVec2(io.MousePos.x + 14.0f, io.MousePos.y - 6.0f), IM_COL32(255, 220, 80, 255), "へこむ・ねじれる形にはできません");
		}
		if (m_hitboxDrag == 5) {
			float a0 = 0.0f, b0 = 0.0f, a1 = 0.0f, b1 = 0.0f;
			if (target.skeleton->FootToScreen(m_hitboxStartX, m_hitboxStartY, io.DisplaySize.x, io.DisplaySize.y, target.facingRight, a0, b0)) {
				a1 = io.MousePos.x; b1 = io.MousePos.y;
				dl->AddRectFilled(ImVec2((std::min)(a0, a1), (std::min)(b0, b1)), ImVec2((std::max)(a0, a1), (std::max)(b0, b1)), IM_COL32(255, 255, 255, 40));
				dl->AddRect(ImVec2((std::min)(a0, a1), (std::min)(b0, b1)), ImVec2((std::max)(a0, a1), (std::max)(b0, b1)), IM_COL32(255, 255, 255, 220), 0.0f, 0, 1.5f);
			}
		}
	}
}

//--------------------------------------------------------------------------------------
//【骨アニメ-4】判定を画面で編集する
//--------------------------------------------------------------------------------------
void BoneAnimEditorWindow::UpdateHitboxEdit(const PlayableCharacter::BoneEditTarget& target, const BoneMotion& motion, bool isPaused)
{
	if (!IsHitboxTool() || target.skeleton == nullptr) { m_hitboxDrag = -1; return; } //【骨アニメ-追加④】判定の道具の時だけ
	StepTimelineInfo info;
	ComboStepData* step = CurrentStepData(motion, info);
	if (step == nullptr) { m_hitboxDrag = -1; return; }

	const ImGuiIO& io = ImGui::GetIO();
	const float offsetY = FootOffsetFromActorY(m_charaIndex);

	//マウスの位置（足元から見た位置・ピクセル。右向きの座標）。1ピクセルにそろえる（ドット絵の粒に合わせる）
	float mouseX = 0.0f, mouseY = 0.0f;
	const bool hasMouse = target.skeleton->ScreenToFoot(io.MousePos.x, io.MousePos.y, io.DisplaySize.x, io.DisplaySize.y, target.facingRight, mouseX, mouseY);
	mouseX = std::round(mouseX);
	mouseY = std::round(mouseY);

	//足元から見た位置（ピクセル）→ 判定の座標（マス・自機から）
	auto toHitbox = [&](float x, float y) { return MakeFloat2(x / GRID_CELL_SIZE, (y + offsetY) / GRID_CELL_SIZE); };

	//----- ドラッグ中 -----
	if (m_hitboxDrag >= 0) {
		if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
			//離した：新しく引いた四角を決める（小さすぎる時＝ただのクリックは、何もしない）
			if (m_hitboxDrag == 5 && hasMouse && std::fabs(mouseX - m_hitboxStartX) >= 2.0f && std::fabs(mouseY - m_hitboxStartY) >= 2.0f) {
				PushHitboxUndo(step);
				const float left = (std::min)(m_hitboxStartX, mouseX), right = (std::max)(m_hitboxStartX, mouseX);
				const float bottom = (std::min)(m_hitboxStartY, mouseY), top = (std::max)(m_hitboxStartY, mouseY);
				//並び順は TL→TR→BR→BL（右向き基準・上が＋）
				step->hitboxPoints = { toHitbox(left, top), toHitbox(right, top), toHitbox(right, bottom), toHitbox(left, bottom) };
			}
			m_hitboxDrag = -1;
			m_hitboxRejected = false;
			return;
		}
		if (!hasMouse) return;

		//動かした後の形の候補（決めるのは、形として使えると確かめてから）
		std::array<Vector2, 4> candidate = step->hitboxPoints;
		if (m_hitboxDrag < 4) {
			const std::size_t i = static_cast<size_t>(m_hitboxDrag);
			if (m_hitboxFreeShape) {
				//自由な形：その点だけを動かす
				candidate[i] = toHitbox(mouseX, mouseY);
			}
			else {
				//長方形のまま：向かいの角を止めて、つまんだ角までの長方形にする（隣の2点も一緒に動く）
				candidate = MakeAxisRect(m_hitboxBefore[(i + 2) % 4], toHitbox(mouseX, mouseY));
			}
		}
		else if (m_hitboxDrag == 4) {
			//全体：押した時の4点を、マウスが動いた分だけずらす
			const float dx = (mouseX - m_hitboxStartX) / GRID_CELL_SIZE, dy = (mouseY - m_hitboxStartY) / GRID_CELL_SIZE;
			for (std::size_t i = 0; i < 4; ++i) candidate[i] = MakeFloat2(m_hitboxBefore[i].x + dx, m_hitboxBefore[i].y + dy);
		}
		else if (m_hitboxDrag >= 6 && m_hitboxDrag <= 9) {
			//辺：その辺の両端を、辺に直角な向きだけ動かす（辺に沿った動きは捨てる＝四角の横の辺は上下、縦の辺は左右にだけ動く。長方形は長方形のまま）
			const std::size_t a = static_cast<size_t>(m_hitboxDrag - 6), b = (a + 1) % 4;
			const float ex = m_hitboxBefore[b].x - m_hitboxBefore[a].x, ey = m_hitboxBefore[b].y - m_hitboxBefore[a].y;
			const float len = std::sqrt(ex * ex + ey * ey);
			if (len > 1e-6f) {
				const float nx = -ey / len, ny = ex / len; //辺に直角な向き
				const float dx = (mouseX - m_hitboxStartX) / GRID_CELL_SIZE, dy = (mouseY - m_hitboxStartY) / GRID_CELL_SIZE;
				const float along = dx * nx + dy * ny;     //直角な向きの分だけ
				candidate = m_hitboxBefore;
				candidate[a] = MakeFloat2(m_hitboxBefore[a].x + nx * along, m_hitboxBefore[a].y + ny * along);
				candidate[b] = MakeFloat2(m_hitboxBefore[b].x + nx * along, m_hitboxBefore[b].y + ny * along);
			}
			//長方形のまま：縦横の長方形なら並びを TL→TR→BR→BL に整える（辺が向かいの辺を越えて裏返った時も）
			if (!m_hitboxFreeShape) NormalizeAxisRect(candidate);
		}

		//へこむ・ねじれる・つぶれる形は使わない（当たりの計算＝SAT は凸の四角形だけ正しい。見た目より大きく当たってしまう）
		if (IsConvexQuad(candidate)) {
			step->hitboxPoints = candidate;
			m_hitboxRejected = false;
		}
		else {
			m_hitboxRejected = true; //前の形のまま。画面に知らせる
		}
		return;
	}

	//----- 押した瞬間：何をつかんだか -----
	//ステージでは一時停止中だけ（左クリックはふだん攻撃）。ImGui の窓の上は除く
	if (!isPaused || io.WantCaptureMouse || !hasMouse || !ImGui::IsMouseClicked(ImGuiMouseButton_Left)) return;

	//4点の画面の位置
	ImVec2 screen[4];
	for (int i = 0; i < 4; ++i) {
		const Vector2& p = step->hitboxPoints[static_cast<size_t>(i)];
		if (!target.skeleton->FootToScreen(p.x * GRID_CELL_SIZE, p.y * GRID_CELL_SIZE - offsetY, io.DisplaySize.x, io.DisplaySize.y, target.facingRight, screen[i].x, screen[i].y)) return;
	}

	//① 角（8ピクセル以内で一番近い物）
	int grabbed = -1;
	float best = 8.0f * 8.0f;
	for (int i = 0; i < 4; ++i) {
		const float dx = screen[i].x - io.MousePos.x, dy = screen[i].y - io.MousePos.y;
		if (dx * dx + dy * dy < best) { best = dx * dx + dy * dy; grabbed = i; }
	}

	//② 辺（6ピクセル以内で一番近い辺。角の近くは①が先に取る）
	if (grabbed < 0) {
		float bestEdge = 6.0f;
		for (int i = 0; i < 4; ++i) {
			const float d = DistanceToSegment(io.MousePos.x, io.MousePos.y, screen[i].x, screen[i].y, screen[(i + 1) % 4].x, screen[(i + 1) % 4].y);
			if (d < bestEdge) { bestEdge = d; grabbed = 6 + i; } //6〜9＝辺（i 番目の点から次の点まで）
		}
	}

	//③ 四角の中（4辺すべてに対して同じ側にいれば中。左向きでは並びが逆回りになるので、向きの符号はそろっていればよい）
	if (grabbed < 0) {
		int positive = 0, negative = 0;
		for (int i = 0; i < 4; ++i) {
			const ImVec2& a = screen[i];
			const ImVec2& b = screen[(i + 1) % 4];
			const float cross = (b.x - a.x) * (io.MousePos.y - a.y) - (b.y - a.y) * (io.MousePos.x - a.x);
			if (cross > 0.0f) ++positive;
			else if (cross < 0.0f) ++negative;
		}
		grabbed = (positive == 0 || negative == 0) ? 4 : 5; //中なら全体、外なら新しく四角を引く
	}

	//角・全体・辺は押した時点で「1つ戻す」に積む（新しく引く四角は、離して決まった時に積む）
	if (grabbed != 5) PushHitboxUndo(step);
	m_hitboxDrag = grabbed;
	m_hitboxStartX = mouseX;
	m_hitboxStartY = mouseY;
	m_hitboxBefore = step->hitboxPoints;
}

void BoneAnimEditorWindow::PushHitboxUndo(ComboStepData* step)
{
	if (step == nullptr) return;
	m_hitboxUndo.push_back({ step, step->hitboxPoints });
	if (m_hitboxUndo.size() > kMaxUndo) m_hitboxUndo.erase(m_hitboxUndo.begin());
}

void BoneAnimEditorWindow::UndoHitbox()
{
	if (m_hitboxUndo.empty()) return;
	const HitboxUndo u = m_hitboxUndo.back();
	m_hitboxUndo.pop_back();
	if (u.step != nullptr) u.step->hitboxPoints = u.points;
}

//--------------------------------------------------------------------------------------
// 道具の欄：判定を骨に合わせる
//--------------------------------------------------------------------------------------
void BoneAnimEditorWindow::DrawHitboxAssist(BoneMotion& motion)
{
	ImGui::TextUnformatted("判定を骨に合わせる（Act17 の段の判定の4点）");
	StepTimelineInfo info;
	ComboStepData* step = CurrentStepData(motion, info);
	if (step == nullptr) {
		ImGui::TextDisabled("この動きには Act17 の段がありません（通常攻撃・スマッシュ・チェイスの動きで使えます）");
		return;
	}

	//今の値（読むだけ）
	ImGui::Text("判定 %s F／受付 %d-%d F／段の長さ %d F", JoinFrames(info.hitFrames).c_str(), info.cancelStartFrame, step->cancelWindowEndFrame, info.duration);
	if (ImGui::Button("判定フレームへ")) {
		m_frame = info.hitStartFrame;
		m_playing = false;
	}

	//【骨アニメ-追加④】画面での編集は、窓の一番上の道具の［5 判定］に移した（自由な形・判定を1つ戻す も、その道具の時に並びの下に出る）
	ImGui::TextDisabled("画面で編集するには、上の道具で［5 判定］を選びます");

	//数値の欄（マス・自機から・右向き）：長方形なら「左・右・上・下」、それ以外は4点
	const bool isRect = IsAxisRect(step->hitboxPoints);
	if (ImGui::TreeNode("判定の数値")) {
		if (!m_hitboxFreeShape && isRect) {
			float left = step->hitboxPoints[0].x, right = step->hitboxPoints[1].x;
			float top = step->hitboxPoints[0].y, bottom = step->hitboxPoints[3].y;
			bool changed = false, activated = false;
			ImGui::SetNextItemWidth(200.0f);
			changed |= ImGui::DragFloat("左", &left, 0.01f, -20.0f, 20.0f, "%.3f"); activated |= ImGui::IsItemActivated();
			ImGui::SetNextItemWidth(200.0f);
			changed |= ImGui::DragFloat("右", &right, 0.01f, -20.0f, 20.0f, "%.3f"); activated |= ImGui::IsItemActivated();
			ImGui::SetNextItemWidth(200.0f);
			changed |= ImGui::DragFloat("上", &top, 0.01f, -20.0f, 20.0f, "%.3f"); activated |= ImGui::IsItemActivated();
			ImGui::SetNextItemWidth(200.0f);
			changed |= ImGui::DragFloat("下", &bottom, 0.01f, -20.0f, 20.0f, "%.3f"); activated |= ImGui::IsItemActivated();
			if (activated) PushHitboxUndo(step); //つまみを押した瞬間に、変える前を覚える
			//左と右・上と下が入れ替わったら、長方形として並べ直す（幅・高さ 0 は使わない）
			if (changed && std::fabs(right - left) > 1e-4f && std::fabs(top - bottom) > 1e-4f) {
				step->hitboxPoints = MakeAxisRect(MakeFloat2(left, top), MakeFloat2(right, bottom));
			}
		}
		else {
			if (!m_hitboxFreeShape) {
				//長方形のままの時に、長方形でない判定（自由な形で作った・データに書いた）が来た
				ImGui::TextWrapped("この判定は長方形ではありません。4点で直すか、外側を囲む長方形にそろえられます。");
				if (ImGui::Button("外側を囲む長方形にそろえる")) {
					PushHitboxUndo(step);
					Vector2 lo = step->hitboxPoints[0], hi = step->hitboxPoints[0];
					for (const Vector2& p : step->hitboxPoints) { lo.x = (std::min)(lo.x, p.x); lo.y = (std::min)(lo.y, p.y); hi.x = (std::max)(hi.x, p.x); hi.y = (std::max)(hi.y, p.y); }
					step->hitboxPoints = MakeAxisRect(lo, hi);
				}
			}
			static const char* kPointNames[4] = { "左上", "右上", "右下", "左下" };
			for (int i = 0; i < 4; ++i) {
				float v[2] = { step->hitboxPoints[static_cast<size_t>(i)].x, step->hitboxPoints[static_cast<size_t>(i)].y };
				ImGui::SetNextItemWidth(200.0f);
				const bool changed = ImGui::DragFloat2(kPointNames[i], v, 0.01f, -20.0f, 20.0f, "%.3f");
				if (ImGui::IsItemActivated()) PushHitboxUndo(step);
				if (changed) {
					//へこむ・ねじれる形になる値は入れない
					std::array<Vector2, 4> candidate = step->hitboxPoints;
					candidate[static_cast<size_t>(i)] = MakeFloat2(v[0], v[1]);
					if (IsConvexQuad(candidate)) step->hitboxPoints = candidate;
				}
			}
		}
		ImGui::TreePop();
	}

	//合わせる所（骨の根元・先・真ん中）
	ImGui::RadioButton("骨の根元", &m_assistPoint, 0);
	ImGui::SameLine();
	ImGui::RadioButton("骨の先", &m_assistPoint, 1);
	ImGui::SameLine();
	ImGui::RadioButton("骨の真ん中", &m_assistPoint, 2);

	if (m_selectedBone.empty() || m_skeleton == nullptr) {
		ImGui::TextDisabled("骨を選ぶと、その骨の位置に判定の中心を移せます");
		return;
	}

	const std::string label = "「" + m_selectedBone + "」に判定の中心を移す（今のフレームの姿で・形と大きさはそのまま）";
	if (ImGui::Button(label.c_str())) {
		//判定の4点は右向きで持つので、右向きの骨組みで、今のフレームの姿を求める（揺れものは足さない＝キーの通りの姿）
		const BoneSkeletonSetup& right = m_skeleton->GetSetup(true);
		const auto it = right.boneByName.find(m_selectedBone);
		if (it != right.boneByName.end()) {
			BonePose pose;
			BoneSkeleton::ComputePose(right, &motion, m_frame, m_skeleton->GetBorrow(), pose);
			const BoneWorld& w = pose.world[static_cast<size_t>(it->second)];
			const float length = right.bones[static_cast<size_t>(it->second)].length;
			const float t = (m_assistPoint == 0) ? 0.0f : (m_assistPoint == 1 ? 1.0f : 0.5f);
			const float footX = w.worldX + w.a * length * t;
			const float footY = w.worldY + w.c * length * t;

			//足元から見た位置（ピクセル）→ 判定の座標（マス・自機から）
			const float targetX = footX / GRID_CELL_SIZE;
			const float targetY = (footY + FootOffsetFromActorY(m_charaIndex)) / GRID_CELL_SIZE;

			//今の中心から、骨の位置までずらす（4点をまとめて動かすので、形・大きさ・向きは変わらない）
			float cx = 0.0f, cy = 0.0f;
			for (const Vector2& p : step->hitboxPoints) { cx += p.x * 0.25f; cy += p.y * 0.25f; }
			const float dx = targetX - cx, dy = targetY - cy;
			PushHitboxUndo(step); //「判定を1つ戻す」で戻せるように
			for (Vector2& p : step->hitboxPoints) { p.x += dx; p.y += dy; }
			ConsoleLogger::LogF("[BoneEditor] hitbox moved to {} ({:.3f}, {:.3f}) by ({:.3f}, {:.3f})", m_selectedBone, targetX, targetY, dx, dy);
			ToastNotification::ShowSuccess("判定の4点を動かしました（Act17 の窓で保存してください）");
		}
	}
	ImGui::TextDisabled("動かした値は Act17 の窓の値と同じ物です。残すには Act17 の窓で保存してください");
}

//--------------------------------------------------------------------------------------
//【骨アニメ-追加⑤】枠の選択（共通の関数を、主の枠 m_selectedSlot と並び m_selectedSlots で呼ぶだけ）
//--------------------------------------------------------------------------------------
bool BoneAnimEditorWindow::IsSlotSelected(const std::string& key) const { return IsNameSelected(m_selectedSlots, key); }
void BoneAnimEditorWindow::SelectOnlySlot(const std::string& key) { SelectOnlyName(m_selectedSlot, m_selectedSlots, key); }
void BoneAnimEditorWindow::ToggleSlot(const std::string& key) { ToggleName(m_selectedSlot, m_selectedSlots, key); }
void BoneAnimEditorWindow::MakePrimarySlot(const std::string& key) { MakePrimaryName(m_selectedSlot, m_selectedSlots, key); }
void BoneAnimEditorWindow::SelectSlotRange(const std::vector<std::string>& order, const std::string& key) { SelectNameRange(m_selectedSlot, m_selectedSlots, order, key); }
void BoneAnimEditorWindow::ClearSlotSelection() { ClearNames(m_selectedSlot, m_selectedSlots); }
void BoneAnimEditorWindow::SelectAllSlots(const BoneSkeletonSetup& setup)
{
	//描く順の並びで、入っていない枠を足す（名前は R_ を外した形）。主はそのまま、無ければ先頭
	for (const BoneSlot& slot : setup.slots) {
		const std::string key = StripMirrorMark(slot.name);
		if (!IsSlotSelected(key)) m_selectedSlots.push_back(key);
	}
	if (m_selectedSlot.empty() && !m_selectedSlots.empty()) MakePrimarySlot(m_selectedSlots.front());
	else if (!m_selectedSlot.empty()) MakePrimarySlot(m_selectedSlot);
}

//--------------------------------------------------------------------------------------
//【骨アニメ-追加④】選択を丸ごと置き換える（四角で囲んだ時。追加①の小関数の仲間＝主と並びはここで一緒に変える）
//--------------------------------------------------------------------------------------
void BoneAnimEditorWindow::SelectBonesReplace(const std::vector<std::string>& names)
{
	if (names.empty()) { ClearBoneSelection(); return; }
	const std::string primary = m_selectedBone;
	m_selectedBones.clear();
	for (const std::string& n : names) {
		if (!IsBoneSelected(n)) m_selectedBones.push_back(n); //同じ名前は1つにする
	}
	//主：今の主が残っていればそのまま（一番後ろへ）、残っていなければ並びの最後を主にする
	if (!primary.empty() && IsBoneSelected(primary)) MakePrimary(primary);
	else m_selectedBone = m_selectedBones.back();
}

//--------------------------------------------------------------------------------------
//【骨アニメ-追加④】道具の並び（窓の一番上）とキー 1〜5
//--------------------------------------------------------------------------------------
void BoneAnimEditorWindow::DrawToolBar(BoneMotion* motion, bool isPaused)
{
	//判定の道具は、今の動きに Act17 の段がある時だけ使える
	StepTimelineInfo info;
	const bool hasStep = (motion != nullptr && CurrentStepData(*motion, info) != nullptr);

	//ボタン1つ（今の道具は色を変える）
	auto toolButton = [&](const char* label, BoneTool tool) {
		const bool now = (m_tool == tool);
		if (now) ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive));
		if (ImGui::Button(label)) m_tool = tool;
		if (now) ImGui::PopStyleColor();
		};

	ImGui::TextUnformatted("道具：");
	ImGui::SameLine(); toolButton("1 選択", BoneTool::Select);
	ImGui::SameLine(); toolButton("2 回転", BoneTool::Rotate);
	ImGui::SameLine(); toolButton("3 移動", BoneTool::Move);
	ImGui::SameLine(); toolButton("4 大きさ", BoneTool::Scale);
	ImGui::SameLine(); ImGui::TextDisabled("|");
	ImGui::SameLine();
	ImGui::BeginDisabled(!hasStep);
	toolButton("5 判定", BoneTool::Hitbox);
	ImGui::EndDisabled();
	if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
		ImGui::SetTooltip("画面の上でマウスを使って判定を変えます。\n・四角の外をドラッグ：範囲選択のように、新しい四角を引く\n・角（白いつまみ）をドラッグ：その点だけ動かす\n・辺をドラッグ：その辺だけを、辺に直角な向きに動かす（広げる・縮める）\n・四角の中をドラッグ：形はそのまま全体を動かす\n判定の道具の間は、画面のクリックで骨を選びません。\nステージでは一時停止中だけ使えます。");
	}
	ImGui::SameLine();
	ImGui::TextDisabled("（キー 1〜5。Shift：回転は15度ずつ・大きさは縦横同じ）");

	//キー 1〜5：止めている時・文字を打っていない時・ドラッグしていない時だけ（ステージで動いている最中はゲームの入力とぶつけない）
	//C++20：using enum で、この { } の中は BoneTool:: を付けずに書ける
	if (isPaused && !ImGui::GetIO().WantTextInput && !IsToolDragging()) {
		using enum BoneTool;
		auto pressed = [](ImGuiKey a, ImGuiKey b) { return ImGui::IsKeyPressed(a, false) || ImGui::IsKeyPressed(b, false); }; //押しっぱなしの繰り返しは受け取らない
		if (pressed(ImGuiKey_1, ImGuiKey_Keypad1)) m_tool = Select;
		if (pressed(ImGuiKey_2, ImGuiKey_Keypad2)) m_tool = Rotate;
		if (pressed(ImGuiKey_3, ImGuiKey_Keypad3)) m_tool = Move;
		if (pressed(ImGuiKey_4, ImGuiKey_Keypad4)) m_tool = Scale;
		if (hasStep && pressed(ImGuiKey_5, ImGuiKey_Keypad5)) m_tool = Hitbox;
	}

	//判定の道具の時だけ：自由な形のチェックと「判定を1つ戻す」（今までの「道具」タブから移した）
	if (IsHitboxTool()) {
		if (!hasStep) ImGui::TextDisabled("この動きには Act17 の段がありません");
		ImGui::Checkbox("自由な形（凸四角形）で編集する", &m_hitboxFreeShape);
		ImGui::SameLine();
		ImGui::TextDisabled("(?)");
		if (ImGui::IsItemHovered()) {
			ImGui::SetTooltip("切（ふだん）：長方形のまま編集します。角をつまむと、向かいの角を止めて大きさが変わります。\n入：角を1つずつ動かせます（台形・斜めの四角形）。\nどちらでも、へこむ形・ねじれる形にはできません（当たりの計算が凸の四角形でしか正しく働かないため）。\n※台形は「当たったように見えて当たらない」になりやすいので、使う時は見た目と当たりを見比べてください。");
		}
		ImGui::SameLine();
		ImGui::BeginDisabled(m_hitboxUndo.empty());
		if (ImGui::Button("判定を1つ戻す")) UndoHitbox();
		ImGui::EndDisabled();
	}
	ImGui::Separator();
}

//--------------------------------------------------------------------------------------
//【骨アニメ-追加④】回転・移動・大きさのドラッグを始める（押した時の値と、換算に使う数を覚える）
//--------------------------------------------------------------------------------------
void BoneAnimEditorWindow::BeginToolDrag(const PlayableCharacter::BoneEditTarget& target, const BoneMotion* motion, float footX, float footY)
{
	const BoneSkeletonSetup& setup = target.skeleton->GetSetup(target.facingRight);

	//今の姿（揺れものは入れない＝キーの通りの姿で換算する）
	BonePose pose;
	BoneSkeleton::ComputePose(setup, motion, m_frame, target.skeleton->GetBorrow(), pose);

	m_toolDragging = true;
	m_toolUndoPushed = false;
	m_toolPressFootX = footX;
	m_toolPressFootY = footY;
	m_toolText.clear();
	m_toolStart.clear();

	//動かす骨：まとめて動かす＝入なら選んでいる骨全部（つまみ・まとめてキーと同じ決まり）、切なら主だけ
	std::vector<std::string> names;
	if (m_moveTogether) names = m_selectedBones;
	else if (!m_selectedBone.empty()) names.push_back(m_selectedBone);

	for (const std::string& name : names) {
		const auto it = setup.boneByName.find(name);
		if (it == setup.boneByName.end() || it->second >= static_cast<int>(pose.world.size())) continue;
		const int index = it->second;
		const BoneSetup& bone = setup.bones[static_cast<std::size_t>(index)];

		ToolStart s;
		s.name = name;
		if (motion != nullptr) SampleBonePose(*motion, name, m_frame, s.rotate, s.moveX, s.moveY, s.scaleX, s.scaleY);

		//回転の向きの符号：親が裏返っている（a*d − b*c が負）なら、画面で右回りがキーでは逆回り
		//（親が無い骨・反転を受け継がない骨は +1）
		s.sign = 1.0f;
		const bool inheritsReflection = !(bone.inherit == BoneInherit::OnlyTranslation || bone.inherit == BoneInherit::NoRotationOrReflection || bone.inherit == BoneInherit::NoScaleOrReflection);
		if (bone.parent >= 0 && inheritsReflection) {
			const BoneWorld& p = pose.world[static_cast<std::size_t>(bone.parent)];
			if (p.a * p.d - p.b * p.c < 0.0f) s.sign = -1.0f;
		}

		//移動：親の姿勢の逆（画面で動かした量 → キーの移動の量）。押した時に1回だけ求める（親も一緒に動かす時にずれないように）
		if (bone.parent < 0) {
			s.inv[0] = 1.0f; s.inv[1] = 0.0f; s.inv[2] = 0.0f; s.inv[3] = 1.0f;
			s.canMove = true;
		}
		else {
			const BoneWorld& p = pose.world[static_cast<std::size_t>(bone.parent)];
			const float det = p.a * p.d - p.b * p.c;
			if (std::fabs(det) >= 0.000001f) {
				s.inv[0] = p.d / det; s.inv[1] = -p.b / det; s.inv[2] = -p.c / det; s.inv[3] = p.a / det;
				s.canMove = true;
			}
		}
		m_toolStart.push_back(s);

		//主の骨：根元（回す・伸ばす中心）と、骨の向き（大きさの横の軸）
		if (name == m_selectedBone) {
			const BoneWorld& w = pose.world[static_cast<std::size_t>(index)];
			m_toolPivotX = w.worldX;
			m_toolPivotY = w.worldY;
			const float len = std::sqrt(w.a * w.a + w.c * w.c);
			if (len > 0.0001f) { m_toolAxisU[0] = w.a / len; m_toolAxisU[1] = w.c / len; }
			else { m_toolAxisU[0] = 1.0f; m_toolAxisU[1] = 0.0f; }
		}
	}
	if (m_toolStart.empty()) m_toolDragging = false; //動かせる骨が無い
}

//--------------------------------------------------------------------------------------
//【骨アニメ-追加④】画面のクリック・ドラッグ（骨を選ぶ・四角で囲む・回す・動かす・伸ばす）
//--------------------------------------------------------------------------------------
void BoneAnimEditorWindow::UpdateBoneTool(const PlayableCharacter::BoneEditTarget& target, bool isPaused)
{
	if (target.skeleton == nullptr || target.motions == nullptr) return;
	if (IsHitboxTool()) { m_toolDragging = m_boxSelecting = false; return; } //判定の道具は UpdateHitboxEdit() が読む

	const ImGuiIO& io = ImGui::GetIO();
	BoneMotionSet& set = *target.motions;
	BoneMotion* motion = CurrentMotion(set);
	const BoneSkeletonSetup& setup = target.skeleton->GetSetup(target.facingRight);
	ImDrawList* dl = ImGui::GetForegroundDrawList();

	//画面の骨（描いている線と同じ式＝見えている所が当たる）
	std::vector<BoneSkeleton::ScreenBone> bones;
	if (!target.skeleton->ComputeScreenBones(target.facingRight, motion, m_frame, io.DisplaySize.x, io.DisplaySize.y, bones)) return;

	//マウスの下の、掴める骨（隠していない骨で、線から 10 ピクセル以内で一番近い骨）
	auto boneUnderMouse = [&]() {
		float best = 10.0f;
		int bestIndex = -1;
		for (std::size_t i = 0; i < bones.size() && i < setup.bones.size(); ++i) {
			if (IsBoneHidden(setup.bones[i].name)) continue;
			const float d = DistanceToSegment(io.MousePos.x, io.MousePos.y, bones[i].x0, bones[i].y0, bones[i].x1, bones[i].y1);
			if (d < best) { best = d; bestIndex = static_cast<int>(i); }
		}
		return bestIndex;
		};

	//画面のピクセル → 姿の座標（足元から見た位置・上が＋）。★向きには常に true★（画面の骨は反転せずに画面へ直しているため）
	auto toFoot = [&](float sx, float sy, float& fx, float& fy) {
		return target.skeleton->ScreenToFoot(sx, sy, io.DisplaySize.x, io.DisplaySize.y, true, fx, fy);
		};

	//----- 押した瞬間（止めている時・窓の上でない・「骨の線」が入の時だけ。追加②の「見えない物は触れない」を引き継ぐ）-----
	if (!IsToolDragging() && isPaused && m_showBoneLines && !io.WantCaptureMouse && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
		m_playing = false;
		const int hit = boneUnderMouse();
		float fx = 0.0f, fy = 0.0f;
		const bool haveFoot = toFoot(io.MousePos.x, io.MousePos.y, fx, fy);
		if (hit >= 0) {
			const std::string& name = setup.bones[static_cast<std::size_t>(hit)].name;
			if (io.KeyCtrl) {
				ToggleBone(name); //Ctrl：足す／外すだけ（ドラッグは始めない）
			}
			else if (m_tool == BoneTool::Select) {
				SelectOnlyBone(name); //選択の道具：1本だけ
			}
			else {
				//回転・移動・大きさ：選ばれている骨なら選択を崩さず主だけ替え、選ばれていなければ1本だけにしてドラッグを始める
				if (IsBoneSelected(name)) MakePrimary(name);
				else SelectOnlyBone(name);
				if (haveFoot) BeginToolDrag(target, motion, fx, fy);
			}
		}
		else if (m_tool == BoneTool::Select) {
			//選択の道具で空いた所：四角で囲むを始める
			m_boxSelecting = true;
			m_boxAdd = io.KeyCtrl;
			m_toolPressX = io.MousePos.x;
			m_toolPressY = io.MousePos.y;
		}
		else if (!m_selectedBones.empty() && haveFoot) {
			//回転・移動・大きさで空いた所：今の選択を操作する
			BeginToolDrag(target, motion, fx, fy);
		}
	}

	//----- 四角で囲む -----
	if (m_boxSelecting) {
		const float x0 = (std::min)(m_toolPressX, io.MousePos.x), x1 = (std::max)(m_toolPressX, io.MousePos.x);
		const float y0 = (std::min)(m_toolPressY, io.MousePos.y), y1 = (std::max)(m_toolPressY, io.MousePos.y);
		dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x1, y1), IM_COL32(255, 255, 255, 30));
		dl->AddRect(ImVec2(x0, y0), ImVec2(x1, y1), IM_COL32(255, 255, 255, 200), 0.0f, 0, 1.5f);
		if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
			m_boxSelecting = false;
			if (x1 - x0 >= 4.0f || y1 - y0 >= 4.0f) { //小さく動かしただけ（ただのクリック）は何もしない
				//根元の点が四角の中にある、隠していない骨（骨組みの並び順）
				std::vector<std::string> names = m_boxAdd ? m_selectedBones : std::vector<std::string>{};
				for (std::size_t i = 0; i < bones.size() && i < setup.bones.size(); ++i) {
					if (IsBoneHidden(setup.bones[i].name)) continue;
					if (bones[i].x0 >= x0 && bones[i].x0 <= x1 && bones[i].y0 >= y0 && bones[i].y0 <= y1) names.push_back(setup.bones[i].name);
				}
				SelectBonesReplace(names); //主と並びは小関数の中で一緒に変える
			}
		}
	}

	//----- 回転・移動・大きさのドラッグ -----
	if (m_toolDragging) {
		if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
			//離した：終わり
			m_toolDragging = false;
			m_toolStart.clear();
			m_toolText.clear();
		}
		else {
			float fx = 0.0f, fy = 0.0f;
			if (toFoot(io.MousePos.x, io.MousePos.y, fx, fy)) {
				//写しは「値が初めて変わった時」に1回だけ取る（押しただけでは記録を増やさない）
				auto ensureUndo = [&]() {
					if (!m_toolUndoPushed) { PushUndo(set); m_toolUndoPushed = true; }
					motion = CurrentMotion(set);
					};
				const float pi = 3.14159265f;

				if (m_tool == BoneTool::Rotate) {
					//根元から見た角度の差（押した時からの合計）。根元のすぐ近くは角度が測れないので何もしない
					const float px = m_toolPressFootX - m_toolPivotX, py = m_toolPressFootY - m_toolPivotY;
					const float nx = fx - m_toolPivotX, ny = fy - m_toolPivotY;
					if (px * px + py * py >= 16.0f && nx * nx + ny * ny >= 16.0f) {
						float delta = (std::atan2(ny, nx) - std::atan2(py, px)) * 180.0f / pi;
						while (delta > 180.0f) delta -= 360.0f;   //−180〜180 に直す（真左をまたいだ時に1周しないように）
						while (delta < -180.0f) delta += 360.0f;
						if (io.KeyShift) delta = std::round(delta / 15.0f) * 15.0f; //Shift：15度ずつ
						if (delta != 0.0f || m_toolUndoPushed) {
							ensureUndo();
							for (const ToolStart& s : m_toolStart) {
								SetKey1(motion->bones[s.name].rotate, m_frame, s.rotate + delta * s.sign, m_keyCurve);
							}
							m_toolText = std::format("{:+.1f}°", delta); //C++20：std::format で符号付き
						}
					}
				}
				else if (m_tool == BoneTool::Move) {
					//画面で動かした量（姿の座標）を、骨ごとに親の姿勢の逆でキーの量に直す。1ピクセル単位にそろえる（ドット絵）
					const float dx = fx - m_toolPressFootX, dy = fy - m_toolPressFootY;
					if (dx != 0.0f || dy != 0.0f || m_toolUndoPushed) {
						ensureUndo();
						for (const ToolStart& s : m_toolStart) {
							if (!s.canMove) continue;
							const float kx = s.inv[0] * dx + s.inv[1] * dy;
							const float ky = s.inv[2] * dx + s.inv[3] * dy;
							SetKey2(motion->bones[s.name].translate, m_frame, std::round(s.moveX + kx), std::round(s.moveY + ky), m_keyCurve);
						}
						m_toolText = std::format("({:+.0f}, {:+.0f})", dx, dy);
					}
				}
				else if (m_tool == BoneTool::Scale) {
					//骨の向き u に沿った成分＝横、直角 v＝縦。押した時の長さに対する今の長さの比（根元のすぐ近くは 1 のまま）
					const float ux = m_toolAxisU[0], uy = m_toolAxisU[1];
					const float vx = -uy, vy = ux;
					const float pxv = m_toolPressFootX - m_toolPivotX, pyv = m_toolPressFootY - m_toolPivotY;
					const float nxv = fx - m_toolPivotX, nyv = fy - m_toolPivotY;
					float rx = 1.0f, ry = 1.0f;
					if (io.KeyShift) {
						const float lp = std::sqrt(pxv * pxv + pyv * pyv);
						if (lp >= 4.0f) rx = ry = std::sqrt(nxv * nxv + nyv * nyv) / lp; //縦横同じ
					}
					else {
						const float pu = pxv * ux + pyv * uy, pv = pxv * vx + pyv * vy;
						if (std::fabs(pu) >= 4.0f) rx = (nxv * ux + nyv * uy) / pu;
						if (std::fabs(pv) >= 4.0f) ry = (nxv * vx + nyv * vy) / pv;
					}
					if (rx != 1.0f || ry != 1.0f || m_toolUndoPushed) {
						ensureUndo();
						for (const ToolStart& s : m_toolStart) {
							SetKey2(motion->bones[s.name].scale, m_frame, s.scaleX * rx, s.scaleY * ry, m_keyCurve);
						}
						m_toolText = std::format("×{:.2f} / ×{:.2f}", rx, ry);
					}
				}
			}
		}
	}

	//----- 表示（窓の後ろに隠れないよう、一番手前に描く）-----
	if (!m_showBoneLines) return;
	//マウスの下の掴める骨を白く縁取る（ドラッグしていない時）
	if (!IsToolDragging() && !io.WantCaptureMouse) {
		const int hover = boneUnderMouse();
		if (hover >= 0) {
			const std::size_t i = static_cast<std::size_t>(hover);
			dl->AddLine(ImVec2(bones[i].x0, bones[i].y0), ImVec2(bones[i].x1, bones[i].y1), IM_COL32(255, 255, 255, 200), 5.0f);
		}
	}
	//主の骨の根元に、道具ごとの印
	const auto primary = setup.boneByName.find(m_selectedBone);
	if (primary != setup.boneByName.end() && primary->second < static_cast<int>(bones.size())) {
		const ImVec2 root(bones[static_cast<std::size_t>(primary->second)].x0, bones[static_cast<std::size_t>(primary->second)].y0);
		const ImU32 c = IM_COL32(255, 200, 40, 200);
		if (m_tool == BoneTool::Rotate) dl->AddCircle(root, 40.0f, c, 0, 1.5f);
		else if (m_tool == BoneTool::Move) {
			dl->AddLine(ImVec2(root.x - 18, root.y), ImVec2(root.x + 18, root.y), c, 1.5f);
			dl->AddLine(ImVec2(root.x, root.y - 18), ImVec2(root.x, root.y + 18), c, 1.5f);
		}
		else if (m_tool == BoneTool::Scale) dl->AddRect(ImVec2(root.x - 10, root.y - 10), ImVec2(root.x + 10, root.y + 10), c, 0.0f, 0, 1.5f);
		if (m_toolDragging && m_tool == BoneTool::Rotate) dl->AddLine(root, io.MousePos, c, 1.0f);
	}
	//ドラッグ中の量の文字（マウスの右下）
	if (m_toolDragging && !m_toolText.empty()) {
		dl->AddText(ImVec2(io.MousePos.x + 14.0f, io.MousePos.y + 14.0f), IM_COL32(255, 255, 255, 255), m_toolText.c_str());
	}
}
