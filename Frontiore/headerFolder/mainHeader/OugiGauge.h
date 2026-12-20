#pragma once

//【AL-6 13A1】必殺技のゲージ（小さな部品。ActionCooldown と同じくらいの大きさ）
//持ち主は PlayerActor（キャラデータには置かない＝キャラを切り替えても残る）
//ゲージは小数（float）で持つ。最大値は ActionTuning の ougiGaugeMax を毎回読む（Act17で変えるとその場で効く）
//※ヘッダーでは何もインクルードしない（Windows.hを巻き込まないため。最大値を読む処理は OugiGauge.cpp に書く）
class OugiGauge
{
public:
	//足す（0以下なら何もしない）。最大値で止める（ストックは1回分）
	//足した後、最大値との差が0.001未満なら最大値ちょうどにそろえる（0.1を10回足すと 0.99999994 のようになり、
	//「見た目は満タンなのに撃てない」になるのを防ぐ）
	void Add(float amount);

	//満タンか（最大値「以上」。Act17で最大値を下げた時も満タン扱いになる）
	bool IsFull(void) const;

	//使い切る（0に。必殺技を撃った瞬間）
	void Consume(void) { m_value = 0.0f; }

	//0に戻す（Init() の③。やり直し・エディタへ戻る・シーン切替）
	void Reset(void) { m_value = 0.0f; }

	//満タンにする（Act17の開発用ボタン）
	void Fill(void);

	//今の割合（0〜1。1を超えないよう丸める。表示用）
	float GetRatio(void) const;

	//今の値・最大値（表示・ログ用）
	float GetValue(void) const { return m_value; }
	float GetMax(void) const;

private:
	//今の値（0〜最大値）
	float m_value = 0.0f;
};
