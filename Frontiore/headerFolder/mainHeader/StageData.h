#pragma once

//---------------------------------------------
// std::vectorを使うために必要
//---------------------------------------------
#include <vector>

//---------------------------------------------
// 各メンバの型を使うために必要な既存ヘッダ群
// （sceneMainGame.hと同じ階層に置く前提の相対パス）
//---------------------------------------------
#include "../System/Vector.h"         //Vector3を使うために必要
#include "../System/BackGoundPreset.h" //BackgroundPresetIDを使うために必要
#include "../System/cls_Object.h"     //cls_Objectを使うために必要
#include "PlayableCharacter.h"        //PlayableCharacterを使うために必要（旧PlayerActor.hから変更）
#include "EnemyActor.h"               //EnemyActorを使うために必要
#include "TerrainCollider.h"          //TerrainAABBを使うために必要
#include "ProjectileManager.h"        //ProjectileManagerを使うために必要
#include "Character.h"                //Character::CharactersIDを使うために必要
//cls_IsoTopFace / cls_IsoSideFace は第13週-M1で廃止し、立方体クラスへ置き換えた
#include "../System/cls_TerrainCube.h" //地形ブロック描画用の立方体
#include "GimmickData.h"              //StageGimmickDataを使うために必要
#include "PlacementPalette.h"         //
#include "../System/cls_CubeWireframe.h" //手前レイヤーの輪郭線描画用
#include "../System/cls_SkyDome.h"       //【課題】落ち影：スカイドーム
#include "PaletteAssetTable.h"        //第11週-M5：対応表（枠→画像）・PALETTE_SLOT_ARRAY_SIZEを使うために必要
#include "BlockShape.h"               //第11週-M5：枠ごとの形（BlockShape）を使うために必要

#include <array>                      //第11週-M5：std::array（枠ごとの形の配列）を使うために必要
#include "HitStopController.h"        //【AL-3】全体ストップの管理役を持つために必要
#include "Effect/EffectPlayer.h"        //【AL-3 10A1】演出の実行器を持つために必要
#include "Effect/TemporaryMarkDrawer.h" //【AL-3 10A1】仮の印を描く部品を持つために必要
#include "StageSettings.h"              //【第15週-M0】ステージ設定（クリア条件の種類・スタート・ゴール）を持つために必要
#include "ClearCondition.h"             //【第15週-M0】クリア条件の枠組み（ClearCondition）を持つために必要
#include "StageObjective.h"             //【目指す場所の案内】目指す場所（ObjectiveTarget）を返すために必要
#include <memory>                       //【第15週-M0】std::unique_ptr（クリア条件の実体）を使うために必要
#include <optional>                     //【第15週-M0】std::optional（使うゴール）を使うために必要
#include <string>                       //【第15週-M0】std::string（読み捨てた理由）を使うために必要

//【AL-1 Act17】パラメータ調整の窓に渡す、プレイヤーの攻撃の今の状態
struct PlayerAttackDebugInfo
{
	int charaIndex = 0;      //今のキャラの番号（Character::CharactersID を int にしたもの）
	bool isAttacking = false; //攻撃中か
	int stepIndex = -1;      //今の段番号（通常攻撃でなければ -1）
	int stepFrameCount = 0;  //今の段の経過フレーム数
	PlayerActionKind executingKind = PlayerActionKind::None; //【AL-3 10A1】今のアクションの種類
	float smashCooldownRemainingSeconds = 0.0f;              //【AL-3 10A1】スマッシュのクールダウンの残り（秒）
	bool isPostHitInvincible = false;                        //【AL-5 11A2】被弾後の無敵中か
	bool isActionInvincible = false;                         //【AL-5 11A2】アクション中の無敵か（レイヤー間移動中）
	int chaseTravelFrames = 0;                               //【AL-5 11A1】実行中のチェイスの移動フレーム数（実行中の1行の補正に使う）
	bool hasChaseCandidate = false;                          //【AL-5 11A1】今チェイスを出せて、候補がいるか（P3の押せる条件）
};

//【AL-6 13A1】StageData::Load() でのプレイヤーの初期化の種類
//Full：今まで通り PlayableCharacter::Init()（やり直し・エディタへ戻る・シーン切替。ゲージも0）
//Respawn：キャラデータはそのまま、命ごとの状態だけを開始座標で戻す（死亡・落下の復活。ゲージは残す）
//※番号は保存しないので、明示しない。Act17にも登録しない（列挙型は登録しない共通ルール）
enum class PlayerInitMode
{
	Full,
	Respawn,
};

//---------------------------------------------
// sceneMainGameから「ステージの実データ」を切り出したクラス
// （2026/08/09 設計確定：StageDataクラス構想）
//---------------------------------------------
class StageData
{
public:
	//シーン開始時に一度だけ呼ぶ初期化（見た目用オブジェクト・projectileManagerの初期化）
	void Init(void);

	//毎フレーム固定更新（プレイヤー物理・弾更新・当たり判定）
	void FixedUpdate(float dt);

	//ステージの内容を描画する（Block→Player→攻撃判定→敵判定→弾の順）
	void Draw(void);

	//シーン終了時の解放処理
	void Uninit(void);

	//テストプレイ用の一時保存ファイルからステージを読み込む。成否をboolで返す
	//ステージを読み込む。成否をboolで返す
	//path省略時は従来通りTESTPLAY_SAVE_PATH（テストプレイ用）を読み込む
	//タイトルからの直接プレイ時はSAVE_PATH（本番用）を明示的に渡す
	//【AL-6 13A1】プレイヤーの初期化の種類（mode）を足した。★既定は Full★（今までの呼び出しは1つも書き換えない）
	//C++の補足：「= PlayerInitMode::Full」は既定引数。呼ぶ側が省略すると、この値が入る
	//（既定値は宣言（.h）にだけ書き、定義（.cpp）には書かない。両方に書くとコンパイルエラーになる）
	bool Load(const std::string& path = TESTPLAY_SAVE_PATH, PlayerInitMode mode = PlayerInitMode::Full);

	//プレイ中断時の完全リセット処理（第5週-M3方針）
	void Reset(void);

	//デバッグ用：Ctrl+J押下時のJSON出力（第6週-M3機能をそのまま移設）
	void ExportDebugJson(void) const;

	//カメラの追従（sceneMainGame側の camera.FollowTo()・SnapCameraToPlayer()）用。プレイヤーの見た目上の位置だけを外部に渡す
	//【AL-5 11A2】旧 GetPlayerPos()（SnapTo() 専用だった）を置き換えた
	//レイヤー間移動中は部品の見た目上の位置（出発→到着の直線）なので、カメラのXYも滑らかに追う
	Vector3 GetPlayerVisualPos(void) const;

	//【第16週-M2】この固定ステップが全体ストップで止まったか（sceneMainGame が、カメラのXYを寄せるかの判断に使う）
	//FixedUpdate() の一番最初で false にし、全体ストップで return する直前で true にする（単位は固定ステップ1回分）
	bool WasGlobalStoppedThisStep(void) const { return m_wasGlobalStoppedThisStep; }

