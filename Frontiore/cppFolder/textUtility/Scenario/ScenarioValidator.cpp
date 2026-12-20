#include "../../../headerFolder/textUtility/Scenario/ScenarioValidator.h"

#include <algorithm>
#include <cctype>
#include <functional>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace
{
	//------------------------------------------------
	// 1つのChoiceノードに設定できる選択肢数の上限
	//------------------------------------------------
	constexpr std::size_t MaxChoiceCount = 8;

	//------------------------------------------------
	// Dialogue本文の最大バイト数
	//------------------------------------------------
	constexpr std::size_t MaxDialogueBodyLength = 4096;

	//------------------------------------------------
	// 文字列が空、または空白文字だけか確認する
	//------------------------------------------------
	bool IsBlankText(
		const std::string& text)
	{
		// 完全な空文字は空白扱いにする
		if (text.empty())
		{
			return true;
		}

		// 空白以外の文字を検索する
		const auto result = std::find_if(
			text.begin(),
			text.end(),
			[](unsigned char character)
			{
				// 空白以外の文字ならtrueを返す
				return std::isspace(character) == 0;
			});

		// 空白以外の文字が無ければ空白文字列と判断する
		return result == text.end();
	}

	//------------------------------------------------
	// ノードIDの表示用文字列を作成する
	//------------------------------------------------
	std::string MakeNodeLabel(
		int nodeId)
	{
		// エラー文章で使用する形式へ変換する
		return "Node " +
			std::to_string(nodeId);
	}

	//------------------------------------------------
	// ノードから遷移先一覧を取得する
	//------------------------------------------------
	std::vector<int> CollectDestinationNodeIds(
		const NovelNode& node)
	{
		// 遷移先一覧を作成する
		std::vector<int> destinations;

		// Choiceノードでは各選択肢を遷移として扱う
		if (node.type == NovelNodeType::Choice)
		{
			// 全選択肢を確認する
			for (const auto& choice : node.choices)
			{
				// 未設定の遷移先は一覧へ追加しない
				if (choice.nextNodeId < 0)
				{
					continue;
				}

				// 選択肢の遷移先を追加する
				destinations.emplace_back(
					choice.nextNodeId);
			}

			// Choiceノードの遷移先一覧を返す
			return destinations;
		}

		// 通常の遷移先が設定されている場合だけ追加する
		if (node.nextNodeId >= 0)
		{
			destinations.emplace_back(
				node.nextNodeId);
		}

		// 作成した遷移先一覧を返す
		return destinations;
	}
}

