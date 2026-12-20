#pragma once

#include <d3d11.h>  // DirectX11を使うためのヘッダーファイル
#include <wrl/client.h>
#include <io.h>
#include <vector>
#include <DirectXMath.h> //数学関係
#include "NonCopyable.h"

#pragma comment(lib,"d3d11.lib")

//ImGuiのヘッダーファイルを読み込む
//本体機能
#include "imgui/imgui.h"
//Win32（ウィンドウメッセージ）連携用バックエンド
#include "imgui/imgui_impl_win32.h"
//DirectX11連携用バックエンド
#include "imgui/imgui_impl_dx11.h"


// 構造体の定義
// 頂点データを表す構造体
struct Vertex {
	// 頂点の位置座標
	float x, y, z;

	float r, g, b, a;

	//テクスチャ座標(UV座標)
	float u, v;
};

//定数バッファ用構造体
struct ConstBuffer {
	//頂点カラー行列
	DirectX::XMFLOAT4 color;
	//UV座標行列
	DirectX::XMMATRIX matrixTex;
	//プロジェクション変換行列
	DirectX::XMMATRIX matrixProj;
	//ワールド変換行列
	DirectX::XMMATRIX matrixWorld;
};

// デバイス＝DirectXの各種機能を作る ※ID3D11で始まるポインタ型の変数は、解放する必要がある

// Direct3D解放の簡略化マクロ
#define SAFE_RELEASE(p) { if( NULL != p ) { p->Release(); p = NULL; } }

//投影モード（第13週-M1）
//エディタ・タイトル・結果画面は正射影、インゲームのワールド描画は透視投影を使う
enum ProjectionMode {
	Projection_Ortho2D,      //正射影。奥行きで大きさが変わらない
	Projection_Perspective3D,//透視投影。奥にあるものほど小さく映る
};

//深度モード（第13週-M1）
//★分類の基準は「半透明かどうか」ではなく「他を隠してよいかどうか」★
enum DepthMode {
	DepthMode_None,      //深度を一切使わない。前後は描画順で決まる（背景・UI・エディタ）
	DepthMode_TestWrite, //他に隠され、かつ他を隠してよいもの（地形の立方体・アウトライン殻・12辺ライン）
	DepthMode_TestOnly,  //他に隠されるが、自分は他を隠さないもの（半透明全般）
};

//カリングモード（第13週-M1）
enum CullMode {
	CullMode_Back, //背面カリング。通常描画用（DirectXのデフォルトと同じ）
	CullMode_Front,//前面カリング。背面法アウトラインの殻用
	CullMode_None, //カリングなし。巻き順の検証用（デバッグ）
};

//ピクセルシェーダーの種類（第11週-M5。M5-2）
//C++20の補足：enum classは「スコープ付き列挙型」。値を使うときは必ず PixelShaderMode::Default のように
//型名を付けるため、他の列挙型（CullMode等）の値と混ざらない。既存のenumと違い、intへ暗黙には変換されない
enum class PixelShaderMode {
	Default,   //既定のピクセルシェーダー（PixelShader.hlsl）。UI・背景・キャラ・殻・輪郭線など
	AlphaTest, //地形専用のアルファテスト（PixelShader_AlphaTest.hlsl）。インゲームの地形の本体を描く間だけ
	SeeThroughOutside,          //【第17週-追加】穴の外だけ描く（PixelShader_SeeThroughOutside.hlsl）。殻・ギミックの本体
	SeeThroughOutsideAlphaTest, //【第17週-追加】穴の外だけ＋アルファテスト（PixelShader_SeeThroughOutsideAlphaTest.hlsl）。地形の本体
	SeeThroughInside,           //【第17週-追加】穴の中だけ描く（PixelShader_SeeThroughInside.hlsl）。12辺ライン
};

