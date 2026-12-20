#include "../../../headerFolder/textUtility/Scenario/ScenarioCompiler.h"

#include <glaze/binary.hpp>

#include <cstddef>
#include "../../../headerFolder/textUtility/Scenario/ScenarioLog.h" //【St1】ログはコンソールへ
#include <fstream>
#include <string>
#include <vector>

#include "../../../headerFolder/textUtility/Scenario/NovelLoader.h"
#include "../../../headerFolder/textUtility/Scenario/ScenarioValidator.h"
#include <filesystem>


//------------------------------------------------
// ノード一覧をバイナリ形式へ変換して保存する
//------------------------------------------------
bool ScenarioCompiler::Compile(
	const std::vector<NovelNode>& nodes,
	const std::filesystem::path& outputPath)
{
	// 変換後のバイナリデータを保存する
	std::string buffer;

	// ノード一覧をGlazeのバイナリ形式へ変換する
	const auto error =
		glz::write_binary(
			nodes,
			buffer);

	// バイナリ変換に失敗したか確認する
	if (error)
	{
		// 変換失敗をデバッグ出力する
		ScenarioLog(
			"Scenario binary serialization failed.\n");

		// コンパイル失敗を返す
		return false;
	}

	// 出力先の親フォルダーを取得する
	const std::filesystem::path parentPath =
		outputPath.parent_path();

	// 親フォルダーが指定されている場合だけ作成する
	if (!parentPath.empty())
	{
		// フォルダー作成時のエラーを受け取る
		std::error_code directoryError;

		// 存在しないフォルダーをまとめて作成する
		std::filesystem::create_directories(
			parentPath,
			directoryError);

		// フォルダー作成に失敗したか確認する
		if (directoryError)
		{
			// 失敗したフォルダーをデバッグ出力する
			ScenarioLog(
				("Failed to create output directory : " +
					parentPath.string() +
					"\n").c_str());

			// コンパイル失敗を返す
			return false;
		}
	}

	// バイナリファイルとして出力先を開く
	std::ofstream file(
		outputPath,
		std::ios::binary |
		std::ios::trunc);

	// 出力ファイルを開けたか確認する
	if (!file.is_open())
	{
		// ファイルを開けなかったことを通知する
		ScenarioLog(
			("Failed to open binary output file : " +
				outputPath.string() +
				"\n").c_str());

		// コンパイル失敗を返す
		return false;
	}

	// 変換済みバイナリデータをファイルへ書き込む
	file.write(
		buffer.data(),
		static_cast<std::streamsize>(
			buffer.size()));

	// 書き込みに失敗したか確認する
	if (!file)
	{
		// 書き込み失敗をデバッグ出力する
		ScenarioLog(
			("Failed to write binary scenario file : " +
				outputPath.string() +
				"\n").c_str());

		// ファイルを閉じる
		file.close();

		// 不完全な出力ファイルを削除する
		std::error_code removeError;

		// 削除結果はここでは無視する
		std::filesystem::remove(
			outputPath,
			removeError);

		// コンパイル失敗を返す
		return false;
	}

	// ファイルを明示的に閉じる
	file.close();

	// 出力成功をデバッグ表示する
	ScenarioLog(
		("Scenario compiled successfully : " +
			outputPath.string() +
			"\n").c_str());

	// コンパイル成功を返す
	return true;
}

//------------------------------------------------
// JSONシナリオを検証してBEVEへ変換する
//------------------------------------------------
bool CompileScenarioFile(
	const std::filesystem::path& jsonPath,
	const std::filesystem::path& bevePath,
	int startNodeId)
{
	// JSONから読み込んだノードを保存する
	std::vector<NovelNode> nodes;

	// JSONシナリオを読み込む
	if (!NovelLoader::Load(
		jsonPath,
		nodes))
	{
		// JSON読み込み失敗を通知する
		ScenarioLog(
			"Scenario JSON load failed.\n");

		// コンパイル失敗を返す
		return false;
	}

	// シナリオ全体を検証する
	const std::vector<std::string> validationErrors =
		ScenarioValidator::Validate(
			nodes,
			startNodeId);

	// 検証エラーが存在するか確認する
	if (!validationErrors.empty())
	{
		// 検証エラーの見出しを表示する
		ScenarioLog(
			"Scenario validation failed:\n");

		// 発見したエラーをすべて表示する
		for (const std::string& error :
			validationErrors)
		{
			// 一件分の表示文字列を作成する
			const std::string message =
				"- " +
				error +
				"\n";

			// Visual Studioの出力欄へ表示する
			ScenarioLog(
				message.c_str());
		}

		// 不正なデータなのでBEVEへ変換しない
		return false;
	}

	// 検証済みノードをBEVEファイルへ保存する
	if (!ScenarioCompiler::Compile(
		nodes,
		bevePath))
	{
		// BEVE変換失敗を通知する
		ScenarioLog(
			"Scenario BEVE compilation failed.\n");

		// コンパイル失敗を返す
		return false;
	}

	// 全工程の成功を返す
	return true;
}