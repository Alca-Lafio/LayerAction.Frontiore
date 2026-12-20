
#include "../../../headerFolder/mainHeader/scene/sceneTitle.h"
#include "../../../headerFolder/System/constantFile.h"
#include "../../../headerFolder/System/ConsoleLogger.h"	//【第17週-追加・タイトルGIF】モードをコンソールに出すため
#include "../../../headerFolder/mainHeader/StoryFlow.h"	//【St2】ストーリーの流れ（F6 で一章を始める・タイトルに戻ったらやめる）
#include "../../../headerFolder/mainHeader/scene/sceneBoneAnim.h"	//【骨アニメ 詳細シーン】F3 で骨アニメ専用のシーンへ
//=========================================
// ☆Claude使用コード　ここから
//=========================================
#include "../../../headerFolder/System/SoundBank.h"	//【タイトルBGM】タイトルの曲を流す・止める
#include <cmath>	//【操作案内の明滅】std::cos（明滅の波）
#include <numbers>	//【操作案内の明滅】std::numbers::pi_v（C++20の円周率の定数）を使うために必要
#include "../../../headerFolder/System/ShadowLight.h"	//【タイトルの落ち影】本編の光の値（濃さ・横のずれ・入切）を読む
#include <algorithm>	//【タイトルの落ち影】std::clamp・std::max（高さの割合を 0〜1 に収める）
//=========================================
// ここまで　Claude使用コード
//=========================================

static Character::FrontiorePermutation SetPerF = Character::FrontiorePermutation::Per_HEIGHT_Des;

//=========================================
// ☆Claude使用コード　ここから
//=========================================
//【タイトルBGM】タイトルで流す曲と、フェードの秒数
namespace {
	//曲のファイル名（asset/sound/bgm/ の中）
	//【2026/12/14】ファイル名を英語の Title_BGM.mp3 に変えた（役割で付ける：曲を差し替えてもコードを変えずに済む）
	//※SoundBank は日本語の名前でも読めるので、英語にしたのは読み込みの都合ではない
	constexpr const char* kTitleBgmFile = "Title_BGM.mp3";
	//タイトルに入った時、この秒数をかけて音を上げる
	constexpr float kTitleBgmFadeInSec = 1.0f;

	//【操作案内の明滅】操作案内の文字の明滅（数値はすべて例。見た目合わせで調整する）
	constexpr float kControlBlinkAlphaMax = 1.0f;		//いちばん濃い時の透明度
	constexpr float kControlBlinkAlphaMin = 0.5f;		//いちばん薄い時の透明度（0 にすると一瞬読めなくなるので使わない）
	constexpr int64_t kControlBlinkPeriodSteps = 120;	//1往復の固定ステップ数（1/60 秒 × 120 ＝ 2 秒）

	//【タイトルの落ち影】影の形（数値はすべて例。濃さは定数にせず、本編の darkness から毎回求める）
	constexpr float kShadowWidthRatio = 0.6f;	//立ち絵の元の横幅に対する、影の横幅の割合
	constexpr float kShadowAspect = 0.25f;		//影の縦幅 ÷ 横幅（画像 128×32 と同じ 4:1）
	constexpr float kShadowShrinkAtTop = 0.3f;	//一番高く跳ねた時に、大きさと濃さがどれだけ減るか
}
//=========================================
// ここまで　Claude使用コード
//=========================================

