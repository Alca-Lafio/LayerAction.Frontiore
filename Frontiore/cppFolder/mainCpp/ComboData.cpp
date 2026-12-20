#include "../../headerFolder/mainHeader/ComboData.h"

//コンストラクタの中身は「= default;」としてComboData.h側に移したため、
//ここで改めて定義する必要はなくなった（このファイルは実質空になる）

/*
ComboData::ComboData() {
	//仮データ：リーダー想定の4段構成（大旗→大鎌への変形あり）
	//座標は抽象単位。GRID_CELL_SIZE=64pxより、武器長160px＝2.5単位を基準に算出した仮値
	//damage・stepDurationFrames・キャンセルウィンドウのフレーム数は5A2で詰めるため、今は仮値

	/*
	//動作確認用：多段ヒットタイプの仮データ（Step7の確認が終わったら削除、または別枠に整理する）
	ComboStepData debugStep_MultiHit;
	debugStep_MultiHit.hitType = ComboHitType::MultiHit;
	debugStep_MultiHit.hitboxPoints = {
		Vector2{ 0.5f,  0.6f }, //TL（1段目の形状を流用）
		Vector2{ 2.6f,  0.6f }, //TR
		Vector2{ 2.6f, -0.6f }, //BR
		Vector2{ 0.5f, -0.6f }, //BL
	};
	debugStep_MultiHit.damage = 3.0f;
	debugStep_MultiHit.multiHitCount = 3;
	debugStep_MultiHit.multiHitIntervalFrames = 8;
	debugStep_MultiHit.stepDurationFrames = 40; //3×8=24より確実に大きい値
	debugStep_MultiHit.cancelWindowStartFrame = 24; //実質キャンセル不可にしておく
	debugStep_MultiHit.cancelWindowEndFrame = 40;
	steps.push_back(debugStep_MultiHit);
	*_/

	/*
	//新1段目：Projectile生成（仮）
	//発射位置は自機からわずかに前方（1.0単位）へオフセットした位置とする
	ComboStepData step0;
	step0.hitType = ComboHitType::ProjectileSpawn;
	step0.projectileSpawnData.projectileSpeed = 10.0f;                    //弾速度（仮値）
	step0.projectileSpawnData.projectileRange = 8.0f;                      //射程（仮値）
	step0.projectileSpawnData.projectileSpawnOffset = Vector2{ 1.0f, 0.0f }; //自機のやや前方から発射（仮値）
	step0.projectileSpawnData.shotCount = 3;
	step0.projectileSpawnData.firePattern = ProjectileFirePattern::Burst;
	step0.projectileSpawnData.burstIntervalFrames = 10;
	step0.projectileSpawnData.spawnLayout = ProjectileSpawnLayout::SameSpot; //確認後、DepthSpreadでも試す
	step0.pierce = false;                               //貫通なし（仮値）
	step0.damage = 6.0f;                                //仮威力値（近接段よりやや低めに設定）
	step0.depthRangeFront = 0;
	step0.depthRangeBack = 0;
	step0.stepDurationFrames = 24;                      //モーション総フレーム数（仮値）
	step0.cancelWindowStartFrame = 14;                  //キャンセル受付開始（仮値）
	step0.cancelWindowEndFrame = 24;                    //キャンセル受付終了（仮値）
	steps.push_back(step0);
	*_/

	//1段目：旗の横薙ぎ
	ComboStepData step1;
	step1.hitType = ComboHitType::SingleMelee;
	step1.hitboxPoints = {
		Vector2{ 0.5f,  0.6f }, //TL
		Vector2{ 2.6f,  0.6f }, //TR
		Vector2{ 2.6f, -0.6f }, //BR
		Vector2{ 0.5f, -0.6f }, //BL
	};
	step1.depthRangeFront = 0;
	step1.depthRangeBack = 1;
	step1.damage = 8.0f;
	step1.stepDurationFrames = 36; //18→36
	step1.cancelWindowStartFrame = 24; //12→24
	step1.cancelWindowEndFrame = 36; //18→36
	steps.push_back(step1);

	//2段目：旗の突き
	ComboStepData step2;
	step2.hitType = ComboHitType::SingleMelee;
	step2.hitboxPoints = {
		Vector2{ 0.5f,  0.3f }, //TL
		Vector2{ 3.4f,  0.3f }, //TR
		Vector2{ 3.4f, -0.3f }, //BR
		Vector2{ 0.5f, -0.3f }, //BL
	};
	step2.depthRangeFront = 0;
	step2.depthRangeBack = 0;
	step2.damage = 8.0f;
	step2.stepDurationFrames = 20; //15→30
	step2.cancelWindowStartFrame = 20; //10→20
	step2.cancelWindowEndFrame = 30; //15→30
	steps.push_back(step2);

	//3段目：旗の縦薙ぎ（振り上げ）
	ComboStepData step3;
	step3.hitType = ComboHitType::SingleMelee;
	step3.hitboxPoints = {
		Vector2{ -0.5f,  2.0f }, //TL
		Vector2{  2.8f,  2.0f }, //TR
		Vector2{  2.8f, -0.6f }, //BR
		Vector2{ -0.5f, -0.6f }, //BL
	};
	step3.depthRangeFront = 0;
	step3.depthRangeBack = 0;
	step3.damage = 10.0f;
	step3.stepDurationFrames = 40; //20→40
	step3.cancelWindowStartFrame = 26; //13→26
	step3.cancelWindowEndFrame = 40; //20→40
	steps.push_back(step3);

	//4段目：大鎌フィニッシュ（薙ぎ払い）※最終段。ここのウィンドウ中の入力で1段目にループする
	ComboStepData step4;
	step4.hitType = ComboHitType::AoE;
	step4.hitboxPoints = {
		Vector2{ -1.0f,  1.6f }, //TL
		Vector2{  3.0f,  1.6f }, //TR
		Vector2{  3.0f, -1.0f }, //BR
		Vector2{ -1.0f, -1.0f }, //BL
	};
	step4.depthRangeFront = 1;
	step4.depthRangeBack = 1;
	step4.damage = 18.0f;
	step4.stepDurationFrames = 60; //30→60
	step4.cancelWindowStartFrame = 61; //stepDurationFramesより後ろにしておけば、実質そこには到達しない
	step4.cancelWindowEndFrame = 61;
	steps.push_back(step4);
}
*/