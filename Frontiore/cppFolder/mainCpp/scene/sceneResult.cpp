
#include "../../../headerFolder/mainHeader/scene/sceneResult.h"
#include "../../../headerFolder/System/constantFile.h"

void sceneResult::Init(void) {
	//クリア画面用の全画面パネル。現状は緑系の単色で「クリアした」ことを表現する簡易実装
	Panel_ClearBackground.Init("asset/image/background/GAMECLEAR_Window.png");
	Panel_ClearBackground.SetPos(MakeFloat3(0, 0, 0));
	Panel_ClearBackground.SetSize(MakeFloat3(SCREEN_WIDTH, SCREEN_HEIGHT, 1));
	//Panel_ClearBackground.SetColor("#4CAF50");
}

void sceneResult::Update(void) {
	//【第17週-M2-2】Tでタイトルへ戻る処理は、sceneManager::FrameUpdate() が共通で扱う（ここには書かない）
	//今このシーンで固定ステップごとに読む入力は無い
}

void sceneResult::Draw(void) {
	//投影モードと深度モードを毎フレーム明示的に設定する（第13週-M1）
	Renderer::SetProjectionMode(Projection_Ortho2D);
	Renderer::SetDepthMode(DepthMode_None);

	Panel_ClearBackground.Draw();
}

void sceneResult::Uninit(void) {
	Panel_ClearBackground.Uninit();
}

void sceneResult::SceneTrans(void) {

	//これが最後に必須となる（既存シーンと同じ作法）
	RootGameData::gloInt_oldSceneID = RootGameData::gloInt_nowSceneID;
}
