#pragma once
#include "../RootGameData.h"
#include "../TitleWalker.h" //【第17週-追加】タイトルのわちゃわちゃ歩行
#include "../TitleGif.h"	//【第17週-追加】タイトルの GIF 演出（歩き／アクションモード）
#include <random>			//std::mt19937（モードの抽選・開始のずらし）
#include <array>			//std::array（開始のずらし）
#include <cstdint>			//int64_t（固定ステップの回数）
class sceneTitle : public RootGameData {

public:
	void Init(void);	//初期化
	void Update(void);	//更新
	void Draw(void);	//描画
	void Uninit(void);	//終了
	//=========================================
	// ☆Claude使用コード　ここから
	//=========================================
	//【タイトルBGM】固定ステップごとの更新（BGM のフェードを進めるため。sceneManager が Update() の直後に呼ぶ）
	void FixedUpdate(float dt) override;
	//=========================================
	// ここまで　Claude使用コード
	//=========================================

	void SceneTrans(void);//シーン遷移時の実行(初期化)
	//【第17週-追加】タイトルを出る時に、タイトルで変えた立ち絵の大きさを元に戻す
	void SceneTrans_After(void) override;

private:
	//【第17週-追加】タイトルのわちゃわちゃ歩行（26人ぶんの歩行者）
	TitleWalkerGroup m_titleWalkers;

	//【第17週-追加・タイトルGIF】
	TitleGifSet m_titleGifs;										//26人ぶんの GIF（タイトルにいる間だけ持つ）
	cls_Object m_gifBoard;											//GIF のコマを描く板（1枚を使い回す）
	TitleGifMode m_gifMode = TitleGifMode::Walk;					//今のモード
	bool m_gifTitleVisited = false;									//タイトルに一度来たか（起動して最初のタイトルを見分ける。最初は必ず歩き）
	std::mt19937 m_gifRng{ std::random_device{}() };				//GIF 専用の乱数（rand()・歩行者の乱数と共有しない）
	int64_t m_gifStepCount = 0;										//タイトルに来てからの固定ステップの回数（経過時間の元）
	std::array<int, Character::RandomCharaID> m_gifStartOffsetMs{};	//1人ずつの開始のずらし（ms）

	//=========================================
	// ☆Claude使用コード　ここから
	//=========================================
	//【操作案内の明滅】タイトルに来てからの固定ステップの回数（明滅の位相の元。GIF の回数とは分ける）
	int64_t m_blinkStepCount = 0;
	//=========================================
	// ここまで　Claude使用コード
	//=========================================

	//【第17週-追加・タイトルGIF】全員分の開始のずらしを引き直す（タイトルに来た時・モードを切り替えた時）
	void ShuffleGifStartOffsets(void);
	//【第17週-追加・タイトルGIF】1人分を GIF で描く。描けたら true（false なら呼ぶ側が立ち絵で描く）
	//animated：時刻で再生するか（false なら1コマ目）　footY：足元の高さ
	bool DrawTitleGif(const TitleWalkerView& view, TitleGifKind kind, bool animated, float footY);

	//=========================================
	// ☆Claude使用コード　ここから
	//=========================================
	//【タイトルの落ち影】影の楕円を描く板（1枚を26人で使い回す）
	cls_Object m_shadowBoard;
	//【タイトルの落ち影】26人全員の足元に影を描く（土台パネルの後・26人の前に呼ぶ）
	void DrawWalkerShadows(void);
	//=========================================
	// ここまで　Claude使用コード
	//=========================================

	cls_Object image_Background;
	cls_Object panel_Switch;

	cls_Object text_Title;
	//=========================================
	// ☆Claude使用コード　ここから
	//=========================================
	//【操作案内の明滅】操作案内の帯（不透明のまま。文字だけを明滅させるため、文字と分けた）
	cls_Object text_TitleControlBG;
	//=========================================
	// ここまで　Claude使用コード
	//=========================================
	cls_Object text_TitleControl;

	cls_Object Panel_Stage;

	int8_t Code[3] = { -1,-1,-1 };

	bool bool_option = false;
	bool bool_Admission = false;	//入場という意味らしい。PressEnterの画面を超えたかどうか
	short num_cursor = 0;

	//エディタへ遷移するための小さなボタン領域（画面右下）
	//sceneMainGame.hのBackToEditorButtonPosと同じ書き方
	const objPos EditorButtonPos = { .start = MakeFloat2(30, 790), .end = MakeFloat2(170, 870) };

	//【ストーリーの入口】右下の「ストーリー」ボタン（左上原点・画面 1600x900。エディタのボタンと左右対称の位置。Release でも出す）
	const objPos StoryButtonPos = { .start = MakeFloat2(1370, 790), .end = MakeFloat2(1570, 870) };
	cls_Object panel_Story;

	//【ストーリーの入口】マウスがボタンの上にあるか
	bool IsMouseOnStoryButton(void);

	//【ストーリーの入口】ボタンの文字（ImGui の前面に描く。日本語のフォントがあるため）
	void DrawStoryButtonLabel(bool hovered) const;

protected:


};

