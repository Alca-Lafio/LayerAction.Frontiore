//--------------------------------------------------------------------------------------
// 影の描き込み用ピクセルシェーダー（【課題】落ち影）
//--------------------------------------------------------------------------------------
// 光のカメラから見た深さを、シャドウマップ（R32_FLOAT）に書く。授業の PS_DepthWrite と同じ役目
// 授業との違い：透明な所は捨てる（アルファテスト）
//   → キャラの板の四角ではなく、ドット絵のシルエットどおりの影が落ちる
//
// ★しきい値は C++ の ALPHA_TEST_THRESHOLD（constantFile.h、0.5f）・PixelShader_AlphaTest.hlsl と同じ値★

// ピクセルの情報の構造体（受け取り用）。既存のピクセルシェーダーと同じ並び
struct PS_IN
{
    float4 pos : SV_POSITION; // 光のカメラで見た画面の位置（z が深さ 0～1）
    float4 col : COLOR0;      // 頂点色（定数バッファの色と掛け合わせた後の値）
    float2 tex : TEXCOORD;    // UV座標
};

Texture2D myTexture : register(t0);     // 貼るテクスチャ（透明な所を調べるのに使う）
SamplerState mySampler : register(s0);  // サンプラー

// アルファテストのしきい値（C++側 ALPHA_TEST_THRESHOLD = 0.5f と同じ値）
static const float ALPHA_TEST_THRESHOLD = 0.5f;

// ピクセルシェーダーのエントリポイント
float4 main(PS_IN input) : SV_Target
{
    // テクスチャのαと頂点色のαを掛けた濃さ（消えかけの敵など、薄い物は影を落とさない）
    float alpha = myTexture.Sample(mySampler, input.tex).a * input.col.a;

    // 透明な所は書かない（深度も書かない）＝ドット絵のシルエットだけが影になる
    if (alpha < ALPHA_TEST_THRESHOLD)
    {
        discard;
    }

    // 光のカメラから見た深さを赤に書く（授業の PS_DepthWrite と同じ）
    return float4(input.pos.z, 0.0f, 0.0f, 1.0f);
}
