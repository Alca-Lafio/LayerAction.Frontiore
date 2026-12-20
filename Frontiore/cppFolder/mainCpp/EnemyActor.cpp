
#include "../../headerFolder/mainHeader/EnemyActor.h"

#include "../../headerFolder/mainHeader/ProjectileManager.h" //ProjectileManager::Spawnを使うために必要
#include <cmath> //std::absを使うために必要
#include <utility> //【AL-3 10A1】std::move（当たりの演出IDの一覧を取り出す）を使うために必要
#include <algorithm> //【AL-4 巻き込み】std::find（巻き込んだ敵の一覧に入っているか）を使うために必要

#include "../../headerFolder/mainHeader/RootGameData.h"        //【AL-1 Act0】RootGameData::actionTuningを使うために必要
#include "../../headerFolder/mainHeader/EnemyTypeDefinition.h" //【AL-1 Act0】GetEnemyTypeDefinition()を使うために必要
#include "../../headerFolder/mainHeader/TerrainCollider.h"     //【AL-2 敵基盤1】TerrainCollider::ResolveBody()を使うために必要
#include "../../headerFolder/System/HitboxCollision.h"         //【AL-2 敵基盤1】被弾判定の矩形と攻撃の重なり判定に使う
#include "../../headerFolder/System/ConsoleLogger.h"           //【AL-2 敵基盤1】補正・上限・状態の変化のログに使う

namespace
{
	//【AL-2 敵基盤1】状態の名前（ログ用）
	const char* ToStateName(EnemyState state) {
		switch (state) {
		case EnemyState::Normal:     return "通常行動";
		case EnemyState::Knockback:  return "ノックバック中";
		case EnemyState::Launched:   return "吹っ飛び移動中";
		case EnemyState::Recovering: return "復帰中";
		case EnemyState::Defeated:   return "撃破";
		case EnemyState::Exited:     return "退場";
		}
		//ここには来ない想定（列挙子を足した時の書き忘れ用）
		return "不明";
	}
}

void EnemyActor::Init(Vector3 pos, LayerID layerID, DepthID depthID, EnemyTypeID typeID) {
	//引数で受け取った値をそのままセットする
	//【AL-2 敵基盤2】サイズは受け取らない（種類の定義表から使う瞬間に読む）
	m_pos = pos;
	m_layerID = layerID;
	m_depthID = depthID;
	m_typeID = typeID; //【AL-2 敵基盤3b】種類（範囲外の番号でも、定義表を読む時に Default として扱われる）

	//ヒットフラッシュの状態は、初期化時点では必ず非フラッシュに戻しておく
	m_hitFlashFrameCount = 0;

	//このタイミングで、この敵自身に固有IDを払い出す
	//（後置インクリメント：まずs_nextEnemyIDの現在値をm_enemyIDへ代入し、その後にs_nextEnemyIDを1増やす）
	//オーバーフローはほぼ起こらないだろうけど、一応気にはしておく
	m_enemyID = s_nextEnemyID++;

	//【AL-2 敵基盤1】状態・カウンタ・速度は、メンバ初期化子の値（通常行動・0・静止）から始まる
	//（敵はやり直し・エディタから戻る・直接プレイのたびに作り直されるため、ここで改めて戻さなくてよい）
}

void EnemyActor::Update(float dt, const std::vector<TerrainAABB>& terrainList, float fallOutOfBoundsY,
	Vector3 playerPos, LayerID playerLayerID) {
	//ヒットフラッシュ中（残りフレーム数が1以上）なら、1フレームずつ減らしていく
	if (m_hitFlashFrameCount > 0) {
		m_hitFlashFrameCount--;
	}

	//【AL-2 敵基盤1】今の状態ごとに、動かし方を分ける
	switch (m_state) {
	case EnemyState::Normal:
	case EnemyState::Knockback:
	case EnemyState::Recovering:
		//物理で動く3つの状態
		UpdateActive(dt, terrainList, fallOutOfBoundsY, playerPos, playerLayerID);
		break;

	case EnemyState::Launched:
		//【AL-5 11A1】到着地点でチェイスの一撃を待っている：待ったフレームを数え、上限以上なら復帰中へ（ログ）
		//（状態は吹っ飛び移動中のまま。被弾はチェイスのみ。チェイスが当たれば ApplyWeight() で打ち切られる）
		if (IsWaitingForChase()) {
			m_chaseWaitFrames++;
			if (m_chaseWaitFrames >= RootGameData::actionTuning.chaseArrivalWaitMaxFrames) {
				ConsoleLogger::LogF("[EnemyActor] チェイスの一撃が来ないまま待機の上限（{}F）に達しました。復帰中にします（ID={}）",
					m_chaseWaitFrames, m_enemyID);
				FinishLaunchToRecovering();
			}
			break;
		}

		//【AL-3 10A3】物理を使わず、部品を1フレーム進める（時間で補間して動く）
		//判定上の位置は開始した時に到着地点へ切り替え済みなので、ここでは位置を動かさない
		//落下（退場）の判定はしない（UpdateActive() を通らないため）
		m_layerTransition.Advance();

		//着いたら、段階で分ける
		if (m_layerTransition.IsFinishedThisFrame()) {
			//【AL-4 10A2】壁ドンの段階1（壁へ向かう）が終わった：「壁に着いた」知らせを立てるだけ（復帰中へは行かない）
			//段階2（跳ね返る）は StageData が、演出・全体ストップ・重みの後で StartWallBounce() で始める
			if (m_launchPhase == LaunchPhase::WallApproach) {
				m_hasWallArrival = true;
				break;
			}

			//【AL-5 11A1】チェイスの対象なら、張り直した移動が終わったその場で、一撃が来るまで待つ（復帰中へは行かない）
			//（上限が0Fなら待たずに復帰中へ）
			if (m_isChaseTarget && RootGameData::actionTuning.chaseArrivalWaitMaxFrames > 0) {
				m_chaseWaitFrames = 0;
				break;
			}

			//普通の吹っ飛び移動・壁ドンの段階2（跳ね返る）が終わった：速度0で復帰中へ
			//（復帰中の物理で床へ落ち、少し止まってから通常行動へ戻る。上向きに跳ね返った時もここから落ちる）
			FinishLaunchToRecovering();
		}
		break;

	case EnemyState::Defeated:
		//撃破吹っ飛び＋フェードアウト
		UpdateDefeated(dt);
		break;

	case EnemyState::Exited:
		//退場した敵は動かない
		break;
	}
}