//------------------------------------------------
// シナリオを検証してエラー一覧を返す
//------------------------------------------------
std::vector<std::string> ScenarioValidator::Validate(
	const std::vector<NovelNode>& nodes,
	int startNodeId)
{
	//------------------------------------------------
	// 検証結果を保存する
	//------------------------------------------------

	// 発見したエラーを保存する
	std::vector<std::string> errors;

	//------------------------------------------------
	// 空シナリオを確認する
	//------------------------------------------------

	// ノードが1件も存在しない場合は検証を続けられない
	if (nodes.empty())
	{
		errors.emplace_back(
			"Scenario has no nodes.");

		return errors;
	}

	//------------------------------------------------
	// ノードID一覧を作成する
	//------------------------------------------------

	// 存在するノードIDを保存する
	std::unordered_set<int> nodeIds;

	// ノードIDからノード本体を検索できるようにする
	std::unordered_map<int, const NovelNode*> nodeMap;

	// 全ノードを確認する
	for (const auto& node : nodes)
	{
		// 負のノードIDは不正と判断する
		if (node.id < 0)
		{
			errors.emplace_back(
				"Node ID must not be negative : " +
				std::to_string(node.id) +
				".");
		}

		// 同じノードIDが登録済みか確認する
		if (nodeIds.contains(node.id))
		{
			errors.emplace_back(
				"Duplicate Node ID : " +
				std::to_string(node.id) +
				".");
		}
		else
		{
			// 初めて登場したノードIDを登録する
			nodeIds.insert(node.id);

			// IDからノードを検索できるように登録する
			nodeMap.emplace(
				node.id,
				&node);
		}
	}

	//------------------------------------------------
	// 開始ノードの存在を確認する
	//------------------------------------------------

	// 開始ノードIDが負数なら不正と判断する
	if (startNodeId < 0)
	{
		errors.emplace_back(
			"Start Node ID must not be negative : " +
			std::to_string(startNodeId) +
			".");
	}
	// 開始ノードが存在しない場合はエラーにする
	else if (!nodeIds.contains(startNodeId))
	{
		errors.emplace_back(
			"Start Node " +
			std::to_string(startNodeId) +
			" does not exist.");
	}

	//------------------------------------------------
	// 各ノードの内容を確認する
	//------------------------------------------------

	// 全ノードを確認する
	for (const auto& node : nodes)
	{
		//------------------------------------------------
		// 共通遷移先を確認する
		//------------------------------------------------

		// 通常の遷移先が設定されているか確認する
		if (node.nextNodeId >= 0)
		{
			// 遷移先ノードが存在しなければエラーにする
			if (!nodeIds.contains(node.nextNodeId))
			{
				errors.emplace_back(
					MakeNodeLabel(node.id) +
					" points to missing Node " +
					std::to_string(node.nextNodeId) +
					".");
			}

			// 自分自身への遷移はエラーにする
			if (node.nextNodeId == node.id)
			{
				errors.emplace_back(
					MakeNodeLabel(node.id) +
					" has a self-loop.");
			}
		}

		//------------------------------------------------
		// Choice以外の選択肢データを確認する
		//------------------------------------------------

		// Choice以外に選択肢が入っていればエラーにする
		if (node.type != NovelNodeType::Choice &&
			!node.choices.empty())
		{
			errors.emplace_back(
				MakeNodeLabel(node.id) +
				" is not a Choice Node but contains choices.");
		}

		//------------------------------------------------
		// Dialogueノードを確認する
		//------------------------------------------------

		// Dialogueノードだけを確認する
		if (node.type == NovelNodeType::Dialogue)
		{
			// 本文が空、または空白だけならエラーにする
			//【St7】ただし演出（events）があるノードは「演出だけのノード」として本文が空でもよい
			//（演出も無いのに空なのは書き忘れなので、今まで通りエラー）
			if (IsBlankText(node.bodyUtf8) && node.events.empty())
			{
				errors.emplace_back(
					"Dialogue Node " +
					std::to_string(node.id) +
					" has empty body.");
			}

			// 本文が上限を超えている場合はエラーにする
			if (node.bodyUtf8.size() >
				MaxDialogueBodyLength)
			{
				errors.emplace_back(
					"Dialogue Node " +
					std::to_string(node.id) +
					" body is too long.");
			}
		}

		//------------------------------------------------
		// Choiceノードを確認する
		//------------------------------------------------

		// Choiceノードだけを確認する
		if (node.type == NovelNodeType::Choice)
		{
			// 選択肢が存在しない場合はエラーにする
			if (node.choices.empty())
			{
				errors.emplace_back(
					"Choice Node " +
					std::to_string(node.id) +
					" has no choices.");
			}

			// 選択肢数が上限を超えている場合はエラーにする
			if (node.choices.size() >
				MaxChoiceCount)
			{
				errors.emplace_back(
					"Choice Node " +
					std::to_string(node.id) +
					" has too many choices.");
			}

			// 選択肢本文の重複確認に使用する
			std::unordered_set<std::string> choiceTexts;

			// 遷移先IDの重複確認に使用する
			std::unordered_set<int> choiceDestinations;

			// 全選択肢を確認する
			for (const auto& choice : node.choices)
			{
				// 選択肢本文が空、または空白だけか確認する
				if (IsBlankText(choice.textUtf8))
				{
					errors.emplace_back(
						"Choice in Node " +
						std::to_string(node.id) +
						" has empty text.");
				}
				else
				{
					// 同じ選択肢本文が登録済みか確認する
					if (choiceTexts.contains(
						choice.textUtf8))
					{
						errors.emplace_back(
							"Choice Node " +
							std::to_string(node.id) +
							" has duplicate choice text : \"" +
							choice.textUtf8 +
							"\".");
					}
					else
					{
						// 初めて登場した本文を登録する
						choiceTexts.insert(
							choice.textUtf8);
					}
				}

				// 遷移先が未設定ならエラーにする
				if (choice.nextNodeId < 0)
				{
					errors.emplace_back(
						"Choice \"" +
						choice.textUtf8 +
						"\" in Node " +
						std::to_string(node.id) +
						" has no destination.");

					// 未設定の遷移先は以降の確認を行わない
					continue;
				}

				// 遷移先ノードが存在するか確認する
				if (!nodeIds.contains(
					choice.nextNodeId))
				{
					errors.emplace_back(
						"Choice \"" +
						choice.textUtf8 +
						"\" in Node " +
						std::to_string(node.id) +
						" points to missing Node " +
						std::to_string(choice.nextNodeId) +
						".");
				}

				// 自分自身への選択肢遷移を確認する
				if (choice.nextNodeId == node.id)
				{
					errors.emplace_back(
						"Choice Node " +
						std::to_string(node.id) +
						" has a self-loop.");
				}

				// 同じ遷移先が登録済みか確認する
				if (choiceDestinations.contains(
					choice.nextNodeId))
				{
					errors.emplace_back(
						"Choice Node " +
						std::to_string(node.id) +
						" has duplicate destination Node " +
						std::to_string(choice.nextNodeId) +
						".");
				}
				else
				{
					// 初めて登場した遷移先を登録する
					choiceDestinations.insert(
						choice.nextNodeId);
				}
			}

			// Choiceノードでは共通のnextNodeIdを使用しない想定にする
			if (node.nextNodeId >= 0)
			{
				errors.emplace_back(
					"Choice Node " +
					std::to_string(node.id) +
					" must not use nextNodeId.");
			}
		}

		//------------------------------------------------
		// Conditionノードを確認する
		//------------------------------------------------

		// Conditionノードだけを確認する
		if (node.type == NovelNodeType::Condition)
		{
			// 条件フラグが空、または空白だけならエラーにする
			if (IsBlankText(
				node.conditionFlagUtf8))
			{
				errors.emplace_back(
					"Condition Node " +
					std::to_string(node.id) +
					" has empty condition flag.");
			}

			// 遷移先が未設定ならエラーにする
			if (node.nextNodeId < 0)
			{
				errors.emplace_back(
					"Condition Node " +
					std::to_string(node.id) +
					" has no destination.");
			}
		}

		//------------------------------------------------
		// Jumpノードを確認する
		//------------------------------------------------

		// Jumpノードだけを確認する
		if (node.type == NovelNodeType::Jump)
		{
			// Jump先が未設定ならエラーにする
			if (node.nextNodeId < 0)
			{
				errors.emplace_back(
					"Jump Node " +
					std::to_string(node.id) +
					" has no destination.");
			}

			// Jumpノードに本文が入っていればエラーにする
			if (!IsBlankText(node.bodyUtf8))
			{
				errors.emplace_back(
					"Jump Node " +
					std::to_string(node.id) +
					" contains unnecessary body text.");
			}

			// Jumpノードに条件フラグが入っていればエラーにする
			if (!IsBlankText(
				node.conditionFlagUtf8))
			{
				errors.emplace_back(
					"Jump Node " +
					std::to_string(node.id) +
					" contains unnecessary condition flag.");
			}
		}
	}

	//------------------------------------------------
	// 到達可能なノードを確認する
	//------------------------------------------------

	// 開始ノードが存在する場合だけ到達確認を行う
	if (nodeIds.contains(startNodeId))
	{
		// 到達済みノードIDを保存する
		std::unordered_set<int> reachableNodeIds;

		// 深さ優先探索用の処理を定義する
		std::function<void(int)> visitReachableNode;

		// 指定されたノードから遷移先を探索する
		visitReachableNode =
			[&](
				int nodeId)
			{
				// 存在しないノードは探索しない
				if (!nodeMap.contains(nodeId))
				{
					return;
				}

				// 到達済みノードは再探索しない
				if (reachableNodeIds.contains(nodeId))
				{
					return;
				}

				// 現在のノードを到達済みにする
				reachableNodeIds.insert(nodeId);

				// 現在のノードを取得する
				const NovelNode& node =
					*nodeMap.at(nodeId);

				// 現在のノードの遷移先一覧を取得する
				const auto destinations =
					CollectDestinationNodeIds(node);

				// 全遷移先を探索する
				for (const int destination :
				destinations)
				{
					// 遷移先ノードを再帰的に探索する
					visitReachableNode(destination);
				}
			};

		// 開始ノードから探索を開始する
		visitReachableNode(startNodeId);

		// 全ノードが開始ノードから到達可能か確認する
		for (const auto& node : nodes)
		{
			// 到達できないノードをエラーにする
			if (!reachableNodeIds.contains(node.id))
			{
				errors.emplace_back(
					"Node " +
					std::to_string(node.id) +
					" is unreachable from Start Node " +
					std::to_string(startNodeId) +
					".");
			}
		}
	}

	//------------------------------------------------
	// 循環参照を確認する
	//------------------------------------------------

	// 未探索状態を表す値
	constexpr int Unvisited = 0;

	// 探索中状態を表す値
	constexpr int Visiting = 1;

	// 探索完了状態を表す値
	constexpr int Visited = 2;

	// 各ノードの探索状態を保存する
	std::unordered_map<int, int> visitStates;

	// 全ノードを未探索状態で登録する
	for (const auto& node : nodes)
	{
		visitStates[node.id] = Unvisited;
	}

	// 同じ循環エラーの重複登録を防ぐ
	std::unordered_set<std::string> detectedCycles;

	// 循環確認用の深さ優先探索を定義する
	std::function<void(int)> detectCycle;

	// 指定ノードから循環を探索する
	detectCycle =
		[&](
			int nodeId)
		{
			// 存在しないノードは探索しない
			if (!nodeMap.contains(nodeId))
			{
				return;
			}

			// 現在のノードを探索中に変更する
			visitStates[nodeId] = Visiting;

			// 現在のノードを取得する
			const NovelNode& node =
				*nodeMap.at(nodeId);

			// 現在のノードの遷移先一覧を取得する
			const auto destinations =
				CollectDestinationNodeIds(node);

			// 全遷移先を確認する
			for (const int destination :
			destinations)
			{
				// 存在しない遷移先は循環確認できない
				if (!nodeMap.contains(destination))
				{
					continue;
				}

				// 探索中ノードへ戻る場合は循環と判断する
				if (visitStates[destination] ==
					Visiting)
				{
					// 循環を識別するための文字列を作成する
					const std::string cycleKey =
						std::to_string(nodeId) +
						"->" +
						std::to_string(destination);

					// 同じ循環をまだ登録していないか確認する
					if (!detectedCycles.contains(
						cycleKey))
					{
						errors.emplace_back(
							"Cycle detected : Node " +
							std::to_string(nodeId) +
							" points back to Node " +
							std::to_string(destination) +
							".");

						// 検出済みの循環として登録する
						detectedCycles.insert(
							cycleKey);
					}

					// この遷移先は再探索しない
					continue;
				}

				// 未探索ノードなら再帰的に確認する
				if (visitStates[destination] ==
					Unvisited)
				{
					detectCycle(destination);
				}
			}

			// 現在のノードの探索を完了状態にする
			visitStates[nodeId] = Visited;
		};

	// 全ノードを始点として循環を確認する
	for (const auto& node : nodes)
	{
		// 未探索ノードだけを確認する
		if (visitStates[node.id] ==
			Unvisited)
		{
			detectCycle(node.id);
		}
	}

	//------------------------------------------------
	// 全検証結果を返す
	//------------------------------------------------

	return errors;
}