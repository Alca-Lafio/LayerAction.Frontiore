#pragma once

//このファイルが担当するもの（第11週-M2。共通事項4）：
//・PivotAnchor（画像をマスのどこへ寄せるか。9か所）
//・SquarePairAxis（正方形になって歪む1対の面がどちらか。疑似3D立方体描画向けの下ごしらえ）
//・BlockShapeInput／BlockShape（CalcBlockShape()の入力・出力）
//・CalcBlockShape()（ブロックの形を求める、たった1つの共通関数）
//
//ピラー③（エディタとアクションの直結）の核：
//エディタの表示・インゲームの描画・当たり判定の3か所は、必ずこの関数1つを通す（不28）。
//1か所でも別の計算をすると「エディタでは半ブロックなのにインゲームでは1マスの判定」のような
//食い違いが起きるため、この関数の中身以外で同種の計算を書かないこと。
//
//M2時点の注意：呼び出し側（PaletteAssetTable::BuildFrameInfo等）は、外接矩形・透過・ピボットの
//マネージャーをまだ持っていない。既定値（画像全体を不透明・透過なし・足元寄せ）を入れて呼ぶこと。
//M4で「入れる値を本物にする」だけで済むよう、入力の形は最初から全項目を持たせてある。

#include "../System/Vector.h"
//Vector2を使うために必要

//画像をマスのどこへ寄せるか（9か所。既定はBottom＝足元・左右中央）
enum class PivotAnchor : int32_t {
	TopLeft, Top, TopRight,
	Left, Center, Right,
	BottomLeft, Bottom, BottomRight,
};

//正方形になって歪む1対の面（0.97ルールで「正方形」とみなされた、元は正方形でない画像向け）
//疑似3D立方体描画（cls_TerrainCube等）が、天面/底面または左右の側面に貼るとき、
//画像のどちらの辺を余らせて切り抜くべきかを示す。M2時点ではまだどこからも参照されない
enum class SquarePairAxis : int32_t {
	None,       //歪みの対象なし（もともと正方形、またはサイズ不明）
	TopBottom,  //横長の画像が正方形化された：天面と底面が対象
	LeftRight,  //縦長の画像が正方形化された：左右の側面が対象
};

//CalcBlockShape()への入力（共通事項4.1）
//M2時点でマネージャーに無い項目（外接矩形・透過・ピボット）は、既定値のまま呼んでよい
struct BlockShapeInput {

	//画像のピクセル数。分からない（欠損・未使用の枠・内蔵画像）ときは-1のままにする→1マスいっぱい扱い
	int imageWidth = -1;
	int imageHeight = -1;

	//外接矩形があるか（完全に透明ならfalse）。M2では常にtrue（画像全体を不透明として扱う）
	bool hasOpaqueBounds = true;

	//外接矩形（ピクセル座標、原点は画像の左上・Y下向き）。既定は画像全体
	//M2ではimageWidth/imageHeightと同じ範囲（0,0)~(imageWidth,imageHeight)を渡すこと
	int opaqueMinX = 0;
	int opaqueMinY = 0;
	int opaqueMaxX = 0;
	int opaqueMaxY = 0;

	//透過を含むか。M2では常にfalse（M4で外接矩形とあわせて本物の値にする）
	bool hasTransparency = false;

	//寄せ位置（9か所。既定は足元）
	PivotAnchor pivot = PivotAnchor::Bottom;

	//微調整量（マスに対する割合。既定は0）
	float pivotOffsetX = 0.0f;
	float pivotOffsetY = 0.0f;
};

//CalcBlockShape()の出力（共通事項4.2）
//座標はすべて「マス内の割合」（左=0・右=1、下=0・上=1）。画面・ワールドへの変換は描画側で行う
struct BlockShape {

	//描く矩形
	Vector2 drawMin = MakeFloat2(0.0f, 0.0f);
	Vector2 drawMax = MakeFloat2(1.0f, 1.0f);

	//当たり判定があるか、あるならその矩形
	bool hasCollider = true;
	Vector2 colMin = MakeFloat2(0.0f, 0.0f);
	Vector2 colMax = MakeFloat2(1.0f, 1.0f);

	//描く矩形が1マスいっぱいか
	bool isFullCell = true;

	//隣のブロックを「覆っている」と数えるか（＝1マスいっぱい　かつ　透過を含まない）
	bool isOccluder = true;

	//透過を含むか（殻を描くかどうかの判断に使う。M4以降で意味を持つ）
	bool hasTransparency = false;

	//正方形になって歪む1対の面（無ければNone）
	SquarePairAxis squarePairAxis = SquarePairAxis::None;

	//その1対の面に貼るときの切り抜きUV（squarePairAxisがNoneのときは意味を持たない）
	float cropU0 = 0.0f;
	float cropU1 = 1.0f;
	float cropV0 = 0.0f;
	float cropV1 = 1.0f;
};

//ブロックの形を求める、たった1つの共通関数（共通事項4.3の計算順序を厳守すること）
//1.描く矩形 → 2.当たり判定 → 3.1マスいっぱいか・覆っているか、の順で計算する
BlockShape CalcBlockShape(const BlockShapeInput& in);
