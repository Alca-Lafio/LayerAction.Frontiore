#include "../../../headerFolder/mainHeader/scene/sceneMainGame.h"

#include "../../../headerFolder/System/constantFile.h"
#include "../../../headerFolder/System/ConsoleLogger.h" //ログ出力に使う
#include "../../../headerFolder/System/ToastNotification.h"
#include "../../../headerFolder/mainHeader/StoryFlow.h" //【St2】ストーリーの流れ（どのステージを読むか・クリア後の行き先）
#include "../../../headerFolder/mainHeader/scene/sceneBoneAnim.h" //【骨アニメ 詳細シーン】「詳細」ボタンで専用シーンへ

//ImGuiのTextを使うために必要
#include "imgui/imgui.h"

#include "../../../headerFolder/mainHeader/GameHelpTable.h" //【AL-3】F1・F2の操作説明の表を使うために必要
#include "../../../headerFolder/System/SoundBank.h" //【第21週-M6 掛け合い②】止めて会話の途中で出る時に BGM を止める
#include "../../../headerFolder/mainHeader/TuningParamRegistration.h" //【第21週-M6】GetCharaKeyName()（掛け合いの台詞の名前に、今の子の名前を使う）
#include <algorithm> //【AL-3】std::max・std::min・std::clamp（ガイドの項目の番号を範囲に収める）を使うために必要
#include <string>    //【第15週-M0】std::string（注意トーストの文言）を使うために必要
#include <vector>    //【第15週-M0】std::vector（注意トーストの文言の一覧）を使うために必要


void sceneMainGame::Init(void) {

	//バックグラウンドは色やサイズが背景位置そのままならInitだけでいい
	//Obj_BackGround.Init("asset/Panel.png");
	//Obj_BackGround.Init("asset/image/background/Pier-in-a-port-town3.jpg");


	//「エディタへ戻る」ボタンの見た目を初期化（単色パネルを流用）
	Obj_BackToEditorButton.Init(PANEL_PATH);

	//離脱用ボタンだと分かりやすいように、赤系の色にしておく
	Obj_BackToEditorButton.SetColor(MakeColor4(200, 60, 60, 255));

	//ステージの実データ側の初期化は、StageDataに委譲する
	stageData.Init();

}

void sceneMainGame::Update(void) {

	//【第21週-M6 掛け合い②】止めて会話の間は、このシーンの入力を読まない（会話の送りのキーで攻撃・エディタへ戻る等が起きないように）
	if (m_stageTalk.IsActive()) return;

	//【AL-1 Act17】ImGuiが入力を使っているか（パラメータ調整の窓の数値欄・検索欄に打っている最中、窓の上にマウスがある等）
	//止めている間は、このシーンの生のキー・クリックを読まない
	//（F7・F8は止めない。文字入力にならず、打っている最中にも止めたい・窓を閉じたいため）
	//【第17週-M2-2】この Update() は固定ステップごとに呼ばれるので、押した瞬間は InFixedStep の方で読む（二重・取りこぼしを防ぐ）
	const bool isKeyboardBlockedByUI = RootGameData::input.IsGameInputBlockedByUI(UIInputDevice::Keyboard);
	const bool isMouseBlockedByUI = RootGameData::input.IsGameInputBlockedByUI(UIInputDevice::Mouse);

	//【AL-3】操作説明（F1）・詳細ガイド（F2）はエディタと同じ操作にした
	if (isShowGuideOverlay) {
		//ガイド表示中：F2で閉じ、↑↓で項目を切り替える（F1は効かない。エディタと同じ）
		if (!isKeyboardBlockedByUI && RootGameData::input.GetKeyTriggerInFixedStep(VK_F2)) {
			isShowGuideOverlay = false;
			//退避しておいた操作説明（F1）の表示状態を元に戻す
			isShowHelpUI = savedHelpUIState;
		}

		//↑↓キーで項目を切り替える（端で止める。ループしない）
		//見える項目の数は、描画側と同じBuildVisibleGameHelpCategories()の結果から取る（リリースではデバッグの項目が無い）
		const int visibleCategoryCount = static_cast<int>(BuildVisibleGameHelpCategories(RootGameData::gloBool_isTestPlayMode).size());
		if (!isKeyboardBlockedByUI && RootGameData::input.GetKeyTriggerInFixedStep(VK_UP)) {
			m_guidePageIndex = (std::max)(m_guidePageIndex - 1, 0); //0未満にはしない
		}
		if (!isKeyboardBlockedByUI && RootGameData::input.GetKeyTriggerInFixedStep(VK_DOWN)) {
			m_guidePageIndex = (std::min)(m_guidePageIndex + 1, visibleCategoryCount - 1); //見える項目の数以上にはしない
		}
	}
	else {
		//F1キーで操作説明ウィンドウの表示・非表示をトグルする
		if (!isKeyboardBlockedByUI && RootGameData::input.GetKeyTriggerInFixedStep(VK_F1)) {
			isShowHelpUI = !isShowHelpUI;
		}

		//F2キーで詳細ガイドを開く（開く前の操作説明の表示状態を退避してから隠す。エディタと同じ）
		if (!isKeyboardBlockedByUI && RootGameData::input.GetKeyTriggerInFixedStep(VK_F2)) {
			savedHelpUIState = isShowHelpUI;
			isShowHelpUI = false;
			isShowGuideOverlay = true;
		}
	}

#ifdef _DEBUG
	//【AL-1 Act17】F8：パラメータ調整の窓を開閉する（開発ビルドのみ）
	//【第17週-M2-2】固定ステップ用の押した瞬間を使うので、二重・取りこぼしは起きない（旧：既知の問題）
	if (RootGameData::input.GetKeyTriggerInFixedStep(VK_F8)) {
		m_tuningWindow.ToggleOpen();
	}

	//【骨アニメ-3a】F3：骨アニメのエディタを開閉する（開発ビルドのみ）
	if (RootGameData::input.GetKeyTriggerInFixedStep(VK_F3)) {
		m_boneEditor.ToggleOpen();
	}

	//【AL-1 Act17】F7：一時停止を切り替える（開発ビルドのみ）
	if (RootGameData::input.GetKeyTriggerInFixedStep(VK_F7)) {
		m_isPaused = !m_isPaused;
	}
#endif

	//テストプレイ経由で入った場合のみ、エディタへ戻る手段を有効にする
	//（ストーリーモードや他人のステージプレイ等、テストプレイ以外の経路でここに来た場合は、
	//　誤ってエディタへ戻れてしまわないようにするための安全策）
	if (RootGameData::gloBool_isTestPlayMode) {

		//Backspaceキーが押されたかどうか
		//【AL-1 Act17】文字入力中（検索欄で文字を消す等）は読まない
		bool isKeyTriggered = !isKeyboardBlockedByUI && RootGameData::input.GetKeyTriggerInFixedStep(VK_BACK);

		//マウスの画面座標を取得する
		Vector2 mouseScreenPos = RootGameData::input.GetMousePos();

		//ボタンの矩形範囲内にマウスがあるかどうか（UIAreaGuardと同じ判定方式）
		bool isInsideButton =
			BackToEditorButtonPos.start.x <= mouseScreenPos.x && mouseScreenPos.x < BackToEditorButtonPos.end.x &&
			BackToEditorButtonPos.start.y <= mouseScreenPos.y && mouseScreenPos.y < BackToEditorButtonPos.end.y;

		//矩形内で、かつ左クリックされた瞬間かどうか
		//【AL-1 Act17】ImGuiの窓がボタンに重なっている時のクリックは読まない
		bool isButtonClicked = !isMouseBlockedByUI && isInsideButton && RootGameData::input.GetMouseTriggerInFixedStep(MOUSE_LEFT);

		//キー・ボタンのどちらかが成立したらエディタへ戻る
		//【第15週-M0】戻る手順（印を下ろす・ログ・シーン遷移）は ReturnToEditor() にまとめた（クリア後の自動の戻りと共通）
		if (isKeyTriggered || isButtonClicked) {
			ReturnToEditor();
		}
	}


	//【第17週-M2-2】Tでタイトルへ戻る処理は、sceneManager::FrameUpdate() が共通で扱う（ここには書かない）


	//デバッグ用
	//デバッグ用：Ctrl+JでテストプレイのステージデータをJSON出力する（第6週-M3で追加）
	//※元は#ifdef DEBUGだったが、VSが自動定義するのは_DEBUGのため修正
#ifdef _DEBUG
	//【AL-1 Act17】文字入力中は読まない
	if (!isKeyboardBlockedByUI && RootGameData::input.GetKeyPress(VK_CONTROL) && RootGameData::input.GetKeyTriggerInFixedStep(VK_J)) {
		//実際の出力処理はStageData側に委譲する
		stageData.ExportDebugJson();
	}
#endif // _DEBUG

#ifdef _DEBUG
	//F6キー：動作確認用のキャラクター切り替え（CAESIUS⇄NOIR）
	//【AL-3】Cはスライドに割り当てたので、C → F6 に移した
	//【AL-1 Act17】文字入力中は読まない
	if (!isKeyboardBlockedByUI && RootGameData::input.GetKeyTriggerInFixedStep(VK_F6)) {
		stageData.DebugSwitchCharacter(); //【AL-6 13A1】位置・レイヤー・ゲージを保つ形に置き換えた
	}

	//【骨アニメ-1】F4：骨で描く／今まで通り を切り替える（骨組みの書き出しがある子だけ変わる）
	if (!isKeyboardBlockedByUI && RootGameData::input.GetKeyTriggerInFixedStep(VK_F4)) {
		PlayableCharacter::s_drawWithBones = !PlayableCharacter::s_drawWithBones;
		ConsoleLogger::LogF("[Bone] draw with bones: {}", PlayableCharacter::s_drawWithBones ? "ON" : "OFF");
	}
#endif


}

