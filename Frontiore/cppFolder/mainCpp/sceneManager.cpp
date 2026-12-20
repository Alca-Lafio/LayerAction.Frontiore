#include "../../headerFolder/mainHeader/sceneManager.h"

#include "../../headerFolder/System/ToastNotification.h"


void sceneManager::Init(void) {

	//gameDataVector.resize(SceneID::LastSceneID);
	//gameDataVector[0] = sceneTitle();

	//ここのInitでこんなクソみたいなコードで面倒なことをしているのは、
	// ここの順番が万が一にでも前後すると、enum_SceneIDとの整合性が取れなくなって、
	// 後々シーン遷移がおかしなことになる可能性があるから
	//正直、enum_SceneIDとの整合性がとれるならこのコードはいらない

	for (int i = SceneID::TITLE; i < SceneID::LastSceneID; i++) {
		switch (static_cast<SceneID>(i))
		{
		case SceneID::TITLE:
			gameDataVector.emplace_back(std::make_unique<sceneTitle>());
			break;

		case SceneID::MAIN_GAME:
			gameDataVector.emplace_back(std::make_unique<sceneMainGame>());
			break;

		case SceneID::ITEM_TALK:
			gameDataVector.emplace_back(std::make_unique<sceneItemTalk>());
			break;

		case SceneID::CHARA_LIST:
			gameDataVector.emplace_back(std::make_unique<sceneCharaList>());
			break;

		case SceneID::EDITOR:
			gameDataVector.emplace_back(std::make_unique<sceneEditor>());
			break;

		case SceneID::RESULT:
			gameDataVector.emplace_back(std::make_unique<sceneResult>());
			break;

		case SceneID::STORY_MAP: //【St3】ストーリーのノードマップ
			gameDataVector.emplace_back(std::make_unique<sceneStoryMap>());
			break;

		case SceneID::BONE_ANIM: //【骨アニメ 詳細シーン】骨アニメ専用のシーン
			gameDataVector.emplace_back(std::make_unique<sceneBoneAnim>());
			break;

		case SceneID::STORY_EDITOR: //【ストーリーエディタ】会話の JSON を組むシーン
			gameDataVector.emplace_back(std::make_unique<sceneStoryEditor>());
			break;

		case SceneID::CHARA_SELECT: //【第18週-M4 キャラ選択】ステージの前に操作する子を選ぶシーン
			gameDataVector.emplace_back(std::make_unique<sceneCharaSelect>());
			break;




			/*コピー用のあれは残しておく
		case RootGameData::XXX:
			gameDataVector[i] = new sceneYYY();
			break;
			*/
		default:
			//「LastSceneID」は「default」と同じ
			break;
		}
	}


	for (auto& s : gameDataVector) {
		s->Init();
	}

}

void sceneManager::FixedUpdate(float dt) {

	//今どこのシーンか
	uint8_t count = 0;
	//ID順に並んでるんだからこの繰り返しここでは要らないのでは？
	//↑どうやらメモリ外の、存在しないシーンの呼び出し、メモリ外へのアクセスをしない、出来ないようにする制限を行うためです

	//番号が違うなら、場面遷移が行われた証となる
	if (RootGameData::gloInt_nowSceneID != RootGameData::gloInt_oldSceneID) {
		//先にシーン遷移の後片付けの方を行っておく必要がある
		for (auto& s : gameDataVector) {
			//一つ前のシーンID以外だと行わない
			if (count == RootGameData::gloInt_oldSceneID) {
				//遷移前に片付けとかしとかなきゃいけない場合もあるし
				s->SceneTrans_After();
				break;
			}
			count++;
		}

		count = 0; //カウンターのリセット
		for (auto& s : gameDataVector) {
			//今のシーンID以外だと行わない
			if (count == RootGameData::gloInt_nowSceneID) {
				//終わったらシーン移行を行う
				s->SceneTrans();
				break;
			}

			count++;
		}

		//第11週-M7（B-1）：遷移の処理（後片付け＋SceneTrans()）を行ったステップでは、
		//新しいシーンのUpdate()・FixedUpdate()を呼ばずにここで抜ける
		//（エディタの入力はFrameUpdate()で読むため、同じフレームの固定ステップで新しいシーンのUpdate()を呼ぶと、
		//　遷移のきっかけになった同じクリックを新しいシーンが読んでしまう。テストプレイボタン→即「エディタへ戻る」の原因）
		//FrameUpdate()側の「切替が保留中のフレームは呼ばない」と同じ考え方。次の固定ステップからは普通に呼ばれる
		//トーストはシーンに関係なく動かすので、抜ける前に更新だけは行う（関数の最後と同じ呼び方）
		ToastNotification::Update(dt);

		//【AL-3】早く抜けるこの経路でも、覚えている押した瞬間を消す（関数の最後と揃える）
		//（新しいシーンの SceneTrans() で合わせ直すので実害は無いが、両方で揃えておくと分かりやすい）
		RootGameData::input.ConsumeFixedStepEdges();
		return;
	}

	count = 0;
	for (auto& s : gameDataVector) {
		//今のシーンID以外だと行わない
		if (count == RootGameData::gloInt_oldSceneID) {
			//gameDataVector[RootGameData::gloInt_nowSceneID]->Update();
			s->Update();
			s->FixedUpdate(dt);
		}

		count++;
	}

	//【AL-3】シーンの FixedUpdate() を呼んだ直後に、覚えている押した瞬間・離した瞬間を消す
	//（固定ステップ1回分だけ見えるようにする。1描画フレームに2回走っても、2回目には見えない）
	RootGameData::input.ConsumeFixedStepEdges();

	//トースト通知はシーンに関係なく毎フレーム更新する（上のシーン限定ループの外側で呼ぶ）
	ToastNotification::Update(dt);
}

