#include "../../headerFolder/textUtility/ChoiceView.h"
#include "../../headerFolder/textUtility/UiRenderer.h"
#include "../../headerFolder/textUtility/UiFontId.h"

#include <algorithm>

//====================================================
// 選択肢UIの描画領域を設定する
//====================================================

void ChoiceView::SetRectPx(const D2D1_RECT_F& rect)
{
	// UI全体の表示矩形を保存
	m_rectPx = rect;
}

//====================================================
// 選択肢UIの表示状態を切り替える
//====================================================

void ChoiceView::SetVisible(bool visible)
{
	// 表示/非表示状態を保存
	m_visible = visible;

	// 非表示時は確定状態解除
	if (!m_visible) {
		m_hasConfirmedSelection = false;
	}
}

//====================================================
// 選択肢内容を全消去する
//====================================================

void ChoiceView::Clear()
{
	// 内部項目削除
	m_items.clear();

	// 選択位置初期化
	m_selectedIndex = 0;

	// 確定状態解除
	m_hasConfirmedSelection = false;

	// 確定Index初期化
	m_confirmedIndex = 0;
}

//====================================================
// 選択肢一覧を設定する
//====================================================

void ChoiceView::SetItems(
	const std::vector<NovelChoice>& choices)
{
	// 既存状態初期化
	Clear();

	//------------------------------------------------
	// 全選択肢を生成
	//------------------------------------------------

	for (const auto& choice : choices)
	{
		// 1項目生成
		Item item{};

		//------------------------------------------------
		// Choice情報保存
		//------------------------------------------------

		// Choice構造体そのものを保存
		item.choice = choice;

		//------------------------------------------------
		// テキストブロック設定
		//------------------------------------------------

		// 使用フォント設定
		item.block.SetFontId(
			(unsigned char)UiFontId::Default);

		// 表示文字列設定
		item.block.SetTextUtf8(
			choice.textUtf8);

		// 文字省略無効
		item.block.SetTrimming(false);

		// リストへ追加
		m_items.emplace_back(std::move(item));
	}

	//------------------------------------------------
	// 初期選択位置
	//------------------------------------------------

	if (!m_items.empty()) {
		m_selectedIndex = 0;
	}

	//------------------------------------------------
	// カーソル設定
	//------------------------------------------------

	// 使用フォント
	m_cursorBlock.SetFontId(
		(unsigned char)UiFontId::Default);

	// カーソル文字
	m_cursorBlock.SetTextUtf8("▶");

	// 省略無効
	m_cursorBlock.SetTrimming(false);

	// カーソル色
	m_cursorBlock.SetColor(GetSelectedColor());
}

//====================================================
// 選択位置を上へ移動する
//====================================================

void ChoiceView::MoveUp()
{
	// 項目無し
	if (m_items.empty()) return;

	// 先頭なら末尾へ
	if (m_selectedIndex == 0)
	{
		m_selectedIndex = m_items.size() - 1;
	}
	else
	{
		// 1つ上へ
		--m_selectedIndex;
	}
}

//====================================================
// 選択位置を下へ移動する
//====================================================

void ChoiceView::MoveDown()
{
	// 項目無し
	if (m_items.empty()) return;

	// 次へ
	++m_selectedIndex;

	// 範囲外なら先頭
	if (m_selectedIndex >= m_items.size()) {
		m_selectedIndex = 0;
	}
}

//====================================================
//【クリック操作】番号を直接選ぶ
//====================================================

void ChoiceView::SetSelectedIndex(size_t index)
{
	// 範囲外は無視
	if (index >= m_items.size()) return;

	// 選び直す
	m_selectedIndex = index;
}

//====================================================
//【クリック操作】点がどの選択肢の上か
//====================================================

int ChoiceView::HitTestPx(float x, float y) const
{
	// 非表示・項目無しは当たらない
	if (!m_visible || m_items.empty()) return -1;

	// 枠の外は当たらない
	if (x < m_rectPx.left || x >= m_rectPx.right || y < m_rectPx.top || y >= m_rectPx.bottom) return -1;

	// 項目の左右（Draw() と同じ：枠の内側の余白の内）
	const float left = m_rectPx.left + m_innerPadding;
	const float right = m_rectPx.right - m_innerPadding;
	if (x < left || x >= right) return -1;

	// 項目の上下（Draw() と同じ：上の余白から、高さ＋間隔ごとに並ぶ）
	const float top = m_rectPx.top + m_innerPadding;
	for (size_t i = 0; i < m_items.size(); ++i)
	{
		// i 番目の項目の上端
		const float y0 = top + (m_itemHeight + m_itemGap) * static_cast<float>(i);

		// 項目の高さの中なら当たり（間隔の所は当たらない）
		if (y >= y0 && y < y0 + m_itemHeight) return static_cast<int>(i);
	}

	// どの項目の上でもない
	return -1;
}