void EnemyActor::UpdateActive(float dt, const std::vector<TerrainAABB>& terrainList, float fallOutOfBoundsY,
	Vector3 playerPos, LayerID playerLayerID) {
	//物理の前に、横の速さを決める
	//【AL-2 敵基盤2】通常行動の時だけ、移動タイプに応じて歩く（据え置き型は0）
	//復帰中は自分から横には動かない。ノックバック中は、被弾した時に入れた横の速さを保つ（物理に任せる）
	if (m_state == EnemyState::Normal) {
		m_velocity.x = DecideWalkVelocityX(playerPos, playerLayerID);
	}
	else if (m_state == EnemyState::Recovering) {
		m_velocity.x = 0.0f;
	}

	//重力 → 移動量の上限 → 位置を進める → 地形で押し戻す
	UpdatePhysics(dt, terrainList);

	//ステージの落下の下限より下へ落ちたら、退場させる（以後は更新も描画も被弾もしない）
	if (m_pos.y < fallOutOfBoundsY) {
		ChangeState(EnemyState::Exited);
		return;
	}

	//ノックバック中の着地：「縦の速さが0以下」かつ「接地」になったら、横の速さを0にして復帰中へ
	//★縦の速さも見る理由★地上で殴られた瞬間は既に接地しているので、「接地したら着地」だけだと飛ぶ前に終わってしまう
	//（上向きの速さを持っている間は、着地としない）
	if (m_state == EnemyState::Knockback) {
		if (m_velocity.y <= 0.0f && m_isGrounded) {
			m_velocity.x = 0.0f;
			ChangeState(EnemyState::Recovering);
		}
		return;
	}

	//復帰中：フレームを数え、復帰の長さ「以上」になったら通常行動へ
	//（「以上」で判定するので、途中でAct17の値を小さくしても止まったままにならない）
	if (m_state == EnemyState::Recovering) {
		m_recoveringFrameCount++;
		if (m_recoveringFrameCount >= RootGameData::actionTuning.knockbackRecoveryFrames) {
			ChangeState(EnemyState::Normal);
		}
	}
}

float EnemyActor::DecideWalkVelocityX(Vector3 playerPos, LayerID playerLayerID) const {
	//種類の定義表は使う瞬間に読む（Act17で途中に変えてもその場で効く）
	const EnemyTypeDefinition& def = GetEnemyTypeDefinition(m_typeID);

	//据え置き型は、自分から横に動かない
	if (def.moveType != EnemyMoveType::Chaser) {
		return 0.0f;
	}

	//レイヤーの条件：「同じレイヤーのみ」なら、プレイヤーと同じレイヤーにいる時だけ追う（depthは見ない）
	//「関係なく」なら、いつでも追う
	if (def.layerTracking == EnemyLayerTracking::SameLayerOnly && m_layerID != playerLayerID) {
		return 0.0f;
	}

	//プレイヤーとの「X座標の差」が発見距離より大きいなら追わない
	const float distanceX = std::abs(playerPos.x - m_pos.x);
	if (distanceX > def.detectRange) {
		return 0.0f;
	}

	//止まる距離以下なら止まる（プレイヤーの真下・真上で左右に震えないため）
	if (distanceX <= RootGameData::actionTuning.chaseStopDistance) {
		return 0.0f;
	}

	//プレイヤーの方へ、移動速度で歩く（プレイヤーが右なら+、そうでなければ−）
	//壁では ResolveBody で止まり、足場の端からは重力で落ちる。自分からdepth・レイヤーは変えない
	return (playerPos.x > m_pos.x) ? def.moveSpeed : -def.moveSpeed;
}

void EnemyActor::UpdatePhysics(float dt, const std::vector<TerrainAABB>& terrainList) {
	//共通値は使う瞬間に読む（Act17で途中に変えてもその場で効く）
	const ActionTuning& tuning = RootGameData::actionTuning;

	//重力で縦の速さを減らす（下向きが負）
	m_velocity.y -= tuning.enemyGravity * dt;

	//1フレームの移動量の上限：横・縦それぞれ、「速さ×dt」の大きさが上限を超えたら、その大きさに切る
	//速さの上限＝上限÷dt を求めてから速さを切る（dtが0の時は割れないので切らない）
	bool isMoveClamped = false;
	if (dt > 0.0f) {
		//上限が負の値なら0として扱う（std::max はWindows.hのマクロとぶつかるので括弧で囲む）
		const float maxSpeed = (std::max)(tuning.enemyMaxMovePerFrame, 0.0f) / dt;

		if (std::abs(m_velocity.x) > maxSpeed) {
			//符号（向き）は保ったまま、大きさだけ上限に切る
			m_velocity.x = (m_velocity.x > 0.0f) ? maxSpeed : -maxSpeed;
			isMoveClamped = true;
		}
		if (std::abs(m_velocity.y) > maxSpeed) {
			m_velocity.y = (m_velocity.y > 0.0f) ? maxSpeed : -maxSpeed;
			isMoveClamped = true;
		}
	}

	//「かかっていない→かかった」になった瞬間だけログを出す（落ち続けても毎フレームは出さない）
	if (isMoveClamped && !m_wasMoveClamped) {
		ConsoleLogger::LogF("[EnemyActor] 1フレームの移動量の上限にかかりました（ID={}, 速度=({:.2f}, {:.2f})マス/秒）",
			m_enemyID, m_velocity.x, m_velocity.y);
	}
	m_wasMoveClamped = isMoveClamped;

	//速さ×dt だけ位置を進める（Zは使わない）
	m_pos.x += m_velocity.x * dt;
	m_pos.y += m_velocity.y * dt;

	//地形で押し戻す（ブロック＋当たるギミック）。結果の位置・速度・接地を書き戻す
	//※敵同士・敵とプレイヤーの押し合いは無し（今まで通り）
	//※動く床には運ばれない（既知の問題として記録）
	BodyResolveResult result = TerrainCollider::ResolveBody(
		m_pos, m_velocity, GetSize(), m_layerID, m_depthID, terrainList);
	m_pos = result.pos;
	m_velocity = result.velocity;
	m_isGrounded = result.isGrounded;
}

