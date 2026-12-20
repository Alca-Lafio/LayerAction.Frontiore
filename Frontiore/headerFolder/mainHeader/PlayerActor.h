#pragma once
#include "../System/Vector.h" //Vector3を使うために必要
#include "../System/Collision.h" //LayerIDを使うために必要
#include "ComboData.h" //ComboHitType, ComboStepData, ComboDataを使うために必要
#include "ProjectileManager.h" //ProjectileManager::ProjectileSpawnParamsを戻り値の型として使うために必要

#include <vector>       //std::vectorを使うために必要
#include "EnemyActor.h" //EnemyActorを使うために必要（LaunchData.h の SmashDirection もここから来る）
#include "ActionCooldown.h" //【AL-3 10A1】スマッシュのクールダウンを持つために必要
#include "LayerTransition.h" //【AL-5 11A2】プレイヤーのレイヤー間移動の部品（LayerTransition・SlotPoint）を持つために必要
#include "OugiGauge.h"       //【AL-6 13A1】必殺技のゲージを持つために必要（中身が float だけなので軽い）

//ProjectileManagerは参照(&)としてしか使わないため、フルインクルードせず前方宣言のみ行う
//（フルインクルードすると、ProjectileManager.h→cls_Object.h→Renderer.h経由でWindows.hが
//　巻き込まれ、min/maxマクロがTerrainCollider.cpp側のstd::min/std::maxを壊してしまうため）
class ProjectileManager;

struct StageGimmickData; //前方宣言（参照渡しのみのため、フルインクルードしない）

//CharacterPlayableDataは参照(&)としてしか使わないため、フルインクルードせず前方宣言のみ行う
//（フルインクルードすると、CharacterPlayableData.h→Character.h→cls_Object.h→Renderer.h経由で
//　Windows.hが巻き込まれ、min/maxマクロがTerrainCollider.cpp側のstd::min/std::maxを壊してしまうため。
//　ProjectileManagerと全く同じ理由・同じ対策）
struct CharacterPlayableData;

#include <string>  //【AL-3 10A1】std::string（ログ用のアクション名）を使うために必要
#include "PlayerActionKind.h" //【AL-3 10A1】実行中のアクションの種類（PlayerActionKind）を使うために必要

//プレイヤーの物理挙動（座標・速度・重力・ジャンプ）だけを担当するクラス
//Characterクラス（表情・演出用）とは責務を分離し、こちらは一切表示処理を持たない
class PlayerActor
{
public:
	//物理モード。ステージによって「一定速度」「重力加速度」を切り替えられるようにしておく
	//（将来、無重力の宇宙ステージ等を作る際は、ここに新しいモードを追加していく想定）
	enum class PhysicsMode
	{
		GravityAccel, //重力加速度モード（デフォルト）：マリオ風の放物線ジャンプ
	};

	//物理モードを設定する（ステージ読み込み時に、ステージごとの設定を反映する想定）
	void SetPhysicsMode(PhysicsMode mode);

	//現在の物理モードを取得（デバッグ表示用）
	PhysicsMode GetPhysicsMode(void) const;

	//初期化処理。開始座標と、キャラごとのパラメータ一式を受け取る
	//【AL-6 13A1】★順番を固定★：①キャラデータの反映（m_data = &data）→ ②ResetForRespawn(startPos) → ③ゲージを0
	//やり直し・エディタへ戻る・シーン切替（StageData::Load(Full)・Reset()）で呼ばれる
	void Init(Vector3 startPos, const CharacterPlayableData& data);

	//【AL-6 13A1】1回の命に属する状態を全て戻す（死亡・落下の復活で呼ぶ。Init() の②でも呼ぶ）
	//位置・速度・接地・ジャンプ・レイヤー・depth・HP（最大HP）・被弾後の無敵・攻撃の状態（ResetAttackState()）・
	//局所ストップ・スマッシュとスライドのクールダウン・レイヤー移動の部品・先行入力の知らせ
	//キャラデータ・ゲージ（ステージごと）は触らない。Init()前（キャラデータが無い）ならログを出して何もしない
	//★命ごとに戻す状態を足したら、ここに足すこと★
	void ResetForRespawn(Vector3 startPos);

	//【AL-6 13A1】キャラデータだけを付け替える（デバッグのキャラ切替 F6。仕様書2-6）
	//破棄：実行中のアクション・先行入力・方向受付（ResetAttackState()）・レイヤー移動の部品（Clear()）・先行入力の知らせ
	//保持：位置・レイヤー・depth・速度・クールダウン・局所ストップ・ゲージ（同じ命の続き）
	//HPは今のHPのまま、新しい最大HPで上限だけ切る。★ResetForRespawn() は呼ばない★
	void SwitchCharacterData(const CharacterPlayableData& data);

	//毎フレーム呼び出す更新処理
	//deltaTimeには、FPSクラスのGetFixedDeltaTime()（固定1/60秒）を渡す想定
	//※可変のGetDeltaTimeSeconds()を渡すと、PC性能によって重力・ジャンプの結果が変わってしまうため注意
	//enemiesには、当たり判定の対象となる敵リストを渡す（先行入力からの自動派生でも判定を発生させるため）
	//projectileManagerには、Projectile生成タイプの段から弾を生成するために必要な参照を渡す
	void Update(float deltaTime, std::vector<EnemyActor>& enemies, std::vector<StageGimmickData>& gimmicks, ProjectileManager& projectileManager);

