#pragma once

#include "../System/Vector.h" // Vector2を使うために必要
#include "BlockData.h" // LayerID・DepthIDを使うために必要
#include "../System/Collision.h" // TerrainAABBを使うために必要
#include "PlacedObject.h" // 【AL-2 敵基盤3a】PlacementFootprintを使うために必要
#include <array> // 【AL-2 ギミック描画の3D化】std::array（反射壁の矢印の板3枚）を使うために必要

// ギミック種別
enum GimmickType {
	Gimmick_None, // ギミック無し（通常ブロック）
	Gimmick_Destructible, // 破壊可能型
	Gimmick_ConstantDamage, // 常時ダメージ型
	Gimmick_ReflectWall, // 反射壁
	Gimmick_MovingFloor, // 動く床
	LastGimmick, // 番兵。要素数カウント用
};

// ギミックの初期パラメータ（種別ごとに使うフィールドが異なる。論点2でフラット構造体方式を採用）
struct GimmickParams {
	int durability = 0; // 耐久値（破壊可能型）
	int contactDamage = 0; // 接触ダメージ量（常時ダメージ型）
	Vector2 reflectDirection = { 0.0f, 0.0f }; // 反射方向（反射壁）
	float powerModifier = 0.0f; // 威力補正値（反射壁）
	Vector2 moveDirection = { 0.0f, 0.0f }; // 移動方向（動く床）
	float moveRange = 0.0f; // 移動範囲（動く床）
	float moveSpeed = 0.0f; // 移動速度（動く床）

	// ---- 第8週-M5にて追加 ----
	int destroyDamagePerHit = 1; // 破壊可能型：1ヒットで減る耐久値量。0以上=固定値、-1=攻撃側のコンボ威力(float)を使う
	float damageInterval = 1.0f; // 常時ダメージ型：ダメージを与える間隔（秒）
	bool affectsPlayer = true; // 常時ダメージ型：プレイヤーにダメージを与えるか
	bool affectsEnemy = false; // 常時ダメージ型：敵にもダメージを与えるか（今回は未接続の器のみ）
	bool hasTerrainCollision = false; // 地形としての物理当たり判定を持つか（破壊可能型は使用側コードで常にtrue扱い）
	int widthInCells = 1; // 当たり判定サイズ：横マス数
	int heightInCells = 1; // 当たり判定サイズ：縦マス数

	// ---- 第11週-M7にて追加 ----
	// C++20の機能：比較演算子の自動生成。「= default」と書くだけで、全メンバを上から順に == で比べる関数が作られる
	// （上書き配置の「完全に同じギミックなら何もしない」判定に使う）。メンバのVector2は既にoperator==を持つので条件を満たす
	// 後でパラメータを足しても、比較に自動で含まれる（比べ忘れが起きない）
	bool operator==(const GimmickParams&) const = default;
};

// ステージに配置されたギミック1件分のデータ
struct StageGimmickData {
	// ---- 位置情報 ----
	int gridX = 0; // 配置マスのX座標
	int gridY = 0; // 配置マスのY座標
	LayerID layerID = LayerID::Layer_Default; // 配置レイヤー
	DepthID depthID = DepthID::Depth_Middle; // 配置depth

	// ---- セーブ対象 ----
	GimmickType gimmickType = Gimmick_None; // ギミック種別
	GimmickParams params = {}; // 初期パラメータ

	// ---- 実行時専用（セーブ非対象。ロード時にparamsから初期化する） ----
	int currentDurability = 0; // 現在の残り耐久値（破壊可能型）
	Vector2 currentMoveOffset = { 0.0f, 0.0f }; // 現在の往復移動オフセット（動く床）
	bool movingOutbound = true; // 現在moveDirection方向（往路）へ進行中かどうか（動く床）

	// ---- 第8週-M5にて追加（実行時専用） ----
	float currentDamageCooldown = 0.0f; // 常時ダメージ型：次にダメージを与えられるまでの残り時間
	bool isDestroyed = false; // 破壊可能型：耐久値0になった瞬間にtrueにする
	float destroyFlashTimer = 0.0f; // 破壊可能型：破壊演出（フラッシュ）の残り時間
};

// エディタでのShift+ドラッグ配置時、どういう挙動をするか
enum GimmickDragBehavior {
	DragBehavior_TileFill,       // ドラッグ範囲の各マスに、1×1のギミックをそれぞれ敷き詰める
	DragBehavior_SingleFootprint,// ドラッグ範囲全体を1個のギミックのサイズとして扱う
	DragBehavior_Disabled,       // ドラッグ操作自体を無効化する
};

// ギミック種別ごとの「配置時のデフォルト値・挙動」を定義するデータ
struct GimmickDefinition {
	int defaultTextureID = 0;              // デフォルトの見た目テクスチャID
	int defaultWidthInCells = 1;           // デフォルトサイズ：横マス数
	int defaultHeightInCells = 1;          // デフォルトサイズ：縦マス数
	GimmickParams defaultParams = {};      // 種別ごとのデフォルトパラメータ一式
	GimmickDragBehavior dragBehavior = DragBehavior_TileFill; // Shift+ドラッグ時の挙動
	bool allowSizeEdit = false;            // 配置前にwidthInCells/heightInCellsの入力欄を出すか
};

// GimmickDefinitionのテーブル本体（PlacementPaletteと同じ構成方針：コンストラクタで埋める）
class GimmickDefinitionTable {
public:
	GimmickDefinitionTable(); // コンストラクタでTable[]を埋める
	GimmickDefinition Table[LastGimmick];
};

