//--------------------------------------------------------------------------------------
// 地形専用のアルファテスト用ピクセルシェーダー（第11週-M5。M5-2・不22・不51）
//--------------------------------------------------------------------------------------
// 既存のPixelShader.hlslを写し、次の2点だけを変えたもの
//   1. テクスチャのαが しきい値 未満のピクセルは捨てる（discard）
//      → 透明な部分は深度バッファにも書かれないので、奥のブロック・背景がそのまま見える
//   2. 通過したピクセルのαは、テクスチャのαを使わず頂点色のαで出す
//      → 半透明の縁が「描く順番」で混ざってまだらになるのを防ぎ、縁をくっきり出す
//
// ★しきい値は C++ 側の定数 ALPHA_TEST_THRESHOLD（constantFile.h、0.5f）と同じ値★
//   シェーダーとC++は定数を共有できないため、ここに同じ値を直接書いている。
//   片方を変えるときは必ずもう片方も同じ値にすること
//   （外接矩形の算出（Texture.cpp、α>=128）ともこの値で揃えてある）
//
// 使うのは、インゲームの地形の本体（cls_TerrainCube）を描く間だけ。
// 殻・輪郭線・UI・背景は既定のPixelShaderのまま
//
// 【課題】落ち影：最後に影の濃さを掛ける（影が切の時は 1.0 なので、今までと同じ色）

#include "ShadowCommon.hlsli"

// ピクセルの情報の構造体（受け取り用）。既存のピクセルシェーダーと同じ入力
struct PS_IN
{
    float4 pos : SV_POSITION; // ピクセルの画面上の座標
    float4 col : COLOR0;      // 頂点色（定数バッファの色と掛け合わさった後の値）
    float2 tex : TEXCOORD;    // UV座標
    float4 lightPos : TEXCOORD1; // 【課題】落ち影：光のカメラから見た位置
};

Texture2D myTexture : register(t0);     // 貼るテクスチャ
SamplerState mySampler : register(s0);  // サンプラー（最近傍補間）

// アルファテストのしきい値（C++側の ALPHA_TEST_THRESHOLD = 0.5f と同じ値）
static const float ALPHA_TEST_THRESHOLD = 0.5f;

// ピクセルシェーダーのエントリポイント
float4 main(PS_IN input) : SV_Target
{
    // テクスチャから色を取る
    float4 texColor = myTexture.Sample(mySampler, input.tex);

    // αがしきい値未満なら、このピクセルは描かない（深度も書かない）
    if (texColor.a < ALPHA_TEST_THRESHOLD)
    {
        discard;
    }

    // 色（RGB）はテクスチャ×頂点色。αは頂点色のαだけを使う（テクスチャのαは使わない）
    float4 color;
    color.rgb = texColor.rgb * input.col.rgb;
    color.a = input.col.a;

    // 【課題】落ち影：影の中なら暗くする（地形ブロックが影を受ける）
    color.rgb *= CalcShadowFactor(input.lightPos);

    return color;
}
