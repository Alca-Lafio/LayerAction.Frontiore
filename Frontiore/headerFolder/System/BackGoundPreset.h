#pragma once

#include "Vector.h"
#include "constantFile.h"

// スクロール方向
enum class ScrollDirection {
	HorizontalScroll, // 横スクロール背景
	VerticalScroll, // 縦スクロール背景
	STATIC, // 固定背景
};

// 背景プリセットID
enum BackgroundPresetID {
	BG_NONE,
	BG_PRESET_DEFAULT,  // 仮置き（30マス）
	BG_PRESET_DEFAULT_H,  // 仮置き（30マス）
	BG_PRESET_PANEL_H,
	BG_PRESET_PANEL_V,
	BG_PRESET_Last,
};

// 背景プリセットのデータ
struct BackgroundPresetParam
{
	int fixedAxisBlockCount = 30; // スクロールしない、固定方向のマス数
	ScrollDirection scrDir = ScrollDirection::HorizontalScroll; //どの向きにスクロールするか
	// 実際の画像ピクセルサイズ
	//なので、画像の実際のサイズをそのまま入れても良いはず
	Vector2 imageSize = { 1920,1080 };
	const char* imgPath = "asset/image/background/Pier-in-a-port-town3.jpg"; // 画像ファイルのパス
	float parallaxY = 0.3f; // 縦方向の視差係数（0.0=固定, 1.0=カメラ同速）
	float parallaxX = 0.3f; // 横方向の視差係数（0.0=固定, 1.0=カメラ同速）
};

class BackGoundPreset {
public:

	// 背景プリセットデータ（静的な配列で管理）
	BackgroundPresetParam Bg_Preset[BG_PRESET_Last] = {
		{ // BG_NONE
			.fixedAxisBlockCount = 30,
			.scrDir = ScrollDirection::HorizontalScroll,
			.imageSize = { 1920,1080 },
			.imgPath = "asset/image/background/Pier-in-a-port-town3.jpg",
			//.imgPath = "asset/image/ui/Panel.png",
			.parallaxY = 0.0f,
			.parallaxX = 0.0f,
		},
		{ // BG_PRESET_DEFAULT
			.fixedAxisBlockCount = 30,
			.scrDir = ScrollDirection::HorizontalScroll,
			.imageSize = { 1920,1080 },
			.imgPath = "asset/image/background/Pier-in-a-port-town3.jpg",
			.parallaxY = 0.3f,
			.parallaxX = 0.0f,
		},
		{ // BG_PRESET_DEFAULT_H
			.fixedAxisBlockCount = 20,
			.scrDir = ScrollDirection::VerticalScroll,
			.imageSize = { 1920,1080 },
			.imgPath = "asset/image/background/Pier-in-a-port-town3.jpg",
			.parallaxY = 0.0f,
			.parallaxX = 0.3f,
		},
		{ // BBG_PRESET_PANEL_H
			.fixedAxisBlockCount = 30,
			.scrDir = ScrollDirection::HorizontalScroll,
			.imageSize = { 1600,900 },
			.imgPath = PANEL_PATH,
			.parallaxY = 0.3f,
			.parallaxX = 0.0f,
		},
		{ // BBG_PRESET_PANEL_V
			.fixedAxisBlockCount = 20,
			.scrDir = ScrollDirection::VerticalScroll,
			.imageSize = { 1600,900 },
			.imgPath = PANEL_PATH,
			.parallaxY = 0.0f,
			.parallaxX = 0.3f,
		},
	};

	// 背景タイル1枚のワールド座標上のサイズを返す関数
	Vector2 GetTileSize(const BackgroundPresetParam& param);

private:
};


