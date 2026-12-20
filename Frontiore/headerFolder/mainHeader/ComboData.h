#pragma once
#include <array>
#include <vector>
#include "../System/Vector.h" //Vector2を使うために必要


//通常攻撃コンボの各段が持つ、判定タイプの種類
//段ごとに自由に組み合わせられる（決定事項１の「判定タイプ自由化」に対応）
enum class ComboHitType
{
	SingleMelee,     //単発近接判定
	AoE,             //範囲攻撃判定
	ProjectileSpawn, //Projectile生成（第7週-Act2にて実装済み）
	MultiHit,        //多段ヒット判定（本実装は第6週-Act1）
};

//Projectileの発射パターン（第7週-Act3にて新規追加）
enum class ProjectileFirePattern
{
	Burst,        //連続発射：burstIntervalFramesおきに1発ずつ発射する
	Simultaneous, //同時発射：1フレームでshotCount分すべてを一斉に発射する
};

//Projectileの配置ルール（第7週-Act3にて新規追加）
enum class ProjectileSpawnLayout
{
	SameSpot,    //案A：全弾、自機と同じ座標・同じDepthIDに生成する
	DepthSpread, //案C：自機のDepthIDを基準に、前後の段へ振り分けて生成する
};

//Projectileの移動タイプ（第9週-Act1にて新規追加）
//隕石タイプ等、既存の水平直進とは異なる動きを区別するためのフラグ
enum class ProjectileMoveType
{
	Straight,   //既存の水平直進（デフォルト）
	MeteorDrop, //隕石：画面上端付近から着弾予定地点へ真下へ落下する
};

//Projectile生成に関する専用パラメータ一式（第7週-Act3にて新規追加）
//ComboStepDataから移設した3項目＋今回新規追加分をまとめたもの
struct ProjectileSpawnData
{
	//Projectileの移動速度（抽象単位／秒）
	float projectileSpeed = 0.0f;

	//Projectileの射程（抽象単位）
	float projectileRange = 0.0f;

	//Projectileの発射位置（自機座標からの相対オフセット、右向き基準）
	Vector2 projectileSpawnOffset = { 0.0f, 0.0f };

	//発射数（MAX_PROJECTILE_SHOT_COUNTでクランプするのはPlayerActor側の責務。ここでは値を保持するのみ）
	int shotCount = 1;

	//発射パターン（Burst／Simultaneous）
	ProjectileFirePattern firePattern = ProjectileFirePattern::Simultaneous;

	//Burst時の発射間隔フレーム数（Simultaneous時は未使用）
	int burstIntervalFrames = 0;

	//配置ルール（SameSpot／DepthSpread）
	ProjectileSpawnLayout spawnLayout = ProjectileSpawnLayout::SameSpot;

	//移動タイプ（Straight／MeteorDrop）。デフォルトはStraight（＝既存の水平直進と完全に同じ挙動）
	ProjectileMoveType moveType = ProjectileMoveType::Straight;

	//MeteorDrop専用：プレイヤー正面から着弾予定地点までの水平距離（抽象単位）。Straight時は未使用
	float meteorLandingDistance = 0.0f;
};

//通常攻撃コンボ、1段分のデータ
//単発近接・AoEは同一の「4点四角形」方式に統一している
struct ComboStepData
{
	//この段の判定タイプ
	ComboHitType hitType = ComboHitType::SingleMelee;

	//判定形状の4点（右向き基準の相対オフセット、自機座標からの差分）
	//並び順はTL→TR→BR→BLで統一する
	std::array<Vector2, 4> hitboxPoints{};

	//自機の現在の奥行きレイヤー(DepthID)から、手前方向に何段分の判定を含めるか。0＝手前には広げない
	int depthRangeFront = 0;

	//自機の現在の奥行きレイヤーから、奥方向に何段分の判定を含めるか。0＝奥には広げない
	int depthRangeBack = 0;

