#pragma once

#include <windows.h>
#include <d2d1.h>

// COM解放用マクロ
#ifndef SAFE_RELEASE
#define SAFE_RELEASE(p) do { if ((p) != nullptr) { (p)->Release(); (p) = nullptr; } } while(0)
#endif

// HRESULT失敗判定ラッパー
inline bool HR_FAILED(HRESULT hr)
{
	return FAILED(hr);
}

// Direct2Dカラー生成ヘルパー
inline D2D1_COLOR_F ColorF(float r, float g, float b, float a = 1.0f)
{
	D2D1_COLOR_F c{};

	c.r = r; // 赤成分

	c.g = g; // 緑成分

	c.b = b; // 青成分

	c.a = a; // アルファ

	return c;
}