#pragma once
#include <string>
#include "TalkController.h" //会話の進行（会話シーンと同じ物）
#include "TalkStageView.h"  //立ち絵の舞台（会話シーンと同じ物。重ねる見せ方で使う）

//【第21週-M6 掛け合い②】ステージを止めて会話（出し方C）
//・シーンを変えずに、今の会話の部品（TalkController・TalkStageView・会話の窓 g_UiSystem）をインゲームの上に重ねる
//　→ 敵・弾・プレイヤーの位置はそのまま残り、会話が終わったら続きから動き出す
//・背景は描かず、下のステージを暗くして見せる（台詞に背景の指定があれば、そこから背景を描く）
//・フラグ・既読はストーリーの物（セーブに残る物）を使う（会話シーンと同じ）
//・止めている間の扱い（ステージ・入力・HUD を止める）は、持ち主のシーン（sceneMainGame）が IsActive() を見て決める
class StageTalkOverlay
{
public:
	//会話を始める（名前は asset/bin/scenario/<名前>.beve の <名前>）。始められなければ false（ステージはそのまま動く）
	bool Start(const std::string& scenarioName);

	//固定ステップから呼ぶ（会話を進める・音・立ち絵の差し替え）。終わったら片付ける
	void FixedUpdate(float dt);

	//UI のフェーズ（正射影）で呼ぶ：暗くした板・立ち絵・画面の案内（会話の文字は Game::Draw() の g_UiSystem が上に描く）
	void Draw(void);

	//途中でやめる（シーンを出る時など。何度呼んでもよい）
	void End(void);

	//会話中か
	bool IsActive(void) const { return m_active; }

private:
	//表示するノードが変わっていたら、舞台に伝える（sceneItemTalk::PresentIfChanged() と同じ手順）
	void PresentIfChanged(void);

	TalkController m_talk;        //会話の進行
	TalkStageView m_stage;        //立ち絵の舞台
	int m_presentedNodeId = -1;   //最後に舞台へ伝えたノード
	bool m_backlogWasOpen = false; //画面の案内：前のフレームでバックログを開いていたか
	bool m_active = false;        //会話中か
};
