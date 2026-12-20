
#pragma once

#include "Character.h"             //Character、Character::CharactersIDを使うために必要
#include "PlayerActor.h"           //PlayerActorを使うために必要
#include "CharacterPlayableData.h" //CharacterPlayableDataを使うために必要
#include "AnimationData.h"         //【全アニメーション-1】AnimationClip（コマを描く共通の関数の引数）を使うために必要
#include "PlayerVisualState.h"     //【全アニメーション-1】PlayerVisualState（見た目の状態）を使うために必要
#include "../System/cls_Object.h"  //cls_Objectを使うために必要（アクション・必殺技イラスト用）
#include "../System/Vector.h"      //Vector3を使うために必要
#include "BoneSkeleton.h"          //【骨アニメ-1】骨組みで描く
#include "BoneMotion.h"            //【骨アニメ-2】骨アニメの動き

#include <string>        //【AL-7 A1】シートのパス（対応表の鍵）にstd::stringを使うために必要
#include <unordered_map> //【AL-7 A1】パス → シートの板の対応表に使うために必要
#include <vector>        //【まばたき】目の枠の名前の一覧に使うために必要
#include <random>        //【まばたき】まばたきの間隔を散らす乱数に使うために必要

class ProjectileManager;
struct StageGimmickData;

//PlayerActor（物理）とCharacter（見た目）・アニメーションのシート・必殺技イラストをまとめて扱う窓口クラス
//呼び出し側は、このクラス経由で「1人のプレイアブルキャラ」を扱えばよい
class PlayableCharacter
{
public:
	//初期化処理。どのキャラか（charaID）と、開始座標を受け取る
	void Init(Character::CharactersID charaID, Vector3 startPos);

	//終了処理。所有しているリソース（アニメーションのシート・必殺技イラスト）のみ後始末する
	void Uninit(void);

	//【AL-6 13A1】復活：1回の命に属する状態だけを開始座標で戻す（PlayerActor::ResetForRespawn() を呼ぶだけ）
	//★Init() は呼ばない★（Init() は絵の読み込みもするので、作り直さない。キャラデータ・ゲージもそのまま）
	void Respawn(Vector3 startPos) { m_playerActor.ResetForRespawn(startPos); }

	//【AL-6 13A1】キャラ切替（デバッグの F6。仕様書2-6）：絵を新しいキャラの物に読み込み直し、キャラデータだけを付け替える
	//位置・レイヤー・depth・クールダウン・ゲージは残す（PlayerActor::SwitchCharacterData()）。★Init() は呼ばない★
	void SwitchCharacter(Character::CharactersID charaID);

	//毎フレームの更新処理。PlayerActor::Updateへそのまま引数を引き継ぐ
	void Update(float deltaTime, std::vector<EnemyActor>& enemies, std::vector<StageGimmickData>& gimmicks, ProjectileManager& projectileManager);

	//【全アニメーション-1】見た目の状態（歩き等）を決め、その状態に入ってからのフレーム数を数える
	//StageData::FixedUpdate() の、地形の押し戻し・動く床の追従の後に1回呼ぶ（局所ストップ中は呼ばない）
	void UpdateVisualState(void);

	//描画処理
	void Draw(void);

	//【第17週-追加】描く時の位置（ピクセル。Zは描画Z）を返す
	//Draw() とシースルーの穴の中心（StageData::PrepareSeeThroughForFrame()）が、必ず同じ計算を使うため
	//★レイヤー間移動中（描かれない間）も値は返す★（穴はその間も今の位置に開いたままにする）
	Vector3 CalcDrawPixelPos(void) const;

	//現在座標を取得（PlayerActorへの委譲）
	Vector3 GetPos(void) const;

	//現在の向きを取得（PlayerActorへの委譲）
	bool IsFacingRight(void) const;

	//以下12個は、StageData::playerControllerをPlayerActor直接保持からこのクラスへ
	//置き換えるために新設した、PlayerActorへの薄いラップ関数群
	//const/非constは元のPlayerActor側の宣言に厳密に合わせている

	//横移動を指示する（PlayerActorへの委譲）
	void MoveHorizontal(float direction);

	//ジャンプボタンを押した瞬間の処理（PlayerActorへの委譲）
	void Jump(void);

