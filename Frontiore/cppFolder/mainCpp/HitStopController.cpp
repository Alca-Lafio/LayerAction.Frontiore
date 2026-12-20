#include "../../headerFolder/mainHeader/HitStopController.h"

#include <algorithm> //std::maxを使うために必要
#include "../../headerFolder/mainHeader/RootGameData.h" //RootGameData::actionTuning（全体ストップの上限）を使うために必要
#include "../../headerFolder/System/ConsoleLogger.h"     //上限で切った時のログに使う

void HitStopController::Request(int frames) {
	//0以下の要求は何もしない（止めない）
	if (frames <= 0) {
		return;
	}

	//安全上限：要求した瞬間に共通値を読み、超えていたら切ってログを出す
	const int maxFrames = RootGameData::actionTuning.globalHitStopMaxFrames;
	if (frames > maxFrames) {
		ConsoleLogger::LogF("[HitStopController] 全体ストップの要求（{}F）が上限（{}F）を超えたので、上限で切ります", frames, maxFrames);
		frames = maxFrames;
	}

	//今の要求と「大きい方」にする（足さない）。std::max はWindows.hのマクロとぶつかるので括弧で囲む
	m_pendingFrames = (std::max)(m_pendingFrames, frames);
}

void HitStopController::ApplyPendingRequest(void) {
	//要求があれば、残りへ「大きい方」で反映する（止まっている最中に短い要求が来ても、残りは縮まない）
	m_remainingFrames = (std::max)(m_remainingFrames, m_pendingFrames);

	//要求は1回反映したら消す
	m_pendingFrames = 0;
}

bool HitStopController::ConsumeFrame(void) {
	//残りがあれば1減らして「このフレームは止まる」
	if (m_remainingFrames > 0) {
		m_remainingFrames--;
		return true;
	}
	return false;
}

void HitStopController::Clear(void) {
	//残り・要求を両方0に戻す（やり直し・エディタへ戻る・シーンに入るで残さない）
	m_remainingFrames = 0;
	m_pendingFrames = 0;
}
