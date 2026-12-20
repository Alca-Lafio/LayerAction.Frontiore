#include "../../headerFolder/mainHeader/TerrainCollider.h"
#include <algorithm> //std::min/std::maxを使うために必要
#include <cfloat> //FLT_MAXを使うために必要
#include <cmath>  //std::fabsを使うために必要

//Y軸の接触判定に使う許容誤差。Resolve()・IsStandingOnTop()の両方から参照するため、
//関数ローカルではなくファイルスコープの定数として定義する
constexpr float GROUND_CHECK_EPSILON = 0.01f;

void TerrainCollider::Resolve(PlayerActor& player, const std::vector<TerrainAABB>& terrainList) {
	//【AL-1 Act0】押し戻しの計算そのものは ResolveBody() に任せる（プレイヤーを知らない関数）
	BodyResolveResult result = ResolveBody(
		player.GetPos(), player.GetVelocity(), player.GetSize(),
		player.GetLayerID(), player.GetDepthID(), terrainList);

	//結果をプレイヤーへ書き戻す
	//（重なる地形が無くても、受け取った値をそのまま書き戻す形になるが、値が同じなので挙動は変わらない）
	player.SetVelocity(result.velocity);
	player.SetPos(result.pos);

	//このフレームでの着地判定結果をプレイヤーに反映する
	player.SetGrounded(result.isGrounded);

	//天井にぶつかったので、ジャンプの「押し続け」状態を強制的に終了させる
	//（これが無いと、天井にぶつかった後も弱い重力のままになってしまう）
	//【AL-1 Act0】プレイヤー固有の処理なので、ResolveBody() ではなくこちらが持つ
	//（m_isJumpHeld はループ中に読まれないので、最後にまとめて解除しても結果は同じ）
	if (result.hitCeiling) {
		player.SetJumpHeld(false);
	}
}

BodyResolveResult TerrainCollider::ResolveBody(const Vector3& pos, const Vector3& velocity, const Vector3& size,
	LayerID layerID, DepthID depthID, const std::vector<TerrainAABB>& terrainList) {
	//【AL-1 Act0】切り出す前の Resolve() のループを、プレイヤーの関数を呼ぶ代わりにローカル変数で行う形にしたもの
	//受け取った位置・速度は書き換えず、ローカル変数にコピーしてから直していく
	Vector3 playerPos = pos;
	Vector3 playerSize = size;
	//切り出す前はループのたびに player.GetVelocity() で読み直していたが、
	//前の地形で直した値が返ってくるだけなので、ローカル変数を使い続けるのと同じ
	Vector3 currentVelocity = velocity;

	//結果を入れる構造体（接地・天井・壁は、当たった時だけtrueにする）
	BodyResolveResult result;

	//このフレームで、いずれかの地形の「上」に乗ったかどうかを記録するフラグ
	bool grounded = false;

	//地形リストを1つずつ確認する
	for (const auto& terrain : terrainList) {

		//【第13週-M3】奥行きゲートを専用関数へ置き換えた
		//従来はレイヤー完全一致しか見ていなかったが、
		//depth の判定が新たに加わる（追記メモ40行目の「前後1まで」に対応）。
		//★対称版を使う★
		//地形判定は前後で範囲が変わらないため。
		//許容範囲は TERRAIN_DEPTH_RANGE（=0）で固定
		if (!CanInteractInDepth(
			layerID, depthID,
			terrain.layerID, terrain.depthID,
			TERRAIN_DEPTH_RANGE)) {
			continue;
		}

		//プレイヤー・地形、それぞれのAABB範囲（最小・最大座標）を求める
		float playerMinX = playerPos.x - playerSize.x * 0.5f;
		float playerMaxX = playerPos.x + playerSize.x * 0.5f;
		float playerMinY = playerPos.y - playerSize.y * 0.5f;
		float playerMaxY = playerPos.y + playerSize.y * 0.5f;

		float terrainMinX = terrain.pos.x - terrain.size.x * 0.5f;
		float terrainMaxX = terrain.pos.x + terrain.size.x * 0.5f;
		float terrainMinY = terrain.pos.y - terrain.size.y * 0.5f;
		float terrainMaxY = terrain.pos.y + terrain.size.y * 0.5f;

		bool overlapX = (playerMinX < terrainMaxX) && (playerMaxX > terrainMinX);
		bool overlapY = (playerMinY < terrainMaxY + GROUND_CHECK_EPSILON) && (playerMaxY > terrainMinY);
		if (!overlapX || !overlapY) {
			continue;
		}

		//X軸・Y軸、それぞれの「めり込んでいる深さ」を計算する
		//（重なっている範囲の、狭い方の端同士の差）
		float penetrationX = (std::min)(playerMaxX, terrainMaxX) - (std::max)(playerMinX, terrainMinX);
		float penetrationY = (std::min)(playerMaxY, terrainMaxY) - (std::max)(playerMinY, terrainMinY);

		//イプシロン分の余裕で拾った「実際にはめり込んでいない・触れているだけ」のケースでは、
		//penetrationYがわずかにマイナスになることがあるため、0未満にはならないようにしておく
		//（マイナスのまま補正すると、逆にプレイヤーがわずかに沈んでしまうため）
		if (penetrationY < 0.0f) {
			penetrationY = 0.0f;
		}

		//めり込みが浅い方の軸だけを補正する（＝本当にぶつかった面を優先する）
		if (penetrationX < penetrationY) {
			//X軸の方が浅い→横からの衝突とみなして、X軸を補正する
			if (playerPos.x < terrain.pos.x) {
				playerPos.x -= penetrationX;
			}
			else {
				playerPos.x += penetrationX;
			}
			currentVelocity.x = 0.0f;

			//【AL-1 Act0】横の壁に当たった印
			result.hitWall = true;
		}
		else {
			//Y軸の方が浅い（または同じ）→上下からの衝突とみなして、Y軸を補正する
			if (playerPos.y > terrain.pos.y) {
				//プレイヤーが地形より上にいる → 着地
				playerPos.y += penetrationY;
				grounded = true;
			}
			else {
				//プレイヤーが地形より下にいる → 天井にぶつかった
				playerPos.y -= penetrationY;

				//【AL-1 Act0】天井に当たった印（ジャンプの押し続けの解除は Resolve() 側が行う）
				result.hitCeiling = true;
			}
			currentVelocity.y = 0.0f;
		}
	}

	//補正後の位置・速度・接地を結果に入れて返す
	result.pos = playerPos;
	result.velocity = currentVelocity;
	result.isGrounded = grounded;
	return result;
}

