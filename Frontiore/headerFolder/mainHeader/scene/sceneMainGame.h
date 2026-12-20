#pragma once
#include "../RootGameData.h"

#include "../StageData.h"

#include "../TuningEditorWindow.h" //【AL-1 Act17】パラメータ調整の窓（F8）を持つために必要
#include "../BoneAnimEditorWindow.h" //【骨アニメ-3a】骨アニメのエディタ（F3）を持つために必要
#include "../StageBark.h"            //【第21週-M6】ステージ中の掛け合い（右上の窓・頭の上の吹き出し）
#include "../StageTalkOverlay.h"     //【第21週-M6 掛け合い②】ステージを止めて会話
#include "../StageObjectiveDisplay.h" //【ステージ目標の表示】開始時の帯・上の小表示

class sceneMainGame :
	public RootGameData
{


public:

	virtual void Init(void);	//初期化
	virtual void Update(void);	//更新
	void FixedUpdate(float dt); //シーンの時間が必要な方の更新

	//【AL-3 10A1】1描画フレームに1回だけ呼ばれる更新（演出の時計。一時停止中は進めない）
	//C++の補足：override は「基底クラス（RootGameData）の仮想関数を上書きしている」ことの印
	void FrameUpdate(void) override;
	virtual void Draw(void);	//描画
	virtual void Uninit(void);	//終了

	void SceneTrans(void);//シーン遷移時の実行(初期化)
	void SceneTrans_After(void); //シーンから変更する時に実行する必要があるもののコード


	bool TestPlayChecker = false; //現在がテストプレイ状態かどうか（どうやって持ってこようか）

private:
	void EditorReturnButtonDraw(void);//エディターに戻るボタンを表示する

	//【第15週-M0】テストプレイからエディタへ戻る（テストプレイの印を下ろす・ログ・シーンをエディタに）
	//ボタン・Backspace・クリア（「クリアしたらエディタへ戻る」がオンの時）の3つから呼ぶ
	//★テストプレイ中でなければ何もしない★（同じフレームにボタンと待ち時間の終わりが重なっても、二重に戻らない）
	void ReturnToEditor(void);

	//【第15週-M0】ステージに入った直後の注意（仕様書7-5）：テストプレイでは失敗トースト（キューに積まれる）で順に出し、本番ではログだけ
	void ShowStageStartNotices(void) const;

	//【目指す場所の案内】ステージ目標の表示役に渡す「今の様子」を詰める（FixedUpdate と Draw で同じ物を使う＝足し忘れを防ぐ）
	//hasGameInput は詰めない（false のまま。FixedUpdate で HasAnyGameInput() の結果を入れる）
	StageObjectiveDisplay::View MakeObjectiveView(void) const;

	//【目指す場所の案内】ゲームの操作キー（KeyID の全種類）を1つでも押しているか（放置ヒントに使う）
	bool HasAnyGameInput(void) const;

	//操作説明ウィンドウを表示する（F1でトグル）
	//【AL-3】GameHelpTableの表から描く（F1にも出す行だけを、項目の見出し付きで。エディタのHelpUIDraw()と同じ形）
	void OperationHelpDraw(void) const;

	//【AL-3】詳細ガイド（F2で開閉）を描く。GameHelpTableの表から、左に項目の一覧、右に選んだ項目の本文
	//左の項目の一覧をクリックすると選んでいる項目の番号を書き換えるため、constにしない
	void GuideOverlayDraw(void);

	void PlayerHPDraw(void);//画面左上にプレイヤーHPバーを表示する

	//【AL-3 10A1】HPバーの下に、スマッシュのクールダウン（残り時間の割合）を表示する（HPバーと同じ作りのImGui）
	void SmashCooldownDraw(void);

	//【AL-5 11A2】スマッシュの表示の下に、スライドのクールダウン（残り時間の割合）を表示する（同じ作りのImGui）
	void SlideCooldownDraw(void);

	//【AL-6 13A1】スライドの表示の下に、必殺技のゲージを表示する（同じ作りのImGui。満タンで色を変える）
	void OugiGaugeDraw(void);

	//【第16週-M2】ActionTuning のカメラ区画を読み、補正（負・nan は0、角度は上限まで）してからカメラへ渡す
	//FrameUpdate() の先頭（毎フレーム1回、一時停止中も）と、インゲーム開始時（SceneTrans()）に呼ぶ
	//補正した時のログは種類ごとに1回だけ。ActionTuning の値そのものは書き換えない
	void ApplyCameraTuning(void);


private:
	//ステージの実データは、StageDataへ集約済み
	StageData stageData;

	cls_Object Obj_BackToEditorButton; //エディタに戻るボタンの見た目
	const objPos BackToEditorButtonPos = { .start = MakeFloat2(1430, 790), .end = MakeFloat2(1570, 870) };

	bool isShowHelpUI = true; //操作説明ウィンドウを表示するかどうか（F1でトグル）

	//【AL-3】詳細ガイド（F2）を表示しているか。表示中はゲームの進行（StageData::FixedUpdate）を止める
	bool isShowGuideOverlay = false;

	//【AL-3】ガイドを開く前のisShowHelpUIの値を退避しておく変数（閉じたら元に戻す。エディタと同じ）
	bool savedHelpUIState = true;

	//【AL-3】詳細ガイドで選んでいる項目の番号（見える項目の一覧の中での番号）
	int m_guidePageIndex = 0;

	//【AL-3】詳細ガイドのImGuiの窓の名前（エディタの"OperationGuideOverlay"と重ならないようにする）
	static constexpr const char* GUIDE_OVERLAY_WINDOW_NAME = "OperationGuideOverlay_MainGame";

	//【AL-1 Act17】パラメータ調整の窓（F8で開閉。開発ビルドのみで使う）
	//窓は StageData を直接知らない。このシーンが「窓に渡す情報」を詰め、「窓からの要求」を受け取って橋渡しする
	TuningEditorWindow m_tuningWindow;

	//【骨アニメ-3a】骨アニメのエディタ（F3で開閉。開発ビルドのみで使う）。Act17 の窓と同じく、このシーンが橋渡しする
	BoneAnimEditorWindow m_boneEditor;

	//【第21週-M6】ステージ中の掛け合いの係。このシーンが毎回「今の様子」を渡し、係が出来事の変わり目を見つけて台詞を出す
	StageBarkSystem m_bark;

	//【第21週-M6 掛け合い②】ステージを止めて会話。会話中は、ステージ・このシーンの入力・HUD・掛け合いを止める（一時停止と同じ扱い）
	StageTalkOverlay m_stageTalk;

	//【ステージ目標の表示】開始時の帯と、クリアまで残る上の小表示（旧 EnemyCounterDraw() の「残り敵」もここにまとめた）
	//このシーンが毎回「今の様子」（クリア条件・残り敵数・クリアしたか）を詰めて渡す
	StageObjectiveDisplay m_objective;

	//【AL-1 Act17】一時停止中か（F7・窓のボタンで切り替え。開発ビルドのみtrueになる）
	//一時停止中は StageData::FixedUpdate() を丸ごと呼ばない（プレイヤー・敵・弾・ギミック・全てのタイマーが止まる）
	bool m_isPaused = false;

	//【AL-1 Act17】1フレーム送りの要求（窓のボタンで立て、次の FixedUpdate() で1回だけ消費する）
	bool m_isStepRequested = false;

	//【第15週-M0】テストプレイでクリアした後、エディタへ戻るのを待っているか（「クリアしたらエディタへ戻る」がオンの時だけ立つ）
	//シーンに入る時（SceneTrans()）に必ず下ろす
	bool m_isReturnToEditorPending = false;

	//【第15週-M0】エディタへ戻るまでの残り時間（秒）。StageData を進めるのと同じ条件（一時停止中・詳細ガイド表示中でない）の時だけ減らす
	float m_returnToEditorTimer = 0.0f;

	//【St2】ストーリーでクリアした後の「ワンクッション」中か（クリア！を見せてから次の会話へ進む）
	//シーンに入る時（SceneTrans()）に必ず下ろす
	bool m_isStoryClearPending = false;

	//【St2】ワンクッションの残り時間（秒）。一時停止中・詳細ガイド表示中は減らない
	float m_storyClearTimer = 0.0f;

	//【St2】ワンクッションの長さ（秒）。後でオートセーブ・クリア後の演出をここに挟む
	static constexpr float kStoryClearDelay = 1.5f;

};