	//貫通有無（主にProjectileSpawn用。今回は値を保持するのみ）
	bool pierce = false;

	//多重ヒットの合計回数（多段ヒット専用パラメータ。他のhitTypeでは未使用）
	int multiHitCount = 1;

	//多段ヒット攻撃の攻撃間隔（多段ヒット専用パラメータ。他のhitTypeでは未使用）
	int multiHitIntervalFrames = 0;

	//仮威力値（実数値はバランス調整フェーズで決定）
	float damage = 0.0f;

	//この段のモーション総フレーム数（仮値）
	int stepDurationFrames = 0;

	//キャンセル受付開始フレーム
	int cancelWindowStartFrame = 0;

	//キャンセル受付終了フレーム
	int cancelWindowEndFrame = 0;

	//Projectile生成に関するパラメータ一式（第7週-Act3にて専用データへ移設）
	ProjectileSpawnData projectileSpawnData;

	//【AL-1 14A2】踏み込み距離（マス）
	//段を最後まで振り切った時に、向いている方へ進む合計の距離。負の値なら後ろへ下がる
	//既定0＝踏み込まない（全キャラの全段データは無変更で、今まで通り攻撃中は止まる）
	//途中でキャンセル・ジャンプすれば、その分だけ短くなる
	float attackMoveDistance = 0.0f;

	//===== 【AL-2 敵基盤1】敵への効き方 =====
	//重み（回）。当たった時に敵のカウンタへ足す値。damage とは別
	//0以下なら「重みを足さない攻撃」として扱う（負の値だけ、使う瞬間にログを出して0にする）
	//既定1＝今まで通り「雑魚は1撃で撃破」
	int hitWeight = 1;

	//ノックバック速度を上書きするか（上書きの印）。falseなら ActionTuning の knockbackSpeedX・knockbackSpeedY を使う
	bool overrideKnockback = false;

	//上書きする時のノックバックの速さ（マス/秒）。横は向きを掛ける前の正の値、縦は上向きが正
	float knockbackSpeedX = 0.0f;
	float knockbackSpeedY = 0.0f;

	//撃破吹っ飛びの速さを上書きするか（上書きの印）。falseなら ActionTuning の defeatFlyInitialSpeed を使う
	bool overrideDefeatFlySpeed = false;

	//上書きする時の撃破吹っ飛びの速さ（マス/秒）
	float defeatFlySpeed = 0.0f;

	//===== 【AL-3 10A1】判定フレーム =====
	//段を始めてから、最初の判定を出すまでのフレーム数（F）。経過がこの値「以上」になった最初の時に判定を出す
	//多段・連続発射の n回目（0始まり）は「hitStartFrame ＋ n × 間隔」以上で出す
	//段の長さを超えていたら、使う瞬間に段の長さへ補正する（段を始めた時に1回ログ）
	//既定0＝全ての段が今と同じフレーム（段を始めた瞬間）で判定を出す
	int hitStartFrame = 0;

	//===== 【AL-3】ヒットストップ =====
	//当たった時の局所ストップの長さ（F）。近接は攻撃側（プレイヤー）と被弾側（敵）の両方、弾は被弾側だけが止まる
	//既定0＝止まらない（全キャラの全段データは無変更で、今まで通り）
	int hitStopFrames = 0;

	//===== 【AL-3 10A1】当たりの演出 =====
	//敵に当たった時に、当たった位置（敵の被弾矩形の中心）で再生する演出ID（演出の表 EffectTable の ID）
	//既定0＝なし（全キャラの通常攻撃の段は無変更で、今まで通り何も出ない）。弾は撃った瞬間に hitTemplate へ写す
	//※キャラの effectID（4アクション共通のプレースホルダー）とは別物。あちらは今回触らない
	int hitEffectID = 0;
};

