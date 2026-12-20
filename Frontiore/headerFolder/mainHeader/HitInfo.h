#pragma once
#include <cstdint>            //uint8_tを使うために必要
#include <cstddef>            //【AL-6 13A1】size_t（出どころの数）を使うために必要
#include "../System/Vector.h" //Vector2を使うために必要（標準ライブラリしか読まないので、Windows.hを巻き込まない）
#include "LaunchData.h"       //【AL-3 10A1】SmashDirection（スマッシュの方向）を使うために必要（同上）

//【AL-2 敵基盤1】攻撃の出どころ
//「どの種類の攻撃で当たったか」を表す。被弾してよいか（EnemyActor::CanBeHitBy）の判定に使う
//※番号は保存しないので、明示しない。Act17にも登録しない（列挙型は登録しない共通ルール）
enum class AttackSource : uint8_t
{
	NormalAttack, //通常攻撃（近接・弾）
	Smash,        //スマッシュ（10A1で使う）
	Chase,        //チェイス（11A1で使う）
	Ougi,         //奥義（13A2で使う）
	Involve,      //巻き込み（吹っ飛んだ敵が別の敵に当たった時）
	WallSlam,     //【AL-4 10A2】壁ドン（被弾ではない重み。CanBeHitBy() を通さず ApplyWeight() を直接呼ぶ）

	//【AL-6 13A1】番兵（出どころの数）。★出どころではない★（攻撃に入れない）。出どころを足す時は、これより前に足す
	Count,
};

//【AL-6 13A1】出どころの数（出どころ別の配列の大きさ。敵の「このフレームに入った重み」の記録に使う）
constexpr size_t ATTACK_SOURCE_COUNT = static_cast<size_t>(AttackSource::Count);

//【AL-2 敵基盤1】ヒットの情報
//攻撃が敵に当たった時に、攻撃側から敵へ渡す「この一撃の中身」
//※値は攻撃データ・共通値を読んだ瞬間に決めてコピーする（発生した瞬間の値はコピー）
//※ヒットストップ・スマッシュの方向などは、それを作るタスクが項目を足す
struct HitInfo
{
	//重み（攻撃データの hitWeight から。被弾判定の矩形の追加の重みもここへ足す）
	int weight = 1;

	//出どころ
	AttackSource source = AttackSource::NormalAttack;

	//飛ばす向き（+1：右、−1：左）。弾は発射時には入れず、当たった瞬間に入れる
	float directionX = 1.0f;

	//生き残った時のノックバック速度（マス/秒）。向きを掛ける前の値（横は正の値、縦は上向きが正）
	Vector2 knockbackVelocity = { 0.0f, 0.0f };

	//撃破吹っ飛びの速さ（マス/秒）
	float defeatFlySpeed = 0.0f;

	//【AL-3】局所ストップの長さ（F）。被弾側（敵）が NotifyHit() の中で受け取る
	//近接は当たった瞬間、弾は撃った瞬間に、段のデータからコピーする
	int hitStopFrames = 0;

	//【AL-3 10A1】スマッシュの方向（どちらのレイヤーへ飛ばすか）。近接は当たった瞬間、弾は撃った瞬間の方向をコピーする
	SmashDirection smashDirection = SmashDirection::Back;

	//【AL-3 10A1】このヒットで隣のレイヤーへ吹っ飛ばすか
	//単発・範囲・弾＝当たったヒットで吹っ飛ばす。多段＝最後のヒットでだけ（それ以前は普通のヒット）
	bool isLaunchHit = false;

	//【AL-3 10A1】当たりの演出ID（0＝なし）。敵が NotifyHit() の中で覚え、StageData が当たった位置で再生する
	//（命中の処理が描画側（演出の実行器）を知らずに済むように、敵に積んでおいて後でまとめて再生する）
	int hitEffectID = 0;
};
