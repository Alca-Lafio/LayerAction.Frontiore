#pragma once
#include "../../System/cls_Object.h" //cls_Object（板1枚）を持つために必要
#include "../../System/Vector.h"     //Vector3・Vector4_ColorCodeを使うために必要

//【AL-3 10A1】仮の印を描く部品
//演出の「印を出す」コマンド（ShowMarkCommand）と、状態に付く印（スマッシュの方向）の両方がこれで描く（描き方を共有する）
//中身は Panel.png（白の板1枚）に色を付けて描くだけ。1つを使い回す（スタンプ方式）
//StageData が1つ持ち、Init()・Uninit() する
class TemporaryMarkDrawer
{
public:
	//板を初期化する（StageData::Init() から）
	void Init(void);

	//板を解放する（StageData::Uninit() から）
	void Uninit(void);

	//仮の印を1つ描く
	//pos：X・Y＝マス、Z＝描画Z（ピクセル。SlotToWorldZ() と同じ単位）。sizeCells：一辺の大きさ（マス）
	//★StageData::Draw() のフェーズ③（半透明）の中で呼ぶこと★
	void Draw(const Vector3& pos, const Vector4_ColorCode& color, float sizeCells);

private:
	//印を描く板（白の板1枚に色を付ける）
	cls_Object m_panel;
};
