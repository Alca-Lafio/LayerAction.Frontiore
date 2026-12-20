#include "../../headerFolder/mainHeader/CharacterPlayableData.h"

#include "../../headerFolder/System/constantFile.h" //GRID_CELL_SIZEを使うために必要

//このファイル内でしか使わない、身長→当たり判定サイズの変換ヘルパー
//無名namespaceに入れることで、他ファイルからは見えない（ヘッダにも公開しない）
namespace {
	//身長(cm)から、当たり判定サイズの縦(collisionSize.y)を算出する
	//単位はGRID_CELL_SIZE(1マス=64px)を基準にした抽象単位に変換する
	float CalcCollisionHeightFromCm(int heightCm) {
		return static_cast<float>(heightCm) / GRID_CELL_SIZE;
	}

	//立ち絵キャンバスの高さ（96*192サイズの縦幅。Character::DefaultSize参照）
	//全26人共通の固定値のため、ここに定数として持たせる
	constexpr float PORTRAIT_CANVAS_HEIGHT_PX = 192.0f;

	//身長(cm)から、見た目の足元合わせオフセット(footAlignOffsetY)を算出する
	//旧constantFile.h::PLAYER_FOOT_ALIGN_OFFSET_Yの計算式（CAESIUS専用の直書き値）を
	//キャラ別に汎用化したもの。立ち絵キャンバスの高さと実身長の差の半分
	float CalcFootAlignOffsetY(int heightCm) {
		return (PORTRAIT_CANVAS_HEIGHT_PX - static_cast<float>(heightCm)) / 2.0f;
	}
}

//【AL-3 10A1】全キャラ共通の仮のスマッシュ（数値は全て仮。実数値はAct17・バランス調整で決める）
SmashData MakeDefaultSmashData(void) {
	SmashData smash;

	//単発近接。判定の矩形は、通常攻撃の1段目くらいの大きさで少し長め
	//（1段目が空のキャラもいるため、キャラの1段目からは作らず、固定の形にした）
	ComboStepData& step = smash.step;
	step.hitType = ComboHitType::SingleMelee;
	step.hitboxPoints = {
		Vector2{ 0.5f,  0.6f }, //TL
		Vector2{ 3.0f,  0.6f }, //TR
		Vector2{ 3.0f, -0.6f }, //BR
		Vector2{ 0.5f, -0.6f }, //BL
	};
	step.depthRangeFront = 0;
	step.depthRangeBack = 0;
	step.damage = 10.0f;
	step.stepDurationFrames = 30;    //段の長さ30F
	step.hitStartFrame = 12;         //判定12F（それまでが方向の受付）
	step.cancelWindowStartFrame = 24; //受付24〜30F
	step.cancelWindowEndFrame = 30;
	step.hitWeight = 1;              //重み1
	step.hitStopFrames = 6;          //ヒットストップ6F
	step.hitEffectID = 4;            //当たりの演出＝【第16週-M3】スマッシュの当たり（4：印＋弱い横の揺れ。演出の表 EffectTable.cpp）

	//クールダウンは全キャラ共通の既定値
	smash.cooldownSeconds = SMASH_COOLDOWN_SECONDS_DEFAULT;
	return smash;
}

//【AL-5 11A1】全キャラ共通の仮のチェイス（数値は全て仮。実数値はAct17・コンテンツ作業で1人ずつ決める）
ChaseData MakeDefaultChaseData(void) {
	ChaseData chase;

	//既定の移動フレーム数（ActionTuning::defaultChaseTravelFrames の既定値と同じ28F）を基準に、段のタイミングを作る
	//（ここは「仮の段」を作るための目安の数字。実際の移動フレーム数は使う瞬間に決まり、ずれた分は ResolveChaseStepTiming() が補正する）
	constexpr int BASE_TRAVEL_FRAMES = 28;

	//単発近接。判定の矩形は、着いた位置から敵の方へ届く大きさ（スマッシュより少し短め）
	ComboStepData& step = chase.step;
	step.hitType = ComboHitType::SingleMelee;
	step.hitboxPoints = {
		Vector2{ -0.2f,  0.8f }, //TL
		Vector2{ 1.8f,   0.8f }, //TR
		Vector2{ 1.8f,  -0.8f }, //BR
		Vector2{ -0.2f, -0.8f }, //BL
	};
	step.depthRangeFront = 0;
	step.depthRangeBack = 0;
	step.damage = 10.0f;
	step.stepDurationFrames = BASE_TRAVEL_FRAMES + 20;        //段の長さ＝移動＋20F
	step.hitStartFrame = BASE_TRAVEL_FRAMES;                  //判定＝移動フレーム数（着いた瞬間に一撃）
	step.cancelWindowStartFrame = BASE_TRAVEL_FRAMES + 8;     //受付＝判定＋8F〜段の長さ
	step.cancelWindowEndFrame = BASE_TRAVEL_FRAMES + 20;
	step.hitWeight = 1;                                       //重み1
	step.hitStopFrames = 6;                                   //ヒットストップ6F
	step.hitEffectID = 5;                                     //当たりの演出＝【第16週-M3】チェイスの当たり（5：印＋弱い横の揺れ）

	//移動フレーム数は上書きしない（共通値を使う）。再出現は通常位置型。演出IDは0（キャラの effectID）
	return chase;
}

