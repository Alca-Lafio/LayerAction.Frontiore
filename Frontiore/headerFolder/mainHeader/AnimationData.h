#pragma once
#include "PlayerActionKind.h" //PlayerActionKind（アニメーションを引く鍵の「アクションの種類」）を使うために必要
#include "PlayerVisualState.h" //【全アニメーション-1】PlayerVisualState（アニメーションを引く鍵の「見た目の状態」）を使うために必要

#include <array>  //ANIMATION_ACTION_KINDS（アニメーションを持てるアクションの種類の一覧）を使うために必要
#include <string> //シートの画像パスの保持にstd::stringを使うために必要
#include <vector> //コマの列・アニメーションの一覧にstd::vectorを使うために必要

//【AL-7 A1】アニメーション（段の経過フレームから、シートのコマを選んで描く）のデータの形
//★このヘッダーは軽く保つ（RootGameData.h から読まれるため）。JSONの読み書きは AnimationFile.cpp だけで行う★
//ファイル：asset/bin/data/Animation/<キャラ名>.json（キャラ名はAct17のCSVと同じ英字。例：CAESIUS.json）

//【全アニメーション-1】左右の向きの描き分け
//Flip：右向きだけ描き、左向きはプログラムで反転する（AL-7のまま・既定）
//Rows：2行1組で左右を描き分ける（上の行＝左向き、下の行＝右向き。今の立ち絵とそろえる）
enum class AnimationFacing : uint8_t
{
	Flip, //反転する（既定）
	Rows, //2行1組
};

//シート1枚分のデータ（画像パス・横分割数・縦分割数をセットで持つ）
//【AL-7 A1】CharacterPlayableData.h で使われていなかったものを、アニメーションのシートの部分として使い直した
//（1枚＝1構造体にまとめ、画像パスと分割数の対応がズレないようにする考え方はそのまま）
struct ActionSpriteData {
	std::string imagePath;  //この1枚の画像パス
	int splitX = 1;         //この1枚の横分割数（1以上。0以下は読み込みの時に1に補正してログ）
	int splitY = 1;         //この1枚の縦分割数（1以上。0以下は読み込みの時に1に補正してログ）
};

//【AL-7 A1】コマ1つ（「段の何フレーム目から、どのコマを出すか」）
struct AnimationFrame {
	int start = 0; //開始フレーム（段の0フレーム目から数える。0以上）
	int cell = 0;  //コマの番号（シートの左上から横へ 0,1,2…。端まで行ったら次の行）

	//cell が範囲外だった時に、ログを1回だけ出すための印（描く時に立てる。ファイルには書かない）
	//※描く時は const のアニメーションを読むので、mutable（const の中でも書き換えられる印）にする
	mutable bool invalidCellLogged = false;
};

//【AL-7 A1】アニメーション1件（1つのアクションの1つの段に付くコマの列）
struct AnimationClip {
	PlayerActionKind actionKind = PlayerActionKind::None; //アクションの種類（通常攻撃・スマッシュ・チェイス）
	int step = 0;                                         //段番号（スマッシュ・チェイスは0）
	PlayerVisualState visualState = PlayerVisualState::None; //【全アニメーション-1】見た目の状態（歩き等）。攻撃の件は None。状態の件は actionKind が None
	ActionSpriteData sheet;                               //シートの画像パスと分割数
	float drawScale = 1.0f;                               //描く大きさの倍率（0以下は読み込みの時に1.0に補正してログ）
	float footOffsetY = 0.0f;                             //足元のずらす量（ピクセル。絵の足元が揃わない時だけ使う）
	bool loop = false;                                    //【全アニメーション-1】最後まで行ったら最初へ戻るか
	int length = 0;                                       //【全アニメーション-1】1周（ループしない時は全体）のフレーム数。読み込みの時に1以上に決める
	AnimationFacing facing = AnimationFacing::Flip;       //【全アニメーション-1】左右の向きの描き分け
	std::vector<AnimationFrame> frames;                   //コマの列（★start の小さい順に並べて持つ★。空なら「アニメーション無し」と同じ）
};

//【AL-7 A1】キャラ1人分のアニメーション（アニメーションの一覧と、種類・段から1件を引く関数）
struct AnimationSet {
	std::vector<AnimationClip> clips; //アニメーションの一覧（同じ種類・段は読み込みの時に1件にまとめてある）

	//種類・段番号から1件を引く（無ければ nullptr）
	//描く時に毎回呼ぶ（設定値は参照：A2での編集がその場で効く）
	const AnimationClip* Find(PlayerActionKind kind, int step) const;
	AnimationClip* Find(PlayerActionKind kind, int step);

	//【全アニメーション-1】見た目の状態から1件を引く（無ければ nullptr。None を渡しても nullptr）
	const AnimationClip* FindVisual(PlayerVisualState state) const;
	AnimationClip* FindVisual(PlayerVisualState state);
};

