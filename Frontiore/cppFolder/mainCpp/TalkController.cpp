#include "../../headerFolder/mainHeader/TalkController.h"
#include "../../headerFolder/mainHeader/RootGameData.h"                   //RootGameData::input（キー入力）
#include "../../headerFolder/textUtility/UiSystem.h"                      //g_UiSystem（会話の表示）
#include "../../headerFolder/textUtility/Scenario/ScenarioCompiler.h"     //JSON → .beve（Debugのみ）
#include "../../headerFolder/textUtility/Scenario/ScenarioBinaryLoader.h" //.beve → ノード
#include "../../headerFolder/System/ConsoleLogger.h"                      //ログはコンソールへ
#include "../../headerFolder/System/SoundBank.h"                          //【会話の音】PlayBgm・PlaySe
#include <filesystem>
#include <algorithm> //【St7】std::min
#include <cstdlib>   //【St7】std::strtof（秒数の文字列を読む）

//--------------------------------------------------------------------------------------
// シナリオを始める
//--------------------------------------------------------------------------------------
bool TalkController::Start(const std::string& scenarioName, int startNodeId)
{
	//前の会話が残っていれば片付けてから始める
	End();
	m_scenarioName = scenarioName; //【既読】既読の鍵
	m_backlogOpen = false;
	m_autoTimer = 0.0f;

	//置き場所の決まり：元は json/<名前>.json、実行用は <名前>.beve
	const std::filesystem::path bevePath = "asset/bin/scenario/" + scenarioName + ".beve";

#ifdef _DEBUG
	//Debug では毎回 JSON から書き出し直す（台詞を直して入り直すだけで反映される。検証のエラーもここで出る）
	const std::filesystem::path jsonPath = "asset/bin/scenario/json/" + scenarioName + ".json";
	if (!CompileScenarioFile(jsonPath, bevePath, kStartNodeId)) {
		ConsoleLogger::LogF("[Talk] compile failed: {}", jsonPath.string());
		return false;
	}
#endif

	//実行用のバイナリを読む
	if (!ScenarioBinaryLoader::Load(bevePath, m_nodes)) {
		ConsoleLogger::LogF("[Talk] load failed: {}", bevePath.string());
		m_nodes.clear();
		return false;
	}

	//Runner を初期化する（フラグは自分の入れ物から調べてもらう）
	//※C++20 では [=] で this を暗黙に取り込むのが非推奨なので、[this] と明示する
	const bool ok = m_runner.Initialize(
		m_nodes,
		startNodeId, //【ストーリーエディタ】テスト再生は、選んだ台詞から始められる（ふだんは kStartNodeId）
		[this](const std::string& flag) { return m_flagStore->GetFlag(flag); });
	if (!ok) {
		ConsoleLogger::LogF("[Talk] runner initialize failed: {}", m_runner.GetLastError());
		m_runner.Reset();
		m_nodes.clear();
		return false;
	}

	//会話を始めて、最初のノードを出す
	m_active = true;
	ConsoleLogger::LogF("[Talk] start: {} ({} nodes)", scenarioName, m_nodes.size());
	RefreshView();
	return true;
}

