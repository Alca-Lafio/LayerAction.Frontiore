#pragma once
#include <memory> //std::unique_ptr（CreateEffectCommand() の戻り値）を使うために必要
#include "EffectTypes.h" //EffectContext・EffectCommandSpecを使うために必要

class TemporaryMarkDrawer; //前方宣言（描く時に参照で受け取るだけなので、cls_Object を巻き込まない）

//【AL-3 10A1】演出のコマンド（基底クラス）
//種類ごとの動きは派生クラスが書く。実行器（EffectPlayer）は、この基底クラスのポインタで全部の種類をまとめて扱う
//C++の補足：「= 0」が付いた仮想関数は「中身は派生クラスが必ず書く」約束（純粋仮想関数）。
//　　　　　 これを1つでも持つクラスは抽象クラスになり、それ自体は作れない（派生クラスだけ作れる）
class EffectCommand
{
public:
	//★デストラクタは virtual にする★（基底クラスのポインタで消した時に、派生クラスの後片付けも呼ばれるように）
	//C++の補足：「= default」は「中身は自動で作ってよい」の意味
	virtual ~EffectCommand() = default;

	//始める（再生の文脈を受け取る）
	virtual void Start(const EffectContext& context) = 0;

	//1フレーム進める（実行器の Advance() から、1描画フレームに1回呼ばれる）
	virtual void Update(void) = 0;

	//終わったか（終わったコマンドは実行器が一覧から消す）
	virtual bool IsFinished(void) const = 0;

	//ワールドの中に描く（StageData::Draw() のフェーズ③から呼ばれる）
	virtual void DrawWorld(TemporaryMarkDrawer& markDrawer) const = 0;

	//【第16週-M3】今フレームの画面の揺れのずれ（マス。カメラが動く向き：右・上が正）
	//★「= 0」にせず、既定で (0, 0) を返す★（揺れないコマンドは上書きしなくてよい。ShowMarkCommand は触らずに済む）
	virtual Vector2 GetCameraShakeOffsetCells(void) const { return MakeFloat2(0.0f, 0.0f); }
};

//【AL-3 10A1】印を出すコマンド：起点位置に、仮の印を指定フレームだけ描く（色・大きさを持つ。終わりに向かって薄くなる）
class ShowMarkCommand : public EffectCommand
{
public:
	//表の指定から、色・大きさ・長さを写して作る
	explicit ShowMarkCommand(const EffectCommandSpec& spec);

	//C++の補足：override は「基底クラスの仮想関数を上書きしている」ことの印（名前・引数を間違えるとコンパイルエラーで教えてくれる）
	void Start(const EffectContext& context) override;
	void Update(void) override;
	bool IsFinished(void) const override;
	void DrawWorld(TemporaryMarkDrawer& markDrawer) const override;

private:
	Vector4_ColorCode m_color = { 255, 255, 255, 255 }; //色
	float m_sizeCells = 1.0f;                            //大きさ（マス）
	int m_durationFrames = 1;                            //長さ（F。1以上）
	int m_elapsedFrames = 0;                             //経過（F）
	Vector3 m_pos = { 0.0f, 0.0f, 0.0f };               //描く位置（XYはマス、Zは描画Z）
};

//【第16週-M3】画面を揺らすコマンド：指定フレームだけ画面を揺らす（何も描かない。揺れのずれを返すだけ）
//向きは「区間」（向きを変える間隔ぶんのフレーム）ごとに変わり、幅は終わりに向かって0へ小さくなる
//★乱数生成器は持たない★（区間の番号から計算で向きを決めるので、同じ演出なら毎回同じ揺れになる）
class CameraShakeCommand : public EffectCommand
{
public:
	//表の指定から、幅・揺れ方・間隔・長さを写して作る（不正な値はここで補正する）
	explicit CameraShakeCommand(const EffectCommandSpec& spec);

	void Start(const EffectContext& context) override;
	void Update(void) override;
	bool IsFinished(void) const override;
	void DrawWorld(TemporaryMarkDrawer& markDrawer) const override;
	Vector2 GetCameraShakeOffsetCells(void) const override;

private:
	//区間 intervalIndex の向き×強さを求めて m_currentDirection に入れる（全方向の時は m_angleRadians も更新する）
	void UpdateDirectionForInterval(int intervalIndex);

	float m_amplitudeCells = 0.0f;                              //幅（マス。0以上に補正済み）
	CameraShakePattern m_pattern = CameraShakePattern::Omni;    //揺れ方
	int m_intervalFrames = 1;                                   //向きを変える間隔（F。1以上）
	int m_durationFrames = 1;                                   //長さ（F。1以上）
	int m_elapsedFrames = 0;                                    //経過（F）
	Vector2 m_currentDirection = { 0.0f, 0.0f };                //今の区間の向き×強さ（長さは0.6〜1.0。例）
	float m_angleRadians = 0.0f;                                //今の区間の角度（ラジアン。全方向の時だけ使う。次の区間を決めるために覚えておく）
};

//【AL-3 10A1】表の指定（種類と値）から、本物のコマンドを作る
//表には「どの種類を、どの値で」だけを書き、再生する時にここで種類を見て作る（表は起動後に変えないので、何回再生しても汚れない）
//C++の補足：std::unique_ptr は「持ち主が1人だけのポインタ」。持ち主（一覧）から消えると自動で delete される
std::unique_ptr<EffectCommand> CreateEffectCommand(const EffectCommandSpec& spec);
