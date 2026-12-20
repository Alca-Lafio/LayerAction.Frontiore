#pragma once

#include "../System/cls_Input.h" //キー入力関係
#include "../System/cls_sound.h" //サウンド関係
#include "../System/cls_Camera.h" //カメラ関係
#include "../System/constantFile.h" //様々な場所で使う定数の定義がここで行われている

#include <iostream>
#include <cmath>
#include <array> //std::arrayを使うために必要

#include "Character.h" //キャラクター関係は全部この中にある（何なら「vector」と「object」、<cstdint>もこの中でincludeされている）
#include "CharacterPlayableData.h" //CharacterPlayableDataを使うために必要
#include "ActionTuning.h"          //【AL-1 Act0】ActionTuning（全体共通のアクション調整値）を使うために必要
#include "EnemyTypeDefinition.h"   //【AL-1 Act0】EnemyTypeID・EnemyTypeDefinition（敵の種類の定義表）を使うために必要
#include "../System/TuningRegistry.h" //【AL-1 Act17】TuningRegistry（パラメータ調整の登録簿）を使うために必要（標準ライブラリだけのヘッダー）
#include "AnimationData.h"            //【AL-7 A1】AnimationSet（キャラごとのアニメーションの表）を使うために必要（標準ライブラリだけのヘッダー）

#include "ItemBtnDataList.h" //アイテムリストとか、ボタン配置とかこの辺（何なら<vector>もこの中でincludeされている）

//外部画像マネージャーの前方宣言（第10週-M1）
//RootGameData.hはほぼ全ファイルから読み込まれているため、
//ExternalTextureManager.hをここで直接includeすると、中で読み込んでいるd3d11やComPtrが
//プロジェクト全体に波及してしまう。static メンバの「宣言」は型が不完全でも書けるため、
//前方宣言だけで済ませる（ただしinline staticにする場合は完全な型が要るので不可）
class ExternalTextureManager;

//using namespace std; //え？？要らなくね？？お前
//↑これを使うメインのものである「cin」「cout」「endl」を使っておらず、かつ「string」を使っているのが「FileLoad.cpp」だけな上、そこで宣言されてるから必要ない
//そこ以外で使われている場合も「std::」が記載してあるので要らない

//Initを換える必要があるものを消すときに、何フレーム分残しておくのかの定義
constexpr int FRAME_DELAY = 3;


//シーン状態の宣言のため、「protected」の前に必要
//Scene番号の変数設定と同じ場所での宣言が必要
enum SceneID : uint8_t {
	//ここはシーンクラスの名前をそのまま全文字大文字でおｋ
	//大文字の前は「＿」を付ける
	TITLE,
	MAIN_GAME,
	ITEM_TALK,
	CHARA_LIST,
	EDITOR,

	RESULT, //ステージクリア後の結果表示シーン

	STORY_MAP, //【St3】ストーリーのノードマップ（★後ろに足す＝今までの番号は変えない★）

	BONE_ANIM, //【骨アニメ 詳細シーン】骨アニメ専用のシーン（開発用）

	STORY_EDITOR, //【ストーリーエディタ】会話の JSON を組むシーン（開発用）

	CHARA_SELECT, //【キャラ選択】ステージの前に操作する子を選ぶ（★CHARA_LIST とは別。あちらは中身の無い昔の枠★）


	LastSceneID,//配列数などの判別のためのもの

};

//パネルの方を下にしたらテキスト見えねえだろバカ


//他の私制作クラスを一つの配列に纏めるためだけのクラスの、予定でしたーとだけ
//x「protected」を「public:」ではさんでいる理由としては、「enum」を先に宣言しておかないと変数がエラーになり、「struct」を先に宣言しておかないと関数がエラーになるから
//↑解決しました

class RootGameData
{

public:
	/*　コピペ用


public:
	void Init(void);	//初期化
	void Update(void);	//更新
	void FixedUpdate(float dt); //時間が必要な方の更新
	void Draw(void);	//描画
	void Uninit(void);	//終了

	void SceneTrans(void);//シーン遷移時の実行(初期化)

private:

protected:

	*/

	void Init(HWND& hWnd);	//初期化
	virtual void Init(void);	//初期化
	virtual void Update(void);	//更新
	virtual void FixedUpdate(float dt); //シーンの時間が必要な方の更新
	void Update(float dt);

	//第11週-M2：1フレームにつき必ず1回だけ呼ばれる更新（不50・作1）
	//FixedUpdate()は固定タイムステップの都合で1フレームに0回〜N回呼ばれることがあるため、
	//「必ず1回」を要求する処理（エディタの入力処理等）はこちらへ置く
	//既定では何もしない（オーバーライドしないシーンには影響が無い）
	virtual void FrameUpdate(void) {}

	virtual void Draw(void);	//描画
	virtual void Uninit(void);	//終了

	//仮想デストラクタ（第10週-M1 ステップ0.6）
	//シーンはsceneManagerの中で unique_ptr<RootGameData> として持たれ、基底クラスのポインタで削除される
	//virtualでないと派生クラス（sceneEditor等）のメンバのデストラクタが呼ばれず、未定義動作になる
	//中身はコンパイラが作る既定のものでよいので = default にする
	virtual ~RootGameData() = default;