//--------------------------------------------------------------------------------------
// 毎回の更新（固定ステップから呼ぶ）
//--------------------------------------------------------------------------------------
void TalkController::Update(float dt)
{
	//会話中でなければ何もしない
	if (!m_active) return;

	//ImGui の入力欄に文字を打っている間は、ゲームの入力として読まない
	const bool blocked = RootGameData::input.IsGameInputBlockedByUI(UIInputDevice::Keyboard);

	//【バックログ】L・Backspace で開閉。開いている間は会話を進めない（オート・スキップも止まる）
	//【ESC の固定】Esc はアプリの終了だけに使う（ウィンドウが先に閉じるので、ここで読んでも届かない）。閉じるのも L・Backspace
	if (!blocked && (RootGameData::input.GetKeyTriggerInFixedStep(VK_L) || RootGameData::input.GetKeyTriggerInFixedStep(VK_BACK))) {
		m_backlogOpen = !m_backlogOpen;
	}
	if (m_backlogOpen) { m_skipping = false; return; }

	//【オート】A で入・切
	if (!blocked && RootGameData::input.GetKeyTriggerInFixedStep(VK_A)) {
		m_auto = !m_auto;
		m_autoTimer = 0.0f;
	}

	//【スキップ】Ctrl を押している間（Shift も押すと未読も飛ばす）
	const bool ctrl = !blocked && RootGameData::input.GetKeyPress(VK_CONTROL);
	const bool forceSkip = ctrl && RootGameData::input.GetKeyPress(VK_SHIFT);
	if (!ctrl) m_skipStoppedAtUnread = false;
	m_skipping = ctrl && (forceSkip || !m_skipStoppedAtUnread);

#ifdef _DEBUG
	//【会話の文字送り】スキップが終わったら、送った台詞の数をまとめて1行出す（スキップ中は1つずつ出さない）
	if (!m_skipping && m_skipLineCount > 0) {
		ConsoleLogger::LogF("[Talk] スキップで {}個の台詞を送った", m_skipLineCount);
		m_skipLineCount = 0;
	}
#endif

	//【St7】演出（暗転・待ち）の途中なら、それを進めるだけ（入力は読まない）
	//【スキップ】スキップ中は、演出を20倍の速さで進める（暗転の流れは見せたまま、待たせない）
	if (m_runningEvents) {
		StepEvents(m_skipping ? dt * 20.0f : dt);
		//終わったら、このノードの台詞・選択肢を出す
		if (!m_runningEvents) ShowCurrentNode();
		return;
	}

	//【St7】待ち状態なのに、まだ今のノードを出していなければ、先に出す（演出だけのノードの次など）
	{
		const ScenarioRunnerState state = m_runner.GetState();
		const NovelNode* node = m_runner.GetCurrentNode();
		const bool waiting = (state == ScenarioRunnerState::WaitingDialogue || state == ScenarioRunnerState::WaitingChoice);
		if (waiting && node != nullptr && node->id != m_shownNodeId) {
			RefreshView();
			return;
		}
	}

	//固定ステップ用の「押した瞬間」で読む（第17週-M2-2 の決まり）
	const bool decide = !blocked && (RootGameData::input.GetKeyTriggerInFixedStep(VK_SPACE) || RootGameData::input.GetKeyTriggerInFixedStep(VK_RETURN));
	const bool up = !blocked && RootGameData::input.GetKeyTriggerInFixedStep(VK_UP);
	const bool down = !blocked && RootGameData::input.GetKeyTriggerInFixedStep(VK_DOWN);

	//【クリック操作】ImGui の窓（履歴・エディタの窓など）の上でなければ、マウスを読む
	const bool mouseUsable = !RootGameData::input.IsGameInputBlockedByUI(UIInputDevice::Mouse);
	const bool click = mouseUsable && RootGameData::input.GetMouseTriggerInFixedStep(MOUSE_LEFT);

	//Runner の状態で分ける
	switch (m_runner.GetState())
	{
	case ScenarioRunnerState::WaitingDialogue:
		//【クリック操作】台詞の時は、画面のどこをクリックしても送る（Space・Enter と同じ）
		//【会話の文字送り】押した物を理由として渡す（キーとクリックを同じ回に押した時はキーとする。どちらでも送りは1回）
		{
			const AdvanceReason input = decide ? AdvanceReason::Key : (click ? AdvanceReason::Click : AdvanceReason::None);
			UpdateDialogue(input, dt);
		}
		break;

	case ScenarioRunnerState::WaitingChoice:
		//【クリック操作】選択肢の時は、選択肢の上のクリックだけを読む（外のクリックで決まらないように、ここでは渡さない）
		UpdateChoice(decide, up, down, mouseUsable);
		break;

	case ScenarioRunnerState::WaitingCondition:
		//St1 ではフラグを立てる手段が無いので、終了扱い（St6・St7 で見せ方を決める）
		ConsoleLogger::Log("[Talk] condition is false. (St1: talk ends here)");
		End();
		return;

	case ScenarioRunnerState::Finished:
		//最後まで読んだ
		//【会話の文字送り】どの台詞で終わったかも出す（両ビルド）
		//★End() より前に出す（End() が m_lastDialogueNodeId を -1 に戻すため）★
		ConsoleLogger::LogF("[Talk] finished. (last node={})", m_lastDialogueNodeId);
		End();
		return;

	case ScenarioRunnerState::Error:
		//進行中に壊れた所に来た
		ConsoleLogger::LogF("[Talk] runner error: {}", m_runner.GetLastError());
		End();
		return;

	default:
		//NotStarted はここに来ない（Start が成功していれば必ず待ち状態になっている）
		End();
		return;
	}

	//状態が変わっていれば表示を差し替える（Finished などは次の Update で拾う）
	if (m_active) RefreshView();
}

