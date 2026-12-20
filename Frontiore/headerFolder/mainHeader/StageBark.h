#pragma once
#include <string>        //std::string（キャラ名・台詞）
#include <vector>        //std::vector（台詞の並び・表示中の台詞）
#include <map>           //std::map（読み込んだ台詞・ファイルの有無の覚え）
#include <set>           //std::set（「無い」とログに出した名前）
#include <random>        //std::mt19937（同じ出来事の台詞から1つ選ぶ）
#include "BlockData.h"   //LayerID・DepthID・SlotToWorldZ()
#include "StageTalkMarker.h" //【掛け合い③】会話の印

//【第21週-M6 ステージ中の掛け合い】出来事に合わせて、うちの子の短い台詞をステージの最中に出す係
//・出し方A：右上の窓（画面にいない仲間・ナレーション）
//・出し方B：頭の上の吹き出し（今操作している子）
//・台詞は今の会話の JSON（ストーリーエディタで書ける物）をそのまま使う。ファイル名の決まりは Bark_<キャラ名>_<出来事>
//　同じ出来事に _2・_3 … を付けて複数置けば、その中から1つ選ぶ。その子の物が無ければ Bark_Common_<出来事> を使う
//・ステージ（StageData）には触らない。シーンが毎回「今の様子」（StageBarkView）を渡し、この係が出来事の変わり目を見つける
class StageBarkSystem
{
public:
	//シーンが毎回渡す「今の様子」（StageData の公開の値を写すだけ）
	struct StageBarkView
	{
		std::string playerKey;      //今操作している子の名前（"CAESIUS" など）
		float hpRatio = 1.0f;       //HP の割合（0〜1）
		bool isOugiActive = false;  //必殺技の演出中か（カメラを平行にする印。立ち上がり＝必殺技を出した瞬間）
		bool isCleared = false;     //ステージをクリアしたか
		float playerCellX = 0.0f;   //プレイヤーの見た目の位置（マス）
		float playerCellY = 0.0f;
		float playerDrawZ = 0.0f;   //プレイヤーの描画の奥行き（ピクセル。SlotToWorldZ() と同じ単位）

		//【掛け合い③】会話の印に触れたかを見る値（判定上の位置・大きさ・スロット。ゴールの判定と同じ物）
		const std::vector<StageTalkMarker>* talkMarkers = nullptr; //ステージの会話の印（無ければ nullptr）
		float hitX = 0.0f, hitY = 0.0f;                            //判定上の中心（マス）
		float hitSizeX = 1.0f, hitSizeY = 1.0f;                    //判定の大きさ（マス）
		LayerID layerID = LayerID::Layer_Default;                  //今のスロット
		DepthID depthID = DepthID::Depth_Middle;
	};

	//ステージに入った時に呼ぶ（表示・読み込んだ台詞・出来事の見張りを全部初めに戻す）
	void Reset(void);

	//固定ステップから呼ぶ（一時停止中・詳細ガイド表示中は呼ばない＝台詞の時間も止まる）
	void Update(float dt, const StageBarkView& view);

	//UI のフェーズで呼ぶ（ImGui の一番手前の絵に描く）
	void Draw(void) const;

	//【掛け合い②】出来事に「ステージを止めて会話（StageTalk_<キャラ名>_<出来事>）」が置いてあった時、その名前を1回だけ渡す
	//（シーンがこれを受け取って StageTalkOverlay で流す。無ければ false）
	bool TakeStageTalkRequest(std::string& outName);

	//【掛け合い②】止めて会話が始まった時に呼ぶ：流れている掛け合いを消す（会話の上に残らないように）
	void ClearShown(void) { m_queue.clear(); m_queueIndex = 0; m_shown.clear(); }

private:
	//台詞1つ（読み込んだ物）
	struct BarkLine { std::string speaker; std::string body; };

	//表示中の台詞1つ
	struct ShownLine
	{
		std::string speaker;   //話し手（空＝ナレーション）
		std::string body;      //本文
		bool overHead = false; //true＝頭の上（B）、false＝右上の窓（A）
		float age = 0.0f;      //出してからの時間（秒）
		float readTime = 0.0f; //読み終わるまでの時間（次の台詞へ進むまで）
		float life = 0.0f;     //消えるまでの時間（readTime ＋ 余韻）
	};

	//出来事が起きた：台詞を選んで流し始める（interrupt：今流れている物を打ち切って出すか）
	void Fire(const std::string& eventName, const std::string& playerKey, bool interrupt);

