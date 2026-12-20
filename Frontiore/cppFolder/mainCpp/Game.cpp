#include "../../headerFolder/mainHeader/Game.h"
#include "../../headerFolder/System/Renderer.h"
#include "../../headerFolder/textUtility/UiSystem.h" //【St1】会話の文字
#include "../../headerFolder/System/ConsoleLogger.h" //【会話の文字送り】描画の間隔が長かった時のログ
#include "../../headerFolder/System/constantFile.h"  //【会話の文字送り】UI_TEXT_MAX_DT（文字送りに渡す時間の上限）
#include <algorithm>                                  //【会話の文字送り】std::min
#include <time.h>


/*

ファイル名のドットに特に意味はない


*/



void Game::Init(HWND& hWnd) {
	// //DirectXの初期化
	Renderer::RendererInit(hWnd);
	srand((unsigned)time(NULL));

	//背景やキャラ配置、角度の事前計算
	rootGameData.Init(hWnd);

	cls_sceneManeger.Init();
}

void Game::Draw(float dt) {
	// ゲーム処理実行
	Renderer::RendererDrawStart();

	//背景
	rootGameData.Draw();

	cls_sceneManeger.Draw();

	//【会話の文字送り】文字送りに渡す時間を上限で切り詰める
	//止まった時間（骨の立ち絵の読み込みなど）をそのまま渡すと、短い台詞が一気に全文出てしまうため
	//（固定ステップ側の上限 FPSController と同じ考え方。引数の dt そのものは書き換えない）
	//★(std::min) とかっこで囲む：Windows.h の min マクロに置き換えられないように★
	const float textDt = (std::min)(dt, UI_TEXT_MAX_DT);

#ifdef _DEBUG
	//会話の窓か選択肢が出ている時に、描画の間隔が上限を超えたら知らせる（会話と関係の無い止まりでは出さない）
	if (dt > UI_TEXT_MAX_DT && (g_UiSystem.IsDialogueVisible() || g_UiSystem.IsChoiceVisible())) {
		ConsoleLogger::LogF("[Frame] 描画の間隔が長い {:.2f}秒（文字送りには {:.3f}秒で渡す）", dt, textDt);
	}
#endif

	//【St1】会話の文字は本編の絵の上、ImGui（RendererDrawEnd の中で描く）の下に描く
	g_UiSystem.Draw(textDt);

	Renderer::RendererDrawEnd();

	//ここでやらないとぶっ壊れます
	rootGameData.TrashData();
}

void Game::Uninit(void) {

	//背景
	rootGameData.Uninit();


	cls_sceneManeger.Uninit();

	// DirectXの解放処理
	Renderer::RendererUninit();
}

void Game::FixedUpdate(float dt) {
	//シーン側の固定タイムステップ更新（物理演算等）
	cls_sceneManeger.FixedUpdate(dt);

}

void Game::FrameUpdate(float dt) {
	//入力・サウンド・カメラの更新（毎描画フレームにつき必ず1回）
	rootGameData.Update(dt); //Inputのアップデートに必要

	//第11週-M2：今のシーンのFrameUpdate()を1フレームにつき必ず1回呼ぶ
	//（入力の読み取りが終わった直後に置く：シーン側の処理が今フレームの入力を確実に使えるようにするため）
	cls_sceneManeger.FrameUpdate();
}
