//--------------------------------------------------------------------------------------
// 落ち影の共通ファイル（【課題】落ち影）
//--------------------------------------------------------------------------------------
// 影を受ける物（地形ブロック・当たるギミックの立方体）を描くピクセルシェーダーが読み込む
//
// ★ここに置く物★
//   1. 影の値の定数バッファ（register(b2)）
//      ★C++ の ShadowReceiveParams（Renderer.h）と同じ並び。片方を変えたら両方直すこと★
//   2. シャドウマップ（register(t1)）
//   3. 影の濃さを求める共通関数 CalcShadowFactor()
//
// ★影が切の時（shadowEnabled が 0）は 1.0 を返す★
//   → 掛けても色が変わらないので、影を受けない場面（エディタ・タイトル・UI）は今までと同じ絵になる
//
// 使うシェーダー：PixelShader.hlsl / PixelShader_AlphaTest.hlsl
//                 PixelShader_SeeThroughOutside.hlsl / PixelShader_SeeThroughOutsideAlphaTest.hlsl
// ★このファイルは単体ではコンパイルしない（プロジェクトでは「ビルドに含めない」）

// 二重に読み込まれても定義がぶつからないようにする（C++ のインクルードガードと同じ）
#ifndef SHADOW_COMMON_HLSLI
#define SHADOW_COMMON_HLSLI

// 影の値の定数バッファ（b0 は ConstBuffer、b1 はシースルーが使っているので b2）
// 合計32バイト（float4 2つ分）
cbuffer ShadowReceiveBuffer : register(b2)
{
    float shadowEnabled;   // 1＝影を調べる／0＝調べない（今までと同じ色）
    float shadowBias;      // 比べる深さを手前に寄せる量（シャドウアクネ＝縞模様を防ぐ）
    float shadowDarkness;  // 影の中の明るさ（0.55 なら 55% の明るさ）
    float shadowPcfRadius; // ぼかしの広さ（0＝授業と同じくっきり／1 で 3×3、2 で 5×5 を比べる）
    float shadowTexelSize; // シャドウマップの1ドットの大きさ（UV。1 / 解像度）
    float3 shadowPadding;  // 16バイトの倍数にするための詰め物
};

// 光のカメラから見た深さを書いた絵（R32_FLOAT。PixelShader_ShadowWrite.hlsl が書く）
Texture2D shadowMap : register(t1);

// 影を調べる時のサンプラー（s0 と同じ最近傍・端で止める物を、C++ が s1 にも挿す。1点ずつ比べるので補間しない）
SamplerState shadowSampler : register(s1);

// ぼかしの広さの上限（3 なら 7×7。C++ の ShadowLight::MakeReceiveParams() も 3 で止めている）
static const int SHADOW_PCF_MAX_RADIUS = 3;

// 影の濃さを求める（戻り値を色に掛ける。1.0＝光が当たる／shadowDarkness＝完全に影）
// lightPos：頂点シェーダーが出した「光のカメラから見た位置」（クリップ空間）
float CalcShadowFactor(float4 lightPos)
{
    // 1. 影が切なら何もしない（今までと同じ色）
    if (shadowEnabled < 0.5)
    {
        return 1.0;
    }

    // 2. クリップ空間 → 正規化した位置（光は正射影なので w は 1 だが、授業と同じく w で割っておく）
    float3 ndc = lightPos.xyz / lightPos.w;

    // 3. 正規化した位置（-1～1、上が＋）→ シャドウマップの UV（0～1、下が＋）
    float2 uv = ndc.xy * 0.5 + 0.5;
    uv.y = 1.0 - uv.y;

    // 4. 光のカメラの範囲の外は、遮る物が無いとして光を当てる（授業の「範囲外は一番奥」と同じ考え）
    if (uv.x < 0.0 || uv.x > 1.0 || uv.y < 0.0 || uv.y > 1.0 || ndc.z > 1.0)
    {
        return 1.0;
    }

    // 5. 自分の深さ（バイアス分だけ手前に寄せる＝自分の面に自分の影が落ちる縞模様を防ぐ）
    float myDepth = ndc.z - shadowBias;

    // 6. PCF：周りの点も同じように比べ、光が当たる点の割合を求める（割合が中途半端な所＝影の縁がぼける）
    //    繰り返しの回数は「最大の 7×7」で固定し（シェーダーは回数が決まっている方が作りやすい）、
    //    今のぼかしの広さより外の点は数えない
    float radius = shadowPcfRadius;
    float litCount = 0.0;
    float totalCount = 0.0;
    [unroll]
    for (int y = -SHADOW_PCF_MAX_RADIUS; y <= SHADOW_PCF_MAX_RADIUS; ++y)
    {
        [unroll]
        for (int x = -SHADOW_PCF_MAX_RADIUS; x <= SHADOW_PCF_MAX_RADIUS; ++x)
        {
            // 今のぼかしの広さの中の点だけ数える（1＝中、0＝外）
            float inside = step(abs((float)x), radius) * step(abs((float)y), radius);
            // 隣の点の UV（1ドットずつずらす）
            float2 offsetUV = uv + float2(x, y) * shadowTexelSize;
            // その点で、光から一番手前にある物の深さ
            float mapDepth = shadowMap.SampleLevel(shadowSampler, offsetUV, 0).r;
            // 自分の方が手前（＝遮られていない）なら光が当たる（授業の step(objDepth, texDepth) と同じ比べ方）
            litCount += step(myDepth, mapDepth) * inside;
            totalCount += inside;
        }
    }
    float lit = litCount / totalCount;

    // 7. 光が当たる割合 1 → そのままの明るさ、0 → 影の明るさ。その間はなめらかにつなぐ
    return lerp(shadowDarkness, 1.0, lit);
}

#endif // SHADOW_COMMON_HLSLI
