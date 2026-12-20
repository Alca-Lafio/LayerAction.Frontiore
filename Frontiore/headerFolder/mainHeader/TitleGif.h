#pragma once

//【第17週-追加】タイトルの GIF 演出（歩き／アクションモード）
//本人がドット絵ツールから書き出した GIF を、タイトルの26人の絵として再生するための部品
//★ゲーム内のアニメーション（AnimationClip・PlayableCharacter）とは一切つながらない★
//★歩行者（TitleWalker）は GIF を知らない。どの絵で描くかを決めるのは sceneTitle の役目★

#include "Character.h"		//CharactersID と cls_Object（描く板）を使うため
#include <d3d11.h>			//ID3D11Device・ID3D11ShaderResourceView
#include <wrl/client.h>		//Microsoft::WRL::ComPtr（SRV の解放し忘れを防ぐ）
#include <array>			//std::array
#include <vector>			//コマの列
#include <filesystem>		//std::filesystem::path（GIF・設定ファイルのパス）
#include <cstdint>			//uint8_t・int64_t

//======================================================
// 列挙
//======================================================

//GIF の種類（★kTitleGifKindNames と同じ順★）
enum class TitleGifKind : uint8_t {
	Walk,	//歩き
	Action,	//アクション
};

//GIF の向き（ファイル名の「_R」の有無）
enum class TitleGifFacing : uint8_t {
	Left,	//左向き（基本。_R なし）
	Right,	//右向き（_R あり）
};

//タイトル全体のモード
enum class TitleGifMode : uint8_t {
	Walk,	//歩きモード：歩行者が歩き、歩きの GIF を流す
	Action,	//アクションモード：歩行を止め、その場でアクションの GIF を流す
};

//======================================================
// 定数（数値はすべて例。動かしながら調整する）
//======================================================

inline constexpr const char* kTitleGifFolder = "asset/image/TitleGif";	//素材のフォルダ
inline constexpr std::array<const char*, 2> kTitleGifKindNames = {			//ファイル名の種類の部分（★TitleGifKind と同じ順★）
	"Walk",
	"Action",
};
inline constexpr const char* kTitleGifRightSuffix = "_R";		//右向きの印
inline constexpr int   kTitleGifTinyDelayMs = 10;				//これ以下（0 を含む）の表示時間は補正する
inline constexpr int   kTitleGifFallbackDelayMs = 100;			//補正後の表示時間（ブラウザと同じ慣例）
inline constexpr float kTitleGifActionModeChance = 1.0f / 20.0f;	//2回目からのタイトルで、アクションモードになる確率（レア演出。起動して最初は抽選しない）
inline constexpr int   kTitleGifStartOffsetMaxMs = 10000;		//1人ずつの開始のずらしの最大
inline constexpr int   kTitleGifFixedStepsPerSecond = 60;		//経過時間の計算に使う（FPSController の固定ステップ 1/60 秒と合わせる）

//======================================================
// コマ1つ・GIF 1本
//======================================================

//コマ1つ（キャンバスの中で、描かれている範囲だけを切り抜いたもの）
struct TitleGifFrame {
	Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> srv;	//切り抜いた絵（全部透明なコマは空）
	int offsetX = 0;	//切り抜いた範囲の左端（キャンバスの左端から右へ、ピクセル）
	int offsetY = 0;	//切り抜いた範囲の上端（キャンバスの上端から下へ、ピクセル）
	int width = 0;		//切り抜いた範囲の幅（ピクセル）
	int height = 0;		//切り抜いた範囲の高さ（ピクセル）
	int startMs = 0;	//このコマを出し始める時刻（1周の中の ms。1コマ目は 0）
};

//GIF 1本ぶん
struct TitleGifClip {
	bool loaded = false;		//読み込めたか（false なら中身は使わない）
	int canvasWidth = 0;		//キャンバスの幅（ピクセル）
	int canvasHeight = 0;		//キャンバスの高さ（ピクセル）
	int totalMs = 0;			//1周の長さ（全コマの表示時間の合計）
	float anchorX = 0.0f;		//足元の基準点の横（キャンバスの左端から、ピクセル）。既定は幅の半分
	float anchorY = 0.0f;		//足元の基準点の縦（キャンバスの上端から、ピクセル）。既定は高さ（下端）
	float scale = 1.0f;			//描く大きさの倍率（列の倍率にさらに掛ける）
	size_t textureBytes = 0;	//テクスチャの大きさの合計（バイト。ログ用）
	std::vector<TitleGifFrame> frames;	//コマの列（★startMs の小さい順★）

	//経過時間（0 以上の ms）から、表示中のコマを返す（ループする。コマが無ければ nullptr）
	const TitleGifFrame* FrameAt(int64_t elapsedMs) const;
	//1コマ目を返す（コマが無ければ nullptr）
	const TitleGifFrame* FirstFrame(void) const;
	//コマを捨てて（SRV を手放して）、既定の値に戻す
	void Clear(void);
};

//Pick() の結果（どの GIF を、反転して描くか）
struct TitleGifPick {
	const TitleGifClip* clip = nullptr;	//描く GIF（無ければ nullptr）
	bool mirror = false;				//左右を反転して描くか
};

//======================================================
// 26人ぶんの GIF の集まり
//======================================================
class TitleGifSet {
public:
	//フォルダから、名前の決まりに合う GIF を全部読む（タイトルに来るたびに呼ぶ）
	void Load(ID3D11Device* device);

	//全部捨てる（何度呼んでもよい。タイトルを出る時・終了時に呼ぶ）
	void Release(void);

	//誰の・どの種類の GIF を、どちらの向きで描くかを選ぶ
	//★反転するかの判断はここ1か所だけ★（描く側は受け取った mirror に従うだけ）
	TitleGifPick Pick(Character::CharactersID charaID, TitleGifKind kind, bool facingRight) const;

private:
	//[キャラ][種類][向き] の表（最大 26×2×2＝104本。使わない場所は loaded = false のまま）
	std::array<std::array<std::array<TitleGifClip, 2>, 2>, Character::RandomCharaID> m_clips{};

	//表の1か所を引く
	TitleGifClip& At(Character::CharactersID charaID, TitleGifKind kind, TitleGifFacing facing);
	const TitleGifClip& At(Character::CharactersID charaID, TitleGifKind kind, TitleGifFacing facing) const;
};

//======================================================
// 自由関数
//======================================================

//GIF を1本読み、コマごとの「切り抜いたテクスチャ＋位置＋表示時間」にする
//失敗したらログを1回出して false（out は空。ダイアログは出さない）
bool LoadTitleGifClip(ID3D11Device* device, const std::filesystem::path& gifPath, TitleGifClip& out);

//足元の基準点・倍率の設定ファイル（任意）を読み、clip に上書きする
//ファイルが無ければ何もしない。壊れている・値が不正ならログを出して、その値は既定のまま
void LoadTitleGifSettings(const std::filesystem::path& jsonPath, TitleGifClip& clip);

//コマ1つを、足元（footX, footY）に基準点が来るように描く
//rowScale：列の倍率　mirror：左右を反転するか（反転する時だけ、その1枚の間カリングを切る）
void DrawTitleGifFrame(cls_Object& board, const TitleGifClip& clip, const TitleGifFrame& frame,
	float footX, float footY, float rowScale, bool mirror);
