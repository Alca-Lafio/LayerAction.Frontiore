#include "../../headerFolder/System/BackGoundPreset.h"

// 背景タイル1枚のワールド座標上のサイズを返す
Vector2 BackGoundPreset::GetTileSize(const BackgroundPresetParam& param) {

	float fixedWorldSize = param.fixedAxisBlockCount * GRID_CELL_SIZE;

	float scaleRatio;
	Vector2 tileSize = {};

	switch (param.scrDir)
	{
	case ScrollDirection::HorizontalScroll:
		// 横スクロール → 高さ固定（縦方向の全スクロール範囲をカバー）
		scaleRatio = fixedWorldSize / param.imageSize.y; // 高さ基準でスケール比算出
		tileSize.x = param.imageSize.x * scaleRatio; // 幅はアスペクト比で計算
		tileSize.y = fixedWorldSize; // 高さ固定
		break;

	case ScrollDirection::VerticalScroll:
		// 縦スクロール → 幅固定（横方向の全スクロール範囲をカバー）
		scaleRatio = fixedWorldSize / param.imageSize.x; // 幅基準でスケール比算出
		tileSize.x = fixedWorldSize; // 幅固定
		tileSize.y = param.imageSize.y * scaleRatio; // 高さはアスペクト比で計算
		break;

	case ScrollDirection::STATIC:
	default:
		// 固定背景 → 画面サイズに合わせる
		tileSize.x = SCREEN_WIDTH;
		tileSize.y = SCREEN_HEIGHT;
		break;
	}

	return tileSize;
}