bool TerrainCollider::IsOverlappingAny(const Vector3& pos, const Vector3& size, LayerID layerID, DepthID depthID, const std::vector<TerrainAABB>& terrainList) {
	//対象（弾など）のAABB範囲（最小・最大座標）を先に求めておく
	float targetMinX = pos.x - size.x * 0.5f;
	float targetMaxX = pos.x + size.x * 0.5f;
	float targetMinY = pos.y - size.y * 0.5f;
	float targetMaxY = pos.y + size.y * 0.5f;

	//地形リストを1つずつ確認する
	for (const auto& terrain : terrainList) {
		//【第13週-M3】奥行きゲートを専用関数へ置き換えた
		if (!CanInteractInDepth(
			layerID, depthID,
			terrain.layerID, terrain.depthID,
			TERRAIN_DEPTH_RANGE)) {
			continue;
		}

		//地形側のAABB範囲（最小・最大座標）を求める
		float terrainMinX = terrain.pos.x - terrain.size.x * 0.5f;
		float terrainMaxX = terrain.pos.x + terrain.size.x * 0.5f;
		float terrainMinY = terrain.pos.y - terrain.size.y * 0.5f;
		float terrainMaxY = terrain.pos.y + terrain.size.y * 0.5f;

		//X軸・Y軸、両方の範囲が重なっているかどうかを確認する
		bool overlapX = (targetMinX < terrainMaxX) && (targetMaxX > terrainMinX);
		bool overlapY = (targetMinY < terrainMaxY) && (targetMaxY > terrainMinY);

		//1つでも重なる地形が見つかった時点で、即座にtrueを返して終了する
		//（他の地形まで全部調べる必要はないため）
		if (overlapX && overlapY) {
			return true;
		}
	}

	//ループが最後まで終わっても1つも重ならなければ、falseを返す
	return false;
}

