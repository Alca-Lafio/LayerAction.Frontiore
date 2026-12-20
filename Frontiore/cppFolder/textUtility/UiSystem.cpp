#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN // 不要なWindows機能を削ってビルドを速くする
#endif
#include <windows.h> // ★これを一番上に追加！
#include <d3d11.h>
#include <dxgi.h>
#include <corecrt_wstdio.h>

#include "../../headerFolder/textUtility/UiSystem.h"

// UiSystem初期化
HRESULT UiSystem::Initialize(
	HWND hwnd,
	ID3D11Device* device,
	ID3D11DeviceContext* ctx,
	IDXGISwapChain* swapChain,
	int actualW,
	int actualH)
{
	// SwapChain必須
	if (!swapChain) return E_INVALIDARG;

	// 解像度スケール更新
	m_scale.Update(actualW, actualH);

	// Renderer初期化
	HRESULT hr = m_renderer.Initialize(swapChain);
	if (FAILED(hr)) return hr;

	// 初期化完了
	m_initialized = true;

	// LogView設定
	m_logView.SetMaxEntries(1000);
	m_logView.SetShowTimestamp(true);
	m_logView.SetAutoFollow(true);

	//【St1】移植元にあった「起動直後にテスト用のログと会話文を出す」処理は消した
	//（残すとタイトル画面にテスト文が出てしまう。会話は TalkController が始めた時だけ出す）

	// ▼マーク有効化
	SetDialogueNextMarkEnabled(true);

	// ▼点滅有効化
	SetDialogueNextMarkBlinkEnabled(true);

	// ▼点滅間隔設定
	SetDialogueNextMarkBlinkInterval(0.4f);

	// タイプライター有効化
	SetDialogueTypewriterEnabled(true);

	// 文字送り速度設定（1秒あたりの文字数）
	SetDialogueCharsPerSecond(25.0f);

	// オートモード無効
	m_dialogueView.SetAutoMode(false);

	// オート送り秒数設定
	m_dialogueView.SetAutoAdvanceSeconds(2.5f);

	return S_OK;
}

// UiSystem終了処理
void UiSystem::Shutdown()
{
	// Renderer終了
	m_renderer.Shutdown();

	// 初期化状態解除
	m_initialized = false;
}

// リサイズ処理
HRESULT UiSystem::OnResize(int newW, int newH)
{
	// スケール更新
	m_scale.Update(newW, newH);

	// Renderer側リサイズ
	return m_renderer.OnResize();
}

// UI描画
void UiSystem::Draw(float dt)
{
	// 未初期化なら描画しない
	if (!m_initialized) return;

	//【St1】何も出ていない時は D2D の描き始めもしない（本編の画面には一切手を出さない）
	if (!m_dialogueView.IsVisible() && !m_choiceView.IsVisible() && !m_logVisible) return;

	// 描画開始
	if (HR_FAILED(m_renderer.Begin())) return;

	// =========================
	// DialogueView
	// =========================

	//【St1】会話ウィンドウは画面の下（仮想 1600x900 の下 1/4 ほど）。色・細かい位置は St7 で決める

	// 外枠
	const D2D1_RECT_F dlgOuter =
		m_scale.ToPixelRect(
			20.0f,
			680.0f,
			1580.0f,
			880.0f
		);

	// 名前領域
	const D2D1_RECT_F dlgName =
		m_scale.ToPixelRect(
			40.0f,
			695.0f,
			420.0f,
			740.0f
		);

	// 本文領域
	const D2D1_RECT_F dlgBody =
		m_scale.ToPixelRect(
			40.0f,
			745.0f,
			1560.0f,
			860.0f
		);

	// DialogueViewへ矩形反映
	m_dialogueView.SetRectsPx(
		dlgOuter,
		dlgName,
		dlgBody
	);

	// Dialogue更新
	m_dialogueView.Update(dt);

	// Dialogue描画
	m_dialogueView.Draw(m_renderer);

	// =========================
	// ChoiceView
	// =========================

	// ChoiceView矩形（会話ウィンドウのすぐ上の右側）
	const D2D1_RECT_F choiceRect =
		m_scale.ToPixelRect(
			980.0f,
			370.0f,
			1580.0f,
			665.0f
		);

	// ChoiceViewへ反映
	m_choiceView.SetRectPx(choiceRect);

	// Choice描画
	m_choiceView.Draw(m_renderer);

	// =========================
	// LogView
	// =========================

	//【St1】画面のログ窓は出さない（ログはコンソールに出す決まり）。m_logVisible を true にした時だけ描く
	if (m_logVisible) {
		// LogView矩形
		const D2D1_RECT_F logRect =
			m_scale.ToPixelRect(
				20.0f,
				20.0f,
				1580.0f,
				660.0f
			);

		// LogViewへ反映
		m_logView.SetRectPx(logRect);

		// Log描画
		m_logView.Draw(m_renderer);
	}

	// 描画終了
	m_renderer.End();
}

