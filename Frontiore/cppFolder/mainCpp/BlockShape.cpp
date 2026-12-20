#include "../../headerFolder/mainHeader/BlockShape.h"

#include "../../headerFolder/System/constantFile.h"
//BLOCK_SHAPE_SQUARE_TOLERANCE・BLOCK_SHAPE_MIN_THICKNESSを使うために必要

#include <algorithm>
//std::min/std::maxを使うために必要

namespace {

	//寄せ位置から、マス内の基準点（アンカー）を求める
	//x：左=0.0f、中央=0.5f、右=1.0f　　y：下=0.0f、中央=0.5f、上=1.0f（共通事項の座標系に合わせる）
	void PivotToAnchor(PivotAnchor pivot, float& outAnchorX, float& outAnchorY) {
		switch (pivot) {
		case PivotAnchor::TopLeft:     outAnchorX = 0.0f; outAnchorY = 1.0f; break;
		case PivotAnchor::Top:         outAnchorX = 0.5f; outAnchorY = 1.0f; break;
		case PivotAnchor::TopRight:    outAnchorX = 1.0f; outAnchorY = 1.0f; break;
		case PivotAnchor::Left:        outAnchorX = 0.0f; outAnchorY = 0.5f; break;
		case PivotAnchor::Center:      outAnchorX = 0.5f; outAnchorY = 0.5f; break;
		case PivotAnchor::Right:       outAnchorX = 1.0f; outAnchorY = 0.5f; break;
		case PivotAnchor::BottomLeft:  outAnchorX = 0.0f; outAnchorY = 0.0f; break;
		case PivotAnchor::Bottom:      outAnchorX = 0.5f; outAnchorY = 0.0f; break;
		case PivotAnchor::BottomRight: outAnchorX = 1.0f; outAnchorY = 0.0f; break;
		default:                       outAnchorX = 0.5f; outAnchorY = 0.0f; break; //不明な値は既定のBottom扱い
		}
	}

	//1つの軸（幅 or 高さ）について、外接矩形を描く矩形の中へ同じ倍率で写した後、
	//1/16マス未満なら中心を保って1/16まで広げる（描く矩形からははみ出さない）
	void ExpandToMinThickness(float& minV, float& maxV, float rectMin, float rectMax) {
		float size = maxV - minV;
		if (size >= BLOCK_SHAPE_MIN_THICKNESS) {
			return; //既に足りているなら何もしない
		}

		float center = (minV + maxV) * 0.5f;
		minV = center - BLOCK_SHAPE_MIN_THICKNESS * 0.5f;
		maxV = center + BLOCK_SHAPE_MIN_THICKNESS * 0.5f;

		//描く矩形からはみ出さないよう、位置だけをずらす（大きさは変えない）
		if (minV < rectMin) {
			float push = rectMin - minV;
			minV += push;
			maxV += push;
		}
		if (maxV > rectMax) {
			float pull = maxV - rectMax;
			minV -= pull;
			maxV -= pull;
		}
	}

} //無名namespace