	//横移動を指示する関数。direction：-1.0=左、0.0=停止、1.0=右（斜め入力等は考慮せずシンプルに）
	//毎フレーム呼び出す想定（呼ばなければ横速度は0のまま）
	void MoveHorizontal(float direction);

	//ジャンプボタンを押した瞬間に呼び出す関数
	void Jump();

	//ジャンプボタンを離した瞬間に呼び出す関数
	//押している間だけ弱めていた重力を、通常の重力に戻す
	void ReleaseJump();

	//現在、ジャンプボタンを押し続けている状態かどうかを取得（デバッグ表示用）
	bool IsJumpHeld(void) const;

	//外部（当たり判定処理側）から、ジャンプ保持状態を強制的に解除するための関数
	//天井にぶつかった時、TerrainColliderから呼ばれる想定
	void SetJumpHeld(bool held);

	//現在座標を取得（抽象単位。1.0 = グリッド1マス分）
	Vector3 GetPos(void) const;

	//現在速度を取得（デバッグ表示・演出用）
	Vector3 GetVelocity(void) const;

	//接地しているかどうかを取得
	bool IsGrounded(void) const;

	//外部（当たり判定処理側）から接地フラグをセットするための関数
	void SetGrounded(bool grounded);

	//現在座標を直接上書きする（当たり判定補正用。TerrainColliderから呼ばれる想定）
	void SetPos(Vector3 pos);

	//現在速度を直接上書きする（当たり判定補正用。TerrainColliderから呼ばれる想定）
	void SetVelocity(Vector3 velocity);

	//当たり判定サイズを取得（抽象単位。1.0 = グリッド1マス分）
	//【AL-1 Act0】元データ（m_data->collisionSize）を毎回読む。Init()前ならログを出して0を返す
	Vector3 GetSize(void) const;

	//【AL-1 Act0】SetSize() は削除した（外から一度も呼ばれておらず、元データを読む形と矛盾するため）

	//所属レイヤーIDを取得
	LayerID GetLayerID(void) const;

	//所属レイヤーIDを設定する
	void SetLayerID(LayerID layerID);

	//攻撃ボタンが押された時に呼び出す関数
	//未攻撃なら1段目を開始、キャンセルウィンドウ中なら次の段へ進行、それ以外は無視
	//接地・空中を問わず常に受け付ける
	//enemiesには、当たり判定の対象となる敵リストを渡す
	//projectileManagerには、Projectile生成タイプの段から弾を生成するために必要な参照を渡す
	void AttackInput(std::vector<EnemyActor>& enemies, std::vector<StageGimmickData>& gimmicks, ProjectileManager& projectileManager);

	//【AL-3 10A1】スマッシュボタンが押された時に呼び出す関数（仕様書4-7の表）
	//何もしていない：スマッシュを始める（クールダウン中は何もしない）
	//通常攻撃中・受付ウィンドウ：スマッシュへ派生／受付ウィンドウ外：先行入力として覚える
	//スマッシュ中：何もしない。★クールダウン中は何もしない（先行入力にもならない）★
	//reservedVertical：同じフレームに押された上下（+1：上＝奥、−1：下＝手前、0：なし）。スマッシュを始めた時の方向に使う
	//スマッシュがこの呼び出しで始まったらtrue（先行入力として覚えただけ・何も起きなかった時はfalse）
	bool SmashInput(int reservedVertical, std::vector<EnemyActor>& enemies, std::vector<StageGimmickData>& gimmicks, ProjectileManager& projectileManager);

	//【AL-3 10A1】スマッシュの方向受付中か（スマッシュ実行中、かつ1回目の判定をまだ出していない）
	//専用の状態は持たず、今の状態から導く。受付中は、上下をdepth移動に使わず方向にする（StageData が見る）
	//【AL-5 11A2】スライドの方向の受付（スライドボタンを押している間）は、入力を見る StageData の側でこれとORする（StageData::FixedUpdate() の上下の扱い）
	bool IsDirectionInputReserved(void) const;

	//【AL-3 10A1】スマッシュの方向を設定する（方向受付中に上下が押された時）
	void SetSmashDirection(SmashDirection direction) { m_smashDirection = direction; }

	//【AL-3 10A1】今のスマッシュの方向（方向受付中の印の描画用）
	SmashDirection GetSmashDirection(void) const { return m_smashDirection; }

	//【AL-3 10A1】実行中のアクションの種類（パラメータ調整の窓の表示用）
	PlayerActionKind GetExecutingKind(void) const { return m_executingKind; }

	//【AL-3 10A1】スマッシュのクールダウンの残り時間の割合（1＝始めたばかり、0＝使える）・残り秒（表示用）
	float GetSmashCooldownRatio(void) const { return m_smashCooldown.GetRemainingRatio(); }
	float GetSmashCooldownRemainingSeconds(void) const { return m_smashCooldown.GetRemainingSeconds(); }

	//現在の向きを取得（true=右向き）
	bool IsFacingRight(void) const;

	//現在攻撃中かどうかを取得（デバッグ表示用）
	//【AL-3 10A1】「何かを実行中か」（実行中のアクションの種類が None でないか）を返す
	bool IsAttacking(void) const;

	//現在の奥行きレイヤーを取得
	DepthID GetDepthID(void) const;

	//奥行きレイヤーを外部から設定できるようにする（第12週の奥行き移動システム用）
	void SetDepthID(DepthID depthID);