	void TrashData(void); //MainGaame内での削除

	//xシーンマネージャーを設定したことにより、不要となりました
	//嘘です要りますすみません
	virtual void SceneTrans(void);//シーン遷移時の実行(初期化)
	virtual void SceneTrans_After(void); //シーンから変更する時に実行する必要があるもののコード

	//角度の事前計算
	inline void initializeTrigTables(void);

	//クリック位置の取得で外部で使うので、publicでやる
	static cls_Input input;

	static cls_Sound sound;

	static cls_Camera camera;

	//外部画像フォルダの画像をSRV化して保持するマネージャー（第10週-M1）
	//アプリ起動中ずっと1つだけ存在する想定なので、他のシステム系staticメンバと同じ形にする
	//★inlineは付けない（前方宣言のままで完結させるため。付けるとここで完全な型が要求される）
	static ExternalTextureManager externalTextures;

	//キャラ配置
	//よくよく考えたら最終的にいろんなところでこいつら使うわ
	//なので「PazzleField」クラスから移動させました
	//この「RootGameData」クラスでは、「Init」と「Uninit」を使っておけば問題ない
	//「Draw」関数や「Updata」関数は、使うクラス内で実行させる
	static std::vector<Character> charaData; //[Character::CharactersID::RandomCharaID]ちなみに全員で26人
	//キャラID
	//static Character::CharactersID CharaID;
	//キャラごとの物理・攻撃・見た目パラメータのデフォルトテーブル（26人分）
	static std::array<CharacterPlayableData, Character::RandomCharaID> playableData;

	//【AL-1 Act0】全体共通のアクション調整値（無敵時間・撃破吹っ飛び等）
	//キャラ・敵の種類に依存しない値。既定値は ActionTuning のメンバ初期化子のまま
	static ActionTuning actionTuning;

	//【AL-1 Act0】敵の種類の定義表（種類の数だけの配列）
	//★起動後に要素数を変えないこと（Act17の登録簿が要素の住所を持つため）★
	//番号から取り出す時は、直接添字を使わず GetEnemyTypeDefinition() を通す（範囲外の守りがあるため）
	static std::array<EnemyTypeDefinition, static_cast<size_t>(EnemyTypeID::Count)> enemyTypeDefinitions;

	//【AL-1 Act17】パラメータ調整の登録簿（キー・値の場所・既定値・範囲・表示名・単位の一覧）
	//リリースビルドにも入れる（起動時にCSVを読むのに使うため）。F8の窓は開発ビルドのみ
	static TuningRegistry tuningRegistry;

	//【AL-7 A1】キャラごとのアニメーションの表（26人分。playableData と同じ並び）
	//起動時（Init() の最後、Act17のCSV読込の後）に、asset/bin/data/Animation/<キャラ名>.json から読む
	//★描く時に毎回この表を引く★（コピーして持たない。A2での編集がその場で効くように）
	static std::array<AnimationSet, Character::RandomCharaID> animationSets;

protected:


	//分かりやすいようにするため、「static」のものは（「RootGameData」での使用ではない限り、）「RootGameData::」を必須とする！！
	//つまり、
	// 【「static」変数は、使用時に変数名の前に「RootGameData::」を必ずつけてね～】
	//【ただし、「RootGameData」クラス内で使う場合はつけなくて良いよ？】
	// って話
	//いいタイミングなのでinputも含めます

	//読み込みの利便性や循環参照等の関係で、ココで設定しておく必要がある
	static SceneID gloInt_nowSceneID; //今のScene番号
	static SceneID gloInt_oldSceneID; //１フレーム前のScene番号


	static float fsin[MAX_ANGLE]; // sin(角度)の事前計算テーブル
	static float fcos[MAX_ANGLE]; // cos(角度)の事前計算テーブル


	//アイテム、ボタンのリスト
	//static ItemBtnDataList ItemBtnData;

	//描画オブジェクト削除に関するもの
	static int frameIndex;
	//Initを換える必要があるものを消す
	static std::vector<cls_Object*> vecObj_Destroy[FRAME_DELAY];

	//現在テストプレイ中かどうか
	static bool gloBool_isTestPlayMode;

	//【第15週-M0】シーンをまたいで持ち越す値（アプリ起動中だけ覚える。ファイルには保存しない）
	//置き場所の理由：シーンのメンバに置くと「シーンのオブジェクトが切り替えで消えない」ことに頼ることになるため（設計判断ログ 2026/10/14）
	//エディタの覚えた画面位置（テストプレイへ出る直前のカメラ位置。sceneEditor が出る時に書き、戻った時に読む）
	static Vector3 gloVec3_editorCameraPos;
	//上の値が有効か（覚えているかの印。読んだら下ろす）
	static bool gloBool_hasEditorCameraPos;
	//テストプレイでクリアした時に、自動でエディタへ戻るか（エディタのチェックボックス。初期値はオフ＝今まで通り遊び続ける）
	static bool gloBool_returnToEditorOnClear;

	//読み込みの利便性や循環参照等の関係で、ココで設定しておく必要がある


};


