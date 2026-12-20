#pragma once
#include <string>
#include <vector>
#include <cstdint>

//【骨アニメ-1.5】Photoshop の PSD ファイルから、レイヤーの名前・位置・点（RGBA）を取り出す
//・対応：PSD（版1）・8ビット・RGB（EDGE3 が保存する形）。圧縮は「無し」と「RLE（PackBits）」
//・グループ（フォルダ）とその区切りは飛ばす。非表示のレイヤーは isHidden で知らせる（読むかどうかは呼ぶ側が決める）
//・例外を投げない：読めなければ false（ログを出す）
//EDGE3（ベータ版）は背景を透明にした PNG の書き出しができないが、PSD には透明もレイヤー名もそのまま入っているので、
//PSD を直接読めば「書き出し・名前の付け直し・透明化」がすべて要らなくなる

//レイヤー1枚
struct PsdLayer
{
	std::string name;            //レイヤー名（UTF-8）
	int left = 0, top = 0;       //キャンバスの中の位置（左上が原点・下が＋）
	int width = 0, height = 0;   //大きさ（0 なら中身が無い）
	bool isHidden = false;       //非表示か
	std::vector<uint8_t> rgba;   //点（RGBA の順に width × height 個。透明度の欄が無ければ不透明）
};

//PSD を読む。outCanvasWidth・outCanvasHeight：キャンバスの大きさ。outLayers：上（手前）から順のレイヤー
bool LoadPsdLayers(const std::string& utf8Path, int& outCanvasWidth, int& outCanvasHeight, std::vector<PsdLayer>& outLayers);
