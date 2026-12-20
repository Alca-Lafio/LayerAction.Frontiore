#pragma once
#include "Character.h"           //Character::CharactersIDを使うために必要
#include "EnemyTypeDefinition.h" //EnemyTypeIDを使うために必要

//【AL-1 Act17】調整値をパラメータ調整の登録簿（RootGameData::tuningRegistry）へ登録する
//各タスクは、自分が足した調整値をこの関数の中へ自分で登録する（共通ルール）
//最後に登録を締め切る。2回目の呼び出しはログを出して何もしない
//※RootGameData::Init() の中で、playableData・enemyTypeDefinitions を作った後に1回だけ呼ぶ
//★登録した後で playableData・各キャラの comboData.steps・enemyTypeDefinitions の要素数を変えないこと★
//（要素の住所が変わり、登録簿が壊れた場所を指すため）
void RegisterAllTuningParams(void);

//キャラ番号から、CSV・連結キーに書く名前を返す（Character.h の列挙子と同じ英字。例：CAESIUS）
//番号の並びに頼らず switch で1人ずつ書く（列挙型の並びを変えても名前がずれないように）
const char* GetCharaKeyName(Character::CharactersID charaID);

//敵の種類の番号から、CSV・連結キーに書く名前を返す（例：Default）
const char* GetEnemyTypeKeyName(EnemyTypeID typeID);