	//ジャンプボタンを離した瞬間の処理（PlayerActorへの委譲）
	void ReleaseJump(void);

	//所属レイヤーIDを取得（PlayerActorへの委譲）
	LayerID GetLayerID(void) const;

	//所属DepthIDを取得
	DepthID GetDepthID(void) const;

	//【第13週-M3】所属レイヤー・ミニレイヤーの設定（レイヤー移動に使う）
	void SetLayerID(LayerID layerID) { m_playerActor.SetLayerID(layerID); }
	void SetDepthID(DepthID depthID) { m_playerActor.SetDepthID(depthID); }

	//【第16週-M2】W/Sのdepth移動（判定は即座、見た目だけ補間する）。StageData の W/S から呼ぶ
	void StepDepthWithVisual(DepthID next) { m_playerActor.StepDepthWithVisual(next); }

	//当たり判定サイズを取得（PlayerActorへの委譲）
	Vector3 GetSize(void) const;

	//接地しているかどうかを取得（PlayerActorへの委譲）
	//【第9週-M2】新設。ガタつき検証・第9週-M3の動く床追従処理の両方から必要になるため追加
	bool IsGrounded(void) const;

	//ダメージを受ける処理（PlayerActorへの委譲）
	void TakeDamage(float damage);

	//現在座標を直接上書きする（PlayerActorへの委譲）
	void SetPos(Vector3 pos);

	//攻撃ボタンが押された時の処理（PlayerActorへの委譲）
	void AttackInput(std::vector<EnemyActor>& enemies, std::vector<StageGimmickData>& gimmicks, ProjectileManager& projectileManager);

	//HPが0以下になっているかを取得（PlayerActorへの委譲）
	bool IsDead(void) const;

	//現在のHPを取得（PlayerActorへの委譲）
	int GetHP(void) const;

	//最大HPを取得（PlayerActorへの委譲）
	int GetMaxHP(void) const;

	//現在攻撃中のワールド座標4点と段インデックスを取得（PlayerActorへの委譲）
	bool TryGetCurrentAttackDebugHitbox(std::array<Vector2, 4>& outWorldPoints, int& outStepIndex) const;

	//【AL-1 Act17】以下はパラメータ調整の窓のための橋渡し（PlayerActorへの委譲）
	//攻撃中かどうか
	bool IsAttacking(void) const { return m_playerActor.IsAttacking(); }
	//今の段番号（攻撃していなければ -1）
	int GetCurrentComboStep(void) const { return m_playerActor.GetCurrentComboStep(); }
	//今の段の経過フレーム数
	int GetCurrentStepFrameCount(void) const { return m_playerActor.GetCurrentStepFrameCount(); }
	//P3：指定した段から通常攻撃を始める
	bool DebugStartAttackFromStep(int stepIndex, std::vector<EnemyActor>& enemies, std::vector<StageGimmickData>& gimmicks, ProjectileManager& projectileManager) {
		return m_playerActor.DebugStartAttackFromStep(stepIndex, enemies, gimmicks, projectileManager);
	}
	//P4：指定した段の判定のワールド座標4点
	bool TryGetWorldHitboxPointsForStep(int stepIndex, std::array<Vector2, 4>& outWorldPoints) const {
		return m_playerActor.TryGetWorldHitboxPointsForStep(stepIndex, outWorldPoints);
	}

