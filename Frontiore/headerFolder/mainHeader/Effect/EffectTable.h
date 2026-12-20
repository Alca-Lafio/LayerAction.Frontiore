#pragma once
#include <vector> //std::vector（表そのもの）を使うために必要
#include <string> //std::string（名前で引く）を使うために必要
#include "EffectTypes.h" //EffectDefinitionを使うために必要

//【AL-3 10A1】演出の表
//起動時（最初に呼ばれた時）にコードで1回だけ作る。★要素数は起動後に変えない★（実行器が要素の住所を持つため）
//仮の印用の演出ID：1＝ヒット（小）、2＝ヒット（大）、3＝印（汎用）
//★演出を足す時は、EffectTable.cpp の表に1つ足すだけ★（Act17のP2の一覧・当たりの演出の範囲にも自動で出る）

//表を返す
const std::vector<EffectDefinition>& GetEffectTable(void);

//IDから演出を引く。0（なし）ならnullptr。見つからなければnullptr＋ログ（1つのIDにつき1回だけ）
const EffectDefinition* FindEffectDefinition(int effectID);

//名前から演出IDを引く（St7用）。見つからなければ0（なし）
int FindEffectIDByName(const std::string& name);

//表の中で一番大きい演出ID（Act17の「当たりの演出」の範囲の上限に使う）
int GetMaxEffectID(void);
