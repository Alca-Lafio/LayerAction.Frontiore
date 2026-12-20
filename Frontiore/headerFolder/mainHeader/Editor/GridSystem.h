#pragma once

#include "../../System/Vector.h"

enum class GridSnapAnchor
{
	Center,   // マス中心に吸着（デフォルト）
	TopLeft   // マス左上角に吸着
};

struct GridSnapResult
{
	Vector3 snappedWorldPos;  // スナップ後のワールド座標（中央原点、描画にそのまま使える）
	int gridX;                // グリッド番号X（0以上の整数）
	int gridY;                // グリッド番号Y（0以上の整数）
};

class GridSystem
{
public:
	//ScreenToWorld() の戻り値を受け取り、スナップ後のワールド座標＋グリッド番号をまとめて返すメイン関数
	GridSnapResult SnapToGrid(const Vector3& worldPos) const;

	//グリッド番号からワールド座標を逆算する補助関数（第4週のセーブデータ復元で使う予定）。
	Vector2 GridToWorld(int gridX, int gridY) const;

	//クラス全体でアンカー統一で良いと思う
	void SetAnchor(GridSnapAnchor Anchor = GridSnapAnchor::Center) { anchor = Anchor; }
	GridSnapAnchor GetAnchor() const { return anchor; };

private:
	//どっちにしろ統一の必要はあるので、ここで固定化で良い
	GridSnapAnchor anchor = GridSnapAnchor::Center;

};

