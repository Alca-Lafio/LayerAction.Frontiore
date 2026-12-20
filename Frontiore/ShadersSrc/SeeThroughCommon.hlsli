//--------------------------------------------------------------------------------------
// シースルーの共通ファイル（第17週-追加）
//--------------------------------------------------------------------------------------
// 手前のスロットの不透明な物（地形ブロック・地形として当たるギミック）に、
// 画面上のプレイヤーの周りの円の「穴」を開けるための共通の部品
//
// ここに置くもの
//   1. 穴の定数バッファ（register(b1)）
//      ★C++ の SeeThroughParams（Renderer.h）と同じ並び。片方を変えたら両方直すこと★
//   2. 縁のディザ（網目状の間引き）に使う 4×4 のベイヤー行列
//   3. 穴の判定の共通関数 IsInSeeThroughHole()
//
// ★穴の判定はこの関数1つだけ★
//   殻・本体（穴の外だけ描く）と、12辺ライン（穴の中だけ描く）は、同じ関数の結果を
//   裏返して使う。こうすると縁のディザまで含めて
//   「本体のある所には線がない／線のある所には本体がない」がぴったり噛み合う
//
// 使うシェーダー：PixelShader_SeeThroughOutside.hlsl
//                 PixelShader_SeeThroughOutsideAlphaTest.hlsl
//                 PixelShader_SeeThroughInside.hlsl
// ※このファイルは単体ではコンパイルしない（プロジェクトでは「ビルドに含めない」）

// 二重に読み込まれても定義がぶつからないようにする（C++ のインクルードガードと同じ）
#ifndef SEE_THROUGH_COMMON_HLSLI
#define SEE_THROUGH_COMMON_HLSLI

// 穴の定数バッファ（b0 は既存の ConstBuffer が使っているので b1 に差す）
// 合計16バイト（float4 1つ分）
cbuffer SeeThroughBuffer : register(b1)
{
    float2 seeThroughCenter;    // 穴の中心（画面のピクセル。左上が(0,0)、右・下が＋）
    float  seeThroughRadius;    // 穴の半径（ピクセル。0以下なら穴なし）
    float  seeThroughEdgeWidth; // 縁のディザの帯の幅（ピクセル。0なら縁はくっきり）
};

// 4×4 のベイヤー行列のしきい値（並び 0?15 に 0.5 を足して 16 で割った値）
// 隣り合うピクセルのしきい値がなるべく離れるように並んでいるので、間引いた所が網目状になる
//    0  8  2 10
//   12  4 14  6
//    3 11  1  9
//   15  7 13  5
static const float SEE_THROUGH_BAYER_4X4[16] =
{
     0.5 / 16.0,  8.5 / 16.0,  2.5 / 16.0, 10.5 / 16.0,
    12.5 / 16.0,  4.5 / 16.0, 14.5 / 16.0,  6.5 / 16.0,
     3.5 / 16.0, 11.5 / 16.0,  1.5 / 16.0,  9.5 / 16.0,
    15.5 / 16.0,  7.5 / 16.0, 13.5 / 16.0,  5.5 / 16.0,
};

// このピクセルが穴の中かを返す
// pixelPos : SV_POSITION.xy（画面のピクセル位置。ピクセルの中心なので 0.5 刻み）
// 戻り値   : true＝穴の中（殻・本体は捨てる／線は描く）
bool IsInSeeThroughHole(float2 pixelPos)
{
    // 1. 半径が0以下なら穴は無い
    if (seeThroughRadius <= 0.0)
    {
        return false;
    }

    // 2. 穴の中心からの距離（ピクセル）
    float d = distance(pixelPos, seeThroughCenter);

    // 3. 縁の帯の幅（0?半径に収める）
    float edge = clamp(seeThroughEdgeWidth, 0.0, seeThroughRadius);

    // 4. 半径より外なら穴の外
    if (d >= seeThroughRadius)
    {
        return false;
    }

    // 5. 縁の帯より内側なら、必ず穴の中
    //    ★縁の幅が0の時は inner＝半径なので、半径より内側は全部ここで決まる（6の割り算に来ない）★
    float inner = seeThroughRadius - edge;
    if (d < inner)
    {
        return true;
    }

    // 6. 縁の帯の中：帯の中の位置 t（内側0 → 外側1）と、ピクセルごとのしきい値を比べる
    //    中心寄り（tが小さい）ほど多く抜け、外側ほど残る
    float t = (d - inner) / edge;
    // int にしておく（古いシェーダーモデルでも通る書き方。pixelPos は画面の中なので必ず0以上＝結果は uint と同じ）
    int2 cell = int2(pixelPos) % 4;                          // 4×4 のどのマスか
    float threshold = SEE_THROUGH_BAYER_4X4[cell.y * 4 + cell.x]; // そのマスのしきい値
    return t < threshold;
}

#endif // SEE_THROUGH_COMMON_HLSLI