	//===== 【AL-3 10A1】スマッシュ（PlayerActorへの委譲） =====
	//スマッシュボタンが押された時の処理。この呼び出しでスマッシュが始まったらtrue
	bool SmashInput(int reservedVertical, std::vector<EnemyActor>& enemies, std::vector<StageGimmickData>& gimmicks, ProjectileManager& projectileManager) {
		return m_playerActor.SmashInput(reservedVertical, enemies, gimmicks, projectileManager);
	}
	//方向受付中か（受付中は上下をdepth移動に使わず、方向にする）
	bool IsDirectionInputReserved(void) const { return m_playerActor.IsDirectionInputReserved(); }
	//スマッシュの方向の設定・取得
	void SetSmashDirection(SmashDirection direction) { m_playerActor.SetSmashDirection(direction); }
	SmashDirection GetSmashDirection(void) const { return m_playerActor.GetSmashDirection(); }
	//実行中のアクションの種類
	PlayerActionKind GetExecutingKind(void) const { return m_playerActor.GetExecutingKind(); }
	//P3・P4・開発用：スマッシュを始める／スマッシュの判定の4点／クールダウンを0にする
	bool DebugStartSmash(std::vector<EnemyActor>& enemies, std::vector<StageGimmickData>& gimmicks, ProjectileManager& projectileManager) {
		return m_playerActor.DebugStartSmash(enemies, gimmicks, projectileManager);
	}
	bool TryGetWorldHitboxPointsForSmash(std::array<Vector2, 4>& outWorldPoints) const {
		return m_playerActor.TryGetWorldHitboxPointsForSmash(outWorldPoints);
	}
	void DebugResetSmashCooldown(void) { m_playerActor.DebugResetSmashCooldown(); }
	//クールダウンの残りの割合・残り秒
	float GetSmashCooldownRatio(void) const { return m_playerActor.GetSmashCooldownRatio(); }
	float GetSmashCooldownRemainingSeconds(void) const { return m_playerActor.GetSmashCooldownRemainingSeconds(); }

	//【AL-3】局所ストップの残りがあれば1減らしてtrue（このフレームは止まる）（PlayerActorへの委譲）
	//StageData::FixedUpdate() のフレームの先頭で1回だけ呼ぶ
	bool ConsumeLocalHitStopFrame(void) { return m_playerActor.ConsumeLocalHitStopFrame(); }

	//===== 【AL-5 11A2】レイヤー間移動・無敵の内訳・狙われるか（PlayerActorへの委譲） =====
	//レイヤー間移動を始める（判定上の位置・レイヤー・depthは、この瞬間に到着側へ切り替わる）
	bool StartLayerTransition(const SlotPoint& arrival, int travelFrames) { return m_playerActor.StartLayerTransition(arrival, travelFrames); }
	//レイヤー間移動中か
	bool IsInLayerTransition(void) const { return m_playerActor.IsInLayerTransition(); }
	//見た目上の位置（移動中は部品の位置、それ以外は判定上の位置）
	Vector3 GetVisualPos(void) const { return m_playerActor.GetVisualPos(); }
	//レイヤー間移動の部品（読むだけ）
	const LayerTransition& GetLayerTransition(void) const { return m_playerActor.GetLayerTransition(); }
	//このフレームに到着したかを取り出す
	bool TakeArrival(void) { return m_playerActor.TakeArrival(); }
	//外部移動制御中か（横移動・ジャンプを呼ばない間）
	bool IsExternalMovementControlled(void) const { return m_playerActor.IsExternalMovementControlled(); }
	//敵に狙われるか
	bool IsTargetableByEnemies(void) const { return m_playerActor.IsTargetableByEnemies(); }
	//無敵の内訳（被弾後・アクション中）
	bool IsPostHitInvincible(void) const { return m_playerActor.IsPostHitInvincible(); }
	bool IsActionInvincible(void) const { return m_playerActor.IsActionInvincible(); }
	//実行中のアクションを打ち切る（攻撃の途中でスライドへ派生した時）
	void CancelCurrentAction(void) { m_playerActor.CancelCurrentAction(); }

	//スライド：今出せるか・先行入力として覚える・先行入力の実行の知らせ・クールダウン
	bool IsSliding(void) const { return m_playerActor.IsSliding(); }
	bool CanExecuteSlideNow(void) const { return m_playerActor.CanExecuteSlideNow(); }
	void BufferSlide(void) { m_playerActor.BufferSlide(); }
	bool TakeBufferedSlideRequest(void) { return m_playerActor.TakeBufferedSlideRequest(); }
	void StartSlideCooldown(float seconds) { m_playerActor.StartSlideCooldown(seconds); }
	bool IsSlideCooldownReady(void) const { return m_playerActor.IsSlideCooldownReady(); }
	float GetSlideCooldownRatio(void) const { return m_playerActor.GetSlideCooldownRatio(); }
	float GetSlideCooldownRemainingSeconds(void) const { return m_playerActor.GetSlideCooldownRemainingSeconds(); }