	//【第16週-M2】W/Sのdepth移動：判定のdepthは即座に切り替え、見た目だけを数フレームかけて滑らかに移す（図16-22）
	//長さは ActionTuning::depthVisualFrames を押した瞬間に読む（負は0に補正してログ1回。0なら今まで通りの瞬間移動）
	//補間の途中でもう一度押しても、「今の見た目のZ」から始めるので途切れずに続く
	//★スライドの取り消し（直前のdepth移動を戻す）では使わない★（そちらは SetDepthID() のまま）
	void StepDepthWithVisual(DepthID next);

	//【第16週-M2】今の「見た目のZ − 判定のZ」（ピクセル）。補間していない時は0
	//PlayableCharacter::Draw() が、プレイヤーの描画Zに足す
	float GetDepthVisualOffsetZ(void) const;

	//現在攻撃中のワールド座標4点と段インデックスを取得する（デバッグ描画用）
	//攻撃していない場合はfalseを返し、outWorldPoints/outStepIndexは変更しない
	bool TryGetCurrentAttackDebugHitbox(std::array<Vector2, 4>& outWorldPoints, int& outStepIndex) const;

	//【AL-1 Act17】今の段番号を取得する（攻撃していなければ -1）。パラメータ調整の窓の「実行中」の表示用
	int GetCurrentComboStep(void) const;

	//【AL-1 Act17】今の段の経過フレーム数を取得する（攻撃していなければ0）。パラメータ調整の窓の表示用
	int GetCurrentStepFrameCount(void) const;

	//【AL-1 Act17 P3】指定した段から通常攻撃を始める（パラメータ調整の窓の「この段を実行」用）
	//出せる条件は、普通の入力で攻撃を「始める」時と同じ（攻撃していない時だけ）
	//攻撃中・Init()前・段番号が範囲外ならfalse（範囲外はログ）。始めたらtrue
	//中では普通の入力と同じ BeginStep() を通す（P3で見た動き＝本番の動き）
	bool DebugStartAttackFromStep(int stepIndex, std::vector<EnemyActor>& enemies, std::vector<StageGimmickData>& gimmicks, ProjectileManager& projectileManager);

	//【AL-1 Act17 P4】指定した段の判定のワールド座標4点を、今の位置・向きで求める（攻撃していなくても求められる）
	//Init()前・段番号が範囲外ならfalseを返し、outWorldPointsは変更しない
	bool TryGetWorldHitboxPointsForStep(int stepIndex, std::array<Vector2, 4>& outWorldPoints) const;

	//【AL-3 10A1 P4】スマッシュの段の判定のワールド座標4点を、今の位置・向きで求める（Init()前ならfalse）
	bool TryGetWorldHitboxPointsForSmash(std::array<Vector2, 4>& outWorldPoints) const;

	//【AL-3 10A1 P3】スマッシュを始める（パラメータ調整の窓の「この技を実行」用）
	//出せる条件は普通の入力でスマッシュを「始める」時と同じ（何もしていない・クールダウンが明けている）。始めたらtrue
	//方向は既定の奥（方向受付中に上下で変えられる）
	bool DebugStartSmash(std::vector<EnemyActor>& enemies, std::vector<StageGimmickData>& gimmicks, ProjectileManager& projectileManager);

	//【AL-3 10A1】開発用：スマッシュのクールダウンを0にする
	void DebugResetSmashCooldown(void) { m_smashCooldown.Clear(); }

	//現在のHPを取得する
	int GetHP(void) const;

	//最大HPを取得する
	//【AL-1 Act0】元データ（m_data->maxHP）を毎回読む。Init()前ならログを出して0を返す
	int GetMaxHP(void) const;

	//現在、無敵かどうかを取得する
	//【AL-5 11A2】被弾後の無敵（タイマー）または アクション中の無敵（レイヤー間移動中）のOR。2つは互いに触らない
	bool IsInvincible(void) const;

	//【AL-5 11A2】被弾後の無敵時間中か（被弾した瞬間に始まるタイマー。旧 IsInvincible() の中身）
	bool IsPostHitInvincible(void) const;

	//【AL-5 11A2】アクション中の無敵か（今は「レイヤー間移動中」だけ。専用のタイマー・boolは持たず、状態から導く）
	//【AL-6 13A2】「必殺技の余韻中」を1行足した（敵に狙われるか・外部移動制御には足さない）
	bool IsActionInvincible(void) const {
		return IsInLayerTransition()
			|| IsInOugiRecovery();
	}

	//【AL-6 13A2】必殺技の余韻中か（実行中の種類が必殺技。専用の状態は持たない）
	bool IsInOugiRecovery(void) const { return m_executingKind == PlayerActionKind::Ougi; }

	//===== 【AL-5 11A2】プレイヤーのレイヤー間移動（スライド・チェイスの土台） =====
	//レイヤー間移動を始める（仕様書2-1）
	//出発＝今の判定上の位置・レイヤー・depth、到着＝arrival、弧の高さ0（直線）で部品を開始する
	//移動フレーム数が0以下なら1に補正してログ。部品の開始に失敗したらfalse（今の状態は変えない）
	//★始めた瞬間に、判定上の位置・レイヤー・depthを到着側へ切り替える★（10A3の敵と同じ）。速度0・ジャンプの押しっぱなしも解除
	//★開始したフレームには部品を進めない★（次のフレームの Update() の先頭から進む）
	bool StartLayerTransition(const SlotPoint& arrival, int travelFrames);

	//レイヤー間移動中か（部品が動いているか）
	bool IsInLayerTransition(void) const { return m_layerTransition.IsMoving(); }

