#include "../../../headerFolder/textUtility/Scenario/ScenarioRunner.h"

#include <string>
#include <utility>

//------------------------------------------------
// Runnerを初期化する
//------------------------------------------------
bool ScenarioRunner::Initialize(
	const std::vector<NovelNode>& nodes,
	int startNodeId,
	ConditionResolver conditionResolver)
{
	// 前回のRunner状態を破棄する
	Reset();

	// ノード一覧が空なら開始できない
	if (nodes.empty())
	{
		return SetError(
			"ScenarioRunner cannot initialize an empty scenario.");
	}

	// ノード一覧への参照を保持する
	m_nodes = &nodes;

	// 開始ノードIDを保存する
	m_startNodeId = startNodeId;

	// 条件判定処理を保存する
	m_conditionResolver =
		std::move(conditionResolver);

	// ノードID検索表を作成する
	for (std::size_t index = 0;
		index < nodes.size();
		++index)
	{
		// 現在登録するノードを取得する
		const NovelNode& node =
			nodes[index];

		// 同じIDが登録済みなら初期化を失敗させる
		if (m_nodeIndexMap.contains(node.id))
		{
			return SetError(
				"ScenarioRunner found duplicate Node ID : " +
				std::to_string(node.id) +
				".");
		}

		// ノードIDと配列番号を登録する
		m_nodeIndexMap.emplace(
			node.id,
			index);
	}

	// 開始ノードへ移動する
	return MoveToNode(startNodeId);
}

//------------------------------------------------
// Dialogueノードから次へ進む
//------------------------------------------------
bool ScenarioRunner::AdvanceDialogue()
{
	// Dialogue待機状態以外では進めない
	if (m_state !=
		ScenarioRunnerState::WaitingDialogue)
	{
		return SetError(
			"ScenarioRunner is not waiting for Dialogue input.");
	}

	// 現在のノードを取得する
	const NovelNode* currentNode =
		GetCurrentNode();

	// 現在ノードを取得できなければ失敗にする
	if (currentNode == nullptr)
	{
		return SetError(
			"ScenarioRunner has no current Node.");
	}

	// 現在ノードがDialogueでなければ失敗にする
	if (currentNode->type !=
		NovelNodeType::Dialogue)
	{
		return SetError(
			"Current Node is not a Dialogue Node.");
	}

	// 遷移先が無ければシナリオを終了する
	if (currentNode->nextNodeId < 0)
	{
		m_state =
			ScenarioRunnerState::Finished;

		return true;
	}

	// 次のノードへ移動する
	return MoveToNode(
		currentNode->nextNodeId);
}

//------------------------------------------------
// 指定された選択肢を決定する
//------------------------------------------------
bool ScenarioRunner::SelectChoice(
	std::size_t choiceIndex)
{
	// Choice待機状態以外では選択できない
	if (m_state !=
		ScenarioRunnerState::WaitingChoice)
	{
		return SetError(
			"ScenarioRunner is not waiting for a Choice.");
	}

	// 現在のノードを取得する
	const NovelNode* currentNode =
		GetCurrentNode();

	// 現在ノードを取得できなければ失敗にする
	if (currentNode == nullptr)
	{
		return SetError(
			"ScenarioRunner has no current Node.");
	}

	// 現在ノードがChoiceでなければ失敗にする
	if (currentNode->type !=
		NovelNodeType::Choice)
	{
		return SetError(
			"Current Node is not a Choice Node.");
	}

	// 選択肢番号が範囲外なら失敗にする
	if (choiceIndex >=
		currentNode->choices.size())
	{
		return SetError(
			"Choice index is out of range : " +
			std::to_string(choiceIndex) +
			".");
	}

	// 選択された項目を取得する
	const NovelChoice& selectedChoice =
		currentNode->choices[choiceIndex];

	// 選択肢に条件が指定されているか確認する
	if (!selectedChoice.conditionFlagUtf8.empty())
	{
		// 条件判定処理が無ければ評価できない
		if (!m_conditionResolver)
		{
			return SetError(
				"Choice requires a condition resolver : " +
				selectedChoice.conditionFlagUtf8 +
				".");
		}

		// 条件を満たしていなければ選択を拒否する
		if (!m_conditionResolver(
			selectedChoice.conditionFlagUtf8))
		{
			return SetError(
				"Choice condition is not satisfied : " +
				selectedChoice.conditionFlagUtf8 +
				".");
		}
	}

	// 遷移先が設定されていなければ失敗にする
	if (selectedChoice.nextNodeId < 0)
	{
		return SetError(
			"Selected Choice has no destination.");
	}

	// 選択肢の遷移先へ移動する
	return MoveToNode(
		selectedChoice.nextNodeId);
}

