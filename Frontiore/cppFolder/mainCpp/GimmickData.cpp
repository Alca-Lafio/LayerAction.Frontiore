
#include "../../headerFolder/mainHeader/GimmickData.h"
#include "../../headerFolder/mainHeader/Editor/GridSystem.h"

#include <utility> //std::move（第11週-M5：印の付け直しで残す一覧を移すのに使う）を使うために必要
#include "../../headerFolder/System/ConsoleLogger.h" //【弾で破壊可能型を壊す修正】破壊可能型の命中・破壊のログに使う
#include <cmath>   //【AL-2 ギミック描画の3D化】std::sqrt・std::atan2・std::cos・std::sin（反射壁の矢印）を使うために必要

TerrainAABB BuildGimmickAABB(const StageGimmickData& gimmick) {

	TerrainAABB result;

	//マスの左上角のワールド座標を求める
	//（複数マス対応のため、Centerではなく左上基準で取得してから、幅・高さ分のオフセットを自前で加える）
	GridSystem gridSystem;
	gridSystem.SetAnchor(GridSnapAnchor::TopLeft);
	Vector2 topLeftWorldPos = gridSystem.GridToWorld(gimmick.gridX, gimmick.gridY);

	//幅・高さ分のピクセルサイズ
	float pixelWidth = static_cast<float>(gimmick.params.widthInCells) * GRID_CELL_SIZE;
	float pixelHeight = static_cast<float>(gimmick.params.heightInCells) * GRID_CELL_SIZE;

	//中心座標を求める：X軸は左上から+半分。
	//Y軸は「上に行くほどプラス」という座標系のため、マス左上から下方向＝マイナス方向に半分オフセットする
	float centerWorldX = topLeftWorldPos.x + (pixelWidth * 0.5f);
	float centerWorldY = topLeftWorldPos.y - (pixelHeight * 0.5f);

	//抽象単位（1マス=1.0）に変換して格納する
	result.pos = MakeFloat3(centerWorldX / GRID_CELL_SIZE, centerWorldY / GRID_CELL_SIZE, 0.0f);
	result.size = MakeFloat3(
		static_cast<float>(gimmick.params.widthInCells),
		static_cast<float>(gimmick.params.heightInCells),
		0.0f
	);
	result.layerID = gimmick.layerID;

	//【第13週-M3】depthID の引き継ぎを追加した
	//layerID は従来から引き継がれていたが、TerrainAABB に depthID が
	//存在しなかったため、depth の情報が失われていた。
	//Step2 で TerrainAABB に depthID を追加したので、ここでも引き継ぐ。
	//これが無いと、TerrainAABB のデフォルト値（Depth_Middle）が使われてしまい、
	//「奥のdepthに置いたトゲに、手前のdepthを走っているプレイヤーがぶつかる」
	//という挙動になる
	result.depthID = gimmick.depthID;

	//動く床の場合、現在の往復移動オフセットをそのまま加算する
	//（currentMoveOffsetは抽象単位で管理されているため、単位変換は不要）
	if (gimmick.gimmickType == Gimmick_MovingFloor) {
		result.pos.x += gimmick.currentMoveOffset.x;
		result.pos.y += gimmick.currentMoveOffset.y;
	}

	return result;
}

int GetGimmickPaletteID(GimmickType gimmickType) {
	//Gimmick_Destructible(1)→120, Gimmick_ConstantDamage(2)→121, ...という対応
	return 120 + (static_cast<int>(gimmickType) - 1);
}

bool DoesGimmickCollideAsTerrain(const StageGimmickData& gimmick) {
	//【AL-2 ギミック描画の3D化】StageData::FixedUpdate() の地形一覧の組み立てに書かれていた判定を、そのまま関数にしたもの
	switch (gimmick.gimmickType) {
	case Gimmick_Destructible:
		//破壊可能型：壊れていない間は無条件で地形あり（hasTerrainCollisionの値は見ない）
		return !gimmick.isDestroyed;
	case Gimmick_ConstantDamage:
		//常時ダメージ型：ギミックごとの設定（hasTerrainCollision）に従う
		return gimmick.params.hasTerrainCollision;
	case Gimmick_ReflectWall:
		//【第9週-M3】反射壁：常に地形あり（壁としてすり抜けない）
		return true;
	case Gimmick_MovingFloor:
		//【第9週-M3】動く床：常に地形あり（hasTerrainCollisionは参照しない。常時ダメージ型専用の仕様のため）
		return true;
	default:
		//None 等：地形なし
		return false;
	}
}

