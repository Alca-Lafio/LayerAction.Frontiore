#pragma once

#include <dwrite.h>
#include <d2d1.h>

#include "UiCommon.h"
#include "UiScale.h"
#include "UiFontId.h"

// Direct2D / DirectWrite描画管理クラス
class UiRenderer
{
public:

	// フォント設定情報
	struct FontSpec
	{
		// フォント名
		const wchar_t* family = L"Meiryo";

		// フォントサイズ
		float size = 22.0f;

		// 太さ
		DWRITE_FONT_WEIGHT weight = DWRITE_FONT_WEIGHT_NORMAL;

		// スタイル
		DWRITE_FONT_STYLE style = DWRITE_FONT_STYLE_NORMAL;

		// 横伸縮
		DWRITE_FONT_STRETCH stretch = DWRITE_FONT_STRETCH_NORMAL;

		// ロケール
		const wchar_t* locale = L"ja-jp";
	};

public:

	// TextLayout描画
	void DrawTextLayout(
		const D2D1_POINT_2F& topLeftPx,
		IDWriteTextLayout* layout
	);

	// 色付きTextLayout描画
	void DrawTextLayoutColored(
		const D2D1_POINT_2F& topLeftPx,
		IDWriteTextLayout* layout,
		const D2D1_COLOR_F& color
	);

	// 初期化
	HRESULT Initialize(IDXGISwapChain* swapChain);

	// 終了処理
	void Shutdown();

	// リサイズ対応
	HRESULT OnResize();

	// 描画開始
	HRESULT Begin();

	// 描画終了
	HRESULT End();

	// 背景プレート描画
	void FillBackplate(const D2D1_RECT_F& rect);

	// 簡易文字描画
	void DrawTextSimple(
		const wchar_t* text,
		const D2D1_RECT_F& rect
	);

	// DirectWriteFactory取得
	IDWriteFactory* DWriteFactory() const
	{
		return m_dwriteFactory;
	}

	// FontId対応TextFormat取得
	IDWriteTextFormat* GetTextFormat(UiFontId id);

	// フォント設定変更
	void SetFontSpec(UiFontId id, const FontSpec& spec);

	// クリップ範囲Push
	void PushClip(const D2D1_RECT_F& rect);

	// クリップ範囲Pop
	void PopClip();

	// 選択ハイライト描画
	void FillSelectionHighlight(const D2D1_RECT_F& rect);

private:

	// RenderTarget生成/再生成
	HRESULT CreateOrRecreateTarget();

	// テキスト描画リソース生成
	void EnsureTextResources();

	// FontSpecからTextFormat生成
	IDWriteTextFormat* CreateTextFormatFromSpec(const FontSpec& spec);

private:

	// DXGIスワップチェイン
	IDXGISwapChain* m_swapChain = nullptr;

	// Direct2D Factory
	ID2D1Factory* m_d2dFactory = nullptr;

	// DirectWrite Factory
	IDWriteFactory* m_dwriteFactory = nullptr;

	// Direct2D RenderTarget
	ID2D1RenderTarget* m_d2dTarget = nullptr;

	// フォント別TextFormat配列
	IDWriteTextFormat* m_formats[(int)UiFontId::Count] = {};

	// フォント設定配列
	FontSpec m_specs[(int)UiFontId::Count] = {};

	// FontSpec初期化済み
	bool m_specsInited = false;

	// 共通文字ブラシ
	ID2D1SolidColorBrush* m_textBrush = nullptr;

	// privateフォントロード済み
	bool m_privateFontLoaded = false;

	// privateフォントパス
	wchar_t m_privateFontPath[MAX_PATH]{};
};