//--------------------------------------------------------------------------------------
// 会話中の入力
//--------------------------------------------------------------------------------------
void TalkController::UpdateDialogue(AdvanceReason input, float dt)
{
	//【会話の文字送り】送りのきっかけ（スキップ・オートで送る時は、下で書き換える）
	AdvanceReason reason = input;

	//【スキップ】読んだ台詞なら、固定ステップごとに送る（1回目で全文、2回目で次へ）。未読に来たら止まる（Shift で未読も飛ばす）
	bool next = (input != AdvanceReason::None);
	if (m_skipping) {
		const bool forceSkip = RootGameData::input.GetKeyPress(VK_SHIFT);
		if (forceSkip || IsCurrentRead()) {
			next = true;
			reason = AdvanceReason::Skip; //【会話の文字送り】
		}
		else {
			m_skipStoppedAtUnread = true; //Ctrl を離すまで止まる
			m_skipping = false;
		}
	}

	//【オート】文字が出きってから、台詞の長さに合わせて待ってから送る
	if (m_auto && !next) {
		if (g_UiSystem.IsDialogueTypewriterFinished()) {
			m_autoTimer += dt;
			const NovelNode* node = m_runner.GetCurrentNode();
			const float chars = (node != nullptr) ? static_cast<float>(node->bodyUtf8.size()) / 3.0f : 0.0f; //UTF-8 の日本語はだいたい3バイトで1文字
			if (m_autoTimer >= kAutoBaseSeconds + chars * kAutoSecondsPerChar) {
				next = true;
				reason = AdvanceReason::Auto; //【会話の文字送り】
				m_autoTimer = 0.0f;
			}
		}
		else {
			m_autoTimer = 0.0f;
		}
	}

#ifdef _DEBUG
	//【会話の文字送り】文字送りの計測（送るより前に行う。送った後だと次の台詞の値で上書きされる）
	//文字は描画（g_UiSystem.Draw）で進むので、固定ステップ1回分（約0.017秒）の誤差がある
	{
		const bool typed = g_UiSystem.IsDialogueTypewriterFinished();
		if (!typed) {
			//まだ流れている：出きるまでの時間を数える
			m_typingSeconds += dt;
			m_typedSeconds = 0.0f;
		}
		else {
			//今出きった瞬間なら、かかった時間を出す（文字数は UTF-8 のバイト数 ÷ 3 のおおよそ。オートと同じ数え方）
			if (!m_wasTyped) {
				const NovelNode* node = m_runner.GetCurrentNode();
				const std::size_t chars = (node != nullptr) ? node->bodyUtf8.size() / 3 : 0;
				ConsoleLogger::LogF("[Talk] 文字が出きった node={} 本文 約{}文字 {:.2f}秒 きっかけ={}",
					m_lastDialogueNodeId, chars, m_typingSeconds, m_fullShownByInput ? "全文表示" : "文字送り");
			}
			//出きってからの時間を数える
			m_typedSeconds += dt;
		}
		m_wasTyped = typed;
	}
#endif

	//送りキー：文字送り中なら全文表示 → 次のページ → 最後のページなら「読み終わった」になる（UiSystem 側の決まり）
	if (next) {
		//【会話の文字送り】使われ方は、DialogueNext を渡す「前」に決める（渡した後だと、全文表示した後の状態を見て間違える）
		//文字がまだ流れている → 全文表示／出きっていて最後のページでない → 次のページ／それ以外 → 台詞の終わり
		const bool isFullShow = !g_UiSystem.IsDialogueTypewriterFinished();
		const bool isNextPage = !isFullShow && !g_UiSystem.IsDialogueLastPage();
		const char* usage = isFullShow ? "全文表示" : (isNextPage ? "次のページ" : "台詞の終わり");

#ifdef _DEBUG
		if (reason == AdvanceReason::Skip) {
			//スキップは1つずつ出さず、台詞の終わりだけを数える（スキップが終わった時にまとめて出す）
			if (!isFullShow && !isNextPage) ++m_skipLineCount;
		}
		else {
			//全文表示なら「途中」、それ以外は出きってからの秒数を、先に文字にしておく
			const std::string timing = isFullShow ? std::string("文字送りの途中") : std::format("出きって{:.2f}秒後", m_typedSeconds);
			ConsoleLogger::LogF("[Talk] 送り node={} 理由={} 使われ方={} {} ページ{}/{}",
				m_lastDialogueNodeId, AdvanceReasonName(reason), usage, timing,
				g_UiSystem.GetDialogueCurrentPageIndex() + 1, g_UiSystem.GetDialoguePageCount());
		}
#else
		(void)usage; //Release ではログに出さないので、「使っていない変数」の警告を出さないようにする
#endif

		g_UiSystem.HandleInputCommand(UiInputCommand::DialogueNext);

		//【会話の文字送り】全文表示なら印を付ける・次のページなら数え直す（台詞の終わりは下の「読み終わったら」で数え直す）
		if (isFullShow) m_fullShownByInput = true;
		else if (isNextPage) ResetTypeMeasure();
	}

	//読み終わったら（オート送りで読み終わった時も）次のノードへ
	if (g_UiSystem.IsDialogueFinished()) {
		g_UiSystem.ClearDialogueFinished();
		MarkCurrentRead(); //【既読】読み終えた台詞に印を付ける
		m_autoTimer = 0.0f;
		m_runner.AdvanceDialogue();
		//同じノードに戻ってくる流れでも表示し直すように、表示中のIDを忘れる
		m_shownNodeId = -1;
		//【会話の文字送り】次の台詞のために数え直す
		ResetTypeMeasure();
	}
}

