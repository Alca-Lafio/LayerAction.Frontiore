#pragma once
#include "../RootGameData.h"
#include "../TalkStageView.h" //選んでいる子を、会話と同じ骨の立ち絵で大きく出す
#include <vector>

//【第18週-M4 キャラ選択】ストーリーのステージの前に、操作する子を選ぶシーン
//・選べる子（StoryParty::GetChoices()）のドット絵を下に並べ、選んでいる子は会話と同じ骨の立ち絵で大きく、名前はイメージカラー
//・←→（A/D）・クリックで選ぶ、Enter・Space・Z で決める（→ ステージへ）、Esc・Backspace でマップへ戻る（章はやめる）
//・選べる子が1人以下の時は、このシーンには来ない（StoryFlow::GetSceneToGo() がそのままステージへ送る）
class sceneCharaSelect : public RootGameData {

public:
	void Init(void);	//初期化
	void Update(void);	//更新（固定ステップ。入力を読む）
	void Draw(void);	//描画
	void Uninit(void);	//終了

	void SceneTrans(void);                //入ってきた時
	void SceneTrans_After(void) override; //出て行く時

private:
	//選んでいる子を変える（立ち絵も差し替える）
	void Select(int index);

	//立ち絵の舞台に、選んでいる子を出す（左に1人・話している扱い＝明るく）
	void PresentSelected(void);

	//下に並べるドット絵の、i 番目の中心（画面の真ん中が原点・上が＋）
	float SlotX(int i) const;

	//名前・案内の文字（ImGui の一番手前の絵）
	void DrawLabels(void) const;

	std::vector<int> m_choices;  //選べる子（キャラ番号）
	int m_selected = 0;          //選んでいる子（m_choices の添字）
	TalkStageView m_stage;       //立ち絵の舞台（背景・骨の立ち絵）

	//並べ方（数値は例。見ながら直す）
	static constexpr float kRowY = -330.0f;      //ドット絵の並びの足元の高さ
	static constexpr float kSlotSpacing = 150.0f; //ドット絵の間隔
	static constexpr float kRowScale = 1.5f;      //ドット絵の大きさ（元の大きさに掛ける）
	static constexpr float kSelectedScale = 2.0f; //選んでいる子のドット絵の大きさ
};
