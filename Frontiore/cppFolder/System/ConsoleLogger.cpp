#include "../../headerFolder/System/ConsoleLogger.h"

namespace ConsoleLogger
{
	// UTF-8→UTF-16(std::wstring)への変換処理
// 元々Log()内にあった①②③の変換ロジックを、そのままこちらへ切り出しただけ
	std::wstring Utf8ToWide(const std::string& utf8) {
		int requiredSize = MultiByteToWideChar(
			CP_UTF8,
			0,
			utf8.c_str(),
			-1,
			nullptr,
			0
		);

		if (requiredSize <= 0) {
			return std::wstring(); //変換失敗時は空文字列を返す
		}

		std::wstring wideMessage(requiredSize, L'\0');

		MultiByteToWideChar(
			CP_UTF8,
			0,
			utf8.c_str(),
			-1,
			wideMessage.data(),
			requiredSize
		);

		if (!wideMessage.empty() && wideMessage.back() == L'\0') {
			wideMessage.pop_back();
		}

		return wideMessage;
	}

	// UTF-8文字列を、文字化けせずにコンソールへ出力する実処理
	void Log(const std::string& message) {
		// 末尾に改行を追加した状態にしておく（std::endl相当）
		std::string withNewLine = message + "\n";

		//これまでこの場に直接書かれていた変換処理を、Utf8ToWide()の呼び出しに置き換える
		std::wstring wideMessage = Utf8ToWide(withNewLine);
		if (wideMessage.empty()) {
			return;
		}

		// ④標準出力（コンソール）のハンドルを取得する
		HANDLE hConsole = GetStdHandle(STD_OUTPUT_HANDLE);

		// ハンドルが無効な場合（コンソールが存在しない等）は書き込まずに終了
		if (hConsole == INVALID_HANDLE_VALUE || hConsole == nullptr) {
			return;
		}

		// ⑤WriteConsoleWで直接コンソールへワイド文字列を書き込む
		//   std::cout / std::wcoutのストリーム状態に一切左右されないのがポイント
		DWORD written = 0;
		WriteConsoleW(
			hConsole,
			wideMessage.c_str(),
			static_cast<DWORD>(wideMessage.size()),
			&written,
			nullptr
		);
	}
}