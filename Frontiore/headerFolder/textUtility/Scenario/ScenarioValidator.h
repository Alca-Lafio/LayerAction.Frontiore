#pragma once

#include <string>
#include <vector>

// NovelNodeの定義を使用する
#include "NovelTypes.h"

//------------------------------------------------
// シナリオ全体の整合性を検証するクラス
//------------------------------------------------
class ScenarioValidator
{
public:

	//------------------------------------------------
	// シナリオを検証してエラー一覧を返す
	//------------------------------------------------
	static std::vector<std::string> Validate(
		const std::vector<NovelNode>& nodes,
		int startNodeId);
};