void sceneTitle::Init(void)
{
	//バックグラウンドは画像の設定のみで可
	image_Background.Init("asset/image/background/Pier-in-a-port-town1.jpg");

	Vector3 pos = { 0.0f, 0.0f,0.0f };
	Vector3 size = { 640,160,0 };
	Vector4 color = { 0.8f,0.8f,0.8f,0.5f }; //デフォルト色は設定しなくて良い(これはパネルの色)

	text_Title.Init("asset/image/ui/text/Title.png");
	text_Title.SetPos(MakeFloat3(0, 250, 0));
	text_Title.SetSize(MakeFloat3(921.60f, 76.80f, 1));

	//=========================================
	// ☆Claude使用コード　ここから
	//=========================================
	//【操作案内の明滅】操作案内の帯（文字と同じ位置・同じ大きさ。不透明のまま描く）
	text_TitleControlBG.Init("asset/image/ui/text/Title_control_BG.png");
	text_TitleControlBG.SetPos(MakeFloat3(0, -250, 0));
	text_TitleControlBG.SetSize(MakeFloat3(921.60f, 76.80f, 1));
	//=========================================
	// ここまで　Claude使用コード
	//=========================================

	//操作案内の文字（【操作案内の明滅】中身は透明＋白の文字だけ。透明度は Draw() で毎回決める）
	text_TitleControl.Init("asset/image/ui/text/Title_control.png");
	text_TitleControl.SetPos(MakeFloat3(0, -250, 0));
	text_TitleControl.SetSize(MakeFloat3(921.60f, 76.80f, 1));

	Panel_Stage.Init(PANEL_PATH);
	Panel_Stage.SetPos(MakeFloat3(0, -290, 0));
	Panel_Stage.SetSize(MakeFloat3(1600, 20, 1));
	Panel_Stage.SetColor("#947E65");

	objPos objpos = { .start = UpleftToCenter(EditorButtonPos.start), .end = UpleftToCenter(EditorButtonPos.end) };
	panel_Switch.Init(PANEL_PATH);
	panel_Switch.SetObjPos(objpos);

	//【ストーリーの入口】右下の「ストーリー」ボタンの板（色は描く時にマウスの位置で決める）
	panel_Story.Init(PANEL_PATH);
	panel_Story.SetObjPos(objPos{ .start = UpleftToCenter(StoryButtonPos.start), .end = UpleftToCenter(StoryButtonPos.end) });

	//【第17週-追加・タイトルGIF】GIF のコマを描く板（形だけ使う。描く時は DrawWithTexture でコマの絵に差し替える）
	m_gifBoard.Init(PANEL_PATH);

	//【タイトルの落ち影】影の楕円の板（位置・大きさ・色は描く時に1人ずつ入れる）（☆Claude使用コード）
	m_shadowBoard.Init("asset/image/ui/Shadow_Ellipse.png");
	m_gifTitleVisited = false;	//まだタイトルに来ていない（最初の SceneTrans() で歩きに決めて立てる）

	//charaData[Character::CAESIUS].SetPos();


	/*pos = {-450,300,0};
	for (int i = 0; i < Character::RandomCharaID; i++) {
		charaData[i].SetPos((pos + MakeFloat3((i % 7 * 100), (i / 7 * 200) * -1, 0)));
	}*/

}