// 話者名設定
void UiSystem::SetDialogueSpeaker(const std::string& utf8Name)
{
	m_dialogueView.SetSpeakerNameUtf8(utf8Name);
}

// 会話本文設定
void UiSystem::SetDialogueBody(const std::string& utf8Body)
{
	// 本文設定
	m_dialogueView.SetBodyUtf8(utf8Body);

	// 表示有効化
	m_dialogueView.SetVisible(true);

	// モード変更
	m_mode = UiMode::Dialogue;
}

// 次ページ送り
void UiSystem::DialogueNext()
{
	m_dialogueView.Next();
}

// オートモード設定
void UiSystem::SetDialogueAutoMode(bool enable)
{
	m_dialogueView.SetAutoMode(enable);
}

// タイプライター有効設定
void UiSystem::SetDialogueTypewriterEnabled(bool enable)
{
	m_dialogueView.SetTypewriterEnabled(enable);
}

// 文字送り速度設定
void UiSystem::SetDialogueCharsPerSecond(float charsPerSecond)
{
	m_dialogueView.SetCharsPerSecond(charsPerSecond);
}

// タイプライター即完了
void UiSystem::SkipDialogueTypewriter()
{
	m_dialogueView.SkipTypewriter();
}

// Infoログ追加
void UiSystem::AddLogInfo(const std::string& utf8Text)
{
	m_logView.AddLog(LogView::Level::Info, utf8Text);
}

// Warnログ追加
void UiSystem::AddLogWarn(const std::string& utf8Text)
{
	m_logView.AddLog(LogView::Level::Warn, utf8Text);
}

// Errorログ追加
void UiSystem::AddLogError(const std::string& utf8Text)
{
	m_logView.AddLog(LogView::Level::Error, utf8Text);
}

// ログスクロール
void UiSystem::ScrollLog(float deltaPixels)
{
	m_logView.Scroll(deltaPixels);
}

// ログ末尾へ移動
void UiSystem::JumpLogToEnd()
{
	m_logView.JumpToEnd();
}

// ログ時刻表示設定
void UiSystem::SetLogTimestampEnabled(bool enable)
{
	m_logView.SetShowTimestamp(enable);
}

// ログ自動追従設定
void UiSystem::SetLogAutoFollow(bool enable)
{
	m_logView.SetAutoFollow(enable);
}

// Dialogue存在確認
bool UiSystem::HasDialogue() const
{
	return m_dialogueView.HasDialogue();
}

// 次送り可能確認
bool UiSystem::CanDialogueNext() const
{
	return m_dialogueView.CanNext();
}

// 最終ページ確認
bool UiSystem::IsDialogueLastPage() const
{
	return m_dialogueView.IsLastPage();
}

// 総ページ数取得
size_t UiSystem::GetDialoguePageCount() const
{
	return m_dialogueView.GetPageCount();
}

// 現在ページ取得
size_t UiSystem::GetDialogueCurrentPageIndex() const
{
	return m_dialogueView.GetCurrentPageIndex();
}

// タイプライター終了確認
bool UiSystem::IsDialogueTypewriterFinished() const
{
	return m_dialogueView.IsTypewriterFinished();
}

// ▼表示有効設定
void UiSystem::SetDialogueNextMarkEnabled(bool enable)
{
	m_dialogueView.SetNextMarkEnabled(enable);
}

// ▼点滅設定
void UiSystem::SetDialogueNextMarkBlinkEnabled(bool enable)
{
	m_dialogueView.SetNextMarkBlinkEnabled(enable);
}

// ▼点滅間隔設定
void UiSystem::SetDialogueNextMarkBlinkInterval(float seconds)
{
	m_dialogueView.SetNextMarkBlinkInterval(seconds);
}

// Choice表示
void UiSystem::ShowChoices(const std::vector<NovelChoice>& choices)
{
	// 項目設定
	m_choiceView.SetItems(choices);

	// 表示有効
	m_choiceView.SetVisible(true);

	// モード変更
	m_mode = UiMode::Choice;
}

// Choice非表示
void UiSystem::HideChoices()
{
	// 非表示化
	m_choiceView.SetVisible(false);

	// Dialogueがあるなら戻す
	if (HasDialogue()) {
		m_mode = UiMode::Dialogue;
	}
	else {
		m_mode = UiMode::None;
	}
}

// Choice表示確認
bool UiSystem::IsChoiceVisible() const
{
	return m_choiceView.IsVisible();
}

// Choice結果確認
bool UiSystem::HasChoiceResult() const
{
	return m_choiceView.HasConfirmedSelection();
}

// Choice結果取得
size_t UiSystem::GetChoiceResultIndex() const
{
	return m_choiceView.GetConfirmedIndex();
}

// Choice結果クリア
void UiSystem::ClearChoiceResult()
{
	m_choiceView.ClearConfirmedSelection();
}

