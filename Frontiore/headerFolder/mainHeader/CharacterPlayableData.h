
#pragma once

#include "Character.h"      //Character::CharactersIDを使うために必要
#include "ComboData.h"       //ComboDataを使うために必要
#include "../System/Vector.h" //Vector3を使うために必要

#include <string> //画像パスの保持にstd::stringを使うために必要

//【AL-7 A1】ActionSpriteData（画像パス＋分割数）は AnimationData.h へ移し、アニメーションのシートの部分として使い直した
//ActionSpriteType（実項目ゼロの番兵だけで、使われていなかった）は消した

//【AL-3 10A1】スマッシュのクールダウンの既定値（秒）。全キャラ共通
constexpr float SMASH_COOLDOWN_SECONDS_DEFAULT = 3.0f;

//【AL-3 10A1】スマッシュのデータ（段1つ＋クールダウン）
//段の項目は通常攻撃の段と同じ（ComboStepData）。判定タイプも通常攻撃と同じく自由に選べる
struct SmashData
{
	ComboStepData step;                                     //スマッシュの段（段番号は0）
	float cooldownSeconds = SMASH_COOLDOWN_SECONDS_DEFAULT; //クールダウン（秒）。スマッシュが出た時点で始まる（空振りでも消費）
};

//【AL-3 10A1】全キャラ共通の仮のスマッシュを作る（26人分の初期化で使う。数値は全て仮）
SmashData MakeDefaultSmashData(void);

//【AL-5 11A2】スライドのデータ（キャラごとの上書きの組と演出ID）
//移動フレーム数・クールダウンは、ActionTuningの共通値を既定とする上書きの組（★初期化時に共通値をコピーしない★）
//使う瞬間に ResolveTuning(上書きの印, この値, 共通値) で決める
struct SlideData
{
	bool overrideTravelFrames = false; //移動フレーム数を上書きするか（しない時は defaultSlideTravelFrames）
	int travelFrames = 0;              //移動フレーム数（F）
	bool overrideCooldown = false;     //クールダウンを上書きするか（しない時は defaultSlideCooldownSeconds）
	float cooldownSeconds = 0.0f;      //クールダウン（秒）
	int vanishEffectID = 0;            //消える瞬間の演出ID（0ならキャラの effectID）。Act17には登録しない
	int appearEffectID = 0;            //現れる瞬間の演出ID（0ならキャラの effectID）。Act17には登録しない
};

//【AL-5 11A1】チェイスの再出現の分類（敵の到着地点から見て、どこに現れるか）
//※Act17には登録しない（列挙型は登録しない共通ルール）。番号も保存しないので明示しない
//※左右型・特殊型は通常位置型と同じ位置（差は演出だけ）
enum class ChaseAppearType : uint8_t
{
	Normal,       //通常位置型：来た側の、敵の横
	Behind,       //背後型：来た側の反対（敵の背後）
	Above,        //真上型：敵の真上
	OverheadNear, //頭上寄り型：来た側の、敵の斜め上
	Side,         //左右型（位置は通常位置型と同じ）
	Special,      //特殊型（位置は通常位置型と同じ）
};

//【AL-5 11A1】チェイスのデータ
//★段の0フレーム目＝移動開始★。「着いた瞬間に一撃」は hitStartFrame ＝ 移動フレーム数
//（判定・受付は使う瞬間に ResolveChaseStepTiming() で「到着以降」に補正する）
struct ChaseData
{
	ComboStepData step;                                 //チェイスの1段（全判定タイプ可）。叩き落としの強さ・向きは段のノックバック速度、重みは段の hitWeight
	bool overrideTravelFrames = false;                  //移動フレーム数を上書きするか（しない時は defaultChaseTravelFrames）
	int travelFrames = 0;                               //移動フレーム数（F）
	ChaseAppearType appearType = ChaseAppearType::Normal; //再出現の分類
	int vanishEffectID = 0;                             //消える瞬間の演出ID（0ならキャラの effectID）。Act17には登録しない
	int travelEffectID = 0;                             //移動中の演出ID（「移動と同時に武器を投げる」等は判定ではなくここ）。0ならキャラの effectID
	int appearEffectID = 0;                             //現れる瞬間の演出ID（0ならキャラの effectID）
};

//【AL-5 11A1】全キャラ共通の仮のチェイスを作る（26人分の初期化で使う。数値は全て仮）
ChaseData MakeDefaultChaseData(void);

//【AL-6 13A2】必殺技で飛ばす向きの決め方
//※Act17には登録しない（列挙型は登録しない共通ルール）。番号も保存しないので明示しない
enum class OugiKnockbackDirMode : uint8_t
{
	AwayFromPlayer,   //遠ざかる向き（敵がプレイヤーより左なら左、右なら右。同じXならプレイヤーの向き）
	PlayerFacing,     //プレイヤーの向き
	OppositeOfFacing, //プレイヤーの向きの逆
};

