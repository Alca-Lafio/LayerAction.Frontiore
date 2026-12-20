#pragma once
#include <string>
#include <vector>
#include <unordered_map>
#include "PlayerActionKind.h"   //PlayerActionKind（攻撃の種類。動きの鍵）
#include "PlayerVisualState.h"  //PlayerVisualState（歩き等の見た目の状態。動きの鍵）

//【骨アニメ-2】骨アニメの動き（キー）のデータと、ファイル（<キャラ名>_Motion.json）の読み書き
//・動きはゲームの中で作る（Spine の動きは読まない）。骨・枠は番号ではなく名前で指す
//・鍵は今のコマ送り（AL-7 のアニメーションファイル）と同じ "action" と "step"。止まっている時の動き用に、骨アニメだけの "Idle" を足す
//・ファイルが無い・壊れている時はログを出して「動き無し」として続ける（例外を投げない）

//補間の種類（キーから次のキーまでの間の値の動き方）
enum class BoneCurve
{
	Linear,    //直線
	Stepped,   //段（次のキーまで変わらない）
	EaseInOut, //ゆっくり始まり、ゆっくり終わる
};

//数1つのキー（回転：度）
struct BoneKey1
{
	int frame = 0;
	float value = 0.0f;
	BoneCurve curve = BoneCurve::Linear;
};

//数2つのキー（移動：x, y／大きさ：x, y）
struct BoneKey2
{
	int frame = 0;
	float x = 0.0f, y = 0.0f;
	BoneCurve curve = BoneCurve::Linear;
};

//絵の差し替えのキー（name が空なら非表示。常に段）
struct BoneAttachmentKey
{
	int frame = 0;
	std::string name;
};

//表示順のキー（その時点から、その枠を何番目に描くか。0＝一番奥。常に段）
struct BoneOrderKey
{
	int frame = 0;
	int index = 0;
};

//骨1本の動き（止まった形からの差。回転・移動は足す、大きさは掛ける）
struct BoneTimeline
{
	std::vector<BoneKey1> rotate;
	std::vector<BoneKey2> translate;
	std::vector<BoneKey2> scale;
};

//枠1つの動き
struct SlotTimeline
{
	std::vector<BoneAttachmentKey> attachment;
	std::vector<BoneOrderKey> order;
};

//動き1つ（ある段・ある状態の動き）
struct BoneMotion
{
	//鍵：攻撃の種類と段、または見た目の状態、または止まっている時（Idle）
	PlayerActionKind actionKind = PlayerActionKind::None;
	PlayerVisualState visualState = PlayerVisualState::None;
	bool isIdle = false;
	int step = 0;

	//【St7 骨の立ち絵】会話の動きの名前（"Normal"・"Surprised" など。空でなければ会話の動き＝ステージでは使わない）
	//ファイルでは "action": "Talk_<名前>"。会話の JSON の "expression" がこの名前を指す
	std::string talkName;

	bool loop = false; //ループするか
	int length = 0;    //1周の長さ（フレーム）。0 なら最後のキーまで

	std::unordered_map<std::string, BoneTimeline> bones; //骨の名前 → 動き
	std::unordered_map<std::string, SlotTimeline> slots; //枠の名前 → 動き（名前は R_ を外した形で持つ）

	//経過フレームを、この動きの中のフレームに直す（ループなら1周の中に畳む。ループしないなら最後で止める）
	int ResolveFrame(int elapsedFrame) const;
};

//キャラ1人分の動きの一覧
struct BoneMotionSet
{
	std::vector<BoneMotion> motions;

	//<キャラ名>_Motion.json を読む（無ければ空のまま true。壊れていれば false で空）
	bool Load(const std::string& charaKey);

	//<キャラ名>_Motion.json に書く（エディタ＝骨アニメ-3a から使う）
	bool Save(const std::string& charaKey) const;

	//鍵で引く（無ければ nullptr）
	const BoneMotion* FindAction(PlayerActionKind kind, int step) const;
	const BoneMotion* FindVisual(PlayerVisualState state) const;
	const BoneMotion* FindIdle() const;

	//【St7 骨の立ち絵】会話の動きを名前で引く（無ければ nullptr）
	const BoneMotion* FindTalk(const std::string& name) const;
};

//枠・絵の名前から、反転用の描き直しの印 R_ を外す（"R_04-60_head_base" → "04-60_head_base"、"02-20R__ahoge" → "02-20_ahoge"）
//右向きで打ったキーが、左向きの R_ の枠・絵にも届くようにするため
std::string StripMirrorMark(const std::string& name);

//補間：t（0〜1）を補間の種類で曲げる
float ApplyBoneCurve(BoneCurve curve, float t);

//【骨アニメ-3a】キーの値を、ある時点で求める（ゲームの描画とエディタの表示が同じ式を使うため、ここに置く）
//最初のキーより前は最初の値、最後のキーより後は最後の値。間は前のキーの補間で動かす。キーが無ければ既定値
float SampleBoneKey1(const std::vector<BoneKey1>& keys, int frame, float defaultValue);
void SampleBoneKey2(const std::vector<BoneKey2>& keys, int frame, float defX, float defY, float& outX, float& outY);

//【骨アニメ-3a】動きの鍵の名前（"Idle"・"Walk"・"NormalAttack" など。窓の表示とファイルで同じ名前）
const char* GetBoneMotionKeyName(const BoneMotion& motion);