void sceneMainGame::FixedUpdate(float dt) {

	//【第21週-M6 掛け合い②】止めて会話の間は、会話だけを進める（ステージ・掛け合い・カメラ・クリアの待ち時間は止まったまま）
	if (m_stageTalk.IsActive()) {
		m_stageTalk.FixedUpdate(dt);
		return;
	}

	//【サウンドの仕組み】音のフェード・鳴り終わった効果音の片付け（止めて会話の間は、会話の側が進めるので、ここは会話でない時だけ＝二重に進めない）
	SoundBank::Get().Update(dt);

	//【AL-1 Act17】一時停止と1フレーム送りの判断（仕様書 図AL1-7）
	//一時停止中でなければ今まで通り進める。一時停止中は、1F送りの要求がある時だけ1回進める
	//要求は「印」を立てるだけにして、ここで1回だけ消費する
	//（1描画フレームに固定更新が0回でも2回以上でも、ちょうど1回になる）
	bool shouldRunStage = !m_isPaused;
	if (m_isPaused && m_isStepRequested) {
		m_isStepRequested = false;
		shouldRunStage = true;
	}

	//一時停止中でない時に残っていた1F送りの要求は消す（再開後に勝手に使われないように）
	if (!m_isPaused) {
		m_isStepRequested = false;
	}

	//プレイヤー物理更新・弾更新・当たり判定チェック一式は、StageData側に委譲する
	//一時停止中は丸ごと呼ばない（描画・窓・クリア判定はそのまま）
	//【第16週-M2】カメラのXYの追従も止まる（下の FollowTo() は、ステージを進めたステップだけ呼ぶ）
	//【AL-3】詳細ガイド（F2）を表示している間も呼ばない（ガイドを読んでいる間にゲームが進まないように）
	//【第16週-M2】判定結果は、下のカメラの追従でも使い回すのでローカル変数に入れる
	const bool didRunStage = shouldRunStage && !isShowGuideOverlay;

	//【第21週-M6】掛け合い：今の様子を渡して進める（一時停止中・詳細ガイド表示中は止める。全体ストップ中は進める＝必殺技の一言が止まらない）
	//ステージの値は読むだけ（StageData の処理には触らない）
	if (!m_isPaused && !isShowGuideOverlay) {
		//【ステージ目標の表示】帯の時計も同じ条件で進める
		//★このブロックの先頭に置く★（下の「止めて会話が始まったら return」より前に置かないと、そのステップだけ時計が進まない）
		//【目指す場所の案内】今の様子に「操作キーを押しているか」を足して渡す（放置ヒント・矢印の向きもここで進む）
		StageObjectiveDisplay::View objectiveView = MakeObjectiveView();
		objectiveView.hasGameInput = HasAnyGameInput();
		m_objective.Update(dt, objectiveView);

		const int maxHP = stageData.GetPlayerMaxHP();
		const Vector3 playerPos = stageData.GetPlayerVisualPos();
		StageBarkSystem::StageBarkView view;
		view.playerKey = GetCharaKeyName(stageData.GetPlayerCharaID());
		view.hpRatio = (maxHP > 0) ? static_cast<float>(stageData.GetPlayerHP()) / static_cast<float>(maxHP) : 1.0f;
		view.isOugiActive = stageData.IsFlatCameraRequested();
		view.isCleared = stageData.IsCleared();
		view.playerCellX = playerPos.x;
		view.playerCellY = playerPos.y;
		view.playerDrawZ = stageData.GetPlayerDrawZ();
		//【掛け合い③】会話の印に触れたかを見る値（ゴールの判定と同じ、判定上の位置・大きさ・スロット）
		const Vector3 hitPos = stageData.GetPlayerHitPos();
		const Vector3 hitSize = stageData.GetPlayerHitSize();
		view.talkMarkers = &stageData.GetStageSettings().talkMarkers;
		view.hitX = hitPos.x;
		view.hitY = hitPos.y;
		view.hitSizeX = hitSize.x;
		view.hitSizeY = hitSize.y;
		view.layerID = stageData.GetPlayerLayerID();
		view.depthID = stageData.GetPlayerDepthID();
		m_bark.Update(dt, view);

		//【掛け合い②】出来事に「止めて会話」が置いてあれば始める。始まったら、このステップからステージを止める
		std::string stageTalkName;
		if (m_bark.TakeStageTalkRequest(stageTalkName) && m_stageTalk.Start(stageTalkName)) {
			m_bark.ClearShown(); //流れていた掛け合いは消す（会話の上に残らないように）
			return;
		}
	}

	if (didRunStage) {
		stageData.FixedUpdate(dt);

		//【第15週-M0】クリアが成立した瞬間（1回だけ。図SG-21）
		//★テストプレイでなくても取り出す★（取り出さないと知らせが残り続けるため。本番は下の RESULT への遷移が今まで通り行う）
		const bool hasJustCleared = stageData.ConsumeClearedMoment();
		if (hasJustCleared && RootGameData::gloBool_isTestPlayMode) {
			//テストプレイ：成功トースト「クリア！」を1回だけ
			ToastNotification::ShowSuccess("クリア！");

			//「クリアしたらエディタへ戻る」がオンなら、待ち時間を始める（オフなら遊び続ける＝AL-6の今の動き）
			if (RootGameData::gloBool_returnToEditorOnClear) {
				m_isReturnToEditorPending = true;
				m_returnToEditorTimer = RootGameData::actionTuning.testPlayClearReturnDelay;
				ConsoleLogger::LogF("[sceneMainGame] クリアしたので、{:.2f}秒後にエディタへ戻ります", m_returnToEditorTimer);
			}
		}

		//【St2】ストーリー：クリアした瞬間に「クリア！」を出して、ワンクッションを始める（RESULT には行かない）
		if (hasJustCleared && StoryFlow::IsActive() && !m_isStoryClearPending) {
			ToastNotification::ShowSuccess("クリア！");
			m_isStoryClearPending = true;
			m_storyClearTimer = kStoryClearDelay;
			ConsoleLogger::LogF("[sceneMainGame] ストーリー：クリアしたので、{:.2f}秒後に次へ進みます", m_storyClearTimer);
		}

		//【St2】ワンクッションの待ち時間（エディタへ戻る待ちと同じく、ステージを進める時だけ減らす）
		//★後でオートセーブ（St6）・クリア後の演出をここに挟む★
		if (m_isStoryClearPending) {
			m_storyClearTimer -= dt;
			if (m_storyClearTimer <= 0.0f) {
				m_isStoryClearPending = false;
				StoryFlow::Advance(); //次の段へ
				RootGameData::gloInt_nowSceneID = StoryFlow::GetSceneToGo(); //行き先は StoryFlow が答える（会話／章の終わりならタイトル）
			}
		}

		//【第15週-M0】エディタへ戻るまでの待ち時間（StageData を進めるのと同じ条件の時だけ減らす＝一時停止中・詳細ガイド表示中は止まる）
		if (m_isReturnToEditorPending) {
			m_returnToEditorTimer -= dt;
			if (m_returnToEditorTimer <= 0.0f) {
				ReturnToEditor(); //ボタン・Backspaceと同じ手順で戻る（既に戻っていれば何もしない）
			}
		}
	}

	//カメラ追従だけは、グローバル系の処理なのでここに残す
	//【AL-5 11A2】プレイヤーの見た目上の位置を追う（レイヤー間移動中も、カメラのXYが直線で滑らかに動く）
	//【第16週-M2】即座（SnapTo()）から、遅れて付いてくる追従（FollowTo()）へ変えた
	//ステージを進めた かつ 全体ストップで止まらなかったステップだけ、XYを1回寄せる
	//（一時停止中・詳細ガイド表示中・全体ストップ中は動かない。1F送りではステージと一緒に1回だけ寄る）
	//★必殺技の画面判定（StageData::IsRectOnScreenThisFrame()）は、ここで来る位置を CalcFollowedPos() で予測している★
	if (didRunStage && !stageData.WasGlobalStoppedThisStep()) {
		RootGameData::camera.FollowTo(stageData.GetPlayerVisualPos() * GRID_CELL_SIZE);
	}

	//プレイヤーの位置のログ
	//ConsoleLogger::LogF("[DEBUG] playerPos=({}, {}, {})", playerController.GetPos().x, playerController.GetPos().y, playerController.GetPos().z);

	//ステージクリアを検知したら、RESULTシーンへ遷移する
	//【AL-6】テストプレイ中は遷移しない（敵を全部倒した後も、そのまま動きを確かめられるように）
	//クリアのログは StageData::FixedUpdate() が1回だけ出す。エディタへ戻るのは今まで通り Backspace・ボタンで
	//タイトルからの直接プレイ（本番）は今まで通り RESULT へ
	//【St2】ストーリー中も遷移しない（ワンクッションの後、StoryFlow が次の会話へ切り替える）
	if (stageData.IsCleared() && !RootGameData::gloBool_isTestPlayMode && !StoryFlow::IsActive()) {
		RootGameData::gloInt_nowSceneID = SceneID::RESULT;
	}

}

