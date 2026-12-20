#include "glaze/glaze.hpp"                           //表の JSON を読む（★一番先に読む★：後に Windows.h の min/max マクロが入ると glaze が壊れるため）
#include "../../headerFolder/mainHeader/CharaColor.h"
#include "../../headerFolder/System/ConsoleLogger.h" //ログはコンソールへ
#include <map>
#include <fstream>
#include <sstream>

namespace {
	//表の置き場所
	constexpr const char* kTablePath = "asset/bin/data/CharaColor.json";

	//読んだ表（キャラ名 → 色）と、読んだかどうか
	std::map<std::string, CharaColor::RGB> s_table;
	bool s_loaded = false;

	//"#RRGGBB" を色にする（形が違えば false）
	bool ParseHex(const std::string& text, CharaColor::RGB& out) {
		if (text.size() != 7 || text[0] != '#') return false;
		unsigned int value = 0;
		for (std::size_t i = 1; i < 7; ++i) {
			const char c = text[i];
			unsigned int digit = 0;
			if (c >= '0' && c <= '9') digit = static_cast<unsigned int>(c - '0');
			else if (c >= 'a' && c <= 'f') digit = static_cast<unsigned int>(c - 'a' + 10);
			else if (c >= 'A' && c <= 'F') digit = static_cast<unsigned int>(c - 'A' + 10);
			else return false;
			value = value * 16 + digit;
		}
		out.r = static_cast<float>((value >> 16) & 0xFF) / 255.0f;
		out.g = static_cast<float>((value >> 8) & 0xFF) / 255.0f;
		out.b = static_cast<float>(value & 0xFF) / 255.0f;
		return true;
	}

	//表を読む（読めなくても落ちない。空の表＝どの子も既定の色）
	void LoadTable(void) {
		s_loaded = true;
		s_table.clear();
		std::ifstream file(kTablePath);
		if (!file) {
			ConsoleLogger::LogF("[CharaColor] {} がありません（既定の色を使います）", kTablePath);
			return;
		}
		std::stringstream ss;
		ss << file.rdbuf();
		std::map<std::string, std::string> raw; //キャラ名 → "#RRGGBB"
		if (const auto err = glz::read_json(raw, ss.str())) {
			ConsoleLogger::LogF("[CharaColor] {} を読めませんでした（既定の色を使います）", kTablePath);
			return;
		}
		for (const auto& [key, hex] : raw) { //C++17：構造化束縛で、組の2つを名前で受け取る
			CharaColor::RGB color;
			if (ParseHex(hex, color)) s_table[key] = color;
			else ConsoleLogger::LogF("[CharaColor] {} の色 \"{}\" は #RRGGBB の形ではないので飛ばします", key, hex);
		}
	}
}

bool CharaColor::Find(const std::string& charaKey, RGB& outColor) {
	if (!s_loaded) LoadTable();
	const auto it = s_table.find(charaKey);
	if (it == s_table.end()) return false;
	outColor = it->second;
	return true;
}

void CharaColor::Reload(void) {
	LoadTable();
}

float CharaColor::Luminance(const RGB& color) {
	return 0.299f * color.r + 0.587f * color.g + 0.114f * color.b;
}

CharaColor::RGB CharaColor::Mix(const RGB& a, const RGB& b, float t) {
	return { a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t };
}
