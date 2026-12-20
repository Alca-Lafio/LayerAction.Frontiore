#pragma once

#include "NovelTypes.h"

#include <filesystem>
#include <vector>

//------------------------------------------------
// コンパイル済みシナリオを読み込むクラス
//------------------------------------------------
class ScenarioBinaryLoader
{
public:

	//------------------------------------------------
	// バイナリファイルからノード一覧を復元する
	//------------------------------------------------
	static bool Load(
		const std::filesystem::path& path,
		std::vector<NovelNode>& outNodes);
};