	//見た目上の位置（移動中は部品の見た目上の位置のXY、それ以外は判定上の位置）
	//※Zは判定上の位置のZ（抽象単位）のまま返す（部品のZはピクセルなので混ぜない。描画Zは呼ぶ側がスロットから求める）
	Vector3 GetVisualPos(void) const;

	//レイヤー間移動の部品（カメラZの補間で、出発・到着のレイヤーと進み具合を読むのに使う。読むだけ）
	const LayerTransition& GetLayerTransition(void) const { return m_layerTransition; }

	//このフレームの Update() でレイヤー間移動が終わった（到着した）かを取り出す（取り出したら消える）
	//到着の演出・地形との重なりのログは StageData が行う（プレイヤーは EffectPlayer を知らない）
	bool TakeArrival(void);

	//外部移動制御中か（横移動・ジャンプ・オートランの強制前進を StageData が呼ばない間）
	//理由ごとの条件のOR。今は「レイヤー間移動中」だけ。専用のboolは持たない（将来の突撃技はここに1行足す）
	bool IsExternalMovementControlled(void) const { return IsInLayerTransition(); }

	//敵に狙われるか（今は「レイヤー間移動中でない」。被弾後の無敵中は普通に狙われる＝無敵とは別）
	bool IsTargetableByEnemies(void) const { return !IsInLayerTransition(); }

	//実行中のアクション（通常攻撃・スマッシュ）を打ち切る（攻撃の途中でスライドへ派生した時。出た弾は飛び続ける）
	//中身は ResetAttackState() と同じ（段の終了・ジャンプでの中断と同じ扱い）
	void CancelCurrentAction(void) { ResetAttackState(); }

	//===== 【AL-5 11A2】スライド =====
	//スライド中か＝「レイヤー間移動中、かつ実行中の種類がチェイスでない」（専用の状態は持たない）
	bool IsSliding(void) const { return IsInLayerTransition() && m_executingKind != PlayerActionKind::Chase; }

	//今すぐスライドを出せるか（仕様書3-4の表）
	//レイヤー間移動中でなく、何もしていないか、実行中の段のキャンセル受付ウィンドウ中なら出せる
	bool CanExecuteSlideNow(void) const;

	//スライドを先行入力として覚える（後から押した方が勝つので、種類を上書きする）
	//方向・取り消しの情報は StageData が持つ（置けるかを調べられるのは StageData だけのため）
	void BufferSlide(void) { m_bufferedAction = PlayerActionKind::Slide; }

	//先行入力のスライドを「今実行したい」という知らせを取り出す（取り出したら消える）
	//受付ウィンドウが開いた瞬間・段が終わった瞬間・スライドの到着の瞬間に立つ。StageData が同じフレームの攻撃入力の位置で実行する
	bool TakeBufferedSlideRequest(void);

	//スライドのクールダウン（実際に出発した瞬間に StageData が始める。不発・デバッグのQ/Eでは始めない）
	void StartSlideCooldown(float seconds) { m_slideCooldown.Start(seconds); }
	bool IsSlideCooldownReady(void) const { return m_slideCooldown.IsReady(); }
	float GetSlideCooldownRatio(void) const { return m_slideCooldown.GetRemainingRatio(); }
	float GetSlideCooldownRemainingSeconds(void) const { return m_slideCooldown.GetRemainingSeconds(); }

	//===== 【AL-5 11A1】チェイス =====
	//今すぐチェイスを出せるか（仕様書4-4。スライドと同じ：移動中でなく、何もしていないか受付ウィンドウ中）
	bool CanStartChaseNow(void) const { return CanExecuteSlideNow(); }

	//チェイスを始める（StageData が到着スロット・再出現位置を決めてから呼ぶ。仕様書4-5の6）
	//実行中の種類＝チェイス、段＝チェイスの段、経過0で始め、レイヤー間移動（到着＝arrival、travelFrames）を始める
	//向きは faceRight（到着した時に敵の方を向く）。始められなければfalse（今の状態は変えない）
	bool StartChase(const SlotPoint& arrival, int travelFrames, bool faceRight,
		std::vector<EnemyActor>& enemies, std::vector<StageGimmickData>& gimmicks, ProjectileManager& projectileManager);

	//チェイスの段の、補正した後のタイミング（実行中のチェイスの移動フレーム数で補正する）
	ChaseStepTiming GetChaseStepTiming(const ComboStepData& step) const;

	//実行中のチェイスの移動フレーム数（チェイスを始めた時に決めた値。実行中の1行の表示用）
	int GetChaseTravelFrames(void) const { return m_chaseTravelFrames; }

	//スマッシュボタンを先行入力として覚える（実行する瞬間に、チェイスかスマッシュかを StageData が決める）
	void BufferSmashButton(void) { m_bufferedAction = PlayerActionKind::Smash; }

	//先行入力のスマッシュボタンを「今実行したい」という知らせを取り出す（取り出したら消える）
	//受付ウィンドウが開いた瞬間・スライドの到着の瞬間に立つ。StageData が同じフレームの攻撃入力の位置で、候補がいればチェイス、いなければスマッシュにする
	bool TakeBufferedSmashButtonRequest(void);

	//先行入力のスマッシュボタンを、スマッシュとして実行する（候補がいない時に StageData が呼ぶ。クールダウン中なら捨てる）
	bool ExecuteBufferedSmash(std::vector<EnemyActor>& enemies, std::vector<StageGimmickData>& gimmicks, ProjectileManager& projectileManager);

	//P4：チェイスの段の判定の4点を、今の位置・向きで求める（Init()前ならfalse）
	bool TryGetWorldHitboxPointsForChase(std::array<Vector2, 4>& outWorldPoints) const;

