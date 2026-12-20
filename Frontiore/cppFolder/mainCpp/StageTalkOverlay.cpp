#include "../../headerFolder/mainHeader/StageTalkOverlay.h"
#include "../../headerFolder/mainHeader/StoryFlow.h"     //ストーリーのフラグ・既読（セーブに残る物）
#include "../../headerFolder/mainHeader/TalkHud.h"       //画面の案内とバックログの窓（会話シーンと共通）
#include "../../headerFolder/textUtility/UiSystem.h"     //g_UiSystem（文字送りが終わったか＝口パク）
#include "../../headerFolder/System/SoundBank.h"         //会話の BGM・効果音
#include "../../headerFolder/System/ConsoleLogger.h"     //ログはコンソールへ
#include "../../headerFolder/mainHeader/RootGameData.h"  //RootGameData::camera（舞台を描く間だけ原点に置く）

//--------------------------------------------------------------------------------------
// 会話を始める
//--------------------------------------------------------------------------------------
bool StageTalkOverlay::Start(const std::string& scenarioName) {
	//前の会話が残っていれば片付ける
	End();

	//フラグ・既読はストーリーの物を使う（会話シーンと同じ）
	m_talk.SetFlagStore(&StoryFlow::GetFlags());
	m_talk.SetReadStore(&StoryFlow::GetReadNodes());
	m_talk.ResetFade();
	m_talk.ClearBacklog();

	//舞台は重ねる見せ方で用意する（背景を描かず、下のステージを暗くする）
	m_stage.SetOverlayMode(true);
	m_stage.Begin();
	m_presentedNodeId = -1;

	//会話を始める（読めなければ舞台を片付けて、ステージを止めない）
	if (!m_talk.Start(scenarioName)) {
		m_stage.End();
		ConsoleLogger::LogF("[StageTalk] 始められませんでした：{}", scenarioName);
		return false;
	}
	m_active = true;
	ConsoleLogger::LogF("[StageTalk] ステージを止めて会話：{}", scenarioName);

	//【会話の文字送り】出てくる骨の立ち絵を先に読む（m_stage.Begin() の後・最初の PresentIfChanged() より前）
	m_stage.Preload(m_talk.GetNodes());

	PresentIfChanged();
	return true;
}

//--------------------------------------------------------------------------------------
// 固定ステップの更新
//--------------------------------------------------------------------------------------
void StageTalkOverlay::FixedUpdate(float dt) {
	if (!m_active) return;

	//会話を進める（入力は固定ステップ用の「押した瞬間」で読む）・音・立ち絵の差し替え
	m_talk.Update(dt);
	SoundBank::Get().Update(dt);
	PresentIfChanged();

	//終わったら片付ける（次のステップからステージが続きを動かす）
	if (!m_talk.IsActive()) {
		ConsoleLogger::Log("[StageTalk] 会話が終わったので、ステージを再開します");
		End();
	}
}

//--------------------------------------------------------------------------------------
// 描画（暗くした板・立ち絵 → 画面の案内。会話の文字は g_UiSystem がこの上に描く）
//--------------------------------------------------------------------------------------
void StageTalkOverlay::Draw(void) {
	if (!m_active) return;
	m_stage.SetSpeakerTyping(m_talk.IsActive() && !g_UiSystem.IsDialogueTypewriterFinished()); //口パク

	//舞台（暗くする板・背景・立ち絵）は「画面の真ん中が原点」で置いてある（会話シーンではカメラが原点にいるため）
	//インゲームのカメラはプレイヤーを追って動いているので、描く間だけカメラを原点に置き、描いたら元に戻す
	//（cls_Object::Draw() は正射影でもカメラのXYを引くため。カメラの値は丸ごと写して戻すので、追従・角度・揺れは変わらない）
	const cls_Camera savedCamera = RootGameData::camera;
	RootGameData::camera.Reset();
	m_stage.Draw(m_talk.GetFadeAlpha());
	RootGameData::camera = savedCamera;

	TalkHud::Draw(m_talk, m_backlogWasOpen);
}

//--------------------------------------------------------------------------------------
// やめる・片付ける
//--------------------------------------------------------------------------------------
void StageTalkOverlay::End(void) {
	m_talk.End();      //会話の窓を閉じる
	m_stage.End();     //背景の画像を手放し、借りたキャラの見た目を戻す（インゲームも同じ charaData を使うため）
	m_stage.SetOverlayMode(false);
	m_active = false;
	m_backlogWasOpen = false;
}

//--------------------------------------------------------------------------------------
// 表示するノードが変わっていたら、舞台に伝える（暗転の途中は、真っ暗になるまで待つ）
//--------------------------------------------------------------------------------------
void StageTalkOverlay::PresentIfChanged(void) {
	if (!m_talk.CanPresentVisuals()) return;
	const int shownId = m_talk.GetShownNodeId();
	if (shownId < 0 || shownId == m_presentedNodeId) return;
	m_presentedNodeId = shownId;
	if (const NovelNode* node = m_talk.GetCurrentNode()) { //C++17：if の中で変数を作り、その場で調べる
		m_stage.Apply(*node);
	}
}
