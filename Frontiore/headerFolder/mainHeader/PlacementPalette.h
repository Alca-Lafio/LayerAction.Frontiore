
#pragma once

// このファイルが担当するもの：
// ・PlaceableCategory（配置物の大分類）
// ・PaletteEntry（パレット1枠分のデータ）
// ・PlacementPalette（128枠のテーブル本体）

// 配置物の大分類を表すenum
enum PlaceableCategory {
	Category_Block,		// 通常のブロック
	Category_Enemy,		// 敵（【AL-2 敵基盤3b】パレットの124番。エディタで1体ずつ置く）
	Category_Gimmick,	// ギミック
	Category_Marker,	// 【第15週-M0】スタート・ゴール（パレットの125番・127番。categoryLocalID に StageMarkerType の値。マスには書かない）
	LastCategory,		// 番兵。要素数カウント用
};

// パレット1枠分のデータ
struct PaletteEntry {
	PlaceableCategory category = Category_Block;	// このパレット番号が何のカテゴリか
	int categoryLocalID = 0;						// カテゴリ内でのID（Block=textureID、Gimmick=GimmickType値、Marker=StageMarkerType値）
};

// パレット定義テーブル本体（128枠固定）
class PlacementPalette {
public:
	PlacementPalette();	// コンストラクタでPalette[]を埋める

	static constexpr int PALETTE_SIZE = 128;	// パレットの総数

	PaletteEntry Palette[PALETTE_SIZE];	// 実際のテーブル本体
};

//指定したマスの値（PlacementPaletteのインデックス）が、通常ブロックかどうかを判定する
//範囲外の値・占有マーカー(-1)の場合もfalseを返す
bool IsBlockCell(int paletteValue);
