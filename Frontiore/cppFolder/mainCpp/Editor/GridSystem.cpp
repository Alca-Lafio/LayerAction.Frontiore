#include "../../../headerFolder/mainHeader/Editor/GridSystem.h"
#include "../../../headerFolder/System/constantFile.h"

#include <cmath> //std::floorを使うのに必要

GridSnapResult GridSystem::SnapToGrid(const Vector3& worldPos) const
{
	//最終的な戻り値
	GridSnapResult gridResult = {};

	//引数を戻り値の方に代入しておく
	gridResult.snappedWorldPos = worldPos;

	//計算用
	Vector2 sup_upleft = MakeFloat2(worldPos.x, worldPos.y);

	// ｙはワールド座標が上がｙ＋でグリッドは下がｙ＋なため、符号変換が必要
	sup_upleft.y = sup_upleft.y * -1;

	//中央原点から左上原点へ
	sup_upleft.x = sup_upleft.x + (SCREEN_WIDTH * 0.5f);
	sup_upleft.y = sup_upleft.y + (SCREEN_HEIGHT * 0.5f);

	//グリッドのサイズで割る。割る値が同じなら、１行で纏めて出来る
	sup_upleft = sup_upleft / GRID_CELL_SIZE;

	//floorで整数化
	/*
	単純な(int) キャストだと、マイナス値のときに0方向へ丸められてバグるので、
	必ず std::floor() を先に通してから int にキャストします
	（ - 0.3 →(int) なら 0、std::floor なら - 1.0 になる、という話）
	*/
	/*
	・std::floorとは？
		<cmath> ヘッダに入っている関数で、float や double を1つ受け取って、
		「その値以下で、最大の整数」を float/double 型のまま返します。
		　問題は、マイナスの値が来たときです。
		　std::floor(-3.2);  // → -4.0  （-3ではない！）
			「え、-3.2の切り捨てって-3じゃないの？」と思うかもしれませんが、
			std::floor は「数直線上で、その値より左（小さい方向）にある、一番近い整数」
			を返す関数なので、-3.2 より小さい整数の中で一番近いのは -4 になります。
		xより小さい方向に整数化する
	ちなみに、(int)等のキャストは小数点以下を問答無用で切除するため、-0.3fが０になる
	そのため、画面外にスナップせず、意図していない挙動になるということがある

	イメージとしてはこうです。
	*/
	gridResult.gridX = static_cast<int>(std::floor(sup_upleft.x));
	gridResult.gridY = static_cast<int>(std::floor(sup_upleft.y));

	//スナップ後のワールド座標はもう一個の変換のを使って呼び出せば良いのでは？
	Vector2 sup_snapWorldPos = GridToWorld(gridResult.gridX, gridResult.gridY);
	//ここでわざわざ新規でVector2を作った理由に関しては、一応の保管場所的な感じ。保険。

	//これをそのまま戻り値のワールド座標に直入れする感じでおｋ
	gridResult.snappedWorldPos = sup_snapWorldPos;

	//完成した戻り値を返す
	return gridResult;
}

Vector2 GridSystem::GridToWorld(int gridX, int gridY) const
{
	//最終的な戻り値
	Vector2 worldResult = {};

	//スナップ位置
	Vector2 sup_snapUpleft = {};

	//これはマスの左上や中央のどちらに合わせる場合でも変わらない
	sup_snapUpleft.x = gridX * GRID_CELL_SIZE;
	sup_snapUpleft.y = gridY * GRID_CELL_SIZE;

	//マスの中央に合わせる場合だけはxとy両方にマスの大きさの半分の値を足す必要がある
	if (anchor == GridSnapAnchor::Center) {
		sup_snapUpleft += (GRID_CELL_SIZE * 0.5f);
	}

	//左上原点から中央原点に戻す
	worldResult.x = sup_snapUpleft.x - (SCREEN_WIDTH * 0.5f);
	worldResult.y = (SCREEN_HEIGHT * 0.5f) - sup_snapUpleft.y;

	return worldResult;
}
