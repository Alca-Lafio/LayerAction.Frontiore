#include "../../headerFolder/mainHeader/PlayerActor.h"
#include "../../headerFolder/System/ConsoleLogger.h"
#include "../../headerFolder/System/HitboxCollision.h" //単発近接判定のSAT判定に使う

//#include "../../headerFolder/mainHeader/ProjectileManager.h" //ProjectileManager::Spawn()を実際に呼び出すために必要

#include "../../headerFolder/System/constantFile.h" //MAX_PROJECTILE_SHOT_COUNTを使うために必要
#include <algorithm> //std::min・std::maxを使うために必要
#include <format>    //【AL-3 10A1】std::format（ログ用のアクション名）を使うために必要

#include "../../headerFolder/mainHeader/GimmickData.h" //StageGimmickData・BuildGimmickAABBを使うために必要
#include "../../headerFolder/mainHeader/TerrainCollider.h" //IsOverlappingAny()を使うために必要（未includeの場合のみ追加）

#include "../../headerFolder/mainHeader/CharacterPlayableData.h" //CharacterPlayableDataの中身（メンバー変数）を実際に使うために必要

#include "../../headerFolder/mainHeader/RootGameData.h" //RootGameData::cameraを使うために必要
#include "../../headerFolder/mainHeader/ActionTuning.h" //【AL-2 敵基盤1】ResolveTuning()を使うために必要

namespace
{
	//【AL-2 敵基盤1】段のデータから、ヒットの情報（向き以外）を作る
	//近接（当たった瞬間）と弾（発射した瞬間）の両方からこの1つを使う
	//ノックバック・撃破吹っ飛びは、上書きの組を ResolveTuning() に通して「使う値」を決め、その瞬間の値としてコピーする
	//向き（directionX）は入れない（近接は位置から、弾は当たった時に進む向きから決めるため、呼ぶ側が入れる）
	//【AL-3 10A1】出どころ（通常攻撃・スマッシュ）を引数で受け取る形にした
	HitInfo BuildHitInfoFromStep(const ComboStepData& step, AttackSource source) {
		//共通値は使う瞬間に読む
		const ActionTuning& tuning = RootGameData::actionTuning;

		HitInfo info;
		//重みはそのまま写す（負の値の補正とログは、使う瞬間＝EnemyActor::ApplyWeight() の中で行う）
		info.weight = step.hitWeight;
		//出どころ：実行中のアクションの種類から決めて、呼ぶ側が渡す
		info.source = source;
		//ノックバック：上書きするなら段の値、しないなら共通値
		info.knockbackVelocity = MakeFloat2(
			ResolveTuning(step.overrideKnockback, step.knockbackSpeedX, tuning.knockbackSpeedX),
			ResolveTuning(step.overrideKnockback, step.knockbackSpeedY, tuning.knockbackSpeedY));
		//撃破吹っ飛びの速さ：上書きするなら段の値、しないなら共通値
		info.defeatFlySpeed = ResolveTuning(step.overrideDefeatFlySpeed, step.defeatFlySpeed, tuning.defeatFlyInitialSpeed);
		//【AL-3】局所ストップの長さ（被弾側が受け取る）
		info.hitStopFrames = step.hitStopFrames;
		//【AL-3 10A1】当たりの演出ID（近接は当たった瞬間、弾は撃った瞬間にコピーされる）
		info.hitEffectID = step.hitEffectID;
		return info;
	}

	//【AL-3 10A1】実行中のアクションの種類から、命中処理に渡す出どころを決める
	AttackSource ToAttackSource(PlayerActionKind kind) {
		switch (kind) {
		case PlayerActionKind::Smash:
			return AttackSource::Smash;
		case PlayerActionKind::Chase:
			return AttackSource::Chase; //【AL-5 11A1】吹っ飛び移動中の敵には、自分が対象の時だけ当たる
		case PlayerActionKind::NormalAttack:
		case PlayerActionKind::None:
		default:
			//何も実行していない時は呼ばれない想定（念のため通常攻撃として扱う）
			return AttackSource::NormalAttack;
		}
	}
}

void PlayerActor::Init(Vector3 startPos, const CharacterPlayableData& data) {
	//【AL-6 13A1】★この順番を固定する★（①キャラデータ → ②命ごとの状態 → ③ステージごとの状態）
	//①と②を逆にしない（②でHPを戻す時に、①で付け替えたキャラデータの最大HPを読むため）

	//①【AL-1 Act0】キャラごとのパラメータは、コピーせず元データを指すだけにする
	//dataは RootGameData::playableData（静的配列）の要素への参照なので、
	//& を付けると「元の要素の住所」になる（コピーの住所ではない）
	//ポインタの付け替えはこの Init() と、キャラ切替（SwitchCharacterData()）の中だけで行う
	m_data = &data;

	//安全策：comboData.stepsが空だと、AttackInput()やAdvanceToNextStep()が
	//範囲外アクセス・ゼロ除算を起こしてしまう。クラッシュそのものは防げないが、
	//Init()の時点で異常に気づけるよう、警告ログだけ出しておく
	if (m_data->comboData.steps.empty()) {
		ConsoleLogger::LogF("[PlayerActor] comboData.stepsが空です。最低1段は必須です。charaID周りの実装を確認してください。");
	}

	//②【AL-6 13A1】1回の命に属する状態を全て戻す（位置・HP・アクション・クールダウン等。中身は ResetForRespawn() に集めた）
	ResetForRespawn(startPos);

	//③【AL-6 13A1】ステージごとの状態：必殺技のゲージを0に戻す（復活（ResetForRespawn() だけ）では戻さない）
	//★ステージごとに戻す物を足したら、ここに足すこと★
	m_ougiGauge.Reset();
}

void PlayerActor::ResetForRespawn(Vector3 startPos) {
	//【AL-6 13A1】旧 Init() の中身のうち「キャラデータの反映（m_data = &data）」以外を全てここへ移した
	//死亡・落下の復活（StageData::RespawnPlayer()）と、Init() の②の両方から呼ばれる
	//★命ごとに戻す状態を足したら、ここに足すこと★（ステージごとに戻す物は Init() の③へ）

	//【第16週-M2】depth移動の見た目の補間を打ち切る（depth移動中に落ちて復活しても、見た目のずれを残さない）
	//★下の守りより前に置く★（Init()前でも打ち切っておいて困ることはないため）
	CancelDepthVisual();

	//Init()前（元データを指していない）なら、HPを決められないので何もしない（念のための守り）
	if (m_data == nullptr) {
		ConsoleLogger::LogF("[PlayerActor] Init()前に ResetForRespawn() が呼ばれました。何もしません");
		return;
	}

	//引数で受け取った開始座標をセット
	m_pos = startPos;

	//初期速度は静止状態（0,0,0）から開始する
	m_velocity = { 0.0f, 0.0f, 0.0f };

	//初期状態は「未接地」として扱う
	m_isGrounded = false;

	//ジャンプ状態も初期化しておく
	m_isJumpHeld = false;

	//【第13週-M3】所属レイヤー・ミニレイヤーを初期状態へ戻す
	//★これが無いと「1回目は正常、2回目から落ちる」という症状になる★
	//StageData::Reset()（第5週-M3のメモリ完全リセット）は
	//playerController.Init() を呼ぶが、従来この2つは初期化されていなかった。
	//そのためレイヤー移動を実装すると、以下の挙動になる。
	//　テストプレイ中に奥のレイヤー（Layer_Back）へ移動
	//　　↓ エディタへ戻る
	//　StageData::Reset() → Init() → m_layerID は Layer_Back のまま
	//　　↓ もう一度テストプレイ
	//　プレイヤーが Layer_Back からスタートする
	//　　↓
	//　スポーン地点は Layer_Default の想定で設計されているため、
	//　奥のレイヤーに地形が無ければ開始と同時に奈落へ落ちる
	//しかも「エディタ側でレイヤーを触ったかどうか」ではなく
	//「前回のプレイで奥に行ったかどうか」で決まるため、再現手順が分かりにくい。
	//Init() は「完全な初期状態に戻す」という意味を持つべきなので、
	//StageData::Reset() 側で対処するのではなく、ここで初期化する
	m_layerID = LayerID::Layer_Default;
	m_depthID = DepthID::Depth_Middle;

	//【AL-6 13A1】キャラデータの反映（m_data = &data）と comboData.steps の確認は Init() の①に残した

	//ステージ開始・リスポーン時、HPと無敵時間を必ず初期状態に戻す
	m_hp = m_data->maxHP;
	m_invincibleTimeRemaining = 0.0f;

	//【AL-1 Act0 例外】攻撃中のキャラ切替で範囲外アクセスになる既存不具合の修正
	//今までの Init() は攻撃の状態を戻さなかったため、
	//　・CAESIUSの4段目（段番号=3）の最中に、2段しかないNOIRへ切り替えると steps[3] を読んで落ちる
	//　・攻撃中に死亡→やり直し、攻撃中にエディタへ戻る→再テストプレイで、攻撃が続いたまま始まる
	//という問題があった。Init() は「完全な初期状態に戻す」意味を持つべきなので、ここで攻撃の状態も戻す
	ResetAttackState();

	//【AL-3】局所ストップの残りも0に戻す（やり直し・エディタへ戻る・シーンに入る・【AL-6】復活で残さない）
	//【AL-6 13A1】キャラ切替（F6）はここを通らなくなった（局所ストップは同じ命の続きとして残す）
	//★ResetAttackState() の中には入れない★（あちらは段の終了・ジャンプでの中断でも呼ばれるため）
	m_localHitStopFrames = 0;

	//【AL-3 10A1】スマッシュのクールダウンも0に戻す（やり直しで0から。ジャンプでの中断・段の終了では戻さないので、ここで行う）
	m_smashCooldown.Clear();

	//【AL-5 11A2】レイヤー間移動の部品・到着の知らせも戻す（やり直し・エディタへ戻る・復活で、移動の途中を残さない）
	//【AL-6 13A1】キャラ切替では SwitchCharacterData() が別に Clear() する
	m_layerTransition.Clear();
	m_hasArrived = false;

	//【AL-5 11A2】スライドのクールダウン・先行入力のスライドの知らせも戻す
	m_slideCooldown.Clear();
	m_isBufferedSlideReady = false;

	//【AL-5 11A1】先行入力のスマッシュボタンの知らせも戻す
	m_isBufferedSmashButtonReady = false;

	//【AL-6 13A2】先行入力の必殺技の知らせ・回復待ちも戻す（余韻の残りは上の ResetAttackState() で戻る）
	m_isBufferedOugiReady = false;
	m_pendingHeal = 0;
}

