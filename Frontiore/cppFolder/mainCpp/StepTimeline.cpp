#include "../../headerFolder/mainHeader/StepTimeline.h"
#include "../../headerFolder/mainHeader/RootGameData.h"   //RootGameData::playableData・actionTuning
#include "../../headerFolder/System/constantFile.h"       //MAX_PROJECTILE_SHOT_COUNT
#include <algorithm> //std::max・std::min

//--------------------------------------------------------------------------------------
// 段のタイミング（Act17 の窓から取り出した。中身は今まで通り）
//--------------------------------------------------------------------------------------
StepTimelineInfo MakeStepTimelineInfo(const ComboStepData& step, bool isSmash, int chaseTravelFrames)
{
	StepTimelineInfo info;

	//【AL-5 11A1】チェイスの段か（移動フレーム数が渡された時）。チェイスは補正後のタイミング（ゲームと同じ関数）
	const bool isChase = (chaseTravelFrames > 0);
	const ChaseStepTiming chaseTiming = ResolveChaseStepTiming(step, chaseTravelFrames);

	//【AL-3 10A1】使う判定フレーム（段の長さに収めた hitStartFrame。ゲームと同じ ResolveHitStartFrame() で求める）
	//【AL-5 11A1】チェイスは補正後の判定フレーム（≧ 移動フレーム数）
	info.hitStartFrame = isChase ? chaseTiming.hitStartFrame : ResolveHitStartFrame(step);

	//【AL-5 11A1】チェイスは補正後の段の長さ（≧ 移動フレーム数）
	info.duration = isChase ? chaseTiming.stepDurationFrames : step.stepDurationFrames;

	//判定が出るフレームを集める（単発・範囲・弾の同時発射：判定フレーム。多段：判定フレーム＋0, 間隔, 2×間隔…。連続発射：同じ）
	//【AL-3 10A1】全て判定フレーム（hitStartFrame）からずらした
	if (step.hitType == ComboHitType::MultiHit && step.multiHitIntervalFrames > 0) {
		for (int k = 0; k < (std::max)(step.multiHitCount, 1); ++k) {
			info.hitFrames.push_back(info.hitStartFrame + k * step.multiHitIntervalFrames);
		}
	}
	else if (step.hitType == ComboHitType::ProjectileSpawn &&
		step.projectileSpawnData.firePattern == ProjectileFirePattern::Burst &&
		step.projectileSpawnData.burstIntervalFrames > 0) {
		int shotCount = (std::min)(step.projectileSpawnData.shotCount, MAX_PROJECTILE_SHOT_COUNT);
		for (int k = 0; k < (std::max)(shotCount, 1); ++k) {
			info.hitFrames.push_back(info.hitStartFrame + k * step.projectileSpawnData.burstIntervalFrames);
		}
	}
	else {
		info.hitFrames.push_back(info.hitStartFrame);
	}

	//受付開始
	//【AL-3 10A1】スマッシュは「受付開始 ≧ 判定フレーム」に補正した受付（ゲームの PlayerActor::GetUsedCancelWindowStart() と同じ）
	//【AL-5 11A1】チェイスは補正後の受付開始（≧ 判定フレーム）
	info.cancelStartFrame = isSmash ? (std::max)(step.cancelWindowStartFrame, info.hitStartFrame) : step.cancelWindowStartFrame;
	if (isChase) {
		info.cancelStartFrame = chaseTiming.cancelWindowStartFrame;
	}
	return info;
}

//--------------------------------------------------------------------------------------
//【骨アニメ-4】キャラ番号・種類・段番号 → 段のデータ
//--------------------------------------------------------------------------------------
ComboStepData* FindStepDataForAction(int charaIndex, PlayerActionKind kind, int step, bool& outIsSmash, int& outChaseTravelFrames)
{
	outIsSmash = false;
	outChaseTravelFrames = 0;
	if (charaIndex < 0 || charaIndex >= static_cast<int>(RootGameData::playableData.size())) return nullptr;
	CharacterPlayableData& data = RootGameData::playableData[static_cast<size_t>(charaIndex)];

	switch (kind) {
	case PlayerActionKind::NormalAttack: {
		std::vector<ComboStepData>& steps = data.comboData.steps;
		if (step < 0 || step >= static_cast<int>(steps.size())) return nullptr;
		return &steps[static_cast<size_t>(step)];
	}
	case PlayerActionKind::Smash:
		outIsSmash = true;
		return &data.smash.step;
	case PlayerActionKind::Chase: {
		//移動フレーム数：ゲームのチェイス開始と同じ上書きの組
		const ActionTuning& tuning = RootGameData::actionTuning;
		outChaseTravelFrames = ResolveTuning(data.chase.overrideTravelFrames, data.chase.travelFrames, tuning.defaultChaseTravelFrames);
		if (outChaseTravelFrames <= 0) outChaseTravelFrames = 1;
		return &data.chase.step;
	}
	default:
		return nullptr; //段を持たない動き（歩き・止まっている時など）
	}
}
