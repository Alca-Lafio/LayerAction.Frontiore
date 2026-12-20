#pragma once
#include "../System/Vector.h"    //Vector2・Vector3を使うために必要
#include "../System/Collision.h" //LayerID・DepthID・SlotToWorldZ()（BlockData.h経由）を使うために必要

//【AL-3 10A3】レイヤー間移動の地点（位置・レイヤー・depth）
struct SlotPoint
{
	Vector2 pos = { 0.0f, 0.0f };             //位置（マス。XY）
	LayerID layer = LayerID::Layer_Default;   //レイヤー（★ゼロ初期化に頼らない。0はLayer_Front★）
	DepthID depth = DepthID::Depth_Middle;    //depth
};

//【AL-3 10A3】レイヤー間移動の共通部品
//出発地点から到着地点へ、決まったフレーム数で弧を描いて移る「見た目の動き」だけを受け持つ
//★敵もプレイヤーも知らない★（中に EnemyActor 等を一切書かない。【AL-5 11A2】プレイヤーのスライド・チェイスにも使う）
//進めるのは持ち主（持ち主の Update() が Advance() を呼ぶ）なので、持ち主が止まれば部品も止まる
//（ヒットストップ・全体ストップに、この部品は何もしなくても対応できる）
//★開始したフレームには Advance() を呼ばない★（弾の進み方と同じく、持ち主の更新が「次のフレームから」呼ぶ）
class LayerTransition
{
public:
	//移動を始める
	//レイヤー差が−1・0・+1でなければ、ログを出して開始しない（falseを返す。今の状態は変えない）
	//全体フレーム数が0以下なら、1に補正してログを出す
	//arcHeight：弧の高さ（マス）。進み具合の真ん中で、この高さだけ上に持ち上がる
	bool Start(const SlotPoint& departure, const SlotPoint& arrival, int totalFrames, float arcHeight);

	//経過を1フレーム進める。全体に達したら止まる（このフレームで終わったことを IsFinishedThisFrame() で返す）
	void Advance(void);

	//【AL-5 11A1】張り直し：今の進み具合を起点として覚え、そこから100%までを newRemainingFrames で進む
	//出発・到着・弧はそのまま（軌道は同じで、速さだけ変わる）。動いていなければ何もしない
	//newRemainingFrames が0以下なら1に補正してログ
	void Retime(int newRemainingFrames);

	//動いているか
	bool IsMoving(void) const { return m_isMoving; }

	//進み具合（0〜1）。動いていなければ、終わった後は1、始まる前は0
	float GetProgress(void) const;

	//見た目上の位置
	//X・Y（マス）：出発→到着を進み具合で直線補間し、Yに弧（sin(π×進み具合)×弧の高さ）を足す
	//Z（★ピクセル。SlotToWorldZ() と同じ単位★）：出発のスロットZ→到着のスロットZを補間
	Vector3 GetVisualPos(void) const;

	//このフレームの Advance() で終わったか（次の Advance()・Start()・Clear() で false に戻る）
	bool IsFinishedThisFrame(void) const { return m_isFinishedThisFrame; }

	//【AL-5 11A2】出発地点・到着地点（カメラZの補間で、出発・到着のレイヤーを読むのに使う）
	const SlotPoint& GetDeparture(void) const { return m_departure; }
	const SlotPoint& GetArrival(void) const { return m_arrival; }

	//何も動いていない状態に戻す
	void Clear(void);

private:
	SlotPoint m_departure;            //出発地点
	SlotPoint m_arrival;              //到着地点
	int m_totalFrames = 1;            //全体のフレーム数（1以上に補正済み）
	int m_elapsedFrames = 0;          //経過フレーム数
	float m_arcHeight = 0.0f;         //弧の高さ（マス）
	bool m_isMoving = false;          //動いているか
	bool m_isFinishedThisFrame = false; //このフレームの Advance() で終わったか
	float m_retimeBaseProgress = 0.0f; //【AL-5 11A1】張り直しの起点の進み具合（0〜1。Start() で0）
};