void PlayerActor::SwitchCharacterData(const CharacterPlayableData& data) {
	//【AL-6 13A1】キャラ切替（F6）：実行中のアクション・先行入力・方向受付を破棄する
	//（★先に破棄してから付け替える★：前のキャラの段番号のまま新しいキャラのデータを読むと、範囲外になるため）
	ResetAttackState();

	//レイヤー間移動の部品・到着の知らせも破棄する（判定上の位置はもう到着側なので、そこで止まる）
	m_layerTransition.Clear();
	m_hasArrived = false;

	//先行入力の「今実行したい」知らせも破棄する（前のキャラで押した物を持ち越さない）
	m_isBufferedSlideReady = false;
	m_isBufferedSmashButtonReady = false;
	m_isBufferedOugiReady = false; //【AL-6 13A2】（必殺技の余韻は上の ResetAttackState() で破棄される。回復待ちは同じ命の続きとして残す）

	//キャラデータのポインタを付け替える
	m_data = &data;

	//Init() と同じ安全策：段が空なら警告だけ出す
	if (m_data->comboData.steps.empty()) {
		ConsoleLogger::LogF("[PlayerActor] comboData.stepsが空です。最低1段は必須です。charaID周りの実装を確認してください。");
	}

	//HPは今のHPのまま、新しい最大HPで上限だけ切る（Update() の上限切りと同じ考え方）
	if (m_hp > m_data->maxHP) {
		m_hp = m_data->maxHP;
	}

	//位置・レイヤー・depth・速度・接地・クールダウン・局所ストップ・ゲージは触らない（同じ命の続き）
}

void PlayerActor::ResetAttackState(void) {
	//何も実行していない状態にする（【AL-3 10A1】m_isAttacking = false を置き換えた）
	m_executingKind = PlayerActionKind::None;

	//段番号を番兵値（-1＝未攻撃）に戻す
	m_currentComboStep = -1;

	//段の経過フレーム数を0に戻す
	m_currentStepFrameCount = 0;

	//キャンセル受付を閉じる
	m_isCancelWindowOpen = false;

	//先行入力（バッファ）を破棄する（【AL-3 10A1】種類で持つ形にした）
	m_bufferedAction = PlayerActionKind::None;

	//【AL-3 10A1】スマッシュの方向を既定（奥）へ戻す（クールダウンは戻さない。Init() でだけ0にする）
	m_smashDirection = SmashDirection::Back;

	//【AL-3 10A1】判定を出した回数（旧 多段の発動済み回数・連続発射の発射済み数）を0に戻す
	m_hitFiredCount = 0;

	//隕石の着弾基準点の凍結値を0に戻す
	m_frozenMeteorLandingX = 0.0f;

	//【AL-5 11A1】チェイスの移動フレーム数を0に戻す（チェイスの段の経過・種類は上で戻している）
	m_chaseTravelFrames = 0;

	//【AL-6 13A2】必殺技の余韻の残りを0に戻す（種類は上で None に戻している）
	m_ougiRecoveryFramesLeft = 0;
}

bool PlayerActor::TakeBufferedOugiRequest(void) {
	//【AL-6 13A2】取り出して消す
	const bool isReady = m_isBufferedOugiReady;
	m_isBufferedOugiReady = false;
	return isReady;
}

void PlayerActor::StartOugi(int recoveryFrames, int pendingHeal) {
	//【AL-6 13A2】Init()前なら何もしない（念のための守り）
	if (m_data == nullptr) {
		return;
	}

	//攻撃の段の最中なら、その段は通常のキャンセルと同じく終わる（出た弾は飛び続ける）。先行入力も消える
	if (IsAttacking()) {
		ResetAttackState();
	}

	//余韻が0より大きい時だけ、実行中の種類を必殺技にする（0なら何も実行していない状態のまま）
	//★余韻はストップ明けから数える★（全体ストップ中は Update() が呼ばれないので、自然にそうなる）
	if (recoveryFrames > 0) {
		m_executingKind = PlayerActionKind::Ougi;
		m_ougiRecoveryFramesLeft = recoveryFrames;
	}

	//回復の量を覚える（ストップ明けに StageData が取り出して回復する）。0以下なら回復しない
	m_pendingHeal = (pendingHeal > 0) ? pendingHeal : 0;

	//速度はそのまま（ストップ明けに続きから動く）。向き・位置も変えない
}

int PlayerActor::TakePendingHeal(void) {
	//【AL-6 13A2】取り出して0にする
	const int amount = m_pendingHeal;
	m_pendingHeal = 0;
	return amount;
}

void PlayerActor::Heal(int amount) {
	//【AL-6 13A2】Init()前・0以下なら何もしない
	if (m_data == nullptr || amount <= 0) {
		return;
	}

	//最大HPを超えない
	const int before = m_hp;
	m_hp += amount;
	if (m_hp > m_data->maxHP) {
		m_hp = m_data->maxHP;
	}
	ConsoleLogger::LogF("[PlayerActor] 回復しました（{} → {}、最大HP={}）", before, m_hp, m_data->maxHP);
}

void PlayerActor::Update(float deltaTime, std::vector<EnemyActor>& enemies, std::vector<StageGimmickData>& gimmicks, ProjectileManager& projectileManager) {
	//【AL-1 Act0】Init()前（元データを指していない）なら何もしない（念のための守り）
	if (m_data == nullptr) {
		return;
	}

	//【AL-1 Act0】最大HPの上限切り
	//Act17で最大HPを今のHPより下げた時のため。値をいじらなければ何も起きない
	//（共通ルール：途中で値が変わっても壊れない書き方）
	if (m_hp > m_data->maxHP) {
		m_hp = m_data->maxHP;
	}

	//【第16週-M2】depth移動の見た目の補間を1フレーム進める（レイヤー間移動の分岐より前）
	//Update() は局所ストップ中・全体ストップ中は呼ばれないので、ヒットストップで見た目の移動も自然に止まる
	if (m_depthVisualElapsedFrames < m_depthVisualTotalFrames) {
		m_depthVisualElapsedFrames++;
	}

	//【AL-5 11A2】レイヤー間移動中：部品・攻撃の経過・タイマーだけを進め、物理（重力・踏み込み・位置の積分）はしない（仕様書2-2）
	//先頭で分けて return するので、下の今までの処理には触らない
	if (m_layerTransition.IsMoving()) {
		//部品を1フレーム進める（開始したフレームには呼ばれない＝StageData の攻撃入力の位置で始め、次のフレームのここから進む）
		m_layerTransition.Advance();

		//このフレームで終わったら、速度0のまま通常に戻る（物理は次のフレームから）。到着の知らせを立てる
		const bool hasArrivedThisFrame = m_layerTransition.IsFinishedThisFrame();
		if (hasArrivedThisFrame) {
			m_velocity = { 0.0f, 0.0f, 0.0f };
			m_hasArrived = true;
		}

		//被弾後の無敵時間・クールダウンはいつも通り進める（アクション中の無敵とは互いに触らない）
		if (m_invincibleTimeRemaining > 0.0f) {
			m_invincibleTimeRemaining -= deltaTime;
		}
		m_smashCooldown.Tick(deltaTime);
		m_slideCooldown.Tick(deltaTime);

		//攻撃の経過を数える（11A1でチェイスの段が移動中から数える。スライド中は何も実行していないので何もしない）
		UpdateAttack(deltaTime, enemies, gimmicks, projectileManager);

		//スライドの到着の瞬間：移動中に押した先行入力のうち、後から押した方を実行する（仕様書3-5）
		//（通常攻撃・スマッシュはここで始め、スライドは「実行したい」知らせを立てて StageData に任せる）
		//※UpdateAttack() の後で始めるので、攻撃入力の位置で始めた時と同じく、始めたフレームは経過0のまま
		if (hasArrivedThisFrame && !IsAttacking() && m_bufferedAction != PlayerActionKind::None) {
			ExecuteBufferedAction(enemies, gimmicks, projectileManager);
		}
		return;
	}

	//ジャンプボタンを押し続けていて、なおかつ「まだ上昇中（速度がプラス）」の間だけ、
	//弱めた重力を使う（＝落下に転じた後は、離しても離さなくても通常重力に戻る。
	//これにより「頂点を過ぎたのに浮き続ける」不自然さを防ぐ）
	//【AL-1 Act0】重力・長押し中の重力は、毎フレーム元データから読む
	float gravity = m_data->gravity;
	if (m_isJumpHeld && m_velocity.y > 0.0f) {
		gravity = m_data->jumpHoldGravity;
	}

	//重力をy速度に加算する（Y軸「上」方向がプラスなので、減算することで下向きの力を表現する）
	m_velocity.y -= gravity * deltaTime;

	//【AL-1 14A2】攻撃中の踏み込みの速さを、横の速さに足す（位置を進める直前）
	//★UpdateAttack() の中で足してはいけない★
	//UpdateAttack() は位置を進めた後に呼ばれるため、そこで足しても、次のフレームの
	//MoveHorizontal()（攻撃中は横の速さを0にする）で消されて位置に効かない（図AL1-1）
	ApplyAttackStepIn(deltaTime);

	//決定した速度を座標に加算し、実際の位置を進める
	m_pos += m_velocity * deltaTime;

	//無敵時間の残りを、毎フレーム減らしていく
	if (m_invincibleTimeRemaining > 0.0f) {
		m_invincibleTimeRemaining -= deltaTime;
	}

	//【AL-3 10A1】スマッシュのクールダウンを進める（Update() の中なので、止まっている間は進まない）
	//★UpdateAttack() より前★（先行入力のスマッシュを実行する瞬間に、このフレームの残り時間で判断するため）
	m_smashCooldown.Tick(deltaTime);

	//【AL-5 11A2】スライドのクールダウンも進める
	m_slideCooldown.Tick(deltaTime);

	//攻撃コンボの進行（フレームカウント・キャンセルウィンドウ判定）を毎フレーム更新する
	//先行入力からの自動派生でもヒット判定が発生しうるため、enemiesをそのまま渡す
	UpdateAttack(deltaTime, enemies, gimmicks, projectileManager);
}

void PlayerActor::MoveHorizontal(float direction) {
	//【AL-1 Act0】Init()前（元データを指していない）なら何もしない（念のための守り）
	if (m_data == nullptr) {
		return;
	}

	//非ゼロの入力があれば向きを更新する（左右反転の基準になる）
	if (direction > 0.0f) {
		m_isFacingRight = true;
	}
	else if (direction < 0.0f) {
		m_isFacingRight = false;
	}

	//攻撃中は移動不可。速度を強制的に0にして抜ける
	if (IsAttacking()) {
		m_velocity.x = 0.0f;
		return;
	}

	//directionをそのまま速度に反映する（-1.0〜1.0の想定。呼ばれなければ0のまま止まる）
	//【AL-1 Act0】移動速度は元データから読む
	m_velocity.x = m_data->moveSpeed * direction;
}

void PlayerActor::Jump() {
	//【AL-1 Act0】Init()前（元データを指していない）なら何もしない（念のための守り）
	if (m_data == nullptr) {
		return;
	}

	//接地している時だけジャンプ可能にする（空中での連続ジャンプを防止するガード）
	if (!m_isGrounded) {
		return;
	}

	//【AL-6 13A2】必殺技の余韻中はジャンプしない（余韻はキャンセルできない。下の「攻撃中のジャンプで中断」も通さない）
	if (IsInOugiRecovery()) {
		return;
	}

	//攻撃中にジャンプが成立した場合、キャンセルウィンドウのルールとは無関係に
	//攻撃状態を強制的に中断してから、通常のジャンプ処理へ進む
	//【AL-1 Act0】8行の初期化を ResetAttackState() の呼び出しにまとめた（バッファ・多段/連射の回数・隕石の凍結値も含む）
	if (IsAttacking()) {
		ResetAttackState();
	}

	//y速度にジャンプ初速度を代入する（上方向がプラスなのでそのままプラス値を入れる）
	//【AL-1 Act0】ジャンプ初速は元データから読む
	m_velocity.y = m_data->jumpInitialVelocity;

	//ジャンプボタンが押されている状態として記録する（弱めた重力が適用されるようになる）
	m_isJumpHeld = true;

	//ジャンプした瞬間は空中に浮くため、接地フラグを一旦falseに戻す
	m_isGrounded = false;
}