//--------------------------------------------------------------------------------------
//【会話の文字送り】出きるまで・出きってからの時間を0に戻す
//--------------------------------------------------------------------------------------
void TalkController::ResetTypeMeasure()
{
	m_typingSeconds = 0.0f;
	m_typedSeconds = 0.0f;
	m_wasTyped = false;
	m_fullShownByInput = false;
}

//--------------------------------------------------------------------------------------
//【既読】今のノードを読んだ印・読んだか
//--------------------------------------------------------------------------------------
void TalkController::MarkCurrentRead()
{
	const NovelNode* node = m_runner.GetCurrentNode();
	if (m_readStore == nullptr || node == nullptr || m_scenarioName.empty()) return;
	(*m_readStore)[m_scenarioName].insert(node->id);
}

bool TalkController::IsCurrentRead() const
{
	const NovelNode* node = m_runner.GetCurrentNode();
	if (m_readStore == nullptr || node == nullptr) return false;
	const auto it = m_readStore->find(m_scenarioName);
	return it != m_readStore->end() && it->second.contains(node->id);
}

//--------------------------------------------------------------------------------------
// 選択肢中の入力
//--------------------------------------------------------------------------------------
void TalkController::UpdateChoice(bool decide, bool up, bool down, bool mouseUsable)
{
	//カーソルの上下と決定は UiSystem に渡す
	if (up)     g_UiSystem.HandleInputCommand(UiInputCommand::ChoiceUp);
	if (down)   g_UiSystem.HandleInputCommand(UiInputCommand::ChoiceDown);
	if (decide) g_UiSystem.HandleInputCommand(UiInputCommand::ChoiceConfirm);

	//【クリック操作】マウスを乗せた選択肢を選び、クリック1回で決める
	if (mouseUsable && !decide) {
		//マウスの位置（1600x900・左上原点）と、その下の選択肢
		const Vector2 mouse = RootGameData::input.GetMousePos();
		const int hit = g_UiSystem.HitTestChoice(mouse.x, mouse.y);

		//乗せた：マウスが動いた時だけ選び直す（止めたマウスが ↑↓ キーの選択を引き戻さないように）
		const bool moved = (mouse.x != m_lastMouseX || mouse.y != m_lastMouseY);
		if (moved && hit >= 0) g_UiSystem.SelectChoice(static_cast<std::size_t>(hit));
		m_lastMouseX = mouse.x;
		m_lastMouseY = mouse.y;

		//クリック：選択肢の上なら、その選択肢で決める（外のクリックは何もしない）
		if (hit >= 0 && RootGameData::input.GetMouseTriggerInFixedStep(MOUSE_LEFT)) {
			g_UiSystem.SelectChoice(static_cast<std::size_t>(hit));
			g_UiSystem.HandleInputCommand(UiInputCommand::ChoiceConfirm);
		}
	}

	//決まっていなければ待つ
	std::size_t visibleIndex = 0;
	if (!g_UiSystem.ConsumeChoiceResult(visibleIndex)) return;

	//選択肢を閉じる
	g_UiSystem.HideChoices();

	//見えている番号を、Runner が知っている元の番号に直す
	if (visibleIndex >= m_visibleChoiceToOriginal.size()) {
		ConsoleLogger::LogF("[Talk] choice index out of range: {}", visibleIndex);
		End();
		return;
	}
	//【バックログ】選んだ選択肢を「→ 本文」で残す
	if (const NovelNode* node = m_runner.GetCurrentNode()) {
		const std::size_t original = m_visibleChoiceToOriginal[visibleIndex];
		if (original < node->choices.size()) m_backlog.push_back({ "", "→ " + node->choices[original].textUtf8 });
	}
	m_runner.SelectChoice(m_visibleChoiceToOriginal[visibleIndex]);

	//選んだ先が同じノードでも表示し直す
	m_shownNodeId = -1;
}