void EnemyActor::UpdateDefeated(float dt) {
	//速度の分だけ座標を動かす
	//【AL-2 敵基盤1】速さの単位をマス/秒に揃えたので、「速さ×dt」で進める（減衰・フェードは1フレームごとのまま）
	m_pos.x += m_defeatFlyVelocity.x * dt;

	//速度を減衰させる（だんだん失速していく）
	//【AL-1 Act0】減衰率は共通値から毎フレーム読む（Act17で途中に変えてもその場で効くように）
	m_defeatFlyVelocity.x *= RootGameData::actionTuning.defeatFlyDecayRate;

	//アルファ値を減らしていく（0未満にはしない）
	//【AL-1 Act0】消える速さも共通値から毎フレーム読む
	m_alpha -= RootGameData::actionTuning.defeatFadePerFrame;
	if (m_alpha < 0.0f) {
		m_alpha = 0.0f;
	}

	//【AL-4 巻き込み】見えなくなった（不透明度が0以下）敵は、もう巻き込まない
	if (m_alpha <= 0.0f && m_canInvolve) {
		ClearInvolveMark();
	}
}

void EnemyActor::ChangeState(EnemyState next) {
	//状態が変わる瞬間に1回だけログを出す（1F送りでの確認用）
	ConsoleLogger::LogF("[EnemyActor] 状態の変化（ID={}）：{} → {}", m_enemyID, ToStateName(m_state), ToStateName(next));

	//【AL-5 11A1】吹っ飛び移動中から別の状態へ移る時（打ち切り・待機の上限・撃破のどれでも）、チェイスの対象の印・待ったフレームを消す
	if (m_state == EnemyState::Launched && next != EnemyState::Launched) {
		m_isChaseTarget = false;
		m_chaseWaitFrames = 0;
	}

	m_state = next;

	//状態ごとの初期化
	switch (next) {
	case EnemyState::Recovering:
		//復帰中のフレームを0から数え始める
		m_recoveringFrameCount = 0;
		break;

	case EnemyState::Defeated:
	case EnemyState::Exited:
		//物理の速度はもう使わないので止めておく（撃破吹っ飛びは m_defeatFlyVelocity を使う）
		m_velocity = { 0.0f, 0.0f, 0.0f };
		break;

	default:
		//通常行動・ノックバック中・吹っ飛び移動中は、ここでは何もしない
		//（ノックバックの速度は、呼ぶ側が ChangeState() の前に入れる）
		break;
	}
}

Vector3 EnemyActor::GetPos(void) const {
	return m_pos;
}

void EnemyActor::SetPos(Vector3 pos) {
	m_pos = pos;
}

Vector3 EnemyActor::GetSize(void) const {
	//【AL-2 敵基盤2】種類の定義表の当たり判定サイズを、使う瞬間に読む（Zは0）
	const Vector2& size = GetEnemyTypeDefinition(m_typeID).collisionSize;
	return MakeFloat3(size.x, size.y, 0.0f);
}

LayerID EnemyActor::GetLayerID(void) const {
	return m_layerID;
}

void EnemyActor::SetLayerID(LayerID layerID) {
	m_layerID = layerID;
}

DepthID EnemyActor::GetDepthID(void) const {
	return m_depthID;
}

void EnemyActor::SetDepthID(DepthID depthID) {
	m_depthID = depthID;
}

EnemyTypeID EnemyActor::GetTypeID(void) const {
	return m_typeID;
}

EnemyState EnemyActor::GetState(void) const {
	return m_state;
}

bool EnemyActor::CanBeHitBy(AttackSource source) const {
	//状態ごとに、被弾してよいかを決める
	switch (m_state) {
	case EnemyState::Normal:
	case EnemyState::Knockback:
	case EnemyState::Recovering:
		//物理で動いている間は、どの攻撃でも被弾する
		return true;

	case EnemyState::Launched:
		//吹っ飛び移動中は、チェイスだけ
		//【AL-5 11A1】さらに「自分がチェイスの対象」の時だけ（範囲型のチェイスが、対象以外の飛んでいる敵に当たらない）
		//【AL-6 13A2】または必殺技（届けば撃破の予約。移動は続ける）
		return (source == AttackSource::Chase && m_isChaseTarget)
			|| source == AttackSource::Ougi;

	case EnemyState::Defeated:
	case EnemyState::Exited:
		//撃破・退場は被弾しない（攻撃はすり抜ける）
		return false;
	}
	//ここには来ない想定
	return false;
}