	//名前の決まったシナリオを、掛け合いとして流し始める（label：ログに出すきっかけの名前）。読めなければ false
	bool StartLines(const std::string& scenarioName, const std::string& label, bool interrupt);

	//【掛け合い③】会話の印に入った瞬間を見つけて流す（1回だけの印は、そのステージで1回）
	void CheckTalkMarkers(const StageBarkView& view);
	std::vector<bool> m_markerFired;  //流したか（印の番号ごと）
	std::vector<bool> m_markerInside; //前のステップで中にいたか（入った瞬間だけ流すため）

	//出来事の台詞のファイル名の候補を探す（その子の物 → 共通の物。見つからなければ空）
	//prefix：掛け合いは "Bark"、止めて会話は "StageTalk"（<prefix>_<キャラ名>_<出来事>）
	std::vector<std::string> FindScenarioNames(const std::string& prefix, const std::string& eventName, const std::string& playerKey);

	//シナリオ名のファイルがあるか（Debug は json か .beve、Release は .beve）
	bool ScenarioExists(const std::string& name);

	//シナリオから台詞の並びを読む（id=1 から Dialogue を next でたどる。選択肢・条件で止まる）
	const std::vector<BarkLine>& LoadLines(const std::string& name);

	//並びの次の台詞を表示に出す
	void ShowNextLine(void);

	//台詞の読み終わるまでの時間（文字数に合わせる）
	static float CalcReadTime(const std::string& body);

	//頭の上の吹き出しの画面の位置（1600x900 の座標）を求める（カメラの後ろなら false）
	bool CalcHeadScreenPos(float& outX, float& outY) const;

private:
	std::map<std::string, std::vector<BarkLine>> m_loaded; //読み込んだ台詞（シナリオ名 → 並び。ステージに入るたびに読み直す）
	std::map<std::string, bool> m_exists;                  //ファイルの有無の覚え
	std::set<std::string> m_reportedMissing;               //「台詞が無い」とログに出した出来事（1回だけ出す）
	std::string m_stageTalkRequest;                        //【掛け合い②】シーンに渡す止めて会話の名前（空＝無し）
	std::set<std::string> m_playedStageTalks;              //【掛け合い②】このステージで流した止めて会話（同じ物は1回だけ）

	std::vector<BarkLine> m_queue;  //これから流す台詞
	std::size_t m_queueIndex = 0;   //次に出す台詞の番号
	std::vector<ShownLine> m_shown; //表示中の台詞（古い順）
	std::string m_playerKey;        //今の子（吹き出しにするかの判定に使う）

	//出来事の見張り（前の様子）
	bool m_started = false;         //ステージ開始の台詞を出したか
	float m_startDelay = 0.0f;      //ステージに入ってからの時間（開始の台詞は少し待ってから）
	bool m_wasOugiActive = false;
	bool m_wasCleared = false;
	bool m_pinchArmed = true;       //ピンチの台詞を出せるか（一度出したら、HP が戻るまで出さない）
	std::string m_lastPlayerKey;    //前の子（変わったら交代の台詞）

	//吹き出しの位置の計算に使う、最後に渡されたプレイヤーの位置
	float m_playerCellX = 0.0f, m_playerCellY = 0.0f, m_playerDrawZ = 0.0f;

	std::mt19937 m_random{ std::random_device{}() }; //同じ出来事の台詞から選ぶ

	//----- 調整の値（例。見ながら直す） -----
	static constexpr float kStartDelaySeconds = 0.8f;   //ステージに入ってから開始の台詞までの待ち（秒）
	static constexpr float kPinchRatio = 0.3f;          //この割合以下になったらピンチ
	static constexpr float kPinchRearmRatio = 0.5f;     //この割合より戻ったら、またピンチの台詞を出せる
	static constexpr float kWindowLingerSeconds = 1.5f; //右上の窓：読み終わった後も残しておく時間（掛け合いの流れが追えるように）
	static constexpr float kFadeSeconds = 0.25f;        //出る・消える時のフェード（秒）
	static constexpr float kHeadOffsetCells = 1.5f;     //頭の上の吹き出し：プレイヤーの位置から上へずらす量（マス）
	static constexpr int kMaxVariants = 9;              //同じ出来事の台詞を何個まで探すか（_2 〜 _9）
	static constexpr int kMaxWindowLines = 3;           //右上の窓に一度に出す台詞の数
};
