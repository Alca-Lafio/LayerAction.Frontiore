#pragma once

//【AL-3】全体ストップの管理役
//「ゲーム全体を何フレーム止めるか」の残りと、次のフレームから効く要求を持つ
//StageData が1つ持ち、FixedUpdate() の一番最初に要求を反映して、止まるかどうかを決める
//※中身が int だけなので、何もインクルードしない（Windows.hを巻き込まないため）
class HitStopController
{
public:
	//全体ストップを要求する（次のフレームの最初に反映される）
	//要求は「今の要求と大きい方」にする（足さない）。0以下の要求は何もしない
	//ActionTuning::globalHitStopMaxFrames を超えたら、上限で切ってログを出す
	void Request(int frames);

	//フレームの最初に呼ぶ：要求を、残りへ「大きい方」で反映し、要求を0に戻す
	void ApplyPendingRequest(void);

	//残りがあれば1減らしてtrue（このフレームは止まる）、無ければfalseを返す
	//★ApplyPendingRequest() の直後に、1フレーム1回だけ呼ぶこと★
	bool ConsumeFrame(void);

	//残り・要求を0に戻す（StageData の Load()・Reset() で呼ぶ）
	void Clear(void);

private:
	//残りフレーム数（0＝止まっていない）
	int m_remainingFrames = 0;

	//次のフレームから効く要求（0＝要求なし）
	int m_pendingFrames = 0;
};
