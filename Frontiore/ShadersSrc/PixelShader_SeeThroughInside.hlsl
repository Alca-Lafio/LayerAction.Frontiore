//--------------------------------------------------------------------------------------
// シースルー：穴の「中」だけ描くピクセルシェーダー（第17週-追加）
//--------------------------------------------------------------------------------------
// 使う所：シースルーのブロック・ギミックの12辺ライン（cls_CubeWireframe）
// 中身は既存の PixelShader.hlsl と同じ。違いは、穴の中で「ない」ピクセルを捨てることだけ
// ★殻・本体と同じ IsInSeeThroughHole() の結果を「裏返して」使う★
//   縁のディザまで含めて、本体の残った所には線が無く、本体の抜けた所にだけ線が入る

#include "SeeThroughCommon.hlsli"

// ピクセルの情報の構造体（受け取り用）。既存のピクセルシェーダーと同じ並び
struct PS_IN
{
    float4 pos : SV_POSITION; // ピクセルの画面上の座標（穴の判定に使う）
    float4 col : COLOR0;      // 頂点色（定数バッファの色と掛け合わせた後の値）
    float2 tex : TEXCOORD;    // UV座標
};

Texture2D myTexture : register(t0);     // 貼るテクスチャ
SamplerState mySampler : register(s0);  // サンプラー

// ピクセルシェーダーのエントリポイント
float4 main(PS_IN input) : SV_Target
{
    // 穴の外なら描かない（線は穴の中だけ。外で描くと殻と線が二重になる）
    if (!IsInSeeThroughHole(input.pos.xy))
    {
        discard;
    }

    // ここから下は PixelShader.hlsl と同じ：テクスチャの色×頂点色
    float4 color = myTexture.Sample(mySampler, input.tex);
    color *= input.col;

    return color;
}