	//【第16週-M2】カメラをプレイヤーへ即座に合わせる（XY・Z。滑らせない）
	//インゲーム開始（sceneMainGame::SceneTrans()）・やり直し（RestartStage()）・復活（RespawnPlayer()）から呼ぶ
	//将来、ストーリーの会話シーンから本編へ戻る時（St2）もこれを呼ぶ
	void SnapCameraToPlayer(void);

	//【第16週-M2】カメラに平行（見下ろし角度0）を求めている物があるか
	//今は必殺技のカメラ演出だけ。★将来、平行を求める演出を足す時は、ここに || で1行足す★（カメラ側は触らない）
	bool IsFlatCameraRequested(void) const { return m_isOugiCameraActive; }

	//sceneMainGame側のPlayerHPDraw()用。プレイヤーの現在HPを渡す
	int GetPlayerHP(void) const;

	//sceneMainGame側のPlayerHPDraw()用。プレイヤーの最大HPを渡す
	int GetPlayerMaxHP(void) const;

	//【AL-3 10A1】sceneMainGame側のSmashCooldownDraw()用。スマッシュのクールダウンの残りの割合（1＝始めたばかり、0＝使える）・残り秒
	float GetSmashCooldownRatio(void) const { return playerController.GetSmashCooldownRatio(); }
	float GetSmashCooldownRemainingSeconds(void) const { return playerController.GetSmashCooldownRemainingSeconds(); }

	//【AL-5 11A2】sceneMainGame側のSlideCooldownDraw()用。スライドのクールダウンの残りの割合・残り秒
	float GetSlideCooldownRatio(void) const { return playerController.GetSlideCooldownRatio(); }
	float GetSlideCooldownRemainingSeconds(void) const { return playerController.GetSlideCooldownRemainingSeconds(); }

	//【AL-6 13A1】sceneMainGame側のOugiGaugeDraw()用。必殺技のゲージの割合（0〜1）・今の値・最大値・満タンか
	float GetOugiGaugeRatio(void) const { return playerController.GetOugiGaugeRatio(); }
	float GetOugiGaugeValue(void) const { return playerController.GetOugiGaugeValue(); }
	float GetOugiGaugeMax(void) const { return playerController.GetOugiGaugeMax(); }
	bool IsOugiGaugeFull(void) const { return playerController.IsOugiGaugeFull(); }

	//【AL-6 13A1】開発用：必殺技のゲージを満タンにする（Act17の「ゲージを満タンにする」）
	void DebugFillOugiGauge(void) { playerController.DebugFillOugiGauge(); }

	//【AL-7 A2】プレイヤーのアニメーションのシートを読み直す（Act17の「アニメーションを読み直し」の後）
	void ReloadPlayerAnimationSheets(void) { playerController.ReloadAnimationSheets(); }

	//sceneMainGame側のPlayerDraw()用。プレイヤーの向きだけを外部に渡す
	bool IsPlayerFacingRight(void) const;

	//sceneMainGame側のPlayerDraw()用。charaData配列の添え字として使うキャラIDを渡す
	Character::CharactersID GetPlayerCharaID(void) const;

	//【第18週-M4 キャラ選択】次の Load() で作るプレイヤーの子を決める（ロードの前に呼ぶ。決めた子は次に変えるまで残る＝今までの持ち越しと同じ）
	void SetPlayerCharaID(Character::CharactersID charaID) { PlayerCharaID = charaID; }

	//【第13週-M2】プレイヤーの所属レイヤーを取得する（カメラZの算出に使う）
	LayerID GetPlayerLayerID(void) const { return playerController.GetLayerID(); }

	//【第21週-M6 掛け合い】プレイヤーの描画の奥行き（ピクセル。頭の上の吹き出しを画面に写すのに使う。読むだけ）
	//【第21週-M6 掛け合い③】会話の印に触れたかを見るための、判定上の位置・大きさ・スロット（読むだけ。ゴールの判定と同じ値）
	Vector3 GetPlayerHitPos(void) const { return playerController.GetPos(); }
	Vector3 GetPlayerHitSize(void) const { return playerController.GetSize(); }
	DepthID GetPlayerDepthID(void) const { return playerController.GetDepthID(); }

	//（depth を移る途中の見た目の補間は入れない。吹き出しの位置には、移る先のスロットの奥行きで足りる）
	float GetPlayerDrawZ(void) const { return SlotToWorldZ(playerController.GetLayerID(), playerController.GetDepthID()); }

	//sceneMainGame側のPlayerDraw()用。playerControllerがprivateのため公開の橋渡し関数を用意する
	void DrawPlayer(void);

	//デバッグ用：F6キー押下時に、PlayerCharaIDをCAESIUS⇄NOIRでトグルする（【AL-3】C → F6）
	//（ヘッダ宣言自体は#ifdef _DEBUGで囲まない。既存のExportDebugJson()と同じ作法）
	//【AL-6 13A1】旧 DebugToggleTestCharacter() を置き換えた。実行中のアクション・先行入力・方向受付・レイヤー移動の部品は破棄し、
	//位置・レイヤー・depth・クールダウン・ゲージは保持する（HPは新しい最大HPで切る）
	void DebugSwitchCharacter(void);

	//sceneMainGame側のcamera.SetStageSize()用
	int GetStageWidth(void) const;
	int GetStageHeight(void) const;

	//ステージのクリア条件を満たしたかを取得する
	//（sceneMainGame側がこの値を見て、RESULTシーンへの遷移を判断する）
	//【第15週-M0】中身を「クリア条件の枠組み（m_clearCondition）に満たされたかを聞くだけ」に乗せ替えた
	//（敵全滅の判定の中身は DefeatAllEnemiesCondition へ移した。v5以下のファイルでは今までと同じ結果になる）
	bool IsCleared(void) const;

	//【第15週-M0】クリアが成立した瞬間を1回だけ受け取る（取り出すと消える）
	//sceneMainGame がテストプレイの「クリア！」のトースト・エディタへ戻る待ち時間を始めるのに使う
	//★本番のゴール到達時のキャラ演出は、将来ここ（クリアが成立した瞬間）に差し込む★
	bool ConsumeClearedMoment(void) {
		const bool happened = m_hasPendingClearedMoment;
		m_hasPendingClearedMoment = false;
		return happened;
	}

	//【第15週-M0】読み込んだステージ設定（テストプレイ開始時の注意トーストの判断に使う）
	const StageSettings& GetStageSettings(void) const { return m_stageSettings; }

	//【第15週-M0】読み込み時の確認で読み捨てたマーカーの理由（テストプレイ開始時のトーストに使う）
	const std::vector<std::string>& GetStageSettingsWarnings(void) const { return m_stageSettingsWarnings; }

	//ステージ上に配置されている敵の総数を取得する（残り敵数UIの分母用）
	int GetTotalEnemyCount(void) const;

	//ステージ上で、まだ撃破されていない敵の数を取得する（残り敵数UIの表示値そのもの）
	int GetAliveEnemyCount(void) const;

