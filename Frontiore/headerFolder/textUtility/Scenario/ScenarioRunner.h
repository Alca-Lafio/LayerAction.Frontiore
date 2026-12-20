#pragma once

#include "NovelTypes.h"

#include <cstddef>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

//------------------------------------------------
// ScenarioRunnerの現在状態
//------------------------------------------------
enum class ScenarioRunnerState
{
	// シナリオがまだ開始されていない
	NotStarted,

	// Dialogueノードで入力を待っている
	WaitingDialogue,

	// Choiceノードで選択を待っている
	WaitingChoice,

	// Conditionノードの成立を待っている
	WaitingCondition,

	// シナリオが最後まで終了している
	Finished,

	// 不正な状態が発生している
	Error
};

//------------------------------------------------
// シナリオの進行を管理するクラス
//------------------------------------------------
class ScenarioRunner
{
public:

	//------------------------------------------------
	// 条件フラグを評価する関数型
	//------------------------------------------------
	using ConditionResolver =
		std::function<bool(const std::string&)>;

	//------------------------------------------------
	// Runnerを初期化する
	//------------------------------------------------
	bool Initialize(
		const std::vector<NovelNode>& nodes,
		int startNodeId,
		ConditionResolver conditionResolver);

	//------------------------------------------------
	// Dialogueノードから次へ進む
	//------------------------------------------------
	bool AdvanceDialogue();

	//------------------------------------------------
	// 指定された選択肢を決定する
	//------------------------------------------------
	bool SelectChoice(
		std::size_t choiceIndex);

	//------------------------------------------------
	// 現在のConditionノードを再評価する
	//------------------------------------------------
	bool RetryCondition();

	//------------------------------------------------
	// 現在のノードを取得する
	//------------------------------------------------
	const NovelNode* GetCurrentNode() const;

	//------------------------------------------------
	// 現在のRunner状態を取得する
	//------------------------------------------------
	ScenarioRunnerState GetState() const;

	//------------------------------------------------
	// 最後に発生したエラーを取得する
	//------------------------------------------------
	const std::string& GetLastError() const;

	//------------------------------------------------
	// シナリオが終了しているか確認する
	//------------------------------------------------
	bool IsFinished() const;

	//------------------------------------------------
	// Runnerを初期状態へ戻す
	//------------------------------------------------
	void Reset();

private:

	//------------------------------------------------
	// 指定ノードへ移動する
	//------------------------------------------------
	bool MoveToNode(
		int nodeId);

	//------------------------------------------------
	// JumpやConditionなどを自動処理する
	//------------------------------------------------
	bool ProcessAutomaticNodes();

	//------------------------------------------------
	// Runnerをエラー状態へ変更する
	//------------------------------------------------
	bool SetError(
		const std::string& message);

private:

	// Runnerが参照するノード一覧
	const std::vector<NovelNode>* m_nodes = nullptr;

	// ノードIDから配列番号を検索するための表
	std::unordered_map<int, std::size_t> m_nodeIndexMap;

	// 現在のノードID
	int m_currentNodeId = -1;

	// シナリオ開始ノードID
	int m_startNodeId = -1;

	// 現在のRunner状態
	ScenarioRunnerState m_state =
		ScenarioRunnerState::NotStarted;

	// 条件フラグを評価する処理
	ConditionResolver m_conditionResolver;

	// 最後に発生したエラー
	std::string m_lastError;
};