void sceneTitle::Update(void) {

	//【第17週-追加・タイトルGIF】A キーで、歩きモード⇔アクションモードを切り替える（★Release でも有効なので #ifdef を付けない★）
	if (RootGameData::input.GetKeyTriggerInFixedStep(VK_A)) {
		m_gifMode = (m_gifMode == TitleGifMode::Walk) ? TitleGifMode::Action : TitleGifMode::Walk;
		ShuffleGifStartOffsets();	//切り替えるたびに、全員の始まりをばらけさせ直す
		ConsoleLogger::LogF("[TitleGif] {}モード（Aキー）", (m_gifMode == TitleGifMode::Action) ? "アクション" : "歩き");
	}

	//【第17週-追加】タイトルの26人を1フレームぶん歩かせる（固定ステップごとなので、描画の回数で速さが変わらない）
	//【タイトルGIF】アクションモードの間は呼ばない（呼ばなければ、全員がその場で止まる。戻すと続きから歩く）
	if (m_gifMode == TitleGifMode::Walk) {
		m_titleWalkers.Update();
	}

	//【タイトルGIF】GIF の時間を進める（★モードに関係なく進める★：アクションの GIF はアクションモードの間に流れるため）
	++m_gifStepCount;

	//=========================================
	// ☆Claude使用コード　ここから
	//=========================================
	//【操作案内の明滅】明滅の回数を進める（★モードに関係なく進める★：アクションモード中も明滅を止めない）
	++m_blinkStepCount;
	//=========================================
	// ここまで　Claude使用コード
	//=========================================

	//【第17週-M2-2】この Update() は固定ステップごとに呼ばれるので、押した瞬間は InFixedStep の方で読む（二重・取りこぼしを防ぐ）

	//Enterキーで、そのままメインゲームへ直接プレイする（常時有効）
	if (RootGameData::input.GetKeyTriggerInFixedStep(VK_RETURN)) {
		RootGameData::gloInt_nowSceneID = MAIN_GAME;
	}

	//【ストーリーの入口】S キーで、ストーリーのノードマップへ（Release でも有効なので #ifdef を付けない）
	if (RootGameData::input.GetKeyTriggerInFixedStep(VK_S)) {
		RootGameData::gloInt_nowSceneID = STORY_MAP;
	}

	//Eキーでエディタへ
	//【エディタの入口】2026/11/30 から Release でも有効（#ifdef の外へ出した。理由は設計判断ログ）
	if (RootGameData::input.GetKeyTriggerInFixedStep(VK_E)) {
		RootGameData::gloInt_nowSceneID = EDITOR;
	}

#ifdef _DEBUG
	//【St3】F6キーでストーリーのノードマップへ（デバッグ限定の仮の入口。Release の入口は後で決める）
	if (RootGameData::input.GetKeyTriggerInFixedStep(VK_F6)) {
		RootGameData::gloInt_nowSceneID = STORY_MAP;
	}

	//【骨アニメ 詳細シーン】F3キーで骨アニメ専用のシーンへ（デバッグ限定。戻り先はタイトル）
	if (RootGameData::input.GetKeyTriggerInFixedStep(VK_F3)) {
		sceneBoneAnim::RequestOpen(-1, TITLE);
		RootGameData::gloInt_nowSceneID = BONE_ANIM;
	}

	//【ストーリーエディタ】F7キーで会話の JSON を組むシーンへ（デバッグ限定）
	if (RootGameData::input.GetKeyTriggerInFixedStep(VK_F7)) {
		RootGameData::gloInt_nowSceneID = STORY_EDITOR;
	}
#endif

	if (RootGameData::input.GetMouseTriggerInFixedStep(MOUSE_LEFT)) {

		//マウス位置を取得する
		Vector2 mousePos;
		mousePos = RootGameData::input.GetMousePos();//これは元々左上原点なので、そのままで良い

		//【エディタの入口】以前ここにあった「画面内クリックなら無条件に EDITOR」のブロックは消した
		//（直後の分岐で必ず上書きされていて、読むと Release でもエディタへ行けるように見えて紛らわしかったため）

		//ボタン矩形内にマウスがあるかどうか（sceneMainGame.cppの判定方式と同じ書き方）
		bool isInsideEditorButton =
			EditorButtonPos.start.x <= mousePos.x && mousePos.x < EditorButtonPos.end.x &&
			EditorButtonPos.start.y <= mousePos.y && mousePos.y < EditorButtonPos.end.y;

		//【エディタの入口】2026/11/30 から Release も Debug と同じ分岐（以前の Release は、画面内クリックを常に直接プレイにしていた）
		if (isInsideEditorButton) {
			//ボタン領域内をクリック→エディタへ
			RootGameData::gloInt_nowSceneID = EDITOR;
		}
		else if (0 <= mousePos.x && mousePos.x <= SCREEN_WIDTH &&
			0 <= mousePos.y && mousePos.y <= SCREEN_HEIGHT) {
			//ボタン領域外の、画面内クリック→そのままステージをプレイ
			RootGameData::gloInt_nowSceneID = MAIN_GAME;
		}

		//【ストーリーの入口】「ストーリー」ボタンの上なら、上で決めた行き先（直接プレイ）を上書きしてマップへ
		//★最後に書く★（上の「画面内クリック＝直接プレイ」より後に決めないと、そちらに上書きされるため）
		if (IsMouseOnStoryButton()) {
			RootGameData::gloInt_nowSceneID = STORY_MAP;
		}

	}

}

//=========================================
// ☆Claude使用コード　ここから
//=========================================
//--------------------------------------------------------------------------------------
//【タイトルBGM】固定ステップごとの更新
//--------------------------------------------------------------------------------------
void sceneTitle::FixedUpdate(float dt) {
	//BGM のフェードを進める（★これを呼ばないと、フェードインの音量が 0 のまま止まり、無音でループし続ける★）
	SoundBank::Get().Update(dt);
}
//=========================================
// ここまで　Claude使用コード
//=========================================

