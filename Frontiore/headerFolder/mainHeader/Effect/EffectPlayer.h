#pragma once
#include <vector> //std::vector（再生中の一覧）を使うために必要
#include <memory> //std::unique_ptr（動いているコマンド）を使うために必要
#include "EffectTypes.h"   //EffectContext・EffectDefinitionを使うために必要
#include "EffectCommand.h" //EffectCommandを使うために必要

class TemporaryMarkDrawer; //前方宣言（描く時に参照で受け取るだけ）

//【AL-3 10A1】演出の実行器
//再生中の演出の一覧を持ち、Advance() で1フレーム進め、終わった物を消す
//StageData が1つ持つ。★演出の時計は描画側★（sceneMainGame::FrameUpdate() から1描画フレームに1回 Advance()）
//全体ストップ・局所ストップでは止まらない。Act17の一時停止中は呼ばれない（止まる）
class EffectPlayer
{
public:
	//演出を再生する（表からIDで引き、最初のステップのコマンドを作って始める）。0・見つからないIDなら何もしない
	void Play(int effectID, const EffectContext& context);

	//1フレーム進める
	//動いているコマンドを全部 Update() し、ステップの時間が来たら次のステップのコマンドを足す
	//★ステップが変わっても、前のステップのコマンドは自分の長さまで動き続ける★
	//全ステップが終わり、全コマンドが終わった演出は一覧から消す
	void Advance(void);

	//動いているコマンドを全部ワールドに描く（StageData::Draw() のフェーズ③から呼ぶ）
	void DrawWorld(TemporaryMarkDrawer& markDrawer) const;

	//【第16週-M3】動いている全コマンドの画面の揺れ（マス）を足し合わせて返す（上限・倍率はここでは掛けない。カメラ側で掛ける）
	Vector2 CalcCameraShakeOffsetCells(void) const;

	//再生中の一覧を空にする（StageData の Load()・Reset() で呼ぶ）
	void Clear(void) { m_playing.clear(); }

private:
	//再生中の演出1つ分
	struct PlayingEffect
	{
		const EffectDefinition* definition = nullptr;              //どの演出か（表の要素。表は起動後に変えないので住所を持ってよい）
		int stepIndex = 0;                                         //今何ステップ目か（ステップの数と同じになったら全ステップ済み）
		int frameInStep = 0;                                       //今のステップの経過（F）
		EffectContext context;                                     //再生の文脈（起点位置など）
		std::vector<std::unique_ptr<EffectCommand>> commands;      //動いているコマンド（前のステップの物も含む）
	};

	//今のステップのコマンドを作って始め、一覧に足す
	static void StartCurrentStep(PlayingEffect& playing);

	//ステップの長さ（F）：指定があればその値、0なら一番長いコマンドの長さ
	static int GetStepLength(const EffectStep& step);

	//再生中の演出の一覧
	std::vector<PlayingEffect> m_playing;
};