	//===== 【AL-6 13A1】必殺技のゲージ =====
	//ゲージに足す（StageData::CollectOugiGauge() が、敵の記録を集めて倍率を掛けた量を渡す）
	void AddOugiGauge(float amount) { m_ougiGauge.Add(amount); }
	//満タンか・今の割合（0〜1。表示用）・今の値
	bool IsOugiGaugeFull(void) const { return m_ougiGauge.IsFull(); }
	float GetOugiGaugeRatio(void) const { return m_ougiGauge.GetRatio(); }
	float GetOugiGaugeValue(void) const { return m_ougiGauge.GetValue(); }
	float GetOugiGaugeMax(void) const { return m_ougiGauge.GetMax(); }
	//開発用：満タンにする（Act17の「ゲージを満タンにする」）
	void DebugFillOugiGauge(void) { m_ougiGauge.Fill(); }
	//【AL-6 13A2】使い切る（必殺技を押した瞬間）
	void ConsumeOugiGauge(void) { m_ougiGauge.Consume(); }

	//===== 【AL-6 13A2】必殺技の発動 =====
	//今すぐ必殺技を出せるか（仕様書3-3。スライドと同じ：移動中でなく、何もしていないか受付ウィンドウ中。余韻中は受付が開かないので出せない）
	bool CanExecuteOugiNow(void) const { return CanExecuteSlideNow(); }

	//必殺技を先行入力として覚える（後から押した方が勝つので、種類を上書きする。満タンの時だけ StageData が呼ぶ）
	void BufferOugi(void) { m_bufferedAction = PlayerActionKind::Ougi; }

	//先行入力の必殺技を「今実行したい」という知らせを取り出す（取り出したら消える）
	//受付ウィンドウが開いた瞬間・段が終わった瞬間・スライドの到着・余韻の終わりに立つ。StageData が満タンを確かめ直して実行する
	bool TakeBufferedOugiRequest(void);

	//必殺技を始める（StageData::ExecuteOugi() が、ゲージを使い・一括判定をした後で呼ぶ）
	//攻撃の段の最中なら、その段は通常のキャンセルと同じく終わる。速度はそのまま（ストップ明けに続きから動く）
	//recoveryFrames が0より大きい時だけ、実行中の種類を必殺技（余韻）にする。pendingHeal：ストップ明けに回復する量（0なら回復しない）
	void StartOugi(int recoveryFrames, int pendingHeal);

	//回復待ちの量を取り出す（取り出したら0になる）。StageData が、押した後にプレイヤーの更新が初めて進んだフレームで呼ぶ
	int TakePendingHeal(void);

	//【AL-6 13A2】回復する（汎用。最大HPを超えない。0以下なら何もしない）
	void Heal(int amount);

	//HPが0以下になっているかどうかを取得する（リスポーン判定用）
	bool IsDead(void) const;

	//ダメージを受ける処理。無敵時間中は何もしない
	//damageには、Projectile::damage（float）をそのまま渡す想定
	void TakeDamage(float damage);

	//【AL-3】局所ストップを要求する。今の残りと要求の「大きい方」にする（足さない）
	//近接の命中（ExecuteQuadOverlapHitCheck）から呼ぶ。命中はプレイヤーの更新の中か攻撃入力（更新の後）で起きるので、
	//残りを入れるだけで「次のフレームから」止まる
	void RequestLocalHitStop(int frames);

	//【AL-3】局所ストップの残りがあれば1減らしてtrue（このフレームは止まる）、無ければfalseを返す
	//★StageData::FixedUpdate() のフレームの先頭で1回だけ呼び、結果をローカル変数で使い回すこと★
	//（何か所からも呼ぶと、1フレームに何回も減ってしまう）
	bool ConsumeLocalHitStopFrame(void);

private: //関数

	//【AL-1 Act0】攻撃の状態（段番号・経過フレーム・キャンセル受付・先行入力・多段/連射の回数・隕石の凍結値）を
	//初期値へ戻す。Init()・Jump()の攻撃中断・UpdateAttack()の段の終了の3か所から呼ぶ
	//（同じ処理を1か所にまとめ、将来アクションの状態を足した時の書き忘れを防ぐ）
	//※向き（m_isFacingRight）は戻さない（今まで通り）
	void ResetAttackState(void);

	//【第16週-M2】depth移動の見た目の補間を打ち切る（ずれを0、経過を長さと同じにする＝補間していない状態）
	void CancelDepthVisual(void);

	//【AL-1 Act17】指定した段から攻撃を始める（AttackInput() の「攻撃していなければ1段目を始める」部分を切り出したもの）
	//普通の入力（段0）と、パラメータ調整の窓のP3（選んだ段）の両方がここを通る
	//段番号が範囲外ならログを出して始めない
	//【AL-3 10A1】BeginStep() を、種類も受け取る BeginAction() に広げた（種類・段番号・経過・回数・受付・先行入力を設定して TryFireStepHit()）
	//スマッシュの時は、方向を smashDirection にしてから判定を出し、クールダウンを始める（出た時点で消費）
	//始めたらtrue（範囲外・データが無い時はfalse）
	bool BeginAction(PlayerActionKind kind, int stepIndex, SmashDirection smashDirection,
		std::vector<EnemyActor>& enemies, std::vector<StageGimmickData>& gimmicks, ProjectileManager& projectileManager);

	//【AL-3 10A1】スマッシュを始められるか（Init()済み・クールダウンが明けている）
	bool CanStartSmash(void) const;