//第11週-M2：今のシーンのFrameUpdate()を1フレームにつき1回だけ呼ぶ
void sceneManager::FrameUpdate(void) {

	//今のシーン番号と1フレーム前のシーン番号が違う＝シーン切替が保留中のフレームなので、
	//どのシーンのFrameUpdate()も呼ばない（切替の後片付け・切替後の初期化と、通常の更新が同じフレームで
	//混ざらないようにするため）
	if (RootGameData::gloInt_nowSceneID != RootGameData::gloInt_oldSceneID) {
		return;
	}

	//【第17週-M2-2】Tでタイトルへ戻る（タイトル以外の全シーン共通。各シーンにはTの処理を書かない）
	//今のシーンは、FrameUpdate()を呼ぶのと同じく gloInt_oldSceneID（今表示しているシーン）で見る。文字入力中は止める
	//FrameUpdate()は1描画フレームに1回なので、押した瞬間は今まで通りの GetKeyTrigger() で読む
	//※Debug・Release両方で効く。ポーズメニューを作る時に、Debug限定へ変える（追記メモの申し送り）
	if (RootGameData::gloInt_oldSceneID != SceneID::TITLE &&
		!RootGameData::input.IsGameInputBlockedByUI(UIInputDevice::Keyboard) &&
		RootGameData::input.GetKeyTrigger(VK_T)) {
		RootGameData::gloInt_nowSceneID = SceneID::TITLE; //行き先を変えるだけ（後片付けはシーンの切替の仕組みが行う）
	}

	//Draw()と同じ探し方で、今表示しているシーン（＝gloInt_oldSceneID）のFrameUpdate()を呼ぶ
	uint8_t count = 0;
	for (auto& s : gameDataVector) {
		if (count == RootGameData::gloInt_oldSceneID) {
			s->FrameUpdate();
			break;
		}
		count++;
	}
}

void sceneManager::Draw(void) {

	//今どこのシーンか
	uint8_t count = 0;

	//現在のシーンの番号のものを描画する
	//gameDataVector[RootGameData::gloInt_nowSceneID]->Draw();
	for (auto& s : gameDataVector) {
		//今のシーンID以外だと行わない
		if (count == RootGameData::gloInt_oldSceneID) {
			//gameDataVector[RootGameData::gloInt_nowSceneID]->Update();
			s->Draw();
			break;
		}

		count++;
	}

	//現在のシーンの絵を描き終えた後、その上に重ねてトースト通知を描画する
	ToastNotification::Draw();
}

void sceneManager::Uninit(void) {
	for (auto& s : gameDataVector) {
		s->Uninit();
	}
	gameDataVector.clear();
}

//いわゆるコピー用
//一応ここにも置いておくが、別に必要ではないし、むしろいらない
void sceneManager::SceneTrans(void) {
	//これが最後に必須となる
	RootGameData::gloInt_oldSceneID = RootGameData::gloInt_nowSceneID;
}

