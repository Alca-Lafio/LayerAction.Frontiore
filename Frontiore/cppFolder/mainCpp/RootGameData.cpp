#include "../../headerFolder/mainHeader/RootGameData.h"

#include "../../headerFolder/System/ExternalTextureManager.h"
//RootGameData.hは前方宣言だけなので、メンバ関数（Init/Uninit）を実際に呼ぶにはここで中身の宣言が要る
#include "../../headerFolder/System/Renderer.h"
//Renderer::GetDevice()を使うため
#include "../../headerFolder/System/ConsoleLogger.h" //【AL-1 Act0】GetEnemyTypeDefinition()の範囲外ログに使う
#include "../../headerFolder/mainHeader/TuningParamRegistration.h" //【AL-1 Act17】RegisterAllTuningParams()を使うために必要

//staticに必要な記載
cls_Input RootGameData::input; //キー入力
cls_Sound RootGameData::sound; //サウンド
cls_Camera RootGameData::camera; //カメラ
ExternalTextureManager RootGameData::externalTextures; //外部画像マネージャー（第10週-M1）

float RootGameData::fsin[MAX_ANGLE] = { 0 }; //泡挙動の計算のための事前テーブル
float RootGameData::fcos[MAX_ANGLE] = { 0 }; //泡挙動の計算のための事前テーブル

SceneID RootGameData::gloInt_nowSceneID = TITLE;//今のシーンのID
SceneID RootGameData::gloInt_oldSceneID = LastSceneID;	//１フレーム前のシーンのID

std::vector<Character> RootGameData::charaData; //[Character::CharactersID::RandomCharaID]ちなみに全員で26人
std::array<CharacterPlayableData, Character::RandomCharaID> RootGameData::playableData;
ActionTuning RootGameData::actionTuning; //【AL-1 Act0】全体共通のアクション調整値（既定値はメンバ初期化子）
std::array<EnemyTypeDefinition, static_cast<size_t>(EnemyTypeID::Count)> RootGameData::enemyTypeDefinitions; //【AL-1 Act0】敵の種類の定義表
TuningRegistry RootGameData::tuningRegistry; //【AL-1 Act17】パラメータ調整の登録簿
std::array<AnimationSet, Character::RandomCharaID> RootGameData::animationSets; //【AL-7 A1】キャラごとのアニメーションの表

int RootGameData::frameIndex = 0;
std::vector<cls_Object*> RootGameData::vecObj_Destroy[FRAME_DELAY];//Initを換える必要があるものを消す

bool RootGameData::gloBool_isTestPlayMode = false;

//【第15週-M0】シーンをまたいで持ち越す値（アプリ起動中だけ。ファイルには保存しない）
Vector3 RootGameData::gloVec3_editorCameraPos = { 0.0f, 0.0f, 0.0f }; //エディタの覚えた画面位置（既定は原点）
bool RootGameData::gloBool_hasEditorCameraPos = false;              //覚えているかの印
bool RootGameData::gloBool_returnToEditorOnClear = false;           //クリアしたらエディタへ戻る（初期値オフ）


void RootGameData::Init(HWND& hWnd) {
	Init();
	// ウィンドウ作成後に一度だけ呼ぶ
	input.RegisterRawInput(hWnd);

	//外部画像マネージャーの初期化（第10週-M1）
	//Init(void)ではなくこちらに置く理由：Init(HWND&)はアプリ起動時に1回だけ呼ばれることが確実だから。
	//Init(void)はvirtualでシーン側がオーバーライドしており、将来シーンから呼ばれても
	//外部画像が二重に読み込まれないよう、確実な方に置いておく
	//（Renderer::RendererInit()はGame::Init()内でこれより先に呼ばれているため、
	//　この時点でデバイスは必ず存在している）
	externalTextures.Init(Renderer::GetDevice());
}

