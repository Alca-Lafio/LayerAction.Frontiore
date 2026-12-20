//--------------------------------------------------------------------------------------
// シースルー：穴の「外」だけ描くピクセルシェーダー（第17週-追加）
//--------------------------------------------------------------------------------------
// 使う所：シースルーのブロックの殻（背面法アウトライン）と、地形として当たるギミックの本体
// 中身は既存の PixelShader.hlsl と同じ（テクスチャ×頂点色）。違いは、穴の中のピクセルを捨てることだけ
// ※捨てたピクセルは深度も書かないので、後から描くプレイヤーが穴の所にそのまま映る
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

// ピクセルシェーダーのエントリポイント
float4 main(PS_IN input) : SV_Target
{
    // 穴の中なら描かない（殻・本体は穴の外だけ）
    if (IsInSeeThroughHole(input.pos.xy))
    {
        discard;
    }

    // ここから下は PixelShader.hlsl と同じ：テクスチャの色×頂点色
    float4 color = myTexture.Sample(mySampler, input.tex);
    color *= input.col;

    // 【課題】落ち影：影の中なら暗くする
    color.rgb *= CalcShadowFactor(input.lightPos);

    return color;
}
