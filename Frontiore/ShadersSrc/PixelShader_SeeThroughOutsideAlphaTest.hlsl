//--------------------------------------------------------------------------------------
// シースルー：穴の「外」だけ描く＋アルファテストのピクセルシェーダー（第17週-追加）
//--------------------------------------------------------------------------------------
// 使う所：シースルーの地形ブロックの本体（cls_TerrainCube）
// 中身は既存の PixelShader_AlphaTest.hlsl と同じ。違いは、最初に穴の中のピクセルを捨てることだけ
//   1. 穴の中なら捨てる（discard）
//   2. テクスチャのαがしきい値未満なら捨てる（透明な部分から奥が見える）
//   3. 色はテクスチャ×頂点色、αは頂点色のαだけを使う（テクスチャのαは使わない）
//
// ★しきい値は C++ の ALPHA_TEST_THRESHOLD（constantFile.h、0.5f）・PixelShader_AlphaTest.hlsl と同じ値★
//   シェーダーとC++は定数を共有できないため、ここにも同じ値を直接書いている。
//   どれかを変えるときは必ず全部を同じ値にすること
//
// 【課題】落ち影：最後に影の濃さを掛ける（影が切の時は 1.0 なので、今までと同じ色）

#include "SeeThroughCommon.hlsli"
#include "ShadowCommon.hlsli"

// ピクセルの情報の構造体（受け取り用）。既存のピクセルシェーダーと同じ並び
struct PS_IN
{
    float4 pos : SV_POSITION; // ピクセルの画面上の座標（穴の判定に使う）
    float4 col : COLOR0;      // 頂点色（定数バッファの色と掛け合わせた後の値）
    float2 tex : TEXCOORD;    // UV座標
    float4 lightPos : TEXCOORD1; // 【課題】落ち影：光のカメラから見た位置
};

Texture2D myTexture : register(t0);     // 貼るテクスチャ
SamplerState mySampler : register(s0);  // サンプラー

// アルファテストのしきい値（C++側 ALPHA_TEST_THRESHOLD = 0.5f と同じ値）
static const float ALPHA_TEST_THRESHOLD = 0.5f;

// ピクセルシェーダーのエントリポイント
float4 main(PS_IN input) : SV_Target
{
    // 1. 穴の中なら描かない（本体は穴の外だけ）
    if (IsInSeeThroughHole(input.pos.xy))
    {
        discard;
    }

    // テクスチャから色を取る
    float4 texColor = myTexture.Sample(mySampler, input.tex);

    // 2. αがしきい値未満なら、このピクセルは描かない（深度も書かない）
    if (texColor.a < ALPHA_TEST_THRESHOLD)
    {
        discard;
    }

    // 3. 色（RGB）はテクスチャ×頂点色。αは頂点色のαだけを使う
    float4 color;
    color.rgb = texColor.rgb * input.col.rgb;
    color.a = input.col.a;

    // 【課題】落ち影：影の中なら暗くする
    color.rgb *= CalcShadowFactor(input.lightPos);

    return color;
}
