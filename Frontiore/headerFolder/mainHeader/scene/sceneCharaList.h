#pragma once
#include "../RootGameData.h"

class sceneCharaList :
	public RootGameData
{


public:

	virtual void Init(void);	//初期化
	virtual void Update(void);	//更新
	virtual void Draw(void);	//描画
	virtual void Uninit(void);	//終了

	virtual void SceneTrans(void);//シーン遷移時の実行(初期化)

protected:



protected:

};

//なんかガチャ的な釣りゲーを作りたい
