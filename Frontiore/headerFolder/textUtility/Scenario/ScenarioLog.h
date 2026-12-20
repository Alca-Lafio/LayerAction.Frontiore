#pragma once
#include <string>
#include "../../System/ConsoleLogger.h" //コンソール出力（文字化けしない版）

//【St1】ScenarioEngine 側のログをコンソールへ出す小さな窓口
//移植元の OutputDebugStringA(...) をこれに置き換えるだけで済むように、同じ「const char*」を受け取る
inline void ScenarioLog(const char* text)
{
	//空なら何も出さない
	if (text == nullptr) return;

	//移植元は末尾に "\n" を付けているが、ConsoleLogger::Log は自分で改行するので外す
	std::string message = text;
	while (!message.empty() && (message.back() == '\n' || message.back() == '\r')) {
		message.pop_back();
	}

	//他のログと見分けられるように頭に付けて出す
	ConsoleLogger::Log("[Scenario] " + message);
}
