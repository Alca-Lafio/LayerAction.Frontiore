#include "../../headerFolder/mainHeader/TuningParamRegistration.h"
#include "../../headerFolder/mainHeader/RootGameData.h"   //RootGameData::playableData・actionTuning・enemyTypeDefinitions・tuningRegistryを使うために必要
#include "../../headerFolder/System/TuningRegistry.h"     //TuningRegistry・TuningKeyを使うために必要
#include "../../headerFolder/System/ConsoleLogger.h"      //ログ出力に使う
#include "../../headerFolder/mainHeader/Effect/EffectTable.h" //【AL-3 10A1】GetMaxEffectID()（当たりの演出の範囲の上限）を使うために必要

namespace
{
	//同じ「対象種別・対象ID・アクション種別・段番号」が何行も続くので、それらをまとめて持つ小さな構造体
	//登録の行では「パラメータ名・ポインタ・範囲・表示名・単位」だけを書けばよくなる
	struct TuningKeyBase
	{
		TuningTargetKind kind = TuningTargetKind::Common;
		std::string targetID;
		std::string actionKind;
		int stepIndex = -1;

		//パラメータ名を足して、1項目分のキーにする
		TuningKey Param(const char* paramName) const {
			return TuningKey{ kind, targetID, actionKind, stepIndex, paramName };
		}
	};

	//【AL-3 10A1】段1つ分の項目を登録する（通常攻撃の各段とスマッシュの段の両方から使う）
	//★キーの名前・並び・範囲は、通常攻撃の段の登録をそのまま移した物★（保存済みのCSVの行がそのまま読める）
	//attack：段のキーの土台（対象種別・キャラ名・アクション種別・段番号）
	void RegisterComboStepParams(TuningRegistry& registry, const TuningKeyBase& attack, ComboStepData& step)
	{
		ProjectileSpawnData& spawn = step.projectileSpawnData;

		registry.RegisterFloat(attack.Param("damage"), &step.damage, 0.0f, 100.0f, "威力", "");
		registry.RegisterInt(attack.Param("stepDurationFrames"), &step.stepDurationFrames, 1, 120, "段の長さ", "F");
		registry.RegisterInt(attack.Param("cancelWindowStartFrame"), &step.cancelWindowStartFrame, 0, 120, "受付開始", "F");
		registry.RegisterInt(attack.Param("cancelWindowEndFrame"), &step.cancelWindowEndFrame, 0, 120, "受付終了", "F");
		//【AL-3 10A1】判定フレーム（段を始めてから最初の判定を出すまで）
		registry.RegisterInt(attack.Param("hitStartFrame"), &step.hitStartFrame, 0, 120, "判定開始", "F");
		registry.RegisterInt(attack.Param("depthRangeFront"), &step.depthRangeFront, 0, 4, "手前へ広げる段数", "段");
		registry.RegisterInt(attack.Param("depthRangeBack"), &step.depthRangeBack, 0, 4, "奥へ広げる段数", "段");
		registry.RegisterBool(attack.Param("pierce"), &step.pierce, "貫通");
		registry.RegisterInt(attack.Param("multiHitCount"), &step.multiHitCount, 1, 20, "多段の回数", "回");
		registry.RegisterInt(attack.Param("multiHitIntervalFrames"), &step.multiHitIntervalFrames, 0, 60, "多段の間隔", "F");

		//判定の4点（並びは TL→TR→BR→BL。ComboData.h のコメント）
		registry.RegisterFloat(attack.Param("hitboxTLX"), &step.hitboxPoints[0].x, -4.0f, 4.0f, "判定の左上X", "マス");
		registry.RegisterFloat(attack.Param("hitboxTLY"), &step.hitboxPoints[0].y, -4.0f, 4.0f, "判定の左上Y", "マス");
		registry.RegisterFloat(attack.Param("hitboxTRX"), &step.hitboxPoints[1].x, -4.0f, 4.0f, "判定の右上X", "マス");
		registry.RegisterFloat(attack.Param("hitboxTRY"), &step.hitboxPoints[1].y, -4.0f, 4.0f, "判定の右上Y", "マス");
		registry.RegisterFloat(attack.Param("hitboxBRX"), &step.hitboxPoints[2].x, -4.0f, 4.0f, "判定の右下X", "マス");
		registry.RegisterFloat(attack.Param("hitboxBRY"), &step.hitboxPoints[2].y, -4.0f, 4.0f, "判定の右下Y", "マス");
		registry.RegisterFloat(attack.Param("hitboxBLX"), &step.hitboxPoints[3].x, -4.0f, 4.0f, "判定の左下X", "マス");
		registry.RegisterFloat(attack.Param("hitboxBLY"), &step.hitboxPoints[3].y, -4.0f, 4.0f, "判定の左下Y", "マス");

		//弾関係（projectileSpawnData の中のメンバ）
		registry.RegisterFloat(attack.Param("projectileSpeed"), &spawn.projectileSpeed, 0.0f, 60.0f, "弾の速さ", "マス/秒");
		registry.RegisterFloat(attack.Param("projectileRange"), &spawn.projectileRange, 0.0f, 60.0f, "弾の射程", "マス");
		registry.RegisterFloat(attack.Param("projectileOffsetX"), &spawn.projectileSpawnOffset.x, -4.0f, 4.0f, "発射位置X", "マス");
		registry.RegisterFloat(attack.Param("projectileOffsetY"), &spawn.projectileSpawnOffset.y, -4.0f, 4.0f, "発射位置Y", "マス");
		registry.RegisterInt(attack.Param("shotCount"), &spawn.shotCount, 1, 5, "発射数", "発");
		registry.RegisterInt(attack.Param("burstIntervalFrames"), &spawn.burstIntervalFrames, 0, 60, "連射の間隔", "F");
		registry.RegisterFloat(attack.Param("meteorLandingDistance"), &spawn.meteorLandingDistance, 0.0f, 20.0f, "隕石の着弾距離", "マス");

		//【AL-1 14A2】踏み込み距離（段を振り切った時の合計。負なら後ろへ下がる）
		registry.RegisterFloat(attack.Param("attackMoveDistance"), &step.attackMoveDistance, -5.0f, 5.0f, "踏み込み距離", "マス");

		//【AL-2 敵基盤1】敵への効き方（重み・上書きの組）
		//上書きの組は「印を先・従う値をその直後」に登録する（窓で印の直後に字下げで並ぶ）
		registry.RegisterInt(attack.Param("hitWeight"), &step.hitWeight, 0, 10, "重み", "回");
		registry.RegisterOverrideFlag(attack.Param("overrideKnockback"), &step.overrideKnockback, "ノックバックを上書き",
			"ActionTuningの knockbackSpeedX・knockbackSpeedY");
		registry.RegisterFloat(attack.Param("knockbackSpeedX"), &step.knockbackSpeedX, 0.0f, 30.0f, "ノックバック（横）", "マス/秒", "overrideKnockback");
		registry.RegisterFloat(attack.Param("knockbackSpeedY"), &step.knockbackSpeedY, 0.0f, 30.0f, "ノックバック（縦）", "マス/秒", "overrideKnockback");
		registry.RegisterOverrideFlag(attack.Param("overrideDefeatFlySpeed"), &step.overrideDefeatFlySpeed, "撃破吹っ飛びを上書き",
			"ActionTuningの defeatFlyInitialSpeed");
		registry.RegisterFloat(attack.Param("defeatFlySpeed"), &step.defeatFlySpeed, 0.0f, 180.0f, "撃破吹っ飛びの初速", "マス/秒", "overrideDefeatFlySpeed");

		//【AL-3】ヒットストップ（当たった時の局所ストップの長さ）
		registry.RegisterInt(attack.Param("hitStopFrames"), &step.hitStopFrames, 0, 30, "ヒットストップ", "F");

		//【AL-3 10A1】当たりの演出（演出の表のID。0＝なし。範囲の上限は表の一番大きいID）
		registry.RegisterInt(attack.Param("hitEffectID"), &step.hitEffectID, 0, GetMaxEffectID(), "当たりの演出", "");
	}
}