	//【目指す場所の案内】今目指す場所（無ければ空）。読むだけ（ステージの中身は書き換えない）
	//クリア条件ごとの決め方は switch に1行ずつ（ゴール到達＝使うゴールの働く範囲の中心、敵全滅＝一番近い生きている敵）
	//クリアした後は空（案内を消す）
	std::optional<ObjectiveTarget> FindObjectiveTarget(void) const;

	//【AL-1 Act17】パラメータ調整の窓の「実行中」の表示・P1の縦線・P3の押せる条件に使う、攻撃の今の状態
	PlayerAttackDebugInfo GetPlayerAttackDebugInfo(void) const;

	//【骨アニメ-3a】骨アニメのエディタが触る物（プレイヤーの骨組み・動き）を渡す（開発用）
	PlayableCharacter::BoneEditTarget GetBoneEditTarget(void) { return playerController.GetBoneEditTarget(); }

	//【AL-1 Act17 P3】「この段を実行」の要求を受け付ける（要求の印を立てるだけ）
	//次の FixedUpdate() の通常攻撃の入力処理の直後で1回だけ消費する（敵・ギミック・弾の一覧が要るため）
	//一時停止中は FixedUpdate() が呼ばれないので、1F送りした時に消費される
	void RequestDebugAttackStep(int stepIndex) { m_debugAttackStepRequest = stepIndex; }

	//【AL-1 Act17 P4】判定を常に表示する段を設定する（-1＝表示しない）。窓が毎フレーム渡す
	void SetDebugPreviewStep(int stepIndex) { m_debugPreviewStep = stepIndex; }

	//【AL-3】全体ストップを要求する（次の FixedUpdate() の最初から効く）
	//AL-3では呼ぶ側が無いので、パラメータ調整の窓の開発用ボタン「全体ストップ」から呼ぶ
	void RequestGlobalStop(int frames) { m_hitStopController.Request(frames); }

	//【AL-3 10A3】開発用：「一番近い敵を奥へ／手前へ飛ばす」の要求を受け付ける（要求の印を立てるだけ）
	//direction：+1＝奥へ、−1＝手前へ（それ以外は無視）
	//次の FixedUpdate() の弾の更新の後で1回だけ消費する（敵の更新の後なので、飛ばし始めたフレームには進まない）
	void RequestDebugLaunch(int direction) { m_debugLaunchDirection = direction; }

	//===== 【AL-3 10A1】演出・スマッシュの開発用 =====
	//演出の時計：1描画フレームに1回呼ぶ（sceneMainGame::FrameUpdate() から。Act17の一時停止中は呼ばれない）
	//全体ストップ・局所ストップでは止まらない（FixedUpdate() とは別の時計）
	//【AL-6 13A2】1枚絵の表示の残り・ゲージが光る残りもここで減らす（中身を StageData.cpp へ移した）
	void AdvanceEffects(void);

	//【第16週-M3】再生中の演出の画面の揺れの合計（マス）。sceneMainGame::Draw() がピクセルに直してカメラへ渡す
	Vector2 CalcCameraShakeOffsetCells(void) const;

	//【AL-6 13A2】画面に貼り付く物（必殺技の1枚絵・仮の帯）を描く。sceneMainGame::Draw() のフェーズ④（正射影・深度なし）から呼ぶ
	//歪まず、カメラと一緒に動かない（UIと同じく、カメラのXYを足して画面の中央に置く）
	void DrawScreenOverlay(void);

	//【AL-6 13A2】sceneMainGame側のOugiGaugeDraw()用。ゲージが光っている間か（満タンでない時に必殺技ボタンを押した）
	bool IsOugiGaugeFlashing(void) const { return m_ougiGaugeFlashFramesLeft > 0; }

	//P2：プレイヤーの位置で演出を再生する（演出は描画側の物なので、窓の要求を受けた sceneMainGame がそのまま呼んでよい）
	void PlayEffectAtPlayer(int effectID);

	//P3：「この技を実行」（スマッシュ）の要求を受け付ける（要求の印を立てるだけ。次の FixedUpdate() の攻撃入力の所で1回だけ消費）
	void RequestDebugSmash(void) { m_isDebugSmashRequested = true; }

	//P4：スマッシュの判定を常に表示するか。窓が毎フレーム渡す
	void SetDebugPreviewSmash(bool isEnabled) { m_isDebugPreviewSmash = isEnabled; }

	//開発用：スマッシュのクールダウンを0にする
	void DebugResetSmashCooldown(void) { playerController.DebugResetSmashCooldown(); }

	//【AL-5 11A1】P3：チェイスを実行する要求（要求の印を立てるだけ。次の FixedUpdate() の攻撃入力の所で1回だけ消費。候補がいる時だけ始まる）
	void RequestDebugChase(void) { m_isDebugChaseRequested = true; }

	//【AL-5 11A1】P4：チェイスの判定を常に表示するか。窓が毎フレーム渡す
	void SetDebugPreviewChase(bool isEnabled) { m_isDebugPreviewChase = isEnabled; }

private: //型
	//【AL-3】このフレームのアクションの入力（押した瞬間）を1つにまとめたもの
	//ジャンプ・depth移動・攻撃入力は、GetInputTrigger() を直接読まず、全てこれを見る
	//（「本物のキー」と「止まっている間に覚えていた入力」を、後の処理が区別せずに扱えるようにするため）
	//11A2・13A2で slide・ougi を足す（【AL-5 11A2】slide を足した）
	struct FrameActionInput
	{
		bool slide = false;          //【AL-5 11A2】スライドボタン
		bool ougi = false;           //【AL-6 13A2】必殺技ボタン
		bool smash = false;          //スマッシュボタン（動作は10A1）
		bool normalAttack = false;   //通常攻撃
		bool jump = false;           //ジャンプ
		int vertical = 0;            //上下（+1：上＝奥、−1：下＝手前、0：なし）
		bool isResumedFrame = false; //止まっている状態から再開した最初のフレームか
	};

	//【AL-3】止まっている間（局所ストップ中・全体ストップ中）に押された入力を、ボタンごとに1回分だけ覚える入れ物
	//11A2・13A2で slide・ougi を足す（【AL-5 11A2】slide を足した）
	struct HeldInputs
	{
		bool slide = false;        //【AL-5 11A2】スライドボタン
		bool ougi = false;         //【AL-6 13A2】必殺技ボタン（★押した瞬間にゲージが満タンの時だけ覚える★。満タンでなければその場で光らせる）
		bool smash = false;        //スマッシュボタン
		bool normalAttack = false; //通常攻撃
		bool jump = false;         //ジャンプ
		int lastVertical = 0;      //最後に押された上下（+1・−1・0）
	};

	//【AL-5 11A2】depth移動の記録（スライドの「直前のdepth移動の取り消し」に使う。仕様書3-3）
	//記録は最後の1回だけ持つ（新しいdepth移動で上書きする）
	struct DepthMoveRecord
	{
		bool isValid = false;                   //記録があるか
		int frame = 0;                          //depth移動したフレームの番号（m_gameFrameCount）
		DepthID fromDepth = DepthID::Depth_Middle; //移動する前のdepth（取り消す時に戻す先）
		int direction = 0;                      //移動した向き（+1＝奥、−1＝手前。スライドの方向と同じなら「その上下による移動」とみなす）
	};

