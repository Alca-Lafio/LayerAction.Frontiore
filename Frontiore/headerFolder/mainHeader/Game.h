#pragma once

#include "RootGameData.h" //根本+Inputの更新、Vector作成、角度の事前計算
#include "sceneManager.h" //シーンの管理クラス


class Game {
public:
	void Init(HWND& hWnd);	//初期化
	void Draw(float dt);			//描画
	void Uninit(void);			//終了

	//固定タイムステップで呼ぶ更新（シーンの物理演算用。旧Update(dt)から改名）
	void FixedUpdate(float dt);
	//毎フレーム必ず1回だけ更新する（入力・サウンド・カメラ）
	void FrameUpdate(float dt);

private:

	RootGameData rootGameData;

	sceneManager cls_sceneManeger;

};