//--------------------------------------------------------------------------------------
// 表示の差し替え
//--------------------------------------------------------------------------------------
void TalkController::RefreshView()
{
	//今のノード
	const NovelNode* node = m_runner.GetCurrentNode();
	if (node == nullptr) return;

	//同じノードを表示中なら何もしない（毎回入れ直すと文字送りが最初からになる）
	if (node->id == m_shownNodeId) return;
	m_shownNodeId = node->id;

	//【St7】演出があれば、先にそれを上から順に行う（その間はウィンドウを出さない）
	if (!node->events.empty()) {
		m_eventQueue = node->events;
		m_eventIndex = 0;
		m_eventTimer = 0.0f;
		m_eventStarted = false;
		m_runningEvents = true;
		g_UiSystem.HideChoices();
		g_UiSystem.CloseDialogue();
		g_UiSystem.ClearDialogueFinished();

		//フラグを立てるなど、時間のかからないものはこの場で済ませる
		StepEvents(0.0f);
		if (m_runningEvents) return;
	}

	//台詞・選択肢を出す
	ShowCurrentNode();
}

//--------------------------------------------------------------------------------------
//【St7】今のノードの台詞・選択肢を出す（演出が終わった後、または演出が無い時）
//--------------------------------------------------------------------------------------
void TalkController::ShowCurrentNode()
{
	const NovelNode* node = m_runner.GetCurrentNode();
	if (node == nullptr) return;

	//会話：話者と本文を出す
	if (m_runner.GetState() == ScenarioRunnerState::WaitingDialogue) {
		//本文が空なら「演出だけのノード」：ウィンドウを出さずに次へ（次のノードは次の Update で出す）
		if (node->bodyUtf8.empty()) {
			m_runner.AdvanceDialogue();
			m_shownNodeId = -1;
			return;
		}
		g_UiSystem.HideChoices();
		g_UiSystem.SetDialogueSpeaker(node->speakerUtf8);
		g_UiSystem.SetDialogueBody(node->bodyUtf8);

		//【会話の文字送り】最後に出した台詞を覚え（会話の終わりのログ用）、文字送りの計測を新しい台詞から始める
		m_lastDialogueNodeId = node->id;
		ResetTypeMeasure();

		//【バックログ】出した台詞を残す（古い物から捨てる）
		m_backlog.push_back({ node->speakerUtf8, node->bodyUtf8 });
		if (m_backlog.size() > kMaxBacklog) m_backlog.erase(m_backlog.begin());
		return;
	}

	//選択肢：直前の本文は残したまま、条件を満たすものだけを出す
	if (m_runner.GetState() == ScenarioRunnerState::WaitingChoice) {
		std::vector<NovelChoice> visible;
		m_visibleChoiceToOriginal.clear();
		for (std::size_t i = 0; i < node->choices.size(); ++i) {
			const NovelChoice& c = node->choices[i];
			//条件が空なら常に出す。条件があればフラグが立っている時だけ
			if (c.conditionFlagUtf8.empty() || m_flagStore->GetFlag(c.conditionFlagUtf8)) {
				visible.push_back(c);
				m_visibleChoiceToOriginal.push_back(i);
			}
		}

		//1つも出せない時は先へ進めないので、閉じる
		if (visible.empty()) {
			ConsoleLogger::LogF("[Talk] no visible choice at node {}", node->id);
			End();
			return;
		}
		g_UiSystem.ShowChoices(visible);
	}
}

