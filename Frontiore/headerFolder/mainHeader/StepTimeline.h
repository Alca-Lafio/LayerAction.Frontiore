#pragma once
#include <vector>
#include "ComboData.h"       //ComboStepData（段のデータ）
#include "PlayerActionKind.h" //PlayerActionKind（通常攻撃・スマッシュ・チェイス）

//【骨アニメ-4】段のタイミング（判定が出るフレーム・キャンセル受付）を求める共通の関数
//もとは Act17 の窓（TuningEditorWindow.cpp）の中にあった物を、骨アニメのエディタの時間軸でも使えるよう取り出した（中身は今まで通り）
//★Act17 の P1 の帯・プレビュー再生と、骨アニメの時間軸の帯が、同じ1つの計算を使う（帯が食い違わない）★

//段のタイミング（ゲームと同じ補正をした後の値）
struct StepTimelineInfo
{
	int duration = 0;           //段の長さ（チェイスは補正後）
	int hitStartFrame = 0;      //使う判定フレーム（段の長さに収めた値。チェイスは補正後）
	int cancelStartFrame = 0;   //受付開始（スマッシュ・チェイスは補正後）
	std::vector<int> hitFrames; //判定が出るフレームの一覧（多段・連続発射は複数）
};

//段のタイミングを求める
//isSmash：スマッシュの段か。chaseTravelFrames：チェイスの段なら移動フレーム数（0＝チェイスではない）
StepTimelineInfo MakeStepTimelineInfo(const ComboStepData& step, bool isSmash, int chaseTravelFrames);

//【骨アニメ-4】キャラ番号・種類・段番号から、段のデータを引く（無ければ nullptr）
//outIsSmash・outChaseTravelFrames：MakeStepTimelineInfo() に渡す値（スマッシュか・チェイスの移動フレーム数）
//★書き換えられる参照を返す（骨アニメのエディタが「判定の4点を骨に合わせる」で書き換えるため）★
ComboStepData* FindStepDataForAction(int charaIndex, PlayerActionKind kind, int step, bool& outIsSmash, int& outChaseTravelFrames);
