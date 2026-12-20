#pragma once
#include <string>
#include <vector>

//【第18週-M4 キャラ選択】ストーリーで「選べる子」を決める
//・解放型：マップ（asset/bin/scenario/story/Map.json）の "startParty"（最初から居る子）＋ クリア済みのノードの "joins"（合流する子）
//・場面型：章のステージの段の "charas"（このステージで選べる子。空なら絞らない）
//・選べる子 ＝ 解放型 ∩ 場面型。並びは Character::CharactersID の順
//・クリア済みのノードは StoryFlow（ストーリーのセーブ）から読む → セーブの形は変えない
//glaze はここでは読まない（シーンのヘッダーから読まれても、glaze の読む順の決まりに触れないように）
namespace StoryParty
{
	//合流済みの子（キャラ番号＝Character::CharactersID の値）。マップを読むたびに求め直す（軽い）
	std::vector<int> GetUnlocked();

	//このステージで選べる子（stageCharas：章のステージの段の "charas"。空なら合流済みの全員）
	std::vector<int> GetChoices(const std::vector<std::string>& stageCharas);

	//キャラ名（"CAESIUS" など）からキャラ番号を探す（見つからなければ -1）
	int FindCharaIndex(const std::string& charaKey);
}