//【AL-3 10A1】演出の時計：1描画フレームに1回、演出を1フレーム進める
//全体ストップ・局所ストップでは止まらない（FixedUpdate() とは別の時計）。Act17の一時停止中・詳細ガイド表示中は進めない
void sceneMainGame::FrameUpdate(void) {
	//【第16週-M2】調整値をカメラへ渡す。毎フレーム1回、一時停止中も（一時停止中にF8で変えた値も、すぐ効くように）
	ApplyCameraTuning();

	//【第21週-M6 掛け合い②】止めて会話の間も、一時停止と同じく演出の時計を止める
	if (m_isPaused || isShowGuideOverlay || m_stageTalk.IsActive()) {
		//【第16週-M2】一時停止中・詳細ガイド表示中は、見下ろし角度を目標へ即座に合わせる
		//（一時停止中にF8で角度を変えた時、すぐ画面に反映されるように）
		RootGameData::camera.SnapPitchToTarget();
	}
	else {
		stageData.AdvanceEffects();

		//【第16週-M2】見下ろし角度を目標へ1回寄せる（演出の時計なので、全体ストップ中も進む）
		//★このフレームの FixedUpdate()（必殺技の画面判定）は、ここで寄せた後の角度を使う★
		RootGameData::camera.AdvancePitch();
	}
}

//【第16週-M2】ActionTuning のカメラ区画を読み、補正してからカメラへ渡す（仕様書5.1節）
//★ActionTuning の値そのものは書き換えない★（F8の窓・CSVには、書いた値がそのまま残る）
void sceneMainGame::ApplyCameraTuning(void) {
	const ActionTuning& tuning = RootGameData::actionTuning;

	//補正のログを1回だけ出すための印（種類ごと。「今、補正のログを出し済みか」）
	//毎フレーム呼ばれるので、印が無いと補正している間ずっとログが流れ続ける
	//値が正しく戻ったら印を下ろす（CSVを直して読み直した後に、また別の不正値を入れた時にもログが出るように）
	//C++の補足：関数の中の static 変数は、関数を抜けても値が残り、最初の1回だけ初期化される
	static bool hasLoggedPitchNegative = false;  //見下ろし角度：負・nan
	static bool hasLoggedPitchOverMax = false;   //見下ろし角度：上限超え
	static bool hasLoggedPitchHalfLife = false;  //角度の半減期
	static bool hasLoggedFollowHalfLife = false; //追従の半減期（横・縦）
	static bool hasLoggedMaxLag = false;         //最大の遅れ（横・縦）
	static bool hasLoggedShakeScale = false;     //【第16週-M3】揺れの倍率
	static bool hasLoggedShakeMax = false;       //【第16週-M3】揺れの上限

	//ログを出すべきかを返す（補正した かつ まだ出していない時だけ true）。補正していなければ印を下ろす
	auto shouldLog = [](bool isCorrected, bool& hasLogged) {
		if (!isCorrected) {
			hasLogged = false;
			return false;
		}
		if (hasLogged) {
			return false;
		}
		hasLogged = true;
		return true;
		};

	//負・nan を0にする共通の処理（半減期3つ・最大の遅れ2つ）
	//★判定は必ず !(値 >= 0.0f) の形で書く★（nan はどんな比較も false なので、値 < 0.0f だとすり抜ける）
	//戻り値：補正した値。補正したら isCorrected を true にする（false には戻さない＝横・縦の2つをまとめて見られる）
	auto clampNonNegative = [](float value, bool& isCorrected) {
		if (!(value >= 0.0f)) {
			isCorrected = true;
			return 0.0f;
		}
		return value;
		};

	//----- 見下ろし角度：負・nan は0、上限を超えたら上限に -----
	bool isPitchNegative = false;
	float pitchDegree = clampNonNegative(tuning.cameraDefaultPitchDegree, isPitchNegative);
	const bool isPitchOverMax = (pitchDegree > CAMERA_PITCH_MAX_DEGREE);
	if (isPitchOverMax) {
		pitchDegree = CAMERA_PITCH_MAX_DEGREE;
	}
	if (shouldLog(isPitchNegative, hasLoggedPitchNegative)) {
		ConsoleLogger::LogF("[sceneMainGame] カメラの見下ろし角度が負・nan のため0として扱います（{}）", tuning.cameraDefaultPitchDegree);
	}
	if (shouldLog(isPitchOverMax, hasLoggedPitchOverMax)) {
		ConsoleLogger::LogF("[sceneMainGame] カメラの見下ろし角度が上限を超えたため{}度として扱います（{}）", CAMERA_PITCH_MAX_DEGREE, tuning.cameraDefaultPitchDegree);
	}

	//----- 角度の半減期 -----
	bool isPitchHalfLifeCorrected = false;
	const float pitchHalfLifeFrames = clampNonNegative(tuning.cameraPitchHalfLifeFrames, isPitchHalfLifeCorrected);
	if (shouldLog(isPitchHalfLifeCorrected, hasLoggedPitchHalfLife)) {
		ConsoleLogger::LogF("[sceneMainGame] カメラの角度の半減期が負・nan のため0として扱います（{}）", tuning.cameraPitchHalfLifeFrames);
	}

	//----- 追従の半減期（横・縦） -----
	bool isFollowHalfLifeCorrected = false;
	const float followHalfLifeFramesX = clampNonNegative(tuning.cameraFollowHalfLifeFramesX, isFollowHalfLifeCorrected);
	const float followHalfLifeFramesY = clampNonNegative(tuning.cameraFollowHalfLifeFramesY, isFollowHalfLifeCorrected);
	if (shouldLog(isFollowHalfLifeCorrected, hasLoggedFollowHalfLife)) {
		ConsoleLogger::LogF("[sceneMainGame] カメラの追従の半減期が負・nan のため0として扱います（横{} 縦{}）",
			tuning.cameraFollowHalfLifeFramesX, tuning.cameraFollowHalfLifeFramesY);
	}

	//----- 最大の遅れ（横・縦） -----
	bool isMaxLagCorrected = false;
	const float followMaxLagCellsX = clampNonNegative(tuning.cameraFollowMaxLagCellsX, isMaxLagCorrected);
	const float followMaxLagCellsY = clampNonNegative(tuning.cameraFollowMaxLagCellsY, isMaxLagCorrected);
	if (shouldLog(isMaxLagCorrected, hasLoggedMaxLag)) {
		ConsoleLogger::LogF("[sceneMainGame] カメラの最大の遅れが負・nan のため0として扱います（横{} 縦{}）",
			tuning.cameraFollowMaxLagCellsX, tuning.cameraFollowMaxLagCellsY);
	}

	//----- 【第16週-M3】画面の揺れの倍率：負・nan は0、制限を超えたら制限に -----
	bool isShakeScaleCorrected = false;
	float shakeScale = clampNonNegative(tuning.cameraShakeScale, isShakeScaleCorrected);
	if (shakeScale > CAMERA_SHAKE_SCALE_LIMIT) {
		shakeScale = CAMERA_SHAKE_SCALE_LIMIT;
		isShakeScaleCorrected = true;
	}
	if (shouldLog(isShakeScaleCorrected, hasLoggedShakeScale)) {
		ConsoleLogger::LogF("[sceneMainGame] 画面の揺れの倍率が範囲外・nan のため {} として扱います（元の値 {}）", shakeScale, tuning.cameraShakeScale);
	}

	//----- 【第16週-M3】画面の揺れの上限：負・nan は0、制限を超えたら制限に -----
	bool isShakeMaxCorrected = false;
	float shakeMaxCells = clampNonNegative(tuning.cameraShakeMaxCells, isShakeMaxCorrected);
	if (shakeMaxCells > CAMERA_SHAKE_MAX_CELLS_LIMIT) {
		shakeMaxCells = CAMERA_SHAKE_MAX_CELLS_LIMIT;
		isShakeMaxCorrected = true;
	}
	if (shouldLog(isShakeMaxCorrected, hasLoggedShakeMax)) {
		ConsoleLogger::LogF("[sceneMainGame] 画面の揺れの上限が範囲外・nan のため {} マスとして扱います（元の値 {}）", shakeMaxCells, tuning.cameraShakeMaxCells);
	}

	//----- カメラへ渡す（最大の遅れはマス→ピクセルに直す） -----
	//C++20の補足：{ .名前 = 値 } は指示付き初期化子。どの値をどのメンバに入れたかが読んで分かる
	const CameraTuningValues values{
		.defaultPitchDegree = pitchDegree,
		.pitchHalfLifeFrames = pitchHalfLifeFrames,
		.followHalfLifeFramesX = followHalfLifeFramesX,
		.followHalfLifeFramesY = followHalfLifeFramesY,
		.followMaxLagPixelsX = followMaxLagCellsX * GRID_CELL_SIZE,
		.followMaxLagPixelsY = followMaxLagCellsY * GRID_CELL_SIZE,
		.useBillboardForStanding = tuning.useBillboardForStanding,
		.shakeScale = shakeScale,                         //【第16週-M3】（指示付き初期化子はメンバを書いた順に並べる）
		.shakeMaxPixels = shakeMaxCells * GRID_CELL_SIZE, //【第16週-M3】上限はマス→ピクセルに直す（最大の遅れと同じ作法）
	};
	RootGameData::camera.ApplyTuning(values);
}