BlockShape CalcBlockShape(const BlockShapeInput& in) {

	BlockShape shape;

	//========================================
	//1. 描く矩形
	//========================================

	//画像のサイズが分からない（欠損・未使用の枠・内蔵画像）かどうか
	bool sizeUnknown = (in.imageWidth <= 0 || in.imageHeight <= 0);

	//0.97ルール：短い辺÷長い辺が0.97以上なら「正方形」とみなす（最大3%の引き伸ばし）
	//sizeUnknownのときは比較のしようが無いのでfalse扱い（isFullCellの判定はsizeUnknown側で別途trueになる）
	bool treatedAsSquare = false;
	if (!sizeUnknown) {
		float w = static_cast<float>(in.imageWidth);
		float h = static_cast<float>(in.imageHeight);
		float shortEdge = (std::min)(w, h);
		float longEdge = (std::max)(w, h);
		float ratio = shortEdge / longEdge;
		treatedAsSquare = (ratio >= BLOCK_SHAPE_SQUARE_TOLERANCE);
	}

	//1マスいっぱい＝サイズ不明、または0.97ルールで正方形とみなされた場合
	bool isFullCellDraw = sizeUnknown || treatedAsSquare;

	float rectW = 1.0f;
	float rectH = 1.0f;

	if (!isFullCellDraw) {
		//長い辺を1マスに合わせ、比率を保って縮める
		float w = static_cast<float>(in.imageWidth);
		float h = static_cast<float>(in.imageHeight);

		if (w >= h) {
			rectW = 1.0f;
			rectH = h / w;
		}
		else {
			rectH = 1.0f;
			rectW = w / h;
		}

		//短い辺が1/16マス未満なら1/16に切り上げる
		rectW = (std::max)(rectW, BLOCK_SHAPE_MIN_THICKNESS);
		rectH = (std::max)(rectH, BLOCK_SHAPE_MIN_THICKNESS);
	}

	//ピボットの位置（マス内の基準点）を求める
	float anchorX = 0.5f;
	float anchorY = 0.0f;
	PivotToAnchor(in.pivot, anchorX, anchorY);

	//基準点に、矩形側の同じ割合の点（例：Bottom＝矩形の下端中央）を合わせる形で配置する
	float drawMinX = anchorX - anchorX * rectW;
	float drawMinY = anchorY - anchorY * rectH;
	float drawMaxX = drawMinX + rectW;
	float drawMaxY = drawMinY + rectH;

	//微調整量を足す
	drawMinX += in.pivotOffsetX;
	drawMaxX += in.pivotOffsetX;
	drawMinY += in.pivotOffsetY;
	drawMaxY += in.pivotOffsetY;

	//マス（0～1）からはみ出さないよう、位置だけをずらす（大きさは変えない）
	if (drawMinX < 0.0f) { float push = -drawMinX; drawMinX += push; drawMaxX += push; }
	if (drawMaxX > 1.0f) { float pull = drawMaxX - 1.0f; drawMinX -= pull; drawMaxX -= pull; }
	if (drawMinY < 0.0f) { float push = -drawMinY; drawMinY += push; drawMaxY += push; }
	if (drawMaxY > 1.0f) { float pull = drawMaxY - 1.0f; drawMinY -= pull; drawMaxY -= pull; }

	shape.drawMin = MakeFloat2(drawMinX, drawMinY);
	shape.drawMax = MakeFloat2(drawMaxX, drawMaxY);

	//========================================
	//2. 当たり判定
	//========================================

	if (!in.hasOpaqueBounds) {
		//完全に透明→当たり判定なしで確定。厚みの補正はしない
		shape.hasCollider = false;
		shape.colMin = shape.drawMin;
		shape.colMax = shape.drawMin; //幅0の矩形にしておく（未使用の目印）
	}
	else if (sizeUnknown) {
		//外接矩形はあるがサイズが分からない→描く矩形と同じ範囲を当たり判定にする
		shape.hasCollider = true;
		shape.colMin = shape.drawMin;
		shape.colMax = shape.drawMax;
	}
	else {
		shape.hasCollider = true;

		//画像座標（原点は左上・Y下向き、ピクセル単位）を、0～1の画像内割合に直す
		float imgW = static_cast<float>(in.imageWidth);
		float imgH = static_cast<float>(in.imageHeight);

		float boundsU0 = static_cast<float>(in.opaqueMinX) / imgW;
		float boundsU1 = static_cast<float>(in.opaqueMaxX) / imgW;
		//Y軸は画像側が上向き0・下向き増加、マス側が下向き0・上向き増加なので、ここで上下を反転する
		float boundsV0 = 1.0f - (static_cast<float>(in.opaqueMaxY) / imgH); //外接矩形の下端→マス側の低い方
		float boundsV1 = 1.0f - (static_cast<float>(in.opaqueMinY) / imgH); //外接矩形の上端→マス側の高い方

		//外接矩形を、1で決めた描く矩形の中へ同じ倍率で写す（線形補間）
		float rectSpanX = shape.drawMax.x - shape.drawMin.x;
		float rectSpanY = shape.drawMax.y - shape.drawMin.y;

		float colMinX = shape.drawMin.x + boundsU0 * rectSpanX;
		float colMaxX = shape.drawMin.x + boundsU1 * rectSpanX;
		float colMinY = shape.drawMin.y + boundsV0 * rectSpanY;
		float colMaxY = shape.drawMin.y + boundsV1 * rectSpanY;

		//写した結果が1/16マス未満なら、中心を保って1/16まで広げる（描く矩形からははみ出さない）
		ExpandToMinThickness(colMinX, colMaxX, shape.drawMin.x, shape.drawMax.x);
		ExpandToMinThickness(colMinY, colMaxY, shape.drawMin.y, shape.drawMax.y);

		shape.colMin = MakeFloat2(colMinX, colMinY);
		shape.colMax = MakeFloat2(colMaxX, colMaxY);
	}

	//========================================
	//3. 1マスいっぱいか・覆っているか
	//========================================

	shape.isFullCell = isFullCellDraw;
	shape.isOccluder = shape.isFullCell && !in.hasTransparency;
	shape.hasTransparency = in.hasTransparency;

	//========================================
	//疑似3D立方体描画向けの下ごしらえ（M2時点ではまだどこからも参照されない）
	//0.97ルールで「正方形」とみなされた、元は正方形でない画像だけが対象
	//========================================
	if (treatedAsSquare && !sizeUnknown) {
		float w = static_cast<float>(in.imageWidth);
		float h = static_cast<float>(in.imageHeight);
		float longEdge = (std::max)(w, h);
		float shortEdge = (std::min)(w, h);

		//長い辺の中央から、短い辺と同じ長さを切り出す範囲（0～1）
		float cropStart = (longEdge - shortEdge) * 0.5f / longEdge;
		float cropEnd = 1.0f - cropStart;

		if (w >= h) {
			//横長の画像が正方形化された：天面と底面が対象。横方向(U)を切り抜く
			shape.squarePairAxis = SquarePairAxis::TopBottom;
			shape.cropU0 = cropStart;
			shape.cropU1 = cropEnd;
			shape.cropV0 = 0.0f;
			shape.cropV1 = 1.0f;
		}
		else {
			//縦長の画像が正方形化された：左右の側面が対象。縦方向(V)を切り抜く
			shape.squarePairAxis = SquarePairAxis::LeftRight;
			shape.cropU0 = 0.0f;
			shape.cropU1 = 1.0f;
			shape.cropV0 = cropStart;
			shape.cropV1 = cropEnd;
		}
	}

	return shape;
}