void RootGameData::Init(void)
{
	srand((unsigned int)time(NULL)); // 現在時刻の情報で初期化

	//角度の事前計算
	initializeTrigTables();

	//サウンドの初期化
	sound.Init();

	//カメラの初期化
	camera.Init();

	//キャラのInitを行う
	charaData.resize(Character::RandomCharaID);
	for (int i = 0; i < Character::RandomCharaID; i++) {
		charaData[i].Init((Character::CharactersID)i);
	}

	//キャラの物理・攻撃・見た目パラメータ（デフォルトテーブル）を構築する
	for (int i = 0; i < Character::RandomCharaID; i++) {
		playableData[i].Init((Character::CharactersID)i);
	}

	//【AL-1 Act0】敵の種類の定義表を構築する（playableDataの後）
	//今は Default だけで、メンバ初期化子の値（移す前の定数の値）がそのまま既定値になるため、特に何もしない
	//将来、敵の種類を足した時は、ここで種類ごとの値を入れる
	//例：enemyTypeDefinitions[static_cast<size_t>(EnemyTypeID::○○)].attackRange = 8.0f;

	//actionTuning はメンバ初期化子の値のまま（ここでは何もしない）

	//【AL-1 Act17】調整値を登録簿へ登録し、締め切る（既定値＝この時点の値）
	//★この後で playableData・comboData.steps・enemyTypeDefinitions の要素数を変えないこと★
	RegisterAllTuningParams();

	//【AL-1 Act17】CSVを読む（全部既定のまま → ファイルの行だけ上書き）
	//リリースビルドでも読む（#ifdef で囲まない）
	tuningRegistry.LoadCsv(TUNING_CSV_PATH);

	//【AL-7 A1】26人分のアニメーションファイルを読む（Act17のCSVとは別の道。登録簿には乗せない）
	//リリースビルドでも読む（アニメーションの再生はリリースでも動く）
	LoadAllAnimationSets();

}

void RootGameData::Update(void) {
	//input.Update();
	//こっちの中身は必要がなくなった
}

void RootGameData::FixedUpdate(float dt) {}

void RootGameData::Update(float dt) {
	input.Update();
	sound.Update(dt);
	camera.Update(dt, input);

}

void RootGameData::Draw(void) {
	//background.Draw();
}

void RootGameData::Uninit(void) {

	//外部画像マネージャーの終了（第10週-M1）
	//RootGameData::Uninit()はGame::Uninit()内でRendererより先に呼ばれる想定
	//（Rendererが先に消えてしまうと、SRVを解放しようにもデバイスが無い状態になる）
	externalTextures.Uninit();

	sound.Uninit();
	camera.Uninit();

	//background.Uninit();

	//キャラデータの削除
	for (int i = 0; i < Character::RandomCharaID; i++) {
		charaData[i].Uninit();
	}
	charaData.clear();

}

//毎ループでぶっ壊す
void RootGameData::TrashData(void) {
	frameIndex = (frameIndex + 1) % FRAME_DELAY;

	for (auto* obj : vecObj_Destroy[frameIndex]) {
		obj->Uninit();   // VertexBuffer / SRV など解放
	}
}

//いわゆるコピー用
//ポインタでシーンの管理をやろうと思ったら必要になった
//中身は万が一のストッパー要因的な、あるいはシーン切り替えでの初期化事項的な
void RootGameData::SceneTrans(void) {

	//カメラのスクロールの許可を取り消す
	RootGameData::camera.SetScroll(false);
	RootGameData::camera.SetDragScroll(false);

	//これが最後に必須となる
	RootGameData::gloInt_oldSceneID = RootGameData::gloInt_nowSceneID;
}

//このシーンから変えるとき、これを実行する必要アリ
void RootGameData::SceneTrans_After() {
	//多分、メインゲームでしか使わないので、必要ないといえば必要ない。
}


inline void RootGameData::initializeTrigTables(void) {
	for (int i = 0; i < MAX_ANGLE; ++i) {
		float rad = i * 3.14159265f / 180.0f;
		fsin[i] = std::sin(rad);
		fcos[i] = std::cos(rad);
	}
}

//【AL-1 Act0】番号から敵の種類の定義を取り出す
//範囲外の番号なら Default の定義を返してログを出す（参照先が空の状態を作らない）
const EnemyTypeDefinition& GetEnemyTypeDefinition(EnemyTypeID id) {
	//enum class は自動で整数にならないので、添字に使うために size_t へ変換する
	size_t index = static_cast<size_t>(id);

	//番兵（Count）以上なら範囲外
	if (index >= static_cast<size_t>(EnemyTypeID::Count)) {
		ConsoleLogger::LogF("[EnemyType] 範囲外の敵の種類の番号です（番号={}）。Defaultの定義を使います。", index);
		return RootGameData::enemyTypeDefinitions[static_cast<size_t>(EnemyTypeID::Default)];
	}

	//範囲内ならその種類の定義を返す（const参照なのでコピーは作らない）
	return RootGameData::enemyTypeDefinitions[index];
}

