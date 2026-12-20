#pragma once


//#include "sceneManager.h" //シーン統括・管理

//シーンごとのクラスを纏めたもの
#include "scene/sceneTitle.h"
#include "scene/sceneMainGame.h"
#include "scene/sceneItemTalk.h"
#include "scene/sceneCharaList.h"
#include "scene/sceneEditor.h"
#include "scene/sceneResult.h"
#include "scene/sceneStoryMap.h" //【St3】ストーリーのノードマップ
#include "scene/sceneBoneAnim.h" //【骨アニメ 詳細シーン】骨アニメ専用のシーン
#include "scene/sceneStoryEditor.h" //【ストーリーエディタ】会話の JSON を組むシーン
#include "scene/sceneCharaSelect.h" //【第18週-M4 キャラ選択】ステージの前に操作する子を選ぶシーン