//------------------------------------------------
// 現在のConditionノードを再評価する
//------------------------------------------------
bool ScenarioRunner::RetryCondition()
{
	// Condition待機状態以外では再評価しない
	if (m_state !=
		ScenarioRunnerState::WaitingCondition)
	{
		return SetError(
			"ScenarioRunner is not waiting for a Condition.");
	}

	// 自動処理を再実行する
	return ProcessAutomaticNodes();
}

//------------------------------------------------
// 現在のノードを取得する
//------------------------------------------------
const NovelNode* ScenarioRunner::GetCurrentNode() const
{
	// ノード一覧が設定されていなければ取得できない
	if (m_nodes == nullptr)
	{
		return nullptr;
	}

	// 現在ノードIDが検索表に存在するか確認する
	const auto iterator =
		m_nodeIndexMap.find(m_currentNodeId);

	// 現在ノードIDが見つからなければ取得できない
	if (iterator ==
		m_nodeIndexMap.end())
	{
		return nullptr;
	}

	// 配列番号から現在ノードを返す
	return &m_nodes->at(
		iterator->second);
}

//------------------------------------------------
// 現在のRunner状態を取得する
//------------------------------------------------
ScenarioRunnerState ScenarioRunner::GetState() const
{
	// 現在状態を返す
	return m_state;
}

//------------------------------------------------
// 最後に発生したエラーを取得する
//------------------------------------------------
const std::string& ScenarioRunner::GetLastError() const
{
	// 最後のエラー文字列を返す
	return m_lastError;
}

//------------------------------------------------
// シナリオが終了しているか確認する
//------------------------------------------------
bool ScenarioRunner::IsFinished() const
{
	// Finished状態かどうかを返す
	return m_state ==
		ScenarioRunnerState::Finished;
}

//------------------------------------------------
// Runnerを初期状態へ戻す
//------------------------------------------------
void ScenarioRunner::Reset()
{
	// ノード一覧への参照を解除する
	m_nodes = nullptr;

	// ノード検索表を消去する
	m_nodeIndexMap.clear();

	// 現在ノードを未設定に戻す
	m_currentNodeId = -1;

	// 開始ノードを未設定に戻す
	m_startNodeId = -1;

	// Runner状態を未開始へ戻す
	m_state =
		ScenarioRunnerState::NotStarted;

	// 条件判定処理を解除する
	m_conditionResolver = {};

	// エラー文字列を消去する
	m_lastError.clear();
}

//------------------------------------------------
// 指定ノードへ移動する
//------------------------------------------------
bool ScenarioRunner::MoveToNode(
	int nodeId)
{
	// ノード一覧が設定されていなければ移動できない
	if (m_nodes == nullptr)
	{
		return SetError(
			"ScenarioRunner has no scenario data.");
	}

	// 指定ノードが存在するか確認する
	if (!m_nodeIndexMap.contains(nodeId))
	{
		return SetError(
			"ScenarioRunner cannot find Node " +
			std::to_string(nodeId) +
			".");
	}

	// 現在ノードIDを更新する
	m_currentNodeId = nodeId;

	// JumpやConditionを自動処理する
	return ProcessAutomaticNodes();
}

