#pragma once

// DirectX前方宣言
struct ID3D11Device;
struct ID3D11DeviceContext;
struct IDXGISwapChain;

#include "UiCommon.h"
#include "UiScale.h"
#include "UiRenderer.h"
#include "LogView.h"
#include "DialogueView.h"
#include "UiInputCommand.h"
#include "ChoiceView.h"
#include "UiMode.h"
#include "Scenario/NovelTypes.h"

// UI全体統合管理クラス
class UiSystem
{
public:

	// コンストラクタ
	UiSystem() = default;

	// 初期化
	HRESULT Initialize(
		HWND hwnd,
		ID3D11Device* device,
		ID3D11DeviceContext* ctx,
		IDXGISwapChain* swapChain,
		int actualW,
		int actualH
	);

	// 終了処理
	void Shutdown();

	// リサイズ対応
	HRESULT OnResize(int newW, int newH);

	// UI描画
	void Draw(float dt);

	// Infoログ追加
	void AddLogInfo(const std::string& utf8Text);

	// Warnログ追加
	void AddLogWarn(const std::string& utf8Text);

	// Errorログ追加
	void AddLogError(const std::string& utf8Text);

	// ログスクロール
	void ScrollLog(float deltaPixels);

	// ログ最下部移動
	void JumpLogToEnd();

	// ログタイムスタンプ表示ON/OFF
	void SetLogTimestampEnabled(bool enable);

	// ログ自動追従ON/OFF
	void SetLogAutoFollow(bool enable);

	// 会話話者設定
	void SetDialogueSpeaker(const std::string& utf8Name);

	// 会話本文設定
	void SetDialogueBody(const std::string& utf8Body);

	// 会話次送り
	void DialogueNext();

	// 会話オートモード設定
	void SetDialogueAutoMode(bool enable);

	// タイプライター演出ON/OFF
	void SetDialogueTypewriterEnabled(bool enable);

	// 1秒あたり表示文字数設定
	void SetDialogueCharsPerSecond(float charsPerSecond);

	// タイプライター即完了
	void SkipDialogueTypewriter();

	// 会話存在確認
	bool HasDialogue() const;

	// 次送り可能確認
	bool CanDialogueNext() const;

	// 最終ページ確認
	bool IsDialogueLastPage() const;

	// 総ページ数取得
	size_t GetDialoguePageCount() const;

	// 現在ページ取得
	size_t GetDialogueCurrentPageIndex() const;

	// タイプライター完了確認
	bool IsDialogueTypewriterFinished() const;

	// ▼マーク表示ON/OFF
	void SetDialogueNextMarkEnabled(bool enable);

	// ▼点滅ON/OFF
	void SetDialogueNextMarkBlinkEnabled(bool enable);

	// ▼点滅間隔設定
	void SetDialogueNextMarkBlinkInterval(float seconds);

	// 入力コマンド処理
	void HandleInputCommand(UiInputCommand command);

	// 選択肢表示
	void ShowChoices(const std::vector<NovelChoice>& choices);

	// 選択肢非表示
	void HideChoices();

	// 選択肢表示確認
	bool IsChoiceVisible() const;

	// 選択結果存在確認
	bool HasChoiceResult() const;

	// 選択結果Index取得
	size_t GetChoiceResultIndex() const;

	// 選択結果クリア
	void ClearChoiceResult();

	// 現在UIモード取得
	UiMode GetMode() const;

	// UIモード設定
	void SetMode(UiMode mode);

	// 会話終了確認
	bool IsDialogueFinished() const;

	// 会話閉じる
	void CloseDialogue();

	// 会話終了状態解除
	void ClearDialogueFinished();

	// 会話表示確認
	bool IsDialogueVisible() const;

	// 選択結果取得＆消費
	bool ConsumeChoiceResult(size_t& outIndex);

	//【クリック操作】画面の点（1600x900・左上原点）が、どの選択肢の上か（-1＝どれの上でもない・選択肢を出していない）
	int HitTestChoice(float x, float y) const;

	//【クリック操作】選択肢を番号で選ぶ（マウスを乗せた時のハイライト）
	void SelectChoice(size_t index);

private:

	// 初期化済み
	bool m_initialized = false;

	//【St1】画面のログ窓を出すか（ログはコンソールに出すので、初期値は出さない）
	bool m_logVisible = false;

	// スケール変換管理
	UiScale m_scale{};

	// 描画管理
	UiRenderer m_renderer{};

	// ログビュー
	LogView m_logView{};

	// 会話ビュー
	DialogueView m_dialogueView{};

	// 選択肢ビュー
	ChoiceView m_choiceView{};

	// 現在UIモード
	UiMode m_mode = UiMode::None;
};

// グローバルUIシステム
extern UiSystem g_UiSystem;