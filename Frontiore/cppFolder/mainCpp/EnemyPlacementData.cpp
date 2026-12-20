#include "../../headerFolder/mainHeader/EnemyPlacementData.h"

PlacementFootprint GetFootprint(const StageEnemyData& enemy) {
	//敵の占有範囲は常に1×1マス
	//C++20の補足：{ .gridX = ... } は「指示付き初期化子」。メンバ名を書いて初期化できる（宣言順に書く）
	return PlacementFootprint{
		.gridX = enemy.gridX,
		.gridY = enemy.gridY,
		.layerID = enemy.layerID,
		.depthID = enemy.depthID,
		.width = 1,
		.height = 1,
	};
}

int GetPaletteValue(const StageEnemyData& enemy) {
	//敵は種類を問わず124（種類はマスではなく配置データの typeID で区別する）
	(void)enemy; //使わない引数の警告を出さないための書き方
	return ENEMY_PALETTE_VALUE;
}

void OffsetPlacement(StageEnemyData& enemy, int dx, int dy) {
	//原点だけをずらす（種類はそのまま）
	enemy.gridX += dx;
	enemy.gridY += dy;
}
