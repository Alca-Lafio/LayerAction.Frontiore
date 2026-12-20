
//既にプロジェクト設定のプリプロセッサにて定義されている
//#define _CRT_SECURE_NO_WARNINGS
#include <d3dcompiler.h>
#pragma comment (lib, "d3d11.lib")
#pragma comment(lib, "d3dcompiler.lib")
#include <locale.h>
#include <atltypes.h> // CRectを使うためのヘッダーファイル
#include <io.h>
#include <stdio.h>
#include <string.h>
#include <assert.h>

#include <filesystem> //std::filesystemを使うために必要

#include "../../headerFolder/System/Renderer.h" //プロトタイプ宣言
#include "../../headerFolder/System/constantFile.h" //画面サイズ
#include "../../headerFolder/System/ConsoleLogger.h" //ログ出力
#include "../../headerFolder/System/DebugFaultInjection.h" //第11週-M5：失敗注入スイッチ（FAULT_MISSING_TEXTURE_CREATE等）
#include "../../headerFolder/textUtility/UiSystem.h" //【St1】会話の文字（D2D/DirectWrite）


//プロトタイプ宣言
// 頂点シェーダーオブジェクトを生成
HRESULT CreateVertexShader(ID3D11VertexShader** ppVertexShader, ID3D11InputLayout** ppVertexLayout, D3D11_INPUT_ELEMENT_DESC* pLayout, unsigned int numElements, const char* szFileName);
// ピクセルシェーダーオブジェクトを生成
HRESULT CreatePixelShader(ID3D11PixelShader** ppPixelShader, const char* szFileName);

using Microsoft::WRL::ComPtr;

//--------------------------------------------------------------------------------------
// グローバル変数
//--------------------------------------------------------------------------------------

//Direct3Dのバージョン
D3D_FEATURE_LEVEL Renderer::m_FeatureLevel = D3D_FEATURE_LEVEL_11_0;
// デバイス＝DirectXの各種機能を作る ※ID3D11で始まるポインタ型の変数は、解放する必要がある
ComPtr<ID3D11Device> Renderer::m_pDevice;
// コンテキスト＝描画関連を司る機能
ComPtr<ID3D11DeviceContext> Renderer::m_pDeviceContext;
// スワップチェイン＝ダブルバッファ機能
ComPtr<IDXGISwapChain> Renderer::m_pSwapChain;
// レンダーターゲット＝描画先を表す機能
ComPtr<ID3D11RenderTargetView> Renderer::m_pRenderTargetView;
// デプスバッファ
ComPtr<ID3D11DepthStencilView> Renderer::m_pDepthStencilView;
// インプットレイアウト
ComPtr<ID3D11InputLayout> Renderer::m_pInputLayout;
// 頂点シェーダーオブジェクト
ComPtr<ID3D11VertexShader> Renderer::m_pVertexShader;
// ピクセルシェーダーオブジェクト
ComPtr<ID3D11PixelShader> Renderer::m_pPixelShader;
// サンプラー用変数
ComPtr<ID3D11SamplerState> Renderer::m_pSampler;
//定数バッファ用変数
ComPtr<ID3D11Buffer> Renderer::m_pConstantBuffer;
//ブレンドステート用変数（アルファブレンディング）
ComPtr<ID3D11BlendState> Renderer::m_pBlendState;

//深度ステンシルステート3種（第13週-M1）
ComPtr<ID3D11DepthStencilState> Renderer::m_pDepthStateNone;
ComPtr<ID3D11DepthStencilState> Renderer::m_pDepthStateTestWrite;
ComPtr<ID3D11DepthStencilState> Renderer::m_pDepthStateTestOnly;

//ラスタライザステート3種（第13週-M1）
ComPtr<ID3D11RasterizerState> Renderer::m_pRasterStateBack;
ComPtr<ID3D11RasterizerState> Renderer::m_pRasterStateFront;
ComPtr<ID3D11RasterizerState> Renderer::m_pRasterStateNone;

//現在の投影モード（初期値は正射影）
ProjectionMode Renderer::m_projectionMode = Projection_Ortho2D;

//現在のカリングモード（初期値は背面カリング）
CullMode Renderer::m_cullMode = CullMode_Back;

//第11週-M5：欠損用の画像のSRV（作成前・作成失敗時は空）
ComPtr<ID3D11ShaderResourceView> Renderer::m_pMissingTextureSRV;

//第11週-M5：アルファテスト用ピクセルシェーダー（作成前・作成失敗時は空）
ComPtr<ID3D11PixelShader> Renderer::m_pPixelShaderAlphaTest;

//【第17週-追加】シースルー用のピクセルシェーダー3本と、穴の値の定数バッファ（作成前・作成失敗時は空）
ComPtr<ID3D11PixelShader> Renderer::m_pPixelShaderSeeThroughOutside;
ComPtr<ID3D11PixelShader> Renderer::m_pPixelShaderSeeThroughOutsideAlphaTest;
ComPtr<ID3D11PixelShader> Renderer::m_pPixelShaderSeeThroughInside;
ComPtr<ID3D11Buffer> Renderer::m_pSeeThroughBuffer;

//第11週-M5：現在のピクセルシェーダーの種類（初期値は既定）
PixelShaderMode Renderer::m_psMode = PixelShaderMode::Default;

//ビューポート設定
D3D11_VIEWPORT Renderer::m_viewport = {};

//【課題】落ち影：影に使う物（作れなければ空のまま＝影が出ないだけ）
ComPtr<ID3D11Texture2D> Renderer::m_pShadowTexture;
ComPtr<ID3D11RenderTargetView> Renderer::m_pShadowRTV;
ComPtr<ID3D11ShaderResourceView> Renderer::m_pShadowSRV;
ComPtr<ID3D11Texture2D> Renderer::m_pShadowDepthTexture;
ComPtr<ID3D11DepthStencilView> Renderer::m_pShadowDSV;
ComPtr<ID3D11PixelShader> Renderer::m_pPixelShaderShadowWrite;
ComPtr<ID3D11Buffer> Renderer::m_pShadowVSBuffer;
ComPtr<ID3D11Buffer> Renderer::m_pShadowPSBuffer;
bool Renderer::m_isShadowPass = false;
DirectX::XMFLOAT4X4 Renderer::m_shadowLightView = {};
DirectX::XMFLOAT4X4 Renderer::m_shadowLightProj = {};


