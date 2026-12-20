#pragma once
#include <cstdint> //uint8_t（PlayerActionKindの型）を使うために必要

//【AL-3 10A1】プレイヤーが実行中のアクションの種類
//実行中の攻撃を「種類＋段番号」で持つ（段のデータは、この2つから毎回引く）
//※PlayerActor.h から切り出した（パラメータ調整の窓も「今のアクションの種類」を受け取るため。
//　PlayerActor.h は Windows.h を巻き込むので、窓のヘッダーからは読みたくない）
//※列挙型は登録しない（共通ルール）。番号も保存しないので明示しない
//※11A2でスライド、13A2で必殺技を足す
enum class PlayerActionKind : uint8_t
{
	None,         //何も実行していない
	NormalAttack, //通常攻撃（段番号＝コンボの段）
	Smash,        //スマッシュ（段番号は0）
	Chase,        //【AL-5 11A1】チェイス（段番号は0。段の0フレーム目＝移動開始。移動中も実行中の種類はチェイス）
	Slide,        //【AL-5 11A2】スライド（★先行入力の種類としてだけ使う★。実行中の種類にはならない。スライド中かは IsSliding() で状態から導く）
	Ougi,         //【AL-6 13A2】必殺技（先行入力の種類と、余韻の間の実行中の種類。段のデータは持たない＝GetExecutingStep() は nullptr）
};