	//【AL-5 11A2】スライドの要求（方向が決まってまだ実行していない・先行入力）
	//方向は決まった瞬間に覚える。取り消しは実行する瞬間に行う（ここには「戻すdepth」を覚えるだけ）
	//※2026/10/08 ルール2を「Nフレームの方向の受付」から「スライドボタンを押している間の上下」に変えたので、受付中の状態は持たない
	struct SlideRequest
	{
		bool hasDirection = false;         //方向が決まって、まだ実行していない
		bool isBuffered = false;           //先行入力として PlayerActor に覚えさせた（実行の知らせを待っている）
		int direction = 0;                 //方向（+1＝奥、−1＝手前）
		int pressFrame = 0;                //押したフレームの番号（m_gameFrameCount）
		bool cancelDepthMove = false;      //実行する瞬間に、直前のdepth移動を取り消すか
		DepthID depthToRestore = DepthID::Depth_Middle; //取り消す時に戻すdepth
	};

private: //関数
	//【AL-3】このフレームのアクションの入力を作る（FixedUpdate() の先頭で1フレーム1回だけ呼ぶ）
	//isPlayerStopped：このフレーム、プレイヤーが止まっているか（局所ストップ中、または全体ストップ中）
	//止まっている間：押した瞬間を覚えるだけで、何も入っていない入力を返す
	//再開した最初のフレーム：覚えた物から優先順で1つだけ入れて返し、覚えた物を全て消す
	//普段：本物のキーの押した瞬間をそのまま入れて返す
	FrameActionInput BuildFrameActionInput(bool isPlayerStopped);

	//【AL-3 10A3】開発用の「一番近い敵を飛ばす」要求を処理する（FixedUpdate() の弾の更新の後で呼ぶ）
	//プレイヤーに一番近い（X座標の差が最小の、撃破・退場・吹っ飛び移動中でない）敵に、吹っ飛び移動を始める
	//【AL-3 10A1】本番と同じ行き先の決め方を使う（【AL-4 10A2】塞がっていれば壁ドン。始められなければ何もしない）
	void ProcessDebugLaunchRequest(const std::vector<TerrainAABB>& terrainList);

	//【AL-3 10A1】敵が覚えた当たりの演出を取り出し、その敵の被弾矩形の中心で再生する（FixedUpdate() の弾の更新の後で呼ぶ）
	//★ProcessPendingLaunches() より前に呼ぶこと★（吹っ飛び移動を始めると、判定上の位置が到着側へ移るため）
	void PlayPendingHitEffects(void);

	//【AL-6 13A1】必殺技のゲージを集める（FixedUpdate() の弾の更新の直後・死亡と落下の判定の前で、1フレーム1回だけ呼ぶ）
	//全ての敵の「このフレームに入った重み」を取り出し（記録は空になる）、出どころごとに倍率を掛けて合計し、
	//時間経過の分（スイッチがオンの時だけ 量×dt）を足して、ゲージへ足す。必殺技の出どころはここで除く
	//（命中は近接・弾・壁ドンと巻き込みとフレームのあちこちで起きるので、集めるのは1か所にする。全体ストップ中はここまで来ないので止まる）
	void CollectOugiGauge(float dt);

	//【AL-3 10A1】状態に付く印：スマッシュの方向受付中、プレイヤーの上に奥／手前を示す仮の印を描く（Draw() のフェーズ③）
	void SmashDirectionMarkDraw(void);

	//【AL-3 10A1】スマッシュで覚えた吹っ飛ばしの要求を、敵ごとに取り出して処理する（FixedUpdate() の弾の更新の後で呼ぶ）
	//【AL-4 10A2】飛べれば StartLaunch()、塞がっていれば壁ドン（StartWallSlam()）。壁ドンを始められなければノックバック＋ログ
	void ProcessPendingLaunches(const std::vector<TerrainAABB>& terrainList);

	//【AL-4 10A2】行き先を決め、飛べれば吹っ飛び移動、塞がっていれば壁ドンを始める（本番と開発用の両方から使う）
	//始められたらtrue。壁ドンを始められなかった時はfalse（呼んだ側がノックバック等にする）
	bool StartLaunchOrWallSlam(EnemyActor& enemy, const LaunchRequest& request, const std::vector<TerrainAABB>& terrainList);

	//【AL-3 10A1】吹っ飛ばしの行き先を決める（当たった瞬間に一度だけ。仕様書4-13）
	//到着＝方向のレイヤー（奥＝+1、手前＝−1）の同じdepth、横＝出発のX＋飛ばす向き×launchOffsetX、縦＝飛行の高さ
	//飛行の高さの候補は「出発時の高さ」「1マス上」。出発時を優先し、途中の4スロット＋到着地点が全部空いている方を使う
	//【AL-4 10A2】TryDecideLaunchDestination() の結果を広げ、塞がっていた時の情報（壁）も返す形にした
	//・両方の高さで塞がっていたら、出発時の高さで最初に塞がったスロットを壁とする
	//・隣のレイヤーが無い（一番奥で奥へ・一番手前で手前へ）時も壁（出発のXのまま、レイヤーの端のスロットまで調べる）
	LaunchDecision DecideLaunch(const EnemyActor& enemy, const LaunchRequest& request,
		const std::vector<TerrainAABB>& terrainList) const;

	//【AL-4 10A2】その位置・スロットで、敵の大きさの箱と重なる反射壁を探す（地形一覧とは別に、ギミックの一覧の反射壁だけを見る）
	//重なった最初のギミックの番号（ギミックの一覧の添字）を返す。無ければ −1
	int FindOverlappingReflectWall(float x, float y, const Vector3& size, LayerID layer, DepthID depth) const;

	//【AL-4 10A2】壁ドンの段取りを作る（行き先を決めた時＝当たった瞬間に全て決める。仕様書2-4・2-6〜2-8）
	//反射壁なら reflectDirection・powerModifier を読む（向き(0,0)は簡易な壁、powerModifier が負なら0。どちらもログ）
	WallSlamPlan BuildWallSlamPlan(const EnemyActor& enemy, const LaunchRequest& request, const LaunchDecision& decision,
		const std::vector<TerrainAABB>& terrainList) const;

	//【AL-4 10A2】「壁に着いた」敵を処理する（FixedUpdate() の敵の更新のループの直後で呼ぶ）
	//壁の演出 → 全体ストップの要求 → 壁ドンの重み（ApplyWeight() を直接） → 撃破なら壁の所へ移す／そうでなければ段階2を始める
	void ProcessWallArrivals(void);

	//【AL-4 巻き込み】巻き込める印の立った敵（飛んでいる側）と、他の全ての敵（巻き込まれる側）を調べる
	//（FixedUpdate() の ProcessWallArrivals() の直後で呼ぶ。仕様書3-2・図AL4-4）
	//相手が CanBeHitBy(Involve) → この飛行でまだ巻き込んでいない → XYが重なる（見た目上の位置と被弾矩形）
	//→ 見た目上のZに一番近いスロットが相手のスロット、の全てを満たせば巻き込む（相手の NotifyHit()）
	void ProcessInvolvement(void);