bool TerrainCollider::IsStandingOnTop(const Vector3& playerPos, const Vector3& playerSize, LayerID playerLayerID, DepthID playerDepthID, const TerrainAABB& target) {
	//【第13週-M3】レイヤー一致チェックを、奥行きゲート関数へ置き換えた
	//変更前：if (playerLayerID != target.layerID) { return false; }
	//★この関数だけ continue ではなく return false★
	//ループではなく「1つの地形」を判定する関数のため
	if (!CanInteractInDepth(
		playerLayerID, playerDepthID,
		target.layerID, target.depthID,
		TERRAIN_DEPTH_RANGE)) {
		return false;
	}

	//プレイヤー・target、それぞれのAABB範囲（最小・最大座標）を求める
	float playerMinX = playerPos.x - playerSize.x * 0.5f;
	float playerMaxX = playerPos.x + playerSize.x * 0.5f;
	float playerMinY = playerPos.y - playerSize.y * 0.5f;

	float targetMinX = target.pos.x - target.size.x * 0.5f;
	float targetMaxX = target.pos.x + target.size.x * 0.5f;
	float targetMaxY = target.pos.y + target.size.y * 0.5f;

	//X軸方向に重なりがあるかどうかを確認する
	bool overlapX = (playerMinX < targetMaxX) && (playerMaxX > targetMinX);
	if (!overlapX) {
		return false;
	}

	//プレイヤーの下端と、targetの上端がほぼ一致しているかどうかを確認する
	float verticalGap = std::fabs(playerMinY - targetMaxY);
	return verticalGap <= GROUND_CHECK_EPSILON;
}

TerrainSweepHit TerrainCollider::SweepAABB(const Vector3& startPos, const Vector3& endPos,
	const Vector3& size, LayerID layerID, DepthID depthID,
	const std::vector<TerrainAABB>& terrainList) {
	//全地形を見終わった後に採用する「現時点でのベスト（最小t）」を保持する変数
	//デフォルト値のまま（hit=false, t=1.0f）が「まだ何も当たっていない」の初期状態として使える
	TerrainSweepHit bestHit;

	//地形リストを1件ずつ確認する（インデックスが必要なので添字付きforループを使う）
	for (size_t i = 0; i < terrainList.size(); ++i) {
		const TerrainAABB& terrain = terrainList[i];

		//【第13週-M3】レイヤー一致チェックを、奥行きゲート関数へ置き換えた
		//変更前：if (terrain.layerID != layerID) { continue; }
		//★第9週-M1/M2で実装したCCD（Swept AABB）の内部計算には一切手を加えない★
		//ここで追加するのは、判定対象を絞り込むゲートだけ
		if (!CanInteractInDepth(
			layerID, depthID,
			terrain.layerID, terrain.depthID,
			TERRAIN_DEPTH_RANGE)) {
			continue;
		}

		//--- Minkowski和：移動体のサイズぶん、地形のAABBを外側へ拡張する ---
		float terrainMinX = terrain.pos.x - terrain.size.x * 0.5f;
		float terrainMaxX = terrain.pos.x + terrain.size.x * 0.5f;
		float terrainMinY = terrain.pos.y - terrain.size.y * 0.5f;
		float terrainMaxY = terrain.pos.y + terrain.size.y * 0.5f;

		float expandedMinX = terrainMinX - size.x * 0.5f;
		float expandedMaxX = terrainMaxX + size.x * 0.5f;
		float expandedMinY = terrainMinY - size.y * 0.5f;
		float expandedMaxY = terrainMaxY + size.y * 0.5f;

		//【第9週-M2バグ修正】startPosの時点で、既にこの地形の拡張範囲に重なっている場合は対象外にする
		//（例：地面に立っている状態は、重力でごくわずかに沈み込むだけでtEnter≒0の誤検知を起こし、
		//　移動量のほとんどが巻き戻されて「動けなくなる」原因になっていた。
		//　この「既に重なっている」状態はResolve()側の離散判定が正しく処理する領域なので、
		//　SweepAABBはあくまで「動いている最中にすり抜けた」場合だけを見るようにする）
		bool alreadyOverlappingX = (startPos.x >= expandedMinX) && (startPos.x <= expandedMaxX);
		bool alreadyOverlappingY = (startPos.y >= expandedMinY) && (startPos.y <= expandedMaxY);
		if (alreadyOverlappingX && alreadyOverlappingY) {
			continue;
		}


		//--- X軸方向のtEnter/tExitを求める ---
		float deltaX = endPos.x - startPos.x;
		float tEnterX;
		float tExitX;

		if (std::fabs(deltaX) < VECTOR_EPSILON) {
			//X軸方向にはほぼ動いていない：既に拡張後の範囲内にいるかどうかだけで判定する
			if (startPos.x >= expandedMinX && startPos.x <= expandedMaxX) {
				//範囲内にいる→X軸は「制約なし」（Y軸側の判定だけに実質まかせる）
				tEnterX = -FLT_MAX;
				tExitX = FLT_MAX;
			}
			else {
				//範囲外にいる→この地形とはX軸だけで絶対に当たらない
				tEnterX = FLT_MAX;
				tExitX = -FLT_MAX;
			}
		}
		else {
			//移動方向がプラス・マイナスどちらでも対応できるよう、min/maxで振り分ける
			float t1 = (expandedMinX - startPos.x) / deltaX;
			float t2 = (expandedMaxX - startPos.x) / deltaX;
			tEnterX = (std::min)(t1, t2);
			tExitX = (std::max)(t1, t2);
		}

		//--- Y軸方向のtEnter/tExitを求める（X軸と同じ考え方） ---
		float deltaY = endPos.y - startPos.y;
		float tEnterY;
		float tExitY;

		if (std::fabs(deltaY) < VECTOR_EPSILON) {
			if (startPos.y >= expandedMinY && startPos.y <= expandedMaxY) {
				tEnterY = -FLT_MAX;
				tExitY = FLT_MAX;
			}
			else {
				tEnterY = FLT_MAX;
				tExitY = -FLT_MAX;
			}
		}
		else {
			float t1 = (expandedMinY - startPos.y) / deltaY;
			float t2 = (expandedMaxY - startPos.y) / deltaY;
			tEnterY = (std::min)(t1, t2);
			tExitY = (std::max)(t1, t2);
		}

		//--- X軸・Y軸を合成し、実際に衝突したかどうかを判定する ---
		float tEnter = (std::max)(tEnterX, tEnterY);
		float tExit = (std::min)(tExitX, tExitY);

		//tEnterがtExitを超えている、または移動範囲（0.0〜1.0）の外なら、この地形とは衝突していない
		if (tEnter > tExit || tEnter < 0.0f || tEnter > 1.0f) {
			continue;
		}

		//--- 法線の決定（Resolve()の着地判定ロジックと符号の考え方を揃えてある） ---
		Vector3 normal = { 0.0f, 0.0f, 0.0f };
		if (tEnterX >= tEnterY) {
			//X軸方向の衝突（横からぶつかった）
			normal.x = (startPos.x < terrain.pos.x) ? -1.0f : 1.0f;
		}
		else {
			//Y軸方向の衝突（上下からぶつかった）
			normal.y = (startPos.y > terrain.pos.y) ? 1.0f : -1.0f;
		}

		//--- 【修正 継ぎ目の巻き戻し】上面がそろった継ぎ目の横の面は、壁として扱わない ---
		//立っている間も重力で毎ステップわずかに沈むため、隣の床のブロックの横の面に入った瞬間を「横からの衝突」と判定してしまう
		//動き出した時点の足元が、その地形の上面とほぼ同じ高さ（以上）なら、その地形は壁ではなく続いた床なので捨てる
		//★足元は動き出した時点で見る★（当たった瞬間の足元は、1ステップの沈み（約0.0136）が GROUND_CHECK_EPSILON（0.01）を超えるため使えない）
		const float startFootY = startPos.y - size.y * 0.5f; //動き出した時点の足元（移動体の下端）
		//横から当たった、かつ足元が上面より下に入っていない → 続いた床の継ぎ目なので、この地形の当たりは捨てる
		//（normal.x は直前で -1・1・0 のどれかをそのまま入れているので、!= 0.0f でそのまま比べてよい）
		if (normal.x != 0.0f && startFootY >= terrainMaxY - GROUND_CHECK_EPSILON) {
			continue;
		}

		//--- 現時点のベストより早く衝突していれば更新する ---
		if (tEnter < bestHit.t) {
			bestHit.hit = true;
			bestHit.t = tEnter;
			bestHit.normal = normal;
			bestHit.hitTerrainIndex = static_cast<int>(i);
		}
	}

	//全地形を見終わった時点でのベストな結果を返す（1件も当たらなければデフォルト値のまま）
	return bestHit;
}

