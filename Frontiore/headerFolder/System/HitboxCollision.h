
#pragma once
#include <array>   //std::arrayを使うために必要
#include "../System/Vector.h" //Vector2を使うために必要

//凸四角形同士（攻撃判定 vs 敵の当たり判定）の重なり判定を担当する場所
//メンバ変数を持たないため、namespaceの中に関数だけを並べる形にする
//（TerrainColliderがメンバ変数を持たないstatic関数クラスなのと同じ考え方）
namespace HitboxCollision
{
	//凸四角形quadAとquadBが重なっているかどうかを、分離軸定理（SAT）で判定する
	//・どちらの四角形も「凸」であることが前提（矩形・台形など。凹んだ形はNG）
	//・4点の並び順は問わない（TL→TR→BR→BLでなくても、辺として繋がっていれば判定は成立する）
	bool IsOverlapping_QuadVsQuad(const std::array<Vector2, 4>& quadA, const std::array<Vector2, 4>& quadB);

	//中心座標centerとサイズsizeで表されるAABB（軸並行の矩形）を、
	//4点四角形（TL→TR→BR→BL順）に変換して返す
	//・敵の当たり判定（EnemyActorのAABB）を、IsOverlapping_QuadVsQuadに渡せる形にするための橋渡し関数
	std::array<Vector2, 4> MakeQuadFromAABB(const Vector2& center, const Vector2& size);
}