#include "../../../headerFolder/textUtility/Scenario/ScenarioBinaryLoader.h"

#include <glaze/binary.hpp>

#include "../../../headerFolder/textUtility/Scenario/ScenarioLog.h" //【St1】ログはコンソールへ
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

//------------------------------------------------
// コンパイル済みシナリオを読み込む
//------------------------------------------------
bool ScenarioBinaryLoader::Load(
	const std::filesystem::path& path,
	std::vector<NovelNode>& outNodes)
{
	// 前回読み込んだシナリオを消去する
	outNodes.clear();

	// バイナリモードでファイルを開く
	std::ifstream file(
		path,
		std::ios::binary);

	// ファイルを開けなかった場合は失敗にする
	if (!file.is_open())
	{
		// 読み込みに失敗したファイル名を表示する
		ScenarioLog(
			("Failed to open scenario binary file : " +
				path.string() +
				"\n").c_str());

		// 読み込み失敗を返す
		return false;
	}

	// ファイル末尾へ移動する
	file.seekg(
		0,
		std::ios::end);

	// ファイルサイズを取得する
	const std::streampos fileSize =
		file.tellg();

	// ファイルサイズを取得できなかった場合は失敗にする
	if (fileSize < 0)
	{
		// ファイルサイズ取得失敗を表示する
		ScenarioLog(
			("Failed to get scenario binary file size : " +
				path.string() +
				"\n").c_str());

		// 読み込み失敗を返す
		return false;
	}

	// 空のファイルはシナリオとして扱えない
	if (fileSize == 0)
	{
		// 空ファイルであることを表示する
		ScenarioLog(
			("Scenario binary file is empty : " +
				path.string() +
				"\n").c_str());

		// 読み込み失敗を返す
		return false;
	}

	// ファイル先頭へ戻る
	file.seekg(
		0,
		std::ios::beg);

	// ファイル全体を保存するバッファを確保する
	std::string buffer(
		static_cast<std::size_t>(fileSize),
		'\0');

	// ファイル全体をバッファへ読み込む
	file.read(
		buffer.data(),
		static_cast<std::streamsize>(
			buffer.size()));

	// ファイル読み込みに失敗したか確認する
	if (!file)
	{
		// ファイル読み込み失敗を表示する
		ScenarioLog(
			("Failed to read scenario binary file : " +
				path.string() +
				"\n").c_str());

		// 読み込み途中のデータを破棄する
		outNodes.clear();

		// 読み込み失敗を返す
		return false;
	}

	// バイナリデータからノード一覧を復元する
	const auto error =
		glz::read_binary(
			outNodes,
			buffer);

	// Glazeによる復元エラーを確認する
	if (error)
	{
		// 復元失敗を表示する
		ScenarioLog(
			("Scenario binary deserialization failed : " +
				path.string() +
				"\n").c_str());

		// 中途半端に復元されたデータを破棄する
		outNodes.clear();

		// 読み込み失敗を返す
		return false;
	}

	// ノードが一件も復元されなかった場合は失敗にする
	if (outNodes.empty())
	{
		// 空のシナリオだったことを表示する
		ScenarioLog(
			("Scenario binary contains no nodes : " +
				path.string() +
				"\n").c_str());

		// 読み込み失敗を返す
		return false;
	}

	// 読み込み成功を表示する
	ScenarioLog(
		("Scenario binary loaded successfully : " +
			path.string() +
			"\n").c_str());

	// 読み込み成功を返す
	return true;
}