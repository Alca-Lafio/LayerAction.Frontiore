#pragma once
#include <cstdint> //uint8_tを使うために必要
#include "../System/Vector.h" //【AL-3 10A1】Vector2（塞がっていた時のノックバック速度）を使うために必要（Windows.hを巻き込まない）
#include "LayerTransition.h"  //【AL-4 10A2】SlotPoint（壁ドンの段取りの地点）を使うために必要（中身が素の型と、標準ライブラリだけを読む部品なので、Windows.hを巻き込まない）

//【AL-3 10A3】吹っ飛び移動（スマッシュで隣のレイヤーへ飛ばす）に使うデータ
//※中身が素の列挙型・構造体だけなので、Windows.hを巻き込まない（EnemyActor.hから読んでよい）

//スマッシュの方向（どちらのレイヤーへ飛ばすか）
//上（W・↑）＝奥、下（S・↓）＝手前。既定は奥
//※列挙型は登録しない（共通ルール）。番号も保存しないので明示しない
enum class SmashDirection : uint8_t
{
	Back,  //奥へ（レイヤー番号+1）
	Front, //手前へ（レイヤー番号−1）
};

//吹っ飛ばしの要求（スマッシュが当たった瞬間に作り、StageData が行き先を決めて StartLaunch() へ渡す）
//値は当たった瞬間にコピーする（設定値は参照、発生した瞬間の値はコピー）
struct LaunchRequest
{
	SmashDirection direction = SmashDirection::Back; //どちらのレイヤーへ飛ばすか
	float directionX = 1.0f;                         //横に飛ばす向き（+1：右、−1：左）。攻撃側から見て奥へずらす向き
	float defeatFlySpeed = 0.0f;                     //コピーした撃破吹っ飛びの速さ（マス/秒。10A2の壁ドンで使う）

	//【AL-3 10A1】行き先が塞がっていた時のノックバック速度（マス/秒。向きを掛ける前。スマッシュの段の値を当たった瞬間にコピー）
	//AL-3では、塞がっていたらこれでノックバックする（10A2で壁ドンに置き換える）
	//【AL-4 10A2】壁ドンを始められなかった時（部品の開始に失敗した時）のノックバックに使う
	Vector2 knockbackVelocity = { 0.0f, 0.0f };
};

//【AL-4 10A2】吹っ飛び移動中の段階
//普通の吹っ飛び移動は Normal。壁ドンは「壁へ向かう（WallApproach）」→「跳ね返る（WallBounce）」の2段階
//※列挙型は登録しない（共通ルール）。番号も保存しないので明示しない
enum class LaunchPhase : uint8_t
{
	Normal,       //普通の吹っ飛び移動（隣のレイヤーへ飛ぶ）
	WallApproach, //壁ドンの段階1：壁へ向かう（終わったら「壁に着いた」知らせを立てる）
	WallBounce,   //壁ドンの段階2：跳ね返る（終わったら復帰中へ）
};

//【AL-4 10A2】吹っ飛ばしの行き先を決めた結果の種類
enum class LaunchDecisionKind : uint8_t
{
	Launch, //飛べる（到着地点へ普通の吹っ飛び移動）
	Wall,   //塞がっている（壁ドン。隣のレイヤーが無い＝レイヤーの端も含む）
};

//【AL-4 10A2】吹っ飛ばしの行き先を決めた結果（StageData::DecideLaunch() が返す）
//飛べる時は到着地点、塞がっている時は壁ドンの段取りを作るための情報を入れる
struct LaunchDecision
{
	LaunchDecisionKind kind = LaunchDecisionKind::Wall; //飛べる／壁

	//飛べる時の到着地点
	SlotPoint arrival;

	//壁の時、段階1の行き先（最後に空いていたスロット。出発時の高さ）
	SlotPoint wallStageEnd;

	//壁の時、最後に空いていたスロットと最初に塞がったスロットの境目の描画Z（★ピクセル。SlotToWorldZ() と同じ単位★。演出の位置に使う）
	float wallBoundaryZ = 0.0f;

	//壁の時、反射壁か（反射壁と他の地形の両方に重なっていたら、反射壁を優先する）
	bool isReflectWall = false;

	//反射壁の時、そのギミックの番号（ギミックの一覧の添字。reflectDirection・powerModifier を読む）。反射壁でなければ −1
	int reflectGimmickIndex = -1;
};

//【AL-4 10A2】壁ドンの段取り
//行き先を決めた時（当たった瞬間）に StageData が全て決めて、敵に渡す（敵は持っておくだけ。値は発生した瞬間にコピー）
struct WallSlamPlan
{
	SlotPoint stageEnd;                                 //段階1の行き先
	Vector3 boundaryPos = { 0.0f, 0.0f, 0.0f };          //壁の演出を出す位置（XY＝段階1の行き先（マス）、Z＝境目の描画Z（ピクセル））
	bool isReflectWall = false;                         //反射壁か（向き(0,0)の反射壁は、簡易な壁として false）
	int extraWeight = 0;                                //追加の重み（簡易な壁＝共通値、反射壁＝共通値×powerModifier を切り上げ）
	int hitStopFrames = 0;                              //全体ストップの長さ（F）
	int effectID = 0;                                   //壁の演出ID（0＝なし）
	SlotPoint bounceEnd;                                //段階2の行き先（レイヤー・depthは出発側）
	float bounceArcHeight = 0.0f;                       //段階2の弧の高さ（マス）
	float defeatDirectionX = 1.0f;                      //壁で撃破した時の撃破吹っ飛びの向き（+1：右、−1：左）
	float defeatFlySpeed = 0.0f;                        //コピーした撃破吹っ飛びの速さ（マス/秒。LaunchRequest から）
};