void EnemyActor::NotifyHit(const HitInfo& info) {
	//ヒットした瞬間、残りフレーム数を固定値にリセットする
	//（既にフラッシュ中に再度ヒットした場合も、単純に上書きでリセットする仕様）
	//【AL-1 Act0】光る長さは共通値から、被弾した瞬間にコピーする（発生した瞬間の値）
	m_hitFlashFrameCount = RootGameData::actionTuning.hitFlashDurationFrames;

	//【AL-3】局所ストップ：今の残りと要求の「大きい方」にする（足さない。2体同時に殴られても長さは揃う）
	//敵の更新は被弾より前に済んでいるので、残りを入れるだけで「次のフレームから」止まる（専用の印は作らない）
	//std::max はWindows.hのマクロとぶつかるので括弧で囲む
	m_localHitStopFrames = (std::max)(m_localHitStopFrames, info.hitStopFrames);

	//【AL-3 10A1】当たりの演出があれば覚えておく（再生は StageData が弾の更新の後で、この敵の被弾矩形の中心で行う）
	//（呼ぶ側は CanBeHitBy() が可の時だけ NotifyHit() を呼ぶので、すり抜けた攻撃では演出は出ない）
	if (info.hitEffectID != 0) {
		m_pendingHitEffects.push_back(info.hitEffectID);
	}

	//【AL-2 敵基盤1】被弾即撃破をやめ、重みをカウンタに足す流れへ渡す
	ApplyWeight(info);
}

void EnemyActor::ApplyWeight(const HitInfo& info) {
	//撃破・退場した敵には、もう重みを足さない
	//（必要カウントを後から上げた時に、撃破済みの敵がノックバックで生き返らないようにするため）
	if (IsGone()) {
		return;
	}

	//【AL-5 11A1】吹っ飛び移動中にチェイスが当たった：この飛行はここで終わるので、巻き込みの印を消す（図AL5-5）
	//（撃破されてもチェイスでは巻き込みの印は立たない＝撃破吹っ飛びで巻き込まない）
	const bool isChaseHitWhileLaunched = (m_state == EnemyState::Launched && info.source == AttackSource::Chase);
	if (isChaseHitWhileLaunched) {
		ClearInvolveMark();
	}

	//重みは使う瞬間に補正する：負の値だけログを出して0にする（0は「重みを足さない攻撃」として有効）
	int weight = info.weight;
	if (weight < 0) {
		ConsoleLogger::LogF("[EnemyActor] 重みが負の値です（重み={}）。0として扱います", weight);
		weight = 0;
	}
	m_hitCount += weight;

	//【AL-6 13A1】このフレームに入った重みを、出どころの欄に記録する（必殺技のゲージ用。カウンタに足すのと同じ所）
	//重みはカウンタの残りで切らない（撃破した一撃も満額）。範囲外の出どころ（番兵など）は記録しない
	const size_t sourceIndex = static_cast<size_t>(info.source);
	if (sourceIndex < ATTACK_SOURCE_COUNT) {
		m_weightThisFrame[sourceIndex] += weight;
	}

	//必要カウントは、種類の定義表から使う瞬間に読む（Act17で途中に変えてもその場で効く）
	const EnemyTypeDefinition& def = GetEnemyTypeDefinition(m_typeID);
	int requiredHitCount = def.requiredHitCount;

	//0以下は1として扱う。ログはこの敵で最初の1回だけ
	if (requiredHitCount <= 0) {
		if (!m_hasLoggedInvalidRequiredCount) {
			ConsoleLogger::LogF("[EnemyActor] 必要カウントが0以下です（値={}, ID={}）。1として扱います", requiredHitCount, m_enemyID);
			m_hasLoggedInvalidRequiredCount = true;
		}
		requiredHitCount = 1;
	}

	//足した後に必要カウント「以上」なら、毎回カウンタ到達の処理へ
	//（届いた瞬間だけでなく毎回見る。撃破済みなら OnCounterReached() の先頭で戻るので二重に撃破されない）
	if (m_hitCount >= requiredHitCount) {
		OnCounterReached(info);
		return;
	}

	//【AL-5 11A1】吹っ飛び移動中にチェイスが当たって届かなかった：吹っ飛び移動を打ち切る（図AL5-5）
	//ノックバックする種類→チェイスのノックバック速度でノックバック中（下向きなら叩き落とし）
	//ノックバックしない種類→復帰中へ直接（★今の「ノックバックしない種類は状態を変えない」の、吹っ飛び移動中だけの例外★）
	//どちらも ChangeState() を通るので、対象の印は消える。判定上の位置は到着地点（または壁ドンの段階2の行き先）のまま
	//【AL-6 13A2】吹っ飛び移動を出る道を ExitLaunch() の1つにまとめた（部品・段階・壁の知らせ・印・予約はそこで消す）
	if (isChaseHitWhileLaunched) {
		if (def.canBeKnockedBack) {
			//速度を入れてから、ノックバック中へ出る（StartKnockback() と同じ速度の入れ方）
			m_velocity.x = info.directionX * info.knockbackVelocity.x;
			m_velocity.y = info.knockbackVelocity.y;
			ExitLaunch(EnemyState::Knockback);
		}
		else {
			FinishLaunchToRecovering();
		}
		return;
	}

	//【AL-6 13A2】吹っ飛び移動中に必殺技が当たって届かなかった：何もしない（移動を続ける。ノックバックへ進まない）
	if (info.source == AttackSource::Ougi && m_state == EnemyState::Launched) {
		return;
	}

	//【AL-4 10A2】壁ドンの重みで届かなかった時は、何もしない（ノックバックへ進まない）
	//段階2（跳ね返る）は、この後で StageData が StartWallBounce() で始める
	if (info.source == AttackSource::WallSlam) {
		return;
	}

	//【AL-3 10A1】届かなかった：スマッシュの「吹っ飛ばすヒット」なら、隣のレイヤーへ飛ばす流れへ（図AL3-5）
	//（多段のスマッシュの最後以外のヒットは isLaunchHit が false なので、下の普通のノックバックになる）
	if (info.source == AttackSource::Smash && info.isLaunchHit) {
		//スマッシュで吹っ飛ぶ種類なら、要求を覚えるだけ（行き先は StageData が地形を見て決める）
		//既に要求があれば最初の要求を使う（何もしない）
		if (def.canBeLaunchedBySmash && !m_pendingLaunch) {
			LaunchRequest request;
			request.direction = info.smashDirection;
			request.directionX = info.directionX;
			request.defeatFlySpeed = info.defeatFlySpeed;       //当たった瞬間の値をコピー（10A2で使う）
			request.knockbackVelocity = info.knockbackVelocity; //塞がっていた時のノックバック（当たった瞬間の値をコピー）
			m_pendingLaunch = request;
		}
		//吹っ飛ばない種類は、重みとヒットストップだけ（ノックバックもしない）
		return;
	}

	//届かなかった：ノックバックする種類なら、ノックバック中へ
	//（ノックバックしない種類は、状態はそのまま＝光るだけ）
	//【AL-3 10A1】中身を StartKnockback() へ切り出した（スマッシュの行き先が塞がっていた時にも使うため）
	//速度＝（向き×横、縦）。ノックバック中・復帰中にもう一度被弾した時も、速度を張り直してノックバック中からやり直す
	StartKnockback(MakeFloat2(info.directionX * info.knockbackVelocity.x, info.knockbackVelocity.y));
}