//--------------------------------------------------------------------------------------
//【ストーリーの入口】マウスがボタンの上にあるか（左上原点の画面の座標で比べる。sceneMainGame のボタンと同じ書き方）
//--------------------------------------------------------------------------------------
bool sceneTitle::IsMouseOnStoryButton(void) {
	const Vector2 mousePos = RootGameData::input.GetMousePos();
	return StoryButtonPos.start.x <= mousePos.x && mousePos.x < StoryButtonPos.end.x &&
		StoryButtonPos.start.y <= mousePos.y && mousePos.y < StoryButtonPos.end.y;
}

//--------------------------------------------------------------------------------------
//【ストーリーの入口】ボタンの文字（画面 1600x900 の座標を、ImGui の表示の大きさに直して描く）
//--------------------------------------------------------------------------------------
void sceneTitle::DrawStoryButtonLabel(bool hovered) const {
	if (!Renderer::IsImGuiInitialized()) return;
	const ImGuiIO& io = ImGui::GetIO();
	const float sx = io.DisplaySize.x / static_cast<float>(SCREEN_WIDTH);
	const float sy = io.DisplaySize.y / static_cast<float>(SCREEN_HEIGHT);
	ImDrawList* dl = ImGui::GetForegroundDrawList();
	ImFont* font = ImGui::GetFont();

	//1行目「ストーリー」、2行目「S キー」（ボタンの真ん中にそろえる）
	const char* title = "ストーリー";
	const char* hint = "S キー／クリック";
	const float titleSize = 30.0f * sy;
	const float hintSize = 16.0f * sy;
	const ImVec2 titleExtent = font->CalcTextSizeA(titleSize, FLT_MAX, 0.0f, title);
	const ImVec2 hintExtent = font->CalcTextSizeA(hintSize, FLT_MAX, 0.0f, hint);
	const float cx = (StoryButtonPos.start.x + StoryButtonPos.end.x) * 0.5f * sx;
	const float top = StoryButtonPos.start.y * sy;
	const float height = (StoryButtonPos.end.y - StoryButtonPos.start.y) * sy;
	const float y0 = top + (height - titleExtent.y - hintExtent.y - 4.0f * sy) * 0.5f;
	const ImU32 color = hovered ? IM_COL32(255, 255, 255, 255) : IM_COL32(255, 244, 225, 235);
	dl->AddText(font, titleSize, ImVec2(cx - titleExtent.x * 0.5f, y0), color, title);
	dl->AddText(font, hintSize, ImVec2(cx - hintExtent.x * 0.5f, y0 + titleExtent.y + 4.0f * sy), color, hint);
}