//【第17週-追加】シースルーの穴の値（ピクセルシェーダーの定数バッファ b1 に送る）
//★HLSL の SeeThroughCommon.hlsli の cbuffer SeeThroughBuffer と同じ並び。片方を変えたら両方直すこと★
//GPUは名前ではなく「何バイト目か」で読むため、float を4つ、この順で並べる（合計16バイト）
struct SeeThroughParams {
	float centerX = 0.0f;   //穴の中心X（画面のピクセル。左が0）
	float centerY = 0.0f;   //穴の中心Y（画面のピクセル。上が0、下が＋）
	float radius = 0.0f;    //穴の半径（ピクセル。0＝穴なし）
	float edgeWidth = 0.0f; //縁のディザの帯の幅（ピクセル）
};

//定数バッファの大きさは16バイトの倍数でないと作れないので、ビルドの時に確かめる
static_assert(sizeof(SeeThroughParams) % 16 == 0, "SeeThroughParams：定数バッファの大きさは16バイトの倍数にすること");

//【課題】落ち影：頂点シェーダーの b1 に送る影の行列（VertexShader.hlsl の ShadowVSBuffer と同じ並び）
//「カメラの逆 × 光のカメラ × 光の投影」。カメラから見た位置に掛けると、光のカメラから見た位置になる
struct ShadowVSParams {
	DirectX::XMMATRIX matrixViewToLight;
};

//【課題】落ち影：ピクセルシェーダーの b2 に送る影の値
//★HLSL の ShadowCommon.hlsli の cbuffer ShadowReceiveBuffer と同じ並び。片方を変えたら両方直すこと★
struct ShadowReceiveParams {
	float enabled = 0.0f;   //1＝影を調べる／0＝調べない（今までと同じ色）
	float bias = 0.0f;      //比べる深さを手前に寄せる量（縞模様＝シャドウアクネを防ぐ）
	float darkness = 1.0f;  //影の中の明るさ（0.55 なら 55%）
	float pcfRadius = 0.0f; //ぼかしの広さ（0＝くっきり／1＝3×3／2＝5×5）
	float texelSize = 0.0f; //シャドウマップの1ドットの大きさ（UV）
	float padding[3] = {};  //16バイトの倍数にするための詰め物
};
static_assert(sizeof(ShadowReceiveParams) % 16 == 0, "ShadowReceiveParams：定数バッファの大きさは16バイトの倍数にすること");

class Renderer : public  NonCopyable
{
private:
	//Direct3Dのバージョン
	static D3D_FEATURE_LEVEL m_FeatureLevel;

	//ComPtr<...>はスマートポインタであり、自動的にグラフィックボードのメモリを綺麗に解放

	// デバイス＝DirectXの各種機能を作る ※ID3D11で始まるポインタ型の変数は、解放する必要がある
	static Microsoft::WRL::ComPtr<ID3D11Device> m_pDevice;
	// コンテキスト＝描画関連を司る機能
	static Microsoft::WRL::ComPtr<ID3D11DeviceContext> m_pDeviceContext;
	// スワップチェイン＝ダブルバッファ機能
	static Microsoft::WRL::ComPtr<IDXGISwapChain> m_pSwapChain;
	// レンダーターゲット＝描画先を表す機能
	static Microsoft::WRL::ComPtr<ID3D11RenderTargetView> m_pRenderTargetView;
	// デプスバッファ
	static Microsoft::WRL::ComPtr<ID3D11DepthStencilView> m_pDepthStencilView;
	// インプットレイアウト
	static Microsoft::WRL::ComPtr<ID3D11InputLayout> m_pInputLayout;
	// 頂点シェーダーオブジェクト
	static Microsoft::WRL::ComPtr<ID3D11VertexShader> m_pVertexShader;
	// ピクセルシェーダーオブジェクト
	static Microsoft::WRL::ComPtr<ID3D11PixelShader> m_pPixelShader;
	// サンプラー用変数
	static Microsoft::WRL::ComPtr<ID3D11SamplerState> m_pSampler;
	//定数バッファ用変数
	static Microsoft::WRL::ComPtr<ID3D11Buffer> m_pConstantBuffer;
	//ブレンドステート用変数（アルファブレンディング）
	static Microsoft::WRL::ComPtr<ID3D11BlendState> m_pBlendState;