//--------------------------------------------------------------------------------------
// DirectXの初期化を行う
//--------------------------------------------------------------------------------------
HRESULT Renderer::RendererInit(HWND hwnd)
{
	HRESULT hr = S_OK; // HRESULT型→Windowsプログラムで関数実行の成功/失敗を受け取る

	// デバイス、スワップチェーン作成
	DXGI_SWAP_CHAIN_DESC swapChainDesc{};
	swapChainDesc.BufferCount = 1;                       // バックバッファの数（ダブルバッファ）
	swapChainDesc.BufferDesc.Width = SCREEN_WIDTH;       // バッファの幅をウィンドウサイズに合わせる
	swapChainDesc.BufferDesc.Height = SCREEN_HEIGHT;     // バッファの高さをウィンドウサイズに合わせる
	swapChainDesc.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM; // バッファのピクセルフォーマット
	swapChainDesc.BufferDesc.RefreshRate.Numerator = 60; // リフレッシュレートを設定(Hz)
	swapChainDesc.BufferDesc.RefreshRate.Denominator = 1;
	swapChainDesc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT; // バッファの使用用途を設定
	swapChainDesc.OutputWindow = hwnd;          // スワップチェーンのターゲットウィンドウを設定
	swapChainDesc.SampleDesc.Count = 1;         // マルチサンプリングの設定（アンチエイリアスのサンプル数とクオリティ）
	swapChainDesc.SampleDesc.Quality = 0;       //同上
	swapChainDesc.Windowed = TRUE;              // ウィンドウモード（フルスクリーンではなく、ウィンドウモードで実行）

	// ★D2D/DWrite相互運用に合わせてBGRAへ
	swapChainDesc.BufferDesc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;

	// ★BGRAサポート（ほぼ必須）
	UINT deviceFlags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;
#if defined(DEBUG) || defined(_DEBUG)
	deviceFlags |= D3D11_CREATE_DEVICE_DEBUG;
#endif

	// デバイスとスワップチェインを同時に作成する関数の呼び出し
	hr = D3D11CreateDeviceAndSwapChain(NULL,
		D3D_DRIVER_TYPE_HARDWARE, // ドライバータイプ(ハードウェアGPUを使用)
		NULL,               // ソフトウェアラスタライザを指定しないのでNULL
		deviceFlags,        // フラグ（D3D11_CREATE_DEVICE_DEBUGなど） 0は何も指定しない
		NULL,               // 機能レベルの配列。NULLならデフォルトの機能レベルセットが使われる
		0,                  // 機能レベルの配列の要素数(NULLなら0でOK)
		D3D11_SDK_VERSION,  // SDKのバージョン 常に「D3D11_SDK_VERSION」を指定
		&swapChainDesc,     // スワップチェーンの設定構造体へのポインタ
		m_pSwapChain.GetAddressOf(), // 作成されたスワップチェーンを受け取るポインタ
		m_pDevice.GetAddressOf(),	 // 作成されたデバイスを受け取るポインタ
		&m_FeatureLevel,    // 作成されたデバイスの機能レベルを受け取る変数へのポインタ
		m_pDeviceContext.GetAddressOf()); // 作成されたデバイスコンテキストを受け取るポインタ
	if (FAILED(hr)) return hr;

	// レンダーターゲットビュー作成
	ID3D11Texture2D* renderTarget;
	hr = m_pSwapChain->GetBuffer(0, __uuidof(ID3D11Texture2D), (LPVOID*)&renderTarget);
	if (FAILED(hr)) return hr;
	hr = m_pDevice->CreateRenderTargetView(renderTarget, NULL, m_pRenderTargetView.GetAddressOf());
	renderTarget->Release();
	if (FAILED(hr)) return hr;

	// デプスステンシルバッファ作成
	// ※（デプスバッファ = 深度バッファ = Zバッファ）→奥行を判定して前後関係を正しく描画できる
	ID3D11Texture2D* depthStencile{};
	D3D11_TEXTURE2D_DESC textureDesc{};
	textureDesc.Width = swapChainDesc.BufferDesc.Width;   // バッファの幅をスワップチェーンに合わせる
	textureDesc.Height = swapChainDesc.BufferDesc.Height; // バッファの高さをスワップチェーンに合わせる
	textureDesc.MipLevels = 1;                            // ミップレベルは1（ミップマップは使用しない）
	textureDesc.ArraySize = 1;                            // テクスチャの配列サイズ（通常1）
	//深度バッファを16bitから24bit＋ステンシル8bitへ変更（第13週-M1）
	//透視投影では深度値が手前に極端に偏って配分されるため、16bitでは奥の前後関係を
	//区別できずZファイティング（描画のチラつき）が起きる。
	//特に背面法アウトラインは殻と本体がほぼ同じ距離にあるため、精度不足だと
	//黒い殻が本体を貫通してブロック表面にまだらなノイズが出る
	textureDesc.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;   // 24ビット深度＋8ビットステンシル
	textureDesc.SampleDesc = swapChainDesc.SampleDesc;    // スワップチェーンと同じサンプル設定
	textureDesc.Usage = D3D11_USAGE_DEFAULT;              // 使用方法はデフォルト（GPUで使用）
	textureDesc.BindFlags = D3D11_BIND_DEPTH_STENCIL;     // 深度ステンシルバッファとして使用
	textureDesc.CPUAccessFlags = 0;                       // CPUからのアクセスは不要
	textureDesc.MiscFlags = 0;                            // その他のフラグは設定なし
	hr = m_pDevice->CreateTexture2D(&textureDesc, NULL, &depthStencile);
	if (FAILED(hr)) return hr;

	// デプスステンシルビュー作成
	D3D11_DEPTH_STENCIL_VIEW_DESC depthStencilViewDesc{};
	depthStencilViewDesc.Format = textureDesc.Format; // デプスステンシルバッファのフォーマットを設定
	depthStencilViewDesc.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D; // ビューの次元を2Dテクスチャとして設定（2Dテクスチャ用のデプスステンシルビュー）
	depthStencilViewDesc.Flags = 0; // 特別なフラグは設定しない（デフォルトの動作）
	hr = m_pDevice->CreateDepthStencilView(depthStencile, &depthStencilViewDesc, m_pDepthStencilView.GetAddressOf());
	if (FAILED(hr)) return hr;
	depthStencile->Release();

	// ビューポートを作成（→画面分割などに使う、描画領域の指定のこと）
	CRect rect;
	GetClientRect(hwnd, &rect);
	//ローカル変数からメンバ変数へ変更（第13週-M1）
	//ImGuiがビューポートを変更する可能性があるため、RendererDrawStart()で
	//毎フレーム再設定できるよう設定値を保持しておく
	m_viewport.Width = (FLOAT)rect.Width();
	m_viewport.Height = (FLOAT)rect.Height();
	m_viewport.MinDepth = 0.0f;
	m_viewport.MaxDepth = 1.0f;
	m_viewport.TopLeftX = 0;
	m_viewport.TopLeftY = 0;
	m_pDeviceContext->RSSetViewports(1, &m_viewport);


	// インプットレイアウト作成
	D3D11_INPUT_ELEMENT_DESC layout[]
	{
		// 位置座標があるということを伝える
		{ "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0 },
		// 色情報があるということを伝える
		{ "COLOR", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_VERTEX_DATA, 0 },
		// UV座標(uv)
		{ "TEX", 0, DXGI_FORMAT_R32G32_FLOAT, 0, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_VERTEX_DATA, 0 },
	};
	unsigned int numElements = ARRAYSIZE(layout);

	// 頂点シェーダーオブジェクトを生成、同時に頂点レイアウトも生成
	hr = CreateVertexShader(m_pVertexShader.GetAddressOf(), m_pInputLayout.GetAddressOf(), layout, numElements, "ShadersSrc/VertexShader.hlsl");
	if (FAILED(hr)) {
		MessageBoxA(NULL, "CreateVertexShader error", "error", MB_OK);
		return hr;
	}

	// ピクセルシェーダーオブジェクトを生成
	hr = CreatePixelShader(m_pPixelShader.GetAddressOf(), "ShadersSrc/PixelShader.hlsl");
	if (FAILED(hr)) {
		MessageBoxA(NULL, "CreatePixelShader error", "error", MB_OK);
		return hr;
	}

	// サンプラー作成
	// → テクスチャをポリゴンに貼るときに、拡大縮小される際のアルゴリズム
	D3D11_SAMPLER_DESC smpDesc{};
	//線形補間から最近傍補間へ変更（第13週-M1）
	//正射影では1ピクセル対1ピクセルで貼られており補間が働く余地がなかったが、
	//透視投影では拡大縮小が発生するためドット絵がぼやける。
	//depthを1段動かすだけでキャラの絵がぼやけるのは、
	//芯（そのキャラらしさは絵にも動きにも宿る）に反するため最近傍補間とする
	smpDesc.Filter = D3D11_FILTER_MIN_MAG_MIP_POINT;
	smpDesc.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
	smpDesc.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
	smpDesc.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
	hr = m_pDevice->CreateSamplerState(&smpDesc, m_pSampler.GetAddressOf());
	if (FAILED(hr)) return hr;

	//定数バッファ作成
	D3D11_BUFFER_DESC cbDesc;
	cbDesc.ByteWidth = sizeof(ConstBuffer);
	cbDesc.Usage = D3D11_USAGE_DEFAULT;
	cbDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
	cbDesc.CPUAccessFlags = 0;
	cbDesc.MiscFlags = 0;
	cbDesc.StructureByteStride = 0;
	hr = m_pDevice->CreateBuffer(&cbDesc, NULL, m_pConstantBuffer.GetAddressOf());
	if (FAILED(hr)) return hr;

	//ブレンドステート作成 →透過処理や加算合成を可能にする色の合成方法
	D3D11_BLEND_DESC BlendState;
	ZeroMemory(&BlendState, sizeof(D3D11_BLEND_DESC));
	BlendState.AlphaToCoverageEnable = FALSE;
	BlendState.IndependentBlendEnable = FALSE;
	BlendState.RenderTarget[0].BlendEnable = TRUE;
	BlendState.RenderTarget[0].SrcBlend = D3D11_BLEND_SRC_ALPHA;
	BlendState.RenderTarget[0].DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
	BlendState.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
	BlendState.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;
	BlendState.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_ZERO;
	BlendState.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
	BlendState.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
	hr = m_pDevice->CreateBlendState(&BlendState, m_pBlendState.GetAddressOf());
	if (FAILED(hr)) return hr;

	//----------------------------------------
	//深度ステンシルステートを3種類作る（第13週-M1）
	//----------------------------------------
	//従来は「深度テスト無効」の1種類だけで、描画Z値は前後関係に一切影響していなかった
	//（実際の前後は描画順だけで決まっていた）。3D化には深度テストが必須だが、
	//有効にすると既存の前後関係が崩れるため、用途別に3種類へ分ける

	D3D11_DEPTH_STENCIL_DESC dsDesc;

	//① 深度なし：深度を一切使わない。前後は描画順で決まる
	//   従来の設定と同じもの。背景・UI・エディタ・タイトル・結果画面で使う
	ZeroMemory(&dsDesc, sizeof(dsDesc));
	dsDesc.DepthEnable = FALSE;
	dsDesc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL;
	dsDesc.DepthFunc = D3D11_COMPARISON_LESS;
	hr = m_pDevice->CreateDepthStencilState(&dsDesc, m_pDepthStateNone.GetAddressOf());
	if (FAILED(hr)) return hr;

	//② テスト＋書き込み：他に隠され、かつ他を隠してよいもの
	//   地形の立方体・アウトライン殻・12辺ラインで使う
	ZeroMemory(&dsDesc, sizeof(dsDesc));
	dsDesc.DepthEnable = TRUE;
	dsDesc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL;
	dsDesc.DepthFunc = D3D11_COMPARISON_LESS;
	hr = m_pDevice->CreateDepthStencilState(&dsDesc, m_pDepthStateTestWrite.GetAddressOf());
	if (FAILED(hr)) return hr;

	//③ テストのみ：他に隠されるが、自分は他を隠さないもの
	//   半透明全般（プレイヤー・敵・弾・ギミック・判定可視化）で使う
	//   ★これが無いと、画面全体を覆う半透明の暗幕が深度を書き込んでしまい、
	//   　その後に描かれる地形・キャラ・敵が1つ残らず消える★
	ZeroMemory(&dsDesc, sizeof(dsDesc));
	dsDesc.DepthEnable = TRUE;
	dsDesc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO; //深度を書き込まない
	dsDesc.DepthFunc = D3D11_COMPARISON_LESS;
	hr = m_pDevice->CreateDepthStencilState(&dsDesc, m_pDepthStateTestOnly.GetAddressOf());
	if (FAILED(hr)) return hr;

	//初期状態は従来通り「深度なし」にしておく
	m_pDeviceContext->OMSetDepthStencilState(m_pDepthStateNone.Get(), 1);

	//----------------------------------------
	//ラスタライザステートを3種類作る（第13週-M1）
	//----------------------------------------
	//従来 RSSetState() はプロジェクト全体で一度も呼ばれておらず、
	//DirectXのデフォルト（背面カリング有効・時計回りが表）が使われていた

	D3D11_RASTERIZER_DESC rsDesc;

	//① 背面カリング：通常描画用。DirectXのデフォルトと同じ挙動
	ZeroMemory(&rsDesc, sizeof(rsDesc));
	rsDesc.FillMode = D3D11_FILL_SOLID;
	rsDesc.CullMode = D3D11_CULL_BACK;
	rsDesc.FrontCounterClockwise = FALSE; //時計回りが「表」
	rsDesc.DepthClipEnable = TRUE;
	hr = m_pDevice->CreateRasterizerState(&rsDesc, m_pRasterStateBack.GetAddressOf());
	if (FAILED(hr)) return hr;

	//② 前面カリング：背面法アウトラインの殻用
	//   表裏を反転させることで、立方体の内側だけが描かれる状態を作る
	ZeroMemory(&rsDesc, sizeof(rsDesc));
	rsDesc.FillMode = D3D11_FILL_SOLID;
	rsDesc.CullMode = D3D11_CULL_FRONT;
	rsDesc.FrontCounterClockwise = FALSE;
	rsDesc.DepthClipEnable = TRUE;
	hr = m_pDevice->CreateRasterizerState(&rsDesc, m_pRasterStateFront.GetAddressOf());
	if (FAILED(hr)) return hr;

	//③ カリングなし：巻き順の検証用（デバッグ）
	//   ★これが無いと、背面や下面の巻き順の誤りを目視で発見できない★
	//   カメラが正面固定のため、巻き順が逆の面は「描かれない」だけで気づけない
	ZeroMemory(&rsDesc, sizeof(rsDesc));
	rsDesc.FillMode = D3D11_FILL_SOLID;
	rsDesc.CullMode = D3D11_CULL_NONE;
	rsDesc.FrontCounterClockwise = FALSE;
	rsDesc.DepthClipEnable = TRUE;
	hr = m_pDevice->CreateRasterizerState(&rsDesc, m_pRasterStateNone.GetAddressOf());
	if (FAILED(hr)) return hr;

	//初期状態は通常（背面カリング）にしておく
	m_pDeviceContext->RSSetState(m_pRasterStateBack.Get());

	//----------------------------------------
	//第11週-M5：欠損用の画像と、アルファテスト用シェーダーを作る
	//----------------------------------------
	//どちらも「無くても起動はできる」もの（無ければ画像なし・既定のシェーダーで描くだけ）なので、
	//失敗してもここでreturnせず、ログだけ出して先へ進む。デバイスができた後で呼ぶ必要がある
	CreateMissingTexture();
	CreateAlphaTestPixelShader();

	//【第17週-追加】シースルー用のシェーダー3本と定数バッファを作る
	//これも「無くても起動はできる」もの（無ければ手前の地形は今まで通り線だけ）なので、失敗してもreturnしない
	CreateSeeThroughResources();

	//【課題】落ち影：シャドウマップ・深さを書くシェーダー・定数バッファ2つを作る
	//これも「無くても起動はできる」もの（無ければ影が出ないだけ）なので、失敗してもreturnしない
	CreateShadowResources();

	// ★UI初期化（SwapChain完成後）
	CRect uiRect;
	GetClientRect(hwnd, &uiRect);

	// ここは固定運用なら SCREEN_WIDTH/SCREEN_HEIGHT でもOK。
	// WM_SIZEが無いので「初回のクライアントサイズ」を採用しておくのが安全。
	//【St1】スワップチェーン（BGRA）ができた後で、会話の文字を描く部品を用意する
	{
		const HRESULT uiHr = g_UiSystem.Initialize(hwnd, m_pDevice.Get(), m_pDeviceContext.Get(), m_pSwapChain.Get(), uiRect.Width(), uiRect.Height());
		//失敗してもゲームは止めない（会話の文字が出ないだけ。ImGuiと同じ扱い）
		if (FAILED(uiHr)) {
			ConsoleLogger::LogF("[Renderer] UiSystem initialization failed. hr=0x{:08X} Talk text will be unavailable.", (unsigned)uiHr);
		}
	}

	//ImGuiを初期化する（デバイス・コンテキストが揃った後で呼ぶ必要がある）
	m_bImGuiInitialized = InitImGui(hwnd);
	if (!m_bImGuiInitialized) {
		//失敗しても致命的エラーにはせず、ログだけ出して続行する
		ConsoleLogger::Log("[Renderer] ImGui initialization failed. Help UI will be unavailable.");
	}

	return S_OK;

}

//--------------------------------------------------------------------------------------
// DirectXの描画を行う
//--------------------------------------------------------------------------------------
void Renderer::RendererDrawStart()
{
	//ImGuiが初期化済みの場合のみ、新しいフレームの準備を行う
	if (m_bImGuiInitialized) {
		//DirectX11側の新フレーム準備
		ImGui_ImplDX11_NewFrame();
		//Win32（入力）側の新フレーム準備
		ImGui_ImplWin32_NewFrame();
		//ImGui本体側の新フレーム準備（ここから先、ImGui::Begin()等が呼べるようになる）
		ImGui::NewFrame();
	}

	// 画面塗りつぶし色
	float clearColor[4] = { 0.0f, 0.0f, 0.0f, 1.0f }; //red,green,blue,alpha

	// 描画先のキャンバスと使用する深度バッファを指定する
	m_pDeviceContext->OMSetRenderTargets(1, m_pRenderTargetView.GetAddressOf(), m_pDepthStencilView.Get());
	// 描画先キャンバスを塗りつぶす
	m_pDeviceContext->ClearRenderTargetView(m_pRenderTargetView.Get(), clearColor);
	// 深度バッファをリセットする
	m_pDeviceContext->ClearDepthStencilView(m_pDepthStencilView.Get(), D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1.0f, 0);

	m_pDeviceContext->IASetInputLayout(m_pInputLayout.Get());
	m_pDeviceContext->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);//TRIANGLELIST
	m_pDeviceContext->VSSetShader(m_pVertexShader.Get(), NULL, 0);

	//第11週-M5（M5-2）：ピクセルシェーダーを毎フレーム既定へ戻す
	//（従来の PSSetShader(m_pPixelShader) を、状態の記録（m_psMode）も一緒に既定へ揃える形に置き換えた。
	//　前のフレームの地形描画でアルファテストに切り替えたまま終わっていても、ここで必ず既定に戻る）
	SetPixelShaderMode(PixelShaderMode::Default);

	//ラスタライザステートとビューポートを毎フレーム設定し直す（第13週-M1）
	//（ImGuiによる状態の持ち越しを防ぐため）
	//SetCullMode()を経由することで、m_cullModeの記録とも揃う
	SetCullMode(CullMode_Back);
	m_pDeviceContext->RSSetViewports(1, &m_viewport);

	//テクスチャをピクセルシェーダーに渡す
	m_pDeviceContext->PSSetSamplers(0, 1, m_pSampler.GetAddressOf());
	//【課題】落ち影：影を調べるサンプラー（s1）にも同じ最近傍・端で止める物を挿す（ShadowCommon.hlsli の shadowSampler）
	m_pDeviceContext->PSSetSamplers(1, 1, m_pSampler.GetAddressOf());

	//定数バッファを頂点シェーダーにセットする
	m_pDeviceContext->VSSetConstantBuffers(0, 1, m_pConstantBuffer.GetAddressOf());

	m_pDeviceContext->OMSetBlendState(m_pBlendState.Get(), NULL, 0xffffffff);

}