void sceneTitle::Draw(void) {

	//投影モードと深度モードを毎フレーム明示的に設定する（第13週-M1）
	Renderer::SetProjectionMode(Projection_Ortho2D);
	Renderer::SetDepthMode(DepthMode_None);

	image_Background.Draw();


	//エディタボタン
	//【エディタの入口】2026/11/30 から Release でも描く（#ifdef を外した）
	panel_Switch.Draw();

	/*for (int i = 0; i < Character::RandomCharaID; i++) {
		charaData[i].Draw();
	}*/

	//【第17週-追加】キャラと土台は Release でも表示する
	Panel_Stage.Draw();

	//【タイトルの落ち影】全員の影を、土台パネルの後・26人の前にまとめて描く（影は地面に寝ているので、どの列の子よりも下）（☆Claude使用コード）
	DrawWalkerShadows();

	//元の大きさ（列の大きさを掛ける元）
	const Vector3 baseSize = charaData[0].GetDefaultSize();
	//描く順番（奥の列→手前の列、同じ列は背が高い方から）で1人ずつ描く
	for (const TitleWalkerView& v : m_titleWalkers.GetViewsInDrawOrder()) {

		//【第17週-追加・タイトルGIF】先に GIF で描けるかを試す（仕様書10章・図G-5）
		bool drawn = false;
		if (m_gifMode == TitleGifMode::Action) {
			//アクションモード：アクションの GIF を再生 → 無ければ歩きの GIF の1コマ目（足元は跳ねを含まない高さ）
			drawn = DrawTitleGif(v, TitleGifKind::Action, true, v.groundY);
			if (!drawn) {
				drawn = DrawTitleGif(v, TitleGifKind::Walk, false, v.groundY);
			}
		}
		else {
			//歩きモード：動いている間は再生、止まっている間は1コマ目（足元は跳ねを含む高さ）
			drawn = DrawTitleGif(v, TitleGifKind::Walk, v.isMoving, v.footY);
		}
		//GIF で描けた子は、立ち絵を描かない
		if (drawn) {
			continue;
		}

		//GIF が無い子は、今まで通り立ち絵で描く
		Character& c = charaData[static_cast<size_t>(v.charaID)];
		//列の大きさに合わせる
		c.SetSize(MakeFloat3(baseSize.x * v.scale, baseSize.y * v.scale, 0.0f));
		//足元の高さから中心の高さを出す（立ち絵の位置は中心基準）
		c.SetPos(MakeFloat3(v.x, v.footY + baseSize.y * v.scale * 0.5f, 0.0f));
		//向き
		c.SetDirection(v.facingRight);
		c.Draw();
	}

	//ここのパネルは要らない
	//↑PressEnter画面を用意するため、必要となった



	//ここのパネルに関しては「白以外」の時に表示する
	text_Title.Draw();

	//=========================================
	// ☆Claude使用コード　ここから
	//=========================================
	//【操作案内の明滅】1. 帯を先に描く（不透明のまま。文字より後に描くと文字が隠れる）
	text_TitleControlBG.Draw();

	//2. 位相（0 以上 1 未満）：余りは整数のうちに取る（長く置いても誤差がたまらない）
	const float blinkPhase = static_cast<float>(m_blinkStepCount % kControlBlinkPeriodSteps)
		/ static_cast<float>(kControlBlinkPeriodSteps);

	//3. 透明度：中心 ± 振れ幅 で cos の波（位相 0 で最大＝くっきりから始まる）
	constexpr float kBlinkCenter = (kControlBlinkAlphaMax + kControlBlinkAlphaMin) * 0.5f;	//波の中心（例：0.75）
	constexpr float kBlinkAmplitude = (kControlBlinkAlphaMax - kControlBlinkAlphaMin) * 0.5f;	//波の振れ幅（例：0.25）
	const float blinkAlpha = kBlinkCenter
		+ kBlinkAmplitude * std::cos(2.0f * std::numbers::pi_v<float> * blinkPhase);

	//4. 文字に透明度を入れる（色は白のまま。SetColor は色と透明度をまとめて上書きする）
	text_TitleControl.SetColor(Vector4{ 1.0f, 1.0f, 1.0f, blinkAlpha });
	//=========================================
	// ここまで　Claude使用コード
	//=========================================

	//5. 文字を描く
	text_TitleControl.Draw();

	//【ストーリーの入口】右下の「ストーリー」ボタン（マウスが乗ると明るく）。Release でも出す
	const bool storyHovered = IsMouseOnStoryButton();
	panel_Story.SetColor(storyHovered ? "#B8946A" : "#947E65", static_cast<uint8_t>(storyHovered ? 245 : 215));
	panel_Story.Draw();
	DrawStoryButtonLabel(storyHovered);
}

void sceneTitle::Uninit(void) {

	image_Background.Uninit();

	text_Title.Uninit();
	text_TitleControl.Uninit();
	text_TitleControlBG.Uninit();	//【操作案内の明滅】帯の絵も捨てる（☆Claude使用コード）

	Panel_Stage.Uninit();
	panel_Switch.Uninit();
	panel_Story.Uninit(); //【ストーリーの入口】

	//【第17週-追加・タイトルGIF】タイトルにいるまま終了した時のために、ここでも GIF を捨てる（何度呼んでもよい）
	m_titleGifs.Release();
	m_gifBoard.Uninit();
	m_shadowBoard.Uninit();	//【タイトルの落ち影】影の板も捨てる（☆Claude使用コード）
}