#include "../../../headerFolder/System/StageJsonConverter.h"
void sceneMainGame::Draw(void) {

	//【第13週-M2 Step9】フェーズ①〜③は StageData::Draw() の中で完結させた
	//プレイヤーの描画（旧 PlayerDraw()）も StageData::Draw() の中へ移動したため、
	//ここでの投影モード設定は不要になった

	//【第16週-M3】画面の揺れをカメラへ渡す（ワールドを描く直前に1回。当たったフレームから揺れる＝印と同じフレーム）
	//・一時停止中・詳細ガイド表示中は0として描く（演出は消さず、解除したら続きから揺れる）
	//　★判定は FrameUpdate() で演出の時計を止めている所と同じ式★（「演出の時計が止まっている間は0」を式の一致で保証する）
	//・マス→ピクセルに直すのはここ（渡す側。最大の遅れと同じ作法）。上限・倍率はカメラ側で掛ける
	if (m_isPaused || isShowGuideOverlay || m_stageTalk.IsActive()) { //【第21週-M6】止めて会話の間も揺らさない
		RootGameData::camera.SetShakeOffset(MakeFloat2(0.0f, 0.0f));
	}
	else {
		const Vector2 shakeCells = stageData.CalcCameraShakeOffsetCells();
		RootGameData::camera.SetShakeOffset(MakeFloat2(shakeCells.x * GRID_CELL_SIZE, shakeCells.y * GRID_CELL_SIZE));
	}

	stageData.Draw();

	//【フェーズ④】UI ── 正射影＋深度なし
	//★UIは「ワールドの中の物体」ではなく「画面に貼り付いた絵」★
	//透視投影で描くと、画面中央から外れた位置ほどパースで傾き、
	//カメラが動くと一緒に動いてしまう
	Renderer::SetProjectionMode(Projection_Ortho2D);
	Renderer::SetDepthMode(DepthMode_None);

	//【AL-6 13A2】必殺技の1枚絵（パスが空なら仮の帯）。画面に貼り付く絵なので、正射影のここで描く（歪まず、カメラと一緒に動かない）
	stageData.DrawScreenOverlay();

	//【第21週-M6 掛け合い②】止めて会話の間は、HUD・掛け合いの代わりに会話を描く（暗くした板・立ち絵・画面の案内。文字は g_UiSystem）
	if (m_stageTalk.IsActive()) {
		m_stageTalk.Draw();
	}
	else {
		//【ステージ目標の表示】開始時の帯・上の小表示（旧 右上の「Rest Enemy」はここにまとめた）
		//テストプレイ・本番プレイを問わず描く。詳細ガイド（F2）の表示中は描かない（止めて会話の間は、この else に来ない）
		if (!isShowGuideOverlay) {
			//今の様子を詰めて渡す（表示役は StageData を知らない）
			//【目指す場所の案内】詰める所は MakeObjectiveView() の1か所にまとめた（FixedUpdate と同じ物を使う）
			m_objective.Draw(MakeObjectiveView());
		}

		//操作説明・プレイヤーHPも、テストプレイ・本番プレイ問わず常に描画する
		OperationHelpDraw();
		PlayerHPDraw();
		SmashCooldownDraw(); //【AL-3 10A1】HPバーの下にスマッシュのクールダウン
		SlideCooldownDraw(); //【AL-5 11A2】スマッシュの下にスライドのクールダウン
		OugiGaugeDraw();     //【AL-6 13A1】スライドの下に必殺技のゲージ

		//テストプレイ中のUIも、ここに残す
		EditorReturnButtonDraw();

		//【第21週-M6】掛け合い（右上の窓・頭の上の吹き出し）。ImGui の一番手前の絵に描く
		m_bark.Draw();
	}

#ifdef _DEBUG
	//【AL-1 Act17】パラメータ調整の窓（UIのフェーズの最後に描く。開発ビルドのみ）
	//窓に渡す情報を詰める（窓は StageData を知らないので、ここで橋渡しする）
	PlayerAttackDebugInfo attackInfo = stageData.GetPlayerAttackDebugInfo();
	TuningWindowContext context;
	context.currentCharaIndex = attackInfo.charaIndex;
	context.isPaused = m_isPaused;
	context.isAttacking = attackInfo.isAttacking;
	context.currentStepIndex = attackInfo.stepIndex;
	context.currentStepFrameCount = attackInfo.stepFrameCount;
	context.executingKind = attackInfo.executingKind;                                 //【AL-3 10A1】今のアクションの種類
	context.smashCooldownRemainingSeconds = attackInfo.smashCooldownRemainingSeconds; //【AL-3 10A1】クールダウンの残り
	context.isPostHitInvincible = attackInfo.isPostHitInvincible;                     //【AL-5 11A2】被弾後の無敵中か
	context.isActionInvincible = attackInfo.isActionInvincible;                       //【AL-5 11A2】アクション中の無敵か
	context.chaseTravelFrames = attackInfo.chaseTravelFrames;                         //【AL-5 11A1】実行中のチェイスの移動フレーム数
	context.hasChaseCandidate = attackInfo.hasChaseCandidate;                         //【AL-5 11A1】今チェイスを出せて候補がいるか

	//窓を描き、要求を受け取る
	TuningWindowRequests requests = m_tuningWindow.Draw(context);

	//【骨アニメ-3a】骨アニメのエディタ（プレイヤーの骨組み・動きを渡す。一時停止中は画面の骨をクリックで選べる）
	m_boneEditor.Draw(stageData.GetBoneEditTarget(), m_isPaused);

	//【骨アニメ 詳細シーン】「アニメーション設定：詳細」が押されたら、今の子で専用シーンへ（戻り先はこのステージ。保存は窓が済ませている）
	if (m_boneEditor.ConsumeDetailRequest()) {
		sceneBoneAnim::RequestOpen(attackInfo.charaIndex, MAIN_GAME);
		RootGameData::gloInt_nowSceneID = BONE_ANIM;
	}

	//要求はメンバ・StageDataに記録するだけにする（ここでゲームの状態を直接進めない）
	if (requests.togglePause) {
		m_isPaused = !m_isPaused;
	}
	if (requests.stepOneFrame) {
		m_isStepRequested = true;
	}
	if (requests.executeStep >= 0) {
		stageData.RequestDebugAttackStep(requests.executeStep);
	}
	//【AL-3】開発用：全体ストップ（要求を入れるだけ。次の固定更新の最初から効く）
	if (requests.globalStopFrames > 0) {
		stageData.RequestGlobalStop(requests.globalStopFrames);
	}
	//【AL-3 10A3】開発用：一番近い敵を飛ばす（要求を入れるだけ。次の固定更新の弾の更新の後で飛ぶ）
	if (requests.debugLaunchDirection != 0) {
		stageData.RequestDebugLaunch(requests.debugLaunchDirection);
	}
	//【AL-3 10A1】P2：演出をプレイヤーの位置で再生する（演出は描画側の物なので、ここでそのまま呼んでよい）
	if (requests.playEffectID != 0) {
		stageData.PlayEffectAtPlayer(requests.playEffectID);
	}
	//【AL-3 10A1】P3：スマッシュを実行（要求の印を立てるだけ。次の固定更新の攻撃入力の所で消費）
	if (requests.executeSmash) {
		stageData.RequestDebugSmash();
	}
	//【AL-3 10A1】開発用：スマッシュのクールダウンを0にする
	if (requests.resetSmashCooldown) {
		stageData.DebugResetSmashCooldown();
	}
	//【AL-6 13A1】開発用：必殺技のゲージを満タンにする（ゲージの値を変えるだけなので、ここでそのまま呼んでよい）
	if (requests.fillOugiGauge) {
		stageData.DebugFillOugiGauge();
	}

	//P4：表示する段を毎フレーム渡す（チェックが外れていれば -1）
	//※stageData.Draw() は窓より先に呼ばれているので、今フレームの要求は次のフレームの描画に効く（1フレーム遅れ。見た目には分からない）
	stageData.SetDebugPreviewStep(requests.previewStep);
	stageData.SetDebugPreviewSmash(requests.previewSmash); //【AL-3 10A1】P4：スマッシュの判定
	stageData.SetDebugPreviewChase(requests.previewChase); //【AL-5 11A1】P4：チェイスの判定
	//【AL-5 11A1】P3：チェイスを実行（要求の印を立てるだけ。次の固定更新の攻撃入力の所で消費。候補がいる時だけ始まる）
	if (requests.executeChase) {
		stageData.RequestDebugChase();
	}
	//【AL-7 A2】アニメーションファイルを読み直したので、プレイヤーのシートも読み直す（シートのパス・分割数が変わっていても効くように）
	//※このフレームのプレイヤーは描き終わっているので、次のフレームから新しいシートで描かれる
	if (requests.reloadAnimationSheets) {
		stageData.ReloadPlayerAnimationSheets();
	}
#endif

	//【AL-3】詳細ガイド（F2）は一番最後に描く（画面全体を覆うので、他の窓より手前に出す）
	GuideOverlayDraw();

}

