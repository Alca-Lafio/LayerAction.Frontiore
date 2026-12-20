#pragma once
#include "RootGameData.h" //根本+Inputの更新、Vector作成、角度の事前計算

//シーンごとのクラスを纏めたもの
#include "classCompile_Scene.h"

class sceneManager :
	public RootGameData
{

public:

	void Init(void);	//初期化
	//void Update(void);	//更新
	void FixedUpdate(float dt); //時間が必要な方の更新

	//第11週-M2：今のシーンのFrameUpdate()を1フレームにつき1回だけ呼ぶ（切替が保留中のフレームは何も呼ばない）
	void FrameUpdate(void);

	void Draw(void);	//描画
	void Uninit(void);	//終了

	void SceneTrans(void);//シーン遷移時の実行(初期化)

	void TrashData(void); //MainGaame内での削除



private:
	//データを纏めるためのポインタ配列
	std::vector<std::unique_ptr<RootGameData>> gameDataVector;

protected:


};


