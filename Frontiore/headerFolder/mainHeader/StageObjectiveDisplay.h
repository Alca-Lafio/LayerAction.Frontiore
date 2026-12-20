#pragma once
#include <optional>         //std::optional（【目指す場所の案内】目指す場所は「無いこともある」）
#include "StageSettings.h"  //ClearConditionType（クリア条件の種類）・LayerID
#include "StageObjective.h" //ObjectiveTarget（【目指す場所の案内】目指す場所）

//【ステージ目標の表示】本編でステージの目標を見せる係
//・ステージに入ったら、まず画面中央に「帯」を出す（出てくる→止まる→消える）
//・帯が消え始めると同時に、画面の上に「小表示」が出てきて、クリアまで残る
//・ステージ（StageData）は知らない。シーンが毎回「今の様子」（View）を詰めて渡す（掛け合いの StageBarkView と同じ形）
//・ImGui の一番手前の絵に直接描く（窓を作らないので、クリック＝通常攻撃の邪魔をしない）
//【目指す場所の案内】
//・目指す場所が画面の外なら、小表示の右に方向の矢印（なめらかに回る）。画面の中なら、目指す物の上で目印が跳ねる
//・別のレイヤーなら「奥」「手前」を添える。操作キーの入力が無いまましばらく経つと、矢印・目印が脈打つ（放置ヒント）
class StageObjectiveDisplay
{
public:
	//シーンが毎回渡す「今の様子」（必要な値だけ。StageData そのものは入れない）
	//C++20の補足：呼ぶ側では指示付き初期化子で View{ .clearCondition = ..., .aliveEnemyCount = ..., ... } と書ける
	//　（メンバの宣言順どおりに並べる必要がある。書かなかったメンバは、ここに書いた初期値のまま）
	struct View
	{
		ClearConditionType clearCondition = ClearConditionType::GoalReach; //クリア条件
		int aliveEnemyCount = 0;                                           //残り敵数
		bool isCleared = false;                                            //クリアしたか
		std::optional<ObjectiveTarget> target;                             //【目指す場所の案内】目指す場所（無ければ空）
		Vector3 playerPos = {};                                            //【目指す場所の案内】プレイヤーの見た目の位置（マス）
		LayerID playerLayerID = LayerID::Layer_Default;                    //【目指す場所の案内】プレイヤーのレイヤー
		bool hasGameInput = false;                                         //【目指す場所の案内】今、操作キーを1つでも押しているか（Update だけが使う）
	};

	//帯を最初から出す（シーンに入った時＝SceneTrans() で呼ぶ。復活では呼ばない＝帯は出直さない）
	//【目指す場所の案内】跳ねる・放置の時計と、矢印の向きも初めに戻す
	void Reset(void);

	//経過時間を進める（FixedUpdate() の、掛け合いと同じ「止める条件」の中で呼ぶ）
	//【目指す場所の案内】放置の時間・ヒントの強さ・矢印の向きもここで進める（Draw では進めない＝一時停止中は止まる）
	void Update(float dt, const View& view);

	//帯と小表示（＋矢印・目印）を描く（中身を書き換えないので const）
	void Draw(const View& view) const;

private:
	//帯の濃さ（0〜1）：出てくる間 0→1、止まる間 1、消える間 1→0
	float CalcBannerAlpha(void) const;

	//小表示の濃さ（0〜1）：帯が消え始めるまで 0、消える間 0→1、その後 1
	float CalcCornerAlpha(void) const;

	//【目指す場所の案内】放置ヒントの脈打つ大きさ（1〜。ヒントが無い時は1）
	float CalcHintScale(void) const;

	//【目指す場所の案内】目印の跳ねる量（1600x900 の座標。0〜跳ねる幅。上へだけ跳ねる）
	float CalcBobOffset(void) const;

	//シーンに入ってからの経過時間（秒）。★帯の時計はこの1本だけ★（帯の段階はここから毎回計算する）
	//帯が終わったら、それ以上は増やさない
	float m_elapsed = 0.0f;