	//===== 【AL-5 11A1】チェイス（PlayerActorへの委譲） =====
	bool CanStartChaseNow(void) const { return m_playerActor.CanStartChaseNow(); }
	bool StartChase(const SlotPoint& arrival, int travelFrames, bool faceRight,
		std::vector<EnemyActor>& enemies, std::vector<StageGimmickData>& gimmicks, ProjectileManager& projectileManager) {
		return m_playerActor.StartChase(arrival, travelFrames, faceRight, enemies, gimmicks, projectileManager);
	}
	int GetChaseTravelFrames(void) const { return m_playerActor.GetChaseTravelFrames(); }
	void BufferSmashButton(void) { m_playerActor.BufferSmashButton(); }
	bool TakeBufferedSmashButtonRequest(void) { return m_playerActor.TakeBufferedSmashButtonRequest(); }
	bool ExecuteBufferedSmash(std::vector<EnemyActor>& enemies, std::vector<StageGimmickData>& gimmicks, ProjectileManager& projectileManager) {
		return m_playerActor.ExecuteBufferedSmash(enemies, gimmicks, projectileManager);
	}
	bool TryGetWorldHitboxPointsForChase(std::array<Vector2, 4>& outWorldPoints) const {
		return m_playerActor.TryGetWorldHitboxPointsForChase(outWorldPoints);
	}

	//===== 【AL-6 13A1】必殺技のゲージ（PlayerActorへの委譲） =====
	void AddOugiGauge(float amount) { m_playerActor.AddOugiGauge(amount); }
	bool IsOugiGaugeFull(void) const { return m_playerActor.IsOugiGaugeFull(); }
	float GetOugiGaugeRatio(void) const { return m_playerActor.GetOugiGaugeRatio(); }
	float GetOugiGaugeValue(void) const { return m_playerActor.GetOugiGaugeValue(); }
	float GetOugiGaugeMax(void) const { return m_playerActor.GetOugiGaugeMax(); }
	void DebugFillOugiGauge(void) { m_playerActor.DebugFillOugiGauge(); }

	//===== 【AL-6 13A2】必殺技の発動（PlayerActorへの委譲） =====
	//ゲージを使い切る（押した瞬間）
	void ConsumeOugiGauge(void) { m_playerActor.ConsumeOugiGauge(); }
	bool CanExecuteOugiNow(void) const { return m_playerActor.CanExecuteOugiNow(); }
	void BufferOugi(void) { m_playerActor.BufferOugi(); }
	bool TakeBufferedOugiRequest(void) { return m_playerActor.TakeBufferedOugiRequest(); }
	void StartOugi(int recoveryFrames, int pendingHeal) { m_playerActor.StartOugi(recoveryFrames, pendingHeal); }
	int TakePendingHeal(void) { return m_playerActor.TakePendingHeal(); }
	void Heal(int amount) { m_playerActor.Heal(amount); }
	bool IsInOugiRecovery(void) const { return m_playerActor.IsInOugiRecovery(); }

	//【AL-6 13A2】1枚絵（必殺技イラスト）が読み込めているか（パスが空・読み込みに失敗した時はfalse＝仮の帯を出す）
	bool HasOugiIllustration(void) const;

	//【AL-7 A2】アニメーションのシートを読み直す（Act17の窓の「アニメーションを読み直し」で、ファイルを読み直した後に呼ぶ）
	void ReloadAnimationSheets(void);

	//【AL-6 13A2】1枚絵を、指定した位置・大きさ（ピクセル）で描く（フェーズ④から StageData が呼ぶ。読み込めていなければ何もしない）
	void DrawOugiIllustration(Vector3 pixelPos, Vector3 pixelSize);

	//TerrainCollider::Resolve()・ProjectileManager::Update()等、PlayerActor&の実体を
	//直接要求する既存サブシステム専用の抜け道。この2箇所以外からは呼ばない
	PlayerActor& GetPlayerActorRef(void);

private: //関数
	//【AL-6 13A1】キャラの絵（立ち絵の指し先・アニメーションのシート・必殺技イラスト）を読み込む（Init()・SwitchCharacter() の共通部分）
	void LoadCharacterImages(Character::CharactersID charaID, const CharacterPlayableData& data);

