#include "../../headerFolder/mainHeader/BlockData.h"
#include "../../headerFolder/mainHeader/Editor/GridSystem.h" //GridToWorld()を使うために必要
#include "../../headerFolder/System/Collision.h"

#include "../../headerFolder/mainHeader/PlacementPalette.h" //IsBlockCell()を使うために必要
#include <cmath> //【AL-4 巻き込み】std::abs（一番近いスロットを探す時のZの差）を使うために必要

//配列のデータの場所を算出してくれる関数
//ここのsize_tの理由は「std::vector の部屋番号の型がそもそも size_t だから」なのと、
// 「負数が無い（確実に０以上）」のと「オーバーフローしにくい（約1840京）」の三つの理由から
size_t get_vectorIndex(LayerID ID_layer, DepthID ID_deepth, int x, int y) {
	size_t ret = 0;

	//配列番号 = ( layerID * ( depth_max * ( x_max * y_max ))) + ( depthID * ( x_max * y_max )) + ( y * x_max ) + x
	//配列番号 = ( layerID * L ) + ( depthID * M ) + ( y * x_max ) + x

	//事前用意が必要な塊のサイズ
	size_t layerSize_mini = static_cast<size_t>(STAGE_X_MAX) * static_cast<size_t>(STAGE_Y_MAX); //ミニレイヤーが＝１Depth
	size_t layerSize = layerSize_mini * static_cast<size_t>(DepthID::LastDepth);

	//配列番号 = ( layerID * L ) + ( depthID * M ) + ( y * x_max ) + x
	ret = (static_cast<size_t>(ID_layer) * layerSize) + (static_cast<size_t>(ID_deepth) * layerSize_mini) + (static_cast<size_t>(y) * STAGE_X_MAX) + x;

	return ret;
}

//【第13週-M2】セーブデータv2以前のlayerIDを、v3（並べ替え後）のlayerIDへ変換する
//第13週-M2でLayerID enumを空間順へ並べ替えたため、
//v2以前のセーブデータに記録されている（＝配列位置から逆算される）layerIDは
//旧並びの値になっている。そのまま使うとブロックが別のレイヤーへ移動してしまう。
//旧並び：0=Layer_Default / 1=Layer_Front / 2=Layer_Back
//新並び：0=Layer_Front   / 1=Layer_Default / 2=Layer_Back
int ConvertOldLayerIDToNew(int oldLayerID)
{
	switch (oldLayerID) {
	case 0: return static_cast<int>(LayerID::Layer_Default); //旧0(Default) → 新1
	case 1: return static_cast<int>(LayerID::Layer_Front);   //旧1(Front)   → 新0
	case 2: return static_cast<int>(LayerID::Layer_Back);    //旧2(Back)    → 新2
	default:
		//想定外の値は、安全側に倒してLayer_Defaultにする
		return static_cast<int>(LayerID::Layer_Default);
	}
}

//【第13週-M2】レイヤーとミニレイヤーから、3D空間のZ座標を求める
float SlotToWorldZ(LayerID layerID, DepthID depthID)
{
	//念のため範囲外を弾く（安全側に倒して中層・中間として扱う）
	int safeLayer = static_cast<int>(layerID);
	int safeDepth = static_cast<int>(depthID);

	if (safeLayer < 0 || static_cast<int>(LayerID::LastLayer) <= safeLayer) {
		safeLayer = static_cast<int>(LayerID::Layer_Default);
	}
	if (safeDepth < 0 || static_cast<int>(DepthID::LastDepth) <= safeDepth) {
		safeDepth = static_cast<int>(DepthID::Depth_Middle);
	}

	//グローバルスロット番号を求める
	//get_vectorIndex()のレイヤー・depth部分とまったく同じ形になっている
	const int globalSlot = (safeLayer * static_cast<int>(DepthID::LastDepth)) + safeDepth;

	//1スロットあたりの奥行き幅は GRID_CELL_SIZE（1ブロック分）で固定
	//これにより「このゲームの世界は縦も横も奥行きも同じ1ブロックを単位とした立方格子」
	//という一貫した世界になり、エディタ（1マス＝GRID_CELL_SIZE）とも整合する
	return static_cast<float>(globalSlot) * GRID_CELL_SIZE;
}

