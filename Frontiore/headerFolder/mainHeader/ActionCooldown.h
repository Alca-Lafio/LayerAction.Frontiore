#pragma once

//【AL-3 10A1】アクションのクールダウン（共通部品）
//「あと何秒で使えるか」の残り時間と、始めた時の長さを持つだけの小さなクラス
//スマッシュで使う（将来、他のアクションのクールダウンにも同じ物を使う）
//進めるのは持ち主（持ち主の Update() が Tick() を呼ぶ）なので、持ち主が止まればクールダウンも止まる
//※中身が float だけなので、何もインクルードしない（Windows.hを巻き込まないため）
class ActionCooldown
{
public:
	//クールダウンを始める（seconds が0以下なら、すぐ使える状態のまま）
	void Start(float seconds) {
		m_durationSeconds = (seconds > 0.0f) ? seconds : 0.0f;
		m_remainingSeconds = m_durationSeconds;
	}

	//残り時間を dt 秒だけ減らす（0未満にはしない）
	void Tick(float dt) {
		if (m_remainingSeconds > 0.0f) {
			m_remainingSeconds -= dt;
			if (m_remainingSeconds < 0.0f) {
				m_remainingSeconds = 0.0f;
			}
		}
	}

	//使えるか（残り時間が0）
	bool IsReady(void) const { return m_remainingSeconds <= 0.0f; }

	//残り時間（秒）
	float GetRemainingSeconds(void) const { return m_remainingSeconds; }

	//残り時間の割合（1＝始めたばかり、0＝使える）。長さが0なら0
	float GetRemainingRatio(void) const {
		return (m_durationSeconds > 0.0f) ? (m_remainingSeconds / m_durationSeconds) : 0.0f;
	}

	//すぐ使える状態に戻す（Init()・開発用の「クールダウンを0にする」）
	void Clear(void) {
		m_remainingSeconds = 0.0f;
		m_durationSeconds = 0.0f;
	}

private:
	float m_remainingSeconds = 0.0f; //残り時間（秒）
	float m_durationSeconds = 0.0f;  //始めた時の長さ（秒。割合の分母）
};