void sceneMainGame::Uninit(void) {
	//ボタンオブジェクトの後始末
	Obj_BackToEditorButton.Uninit();

	//ステージの実データ側の解放は、StageDataに委譲する
	stageData.Uninit();

	//【AL-7 A2】パラメータ調整の窓が読んだプレビュー再生の画像を後始末する（次に窓で見る時に読み直す）
	//（リリースビルドでは窓を使わないので空のまま。呼んでも何もしない）
	m_tuningWindow.ReleasePreviewTextures();

	//【骨アニメ-3a】骨アニメのエディタを閉じ、プレビューを止める（他のシーンでプレイヤーを骨描きしたままにしない）
	m_boneEditor.Close();

	//【第21週-M6 掛け合い②】止めて会話を閉じる（何度呼んでもよい）
	m_stageTalk.End();
}

//シーン切り替え時
void sceneMainGame::SceneTrans(void) {

	//【AL-1 Act17】インゲームに入る時は、一時停止・1F送りの要求を必ず解除する
	//（一時停止中にエディタへ戻り、もう一度テストプレイしても止まっていない状態で始まるように）
	//※やり直し（RestartStage）では解除しない（やり直しの瞬間を止めて見られるように）
	m_isPaused = false;
	m_isStepRequested = false;

	//【第15週-M0】エディタへ戻る待ち時間も、必ず止めた状態から始める
	m_isReturnToEditorPending = false;
	m_returnToEditorTimer = 0.0f;

	//【St2】ストーリーのワンクッションも、入るたびに下ろす
	m_isStoryClearPending = false;
	m_storyClearTimer = 0.0f;

	//【第21週-M6】掛け合いも入るたびに初めに戻す（台詞はここから読み直す＝Debug で JSON を直して入り直すと反映される）
	m_bark.Reset();
	m_stageTalk.End(); //【掛け合い②】止めて会話も、必ず閉じた状態から

	//【ステージ目標の表示】入るたびに帯を最初から出す（Init() は起動時の1回だけなので、ここで呼ぶ。復活では呼ばない）
	m_objective.Reset();

	//【AL-3】覚えている押した瞬間を消し、「前の値」を今の値に合わせる（前のシーンで押した分を持ち込まない）
	RootGameData::input.ResetKeyIDEdges();

	//【AL-3】詳細ガイドは閉じた状態で始める（開いたまま出ていたら、操作説明の表示状態を元に戻す）
	if (isShowGuideOverlay) {
		isShowHelpUI = savedHelpUIState;
	}
	isShowGuideOverlay = false;
	m_guidePageIndex = 0;

	//場合によっては大きさが変わってくるので、統一しておく
	for (int i = 0; i < Character::CharactersID::RandomCharaID; i++) {
		RootGameData::charaData[i].SetPos(MakeFloat3(450, -250, 0));
		//RootGameData::charaData[i].SetSize(MakeFloat3(256, 256 * 2, 0));
		RootGameData::charaData[i].SetDirection(false);
	}

	//StageData自身のロード処理を呼び、成否だけを受け取る
	//テストプレイ経由ならTESTPLAY_SAVE_PATH、タイトルからの直接プレイならMAIN_SAVE_PATHを読み込む
	//（gloBool_isTestPlayModeは、sceneEditor.cppのテストプレイ開始時にのみtrueになる既存フラグをそのまま利用する）
	//【St2】ストーリー中は、今の段のステージを読む（テストプレイ・直接プレイは今まで通り）
	std::string stagePath = RootGameData::gloBool_isTestPlayMode ? TESTPLAY_SAVE_PATH : MAIN_SAVE_PATH;
	if (!RootGameData::gloBool_isTestPlayMode && StoryFlow::IsActive()) {
		const StoryFlow::Step* step = StoryFlow::GetCurrentStep();
		if (step != nullptr && step->type == StoryFlow::StepType::Stage) {
			stagePath = step->stagePath;
		}

		//【第18週-M4 キャラ選択】選んだ子（1人だけの時は自動で決まった子）で始める。ロードの前に渡す（ロードの中でプレイヤーを作るため）
		const int chosen = StoryFlow::GetChosenChara();
		if (0 <= chosen && chosen < static_cast<int>(Character::RandomCharaID)) {
			stageData.SetPlayerCharaID(static_cast<Character::CharactersID>(chosen));
		}
	}
	bool loadSuccess = stageData.Load(stagePath);

	//【St2】ストーリーのステージが読めなかった時は、ストーリーをやめる（下の失敗時の処理でタイトル／エディタへ戻る）
	if (!loadSuccess && StoryFlow::IsActive()) {
		ConsoleLogger::LogF("[sceneMainGame] ストーリーのステージを読めませんでした: {}", stagePath);
		StoryFlow::Abort();
	}


	//読み込みに成功した場合のみ、サイズ・背景設定を反映する
	if (loadSuccess) {
		//カメラへの反映はグローバル系の処理なので、StageDataではなくここで行う
		//【第16週-M2】インゲーム開始のカメラの順番（図16-20）
		//　① SetStageSize() → ② SetClampMargin() → ③ ApplyCameraTuning() → ④ stageData.SnapCameraToPlayer()
		//★クランプの範囲（①②）を全部決めてから、プレイヤーへ合わせる（④）★
		//（今までは②より前に SnapTo() していたため、マージン0でクランプされ、
		//　起動して最初の入場で、次のフレームにカメラが跳ぶずれがあった）
		RootGameData::camera.SetStageSize(stageData.GetStageWidth(), stageData.GetStageHeight());

		//【第13週-M3】透視投影用のクランプマージンを設定する
		//
		//手前のレイヤーがどれだけ画面外へはみ出すかを計算して、
		//そのぶんカメラが余分に動けるようにする。
		//
		//　はみ出す量 ＝ (画面の半分) × (1 − 手前レイヤーの距離比)
		//
		//最も手前になりうるのは、プレイヤーが Layer_Back の最奥にいるとき、
		//Layer_Front の最前列を見る場合（14スロット差）。
		//ただしそこまで極端なケースに合わせると常時マージンが大きくなりすぎるため、
		//「1レイヤー分＋α」を想定した7スロット差を基準にする
		{
			//【第13週-M3】透視投影用のクランプマージンを設定する
			//
			//　はみ出す量 ＝ (画面の半分) × (1 − 手前レイヤーの距離比)
			//
			//何スロット手前まで画面に収めたいかは、
			//CLAMP_MARGIN_SLOT_COUNT で調整する
			const float cameraDistance = CAMERA_LAYER_DISTANCE;
			const float nearestSlotOffset = GRID_CELL_SIZE * CLAMP_MARGIN_SLOT_COUNT;

			//カメラより手前に来る場合は、距離比の計算が破綻するのでガード
			float nearDistance = cameraDistance - nearestSlotOffset;
			if (nearDistance < 1.0f) nearDistance = 1.0f;

			const float distanceRatio = nearDistance / cameraDistance;

			const float marginX = (SCREEN_WIDTH * 0.5f) * (1.0f - distanceRatio);
			const float marginY = (SCREEN_HEIGHT * 0.5f) * (1.0f - distanceRatio);

			RootGameData::camera.SetClampMargin(marginX, marginY);
		}

		//【第16週-M2】③ 調整値をカメラへ渡す（④で角度・追従の設定を使うので、その前に。最初の描画より前に持たせる）
		ApplyCameraTuning();

		//【第16週-M2】④ カメラをプレイヤーへ即座に合わせる（XY＝見た目上の位置、Z＝プレイヤーのレイヤー）
		//今まで書いていた SnapTo() と SetLayerZ() は、この中で同じことをする
		//【第13週-M2】から引き継いだ注意：
		//★この処理が無いと、カメラZが 0 のままインゲームが始まる★
		//★if (loadSuccess) ブロックの中、SetClampMargin() と ApplyCameraTuning() の後に置くこと★
		//else 側には早期 return があるため、その後ろに置くと
		//ロード失敗時に設定されなくなる（実際には他シーンへ飛ぶので不要だが、
		//位置を間違えると正常系でも設定されなくなる可能性がある）
		stageData.SnapCameraToPlayer();

		//【第15週-M0】ステージに入った直後の注意（スタート・ゴールの未配置、条件の不一致、読み捨てたマーカー等）
		ShowStageStartNotices();

	}
	else {
		//失敗した場合も、原因調査しやすいようにログを出しておく
		ConsoleLogger::LogF("[sceneMainGame] テストプレイ用データのロードに失敗しました。");

		//ロードに失敗した状態のままインゲームに留まらせると、
		//地形データ・プレイヤーが未初期化の中途半端な状態になってしまうため、
		//安全にエディタへ強制送還する（第5週-M4 d観点：ロード失敗系の異常系対応）
		//モーダルなMessageBoxWは処理を止めてしまうため、第8週-M3でトースト通知に置き換えた
		//（遷移先の画面で自動的にトーストが表示される。sceneManager::Draw()側で常時描画しているため、
		//　このシーンから離れた後でも問題なく表示される）
		ToastNotification::ShowFailure("テストプレイ用データの読み込みに失敗しました");

		//シーンをエディタに切り替える
		//oldSceneIDはここではEDITORのままでは？
		//ならMAINGAMEにしておくべきだよな？
		//というか別値なら変えても問題ないんだよね
		//　SceneTrans_After()（第5週-M3のメモリリセット）や
		//　sceneEditor::SceneTrans()（カメラ・Undo・UI復元）を呼び出すため
		RootGameData::gloInt_oldSceneID = SceneID::MAIN_GAME;
#ifdef _DEBUG
		//デバッグ時は、原因調査のためエディタへ送る（従来通り）
		RootGameData::gloInt_nowSceneID = SceneID::EDITOR;
#else
		//Release時はエディタへの経路を残さないため、タイトルへ戻す
		RootGameData::gloInt_nowSceneID = SceneID::TITLE;
#endif

		//この関数の残り（カメラへのステージサイズ反映・oldSceneID同期）を
		//実行させないよう、ここで処理を打ち切る
		return;

	}

	//インゲームではWASD自由操作・ドラッグ操作は行わないため、明示的に許可を切っておく
	RootGameData::camera.SetScroll(false);
	RootGameData::camera.SetDragScroll(false);

	//今のページを変更しておかなければ、ボタンが機能しない

	//これが最後に必須となる
	RootGameData::gloInt_oldSceneID = RootGameData::gloInt_nowSceneID;
}

