
#include "../../headerFolder/System/HitboxCollision.h"
#include <algorithm> //std::min, std::maxを使うために必要

//このファイル内だけで使う補助関数をまとめる無名namespace
//（外部から呼ばれる必要が無い内部処理なので、ヘッダーには一切書かない）
namespace
{
	//四角形quadの4辺それぞれから、辺に垂直なベクトル（分離軸の候補）を4本求め、axesOutに格納する
	void CollectAxes(const std::array<Vector2, 4>& quad, std::array<Vector2, 4>& axesOut)
	{
		for (int i = 0; i < 4; ++i)
		{
			//i番目の頂点と、次の頂点（最後の3番目の次は0番目に戻る）
			Vector2 p1 = quad[i];
			Vector2 p2 = quad[(static_cast<size_t>(i + 1) % 4)];

			//辺の方向ベクトル（p1からp2への差分）
			Vector2 edge = p2 - p1;

			//辺を90度回転させて、辺に垂直な法線ベクトルを作る（(x,y)→(-y,x)の回転公式）
			//※正規化（長さを1にする）はしていない。SATでは「範囲の大小関係」だけが分かればよく、
			//　軸の長さは判定結果に影響しないため、あえて割り算（sqrt含む）の計算コストを省いている
			Vector2 normal = { -edge.y, edge.x };
			axesOut[i] = normal;
		}
	}

	//四角形quadの全頂点を、軸axisに射影（内積）した時の最小値・最大値を求める
	void ProjectQuad(const std::array<Vector2, 4>& quad, const Vector2& axis, float& outMin, float& outMax)
	{
		//1点目を基準の初期値にしておく
		outMin = VectorMath::Dot(quad[0], axis);
		outMax = outMin;

		//残り3点を見ながら、最小値・最大値を更新していく
		for (int i = 1; i < 4; ++i)
		{
			float projected = VectorMath::Dot(quad[i], axis);
			outMin = (std::min)(outMin, projected);
			outMax = (std::max)(outMax, projected);
		}
	}
}

bool HitboxCollision::IsOverlapping_QuadVsQuad(const std::array<Vector2, 4>& quadA, const std::array<Vector2, 4>& quadB)
{
	//quadA・quadBそれぞれの4辺から、分離軸の候補を集める（合計8本）
	std::array<Vector2, 4> axesA{};
	std::array<Vector2, 4> axesB{};
	CollectAxes(quadA, axesA);
	CollectAxes(quadB, axesB);

	//渡された軸の集まりについて、「分離できる軸が1本もないか」をチェックする内部処理
	//trueを返す＝この軸群では分離できなかった（＝重なっている可能性が残っている）
	auto CheckAxesHaveNoSeparation = [&](const std::array<Vector2, 4>& axes) -> bool
		{
			for (const Vector2& axis : axes)
			{
				float minA, maxA, minB, maxB;
				ProjectQuad(quadA, axis, minA, maxA);
				ProjectQuad(quadB, axis, minB, maxB);

				//この軸上で、quadAの範囲とquadBの範囲が完全に離れていれば「分離できた」
				bool isSeparated = (maxA < minB) || (maxB < minA);
				if (isSeparated)
				{
					//1本でも分離軸が見つかった時点で、重なっていないことが確定する
					return false;
				}
			}
			//全軸で分離できなかった
			return true;
		};

	//quadA側の4本、quadB側の4本、合計8本すべてで分離できなければ「重なっている」
	if (!CheckAxesHaveNoSeparation(axesA)) { return false; }
	if (!CheckAxesHaveNoSeparation(axesB)) { return false; }

	return true;
}

std::array<Vector2, 4> HitboxCollision::MakeQuadFromAABB(const Vector2& center, const Vector2& size)
{
	//中心から辺までの距離（半径）を求める
	Vector2 halfSize = size / 2.0f;

	//ワールド座標系はY軸上方向がプラスなので、TL（左上）はYが大きい側になる
	//ComboStepData::hitboxPointsと同じ「TL→TR→BR→BL」の並び順に揃える
	std::array<Vector2, 4> result{};
	result[0] = Vector2{ center.x - halfSize.x, center.y + halfSize.y }; //TL
	result[1] = Vector2{ center.x + halfSize.x, center.y + halfSize.y }; //TR
	result[2] = Vector2{ center.x + halfSize.x, center.y - halfSize.y }; //BR
	result[3] = Vector2{ center.x - halfSize.x, center.y - halfSize.y }; //BL

	return result;
}

/*
分離軸定理（SAT：Separating Axis Theorem）の考え方

2つの凸多角形（へこみのない四角形など）が重なっているかどうかを調べたいとき、こう考える。

「もし2つの図形が重なっていないなら、必ずどこかに、2つの図形を完全に分離できる直線（軸）が存在する」

逆に言うと、あらゆる方向の軸を試してみて、どの軸でも分離できなかったら、2つの図形は重なっているということになる。

「あらゆる方向」を全部試すのは無理だけど、凸多角形同士の場合、チェックすべき軸は、両方の図形が持つ「辺の法線（辺に垂直な向き）」だけで十分、ということが数学的に証明されている。今回は四角形同士なので、quadAの4辺＋quadBの4辺＝合計8本の軸をチェックすれば判定が確定する。

各軸について、2つの四角形の頂点をその軸に「射影」（内積を取って1次元の数値に変換するイメージ）して、射影した範囲（最小値〜最大値）が重なっているかどうかを見る。8本の軸すべてで範囲が重なっていれば、四角形同士も重なっている。1本でも分離できる軸が見つかった時点で「重なっていない」と即断定できる。

これがここで使われている判断方法。
やっぱり数学とプログラミングって相性良いんやなって
//xいや別に響は数学式全部覚えてるわけじゃないんだろうけど
*/