	//【AL-6 13A1】自分が所有している絵（アニメーションのシート・必殺技イラスト）を後始末する（Uninit()・SwitchCharacter() の共通部分）
	void ReleaseCharacterImages(void);

	//【AL-7 A1】このキャラのアニメーションが使うシートを読み込む（LoadCharacterImages() から呼ぶ。同じパスは1回だけ）
	void LoadAnimationSheets(Character::CharactersID charaID);

	//【AL-7 A2】アニメーションのシートの板を全部後始末する（ReleaseCharacterImages()・ReloadAnimationSheets() の共通部分）
	void ReleaseAnimationSheets(void);

	//【AL-7 A1】実行中の段にアニメーションがあれば、段の経過フレームからコマを選んで描き、true を返す
	//描けない時（段を持つアクションを実行していない・アニメーションが無い・シートが無い）は何もせず false（呼ぶ側が立ち絵で描く）
	//standPixelPos：立ち絵を描く位置（足元合わせ済み）。isFacingRight：向き（左向きは反転して描く）
	bool DrawAnimationFrame(Vector3 standPixelPos, bool isFacingRight);

	//【全アニメーション-1】見た目の状態にアニメーションがあれば、状態のフレーム数からコマを選んで描き、true
	//無ければ何もせず false（呼ぶ側が立ち絵で描く）
	bool DrawVisualStateFrame(Vector3 standPixelPos, bool isFacingRight);

	//【全アニメーション-1】1件のアニメーションの、経過フレームのコマを描く（攻撃と見た目の状態で共通）。シートが無ければ false
	//elapsedFrame：コマを選ぶフレーム（攻撃は段の経過フレーム、状態はループを畳んだ状態のフレーム数）
	bool DrawClipFrame(const AnimationClip& clip, int elapsedFrame, Vector3 standPixelPos, bool isFacingRight);

	//【全アニメーション-1】このステップの見た目の状態を決める（PlayerActor の値を読むだけ）
	PlayerVisualState DecideVisualState(void) const;

private: //変数
	//自分がどのキャラかを覚えておく
	Character::CharactersID m_charaID = Character::CharactersID::NOIR;

	//物理・攻撃を担当（所有）
	PlayerActor m_playerActor;

	//見た目（立ち絵）を担当。RootGameData::charaData内の該当要素を指すポインタ（参照ではなく所有はしない）
	Character* m_character = nullptr;

	//【AL-1 Act0】足元合わせオフセット（m_footAlignOffsetY）は削除した
	//描画の時に RootGameData::playableData[m_charaID].footAlignOffsetY を読む（使う瞬間に元データを読む）

	//【AL-7 A1】アニメーションのシート1枚分の板（読み込んだ時の分割数・画像の大きさを一緒に覚える）
	struct AnimationSheet {
		cls_Object object;   //シートの板（cls_Object の分割の仕組みで、numU・numV にコマの列・行を入れて描く）
		int splitX = 1;      //読み込んだ時の横分割数（板の分割はこの数で固定）
		int splitY = 1;      //読み込んだ時の縦分割数
		int pixelWidth = 0;  //シートの画像の幅（ピクセル）
		int pixelHeight = 0; //シートの画像の高さ（ピクセル）
	};

	//【AL-7 A1】見た目（アクションのアニメーション）を担当。新規に所有する
	//パス → シートの板の対応表（同じパスのシートは1回だけ読む。1枚に複数のアクションを並べることがあるため）
	//※使われていなかった m_actionSprites・m_actionSprite・m_hasActionSprite は、これに置き換えた
	std::unordered_map<std::string, AnimationSheet> m_animationSheets;

	//【全アニメーション-1】今の見た目の状態（UpdateVisualState() で決める。描く時はこれを読むだけ）
	PlayerVisualState m_visualState = PlayerVisualState::None;

	//【全アニメーション-1】今の見た目の状態に入ってからのフレーム数（状態が変わったら0から。局所ストップ・全体ストップ中は進まない）
	int m_visualStateFrameCount = 0;

