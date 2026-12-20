#pragma once

//------------------------------------------------
// 使用ライブラリ
//------------------------------------------------
#include <string>
#include <vector>

//------------------------------------------------
// JSON用選択肢
//------------------------------------------------
struct JsonChoice
{
	// 選択肢本文
	std::string text;

	// 遷移先
	int next = -1;

	// 条件フラグ
	std::string condition;
};

//------------------------------------------------
//【St7】JSON用イベント（ノードに入った時に上から順に行う。例：{ "type": "FadeOut", "value": "0.5" }）
//------------------------------------------------
struct JsonEvent
{
	// 種類（FadeOut / FadeIn / Wait / SetFlag / AddLog / PlaySe / PlayBgm）
	std::string type;

	// 値（秒数・フラグ名など。種類ごとに意味が違うので文字列で持つ）
	std::string value;
};

//------------------------------------------------
// JSON用ノード
//------------------------------------------------
struct JsonNode
{
	//【St7】ノードに入った時のイベント
	std::vector<JsonEvent> events;

	// ノードID
	int id = -1;

	// ノード種類
	std::string type;

	// 話者名
	std::string speaker;

	// 本文
	std::string body;

	// 次ノード
	int next = -1;

	// 選択肢
	std::vector<JsonChoice> choices;

	// コメント
	std::string comment;

	// 立ち絵
	std::string portrait;

	// 表情
	std::string expression;

	// 背景
	std::string background;

	//【St7】左・右に並べる子
	std::vector<std::string> left;
	std::vector<std::string> right;

	// BGM
	std::string bgm;

	// ボイス
	std::string voice;

	// Conditionノードで使用する条件フラグ名を保持する
	std::string condition;
};

//------------------------------------------------
// JSONシナリオ
//------------------------------------------------
struct JsonScenario
{
	// バージョン
	int version = 1;

	// シナリオ名
	std::string scenario;

	// ノード一覧
	std::vector<JsonNode> nodes;
};

//------------------------------------------------
// Glaze
//------------------------------------------------
#include <glaze/glaze.hpp>

//Glazeはそのまま見ても対応表が分からないということで、
// そのため、ココから下はその対応表を作る

//------------------------------------------------
// JsonChoice
//------------------------------------------------
template <>
struct glz::meta<JsonChoice>
{
	using T = JsonChoice;

	static constexpr auto value = object(
		"text", &T::text,
		"next", &T::next,
		"condition", &T::condition
	);
};

//------------------------------------------------
// JsonNode
//------------------------------------------------
template <>
struct glz::meta<JsonNode>
{
	using T = JsonNode;

	static constexpr auto value = object(
		"id", &T::id,
		"type", &T::type,
		"speaker", &T::speaker,
		"body", &T::body,
		"next", &T::next,
		"choices", &T::choices,
		"comment", &T::comment,
		"portrait", &T::portrait,
		"expression", &T::expression,
		"background", &T::background,
		"bgm", &T::bgm,
		"voice", &T::voice,
		"condition", &T::condition,
		"events", &T::events,
		"left", &T::left,
		"right", &T::right
	);
};

//------------------------------------------------
//【St7】JsonEvent
//------------------------------------------------
template <>
struct glz::meta<JsonEvent>
{
	using T = JsonEvent;

	static constexpr auto value = object(
		"type", &T::type,
		"value", &T::value
	);
};

//------------------------------------------------
// JsonScenario
//------------------------------------------------
template <>
struct glz::meta<JsonScenario>
{
	using T = JsonScenario;

	static constexpr auto value = object(
		"version", &T::version,
		"scenario", &T::scenario,
		"nodes", &T::nodes
	);
};