void PlayerActor::ReleaseJump() {
	//ボタンを離した状態にする。次のUpdate()から通常の重力に戻る
	m_isJumpHeld = false;
}

bool PlayerActor::IsJumpHeld(void) const {
	return m_isJumpHeld;
}

void PlayerActor::SetJumpHeld(bool held) {
	m_isJumpHeld = held;
}

void PlayerActor::SetPhysicsMode(PlayerActor::PhysicsMode mode) {
	m_physicsMode = mode;
}

PlayerActor::PhysicsMode PlayerActor::GetPhysicsMode(void) const {
	return m_physicsMode;
}

Vector3 PlayerActor::GetPos(void) const {
	//現在座標をそのまま返す
	return m_pos;
}

Vector3 PlayerActor::GetVelocity(void) const {
	//現在速度をそのまま返す（デバッグ表示用）
	return m_velocity;
}

bool PlayerActor::IsGrounded(void) const {
	//現在の接地フラグを返す
	return m_isGrounded;
}

void PlayerActor::SetGrounded(bool grounded) {
	//外部（当たり判定処理）からの接地フラグ更新用
	m_isGrounded = grounded;
}

void PlayerActor::SetPos(Vector3 pos) {
	//外部（当たり判定処理）から座標を直接上書きするための関数
	m_pos = pos;
}

void PlayerActor::SetVelocity(Vector3 velocity) {
	//外部（当たり判定処理）から速度を直接上書きするための関数
	//壁や地面にぶつかった時、該当軸の速度を0にする用途で使う
	m_velocity = velocity;
}

Vector3 PlayerActor::GetSize(void) const {
	//【AL-1 Act0】Init()前（元データを指していない）なら、既定値（0）を返してログを出す
	//（参照先が空の状態で読まない。毎フレーム流れないよう、ログは最初の1回だけ）
	if (m_data == nullptr) {
		static bool s_hasLogged = false; //関数の中のstatic変数：プログラム中ずっと1つだけ残る
		if (!s_hasLogged) {
			ConsoleLogger::LogF("[PlayerActor] Init()前にGetSize()が呼ばれました。0を返します。");
			s_hasLogged = true;
		}
		return { 0.0f, 0.0f, 0.0f };
	}

	//当たり判定サイズを元データから読んで返す（Act17で変えるとその場で箱が変わる）
	return m_data->collisionSize;
}

//【AL-1 Act0】SetSize() は削除した（外から一度も呼ばれておらず、元データを読む形と矛盾するため）

LayerID PlayerActor::GetLayerID(void) const {
	//現在の所属レイヤーIDをそのまま返す
	return m_layerID;
}

void PlayerActor::SetLayerID(LayerID layerID) {
	//所属レイヤーIDを外部から設定できるようにする
	m_layerID = layerID;
}

void PlayerActor::AttackInput(std::vector<EnemyActor>& enemies, std::vector<StageGimmickData>& gimmicks, ProjectileManager& projectileManager) {
	//【AL-1 Act0】Init()前（元データを指していない）なら何もしない（念のための守り）
	if (m_data == nullptr) {
		return;
	}

	//【AL-3 10A1】仕様書4-7の表の「通常攻撃ボタン」の列

	//【AL-5 11A2】スライド中：先行入力として覚える（到着した瞬間に、後から押した方が出る。仕様書3-5）
	if (IsSliding()) {
		m_bufferedAction = PlayerActionKind::NormalAttack;
		return;
	}

	//【AL-6 13A2】必殺技の余韻中：先行入力として覚える（余韻の終わりに、後から押した方が出る。キャンセルはできない）
	if (IsInOugiRecovery()) {
		m_bufferedAction = PlayerActionKind::NormalAttack;
		return;
	}

	//何もしていない：1段目を始める（今まで通り）
	//【AL-1 Act17】中身を BeginStep() へ切り出した（P3の「この段を実行」と同じ処理を通すため。挙動は今と同じ）
	//【AL-3 10A1】BeginStep() は BeginAction() に広げた
	if (!IsAttacking())
	{
		BeginAction(PlayerActionKind::NormalAttack, 0, SmashDirection::Back, enemies, gimmicks, projectileManager);
		return;
	}

	//スマッシュ中・【AL-5 11A1】チェイス中（移動中は受付ウィンドウが開かないので、先行入力になる）
	if (m_executingKind == PlayerActionKind::Smash || m_executingKind == PlayerActionKind::Chase) {
		if (m_isCancelWindowOpen) {
			//受付ウィンドウ：通常攻撃の1段目へ派生（チェイスからもコンボの1段目から）
			BeginAction(PlayerActionKind::NormalAttack, 0, SmashDirection::Back, enemies, gimmicks, projectileManager);
		}
		else {
			//受付ウィンドウ外：先行入力として覚える（後から押した方が勝つので、種類を上書きする）
			m_bufferedAction = PlayerActionKind::NormalAttack;
		}
		return;
	}

	//通常攻撃中かつキャンセル受付ウィンドウが開いていれば、即座に次の段へ進む
	if (m_isCancelWindowOpen) {
		AdvanceToNextStep(enemies, gimmicks, projectileManager);
		return;
	}

	//最終段の間だけは先行入力を溜めない
	//（ループ継続は、最終段のウィンドウが実際に開いてからの入力のみ受け付ける）
	int stepCount = static_cast<int>(m_data->comboData.steps.size());
	bool isFinalStep = (m_currentComboStep == stepCount - 1);
	if (!isFinalStep) {
		//【AL-3 10A1】先行入力は「最後に押された種類」として覚える（後から押した方が勝つ）
		m_bufferedAction = PlayerActionKind::NormalAttack;
	}
}

bool PlayerActor::SmashInput(int reservedVertical, std::vector<EnemyActor>& enemies, std::vector<StageGimmickData>& gimmicks, ProjectileManager& projectileManager) {
	//Init()前（元データを指していない）なら何もしない
	if (m_data == nullptr) {
		return false;
	}

	//★クールダウン中のスマッシュボタンは何もしない（先行入力にもならない）★
	if (!m_smashCooldown.IsReady()) {
		return false;
	}

	//同じフレームに押された上下から、始める時の方向を決める（上＝奥、下＝手前、無ければ既定の奥）
	const SmashDirection startDirection = (reservedVertical < 0) ? SmashDirection::Front : SmashDirection::Back;

	//仕様書4-7の表の「スマッシュボタン」の列

	//【AL-5 11A2】スライド中：先行入力として覚える（到着した瞬間に、後から押した方が出る。上下は捨てる）
	if (IsSliding()) {
		m_bufferedAction = PlayerActionKind::Smash;
		return false;
	}

	//【AL-6 13A2】必殺技の余韻中：先行入力として覚える（余韻の終わりに、後から押した方が出る。上下は捨てる）
	if (IsInOugiRecovery()) {
		m_bufferedAction = PlayerActionKind::Smash;
		return false;
	}

	//何もしていない（空中可）：スマッシュを始める
	if (!IsAttacking()) {
		return BeginAction(PlayerActionKind::Smash, 0, startDirection, enemies, gimmicks, projectileManager);
	}

	//スマッシュ中：何もしない（受付ウィンドウでも、クールダウン中なので出せない）
	if (m_executingKind == PlayerActionKind::Smash) {
		return false;
	}

	//通常攻撃中・受付ウィンドウ：スマッシュへ派生
	if (m_isCancelWindowOpen) {
		return BeginAction(PlayerActionKind::Smash, 0, startDirection, enemies, gimmicks, projectileManager);
	}

	//通常攻撃中・受付ウィンドウ外：先行入力として覚える（後から押した方が勝つので、種類を上書きする）
	//※この時の上下は捨てる（方向は、受付が開いてスマッシュが始まってからの方向受付で選ぶ）
	m_bufferedAction = PlayerActionKind::Smash;
	return false;
}

bool PlayerActor::IsDirectionInputReserved(void) const {
	//スマッシュ実行中、かつ1回目の判定をまだ出していない間（専用の状態は持たない）
	return m_executingKind == PlayerActionKind::Smash && m_hitFiredCount == 0;
}

bool PlayerActor::CanExecuteSlideNow(void) const {
	//スライド中（レイヤー間移動中）は出せない（先行入力にする）
	if (IsInLayerTransition()) {
		return false;
	}

	//何もしていなければ出せる。何かを実行中なら、その段のキャンセル受付ウィンドウ中だけ出せる
	return !IsAttacking() || m_isCancelWindowOpen;
}

bool PlayerActor::TakeBufferedSlideRequest(void) {
	//取り出して消す
	const bool isReady = m_isBufferedSlideReady;
	m_isBufferedSlideReady = false;
	return isReady;
}

bool PlayerActor::CanStartSmash(void) const {
	//Init()済みで、クールダウンが明けていれば始められる
	return m_data != nullptr && m_smashCooldown.IsReady();
}

void PlayerActor::ExecuteBufferedAction(std::vector<EnemyActor>& enemies, std::vector<StageGimmickData>& gimmicks, ProjectileManager& projectileManager) {
	//取り出して消す（実行できなくても消す）
	const PlayerActionKind buffered = m_bufferedAction;
	m_bufferedAction = PlayerActionKind::None;

	switch (buffered) {
	case PlayerActionKind::NormalAttack:
		if (m_executingKind == PlayerActionKind::NormalAttack) {
			//通常攻撃中なら、次の段へ（今まで通り）
			AdvanceToNextStep(enemies, gimmicks, projectileManager);
		}
		else {
			//スマッシュ中・【AL-5 11A2】スライドの到着（何もしていない）なら、通常攻撃の1段目
			BeginAction(PlayerActionKind::NormalAttack, 0, SmashDirection::Back, enemies, gimmicks, projectileManager);
		}
		break;

	case PlayerActionKind::Slide:
		//【AL-5 11A2】スライド：置けるかを調べられるのは StageData なので、「実行したい」知らせを立てるだけ
		//（同じフレームの攻撃入力の位置で StageData が実行する。クールダウン中ならそこで捨てる）
		m_isBufferedSlideReady = true;
		break;

	case PlayerActionKind::Smash:
		//【AL-5 11A1】スマッシュボタン：その瞬間に飛んでいる敵（候補）がいればチェイス、いなければスマッシュ
		//候補を探せるのは敵の一覧を見る StageData なので、「実行したい」知らせを立てるだけ
		//（同じフレームの攻撃入力の位置で StageData が決める。スマッシュになった時、クールダウン中なら捨てる）
		m_isBufferedSmashButtonReady = true;
		break;

	case PlayerActionKind::Ougi:
		//【AL-6 13A2】必殺技：満タンかを確かめられるのはゲージを集める StageData なので、「実行したい」知らせを立てるだけ
		//（同じフレームの攻撃入力の位置で StageData が満タンを確かめ直し、満たなければ捨てる）
		m_isBufferedOugiReady = true;
		break;

	case PlayerActionKind::None:
	default:
		break;
	}
}

