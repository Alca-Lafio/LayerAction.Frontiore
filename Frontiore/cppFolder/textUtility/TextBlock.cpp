#include "../../headerFolder/textUtility/TextBlock.h"
#include "../../headerFolder/textUtility/UtfConvert.h"
#include "../../headerFolder/textUtility/UiRenderer.h"

#include <dwrite.h>

namespace ui {
	namespace text {

		// デストラクタ
		TextBlock::~TextBlock()
		{
			// 保持中TextLayoutを解放
			ReleaseLayout();
		}

		// ムーブコンストラクタ
		TextBlock::TextBlock(TextBlock&& other) noexcept
			// 文字列をムーブ
			: m_text16(std::move(other.m_text16))

			// レイアウトサイズをコピー
			, m_layoutW(other.m_layoutW)
			, m_layoutH(other.m_layoutH)

			// フォントIDコピー
			, m_fontId(other.m_fontId)

			// トリミング状態コピー
			, m_trimming(other.m_trimming)

			// Dirty状態コピー
			, m_dirty(other.m_dirty)

			// Layoutポインタ所有権移動
			, m_layout(other.m_layout)
		{
			// 元側のポインタを無効化
			other.m_layout = nullptr;

			// 元側状態初期化
			other.m_layoutW = 1.0f;
			other.m_layoutH = 1.0f;
			other.m_fontId = 0;
			other.m_trimming = false;
			other.m_dirty = true;
		}

		// ムーブ代入演算子
		TextBlock& TextBlock::operator=(TextBlock&& other) noexcept
		{
			// 自己代入対策
			if (this == &other) return *this;

			// 現在保持中Layout解放
			ReleaseLayout();

			// 各メンバを移動/コピー
			m_text16 = std::move(other.m_text16);
			m_layoutW = other.m_layoutW;
			m_layoutH = other.m_layoutH;
			m_fontId = other.m_fontId;
			m_trimming = other.m_trimming;
			m_dirty = other.m_dirty;

			// Layout所有権移動
			m_layout = other.m_layout;

			// 元側無効化
			other.m_layout = nullptr;

			// 元側状態初期化
			other.m_layoutW = 1.0f;
			other.m_layoutH = 1.0f;
			other.m_fontId = 0;
			other.m_trimming = false;
			other.m_dirty = true;

			return *this;
		}

		// 内部TextLayoutを解放する
		void TextBlock::ReleaseLayout()
		{
			// Layout存在確認
			if (m_layout) {

				// COM解放
				m_layout->Release();

				// ダングリング防止
				m_layout = nullptr;
			}
		}

		// UTF8文字列を設定する
		void TextBlock::SetTextUtf8(const std::string& utf8)
		{
			// UTF16へ変換して保存
			m_text16 = Utf8ToUtf16(utf8);

			// レイアウト再生成要求
			m_dirty = true;
		}

		// UTF16文字列を設定する
		void TextBlock::SetTextUtf16(const std::wstring& utf16)
		{
			// 文字列保存
			m_text16 = utf16;

			// レイアウト再生成要求
			m_dirty = true;
		}

		// 描画レイアウトサイズを設定する
		void TextBlock::SetLayoutSizePx(float w, float h)
		{
			// 幅0対策
			m_layoutW = (w > 0.0f) ? w : 1.0f;

			// 高さ0対策
			m_layoutH = (h > 0.0f) ? h : 1.0f;

			// レイアウト再生成要求
			m_dirty = true;
		}

		// 使用フォントID設定
		void TextBlock::SetFontId(unsigned char fontId)
		{
			// 同一なら何もしない
			if (m_fontId == fontId) return;

			// フォントID更新
			m_fontId = fontId;

			// レイアウト再生成要求
			m_dirty = true;
		}

		// 文字省略設定
		void TextBlock::SetTrimming(bool enable)
		{
			// 同一状態なら何もしない
			if (m_trimming == enable) return;

			// 状態更新
			m_trimming = enable;

			// レイアウト再生成要求
			m_dirty = true;
		}

		// 描画色設定
		void TextBlock::SetColor(const D2D1_COLOR_F& color)
		{
			// 色保存
			m_color = color;
		}

		// レイアウト再生成要求
		void TextBlock::InvalidateLayout()
		{
			m_dirty = true;
		}

		// 必要ならTextLayoutを生成する
		void TextBlock::EnsureLayout(UiRenderer& renderer)
		{
			// Dirtyでなく既存Layoutもあるなら再生成不要
			if (!m_dirty && m_layout) return;

			// 古いLayout破棄
			ReleaseLayout();

			// DirectWrite Factory取得
			IDWriteFactory* wf = renderer.DWriteFactory();

			// Factory取得失敗
			if (!wf) return;

			// FontIdからTextFormat取得
			IDWriteTextFormat* fmt = renderer.GetTextFormat((UiFontId)m_fontId);

			// Format取得失敗
			if (!fmt) return;

			// UTF16文字数
			const UINT32 len = (UINT32)m_text16.size();

			// TextLayout生成
			HRESULT hr = wf->CreateTextLayout(
				// 空文字時対策
				(len > 0) ? m_text16.c_str() : L"",

				// 文字数
				len,

				// 使用フォーマット
				fmt,

				// レイアウト幅
				m_layoutW,

				// レイアウト高さ
				m_layoutH,

				// 出力先
				&m_layout
			);

			// 生成失敗時
			if (FAILED(hr) || !m_layout) {

				// 念のため解放
				ReleaseLayout();
				return;
			}

			// 文字省略有効時
			if (m_trimming) {

				// トリミング設定
				DWRITE_TRIMMING trimming{};

				// 文字単位省略
				trimming.granularity = DWRITE_TRIMMING_GRANULARITY_CHARACTER;

				IDWriteInlineObject* ellipsis = nullptr;

				// "..." 記号生成
				if (SUCCEEDED(wf->CreateEllipsisTrimmingSign(fmt, &ellipsis)) && ellipsis) {

					// TextLayoutへトリミング設定
					m_layout->SetTrimming(&trimming, ellipsis);

					// COM解放
					ellipsis->Release();
				}
			}

			// 最新状態になったのでDirty解除
			m_dirty = false;
		}

		// TextLayoutを描画する
		void TextBlock::Draw(UiRenderer& renderer, const D2D1_POINT_2F& topLeftPx)
		{
			// 必要ならLayout生成
			EnsureLayout(renderer);

			// Layout未生成なら描画不可
			if (!m_layout) return;

			// 指定色で描画
			renderer.DrawTextLayoutColored(topLeftPx, m_layout, m_color);
		}

		// テキスト描画サイズを計測する
		TextBlock::Metrics TextBlock::Measure(UiRenderer& renderer)
		{
			// 必要ならLayout生成
			EnsureLayout(renderer);

			Metrics m{};

			// Layout未生成なら空結果
			if (!m_layout) return m;

			// DirectWriteメトリクス
			DWRITE_TEXT_METRICS tm{};

			// サイズ取得
			HRESULT hr = m_layout->GetMetrics(&tm);

			// 取得失敗
			if (FAILED(hr)) return m;

			// 幅保存
			m.width = tm.width;

			// 高さ保存
			m.height = tm.height;

			// 行数保存
			m.lineCount = tm.lineCount;

			return m;
		}

		// 現在レイアウトサイズ内に収まるか判定する
		bool TextBlock::Fits(UiRenderer& renderer)
		{
			// 描画サイズ取得
			const Metrics m = Measure(renderer);

			// 高さが収まっているか判定
			return (m.height <= m_layoutH + 0.01f);
		}
	}
}