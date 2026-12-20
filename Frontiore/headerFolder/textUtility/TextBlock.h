#pragma once

#include <string>
#include <string_view>
#include <d2d1.h>

struct IDWriteTextLayout;

class UiRenderer;

namespace ui
{
	namespace text
	{
		// 1つのテキスト描画単位（DirectWriteラッパー）
		class TextBlock
		{
		public:

			// コンストラクタ
			TextBlock() = default;

			// デストラクタ（レイアウト解放）
			~TextBlock();

			// コピー禁止（DirectXリソースを持つため）
			TextBlock(const TextBlock&) = delete;

			// コピー代入禁止
			TextBlock& operator=(const TextBlock&) = delete;

			// ムーブコンストラクタ
			TextBlock(TextBlock&& other) noexcept;

			// ムーブ代入
			TextBlock& operator=(TextBlock&& other) noexcept;

			// UTF-8文字列設定（内部UTF-16へ変換）
			void SetTextUtf8(const std::string& utf8);

			// UTF-16文字列設定（直接）
			void SetTextUtf16(const std::wstring& utf16);

			// レイアウトサイズ(px)設定
			void SetLayoutSizePx(float w, float h);

			// 使用フォントID設定（UiRenderer側のTextFormat参照）
			void SetFontId(unsigned char fontId);

			// 省略描画ON/OFF（将来拡張用）
			void SetTrimming(bool enable);

			// レイアウト無効化（再生成要求）
			void InvalidateLayout();

			// 描画（左上px座標指定）
			void Draw(UiRenderer& renderer, const D2D1_POINT_2F& topLeftPx);

			// メトリクス情報
			struct Metrics
			{
				// 横幅
				float width = 0.0f;

				// 高さ
				float height = 0.0f;

				// 行数
				unsigned int lineCount = 0;
			};

			// サイズ計測
			Metrics Measure(UiRenderer& renderer);

			// 高さが収まるか判定
			bool Fits(UiRenderer& renderer);

			// 描画色設定
			void SetColor(const D2D1_COLOR_F& color);

		private:

			// DirectWriteレイアウト生成
			void EnsureLayout(UiRenderer& renderer);

			// レイアウト解放
			void ReleaseLayout();

		private:

			// UTF16テキスト本体
			std::wstring m_text16;

			// レイアウト幅
			float m_layoutW = 1.0f;

			// レイアウト高さ
			float m_layoutH = 1.0f;

			// フォントID（UiRenderer依存）
			unsigned char m_fontId = 0;

			// 省略フラグ
			bool m_trimming = false;

			// 再構築フラグ
			bool m_dirty = true;

			// 描画色
			D2D1_COLOR_F m_color =
				D2D1::ColorF(
					1.0f,
					1.0f,
					1.0f,
					1.0f
				);

			// DirectWriteテキストレイアウト
			IDWriteTextLayout* m_layout = nullptr;
		};
	}
}