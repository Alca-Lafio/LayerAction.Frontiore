#pragma once

//【第17週-追加】タイトルのわちゃわちゃ歩行
//タイトル画面の26人を、奥・中・手前の3列で左右に歩かせるための部品
//★歩行者は charaData を知らない。計算した「見た目」（TitleWalkerView）を返すだけで、charaData へ渡すのは sceneTitle の役目★

#include "Character.h"	//CharactersID を使うため
#include <array>		//std::array
#include <random>		//std::mt19937 などの乱数
#include <cstdint>		//uint8_t

//======================================================
// 列挙
//======================================================

//性格（★kTitlePersonalityParams の並び順と必ず揃える★）
enum class TitlePersonality : uint8_t {
	Hasty,		//せっかち：速く歩き、端でほぼ止まらず折り返す
	Easygoing,	//のんびり：ゆっくり歩き、端でよく止まる。途中でもときどき立ち止まる
	Whimsical,	//気まぐれ：ときどき振り返ってぴょんぴょん → 向き直って進む
	Follower,	//ついていく：先頭の子の後ろの「目標点」へ向かって歩く
};

//列（★kTitleRowParams の並び順と必ず揃える。Auto は表に入れない★）
enum class TitleRow : uint8_t {
	Back,	//奥：最初に描く
	Middle,	//中
	Front,	//手前：最後に描く
	Auto,	//Reset で Back/Middle/Front のどれかに置き換える
};

//歩行者1人の状態
enum class TitleWalkerState : uint8_t {
	Lineup,		//整列（出発待ち）
	Walk,		//歩く
	Pause,		//立ち止まる
	LookBack,	//振り返る（気まぐれのみ）
	Hop,		//ぴょんぴょん
	TurnBack,	//向き直る
	Follow,		//追う（ついていく子のみ）
};

//======================================================
// 値の表（数値はすべて例。動かしながら調整する）
//======================================================

//性格プリセット1つぶんの値
struct TitlePersonalityParam {
	float walkSpeed = 0.0f;			//歩く速さ（px/フレーム）
	int   pauseMinFrames = 0;		//立ち止まる最短（フレーム）
	int   pauseMaxFrames = 0;		//立ち止まる最長（フレーム）
	float midPauseChance = 0.0f;	//途中で立ち止まる確率（1フレームあたり）
	float lookBackChance = 0.0f;	//振り返る確率（1フレームあたり）
	int   hopCount = 0;				//跳ねる回数
	int   hopFrames = 0;			//1回の跳ねの長さ（フレーム）
	float hopHeight = 0.0f;			//跳ねの高さ（px）
	float followDistance = 0.0f;	//先頭との距離（px）
	float followDeadZone = 0.0f;	//遊び（px）。この範囲の中なら動かない
};

//性格プリセットの表（★TitlePersonality と同じ順★）
inline constexpr std::array<TitlePersonalityParam, 4> kTitlePersonalityParams = {
	//Hasty：せっかち
	TitlePersonalityParam{ .walkSpeed = 3.0f, .pauseMinFrames = 0, .pauseMaxFrames = 10 },
	//Easygoing：のんびり
	//【調整1】途中で止まる確率 0.004 → 0.0015（止まった後のクールダウンと組み合わせて使う）
	TitlePersonalityParam{ .walkSpeed = 1.0f, .pauseMinFrames = 60, .pauseMaxFrames = 180, .midPauseChance = 0.0015f },
	//Whimsical：気まぐれ
	//【調整1】振り返る確率 0.006 → 0.002
	TitlePersonalityParam{ .walkSpeed = 2.0f, .pauseMinFrames = 20, .pauseMaxFrames = 60, .lookBackChance = 0.002f,
		.hopCount = 2, .hopFrames = 20, .hopHeight = 24.0f },
	//Follower：ついていく
	TitlePersonalityParam{ .walkSpeed = 1.6f, .followDistance = 110.0f, .followDeadZone = 16.0f },
};