//【AL-7 A1】アニメーションを持てるアクションの種類（段を持つアクション）の一覧
//名前から種類を引く時は、この一覧を回して名前を比べる（種類を足す時は、ここに足すだけ）
constexpr std::array<PlayerActionKind, 3> ANIMATION_ACTION_KINDS = {
	PlayerActionKind::NormalAttack,
	PlayerActionKind::Smash,
	PlayerActionKind::Chase,
};

//【全アニメーション-1】アニメーションを持てる見た目の状態の一覧
//状態を足す時は、ここと GetAnimationVisualStateKeyName() に1行ずつ足すだけ
constexpr std::array<PlayerVisualState, 1> ANIMATION_VISUAL_STATES = {
	PlayerVisualState::Walk,
};

//【全アニメーション-1】見た目の状態から、JSONに書く名前を返す（例：Walk）。None は空文字列
const char* GetAnimationVisualStateKeyName(PlayerVisualState state);

//【全アニメーション-1】JSONの名前から、見た目の状態を引く（ANIMATION_VISUAL_STATES を回して比べる）
//見つかったら outState に入れて true。知らない名前なら false（outState は変えない）
bool TryParseAnimationVisualStateKeyName(const std::string& name, PlayerVisualState& outState);

//【全アニメーション-1】1件の名前を返す（状態の件なら状態の名前、それ以外はアクションの名前）。ログと書き出しで使う
const char* GetAnimationClipKeyName(const AnimationClip& clip);

//【全アニメーション-1】数えたフレーム数を、使うフレームにする（ループで length が1以上なら1周の中のフレーム、それ以外はそのまま）
int ResolveAnimationElapsedFrame(const AnimationClip& clip, int frameCount);

//【全アニメーション-1】コマの番号の範囲の数（Rows なら 横×(縦÷2)、Flip なら 横×縦）
int GetAnimationCellCount(AnimationFacing facing, int splitX, int splitY);

//【全アニメーション-1】コマの番号から、シートの列・行を求める
//Flip：列＝番号÷横の余り、行＝番号÷横の商
//Rows：列＝番号÷横の余り、行＝（番号÷横の商）×2 ＋（左向きなら0・右向きなら1）
void GetAnimationCellColumnRow(AnimationFacing facing, int cell, int splitX, bool isFacingRight, int& outColumn, int& outRow);

//【AL-7 A1】アクションの種類から、JSONに書く名前を返す（Act17のアクション種別と同じ名前。例：NormalAttack）
//アニメーションを持てない種類は空文字列
const char* GetAnimationActionKeyName(PlayerActionKind kind);

//【AL-7 A1】JSONの名前から、アクションの種類を引く（ANIMATION_ACTION_KINDS を回して比べる）
//見つかったら outKind に入れて true。知らない名前なら false（outKind は変えない）
bool TryParseAnimationActionKeyName(const std::string& name, PlayerActionKind& outKind);

//【AL-7 A2】段の経過フレームから、使うコマを選ぶ（経過フレーム以下で一番大きい start のコマ。最初の start より前なら最初のコマ）
//★ゲームの描画（PlayableCharacter）・P1のコマの帯・プレビュー再生が、全部この関数で選ぶ★（同じ関数なので、窓で見た通りにゲームで描かれる）
//frames は start の小さい順に並んでいること。空なら nullptr
const AnimationFrame* SelectAnimationFrame(const AnimationClip& clip, int elapsedFrame);

//【AL-7 A2】コマの番号が範囲（0〜cellCount−1）の外なら0にして返す（描く時の補正。ゲームの描画とプレビュー再生で同じ補正にする）
int ResolveAnimationCell(int cell, int cellCount);

//【AL-7 A1】アニメーションファイル1人分を読む
//ファイルが無い・壊れている（JSONとして読めない）時は、ログを出して false（out は空のまま）
//1件ずつの不正（必須の項目が無い・知らない action 等）はログを出してその件だけ飛ばす。補正できる値は補正してログ
//★例外を投げない★（壊れたファイル1つでゲームが落ちないようにする）
bool LoadAnimationSet(const std::string& path, AnimationSet& out);

//【AL-7 A2】アニメーションファイル1人分を書く（仕様書2-1の形。frames は start の小さい順。字下げ2つで読みやすく書く）
//AL-1のCSVの保存と同じく、フォルダが無ければ作る → 一時ファイルに書く → 置き換える。成功したら true
bool SaveAnimationSet(const std::string& path, const AnimationSet& set);

//【AL-7 A2】コマの列を start の小さい順に並べ直す（A2で開始フレームを変えた後に呼ぶ。同じ start は並びを保つ）
void SortAnimationFrames(std::vector<AnimationFrame>& frames);

//【AL-7 A1】26人分のアニメーションファイルを読み、RootGameData::animationSets に入れる
//RootGameData::Init() の最後（Act17のCSV読込の後）で呼ぶ。A2の「読み直し」では1人分だけ読み直す
void LoadAllAnimationSets(void);

//【AL-7 A1】キャラ名（GetCharaKeyName()）から、アニメーションファイルのパスを作る
//例：CAESIUS → asset/bin/data/Animation/CAESIUS.json
std::string MakeAnimationFilePath(const char* charaKeyName);
