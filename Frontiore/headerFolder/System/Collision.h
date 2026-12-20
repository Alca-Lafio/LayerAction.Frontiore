#pragma once
#include "Vector.h" //Vector3を使うために必要
#include <cstdint>  //uint8_tを使うために必要
#include <array>    //std::array（枠ごとの形の配列。第11週-M5）を使うために必要

#include "../mainHeader/BlockData.h"
#include "../mainHeader/BlockShape.h" //BlockShape（枠ごとの形。第11週-M5）を使うために必要

//このヘッダーは【第2週-M4】時点での「仮」の地形当たり判定用データを定義する場所
//【第4週-M1】で正式なBlockData構造体（textureID, gridX, gridY, layerID）が実装された際は、
//このTerrainAABB構造体を差し替えるか、BlockData側から変換して使う想定

//地形・キャラクターが所属するレイヤーを表すenum
//は、BlockData.hの方にある


//地形1ブロック分の「仮」当たり判定データ
//座標は中心基準（cls_Objectの頂点データが中心原点なのに合わせてある）
struct TerrainAABB
{
	Vector3 pos = {};                            //ブロックの中心座標（抽象単位）
	Vector3 size = {};                           //ブロックの幅・高さ（抽象単位）

	//所属レイヤー
	//※第13週-M3で全レイヤー対応になったため、コメントを更新
	LayerID layerID = LayerID::Layer_Default;
	//所属ミニレイヤー（depth）
	//【第13週-M3】追加。判定ルール「レイヤー完全一致＋depth差±1」を
	//実装するには、地形側もdepthを持つ必要があるため
	//★ゼロ初期化に頼らず、明示的に Depth_Middle を指定すること★
	DepthID depthID = DepthID::Depth_Middle;
};

//高速移動時の床抜け（トンネリング）検知用の判定結果データ
//TerrainAABBと同じく、ロジックを持たない「純粋なデータの入れ物」
struct TerrainSweepHit
{
	bool hit = false;                          //衝突を検知したかどうか
	float t = 1.0f;                            //0.0〜1.0。今回の移動のうち何割進んだ地点で衝突したか（0.0=始点、1.0=終点ギリギリ）
	Vector3 normal = { 0.0f, 0.0f, 0.0f };     //衝突面の法線（床なら(0,1,0)、天井なら(0,-1,0)、壁なら(±1,0,0)）
	int hitTerrainIndex = -1;                  //衝突した地形の、terrainList内でのインデックス（未衝突時は-1）
};


//枠ごとの形の配列の大きさ（対応表と同じ128枠。PaletteAssetTable.hのPALETTE_SLOT_ARRAY_SIZEと同じ値）
//（Collision.hからPaletteAssetTable.hをincludeすると依存が広がるため、ここでは値だけを持つ。片方を変えたら両方直すこと）
constexpr int TERRAIN_SLOT_SHAPE_COUNT = 128;

//ステージのdense array（vecBD_BlockDataList）から、
//地形当たり判定用のTerrainAABBリストを作る関数
//【第13週-M3】全レイヤー×全depthを対象にする
//【第11週-M5（M5-12）】枠ごとの形（slotShapes）を受け取る。マスの値（枠番号）で形を引き、
//　形のhasColliderが偽なら作らず、真なら当たり判定の矩形（colMin～colMax）をそのマスのAABBにする
//　（ピラー③：描かれている部分がそのまま当たり所になる。形はCalcBlockShape()で求めたものを渡すこと。不28）
std::vector<TerrainAABB> BuildTerrainList(const std::vector<int>& blockDataList, int width, int height,
	const std::array<BlockShape, TERRAIN_SLOT_SHAPE_COUNT>& slotShapes);

//【第13週-M3】2つの物体が、奥行き的に干渉しうる関係かを判定する
//★すべての判定処理は、必ずこの関数を経由すること★
//各所に条件式を直接書かないこと。
//現在の判定ルール（A案：depth完全離散モデル）
//　・レイヤーは完全一致が必須条件
//　・depthは、インデックスの差が allowedDepthRange 以内なら干渉する
//将来フリービルドモードで depth を連続モデル（B案）へ移行したくなった場合、
//この関数1本の中身を差し替えるだけで済む。
//散らばった条件式を全部書き換える必要が無く、TerrainCollider にも
//攻撃判定にも指一本触れずに拡張できる（ピラー④）。
//allowedDepthRange：許容するdepthインデックスの差
//　・地形・ギミック判定は 1（追記メモ40行目の「前後1まで」に対応）
//　・攻撃判定は ComboStepData の depthRangeFront / depthRangeBack を渡す
bool CanInteractInDepth(
	LayerID myLayerID, DepthID myDepthID,
	LayerID targetLayerID, DepthID targetDepthID,
	int allowedDepthRange);

//【第13週-M3】攻撃判定用。手前方向と奥方向で許容範囲を別々に指定できる版
//★なぜ対称版と分けるのか★
//ComboStepData の depthRangeFront / depthRangeBack は段ごとに個別設定でき、
//前後で非対称な範囲になりうるため（第5週-Act1で確定した仕様）。
//　例：depthRangeFront = 1, depthRangeBack = 2
//　　→ 手前に1段、奥に2段まで届く（左右非対称）
//対称版（CanInteractInDepth）は std::abs で差を見るため、
//この非対称な範囲を表現できない。
//PlayerActor.cpp:410 の既存コメントより：
//　「depthRangeFrontは『手前』＝インデックスが小さくなる方向、
//　　depthRangeBackは『奥』＝インデックスが大きくなる方向」
bool CanInteractInDepthRange(
	LayerID myLayerID, DepthID myDepthID,
	LayerID targetLayerID, DepthID targetDepthID,
	int depthRangeFront, int depthRangeBack);