void Renderer::RendererDrawEnd() {
	//ImGuiが初期化済みの場合のみ、このフレームで積み上げたUIを描画する
	if (m_bImGuiInitialized) {
		//ここまでのImGui::Begin()〜End()の内容を描画コマンドとして確定させる
		ImGui::Render();
		//確定した描画コマンドを、実際にDirectX11で画面へ描く
		ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
	}

	// ダブルバッファの切り替えを行い画面を更新する
	m_pSwapChain->Present(0, 0);
}

//--------------------------------------------------------------------------------------
// 現在の投影モードに応じた投影行列を返す（第13週-M1）
//--------------------------------------------------------------------------------------
//従来は cls_Object / cls_IsoTopFace / cls_IsoSideFace / EditorCoordinateConverter の
//4箇所に同じ XMMatrixOrthographicLH() が重複しており、投影方式を調整するたびに
//全箇所を探して書き換える必要があった（1箇所でも直し忘れると、そのオブジェクトだけ
//違う投影で描かれて画面が崩れ、原因の特定が困難になる）。
//さらに今回エディタ＝正射影、インゲーム＝透視投影と方式が2種類になるため、
//各描画クラスが「今どちらのシーンか」を知る必要が生じてしまう。
//Rendererが現在のモードを持つことで、各描画クラスは何も知らなくてよくなる
DirectX::XMMATRIX Renderer::GetProjectionMatrix(void)
{
	//【課題】落ち影：影の描き込みの間は、光のカメラの正射影を返す（物の側の描画コードはそのまま光から描ける）
	if (m_isShadowPass) {
		return DirectX::XMLoadFloat4x4(&m_shadowLightProj);
	}

	if (m_projectionMode == Projection_Perspective3D) {
		//【AL-6 13A2】透視投影の行列の作り方は GetPerspectiveProjectionMatrix() へ移した（描画の挙動は変わらない）
		return GetPerspectiveProjectionMatrix();
	}

	//正射影：奥行きで大きさが変わらない
	//EditorCoordinateConverter も同じ定数を参照しているため、値がズレることはない
	return DirectX::XMMatrixOrthographicLH(
		static_cast<float>(SCREEN_WIDTH),
		static_cast<float>(SCREEN_HEIGHT),
		ORTHO_NEAR_Z,
		ORTHO_FAR_Z
	);
}

