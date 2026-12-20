#include "../../headerFolder/textUtility/UiRenderer.h"

#include <d2d1.h>
#include <dwrite.h>
#include <dxgi.h>
#include <string.h>   // wcsrchr, wcsncpy_s

#pragma comment(lib, "d2d1.lib")
#pragma comment(lib, "dwrite.lib")
#pragma comment(lib, "dxgi.lib")

#include "../../headerFolder/System/ConsoleLogger.h" //【St1】ログはコンソールへ


// ファイル存在確認
static bool FileExistsW_(const wchar_t* path)
{
	// 属性取得
	DWORD attr = GetFileAttributesW(path);

	// 存在し、かつディレクトリではない
	return (attr != INVALID_FILE_ATTRIBUTES) &&
		((attr & FILE_ATTRIBUTE_DIRECTORY) == 0);
}

// UIレンダラ初期化
HRESULT UiRenderer::Initialize(IDXGISwapChain* swapChain)
{
	// 引数チェック
	if (!swapChain) return E_INVALIDARG;

	// SwapChain保持
	m_swapChain = swapChain;

	// COM参照追加
	m_swapChain->AddRef();

	// 同梱フォントロード
	//【St1】Frontiore の他のアセットと同じく、作業フォルダからの相対で asset/font/ を読む
	//（文字の設定は "PixelMplus12" を探すので、12 の方を読む。移植元は 10 を読んでいて名前が合っていなかった）
	const wchar_t* fontPath = L"asset\\font\\PixelMplus12-Regular.ttf";

	if (!FileExistsW_(fontPath)) {
		//無くても Meiryo で続ける（文字は出る）
		ConsoleLogger::Log("[UiRenderer] font not found: asset/font/PixelMplus12-Regular.ttf (Meiryo is used instead)");
	}
	else {

		// プロセス限定フォント追加
		const int added =
			AddFontResourceExW(fontPath, FR_PRIVATE, nullptr);

		// 成功時
		if (added > 0) {

			// ロード済みフラグ
			m_privateFontLoaded = true;

			// パス保存
			wcsncpy_s(
				m_privateFontPath,
				MAX_PATH,
				fontPath,
				_TRUNCATE
			);
		}
	}

	// Direct2D Factory生成
	HRESULT hr = D2D1CreateFactory(
		D2D1_FACTORY_TYPE_SINGLE_THREADED,
		&m_d2dFactory
	);

	if (HR_FAILED(hr)) return hr;

	// DirectWrite Factory生成
	hr = DWriteCreateFactory(
		DWRITE_FACTORY_TYPE_SHARED,
		__uuidof(IDWriteFactory),
		reinterpret_cast<IUnknown**>(&m_dwriteFactory)
	);

	if (HR_FAILED(hr)) return hr;

	// RenderTarget生成
	return CreateOrRecreateTarget();
}

// UIレンダラ終了処理
void UiRenderer::Shutdown()
{
	// 共通ブラシ解放
	SAFE_RELEASE(m_textBrush);

	// 全TextFormat解放
	for (int i = 0; i < (int)UiFontId::Count; ++i) {
		SAFE_RELEASE(m_formats[i]);
	}

	// D2D Target解放
	SAFE_RELEASE(m_d2dTarget);

	// DirectWrite解放
	SAFE_RELEASE(m_dwriteFactory);

	// D2D Factory解放
	SAFE_RELEASE(m_d2dFactory);

	// private font解除
	if (m_privateFontLoaded) {

		RemoveFontResourceExW(
			m_privateFontPath,
			FR_PRIVATE,
			nullptr
		);

		m_privateFontLoaded = false;
		m_privateFontPath[0] = L'\0';
	}

	// SwapChain解放
	SAFE_RELEASE(m_swapChain);
}

// リサイズ時処理
HRESULT UiRenderer::OnResize()
{
	// サイズ依存リソース破棄
	SAFE_RELEASE(m_textBrush);
	SAFE_RELEASE(m_d2dTarget);

	// 再生成
	return CreateOrRecreateTarget();
}

// 描画開始
HRESULT UiRenderer::Begin()
{
	// Target未生成なら再生成
	if (!m_d2dTarget) {

		const HRESULT hr = CreateOrRecreateTarget();

		if (HR_FAILED(hr)) return hr;
	}

	// BeginDraw開始
	m_d2dTarget->BeginDraw();

	return S_OK;
}

// 描画終了
HRESULT UiRenderer::End()
{
	// Target未生成なら何もしない
	if (!m_d2dTarget) return S_OK;

	// 描画終了
	const HRESULT hr = m_d2dTarget->EndDraw();

	// DeviceLost系
	if (hr == D2DERR_RECREATE_TARGET) {

		// 再生成準備
		SAFE_RELEASE(m_textBrush);
		SAFE_RELEASE(m_d2dTarget);

		return S_OK;
	}

	return hr;
}