//このシーンから変えるとき、これを実行する必要アリ
void sceneMainGame::SceneTrans_After() {

	//相手がエディターじゃないならカメラの位置等を変えておく
	if (RootGameData::gloInt_nowSceneID != SceneID::EDITOR) {
		RootGameData::gloBool_isTestPlayMode = false;

		// エディタ退出時にカメラを原点にリセット（他シーンへの影響を防ぐ）
		RootGameData::camera.Reset();
	}

	//【第13週-M2】カメラZだけは、戻り先に関係なく必ず 0 に戻す
	//★if の外側に置くこと★
	//上の if は「テストプレイからエディタへ戻った際、カメラのXY位置を
	//プレイヤーの最終位置に保つ」という意図的な仕様（追記メモ315〜322行）。
	//そのためエディタへ戻る場合は Reset() が呼ばれず、カメラZも保持されてしまう。
	//カメラZが残ったままエディタに入ると、正射影で描くエディタの全描画が
	//Z範囲から外れて画面が真っ黒になる。
	//（cls_Object::Draw() 側で「正射影モードならカメラZを適用しない」という
	//　対処も入れるが、片方だけでも成立するよう二重に守る）
	//.XY位置は従来通り保持されるため、既存の仕様は壊れない
	RootGameData::camera.SetLayerZ(0.0f);

	//【第5週-M3】プレイ中断時のメモリ完全リセット処理は、StageData側に委譲する
	stageData.Reset();

	//【第21週-M6 掛け合い②】止めて会話の途中で出る時（T でタイトルへ等）：会話の窓を閉じ、借りたキャラの見た目を戻す
	//会話で BGM を鳴らしていたら止める（出た先のシーンは SoundBank の Update() を呼ばないので、フェードせずにすぐ）
	if (m_stageTalk.IsActive()) {
		m_stageTalk.End();
		SoundBank::Get().StopBgm(0.0f);
	}

}

//【第13週-M2 Step9】sceneMainGame::PlayerDraw() を廃止した
//この関数は stageData.DrawPlayer() を呼ぶだけのものであり、
//StageData::Draw() の中でフェーズ③の先頭として呼ぶよう移動したため不要になった。
//結果として sceneMainGame::Draw() が
//「ワールド描画1回 ＋ UI描画4回」というきれいな形になり、
//投影モードの切り替えも1箇所で済むようになった
//void sceneMainGame::PlayerDraw(void) { ... }   ← 削除

void sceneMainGame::EditorReturnButtonDraw(void) {

	//テストプレイ中のみ、エディタへ戻るボタンを表示する
	if (!RootGameData::gloBool_isTestPlayMode)
		return;

	//ボタン矩形の中心座標・サイズを求める
	float centerX = (BackToEditorButtonPos.start.x + BackToEditorButtonPos.end.x) * 0.5f;
	float centerY = (BackToEditorButtonPos.start.y + BackToEditorButtonPos.end.y) * 0.5f;
	float width = BackToEditorButtonPos.end.x - BackToEditorButtonPos.start.x;
	float height = BackToEditorButtonPos.end.y - BackToEditorButtonPos.start.y;

	//画面左上原点から、画面中心原点の座標系へ変換する（sceneEditorのUIAreaDraw()と同じ変換式）
	float worldX = centerX - (SCREEN_WIDTH * 0.5f);
	float worldY = (SCREEN_HEIGHT * 0.5f) - centerY;

	//カメラのオフセット分を打ち消して、常に画面に固定表示されるようにする
	Vector3 camPos = RootGameData::camera.GetPos();
	worldX += camPos.x;
	worldY += camPos.y;

	//位置・サイズをセットして描画
	Obj_BackToEditorButton.SetPos(MakeFloat3(worldX, worldY, 0.0f));
	Obj_BackToEditorButton.SetSize(MakeFloat3(width, height, 0.0f));
	Obj_BackToEditorButton.Draw();
}

//【目指す場所の案内】ステージ目標の表示役に渡す「今の様子」を詰める（ステージの値は読むだけ）
StageObjectiveDisplay::View sceneMainGame::MakeObjectiveView(void) const {
	//C++20の補足：指示付き初期化子。どのメンバに何を入れたかが名前で読める（宣言順どおりに並べる）
	//書かなかった hasGameInput は、View に書いた初期値（false）のまま
	return StageObjectiveDisplay::View{
		.clearCondition = stageData.GetStageSettings().clearCondition,
		.aliveEnemyCount = stageData.GetAliveEnemyCount(),
		.isCleared = stageData.IsCleared(),
		.target = stageData.FindObjectiveTarget(),
		.playerPos = stageData.GetPlayerVisualPos(),
		.playerLayerID = stageData.GetPlayerLayerID(),
	};
}

//【目指す場所の案内】ゲームの操作キーを1つでも押しているか
//・押している間（Press）で見る（押した瞬間だけだと、押しっぱなしで歩いている間も放置と数えてしまう）
//・番兵の LastKeyID まで回すので、操作キーが増えても自動で数に入る（ピラー④）
bool sceneMainGame::HasAnyGameInput(void) const {
	for (int i = 0; i < LastKeyID; ++i) {
		if (RootGameData::input.GetInputPress(static_cast<KeyID>(i))) return true;
	}
	return false;
}