	//【AL-3 10A1】先行入力を、受付ウィンドウが開いた瞬間に実行する（UpdateAttack() から呼ぶ）
	//通常攻撃なら次の段（スマッシュ中なら通常攻撃の1段目）、スマッシュならスマッシュ（クールダウン中なら捨てる）
	void ExecuteBufferedAction(std::vector<EnemyActor>& enemies, std::vector<StageGimmickData>& gimmicks, ProjectileManager& projectileManager);

	//【AL-3 10A1】使う受付開始フレーム（スマッシュは「受付開始 ≧ 判定フレーム」に補正する。それ以外はそのまま）
	//【AL-5 11A1】チェイスは ResolveChaseStepTiming() の値
	int GetUsedCancelWindowStart(const ComboStepData& step) const;

	//【AL-5 11A1】使う段の長さ（チェイスは ResolveChaseStepTiming() の値＝移動フレーム数以上。それ以外はそのまま）
	int GetUsedStepDuration(const ComboStepData& step) const;

	//【AL-3 10A1】段を始めた時に、スマッシュの受付開始が判定フレームより前なら補正のログを1回だけ出す
	void LogIfSmashCancelWindowNeedsClamp(const ComboStepData& step) const;

	//【AL-1 14A2】攻撃中の踏み込みの速さを、横の速さ（m_velocity.x）に「足す」
	//Update() の中、位置を進める処理（m_pos += m_velocity * deltaTime）の直前で呼ぶ
	//段を最後まで振り切ると、ちょうど「使う段の長さ」回だけ足され、合計が attackMoveDistance になる
	void ApplyAttackStepIn(float deltaTime);

	//【AL-1 14A2】段を始めた時に、段の長さが0以下なら補正のログを1回だけ出す（BeginStep・AdvanceToNextStepから呼ぶ）
	//補正そのもの（0以下なら1として扱う）は、使う側（ApplyAttackStepIn）で毎回行う
	//【AL-3 10A1】段のデータを受け取る形にした（スマッシュの段にも使えるように）
	void LogIfStepDurationNeedsClamp(const ComboStepData& step) const;

	//【AL-3 10A1】段を始めた時に、判定フレームが段の長さを超えていたら補正のログを1回だけ出す（LogIfStepDurationNeedsClampの隣で呼ぶ）
	//補正そのもの（段の長さにする）は、使う側（GetUsedHitStartFrame）で毎回行う
	void LogIfHitStartFrameNeedsClamp(const ComboStepData& step) const;

	//【AL-3 10A1】実行中の段のデータを、種類と段番号から毎回引く（ポインタは持たない）
	//何も実行していない・範囲外・データが無い時はnullptr（範囲外はログ）
	const ComboStepData* GetExecutingStep(void) const;

	//【AL-3 10A1】ログ用：実行中のアクションの名前と段（例：「通常攻撃・2段目」「スマッシュ」）
	std::string GetExecutingLabel(void) const;

	//【AL-3 10A1】使う判定フレーム（0〜段の長さに収めた hitStartFrame）
	int GetUsedHitStartFrame(const ComboStepData& step) const;

	//【AL-3 10A1】この段で判定を出す回数の上限（単発・範囲・同時発射＝1、多段＝回数、連続発射＝発射数。間隔が0以下なら1）
	int GetStepHitLimit(const ComboStepData& step) const;

	//【AL-3 10A1】この段の判定の間隔（多段＝多段の間隔、連続発射＝連射の間隔、それ以外＝0）
	int GetStepHitInterval(const ComboStepData& step) const;

	//【AL-3 10A1】判定を出せるなら出す（1回の呼び出しで1回まで）
	//出した回数が上限に達していれば何もしない。経過が「判定フレーム＋出した回数×間隔」以上なら、判定を出して回数を1増やす
	//★呼ぶ所は2か所★：段を始めた瞬間（BeginStep・AdvanceToNextStep。経過0のまま）と、UpdateAttack() で経過を数えた後
	//（「出した回数」が印になるので、2か所から呼んでも二重に出ない。実行中に判定フレームを変えても二重・飛ばしが起きない）
	void TryFireStepHit(std::vector<EnemyActor>& enemies, std::vector<StageGimmickData>& gimmicks, ProjectileManager& projectileManager);

	//【AL-3 10A1】n回目（0始まり）の判定を出す（旧 ExecuteHitCheck() と、UpdateAttack() の多段・連続発射の中身を1つにまとめたもの）
	//単発・範囲：近接とギミックの判定（nは0だけ）。同時発射：全弾（nは0だけ）。連続発射：n発目（隕石の着弾位置はn=0で決めて凍結）。多段：n回目の近接
	void FireStepHitAt(const ComboStepData& step, int fireIndex, std::vector<EnemyActor>& enemies, std::vector<StageGimmickData>& gimmicks, ProjectileManager& projectileManager);

	//毎フレームの攻撃コンボ進行処理（Update内部から自動的に呼ばれる）
	//enemiesは、AdvanceToNextStep・TryFireStepHit まで橋渡しするために必要
	void UpdateAttack(float deltaTime, std::vector<EnemyActor>& enemies, std::vector<StageGimmickData>& gimmicks, ProjectileManager& projectileManager);