//--------------------------------------------------------------------------------------
//【AL-6 13A2】今の描画モードに関係なく、透視投影の行列を返す
//旧 GetProjectionMatrix() の透視投影の部分をそのまま移した。必殺技の画面判定（StageData）が直接使う
//（画面判定は攻撃入力の位置＝描画の外で行うので、その時の描画モードに頼れないため）
//--------------------------------------------------------------------------------------
DirectX::XMMATRIX Renderer::GetPerspectiveProjectionMatrix(void)
{
	//透視投影：奥にあるものほど小さく映る
	//画角は度で定義しているため、ここでラジアンへ変換する
	const float fovRadian = DirectX::XMConvertToRadians(PERSPECTIVE_FOV_DEGREE);
	const float aspect = static_cast<float>(SCREEN_WIDTH) / static_cast<float>(SCREEN_HEIGHT);

	return DirectX::XMMatrixPerspectiveFovLH(
		fovRadian,
		aspect,
		PERSPECTIVE_NEAR_Z,
		PERSPECTIVE_FAR_Z
	);
}

//--------------------------------------------------------------------------------------
// 深度モードを切り替える（第13週-M1）
//--------------------------------------------------------------------------------------
void Renderer::SetDepthMode(DepthMode mode)
{
	//【課題】落ち影：影の描き込みの間は「テスト＋書き込み」に固定する
	//（キャラはふだん「テストのみ」で描くが、影の描き込みでは深さを書かないと影にならない）
	if (m_isShadowPass) {
		return;
	}

	switch (mode) {
	case DepthMode_TestWrite:
		m_pDeviceContext->OMSetDepthStencilState(m_pDepthStateTestWrite.Get(), 1);
		break;
	case DepthMode_TestOnly:
		m_pDeviceContext->OMSetDepthStencilState(m_pDepthStateTestOnly.Get(), 1);
		break;
	case DepthMode_None:
	default:
		m_pDeviceContext->OMSetDepthStencilState(m_pDepthStateNone.Get(), 1);
		break;
	}
}

//--------------------------------------------------------------------------------------
// カリングモードを切り替える（第13週-M1）
//--------------------------------------------------------------------------------------
void Renderer::SetCullMode(CullMode mode)
{
	//【課題】落ち影：影の描き込みの間は、背面カリングを「カリングなし」に読み替える
	//（左右反転で裏返ったキャラの板が捨てられて影が消えないように。殻の前面カリングはそのまま＝殻の裏面だけが書かれ、本体の影を邪魔しない）
	if (m_isShadowPass && mode == CullMode_Back) {
		mode = CullMode_None;
	}

	//現在のモードを覚えておく（デバッグ表示・検証用）
	m_cullMode = mode;

	switch (mode) {
	case CullMode_Front:
		m_pDeviceContext->RSSetState(m_pRasterStateFront.Get());
		break;
	case CullMode_None:
		m_pDeviceContext->RSSetState(m_pRasterStateNone.Get());
		break;
	case CullMode_Back:
	default:
		m_pDeviceContext->RSSetState(m_pRasterStateBack.Get());
		break;
	}
}