	//【AL-3 10A1】吹っ飛ばしの経路の1か所（位置・スロット）が塞がっているか
	//ステージの範囲外、または地形一覧と（敵の当たり判定の大きさで）重なっていれば塞がっている
	bool IsLaunchPointBlocked(float x, float y, const Vector3& size, LayerID layer, DepthID depth,
		const std::vector<TerrainAABB>& terrainList) const;

	//===== 【AL-5 11A2】レイヤーを渡る（土台） =====
	//今フレームのカメラZを求める（図全体-8。13A2の必殺技の画面判定でも使う）
	//レイヤー間移動中：出発のレイヤーのZ → 到着のレイヤーのZを、部品の進み具合にスムーズステップを掛けて補間する
	//移動していない時：判定上のレイヤーのZ
	float CalcCurrentCameraLayerZ(void) const;

	//プレイヤーをその位置・スロットに置けるか（仕様書2-10。スライドの着き先・チェイスの再出現位置で共通）
	//・ステージの左右の端・上下の端（上はステージの高さ、下は落下判定の高さ）の外なら置けない
	//・判定①埋まらないか：体の箱を placeOverlapTolerance だけ縮めた箱が、地形一覧と重ならない
	//・判定②嵌らないか：左右・上下の軸ごとに、両側の幅 placeClearanceMargin の細い箱が両方とも地形に重なれば嵌る（置けない）
	bool CanPlacePlayerAt(LayerID layer, DepthID depth, Vector2 pos, const std::vector<TerrainAABB>& terrainList) const;

	//スライドを実行する（仕様書3-1。request.direction：+1＝奥へ、−1＝手前へ）
	//・ignoreCooldown でなく、クールダウン中なら捨てる（先行入力の実行の瞬間など。消費しない）
	//・取り消し：request.cancelDepthMove で、記録のフレームが押したフレームより後でなければ、depthを戻した位置から出発する
	//着き先＝隣のレイヤーの同じdepth・XYは今の位置のまま。「今の高さ」→「1マス上」の順で置けるかを試す
	//置ければ、攻撃中なら段を終え、消える瞬間の演出を出して移動を始め、クールダウンを始める（ignoreCooldown なら始めない）
	//置けない・端のレイヤーなら不発（行けない印。クールダウンを消費しない・取り消しもしない）
	//移動を始めたらtrue
	bool TryExecuteSlide(const SlideRequest& request, bool ignoreCooldown, const std::vector<TerrainAABB>& terrainList);

	//【AL-5 11A2】スライドボタンと上下から、スライドの方向を決める（フレームの先頭。depth移動より前に呼ぶ。仕様書3-2）
	//isSlidePressed：このフレームにスライドボタンが押されたか（★クールダウン中の押下は含めない＝完全に無視★）
	//isSlideModifierActive：スライドボタンを押している間か（クールダウン中は false）
	//・押した瞬間：上下が押されていればその方向（ルール1・3）。押されていなければ何もしない
	//・押している間：上下が押されたらその方向（ルール2。2026/10/08 変更：Nフレームの受付 → 押している間）
	//方向が決まった時、スマッシュの方向受付中なら、同じ方向をスマッシュにも設定する（上下の共有）
	void UpdateSlideDirectionInput(const FrameActionInput& frameInput, bool isSlidePressed, bool isSlideModifierActive);

	//【AL-5 11A2】スライドボタンを押した瞬間の方向を決める（ルール1・3。決まらなければ0）
	//同じフレームの上下（sameFrameVertical）があればそれ。無ければ今押している上下（両方なら後から押した方）
	int DecideSlideDirectionAtPress(int sameFrameVertical) const;

	//【AL-5 11A2】方向の決まったスライドを、出せれば実行し、出せなければ先行入力にする（攻撃入力の位置で呼ぶ。仕様書3-4・3-5）
	//先行入力のスライドの「実行したい」知らせ（受付ウィンドウ・段の終了・到着）も、ここで実行する
	void ProcessSlideExecution(const std::vector<TerrainAABB>& terrainList);

	//【AL-5 11A2】状態に付く印：スライドボタンを押している間（上下がスライドになる間）、プレイヤーの上に仮の印を描く（Draw() のフェーズ③）
	void SlideDirectionMarkDraw(void);

	//===== 【AL-5 11A1】チェイス =====
	//チェイスの対象になる敵を選ぶ（仕様書4-3。敵の一覧の番号、いなければ −1）
	//候補：吹っ飛び移動中・壁ドンの段階1でない・到着地点で待っていない（対象になっていない）・プレイヤーとの判定上のレイヤー差が1以下
	//対象：プレイヤーと敵の見た目上の位置のXY距離が一番近い敵（同じ距離なら敵の一覧の順）
	//★ボタンを押した時と、対象の印を描く時の両方でこの1つを使う★
	int FindChaseTarget(void) const;

	//チェイスを始める（仕様書4-5）：到着スロット＝敵の判定上のレイヤー・depth、再出現位置を決め、プレイヤーの移動と敵の張り直しを始める
	//再出現位置は「自分の分類 → 通常位置型 → 敵の到着地点と同じX（高さ0）」の順で置けるかを試し、全部だめなら3番目（ログ）
	//始めたらtrue
	bool TryStartChase(int enemyIndex, const std::vector<TerrainAABB>& terrainList);

	//スマッシュボタン（押した瞬間・先行入力の実行）を処理する：候補がいればチェイス、いなければスマッシュ（仕様書4-4・4-8）
	//isBufferedExecution：先行入力の実行の瞬間か（trueなら、出せなければ捨てる）
	//スマッシュかチェイスが始まったらtrue（先行入力として覚えただけ・何も起きなかった時はfalse）
	bool ProcessSmashButton(bool isBufferedExecution, int reservedVertical, const std::vector<TerrainAABB>& terrainList);

	//状態に付く印：チェイスを出せる状況で候補がいる間、今押したら対象になる敵の上に仮の印を描く（Draw() のフェーズ③。毎フレーム選び直す）
	void ChaseTargetMarkDraw(void);

	//演出を、指定した位置（マス）・スロットで再生する（スロットの描画Zを少し手前へ出す。向きはプレイヤーの向き）
	void PlayEffectAtSlot(int effectID, Vector2 pos, LayerID layer, DepthID depth);

	//===== 【AL-6 13A2】必殺技の発動 =====
	//必殺技ボタン（押した瞬間・先行入力の実行）を処理する（攻撃入力の位置。スライドの後・スマッシュボタンの前。図D-3）
	//満タンでない：押した瞬間ならゲージを光らせる（先行入力にもしない）／先行入力の実行の瞬間なら捨てる（光らせない）
	//満タン：今出せれば発動（ExecuteOugi()）、出せなければ先行入力として覚える（先行入力の実行の瞬間なら捨てる）
	//発動したらtrue
	bool ProcessOugiButton(bool isBufferedExecution);

	//必殺技を発動する（押したフレームの処理。図D-4）
	//ゲージを全部使う → OugiData を全部コピー → 画面に映る敵へ一括判定・ギミックを壊す・敵の弾を消す
	//→ 全体ストップを要求（次のフレームから）→ 1枚絵・演出 → 余韻と回復の量をプレイヤーに渡す
	void ExecuteOugi(void);