void sceneMainGame::OperationHelpDraw(void) const {

	//非表示設定なら何もしない
	if (!isShowHelpUI)
		return;

	//ウィンドウの移動・リサイズ・タイトルバー・折りたたみを禁止する
	//【AL-1 Act17】ImGuiWindowFlags_NoInputs を足した（マウスを素通しにする。見た目は変わらない）
	ImGuiWindowFlags flags = ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize
		| ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoInputs;

	//表示位置は画面左下に固定する（sceneEditorのHelpUIDraw()と同じ作法）
	ImVec2 windowPivot(0.0f, 1.0f);
	ImVec2 windowPos(10.0f, static_cast<float>(SCREEN_HEIGHT) - 10.0f);
	ImGui::SetNextWindowPos(windowPos, ImGuiCond_Always, windowPivot);

	//ウィンドウ開始
	//sceneEditor側の"OperationHelp"と名前が重複しており、ImGuiが同一ウィンドウとして
	//サイズ情報を共有してしまう不具合があったため、シーン固有の名前に変更する
	ImGui::Begin("OperationHelp_MainGame", nullptr, flags);

	//【AL-3】GameHelpTableの表から描く（「F1にも出す」の行だけを、項目の見出し付きで。エディタのHelpUIDraw()と同じ形）
	//（英字の固定の行をやめ、エディタと同じ日本語の表にした。操作を足す時は表に1行足すだけ）
	//直前に出した行の項目（最初は「まだ何も出していない」ので、どの項目とも違う値のCountにしておく）
	GameHelpCategory lastCategory = GameHelpCategory::Count;

	for (const GameHelpEntry& entry : GetGameHelpTable()) {

		//見えない行（リリースビルドのデバッグ限定の行・テストプレイ以外のテストプレイ限定の行）・F1に出さない行は飛ばす
		if (!IsGameHelpEntryVisible(entry, RootGameData::gloBool_isTestPlayMode) || !entry.showInQuick) {
			continue;
		}

		//直前に出した行と項目が違えば、見出しを色付きの文字で出す（表は項目の順に並んでいる前提）
		if (entry.category != lastCategory) {
			ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.4f, 1.0f), "%s", GetGameHelpCategoryName(entry.category));
			lastCategory = entry.category;
		}

		//行は「キー：短い説明」の形で出す
		//★説明文を1つ目の引数（書式の指定）にしない。書式は固定の"　%s：%s"にして、キーと説明は引数で渡す★
		ImGui::Text("　%s：%s", entry.keyText, entry.shortText);
	}

	//最後に、詳細ガイドへの案内を出す
	ImGui::Separator();
	ImGui::TextUnformatted("F2：全操作の詳細ガイド");

	//ウィンドウ終了
	ImGui::End();
}

void sceneMainGame::GuideOverlayDraw(void) {
	//非表示設定なら何もしない
	if (!isShowGuideOverlay)
		return;

	//【AL-3】エディタの GuideOverlayDraw() と同じ作り（外部画像フォルダのパスの表示だけ無い）

	//ウィンドウ位置を画面左上(0,0)に、サイズを画面全体に固定する
	ImGui::SetNextWindowPos(ImVec2(0.0f, 0.0f), ImGuiCond_Always);
	ImGui::SetNextWindowSize(ImVec2(static_cast<float>(SCREEN_WIDTH), static_cast<float>(SCREEN_HEIGHT)), ImGuiCond_Always);

	//背景色を半透明の黒に上書きする（＝画面暗転を兼ねる）
	ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.0f, 0.0f, 0.0f, 0.85f));

	//このウィンドウを必ず最前面に表示する
	ImGui::SetNextWindowFocus();

	//移動・リサイズ・タイトルバー・折りたたみを禁止する
	ImGuiWindowFlags flags = ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize
		| ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse;

	//ウィンドウ開始（名前は操作説明の"OperationHelp_MainGame"・エディタのガイドと重複しないようにする）
	ImGui::Begin(GUIDE_OVERLAY_WINDOW_NAME, nullptr, flags);

	//このウィンドウ内のフォントを拡大する（Begin()の直後・Text()より前に呼ぶ）
	ImGui::SetWindowFontScale(GUIDE_OVERLAY_FONT_SCALE);

	//1. 見える項目の一覧を作る。選んでいる番号が範囲外なら収める
	const bool isTestPlay = RootGameData::gloBool_isTestPlayMode;
	const std::vector<GameHelpCategory> visibleCategories = BuildVisibleGameHelpCategories(isTestPlay);
	if (visibleCategories.empty()) {
		m_guidePageIndex = 0; //表が空になることは通常無いが、下で[0]を読まないための保険
	}
	else {
		m_guidePageIndex = std::clamp(m_guidePageIndex, 0, static_cast<int>(visibleCategories.size()) - 1);
	}

	//2. 下部に残す高さ（案内1行ぶん＋区切り線の余白）を、1行の高さから計算する
	const float lineHeight = ImGui::GetTextLineHeightWithSpacing();
	const float footerHeight = lineHeight + ImGui::GetStyle().ItemSpacing.y * 2.0f;

	//3. 本文の高さ ＝ 残りの高さ − 下部の高さ
	const float bodyHeight = (std::max)(ImGui::GetContentRegionAvail().y - footerHeight, lineHeight);

	//左の子ウィンドウの幅：項目名がいちばん長いものが収まる幅（＋左右の余白）
	float listWidth = 0.0f;
	for (GameHelpCategory category : visibleCategories) {
		listWidth = (std::max)(listWidth, ImGui::CalcTextSize(GetGameHelpCategoryName(category)).x);
	}
	listWidth += ImGui::GetStyle().WindowPadding.x * 2.0f + ImGui::GetStyle().FramePadding.x * 2.0f;

	//4. 左の子ウィンドウ（項目の一覧）
	//★BeginChild()を呼んだら、戻り値に関係なく必ずEndChild()を呼ぶ★
	ImGui::BeginChild("GameGuideCategoryList", ImVec2(listWidth, bodyHeight), ImGuiChildFlags_Borders);

	//5. 子ウィンドウは別のウィンドウなので、中でもう一度文字の倍率を設定する（しないと中の文字が等倍に戻る）
	ImGui::SetWindowFontScale(GUIDE_OVERLAY_FONT_SCALE);

	//6. 項目ごとにSelectableを出し、押されたら番号を書き換える
	for (int i = 0; i < static_cast<int>(visibleCategories.size()); ++i) {
		if (ImGui::Selectable(GetGameHelpCategoryName(visibleCategories[i]), i == m_guidePageIndex)) {
			m_guidePageIndex = i;
		}
	}

	//7. 左の子ウィンドウを閉じ、右へ並べる
	ImGui::EndChild();
	ImGui::SameLine();

	//8. 右の子ウィンドウ（選んだ項目の本文）。幅0＝残り全部
	ImGui::BeginChild("GameGuideCategoryBody", ImVec2(0.0f, bodyHeight), ImGuiChildFlags_Borders);

	//9. 文字の倍率を設定し、ウィンドウの右端で折り返す（0.0fは「ウィンドウの右端で折り返す」の意味）
	ImGui::SetWindowFontScale(GUIDE_OVERLAY_FONT_SCALE);
	ImGui::PushTextWrapPos(0.0f);

	//10. 選んでいる項目の見出しを出し、その項目の見える行について、キー（色付き）と長い説明を出す
	//★説明文は書式の指定として読ませない（TextColoredは"%s"で渡し、本文はTextUnformattedで出す）★
	if (!visibleCategories.empty()) {
		const GameHelpCategory currentCategory = visibleCategories[m_guidePageIndex];
		ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.4f, 1.0f), "%s", GetGameHelpCategoryName(currentCategory));
		ImGui::Separator();

		for (const GameHelpEntry& entry : GetGameHelpTable()) {
			if (entry.category != currentCategory || !IsGameHelpEntryVisible(entry, isTestPlay)) {
				continue;
			}
			ImGui::TextColored(ImVec4(0.5f, 0.85f, 1.0f, 1.0f), "%s", entry.keyText);
			ImGui::Indent();
			ImGui::TextUnformatted(entry.longText);
			ImGui::Unindent();
		}
	}

	//11. 折り返し位置を戻し、右の子ウィンドウを閉じる
	ImGui::PopTextWrapPos();
	ImGui::EndChild();

	//12. 下部（固定）：操作の案内
	ImGui::TextUnformatted("↑↓／クリック：項目の切替　F2：閉じる（開いている間はゲームが止まります）");

	//フォント倍率を元に戻す（Push/Popは対で呼ぶ作法に揃える）
	ImGui::SetWindowFontScale(1.0f);

	//ウィンドウ終了
	ImGui::End();

	//上で上書きした背景色を元に戻す（Push/Popは必ず対で呼ぶ）
	ImGui::PopStyleColor();
}

void sceneMainGame::PlayerHPDraw(void) {

	//ウィンドウの移動・リサイズ・タイトルバー・折りたたみを禁止する
	//【AL-1 Act17】ImGuiWindowFlags_NoInputs を足した（マウスを素通しにする。見た目は変わらない）
	ImGuiWindowFlags flags = ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize
		| ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoInputs;

	//表示位置は画面左上に固定する
	ImVec2 windowPivot(0.0f, 0.0f);
	ImVec2 windowPos(10.0f, 10.0f);
	ImGui::SetNextWindowPos(windowPos, ImGuiCond_Always, windowPivot);

	//ウィンドウ開始
	ImGui::Begin("PlayerHP", nullptr, flags);

	//StageData経由で現在HP・最大HPを取得する
	int currentHP = stageData.GetPlayerHP();
	int maxHP = stageData.GetPlayerMaxHP();

	//0除算を避けつつ、割合(0.0〜1.0)を計算する
	float ratio = (maxHP > 0) ? static_cast<float>(currentHP) / static_cast<float>(maxHP) : 0.0f;

	//バーの上に重ねる文字列を組み立てる（例："HP: 78 / 100"）
	char overlayText[32];
	sprintf_s(overlayText, "HP: %d / %d", currentHP, maxHP);

	//プログレスバーとして表示する（サイズは幅200px・高さ自動）
	ImGui::ProgressBar(ratio, ImVec2(200.0f, 0.0f), overlayText);

	//ウィンドウ終了
	ImGui::End();
}