//--------------------------------------------------------------------------------------
// ピクセルシェーダーを切り替える（第11週-M5。M5-2）
//--------------------------------------------------------------------------------------
void Renderer::SetPixelShaderMode(PixelShaderMode mode)
{
	//【課題】落ち影：影の描き込みの間は、深さを書くシェーダーに固定する（地形のアルファテスト等への切り替えは受け付けない）
	if (m_isShadowPass) {
		return;
	}

	if (mode == PixelShaderMode::AlphaTest) {

		//アルファテスト用シェーダーが作れていないときは何もしない（既定のまま。M5-2）
		//（起動時の作成失敗・失敗注入スイッチのどちらでもここに来る。透過の穴が塞がるだけで落ちはしない）
		if (!m_pPixelShaderAlphaTest) {
			return;
		}

		m_psMode = PixelShaderMode::AlphaTest;
		m_pDeviceContext->PSSetShader(m_pPixelShaderAlphaTest.Get(), NULL, 0);
		return;
	}

	//【第17週-追加】シースルーの3つ
	if (mode == PixelShaderMode::SeeThroughOutside ||
		mode == PixelShaderMode::SeeThroughOutsideAlphaTest ||
		mode == PixelShaderMode::SeeThroughInside) {

		//シースルーが使えないときは何もしない（今のモードのまま）
		//（使えないフレームは誰も Style_SeeThrough にならないので、普通はここに来ない。念のための守り）
		if (!IsSeeThroughAvailable()) {
			return;
		}

		//モードに合うシェーダーを選ぶ
		ID3D11PixelShader* shader = m_pPixelShaderSeeThroughInside.Get();
		if (mode == PixelShaderMode::SeeThroughOutside) {
			shader = m_pPixelShaderSeeThroughOutside.Get();
		}
		else if (mode == PixelShaderMode::SeeThroughOutsideAlphaTest) {
			shader = m_pPixelShaderSeeThroughOutsideAlphaTest.Get();
		}

		//記録してから切り替える（AlphaTest と同じ作法）
		m_psMode = mode;
		m_pDeviceContext->PSSetShader(shader, NULL, 0);
		return;
	}

	//既定
	m_psMode = PixelShaderMode::Default;
	m_pDeviceContext->PSSetShader(m_pPixelShader.Get(), NULL, 0);
}

//--------------------------------------------------------------------------------------
// 欠損用の画像（2×2のマゼンタ・黒の市松模様）を作る（第11週-M5。M5-1）
//--------------------------------------------------------------------------------------
//サンプラーは最近傍補間（第13週-M1）なので、2×2でも引き伸ばされて「大きな4マスの市松模様」に見える。
//それが狙い：ひと目で「画像が無い」と分かる見た目にする
void Renderer::CreateMissingTexture()
{
	//失敗注入スイッチ（_DEBUG限定・既定false）：作成そのものを行わず、失敗したときと同じ状態にする
	if (FAULT_MISSING_TEXTURE_CREATE) {
		ConsoleLogger::Log("[Renderer] 欠損用の画像の作成を失敗注入スイッチで失敗させました（FAULT_MISSING_TEXTURE_CREATE）");
		return;
	}

	//4ピクセル分の色データ（RGBA8。左上マゼンタ・右上黒・左下黒・右下マゼンタ）
	//1ピクセル＝4バイト（R,G,B,A の順）。DXGI_FORMAT_R8G8B8A8_UNORM は「各8bitを0.0～1.0として読む」形式
	const unsigned char pixels[2 * 2 * 4] = {
		255, 0, 255, 255,   0, 0, 0, 255,   //1行目：マゼンタ・黒
		  0, 0,   0, 255, 255, 0, 255, 255, //2行目：黒・マゼンタ
	};

	//テクスチャの作り方の指定（2×2・ミップ無し・シェーダーから読む用途）
	D3D11_TEXTURE2D_DESC texDesc = {};
	texDesc.Width = 2;
	texDesc.Height = 2;
	texDesc.MipLevels = 1;
	texDesc.ArraySize = 1;
	texDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	texDesc.SampleDesc.Count = 1;
	texDesc.SampleDesc.Quality = 0;
	texDesc.Usage = D3D11_USAGE_IMMUTABLE; //作った後は書き換えない
	texDesc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
	texDesc.CPUAccessFlags = 0;
	texDesc.MiscFlags = 0;

	//初期データ（1行のバイト数＝2ピクセル×4バイト）
	D3D11_SUBRESOURCE_DATA initData = {};
	initData.pSysMem = pixels;
	initData.SysMemPitch = 2 * 4;
	initData.SysMemSlicePitch = 0;

	//テクスチャ本体を作る（ローカルのComPtrで受け、SRVを作ったらテクスチャ本体は手放してよい。SRVが参照を保持する）
	ComPtr<ID3D11Texture2D> texture;
	HRESULT hr = m_pDevice->CreateTexture2D(&texDesc, &initData, texture.GetAddressOf());
	if (FAILED(hr)) {
		ConsoleLogger::LogF("[Renderer] 欠損用の画像（テクスチャ）の作成に失敗しました。hr=0x{:08X}", static_cast<unsigned>(hr));
		return;
	}

	//SRV（シェーダーから読むための窓口）を作る。descをnullptrにするとテクスチャの形式をそのまま使う
	hr = m_pDevice->CreateShaderResourceView(texture.Get(), nullptr, m_pMissingTextureSRV.GetAddressOf());
	if (FAILED(hr)) {
		ConsoleLogger::LogF("[Renderer] 欠損用の画像（SRV）の作成に失敗しました。hr=0x{:08X}", static_cast<unsigned>(hr));
		m_pMissingTextureSRV.Reset(); //失敗時は必ず空に戻す（GetMissingTextureSRV()がnullptrを返すように）
		return;
	}
}

//--------------------------------------------------------------------------------------
// アルファテスト用ピクセルシェーダーを作る（第11週-M5。M5-2）
//--------------------------------------------------------------------------------------
void Renderer::CreateAlphaTestPixelShader()
{
	//失敗注入スイッチ（_DEBUG限定・既定false）：作成そのものを行わず、失敗したときと同じ状態にする
	if (FAULT_ALPHA_TEST_SHADER_CREATE) {
		ConsoleLogger::Log("[Renderer] アルファテスト用シェーダーの作成を失敗注入スイッチで失敗させました（FAULT_ALPHA_TEST_SHADER_CREATE）");
		return;
	}

	//既存のピクセルシェーダーと同じ方法（.csoがあれば読み、無ければ実行時にコンパイル）で作る
	HRESULT hr = CreatePixelShader(m_pPixelShaderAlphaTest.GetAddressOf(), "ShadersSrc/PixelShader_AlphaTest.hlsl");
	if (FAILED(hr)) {
		ConsoleLogger::LogF("[Renderer] アルファテスト用シェーダーの作成に失敗しました。既定のシェーダーで続行します。hr=0x{:08X}", static_cast<unsigned>(hr));
		m_pPixelShaderAlphaTest.Reset(); //失敗時は必ず空に戻す（SetPixelShaderMode()が何もしないように）
		return;
	}
}