void EnemyActor::StartKnockback(Vector2 velocity) {
	//撃破・退場した敵は動かさない
	if (IsGone()) {
		return;
	}

	//ノックバックしない種類は、状態はそのまま（種類の定義表は使う瞬間に読む）
	if (!GetEnemyTypeDefinition(m_typeID).canBeKnockedBack) {
		return;
	}

	//速度を入れて、ノックバック中へ。★ここでは位置を動かさない★
	//敵の更新は被弾（行き先を決める処理）より前に済んでいるので、速度を入れるだけで「次のフレームから」動き出す
	m_velocity.x = velocity.x;
	m_velocity.y = velocity.y;
	ChangeState(EnemyState::Knockback);
}

std::vector<int> EnemyActor::TakePendingHitEffects(void) {
	//中身を取り出して、こちらは空にする
	//C++の補足：std::move で「中身の持ち主」を移すと、移した後の m_pendingHitEffects は空として扱ってよい（念のため clear() する）
	std::vector<int> result = std::move(m_pendingHitEffects);
	m_pendingHitEffects.clear();
	return result;
}

std::array<int, ATTACK_SOURCE_COUNT> EnemyActor::TakeWeightThisFrame(void) {
	//【AL-6 13A1】中身をコピーしてから空（全て0）にして返す
	const std::array<int, ATTACK_SOURCE_COUNT> result = m_weightThisFrame;
	m_weightThisFrame.fill(0);
	return result;
}

std::optional<LaunchRequest> EnemyActor::TakePendingLaunch(void) {
	//中身をコピーしてから空にして返す（無ければ「値が無い」のまま返す）
	std::optional<LaunchRequest> result = m_pendingLaunch;
	m_pendingLaunch.reset();
	return result;
}

void EnemyActor::OnCounterReached(const HitInfo& info) {
	//既に撃破・退場なら何もしない
	if (IsGone()) {
		return;
	}

	//【AL-6 13A2】吹っ飛び移動中に必殺技で届いた：その場では撃破せず、撃破の予約をする（移動は続ける。図D-6）
	//撃破吹っ飛びの速さと向きをコピーして覚え、吹っ飛び移動を出る時（ExitLaunch()）に撃破する
	//（何度予約されても、最後の必殺技の値で上書きする）
	if (m_state == EnemyState::Launched && info.source == AttackSource::Ougi) {
		m_isDefeatReserved = true;
		m_reservedDefeatInfo = info;
		ConsoleLogger::LogF("[EnemyActor] 撃破を予約しました（ID={}）。吹っ飛び移動を出る時に倒れます", m_enemyID);
		return;
	}

	//【AL-3 10A1】撃破されたら、覚えていた吹っ飛ばしの要求は捨てる（隣のレイヤーへは飛ばさない）
	m_pendingLaunch.reset();

	//撃破へ移り、撃破吹っ飛びを始める
	//【AL-6 13A2】吹っ飛び移動中（チェイス・壁ドンで撃破）なら、ExitLaunch() を通って出る（予約・印はそこで消える）
	if (m_state == EnemyState::Launched) {
		ExitLaunch(EnemyState::Defeated);
	}
	else {
		ChangeState(EnemyState::Defeated);
	}
	StartDefeatFly(info);

	//【AL-4 巻き込み】スマッシュ・壁ドンで撃破された時は、撃破吹っ飛びでも巻き込める（印を立てる）
	//通常攻撃・巻き込みで撃破された時は立てない（連鎖は1段で止まる）
	//※壁ドンで撃破された時は、段階1で巻き込んだ敵の一覧をそのまま引き継ぐ（同じ敵を2回巻き込まない）
	if (info.source == AttackSource::Smash || info.source == AttackSource::WallSlam) {
		m_canInvolve = true;
	}
}

bool EnemyActor::HasInvolved(uint32_t enemyID) const {
	//一覧に入っているか（std::find は見つからなければ end() を返す）
	return std::find(m_involvedEnemyIDs.begin(), m_involvedEnemyIDs.end(), enemyID) != m_involvedEnemyIDs.end();
}

void EnemyActor::AddInvolved(uint32_t enemyID) {
	//まだ入っていなければ足す
	if (!HasInvolved(enemyID)) {
		m_involvedEnemyIDs.push_back(enemyID);
	}
}

void EnemyActor::ClearInvolveMark(void) {
	//印と、巻き込んだ敵の一覧を一緒に消す
	m_canInvolve = false;
	m_involvedEnemyIDs.clear();
}

