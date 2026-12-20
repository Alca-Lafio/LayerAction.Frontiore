#pragma once

//#include "../Object.h" //オブジェクト表示等々
#include "../System/cls_Object.h" //オブジェクト表示等々	の改造版コード
#include "../System/Vector.h" //vector関係

#include <cstdint> //int8_tを使うために必要

//キャラクターデータの保存
//プレイヤーデータというか、実際のゲーム時はここからデータを取る
//characterって実際「RootGameData」との関係性が「Vector」以外無くない？？
//「Vector」分けるか……

class Character
{

public:
	//本来の順番とは違うから、間違えないようにこの基底クラスにIDと名前を紐付けて設定しておきます
	//これなら例えその後、ここの順番を変えたとしても、処理の順番は変わっても、キャラが変わるような変なことにはならないハズ！！
	//どの順番でも「NOIR」が最初の[１]あるいは[０]なのは変わらないし、まあ大丈夫でしょ
	//１スタートなのはもう勘弁してくれ
	//以下の名前の意味については「TitleVersion.h」を参照
	enum CharactersID : uint8_t {
		NOIR = 0,
		PALE_BLUE,
		CAESIUS,
		BLANCHE,
		LILA,
		ROT,
		AZUR,
		VERDE,
		ARGENTO,
		JAUNE,
		BRUNO,
		ORANGE,
		VERMILION,
		CHAIR,
		AURUM,
		KYUANOS,
		AMBRE,
		CREMISI,
		TRASPARENZA,
		RUBORVINI,
		VERT_CLAIR,
		CALENDULA,
		INDIGO_VIOLET,
		LINTEUS,
		RUBICUNDULUS,
		CERULEAN,

		//ここでこれを追加しておくことで、後々、取得配列などが楽になる
		RandomCharaID,
	};
	//CharactersID charactersID;

	enum EmoteID : uint8_t {
		Emote_NORMAL,
		Emote_BLINK_1,
		Emote_BLINK_2,
		Emote_JOY,
		Emote_HAPPINESS,
		Emote_WORRIES,
		Emote_SORROW,
		Emote_ANGER,
		Emote_QUESTION,
		Emote_SURPRISED_WHITE,
		Emote_SURPRISED_FA,

		//ここでこれを追加しておくことで、後々、取得配列などが楽になる
		LastAnimationID,
	};

	enum FrontiorePermutation : uint8_t {
		PerF_DEFAULT, //そのままの形式
		PerF_DEFAULT_Des, //そのままの形式の逆順
		Per_NORMAL, //通常の順番、あるいは本来の順番
		Per_NORMAL_Des, //通常の順番、あるいは本来の順番の逆順
		Per_HEIGHT_Asc, //1 -> 26　身長順、低い方から高い方
		Per_HEIGHT_Des, // 26 -> 1　身長順、高い方から低い方
	};

	void Init(CharactersID charaID);	//初期化
	void Update(void);	//更新
	void Draw(void);	//描画
	void Uninit(void);	//終了

	void SetPos(Vector3 pos = { 0.0f,0.0f,0.0f });

	void SetSize(Vector3 size);
	void SetAngle(float a);
	void SetColor(Vector4 color);

	//【第16週-M2】板の見せ方B（足元を軸にカメラへ起こす）を希望するかを、立ち絵（characters）と背景（backGround）の両方へ同じ値で設定する
	//★キャラデータは全シーン共有なので、印はキャラ一覧の画面などにも残る★（Bは透視投影で描く時だけ効くので、正射影の画面には何も起きない）
	void SetWantsBillboard(bool wantsBillboard);

	void SetAnimation(EmoteID emoteID);
	void SetDirection(bool SetRight = false);

	//特定の順番でIDを取得する
	CharactersID GetIDPermutation(int id, FrontiorePermutation PerFID) const;

	//【第17週-追加】元の大きさ（DefaultSize）を返すだけ。タイトルで変えた大きさを戻すために使う
	Vector3 GetDefaultSize(void) const;

private:
	cls_Object characters;
	cls_Object backGround;

	//今のエモート
	EmoteID nowEmote = EmoteID::Emote_NORMAL;
	//今の向き
	bool Right = false;
	//瞬きのカウント
	int blinkCounter = 0;

	//当たり判定（96*192サイズ版）
	Vector2 HitPos = { 0.0f,0.0f };
	Vector2 HitSize = { 0.0f,0.0f };

	Vector3 DefaultSize = { 96.0f,192.0f,0.0f };

