#pragma once
#include <string>
#include <vector>
#include <cstddef>
#include <map>   //【既読】シナリオ名 → 読んだノード
#include <set>
#include "../textUtility/Scenario/NovelTypes.h"      //ノードの形
#include "../textUtility/Scenario/ScenarioRunner.h"  //シナリオの進行（UIは触らない）
#include "../textUtility/Scenario/NovelFlagSystem.h" //フラグの入れ物

//【St1】会話の橋渡し役
//ScenarioRunner の状態を読んで UiSystem に話者・本文・選択肢を渡し、
//プレイヤーの入力を UiSystem（文字送り・ページ送り）と ScenarioRunner（次のノードへ）に振り分ける。
//Runner の中身には触らない（読むのは GetState / GetCurrentNode / GetLastError、動かすのは AdvanceDialogue / SelectChoice だけ）
class TalkController
{
public:
	//どのシナリオも id=1 のノードから始める決まり（.beve には開始IDが入っていないため）
	static constexpr int kStartNodeId = 1;

	//シナリオを始める（名前は asset/bin/scenario/<名前>.beve の <名前>）
	//Debug では json/<名前>.json を先に .beve へ書き出してから読む。失敗したら false（例外は投げない）
	//【ストーリーエディタ】startNodeId：始めるノード（ふだんは kStartNodeId。エディタのテスト再生は選んだ台詞から）
	bool Start(const std::string& scenarioName, int startNodeId = kStartNodeId);

	//固定ステップから毎回呼ぶ（入力を見て進める。dt は演出の時間を進めるのに使う）
	void Update(float dt);

	//会話を閉じて初期状態へ戻す（何度呼んでもよい）
	void End();

	//会話中か（終わった・始められなかった時は false）
	bool IsActive() const { return m_active; }

	//【St7】今表示しているノードのID（変わったかどうかを、立ち絵・背景の側が見るため。表示していなければ -1）
	int GetShownNodeId() const { return m_shownNodeId; }

	//【St7】今のノード（読むだけ。会話中でなければ nullptr）
	const NovelNode* GetCurrentNode() const { return m_active ? m_runner.GetCurrentNode() : nullptr; }

	//【会話の文字送り】読み込んだ全ノード（読むだけ。舞台が骨の立ち絵を先読みするため）。会話中でなければ空
	//const の参照で返す：ノード全部をコピーしない・受け取った側が書き換えられない（Runner が指している中身を守る）
	const std::vector<NovelNode>& GetNodes() const { return m_nodes; }

	//フラグの入れ物（今使っている物。【St6】ふつうはストーリーのフラグ＝セーブに残る物）
	NovelFlagSystem& GetFlags() { return *m_flagStore; }

	//【St6】フラグの入れ物を差し替える（会話のシーンが StoryFlow::GetFlags() を渡す。nullptr なら自分の入れ物に戻す）
	void SetFlagStore(NovelFlagSystem* store) { m_flagStore = (store != nullptr) ? store : &m_flags; }

	//----- 【バックログ・スキップ・オート】 -----
	//既読の入れ物（シナリオ名 → 読んだノードID）。会話のシーンが StoryFlow::GetReadNodes() を渡す。nullptr なら既読を付けない（全部未読）
	void SetReadStore(std::map<std::string, std::set<int>>* store) { m_readStore = store; }

	//バックログ：読んだ台詞（話し手・本文）。選んだ選択肢も「→ 本文」で入る。会話から会話へ続いても残る（ClearBacklog() で消す）
	struct BacklogEntry { std::string speaker; std::string body; };
	const std::vector<BacklogEntry>& GetBacklog() const { return m_backlog; }
	void ClearBacklog() { m_backlog.clear(); }

	//バックログの窓を開いているか（開いている間は会話を進めない。L・Backspace で開閉、Esc で閉じる）
	bool IsBacklogOpen() const { return m_backlogOpen; }

	//オート（A で入・切）・スキップ（Ctrl を押している間。Shift も押すと未読も飛ばす）の今の状態（画面の案内に出す）
	bool IsAuto() const { return m_auto; }
	bool IsSkipping() const { return m_skipping; }
	//スキップが未読で止まったところか（画面に「未読」と出す）
	bool IsSkipStoppedAtUnread() const { return m_skipStoppedAtUnread; }

	//【St7】画面の暗さ（0＝そのまま、1＝真っ黒）。舞台（TalkStageView）が黒い板の濃さに使う
	float GetFadeAlpha() const { return m_fadeAlpha; }

	//【St7】暗さを 0 に戻す（会話シーンに入った時。会話から会話へ続く時は戻さない）
	void ResetFade() { m_fadeAlpha = 0.0f; }

	//【St7】背景・立ち絵を差し替えてよいか（暗転の途中なら、真っ暗になるまで待つ）
	bool CanPresentVisuals() const;

private:
	//【会話の文字送り】送りのきっかけ（ログに出す。None＝押していない）
	//★UpdateDialogue() の宣言より上に書く（C++ は上から読むので、型が先に無いと宣言でエラーになる）★
	//C++11 の enum class：名前が AdvanceReason::Key のように種類名つきになり、int に勝手に変わらない。: unsigned char は中身を1バイトにする
	enum class AdvanceReason : unsigned char { None, Key, Click, Skip, Auto };

