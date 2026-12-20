
#include <windows.h>
#include "../../headerFolder/textUtility/UtfConvert.h"

namespace ui
{
	namespace text
	{
		// UTF8文字列 → UTF16文字列変換
		std::wstring Utf8ToUtf16(const std::string& utf8)
		{
			// 空文字なら空wstring返却
			if (utf8.empty()) return L"";

			// UTF16変換後に必要な文字数取得
			const int required = MultiByteToWideChar(
				CP_UTF8,                 // UTF8入力
				0,                       // フラグ無し
				utf8.c_str(),            // 入力文字列
				(int)utf8.size(),        // 入力文字数
				nullptr,                 // 出力先無し
				0                        // 必要サイズ取得モード
			);

			// 取得失敗
			if (required <= 0) return L"";

			// 出力wstring確保
			std::wstring out;

			// 必要サイズ分リサイズ
			out.resize((size_t)required);

			// UTF8 → UTF16変換実行
			const int written = MultiByteToWideChar(
				CP_UTF8,                 // UTF8入力
				0,                       // フラグ無し
				utf8.c_str(),            // 入力文字列
				(int)utf8.size(),        // 入力文字数
				&out[0],                 // 出力先
				required                 // 出力サイズ
			);

			// 変換失敗
			if (written <= 0) return L"";

			// UTF16文字列返却
			return out;
		}
	}
}