//【AL-4 巻き込み】描画Zに一番近いスロットを求める
void FindNearestSlotForWorldZ(float worldZ, LayerID& outLayer, DepthID& outDepth)
{
	//まずは先頭のスロット（手前のレイヤー・一番手前のdepth）を仮の答えにする
	outLayer = static_cast<LayerID>(0);
	outDepth = static_cast<DepthID>(0);
	float nearestDiff = -1.0f; //まだ比べていない印（負の値）

	//全スロット（15個）を調べ、Zの差が最小のものを残す（15個なので毎フレーム調べても軽い）
	for (int layer = 0; layer < static_cast<int>(LayerID::LastLayer); ++layer) {
		for (int depth = 0; depth < static_cast<int>(DepthID::LastDepth); ++depth) {
			const LayerID layerID = static_cast<LayerID>(layer);
			const DepthID depthID = static_cast<DepthID>(depth);
			if (!IsDepthActive(depthID)) continue; //【depth の凍結】使わない depth のスロットには寄せない（巻き込みが途中で途切れないように）
			const float diff = std::abs(SlotToWorldZ(layerID, depthID) - worldZ);

			//より近ければ置き換える（同じ差なら先に見た手前側のまま）
			if (nearestDiff < 0.0f || diff < nearestDiff) {
				nearestDiff = diff;
				outLayer = layerID;
				outDepth = depthID;
			}
		}
	}
}

//【depth の凍結】その depth を今使うか（★スイッチを見るのはここだけ★）
bool IsDepthActive(DepthID depthID)
{
	//if constexpr（C++17）：スイッチは定数なので、使わない側の分かれ道はビルドの時に消える
	if constexpr (DEPTH_FROZEN_TO_MIDDLE) {
		return depthID == DepthID::Depth_Middle;
	}
	else {
		return depthID >= 0 && depthID < DepthID::LastDepth;
	}
}

//【depth の凍結】使う depth に寄せる（凍結中は Middle、凍結していなければそのまま）
DepthID ActiveDepthOf(DepthID depthID)
{
	return IsDepthActive(depthID) ? depthID : DepthID::Depth_Middle;
}

//【第13週-M2】指定したレイヤーを正面から見るためのカメラZを求める
float CalcCameraZForLayer(LayerID layerID)
{
	//そのレイヤーの中心スロット（Depth_Middle）のZ座標を求める
	const float layerCenterZ = SlotToWorldZ(layerID, DepthID::Depth_Middle);

	//カメラはそこから一定距離だけ手前に置く
	//奥＝+Z なので、手前へ動かすにはマイナス方向へずらす
	return layerCenterZ - CAMERA_LAYER_DISTANCE;
}