const char* GetCharaKeyName(Character::CharactersID charaID) {
	//列挙子と名前を1行ずつ対にして書く
	switch (charaID) {
	case Character::NOIR:          return "NOIR";
	case Character::PALE_BLUE:    return "PALE_BLUE";
	case Character::CAESIUS:       return "CAESIUS";
	case Character::BLANCHE:       return "BLANCHE";
	case Character::LILA:          return "LILA";
	case Character::ROT:           return "ROT";
	case Character::AZUR:          return "AZUR";
	case Character::VERDE:         return "VERDE";
	case Character::ARGENTO:       return "ARGENTO";
	case Character::JAUNE:         return "JAUNE";
	case Character::BRUNO:         return "BRUNO";
	case Character::ORANGE:        return "ORANGE";
	case Character::VERMILION:     return "VERMILION";
	case Character::CHAIR:         return "CHAIR";
	case Character::AURUM:         return "AURUM";
	case Character::KYUANOS:       return "KYUANOS";
	case Character::AMBRE:         return "AMBRE";
	case Character::CREMISI:       return "CREMISI";
	case Character::TRASPARENZA:   return "TRASPARENZA";
	case Character::RUBORVINI:     return "RUBORVINI";
	case Character::VERT_CLAIR:    return "VERT_CLAIR";
	case Character::CALENDULA:     return "CALENDULA";
	case Character::INDIGO_VIOLET: return "INDIGO_VIOLET";
	case Character::LINTEUS:       return "LINTEUS";
	case Character::RUBICUNDULUS:  return "RUBICUNDULUS";
	case Character::CERULEAN:      return "CERULEAN";
	default:
		ConsoleLogger::LogF("[Tuning] 名前の無いキャラ番号です（番号={}）", static_cast<int>(charaID));
		return "Unknown";
	}
}

const char* GetEnemyTypeKeyName(EnemyTypeID typeID) {
	//種類を足した時は、ここに1行足す
	switch (typeID) {
	case EnemyTypeID::Default: return "Default";
	default:
		ConsoleLogger::LogF("[Tuning] 名前の無い敵の種類の番号です（番号={}）", static_cast<int>(typeID));
		return "Unknown";
	}
}

