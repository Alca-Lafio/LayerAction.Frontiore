//--------------------------------------------------------------------------------------
// ピクセルシェーダー
//--------------------------------------------------------------------------------------

#include "ShadowCommon.hlsli" // 【課題】落ち影：影の濃さ（影が切の時は 1.0 なので、今までと同じ色）

// ピクセルの情報の構造体（受け取り用）
struct PS_IN
{
    // float4型　→　float型が４つの構造体
    float4 pos : SV_POSITION; // ピクセルの画面上の座標
    float4 col : COLOR0;
    float2 tex : TEXCOORD;
    float4 lightPos : TEXCOORD1; // 【課題】落ち影：光のカメラから見た位置
};

Texture2D myTexture : register(t0);
SamplerState mySampler : register(s0);

// ピクセルシェーダーのエントリポイント
float4 main(PS_IN input) : SV_Target
{
    float4 color = myTexture.Sample(mySampler, input.tex);

    color *= input.col;

    // 【課題】落ち影：影の中なら暗くする（ギミックの立方体が影を受ける。α は変えない）
    color.rgb *= CalcShadowFactor(input.lightPos);

    return color;
}
