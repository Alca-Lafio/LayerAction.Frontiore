#include "../../headerFolder/mainHeader/OugiGauge.h"
#include "../../headerFolder/mainHeader/RootGameData.h" //RootGameData::actionTuning（ougiGaugeMax）を使うために必要
#include "../../headerFolder/System/ConsoleLogger.h"    //補正のログに使う

namespace
{
	//最大値との差がこれ未満なら、最大値ちょうどにそろえる（小数の誤差で満タンにならないのを防ぐ）
	constexpr float GAUGE_SNAP_EPSILON = 0.001f;

	//最大値の不正値（0以下）のログを、既に出したか（ゲージは1つしか無いので、ファイルの中に1つだけ持つ）
	bool s_hasLoggedInvalidMax = false;
}

float OugiGauge::GetMax(void) const {
	//最大値は使う瞬間に読む（データの不正値は使う瞬間に補正してログ）
	float maxValue = RootGameData::actionTuning.ougiGaugeMax;

	//0以下は1として扱う。ログは最初の1回だけ
	if (maxValue <= 0.0f) {
		if (!s_hasLoggedInvalidMax) {
			ConsoleLogger::LogF("[OugiGauge] ゲージの最大値が0以下です（値={}）。1として扱います", maxValue);
			s_hasLoggedInvalidMax = true;
		}
		maxValue = 1.0f;
	}
	return maxValue;
}

void OugiGauge::Add(float amount) {
	//0以下は足さない（倍率は負なら0に補正済みなので、普通は来ない）
	if (amount <= 0.0f) {
		return;
	}

	//足して、最大値で止める
	const float maxValue = GetMax();
	m_value += amount;
	if (m_value > maxValue) {
		m_value = maxValue;
	}

	//最大値との差がわずかなら、最大値ちょうどにそろえる
	if (maxValue - m_value < GAUGE_SNAP_EPSILON) {
		m_value = maxValue;
	}
}

bool OugiGauge::IsFull(void) const {
	//最大値「以上」なら満タン
	return m_value >= GetMax();
}

void OugiGauge::Fill(void) {
	//今の最大値ちょうどにする
	m_value = GetMax();
}

float OugiGauge::GetRatio(void) const {
	//割合を求め、1を超えないよう丸める（Act17で最大値を下げた時のため）
	const float ratio = m_value / GetMax();
	if (ratio > 1.0f) {
		return 1.0f;
	}
	if (ratio < 0.0f) {
		return 0.0f;
	}
	return ratio;
}