	//【目指す場所の案内】跳ねる・脈打つための時計（秒。ずっと増える）
	float m_animTime = 0.0f;

	//【目指す場所の案内】操作キーを押していない時間（秒）
	float m_idleTime = 0.0f;

	//【目指す場所の案内】放置ヒントの強さ（0〜1。出る時はふわっと、消える時は素早く近づける）
	float m_hintStrength = 0.0f;

	//【目指す場所の案内】矢印の今の向き（ラジアン。ワールドの向き＝右が0、上が＋）
	float m_arrowAngle = 0.0f;

	//【目指す場所の案内】矢印の向きを持っているか（0 だけだと「右向き」と「まだ無い」を区別できないため、別に持つ）
	bool m_hasArrowAngle = false;

	//----- 見た目の定数（値は例。見た目合わせで決める）。座標は 1600x900 で書き、描く時に倍率を掛ける -----
	static constexpr float kBannerFadeIn = 0.3f;     //帯が出てくる時間（秒）
	static constexpr float kBannerHold = 2.0f;       //帯が止まっている時間（秒）
	static constexpr float kBannerFadeOut = 0.5f;    //帯が消える時間（秒）＝小表示が出てくる時間
	static constexpr float kBannerTextSize = 44.0f;  //帯の文字の大きさ
	static constexpr float kCornerTextSize = 22.0f;  //小表示の文字の大きさ
	static constexpr float kBannerCenterY = 340.0f;  //帯の中心の高さ
	static constexpr float kBannerHeight = 90.0f;    //帯の高さ
	static constexpr float kCornerTop = 14.0f;       //小表示の文字の上端
	static constexpr float kCornerRight = 820.0f;    //小表示の右端（画面の中心付近。右側は矢印の場所→スコアの予定地）

	//----- 【目指す場所の案内】見た目・時間の定数（値は例） -----
	static constexpr float kScreenMargin = 40.0f;     //画面の中かどうかの余白（端から内側へ）
	static constexpr float kArrowSize = 12.0f;        //矢印の大きさ（中心から先端まで）
	static constexpr float kArrowAreaWidth = 70.0f;   //小表示の右に取る、矢印と「奥」「手前」の場所の幅
	static constexpr float kArrowFollowSpeed = 10.0f; //矢印の向きを追いかける速さ（大きいほど速い）
	static constexpr float kBobAmplitude = 6.0f;      //目印の跳ねる幅
	static constexpr float kBobPeriod = 0.8f;         //目印の跳ねる周期（秒）
	static constexpr float kMarkerTextSize = 24.0f;   //目印の文字の大きさ
	static constexpr float kLayerTextSize = 18.0f;    //「奥」「手前」の文字の大きさ
	static constexpr float kMarkerGapCells = 0.4f;    //目印を出す高さの、さらに上の余白（マス）
	static constexpr float kIdleHintSeconds = 5.0f;   //放置ヒントが出るまでの時間（秒）
	static constexpr float kHintFadeIn = 0.3f;        //ヒントが出る時間（秒）
	static constexpr float kHintFadeOut = 0.15f;      //ヒントが消える時間（秒）
	static constexpr float kHintPulseScale = 0.35f;   //脈打つ大きさ（1 に足す最大の量）
	static constexpr float kHintPulsePeriod = 0.6f;   //脈打つ周期（秒）
	static constexpr float kMarkerArrowHalf = 10.0f;  //画面の中の ▼ の横幅の半分
	static constexpr float kIdleWindowTextSize = 22.0f; //放置の窓の文字の大きさ
	static constexpr float kIdleEdgeSide = 30.0f;     //放置の窓を置ける範囲：左右の端からの余白
	static constexpr float kIdleEdgeTop = 110.0f;     //放置の窓を置ける範囲：上の端からの余白（HP・小表示・掛け合いの窓を避ける）
	static constexpr float kIdleEdgeBottom = 150.0f;  //放置の窓を置ける範囲：下の端からの余白（操作説明・エディタへ戻るボタンを避ける）
};