//【AL-5 11A1】チェイスの対象になる（吹っ飛び移動を張り直し、対象の印を立てる）
void EnemyActor::BeginChased(int travelFrames) {
	//吹っ飛び移動中でなければ何もしない（候補の確認は StageData がしているので、普段は来ない）
	if (m_state != EnemyState::Launched) {
		return;
	}

	//張り直し：今の進み具合から100%までを、プレイヤーの移動フレーム数で進む（壁ドン中なら段階2の部品をそのまま張り直す）
	//→ 早押しでも遅押しでも、敵とプレイヤーが同時に着く
	m_layerTransition.Retime(travelFrames);

	//対象の印を立て、待ったフレームを0から
	m_isChaseTarget = true;
	m_chaseWaitFrames = 0;

	ConsoleLogger::LogF("[EnemyActor] チェイスの対象になりました（ID={}）：残りを{}Fに張り直し", m_enemyID, travelFrames);
}

bool EnemyActor::IsWaitingForChase(void) const {
	//吹っ飛び移動中・対象・部品が止まっている（張り直した移動が終わった）・壁ドンの段階1でない（段階1の終わりは「壁に着いた」待ち）
	return m_state == EnemyState::Launched && m_isChaseTarget && !m_layerTransition.IsMoving() &&
		m_launchPhase != LaunchPhase::WallApproach;
}

void EnemyActor::FinishLaunchToRecovering(void) {
	//速度0で復帰中へ（復帰中の物理で床へ落ち、少し止まってから通常行動へ戻る）
	m_velocity = { 0.0f, 0.0f, 0.0f };

	//【AL-6 13A2】段階を戻す・状態を変える・巻き込みの印を消す処理は ExitLaunch() へまとめた
	//（撃破の予約があれば、復帰中ではなく撃破になる）
	ExitLaunch(EnemyState::Recovering);
}

void EnemyActor::ExitLaunch(EnemyState next) {
	//【AL-6 13A2】吹っ飛び移動を出る道を1つにする（不備C。着地・待機の上限・チェイスでの打ち切り・壁ドンの段階2の失敗・撃破）

	//① 予約を見て行き先を決める（予約があり、行き先が撃破でなければ、覚えた速さと向きで撃破する）
	//（行き先がもともと撃破＝チェイス・壁で届いた時は、呼んだ側の一撃の撃破吹っ飛びで飛ぶので、予約は使わない）
	const bool isReservedDefeat = m_isDefeatReserved && next != EnemyState::Defeated;
	const HitInfo reservedInfo = m_reservedDefeatInfo;

	//② 部品・段階・壁の知らせ・対象の印・予約を消す
	m_layerTransition.Clear();
	m_launchPhase = LaunchPhase::Normal;
	m_hasWallArrival = false;
	m_isChaseTarget = false;
	m_chaseWaitFrames = 0;
	m_isDefeatReserved = false;

	//巻き込みの印：撃破で出る時は、撃破の出どころで決める（OnCounterReached()。壁ドンの撃破は一覧を引き継ぐ）ので、ここでは消さない
	//それ以外（予約での撃破を含む）は、飛び終わったので消す（一覧も消す）。★必殺技の撃破は巻き込まない★
	if (next != EnemyState::Defeated) {
		ClearInvolveMark();
	}

	//③ 状態を変える
	if (isReservedDefeat) {
		m_pendingLaunch.reset();
		ChangeState(EnemyState::Defeated);
		StartDefeatFly(reservedInfo);
		ConsoleLogger::LogF("[EnemyActor] 予約していた撃破をしました（ID={}）", m_enemyID);
		return;
	}
	ChangeState(next);
}

bool EnemyActor::FindHurtboxOverlap(const std::array<Vector2, 4>& attackQuad, int& outExtraWeight) const {
	bool isOverlapping = false;
	int maxExtraWeight = 0;

	//被弾判定の矩形を1つずつ、攻撃の4点四角形と重ねる
	for (const Hurtbox& hurtbox : GetHurtboxes()) {
		//矩形（中心＋サイズ）を4点四角形に変換し、SATで重なりを判定する
		std::array<Vector2, 4> hurtboxQuad = HitboxCollision::MakeQuadFromAABB(hurtbox.center, hurtbox.size);
		if (!HitboxCollision::IsOverlapping_QuadVsQuad(attackQuad, hurtboxQuad)) {
			continue;
		}

		//重なった矩形の追加の重みのうち、最大の1つだけを覚える
		if (!isOverlapping || hurtbox.extraWeight > maxExtraWeight) {
			maxExtraWeight = hurtbox.extraWeight;
		}
		isOverlapping = true;
	}

	outExtraWeight = maxExtraWeight;
	return isOverlapping;
}

std::vector<Hurtbox> EnemyActor::GetHurtboxes(void) const {
	//今は体の矩形1つだけ（中心＝敵の位置、大きさ＝当たり判定サイズ、追加の重み0）
	//C++の補足：{ { ... } } は「要素1つのvector」を作る書き方
	return { Hurtbox{ MakeFloat2(m_pos.x, m_pos.y), MakeFloat2(GetSize().x, GetSize().y), 0 } };
}