//ステージのdense array（vecBD_BlockDataList）から、
//当たり判定用のTerrainAABBリストを組み立てる
//
//【第13週-M3】全レイヤー × 全depth を走査するよう変更した
//変更前は Layer_Default × Depth_Middle の1スロットだけに絞っていたが、
//レイヤー移動を実装するにあたり、全15スロット分の地形を判定対象にする必要がある。
//★呼び出しはステージロード時の1回のみ（StageData.cpp:400）★
//毎フレームではないため、15倍走査しても生成コストは問題にならない
std::vector<TerrainAABB> BuildTerrainList(const std::vector<int>& blockDataList, int width, int height,
	const std::array<BlockShape, TERRAIN_SLOT_SHAPE_COUNT>& slotShapes) {

	//戻り値として返す、変換後の地形リスト
	std::vector<TerrainAABB> terrainList;

	//グリッド番号→ワールド座標の変換に使う（デフォルトでマス中央基準に変換してくれる）
	GridSystem gridSystem;

	//全レイヤーを走査する
	for (int layer = 0; layer < static_cast<int>(LayerID::LastLayer); layer++) {

		//全depthを走査する
		for (int depth = 0; depth < static_cast<int>(DepthID::LastDepth); depth++) {

			//このループで扱うレイヤー・depth
			const LayerID nowLayerID = static_cast<LayerID>(layer);
			const DepthID nowDepthID = static_cast<DepthID>(depth);

			//【depth の凍結】使わない depth の地形は作らない（データは残る。当たり判定の一覧に入れないだけ）
			if (!IsDepthActive(nowDepthID)) {
				continue;
			}

			//ステージ全域（X・Y）を走査する
			for (int y = 0; y < height; y++) {
				for (int x = 0; x < width; x++) {

					//このマスの配列上の位置を求める
					size_t vecIndex = get_vectorIndex(nowLayerID, nowDepthID, x, y);

					//念のため、配列の範囲外を指していないかガードしておく
					if (vecIndex >= blockDataList.size()) {
						continue;
					}

					//配置されているテクスチャIDを取得
					int textureID = blockDataList[vecIndex];

					//空白マス（0）は地形として扱わないのでスキップ
					if (textureID == 0) {
						continue;
					}

					//第9週-M4：ブロック以外（ギミックの原点・占有マス）は地形リストに含めない
					//（ギミックの当たり判定は、terrainListWithGimmicksの組み立て側で別途処理される）
					if (!IsBlockCell(textureID)) {
						continue;
					}

					//第11週-M5（M5-12）：マスの値（枠番号）で、枠ごとの形を引く
					//（IsBlockCell()を通った値は1～119なので配列の範囲内だが、念のためガードしておく）
					if (textureID < 0 || TERRAIN_SLOT_SHAPE_COUNT <= textureID) {
						continue;
					}
					const BlockShape& shape = slotShapes[textureID];

					//形に当たり判定が無い（完全に透明な画像）なら、地形は作らない＝通り抜けられる
					if (!shape.hasCollider) {
						continue;
					}

					//グリッド番号からマス中央のワールド座標を求める（ピクセル単位。Y+が上）
					Vector2 worldPos = gridSystem.GridToWorld(x, y);

					//1マス分のTerrainAABBを組み立てる
					TerrainAABB terrain;

					//第11週-M5（M5-12）：当たり判定の矩形（マス内の割合。左=0・右=1、下=0・上=1）を、
					//そのマスのAABB（中心と大きさ。抽象単位＝1マス1.0）へ変える
					//　マスの中心（抽象単位）＝ worldPos / GRID_CELL_SIZE
					//　マスの左下 ＝ 中心 − 0.5、矩形の中心 ＝ 左下 ＋ (colMin+colMax)/2
					//ワールドのY+は上、割合のY=1も上なので、Yの向きはそのまま足せばよい（ステップ7のつまずきやすい点）
					const float cellCenterX = worldPos.x / GRID_CELL_SIZE;
					const float cellCenterY = worldPos.y / GRID_CELL_SIZE;
					const float colCenterX = cellCenterX - 0.5f + (shape.colMin.x + shape.colMax.x) * 0.5f;
					const float colCenterY = cellCenterY - 0.5f + (shape.colMin.y + shape.colMax.y) * 0.5f;

					terrain.pos = MakeFloat3(colCenterX, colCenterY, 0.0f);
					terrain.size = MakeFloat3(shape.colMax.x - shape.colMin.x, shape.colMax.y - shape.colMin.y, 0.0f);

					//★走査中のレイヤー・depthを記録する★
					//これが無いとデフォルト値（Layer_Default / Depth_Middle）のままになり、
					//どのレイヤーに置いたブロックも中層扱いで判定されてしまう
					terrain.layerID = nowLayerID;
					terrain.depthID = nowDepthID;

					//リストに追加
					terrainList.push_back(terrain);
				}
			}
		}
	}

	return terrainList;
}

//【第13週-M3】2つの物体が、奥行き的に干渉しうる関係かを判定する
//
//★実装を BlockData.cpp に置いている理由★
//Collision.cpp が存在せず、既存の BuildTerrainList() も
//「Collision.h で宣言、BlockData.cpp で実装」という形になっているため、
//その作法に揃えている
bool CanInteractInDepth(
	LayerID myLayerID, DepthID myDepthID,
	LayerID targetLayerID, DepthID targetDepthID,
	int allowedDepthRange)
{
	//----------------------------------------
	//レイヤーは完全一致が必須条件
	//----------------------------------------
	//企画書のコアルールにある「レイヤーの壁」を表現している。
	//レイヤー間には物理的な壁があり、レイヤー・スマッシュ／チェイス／スライドという
	//専用アクションでしか越えられない。
	//そのため異なるレイヤー同士は、どれだけ近くても干渉しない
	if (myLayerID != targetLayerID) {
		return false;
	}

	//【depth の凍結】どちらかが使わない depth にいれば干渉しない（凍結していなければ、ここは素通り）
	if (!IsDepthActive(myDepthID) || !IsDepthActive(targetDepthID)) {
		return false;
	}

	//----------------------------------------
	//depthはインデックスの差で判定する
	//----------------------------------------
	//A案（depth完全離散モデル）を採用しているため、
	//depthは常に0〜4の整数として扱う。連続座標同士の重なり計算は行わない。
	//
	//　第5週-Act1のコメントより：
	//　「2.5Dの現状精度では連続座標同士の奥行き重なり計算は事故りやすいため、
	//　　LayerID完全一致を必須条件とした上で、DepthIDのインデックスを使った
	//　　離散enum範囲チェックのみで判定する方式に確定」
	const int myDepth = static_cast<int>(myDepthID);
	const int targetDepth = static_cast<int>(targetDepthID);

	const int depthDiff = std::abs(myDepth - targetDepth);

	//許容範囲内なら干渉する
	return (depthDiff <= allowedDepthRange);
}