int PlayerActor::GetUsedCancelWindowStart(const ComboStepData& step) const {
	//スマッシュは「受付開始 ≧ 判定フレーム（多段は1回目の判定フレーム）」に補正する（判定が出るまで派生させない）
	if (m_executingKind == PlayerActionKind::Smash) {
		return (std::max)(step.cancelWindowStartFrame, ResolveHitStartFrame(step));
	}
	//【AL-5 11A1】チェイスは補正の関数の値（受付開始 ≧ 判定フレーム ≧ 移動フレーム数）
	if (m_executingKind == PlayerActionKind::Chase) {
		return GetChaseStepTiming(step).cancelWindowStartFrame;
	}
	return step.cancelWindowStartFrame;
}

int PlayerActor::GetUsedStepDuration(const ComboStepData& step) const {
	//【AL-5 11A1】チェイスは補正の関数の値（段の長さ ≧ 移動フレーム数）。それ以外は今まで通りそのまま
	if (m_executingKind == PlayerActionKind::Chase) {
		return GetChaseStepTiming(step).stepDurationFrames;
	}
	return step.stepDurationFrames;
}

ChaseStepTiming PlayerActor::GetChaseStepTiming(const ComboStepData& step) const {
	//実行中のチェイスの移動フレーム数（始めた時に決めた値）で補正する
	return ResolveChaseStepTiming(step, m_chaseTravelFrames);
}

bool PlayerActor::StartChase(const SlotPoint& arrival, int travelFrames, bool faceRight,
	std::vector<EnemyActor>& enemies, std::vector<StageGimmickData>& gimmicks, ProjectileManager& projectileManager) {
	//Init()前・レイヤー間移動中は始めない（移動中のボタンは先行入力になるので、普段はここまで来ない）
	if (m_data == nullptr || IsInLayerTransition()) {
		return false;
	}

	//移動フレーム数が0以下なら1に補正（ログは StartLayerTransition() が出す）。段の補正に使うので先に覚える
	const int usedTravelFrames = (travelFrames > 0) ? travelFrames : 1;

	//今の状態を覚えておく（始められなかった時に戻すため）
	const PlayerActionKind previousKind = m_executingKind;

	//実行中の種類＝チェイス、段＝チェイスの段、経過0で始める（今の段は通常のキャンセルと同じく終わる）
	//段を始めた瞬間の判定（TryFireStepHit）は、補正で判定フレーム ≧ 移動フレーム数 ≧ 1 なので、ここでは出ない
	m_chaseTravelFrames = usedTravelFrames;
	if (!BeginAction(PlayerActionKind::Chase, 0, SmashDirection::Back, enemies, gimmicks, projectileManager)) {
		m_chaseTravelFrames = 0;
		return false;
	}

	//レイヤー間移動を始める（判定上の位置・レイヤー・depthは、この瞬間に到着側へ切り替わる）
	if (!StartLayerTransition(arrival, travelFrames)) {
		//始められなかった：チェイスの段も打ち切る（何もしていない状態へ。前の段には戻らない）
		ResetAttackState();
		ConsoleLogger::LogF("[PlayerActor] チェイスを始められませんでした（前の種類={}）", static_cast<int>(previousKind));
		return false;
	}

	//到着した時に敵の方を向く（移動中は横移動が呼ばれないので、向きは変わらない）
	m_isFacingRight = faceRight;
	return true;
}

bool PlayerActor::TakeBufferedSmashButtonRequest(void) {
	//取り出して消す
	const bool isReady = m_isBufferedSmashButtonReady;
	m_isBufferedSmashButtonReady = false;
	return isReady;
}

bool PlayerActor::ExecuteBufferedSmash(std::vector<EnemyActor>& enemies, std::vector<StageGimmickData>& gimmicks, ProjectileManager& projectileManager) {
	//実行する瞬間に出せない状態（クールダウン中・今は出せない）なら捨てる。方向は既定の奥から始め、方向受付で選ぶ
	if (!CanStartSmash() || !CanStartChaseNow()) {
		return false;
	}
	return BeginAction(PlayerActionKind::Smash, 0, SmashDirection::Back, enemies, gimmicks, projectileManager);
}

bool PlayerActor::TryGetWorldHitboxPointsForChase(std::array<Vector2, 4>& outWorldPoints) const {
	//Init()前は求められない
	if (m_data == nullptr) {
		return false;
	}

	//攻撃中の判定と同じ関数で、今の位置・向きのワールド座標4点にする
	outWorldPoints = GetWorldHitboxPoints(m_data->chase.step);
	return true;
}

void PlayerActor::LogIfSmashCancelWindowNeedsClamp(const ComboStepData& step) const {
	//スマッシュの受付開始が判定フレームより前なら、判定フレームにしたことをログで知らせる（段を始めた時に1回）
	if (m_executingKind == PlayerActionKind::Smash && step.cancelWindowStartFrame < ResolveHitStartFrame(step)) {
		ConsoleLogger::LogF("[PlayerActor] スマッシュの受付開始（{}F）が判定フレーム（{}F）より前です。判定フレームから受け付けます。",
			step.cancelWindowStartFrame, ResolveHitStartFrame(step));
	}
}

bool PlayerActor::BeginAction(PlayerActionKind kind, int stepIndex, SmashDirection smashDirection,
	std::vector<EnemyActor>& enemies, std::vector<StageGimmickData>& gimmicks, ProjectileManager& projectileManager) {
	//Init()前・「何もしない」の種類なら始めない
	if (m_data == nullptr || kind == PlayerActionKind::None) {
		return false;
	}

	//【AL-5 11A2】レイヤー間移動中（スライド中）は始めない（消えている間に攻撃が出ないように）
	//（スライド中のボタンは AttackInput()・SmashInput() で先行入力にするので、普段はここまで来ない。P3などの念のための守り）
	//※チェイスは BeginAction() の後で移動を始めるので、ここには掛からない
	if (IsInLayerTransition()) {
		return false;
	}

	//通常攻撃は段番号が範囲外なら始めない（参照先が空の状態で読まない）。スマッシュの段番号は0
	if (kind == PlayerActionKind::NormalAttack) {
		int stepCount = static_cast<int>(m_data->comboData.steps.size());
		if (stepIndex < 0 || stepIndex >= stepCount) {
			ConsoleLogger::LogF("[PlayerActor] 範囲外の段から攻撃を始めようとしました（段番号={}、段の数={}）", stepIndex, stepCount);
			return false;
		}
	}
	else {
		stepIndex = 0;
	}

	//指定した種類・段の頭から始める
	//【AL-3 10A1】m_isAttacking = true を「種類」に置き換えた。判定を出した回数も0から。先行入力は消す
	m_executingKind = kind;
	m_currentComboStep = stepIndex;
	m_currentStepFrameCount = 0;
	m_isCancelWindowOpen = false;
	m_bufferedAction = PlayerActionKind::None;
	m_hitFiredCount = 0;

	//段のデータは種類と段番号から引く（上で範囲を確かめたので、ここではnullptrにならない）
	const ComboStepData* step = GetExecutingStep();
	if (step == nullptr) {
		ResetAttackState();
		return false;
	}

	//スマッシュ：方向を決め（判定を出す前に。判定フレーム0のスマッシュでも正しい方向で飛ぶように）、クールダウンを始める（出た時点で消費。空振りでも）
	if (kind == PlayerActionKind::Smash) {
		m_smashDirection = smashDirection;
		m_smashCooldown.Start(m_data->smash.cooldownSeconds);
		ConsoleLogger::LogF("[PlayerActor] スマッシュ開始（方向={}、クールダウン{}秒）",
			(smashDirection == SmashDirection::Back) ? "奥" : "手前", m_data->smash.cooldownSeconds);
	}

	if (kind == PlayerActionKind::Chase) {
		//【AL-5 11A1】チェイス：段のタイミングを補正したら、段を始めたこの時に1回だけログを出す（仕様書4-2）
		const ChaseStepTiming timing = GetChaseStepTiming(*step);
		if (timing.isClamped) {
			ConsoleLogger::LogF("[PlayerActor] チェイスの段を補正しました（移動{}F）：段の長さ{}→{}F・判定{}→{}F・受付開始{}→{}F",
				m_chaseTravelFrames, step->stepDurationFrames, timing.stepDurationFrames,
				step->hitStartFrame, timing.hitStartFrame, step->cancelWindowStartFrame, timing.cancelWindowStartFrame);
		}
	}
	else {
		//【AL-3 10A1】スマッシュの受付開始が判定フレームより前なら、段を始めたこの時に1回だけ補正のログを出す
		LogIfSmashCancelWindowNeedsClamp(*step);

		//【AL-1 14A2】段の長さが0以下なら、段を始めたこの時に1回だけ補正のログを出す
		LogIfStepDurationNeedsClamp(*step);
		//【AL-3 10A1】判定フレームが段の長さを超えていれば、段を始めたこの時に1回だけ補正のログを出す
		LogIfHitStartFrameNeedsClamp(*step);
	}

	//【AL-3 10A1】段を始めた瞬間（経過0のまま）に、判定を出せるなら出す（判定フレーム0なら今まで通りこの瞬間に出る）
	TryFireStepHit(enemies, gimmicks, projectileManager);
	return true;
}

void PlayerActor::LogIfStepDurationNeedsClamp(const ComboStepData& step) const {
	//段の長さが0以下なら、踏み込みの計算では1として扱う（0除算を防ぐ）。そのことをログで知らせる
	//（共通ルール：データの不正値は使う瞬間に補正してログ。ログはアクションを始めるたびに出る程度にし、毎フレーム流さない）
	if (step.stepDurationFrames <= 0) {
		ConsoleLogger::LogF("[PlayerActor] {}の段の長さが{}Fです。踏み込みの計算では1Fとして扱います。", GetExecutingLabel(), step.stepDurationFrames);
	}
}

void PlayerActor::LogIfHitStartFrameNeedsClamp(const ComboStepData& step) const {
	//判定フレームが段の長さを超えていたら、段の長さのフレームで出す（GetUsedHitStartFrame）。そのことをログで知らせる
	//負の値も0として扱う（Act17の登録は0以上なので、普通は起きない）
	if (step.hitStartFrame > step.stepDurationFrames || step.hitStartFrame < 0) {
		ConsoleLogger::LogF("[PlayerActor] {}の判定フレーム（{}F）が範囲外です（段の長さ{}F）。{}Fとして扱います。",
			GetExecutingLabel(), step.hitStartFrame, step.stepDurationFrames, GetUsedHitStartFrame(step));
	}
}