	//【全アニメーション-1】このステップの左右の入力（-1・0・1）。MoveHorizontal() で覚え、UpdateVisualState() の最後で0に戻す
	//★歩きは「横の速さ」ではなく「進もうとしているか（入力）」で決める★（壁に押し当てても歩く・床の継ぎ目で速さが一瞬0になっても途切れない）
	float m_moveInputDirection = 0.0f;

	//見た目（必殺技イラスト）を担当。新規に所有する
	cls_Object m_ougiIllustration;

	//必殺技イラストが実際に初期化されたかどうか
	bool m_hasOugiIllustration = false;

	//【骨アニメ-1】骨組み（Spine の書き出しがある子だけ読める。無ければ IsLoaded()==false で今まで通り）
	BoneSkeleton m_boneSkeleton;

	//【骨アニメ-2】骨アニメの動き（<キャラ名>_Motion.json。無ければ空＝止まった形で描く）
	BoneMotionSet m_boneMotions;

	//【髪の揺れの時計】最後に揺れを進めてから、ゲームが進んだ固定ステップの数
	//（UpdateVisualState() で1増やし、Draw() で揺れを進めたら0に戻す。局所ストップ・全体ストップ中は増えない＝髪も止まる）
	int m_swayPendingSteps = 0;

	//【まばたき】目の枠（名前が "_eye_Front"・"_eye_Back" で終わる枠。骨組みを読んだ時に集める。無い子は空＝瞬かない）
	std::vector<std::string> m_eyeSlots;
	//【まばたき】次にまばたきするまでの残りフレーム（固定ステップで減らす。ヒットストップ中は止まる）
	int m_blinkWaitFrames = 0;
	//【まばたき】目を閉じている残りフレーム（0なら開いている）
	int m_blinkCloseFrames = 0;
	//【まばたき】まばたきの間隔を散らす乱数
	std::mt19937 m_blinkRng{ std::random_device{}() };

	//【まばたき】このステップのまばたきを進める（UpdateVisualState() から呼ぶ）
	void UpdateBlink(void);

	//【骨アニメ-2】骨で描く時の動きと経過フレームを選ぶ（段の動き → 見た目の状態の動き → Idle の順。無ければ nullptr）
	const BoneMotion* SelectBoneMotion(int& outElapsedFrame) const;

public:
	//【骨アニメ-1】骨で描くか（Debug の F4 で切り替える確認用。初期値は切）
	//【骨アニメ-4】段・状態に骨アニメがある時は、切でも骨で描く。入にすると、動きの無い段・状態も止まった姿の骨で描く（見比べ用）
	static bool s_drawWithBones;

	//【骨アニメ-3a】エディタのプレビュー：active の間は、ゲームの時計ではなく、エディタが選んだ動き（番号）とフレームで骨描きする
	//★動きはポインタでなく番号で持つ★（キャラ切替・読み直しで動きの一覧が作り直されても、指す先が消えないように）
	struct BonePreview
	{
		bool active = false;  //エディタが開いているか
		int motionIndex = -1; //動きの番号（-1＝止まった形）
		int frame = 0;        //見せるフレーム
		int onionPrevFrame = -1; //【骨アニメ-3b】オニオンスキン：薄く重ねる前のフレーム（-1＝出さない）
		int onionNextFrame = -1; //【骨アニメ-3b】オニオンスキン：薄く重ねる後ろのフレーム（-1＝出さない）
		std::vector<std::string> hiddenSlots; //【骨アニメ-追加②】エディタで隠した枠（R_ を外した名前）
		bool showImages = true;               //【骨アニメ-追加②】絵を描くか（「絵」の切り替え）
		float imageAlpha = 1.0f;              //【骨アニメ-追加②】今の姿の絵の濃さ（オニオンスキンには掛けない）
	};
	static BonePreview s_bonePreview;

	//【骨アニメ-3a】エディタが触る物（骨組み・動き・キャラ名・向き）。骨組みが無ければ skeleton が nullptr
	struct BoneEditTarget
	{
		BoneSkeleton* skeleton = nullptr;
		BoneMotionSet* motions = nullptr;
		std::string charaKey;
		bool facingRight = true;
		int charaIndex = -1; //【骨アニメ-4】キャラ番号（Act17 の段のデータ＝判定の帯・4点を引くため。-1＝分からない）
	};
	BoneEditTarget GetBoneEditTarget(void);
};
