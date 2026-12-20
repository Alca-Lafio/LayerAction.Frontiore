#pragma once

#include <filesystem>
#include <vector>

#include "NovelTypes.h"

//------------------------------------------------
// シナリオをBEVE形式へ変換して保存するクラス
//------------------------------------------------
class ScenarioCompiler
{
public:

	//------------------------------------------------
	// ノード一覧をBEVEファイルへ保存する
	//------------------------------------------------
	static bool Compile(
		const std::vector<NovelNode>& nodes,
		const std::filesystem::path& outputPath);
};

bool CompileScenarioFile(
	const std::filesystem::path& jsonPath,
	const std::filesystem::path& bevePath,
	int startNodeId);