const ComboStepData* PlayerActor::GetExecutingStep(void) const {
	//Init()前（元データを指していない）なら引けない
	if (m_data == nullptr) {
		return nullptr;
	}

	switch (m_executingKind) {
	case PlayerActionKind::NormalAttack: {
		//通常攻撃：コンボの段（範囲外ならログを出してnullptr。参照先が空の状態で読まない）
		const int stepCount = static_cast<int>(m_data->comboData.steps.size());
		if (m_currentComboStep < 0 || m_currentComboStep >= stepCount) {
			ConsoleLogger::LogF("[PlayerActor] 実行中の段番号が範囲外です（段番号={}、段の数={}）", m_currentComboStep, stepCount);
			return nullptr;
		}
		return &m_data->comboData.steps[m_currentComboStep];
	}

	case PlayerActionKind::Smash:
		//スマッシュ：キャラのスマッシュの段（段番号は0）
		return &m_data->smash.step;

	case PlayerActionKind::Chase:
		//【AL-5 11A1】チェイス：キャラのチェイスの段（段番号は0）
		return &m_data->chase.step;

	case PlayerActionKind::Ougi:
		//【AL-6 13A2】必殺技（余韻）は段のデータを持たない（段を前提にした処理は、種類が必殺技の時は呼ばれない形にしてある）
		return nullptr;

	case PlayerActionKind::None:
	default:
		//何も実行していない
		return nullptr;
	}
}

std::string PlayerActor::GetExecutingLabel(void) const {
	//ログ用：「通常攻撃・2段目」「スマッシュ」の形
	switch (m_executingKind) {
	case PlayerActionKind::NormalAttack:
		return std::format("通常攻撃・{}段目", m_currentComboStep + 1);
	case PlayerActionKind::Smash:
		return "スマッシュ";
	case PlayerActionKind::Chase:
		return "チェイス"; //【AL-5 11A1】
	case PlayerActionKind::Ougi:
		return "必殺技の余韻"; //【AL-6 13A2】
	case PlayerActionKind::None:
	default:
		return "（実行なし）";
	}
}

int PlayerActor::GetUsedHitStartFrame(const ComboStepData& step) const {
	//0〜段の長さに収める（段の長さが負なら0）。ログは LogIfHitStartFrameNeedsClamp() が段を始めた時に1回だけ出す
	//補正の決まりは、窓のP1と共通の ResolveHitStartFrame()（ComboData.h）にある
	//【AL-5 11A1】チェイスは「判定 ≧ 移動フレーム数」にも補正する（ResolveChaseStepTiming()。窓と共通）
	if (m_executingKind == PlayerActionKind::Chase) {
		return GetChaseStepTiming(step).hitStartFrame;
	}
	return ResolveHitStartFrame(step);
}

int PlayerActor::GetStepHitLimit(const ComboStepData& step) const {
	switch (step.hitType) {
	case ComboHitType::MultiHit:
		//多段：回数（間隔が0以下なら、今まで通り1回目だけ）。回数が0以下でも1回目は出す（今と同じ）
		return (step.multiHitIntervalFrames > 0) ? (std::max)(step.multiHitCount, 1) : 1;

	case ComboHitType::ProjectileSpawn:
		//連続発射：発射数（間隔が0以下なら、今まで通り1発目だけ）。同時発射は1回で全弾を出すので1
		if (step.projectileSpawnData.firePattern == ProjectileFirePattern::Burst &&
			step.projectileSpawnData.burstIntervalFrames > 0) {
			return (std::max)(GetClampedShotCount(step.projectileSpawnData.shotCount), 1);
		}
		return 1;

	case ComboHitType::SingleMelee:
	case ComboHitType::AoE:
	default:
		//単発・範囲：1回
		return 1;
	}
}

int PlayerActor::GetStepHitInterval(const ComboStepData& step) const {
	switch (step.hitType) {
	case ComboHitType::MultiHit:
		return step.multiHitIntervalFrames;
	case ComboHitType::ProjectileSpawn:
		return step.projectileSpawnData.burstIntervalFrames;
	default:
		return 0;
	}
}

void PlayerActor::TryFireStepHit(std::vector<EnemyActor>& enemies, std::vector<StageGimmickData>& gimmicks, ProjectileManager& projectileManager) {
	//実行中の段のデータを引く（無ければ何もしない）
	const ComboStepData* step = GetExecutingStep();
	if (step == nullptr) {
		return;
	}

	//出す回数の上限に達していれば何もしない（「済んだか」の印）
	if (m_hitFiredCount >= GetStepHitLimit(*step)) {
		return;
	}

	//次に出す判定のフレーム＝判定フレーム＋出した回数×間隔（単発等は間隔0なので判定フレームそのもの）
	//Act17で途中に値を変えても「以上」で見るので、飛ばしも二重も起きない
	const int nextFireFrame = GetUsedHitStartFrame(*step) + m_hitFiredCount * GetStepHitInterval(*step);
	if (m_currentStepFrameCount < nextFireFrame) {
		return;
	}

	//n回目（0始まり）の判定を出し、回数を1増やす（1回の呼び出しで1回まで）
	//★連続発射の深さ広がりで「この発は撃たない」になっても、回数は1増やす（今と同じ）★
	const int fireIndex = m_hitFiredCount;
	m_hitFiredCount++;
	FireStepHitAt(*step, fireIndex, enemies, gimmicks, projectileManager);
}

void PlayerActor::ApplyAttackStepIn(float deltaTime) {
	//攻撃していなければ何もしない
	if (!IsAttacking()) {
		return;
	}

	//※レイヤー間移動中は足さない（【AL-5 11A2】移動中は Update() の先頭で return するので、ここまで来ない）

	//今の段データを毎フレーム元データから読む（Act17で途中に変えるとその場で変わる。合計距離はずれてよい）
	//【AL-3 10A1】種類と段番号から引く形にした
	const ComboStepData* stepPtr = GetExecutingStep();
	if (stepPtr == nullptr) {
		return;
	}
	const ComboStepData& step = *stepPtr;

	//使う段の長さ：0以下なら1として扱う（ログは段を始めた時に LogIfStepDurationNeedsClamp() が1回だけ出す）
	//【AL-5 11A1】チェイスは補正した段の長さ（移動中はここまで来ないので、到着後の残りの分だけ踏み込む）
	const int stepDuration = GetUsedStepDuration(step);
	const int usedDuration = (stepDuration <= 0) ? 1 : stepDuration;

	//経過フレーム数（このフレームで UpdateAttack() が数える前の値）が使う段の長さ以上なら、もう足さない
	//経過0〜(D−1)のちょうどD回足すので、段を振り切ると合計がぴったり踏み込み距離になる
	if (m_currentStepFrameCount >= usedDuration) {
		return;
	}

	//確認用：踏み込みのある段の、踏み込み開始時のX座標をログに出す（段の終了時のログと比べると、進んだ距離が分かる）
	//経過0のフレームだけ＝段を始めるたびに1回（毎フレームは出さない）
	if (m_currentStepFrameCount == 0 && step.attackMoveDistance != 0.0f) {
		ConsoleLogger::LogF("[DEBUG] 踏み込み開始（{}段目 X座標={} 踏み込み距離={}）", m_currentComboStep + 1, m_pos.x, step.attackMoveDistance);
	}

	//1フレームあたりの距離 ＝ 踏み込み距離 ÷ 使う段の長さ
	const float distancePerFrame = step.attackMoveDistance / static_cast<float>(usedDuration);

	//足す速さ（マス/秒）＝ 1フレームあたりの距離 ÷ deltaTime
	//（直後の m_pos += m_velocity * deltaTime で deltaTime を掛け戻すので、ちょうど1フレームあたりの距離だけ進む）
	float stepInSpeed = distancePerFrame / deltaTime;

	//向きは今の向きにいつも従う（攻撃中に振り向けば踏み込みも逆向き。判定・絵と揃う）
	if (!m_isFacingRight) {
		stepInSpeed = -stepInSpeed;
	}

	//上書きではなく「足す」
	//FreeBuild：直前の MoveHorizontal() が攻撃中は0にしているので、結果は上書きと同じ
	//Story（St2.5以降）：強制前進の速さに上乗せになる
	m_velocity.x += stepInSpeed;
}

bool PlayerActor::DebugStartAttackFromStep(int stepIndex, std::vector<EnemyActor>& enemies, std::vector<StageGimmickData>& gimmicks, ProjectileManager& projectileManager) {
	//Init()前・攻撃中は始めない（普通の入力で攻撃を「始める」時と同じ条件）
	if (m_data == nullptr || IsAttacking()) {
		return false;
	}

	//段番号が範囲外なら始めない（ログは BeginAction() と同じ文言をここでも出す）
	int stepCount = static_cast<int>(m_data->comboData.steps.size());
	if (stepIndex < 0 || stepIndex >= stepCount) {
		ConsoleLogger::LogF("[PlayerActor] P3：範囲外の段です（段番号={}、段の数={}）", stepIndex, stepCount);
		return false;
	}

	//普通の入力と同じ「始める」処理を通す
	return BeginAction(PlayerActionKind::NormalAttack, stepIndex, SmashDirection::Back, enemies, gimmicks, projectileManager);
}

void PlayerActor::UpdateAttack(float deltaTime, std::vector<EnemyActor>& enemies, std::vector<StageGimmickData>& gimmicks, ProjectileManager& projectileManager) {
	//攻撃していなければ何もしない
	if (!IsAttacking())
	{
		return;
	}

	//【AL-6 13A2】必殺技の余韻：残りを1減らし、0になったら種類を戻して、先行入力（全種類のうち後から押した方）を実行する
	//段の処理（経過・判定・受付）は通らない（段のデータを持たないため）
	if (m_executingKind == PlayerActionKind::Ougi) {
		m_ougiRecoveryFramesLeft--;
		if (m_ougiRecoveryFramesLeft <= 0) {
			m_ougiRecoveryFramesLeft = 0;
			m_executingKind = PlayerActionKind::None;
			ConsoleLogger::LogF("[PlayerActor] 必殺技の余韻が終わりました");

			//通常攻撃・スマッシュボタンはここで始め／知らせを立て、スライド・必殺技は「実行したい」知らせを立てて StageData に任せる
			if (m_bufferedAction != PlayerActionKind::None) {
				ExecuteBufferedAction(enemies, gimmicks, projectileManager);
			}
		}
		return;
	}

	//現在の段の経過フレーム数を進める（Updateが1回呼ばれる＝1フレームとして扱う）
	m_currentStepFrameCount++;

	//【AL-1 Act0】段データは元データから読む（Act17で途中に値を変えるとその場で効く）
	//【AL-3 10A1】種類と段番号から引く形にした（引けなければ、攻撃の状態を戻して終わる）
	const ComboStepData* currentStepPtr = GetExecutingStep();
	if (currentStepPtr == nullptr) {
		ResetAttackState();
		return;
	}
	const ComboStepData& currentStep = *currentStepPtr;

	//段のモーション時間を過ぎた場合は、ウィンドウ判定より先に終了処理を行う
	//（cancelWindowStartFrameをstepDurationFramesより大きくした段が、
	// 　終了直前の1フレームだけウィンドウが開いてしまう抜け道を防ぐため）
	//※「ちょうど一致」ではなく「超えたら」なので、途中で段の長さを経過より短くしても次のフレームで終わる
	//【AL-5 11A1】段の長さは「使う段の長さ」（チェイスは移動フレーム数以上に補正した値）
	if (m_currentStepFrameCount > GetUsedStepDuration(currentStep)) {
		//【AL-1 14A2】確認用：踏み込みのある段を振り切った時のX座標をログに出す（開始時のログと比べる）
		if (currentStep.attackMoveDistance != 0.0f) {
			ConsoleLogger::LogF("[DEBUG] 踏み込み終了（{}段目 X座標={}）", m_currentComboStep + 1, m_pos.x);
		}

		//【AL-5 11A2】段が終わって行動できるようになった瞬間：先行入力がスライドなら実行する（仕様書3-5）
		//（通常攻撃・スマッシュの先行入力は、今まで通り段の終了で消える）
		const bool isSlideBuffered = (m_bufferedAction == PlayerActionKind::Slide);
		//【AL-6 13A2】必殺技の先行入力も、受付ウィンドウが開いた瞬間か段の終了の早い方で実行する（スライドと同じ）
		const bool isOugiBuffered = (m_bufferedAction == PlayerActionKind::Ougi);

		//【AL-1 Act0】7行の初期化を ResetAttackState() の呼び出しにまとめた
		ResetAttackState();

		//攻撃の状態を戻した後で「実行したい」知らせを立てる（ResetAttackState() はこの知らせを消さない）
		if (isSlideBuffered) {
			m_isBufferedSlideReady = true;
		}
		if (isOugiBuffered) {
			m_isBufferedOugiReady = true;
		}
		return;
	}

	//攻撃モーション中。
	//【AL-3 10A1】多段・連続発射の判定ブロックを、TryFireStepHit() の呼び出し1つに置き換えた
	//経過を数えた後に「判定を出せるなら出す」（判定フレーム・2回目以降の判定は、ここで出る）
	//出した回数が「済んだか」の印になるので、段を始めた瞬間の呼び出しと合わせても二重には出ない
	TryFireStepHit(enemies, gimmicks, projectileManager);

	//キャンセル受付ウィンドウの範囲内かどうかを判定する
	//【AL-3 10A1】受付開始は「使う受付開始」（スマッシュは判定フレームより前にならないよう補正）
	m_isCancelWindowOpen =
		(m_currentStepFrameCount >= GetUsedCancelWindowStart(currentStep)) &&
		(m_currentStepFrameCount <= currentStep.cancelWindowEndFrame);

	//ウィンドウが開いたタイミングで、先行入力（バッファ）が溜まっていれば即座に消費して実行する
	//【AL-3 10A1】先行入力の種類で分ける（通常攻撃なら次の段、スマッシュならスマッシュ。中身は ExecuteBufferedAction()）
	if (m_isCancelWindowOpen && m_bufferedAction != PlayerActionKind::None)
	{
		ExecuteBufferedAction(enemies, gimmicks, projectileManager);
		return; //始めた側でフレームカウント等をリセット済みのためここで終了
	}
}