//--------------------------------------------------------------------------------------
// シースルー用のシェーダー3本と、穴の値の定数バッファを作る（第17週-追加）
//--------------------------------------------------------------------------------------
//★4つのうち1つでも作れなければ、4つとも空に戻す★
//一部だけ作れた状態（殻は抜けるのに線が出ない等）の中途半端な絵にしないため。
//空なら IsSeeThroughAvailable() が false になり、手前の地形は今まで通り線だけで描かれる
void Renderer::CreateSeeThroughResources()
{
	//失敗注入スイッチ（_DEBUG限定・既定false）：作成そのものを行わず、失敗したときと同じ状態にする
	if (FAULT_SEE_THROUGH_SHADER_CREATE) {
		ConsoleLogger::Log("[Renderer] シースルーの作成を失敗注入スイッチで失敗させました（FAULT_SEE_THROUGH_SHADER_CREATE）。手前の地形は線だけで描きます");
		return;
	}

	//失敗したときに4つとも空へ戻し、ログを1回出す小さなラムダ
	//what：何の作成に失敗したか（ログ用）　hr：失敗したときの値
	auto failAll = [](const char* what, HRESULT hr) {
		m_pPixelShaderSeeThroughOutside.Reset();
		m_pPixelShaderSeeThroughOutsideAlphaTest.Reset();
		m_pPixelShaderSeeThroughInside.Reset();
		m_pSeeThroughBuffer.Reset();
		ConsoleLogger::LogF("[Renderer] シースルーの{}の作成に失敗しました。手前の地形は線だけで描きます。hr=0x{:08X}", what, static_cast<unsigned>(hr));
		};

	//シェーダー3本（既存のピクセルシェーダーと同じ方法：.csoがあれば読み、無ければ実行時にコンパイル）
	HRESULT hr = CreatePixelShader(m_pPixelShaderSeeThroughOutside.GetAddressOf(), "ShadersSrc/PixelShader_SeeThroughOutside.hlsl");
	if (FAILED(hr)) {
		failAll("シェーダー（穴の外）", hr);
		return;
	}
	hr = CreatePixelShader(m_pPixelShaderSeeThroughOutsideAlphaTest.GetAddressOf(), "ShadersSrc/PixelShader_SeeThroughOutsideAlphaTest.hlsl");
	if (FAILED(hr)) {
		failAll("シェーダー（穴の外＋アルファテスト）", hr);
		return;
	}
	hr = CreatePixelShader(m_pPixelShaderSeeThroughInside.GetAddressOf(), "ShadersSrc/PixelShader_SeeThroughInside.hlsl");
	if (FAILED(hr)) {
		failAll("シェーダー（穴の中）", hr);
		return;
	}

	//穴の値の定数バッファ（既存の m_pConstantBuffer と同じ作り方。大きさだけ SeeThroughParams）
	D3D11_BUFFER_DESC desc = {};
	desc.ByteWidth = sizeof(SeeThroughParams);   //16バイト
	desc.Usage = D3D11_USAGE_DEFAULT;            //UpdateSubresource で書き換える
	desc.BindFlags = D3D11_BIND_CONSTANT_BUFFER; //定数バッファとして使う
	desc.CPUAccessFlags = 0;
	desc.MiscFlags = 0;
	desc.StructureByteStride = 0;
	hr = m_pDevice->CreateBuffer(&desc, NULL, m_pSeeThroughBuffer.GetAddressOf());
	if (FAILED(hr)) {
		failAll("定数バッファ", hr);
		return;
	}
}

//--------------------------------------------------------------------------------------
// シースルーが使えるか（第17週-追加）
//--------------------------------------------------------------------------------------
bool Renderer::IsSeeThroughAvailable(void)
{
	//4つとも作れていれば使える（1つでも空なら使えない）
	return m_pPixelShaderSeeThroughOutside
		&& m_pPixelShaderSeeThroughOutsideAlphaTest
		&& m_pPixelShaderSeeThroughInside
		&& m_pSeeThroughBuffer;
}

//--------------------------------------------------------------------------------------
// シースルーの穴の値を、ピクセルシェーダーの b1 へ送る（第17週-追加）
//--------------------------------------------------------------------------------------
void Renderer::SetSeeThroughParams(const SeeThroughParams& params)
{
	//使えないときは何もしない
	if (!IsSeeThroughAvailable()) {
		return;
	}

	//定数バッファの中身を書き換える
	m_pDeviceContext->UpdateSubresource(m_pSeeThroughBuffer.Get(), 0, NULL, &params, 0, 0);

	//ピクセルシェーダーの b1 の差し込み口に挿す（挿さないと、シェーダーは中身0＝半径0で穴が開かない）
	m_pDeviceContext->PSSetConstantBuffers(1, 1, m_pSeeThroughBuffer.GetAddressOf());
}

//--------------------------------------------------------------------------------------
//【課題】落ち影：影に使う物を作る
//--------------------------------------------------------------------------------------
//作る物：シャドウマップ（R32_FLOAT の絵と、描く口・読む口）、描き込みの間の深度バッファ、
//　　　　深さを書くピクセルシェーダー、定数バッファ2つ（VS b1・PS b2）
//1つでも作れなければ全部を空に戻す（IsShadowAvailable() が false になり、影が出ないだけ。起動は止めない）
void Renderer::CreateShadowResources()
{
	//失敗した時：ログを出して全部を空に戻す
	auto failAll = [](const char* what, HRESULT hr) {
		ConsoleLogger::LogF("[Renderer] 落ち影の{}を作れませんでした。hr=0x{:08X} 影は出ません。", what, static_cast<unsigned>(hr));
		m_pShadowSRV.Reset();
		m_pShadowRTV.Reset();
		m_pShadowTexture.Reset();
		m_pShadowDSV.Reset();
		m_pShadowDepthTexture.Reset();
		m_pPixelShaderShadowWrite.Reset();
		m_pShadowVSBuffer.Reset();
		m_pShadowPSBuffer.Reset();
		};

	//① 深さを書く絵（授業と同じく R32_FLOAT。8bit の色では奥行きの細かい差が潰れるため、32bit の小数1つで持つ）
	D3D11_TEXTURE2D_DESC texDesc = {};
	texDesc.Width = kShadowMapSize;
	texDesc.Height = kShadowMapSize;
	texDesc.MipLevels = 1;
	texDesc.ArraySize = 1;
	texDesc.Format = DXGI_FORMAT_R32_FLOAT;
	texDesc.SampleDesc.Count = 1;
	texDesc.Usage = D3D11_USAGE_DEFAULT;
	texDesc.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE; //描く先にも、読む絵にもなる
	HRESULT hr = m_pDevice->CreateTexture2D(&texDesc, nullptr, m_pShadowTexture.GetAddressOf());
	if (FAILED(hr)) { failAll("絵", hr); return; }
	hr = m_pDevice->CreateRenderTargetView(m_pShadowTexture.Get(), nullptr, m_pShadowRTV.GetAddressOf());
	if (FAILED(hr)) { failAll("描く口", hr); return; }
	hr = m_pDevice->CreateShaderResourceView(m_pShadowTexture.Get(), nullptr, m_pShadowSRV.GetAddressOf());
	if (FAILED(hr)) { failAll("読む口", hr); return; }

	//② 描き込みの間の深度バッファ（光から見て一番手前の物だけを残すため）
	D3D11_TEXTURE2D_DESC depthDesc = texDesc;
	depthDesc.Format = DXGI_FORMAT_D32_FLOAT;
	depthDesc.BindFlags = D3D11_BIND_DEPTH_STENCIL;
	hr = m_pDevice->CreateTexture2D(&depthDesc, nullptr, m_pShadowDepthTexture.GetAddressOf());
	if (FAILED(hr)) { failAll("深度バッファ", hr); return; }
	hr = m_pDevice->CreateDepthStencilView(m_pShadowDepthTexture.Get(), nullptr, m_pShadowDSV.GetAddressOf());
	if (FAILED(hr)) { failAll("深度バッファの口", hr); return; }

	//③ 深さを書くピクセルシェーダー（既存のピクセルシェーダーと同じ方法：.csoがあれば読み、無ければ実行時にコンパイル）
	hr = CreatePixelShader(m_pPixelShaderShadowWrite.GetAddressOf(), "ShadersSrc/PixelShader_ShadowWrite.hlsl");
	if (FAILED(hr)) { failAll("シェーダー", hr); return; }

	//④ 定数バッファ2つ（既存の m_pConstantBuffer と同じ作り方。大きさだけ違う）
	D3D11_BUFFER_DESC desc = {};
	desc.Usage = D3D11_USAGE_DEFAULT;            //UpdateSubresource で書き換える
	desc.BindFlags = D3D11_BIND_CONSTANT_BUFFER; //定数バッファとして使う
	desc.ByteWidth = sizeof(ShadowVSParams);     //64バイト
	hr = m_pDevice->CreateBuffer(&desc, nullptr, m_pShadowVSBuffer.GetAddressOf());
	if (FAILED(hr)) { failAll("頂点シェーダーの定数バッファ", hr); return; }
	desc.ByteWidth = sizeof(ShadowReceiveParams); //32バイト
	hr = m_pDevice->CreateBuffer(&desc, nullptr, m_pShadowPSBuffer.GetAddressOf());
	if (FAILED(hr)) { failAll("ピクセルシェーダーの定数バッファ", hr); return; }

	ConsoleLogger::LogF("[Renderer] 落ち影：シャドウマップ {}x{} を作りました", kShadowMapSize, kShadowMapSize);
}

//--------------------------------------------------------------------------------------
//【課題】落ち影：影に使う物が全部作れているか
//--------------------------------------------------------------------------------------
bool Renderer::IsShadowAvailable(void)
{
	return m_pShadowRTV && m_pShadowSRV && m_pShadowDSV && m_pPixelShaderShadowWrite && m_pShadowVSBuffer && m_pShadowPSBuffer;
}

