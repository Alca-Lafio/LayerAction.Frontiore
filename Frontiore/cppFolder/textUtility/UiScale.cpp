#include "../../headerFolder/textUtility/UiScale.h"
#include <algorithm>

// 実解像度更新
void UiScale::Update(int actualW, int actualH)
{
	// 幅0対策
	m_actualW = (actualW > 0) ? actualW : 1;

	// 高さ0対策
	m_actualH = (actualH > 0) ? actualH : 1;

	// 仮想解像度に対する横倍率
	const float sx =
		static_cast<float>(m_actualW) / kVirtualW;

	// 仮想解像度に対する縦倍率
	const float sy =
		static_cast<float>(m_actualH) / kVirtualH;

	// Fit方式
	// 縦横どちらか小さい方へ合わせる
	m_scale = (std::min)(sx, sy);

	// 実際に使用される描画幅
	const float usedW = kVirtualW * m_scale;

	// 実際に使用される描画高さ
	const float usedH = kVirtualH * m_scale;

	// 左右黒帯分オフセット
	m_offsetX =
		(static_cast<float>(m_actualW) - usedW) * 0.5f;

	// 上下黒帯分オフセット
	m_offsetY =
		(static_cast<float>(m_actualH) - usedH) * 0.5f;
}

// 仮想座標を実ピクセル座標へ変換
D2D1_POINT_2F UiScale::ToPixelPoint(float vx, float vy) const
{
	return D2D1::Point2F(

		// X座標変換
		vx * m_scale + m_offsetX,

		// Y座標変換
		vy * m_scale + m_offsetY
	);
}

// 仮想矩形を実ピクセル矩形へ変換
D2D1_RECT_F UiScale::ToPixelRect(float l, float t, float r, float b) const
{
	// 左上座標変換
	const auto p0 = ToPixelPoint(l, t);

	// 右下座標変換
	const auto p1 = ToPixelPoint(r, b);

	// 実ピクセル矩形生成
	return D2D1::RectF(
		p0.x,
		p0.y,
		p1.x,
		p1.y
	);
}