	//矩形（中心・大きさはマス）が、今フレームのカメラで画面に映っているか（図全体-8。仕様書3-5）
	//worldZ：その矩形を描く描画Z（ピクセル。SlotToWorldZ() と同じ単位。吹っ飛び移動中の敵は見た目上のZ）
	//今フレームのカメラ＝【第16週-M2】XYはプレイヤーの見た目上の位置を cls_Camera::CalcFollowedPos() に通した値（このステップの最後に FollowTo() で来る位置）、Zは CalcCurrentCameraLayerZ()
	//ビュー行列は cls_Camera::CalcViewMatrix()（描画と同じ計算の芯）、射影は Renderer::GetPerspectiveProjectionMatrix()（今の描画モードに関係なく透視投影）。他の物に隠れているかは問わない
	//4隅を射影して w で割り、w が0以下の点は使わない。使えた点の範囲（最小〜最大）が「−1−余裕〜1＋余裕」と重なれば true
	bool IsRectOnScreenThisFrame(Vector2 center, Vector2 size, float worldZ) const;

	//必殺技で飛ばす向き（+1：右、−1：左）を、決め方と敵のXから決める（仕様書3-6の表）
	float DecideOugiDirectionX(float enemyX, OugiKnockbackDirMode mode) const;

	//状態に付く印：撃破の予約中の敵の上に仮の印を描く（Draw() のフェーズ③）
	void DefeatReservedMarkDraw(void);

	//【第13週-M3】ブロック単位の完全埋没判定（描画の最適化用）
	//6方向すべてを他のブロックに囲まれていれば true を返す
	bool IsBlockFullyBuried(LayerID layerID, DepthID depthID, int x, int y) const;

	//【第17週-追加】シースルーのフレームごとの準備（Draw() のフェーズ② の頭、BlockDraw() の前で1回）
	//このフレームでシースルーを使うかを決め（m_isSeeThroughActiveThisFrame）、
	//使うなら穴の中心・半径・縁の幅を求めて Renderer::SetSeeThroughParams() で渡す
	void PrepareSeeThroughForFrame(void);

	//ブロックを表示するためのヘルパー関数（Draw()内部から呼ぶ）
	void BlockDraw(void);

	//注意：PlayerDraw()はここから削除（charaData操作のためsceneMainGame側へ移動）

	//現在攻撃中の判定パネルを描画するヘルパー関数（デバッグ確認用）
	void AttackHitboxDebugDraw(void);

	//【AL-1 Act17】判定の4点から外接矩形を求め、パネルで描く共通部分（AttackHitboxDebugDraw()とP4の両方から使う）
	void DrawHitboxQuadPanel(const std::array<Vector2, 4>& worldPoints, const Vector4_ColorCode& color);

	//【AL-1 Act17 P4】選んでいる段の判定を、攻撃していなくてもプレイヤーの位置・向きで薄く描く
	void HitboxPreviewDebugDraw(void);

	//5A2動作確認用の敵の当たり判定を描画するヘルパー関数（デバッグ確認用）
	void EnemyHitboxDebugDraw(void);

	//背景をパララックス（視差）付きでスクロール描画する
	//（sceneEditor::BgDraw()と同じロジックをStageData用に移植したもの）
	void BackgroundDraw(void);

	//ステージ全体を最初からやり直す（Load(Full)。ゲージも0）
	//【AL-6 13A1】死亡・落下では呼ばなくなった（RespawnPlayer() へ）。将来のステージクリア後・自分でやり直す操作から使う
	void RestartStage(void);

	//【AL-6 13A1】復活（死亡時・画面外落下時の共通処理）：弾を消す → Load(今のパス, Respawn) → カメラZを合わせる
	//ステージは読み込み直し、プレイヤーは命ごとの状態だけ戻す（キャラデータ・ゲージは残す）
	//※残機・チェックポイントを作る時は、この関数の中身だけを書き換える
	void RespawnPlayer(void);

	//ギミックを表示するためのヘルパー関数（Draw()内部から呼ぶ）
	//【AL-2 ギミック描画の3D化】GimmickDraw() を、立方体で描く2つの関数に分けた
	//地形として当たる物（DoesGimmickCollideAsTerrain）＝不透明な立方体＋殻（フェーズ②・ブロックの後で呼ぶ）
	void GimmickDrawOpaque(void);
	//地形として当たらない物＝半透明の立方体・殻なし。反射壁の矢印もここで描く（フェーズ③・今までの GimmickDraw() の位置で呼ぶ）
	void GimmickDrawTranslucent(void);

	//【AL-2 ギミック描画の3D化】ギミック1個分の、描く立方体の中心・大きさ（ピクセル）と、描画スタイル・フェード率を求める
	//（2つの描画関数で同じ計算を使うため1つにまとめた。BlockDraw() と同じ DecideLayerDrawStyle()・CalcLayerFadeRate() を通す）
	struct GimmickCubeTarget {
		Vector3 pos;              //立方体の中心（ピクセル。Zはスロットの中心）
		Vector3 size;             //立方体の大きさ（ピクセル。奥行きは1マス）
		LayerDrawStyle drawStyle; //通常／輪郭だけ／隠す
		float fadeRate;           //レイヤーの減衰率
	};
	GimmickCubeTarget BuildGimmickCubeTarget(const StageGimmickData& gimmick) const;

	//【AL-2 ギミック描画の3D化】反射壁の向きの矢印を、立方体の正面の少し手前に描く（向き(0,0)なら描かない）
	void DrawReflectArrow3D(const StageGimmickData& gimmick, const GimmickCubeTarget& target);

	//===== 【第15週-M0】スタート・ゴール =====
	//使うゴールを決める（Load() の中で1回。ステージの大きさが決まった後）
	//・クリア条件がゴール到達でなければ「ゴール無し」
	//・ゴール到達でゴールがあればそれ、無ければ仮ゴール（足元＝右端から2列目・一番下の行、中層・Middle）
	//・仮ゴールの占有範囲がステージに収まらない（小さすぎる）なら「ゴール無し」としてログ
	void ResolveActiveGoal(void);

	//ゴールに触れたか・スロット違いの点滅をするかを求める（FixedUpdate() の最後、クリア条件の Update() の直前で呼ぶ）
	//XYで働く範囲と重なり、かつスロットの条件（goalSlotMatchMode）を満たせば「触れた」
	//XYでは重なるのにスロットだけ違い、レイヤー間移動中でなければ「点滅」
	void UpdateGoalContact(void);

	//プレイヤーを開始・復活のスロット（m_spawnLayer・m_spawnDepth）に置く（プレイヤーの初期化・復活の直後に呼ぶ）
	//★PlayerActor の初期化は Layer_Default・Depth_Middle に戻すので、その後で上書きする★（PlayerActor 側は書き換えない）
	void ApplySpawnSlot(void);

	//ゴールを描く（Draw() のフェーズ③。使うゴールがある時だけ。働く範囲の大きさで、置いたスロットのZに描く）
	void GoalDraw(void);

