#pragma once
#include <cstdint> //uint8_t・uint32_tを使うために必要
#include <string>  //std::string（演出の名前）を使うために必要
#include <vector>  //std::vector（ステップ・コマンドの指定の並び）を使うために必要
#include "../../System/Vector.h" //Vector3・Vector4_ColorCodeを使うために必要（Windows.hを巻き込まない）

//【AL-3 10A1】演出の実行器で使う「データ」の型
//★ここに書くのは「表に書く物」だけ★（実際に動くコマンドは EffectCommand.h。表は起動後に変えない）

//演出を再生する時の文脈（どこで・どちら向きに・誰の演出か）
//10A1で使うのは起点位置だけ
struct EffectContext
{
	//起点位置。X・Y＝マス、Z＝★描画Z（ピクセル。SlotToWorldZ() と同じ単位）★（EnemyActor::GetVisualPos() と同じ決まり）
	Vector3 originPos = { 0.0f, 0.0f, 0.0f };
	float directionX = 1.0f; //向き（+1：右、−1：左）
	uint32_t ownerID = 0;    //持ち主のID（0＝なし）。★ポインタは持たない★（持ち主が消えても危なくないように）
};

//【第16週-M3】画面の揺れ方（表に書く用）
//※列挙型は登録しない（共通ルール）。番号も保存しないので明示しない
//※揺れ方を足す時は、ここに1つ足し、EffectCommand.cpp の CameraShakeCommand の向きを決める switch に1つ足す
//※EffectCommandSpec の項目の型として使うので、EffectCommandSpec より前に書く
enum class CameraShakePattern : uint8_t
{
	Omni,       //全方向（区間ごとに、だいたい反対側の向きへ変わる）
	Horizontal, //横だけ（区間ごとに＋／−が入れ替わる）
	Vertical,   //縦だけ（区間ごとに＋／−が入れ替わる）
};

//コマンドの種類（表に書く用）
//※列挙型は登録しない（共通ルール）。番号も保存しないので明示しない
//※種類を足す時は、ここに1つ足し、EffectCommand.cpp の CreateEffectCommand() の switch に1行足す
enum class EffectCommandType : uint8_t
{
	ShowMark,    //印を出す（位置に仮の印を指定フレームだけ描く）
	CameraShake, //【第16週-M3】画面を揺らす（透視投影で描く物だけが揺れる）
};

//コマンドの指定（「どの種類のコマンドを、どの値で」。表に書く物）
//※種類ごとに使う値だけを読む（印を出す：色・大きさ・長さ／画面を揺らす：長さ・揺れの3項目）
struct EffectCommandSpec
{
	EffectCommandType type = EffectCommandType::ShowMark; //コマンドの種類
	Vector4_ColorCode color = { 255, 255, 255, 255 };    //色（印を出す）
	float sizeCells = 1.0f;                               //大きさ（マス。印を出す）
	int durationFrames = 10;                              //長さ（F）。画面を揺らす：揺れの長さにも使う
	float shakeAmplitudeCells = 0.0f;                                //【第16週-M3】画面を揺らす：揺れの幅（マス。アクティブレイヤーの物が何マス揺れて見えるか）
	CameraShakePattern shakePattern = CameraShakePattern::Omni;      //【第16週-M3】画面を揺らす：揺れ方
	int shakeIntervalFrames = 2;                                     //【第16週-M3】画面を揺らす：向きを変える間隔（F）
};

//ステップ1つ＝並行に動くコマンドの指定の集まり＋次のステップへ進むまでのフレーム数
struct EffectStep
{
	std::vector<EffectCommandSpec> commands; //このステップで同時に始めるコマンド
	int durationFrames = 0;                  //次のステップへ進むまで（F）。0なら、このステップで一番長いコマンドの長さ
};

//演出1つ＝ID・名前・ステップの列
struct EffectDefinition
{
	int id = 0;                    //演出ID（0＝なし。表の中で重ならないこと）
	std::string name;              //名前（英字。St7で名前から番号を引くのに使う）
	std::vector<EffectStep> steps; //ステップの列（前から順に進む）
};
