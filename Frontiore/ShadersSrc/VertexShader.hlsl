//--------------------------------------------------------------------------------------
// 頂点シェーダー
//--------------------------------------------------------------------------------------

// 頂点のデータを表す構造体（受け取り用）
struct VS_IN
{
    float4 pos : POSITION;
    float4 col : COLOR0;
    float2 tex : TEX;
};

// 頂点のデータを表す構造体（送信用）
// ★【課題】落ち影：最後に lightPos を足した★
//   今あるピクセルシェーダーは lightPos を読まないので、何も変わらない（読まない出力は捨てられる）
struct VS_OUT
{
    float4 pos : SV_POSITION;
    float4 col : COLOR0;
    float2 tex : TEXCOORD;
    float4 lightPos : TEXCOORD1; // 【課題】落ち影：光のカメラから見た位置（影を受けるピクセルシェーダーが使う）
};

//グローバル変数の宣言
//定数バッファ受け取り用
cbuffer ConstBuffer : register(b0) {
    //頂点カラー
    float4 vertexColor;
    //UV座標行列
    matrix matrixTex;
    //投影行列
    matrix matrixProj;
    // ワールド変換行列
    matrix matrixWorld;
}

// 【課題】落ち影：影の行列の定数バッファ（b1。C++ の ShadowVSParams と同じ並び）
// matrixWorld は「ワールド × カメラ」まで掛けてあるので、カメラから見た位置に
// 「カメラの逆 × 光のカメラ × 光の投影」を掛けると、光のカメラから見た位置になる（1フレームに1回 C++ が送る）
cbuffer ShadowVSBuffer : register(b1) {
    matrix matrixViewToLight;
}

// 頂点シェーダーのエントリポイント
VS_OUT main(VS_IN input)
{
    VS_OUT output;

    //ワールド × カメラ（ここまででカメラから見た位置）
    output.pos = mul(input.pos, matrixWorld);

    //【課題】落ち影：カメラから見た位置 → 光のカメラから見た位置
    output.lightPos = mul(output.pos, matrixViewToLight);

    //投影
    output.pos = mul(output.pos, matrixProj);

    //UV座標を移動させる
    float4 uv;
    uv.xy = input.tex; //行列掛け算のためfloat4型に移す
    uv.z = 0.0f;
    uv.w = 1.0f;
    uv = mul(uv, matrixTex);// UV座標と移動行列を掛け算
    output.tex = uv.xy; //掛け算の結果を送信用変数にセット

    //頂点カラーをセットする
    output.col = input.col * vertexColor;

    return output;
}
