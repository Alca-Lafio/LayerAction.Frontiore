#pragma once

#include <string>
#include <format>
#include <Windows.h>

// コンソールへ文字化けせずに日本語/英語を出力するための機能をまとめた名前空間
// std::cout / std::wcout を使わず、WriteConsoleW経由で直接出力する方式
namespace ConsoleLogger
{
	// 完成済みの文字列（UTF-8のstd::string）をそのままコンソールへ出力する
	// 末尾には自動で改行が付与される（std::endl相当）
	void Log(const std::string& message);

	// std::format風に{}へ値を差し込んでから出力する版
	// 例：ConsoleLogger::LogF("配置しました。(gridX={}, gridY={})", x, y);
	// テンプレート関数のため、中身もここ（ヘッダー側）に書く必要がある
	template<typename... Args>
	void LogF(std::format_string<Args...> fmt, Args&&... args)
	{
		// まずstd::formatで通常のUTF-8文字列を組み立てる
		std::string formatted = std::format(fmt, std::forward<Args>(args)...);

		// 組み立てた文字列を、実際の出力処理(Log)に渡す
		Log(formatted);
	}

	// UTF-8のstd::stringを、文字化けしないワイド文字列(std::wstring)に変換する
	// MessageBoxW等、ワイド文字列を要求するWindows APIに渡す際に使う
	std::wstring Utf8ToWide(const std::string& utf8);
}