	//通常順
	const std::vector<CharactersID> FrontioreID = {
		NOIR, BLANCHE, LILA, ROT, RUBORVINI, AZUR, VERDE,
		ARGENTO, JAUNE, LINTEUS, BRUNO, ORANGE,
		PALE_BLUE, VERMILION, CHAIR, CAESIUS,
		AURUM, TRASPARENZA, INDIGO_VIOLET, RUBICUNDULUS, CERULEAN,
		KYUANOS, AMBRE, CREMISI, VERT_CLAIR, CALENDULA
	};
	//身長順、低い方から
	const std::vector<CharactersID> FrontioreHEIGHT_AscD = {
		CAESIUS, PALE_BLUE, AURUM, INDIGO_VIOLET, ROT,
		RUBICUNDULUS, VERMILION, VERDE, VERT_CLAIR, RUBORVINI,
		TRASPARENZA, CREMISI, JAUNE, CHAIR, LINTEUS,
		ARGENTO, KYUANOS, AMBRE, CERULEAN, ORANGE,
		AZUR, CALENDULA, BRUNO, LILA, BLANCHE, NOIR
	};

};

/*
・下のは、enumSwitch文の場合、本来のID順に戻しておきたいためのコピペ用
・BLANCHEだけ本当に2か26かが分かりづらくて困る
　並べたら二人目なくせに、なんでID順だと最後なんだこの人
　厳密には最後というか、「１-２」みたいな感じ
　他のメンバーも、実際は「１-１」、「２-１」みたいなもので、あくまでも「チームID」順だからおかしくなるんだよなこれ


	//ここでは、本来のID順というか普段の順番に戻しておく
	//詳細なメモは「RootGameData.h」に書いてあったりする
	switch (charaID) {
	case NOIR:			//０１
		break;
	case BLANCHE:		//０４あるいは２６
		break;
	case LILA:			//０５あるいは０２
		break;
	case ROT:			//０６あるいは０３
		break;
	case RUBORVINI:		//２０あるいは０４
		break;
	case AZUR:			//０７あるいは０５
		break;
	case VERDE:			//０８あるいは０６
		break;
	case ARGENTO:		//０９あるいは０７
		break;
	case JAUNE:			//１０あるいは０８
		break;
	case LINTEUS:		//２４あるいは０９
		break;
	case BRUNO:			//１１あるいは１０
		break;
	case ORANGE:		//１２あるいは１１
		break;
	case PALE_BLUE:		//０２あるいは１２
		break;
	case VERMILION:		//１３
		break;
	case CHAIR:			//１４
		break;
	case CAESIUS:		//０３あるいは１５
		break;
	case AURUM:			//１５あるいは１６
		break;
	case TRASPARENZA:	//１９あるいは１７
		break;
	case INDIGO_VIOLET:	//２３あるいは１８
		break;
	case RUBICUNDULUS:	//２５あるいは１９
		break;
	case CERULEAN:		//２６あるいは２０
		break;
	case KYUANOS:		//１６あるいは２１
		break;
	case AMBRE:			//１７あるいは２２
		break;
	case CREMISI:		//１８あるいは２３
		break;
	case VERT_CLAIR:	//２１あるいは２４
		break;
	case CALENDULA:		//２２あるいは２５
		break;
	default:
		//これでココが実行されるようなら、不正か未実装かの二択だよ本当に
		break;
	}


☆名前……？
色	名前	読み
---	---	---
黒	終冥紗夜	しゅうめい さや
白	白証澄香	はくしょう すみか
紫	紫苑雛	しおん ひな
赤	擬薔薫	ぎしょう かおる
バーガンディ	胡蝶美羽	こちょう みう
青	藍焔優希	らんえん ゆうき
緑	霜蔓雪乃	そうまん ゆきの
銀	風漣律	ふうれん りつ
黄	陶彩絵麻	とうさい えま
榛	蜃楼霞	しんろう かすみ
茶	雷導澪	らいどう みお
橙	刻銘文乃	こくめい ふみの
水	水縹静	みはなだ しずか
朱	解奇千里	かいき ちさと
薄橙	饗味柚	きょうみ ゆず
灰	星救継	せいきゅう けい
金	焦天昴	しょうてん すばる
常磐緑	閲翼千鶴	えつよく ちづる
シアン	蒼溟湊	そうめい みなと
撫子	縁糸紬	えにし つむぎ
天色	衛天伊吹	えいてん いぶき
瑠璃	縫魂沙織	ほうこん さおり
琥珀	心謀聡美	しんぼう さとみ
深紅	緋臣彩乃	ひしん あやの
萌黄	巡嵐雅	じゅんらん みやび
山吹	釈鎖千景	しゃくさ ちかげ

*/