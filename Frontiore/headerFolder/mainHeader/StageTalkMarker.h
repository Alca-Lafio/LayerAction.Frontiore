#pragma once
#include <cstdint>     //int32_t・uint8_t
#include <string>      //std::string（流す会話の名前）
#include <vector>      //std::vector（読み捨てた理由の一覧）
#include "BlockData.h" //LayerID・DepthID

//【第21週-M6 掛け合い③】エディタで置く「会話の印」
//・ステージのマスの範囲（左上のマス＋幅・高さ）。プレイヤーが触れたら、決めた会話を流す
//・出し方は2つ：掛け合い（右上の窓・頭の上の吹き出し。ステージは止めない）／止めて会話（ステージを止めて立ち絵つきの会話）
//・会話の中身は今の会話の JSON（asset/bin/scenario/json/<名前>.json。ストーリーエディタで書ける）
//・ステージ設定（StageSettings）の一覧として持つ → 保存・Undo・テストプレイへの受け渡しは、ステージ設定と同じ道を通る
//・マスの配列には書かない（スタート・ゴールと同じ。データだけを正とする）

//出し方
enum class StageTalkMode : uint8_t {
	Bark = 0,     //掛け合い（ステージは止めない）
	StopTalk = 1, //止めて会話
	Count
};

//出し方の表示名（エディタの選択肢に出す）
inline const char* GetStageTalkModeDisplayName(StageTalkMode mode) {
	return (mode == StageTalkMode::StopTalk) ? "止めて会話" : "掛け合い（止めない）";
}

//会話の印1つ
struct StageTalkMarker {
	int gridX = 0;                            //左上のマスのX
	int gridY = 0;                            //左上のマスのY（上が0、下へ行くほど増える）
	int width = 3;                            //横のマス数
	int height = 4;                           //縦のマス数
	bool anySlot = true;                      //true＝どのレイヤー・depthにいても触れる、false＝置いたスロットだけ
	LayerID layerID = LayerID::Layer_Default; //置いたレイヤー（anySlot が false の時だけ使う）
	DepthID depthID = DepthID::Depth_Middle;  //置いたdepth（同上）
	std::string scenario;                     //流す会話の名前（asset/bin/scenario/json/<名前>.json の <名前>）
	StageTalkMode mode = StageTalkMode::Bark; //出し方
	bool once = true;                         //true＝1回だけ、false＝出てからまた入るたびに流す

	//C++20の補足：「= default」の比較演算子で、全メンバを上から順に比べる == を自動で作る（Undo の「変化があったか」に使う）
	bool operator==(const StageTalkMarker&) const = default;
};

//1ステージに置ける数の上限（壊れたファイルで巨大な確保をしないための関門にも使う）
inline constexpr int STAGE_TALK_MARKER_MAX = 256;

//会話の名前の長さの上限（ファイルの記録の文字の欄の大きさ。終わりの 0 を含む）
inline constexpr int STAGE_TALK_SCENARIO_CHARS = 64;

//========================================
//セーブデータ v7 の会話の印の記録
//========================================
//★固定サイズの整数（int32_t）と文字の欄だけで作る★（bool・std::string をそのまま write() しないため。StageSettingsFileRecord と同じ考え方）
//★メンバを後から足す・並び順を変えると、既存のファイルが読めなくなる★
struct StageTalkMarkerFileRecord {
	int32_t gridX = 0;
	int32_t gridY = 0;
	int32_t width = 0;
	int32_t height = 0;
	int32_t anySlot = 1;  //1：どこでも／0：置いたスロットだけ
	int32_t layerID = 0;  //LayerID の値
	int32_t depthID = 0;  //DepthID の値
	int32_t mode = 0;     //StageTalkMode の値
	int32_t once = 1;     //1：1回だけ／0：入るたびに
	char scenario[STAGE_TALK_SCENARIO_CHARS] = {}; //会話の名前（UTF-8。終わりは 0）
};

//記録の大きさに詰め物が入っていないことをコンパイル時に確かめる
static_assert(sizeof(StageTalkMarkerFileRecord) == sizeof(int32_t) * 9 + STAGE_TALK_SCENARIO_CHARS,
	"StageTalkMarkerFileRecord：詰め物が入らないよう、int32_t と char の欄だけで作ること");

//会話の印 → ファイルの記録（名前が長すぎる時は切り詰め、ログを出す）
StageTalkMarkerFileRecord ToTalkMarkerRecord(const StageTalkMarker& marker);

//ファイルの記録 → 会話の印（スロット・出し方が範囲外なら false。理由は outWarnings に足す）
bool FromTalkMarkerRecord(const StageTalkMarkerFileRecord& record, StageTalkMarker& outMarker, std::vector<std::string>& outWarnings);

//会話の印の範囲に、プレイヤーの箱（中心と大きさ。マス単位のワールド）が少しでも重なるか（スロットは見ない）
bool IsOverlappingTalkMarker(const StageTalkMarker& marker, float centerX, float centerY, float sizeX, float sizeY);