void sceneTitle::SceneTrans(void) {

	//今のページを変更しておかなければ、ボタンが機能しない
	//RootGameData::ItemBtnData.nowPageID = enum_PageID::TITLE;

	//【St2】タイトルに戻ってきたら、ストーリーは必ずやめる（T キーで途中から戻った時など）
	StoryFlow::Abort();

		//【第13週-M3】エディタは正射影のため、クランプマージンを 0 に戻す
	//マージンが残っていると、ステージ外まで自由にスクロールできてしまい、
	//編集時に「どこまでが有効範囲か」が分からなくなる
	RootGameData::camera.SetClampMargin(0.0f, 0.0f);


	//【第17週-追加】身長順（高い方から）の並びを作り、歩行者を整列させる
	std::array<Character::CharactersID, Character::RandomCharaID> heightOrder{};
	for (int i = 0; i < Character::CharactersID::RandomCharaID; i++) {
		heightOrder[i] = charaData[0].GetIDPermutation(i, SetPerF);
	}
	m_titleWalkers.Reset(heightOrder, charaData[0].GetDefaultSize());

	//【第17週-追加・タイトルGIF】GIF を読み、時間を 0 に戻し、モードを決める
	m_titleGifs.Load(Renderer::GetDevice());
	m_gifStepCount = 0;
	m_blinkStepCount = 0;	//【操作案内の明滅】タイトルに来るたびに、くっきり（cos(0)=1）から始める（☆Claude使用コード）
	if (!m_gifTitleVisited) {
		//【2026/12/01】起動して最初のタイトルは、抽選しないで必ず歩き（第一印象をそろえる）
		m_gifMode = TitleGifMode::Walk;
		m_gifTitleVisited = true;	//2回目からは抽選する
		ConsoleLogger::LogF("[TitleGif] 歩きモード（起動して最初）");
	}
	else {
		//2回目からは抽選（アクションはレア演出。確率は kTitleGifActionModeChance）
		std::uniform_real_distribution<float> chance(0.0f, 1.0f);	//0〜1 の小数
		m_gifMode = (chance(m_gifRng) < kTitleGifActionModeChance) ? TitleGifMode::Action : TitleGifMode::Walk;
		ConsoleLogger::LogF("[TitleGif] {}モード（抽選）", (m_gifMode == TitleGifMode::Action) ? "アクション" : "歩き");
	}
	ShuffleGifStartOffsets();	//どちらの場合も、開始のずらしを引き直す


	//カメラのスクロールの許可を取り消す
	RootGameData::camera.SetScroll(false);
	RootGameData::camera.SetDragScroll(false);

	//=========================================
	// ☆Claude使用コード　ここから
	//=========================================
	//【タイトルBGM】タイトルの曲を流し始める（前に別の曲が流れていれば、それを下げながら入れ替える）
	SoundBank::Get().PlayBgm(kTitleBgmFile, kTitleBgmFadeInSec);
	//=========================================
	// ここまで　Claude使用コード
	//=========================================

	//これが最後に必須となる
	RootGameData::gloInt_oldSceneID = RootGameData::gloInt_nowSceneID;
}

void sceneTitle::SceneTrans_After(void) {
	//【第17週-追加】タイトルで列に合わせて変えた大きさを、元に戻す
	//（インゲームの PlayableCharacter は位置と向きは毎回入れ直すが、大きさは入れ直さないため）
	//※親の RootGameData::SceneTrans_After() は中身が空なので呼ばない
	for (Character& c : charaData) {
		c.SetSize(c.GetDefaultSize());
	}

	//【第17週-追加・タイトルGIF】タイトルを出たら GIF を捨てる（ゲーム中はメモリを使わない：メモリ完全リセットの方針）
	m_titleGifs.Release();

	//=========================================
	// ☆Claude使用コード　ここから
	//=========================================
	//【タイトルBGM】タイトルを出たら、タイトルの曲をすぐ止める
	//★フェードアウトにしない★（エディタなど SoundBank::Update() を呼ばないシーンでは、下げる処理が進まず、曲が鳴り続けてしまうため）
	SoundBank::Get().StopBgm(0.0f);
	//=========================================
	// ここまで　Claude使用コード
	//=========================================
}

//【第17週-追加・タイトルGIF】全員分の開始のずらしを引き直す
void sceneTitle::ShuffleGifStartOffsets(void) {
	std::uniform_int_distribution<int> offset(0, kTitleGifStartOffsetMaxMs);	//0〜最大 ms の整数
	for (int& ms : m_gifStartOffsetMs) {
		ms = offset(m_gifRng);
	}
}