bool EnemyActor::StartLaunch(const LaunchRequest& request, const SlotPoint& arrival) {
	//撃破・退場した敵は飛ばさない
	if (IsGone()) {
		return false;
	}

	//出発地点＝今の判定上の位置・レイヤー・depth
	SlotPoint departure;
	departure.pos = MakeFloat2(m_pos.x, m_pos.y);
	departure.layer = m_layerID;
	departure.depth = m_depthID;

	//長さ・弧の高さは共通値から、始めた瞬間に読む（Act17で変えると、次に飛ばした分から効く）
	const ActionTuning& tuning = RootGameData::actionTuning;
	if (!m_layerTransition.Start(departure, arrival, tuning.launchDurationFrames, tuning.launchArcHeight)) {
		//部品の開始に失敗した（ログは部品が出す）ので、何もしない
		return false;
	}

	//★判定上の位置・レイヤー・depthを、この瞬間に到着地点へ切り替える★
	//（飛んでいる間は誰にも当たらないので、判定は到着側にあってよい。見た目は GetVisualPos() で補間する）
	m_pos.x = arrival.pos.x;
	m_pos.y = arrival.pos.y;
	m_layerID = arrival.layer;
	m_depthID = arrival.depth;

	//要求をコピーして持つ（発生した瞬間の値はコピー）
	m_launchRequest = request;

	//【AL-4 10A2】普通の吹っ飛び移動（壁ドンではない）
	m_launchPhase = LaunchPhase::Normal;

	//速度を0にし、吹っ飛び移動中へ
	m_velocity = { 0.0f, 0.0f, 0.0f };
	ChangeState(EnemyState::Launched);

	//【AL-4 巻き込み】飛んでいる間は、通り道の敵を巻き込める（新しい飛行なので、巻き込んだ敵の一覧は空から）
	ClearInvolveMark();
	m_canInvolve = true;

	ConsoleLogger::LogF("[EnemyActor] 吹っ飛び移動を開始（ID={}）：layer={} depth={} → layer={} depth={}、{}F",
		m_enemyID, static_cast<int>(departure.layer), static_cast<int>(departure.depth),
		static_cast<int>(arrival.layer), static_cast<int>(arrival.depth), tuning.launchDurationFrames);
	return true;
}

bool EnemyActor::StartWallSlam(const LaunchRequest& request, const WallSlamPlan& plan) {
	//撃破・退場した敵は飛ばさない
	if (IsGone()) {
		return false;
	}

	//出発地点＝今の判定上の位置・レイヤー・depth
	SlotPoint departure;
	departure.pos = MakeFloat2(m_pos.x, m_pos.y);
	departure.layer = m_layerID;
	departure.depth = m_depthID;

	//段階1：出発地点 → 段階1の行き先。長さは壁到達のフレーム数（始めた瞬間に読む）、弧は無し
	//（段階1の行き先は出発と同じレイヤーか隣のレイヤーなので、レイヤー差は0か1）
	//最初に塞がったのが隣のスロットなら、段階1の行き先は出発地点（その場で壁到達の時間だけ溜める）
	const ActionTuning& tuning = RootGameData::actionTuning;
	if (!m_layerTransition.Start(departure, plan.stageEnd, tuning.wallArrivalFrames, 0.0f)) {
		//部品の開始に失敗した（ログは部品が出す）ので、何もしない
		return false;
	}

	//★判定上の位置・レイヤー・depthは変えない（出発側のまま）★
	//（段階2を始めた瞬間に位置だけ段階2の行き先へ移す。壁で撃破された時だけ、段階1の行き先へ移す）

	//要求・段取りをコピーして持つ（発生した瞬間の値はコピー）
	m_launchRequest = request;
	m_wallSlamPlan = plan;
	m_hasWallArrival = false;

	//段階1（壁へ向かう）
	m_launchPhase = LaunchPhase::WallApproach;

	//速度を0にし、吹っ飛び移動中へ
	m_velocity = { 0.0f, 0.0f, 0.0f };
	ChangeState(EnemyState::Launched);

	//【AL-4 巻き込み】壁ドンの段階1・2を通して、通り道の敵を巻き込める（新しい飛行なので、一覧は空から）
	ClearInvolveMark();
	m_canInvolve = true;

	ConsoleLogger::LogF("[EnemyActor] 壁ドンを開始（ID={}）：layer={} depth={} → 段階1の行き先 layer={} depth={}、{}F、{}",
		m_enemyID, static_cast<int>(departure.layer), static_cast<int>(departure.depth),
		static_cast<int>(plan.stageEnd.layer), static_cast<int>(plan.stageEnd.depth), tuning.wallArrivalFrames,
		plan.isReflectWall ? "反射壁" : "簡易な壁");
	return true;
}

bool EnemyActor::TakeWallArrival(void) {
	//知らせを取り出して消す
	const bool hasArrived = m_hasWallArrival;
	m_hasWallArrival = false;
	return hasArrived;
}

void EnemyActor::StartWallBounce(void) {
	//壁ドンの段階1の後でなければ何もしない（念のため。撃破された敵には呼ばれない）
	if (m_state != EnemyState::Launched || m_launchPhase != LaunchPhase::WallApproach) {
		return;
	}

	//段階2：段階1の行き先 → 段階2の行き先。長さは吹っ飛び移動と同じ（始めた瞬間に読む）、弧の高さは段取りの値
	const ActionTuning& tuning = RootGameData::actionTuning;
	if (!m_layerTransition.Start(m_wallSlamPlan.stageEnd, m_wallSlamPlan.bounceEnd,
		tuning.launchDurationFrames, m_wallSlamPlan.bounceArcHeight)) {
		//部品の開始に失敗した：その場（判定上の位置＝出発地点）で復帰中へ（巻き込みの印も消える）
		ConsoleLogger::LogF("[EnemyActor] 壁ドンの跳ね返りを始められないので、その場で復帰中にします（ID={}）", m_enemyID);
		FinishLaunchToRecovering();
		return;
	}

	//★判定上の位置を段階2の行き先へ移す★（レイヤー・depthは出発側のまま。段階2の行き先も出発側のレイヤー・depth）
	m_pos.x = m_wallSlamPlan.bounceEnd.pos.x;
	m_pos.y = m_wallSlamPlan.bounceEnd.pos.y;

	//段階2（跳ね返る）。終わったら Update() で復帰中へ
	m_launchPhase = LaunchPhase::WallBounce;
}

