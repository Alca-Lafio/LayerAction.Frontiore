#pragma once
#include <cstdint> //uint8_tを使うために必要
#include "../System/Vector.h" //【AL-2 敵基盤1】Vector4_ColorCode（editorColor）を使うために必要（標準ライブラリしか読まないので、Windows.hを巻き込まない）

//【AL-1 Act0】敵の種類の番号
//★番号は必ず明示し、一度決めたら変えない・消した番号は再利用しない★
//（敵基盤3bでステージの保存データにこの番号を書くため、今から守っておく）
enum class EnemyTypeID : uint8_t
{
	Default = 0, //今いる敵は全てこの種類として動く

	Count,       //種類の数を表す番兵（配列の大きさ・範囲チェックに使う。保存には使わない）
};

//【AL-2 敵基盤2】移動タイプ
//※番号は保存しないので明示しない。Act17にも登録しない（列挙型は登録しない共通ルール）
//※パターン移動型などは、ここに値を足せば足せる形（今は作らない）
enum class EnemyMoveType : uint8_t
{
	Stationary, //据え置き型：自分から横に動かない
	Chaser,     //追跡型：発見距離内のプレイヤーへ横に歩いて近づく
};

//【AL-2 敵基盤2】追跡型のレイヤーの追い方
//※番号は保存しないので明示しない。Act17にも登録しない
enum class EnemyLayerTracking : uint8_t
{
	SameLayerOnly, //プレイヤーと同じレイヤーにいる時だけ追う（depthは見ない）
	AnyLayer,      //レイヤーに関係なく、X座標を追う
};

//【AL-1 Act0】敵1種類分の定義
//今まで EnemyActor に直書きされていた攻撃の定数を移したもの
//※既定値はメンバ初期化子に書く（移す前の定数の値そのまま＝挙動は変わらない）
struct EnemyTypeDefinition
{
	//攻撃する距離（マス）。この水平距離以内にプレイヤーが入ったら攻撃する
	//移す元：EnemyActor::ATTACK_RANGE
	float attackRange = 6.0f;

	//攻撃の間隔（秒）。1回攻撃したら、次に攻撃できるまでの時間
	//移す元：EnemyActor::ATTACK_COOLDOWN_SECONDS
	float attackCooldownSeconds = 2.0f;

	//弾の速さ（マス/秒）。発射の瞬間に弾へコピーする
	//移す元：EnemyActor::ATTACK_PROJECTILE_SPEED
	float attackProjectileSpeed = 10.0f;

	//弾の射程（マス）。発射の瞬間に弾へコピーする
	//移す元：EnemyActor::ATTACK_PROJECTILE_RANGE
	float attackProjectileRange = 20.0f;

	//弾の威力。発射の瞬間に弾へコピーする
	//移す元：EnemyActor::ATTACK_PROJECTILE_DAMAGE
	float attackProjectileDamage = 10.0f;

	//===== 【AL-2 敵基盤1】耐久・被弾 =====
	//必要カウント（回）。被弾の重みの合計がこの値「以上」になったら撃破
	//0以下の時は、使う瞬間に1として扱う（ログはその敵が最初に被弾した時に1回）
	int requiredHitCount = 1;

	//スマッシュで吹っ飛ぶか（使うのは10A1。今は登録だけ）
	bool canBeLaunchedBySmash = true;

	//ノックバックするか。falseなら、生き残る被弾では状態を変えない（光るだけ）
	bool canBeKnockedBack = true;

	//表示名（エディタ・窓で使う）。文字列リテラルはプログラム終了まで残るので、ポインタで持ってよい
	const char* displayName = "標準";

	//エディタ・デバッグ描画での色（RGBA 0〜255）。既定は今までの敵Aの紫
	Vector4_ColorCode editorColor = { 150, 60, 200, 150 };

	//===== 【AL-2 敵基盤2】移動 =====
	//移動タイプ。既定は据え置き型（今までと同じく、自分から動かない）
	EnemyMoveType moveType = EnemyMoveType::Stationary;

	//移動速度（マス/秒）。追跡型が歩く速さ
	float moveSpeed = 2.0f;

	//発見距離（マス）。プレイヤーとの「X座標の差」がこれ以内なら追う
	float detectRange = 8.0f;

	//レイヤーの追い方（追跡型のみ使う）
	EnemyLayerTracking layerTracking = EnemyLayerTracking::SameLayerOnly;

	//当たり判定のサイズ（マス）。EnemyActor はこれを使う瞬間に読む（敵ごとには持たない）
	//既定は今までの直書きの値（0.4マス四方）
	Vector2 collisionSize = { 0.4f, 0.4f };
};

//番号から敵の種類の定義を取り出す
//範囲外の番号なら Default の定義を返してログを出す（参照先が空の状態を作らない）
//実体は RootGameData::enemyTypeDefinitions（定義は RootGameData.cpp）
const EnemyTypeDefinition& GetEnemyTypeDefinition(EnemyTypeID id);