//====================================================
// 現在選択中項目を確定する
//====================================================

bool ChoiceView::ConfirmSelection()
{
	// 項目無し
	if (m_items.empty()) return false;

	// 確定状態ON
	m_hasConfirmedSelection = true;

	// 確定Index保存
	m_confirmedIndex = m_selectedIndex;

	return true;
}

//====================================================
// 選択確定状態を解除する
//====================================================

void ChoiceView::ClearConfirmedSelection()
{
	// 確定状態解除
	m_hasConfirmedSelection = false;
}

//====================================================
// 通常文字色を返す
//====================================================

D2D1_COLOR_F ChoiceView::GetNormalColor() const
{
	// 白色
	return D2D1::ColorF(
		1.0f,
		1.0f,
		1.0f,
		1.0f);
}

//====================================================
// 選択中文字色を返す
//====================================================

D2D1_COLOR_F ChoiceView::GetSelectedColor() const
{
	// 黄色寄りカラー
	return D2D1::ColorF(
		1.0f,
		0.95f,
		0.35f,
		1.0f);
}

//====================================================
// 選択肢UI描画
//====================================================

void ChoiceView::Draw(UiRenderer& renderer)
{
	// 非表示
	if (!m_visible) return;

	// 項目無し
	if (m_items.empty()) return;

	//------------------------------------------------
	// 背景描画
	//------------------------------------------------

	renderer.FillBackplate(m_rectPx);

	//------------------------------------------------
	// 描画クリップ開始
	//------------------------------------------------

	renderer.PushClip(m_rectPx);

	//------------------------------------------------
	// レイアウト計算
	//------------------------------------------------

	// 左余白込み
	const float left =
		m_rectPx.left + m_innerPadding;

	// 上余白込み
	const float top =
		m_rectPx.top + m_innerPadding;

	// 内部幅
	const float w =
		(std::max)(
			1.0f,
			(m_rectPx.right - m_rectPx.left)
			- m_innerPadding * 2.0f);

	// テキスト描画幅
	const float textW =
		(std::max)(
			1.0f,
			w - m_cursorWidth);

	// カーソルサイズ
	m_cursorBlock.SetLayoutSizePx(
		m_cursorWidth,
		m_itemHeight);

	//------------------------------------------------
	// 全選択肢描画
	//------------------------------------------------

	for (size_t i = 0; i < m_items.size(); ++i)
	{
		// 現在Y
		const float y =
			top +
			(m_itemHeight + m_itemGap)
			* (float)i;

		// 選択中判定
		const bool selected =
			(i == m_selectedIndex);

		// テキスト開始X
		float textX = left;

		// レイアウトサイズ設定
		m_items[i].block.SetLayoutSizePx(
			textW,
			m_itemHeight);

		//------------------------------------------------
		// 選択中
		//------------------------------------------------

		if (selected)
		{
			// ハイライト矩形
			const D2D1_RECT_F selRect =
				D2D1::RectF(
					left - 6.0f,
					y - 2.0f,
					m_rectPx.right - m_innerPadding,
					y + m_itemHeight + 2.0f);

			// ハイライト描画
			renderer.FillSelectionHighlight(
				selRect);

			// 選択色
			m_items[i].block.SetColor(
				GetSelectedColor());

			// カーソル位置
			const float cursorX = left;
			const float cursorY = y;

			// カーソル描画
			m_cursorBlock.Draw(
				renderer,
				D2D1::Point2F(
					cursorX,
					cursorY));

			// テキスト位置調整
			textX +=
				m_cursorWidth +
				m_selectedTextOffsetX;
		}
		else
		{
			// 通常色
			m_items[i].block.SetColor(
				GetNormalColor());

			// カーソル予約幅
			textX += m_cursorWidth;
		}

		//------------------------------------------------
		// 選択肢文字描画
		//------------------------------------------------

		m_items[i].block.Draw(
			renderer,
			D2D1::Point2F(textX, y));
	}

	//------------------------------------------------
	// クリップ終了
	//------------------------------------------------

	renderer.PopClip();
}