void ApplyDamageToDestructible(StageGimmickData& gimmick, float attackDamage) {
	//【弾で破壊可能型を壊す修正】PlayerActor::ExecuteGimmickHitCheck() にあった処理を、そのまま関数にしたもの

	//ダメージ量の決定：0以上なら固定値、-1なら攻撃の威力(float)を使う
	int damageAmount = gimmick.params.destroyDamagePerHit;
	if (damageAmount < 0) {
		gimmick.currentDurability -= static_cast<int>(attackDamage);
	}
	else {
		gimmick.currentDurability -= damageAmount;
	}

	ConsoleLogger::LogF("[DEBUG] 破壊可能ギミック命中（残り耐久値={}）", gimmick.currentDurability);

	//耐久値が尽きたら、即座に破壊フラグを立てる（地形当たり判定は次フレームの合成処理から即除外される）
	if (gimmick.currentDurability <= 0 && !gimmick.isDestroyed) {
		gimmick.isDestroyed = true;
		gimmick.destroyFlashTimer = 0.2f; //フラッシュ演出の長さ（仮値。後で調整可能）
		ConsoleLogger::LogF("[DEBUG] 破壊可能ギミック 破壊完了");
	}
}

Vector4 GetGimmickColor(const StageGimmickData& gimmick) {
	//【AL-2 ギミック描画の3D化】インゲーム・エディタ・プレビューに直書きされていた色を1つにまとめた（数値は仮値のまま）
	//※1.0を超える値は、白い画像に掛けた時に明るく見せるための既存の値（変えていない）
	switch (gimmick.gimmickType) {
	case Gimmick_Destructible:
		//破壊演出中：明るい赤系フラッシュ／通常時：木箱・岩をイメージした落ち着いた色
		return gimmick.isDestroyed ? MakeFloat4(1.0f, 0.3f, 0.3f, 1.0f) : MakeFloat4(0.7f, 0.5f, 0.3f, 1.0f);
	case Gimmick_ConstantDamage:
		//危険を示すオレンジ系の警告色
		return MakeFloat4(1.3f, 0.6f, 0.2f, 1.0f);
	case Gimmick_ReflectWall:
		//反射・跳ね返りをイメージした水色系
		return MakeFloat4(0.3f, 0.8f, 1.3f, 1.0f);
	case Gimmick_MovingFloor:
		//稼働ギミックを示す黄緑系
		return MakeFloat4(0.6f, 1.3f, 0.4f, 1.0f);
	default:
		//想定外：白
		return MakeFloat4(1.0f, 1.0f, 1.0f, 1.0f);
	}
}