//【第13週-M3】攻撃判定用。手前方向と奥方向で許容範囲を別々に指定できる版
bool CanInteractInDepthRange(
	LayerID myLayerID, DepthID myDepthID,
	LayerID targetLayerID, DepthID targetDepthID,
	int depthRangeFront, int depthRangeBack)
{
	//----------------------------------------
	//レイヤーは完全一致が必須条件（対称版と同じ）
	//----------------------------------------
	//企画書のコアルールにある「レイヤーの壁」を表現している。
	//異なるレイヤー同士は、どれだけ近くても干渉しない
	if (myLayerID != targetLayerID) {
		return false;
	}

	//【depth の凍結】どちらかが使わない depth にいれば干渉しない（対称版と同じ）
	if (!IsDepthActive(myDepthID) || !IsDepthActive(targetDepthID)) {
		return false;
	}

	//----------------------------------------
	//depthは前後で別々の範囲を持つ
	//----------------------------------------
	const int myDepth = static_cast<int>(myDepthID);
	const int targetDepth = static_cast<int>(targetDepthID);

	//手前方向（インデックスが小さくなる方向）の下限
	const int minDepth = myDepth - depthRangeFront;

	//奥方向（インデックスが大きくなる方向）の上限
	const int maxDepth = myDepth + depthRangeBack;

	//範囲内なら干渉する
	return (minDepth <= targetDepth && targetDepth <= maxDepth);
}

//【第13週-M3】プレイヤーとの位置関係から、描画スタイルを決定する
LayerDrawStyle DecideLayerDrawStyle(
	LayerID activeLayer, DepthID activeDepth,
	LayerID targetLayer, DepthID targetDepth)
{
	//【depth の凍結】使わない depth の物は描かない（データは残る。凍結していなければ、ここは素通り）
	if (!IsDepthActive(targetDepth)) {
		return Style_Hidden;
	}

	//----------------------------------------
	//グローバルスロット番号を求める
	//----------------------------------------
	//★SlotToWorldZ() と同じ計算式★
	//あちらはZ座標（ピクセル）を返すが、ここでは番号そのものが欲しいため
	//掛け算を省いている。式の形を揃えておくことで、
	//どちらかを変更したときにもう片方も直すべきだと気づける
	const int activeSlot =
		static_cast<int>(activeLayer) * static_cast<int>(DepthID::LastDepth)
		+ static_cast<int>(activeDepth);

	const int targetSlot =
		static_cast<int>(targetLayer) * static_cast<int>(DepthID::LastDepth)
		+ static_cast<int>(targetDepth);

	//----------------------------------------
	//プレイヤーと同じスロット
	//----------------------------------------
	if (targetSlot == activeSlot) {
		return Style_Normal;
	}

	//----------------------------------------
	//プレイヤーより手前
	//----------------------------------------
	//★中身を描かず、輪郭線だけ描く★
	//手前に地形があるとプレイヤーが隠れてしまうため。
	//TERRAIN_DEPTH_RANGE = 0 のため、手前のブロックには乗れない。
	//乗れないものが視界を塞ぐのは理不尽であり、
	//「そこに何があるか分かればいい」補助表示に留める
	if (targetSlot < activeSlot) {
		return Style_OutlineOnly;
	}

	//----------------------------------------
	//プレイヤーより奥
	//----------------------------------------
	//通常描画するが、レイヤーが違えば CalcLayerFadeRate で暗くなる
	return Style_Normal;
}

//【第17週-追加】DecideLayerDrawStyle() の結果を、不透明の物用に読み替える
LayerDrawStyle ToOpaqueDrawStyle(LayerDrawStyle style, bool isSeeThroughActive)
{
	//手前（線だけ）で、かつこのフレームでシースルーを使う時だけ、シースルーに読み替える
	if (style == Style_OutlineOnly && isSeeThroughActive) {
		return Style_SeeThrough;
	}

	//それ以外（通常・隠す・シースルーを使わない時の線だけ）は、そのまま返す
	return style;
}

//【第13週-M3】プレイヤーとの距離から、色の減衰率を求める
float CalcLayerFadeRate(LayerID activeLayer, LayerID targetLayer)
{
	const int activeIndex = static_cast<int>(activeLayer);
	const int targetIndex = static_cast<int>(targetLayer);

	//アクティブおよび手前のレイヤーは減衰しない
	if (targetIndex <= activeIndex) {
		return 1.0f;
	}

	//何段奥にあるか
	const int stepCount = targetIndex - activeIndex;

	if (stepCount == 1) {
		return LAYER_FADE_1_STEP;
	}

	//2段以上奥
	return LAYER_FADE_2_STEP;
}