void sceneMainGame::SmashCooldownDraw(void) {

	//HPバーと同じ作り（移動・リサイズ・タイトルバー・折りたたみを禁止し、マウスを素通しにする）
	ImGuiWindowFlags flags = ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize
		| ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoInputs;

	//表示位置はHPバーの下（左上から少し下げた位置）に固定する
	ImVec2 windowPivot(0.0f, 0.0f);
	ImVec2 windowPos(10.0f, 50.0f);
	ImGui::SetNextWindowPos(windowPos, ImGuiCond_Always, windowPivot);

	//ウィンドウ開始（HPバーの "PlayerHP" とは別の名前にする）
	ImGui::Begin("SmashCooldown", nullptr, flags);

	//StageData経由で、クールダウンの残りの割合（1＝始めたばかり、0＝使える）と残り秒を取得する
	const float remainingRatio = stageData.GetSmashCooldownRatio();
	const float remainingSeconds = stageData.GetSmashCooldownRemainingSeconds();

	//バーの上に重ねる文字列（使えるなら「OK」、クールダウン中なら残り秒）
	char overlayText[32];
	if (remainingSeconds <= 0.0f) {
		sprintf_s(overlayText, "Smash: OK");
	}
	else {
		sprintf_s(overlayText, "Smash: %.1fs", remainingSeconds);
	}

	//残り時間の割合をバーにする（使える時は満タン、クールダウンを始めた瞬間は空から溜まっていく）
	ImGui::ProgressBar(1.0f - remainingRatio, ImVec2(200.0f, 0.0f), overlayText);

	//ウィンドウ終了
	ImGui::End();
}

//【AL-5 11A2】スライドのクールダウンの表示（スマッシュの表示と同じ作り。位置だけ1本下）
void sceneMainGame::SlideCooldownDraw(void) {

	//HPバーと同じ作り（移動・リサイズ・タイトルバー・折りたたみを禁止し、マウスを素通しにする）
	ImGuiWindowFlags flags = ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize
		| ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoInputs;

	//表示位置はスマッシュの表示の下に固定する
	ImVec2 windowPivot(0.0f, 0.0f);
	ImVec2 windowPos(10.0f, 90.0f);
	ImGui::SetNextWindowPos(windowPos, ImGuiCond_Always, windowPivot);

	//ウィンドウ開始（他の表示とは別の名前にする）
	ImGui::Begin("SlideCooldown", nullptr, flags);

	//StageData経由で、クールダウンの残りの割合（1＝始めたばかり、0＝使える）と残り秒を取得する
	const float remainingRatio = stageData.GetSlideCooldownRatio();
	const float remainingSeconds = stageData.GetSlideCooldownRemainingSeconds();

	//バーの上に重ねる文字列（使えるなら「OK」、クールダウン中なら残り秒）
	char overlayText[32];
	if (remainingSeconds <= 0.0f) {
		sprintf_s(overlayText, "Slide: OK");
	}
	else {
		sprintf_s(overlayText, "Slide: %.1fs", remainingSeconds);
	}

	//残り時間の割合をバーにする（使える時は満タン、クールダウンを始めた瞬間は空から溜まっていく）
	ImGui::ProgressBar(1.0f - remainingRatio, ImVec2(200.0f, 0.0f), overlayText);

	//ウィンドウ終了
	ImGui::End();
}

//【AL-6 13A1】必殺技のゲージの表示（クールダウンの表示と同じ作り。位置だけ1本下。満タンで色を変える）
void sceneMainGame::OugiGaugeDraw(void) {

	//HPバーと同じ作り（移動・リサイズ・タイトルバー・折りたたみを禁止し、マウスを素通しにする）
	ImGuiWindowFlags flags = ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize
		| ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoInputs;

	//表示位置はスライドの表示の下に固定する
	ImVec2 windowPivot(0.0f, 0.0f);
	ImVec2 windowPos(10.0f, 130.0f);
	ImGui::SetNextWindowPos(windowPos, ImGuiCond_Always, windowPivot);

	//ウィンドウ開始（他の表示とは別の名前にする）
	ImGui::Begin("OugiGauge", nullptr, flags);

	//StageData経由で、ゲージの割合（0〜1）・今の値・最大値・満タンかを取得する
	const float ratio = stageData.GetOugiGaugeRatio();
	const float value = stageData.GetOugiGaugeValue();
	const float maxValue = stageData.GetOugiGaugeMax();
	const bool isFull = stageData.IsOugiGaugeFull();
	//【AL-6 13A2】満タンでない時に必殺技ボタンを押した直後か（一瞬光らせる）
	const bool isFlashing = stageData.IsOugiGaugeFlashing();

	//バーの上に重ねる文字列（満タンなら「READY」、それ以外は今の値／最大値）
	char overlayText[48];
	if (isFull) {
		sprintf_s(overlayText, "Ougi: READY");
	}
	else {
		sprintf_s(overlayText, "Ougi: %.1f / %.0f", value, maxValue);
	}

	//満タンの時はバーの色を金色に、光っている間はバーと背景を赤くする。Push した数だけ必ず Pop する
	int pushedColorCount = 0;
	if (isFull) {
		ImGui::PushStyleColor(ImGuiCol_PlotHistogram, ImVec4(1.0f, 0.75f, 0.1f, 1.0f));
		pushedColorCount++;
	}
	else if (isFlashing) {
		ImGui::PushStyleColor(ImGuiCol_PlotHistogram, ImVec4(1.0f, 0.3f, 0.3f, 1.0f));
		ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0.8f, 0.2f, 0.2f, 0.8f));
		pushedColorCount += 2;
	}

	//ゲージの割合をバーにする
	ImGui::ProgressBar(ratio, ImVec2(200.0f, 0.0f), overlayText);

	if (pushedColorCount > 0) {
		ImGui::PopStyleColor(pushedColorCount);
	}

	//ウィンドウ終了
	ImGui::End();
}

//【第15週-M0】テストプレイからエディタへ戻る（ボタン・Backspace・クリアの3つから呼ぶ）
void sceneMainGame::ReturnToEditor(void) {

	//テストプレイ中でなければ何もしない（既に戻る手順を踏んだ後なら、二重に戻らない）
	if (!RootGameData::gloBool_isTestPlayMode) {
		return;
	}

	//待ち時間も止める（戻った後に残らないように）
	m_isReturnToEditorPending = false;

	//テストプレイフラグを下ろしておく（次に別モードでMAIN_GAMEに入った時に誤動作しないように）
	RootGameData::gloBool_isTestPlayMode = false;

	//確認用ログ
	ConsoleLogger::LogF("[sceneMainGame] エディタへ戻ります。");

	//シーン遷移
	RootGameData::gloInt_nowSceneID = EDITOR;
}

//【第15週-M0】ステージに入った直後の注意（仕様書7-5）
void sceneMainGame::ShowStageStartNotices(void) const {

	//出す文言を、表の順に集める（テストプレイではトースト、本番ではログだけにするため、先に一覧にする）
	std::vector<std::string> notices;
	const StageSettings& settings = stageData.GetStageSettings();
	const bool isGoalReach = (settings.clearCondition == ClearConditionType::GoalReach);

	//スタートが無い
	if (!settings.start.has_value()) {
		notices.push_back("【注意】スタートが未配置のため、既定の位置から開始します");
	}
	//クリア条件がゴール到達で、ゴールが無い
	if (isGoalReach && !settings.goal.has_value()) {
		notices.push_back("【注意】ゴールが未配置のため、右下を仮のゴールとして開始します");
	}
	//クリア条件がゴール到達以外で、ゴールがある
	if (!isGoalReach && settings.goal.has_value()) {
		notices.push_back("【注意】クリア条件がゴール到達ではないため、ゴールは使われません");
	}
	//クリア条件が敵全滅で、敵が0体
	if (settings.clearCondition == ClearConditionType::DefeatAllEnemies && stageData.GetTotalEnemyCount() == 0) {
		notices.push_back("【注意】敵が配置されていないため、このステージはクリアできません");
	}
	//読み込み時にマーカーを読み捨てた（理由はファイルの読み込みが作った文言をそのまま使う）
	for (const std::string& warning : stageData.GetStageSettingsWarnings()) {
		notices.push_back(warning);
	}

	//テストプレイ：失敗トースト（キューに積まれるので、順に出る）。本番：ログだけ
	for (const std::string& notice : notices) {
		ConsoleLogger::LogF("[sceneMainGame] {}", notice);
		if (RootGameData::gloBool_isTestPlayMode) {
			ToastNotification::ShowFailure(notice);
		}
	}
}