// 背景プレート描画
void UiRenderer::FillBackplate(const D2D1_RECT_F& rect)
{
	// Target未生成
	if (!m_d2dTarget) return;

	ID2D1SolidColorBrush* brush = nullptr;

	// 半透明黒ブラシ生成
	if (SUCCEEDED(
		m_d2dTarget->CreateSolidColorBrush(
			ColorF(0, 0, 0, 0.6f),
			&brush
		)
	) && brush) {

		// 矩形塗り潰し
		m_d2dTarget->FillRectangle(rect, brush);

		// COM解放
		brush->Release();
	}
}

// シンプル文字描画
void UiRenderer::DrawTextSimple(const wchar_t* text, const D2D1_RECT_F& rect)
{
	// Target未生成
	if (!m_d2dTarget) return;

	// テキストリソース確認
	EnsureTextResources();

	// ブラシ未生成
	if (!m_textBrush) return;

	// Defaultフォント取得
	IDWriteTextFormat* fmt = GetTextFormat(UiFontId::Default);

	// Format取得失敗
	if (!fmt) return;

	// DrawTextW描画
	m_d2dTarget->DrawTextW(
		text,
		static_cast<UINT32>(wcslen(text)),
		fmt,
		rect,
		m_textBrush
	);
}

// RenderTarget生成/再生成
HRESULT UiRenderer::CreateOrRecreateTarget()
{
	// 必須リソース確認
	if (!m_d2dFactory || !m_swapChain) return E_FAIL;

	IDXGISurface* surface = nullptr;

	// SwapChain先頭Buffer取得
	HRESULT hr = m_swapChain->GetBuffer(
		0,
		__uuidof(IDXGISurface),
		(void**)&surface
	);

	if (HR_FAILED(hr)) return hr;

	// RenderTarget生成設定
	D2D1_RENDER_TARGET_PROPERTIES props =
		D2D1::RenderTargetProperties(
			D2D1_RENDER_TARGET_TYPE_DEFAULT,

			// サーフェスFormatへ合わせる
			D2D1::PixelFormat(
				DXGI_FORMAT_UNKNOWN,
				D2D1_ALPHA_MODE_IGNORE
			),

			0.0f,
			0.0f
		);

	// 古いTarget破棄
	SAFE_RELEASE(m_d2dTarget);

	// DXGI Surface Target生成
	hr = m_d2dFactory->CreateDxgiSurfaceRenderTarget(
		surface,
		&props,
		&m_d2dTarget
	);

	// Surface解放
	surface->Release();

	if (HR_FAILED(hr)) return hr;

	// ClearType有効
	m_d2dTarget->SetTextAntialiasMode(
		D2D1_TEXT_ANTIALIAS_MODE_CLEARTYPE
	);

	// ブラシ再生成
	SAFE_RELEASE(m_textBrush);

	EnsureTextResources();

	return S_OK;
}

// テキスト描画リソース生成
void UiRenderer::EnsureTextResources()
{
	// 初回のみFontSpec初期化
	if (!m_specsInited) {

		// 会話本文
		m_specs[(int)UiFontId::Default] = {
			L"PixelMplus12",
			22.0f,
			DWRITE_FONT_WEIGHT_NORMAL
		};

		// 名前欄
		m_specs[(int)UiFontId::Name] = {
			L"PixelMplus12",
			24.0f,
			DWRITE_FONT_WEIGHT_BOLD
		};

		// ログ用
		m_specs[(int)UiFontId::Log] = {
			L"Meiryo",
			20.0f,
			DWRITE_FONT_WEIGHT_NORMAL
		};

		// 等幅
		m_specs[(int)UiFontId::Mono] = {
			L"Consolas",
			20.0f,
			DWRITE_FONT_WEIGHT_NORMAL
		};

		m_specsInited = true;
	}

	// 必須リソース確認
	if (!m_d2dTarget || !m_dwriteFactory) return;

	// 共通ブラシ未生成時
	if (!m_textBrush) {

		HRESULT hr =
			m_d2dTarget->CreateSolidColorBrush(
				ColorF(1, 1, 1, 1),
				&m_textBrush
			);

		// 失敗時
		if (HR_FAILED(hr)) {

			SAFE_RELEASE(m_textBrush);
			return;
		}
	}
}