	//第11週-M5（M5-11）：対応表から、枠ごとの形（BlockShape）を作り直す（Load()の入れ替えの後で呼ぶ）
	//内蔵・欠損（1件分の情報が無い）・未使用の枠は1マスいっぱい。外部で1件分の情報があればMakeShapeInput→CalcBlockShape
	//★インゲームではフォルダの監視が動かないため、プレイ中に形は変わらない＝ロードのたびに1回作れば足りる★
	void BuildSlotShapes(void);


private: //変数
	//---------------------------------------------
	//ロードしたステージのブロック配置データ
	//---------------------------------------------
	std::vector<int> vecBD_BlockDataList;

	//ステージサイズ（横・縦）
	int EditorSize_WIDTH = 0;
	int EditorSize_HEIGHT = 0;

	//背景プリセットID
	BackgroundPresetID now_BgPresetID = BackgroundPresetID::BG_NONE;

	//プレイヤーの操作・状態
	PlayableCharacter playerController = {}; //旧：PlayerActor playerController = {};

	//地形の当たり判定キャッシュ
	std::vector<TerrainAABB> vecTerrain_StageAABB;

	//5A2動作確認用の仮配置敵リスト
	std::vector<EnemyActor> vecEnemy_TestList;
	//第8週-M5動作確認用の仮配置ギミックリスト
	std::vector<StageGimmickData> vecGimmick_TestList;

	//第11週-M5：対応表（枠→画像）。Load()でファイルから読み、引き直してから入れ替える
	PaletteAssetTable m_paletteTable;

	//第11週-M5（M5-11）：枠ごとの形（描く矩形・当たり判定・透過・切り抜きUV）。Load()のたびにBuildSlotShapes()で作り直す
	//添字はマスの値（枠番号）そのもの。0番・120～127番は使わない（既定値＝1マスいっぱいのまま）
	std::array<BlockShape, PALETTE_SLOT_ARRAY_SIZE> m_slotShapes{};

	//発射されたProjectile（弾）をまとめて管理する
	ProjectileManager projectileManager;

	//スポーン地点のグリッド座標（左上から0列目・0行目のマス）
	static constexpr int SPAWN_GRID_X = 1;
	static constexpr int SPAWN_GRID_Y = 26;

	//直近のLoad()で使用したパスを覚えておく（リスポーン時に同じパスを再利用するため）
	std::string m_currentStagePath = TESTPLAY_SAVE_PATH;

	//実際のスポーン座標（抽象単位）。Load()内でGridToWorld()を使って計算し直す
	Vector3 spawnPos = { 1.0f, 27.0f, 0.0f };

	//プレイヤーのキャラクターID
	Character::CharactersID PlayerCharaID = Character::CharactersID::CAESIUS;

	//地形ブロック表示用（1個を使い回すスタンプ方式）
	cls_Object Obj_TerrainPanel;

	//地形ブロック本体の立方体（第13週-M1）
	//1インスタンスをスタンプ方式で使い回す
	cls_TerrainCube Obj_TerrainCube;

	//【第13週-M3】手前レイヤーの12辺ライン描画用（第13週-M3）
	cls_CubeWireframe Obj_CubeWireframe;

	//背面法アウトラインの殻（第13週-M1）
	//★本体とは別インスタンスにする必要がある★
	//理由1：テクスチャが違う（本体＝ブロック画像 / 殻＝PANEL_PATH）
	//理由2：頂点カラーが違う（本体＝面ごとの陰影入り / 殻＝全面1.0）
	cls_TerrainCube Obj_TerrainCubeOutline;

	//ギミック表示用（1個を使い回すスタンプ方式。種別・状態に応じてSetColorで色を切り替える）
	//【AL-2 ギミック描画の3D化】今は反射壁の矢印の板を描くのに使う（ギミック本体は Obj_GimmickCube で描く）
	cls_Object Obj_GimmickPanel;

	//【AL-2 ギミック描画の3D化】ギミック本体の立方体（Panel.png＝白で初期化し、種類の色を掛ける）
	//★ブロックの Obj_TerrainCube とは別インスタンス★（あちらはブロックの画像で初期化されているため）
	//1インスタンスを全ギミックで使い回す（位置・大きさ・色を変えて描く）
	cls_TerrainCube Obj_GimmickCube;

	//攻撃判定の可視化用パネル
	cls_Object Obj_AttackHitboxPanel;

	//【判定の表示を形通りに】判定の4点をそのまま頂点にした四角形（台形・斜めの四角形も、当たりと同じ形で見える）
	//頂点バッファは1つを使い回す（毎回 4 点を書き換える）。作れなければ今まで通り外側の長方形で描く
	ID3D11Buffer* m_hitboxShapeVB = nullptr;
	bool m_hitboxShapeVBTried = false;
	bool DrawHitboxQuadShape(const std::array<Vector2, 4>& worldPoints, const Vector4_ColorCode& color, float drawZ);

	//敵の当たり判定可視化用パネル
	cls_Object Obj_EnemyHitboxPanel;

	//クリアログを1回だけ出すためのフラグ（毎フレーム出力されるのを防ぐ）
	//【第15週-M0】「クリアが成立した瞬間」を見つけるのにも使う（前のフレームまでにクリアしていたか）
	//やり直し（Load(Full)）で戻す。★復活（Load(Respawn)）では戻さない★（クリア条件も一度満たしたら満たされたままのため）
	bool m_hasLoggedClear = false;

	//【第15週-M0】クリアが成立した瞬間の知らせ（ConsumeClearedMoment() で取り出すと消える）
	bool m_hasPendingClearedMoment = false;

	//===== 【第15週-M0】ステージ設定・クリア条件・スタート・ゴール =====
	//読み込んだステージ設定（Load() でファイルから受け取る）
	StageSettings m_stageSettings;

	//読み込み時の確認で読み捨てたマーカーの理由（Load() でファイルから受け取る）
	std::vector<std::string> m_stageSettingsWarnings;

	//クリア条件の実体（Load(Full) で種類から作り直す。復活では作り直さない）
	//C++の補足：std::unique_ptr は「持ち主が1人だけのポインタ」。StageData が消えると自動で delete される
	std::unique_ptr<ClearCondition> m_clearCondition;

	//使うゴール（ResolveActiveGoal() で決める。クリア条件がゴール到達でなければ空）
	std::optional<StageMarkerData> m_activeGoal;

	//今フレーム、ゴールに触れたか（UpdateGoalContact() で毎フレーム求め直す）
	bool m_isTouchingGoal = false;

	//スロット違いの手がかり（点滅）を出すか（UpdateGoalContact() で毎フレーム求め直す。描画が読む）
	bool m_isGoalHintActive = false;

	//点滅の時計（F。演出の時計 AdvanceEffects() で数える＝一時停止中は止まる）
	int m_goalHintFrameCounter = 0;

	//開始・復活のスロット（Load() で決める。スタートが無ければ中層・Middle＝今まで通り）
	LayerID m_spawnLayer = LayerID::Layer_Default;
	DepthID m_spawnDepth = DepthID::Depth_Middle;

