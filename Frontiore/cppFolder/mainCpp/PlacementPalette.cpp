
#include "../../headerFolder/mainHeader/PlacementPalette.h"
#include "../../headerFolder/mainHeader/GimmickData.h"	// GimmickTypeを使うために必要
#include "../../headerFolder/mainHeader/StageSettings.h"	// 【第15週-M0】StageMarkerTypeを使うために必要

PlacementPalette::PlacementPalette() {

	// 0番：空白予約枠（デフォルト値のままでよいが、明示のため書いておく）
	Palette[0] = { .category = Category_Block, .categoryLocalID = 0 };

	// 1〜119番：ブロック用。仮でpalletID＝textureIDの1:1対応にしている
	// （実際のtextureID割り当てが固まったら、ここを合わせて調整する）
	for (int i = 1; i <= 119; ++i) {
		Palette[i] = { .category = Category_Block, .categoryLocalID = i };
	}

	// 120〜123番：ギミック4種を割り当て
	Palette[120] = { .category = Category_Gimmick, .categoryLocalID = Gimmick_Destructible };
	Palette[121] = { .category = Category_Gimmick, .categoryLocalID = Gimmick_ConstantDamage };
	Palette[122] = { .category = Category_Gimmick, .categoryLocalID = Gimmick_ReflectWall };
	Palette[123] = { .category = Category_Gimmick, .categoryLocalID = Gimmick_MovingFloor };

	// 【AL-2 敵基盤3b】124番：敵（種類を問わず124。種類は配置データの typeID で区別するので categoryLocalID は使わない）
	Palette[124] = { .category = Category_Enemy, .categoryLocalID = 0 };

	// 【第15週-M0】125番：スタート・127番：ゴール（categoryLocalID に StageMarkerType の値）
	// ※マーカーはマスの配列に書き込まない（ステージ設定のデータだけが正）。この番号はパレット上の割り当て
	Palette[125] = { .category = Category_Marker, .categoryLocalID = static_cast<int>(StageMarkerType::Start) };
	Palette[127] = { .category = Category_Marker, .categoryLocalID = static_cast<int>(StageMarkerType::Goal) };

	// 126番：チェックポイント（予約）
	// ※カテゴリは使う時に足す。それまでは今まで通り Category_Enemy のままにしておく
	// 　（Category_Block にすると IsBlockCell() がブロック扱いしてしまうため）
	Palette[126] = { .category = Category_Enemy, .categoryLocalID = 0 };
}

bool IsBlockCell(int paletteValue) {

	//【第13週-M3】範囲チェックを「< 0」から「<= 0」へ変更した
	//★0番（空白予約枠）のカテゴリが Category_Block になっているため★
	//　PlacementPalette::PlacementPalette()
	//　　Palette[0] = { .category = Category_Block, .categoryLocalID = 0 };
	//そのため従来は IsBlockCell(0) が true を返していた。
	//既存の呼び出し元は「== 0」を先にチェックすることで回避していたが、
	//その前提は関数名にもコメントにも書かれていなかった。
	//第13週-M3の完全埋没判定では、隣接6マスを素直に IsBlockCell() で調べるため、
	//このままだと★空白マスがブロックと判定され、全ブロックが埋没扱いになり、
	//地形が1つも描画されなくなる★
	//「< 0」を「<= 0」に変えることで、0チェック不要で単独で正しく判定できる関数になる。
	//既存の呼び出し元はすべて0を先に弾いているため、挙動は一切変わらない
	if (paletteValue <= 0 || paletteValue >= PlacementPalette::PALETTE_SIZE) {
		return false;
	}

	//参照専用に1個だけ生成して使い回す（GetGimmickDefinitionTable()と同じ考え方）
	static PlacementPalette palette;
	return palette.Palette[paletteValue].category == Category_Block;
}