bool BuildReflectArrowParts(Vector2 center, Vector2 direction, float boxShortSide, float cellSize,
	std::array<ReflectArrowPart, 3>& outParts) {

	//向きの長さを求め、ほぼ0なら矢印は描かない
	const float length = std::sqrt(direction.x * direction.x + direction.y * direction.y);
	if (length < VECTOR_EPSILON) {
		return false;
	}

	//向きを長さ1にする
	const float dirX = direction.x / length;
	const float dirY = direction.y / length;

	//矢印の大きさ（例の値。見た目で調整する）
	const float shaftLength = boxShortSide * 0.6f; //軸の長さ＝箱の短い辺の0.6倍
	const float thickness = cellSize * 0.1f;        //太さ＝0.1マス
	const float headLength = shaftLength * 0.4f;    //矢じりの長さ＝軸の0.4倍

	//向きの角度（度）。std::atan2(y, x) は向き(x, y)の角度をラジアンで返す（右＝0、反時計回りが＋）
	constexpr float RAD_TO_DEG = 180.0f / 3.14159265f;
	const float angleDeg = std::atan2(dirY, dirX) * RAD_TO_DEG;

	//[0] 軸：矢印の中心に置き、向きの角度で回す
	outParts[0] = ReflectArrowPart{ .center = center, .size = MakeFloat2(shaftLength, thickness), .angleDegrees = angleDeg };

	//矢じりの付け根＝軸の先端
	const float tipX = center.x + dirX * shaftLength * 0.5f;
	const float tipY = center.y + dirY * shaftLength * 0.5f;

	//[1][2] 矢じり：先端から ±135度の向きに伸びる板
	//板は中心で回るので、「先端から、矢じりの長さの半分だけその向きへ進んだ所」を中心にすると、先端でつながる
	constexpr float HEAD_ANGLE_DEG = 135.0f;
	for (int i = 0; i < 2; ++i) {
		const float headAngleDeg = angleDeg + ((i == 0) ? HEAD_ANGLE_DEG : -HEAD_ANGLE_DEG);
		const float headAngleRad = headAngleDeg / RAD_TO_DEG;
		const float headCenterX = tipX + std::cos(headAngleRad) * headLength * 0.5f;
		const float headCenterY = tipY + std::sin(headAngleRad) * headLength * 0.5f;
		outParts[1 + i] = ReflectArrowPart{ .center = MakeFloat2(headCenterX, headCenterY), .size = MakeFloat2(headLength, thickness), .angleDegrees = headAngleDeg };
	}

	return true;
}

//【AL-2 敵基盤3a】IsGimmickPaletteValue()・RebuildGimmickMarkers() は、
//IsPlacedObjectPaletteValue()・PlacePlacedObjectMarkers()（PlacedObject.h）と RebuildPlacedObjectMarkers()（FileLoad.cpp）へ移した

PlacementFootprint GetFootprint(const StageGimmickData& gimmick) {
	//ギミックの占有範囲＝原点から、パラメータの横・縦のマス数分
	//C++20の補足：{ .gridX = ... } は「指示付き初期化子」。メンバ名を書いて初期化できる（宣言順に書く）
	return PlacementFootprint{
		.gridX = gimmick.gridX,
		.gridY = gimmick.gridY,
		.layerID = gimmick.layerID,
		.depthID = gimmick.depthID,
		.width = gimmick.params.widthInCells,
		.height = gimmick.params.heightInCells,
	};
}

int GetPaletteValue(const StageGimmickData& gimmick) {
	//種別ごとの枠番号（120〜123）
	return GetGimmickPaletteID(gimmick.gimmickType);
}

void OffsetPlacement(StageGimmickData& gimmick, int dx, int dy) {
	//原点だけをずらす（パラメータ・実行時の値はそのまま）
	gimmick.gridX += dx;
	gimmick.gridY += dy;
}

Vector2 UpdateMovingFloor(StageGimmickData& gimmick, float dt) {

	//移動方向を正規化しておく
	Vector2 normalizedDir = VectorMath::Normalized(gimmick.params.moveDirection);

	//往路(+1)・復路(-1)で符号を切り替え、今フレームの移動量を求める
	float sign = gimmick.movingOutbound ? 1.0f : -1.0f;
	Vector2 delta = normalizedDir * gimmick.params.moveSpeed * dt * sign;

	//クランプ量の計算に使うため、更新前のオフセットを控えておく
	Vector2 prevOffset = gimmick.currentMoveOffset;
	gimmick.currentMoveOffset += delta;

	//normalizedDir方向への「符号付き進行量」をDot積で求める
	//（Length()だと常に0以上になり、復路で原点を通り過ぎた瞬間を検知できないため）
	float signedProgress = VectorMath::Dot(gimmick.currentMoveOffset, normalizedDir);

	if (gimmick.movingOutbound && signedProgress >= gimmick.params.moveRange) {
		//往路の終点（moveRange）に到達／通過した→そこでクランプして復路へ反転
		gimmick.currentMoveOffset = normalizedDir * gimmick.params.moveRange;
		gimmick.movingOutbound = false;
	}
	else if (!gimmick.movingOutbound && signedProgress <= 0.0f) {
		//復路の終点（原点）に到達／通過した→原点にクランプして往路へ反転
		gimmick.currentMoveOffset = { 0.0f, 0.0f };
		gimmick.movingOutbound = true;
	}

	//このフレームの実際の移動量（クランプ後の差分）を返す
	return gimmick.currentMoveOffset - prevOffset;
}

