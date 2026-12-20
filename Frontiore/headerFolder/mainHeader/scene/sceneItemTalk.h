#pragma once
#include "../RootGameData.h"
#include "../TalkController.h" //【St1】会話の橋渡し役
#include "../TalkStageView.h"  //【St7】会話の舞台（背景・立ち絵）


//【St1】会話シーン（うちの子の掛け合いを流す）
//今は Debug のタイトルで F6 → テスト用のシナリオを流し、終わったらタイトルへ戻る。
//ストーリーモードからの入場・本編との行き来は St2 で作る
class sceneItemTalk :
	public RootGameData
{


public:

	virtual void Init(void);	//初期化
	virtual void Update(void);	//更新
	virtual void FixedUpdate(float dt) override; //【St7】固定ステップの更新（会話・演出を進める）
	virtual void Draw(void);	//描画
	virtual void Uninit(void);	//終了

	virtual void SceneTrans(void);//シーン遷移時の実行(初期化)
	virtual void SceneTrans_After(void) override; //【St1】出て行く時に会話を閉じる

	//【ストーリーエディタ】テスト再生：次に会話シーンに入った時、このシナリオをこのノードから流し、終わったら戻り先へ帰る
	//（ストーリーのフラグは使わない＝テストで立てたフラグがセーブに混ざらない）
	static void RequestTestPlay(const std::string& scenarioName, int startNodeId, SceneID returnScene) {
		s_testScenario = scenarioName; s_testStartNode = startNodeId; s_testReturn = returnScene;
	}

protected:
	//【ストーリーエディタ】テスト再生の頼み（s_testScenario が空なら無し）と、今テスト再生中か
	static std::string s_testScenario;
	static int s_testStartNode;
	static SceneID s_testReturn;
	bool m_testPlaying = false;
	SceneID m_testReturn = TITLE;


	//【St1】会話の進行と表示の橋渡し
	TalkController m_talk;

	//【St1】St1 で流すテスト用のシナリオ名（asset/bin/scenario/json/St1_Test.json）
	static constexpr const char* kTestScenarioName = "St1_Test";

	//【St2】今流すべき会話を始める（ストーリー中ならその段の会話、そうでなければ St1 のテスト）
	void StartCurrentTalk(void);

	//【St7】表示するノードが変わっていたら、舞台（背景・立ち絵）に伝える
	void PresentIfChanged(void);

	//【St7】会話の舞台（背景と左右2枠の立ち絵）
	TalkStageView m_stage;

	//【St7】最後に舞台へ伝えたノードのID（-1＝まだ）
	int m_presentedNodeId = -1;

	//【バックログ・スキップ・オート】画面の案内（右上）とバックログの窓
	void DrawTalkOverlay(void);
	bool m_backlogWasOpen = false; //前のフレームでバックログを開いていたか（開いた瞬間だけ一番下へ送る）

};