//【AL-3 10A1】使う判定フレーム：hitStartFrame を「0〜段の長さ」に収めた値
//ゲーム（PlayerActor）とパラメータ調整の窓（P1）の両方がこの1つを使う（補正の決まりを食い違わせないため）
//※Windows.hのmin/maxマクロとぶつからないよう、std::min・std::max を使わずに書いている
inline int ResolveHitStartFrame(const ComboStepData& step) {
	//段の長さが負なら0として扱う
	const int maxFrame = (step.stepDurationFrames > 0) ? step.stepDurationFrames : 0;
	if (step.hitStartFrame < 0) {
		return 0;
	}
	if (step.hitStartFrame > maxFrame) {
		return maxFrame;
	}
	return step.hitStartFrame;
}

//【AL-5 11A1】チェイスの段の、補正した後のタイミング（仕様書4-2）
struct ChaseStepTiming
{
	int stepDurationFrames = 0;     //段の長さ（≧ 移動フレーム数）
	int hitStartFrame = 0;          //判定フレーム（≧ 移動フレーム数、≦ 段の長さ）
	int cancelWindowStartFrame = 0; //受付開始（≧ 判定フレーム）
	int cancelWindowEndFrame = 0;   //受付終了（補正しない）
	bool isClamped = false;         //どれかを補正したか（ログ用）
};

//【AL-5 11A1】チェイスの段のタイミングを補正する（この順番で：①段の長さ≧移動 ②判定≧移動 ③判定≦段の長さ ④受付開始≧判定）
//★段の0フレーム目＝移動開始★なので、判定（弾の生成を含む）は全て到着以降・派生は一撃を出してから
//ゲーム（PlayerActor）と窓（P1・実行中の1行）の両方がこの1つを使う（ResolveHitStartFrame() と同じ考え方）
//※Windows.hのmin/maxマクロとぶつからないよう、std::min・std::max を使わずに書いている
inline ChaseStepTiming ResolveChaseStepTiming(const ComboStepData& step, int travelFrames) {
	ChaseStepTiming timing;

	//移動フレーム数は1以上として扱う（部品と同じ補正）
	const int travel = (travelFrames > 0) ? travelFrames : 1;

	//①段の長さ ≧ 移動フレーム数
	timing.stepDurationFrames = step.stepDurationFrames;
	if (timing.stepDurationFrames < travel) {
		timing.stepDurationFrames = travel;
		timing.isClamped = true;
	}

	//②判定フレーム ≧ 移動フレーム数（負の値も、ここで移動フレーム数になる）
	timing.hitStartFrame = step.hitStartFrame;
	if (timing.hitStartFrame < travel) {
		timing.hitStartFrame = travel;
		timing.isClamped = true;
	}

	//③判定フレーム ≦ 段の長さ
	if (timing.hitStartFrame > timing.stepDurationFrames) {
		timing.hitStartFrame = timing.stepDurationFrames;
		timing.isClamped = true;
	}

	//④キャンセル受付開始 ≧ 判定フレーム
	timing.cancelWindowStartFrame = step.cancelWindowStartFrame;
	if (timing.cancelWindowStartFrame < timing.hitStartFrame) {
		timing.cancelWindowStartFrame = timing.hitStartFrame;
		timing.isClamped = true;
	}

	//受付終了は補正しない
	timing.cancelWindowEndFrame = step.cancelWindowEndFrame;
	return timing;
}

//通常攻撃コンボ全体のデータ（段データの配列を保持する）
class ComboData
{
public:
	//コンストラクタ時点で仮データ（リーダー想定・4段構成）を内部で用意する
	//デフォルトコンストラクタ（中身は空）
	//8A1にて、各キャラの段データはCharacterPlayableData::Init()側で組み立てる方式に
	//変更したため、ComboData自身は「純粋なデータの入れ物」として扱う
	ComboData() = default;

	//段データの配列（可変長。将来的にキャラごとに段数が変わる可能性を考慮）
	std::vector<ComboStepData> steps;
};