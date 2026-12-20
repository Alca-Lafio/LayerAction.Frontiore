#pragma once
#include <vector>                 //std::vectorを使うために必要
#include <cstdint>                //uint32_tを使うために必要
#include "../System/Vector.h"     //Vector2・Vector3を使うために必要
#include "../System/Collision.h"  //LayerID・DepthIDを使うために必要
#include "ComboData.h" //ProjectileMoveTypeを使うために必要
#include "HitInfo.h"   //【AL-2 敵基盤1】攻撃の情報の写し（hitTemplate）を持つために必要

//Projectileの見た目ID（第7週-Act3にて新規追加）
//ProjectileManager側は、この値をそのまま画像配列の添字として使う想定のため、値は必ず連番にすること
enum class ProjectileVisualID
{
	Default, //既存のtest_Bullet.png相当。後方互換用の初期値
	Alt,     //動作確認用の別画像（仮名。将来武器種名等へ差し替え予定）
};

//【弾で破壊可能型を壊す修正】弾が当てたギミックを見分けるための鍵（原点のマス・レイヤー・depth）
//ギミックには敵のような固有IDが無いため、エディタの「同じもの」の判定（IsSamePlacedKey）と同じ組で見分ける
struct ProjectileGimmickHitKey
{
	int gridX = 0;                            //原点のマスのX
	int gridY = 0;                            //原点のマスのY
	LayerID layerID = LayerID::Layer_Default; //配置レイヤー
	DepthID depthID = DepthID::Depth_Middle;  //配置depth

	//C++20の補足：「= default」の比較演算子は、全メンバを上から順に == で比べる関数を自動で作る
	bool operator==(const ProjectileGimmickHitKey&) const = default;
};

//Projectile（弾）1体分のデータ構造
//ロジックは持たず、純粋なデータの入れ物として設計する
//（TerrainAABB・ComboStepDataと同じく、structでpublicメンバのみのスタイルに統一）
struct Projectile
{
	//現在座標（抽象単位）
	Vector3 pos = { 0.0f, 0.0f, 0.0f };

	//進行方向（正規化済みの単位ベクトル）。第9週-Act1にてbool isFacingRightから置き換え
	//水平右向きなら{1.0f, 0.0f}、水平左向きなら{-1.0f, 0.0f}、隕石の落下なら{0.0f, -1.0f}
	Vector2 direction = { 1.0f, 0.0f };

	//移動タイプ（発射時にProjectileSpawnData::moveTypeの値をそのままコピーする）
	ProjectileMoveType moveType = ProjectileMoveType::Straight;

	//移動速度（抽象単位／秒）
	float speed = 0.0f;

	//射程（抽象単位）。消滅条件の基準値
	float range = 0.0f;

	//これまでに進んだ距離の累積値（射程と比較して消滅判定に使う）
	float traveledDistance = 0.0f;

	//貫通有無（true＝貫通あり、false＝命中で即消滅）
	bool pierce = false;

	//当たり判定サイズ（抽象単位）
	//初期値はCalculateInitialCollider(48, 24)の結果を代入して使う想定
	Vector2 hitboxSize = { 0.0f, 0.0f };

	//所属レイヤーID（発射時に固定）
	LayerID layerID = LayerID::Layer_Default;

	//所属する奥行きレイヤー（発射時に固定）
	DepthID depthID = DepthID::Depth_Middle;

	//奥行き前方向への判定拡張範囲（近接判定のdepthRangeFrontと同じ考え方）
	int depthRangeFront = 0;

	//奥行き後方向への判定拡張範囲（近接判定のdepthRangeBackと同じ考え方）
	int depthRangeBack = 0;

	//仮威力値（実数値はバランス調整フェーズで決定）
	float damage = 0.0f;

	//ヒット済み敵の固有IDを記録するリスト（貫通時の多重ヒット防止用）
	std::vector<uint32_t> hitEnemyIDList;

	//【弾で破壊可能型を壊す修正】当てた破壊可能型ギミックの鍵を記録するリスト（貫通時の多重ヒット防止用。敵と同じ考え方）
	std::vector<ProjectileGimmickHitKey> hitGimmickList;

	//見た目ID（第7週-Act3にて新規追加）。ProjectileManager側が、この値を画像配列の添字として使う
	ProjectileVisualID visualID = ProjectileVisualID::Default;

	//生存フラグ（falseになったらProjectileManager側で除去対象になる）
	bool isAlive = true;

	//所属フラグ（true＝敵が発射した弾、false＝プレイヤーが発射した弾）
	//当たり判定の対象（敵を狙うかプレイヤーを狙うか）を分けるために使う
	bool isEnemyOwned = false;

	//【AL-2 敵基盤1】攻撃の情報の写し（重み・出どころ・ノックバック・撃破吹っ飛び）
	//★発射した瞬間に★段のデータから作ってコピーする（飛んでいる間にAct17で段の値を変えても、発射時の値で当たる）
	//向き（directionX）だけは入れておかず、当たった瞬間に弾の進む向き等から入れる
	HitInfo hitTemplate;
};