// 現在モード取得
UiMode UiSystem::GetMode() const
{
	return m_mode;
}

// モード設定
void UiSystem::SetMode(UiMode mode)
{
	m_mode = mode;
}

// Dialogue終了確認
bool UiSystem::IsDialogueFinished() const
{
	return m_dialogueView.IsFinished();
}

// Dialogue閉じる
void UiSystem::CloseDialogue()
{
	// Dialogue終了
	m_dialogueView.Close();

	// Choice優先
	if (m_choiceView.IsVisible()) {
		m_mode = UiMode::Choice;
	}
	else {
		m_mode = UiMode::None;
	}
}

// Dialogue終了状態クリア
void UiSystem::ClearDialogueFinished()
{
	m_dialogueView.ClearFinished();
}

// Dialogue表示確認
bool UiSystem::IsDialogueVisible() const
{
	return m_dialogueView.IsVisible();
}

// Choice結果取得＋消費
bool UiSystem::ConsumeChoiceResult(size_t& outIndex)
{
	// 未確定なら失敗
	if (!m_choiceView.HasConfirmedSelection()) {
		return false;
	}

	// 結果取得
	outIndex = m_choiceView.GetConfirmedIndex();

	// 結果消費
	m_choiceView.ClearConfirmedSelection();

	return true;
}

//【クリック操作】点がどの選択肢の上か
int UiSystem::HitTestChoice(float x, float y) const
{
	// 選択肢モードでなければ当たらない
	if (m_mode != UiMode::Choice) return -1;

	// 1600x900 の点を、選択肢の枠と同じ画面のピクセルへ直す（枠も m_scale で直している）
	const D2D1_POINT_2F p = m_scale.ToPixelPoint(x, y);

	// 並べ方は ChoiceView が知っているので、そちらに聞く
	return m_choiceView.HitTestPx(p.x, p.y);
}

//【クリック操作】選択肢を番号で選ぶ
void UiSystem::SelectChoice(size_t index)
{
	// 選択肢モードの時だけ
	if (m_mode != UiMode::Choice) return;

	// ハイライトを移す
	m_choiceView.SetSelectedIndex(index);
}

// 入力コマンド処理
void UiSystem::HandleInputCommand(UiInputCommand command)
{
	switch (m_mode)
	{
		// =========================
		// Choiceモード
		// =========================
	case UiMode::Choice:

		switch (command)
		{
			// 上移動
		case UiInputCommand::ChoiceUp:
			if (m_choiceView.IsVisible()) {
				m_choiceView.MoveUp();
			}
			break;

			// 下移動
		case UiInputCommand::ChoiceDown:
			if (m_choiceView.IsVisible()) {
				m_choiceView.MoveDown();
			}
			break;

			// 決定
		case UiInputCommand::ChoiceConfirm:
			if (m_choiceView.IsVisible()) {
				m_choiceView.ConfirmSelection();
			}
			break;

			// ログ上スクロール
		case UiInputCommand::LogScrollUp:
			ScrollLog(-40.0f);
			break;

			// ログ下スクロール
		case UiInputCommand::LogScrollDown:
			ScrollLog(40.0f);
			break;

			// ログ末尾
		case UiInputCommand::LogJumpToEnd:
			JumpLogToEnd();
			break;

		default:
			break;
		}

		break;

		// =========================
		// Dialogueモード
		// =========================
	case UiMode::Dialogue:

		switch (command)
		{
			// 次送り
		case UiInputCommand::DialogueNext:
			if (CanDialogueNext()) {
				DialogueNext();
			}
			break;

			// タイプライタースキップ
		case UiInputCommand::DialogueSkipTypewriter:
			if (!IsDialogueTypewriterFinished()) {
				SkipDialogueTypewriter();
			}
			break;

			// Auto切り替え
		case UiInputCommand::DialogueToggleAuto:
			SetDialogueAutoMode(!m_dialogueView.IsAutoMode());
			break;

			// ログ上スクロール
		case UiInputCommand::LogScrollUp:
			ScrollLog(-40.0f);
			break;

			// ログ下スクロール
		case UiInputCommand::LogScrollDown:
			ScrollLog(40.0f);
			break;

			// ログ末尾
		case UiInputCommand::LogJumpToEnd:
			JumpLogToEnd();
			break;

		default:
			break;
		}

		break;

		// =========================
		// Noneモード
		// =========================
	case UiMode::None:
	default:

		switch (command)
		{
		case UiInputCommand::LogScrollUp:
			ScrollLog(-40.0f);
			break;

		case UiInputCommand::LogScrollDown:
			ScrollLog(40.0f);
			break;

		case UiInputCommand::LogJumpToEnd:
			JumpLogToEnd();
			break;

		default:
			break;
		}

		break;
	}
}

// グローバルUiSystem
UiSystem g_UiSystem;