	//【会話の文字送り】送りのきっかけを、ログに出す文字にする
	static const char* AdvanceReasonName(AdvanceReason reason);

	//【会話の文字送り】出きるまで・出きってからの時間を0に戻す（新しい台詞・新しいページの時）
	void ResetTypeMeasure();

	//今のノードが変わっていたら、表示を差し替える（演出があれば先に始める）
	void RefreshView();

	//【St7】今のノードの台詞・選択肢を出す
	void ShowCurrentNode();

	//【St7】演出を上から順に進める
	void StepEvents(float dt);

	//【St7】秒数の文字列を読む（読めない・負なら 0）
	static float ParseSeconds(const std::string& text);

	//WaitingDialogue の時の入力（【オート・スキップ】dt：オートの待ち時間を数える）
	//【会話の文字送り】input：押した物（Key・Click）か None（押していない）。ログに理由を出すため、bool から変えた
	void UpdateDialogue(AdvanceReason input, float dt);

	//【既読】今のノードを読んだ印を付ける・読んだか
	void MarkCurrentRead();
	bool IsCurrentRead() const;

	//WaitingChoice の時の入力
	//【クリック操作】mouseUsable：マウスを読んでよいか（ImGui の窓の上なら false）
	void UpdateChoice(bool decide, bool up, bool down, bool mouseUsable);

private:
	//読み込んだノード（Runner はこれを指すだけなので、Runner より長生きさせる）
	std::vector<NovelNode> m_nodes;

	//シナリオの進行
	ScenarioRunner m_runner;

	//フラグの入れ物（自分の物。【St6】ふつうは SetFlagStore() で渡された外の入れ物を使う）
	NovelFlagSystem m_flags;
	NovelFlagSystem* m_flagStore = &m_flags; //【St6】今使っている入れ物

	//見えている選択肢の番号 → 元の番号（条件で隠れた選択肢があると番号がずれるため）
	std::vector<std::size_t> m_visibleChoiceToOriginal;

	//今表示しているノードのID（変わった時だけ表示を差し替える）
	int m_shownNodeId = -1;

	//会話中か
	bool m_active = false;

	//【St7】演出の並び（今のノードの events の写し）と、今どれを行っているか
	std::vector<NovelEvent> m_eventQueue;
	std::size_t m_eventIndex = 0;

	//【St7】今の演出を始めてからの時間（秒）と、始めたかどうか
	float m_eventTimer = 0.0f;
	bool m_eventStarted = false;

	//【St7】演出の途中か（途中は入力を読まず、ウィンドウも出さない）
	bool m_runningEvents = false;

	//【St7】画面の暗さ（0〜1）と、今の暗転を始めた時の暗さ
	float m_fadeAlpha = 0.0f;
	float m_fadeFrom = 0.0f;

	//----- 【バックログ・スキップ・オート】 -----
	std::string m_scenarioName;                                   //今のシナリオの名前（既読の鍵）
	std::map<std::string, std::set<int>>* m_readStore = nullptr;  //既読の入れ物
	std::vector<BacklogEntry> m_backlog;                          //読んだ台詞
	bool m_backlogOpen = false;                                   //バックログの窓を開いているか
	bool m_auto = false;                                          //オート
	float m_autoTimer = 0.0f;                                     //文字が出きってからの時間（秒）
	bool m_skipping = false;                                      //スキップ中か（Ctrl を押している間）
	bool m_skipStoppedAtUnread = false;                           //スキップが未読で止まったか

	//【クリック操作】前の回のマウスの位置（1600x900）。動いた時だけ、乗せた選択肢を選び直す（↑↓キーの選択を引き戻さないため）
	float m_lastMouseX = -1.0f;
	float m_lastMouseY = -1.0f;

	//----- 【会話の文字送り】ログ用の数え物（数える処理とログは .cpp の #ifdef _DEBUG の中だけ。m_lastDialogueNodeId は両ビルドで使う） -----
	int m_lastDialogueNodeId = -1;    //最後に出した台詞のノード（会話の終わりのログ用。-1＝まだ）
	float m_typingSeconds = 0.0f;     //台詞（ページ）を出してから、出きるまでの時間（秒）
	float m_typedSeconds = 0.0f;      //出きってからの時間（秒）
	bool m_wasTyped = false;          //前の回に出きっていたか（出きった瞬間を見つける）
	bool m_fullShownByInput = false;  //押して全文を出したか（出きったログに「きっかけ」を出す）
	int m_skipLineCount = 0;          //スキップで送った台詞の数（スキップが終わった時にまとめて出す）

	static constexpr float kAutoBaseSeconds = 1.2f;    //オート：文字が出きってから次へ行くまでの基本の待ち（秒。例）
	static constexpr float kAutoSecondsPerChar = 0.04f; //オート：1文字ごとに足す待ち（長い台詞はゆっくり読めるように）
	static constexpr std::size_t kMaxBacklog = 200;     //バックログに残す数
};
