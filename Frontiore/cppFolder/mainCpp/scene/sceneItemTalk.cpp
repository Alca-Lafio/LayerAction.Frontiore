#include "../../../headerFolder/mainHeader/scene/sceneItemTalk.h"
#include "../../../headerFolder/mainHeader/StoryFlow.h" //【St2】ストーリーの流れ
#include "../../../headerFolder/textUtility/UiSystem.h" //【口パク・まばたき】g_UiSystem（文字送りが終わったか）
#include "../../../headerFolder/System/constantFile.h"  //【バックログ】SCREEN_HEIGHT（文字の大きさを画面に合わせる）
#include "imgui/imgui.h"                                 //【バックログ】履歴の窓・画面の案内
#include "../../../headerFolder/System/SoundBank.h"     //【会話の音】BGM・効果音
#include "../../../headerFolder/mainHeader/TalkHud.h"   //【第21週-M6】画面の案内とバックログの窓（ステージを止めて会話と共通）

//【ストーリーエディタ】テスト再生の頼み
std::string sceneItemTalk::s_testScenario;
int sceneItemTalk::s_testStartNode = TalkController::kStartNodeId;
SceneID sceneItemTalk::s_testReturn = TITLE;

void sceneItemTalk::Init(void) {

	//【St7】背景・立ち絵は会話に入った時（SceneTrans）に TalkStageView が用意する

	//【St6】会話のフラグは、ストーリーのフラグ（セーブに残る物）を使う
	m_talk.SetFlagStore(&StoryFlow::GetFlags());

	//【既読】読んだ台詞も、ストーリーの物（セーブに残る）を使う
	m_talk.SetReadStore(&StoryFlow::GetReadNodes());

}

void sceneItemTalk::Update(void) {

	//【St7】会話は時間（演出の秒数）が要るので、FixedUpdate(dt) の方で進める

}

//【St7】固定ステップごとの更新（sceneManager が Update() の直後に呼ぶ）
void sceneItemTalk::FixedUpdate(float dt) {

	//【St1】会話を進める（入力は固定ステップ用の「押した瞬間」で読む。dt は演出の時間）
	m_talk.Update(dt);

	//【会話の音】BGM のフェード・鳴り終わった効果音の片付け
	SoundBank::Get().Update(dt);

	//【St7】表示するノードが変わっていたら、立ち絵・背景を決め直す
	PresentIfChanged();

	//会話が続いていれば、ここまで
	if (m_talk.IsActive()) return;

	//【ストーリーエディタ】テスト再生なら、頼んだシーン（エディタ）へ戻る
	if (m_testPlaying) {
		RootGameData::gloInt_nowSceneID = m_testReturn;
		return;
	}

	//【St2】ストーリーの途中なら、次の段へ（会話・ステージ・章の終わり＝タイトル、どこへ行くかは StoryFlow が答える）
	if (StoryFlow::IsActive()) {
		StoryFlow::Advance();
		RootGameData::gloInt_nowSceneID = StoryFlow::GetSceneToGo();

		//次も会話なら、シーンは同じ（ITEM_TALK）なので切り替えが起きない。ここで次の会話を始める
		//（背景・立ち絵はそのまま引き継ぐ＝同じ場面の続きとして見せる）
		const StoryFlow::Step* next = StoryFlow::GetCurrentStep();
		if (next != nullptr && next->type == StoryFlow::StepType::Talk) {
			StartCurrentTalk();
			PresentIfChanged();
		}
		return;
	}

	//ストーリーでなければ（St1 のテスト）、タイトルへ戻る
	RootGameData::gloInt_nowSceneID = TITLE;

}

void sceneItemTalk::Draw(void) {

	//【口パク・まばたき】話し手の文字が送られている途中か（途中なら、骨で描く話し手の口が開け閉めする）
	m_stage.SetSpeakerTyping(m_talk.IsActive() && !g_UiSystem.IsDialogueTypewriterFinished());

	//【St7】背景と立ち絵（会話の文字は Game::Draw() の g_UiSystem.Draw() がこの上に描く）
	m_stage.Draw(m_talk.GetFadeAlpha());

	//【バックログ・スキップ・オート】画面の案内とバックログの窓（ImGui。会話の窓より手前に出る）
	DrawTalkOverlay();
}

//--------------------------------------------------------------------------------------
//【バックログ・スキップ・オート】画面の案内とバックログの窓
//--------------------------------------------------------------------------------------
void sceneItemTalk::DrawTalkOverlay(void) {
	//【第21週-M6】中身は TalkHud へ移した（ステージを止めて会話でも同じ物を使うため。見た目・動きは変わらない）
	TalkHud::Draw(m_talk, m_backlogWasOpen);
}

void sceneItemTalk::Uninit(void) {

	//【St1】終了時にも会話を閉じておく
	m_talk.End();

	//【会話の音】音を全部手放す（ゲームの終わり。COM の終了より前＝シーンの Uninit で行う）
	SoundBank::Get().Release();

	//【St7】背景の画像を手放し、借りたキャラの見た目を戻す
	m_stage.End();

}

