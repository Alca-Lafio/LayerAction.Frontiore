#include "../../../headerFolder/mainHeader/scene/sceneCharaList.h"

void sceneCharaList::Init(void) {




}

void sceneCharaList::Update(void) {

	//デバッグ用
#ifdef _DEBUG
#endif // _DEBUG


}

void sceneCharaList::Draw(void) {



}

void sceneCharaList::Uninit(void) {

}

//シーン切り替え時
void sceneCharaList::SceneTrans(void) {



	//これが最後に必須となる
	RootGameData::gloInt_oldSceneID = RootGameData::gloInt_nowSceneID;
}