//列1つぶんの値
struct TitleRowParam {
	float groundY = 0.0f;	//足元の高さ
	float scale = 1.0f;		//大きさ（元の大きさに掛ける）
};

//列の表（★TitleRow の Back・Middle・Front と同じ順★）
inline constexpr std::array<TitleRowParam, 3> kTitleRowParams = {
	TitleRowParam{ .groundY = -246.0f, .scale = 0.85f },	//Back：奥
	TitleRowParam{ .groundY = -271.0f, .scale = 0.92f },	//Middle：中
	TitleRowParam{ .groundY = -296.0f, .scale = 1.00f },	//Front：手前（今の立ち位置 y=-200 の足元と同じ）
};

//全員に共通の値
inline constexpr float kSpeedJitter = 0.3f;			//歩く速さのばらつき（1±0.3倍）【調整1】0.2 → 0.3（大きめ）
inline constexpr int   kWalkCooldownMin = 180;		//【調整1】止まった後に必ず歩き続ける時間の最短（3秒）
inline constexpr int   kWalkCooldownMax = 600;		//【調整1】同・最長（10秒）
inline constexpr int   kFollowTurnMin = 480;		//【調整1】ついていく番の長さの最短（8秒）
inline constexpr int   kFollowTurnMax = 1500;		//【調整1】同・最長（25秒）
inline constexpr int   kWanderTurnMin = 240;		//【調整1】ひとり歩きの番の長さの最短（4秒）
inline constexpr int   kWanderTurnMax = 720;		//【調整1】同・最長（12秒）
inline constexpr int   kLookBackFrames = 12;		//振り返ってから跳ね始めるまで
inline constexpr int   kTurnBackFrames = 10;		//向き直ってから歩き出すまで
inline constexpr int   kDepartInterval = 6;			//整列からの出発の時間差（身長順の1人ごと）
inline constexpr int   kDepartJitter = 20;			//出発の時間差に足す乱数の最大
inline constexpr float kStageHalfWidth = 800.0f;	//画面の半分の幅（画面・足場パネルの幅1600の半分）
inline constexpr float kOffscreenMargin = 150.0f;	//画面の外へはみ出して歩ける余白（立ち絵の半分の幅48より大きいと、折り返す時に全身が隠れる）
inline constexpr float kLineupStartX = -725.0f;		//整列の左端（今までの SceneTrans と同じ値）
inline constexpr float kLineupWidth = 1500.0f;		//整列の幅（今までの SceneTrans と同じ値）

//======================================================
// 割り当て・見た目の受け渡し
//======================================================

//キャラ割り当て表の1行
struct TitleWalkerAssign {
	Character::CharactersID charaID = Character::NOIR;								//誰か
	TitlePersonality personality = TitlePersonality::Easygoing;						//性格
	TitleRow row = TitleRow::Auto;													//列（省略すると Auto）
	Character::CharactersID followTarget = Character::CharactersID::RandomCharaID;	//追う相手（RandomCharaID＝いない）
	//【調整1】★最後に足しているので、既存の行は書き換えなくてよい（書かなければ既定値）★
	float speedScale = 1.0f;	//その子の速さの倍率
	bool  wanders = true;		//ひとり歩きの番があるか（Follower のときだけ使う）
};

//sceneTitle へ渡す「見た目」
struct TitleWalkerView {
	Character::CharactersID charaID = Character::NOIR;	//誰か
	float x = 0.0f;				//横の位置
	float footY = 0.0f;			//足元の高さ（列の高さ＋跳ねの高さ）
	float scale = 1.0f;			//列の大きさ
	bool  facingRight = true;	//見た目の向き
	//【第17週-追加・タイトルGIF】★最後に足しているので、既存の書き方は変わらない★
	float groundY = 0.0f;		//列の足元の高さ（跳ねを含まない）。アクションモードで使う
	bool  isMoving = false;		//この固定ステップで横に動いたか
};