//シーン切り替え時
void sceneItemTalk::SceneTrans(void) {

	//【St7】舞台（背景・立ち絵）を用意する
	m_stage.Begin();
	m_presentedNodeId = -1;

	//【St7】暗さは 0 から始める（会話シーンに入る時だけ。会話から会話へ続く時は暗いまま引き継ぐ）
	m_talk.ResetFade();

	//【バックログ】会話シーンに入るたびに空から（会話から会話へ続く時は残る）
	m_talk.ClearBacklog();

	//【St1】【St2】入ってきたら会話を始める（ストーリー中ならその段の会話、そうでなければ St1 のテスト）
	//始められなかった時もここではシーンを変えない（この後 oldSceneID を今のIDに合わせるため、ここで切り替えると
	//次のシーンの SceneTrans() が呼ばれないまま進んでしまう）。次の Update() で IsActive()==false を見て先へ進める
	StartCurrentTalk();

	//【St7】最初のノードの立ち絵・背景を決める
	PresentIfChanged();

	//これが最後に必須となる
	RootGameData::gloInt_oldSceneID = RootGameData::gloInt_nowSceneID;
}

//【St1】出て行く時：会話の文字が次のシーンに残らないように閉じる
//※親の RootGameData::SceneTrans_After() は中身が空なので呼ばない
void sceneItemTalk::SceneTrans_After(void) {
	m_talk.End();

	//【会話の音】会話のシーンを出る時は BGM を止める（会話から会話へ続く間は、同じシーンなので流れ続ける）
	//※出た先のシーンは SoundBank の Update() を呼ばないので、フェードせずにすぐ止める
	SoundBank::Get().StopBgm(0.0f);

	//【ストーリーエディタ】テスト再生を終える：フラグの入れ物をストーリーの物へ戻す
	if (m_testPlaying) {
		m_testPlaying = false;
		m_talk.SetFlagStore(&StoryFlow::GetFlags());
		m_talk.SetReadStore(&StoryFlow::GetReadNodes());
	}

	//【St7】背景の画像を手放し、借りたキャラの見た目（大きさ・色）を戻す
	m_stage.End();
}

//【St2】今流すべき会話を始める
void sceneItemTalk::StartCurrentTalk(void) {
	//【ストーリーエディタ】テスト再生の頼みがあれば、それを流す（1回で下ろす）。フラグはその場限りの入れ物（自分の物）を空にして使う
	if (!s_testScenario.empty() && !m_testPlaying) {
		m_testPlaying = true;
		m_testReturn = s_testReturn;
		m_talk.SetFlagStore(nullptr);
		m_talk.GetFlags().Clear();
		m_talk.SetReadStore(nullptr); //テストでは既読を付けない（スキップは Ctrl+Shift で）
		m_talk.Start(s_testScenario, s_testStartNode);

		//【会話の文字送り】出てくる骨の立ち絵を先に読む（ここで return するので、関数の最後とは別に書く）
		if (m_talk.IsActive()) m_stage.Preload(m_talk.GetNodes());

		s_testScenario.clear();
		return;
	}

	const StoryFlow::Step* step = StoryFlow::GetCurrentStep();
	if (step != nullptr && step->type == StoryFlow::StepType::Talk) {
		//ストーリーの段の会話（失敗したら、次の Update() で飛ばして先へ進む＝話が抜けても止まらない）
		m_talk.Start(step->name);
	}
	else {
		//ストーリーではない（St1 のテスト入口）
		m_talk.Start(kTestScenarioName);
	}

	//【会話の文字送り】出てくる骨の立ち絵を先に読む（初めて描く時に読むと画面が止まり、文字送りが一気に進むため）
	//m_stage.Begin() の後に呼ばれる：SceneTrans() は Begin() の後にここを呼ぶ。会話から会話へ続く時は Begin() を呼ばないので、読んだ子は残る
	//PresentIfChanged()（＝Apply()）より前に読んでおく（呼ぶ側は、ここの後で PresentIfChanged() を呼ぶ）
	if (m_talk.IsActive()) m_stage.Preload(m_talk.GetNodes());
}

//【St7】表示するノードが変わっていたら、舞台に伝える
void sceneItemTalk::PresentIfChanged(void) {
	//【St7】暗転の途中なら、真っ暗になるまで差し替えない（暗転の裏で場面を変える）
	if (!m_talk.CanPresentVisuals()) return;

	const int shownId = m_talk.GetShownNodeId();
	//-1 は「次のノードをまだ出していない」間（演出だけのノードの直後など）。次のノードが出るまで待つ
	if (shownId < 0 || shownId == m_presentedNodeId) return;
	m_presentedNodeId = shownId;

	const NovelNode* node = m_talk.GetCurrentNode();
	if (node != nullptr) {
		m_stage.Apply(*node);
	}
}
