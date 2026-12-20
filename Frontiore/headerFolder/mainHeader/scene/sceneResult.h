#pragma once
#include "../RootGameData.h"

//ステージクリア後に表示する、簡易な結果画面シーン
class sceneResult : public RootGameData {

public:
	void Init(void);	//初期化
	void Update(void);	//更新
	void Draw(void);	//描画
	void Uninit(void);	//終了

	void SceneTrans(void);//シーン遷移時の実行(初期化)

private:
	//クリア表現用の全画面パネル（現状は単色。将来「CLEAR」テキストや専用画像に差し替え可能）
	cls_Object Panel_ClearBackground;

protected:

};