//======================================================
// 歩行者1人ぶん（値の入れ物）
//======================================================
struct TitleWalker {
	Character::CharactersID charaID = Character::NOIR;			//誰か
	TitlePersonality personality = TitlePersonality::Easygoing;	//性格（Reset で確定）
	TitleRow row = TitleRow::Middle;							//列（Reset で Auto を解決した後の値）
	int   leaderIndex = -1;		//追う相手の番号（いなければ -1）
	int   heightRank = 0;		//身長順の順位（0 が一番高い）
	float x = 0.0f;				//横の位置
	float hopOffset = 0.0f;		//跳ねの高さ
	int   moveDir = 1;			//進む向き（+1 右／-1 左）
	bool  facingRight = true;	//見た目の向き
	TitleWalkerState state = TitleWalkerState::Lineup;	//今の状態
	int   timer = 0;			//状態ごとの残りフレーム
	int   hopLeft = 0;			//残りの跳ね回数
	bool  pausedAtEdge = false;	//端で止まったか（Pause から出る時に使う）
	float speed = 0.0f;			//ばらつきを掛けた後の歩く速さ
	float halfWidth = 0.0f;		//半分の横幅（範囲の計算用）
	//【調整1】
	float speedScale = 1.0f;	//その子の速さの倍率（表から）
	bool  wanders = false;		//ひとり歩きの番があるか（表から。Follower のときだけ true になり得る）
	bool  isWandering = false;	//今ひとり歩きの番か
	int   turnTimer = 0;		//今の番（ついていく／ひとり歩き）の残りフレーム
	int   walkCooldown = 0;		//止まった後に必ず歩き続ける残りフレーム（0 より大きい間は途中で止まらない）
	//【第17週-追加・タイトルGIF】
	float prevX = 0.0f;			//前の Update の始めの x（動いているかの判定用）
};

//======================================================
// 歩行者の集まり（処理はここにまとめる）
//======================================================
class TitleWalkerGroup {
public:
	//乱数の種を入れる
	TitleWalkerGroup();

	//表を読み、列を決め、身長順に整列させる（タイトルに来るたびに呼ぶ）
	void Reset(const std::array<Character::CharactersID, Character::RandomCharaID>& heightOrderDesc, Vector3 defaultSize);

	//1フレームぶん進める（固定ステップごとに呼ぶ）
	void Update(void);

	//26人の見た目を、描く順番（奥→手前、同じ列は背が高い方から）に並べて返す
	std::array<TitleWalkerView, Character::RandomCharaID> GetViewsInDrawOrder(void) const;

private:
	//★charaID の番号で並べる（m_walkers[id] がそのキャラ）★
	std::array<TitleWalker, Character::RandomCharaID> m_walkers{};
	//歩行者専用の乱数（rand() と状態を共有しない）
	std::mt19937 m_rng;

	//乱数の道具
	float RandFloat(float min, float max);	//min〜max の小数
	int   RandInt(int min, int max);		//min〜max の整数
	bool  RandChance(float chance);			//chance の確率で true

	//Reset の中身
	void ApplyAssignTable(void);	//割り当て表を読む
	void ValidateFollowers(void);	//ついていく子の追う相手を確かめる
	void ResolveRows(void);			//Auto の列を決める

	//Update の中身
	void UpdateSolo(TitleWalker& w);	//ついていく子以外（と整列中の全員）
	void UpdateFollow(TitleWalker& w);	//ついていく子
	void ClampToStage(TitleWalker& w);	//歩ける範囲に収める
	void UpdateTurn(TitleWalker& w);	//【調整1】ついていく番⇔ひとり歩きの番を切り替える
	void EnterWalk(TitleWalker& w);		//【調整1】クールダウンを入れて歩き出す（★歩き出す入口はここ1か所★）

	//その子の性格プリセットを引く
	const TitlePersonalityParam& ParamOf(const TitleWalker& w) const;
};
