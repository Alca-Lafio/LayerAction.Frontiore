
#include <windows.h>
#include <sstream>
#include <iomanip>
#include <algorithm>

#include "../../headerFolder/textUtility/LogView.h"
#include "../../headerFolder/textUtility/UiRenderer.h"

// ログ表示領域を設定する
void LogView::SetRectPx(const D2D1_RECT_F& rect)
{
	// 描画矩形を保存
	m_rectPx = rect;
}

// 最大ログ保持数を設定する
void LogView::SetMaxEntries(size_t maxEntries)
{
	// 最低1件は保持する
	m_maxEntries = (maxEntries > 0) ? maxEntries : 1;

	// 最大数を超えた古いログを削除
	while (m_entries.size() > m_maxEntries) {
		m_entries.erase(m_entries.begin());
	}
}

// タイムスタンプ表示ON/OFF
void LogView::SetShowTimestamp(bool enable)
{
	// 状態変化が無ければ何もしない
	if (m_showTimestamp == enable) return;

	// 状態保存
	m_showTimestamp = enable;

	// 全ログレイアウトを再生成要求
	for (auto& e : m_entries) {
		e.block.InvalidateLayout();
	}
}

// 自動追尾スクロール設定
void LogView::SetAutoFollow(bool enable)
{
	// 自動追尾状態保存
	m_autoFollow = enable;

	// ON時は末尾へ移動
	if (m_autoFollow) {
		JumpToEnd();
	}
}

// ログレベルごとの接頭辞を返す
const char* LogView::LevelPrefix(Level level) const
{
	switch (level) {

		// 警告ログ
	case Level::Warn:
		return "[WARN] ";

		// エラーログ
	case Level::Error:
		return "[ERROR] ";

		// 通常ログ
	case Level::Info:
	default:
		return "[INFO] ";
	}
}

// タイムスタンプ付き文字列を生成する
std::string LogView::BuildTimestampedText(const std::string& utf8Text) const
{
	// 現在ローカル時刻取得
	SYSTEMTIME st{};
	GetLocalTime(&st);

	// 出力文字列構築用
	std::ostringstream oss;

	// タイムスタンプ表示有効時
	if (m_showTimestamp) {

		// [YYYY/MM/DD HH:MM:SS] 形式で出力
		oss << '['
			<< std::setfill('0')
			<< std::setw(4) << st.wYear << '/'
			<< std::setw(2) << st.wMonth << '/'
			<< std::setw(2) << st.wDay << ' '
			<< std::setw(2) << st.wHour << ':'
			<< std::setw(2) << st.wMinute << ':'
			<< std::setw(2) << st.wSecond
			<< "] ";
	}

	// 本文追加
	oss << utf8Text;

	// 完成文字列返却
	return oss.str();
}

// ログを追加する
void LogView::AddLog(Level level, const std::string& utf8Text)
{
	// 新規ログ生成
	Entry e{};

	// ログレベル保存
	e.level = level;

	// 接頭辞 + タイムスタンプ付き本文生成
	e.textUtf8 = std::string(LevelPrefix(level)) + BuildTimestampedText(utf8Text);

	// ログ用フォント設定
	e.block.SetFontId((unsigned char)UiFontId::Log);

	// レベル別色設定
	e.block.SetColor(GetLevelColor(level));

	// 表示文字列設定
	e.block.SetTextUtf8(e.textUtf8);

	// 省略表示無効
	e.block.SetTrimming(false);

	// ログ追加
	m_entries.emplace_back(std::move(e));

	// 最大保持数超過分を削除
	while (m_entries.size() > m_maxEntries) {
		m_entries.erase(m_entries.begin());
	}

	// 自動追尾中なら末尾へ
	if (m_autoFollow) {
		JumpToEnd();
	}
}

// 全ログを削除する
void LogView::Clear()
{
	// ログ一覧クリア
	m_entries.clear();

	// スクロール位置初期化
	m_scrollOffset = 0.0f;

	// コンテンツ高さ初期化
	m_totalContentHeight = 0.0f;
}

// スクロール位置を変更する
void LogView::Scroll(float deltaPixels)
{
	// スクロール量加算
	m_scrollOffset += deltaPixels;

	// 表示可能高さ
	const float visibleH = (std::max)(
		1.0f,
		(m_rectPx.bottom - m_rectPx.top) - m_innerPadding * 2.0f
		);

	// 最大スクロール位置
	const float maxScroll = (std::max)(
		0.0f,
		m_totalContentHeight - visibleH
		);

	// 下限クランプ
	if (m_scrollOffset < 0.0f) {
		m_scrollOffset = 0.0f;
	}

	// 上限クランプ
	if (m_scrollOffset > maxScroll) {
		m_scrollOffset = maxScroll;
	}

	// 手動スクロールされたら自動追尾解除
	if (m_scrollOffset < maxScroll) {
		m_autoFollow = false;
	}
}