	//単発近接判定・範囲攻撃判定（AoE）で共通して使う、凸四角形同士の重なりチェック処理
	//SingleMelee・AoEどちらのケースからも呼ばれる（判定アルゴリズム自体は完全に同一）
	//hitTypeLabelForLogには、呼び出し元ごとに異なるログ用の文字列（"単発近接判定"等）を渡す
	//【AL-3 10A1】出どころ（通常攻撃・スマッシュ）と、このヒットで隣のレイヤーへ吹っ飛ばすか（isLaunchHit）を引数で受け取る形にした
	void ExecuteQuadOverlapHitCheck(const ComboStepData& step, const std::array<Vector2, 4>& worldPoints, std::vector<EnemyActor>& enemies, const char* hitTypeLabelForLog, AttackSource source, bool isLaunchHit);

	//破壊可能型ギミック専用の当たり判定処理（ExecuteQuadOverlapHitCheckと対になる存在）
	//常時ダメージ型はこの関数の対象に含めない（＝殴っても壊れない仕様）
	void ExecuteGimmickHitCheck(const ComboStepData& step, const std::array<Vector2, 4>& worldPoints, std::vector<StageGimmickData>& gimmicks);

	//hitboxPointsを向きに応じて反転し、自機座標でオフセットしたワールド座標の4点を返す
	std::array<Vector2, 4> GetWorldHitboxPoints(const ComboStepData& step) const;

	//projectileSpawnOffsetを向きに応じて反転し、自機座標でオフセットしたワールド座標（Vector3）を返す
	//GetWorldHitboxPointsと同じ考え方を、Projectile発射位置（単一点）に適用したもの
	Vector3 GetWorldProjectileSpawnPos(const ComboStepData& step) const;

	//spawnParams構築処理の共通ヘルパー（3箇所の重複を解消するために新設）
	//meteorLandingXは、moveTypeがMeteorDropの場合にのみ使われる、着弾基準点のX座標（呼び出し元が計算して渡す）
	//【AL-3 10A1】出どころ（弾の hitTemplate に入れる）を引数で受け取る形にした
	ProjectileManager::ProjectileSpawnParams BuildProjectileSpawnParams(
		const ComboStepData& step, DepthID targetDepthID, float meteorLandingX, AttackSource source) const;

	//隕石の着弾基準点（X座標）を計算する。自機の現在位置＋向きに応じた符号付きの距離
	float ComputeMeteorLandingX(float landingDistance) const;

	//次の段へ進める処理（AttackInput・UpdateAttackの両方から呼ばれる共通処理）
	//enemiesは、内部でTryFireStepHitを呼ぶために必要
	void AdvanceToNextStep(std::vector<EnemyActor>& enemies, std::vector<StageGimmickData>& gimmicks, ProjectileManager& projectileManager);

	//DepthSpread用：発射インデックス(0始まり)とshotCountから、自機のDepthIDを基準にした目標DepthIDを求める
	//算出結果がDepth_Near〜Depth_Farの範囲を超える場合はfalseを返す（＝この発射はスキップすべき）
	//Simultaneous（ループの添字）・Burst（その発の番号＝発射前のm_hitFiredCount）どちらからも共通で呼び出せる
	bool TryGetDepthSpreadTargetDepthID(int fireIndex, int shotCount, DepthID& outDepthID) const;

	//shotCountをMAX_PROJECTILE_SHOT_COUNTで上限クランプして返す
	//ProjectileSpawnData自体はバリデーションを持たない設計のため、使用直前のここでクランプする
	int GetClampedShotCount(int shotCount) const;

private: //変数
	//現在座標（抽象単位。ワールド座標系はY軸上方向がプラス）
	Vector3 m_pos = { 0.0f, 0.0f, 0.0f };

	//現在速度（抽象単位/秒）
	Vector3 m_velocity = { 0.0f, 0.0f, 0.0f };

	//接地フラグ（true = 地面に接している）
	bool m_isGrounded = false;

	//現在の物理モード（デフォルトは重力加速度モード）
	PhysicsMode m_physicsMode = PhysicsMode::GravityAccel;

	//ジャンプボタンを押し続けているかどうかのフラグ
	//trueの間は、通常より弱い重力（m_data->jumpHoldGravity）が適用される
	bool m_isJumpHeld = false;

	//【AL-1 Act0】このキャラの元データ（RootGameData::playableData の該当要素）を指すポインタ
	//移動速度・重力・長押し中の重力・ジャンプ初速・最大HP・当たり判定サイズ・コンボデータは、
	//コピーして持たず、使う瞬間にここから読む（Act17で値を変えるとその場で効くようにするため）
	//playableData は静的な std::array で、プログラム終了まで同じ場所にあるので、要素の住所を持ってよい
	//付け替えは Init() と、【AL-6 13A1】キャラ切替の SwitchCharacterData() の中だけで行う
	//const を付けて「指している先を書き換えない」約束にする（PlayerActor は読むだけ）
	const CharacterPlayableData* m_data = nullptr;

	//隕石のBurst発射中、着弾基準点（X座標）を凍結しておくための専用変数
	//Simultaneous発射時はここを使わず、ローカル変数で完結させる（設計判断ログ参照）
	float m_frozenMeteorLandingX = 0.0f;

	//【AL-1 Act0】最大HP（m_maxHP）・当たり判定サイズ（m_size）は削除し、m_data から読む形にした

	//所属レイヤーID
	LayerID m_layerID = LayerID::Layer_Default;

	//【AL-1 Act0】コンボデータ（m_comboData）は削除し、m_data->comboData から読む形にした

	//現在の段インデックス。-1＝未攻撃（番兵値）
	//【AL-3 10A1】実行中のアクションの種類（m_executingKind）と組で使う。スマッシュの段番号は0
	int m_currentComboStep = -1;

	//現在の段の経過フレーム数
	int m_currentStepFrameCount = 0;