//--------------------------------------------------------------------------------------
// 片付け
//--------------------------------------------------------------------------------------
void TalkController::End()
{
#ifdef _DEBUG
	//【会話の文字送り】スキップしたまま会話が終わった時も、送った台詞の数をまとめて出す
	if (m_skipLineCount > 0) {
		ConsoleLogger::LogF("[Talk] スキップで {}個の台詞を送った", m_skipLineCount);
		m_skipLineCount = 0;
	}
#endif

	//画面の会話と選択肢を消す（g_UiSystem はグローバルなので、消さないと他のシーンに残る）
	g_UiSystem.HideChoices();
	g_UiSystem.CloseDialogue();
	g_UiSystem.ClearDialogueFinished();

	//Runner を先に戻してから、ノードを捨てる（Runner はノードを指しているだけなので、この順番）
	m_runner.Reset();
	m_nodes.clear();
	m_visibleChoiceToOriginal.clear();
	m_shownNodeId = -1;
	m_active = false;

	//【会話の文字送り】最後に出した台詞と文字送りの計測を戻す（★Finished のログは End() より前に出している★）
	m_lastDialogueNodeId = -1;
	ResetTypeMeasure();

	//【St7】途中の演出は捨てる（暗さ m_fadeAlpha は残す：会話から会話へ続く時に、暗いまま次へつなげられるように）
	m_eventQueue.clear();
	m_eventIndex = 0;
	m_eventTimer = 0.0f;
	m_eventStarted = false;
	m_runningEvents = false;
}

