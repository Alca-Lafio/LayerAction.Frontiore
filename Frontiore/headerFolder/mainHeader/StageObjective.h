#pragma once
#include <string>          //std::string（進み具合の文は数字が毎回変わるので、文字列で返す）
#include <cstdint>         //uint8_t（【目指す場所の案内】目指す場所の種類）
#include "StageSettings.h" //ClearConditionType（クリア条件の種類）・LayerID（BlockData.h 経由）
#include "../System/Vector.h" //Vector3（【目指す場所の案内】目指す場所の位置）

//【目指す場所の案内】目指す場所の種類（目印の見た目を分けるのに使う）
enum class ObjectiveTargetKind : uint8_t {
	Goal = 0,  //ゴール（目印は「ゴール」の文字）
	Enemy = 1, //敵（目印は ▼）
};

//【目指す場所の案内】今目指す場所（StageData::FindObjectiveTarget() が決める）
//★種類を足したら、StageData::FindObjectiveTarget() の switch に1行足す★
struct ObjectiveTarget {
	ObjectiveTargetKind kind = ObjectiveTargetKind::Goal; //種類
	Vector3 pos = {};                                     //位置（横・縦はマス単位のワールド座標＝GetPlayerVisualPos() と同じ。奥行きは描画の奥行き＝ピクセル）
	LayerID layerID = LayerID::Layer_Default;             //レイヤー（★ゼロ初期化に頼らない。Layer_Default は 0 ではない★）
	float markerOffsetCells = 0.0f;                       //目印を出す高さ（位置から上へ。マス）
};

//【ステージ目標の表示】クリア条件から「このステージで何をすればいいか」の文を作る関数
//・本編の表示（StageObjectiveDisplay）とエディタのステージ設定が、同じ関数を呼ぶ（ピラー③：エディタで見た文が、そのままプレイで出る）
//・文は2つに分ける。見出し（例：「敵を全滅させろ」）と、進み具合（例：「残り 3 体」「達成！」）
//★種類を足したら、.cpp の2つの switch に1行ずつ足す★（コア処理には触らない。ピラー④）

//見出し（クリア条件ごとに決まった文）。範囲外の値なら "?"（GetClearConditionDisplayName() と同じ扱い）
const char* GetStageObjectiveHeadline(ClearConditionType type);

//進み具合（クリアしたら種類に関係なく "達成！"。敵全滅なら "残り N 体"。それ以外は空の文字列＝出さない）
std::string BuildStageObjectiveProgress(ClearConditionType type, int aliveEnemyCount, bool isCleared);