//--------------------------------------------------------------------------------------
//【課題】落ち影：影の描き込みを始める（図K-5 の ⓪）
//--------------------------------------------------------------------------------------
void Renderer::BeginShadowPass(const DirectX::XMMATRIX& lightView, const DirectX::XMMATRIX& lightProj)
{
	if (!IsShadowAvailable()) {
		return;
	}

	//1. シャドウマップを読む口を外す（同じ絵を「読む」と「描く」に同時には使えないため。前のフレームの地形が挿したまま）
	ID3D11ShaderResourceView* nullSrv = nullptr;
	m_pDeviceContext->PSSetShaderResources(1, 1, &nullSrv);

	//2. 光のカメラの行列を覚える（GetProjectionMatrix()・cls_Camera::BuildRenderViewMatrix() が返す）
	DirectX::XMStoreFloat4x4(&m_shadowLightView, lightView);
	DirectX::XMStoreFloat4x4(&m_shadowLightProj, lightProj);

	//3. 描く先をシャドウマップに替え、一番奥（1.0）で塗る（何も無い所＝遮る物が無い）
	m_pDeviceContext->OMSetRenderTargets(1, m_pShadowRTV.GetAddressOf(), m_pShadowDSV.Get());
	const float clearDepth[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
	m_pDeviceContext->ClearRenderTargetView(m_pShadowRTV.Get(), clearDepth);
	m_pDeviceContext->ClearDepthStencilView(m_pShadowDSV.Get(), D3D11_CLEAR_DEPTH, 1.0f, 0);

	//4. ビューポートをシャドウマップの大きさにする
	D3D11_VIEWPORT vp = {};
	vp.Width = static_cast<float>(kShadowMapSize);
	vp.Height = static_cast<float>(kShadowMapSize);
	vp.MaxDepth = 1.0f;
	m_pDeviceContext->RSSetViewports(1, &vp);

	//5. 深度は「テスト＋書き込み」、シェーダーは深さを書く物、カリングはなし（★この後は 6. の印で固定される★）
	SetDepthMode(DepthMode_TestWrite);
	SetCullMode(CullMode_None);
	m_pDeviceContext->PSSetShader(m_pPixelShaderShadowWrite.Get(), NULL, 0);

	//6. 描き込みの途中の印を立てる（ここから先の SetDepthMode・SetPixelShaderMode は受け付けない）
	m_isShadowPass = true;
}

//--------------------------------------------------------------------------------------
//【課題】落ち影：影の描き込みを終える（描く先・ビューポート・シェーダーを元に戻す）
//--------------------------------------------------------------------------------------
void Renderer::EndShadowPass(void)
{
	if (!m_isShadowPass) {
		return;
	}

	//1. 印を下ろす（ここから先は、いつも通りの切り替えを受け付ける）
	m_isShadowPass = false;

	//2. 描く先を画面（いつものキャンバスと深度バッファ）に戻す
	m_pDeviceContext->OMSetRenderTargets(1, m_pRenderTargetView.GetAddressOf(), m_pDepthStencilView.Get());

	//3. ビューポート・シェーダー・カリング・深度をいつもに戻す
	m_pDeviceContext->RSSetViewports(1, &m_viewport);
	SetPixelShaderMode(PixelShaderMode::Default);
	SetCullMode(CullMode_Back);
	SetDepthMode(DepthMode_None);
}

//--------------------------------------------------------------------------------------
//【課題】落ち影：影を受ける描画を始める（フェーズ② の頭）
//--------------------------------------------------------------------------------------
void Renderer::BeginShadowReceive(const DirectX::XMMATRIX& viewToLight, const ShadowReceiveParams& params)
{
	if (!IsShadowAvailable()) {
		return;
	}

	//1. 頂点シェーダーの b1：カメラから見た位置 → 光のカメラから見た位置（HLSL は列で読むので転置して送る。既存の行列と同じ）
	ShadowVSParams vsParams;
	vsParams.matrixViewToLight = DirectX::XMMatrixTranspose(viewToLight);
	m_pDeviceContext->UpdateSubresource(m_pShadowVSBuffer.Get(), 0, NULL, &vsParams, 0, 0);
	m_pDeviceContext->VSSetConstantBuffers(1, 1, m_pShadowVSBuffer.GetAddressOf());

	//2. ピクセルシェーダーの b2：影の値（入・バイアス・濃さ・ぼかし）
	m_pDeviceContext->UpdateSubresource(m_pShadowPSBuffer.Get(), 0, NULL, &params, 0, 0);
	m_pDeviceContext->PSSetConstantBuffers(2, 1, m_pShadowPSBuffer.GetAddressOf());

	//3. ピクセルシェーダーの t1：シャドウマップ
	m_pDeviceContext->PSSetShaderResources(1, 1, m_pShadowSRV.GetAddressOf());
}

//--------------------------------------------------------------------------------------
//【課題】落ち影：影を受ける描画を終える（フェーズ② の終わり。この後のキャラ・UI は影を受けない）
//--------------------------------------------------------------------------------------
void Renderer::EndShadowReceive(void)
{
	if (!IsShadowAvailable()) {
		return;
	}

	//影を切にした値を送る（シェーダーは 1.0 を掛ける＝今までと同じ色）
	ShadowReceiveParams off;
	m_pDeviceContext->UpdateSubresource(m_pShadowPSBuffer.Get(), 0, NULL, &off, 0, 0);

	//シャドウマップを外す（次のフレームの描き込みで、描く先にするため）
	ID3D11ShaderResourceView* nullSrv = nullptr;
	m_pDeviceContext->PSSetShaderResources(1, 1, &nullSrv);
}

//--------------------------------------------------------------------------------------
// DirectXの解放（終了処理）を行う
//--------------------------------------------------------------------------------------
void Renderer::RendererUninit() {

	//【St1】会話の文字の部品を一番先に手放す（D2Dがスワップチェーンの面を握っているので、デバイスより先に）
	g_UiSystem.Shutdown();

	//第11週-M5：欠損用の画像・アルファテスト用シェーダーを明示的に手放す
	//（ComPtrなので放っておいても解放されるが、デバイスより先に手放す意図をはっきりさせるために書いておく）
	m_pMissingTextureSRV.Reset();
	m_pPixelShaderAlphaTest.Reset();

	//【第17週-追加】シースルー用のシェーダー3本と定数バッファも、同じ理由で明示的に手放す
	m_pPixelShaderSeeThroughOutside.Reset();
	m_pPixelShaderSeeThroughOutsideAlphaTest.Reset();
	m_pPixelShaderSeeThroughInside.Reset();
	m_pSeeThroughBuffer.Reset();

	//【課題】落ち影：影に使う物も、同じ理由で明示的に手放す
	m_pShadowSRV.Reset();
	m_pShadowRTV.Reset();
	m_pShadowTexture.Reset();
	m_pShadowDSV.Reset();
	m_pShadowDepthTexture.Reset();
	m_pPixelShaderShadowWrite.Reset();
	m_pShadowVSBuffer.Reset();
	m_pShadowPSBuffer.Reset();

	//ImGuiが初期化済みだった場合のみ、後片付けを行う
	//デバイス（m_pDevice等）が解放される前に、必ずこのタイミングで呼ぶ
	if (m_bImGuiInitialized) {
		//DirectX11側のリソース解放
		ImGui_ImplDX11_Shutdown();
		//Win32側のフック解除
		ImGui_ImplWin32_Shutdown();
		//ImGui本体のコンテキスト破棄
		ImGui::DestroyContext();

		//imgui.iniが残っていた場合、次回起動時に古い設定を拾わないよう削除する
		//（IniFilename = nullptrで今後の書き出しは止めているが、過去に生成済みのファイルは別途消す必要がある）
		if (std::filesystem::exists("imgui.ini")) {
			std::filesystem::remove("imgui.ini");
		}

		//後片付け済みなのでフラグを戻しておく
		m_bImGuiInitialized = false;
	}

	// ※DirectXの各機能は作成した後、アプリ終了時に必ず解放しなければならない
	if (m_pDeviceContext) m_pDeviceContext->ClearState();

}

//--------------------------------------------------------------------------------------
// ImGuiの初期化を行う
//--------------------------------------------------------------------------------------
//staticメンバ変数の実体を用意する（他のstaticメンバと同じ並びに書く）
bool Renderer::m_bImGuiInitialized = false;
bool Renderer::InitImGui(HWND hwnd)
{
	//ImGuiのバージョンとヘッダーの整合性をチェックする（不一致があればアサートで止まる）
	IMGUI_CHECKVERSION();

	//ImGuiの内部状態（コンテキスト）を作成する
	ImGui::CreateContext();

	//imgui.iniの自動読み書きを無効化する
	//（今回のUIは全部コード側で位置を毎フレーム固定するオーバーレイなので、設定ファイルへの永続化は不要）
	ImGui::GetIO().IniFilename = nullptr;

	//見た目のスタイルをダークテーマにする（お好みで変更可）
	ImGui::StyleColorsDark();

	//日本語フォントを読み込み、以降ImGuiで日本語を表示できるようにする
	{
		//IO構造体への参照を取得（フォント関連の設定はここにぶら下がっている）
		ImGuiIO& io = ImGui::GetIO();

		//ImGui標準の日本語文字範囲（ひらがな・カタカナ・常用漢字相当）を取得
		const ImWchar* jpRanges = io.Fonts->GetGlyphRangesJapanese();

		//プロジェクト同梱の日本語フォントを、上で取得した文字範囲付きで読み込む
		ImFont* jpFont = io.Fonts->AddFontFromFileTTF(JP_FONT_PATH, JP_FONT_SIZE, nullptr, jpRanges);

		//読み込みに失敗した場合（パス誤り・ファイル欠損等）は、ログを残しつつ標準フォントにフォールバックする
		if (jpFont == nullptr) {
			ConsoleLogger::Log("[Renderer] 日本語フォントの読み込みに失敗しました。標準フォントで続行します。");
			io.Fonts->AddFontDefault();
		}
	}

	//Win32側の初期化。ウィンドウハンドルを渡す
	if (!ImGui_ImplWin32_Init(hwnd)) {
		//失敗した場合はログに残してfalseを返す
		return false;
	}

	//DirectX11側の初期化。既存のデバイス・コンテキストをそのまま渡す
	if (!ImGui_ImplDX11_Init(m_pDevice.Get(), m_pDeviceContext.Get())) {
		//失敗した場合はログに残してfalseを返す
		return false;
	}

	//ここまで来ていれば初期化成功
	return true;
}

//--------------------------------------------------------------------------------------
// シェーダーをファイル拡張子に合わせてコンパイル
//--------------------------------------------------------------------------------------
HRESULT CompileShader(const char* szFileName, LPCSTR szEntryPoint, LPCSTR szShaderModel, void** ppShaderObject, int* pShaderObjectSize)
{
	//拡張子csoのファイル名を作成
	char csoFileName[256];
	const char* dot = strrchr(szFileName, '.');  // 最後の '.' を探す
	if (dot) {
		int basenameLen = static_cast<int>(dot - szFileName);
		strncpy(csoFileName, szFileName, basenameLen); // 拡張子がある場合は拡張子を除いたファイル名をコピー
		csoFileName[basenameLen] = '\0';   // 終端文字を追加
	}
	else {
		strcpy(csoFileName, szFileName);   // 拡張子がない場合はそのままコピー
	}
	strcat(csoFileName, ".cso");// ".cso" 拡張子を付加

	//csoファイルがあれば開く
	FILE* fp;
	int ret = fopen_s(&fp, csoFileName, "rb");
	if (ret == 0)
	{
		// ファイルサイズを取得
		fseek(fp, 0, SEEK_END);
		int size = ftell(fp);
		fseek(fp, 0, SEEK_SET);

		// バイナリデータを読み込み用にメモリ確保
		unsigned char* byteArray = new unsigned char[size];
		fread(byteArray, size, 1, fp);
		fclose(fp);

		// 呼び出し元にポインタとサイズを渡す
		*ppShaderObject = byteArray;
		*pShaderObjectSize = size;
	}
	//csoファイルがなければhlslファイルをコンパイルする
	else
	{
		HRESULT hr = S_OK;
		WCHAR	filename[512];
		size_t 	wLen = 0;
		int err = 0;

		// 文字コードを Shift-JIS → UTF-16 に変換
		setlocale(LC_ALL, "japanese");  // ロケールを設定（Windows特有）
		err = mbstowcs_s(&wLen, filename, 512, szFileName, _TRUNCATE);

		// シェーダーコンパイルオプションを設定
		DWORD dwShaderFlags = D3DCOMPILE_ENABLE_STRICTNESS;
#if defined( DEBUG ) || defined( _DEBUG )
		dwShaderFlags |= D3DCOMPILE_DEBUG; // デバッグビルドの場合はデバッグ情報も含める
#endif

		// コンパイル結果およびエラー情報格納用のBlob
		ID3DBlob* pErrorBlob = nullptr;
		ID3DBlob* pBlob = nullptr;

		// HLSLファイルをコンパイル
		hr = D3DCompileFromFile(
			filename,							// ファイル名
			nullptr,							// マクロ定義なし
			D3D_COMPILE_STANDARD_FILE_INCLUDE,	// #include 対応
			szEntryPoint,						// エントリーポイント名
			szShaderModel,						// シェーダーモデル
			dwShaderFlags,						// コンパイルフラグ
			0,									// エフェクトフラグ
			&pBlob,								// 成功時のコンパイル結果
			&pErrorBlob);						// コンパイルエラー出力

		// コンパイル失敗時のエラーメッセージを表示
		if (FAILED(hr))
		{
			if (pErrorBlob != nullptr) {
				MessageBoxA(NULL, (char*)pErrorBlob->GetBufferPointer(), "Error", MB_OK);
			}
			if (pErrorBlob) pErrorBlob->Release();
			if (pBlob)(pBlob)->Release();
			return E_FAIL;
		}

		// エラーブロブがあれば解放
		if (pErrorBlob) pErrorBlob->Release();

		// コンパイル成功時のバイナリデータを呼び出し元に渡す
		*ppShaderObject = (pBlob)->GetBufferPointer();
		*pShaderObjectSize = static_cast<int>((pBlob)->GetBufferSize());
	}

	return S_OK;
}

//--------------------------------------------------------------------------------------
// 頂点シェーダーオブジェクトを生成する
//--------------------------------------------------------------------------------------
HRESULT CreateVertexShader(ID3D11VertexShader** ppVertexShader, ID3D11InputLayout** ppVertexLayout, D3D11_INPUT_ELEMENT_DESC* pLayout, unsigned int numElements, const char* szFileName)
{
	void* ShaderObject;
	int	ShaderObjectSize;

	// ファイルの拡張子に合わせてコンパイル
	HRESULT hr = CompileShader(szFileName, "main", "vs_5_0", &ShaderObject, &ShaderObjectSize);
	if (FAILED(hr)) return E_FAIL;

	// デバイスを使って頂点シェーダーを作成
	hr = Renderer::GetDevice()->CreateVertexShader(ShaderObject, ShaderObjectSize, NULL, ppVertexShader);

	// デバイスを使って頂点レイアウトを作成
	Renderer::GetDevice()->CreateInputLayout(pLayout, numElements, ShaderObject, ShaderObjectSize, ppVertexLayout);

	return S_OK;
}

//--------------------------------------------------------------------------------------
// ピクセルシェーダーオブジェクトを生成する
//--------------------------------------------------------------------------------------
HRESULT CreatePixelShader(ID3D11PixelShader** ppPixelShader, const char* szFileName)
{
	void* ShaderObject;
	int	ShaderObjectSize;

	// ファイルの拡張子に合わせてコンパイル
	HRESULT hr = CompileShader(szFileName, "main", "ps_5_0", &ShaderObject, &ShaderObjectSize);
	if (FAILED(hr)) return hr;

	// ピクセルシェーダーを生成
	hr = Renderer::GetDevice()->CreatePixelShader(ShaderObject, ShaderObjectSize, nullptr, ppPixelShader);
	if (FAILED(hr)) return hr;

	return S_OK;
}