//【AL-6 13A2】必殺技のデータ（ComboStepData は使わない。押した瞬間に全ての値をコピーする）
//共通値を既定にする数値は上書きの組で持つ（★初期化時に共通値をコピーしない★。使う瞬間に ResolveTuning() で決める）
//演出ID（ougiEffectID）・1枚絵（ougiImagePath）は CharacterPlayableData の既存の項目をそのまま使う
struct OugiData
{
	bool overrideHitWeight = false;      //重みを上書きするか（しない時は defaultOugiHitWeight）
	int hitWeight = 0;                   //重み（回）。負なら0として扱う（敵の ApplyWeight() が補正してログ）
	bool overrideKnockback = false;      //ノックバックを上書きするか（しない時は ougiKnockbackSpeedX・Y）
	float knockbackSpeedX = 0.0f;        //ノックバック（横、マス/秒）
	float knockbackSpeedY = 0.0f;        //ノックバック（縦、マス/秒。上向きが正）
	bool overrideDefeatFlySpeed = false; //撃破吹っ飛びを上書きするか（しない時は ougiDefeatFlySpeed）
	float defeatFlySpeed = 0.0f;         //撃破吹っ飛びの速さ（マス/秒）
	OugiKnockbackDirMode knockbackDirMode = OugiKnockbackDirMode::AwayFromPlayer; //飛ばす向きの決め方
	bool overrideStopFrames = false;     //全体ストップを上書きするか（しない時は defaultOugiStopFrames）
	int stopFrames = 0;                  //全体ストップ（F）。負なら0。上限は全体ストップ共通の globalHitStopMaxFrames
	bool overrideRecoveryFrames = false; //余韻を上書きするか（しない時は defaultOugiRecoveryFrames）
	int recoveryFrames = 0;              //余韻（F）。負なら0
	float healRatio = 0.0f;              //回復の割合（最大HP×割合を切り上げ）。0〜1の外は補正してログ
	int healAmount = 0;                  //回復の固定値。負なら0
};

//※チェイスの段のタイミングの補正（ChaseStepTiming・ResolveChaseStepTiming()）は ComboData.h にある
//（PlayerActor.h から使うため。PlayerActor.h はこのヘッダーを読めない＝Windows.h を巻き込むため）

//1キャラ分の「プレイアブルデータ」をまとめた構造体
//PlayerActor（物理）・攻撃・見た目のうち、キャラごとに変わる値をすべてここに集約する
//コード側の値は「CSV等の外部ファイルが将来読み込まれるまでの、デフォルト（フォールバック）値」という位置づけ
struct CharacterPlayableData
{
	//デフォルトコンストラクタ（空の状態で作れるようにしておく。中身はInit()で埋める）
	CharacterPlayableData() = default;

	//渡されたcharaIDに応じて、内部switchで自分の中身を組み立てる
	void Init(Character::CharactersID charaID);

	//身長（cm）。当たり判定サイズ(collisionSize.y)の算出に使う
	int heightCm = 0;

	//見た目の足元合わせオフセット。旧constantFile.h::PLAYER_FOOT_ALIGN_OFFSET_Y
	//（CAESIUS専用の直書き値）を、キャラごとに計算する形に汎用化したもの
	float footAlignOffsetY = 0.0f;

	//===== 身体 =====
	//当たり判定サイズ（抽象単位。PlayerActor::m_sizeへ渡す）
	Vector3 collisionSize = { 0.0f, 0.0f, 0.0f };

	//===== 移動・ジャンプ =====
	float moveSpeed = 0.0f;             //移動速度
	float gravity = 0.0f;               //重力加速度
	float jumpHoldGravity = 0.0f;       //ジャンプボタン長押し時の重力
	float jumpInitialVelocity = 0.0f;   //ジャンプ初速

	//===== 体力 =====
	int maxHP = 0; //最大HP

	//===== 攻撃 =====
	ComboData comboData; //通常攻撃コンボの段データ一式

	//【AL-3 10A1】スマッシュ（Init() の最初に全キャラ共通の仮データを入れる。キャラごとに変える時は、そのキャラの case で上書きする）
	SmashData smash;

	//【AL-5 11A2】スライド（既定は全部「上書きしない」＝共通値を使う。キャラごとに変える時は、そのキャラの case で上書きする）
	SlideData slide;

	//【AL-5 11A1】チェイス（Init() の最初に全キャラ共通の仮データを入れる。キャラごとに変える時は、そのキャラの case で上書きする）
	ChaseData chase;

	//【AL-6 13A2】必殺技（既定は全部「上書きしない」＝共通値を使う。キャラごとに変える時は、そのキャラの case で上書きする）
	OugiData ougi;

	//===== 見た目・立ち絵 =====
	std::string portraitImagePath; //立ち絵・表情差分用の画像パス
	int portraitSplitX = 1;        //横方向の分割数
	int portraitSplitY = 2;        //縦方向の分割数。全26人共通のためデフォルト値自体を2に変更

	//===== 見た目・アクション =====
	//【AL-7 A1】actionSprites（常に空で使われていなかった）は消した
	//アクションの絵は、キャラごとのアニメーションファイル（RootGameData::animationSets）で持つ

	//===== 見た目・必殺技イラスト =====
	std::string ougiImagePath; //必殺技発動時の1枚絵（分割不要のため常に1枚）

	//===== 演出（詳細未定・プレースホルダー） =====
	//通常4アクション（スマッシュ・チェイス・スライド等）共通の既定の演出ID
	//【AL-5 11A2】既定値を 3（仮の印・汎用）にした。アクションごとの演出IDが0の時に、これを使う（ResolveActionEffectID()）
	int effectID = 3;
	int ougiEffectID = 8; //必殺技を出した時の演出ID（【第16週-M3】8：印＋強い全方向の揺れ。全体ストップ中も演出の時計で揺れる）
};

//【AL-5 11A2】アクションの演出IDを決める（アクションごとの演出IDが0なら、キャラの effectID を使う）
//スライド・チェイスの消える・現れる瞬間などで使う
int ResolveActionEffectID(int actionEffectID, const CharacterPlayableData& data);