//------------------------------------------------
// JumpやConditionなどを自動処理する
//------------------------------------------------
bool ScenarioRunner::ProcessAutomaticNodes()
{
	// 自動遷移回数を制限する
	const std::size_t automaticStepLimit =
		m_nodeIndexMap.size() + 1;

	// 実行した自動遷移回数を保存する
	std::size_t automaticStepCount = 0;

	// 入力待ちノードへ到達するまで処理する
	while (true)
	{
		// 自動遷移しすぎた場合は循環と判断する
		if (automaticStepCount >
			automaticStepLimit)
		{
			return SetError(
				"ScenarioRunner detected an automatic transition loop.");
		}

		// 現在のノードを取得する
		const NovelNode* currentNode =
			GetCurrentNode();

		// 現在ノードを取得できなければ失敗にする
		if (currentNode == nullptr)
		{
			return SetError(
				"ScenarioRunner has no current Node.");
		}

		//------------------------------------------------
		// Dialogueノードを処理する
		//------------------------------------------------

		// Dialogueは外部入力を待つ
		if (currentNode->type ==
			NovelNodeType::Dialogue)
		{
			m_state =
				ScenarioRunnerState::WaitingDialogue;

			return true;
		}

		//------------------------------------------------
		// Choiceノードを処理する
		//------------------------------------------------

		// Choiceはプレイヤーの選択を待つ
		if (currentNode->type ==
			NovelNodeType::Choice)
		{
			m_state =
				ScenarioRunnerState::WaitingChoice;

			return true;
		}

		//------------------------------------------------
		// Jumpノードを処理する
		//------------------------------------------------

		// Jumpは即座に次ノードへ移動する
		if (currentNode->type ==
			NovelNodeType::Jump)
		{
			// 遷移先が無ければ失敗にする
			if (currentNode->nextNodeId < 0)
			{
				return SetError(
					"Jump Node has no destination : " +
					std::to_string(currentNode->id) +
					".");
			}

			// Jump先を現在ノードにする
			m_currentNodeId =
				currentNode->nextNodeId;

			// Jump先が存在するか確認する
			if (!m_nodeIndexMap.contains(
				m_currentNodeId))
			{
				return SetError(
					"Jump destination does not exist : " +
					std::to_string(m_currentNodeId) +
					".");
			}

			// 自動遷移回数を加算する
			++automaticStepCount;

			// 移動先ノードを続けて処理する
			continue;
		}

		//------------------------------------------------
		// Conditionノードを処理する
		//------------------------------------------------

		// Conditionはフラグ成立時だけ次へ進む
		if (currentNode->type ==
			NovelNodeType::Condition)
		{
			// 条件フラグ名が空なら失敗にする
			if (currentNode->conditionFlagUtf8.empty())
			{
				return SetError(
					"Condition Node has no condition flag : " +
					std::to_string(currentNode->id) +
					".");
			}

			// 条件判定処理が無ければ評価できない
			if (!m_conditionResolver)
			{
				return SetError(
					"ScenarioRunner has no condition resolver.");
			}

			// 条件が未成立なら現在ノードで待機する
			if (!m_conditionResolver(
				currentNode->conditionFlagUtf8))
			{
				m_state =
					ScenarioRunnerState::WaitingCondition;

				return true;
			}

			// 条件成立後の遷移先が無ければ失敗にする
			if (currentNode->nextNodeId < 0)
			{
				return SetError(
					"Condition Node has no destination : " +
					std::to_string(currentNode->id) +
					".");
			}

			// 条件成立後のノードへ移動する
			m_currentNodeId =
				currentNode->nextNodeId;

			// 遷移先が存在するか確認する
			if (!m_nodeIndexMap.contains(
				m_currentNodeId))
			{
				return SetError(
					"Condition destination does not exist : " +
					std::to_string(m_currentNodeId) +
					".");
			}

			// 自動遷移回数を加算する
			++automaticStepCount;

			// 移動先ノードを続けて処理する
			continue;
		}

		// 未対応のノード種類なら失敗にする
		return SetError(
			"ScenarioRunner found an unsupported Node type.");
	}
}

//------------------------------------------------
// Runnerをエラー状態へ変更する
//------------------------------------------------
bool ScenarioRunner::SetError(
	const std::string& message)
{
	// エラー内容を保存する
	m_lastError = message;

	// Runner状態をエラーへ変更する
	m_state =
		ScenarioRunnerState::Error;

	// 失敗を返す
	return false;
}