//【第17週-追加・タイトルGIF】1人分を GIF で描く（仕様書10章）
bool sceneTitle::DrawTitleGif(const TitleWalkerView& view, TitleGifKind kind, bool animated, float footY) {
	//1. 誰の・どの種類の GIF を、どちらの向きで描くか（反転の判断は Pick() に任せる）
	const TitleGifPick pick = m_titleGifs.Pick(view.charaID, kind, view.facingRight);
	if (pick.clip == nullptr) {
		return false;	//GIF が無い → 呼ぶ側が立ち絵で描く
	}

	//2. コマを選ぶ（再生するなら経過時間＋その子のずらし、しないなら1コマ目）
	//   経過時間は回数から毎回求める（1000÷60 を小数で足し続けると誤差が積み重なるため）
	const TitleGifFrame* frame = nullptr;
	if (animated) {
		const int64_t elapsedMs = m_gifStepCount * 1000 / kTitleGifFixedStepsPerSecond;
		frame = pick.clip->FrameAt(elapsedMs + m_gifStartOffsetMs[static_cast<size_t>(view.charaID)]);
	}
	else {
		frame = pick.clip->FirstFrame();
	}
	if (frame == nullptr) {
		return false;
	}

	//3. 足元に合わせて描く（全部透明なコマなら何も描かれないが、立ち絵には戻さないので true）
	DrawTitleGifFrame(m_gifBoard, *pick.clip, *frame, view.x, footY, view.scale, pick.mirror);
	return true;
}

//=========================================
// ☆Claude使用コード　ここから
//=========================================
//【タイトルの落ち影】26人全員の足元に影を描く（仕様書 A1〜A12）
//★本編の光の値（ShadowLight）は読むだけ。毎回読むので、Debug の窓で変えた値がすぐ効く★
void sceneTitle::DrawWalkerShadows(void) {

	//1. 本編の影が切なら、タイトルの影も描かない
	const ShadowLight::Settings& light = ShadowLight::Get();
	if (!light.shadowEnabled) {
		return;
	}

	//2. 全員に共通の値（ループの外で1回だけ求める）
	const float baseWidth = charaData[0].GetDefaultSize().x * kShadowWidthRatio;	//影の元の横幅（立ち絵の横幅 × 割合）
	const float shiftPerDrop = ShadowLight::HorizontalShiftPerDrop();				//光が1下へ進む間の横の進み（＋で右）
	const float groundAlpha = 1.0f - light.darkness;								//地面にいる時の濃さ（本編の影の暗さと同じ）
	const float maxHopHeight =														//一番高い跳ね（気まぐれの子の値を表から読む）
		kTitlePersonalityParams[static_cast<size_t>(TitlePersonality::Whimsical)].hopHeight;

	//3. 1人ずつ描く
	for (const TitleWalkerView& v : m_titleWalkers.GetViewsInDrawOrder()) {

		//3-1. 跳ねの高さ（アクションモードは GIF を地面の高さで描くので 0。0 未満にはしない）
		//★(std::max) とかっこで囲む★：windows.h の max マクロに置き換えられないようにする（BlockShape.cpp と同じ書き方）
		const float hopHeight = (m_gifMode == TitleGifMode::Action) ? 0.0f : (std::max)(0.0f, v.footY - v.groundY);

		//3-2. 高さの割合（0〜1。表の跳ねの高さが 0 以下なら割らない）
		const float hopRatio = (maxHopHeight > 0.0f) ? std::clamp(hopHeight / maxHopHeight, 0.0f, 1.0f) : 0.0f;

		//3-3. 縮む割合（高いほど小さく・薄く）
		const float shrink = 1.0f - kShadowShrinkAtTop * hopRatio;

		//3-4. 大きさ（列の大きさも掛ける：奥の列ほど小さい）
		const float width = baseWidth * v.scale * shrink;
		const float height = width * kShadowAspect;

		//3-5. 位置（縦は地面の高さのまま。横は光の向きへ、跳ねた高さの分だけずらす）
		const float posX = v.x + hopHeight * shiftPerDrop;
		const float posY = v.groundY;

		//3-6. 板に入れて描く（白い画像に黒を掛けて黒い影にする。縁のぼけは画像の不透明度のまま残る）
		m_shadowBoard.SetPos(MakeFloat3(posX, posY, 0.0f));
		m_shadowBoard.SetSize(MakeFloat3(width, height, 0.0f));
		m_shadowBoard.SetColor(Vector4{ 0.0f, 0.0f, 0.0f, groundAlpha * shrink });
		m_shadowBoard.Draw();
	}
}
//=========================================
// ここまで　Claude使用コード
//=========================================