// テーブル本体への参照を返す（呼ばれるたびに作り直さないよう、内部でstatic保持する）
const GimmickDefinitionTable& GetGimmickDefinitionTable();

//ギミック1件分の位置・サイズから、地形当たり判定用のTerrainAABBを組み立てる
//（StageData・PlayerActorの両方から使うため、フリー関数として定義する）
TerrainAABB BuildGimmickAABB(const StageGimmickData& gimmick);

//指定したギミック種別に対応する、PlacementPalette::Palette[]上のインデックス（120〜123）を返す
//（PlacementPalette.cppでの Palette[120]=Destructible, [121]=ConstantDamage, [122]=ReflectWall, [123]=MovingFloor
//　という割り当てと1:1対応。値がズレたら両方一緒に直すこと）
int GetGimmickPaletteID(GimmickType gimmickType);

//【AL-2 敵基盤3a】ギミックのパレット値の判定（IsGimmickPaletteValue）は、
//配置物全般の判定 IsPlacedObjectPaletteValue()（PlacedObject.h、120〜127）に置き換えた

//【AL-2 敵基盤3a】ロード時の印の付け直し（RebuildGimmickMarkers）は、全種類を扱う
//RebuildPlacedObjectMarkers()（FileLoad.cpp）と、1種類分の PlacePlacedObjectMarkers()（PlacedObject.h）に移した

//【AL-2 ギミック描画の3D化】ギミックが「地形として当たるか」（地形一覧の組み立てと描画の両方から使う）
//破壊可能型＝壊れていなければ当たる、常時ダメージ型＝hasTerrainCollision の設定に従う、反射壁・動く床＝常に当たる
//★地形として当たるかの判定は、必ずこの関数を通す★（当たり判定と見た目（不透明か半透明か）を食い違わせないため。ピラー③）
bool DoesGimmickCollideAsTerrain(const StageGimmickData& gimmick);

//【弾で破壊可能型を壊す修正】破壊可能型ギミックに1回分のダメージを与える（近接・プレイヤーの弾の両方から使う）
//ダメージ量：destroyDamagePerHit が0以上ならその固定値、-1なら attackDamage（攻撃の威力）を使う
//耐久値が尽きたら、破壊の印（isDestroyed）を立てて破壊演出（赤く光る）を始める
//（地形当たり判定からは、次のフレームの地形一覧の組み立てで外れる）
//※呼ぶ側は「破壊可能型で、まだ壊れていない」ことを確かめてから呼ぶ
void ApplyDamageToDestructible(StageGimmickData& gimmick, float attackDamage);

//【AL-2 ギミック描画の3D化】ギミックの種類の色（インゲーム・エディタ・プレビューの3か所で同じ色を使う）
//破壊可能型の破壊演出中（isDestroyed）は赤。不透明度は1.0で返すので、半透明にしたい所は呼ぶ側で .a を変える
Vector4 GetGimmickColor(const StageGimmickData& gimmick);

//【AL-2 ギミック描画の3D化】反射壁の矢印を作る、細長い板1枚分（中心・大きさ・回転角）
struct ReflectArrowPart {
	Vector2 center = { 0.0f, 0.0f }; //板の中心（呼ぶ側と同じ単位）
	Vector2 size = { 0.0f, 0.0f };   //板の大きさ（x＝長さ、y＝太さ。呼ぶ側と同じ単位）
	float angleDegrees = 0.0f;       //回転角（度。cls_Object::SetAngle() に渡す。反時計回りが＋）
};

//【AL-2 ギミック描画の3D化】反射壁の矢印（軸1本＋矢じり2本）の板3枚の位置・大きさ・角度を求める
//インゲームとエディタで同じ計算を使うため、1つにまとめた（ピラー③）
//center       : 矢印の中心（ワールド座標。Yは上が＋）
//direction    : 矢印の向き（reflectDirection。正規化していなくてよい）
//boxShortSide : ギミックの箱の短い辺の長さ（軸の長さ＝この0.6倍）
//cellSize     : 1マスの大きさ（太さ＝この0.1倍）。center・boxShortSide と同じ単位で渡す
//outParts     : 板3枚（[0]＝軸、[1][2]＝矢じり）
//戻り値：向きが(0,0)（長さがほぼ0）なら false（矢印は描かない）
bool BuildReflectArrowParts(Vector2 center, Vector2 direction, float boxShortSide, float cellSize,
	std::array<ReflectArrowPart, 3>& outParts);

//【AL-2 敵基盤3a】配置オブジェクトとしての、ギミックの3つの関数（エディタの共通の操作・印の付け直しから使う）
//占有範囲：原点・レイヤー・depth・幅（widthInCells）・高さ（heightInCells）
PlacementFootprint GetFootprint(const StageGimmickData& gimmick);
//原点のマスに書く枠番号（GetGimmickPaletteID() を呼ぶだけ。120〜123）
int GetPaletteValue(const StageGimmickData& gimmick);
//原点をずらす（パラメータ・実行時の値はそのまま）
void OffsetPlacement(StageGimmickData& gimmick, int dx, int dy);

//動く床の往復移動ロジックを1フレーム分進める
//gimmick.currentMoveOffset・gimmick.movingOutboundを直接書き換える
//戻り値：このフレームで実際に移動した量（差分）。プレイヤー追従処理で使う
Vector2 UpdateMovingFloor(StageGimmickData& gimmick, float dt);