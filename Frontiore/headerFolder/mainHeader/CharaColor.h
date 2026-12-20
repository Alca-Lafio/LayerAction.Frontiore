#pragma once
#include <string> //std::string（キャラ名）

//【第21週-M6】うちの子のイメージカラーの表（asset/bin/data/CharaColor.json）
//・中身は { "キャラ名": "#RRGGBB", ... }。子を足す・色を変える時は、この JSON に1行足す（直す）だけ
//・掛け合いの窓・吹き出しが使う。会話の名前の欄・キャラ選択でも使い回せるように、掛け合いとは別の部品にした
namespace CharaColor
{
	//色（0〜1）
	struct RGB { float r = 1.0f; float g = 1.0f; float b = 1.0f; };

	//キャラ名の色を探す（表に無い・表が読めない時は false。初めて呼んだ時に表を読む）
	bool Find(const std::string& charaKey, RGB& outColor);

	//表を読み直す（ステージに入る時に呼ぶ＝JSON を直して入り直すと反映される）
	void Reload(void);

	//明るさ（0＝黒、1＝白。人の目の感じ方に合わせた重み）
	float Luminance(const RGB& color);

	//2つの色を混ぜる（t＝0 で a、1 で b）
	RGB Mix(const RGB& a, const RGB& b, float t);
}