void RegisterAllTuningParams(void) {
	TuningRegistry& registry = RootGameData::tuningRegistry;

	//2回目の呼び出しの守り（締め切っていれば何もしない）
	if (registry.IsClosed()) {
		ConsoleLogger::LogF("[Tuning] RegisterAllTuningParams()の2回目の呼び出しを無視しました");
		return;
	}

	//========================================
	// 共通（対象種別 Common、対象ID 空、段番号 空）
	//========================================
	{
		ActionTuning& tuning = RootGameData::actionTuning;

		//C++20の補足：{ .kind = ..., .actionKind = ... } は「指示付き初期化子」
		//メンバ名を書いて初期化できる（書かなかったメンバは既定値のまま）。順番は宣言順に書く必要がある
		const TuningKeyBase damage{ .kind = TuningTargetKind::Common, .actionKind = "Damage" };
		registry.RegisterFloat(damage.Param("invincibleSeconds"), &tuning.invincibleDurationSeconds, 0.0f, 3.0f, "被弾後の無敵時間", "秒");

		const TuningKeyBase defeat{ .kind = TuningTargetKind::Common, .actionKind = "Defeat" };
		//【AL-2 敵基盤1】撃破吹っ飛びの初速の単位をマス/F→マス/秒に直し、範囲を0〜180にした（パラメータ名は変えない）
		registry.RegisterFloat(defeat.Param("defeatFlySpeed"), &tuning.defeatFlyInitialSpeed, 0.0f, 180.0f, "撃破吹っ飛びの初速", "マス/秒");
		registry.RegisterFloat(defeat.Param("defeatFlyDecay"), &tuning.defeatFlyDecayRate, 0.0f, 1.0f, "撃破吹っ飛びの減衰", "倍/F");
		registry.RegisterFloat(defeat.Param("defeatFadePerFrame"), &tuning.defeatFadePerFrame, 0.0f, 0.2f, "撃破時の消える速さ", "/F");
		registry.RegisterInt(defeat.Param("hitFlashFrames"), &tuning.hitFlashDurationFrames, 0, 60, "被弾時に光る長さ", "F");

		//【AL-2 敵基盤1】敵の物理・ノックバック
		const TuningKeyBase enemyCommon{ .kind = TuningTargetKind::Common, .actionKind = "Enemy" };
		registry.RegisterFloat(enemyCommon.Param("enemyGravity"), &tuning.enemyGravity, 0.0f, 150.0f, "敵の重力", "マス/秒²");
		registry.RegisterFloat(enemyCommon.Param("enemyMaxMovePerFrame"), &tuning.enemyMaxMovePerFrame, 0.1f, 0.49f, "敵の1Fの移動上限", "マス/F");
		registry.RegisterFloat(enemyCommon.Param("knockbackSpeedX"), &tuning.knockbackSpeedX, 0.0f, 30.0f, "既定のノックバック（横）", "マス/秒");
		registry.RegisterFloat(enemyCommon.Param("knockbackSpeedY"), &tuning.knockbackSpeedY, 0.0f, 30.0f, "既定のノックバック（縦）", "マス/秒");
		registry.RegisterInt(enemyCommon.Param("knockbackRecoveryFrames"), &tuning.knockbackRecoveryFrames, 0, 120, "復帰の長さ", "F");

		//【AL-2 敵基盤2】敵の移動
		registry.RegisterFloat(enemyCommon.Param("chaseStopDistance"), &tuning.chaseStopDistance, 0.0f, 2.0f, "追跡が止まる距離", "マス");

		//【AL-3】ヒットストップ
		const TuningKeyBase hitStop{ .kind = TuningTargetKind::Common, .actionKind = "HitStop" };
		registry.RegisterInt(hitStop.Param("globalHitStopMaxFrames"), &tuning.globalHitStopMaxFrames, 1, 1200, "全体ストップの上限", "F");

		//【AL-3 10A3】吹っ飛び移動
		const TuningKeyBase launch{ .kind = TuningTargetKind::Common, .actionKind = "Launch" };
		registry.RegisterInt(launch.Param("launchDurationFrames"), &tuning.launchDurationFrames, 1, 120, "吹っ飛び移動の長さ", "F");
		registry.RegisterFloat(launch.Param("launchArcHeight"), &tuning.launchArcHeight, 0.0f, 6.0f, "吹っ飛び移動の弧の高さ", "マス");
		registry.RegisterFloat(launch.Param("launchOffsetX"), &tuning.launchOffsetX, 0.0f, 5.0f, "吹っ飛び移動の横のずれ", "マス");

		//【AL-4 10A2】壁ドン
		const TuningKeyBase wallSlam{ .kind = TuningTargetKind::Common, .actionKind = "WallSlam" };
		registry.RegisterInt(wallSlam.Param("wallArrivalFrames"), &tuning.wallArrivalFrames, 0, 60, "壁到達の長さ", "F");
		registry.RegisterInt(wallSlam.Param("simpleWallExtraWeight"), &tuning.simpleWallExtraWeight, 0, 10, "簡易な壁の追加の重み", "回");
		registry.RegisterInt(wallSlam.Param("simpleWallHitStopFrames"), &tuning.simpleWallHitStopFrames, 0, 120, "簡易な壁のストップ", "F");
		registry.RegisterInt(wallSlam.Param("reflectWallHitStopFrames"), &tuning.reflectWallHitStopFrames, 0, 120, "反射壁のストップ", "F");
		registry.RegisterFloat(wallSlam.Param("simpleWallBounceArcHeight"), &tuning.simpleWallBounceArcHeight, 0.0f, 5.0f, "簡易な壁の跳ね返りの弧", "マス");
		registry.RegisterFloat(wallSlam.Param("reflectBaseDistance"), &tuning.reflectBaseDistance, 0.0f, 20.0f, "反射壁の基準距離", "マス");
		registry.RegisterInt(wallSlam.Param("simpleWallEffectID"), &tuning.simpleWallEffectID, 0, GetMaxEffectID(), "簡易な壁の演出", "");
		registry.RegisterInt(wallSlam.Param("reflectWallEffectID"), &tuning.reflectWallEffectID, 0, GetMaxEffectID(), "反射壁の演出", "");

		//【AL-4】巻き込み
		const TuningKeyBase involve{ .kind = TuningTargetKind::Common, .actionKind = "Involve" };
		registry.RegisterInt(involve.Param("involveHitWeight"), &tuning.involveHitWeight, 0, 10, "巻き込みの重み", "回");
		registry.RegisterFloat(involve.Param("involveKnockbackSpeedX"), &tuning.involveKnockbackSpeedX, 0.0f, 30.0f, "巻き込みのノックバック（横）", "マス/秒");
		registry.RegisterFloat(involve.Param("involveKnockbackSpeedY"), &tuning.involveKnockbackSpeedY, 0.0f, 30.0f, "巻き込みのノックバック（縦）", "マス/秒");
		registry.RegisterFloat(involve.Param("involveDefeatFlySpeed"), &tuning.involveDefeatFlySpeed, 0.0f, 180.0f, "巻き込みの撃破吹っ飛び", "マス/秒");
		registry.RegisterInt(involve.Param("involveHitStopFrames"), &tuning.involveHitStopFrames, 0, 30, "巻き込みのストップ", "F");
		registry.RegisterInt(involve.Param("involveEffectID"), &tuning.involveEffectID, 0, GetMaxEffectID(), "巻き込みの演出", "");

		//【AL-5 11A2】スライド（置けるかの2値は、チェイスの再出現位置でも使う共通の値だが、窓ではスライドの節に置く）
		const TuningKeyBase slide{ .kind = TuningTargetKind::Common, .actionKind = "Slide" };
		registry.RegisterFloat(slide.Param("placeOverlapTolerance"), &tuning.placeOverlapTolerance, 0.0f, 0.5f, "埋まりの縮める量", "マス");
		registry.RegisterFloat(slide.Param("placeClearanceMargin"), &tuning.placeClearanceMargin, 0.0f, 0.5f, "嵌りの広げる量", "マス");
		registry.RegisterInt(slide.Param("defaultSlideTravelFrames"), &tuning.defaultSlideTravelFrames, 1, 60, "スライドの移動（既定）", "F");
		registry.RegisterFloat(slide.Param("defaultSlideCooldownSeconds"), &tuning.defaultSlideCooldownSeconds, 0.0f, 10.0f, "スライドのクールダウン（既定）", "秒");
		registry.RegisterInt(slide.Param("slideDirectionWindowFrames"), &tuning.slideDirectionWindowFrames, 0, 20, "depth移動の取り消し", "F");
		registry.RegisterInt(slide.Param("slideFailEffectID"), &tuning.slideFailEffectID, 0, GetMaxEffectID(), "行けない印", "");

		//【AL-5 11A1】チェイス（再出現の分類＝列挙型は登録しない）
		const TuningKeyBase chase{ .kind = TuningTargetKind::Common, .actionKind = "Chase" };
		registry.RegisterInt(chase.Param("defaultChaseTravelFrames"), &tuning.defaultChaseTravelFrames, 1, 60, "チェイスの移動（既定）", "F");
		registry.RegisterInt(chase.Param("chaseArrivalWaitMaxFrames"), &tuning.chaseArrivalWaitMaxFrames, 0, 60, "到着地点で待つ上限", "F");
		registry.RegisterFloat(chase.Param("chaseAppearOffsetX_Normal"), &tuning.chaseAppearOffsetX_Normal, -5.0f, 5.0f, "再出現の横（通常位置型）", "マス");
		registry.RegisterFloat(chase.Param("chaseAppearOffsetY_Normal"), &tuning.chaseAppearOffsetY_Normal, -5.0f, 5.0f, "再出現の高さ（通常位置型）", "マス");
		registry.RegisterFloat(chase.Param("chaseAppearOffsetX_Behind"), &tuning.chaseAppearOffsetX_Behind, -5.0f, 5.0f, "再出現の横（背後型）", "マス");
		registry.RegisterFloat(chase.Param("chaseAppearOffsetY_Behind"), &tuning.chaseAppearOffsetY_Behind, -5.0f, 5.0f, "再出現の高さ（背後型）", "マス");
		registry.RegisterFloat(chase.Param("chaseAppearOffsetX_Above"), &tuning.chaseAppearOffsetX_Above, -5.0f, 5.0f, "再出現の横（真上型）", "マス");
		registry.RegisterFloat(chase.Param("chaseAppearOffsetY_Above"), &tuning.chaseAppearOffsetY_Above, -5.0f, 5.0f, "再出現の高さ（真上型）", "マス");
		registry.RegisterFloat(chase.Param("chaseAppearOffsetX_OverheadNear"), &tuning.chaseAppearOffsetX_OverheadNear, -5.0f, 5.0f, "再出現の横（頭上寄り型）", "マス");
		registry.RegisterFloat(chase.Param("chaseAppearOffsetY_OverheadNear"), &tuning.chaseAppearOffsetY_OverheadNear, -5.0f, 5.0f, "再出現の高さ（頭上寄り型）", "マス");

		//【AL-6 13A1】必殺技のゲージ
		const TuningKeyBase ougi{ .kind = TuningTargetKind::Common, .actionKind = "Ougi" };
		registry.RegisterFloat(ougi.Param("ougiGaugeMax"), &tuning.ougiGaugeMax, 1.0f, 1000.0f, "ゲージの最大値", "");
		registry.RegisterFloat(ougi.Param("ougiRateNormalAttack"), &tuning.ougiRateNormalAttack, 0.0f, 10.0f, "倍率（通常攻撃）", "倍");
		registry.RegisterFloat(ougi.Param("ougiRateSmash"), &tuning.ougiRateSmash, 0.0f, 10.0f, "倍率（スマッシュ）", "倍");
		registry.RegisterFloat(ougi.Param("ougiRateChase"), &tuning.ougiRateChase, 0.0f, 10.0f, "倍率（チェイス）", "倍");
		registry.RegisterFloat(ougi.Param("ougiRateInvolve"), &tuning.ougiRateInvolve, 0.0f, 10.0f, "倍率（巻き込み）", "倍");
		registry.RegisterFloat(ougi.Param("ougiRateWallSlam"), &tuning.ougiRateWallSlam, 0.0f, 10.0f, "倍率（壁ドン）", "倍");
		registry.RegisterBool(ougi.Param("ougiGaugeTimeFillEnabled"), &tuning.ougiGaugeTimeFillEnabled, "時間で溜まる");
		registry.RegisterFloat(ougi.Param("ougiGaugeTimeFillPerSecond"), &tuning.ougiGaugeTimeFillPerSecond, 0.0f, 100.0f, "時間で溜まる量", "/秒");

		//【AL-6 13A2】必殺技の発動（飛ばす向きの決め方＝列挙型は登録しない）
		registry.RegisterFloat(ougi.Param("ougiScreenMargin"), &tuning.ougiScreenMargin, 0.0f, 0.5f, "画面の端の余裕", "画面の割合");
		registry.RegisterInt(ougi.Param("defaultOugiHitWeight"), &tuning.defaultOugiHitWeight, 0, 20, "必殺技の重み（既定）", "回");
		registry.RegisterFloat(ougi.Param("ougiKnockbackSpeedX"), &tuning.ougiKnockbackSpeedX, 0.0f, 30.0f, "必殺技のノックバック（横・既定）", "マス/秒");
		registry.RegisterFloat(ougi.Param("ougiKnockbackSpeedY"), &tuning.ougiKnockbackSpeedY, 0.0f, 30.0f, "必殺技のノックバック（縦・既定）", "マス/秒");
		registry.RegisterFloat(ougi.Param("ougiDefeatFlySpeed"), &tuning.ougiDefeatFlySpeed, 0.0f, 180.0f, "必殺技の撃破吹っ飛び（既定）", "マス/秒");
		registry.RegisterInt(ougi.Param("defaultOugiStopFrames"), &tuning.defaultOugiStopFrames, 0, 600, "必殺技のストップ（既定）", "F");
		registry.RegisterInt(ougi.Param("defaultOugiRecoveryFrames"), &tuning.defaultOugiRecoveryFrames, 0, 120, "余韻（既定）", "F");
		registry.RegisterInt(ougi.Param("ougiImageDisplayFrames"), &tuning.ougiImageDisplayFrames, 0, 240, "1枚絵の表示", "F");
		registry.RegisterInt(ougi.Param("ougiBulletClearEffectID"), &tuning.ougiBulletClearEffectID, 0, GetMaxEffectID(), "弾が消える印", "");
		registry.RegisterInt(ougi.Param("ougiHealEffectID"), &tuning.ougiHealEffectID, 0, GetMaxEffectID(), "回復の印", "");
		registry.RegisterInt(ougi.Param("ougiGaugeFlashFrames"), &tuning.ougiGaugeFlashFrames, 0, 60, "ゲージが光る長さ", "F");

		//【第15週-M0】ゴール・テストプレイ（判定の細かさは列挙型だが、登録は int（0〜1）で行い、表示名に意味を書く）
		//将来「どのレイヤーでもOK」を足す時は、範囲を0〜2に広げて表示名を直す
		const TuningKeyBase goal{ .kind = TuningTargetKind::Common, .actionKind = "Goal" };
		registry.RegisterInt(goal.Param("goalSlotMatchMode"), &tuning.goalSlotMatchMode, 0, 1, "ゴール判定(0:完全一致 1:レイヤー一致)", "");
		registry.RegisterFloat(goal.Param("testPlayClearReturnDelay"), &tuning.testPlayClearReturnDelay, 0.0f, 5.0f, "クリア後に戻る待ち時間", "秒");

		//【第16週-M2】カメラ（板の見せ方A／Bは列挙型にせず bool で登録する。列挙型の登録が無いため）
		const TuningKeyBase camera{ .kind = TuningTargetKind::Common, .actionKind = "Camera" };
		registry.RegisterFloat(camera.Param("cameraDefaultPitchDegree"), &tuning.cameraDefaultPitchDegree, 0.0f, 30.0f, "見下ろし角度", "度");
		registry.RegisterFloat(camera.Param("cameraPitchHalfLifeFrames"), &tuning.cameraPitchHalfLifeFrames, 0.0f, 30.0f, "角度の半減期", "F");
		registry.RegisterFloat(camera.Param("cameraFollowHalfLifeFramesX"), &tuning.cameraFollowHalfLifeFramesX, 0.0f, 30.0f, "横の追従の半減期", "F");
		registry.RegisterFloat(camera.Param("cameraFollowHalfLifeFramesY"), &tuning.cameraFollowHalfLifeFramesY, 0.0f, 30.0f, "縦の追従の半減期", "F");
		registry.RegisterFloat(camera.Param("cameraFollowMaxLagCellsX"), &tuning.cameraFollowMaxLagCellsX, 0.0f, 10.0f, "横の最大の遅れ", "マス");
		registry.RegisterFloat(camera.Param("cameraFollowMaxLagCellsY"), &tuning.cameraFollowMaxLagCellsY, 0.0f, 10.0f, "縦の最大の遅れ", "マス");
		registry.RegisterBool(camera.Param("useBillboardForStanding"), &tuning.useBillboardForStanding, "板をカメラへ起こす（B）");
		//【第16週-M3】画面の揺れ（範囲の上は constantFile.h の制限。RootGameData.h 経由で読める）
		registry.RegisterFloat(camera.Param("cameraShakeScale"), &tuning.cameraShakeScale, 0.0f, CAMERA_SHAKE_SCALE_LIMIT, "画面の揺れの倍率", "倍");
		registry.RegisterFloat(camera.Param("cameraShakeMaxCells"), &tuning.cameraShakeMaxCells, 0.0f, CAMERA_SHAKE_MAX_CELLS_LIMIT, "画面の揺れの上限", "マス");

		//【第16週-M2】depth移動の見た目
		const TuningKeyBase depthMove{ .kind = TuningTargetKind::Common, .actionKind = "DepthMove" };
		registry.RegisterInt(depthMove.Param("depthVisualFrames"), &tuning.depthVisualFrames, 0, 30, "depth移動の見た目の長さ", "F");

		//【第17週-追加】シースルー（手前の地形の、プレイヤーの周りの穴）
		const TuningKeyBase seeThrough{ .kind = TuningTargetKind::Common, .actionKind = "SeeThrough" };
		registry.RegisterBool(seeThrough.Param("seeThroughEnabled"), &tuning.seeThroughEnabled, "シースルーを使う（切ると線だけ）");
		registry.RegisterFloat(seeThrough.Param("seeThroughRadiusPixels"), &tuning.seeThroughRadiusPixels, 0.0f, 400.0f, "穴の半径", "px");
		registry.RegisterFloat(seeThrough.Param("seeThroughEdgeWidthPixels"), &tuning.seeThroughEdgeWidthPixels, 0.0f, 128.0f, "縁のディザの幅", "px");
		registry.RegisterFloat(seeThrough.Param("seeThroughCenterOffsetY"), &tuning.seeThroughCenterOffsetY, -200.0f, 200.0f, "穴の中心の上下のずれ", "px");
	}

	//========================================
	// プレイヤー（対象種別 Player、対象ID＝キャラ名）
	//========================================
	for (size_t charaIndex = 0; charaIndex < RootGameData::playableData.size(); ++charaIndex) {
		CharacterPlayableData& data = RootGameData::playableData[charaIndex];
		const std::string charaName = GetCharaKeyName(static_cast<Character::CharactersID>(charaIndex));

		//----- Body（段番号 空） -----
		//heightCm（実身長）・footAlignOffsetY（絵の足元合わせ）は登録しない（仕様書3-4）
		const TuningKeyBase body{ .kind = TuningTargetKind::Player, .targetID = charaName, .actionKind = "Body" };
		registry.RegisterFloat(body.Param("moveSpeed"), &data.moveSpeed, 0.0f, 30.0f, "移動速度", "マス/秒");
		registry.RegisterFloat(body.Param("gravity"), &data.gravity, 0.0f, 150.0f, "重力", "マス/秒²");
		registry.RegisterFloat(body.Param("jumpHoldGravity"), &data.jumpHoldGravity, 0.0f, 150.0f, "長押し中の重力", "マス/秒²");
		registry.RegisterFloat(body.Param("jumpInitialVelocity"), &data.jumpInitialVelocity, 0.0f, 40.0f, "ジャンプ初速", "マス/秒");
		registry.RegisterInt(body.Param("maxHP"), &data.maxHP, 1, 500, "最大HP", "");
		registry.RegisterFloat(body.Param("collisionSizeX"), &data.collisionSize.x, 0.1f, 4.0f, "当たり判定の幅", "マス");
		registry.RegisterFloat(body.Param("collisionSizeY"), &data.collisionSize.y, 0.1f, 6.0f, "当たり判定の高さ", "マス");

		//----- NormalAttack（段番号＝そのキャラの段の数だけ） -----
		//判定タイプに関係ない項目（例：単発の段の multiHitCount）も登録する（窓に出るが効かない）
		//列挙型の項目（hitType・firePattern・spawnLayout・moveType）は登録しない（共通ルール）
		std::vector<ComboStepData>& steps = data.comboData.steps;
		for (size_t stepIndex = 0; stepIndex < steps.size(); ++stepIndex) {
			ComboStepData& step = steps[stepIndex];
			const TuningKeyBase attack{ .kind = TuningTargetKind::Player, .targetID = charaName,
				.actionKind = "NormalAttack", .stepIndex = static_cast<int>(stepIndex) };

			//【AL-3 10A1】段1つ分の項目の登録は RegisterComboStepParams() へ移した（スマッシュの段と共通にするため）
			RegisterComboStepParams(registry, attack, step);
		}

		//----- 【AL-3 10A1】Smash（段番号 空） -----
		//通常攻撃の段と同じ項目を全て登録し、クールダウンも足す
		const TuningKeyBase smash{ .kind = TuningTargetKind::Player, .targetID = charaName, .actionKind = "Smash" };
		RegisterComboStepParams(registry, smash, data.smash.step);
		registry.RegisterFloat(smash.Param("cooldownSeconds"), &data.smash.cooldownSeconds, 0.0f, 20.0f, "クールダウン", "秒");

		//----- 【AL-5 11A2】Slide（段番号 空） -----
		//上書きの組は「印を先・従う値をその直後」に登録する。演出IDは登録しない（仕様書3-8）
		const TuningKeyBase slide{ .kind = TuningTargetKind::Player, .targetID = charaName, .actionKind = "Slide" };
		registry.RegisterOverrideFlag(slide.Param("overrideTravelFrames"), &data.slide.overrideTravelFrames, "移動を上書き",
			"ActionTuningの defaultSlideTravelFrames");
		registry.RegisterInt(slide.Param("travelFrames"), &data.slide.travelFrames, 1, 60, "移動", "F", "overrideTravelFrames");
		registry.RegisterOverrideFlag(slide.Param("overrideCooldown"), &data.slide.overrideCooldown, "クールダウンを上書き",
			"ActionTuningの defaultSlideCooldownSeconds");
		registry.RegisterFloat(slide.Param("cooldownSeconds"), &data.slide.cooldownSeconds, 0.0f, 10.0f, "クールダウン", "秒", "overrideCooldown");

		//----- 【AL-5 11A1】Chase（段番号 空） -----
		//チェイスの段は通常攻撃の段と同じ項目を全て登録し、移動フレーム数の上書きの組を足す（再出現の分類・演出IDは登録しない）
		const TuningKeyBase chase{ .kind = TuningTargetKind::Player, .targetID = charaName, .actionKind = "Chase" };
		RegisterComboStepParams(registry, chase, data.chase.step);
		registry.RegisterOverrideFlag(chase.Param("overrideTravelFrames"), &data.chase.overrideTravelFrames, "移動を上書き",
			"ActionTuningの defaultChaseTravelFrames");
		registry.RegisterInt(chase.Param("travelFrames"), &data.chase.travelFrames, 1, 60, "移動", "F", "overrideTravelFrames");

		//----- 【AL-6 13A2】Ougi（段番号 空） -----
		//OugiData の数値全て。上書きの組は「印を先・従う値をその直後」に登録する（飛ばす向きの決め方＝列挙型は登録しない）
		const TuningKeyBase ougi{ .kind = TuningTargetKind::Player, .targetID = charaName, .actionKind = "Ougi" };
		OugiData& ougiData = data.ougi;
		registry.RegisterOverrideFlag(ougi.Param("overrideHitWeight"), &ougiData.overrideHitWeight, "重みを上書き",
			"ActionTuningの defaultOugiHitWeight");
		registry.RegisterInt(ougi.Param("hitWeight"), &ougiData.hitWeight, 0, 20, "重み", "回", "overrideHitWeight");
		registry.RegisterOverrideFlag(ougi.Param("overrideKnockback"), &ougiData.overrideKnockback, "ノックバックを上書き",
			"ActionTuningの ougiKnockbackSpeedX・ougiKnockbackSpeedY");
		registry.RegisterFloat(ougi.Param("knockbackSpeedX"), &ougiData.knockbackSpeedX, 0.0f, 30.0f, "ノックバック（横）", "マス/秒", "overrideKnockback");
		registry.RegisterFloat(ougi.Param("knockbackSpeedY"), &ougiData.knockbackSpeedY, 0.0f, 30.0f, "ノックバック（縦）", "マス/秒", "overrideKnockback");
		registry.RegisterOverrideFlag(ougi.Param("overrideDefeatFlySpeed"), &ougiData.overrideDefeatFlySpeed, "撃破吹っ飛びを上書き",
			"ActionTuningの ougiDefeatFlySpeed");
		registry.RegisterFloat(ougi.Param("defeatFlySpeed"), &ougiData.defeatFlySpeed, 0.0f, 180.0f, "撃破吹っ飛び", "マス/秒", "overrideDefeatFlySpeed");
		registry.RegisterOverrideFlag(ougi.Param("overrideStopFrames"), &ougiData.overrideStopFrames, "ストップを上書き",
			"ActionTuningの defaultOugiStopFrames");
		registry.RegisterInt(ougi.Param("stopFrames"), &ougiData.stopFrames, 0, 600, "ストップ", "F", "overrideStopFrames");
		registry.RegisterOverrideFlag(ougi.Param("overrideRecoveryFrames"), &ougiData.overrideRecoveryFrames, "余韻を上書き",
			"ActionTuningの defaultOugiRecoveryFrames");
		registry.RegisterInt(ougi.Param("recoveryFrames"), &ougiData.recoveryFrames, 0, 120, "余韻", "F", "overrideRecoveryFrames");
		registry.RegisterFloat(ougi.Param("healRatio"), &ougiData.healRatio, 0.0f, 1.0f, "回復の割合", "");
		registry.RegisterInt(ougi.Param("healAmount"), &ougiData.healAmount, 0, 500, "回復の固定値", "");
	}

	//========================================
	// 敵（対象種別 Enemy、対象ID＝種類名、アクション種別 Attack・Body、段番号 空）
	//========================================
	for (size_t typeIndex = 0; typeIndex < RootGameData::enemyTypeDefinitions.size(); ++typeIndex) {
		EnemyTypeDefinition& def = RootGameData::enemyTypeDefinitions[typeIndex];
		const std::string typeName = GetEnemyTypeKeyName(static_cast<EnemyTypeID>(typeIndex));

		const TuningKeyBase enemyAttack{ .kind = TuningTargetKind::Enemy, .targetID = typeName, .actionKind = "Attack" };
		registry.RegisterFloat(enemyAttack.Param("attackRange"), &def.attackRange, 0.0f, 30.0f, "攻撃する距離", "マス");
		registry.RegisterFloat(enemyAttack.Param("attackCooldownSeconds"), &def.attackCooldownSeconds, 0.0f, 10.0f, "攻撃の間隔", "秒");
		registry.RegisterFloat(enemyAttack.Param("projectileSpeed"), &def.attackProjectileSpeed, 0.0f, 60.0f, "弾の速さ", "マス/秒");
		registry.RegisterFloat(enemyAttack.Param("projectileRange"), &def.attackProjectileRange, 0.0f, 60.0f, "弾の射程", "マス");
		registry.RegisterFloat(enemyAttack.Param("projectileDamage"), &def.attackProjectileDamage, 0.0f, 100.0f, "弾の威力", "");

		//【AL-2 敵基盤1】耐久・被弾（表示名・色は登録しない）
		const TuningKeyBase enemyBody{ .kind = TuningTargetKind::Enemy, .targetID = typeName, .actionKind = "Body" };
		registry.RegisterInt(enemyBody.Param("requiredHitCount"), &def.requiredHitCount, 1, 20, "必要カウント", "回");
		registry.RegisterBool(enemyBody.Param("canBeLaunchedBySmash"), &def.canBeLaunchedBySmash, "スマッシュで吹っ飛ぶ");
		registry.RegisterBool(enemyBody.Param("canBeKnockedBack"), &def.canBeKnockedBack, "ノックバックする");

		//【AL-2 敵基盤2】移動・当たり判定サイズ（移動タイプ・レイヤーの追い方は列挙型なので登録しない）
		registry.RegisterFloat(enemyBody.Param("moveSpeed"), &def.moveSpeed, 0.0f, 20.0f, "移動速度", "マス/秒");
		registry.RegisterFloat(enemyBody.Param("detectRange"), &def.detectRange, 0.0f, 40.0f, "発見距離", "マス");
		registry.RegisterFloat(enemyBody.Param("collisionSizeX"), &def.collisionSize.x, 0.1f, 4.0f, "当たり判定の幅", "マス");
		registry.RegisterFloat(enemyBody.Param("collisionSizeY"), &def.collisionSize.y, 0.1f, 4.0f, "当たり判定の高さ", "マス");
	}

	//全部の登録が終わったので締め切る（件数のログは CloseRegistration() の中で出る）
	registry.CloseRegistration();
}