	//深度ステンシルステート3種（第13週-M1）
	static Microsoft::WRL::ComPtr<ID3D11DepthStencilState> m_pDepthStateNone;      //深度なし
	static Microsoft::WRL::ComPtr<ID3D11DepthStencilState> m_pDepthStateTestWrite; //テスト＋書き込み
	static Microsoft::WRL::ComPtr<ID3D11DepthStencilState> m_pDepthStateTestOnly;  //テストのみ

	//ラスタライザステート3種（第13週-M1）
	static Microsoft::WRL::ComPtr<ID3D11RasterizerState> m_pRasterStateBack;  //背面カリング（通常）
	static Microsoft::WRL::ComPtr<ID3D11RasterizerState> m_pRasterStateFront; //前面カリング（殻用）
	static Microsoft::WRL::ComPtr<ID3D11RasterizerState> m_pRasterStateNone;  //カリングなし（検証用）

	//現在の投影モード（第13週-M1）
	//各描画フェーズの先頭でSetProjectionMode()により毎フレーム設定される
	static ProjectionMode m_projectionMode;

	//現在のカリングモード（第13週-M1）
	static CullMode m_cullMode;

	//第11週-M5（M5-1）：欠損用の画像（2×2のマゼンタ・黒の市松模様）のSRV
	//見つからない外部画像・未使用の枠・読み込みに失敗した内蔵画像を描くときに使う。
	//作成に失敗したときは空（nullptr）のまま。終了時はComPtrが自動で解放する
	static Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_pMissingTextureSRV;

	//第11週-M5（M5-2）：地形専用のアルファテスト用ピクセルシェーダー
	//作成に失敗したときは空（nullptr）のまま。そのときSetPixelShaderMode()は何もしない（既定のまま）
	static Microsoft::WRL::ComPtr<ID3D11PixelShader> m_pPixelShaderAlphaTest;

	//第11週-M5（M5-2）：現在のピクセルシェーダーの種類（SetCullMode()のm_cullModeと同じ作法で記録する）
	static PixelShaderMode m_psMode;

	//【第17週-追加】シースルー用のピクセルシェーダー3本（穴の外／穴の外＋アルファテスト／穴の中）
	//4つ（下の定数バッファを含む）のうち1つでも作れなければ、4つとも空（nullptr）に戻す
	static Microsoft::WRL::ComPtr<ID3D11PixelShader> m_pPixelShaderSeeThroughOutside;
	static Microsoft::WRL::ComPtr<ID3D11PixelShader> m_pPixelShaderSeeThroughOutsideAlphaTest;
	static Microsoft::WRL::ComPtr<ID3D11PixelShader> m_pPixelShaderSeeThroughInside;

	//【第17週-追加】シースルーの穴の値の定数バッファ（ピクセルシェーダーの b1。中身は SeeThroughParams）
	static Microsoft::WRL::ComPtr<ID3D11Buffer> m_pSeeThroughBuffer;

	//【第17週-追加】シースルー用のシェーダー3本と定数バッファを作る
	//（RendererInit()から呼ぶ。1つでも失敗したら4つとも空。RendererInit()自体は失敗にしない）
	static void CreateSeeThroughResources();

	//第11週-M5（M5-1）：欠損用の画像を作る（RendererInit()から呼ぶ。失敗してもRendererInit()自体は失敗にしない）
	static void CreateMissingTexture();

	//第11週-M5（M5-2）：アルファテスト用シェーダーを作る（RendererInit()から呼ぶ。失敗してもRendererInit()自体は失敗にしない）
	static void CreateAlphaTestPixelShader();

	//ビューポート設定を保持しておく（第13週-M1）
	//ImGuiがビューポートを変更する可能性があるため、毎フレーム再設定するのに使う
	static D3D11_VIEWPORT m_viewport;


	//ImGuiの初期化に成功したかどうかを覚えておくフラグ
	//失敗している場合、後続のNewFrame/Render/Shutdownを呼ばないようにするために使う
	static bool m_bImGuiInitialized;

