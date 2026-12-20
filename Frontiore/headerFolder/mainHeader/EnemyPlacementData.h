#pragma once
#include "BlockData.h"           //LayerID・DepthIDを使うために必要
#include "PlacedObject.h"        //PlacementFootprintを使うために必要
#include "EnemyTypeDefinition.h" //EnemyTypeIDを使うために必要

//【AL-2 敵基盤3b】ステージに配置された敵1体分の「配置データ」
//★配置データだけを持つ★（耐久・状態・速度などの実行中の値は EnemyActor が持つ）
//★ステージファイルへ丸ごとバイナリで書く★
//　メンバを後から足す・並び順を変えると、既存のファイルが読めなくなる（ギミックと同じ）。
//　足す時は新しいバージョンで別の記録にすること。列挙型には大きさ（: uint8_t 等）が付いているものだけを使う
//※配置ごとのパラメータの上書きはしない（種類の定義表の値をそのまま使う）
struct StageEnemyData {
	int gridX = 0;                              //配置マスのX座標
	int gridY = 0;                              //配置マスのY座標
	LayerID layerID = LayerID::Layer_Default;   //配置レイヤー
	DepthID depthID = DepthID::Depth_Middle;    //配置depth
	EnemyTypeID typeID = EnemyTypeID::Default;  //敵の種類（番号は明示・変えない・再利用しない）
};

//【AL-2 敵基盤3b】配置オブジェクトとしての、敵の3つの関数（ギミックと同じ名前のオーバーロード）
//占有範囲：常に1×1マス
PlacementFootprint GetFootprint(const StageEnemyData& enemy);
//原点のマスに書く枠番号：124
int GetPaletteValue(const StageEnemyData& enemy);
//原点をずらす（種類はそのまま）
void OffsetPlacement(StageEnemyData& enemy, int dx, int dy);

//【AL-2 敵基盤3b】敵の原点のマスに書く枠番号（PlacementPalette の124番）
inline constexpr int ENEMY_PALETTE_VALUE = 124;