//【AL-3 10A1】旧 ExecuteHitCheck() と、UpdateAttack() の多段・連続発射の中身を1つにまとめた
//「何回目の判定か（fireIndex）」を受け取り、その1回分だけを出す（回数を数えるのは TryFireStepHit() の役目）
void PlayerActor::FireStepHitAt(const ComboStepData& step, int fireIndex, std::vector<EnemyActor>& enemies, std::vector<StageGimmickData>& gimmicks, ProjectileManager& projectileManager) {
	//判定タイプに応じて処理を分岐する
	//SingleMelee・AoEは、判定アルゴリズムが完全に共通のためExecuteQuadOverlapHitCheckへ委譲する
	std::array<Vector2, 4> worldPoints = GetWorldHitboxPoints(step);

	//出どころ：実行中のアクションの種類から決める（通常攻撃 → NormalAttack、スマッシュ → Smash）
	const AttackSource source = ToAttackSource(m_executingKind);

	//【AL-3 10A1】このヒットで隣のレイヤーへ吹っ飛ばすか（スマッシュだけ）
	//単発・範囲：当たったヒットで吹っ飛ばす。多段：最後の回（fireIndex＝上限−1）でだけ吹っ飛ばす
	//（弾は BuildProjectileSpawnParams() の中で、撃った弾を全て「吹っ飛ばすヒット」にする）
	const bool isLastHit = (step.hitType != ComboHitType::MultiHit) || (fireIndex == GetStepHitLimit(step) - 1);
	const bool isLaunchHit = (source == AttackSource::Smash) && isLastHit;

	switch (step.hitType)
	{
	case ComboHitType::SingleMelee:
		//単発近接判定：共通処理を、単発近接判定用のログ文言で呼び出す（fireIndexは0だけ）
		ExecuteQuadOverlapHitCheck(step, worldPoints, enemies, "単発近接判定", source, isLaunchHit);
		ExecuteGimmickHitCheck(step, worldPoints, gimmicks);
		break;
	case ComboHitType::AoE:
		//範囲攻撃(AoE)判定：処理は単発近接判定と完全に同一。ログ文言だけ変えて呼び出す（fireIndexは0だけ）
		ExecuteQuadOverlapHitCheck(step, worldPoints, enemies, "範囲攻撃(AoE)判定", source, isLaunchHit);
		ExecuteGimmickHitCheck(step, worldPoints, gimmicks);
		break;
	case ComboHitType::ProjectileSpawn:
	{
		//発射位置（自機座標＋オフセット、向き反転込み）をワールド座標へ変換する
		Vector3 spawnPos = GetWorldProjectileSpawnPos(step);

		//このステップのProjectile専用設定（第7週-Act3にて専用データへ移設済み）を、扱いやすいよう参照で受けておく
		const ProjectileSpawnData& spawnData = step.projectileSpawnData;

		if (spawnData.firePattern == ProjectileFirePattern::Simultaneous) {
			//同時発射：この1回（fireIndexは0だけ）で、shotCount分をまとめて生成する
			int clampedShotCount = GetClampedShotCount(spawnData.shotCount);

			//MeteorDropの場合、着弾基準点をループの前に1回だけ計算する（ローカル変数で完結。メンバーは使わない）
			float meteorLandingX = 0.0f;
			if (spawnData.moveType == ProjectileMoveType::MeteorDrop) {
				meteorLandingX = ComputeMeteorLandingX(spawnData.meteorLandingDistance);
			}

			for (int i = 0; i < clampedShotCount; ++i) {
				//配置ルールに応じて、この発射で使うDepthIDを決定する
				DepthID targetDepthID = m_depthID;
				if (spawnData.spawnLayout == ProjectileSpawnLayout::DepthSpread) {
					if (!TryGetDepthSpreadTargetDepthID(i, clampedShotCount, targetDepthID)) {
						continue;
					}
				}

				ProjectileManager::ProjectileSpawnParams spawnParams = BuildProjectileSpawnParams(step, targetDepthID, meteorLandingX, source);
				projectileManager.Spawn(spawnParams);
				ConsoleLogger::LogF("[DEBUG] Projectile生成 発生（発射位置=({}, {})）", spawnParams.origin.x, spawnParams.origin.y);
			}
		}
		else {
			//Burst：fireIndex発目（0始まり）を1発だけ生成する
			//【AL-3 10A1】1発目（段の開始時）と2発目以降（旧 UpdateAttack() の中）の処理を1つにまとめた
			DepthID targetDepthID = m_depthID;
			bool shouldSkipThisShot = false;
			int clampedShotCount = GetClampedShotCount(spawnData.shotCount);
			if (spawnData.spawnLayout == ProjectileSpawnLayout::DepthSpread) {
				//この発の番号（fireIndex）が、そのまま発射インデックスになる
				shouldSkipThisShot = !TryGetDepthSpreadTargetDepthID(fireIndex, clampedShotCount, targetDepthID);
			}

			//MeteorDropの場合、1発目（fireIndex=0）でだけ着弾基準点を計算し、メンバー変数へ凍結する（2発目以降が参照するため）
			if (fireIndex == 0 && spawnData.moveType == ProjectileMoveType::MeteorDrop) {
				m_frozenMeteorLandingX = ComputeMeteorLandingX(spawnData.meteorLandingDistance);
			}

			//境界超えで「この発は撃たない」になっても、回数は呼ぶ側（TryFireStepHit）で1つ進めてある（今と同じ）
			if (!shouldSkipThisShot) {
				ProjectileManager::ProjectileSpawnParams spawnParams = BuildProjectileSpawnParams(step, targetDepthID, m_frozenMeteorLandingX, source);
				projectileManager.Spawn(spawnParams);
				ConsoleLogger::LogF("[DEBUG] Projectile生成 発生（発射位置=({}, {})）", spawnParams.origin.x, spawnParams.origin.y);
			}
		}

		//デバッグ用に、発生したことをコンソールへ出力しておく
		ConsoleLogger::LogF("[DEBUG] Projectile生成 発生（発射位置=({}, {})）", spawnPos.x, spawnPos.y);
		break;
	}
	case ComboHitType::MultiHit:
		//多段ヒットの fireIndex 回目：既存の共通判定関数をそのまま流用する（今まで通り、ギミックには当てない）
		ExecuteQuadOverlapHitCheck(step, worldPoints, enemies, "多段ヒット判定", source, isLaunchHit);
		break;
	}
}

void PlayerActor::ExecuteQuadOverlapHitCheck(
	const ComboStepData& step,
	const std::array<Vector2, 4>& worldPoints,
	std::vector<EnemyActor>& enemies,
	const char* hitTypeLabelForLog,
	AttackSource source,
	bool isLaunchHit
) {


	//【AL-3】1体でも当たったか（当たったら、攻撃側＝プレイヤー自身にも局所ストップを要求する）
	bool hasHitAny = false;

	//敵リストを全走査し、条件を満たす敵に対して命中処理を行う
	for (EnemyActor& enemy : enemies) {

		//被弾できるかのゲート：被弾できない状態（撃破・退場など）の敵は、判定処理そのものをスキップする（すり抜け）
		//【AL-2 敵基盤1】撃破済みの確認（IsDefeated）を、出どころを渡して聞く形に置き換えた
		//【AL-3 10A1】出どころは引数で受け取る（通常攻撃・スマッシュ）
		if (!enemy.CanBeHitBy(source)) {
			continue;
		}

		//【第13週-M3】レイヤーゲートと奥行きレンジゲートを、専用関数へ置き換えた
		//従来は①レイヤー完全一致、②depthインデックスの範囲チェック、という
		//2段構えの条件をここに直接書いていたが、同じ判定が
		//プロジェクト内の8箇所に散らばっていたため、1本の関数へ集約した。
		//将来フリービルドモードで depth を連続モデル（B案）へ移行する際、
		//この関数の中身を差し替えるだけで済むようにするため（ピラー④）。
		//★非対称版を使う★
		//ComboStepData の depthRangeFront / depthRangeBack は段ごとに個別設定でき、
		//前後で非対称な範囲になりうるため（第5週-Act1で確定した仕様）
		if (!CanInteractInDepthRange(
			m_layerID, m_depthID,
			enemy.GetLayerID(), enemy.GetDepthID(),
			step.depthRangeFront, step.depthRangeBack)) {
			continue;
		}

		//③幾何判定：敵の被弾判定の矩形の一覧と、攻撃の4点四角形をSATで重ねる
		//【AL-2 敵基盤1】敵の位置・サイズを直接見ず、被弾判定の矩形の一覧（GetHurtboxes）を見る形にした
		//重なった矩形が複数あっても、追加の重みは最大の1つだけを数える
		int extraWeight = 0;
		if (enemy.FindHurtboxOverlap(worldPoints, extraWeight)) {
			//【AL-2 敵基盤1】ヒットの情報を作る（段のデータは当たった瞬間に読んでコピーする）
			HitInfo info = BuildHitInfoFromStep(step, source);
			//【AL-3 10A1】スマッシュの方向（当たった瞬間の値をコピー）と、このヒットで吹っ飛ばすか
			info.smashDirection = m_smashDirection;
			info.isLaunchHit = isLaunchHit;
			//向き：攻撃側の位置から見て、敵がいる側（敵のX ≧ 攻撃側のX なら右）。今までの撃破吹っ飛びと同じ
			info.directionX = (enemy.GetPos().x >= m_pos.x) ? 1.0f : -1.0f;
			//重み＝攻撃の重み＋重なった矩形の追加の重み
			info.weight += extraWeight;

			//命中が確定した敵に通知する（光る → 重み → 撃破 or ノックバック）
			//StartDefeatFly は直接呼ばない（カウンタが届いた時に、敵の中で呼ばれる）
			enemy.NotifyHit(info);
			hasHitAny = true;

			//命中ログ（対象の座標を出力し、どの敵に当たったか追えるようにする）
			//文言部分はhitTypeLabelForLogで出し分ける（単発近接判定/範囲攻撃(AoE)判定など）
			ConsoleLogger::LogF("[DEBUG] {} 命中（対象座標=({}, {})）", hitTypeLabelForLog, enemy.GetPos().x, enemy.GetPos().y);
		}
	}

	//【AL-3】近接は、攻撃側（プレイヤー自身）も止まる。1体でも当たったら、その段の長さを要求する
	//（何体に当たっても「大きい方」なので、止まる長さは足されない）
	if (hasHitAny) {
		RequestLocalHitStop(step.hitStopFrames);
	}

	//判定が発生したこと自体は、命中の有無にかかわらず今まで通りログを出す
	ConsoleLogger::LogF("[DEBUG] {} 発生 (先端目安=({}, {}))", hitTypeLabelForLog, worldPoints[1].x, worldPoints[1].y);
}

