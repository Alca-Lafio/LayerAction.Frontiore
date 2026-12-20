#pragma once
#include <vector>      //std::vectorを使うために必要
#include <cstddef>     //size_tを使うために必要
#include <utility>     //std::moveを使うために必要
#include "BlockData.h" //LayerID・DepthID・get_vectorIndex()・STAGE_X_MAX・STAGE_Y_MAXを使うために必要

//【AL-2 敵基盤3a】配置オブジェクト（ギミック・敵など、マスに印を書いて一覧で持つ物）の共通の道具
//★データは種類ごとに別、エディタの操作だけ共通化する★
//（StageGimmickData 等の構造体そのものは変えない。バイナリ保存の形が変わってしまうため）
//
//新しい種類を足す時は、種類ごとに次の3つの関数（オーバーロード）を用意するだけで、
//このファイルのテンプレートとエディタの共通の操作がそのまま使える
//  ・PlacementFootprint GetFootprint(const 種類&)  … 占有範囲
//  ・int GetPaletteValue(const 種類&)              … 原点のマスに書く枠番号（120〜127）
//  ・void OffsetPlacement(種類&, int dx, int dy)    … 原点をずらす（移動で使う）
//C++の補足：関数オーバーロード＝同じ名前で引数の型が違う関数を複数作れる。渡した物の型に合わせて自動で選ばれる

//配置オブジェクト1つの占有範囲（原点のマス・レイヤー・depth・幅・高さ）
struct PlacementFootprint
{
	int gridX = 0;                            //原点のマスのX
	int gridY = 0;                            //原点のマスのY
	LayerID layerID = LayerID::Layer_Default; //配置レイヤー
	DepthID depthID = DepthID::Depth_Middle;  //配置depth
	int width = 1;                            //横のマス数
	int height = 1;                           //縦のマス数
};

//マスの印のうち、配置オブジェクトの原点に使う枠番号の範囲（120〜127）
//120〜123：ギミック、124：敵（敵基盤3b）、125：スタート（第15週-M0）、126：チェックポイント（予約）、127：ゴール（第15週-M0）
//※125・127（マーカー）はパレット上の番号で、マスには書かない（ステージ設定のデータだけが正）
inline constexpr int PLACED_OBJECT_PALETTE_MIN = 120;
inline constexpr int PLACED_OBJECT_PALETTE_MAX = 127;

//配置オブジェクトの原点の枠番号（120〜127）かどうか
//（占有マスの印 -1 は含まない。-1 も配置物として扱いたい所では、呼ぶ側で value == -1 も見る）
inline bool IsPlacedObjectPaletteValue(int paletteValue) {
	return (PLACED_OBJECT_PALETTE_MIN <= paletteValue) && (paletteValue <= PLACED_OBJECT_PALETTE_MAX);
}

//1回の操作で足された物・消された物の写しの一覧（Undoの記録に使う。中身は今までの GimmickUndoExtra と同じ）
//C++の補足：template <typename T> struct は「クラステンプレート」。型を問わない構造体を1つの書き方で作れる
template <typename T>
struct PlacedObjectChanges
{
	std::vector<T> added;   //この操作で足された物（インスタンスの丸ごとの値）
	std::vector<T> removed; //この操作で消された物（同上）

	//足した物も消した物も無いか
	bool IsEmpty() const { return added.empty() && removed.empty(); }
};

//ロード時の印の付け直しのうち、1種類分の「一覧の順に置く」手順
//（手順の①「全ての配置物の印を0にする」は、呼ぶ側が先に全種類まとめて行う）
//  ・占有範囲がステージの配列の外にはみ出す、または占有範囲に既に置いた配置物の印があれば、その物は捨てる（一覧から取り除く）
//  ・占有範囲にブロック（1〜119）があれば、印で上書きする
//outDroppedCount・outOverwrittenBlockCount：捨てた件数・上書きしたブロックのマス数を「足し込む」（呼ぶ側が0で始める）
//戻り値：実際に置いた件数
//※中身は今までの RebuildGimmickMarkers() の手順2と同じ（ギミックの項目を GetFootprint() に置き換えただけ）
//※テンプレートは使う所で型が決まって作られるので、中身までヘッダーに書く
template <typename T>
int PlacePlacedObjectMarkers(std::vector<int>& blockData, std::vector<T>& list,
	int& outDroppedCount, int& outOverwrittenBlockCount) {

	//捨てる物があるため、残すものだけを新しい一覧へ積み直す（走査中のvectorからeraseしない）
	std::vector<T> kept;
	kept.reserve(list.size());

	int placedCount = 0;

	for (const T& obj : list) {

		//種類ごとの占有範囲（ここだけが種類によって違う）
		const PlacementFootprint fp = GetFootprint(obj);

		//大きさが0以下・レイヤーやdepthが範囲外・占有範囲がステージの配列の外にはみ出すものは捨てる
		const bool isLayerValid = (0 <= static_cast<int>(fp.layerID)) && (static_cast<int>(fp.layerID) < static_cast<int>(LayerID::LastLayer));
		const bool isDepthValid = (0 <= static_cast<int>(fp.depthID)) && (static_cast<int>(fp.depthID) < static_cast<int>(DepthID::LastDepth));
		const bool isSizeValid = (fp.width >= 1) && (fp.height >= 1);
		const bool isRangeValid =
			(0 <= fp.gridX) && (fp.gridX + fp.width <= STAGE_X_MAX) &&
			(0 <= fp.gridY) && (fp.gridY + fp.height <= STAGE_Y_MAX);

		if (!isLayerValid || !isDepthValid || !isSizeValid || !isRangeValid) {
			outDroppedCount++;
			continue;
		}

		//占有範囲に、この処理で既に置いた配置物の印があるかを先に調べる（1マスでもあれば捨てる）
		bool overlapsPlaced = false;
		int blockCellsInRange = 0;

		for (int y = fp.gridY; y < fp.gridY + fp.height && !overlapsPlaced; ++y) {
			for (int x = fp.gridX; x < fp.gridX + fp.width; ++x) {

				const size_t vecID = get_vectorIndex(fp.layerID, fp.depthID, x, y);
				if (vecID >= blockData.size()) {
					overlapsPlaced = true; //配列の外＝置けない（範囲の判定で弾いているはずだが保険）
					break;
				}

				const int value = blockData[vecID];
				if (value == -1 || IsPlacedObjectPaletteValue(value)) {
					overlapsPlaced = true;
					break;
				}
				if (value != 0) {
					blockCellsInRange++; //ブロック（1～119）や、掃除前の想定外の値が入っているマス
				}
			}
		}

		if (overlapsPlaced) {
			outDroppedCount++;
			continue;
		}

		//置く：原点に枠番号、それ以外の占有マスに-1を書く（ブロックがあれば印で上書き）
		const int paletteValue = GetPaletteValue(obj);

		for (int y = fp.gridY; y < fp.gridY + fp.height; ++y) {
			for (int x = fp.gridX; x < fp.gridX + fp.width; ++x) {
				const size_t vecID = get_vectorIndex(fp.layerID, fp.depthID, x, y);
				const bool isOrigin = (x == fp.gridX) && (y == fp.gridY);
				blockData[vecID] = isOrigin ? paletteValue : -1;
			}
		}

		outOverwrittenBlockCount += blockCellsInRange;
		kept.push_back(obj);
		placedCount++;
	}

	//残したものだけを一覧に戻す（std::moveで写さずに引き渡す）
	list = std::move(kept);

	return placedCount;
}
