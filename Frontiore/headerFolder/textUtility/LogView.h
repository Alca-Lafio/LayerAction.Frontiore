#pragma once

#include <vector>
#include <string>
#include <d2d1.h>

#include "TextBlock.h"

class UiRenderer;

// ログ表示ビュー
class LogView
{
public:

	// ログ種類
	enum class Level : unsigned char
	{
		// 通常情報
		Info = 0,

		// 警告
		Warn,

		// エラー
		Error
	};

	// ログ1件分
	struct Entry
	{
		// デフォルトコンストラクタ
		Entry() = default;

		// コピー禁止
		Entry(const Entry&) = delete;

		// コピー代入禁止
		Entry& operator=(const Entry&) = delete;

		// ムーブ許可
		Entry(Entry&&) noexcept = default;

		// ムーブ代入許可
		Entry& operator=(Entry&&) noexcept = default;

		// ログ種類
		Level level = Level::Info;

		// UTF8ログ本文
		std::string textUtf8;

		// 描画用TextBlock
		ui::text::TextBlock block;

		// 実測高さ
		float measuredHeight = 0.0f;
	};

public:

	// コンストラクタ
	LogView() = default;

	// デストラクタ
	~LogView() = default;

	// 描画矩形設定
	void SetRectPx(const D2D1_RECT_F& rect);

	// 最大保持件数設定
	void SetMaxEntries(size_t maxEntries);

	// タイムスタンプ表示ON/OFF
	void SetShowTimestamp(bool enable);

	// 自動末尾追従ON/OFF
	void SetAutoFollow(bool enable);

	// 自動追従状態取得
	bool IsAutoFollow() const
	{
		return m_autoFollow;
	}

	// タイムスタンプ表示状態取得
	bool IsShowTimestamp() const
	{
		return m_showTimestamp;
	}

	// ログ追加
	void AddLog(Level level, const std::string& utf8Text);

	// 全ログ削除
	void Clear();

	// スクロール移動
	void Scroll(float deltaPixels);

	// 最下部へジャンプ
	void JumpToEnd();

	// レイアウト再計算要求
	void InvalidateLayouts();

	// 描画
	void Draw(UiRenderer& renderer);

private:

	// タイムスタンプ付き文字列生成
	std::string BuildTimestampedText(const std::string& utf8Text) const;

	// レベル接頭辞取得
	const char* LevelPrefix(Level level) const;

	// 表示用高さ再構築
	void RebuildVisibleMetrics(UiRenderer& renderer);

	// レベル別色取得
	D2D1_COLOR_F GetLevelColor(Level level) const;

private:

	// 描画矩形
	D2D1_RECT_F m_rectPx =
		D2D1::RectF(
			20.0f,
			220.0f,
			780.0f,
			860.0f
		);

	// ログ配列
	std::vector<Entry> m_entries;

	// 最大保持件数
	size_t m_maxEntries = 1000;

	// タイムスタンプ表示
	bool m_showTimestamp = true;

	// 自動末尾追従
	bool m_autoFollow = true;

	// 現在スクロール位置
	float m_scrollOffset = 0.0f;

	// 総コンテンツ高さ
	float m_totalContentHeight = 0.0f;

	// 内側余白
	float m_innerPadding = 8.0f;

	// ログ間隔
	float m_entryGap = 4.0f;
};