void PlayerActor::ExecuteGimmickHitCheck(
	const ComboStepData& step,
	const std::array<Vector2, 4>& worldPoints,
	std::vector<StageGimmickData>& gimmicks
) {
	//自機の現在の奥行きレイヤーをインデックス（int）に変換しておく
	int playerDepthIndex = static_cast<int>(m_depthID);
	int minDepthIndex = playerDepthIndex - step.depthRangeFront;
	int maxDepthIndex = playerDepthIndex + step.depthRangeBack;

	for (StageGimmickData& gimmick : gimmicks) {

		//破壊可能型以外は対象外（常時ダメージ型は殴っても壊れない仕様のため）
		if (gimmick.gimmickType != Gimmick_Destructible) {
			continue;
		}

		//既に壊れているものは対象外（重複破壊・重複ダメージの防止）
		if (gimmick.isDestroyed) {
			continue;
		}

		//【第13週-M3】レイヤーゲートと奥行きレンジゲートを、専用関数へ置き換えた
		//（敵への攻撃判定と同じ扱い。詳細はそちらのコメントを参照）
		if (!CanInteractInDepthRange(
			m_layerID, m_depthID,
			gimmick.layerID, gimmick.depthID,
			step.depthRangeFront, step.depthRangeBack)) {
			continue;
		}

		//③幾何判定：ギミックのAABBを4点四角形に変換し、SATで重なりを判定する
		TerrainAABB gimmickAABB = BuildGimmickAABB(gimmick);
		Vector2 gimmickCenter = MakeFloat2(gimmickAABB.pos.x, gimmickAABB.pos.y);
		Vector2 gimmickSize = MakeFloat2(gimmickAABB.size.x, gimmickAABB.size.y);
		std::array<Vector2, 4> gimmickQuad = HitboxCollision::MakeQuadFromAABB(gimmickCenter, gimmickSize);

		if (HitboxCollision::IsOverlapping_QuadVsQuad(worldPoints, gimmickQuad)) {

			//耐久値を減らし、尽きたら壊す
			//【弾で破壊可能型を壊す修正】中身を ApplyDamageToDestructible()（GimmickData.cpp）へ切り出し、弾と共通にした
			//（ダメージ量：0以上なら固定値、-1ならこの段のコンボ威力を使う。今までと同じ）
			ApplyDamageToDestructible(gimmick, step.damage);
		}
	}
}

std::array<Vector2, 4> PlayerActor::GetWorldHitboxPoints(const ComboStepData& step) const {
	std::array<Vector2, 4> result = step.hitboxPoints;

	//左向きの場合は、X成分を反転させる（右向き基準で作ったデータを鏡写しにする）
	if (!m_isFacingRight)
	{
		for (Vector2& point : result)
		{
			point.x = -point.x;
		}
	}

	//自機の現在座標分だけオフセットし、ワールド座標に変換する
	for (Vector2& point : result)
	{
		point = point + m_pos;
	}

	return result;
}

Vector3 PlayerActor::GetWorldProjectileSpawnPos(const ComboStepData& step) const {
	//まず段データが持つ発射位置オフセット（右向き基準）を取得する
	Vector2 offset = step.projectileSpawnData.projectileSpawnOffset;

	//左向きの場合は、X成分を反転させる（GetWorldHitboxPointsと同じ考え方）
	if (!m_isFacingRight)
	{
		offset.x = -offset.x;
	}

	//Vector2のオフセットをVector3へ変換する（z成分は0.0fで問題ない）
	Vector3 offset3D = MakeFloat3(offset.x, offset.y, 0.0f);

	//自機の現在座標分だけオフセットし、ワールド座標に変換する
	return m_pos + offset3D;
}

float PlayerActor::ComputeMeteorLandingX(float landingDistance) const {
	//プレイヤーの向いている方向に、指定距離ぶんだけ進んだX座標を返す
	//右向きなら+方向、左向きなら-方向へ距離を適用する
	return m_pos.x + (m_isFacingRight ? landingDistance : -landingDistance);
}

ProjectileManager::ProjectileSpawnParams PlayerActor::BuildProjectileSpawnParams(
	const ComboStepData& step, DepthID targetDepthID, float meteorLandingX, AttackSource source) const
{
	const ProjectileSpawnData& spawnData = step.projectileSpawnData;
	ProjectileManager::ProjectileSpawnParams params;

	if (spawnData.moveType == ProjectileMoveType::MeteorDrop) {
		//隕石：発生位置は「着弾基準点のX・カメラ表示範囲上端のY」、初速は真下固定
		float worldLeftX, worldRightX, worldTopY, worldBottomY;
		//【第16週-M2】プレイヤーのレイヤーで実際に映っている範囲（見下ろし角度も入る）を使う（見下ろしで画面の中に急に湧かないように）
		RootGameData::camera.GetViewableWorldRangeForLayer(GetLayerID(), worldLeftX, worldRightX, worldTopY, worldBottomY);
		float spawnY_abstract = worldTopY / GRID_CELL_SIZE; //ピクセル単位→抽象単位へ変換

		params.origin = MakeFloat3(meteorLandingX, spawnY_abstract, 0.0f);
		params.direction = Vector2{ 0.0f, -1.0f };
	}
	else {
		//既存の水平直進：従来のGetWorldProjectileSpawnPos()をそのまま使う
		params.origin = GetWorldProjectileSpawnPos(step);
		params.direction = m_isFacingRight ? Vector2{ 1.0f, 0.0f } : Vector2{ -1.0f, 0.0f };
	}

	//moveTypeに関係なく共通のフィールドは、ここでまとめて設定する
	params.moveType = spawnData.moveType;
	params.speed = spawnData.projectileSpeed;
	params.range = spawnData.projectileRange;
	params.pierce = step.pierce;
	params.damage = step.damage;
	params.layerID = m_layerID;
	params.depthID = targetDepthID;
	params.depthRangeFront = step.depthRangeFront;
	params.depthRangeBack = step.depthRangeBack;

	//【AL-2 敵基盤1】攻撃の情報の写し（重み・出どころ・ノックバック・撃破吹っ飛び）を、発射した瞬間に段のデータから作る
	//向きは入れない（当たった瞬間に、弾の進む向き等から入れる）
	//【AL-3 10A1】出どころは引数で受け取る（弾は撃った瞬間の出どころを持つ）
	params.hitTemplate = BuildHitInfoFromStep(step, source);
	//【AL-3 10A1】弾は撃つ瞬間のスマッシュの方向をコピーする。スマッシュの弾は、同時・連続とも全て「吹っ飛ばすヒット」
	params.hitTemplate.smashDirection = m_smashDirection;
	params.hitTemplate.isLaunchHit = (source == AttackSource::Smash);

	return params;
}

void PlayerActor::AdvanceToNextStep(std::vector<EnemyActor>& enemies, std::vector<StageGimmickData>& gimmicks, ProjectileManager& projectileManager) {
	//【AL-1 Act0】段の数は元データから読む
	int stepCount = static_cast<int>(m_data->comboData.steps.size());
	m_currentComboStep = (m_currentComboStep + 1) % stepCount;
	m_currentStepFrameCount = 0;
	m_isCancelWindowOpen = false;

	//【AL-3 10A1】判定を出した回数を0から数え直す（段を始めた時に0へ戻す）
	m_hitFiredCount = 0;

	//最終段に入った時点で、先行入力バッファは持ち越さない（念のためのクリア）
	if (m_currentComboStep == stepCount - 1)
	{
		m_bufferedAction = PlayerActionKind::None;
	}

	//段のデータは種類と段番号から引く（段番号は段の数で割った余りなので範囲内）
	const ComboStepData* step = GetExecutingStep();
	if (step == nullptr) {
		ResetAttackState();
		return;
	}

	//【AL-1 14A2】段の長さが0以下なら、段を始めたこの時に1回だけ補正のログを出す
	LogIfStepDurationNeedsClamp(*step);
	//【AL-3 10A1】判定フレームが段の長さを超えていれば、段を始めたこの時に1回だけ補正のログを出す
	LogIfHitStartFrameNeedsClamp(*step);

	//【AL-3 10A1】段を始めた瞬間（経過0のまま）に、判定を出せるなら出す
	TryFireStepHit(enemies, gimmicks, projectileManager);
}

bool PlayerActor::TryGetDepthSpreadTargetDepthID(int fireIndex, int shotCount, DepthID& outDepthID) const {
	//中心（発射数の真ん中）からのオフセットを求める
	//整数除算（切り捨て）により、偶数発のときは自動的に奥（Far）方向へ1つ多く寄る
	//例）shotCount=1→[0]　shotCount=2→[0,+1]　shotCount=3→[-1,0,+1]　shotCount=4→[-1,0,+1,+2]　shotCount=5→[-2,-1,0,+1,+2]
	int offset = fireIndex - (shotCount - 1) / 2;

	//自機の現在のDepthIDに、求めたオフセットを加える
	int targetIndex = static_cast<int>(m_depthID) + offset;

	//Depth_Near（最小値0）〜Depth_Far（最大値、LastDepthの1つ手前）の範囲を超える場合はスキップ対象とする
	if (targetIndex < static_cast<int>(DepthID::Depth_Near) || targetIndex > static_cast<int>(DepthID::LastDepth) - 1)
	{
		return false;
	}

	//【depth の凍結】使わない depth へ向かう弾は出さない（凍結中は真ん中の1発だけになる。全部を Middle に重ねると威力が数倍になるため）
	if (!IsDepthActive(static_cast<DepthID>(targetIndex))) {
		return false;
	}

	outDepthID = static_cast<DepthID>(targetIndex);
	return true;
}

