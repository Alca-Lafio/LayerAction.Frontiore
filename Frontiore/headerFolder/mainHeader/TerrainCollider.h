#pragma once
#include <vector>              //std::vectorを使うために必要
#include "../System/Vector.h"  //Vector3を使うために必要
#include "../System/Collision.h" //TerrainAABB, LayerIDを使うために必要
#include "PlayerActor.h"       //PlayerActorを使うために必要

//【AL-1 Act0】ResolveBody() の結果（体1つ分の押し戻し計算の答え）
//C++の関数は戻り値が1つなので、まとめて返したい値を構造体にしている
struct BodyResolveResult
{
	Vector3 pos = { 0.0f, 0.0f, 0.0f };      //補正後の位置
	Vector3 velocity = { 0.0f, 0.0f, 0.0f }; //補正後の速度（ぶつかった軸は0になる）
	bool isGrounded = false;                 //いずれかの地形の上に乗ったか
	bool hitCeiling = false;                 //天井に当たったか
	bool hitWall = false;                    //横の壁に当たったか
};

//地形とプレイヤーのAABB当たり判定・壁ずり補正だけを担当するクラス
//メンバ変数を一切持たない（毎フレーム、引数で渡された情報だけで完結する）ため、
//インスタンス化せずに使えるstatic関数として実装する
class TerrainCollider
{
public:
	//プレイヤーと地形リストを受け取り、X軸→Y軸の順で当たり判定＆補正をまとめて実行する
	//player      : 判定・補正したいプレイヤー（参照渡しで座標・速度・接地フラグを直接書き換える）
	//terrainList : 判定対象の地形データ一覧（第2週時点では仮データ）
	//【AL-1 Act0】中身は ResolveBody() を呼び、結果をプレイヤーへ書き戻すだけになった（外から見た形は変えていない）
	static void Resolve(PlayerActor& player, const std::vector<TerrainAABB>& terrainList);

	//【AL-1 Act0】体1つ分の地形への押し戻し計算（プレイヤーも敵も知らない）
	//pos/velocity/size : 体の中心座標・速度・当たり判定サイズ（書き換えない。中でコピーしてから直す）
	//layerID/depthID   : 体の所属レイヤー・奥行き
	//terrainList       : 判定対象の地形データ一覧
	//戻り値：補正後の位置・速度と、接地・天井・横の壁に当たったか
	//※計算式・判定の順番・GROUND_CHECK_EPSILON の使い方は、切り出す前の Resolve() と一切同じ
	static BodyResolveResult ResolveBody(const Vector3& pos, const Vector3& velocity, const Vector3& size,
		LayerID layerID, DepthID depthID, const std::vector<TerrainAABB>& terrainList);

	//座標・サイズ・所属レイヤーを指定したAABBが、地形リストのいずれかと重なっているかどうかだけを判定する
	//（Resolve()と違い、座標の押し戻し・速度の補正は一切行わない）
	//pos/sizeは判定したい対象（Projectile等）の中心座標・サイズ、layerIDはその対象の所属レイヤー
	//戻り値：1つでも重なる地形があればtrue、無ければfalse
	//【第13週-M3】depthID の引数を追加した
	//奥行きゲートを専用関数へ置き換えるにあたり、depth の情報が必要になったため
	static bool IsOverlappingAny(const Vector3& pos, const Vector3& size, LayerID layerID, DepthID depthID, const std::vector<TerrainAABB>& terrainList);

	//プレイヤーが指定した地形（動く床）の真上に乗っているかどうかを判定する
	//playerPos/playerSize/playerLayerID：プレイヤー側のAABB情報
	//target：判定対象（動く床）のAABB
	//戻り値：真上に乗っていると判定できればtrue
	//【第13週-M3】playerDepthID の引数を追加した
	static bool IsStandingOnTop(const Vector3& playerPos, const Vector3& playerSize, LayerID playerLayerID, DepthID playerDepthID, const TerrainAABB& target);

	//高速移動時の床抜け（トンネリング）を検知するためのSwept AABB判定
	//startPos/endPos : 移動体の、このフレーム開始時点・終了時点の中心座標
	//size            : 移動体のAABBサイズ、layerID：移動体の所属レイヤー
	//terrainList     : 判定対象の地形データ一覧
	//戻り値：検知結果（TerrainSweepHit）。座標補正は行わず、検知のみ行う（第9週-M1時点の仕様）
	//【第13週-M3】depthID の引数を追加した
	//【修正 継ぎ目の巻き戻し】横から当たった地形でも、動き出した時点の足元がその上面とほぼ同じ高さなら当たりにしない（上面がそろった床の継ぎ目を壁と見なさない）
	static TerrainSweepHit SweepAABB(const Vector3& startPos, const Vector3& endPos,
		const Vector3& size, LayerID layerID, DepthID depthID,
		const std::vector<TerrainAABB>& terrainList);


private:
	//.X軸方向の当たり判定＆補正のみを行う
	//static void ResolveAxisX(PlayerActor& player, const std::vector<TerrainAABB>& terrainList);

	//.Y軸方向の当たり判定＆補正のみを行う（接地判定もここで行う）
	//static void ResolveAxisY(PlayerActor& player, const std::vector<TerrainAABB>& terrainList);
};