void EnemyActor::SnapToWallPoint(void) {
	//判定上の位置・レイヤー・depthを、段階1の行き先（壁の手前）へ移す
	//撃破吹っ飛びは横の速さだけを持つので、位置を後から移しても動き方は変わらない（描画より前に移すので、出発地点へ一瞬戻って見えない）
	m_pos.x = m_wallSlamPlan.stageEnd.pos.x;
	m_pos.y = m_wallSlamPlan.stageEnd.pos.y;
	m_layerID = m_wallSlamPlan.stageEnd.layer;
	m_depthID = m_wallSlamPlan.stageEnd.depth;
}

Vector3 EnemyActor::GetVisualPos(void) const {
	//吹っ飛び移動中は、部品の見た目上の位置（XYはマス、Zはピクセル）
	if (m_state == EnemyState::Launched && m_layerTransition.IsMoving()) {
		return m_layerTransition.GetVisualPos();
	}

	//それ以外は判定上の位置と、レイヤー・depthから求めたZ（今まで通り。毎回求める＝キャッシュしない）
	return MakeFloat3(m_pos.x, m_pos.y, SlotToWorldZ(m_layerID, m_depthID));
}

bool EnemyActor::ConsumeLocalHitStopFrame(void) {
	//残りがあれば1減らして「このフレームは止まる」
	if (m_localHitStopFrames > 0) {
		m_localHitStopFrames--;
		return true;
	}
	return false;
}

bool EnemyActor::IsHitFlashing(void) const {
	//残りフレーム数が1以上なら、フラッシュ中とみなす
	return m_hitFlashFrameCount > 0;
}

uint32_t EnemyActor::GetEnemyID(void) const {
	//払い出し済みの固有IDをそのまま返す
	return m_enemyID;
}

bool EnemyActor::IsDefeated(void) const {
	//【AL-2 敵基盤1】今の状態が撃破かどうかを返す
	return m_state == EnemyState::Defeated;
}

bool EnemyActor::IsExited(void) const {
	//今の状態が退場かどうかを返す
	return m_state == EnemyState::Exited;
}

bool EnemyActor::IsGone(void) const {
	//撃破または退場なら、もう「いない」敵として扱う
	return IsDefeated() || IsExited();
}

void EnemyActor::StartDefeatFly(const HitInfo& info) {
	//【AL-2 敵基盤1】向き×速さで、吹っ飛び速度を確定させる
	//向き・速さは攻撃側が HitInfo に入れて渡す（速さは攻撃データを読んだ瞬間に決めた値のコピー）
	m_defeatFlyVelocity.x = info.directionX * info.defeatFlySpeed;
}

float EnemyActor::GetAlpha(void) const {
	//現在のアルファ値をそのまま返す
	return m_alpha;
}

void EnemyActor::UpdateAttack(float deltaTime, Vector3 playerPos, LayerID playerLayerID, DepthID playerDepthID, bool isPlayerTargetable, ProjectileManager& projectileManager) {
	//【AL-2 敵基盤1】攻撃できるのは通常行動の時だけ（撃破の確認の代わり）
	//ノックバック中・復帰中は、攻撃の残り時間（クールダウン）も進めない
	if (m_state != EnemyState::Normal) {
		return;
	}

	//【AL-1 Act0】自分の種類の定義を取り出す（毎回元データを読む。Act17で途中に変えてもその場で効く）
	//const参照なのでコピーは作らず、読むだけ
	const EnemyTypeDefinition& def = GetEnemyTypeDefinition(m_typeID);

	//クールダウン中は、残り時間を減らすだけで攻撃はしない
	if (m_attackCooldownRemaining > 0.0f) {
		m_attackCooldownRemaining -= deltaTime;
		return;
	}

	//【AL-5 11A2】プレイヤーを狙えない間（レイヤー間移動中）は、撃つ判断だけ飛ばす（クールダウンは上で進めている）
	if (!isPlayerTargetable) {
		return;
	}

	//【第13週-M3】レイヤー一致チェックを、奥行きゲート関数へ置き換えた
	//変更前：if (m_layerID != playerLayerID) { return; }
	//所属レイヤーが異なる相手、および奥行きが離れすぎている相手には攻撃しない
	if (!CanInteractInDepth(
		m_layerID, m_depthID,
		playerLayerID, playerDepthID,
		TERRAIN_DEPTH_RANGE)) {
		return;
	}

	//プレイヤーとの水平距離を求め、射程外なら何もしない
	float distanceX = std::abs(playerPos.x - m_pos.x);
	if (distanceX > def.attackRange) {
		return;
	}

	//プレイヤーが自分より右にいるか左にいるかで、発射方向を決める
	bool shootFacingRight = (playerPos.x >= m_pos.x);

	//既存のProjectileManager::Spawnをそのまま再利用して弾を発射する
	ProjectileManager::ProjectileSpawnParams params;
	params.origin = m_pos;
	params.direction = shootFacingRight ? Vector2{ 1.0f, 0.0f } : Vector2{ -1.0f, 0.0f }; //isFacingRightからdirectionへ置き換え
	//moveTypeは指定しない場合デフォルトでStraightになるため、敵の弾（水平直進）はここを省略してよい
	//【AL-1 Act0】弾の速さ・射程・威力は、定義表から発射の瞬間に弾へコピーする（今と同じ）
	params.speed = def.attackProjectileSpeed;
	params.range = def.attackProjectileRange;
	params.pierce = false;
	params.damage = def.attackProjectileDamage;
	params.layerID = m_layerID;
	params.depthID = m_depthID;
	params.depthRangeFront = 0;
	params.depthRangeBack = 0;
	params.visualID = ProjectileVisualID::Default;
	params.isEnemyOwned = true; //敵側の弾であることを明示する

	projectileManager.Spawn(params);

	//クールダウンを再セットする
	m_attackCooldownRemaining = def.attackCooldownSeconds;
}