// FontSpecからTextFormat生成
IDWriteTextFormat* UiRenderer::CreateTextFormatFromSpec(const FontSpec& spec)
{
	// Factory未生成
	if (!m_dwriteFactory) return nullptr;

	// フォント候補配列
	const wchar_t* candidates[6] = {};

	int n = 0;

	// 指定フォント追加
	if (spec.family && wcslen(spec.family) > 0) {
		candidates[n++] = spec.family;
	}

	// PixelMplus系揺れ対応
	if (spec.family && wcsstr(spec.family, L"PixelMplus")) {

		candidates[n++] = L"PixelMplus12";
		candidates[n++] = L"PixelMplus 12";
		candidates[n++] = L"PixelMplus";

		// 最終fallback
		candidates[n++] = L"Meiryo";
	}
	else {

		// 通常fallback
		candidates[n++] = L"Meiryo";
	}

	// 候補順に生成試行
	for (int i = 0; i < n; ++i) {

		const wchar_t* name = candidates[i];

		if (!name) continue;

		IDWriteTextFormat* fmt = nullptr;

		HRESULT hr = m_dwriteFactory->CreateTextFormat(
			name,
			nullptr,
			spec.weight,
			spec.style,
			spec.stretch,
			spec.size,
			spec.locale ? spec.locale : L"ja-jp",
			&fmt
		);

		// 成功
		if (SUCCEEDED(hr) && fmt) {

			// 左寄せ
			fmt->SetTextAlignment(
				DWRITE_TEXT_ALIGNMENT_LEADING
			);

			// 上寄せ
			fmt->SetParagraphAlignment(
				DWRITE_PARAGRAPH_ALIGNMENT_NEAR
			);

			// 折り返し有効
			fmt->SetWordWrapping(
				DWRITE_WORD_WRAPPING_WRAP
			);

			return fmt;
		}
	}

	return nullptr;
}

// FontId対応TextFormat取得
IDWriteTextFormat* UiRenderer::GetTextFormat(UiFontId id)
{
	// リソース確認
	EnsureTextResources();

	const int idx = (int)id;

	// 範囲外対策
	if (idx < 0 || idx >= (int)UiFontId::Count) {
		return nullptr;
	}

	// 未生成なら生成
	if (!m_formats[idx]) {
		m_formats[idx] =
			CreateTextFormatFromSpec(m_specs[idx]);
	}

	return m_formats[idx];
}

// FontSpec変更
void UiRenderer::SetFontSpec(UiFontId id, const FontSpec& spec)
{
	const int idx = (int)id;

	// 範囲外対策
	if (idx < 0 || idx >= (int)UiFontId::Count) return;

	// Spec更新
	m_specs[idx] = spec;

	// 既存Format破棄
	if (m_formats[idx]) {

		m_formats[idx]->Release();
		m_formats[idx] = nullptr;
	}
}

// クリップ開始
void UiRenderer::PushClip(const D2D1_RECT_F& rect)
{
	if (!m_d2dTarget) return;

	m_d2dTarget->PushAxisAlignedClip(
		rect,
		D2D1_ANTIALIAS_MODE_PER_PRIMITIVE
	);
}

// クリップ終了
void UiRenderer::PopClip()
{
	if (!m_d2dTarget) return;

	m_d2dTarget->PopAxisAlignedClip();
}

// 選択ハイライト描画
void UiRenderer::FillSelectionHighlight(const D2D1_RECT_F& rect)
{
	if (!m_d2dTarget) return;

	ID2D1SolidColorBrush* brush = nullptr;

	// 半透明黄色ブラシ生成
	if (SUCCEEDED(
		m_d2dTarget->CreateSolidColorBrush(
			D2D1::ColorF(
				0.35f,
				0.35f,
				0.10f,
				0.65f
			),
			&brush
		)
	) && brush) {

		// 矩形塗り潰し
		m_d2dTarget->FillRectangle(rect, brush);

		// COM解放
		brush->Release();
	}
}

// 共通ブラシでTextLayout描画
void UiRenderer::DrawTextLayout(
	const D2D1_POINT_2F& topLeftPx,
	IDWriteTextLayout* layout
)
{
	// 必須リソース確認
	if (!m_d2dTarget || !layout) return;

	EnsureTextResources();

	if (!m_textBrush) return;

	// 描画
	m_d2dTarget->DrawTextLayout(
		topLeftPx,
		layout,
		m_textBrush
	);
}

// 指定色でTextLayout描画
void UiRenderer::DrawTextLayoutColored(
	const D2D1_POINT_2F& topLeftPx,
	IDWriteTextLayout* layout,
	const D2D1_COLOR_F& color
)
{
	// 必須リソース確認
	if (!m_d2dTarget || !layout) return;

	ID2D1SolidColorBrush* brush = nullptr;

	// 色ブラシ生成
	if (FAILED(
		m_d2dTarget->CreateSolidColorBrush(
			color,
			&brush
		)
	) || !brush) {
		return;
	}

	// 描画
	m_d2dTarget->DrawTextLayout(
		topLeftPx,
		layout,
		brush
	);

	// COM解放
	brush->Release();
}