	//----- 【課題】落ち影 -----
	//シャドウマップの1辺のドット数（2048 なら、光のカメラの範囲 2600 ピクセルを 1ドット約1.3ピクセルで持つ）
	static constexpr UINT kShadowMapSize = 2048;
	static Microsoft::WRL::ComPtr<ID3D11Texture2D> m_pShadowTexture;           //深さを書く絵（R32_FLOAT）
	static Microsoft::WRL::ComPtr<ID3D11RenderTargetView> m_pShadowRTV;        //↑に描くための口
	static Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_pShadowSRV;      //↑を読むための口
	static Microsoft::WRL::ComPtr<ID3D11Texture2D> m_pShadowDepthTexture;      //影の描き込みの間の深度バッファ
	static Microsoft::WRL::ComPtr<ID3D11DepthStencilView> m_pShadowDSV;        //↑の口
	static Microsoft::WRL::ComPtr<ID3D11PixelShader> m_pPixelShaderShadowWrite; //深さを書くピクセルシェーダー
	static Microsoft::WRL::ComPtr<ID3D11Buffer> m_pShadowVSBuffer;             //頂点シェーダーの b1（ShadowVSParams）
	static Microsoft::WRL::ComPtr<ID3D11Buffer> m_pShadowPSBuffer;             //ピクセルシェーダーの b2（ShadowReceiveParams）
	static bool m_isShadowPass;                    //影の描き込みの途中か
	static DirectX::XMFLOAT4X4 m_shadowLightView;  //光のカメラ（ビュー行列）
	static DirectX::XMFLOAT4X4 m_shadowLightProj;  //光のカメラ（正射影の行列）

	//影に使う物を作る（RendererInit()から呼ぶ。失敗しても起動は止めない＝影が出ないだけ）
	static void CreateShadowResources();

public:
	// 関数のプロトタイプ宣言
	static HRESULT RendererInit(HWND hwnd);
	static void    RendererDrawStart();
	static void    RendererDrawEnd();
	static void    RendererUninit();

	static ID3D11Device* GetDevice(void) { return m_pDevice.Get(); }
	static ID3D11DeviceContext* GetDeviceContext(void) { return m_pDeviceContext.Get(); }
	static ID3D11Buffer* GetConstantBuffer(void) { return m_pConstantBuffer.Get(); }

	//投影モードを設定する（第13週-M1）
	//★シーン遷移時ではなく、各描画フェーズの先頭で毎フレーム呼ぶこと★
	//シーン遷移の判定は固定ステップ側で行われるのに対し描画は可変フレーム側なので、
	//描画に関わる状態は描画側で設定するのが唯一安全
	static void SetProjectionMode(ProjectionMode mode) { m_projectionMode = mode; }

	//現在の投影モードを取得する（cls_Object::Draw()がカメラZの適用可否を判断するのに使う）
	static ProjectionMode GetProjectionMode(void) { return m_projectionMode; }

	//現在の投影モードに応じた投影行列を返す（第13週-M1）
	//各描画クラスはこれを呼ぶだけにして、自前で行列を作らないこと
	static DirectX::XMMATRIX GetProjectionMatrix(void);

	//【AL-6 13A2】今の描画モードに関係なく、透視投影の行列を返す（GetProjectionMatrix() は透視投影の時にこれを呼ぶ）
	//必殺技の画面判定（描画の外で、インゲームのカメラで画面に映っているかを調べる）が直接使う
	static DirectX::XMMATRIX GetPerspectiveProjectionMatrix(void);

	//深度モードを切り替える（第13週-M1）
	static void SetDepthMode(DepthMode mode);

	//カリングモードを切り替える（第13週-M1）
	static void SetCullMode(CullMode mode);

	//現在のカリングモードを取得する（第13週-M1 Step10の検証用）
	//デバッグキーでの切り替え表示に使う
	static CullMode GetCullMode(void) { return m_cullMode; }