GimmickDefinitionTable::GimmickDefinitionTable() {

	// 破壊可能型：TileFill（敷き詰め）、サイズ編集不可（常に1×1固定）
	Table[Gimmick_Destructible].defaultTextureID = 0;
	Table[Gimmick_Destructible].defaultWidthInCells = 1;
	Table[Gimmick_Destructible].defaultHeightInCells = 1;
	Table[Gimmick_Destructible].defaultParams.durability = 3;
	Table[Gimmick_Destructible].defaultParams.destroyDamagePerHit = 1;
	Table[Gimmick_Destructible].dragBehavior = DragBehavior_TileFill;
	Table[Gimmick_Destructible].allowSizeEdit = false;

	// 常時ダメージ型：TileFill（敷き詰め）、サイズ編集不可（常に1×1固定）
	Table[Gimmick_ConstantDamage].defaultTextureID = 0;
	Table[Gimmick_ConstantDamage].defaultWidthInCells = 1;
	Table[Gimmick_ConstantDamage].defaultHeightInCells = 1;
	Table[Gimmick_ConstantDamage].defaultParams.contactDamage = 5;
	Table[Gimmick_ConstantDamage].defaultParams.damageInterval = 1.0f;
	Table[Gimmick_ConstantDamage].defaultParams.affectsPlayer = true;
	Table[Gimmick_ConstantDamage].defaultParams.affectsEnemy = false;
	Table[Gimmick_ConstantDamage].defaultParams.hasTerrainCollision = false;
	Table[Gimmick_ConstantDamage].dragBehavior = DragBehavior_TileFill;
	Table[Gimmick_ConstantDamage].allowSizeEdit = false;

	// 反射壁：Disabled（ドラッグ無効。レベルデザイン未確定のため保留）、サイズ編集は許可
	Table[Gimmick_ReflectWall].defaultTextureID = 0;
	Table[Gimmick_ReflectWall].defaultWidthInCells = 1;
	Table[Gimmick_ReflectWall].defaultHeightInCells = 1;
	Table[Gimmick_ReflectWall].defaultParams.reflectDirection = { -1.0f, 0.0f };
	Table[Gimmick_ReflectWall].defaultParams.powerModifier = 1.0f;
	Table[Gimmick_ReflectWall].dragBehavior = DragBehavior_Disabled;
	Table[Gimmick_ReflectWall].allowSizeEdit = true;

	// 動く床：SingleFootprint（範囲全体で1個）、サイズ編集は許可
	Table[Gimmick_MovingFloor].defaultTextureID = 0;
	Table[Gimmick_MovingFloor].defaultWidthInCells = 1;
	Table[Gimmick_MovingFloor].defaultHeightInCells = 1;
	Table[Gimmick_MovingFloor].defaultParams.moveDirection = { 1.0f, 0.0f };
	Table[Gimmick_MovingFloor].defaultParams.moveRange = 3.0f;
	Table[Gimmick_MovingFloor].defaultParams.moveSpeed = 2.0f;
	Table[Gimmick_MovingFloor].dragBehavior = DragBehavior_SingleFootprint;
	Table[Gimmick_MovingFloor].allowSizeEdit = true;
}

const GimmickDefinitionTable& GetGimmickDefinitionTable() {
	// static局所変数：この関数が最初に呼ばれた時に1回だけ生成され、
	// プログラム終了までずっと同じインスタンスを使い回す（C++11以降、初期化はスレッドセーフ）
	static GimmickDefinitionTable instance;
	return instance;
}