int PlayerActor::GetClampedShotCount(int shotCount) const {
	//上限（MAX_PROJECTILE_SHOT_COUNT）を超える値が段データに設定されていても、ここで必ず丸める
	return (std::min)(shotCount, MAX_PROJECTILE_SHOT_COUNT);
}

bool PlayerActor::IsFacingRight(void) const {
	return m_isFacingRight;
}

bool PlayerActor::IsAttacking(void) const {
	//【AL-3 10A1】何かを実行中か（種類が None でないか）
	return m_executingKind != PlayerActionKind::None;
}

DepthID PlayerActor::GetDepthID(void) const {
	return m_depthID;
}

void PlayerActor::SetDepthID(DepthID depthID) {
	m_depthID = depthID;
}

//【第16週-M2】W/Sのdepth移動：判定は即座、見た目だけ補間する（仕様書9.2節）
void PlayerActor::StepDepthWithVisual(DepthID next) {
	//① 今の見た目のZ（補間の途中なら、途中の位置から続ける）
	const float currentVisualZ = SlotToWorldZ(m_layerID, m_depthID) + GetDepthVisualOffsetZ();

	//② 判定のdepthは即座に切り替える（攻撃判定・印は新しいdepthに即座に出る）
	SetDepthID(next);

	//③ 長さを押した瞬間に読む（負は0に補正。ログは1回だけ）
	int totalFrames = RootGameData::actionTuning.depthVisualFrames;
	if (totalFrames < 0) {
		static bool hasLoggedNegative = false;
		if (!hasLoggedNegative) {
			ConsoleLogger::LogF("[PlayerActor] depth移動の見た目の長さが負の値です（値={}）。0として扱います", totalFrames);
			hasLoggedNegative = true;
		}
		totalFrames = 0;
	}

	//④ 長さ0なら今まで通りの瞬間移動
	if (totalFrames == 0) {
		CancelDepthVisual();
		return;
	}

	//⑤ 補間を始める：ずれ ＝ 今の見た目のZ − 新しい判定のZ
	m_depthVisualStartOffsetZ = currentVisualZ - SlotToWorldZ(m_layerID, next);
	m_depthVisualTotalFrames = totalFrames;
	m_depthVisualElapsedFrames = 0;
}

//【第16週-M2】今の「見た目のZ − 判定のZ」（仕様書9.3節）
float PlayerActor::GetDepthVisualOffsetZ(void) const {
	//補間していなければ0
	if (m_depthVisualTotalFrames <= 0 || m_depthVisualElapsedFrames >= m_depthVisualTotalFrames) {
		return 0.0f;
	}

	//スムーズステップで、始めのずれから0へ寄せる（始めと終わりがゆっくり）
	const float t = static_cast<float>(m_depthVisualElapsedFrames) / static_cast<float>(m_depthVisualTotalFrames);
	const float smooth = t * t * (3.0f - 2.0f * t);
	return m_depthVisualStartOffsetZ * (1.0f - smooth);
}

//【第16週-M2】depth移動の見た目の補間を打ち切る
void PlayerActor::CancelDepthVisual(void) {
	m_depthVisualStartOffsetZ = 0.0f;
	m_depthVisualElapsedFrames = m_depthVisualTotalFrames;
}

bool PlayerActor::TryGetCurrentAttackDebugHitbox(std::array<Vector2, 4>& outWorldPoints, int& outStepIndex) const {
	//攻撃していなければ取得できない
	//【AL-1 Act0】Init()前（元データを指していない）も取得できない扱いにする
	if (!IsAttacking() || m_data == nullptr)
	{
		return false;
	}

	//【AL-3 10A1】その段の判定を1回も出していない間は描かない（判定フレームより前は、判定がまだ無い）
	if (m_hitFiredCount == 0) {
		return false;
	}

	//段のデータは種類と段番号から引く
	const ComboStepData* step = GetExecutingStep();
	if (step == nullptr) {
		return false;
	}

	outStepIndex = m_currentComboStep;
	outWorldPoints = GetWorldHitboxPoints(*step);
	return true;
}

int PlayerActor::GetCurrentComboStep(void) const {
	//攻撃していなければ -1（番兵値）
	//【AL-3 10A1】通常攻撃の段番号だけを返す（スマッシュ中は -1。窓は「通常攻撃の何段目か」として使うため）
	return (m_executingKind == PlayerActionKind::NormalAttack) ? m_currentComboStep : -1;
}

int PlayerActor::GetCurrentStepFrameCount(void) const {
	//攻撃していなければ0
	return IsAttacking() ? m_currentStepFrameCount : 0;
}

bool PlayerActor::TryGetWorldHitboxPointsForStep(int stepIndex, std::array<Vector2, 4>& outWorldPoints) const {
	//Init()前は求められない
	if (m_data == nullptr) {
		return false;
	}

	//段番号が範囲外なら求められない
	int stepCount = static_cast<int>(m_data->comboData.steps.size());
	if (stepIndex < 0 || stepIndex >= stepCount) {
		return false;
	}

	//攻撃中の判定と同じ関数で、今の位置・向きのワールド座標4点にする
	outWorldPoints = GetWorldHitboxPoints(m_data->comboData.steps[stepIndex]);
	return true;
}

bool PlayerActor::TryGetWorldHitboxPointsForSmash(std::array<Vector2, 4>& outWorldPoints) const {
	//Init()前は求められない
	if (m_data == nullptr) {
		return false;
	}

	//攻撃中の判定と同じ関数で、今の位置・向きのワールド座標4点にする
	outWorldPoints = GetWorldHitboxPoints(m_data->smash.step);
	return true;
}

bool PlayerActor::DebugStartSmash(std::vector<EnemyActor>& enemies, std::vector<StageGimmickData>& gimmicks, ProjectileManager& projectileManager) {
	//普通の入力でスマッシュを「始める」時と同じ条件（何もしていない・クールダウンが明けている）
	if (IsAttacking() || !CanStartSmash()) {
		return false;
	}

	//普通の入力と同じ「始める」処理を通す（方向は既定の奥）
	return BeginAction(PlayerActionKind::Smash, 0, SmashDirection::Back, enemies, gimmicks, projectileManager);
}

int PlayerActor::GetHP(void) const {
	return m_hp;
}

int PlayerActor::GetMaxHP(void) const {
	//【AL-1 Act0】Init()前（元データを指していない）なら、既定値（0）を返してログを出す
	//（参照先が空の状態で読まない。毎フレーム流れないよう、ログは最初の1回だけ）
	if (m_data == nullptr) {
		static bool s_hasLogged = false; //関数の中のstatic変数：プログラム中ずっと1つだけ残る
		if (!s_hasLogged) {
			ConsoleLogger::LogF("[PlayerActor] Init()前にGetMaxHP()が呼ばれました。0を返します。");
			s_hasLogged = true;
		}
		return 0;
	}

	//最大HPを元データから読んで返す
	return m_data->maxHP;
}

bool PlayerActor::IsInvincible(void) const {
	//【AL-5 11A2】被弾後の無敵（タイマー）または アクション中の無敵（レイヤー間移動中）
	return IsPostHitInvincible() || IsActionInvincible();
}

bool PlayerActor::IsPostHitInvincible(void) const {
	//被弾後の無敵時間の残りがあるか（旧 IsInvincible() の中身）
	return m_invincibleTimeRemaining > 0.0f;
}

bool PlayerActor::StartLayerTransition(const SlotPoint& arrival, int travelFrames) {
	//移動フレーム数が0以下なら1に補正してログ（データの不正値は使う瞬間に補正）
	if (travelFrames <= 0) {
		ConsoleLogger::LogF("[PlayerActor] レイヤー間移動のフレーム数が{}Fです。1Fとして扱います", travelFrames);
		travelFrames = 1;
	}

	//【第16週-M2】depth移動の見た目の補間を打ち切る（レイヤー間移動の見た目が優先。移動中のプレイヤーは描かれない）
	CancelDepthVisual();

	//出発＝今の判定上の位置・レイヤー・depth
	SlotPoint departure;
	departure.pos = MakeFloat2(m_pos.x, m_pos.y);
	departure.layer = m_layerID;
	departure.depth = m_depthID;

	//部品を開始する（弧の高さ0＝直線）。失敗したら（レイヤー差が2以上など）今の状態を変えない
	if (!m_layerTransition.Start(departure, arrival, travelFrames, 0.0f)) {
		ConsoleLogger::LogF("[PlayerActor] レイヤー間移動を始められませんでした");
		return false;
	}

	//判定上の位置・レイヤー・depthを、この瞬間に到着側へ切り替える（Zは抽象単位の0のまま触らない）
	m_pos.x = arrival.pos.x;
	m_pos.y = arrival.pos.y;
	m_layerID = arrival.layer;
	m_depthID = arrival.depth;

	//速度を0にし、ジャンプの押しっぱなしを解除する（到着後に、出発前の勢い・弱い重力を持ち越さない）
	m_velocity = { 0.0f, 0.0f, 0.0f };
	m_isJumpHeld = false;

	//前の到着の知らせが残っていれば消す（新しい移動を始めたので）
	m_hasArrived = false;
	return true;
}

Vector3 PlayerActor::GetVisualPos(void) const {
	//移動していなければ、判定上の位置そのもの
	if (!m_layerTransition.IsMoving()) {
		return m_pos;
	}

	//移動中は、部品の見た目上の位置のXY（マス）。Zは判定上の位置のZ（抽象単位）のまま
	const Vector3 visualPos = m_layerTransition.GetVisualPos();
	return MakeFloat3(visualPos.x, visualPos.y, m_pos.z);
}

bool PlayerActor::TakeArrival(void) {
	//取り出して消す
	const bool hasArrived = m_hasArrived;
	m_hasArrived = false;
	return hasArrived;
}

bool PlayerActor::IsDead(void) const {
	return m_hp <= 0;
}

void PlayerActor::TakeDamage(float damage) {
	//無敵時間中は、呼ばれても何もしない（呼び出し側でも判定するが、念のため二重にガードしておく）
	if (IsInvincible()) {
		return;
	}

	//HPを減らし、0未満にはしない
	m_hp -= static_cast<int>(damage);
	if (m_hp < 0) {
		m_hp = 0;
	}

	//被弾した瞬間から、無敵時間をカウント開始する
	//【AL-1 Act0】無敵時間は共通値から、被弾した瞬間にコピーする（発生した瞬間の値）
	m_invincibleTimeRemaining = RootGameData::actionTuning.invincibleDurationSeconds;

	ConsoleLogger::LogF("[PlayerActor] 被弾しました（残りHP={}）", m_hp);
}

void PlayerActor::RequestLocalHitStop(int frames) {
	//今の残りと要求の「大きい方」にする（足さない）。0以下の要求は何も変えない
	m_localHitStopFrames = (std::max)(m_localHitStopFrames, frames);
}

bool PlayerActor::ConsumeLocalHitStopFrame(void) {
	//残りがあれば1減らして「このフレームは止まる」
	if (m_localHitStopFrames > 0) {
		m_localHitStopFrames--;
		return true;
	}
	return false;
}
