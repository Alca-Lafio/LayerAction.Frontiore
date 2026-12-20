#include "../../headerFolder/mainHeader/LayerTransition.h"

#include <cmath>   //std::sinを使うために必要
#include <numbers> //std::numbers::pi_v（C++20の円周率の定数）を使うために必要
#include "../../headerFolder/System/ConsoleLogger.h" //不正値のログに使う

bool LayerTransition::Start(const SlotPoint& departure, const SlotPoint& arrival, int totalFrames, float arcHeight) {
	//レイヤー差は−1・0・+1だけ（隣のレイヤーまで）。それ以外は開始しない
	const int layerDiff = static_cast<int>(arrival.layer) - static_cast<int>(departure.layer);
	if (layerDiff < -1 || layerDiff > 1) {
		ConsoleLogger::LogF("[LayerTransition] レイヤー差が{}です（−1・0・+1だけ）。移動を開始しません", layerDiff);
		return false;
	}

	//全体フレーム数が0以下なら1として扱う（0で割らないため）
	if (totalFrames <= 0) {
		ConsoleLogger::LogF("[LayerTransition] 全体フレーム数が{}Fです。1Fとして扱います", totalFrames);
		totalFrames = 1;
	}

	//出発・到着・長さ・弧の高さを覚えて、経過0から動き始める
	m_departure = departure;
	m_arrival = arrival;
	m_totalFrames = totalFrames;
	m_elapsedFrames = 0;
	m_arcHeight = arcHeight;
	m_isMoving = true;
	m_isFinishedThisFrame = false;
	m_retimeBaseProgress = 0.0f; //【AL-5 11A1】張り直しの起点は0から
	return true;
}

void LayerTransition::Retime(int newRemainingFrames) {
	//動いていなければ何もしない（終わった後・始まる前は張り直せない）
	if (!m_isMoving) {
		return;
	}

	//新しい残りが0以下なら1として扱う（0で割らないため）
	if (newRemainingFrames <= 0) {
		ConsoleLogger::LogF("[LayerTransition] 張り直しの残りフレーム数が{}Fです。1Fとして扱います", newRemainingFrames);
		newRemainingFrames = 1;
	}

	//今の進み具合を起点にして、経過を0・全体を新しい残りにする（起点〜100%を新しい残りで進む）
	m_retimeBaseProgress = GetProgress();
	m_elapsedFrames = 0;
	m_totalFrames = newRemainingFrames;
}

void LayerTransition::Advance(void) {
	//前のフレームの「終わった」印は消す
	m_isFinishedThisFrame = false;

	//動いていなければ何もしない
	if (!m_isMoving) {
		return;
	}

	//経過を1進め、全体に達したら止まる（このフレームで終わった印を立てる）
	m_elapsedFrames++;
	if (m_elapsedFrames >= m_totalFrames) {
		m_elapsedFrames = m_totalFrames;
		m_isMoving = false;
		m_isFinishedThisFrame = true;
	}
}

float LayerTransition::GetProgress(void) const {
	//経過÷全体（全体は1以上に補正済みなので0で割らない）
	const float ratio = static_cast<float>(m_elapsedFrames) / static_cast<float>(m_totalFrames);

	//【AL-5 11A1】起点＋（1−起点）×経過÷全体（張り直していなければ起点0なので、今まで通り経過÷全体）
	return m_retimeBaseProgress + (1.0f - m_retimeBaseProgress) * ratio;
}

Vector3 LayerTransition::GetVisualPos(void) const {
	const float t = GetProgress();

	//X・Y：出発→到着を直線で補間する（t=0で出発、t=1で到着）
	const float x = m_departure.pos.x + (m_arrival.pos.x - m_departure.pos.x) * t;
	float y = m_departure.pos.y + (m_arrival.pos.y - m_departure.pos.y) * t;

	//Yに弧を足す：sin(π×t) は t=0→0.5→1 で 0→1→0 と山なりになる
	//C++20の補足：std::numbers::pi_v<float> は「float型の円周率」の定数（<numbers>）
	y += std::sin(std::numbers::pi_v<float> * t) * m_arcHeight;

	//Z：出発のスロットZ→到着のスロットZを補間する（単位はピクセル。SlotToWorldZ() と同じ）
	const float departureZ = SlotToWorldZ(m_departure.layer, m_departure.depth);
	const float arrivalZ = SlotToWorldZ(m_arrival.layer, m_arrival.depth);
	const float z = departureZ + (arrivalZ - departureZ) * t;

	return MakeFloat3(x, y, z);
}

void LayerTransition::Clear(void) {
	//何も動いていない状態（メンバ初期化子の値）に戻す
	*this = LayerTransition{};
}