	//ステージの左右端（抽象単位のワールドX座標）。Load()内でGridToWorld()を使って計算し直す
	float m_stageMinX = 0.0f;
	float m_stageMaxX = 0.0f;

	//【AL-3 10A1】ステージの上下端（抽象単位のワールドY座標）。Load()内で左右端と同じ変換式で求める
	//（吹っ飛ばしの行き先が、ステージの上下の範囲外かを調べるのに使う）
	float m_stageMinY = 0.0f;
	float m_stageMaxY = 0.0f;

	//画面外落下とみなすY座標（抽象単位）。Load()内でステージ下端から算出し直す
	float m_fallOutOfBoundsY = -999.0f;

	//ステージ下端から、さらに何マス分下に落ちたら「落下」とみなすかの余裕マス数
	static constexpr float FALL_MARGIN_GRID_CELLS = 5.0f;

	//背景プリセットのパラメータ一式（imgPathの参照に使う。sceneEditorと同じ使い方）
	BackGoundPreset BgPreset;

	//背景画像表示用オブジェクト
	cls_Object Obj_Background;

	//背景を少し沈ませるための半透明の黒パネル（静的な奥行き演出）
	cls_Object Obj_BackgroundDepthOverlay;

	//【課題】落ち影：スカイドーム（Debug の窓で切ると、今までの2Dの背景）
	cls_SkyDome Obj_SkyDome;

	//【課題】落ち影：影の描き込み（光のカメラから、影を落とす物の深さを描く。フェーズ① の前）
	//影を落とす物：ブロック・当たるギミックの立方体・プレイヤー・敵（描画の関数をそのまま呼び直す）
	void ShadowPassDraw(void);

	//Obj_Backgroundが初期化済みかどうか（Load()を複数回呼んでも、Uninit漏れ・多重Initを防ぐため）
	bool m_isBackgroundInitialized = false;

	//【第17週-追加】このフレームでシースルーを使うか（PrepareSeeThroughForFrame() が毎フレーム決める）
	//BlockDraw()・GimmickDrawOpaque() が ToOpaqueDrawStyle() に渡す
	bool m_isSeeThroughActiveThisFrame = false;

	//【AL-1 Act17 P3】「この段を実行」の要求（段番号。-1＝要求なし）
	//FixedUpdate()で1回だけ消費する。Load()・Reset()でも -1 に戻す
	int m_debugAttackStepRequest = -1;

	//【AL-1 Act17 P4】判定を常に表示する段（-1＝表示しない）。窓が毎フレーム渡すので戻す必要はない
	int m_debugPreviewStep = -1;

	//【AL-3】全体ストップの管理役（残り・要求）。Load()・Reset() で Clear()
	HitStopController m_hitStopController;

	//【第16週-M2】この固定ステップが全体ストップで止まったか。FixedUpdate() の先頭で毎回 false に戻すので、Load()・Reset() で戻す必要はない
	bool m_wasGlobalStoppedThisStep = false;

	//【第16週-M2】必殺技のカメラ演出中か（図16-15）
	//ExecuteOugi() で立て、全体ストップが明けて余韻が終わったら FixedUpdate() で下ろす。Load()・Reset()・SnapCameraToPlayer() で必ず下ろす
	bool m_isOugiCameraActive = false;

	//【第16週-M2】前回カメラへ渡した平行の要求（変わった瞬間だけログを出すため）。Load()・Reset()・SnapCameraToPlayer() で false
	bool m_wasFlatCameraRequested = false;

	//【AL-3】止まっている間に押された入力（ボタンごとに1回分・最後の上下）。Load()・Reset() で空に戻す
	HeldInputs m_heldInputs;

	//【AL-3】前のフレームでプレイヤーが止まっていたか（再開した最初のフレームを見つけるため）。Load()・Reset() でfalse
	bool m_wasPlayerStopped = false;

	//【AL-3 10A3】開発用：「一番近い敵を飛ばす」の要求（+1＝奥へ、−1＝手前へ、0＝要求なし）。Load()・Reset() で0
	int m_debugLaunchDirection = 0;

	//【AL-3 10A1】演出の実行器（再生中の一覧）。Load()・Reset() で Clear()
	EffectPlayer m_effectPlayer;

	//【AL-3 10A1】仮の印を描く部品（演出の印・状態に付く印で共有）。Init()・Uninit()
	TemporaryMarkDrawer m_markDrawer;

	//【AL-3 10A1 P3】「この技を実行」（スマッシュ）の要求。Load()・Reset() でfalse
	bool m_isDebugSmashRequested = false;

	//【AL-3 10A1 P4】スマッシュの判定を常に表示するか。窓が毎フレーム渡すので戻す必要はない
	bool m_isDebugPreviewSmash = false;

	//【AL-5 11A2】デバッグのQ/E：クールダウンを無視したスライドの要求（+1＝奥へ、−1＝手前へ、0＝要求なし）
	//フレームの先頭で立てるだけにし、攻撃入力の位置（普通のスライドと同じ位置）で1回だけ消費する。Load()・Reset() で0
	int m_debugSlideRequest = 0;

	//【AL-5 11A2】ゲームが進んだフレームの通し番号（全体ストップ中・プレイヤーの局所ストップ中は数えない）。Load()・Reset() で0
	//（止まっている間はdepth移動が起きないので、その時間で「直近Nフレーム」の窓が縮まないようにするため）
	int m_gameFrameCount = 0;

	//【AL-5 11A2】最後のdepth移動の記録。Load()・Reset() で無効へ
	DepthMoveRecord m_lastDepthMove;

	//【AL-5 11A2】スライドの要求（受付中・方向決定済み・先行入力）。Load()・Reset()・キャラ切替で空に戻す
	SlideRequest m_slideRequest;

	//【AL-5 11A2】最後に押された上下（+1・−1。ルール3「両方押されていれば後から押した方」に使う）。Load()・Reset() で0
	int m_lastPressedVertical = 0;

	//【AL-5 11A2】スライドボタンを押している間か（クールダウン中はfalse）。FixedUpdate() の最初で毎フレーム求め直す（印の描画にも使う）
	bool m_isSlideModifierActive = false;

	//【AL-5 11A1 P3】チェイスを実行する要求。Load()・Reset() でfalse
	bool m_isDebugChaseRequested = false;

	//【AL-5 11A1 P4】チェイスの判定を常に表示するか。窓が毎フレーム渡すので戻す必要はない
	bool m_isDebugPreviewChase = false;

	//【AL-6 13A2】必殺技の1枚絵の表示の残り（F。演出の時計で数える）。Load()・Reset() で0
	int m_ougiImageFramesLeft = 0;

	//【AL-6 13A2】ゲージが光る残り（F。演出の時計で数える）。Load()・Reset() で0
	int m_ougiGaugeFlashFramesLeft = 0;

	//【AL-6 13A2】1枚絵が無い（パスが空・読み込みに失敗）時の仮の板（画面の中央を横切る半透明の帯）。Init()・Uninit()
	//★1枚絵そのものは PlayableCharacter が持つ★（キャラの初期化・キャラ切替の時に1回だけ読み込む）
	cls_Object Obj_OugiBand;
};