//--------------------------------------------------------------------------------------
//【St7】演出を上から順に進める
//--------------------------------------------------------------------------------------
void TalkController::StepEvents(float dt)
{
	while (m_eventIndex < m_eventQueue.size()) {
		const NovelEvent& ev = m_eventQueue[m_eventIndex];

		switch (ev.type)
		{
		case NovelEventType::SetFlag:
			//フラグを立てる（Condition・選択肢の条件で使える）
			m_flagStore->SetFlag(ev.valueUtf8, true);
			ConsoleLogger::LogF("[Talk] flag on: {}", ev.valueUtf8);
			++m_eventIndex;
			continue;

		case NovelEventType::AddLog:
			//コンソールに出すだけ（台詞を書く時の目印用）
			ConsoleLogger::LogF("[Talk] log: {}", ev.valueUtf8);
			++m_eventIndex;
			continue;

		case NovelEventType::PlaySe:
			//【会話の音】効果音（asset/sound/se/<値>）。待たずに次の演出へ
			SoundBank::Get().PlaySe(ev.valueUtf8);
			++m_eventIndex;
			continue;

		case NovelEventType::PlayBgm:
		{
			//【会話の音】BGM（asset/sound/bgm/<値>）。"曲.wav,2" のように「,秒」を付けると、その秒数で前の曲と入れ替える（無ければ 1 秒）
			//値が "-" ・ "stop" ・空なら止める。待たずに次の演出へ（フェードは裏で進む）
			std::string file = ev.valueUtf8;
			float fade = 1.0f;
			const std::size_t comma = file.find(',');
			if (comma != std::string::npos) {
				fade = ParseSeconds(file.substr(comma + 1));
				file = file.substr(0, comma);
			}
			SoundBank::Get().PlayBgm(file, fade);
			++m_eventIndex;
			continue;
		}

		case NovelEventType::Wait:
		case NovelEventType::FadeIn:
		case NovelEventType::FadeOut:
		{
			//始めた瞬間：今の暗さから、目標の暗さへ向かう
			if (!m_eventStarted) {
				m_eventStarted = true;
				m_eventTimer = 0.0f;
				m_fadeFrom = m_fadeAlpha;
			}
			const float target =
				(ev.type == NovelEventType::FadeOut) ? 1.0f :
				(ev.type == NovelEventType::FadeIn) ? 0.0f : m_fadeFrom;

			//秒数（読めない・負なら 0 秒＝すぐ終わる）
			const float seconds = ParseSeconds(ev.valueUtf8);

			//時間を進めて、暗さを直線で動かす
			m_eventTimer += dt;
			const float t = (seconds > 0.0f) ? (std::min)(m_eventTimer / seconds, 1.0f) : 1.0f;
			m_fadeAlpha = m_fadeFrom + (target - m_fadeFrom) * t;

			//まだ途中なら、ここまで（次の Update で続き）
			if (t < 1.0f) return;

			//終わった：次の演出へ（同じ Update の中では時間を使い切ったものとして 0 で進める）
			++m_eventIndex;
			m_eventStarted = false;
			dt = 0.0f;
			continue;
		}

		default:
			++m_eventIndex;
			continue;
		}
	}

	//全部終わった
	m_eventQueue.clear();
	m_eventIndex = 0;
	m_runningEvents = false;
}

//--------------------------------------------------------------------------------------
//【St7】背景・立ち絵を差し替えてよいか
//--------------------------------------------------------------------------------------
bool TalkController::CanPresentVisuals() const
{
	//演出が無ければ、いつでもよい
	if (!m_runningEvents) return true;

	//真っ暗なら、裏で差し替えてよい
	if (m_fadeAlpha >= 0.999f) return true;

	//これから暗くなる予定があるなら、真っ暗になるまで待つ（暗転の裏で場面を変える）
	for (std::size_t i = m_eventIndex; i < m_eventQueue.size(); ++i) {
		if (m_eventQueue[i].type == NovelEventType::FadeOut) return false;
	}

	//暗くなる予定が無い（明けるだけ・待つだけ）なら、すぐ差し替える
	return true;
}

//--------------------------------------------------------------------------------------
//【会話の文字送り】送りのきっかけを、ログに出す文字にする
//--------------------------------------------------------------------------------------
const char* TalkController::AdvanceReasonName(AdvanceReason reason)
{
	switch (reason)
	{
	case AdvanceReason::Key:   return "キー";
	case AdvanceReason::Click: return "クリック";
	case AdvanceReason::Skip:  return "スキップ";
	case AdvanceReason::Auto:  return "オート";
	default:                   return "なし";
	}
}

//--------------------------------------------------------------------------------------
//【St7】秒数の文字列を読む
//--------------------------------------------------------------------------------------
float TalkController::ParseSeconds(const std::string& text)
{
	//空や数字でない時は 0 秒
	char* end = nullptr;
	const float v = std::strtof(text.c_str(), &end);
	if (end == text.c_str()) {
		ConsoleLogger::LogF("[Talk] seconds is not a number: \"{}\" (0 is used)", text);
		return 0.0f;
	}
	return (v > 0.0f) ? v : 0.0f;
}
