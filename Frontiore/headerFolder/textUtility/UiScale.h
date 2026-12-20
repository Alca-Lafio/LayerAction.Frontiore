#pragma once

#include "UiCommon.h"
#include <d2d1.h>

// 仮想解像度 → 実画面変換クラス
class UiScale
{
public:

	// 基準仮想横幅
	static constexpr float kVirtualW = 1600.0f;

	// 基準仮想高さ
	static constexpr float kVirtualH = 900.0f;

	// 実解像度更新
	void Update(int actualW, int actualH);

	// 現在スケール取得
	float Scale() const
	{
		return m_scale;
	}

	// 横オフセット取得
	float OffsetX() const
	{
		return m_offsetX;
	}

	// 縦オフセット取得
	float OffsetY() const
	{
		return m_offsetY;
	}

	// 仮想座標 → 実ピクセル座標変換
	D2D1_POINT_2F ToPixelPoint(float vx, float vy) const;

	// 仮想矩形 → 実ピクセル矩形変換
	D2D1_RECT_F ToPixelRect(float l, float t, float r, float b) const;

private:

	// 実画面横幅
	int m_actualW = 1600;

	// 実画面高さ
	int m_actualH = 900;

	// 現在スケール倍率
	float m_scale = 1.0f;

	// 横黒帯オフセット
	float m_offsetX = 0.0f;

	// 縦黒帯オフセット
	float m_offsetY = 0.0f;
};