// スクロール位置を末尾へ移動する
void LogView::JumpToEnd()
{
	// 表示可能高さ
	const float visibleH = (std::max)(
		1.0f,
		(m_rectPx.bottom - m_rectPx.top) - m_innerPadding * 2.0f
		);

	// 最大スクロール位置
	const float maxScroll = (std::max)(
		0.0f,
		m_totalContentHeight - visibleH
		);

	// 末尾へ移動
	m_scrollOffset = maxScroll;
}

// 全TextLayoutを再生成要求する
void LogView::InvalidateLayouts()
{
	for (auto& e : m_entries) {

		// レイアウト破棄
		e.block.InvalidateLayout();
	}
}

// 各ログの描画サイズを再計算する
void LogView::RebuildVisibleMetrics(UiRenderer& renderer)
{
	// 内側描画幅
	const float innerW = (std::max)(
		1.0f,
		(m_rectPx.right - m_rectPx.left) - m_innerPadding * 2.0f
		);

	// 内側描画高さ
	const float innerH = (std::max)(
		1.0f,
		(m_rectPx.bottom - m_rectPx.top) - m_innerPadding * 2.0f
		);

	// 総高さ初期化
	m_totalContentHeight = 0.0f;

	// 全ログサイズ計測
	for (auto& e : m_entries) {

		// レイアウトサイズ設定
		e.block.SetLayoutSizePx(innerW, innerH);

		// 描画メトリクス取得
		const ui::text::TextBlock::Metrics metrics = e.block.Measure(renderer);

		// 高さ0対策
		e.measuredHeight = (std::max)(1.0f, metrics.height);

		// 総高さへ加算
		m_totalContentHeight += e.measuredHeight + m_entryGap;
	}

	// 最後の余分gap除去
	if (m_totalContentHeight > 0.0f) {
		m_totalContentHeight -= m_entryGap;
	}

	// 自動追尾中なら末尾へ移動
	if (m_autoFollow) {
		JumpToEnd();
	}
}

// ログレベル別文字色を返す
D2D1_COLOR_F LogView::GetLevelColor(Level level) const
{
	switch (level) {

		// 警告色
	case Level::Warn:
		return D2D1::ColorF(1.0f, 0.9f, 0.2f, 1.0f);

		// エラー色
	case Level::Error:
		return D2D1::ColorF(1.0f, 0.35f, 0.35f, 1.0f);

		// 通常色
	case Level::Info:
	default:
		return D2D1::ColorF(1.0f, 1.0f, 1.0f, 1.0f);
	}
}

// ログビューを描画する
void LogView::Draw(UiRenderer& renderer)
{
	// 背景プレート描画
	renderer.FillBackplate(m_rectPx);

	// 描画サイズ情報更新
	RebuildVisibleMetrics(renderer);

	// 内側左端座標
	const float left = m_rectPx.left + m_innerPadding;

	// 描画開始Y座標
	const float topBase = m_rectPx.top + m_innerPadding;

	// 現在表示範囲上端
	const float visibleTop = m_scrollOffset;

	// 現在表示範囲下端
	const float visibleBottom =
		m_scrollOffset +
		((m_rectPx.bottom - m_rectPx.top) - m_innerPadding * 2.0f);

	// ログ描画範囲をクリップ
	renderer.PushClip(m_rectPx);

	// 現在の積み上げY位置
	float yCursor = 0.0f;

	// 全ログ描画
	for (auto& e : m_entries) {

		// このログの上端
		const float entryTop = yCursor;

		// このログの下端
		const float entryBottom = yCursor + e.measuredHeight;

		// 完全に表示範囲外か判定
		const bool outside =
			(entryBottom < visibleTop) ||
			(entryTop > visibleBottom);

		// 表示範囲内のみ描画
		if (!outside) {

			// 実際の描画Y座標
			const float drawY = topBase + (entryTop - m_scrollOffset);

			// ログ描画
			e.block.Draw(renderer, D2D1::Point2F(left, drawY));
		}

		// 次ログ位置へ進める
		yCursor += e.measuredHeight + m_entryGap;
	}

	// クリップ終了
	renderer.PopClip();
}