	//【AL-3 10A1】実行中のアクションの種類（旧 m_isAttacking を置き換えた。None＝何も実行していない）
	//段のデータは、この種類と m_currentComboStep から GetExecutingStep() で毎回引く（ポインタは持たない）
	PlayerActionKind m_executingKind = PlayerActionKind::None;

	//キャンセル受付中かどうか
	bool m_isCancelWindowOpen = false;

	//キャンセルウィンドウが開く前に押された攻撃入力を、一時的に保持しておく（先行入力/バッファリング）
	//ウィンドウが開いた瞬間に自動消費される
	//【AL-3 10A1】bool（m_hasBufferedAttackInput）から「最後に押された先行入力の種類」に変えた（None＝無し）
	//通常攻撃とスマッシュのどちらも覚え、後から押した方を実行するため、種類を1つだけ持つ
	PlayerActionKind m_bufferedAction = PlayerActionKind::None;

	//【AL-3 10A1】スマッシュのクールダウン（出た時点で始まる。Update() で進める。Init() で0）
	ActionCooldown m_smashCooldown;

	//【AL-3 10A1】スマッシュの方向（既定は奥。スマッシュを始めた時に決め、方向受付中は上下で変わる）
	SmashDirection m_smashDirection = SmashDirection::Back;

	//【AL-3 10A1】今の段で判定を出した回数（「済んだか」の印。単発・範囲・同時発射は0か1、多段は回数、連続発射は発射数）
	//旧 m_multiHitFiredCount・m_projectileFiredCount を1つにまとめた。段を始めた時に0へ戻す
	int m_hitFiredCount = 0;

	//向き（true=右向き）。MoveHorizontalで非ゼロの入力があった時のみ更新する
	bool m_isFacingRight = true;

	//現在の奥行きレイヤー。第12週の奥行き移動システム実装まで常にDepth_Middle固定
	DepthID m_depthID = DepthID::Depth_Middle;

	//【第16週-M2】depth移動の見た目の補間（StepDepthWithVisual() で始め、Update() の先頭で進める）
	//StartLayerTransition()・ResetForRespawn() で打ち切る（CancelDepthVisual()）
	float m_depthVisualStartOffsetZ = 0.0f; //補間を始めた時の「見た目のZ − 判定のZ」（ピクセル）
	int m_depthVisualTotalFrames = 0;       //補間の長さ（F）
	int m_depthVisualElapsedFrames = 0;     //経過（F）。長さ以上なら補間していない

	//【AL-3 10A1】Burst発射の発射済み数（m_projectileFiredCount）は m_hitFiredCount へまとめた

	//現在HP
	//【AL-1 Act0】宣言時の初期値は0にした（Init()で必ず最大HPが入るため）
	int m_hp = 0;

	//無敵時間の残り秒数（0以下なら無敵ではない）
	float m_invincibleTimeRemaining = 0.0f;

	//【AL-1 Act0】被弾後に無敵になる時間は RootGameData::actionTuning.invincibleDurationSeconds へ移した
	//（被弾した瞬間に m_invincibleTimeRemaining へコピーする）

	//【AL-3】局所ストップの残りフレーム数（0＝止まっていない）。Init()で0に戻す
	int m_localHitStopFrames = 0;

	//【AL-5 11A2】レイヤー間移動の部品（スライド・チェイスで共通）。Init()で Clear()
	//進めるのは Update() の先頭だけ（止まっている間は Update() が呼ばれないので、部品も止まる）
	LayerTransition m_layerTransition;

	//【AL-5 11A2】このフレームの Update() で到着したか（TakeArrival() で取り出すと消える）。Init()でfalse
	bool m_hasArrived = false;

	//【AL-5 11A2】スライドのクールダウン（Update() で進める。Init() で0）
	ActionCooldown m_slideCooldown;

	//【AL-5 11A2】先行入力のスライドを「今実行したい」知らせ（TakeBufferedSlideRequest() で取り出すと消える）。Init()でfalse
	//★ResetAttackState() では消さない★（段の終了では、攻撃の状態を戻した後にこの知らせを立てるため）
	bool m_isBufferedSlideReady = false;

	//【AL-5 11A1】先行入力のスマッシュボタンを「今実行したい」知らせ（TakeBufferedSmashButtonRequest() で取り出すと消える）。Init()でfalse
	bool m_isBufferedSmashButtonReady = false;

	//【AL-5 11A1】実行中のチェイスの移動フレーム数（StartChase() で決める。段の補正に使う）。ResetAttackState() で0
	int m_chaseTravelFrames = 0;

	//【AL-6 13A1】必殺技のゲージ（ステージごと）。Init() の③で0。★ResetForRespawn()・SwitchCharacterData() では触らない★
	OugiGauge m_ougiGauge;

	//【AL-6 13A2】必殺技の余韻の残りフレーム（実行中の種類が必殺技の間だけ使う）。ResetAttackState() で0
	int m_ougiRecoveryFramesLeft = 0;

	//【AL-6 13A2】先行入力の必殺技を「今実行したい」知らせ（TakeBufferedOugiRequest() で取り出すと消える）。ResetForRespawn() でfalse
	//★ResetAttackState() では消さない★（段の終了では、攻撃の状態を戻した後にこの知らせを立てるため。スライドと同じ）
	bool m_isBufferedOugiReady = false;

	//【AL-6 13A2】回復待ちの量（必殺技を押した瞬間に決めて覚える。TakePendingHeal() で取り出す）。ResetForRespawn() で0
	int m_pendingHeal = 0;
};