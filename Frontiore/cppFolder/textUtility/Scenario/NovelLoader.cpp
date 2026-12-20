#include "../../../headerFolder/textUtility/Scenario/NovelLoader.h"

#include "../../../headerFolder/textUtility/Scenario/NovelJsonTypes.h"
#include "../../../headerFolder/textUtility/Scenario/NovelTypes.h"

#include <glaze/glaze.hpp>
#include <fstream>
#include <sstream>
#include "../../../headerFolder/textUtility/Scenario/ScenarioLog.h" //【St1】ログはコンソールへ
#include <utility>

//------------------------------------------------
// ノード種類文字列を列挙型へ変換する
//------------------------------------------------
static bool ParseNodeType(
	const std::string& typeUtf8,
	NovelNodeType& outType)
{
	// 会話ノードを変換する
	if (typeUtf8 == "Dialogue")
	{
		outType = NovelNodeType::Dialogue;
		return true;
	}

	// 選択肢ノードを変換する
	if (typeUtf8 == "Choice")
	{
		outType = NovelNodeType::Choice;
		return true;
	}

	// ジャンプノードを変換する
	if (typeUtf8 == "Jump")
	{
		outType = NovelNodeType::Jump;
		return true;
	}

	// 条件分岐ノードを変換する
	if (typeUtf8 == "Condition")
	{
		outType = NovelNodeType::Condition;
		return true;
	}

	// 未対応のノード種類なので変換失敗を返す
	return false;
}

//------------------------------------------------
// JSON選択肢をゲーム用選択肢へ変換する
//------------------------------------------------
static NovelChoice ConvertChoice(const JsonChoice& src)
{
	// 出力用
	NovelChoice dst{};

	// 選択肢本文
	dst.textUtf8 = src.text;

	// 遷移先ノード
	dst.nextNodeId = src.next;

	// 条件フラグ
	dst.conditionFlagUtf8 = src.condition;

	// 完成
	return dst;
}

//------------------------------------------------
// JSONノードをゲーム用ノードへ変換する
//------------------------------------------------
static bool ConvertNode(
	const JsonNode& src,
	NovelNode& outNode)
{
	// 出力用ノードを作成する
	NovelNode dst{};

	// ノードIDを設定する
	dst.id = src.id;

	// ノード種類の変換を試みる
	if (!ParseNodeType(src.type, dst.type))
	{
		// 不明なノード種類をデバッグ出力する
		ScenarioLog(
			("Unknown Node Type : " +
				src.type +
				" in Node " +
				std::to_string(src.id) +
				"\n").c_str());

		// ノード変換失敗を返す
		return false;
	}

	// 話者を設定する
	dst.speakerUtf8 = src.speaker;

	// 本文を設定する
	dst.bodyUtf8 = src.body;

	// 次ノードを設定する
	dst.nextNodeId = src.next;

	// Conditionノードの条件フラグ名を設定する
	dst.conditionFlagUtf8 = src.condition;

	//【St7】見せ方の指定（立ち絵・表情・背景）をそのまま通す。意味はゲーム側（TalkStageView）が決める
	dst.portraitUtf8 = src.portrait;
	dst.expressionUtf8 = src.expression;
	dst.backgroundUtf8 = src.background;
	dst.leftUtf8 = src.left;
	dst.rightUtf8 = src.right;

	//【St7】ノードに入った時のイベントを変換する（知らない種類は読み込み失敗にする＝書き間違いに気付けるように）
	for (const auto& ev : src.events)
	{
		NovelEvent e{};
		if (ev.type == "AddLog") e.type = NovelEventType::AddLog;
		else if (ev.type == "PlaySe") e.type = NovelEventType::PlaySe;
		else if (ev.type == "PlayBgm") e.type = NovelEventType::PlayBgm;
		else if (ev.type == "SetFlag") e.type = NovelEventType::SetFlag;
		else if (ev.type == "Wait") e.type = NovelEventType::Wait;
		else if (ev.type == "FadeIn") e.type = NovelEventType::FadeIn;
		else if (ev.type == "FadeOut") e.type = NovelEventType::FadeOut;
		else
		{
			ScenarioLog(("Unknown Event Type : " + ev.type + " in Node " + std::to_string(src.id)).c_str());
			return false;
		}
		e.valueUtf8 = ev.value;
		dst.events.push_back(std::move(e));
	}

	// 全選択肢を変換する
	for (const auto& choice : src.choices)
	{
		// ゲーム用選択肢へ変換して追加する
		dst.choices.emplace_back(
			ConvertChoice(choice));
	}

	// 完成したノードを出力先へ渡す
	outNode = std::move(dst);

	// ノード変換成功を返す
	return true;
}

//------------------------------------------------
// シナリオを読み込む
//------------------------------------------------
bool NovelLoader::Load(
	const std::filesystem::path& path,
	std::vector<NovelNode>& outNodes)
{
	// 前回データを消去
	outNodes.clear();

	// ファイルを開く
	std::ifstream file(path);

	// 開けなければ失敗
	if (!file.is_open()) {
		return false;
	}

	// ファイル全体を読み込む
	std::stringstream buffer;
	buffer << file.rdbuf();

	// JSON文字列
	const std::string json = buffer.str();

	// JSON読込先
	JsonScenario scenario;

	// JSON文字列をJsonScenarioへ変換する
	const auto error = glz::read_json(scenario, json);

	// 読み込み失敗を確認する
	if (error)
	{
		// Glazeのエラー内容を文字列化する
		const std::string errorText = glz::format_error(error, json);

		// デバッグ出力へ表示する
		ScenarioLog(
			("JSON Load Error:\n" +
				errorText +
				"\n").c_str());

		// 読み込み失敗として返す
		return false;
	}


	//------------------------------------------------
	// JSONノードをゲーム用へ変換（【ストーリーエディタ】Convert() へ分けた。中身は今まで通り）
	//------------------------------------------------
	return Convert(scenario, outNodes);
}

//------------------------------------------------
//【ストーリーエディタ】JSON（メモリの中）をゲーム用のノードに直す
//------------------------------------------------
bool NovelLoader::Convert(
	const JsonScenario& scenario,
	std::vector<NovelNode>& outNodes)
{
	// 前回データを消去
	outNodes.clear();

	for (const auto& node : scenario.nodes)
	{
		// 変換後のノードを受け取る
		NovelNode convertedNode{};

		// ノード変換に失敗した場合はロードを中断する
		if (!ConvertNode(node, convertedNode))
		{
			// 途中まで追加したノードを破棄する
			outNodes.clear();

			// ロード失敗を返す
			return false;
		}

		// 正常に変換できたノードを追加する
		outNodes.emplace_back(
			std::move(convertedNode));
	}

	// 成功
	return true;
}