//【AL-5 11A2】アクションの演出IDを決める
int ResolveActionEffectID(int actionEffectID, const CharacterPlayableData& data) {
	//0（指定なし）なら、キャラの既定の演出IDを使う
	return (actionEffectID != 0) ? actionEffectID : data.effectID;
}

void CharacterPlayableData::Init(Character::CharactersID charaID) {

	//【AL-3 10A1】スマッシュは、全キャラ共通の仮データを最初に入れておく
	//（キャラごとに変える時は、下の switch のそのキャラの case で smash を上書きする）
	smash = MakeDefaultSmashData();

	//【AL-5 11A1】チェイスも、全キャラ共通の仮データを最初に入れておく
	chase = MakeDefaultChaseData();

	//Character::Initのswitch文と同じ並び順（実際のID順）に揃えている
	switch (charaID) {
		//=========================================
		// ☆Claude使用コード　ここから
		//=========================================
	case Character::CharactersID::NOIR:

		//身体（実データ：177cm）
		heightCm = 177;
		collisionSize = { 1.0f, CalcCollisionHeightFromCm(heightCm), 0.0f };
		footAlignOffsetY = CalcFootAlignOffsetY(heightCm);

		//移動・ジャンプ・体力（8A2動作確認専用の仮値。CAESIUSと明確に差別化）
		moveSpeed = 9.0f;
		gravity = 48.98f;
		jumpHoldGravity = gravity * 0.4f;
		jumpInitialVelocity = 16.0f;
		maxHP = 70;

		//攻撃（8A2動作確認専用の仮データ。NOIR本来の仕様ではない。7.5週棚卸し参照）
		{
			//1段目：仮データ（CAESIUS1段目よりリーチ短・威力高め）
			ComboStepData step1;
			step1.hitType = ComboHitType::SingleMelee;
			step1.hitboxPoints = {
				Vector2{ 0.3f,  0.5f }, //TL
				Vector2{ 1.5f,  0.5f }, //TR
				Vector2{ 1.5f, -0.5f }, //BR
				Vector2{ 0.3f, -0.5f }, //BL
			};
			step1.depthRangeFront = 0;
			step1.depthRangeBack = 0;
			step1.damage = 12.0f;
			step1.stepDurationFrames = 20;
			step1.cancelWindowStartFrame = 12;
			step1.cancelWindowEndFrame = 20;
			comboData.steps.push_back(step1);

			//2段目：仮データ（フィニッシュ、CAESIUS4段目より範囲小）
			ComboStepData step2;
			step2.hitType = ComboHitType::AoE;
			step2.hitboxPoints = {
				Vector2{ -0.6f,  1.0f }, //TL
				Vector2{  1.8f,  1.0f }, //TR
				Vector2{  1.8f, -1.0f }, //BR
				Vector2{ -0.6f, -1.0f }, //BL
			};
			step2.depthRangeFront = 1;
			step2.depthRangeBack = 1;
			step2.damage = 15.0f;
			step2.stepDurationFrames = 45;
			step2.cancelWindowStartFrame = 46;
			step2.cancelWindowEndFrame = 46;
			comboData.steps.push_back(step2);

			//【AL-1】全キャラの段数を4段に揃えるため、3・4段目の空枠を足した
			//（デフォルト値のComboStepDataのみ。他キャラの空枠と同じ扱い）
			//※2段目の受付（46F）は段の長さ（45F）より後ろなので開かず、3段目へは進まない＝今までと同じ動き
			//　3・4段目を試す時は、F8の窓で2段目の受付を段の長さ以内にするか、P3「この段を実行」で直接始める

			//3段目：
			ComboStepData step3;
			comboData.steps.push_back(step3);

			//4段目：
			ComboStepData step4;
			comboData.steps.push_back(step4);
		}

		//見た目・立ち絵（実データ）
		portraitImagePath = "asset/image/Characters_Folder/01_dotSAYA-NOIR.png";

		break;

	case Character::CharactersID::BLANCHE:

		//身体（実データ）
		heightCm = 177;
		collisionSize = { 1.0f, CalcCollisionHeightFromCm(heightCm), 0.0f };
		footAlignOffsetY = CalcFootAlignOffsetY(heightCm);

		//移動・ジャンプ・体力（CAESIUSと同値の仮実装）
		moveSpeed = 6.0f;
		gravity = 48.98f;
		jumpHoldGravity = gravity * 0.4f;
		jumpInitialVelocity = 13.14f;
		maxHP = 100;

		//攻撃：身体パラメータのみ実装。攻撃データ・アクション/必殺技見た目は今後の課題（7.5週棚卸し参照）
		//4段の空枠（デフォルト値のComboStepDataのみ。範囲外アクセス防止も兼ねる）
		{
			//1段目：
			ComboStepData step1;
			comboData.steps.push_back(step1);

			//2段目：
			ComboStepData step2;
			comboData.steps.push_back(step2);

			//3段目：
			ComboStepData step3;
			comboData.steps.push_back(step3);

			//4段目：
			ComboStepData step4;
			comboData.steps.push_back(step4);
		}

		//見た目・立ち絵（実データ）
		portraitImagePath = "asset/image/Characters_Folder/04_dotSUMIKA-BLANCHE.png";

		break;

	case Character::CharactersID::LILA:

		//身体（実データ）
		heightCm = 173;
		collisionSize = { 1.0f, CalcCollisionHeightFromCm(heightCm), 0.0f };
		footAlignOffsetY = CalcFootAlignOffsetY(heightCm);

		//移動・ジャンプ・体力（CAESIUSと同値の仮実装）
		moveSpeed = 6.0f;
		gravity = 48.98f;
		jumpHoldGravity = gravity * 0.4f;
		jumpInitialVelocity = 13.14f;
		maxHP = 100;

		//攻撃：身体パラメータのみ実装。攻撃データ・アクション/必殺技見た目は今後の課題（7.5週棚卸し参照）
		{
			//1段目：
			ComboStepData step1;
			comboData.steps.push_back(step1);

			//2段目：
			ComboStepData step2;
			comboData.steps.push_back(step2);

			//3段目：
			ComboStepData step3;
			comboData.steps.push_back(step3);

			//4段目：
			ComboStepData step4;
			comboData.steps.push_back(step4);
		}

		//見た目・立ち絵（実データ）
		portraitImagePath = "asset/image/Characters_Folder/05_dotHINA-LILA.png";

		break;

	case Character::CharactersID::ROT:

		//身体（実データ）
		heightCm = 161;
		collisionSize = { 1.0f, CalcCollisionHeightFromCm(heightCm), 0.0f };
		footAlignOffsetY = CalcFootAlignOffsetY(heightCm);

		//移動・ジャンプ・体力（CAESIUSと同値の仮実装）
		moveSpeed = 6.0f;
		gravity = 48.98f;
		jumpHoldGravity = gravity * 0.4f;
		jumpInitialVelocity = 13.14f;
		maxHP = 100;

		//攻撃：身体パラメータのみ実装。攻撃データ・アクション/必殺技見た目は今後の課題（7.5週棚卸し参照）
		{
			//1段目：
			ComboStepData step1;
			comboData.steps.push_back(step1);

			//2段目：
			ComboStepData step2;
			comboData.steps.push_back(step2);

			//3段目：
			ComboStepData step3;
			comboData.steps.push_back(step3);

			//4段目：
			ComboStepData step4;
			comboData.steps.push_back(step4);
		}

		//見た目・立ち絵（実データ）
		portraitImagePath = "asset/image/Characters_Folder/06_dotKAORU-ROT.png";

		break;

	case Character::CharactersID::RUBORVINI:

		//身体（実データ）
		heightCm = 164;
		collisionSize = { 1.0f, CalcCollisionHeightFromCm(heightCm), 0.0f };
		footAlignOffsetY = CalcFootAlignOffsetY(heightCm);

		//移動・ジャンプ・体力（CAESIUSと同値の仮実装）
		moveSpeed = 6.0f;
		gravity = 48.98f;
		jumpHoldGravity = gravity * 0.4f;
		jumpInitialVelocity = 13.14f;
		maxHP = 100;

		//攻撃：身体パラメータのみ実装。攻撃データ・アクション/必殺技見た目は今後の課題（7.5週棚卸し参照）
		{
			//1段目：
			ComboStepData step1;
			comboData.steps.push_back(step1);

			//2段目：
			ComboStepData step2;
			comboData.steps.push_back(step2);

			//3段目：
			ComboStepData step3;
			comboData.steps.push_back(step3);

			//4段目：
			ComboStepData step4;
			comboData.steps.push_back(step4);
		}

		//見た目・立ち絵（実データ）
		portraitImagePath = "asset/image/Characters_Folder/20_dotMIU-RUBORVINI.png";

		break;

	case Character::CharactersID::AZUR:

		//身体（実データ）
		heightCm = 170;
		collisionSize = { 1.0f, CalcCollisionHeightFromCm(heightCm), 0.0f };
		footAlignOffsetY = CalcFootAlignOffsetY(heightCm);

		//移動・ジャンプ・体力（CAESIUSと同値の仮実装）
		moveSpeed = 6.0f;
		gravity = 48.98f;
		jumpHoldGravity = gravity * 0.4f;
		jumpInitialVelocity = 13.14f;
		maxHP = 100;

		//攻撃：身体パラメータのみ実装。攻撃データ・アクション/必殺技見た目は今後の課題（7.5週棚卸し参照）
		{
			//1段目：
			ComboStepData step1;
			comboData.steps.push_back(step1);

			//2段目：
			ComboStepData step2;
			comboData.steps.push_back(step2);

			//3段目：
			ComboStepData step3;
			comboData.steps.push_back(step3);

			//4段目：
			ComboStepData step4;
			comboData.steps.push_back(step4);
		}

		//見た目・立ち絵（実データ）
		portraitImagePath = "asset/image/Characters_Folder/07_dotYUKI-AZUR.png";

		break;

	case Character::CharactersID::VERDE:

		//身体（実データ）
		heightCm = 164;
		collisionSize = { 1.0f, CalcCollisionHeightFromCm(heightCm), 0.0f };
		footAlignOffsetY = CalcFootAlignOffsetY(heightCm);

		//移動・ジャンプ・体力（CAESIUSと同値の仮実装）
		moveSpeed = 6.0f;
		gravity = 48.98f;
		jumpHoldGravity = gravity * 0.4f;
		jumpInitialVelocity = 13.14f;
		maxHP = 100;

		//攻撃：身体パラメータのみ実装。攻撃データ・アクション/必殺技見た目は今後の課題（7.5週棚卸し参照）
		{
			//1段目：
			ComboStepData step1;
			comboData.steps.push_back(step1);

			//2段目：
			ComboStepData step2;
			comboData.steps.push_back(step2);

			//3段目：
			ComboStepData step3;
			comboData.steps.push_back(step3);

			//4段目：
			ComboStepData step4;
			comboData.steps.push_back(step4);
		}

		//見た目・立ち絵（実データ）
		portraitImagePath = "asset/image/Characters_Folder/08_dotYUKINO-VERDE.png";

		break;

	case Character::CharactersID::ARGENTO:

		//身体（実データ）
		heightCm = 167;
		collisionSize = { 1.0f, CalcCollisionHeightFromCm(heightCm), 0.0f };
		footAlignOffsetY = CalcFootAlignOffsetY(heightCm);

		//移動・ジャンプ・体力（CAESIUSと同値の仮実装）
		moveSpeed = 6.0f;
		gravity = 48.98f;
		jumpHoldGravity = gravity * 0.4f;
		jumpInitialVelocity = 13.14f;
		maxHP = 100;

		//攻撃：身体パラメータのみ実装。攻撃データ・アクション/必殺技見た目は今後の課題（7.5週棚卸し参照）
		{
			//1段目：
			ComboStepData step1;
			comboData.steps.push_back(step1);

			//2段目：
			ComboStepData step2;
			comboData.steps.push_back(step2);

			//3段目：
			ComboStepData step3;
			comboData.steps.push_back(step3);

			//4段目：
			ComboStepData step4;
			comboData.steps.push_back(step4);
		}

		//見た目・立ち絵（実データ）
		portraitImagePath = "asset/image/Characters_Folder/09_dotRITSU-ARGENTO.png";

		break;

	case Character::CharactersID::JAUNE:

		//身体（実データ）
		heightCm = 165;
		collisionSize = { 1.0f, CalcCollisionHeightFromCm(heightCm), 0.0f };
		footAlignOffsetY = CalcFootAlignOffsetY(heightCm);

		//移動・ジャンプ・体力（CAESIUSと同値の仮実装）
		moveSpeed = 6.0f;
		gravity = 48.98f;
		jumpHoldGravity = gravity * 0.4f;
		jumpInitialVelocity = 13.14f;
		maxHP = 100;

		//攻撃：身体パラメータのみ実装。攻撃データ・アクション/必殺技見た目は今後の課題（7.5週棚卸し参照）
		{
			//1段目：
			ComboStepData step1;
			comboData.steps.push_back(step1);

			//2段目：
			ComboStepData step2;
			comboData.steps.push_back(step2);

			//3段目：
			ComboStepData step3;
			comboData.steps.push_back(step3);

			//4段目：
			ComboStepData step4;
			comboData.steps.push_back(step4);
		}

		//見た目・立ち絵（実データ）
		portraitImagePath = "asset/image/Characters_Folder/10_dotEMA-JAUNE.png";

		break;

	case Character::CharactersID::LINTEUS:

		//身体（実データ）
		heightCm = 166;
		collisionSize = { 1.0f, CalcCollisionHeightFromCm(heightCm), 0.0f };
		footAlignOffsetY = CalcFootAlignOffsetY(heightCm);

		//移動・ジャンプ・体力（CAESIUSと同値の仮実装）
		moveSpeed = 6.0f;
		gravity = 48.98f;
		jumpHoldGravity = gravity * 0.4f;
		jumpInitialVelocity = 13.14f;
		maxHP = 100;

		//攻撃：身体パラメータのみ実装。攻撃データ・アクション/必殺技見た目は今後の課題（7.5週棚卸し参照）
		{
			//1段目：
			ComboStepData step1;
			comboData.steps.push_back(step1);

			//2段目：
			ComboStepData step2;
			comboData.steps.push_back(step2);

			//3段目：
			ComboStepData step3;
			comboData.steps.push_back(step3);

			//4段目：
			ComboStepData step4;
			comboData.steps.push_back(step4);
		}

		//見た目・立ち絵（実データ）
		portraitImagePath = "asset/image/Characters_Folder/24_dotKASUMI-LINTEUS.png";

		break;

	case Character::CharactersID::BRUNO:

		//身体（実データ）
		heightCm = 171;
		collisionSize = { 1.0f, CalcCollisionHeightFromCm(heightCm), 0.0f };
		footAlignOffsetY = CalcFootAlignOffsetY(heightCm);

		//移動・ジャンプ・体力（CAESIUSと同値の仮実装）
		moveSpeed = 6.0f;
		gravity = 48.98f;
		jumpHoldGravity = gravity * 0.4f;
		jumpInitialVelocity = 13.14f;
		maxHP = 100;

		//攻撃：身体パラメータのみ実装。攻撃データ・アクション/必殺技見た目は今後の課題（7.5週棚卸し参照）
		{
			//1段目：
			ComboStepData step1;
			comboData.steps.push_back(step1);

			//2段目：
			ComboStepData step2;
			comboData.steps.push_back(step2);

			//3段目：
			ComboStepData step3;
			comboData.steps.push_back(step3);

			//4段目：
			ComboStepData step4;
			comboData.steps.push_back(step4);
		}

		//見た目・立ち絵（実データ）
		portraitImagePath = "asset/image/Characters_Folder/11_dotMIO-BRUNO.png";

		break;

	case Character::CharactersID::ORANGE:

		//身体（実データ）
		heightCm = 169;
		collisionSize = { 1.0f, CalcCollisionHeightFromCm(heightCm), 0.0f };
		footAlignOffsetY = CalcFootAlignOffsetY(heightCm);

		//移動・ジャンプ・体力（CAESIUSと同値の仮実装）
		moveSpeed = 6.0f;
		gravity = 48.98f;
		jumpHoldGravity = gravity * 0.4f;
		jumpInitialVelocity = 13.14f;
		maxHP = 100;

		//攻撃：身体パラメータのみ実装。攻撃データ・アクション/必殺技見た目は今後の課題（7.5週棚卸し参照）
		{
			//1段目：
			ComboStepData step1;
			comboData.steps.push_back(step1);

			//2段目：
			ComboStepData step2;
			comboData.steps.push_back(step2);

			//3段目：
			ComboStepData step3;
			comboData.steps.push_back(step3);

			//4段目：
			ComboStepData step4;
			comboData.steps.push_back(step4);
		}

		//見た目・立ち絵（実データ）
		portraitImagePath = "asset/image/Characters_Folder/12_dotFUMINO-ORANGE.png";

		break;

	case Character::CharactersID::PALE_BLUE:

		//身体（実データ）
		heightCm = 154;
		collisionSize = { 1.0f, CalcCollisionHeightFromCm(heightCm), 0.0f };
		footAlignOffsetY = CalcFootAlignOffsetY(heightCm);

		//移動・ジャンプ・体力（CAESIUSと同値の仮実装）
		moveSpeed = 6.0f;
		gravity = 48.98f;
		jumpHoldGravity = gravity * 0.4f;
		jumpInitialVelocity = 13.14f;
		maxHP = 100;

		//攻撃：身体パラメータのみ実装。攻撃データ・アクション/必殺技見た目は今後の課題（7.5週棚卸し参照）
		{
			//1段目：
			ComboStepData step1;
			comboData.steps.push_back(step1);

			//2段目：
			ComboStepData step2;
			comboData.steps.push_back(step2);

			//3段目：
			ComboStepData step3;
			comboData.steps.push_back(step3);

			//4段目：
			ComboStepData step4;
			comboData.steps.push_back(step4);
		}

		//見た目・立ち絵（実データ）
		portraitImagePath = "asset/image/Characters_Folder/02_dotSHIZUKA-PALE-BLUE.png";

		break;

	case Character::CharactersID::VERMILION:

		//身体（実データ）
		heightCm = 163;
		collisionSize = { 1.0f, CalcCollisionHeightFromCm(heightCm), 0.0f };
		footAlignOffsetY = CalcFootAlignOffsetY(heightCm);

		//移動・ジャンプ・体力（CAESIUSと同値の仮実装）
		moveSpeed = 6.0f;
		gravity = 48.98f;
		jumpHoldGravity = gravity * 0.4f;
		jumpInitialVelocity = 13.14f;
		maxHP = 100;

		//攻撃：身体パラメータのみ実装。攻撃データ・アクション/必殺技見た目は今後の課題（7.5週棚卸し参照）
		{
			//1段目：
			ComboStepData step1;
			comboData.steps.push_back(step1);

			//2段目：
			ComboStepData step2;
			comboData.steps.push_back(step2);

			//3段目：
			ComboStepData step3;
			comboData.steps.push_back(step3);

			//4段目：
			ComboStepData step4;
			comboData.steps.push_back(step4);
		}

		//見た目・立ち絵（実データ）
		portraitImagePath = "asset/image/Characters_Folder/13_dotCHISATO-VERMILION.png";

		break;

	case Character::CharactersID::CHAIR:

		//身体（実データ）
		heightCm = 166;
		collisionSize = { 1.0f, CalcCollisionHeightFromCm(heightCm), 0.0f };
		footAlignOffsetY = CalcFootAlignOffsetY(heightCm);

		//移動・ジャンプ・体力（CAESIUSと同値の仮実装）
		moveSpeed = 6.0f;
		gravity = 48.98f;
		jumpHoldGravity = gravity * 0.4f;
		jumpInitialVelocity = 13.14f;
		maxHP = 100;

		//攻撃：身体パラメータのみ実装。攻撃データ・アクション/必殺技見た目は今後の課題（7.5週棚卸し参照）
		{
			//1段目：
			ComboStepData step1;
			comboData.steps.push_back(step1);

			//2段目：
			ComboStepData step2;
			comboData.steps.push_back(step2);

			//3段目：
			ComboStepData step3;
			comboData.steps.push_back(step3);

			//4段目：
			ComboStepData step4;
			comboData.steps.push_back(step4);
		}

		//見た目・立ち絵（実データ）
		portraitImagePath = "asset/image/Characters_Folder/14_dotYUZU-CHAIR.png";

		break;
	case Character::CharactersID::CAESIUS: //リーダー。ここのみ実データ

		//===== 身体・移動・ジャンプ・体力（既存PlayerActorの定数値をそのまま転記） =====
				//身体（実データ。以前は2.40625fの直書きだったが、他キャラと同じ書き方に統一）
		heightCm = 154;
		collisionSize = { 1.0f, CalcCollisionHeightFromCm(heightCm), 0.0f };
		footAlignOffsetY = CalcFootAlignOffsetY(heightCm);
		moveSpeed = 6.0f;
		gravity = 48.98f;
		jumpHoldGravity = gravity * 0.4f; //既存の「重力の40%」という関係性を維持するため、値ではなく計算式で持たせる
		jumpInitialVelocity = 13.14f;
		maxHP = 100;

		//===== 攻撃（旧ComboData.cppコンストラクタの中身を、そのまま移植） =====
		{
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
			step1.stepDurationFrames = 36;
			step1.cancelWindowStartFrame = 24;
			step1.cancelWindowEndFrame = 36;
			comboData.steps.push_back(step1);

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
			step2.stepDurationFrames = 20;
			step2.cancelWindowStartFrame = 20;
			step2.cancelWindowEndFrame = 30;
			comboData.steps.push_back(step2);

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
			step3.stepDurationFrames = 40;
			step3.cancelWindowStartFrame = 26;
			step3.cancelWindowEndFrame = 40;
			comboData.steps.push_back(step3);

			//4段目：大鎌フィニッシュ（薙ぎ払い）※最終段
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
			step4.stepDurationFrames = 60;
			step4.cancelWindowStartFrame = 61;
			step4.cancelWindowEndFrame = 61;
			comboData.steps.push_back(step4);
		}

		//===== 見た目・立ち絵（既存Character.cppのCAESIUSケースから転記） =====
		portraitImagePath = "asset/image/Characters_Folder/03_dotKEI-CAESIUS.png";
		portraitSplitX = 1;
		portraitSplitY = 2;

		//===== 見た目・アクション／必殺技イラスト（アセット未着手のため空のまま） =====
		//TODO: アクション用スプライト・必殺技イラストが用意でき次第、パスを設定する
		ougiImagePath = "";

		break;
	case Character::CharactersID::AURUM:

		//身体（実データ）
		heightCm = 159;
		collisionSize = { 1.0f, CalcCollisionHeightFromCm(heightCm), 0.0f };
		footAlignOffsetY = CalcFootAlignOffsetY(heightCm);

		//移動・ジャンプ・体力（CAESIUSと同値の仮実装）
		moveSpeed = 6.0f;
		gravity = 48.98f;
		jumpHoldGravity = gravity * 0.4f;
		jumpInitialVelocity = 13.14f;
		maxHP = 100;

		//攻撃：身体パラメータのみ実装。攻撃データ・アクション/必殺技見た目は今後の課題（7.5週棚卸し参照）
		{
			//1段目：
			ComboStepData step1;
			comboData.steps.push_back(step1);

			//2段目：
			ComboStepData step2;
			comboData.steps.push_back(step2);

			//3段目：
			ComboStepData step3;
			comboData.steps.push_back(step3);

			//4段目：
			ComboStepData step4;
			comboData.steps.push_back(step4);
		}

		//見た目・立ち絵（実データ）
		portraitImagePath = "asset/image/Characters_Folder/15_dotSUBARU-AURUM.png";

		break;

	case Character::CharactersID::TRASPARENZA:

		//身体（実データ）
		heightCm = 165;
		collisionSize = { 1.0f, CalcCollisionHeightFromCm(heightCm), 0.0f };
		footAlignOffsetY = CalcFootAlignOffsetY(heightCm);

		//移動・ジャンプ・体力（CAESIUSと同値の仮実装）
		moveSpeed = 6.0f;
		gravity = 48.98f;
		jumpHoldGravity = gravity * 0.4f;
		jumpInitialVelocity = 13.14f;
		maxHP = 100;

		//攻撃：身体パラメータのみ実装。攻撃データ・アクション/必殺技見た目は今後の課題（7.5週棚卸し参照）
		{
			//1段目：
			ComboStepData step1;
			comboData.steps.push_back(step1);

			//2段目：
			ComboStepData step2;
			comboData.steps.push_back(step2);

			//3段目：
			ComboStepData step3;
			comboData.steps.push_back(step3);

			//4段目：
			ComboStepData step4;
			comboData.steps.push_back(step4);
		}

		//見た目・立ち絵（実データ）
		portraitImagePath = "asset/image/Characters_Folder/19_dotCHIZURU-TRASPARENZA.png";

		break;

	case Character::CharactersID::INDIGO_VIOLET:

		//身体（実データ）
		heightCm = 160;
		collisionSize = { 1.0f, CalcCollisionHeightFromCm(heightCm), 0.0f };
		footAlignOffsetY = CalcFootAlignOffsetY(heightCm);

		//移動・ジャンプ・体力（CAESIUSと同値の仮実装）
		moveSpeed = 6.0f;
		gravity = 48.98f;
		jumpHoldGravity = gravity * 0.4f;
		jumpInitialVelocity = 13.14f;
		maxHP = 100;

		//攻撃：身体パラメータのみ実装。攻撃データ・アクション/必殺技見た目は今後の課題（7.5週棚卸し参照）
		{
			//1段目：
			ComboStepData step1;
			comboData.steps.push_back(step1);

			//2段目：
			ComboStepData step2;
			comboData.steps.push_back(step2);

			//3段目：
			ComboStepData step3;
			comboData.steps.push_back(step3);

			//4段目：
			ComboStepData step4;
			comboData.steps.push_back(step4);
		}

		//見た目・立ち絵（実データ）
		portraitImagePath = "asset/image/Characters_Folder/23_dotMINATO-INDIGO-VIOLET.png";

		break;

	case Character::CharactersID::RUBICUNDULUS:

		//身体（実データ）
		heightCm = 161;
		collisionSize = { 1.0f, CalcCollisionHeightFromCm(heightCm), 0.0f };
		footAlignOffsetY = CalcFootAlignOffsetY(heightCm);

		//移動・ジャンプ・体力（CAESIUSと同値の仮実装）
		moveSpeed = 6.0f;
		gravity = 48.98f;
		jumpHoldGravity = gravity * 0.4f;
		jumpInitialVelocity = 13.14f;
		maxHP = 100;

		//攻撃：身体パラメータのみ実装。攻撃データ・アクション/必殺技見た目は今後の課題（7.5週棚卸し参照）
		{
			//1段目：
			ComboStepData step1;
			comboData.steps.push_back(step1);

			//2段目：
			ComboStepData step2;
			comboData.steps.push_back(step2);

			//3段目：
			ComboStepData step3;
			comboData.steps.push_back(step3);

			//4段目：
			ComboStepData step4;
			comboData.steps.push_back(step4);
		}

		//見た目・立ち絵（実データ）
		portraitImagePath = "asset/image/Characters_Folder/25_dotTSUMUGI-RUBICUNDULUS.png";

		break;

	case Character::CharactersID::CERULEAN:

		//身体（実データ）
		heightCm = 167;
		collisionSize = { 1.0f, CalcCollisionHeightFromCm(heightCm), 0.0f };
		footAlignOffsetY = CalcFootAlignOffsetY(heightCm);

		//移動・ジャンプ・体力（CAESIUSと同値の仮実装）
		moveSpeed = 6.0f;
		gravity = 48.98f;
		jumpHoldGravity = gravity * 0.4f;
		jumpInitialVelocity = 13.14f;
		maxHP = 100;

		//攻撃：身体パラメータのみ実装。攻撃データ・アクション/必殺技見た目は今後の課題（7.5週棚卸し参照）
		{
			//1段目：
			ComboStepData step1;
			comboData.steps.push_back(step1);

			//2段目：
			ComboStepData step2;
			comboData.steps.push_back(step2);

			//3段目：
			ComboStepData step3;
			comboData.steps.push_back(step3);

			//4段目：
			ComboStepData step4;
			comboData.steps.push_back(step4);
		}

		//見た目・立ち絵（実データ）
		portraitImagePath = "asset/image/Characters_Folder/26_dotIBUKI-CERULEAN.png";

		break;

	case Character::CharactersID::KYUANOS:

		//身体（実データ）
		heightCm = 167;
		collisionSize = { 1.0f, CalcCollisionHeightFromCm(heightCm), 0.0f };
		footAlignOffsetY = CalcFootAlignOffsetY(heightCm);

		//移動・ジャンプ・体力（CAESIUSと同値の仮実装）
		moveSpeed = 6.0f;
		gravity = 48.98f;
		jumpHoldGravity = gravity * 0.4f;
		jumpInitialVelocity = 13.14f;
		maxHP = 100;

		//攻撃：身体パラメータのみ実装。攻撃データ・アクション/必殺技見た目は今後の課題（7.5週棚卸し参照）
		{
			//1段目：
			ComboStepData step1;
			comboData.steps.push_back(step1);

			//2段目：
			ComboStepData step2;
			comboData.steps.push_back(step2);

			//3段目：
			ComboStepData step3;
			comboData.steps.push_back(step3);

			//4段目：
			ComboStepData step4;
			comboData.steps.push_back(step4);
		}

		//見た目・立ち絵（実データ）
		portraitImagePath = "asset/image/Characters_Folder/16_dotSAORI-KYUANOS.png";

		break;

	case Character::CharactersID::AMBRE:

		//身体（実データ）
		heightCm = 167;
		collisionSize = { 1.0f, CalcCollisionHeightFromCm(heightCm), 0.0f };
		footAlignOffsetY = CalcFootAlignOffsetY(heightCm);

		//移動・ジャンプ・体力（CAESIUSと同値の仮実装）
		moveSpeed = 6.0f;
		gravity = 48.98f;
		jumpHoldGravity = gravity * 0.4f;
		jumpInitialVelocity = 13.14f;
		maxHP = 100;

		//攻撃：身体パラメータのみ実装。攻撃データ・アクション/必殺技見た目は今後の課題（7.5週棚卸し参照）
		{
			//1段目：
			ComboStepData step1;
			comboData.steps.push_back(step1);

			//2段目：
			ComboStepData step2;
			comboData.steps.push_back(step2);

			//3段目：
			ComboStepData step3;
			comboData.steps.push_back(step3);

			//4段目：
			ComboStepData step4;
			comboData.steps.push_back(step4);
		}

		//見た目・立ち絵（実データ）
		portraitImagePath = "asset/image/Characters_Folder/17_dotSATOMI-AMBRE.png";

		break;

	case Character::CharactersID::CREMISI:

		//身体（実データ）
		heightCm = 165;
		collisionSize = { 1.0f, CalcCollisionHeightFromCm(heightCm), 0.0f };
		footAlignOffsetY = CalcFootAlignOffsetY(heightCm);

		//移動・ジャンプ・体力（CAESIUSと同値の仮実装）
		moveSpeed = 6.0f;
		gravity = 48.98f;
		jumpHoldGravity = gravity * 0.4f;
		jumpInitialVelocity = 13.14f;
		maxHP = 100;

		//攻撃：身体パラメータのみ実装。攻撃データ・アクション/必殺技見た目は今後の課題（7.5週棚卸し参照）
		{
			//1段目：
			ComboStepData step1;
			comboData.steps.push_back(step1);

			//2段目：
			ComboStepData step2;
			comboData.steps.push_back(step2);

			//3段目：
			ComboStepData step3;
			comboData.steps.push_back(step3);

			//4段目：
			ComboStepData step4;
			comboData.steps.push_back(step4);
		}

		//見た目・立ち絵（実データ）
		portraitImagePath = "asset/image/Characters_Folder/18_dotAYANO-CREMISI.png";

		break;

	case Character::CharactersID::VERT_CLAIR:

		//身体（実データ）
		heightCm = 164;
		collisionSize = { 1.0f, CalcCollisionHeightFromCm(heightCm), 0.0f };
		footAlignOffsetY = CalcFootAlignOffsetY(heightCm);

		//移動・ジャンプ・体力（CAESIUSと同値の仮実装）
		moveSpeed = 6.0f;
		gravity = 48.98f;
		jumpHoldGravity = gravity * 0.4f;
		jumpInitialVelocity = 13.14f;
		maxHP = 100;

		//攻撃：身体パラメータのみ実装。攻撃データ・アクション/必殺技見た目は今後の課題（7.5週棚卸し参照）
		{
			//1段目：
			ComboStepData step1;
			comboData.steps.push_back(step1);

			//2段目：
			ComboStepData step2;
			comboData.steps.push_back(step2);

			//3段目：
			ComboStepData step3;
			comboData.steps.push_back(step3);

			//4段目：
			ComboStepData step4;
			comboData.steps.push_back(step4);
		}

		//見た目・立ち絵（実データ）
		portraitImagePath = "asset/image/Characters_Folder/21_dotMIYABI-VERT-CLAIR.png";

		break;

	case Character::CharactersID::CALENDULA:

		//身体（実データ）
		heightCm = 170;
		collisionSize = { 1.0f, CalcCollisionHeightFromCm(heightCm), 0.0f };
		footAlignOffsetY = CalcFootAlignOffsetY(heightCm);

		//移動・ジャンプ・体力（CAESIUSと同値の仮実装）
		moveSpeed = 6.0f;
		gravity = 48.98f;
		jumpHoldGravity = gravity * 0.4f;
		jumpInitialVelocity = 13.14f;
		maxHP = 100;

		//攻撃：身体パラメータのみ実装。攻撃データ・アクション/必殺技見た目は今後の課題（7.5週棚卸し参照）
		{
			//1段目：
			ComboStepData step1;
			comboData.steps.push_back(step1);

			//2段目：
			ComboStepData step2;
			comboData.steps.push_back(step2);

			//3段目：
			ComboStepData step3;
			comboData.steps.push_back(step3);

			//4段目：
			ComboStepData step4;
			comboData.steps.push_back(step4);
		}

		//見た目・立ち絵（実データ）
		portraitImagePath = "asset/image/Characters_Folder/22_dotCHIKAGE-CALENDULA.png";

		break;

	default:
		//不正なID。ここに来る場合はバグの可能性が高い
		break;
	}


}