	//第11週-M5（M5-1）：欠損用の画像（マゼンタ・黒の市松模様）のSRVを取得する
	//作成に失敗していればnullptrを返す。返ったポインタをRelease()しないこと（所有者はRenderer）
	static ID3D11ShaderResourceView* GetMissingTextureSRV(void) { return m_pMissingTextureSRV.Get(); }

	//第11週-M5（M5-2）：ピクセルシェーダーを「既定／アルファテスト」で切り替える
	//アルファテスト用シェーダーが作れていない（空）ときは、AlphaTestを渡されても何もしない（既定のまま）
	//★RendererDrawStart()で毎フレーム既定へ戻す。使うのはインゲームの地形の本体を描く間だけ★
	static void SetPixelShaderMode(PixelShaderMode mode);

	//現在のピクセルシェーダーの種類を取得する（検証用）
	static PixelShaderMode GetPixelShaderMode(void) { return m_psMode; }

	//【第17週-追加】シースルーが使えるか（シェーダー3本と定数バッファの4つとも作れていれば true）
	//false のとき、手前の不透明な物は今まで通り線だけで描く（StageData::PrepareSeeThroughForFrame() が見る）
	static bool IsSeeThroughAvailable(void);

	//【第17週-追加】シースルーの穴の値を、ピクセルシェーダーの b1 へ送る（使えない時は何もしない）
	//★フェーズ②の頭で1フレームに1回呼ぶ（StageData::PrepareSeeThroughForFrame()）★
	static void SetSeeThroughParams(const SeeThroughParams& params);

	//ImGuiの初期化専用関数
	//RendererInit()の中から、デバイス・コンテキスト生成が終わった後に呼ぶ
	static bool InitImGui(HWND hwnd);

	//【AL-1 Act17】ImGuiが初期化済みかどうかを返す
	//cls_Input::IsGameInputBlockedByUI() が、初期化前に ImGui::GetIO() を呼ばないようにするために使う
	static bool IsImGuiInitialized(void) { return m_bImGuiInitialized; }

	//----- 【課題】落ち影 -----
	//影に使う物が全部作れているか（false なら影の描き込み・受けは何もしない）
	static bool IsShadowAvailable(void);

	//影の描き込みを始める／終える（StageData::Draw() の頭で、影を落とす物を描く前後に呼ぶ）
	//★始めてから終えるまでの間★
	//　・GetProjectionMatrix() と cls_Camera::BuildRenderViewMatrix() は光のカメラの行列を返す（物の側の描画コードはそのまま）
	//　・描画先はシャドウマップ、ピクセルシェーダーは深さを書く物、深度はテスト＋書き込みに固定（物の側からの切り替えは受け付けない）
	static void BeginShadowPass(const DirectX::XMMATRIX& lightView, const DirectX::XMMATRIX& lightProj);
	static void EndShadowPass(void);

	//影の描き込みの途中か（PlayableCharacter・BoneSkeleton が、描き込みの時だけ揺れもの・原寸の描き方を飛ばすのに使う）
	static bool IsShadowPass(void) { return m_isShadowPass; }

	//光のカメラのビュー行列（影の描き込みの間、cls_Camera::BuildRenderViewMatrix() がこれを返す）
	static DirectX::XMMATRIX GetShadowLightView(void) { return DirectX::XMLoadFloat4x4(&m_shadowLightView); }

	//影を受ける描画を始める／終える（フェーズ② の地形の前後で呼ぶ）
	//始める：影の行列（VS b1）・影の値（PS b2）・シャドウマップ（PS t1）を挿す／終える：影を切にしてシャドウマップを外す
	static void BeginShadowReceive(const DirectX::XMMATRIX& viewToLight, const ShadowReceiveParams& params);
	static void EndShadowReceive(void);

	//シャドウマップの絵（Debug の窓で確かめる用。作れていなければ nullptr）
	static ID3D11ShaderResourceView* GetShadowMapSRV(void) { return m_pShadowSRV.Get(); }

	//シャドウマップの1辺のドット数
	static UINT GetShadowMapSize(void) { return kShadowMapSize; }
};