/*
void TerrainCollider::ResolveAxisX(PlayerActor& player, const std::vector<TerrainAABB>& terrainList)
{
	//プレイヤーの当たり判定範囲（中心座標・サイズ）を取得しておく
	Vector3 playerPos = player.GetPos();
	Vector3 playerSize = player.GetSize();

	//地形リストを1つずつ確認する
	for (const auto& terrain : terrainList)
	{
		//レイヤーIDが一致しない地形は判定をスキップする（マスタデータの仕様通り）
		if (terrain.layerID != player.GetLayerID())
		{
			continue;
		}

		//プレイヤー・地形、それぞれのAABB範囲（最小・最大座標）を求める
		//座標は中心基準なので、サイズの半分を引く/足すことで範囲を出す
		float playerMinX = playerPos.x - playerSize.x * 0.5f;
		float playerMaxX = playerPos.x + playerSize.x * 0.5f;
		float playerMinY = playerPos.y - playerSize.y * 0.5f;
		float playerMaxY = playerPos.y + playerSize.y * 0.5f;

		float terrainMinX = terrain.pos.x - terrain.size.x * 0.5f;
		float terrainMaxX = terrain.pos.x + terrain.size.x * 0.5f;
		float terrainMinY = terrain.pos.y - terrain.size.y * 0.5f;
		float terrainMaxY = terrain.pos.y + terrain.size.y * 0.5f;

		//X軸・Y軸、両方の範囲が重なっていなければ「当たっていない」ので次のブロックへ
		bool overlapX = (playerMinX < terrainMaxX) && (playerMaxX > terrainMinX);
		bool overlapY = (playerMinY < terrainMaxY) && (playerMaxY > terrainMinY);
		if (!overlapX || !overlapY)
		{
			continue;
		}

		//ここまで来たら「めり込んでいる」ので、X軸方向のめり込み量を計算して押し出す
		//プレイヤーが地形より左側にいたか右側にいたかで、押し出す方向を変える
		if (playerPos.x < terrain.pos.x)
		{
			//プレイヤーが地形の左側にいる → 左方向へ押し出す
			float penetration = playerMaxX - terrainMinX;
			playerPos.x -= penetration;
		}
		else
		{
			//プレイヤーが地形の右側にいる → 右方向へ押し出す
			float penetration = terrainMaxX - playerMinX;
			playerPos.x += penetration;
		}

		//X方向の速度は壁に吸収されるので0にする（これが「壁ずり」の土台になる）
		//※Y方向の速度はここでは触らないので、重力で落下し続ける＝壁に沿ってずり落ちる動きになる
		Vector3 velocity = player.GetVelocity();
		velocity.x = 0.0f;
		player.SetVelocity(velocity);

		//補正後の座標をプレイヤーに反映する
		player.SetPos(playerPos);
	}
}

void TerrainCollider::ResolveAxisY(PlayerActor& player, const std::vector<TerrainAABB>& terrainList)
{
	//X軸補正後の最新座標を取得する
	Vector3 playerPos = player.GetPos();
	Vector3 playerSize = player.GetSize();

	//このフレームで、いずれかの地形の「上」に乗ったかどうかを記録するフラグ
	bool grounded = false;

	for (const auto& terrain : terrainList)
	{
		//レイヤーIDが一致しない地形は判定をスキップする
		if (terrain.layerID != player.GetLayerID())
		{
			continue;
		}

		float playerMinX = playerPos.x - playerSize.x * 0.5f;
		float playerMaxX = playerPos.x + playerSize.x * 0.5f;
		float playerMinY = playerPos.y - playerSize.y * 0.5f;
		float playerMaxY = playerPos.y + playerSize.y * 0.5f;

		float terrainMinX = terrain.pos.x - terrain.size.x * 0.5f;
		float terrainMaxX = terrain.pos.x + terrain.size.x * 0.5f;
		float terrainMinY = terrain.pos.y - terrain.size.y * 0.5f;
		float terrainMaxY = terrain.pos.y + terrain.size.y * 0.5f;

		bool overlapX = (playerMinX < terrainMaxX) && (playerMaxX > terrainMinX);
		bool overlapY = (playerMinY < terrainMaxY) && (playerMaxY > terrainMinY);
		if (!overlapX || !overlapY)
		{
			continue;
		}

		//Y軸方向のめり込み量を計算する
		//座標系はY軸「上」がプラスなので、プレイヤーが地形より上にいる＝着地方向
		if (playerPos.y > terrain.pos.y)
		{
			//プレイヤーが地形より上にいる → 上方向へ押し出す（＝着地）
			float penetration = terrainMaxY - playerMinY;
			playerPos.y += penetration;
			grounded = true; //地形の上に押し出された＝地面に乗った、とみなす
		}
		else
		{
			//プレイヤーが地形より下にいる → 下方向へ押し出す（＝天井にぶつかった）
			float penetration = playerMaxY - terrainMinY;
			playerPos.y -= penetration;

			//天井にぶつかった場合、ジャンプ上昇を強制的に終了させる
			//（これが無いと、一定速度モードでは次のUpdate()で再び上昇速度に戻ってしまう）
			player.SetJumping(false);
		}

		//Y方向の速度を0にする（落下・上昇の勢いを止める）
		Vector3 velocity = player.GetVelocity();
		velocity.y = 0.0f;
		player.SetVelocity(velocity);

		player.SetPos(playerPos);
	}

	//このフレームでの着地判定結果をプレイヤーに反映する
	//地形が複数あっても、1つでも「上に乗った」ブロックがあればtrueになる
	player.SetGrounded(grounded);
}*/