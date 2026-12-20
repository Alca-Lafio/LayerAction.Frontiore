#pragma once

//画像のピクセルサイズから、当たり判定(AABB)の初期値を自動計算するための専用ファイル
//AssetMetaHeaderの colliderOffsetX/Y・colliderSizeX/Y を埋めるためだけに使う専用ロジック

//当たり判定(AABB)の初期値をまとめて返すための結果構造体
//AssetMetaHeaderのデフォルト値と完全に一致させてある（-1.0fが「未計算」を表す約束事も同じ）
struct InitialColliderResult {

	//当たり判定の中心オフセットX（現状は常に0.0f固定。基準点の作り分けは11週-M4で対応予定）
	float offsetX = 0.0f;

	//当たり判定の中心オフセットY（同上）
	float offsetY = 0.0f;

	//当たり判定の幅（抽象単位。-1.0fは「未計算」を表す）
	float sizeX = -1.0f;

	//当たり判定の高さ（抽象単位。意味はsizeXと同様）
	float sizeY = -1.0f;
};

//画像のピクセルサイズ(imageWidth, imageHeight)から、当たり判定の初期値を計算する関数
//・単位は抽象単位（1.0 = 1マス = GRID_CELL_SIZEピクセル）に変換して返す
//・オフセットは常に0,0固定（画像は現状すべて中心原点で描画されるため）
//・imageWidth/imageHeightが不正な値(0以下)の場合は、計算せず未計算状態のまま返す
InitialColliderResult CalculateInitialCollider(int imageWidth, int imageHeight);