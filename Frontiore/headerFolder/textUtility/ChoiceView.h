#pragma once

#include <vector>
#include <string>
#include <d2d1.h>

#include "TextBlock.h"
#include "Scenario/NovelTypes.h"

class UiRenderer;

// 選択肢UI表示クラス
class ChoiceView
{
public:

	// 選択肢1件分
	struct Item
	{    //------------------------------------------------
	// Choice本体
	//------------------------------------------------

		NovelChoice choice;

		//------------------------------------------------
		// 描画テキスト
		//------------------------------------------------

		// 描画用TextBlock
		ui::text::TextBlock block;
	};

public:

	// コンストラクタ
	ChoiceView() = default;

	// デストラクタ
	~ChoiceView() = default;

	// 描画矩形設定
	void SetRectPx(const D2D1_RECT_F& rect);

	// 表示ON/OFF
	void SetVisible(bool visible);

	// 表示状態取得
	bool IsVisible() const
	{
		return m_visible;
	}

	// 全選択肢削除
	void Clear();

	// 選択肢設定
	void SetItems(const std::vector<NovelChoice>& choices);

	// 選択肢存在確認
	bool HasItems() const
	{
		return !m_items.empty();
	}

	// 選択肢数取得
	size_t GetItemCount() const
	{
		return m_items.size();
	}

	// 上移動
	void MoveUp();

	// 下移動
	void MoveDown();

	//【クリック操作】番号を直接選ぶ（範囲外なら何もしない）
	void SetSelectedIndex(size_t index);

	//【クリック操作】画面のピクセルの点が、どの選択肢の上か（-1＝どれの上でもない・非表示）
	//★並べ方は Draw() と同じ式（見た目と当たりをずらさない）★
	int HitTestPx(float x, float y) const;

	// 現在選択Index取得
	size_t GetSelectedIndex() const
	{
		return m_selectedIndex;
	}

	// 選択確定
	bool ConfirmSelection();

	// 選択確定済み確認
	bool HasConfirmedSelection() const
	{
		return m_hasConfirmedSelection;
	}

	// 確定Index取得
	size_t GetConfirmedIndex() const
	{
		return m_confirmedIndex;
	}

	// 確定状態クリア
	void ClearConfirmedSelection();

	// 描画
	void Draw(UiRenderer& renderer);

private:

	// 通常色取得
	D2D1_COLOR_F GetNormalColor() const;

	// 選択中色取得
	D2D1_COLOR_F GetSelectedColor() const;

private:

	// 描画領域
	D2D1_RECT_F m_rectPx =
		D2D1::RectF(
			980.0f,
			220.0f,
			1580.0f,
			520.0f
		);

	// 選択肢配列
	std::vector<Item> m_items;

	// 現在選択Index
	size_t m_selectedIndex = 0;

	// 表示状態
	bool m_visible = false;

	// 選択確定済み
	bool m_hasConfirmedSelection = false;

	// 確定されたIndex
	size_t m_confirmedIndex = 0;

	// 内側余白
	float m_innerPadding = 12.0f;

	// 項目間隔
	float m_itemGap = 8.0f;

	// 1項目高さ
	float m_itemHeight = 36.0f;

	// カーソル表示用
	ui::text::TextBlock m_cursorBlock{};

	// カーソル描画幅
	float m_cursorWidth = 28.0f;

	// 選択時文字オフセット
	float m_selectedTextOffsetX = 8.0f;
};