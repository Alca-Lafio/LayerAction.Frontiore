#include "../../headerFolder/mainHeader/Character.h"

void Character::Init(CharactersID charaID) {

	//全ての画像の分類法は同じなので、先に固定値変数として定義しておく
	//そうすると、画像分割が増えたときに、ココの部分を変えるだけでよくなるため
	__int8 splitX = 1, splitY = 2;//10,4

	//ここでは、本来のID順というか普段の順番に戻しておく
	//詳細なメモは「Character.h」に書いてあったりする
	switch (charaID) {
	case NOIR:			//０１
		characters.Init("asset/image/Characters_Folder/01_dotSAYA-NOIR.png", splitX, splitY);
		HitPos = { 0.0f,0.0f };
		HitSize = { 0.0f,0.0f };
		break;
	case BLANCHE:		//０４あるいは２６
		characters.Init("asset/image/Characters_Folder/04_dotSUMIKA-BLANCHE.png", splitX, splitY);
		HitPos = { 0.0f,0.0f };
		HitSize = { 0.0f,0.0f };
		break;
	case LILA:			//０５あるいは０２
		characters.Init("asset/image/Characters_Folder/05_dotHINA-LILA.png", splitX, splitY);
		HitPos = { 0.0f,0.0f };
		HitSize = { 0.0f,0.0f };
		break;
	case ROT:			//０６あるいは０３
		characters.Init("asset/image/Characters_Folder/06_dotKAORU-ROT.png", splitX, splitY);
		HitPos = { 0.0f,0.0f };
		HitSize = { 0.0f,0.0f };
		break;
	case RUBORVINI:		//２０あるいは０４
		characters.Init("asset/image/Characters_Folder/20_dotMIU-RUBORVINI.png", splitX, splitY);
		HitPos = { 0.0f,0.0f };
		HitSize = { 0.0f,0.0f };
		break;
	case AZUR:			//０７あるいは０５
		characters.Init("asset/image/Characters_Folder/07_dotYUKI-AZUR.png", splitX, splitY);
		HitPos = { 0.0f,0.0f };
		HitSize = { 0.0f,0.0f };
		break;
	case VERDE:			//０８あるいは０６
		characters.Init("asset/image/Characters_Folder/08_dotYUKINO-VERDE.png", splitX, splitY);
		HitPos = { 0.0f,0.0f };
		HitSize = { 0.0f,0.0f };
		break;
	case ARGENTO:		//０９あるいは０７
		characters.Init("asset/image/Characters_Folder/09_dotRITSU-ARGENTO.png", splitX, splitY);
		HitPos = { 0.0f,0.0f };
		HitSize = { 0.0f,0.0f };
		break;
	case JAUNE:			//１０あるいは０８
		characters.Init("asset/image/Characters_Folder/10_dotEMA-JAUNE.png", splitX, splitY);
		HitPos = { 0.0f,0.0f };
		HitSize = { 0.0f,0.0f };
		break;
	case LINTEUS:		//２４あるいは０９
		characters.Init("asset/image/Characters_Folder/24_dotKASUMI-LINTEUS.png", splitX, splitY);
		HitPos = { 0.0f,0.0f };
		HitSize = { 0.0f,0.0f };
		break;
	case BRUNO:			//１１あるいは１０
		characters.Init("asset/image/Characters_Folder/11_dotMIO-BRUNO.png", splitX, splitY);
		HitPos = { 0.0f,0.0f };
		HitSize = { 0.0f,0.0f };
		break;
	case ORANGE:		//１２あるいは１１
		characters.Init("asset/image/Characters_Folder/12_dotFUMINO-ORANGE.png", splitX, splitY);
		HitPos = { 0.0f,0.0f };
		HitSize = { 0.0f,0.0f };
		break;
	case PALE_BLUE:		//０２あるいは１２
		characters.Init("asset/image/Characters_Folder/02_dotSHIZUKA-PALE-BLUE.png", splitX, splitY);
		HitPos = { 0.0f,0.0f };
		HitSize = { 0.0f,0.0f };
		break;
	case VERMILION:		//１３
		characters.Init("asset/image/Characters_Folder/13_dotCHISATO-VERMILION.png", splitX, splitY);
		HitPos = { 0.0f,0.0f };
		HitSize = { 0.0f,0.0f };
		break;
	case CHAIR:			//１４
		characters.Init("asset/image/Characters_Folder/14_dotYUZU-CHAIR.png", splitX, splitY);
		HitPos = { 0.0f,0.0f };
		HitSize = { 0.0f,0.0f };
		break;
	case CAESIUS:		//０３あるいは１５
		//characters.Init("asset/image/Characters_Folder/03_dotKEI-CAESIUS.png", 10, 4/*splitX, splitY*/);
		characters.Init("asset/image/Characters_Folder/03_dotKEI-CAESIUS.png", splitX, splitY);
		HitPos = { 0.0f,0.0f };
		HitSize = { 0.0f,0.0f };
		break;
	case AURUM:			//１５あるいは１６
		characters.Init("asset/image/Characters_Folder/15_dotSUBARU-AURUM.png", splitX, splitY);
		HitPos = { 0.0f,0.0f };
		HitSize = { 0.0f,0.0f };
		break;
	case TRASPARENZA:	//１９あるいは１７
		characters.Init("asset/image/Characters_Folder/19_dotCHIZURU-TRASPARENZA.png", splitX, splitY);
		HitPos = { 0.0f,0.0f };
		HitSize = { 0.0f,0.0f };
		break;
	case INDIGO_VIOLET:	//２３あるいは１８
		characters.Init("asset/image/Characters_Folder/23_dotMINATO-INDIGO-VIOLET.png", splitX, splitY);
		HitPos = { 0.0f,0.0f };
		HitSize = { 0.0f,0.0f };
		break;
	case RUBICUNDULUS:	//２５あるいは１９
		characters.Init("asset/image/Characters_Folder/25_dotTSUMUGI-RUBICUNDULUS.png", splitX, splitY);
		HitPos = { 0.0f,0.0f };
		HitSize = { 0.0f,0.0f };
		break;
	case CERULEAN:		//２６あるいは２０
		characters.Init("asset/image/Characters_Folder/26_dotIBUKI-CERULEAN.png", splitX, splitY);
		HitPos = { 0.0f,0.0f };
		HitSize = { 0.0f,0.0f };
		break;
	case KYUANOS:		//１６あるいは２１
		characters.Init("asset/image/Characters_Folder/16_dotSAORI-KYUANOS.png", splitX, splitY);
		HitPos = { 0.0f,0.0f };
		HitSize = { 0.0f,0.0f };
		break;
	case AMBRE:			//１７あるいは２２
		characters.Init("asset/image/Characters_Folder/17_dotSATOMI-AMBRE.png", splitX, splitY);
		HitPos = { 0.0f,0.0f };
		HitSize = { 0.0f,0.0f };
		break;
	case CREMISI:		//１８あるいは２３
		characters.Init("asset/image/Characters_Folder/18_dotAYANO-CREMISI.png", splitX, splitY);
		HitPos = { 0.0f,0.0f };
		HitSize = { 0.0f,0.0f };
		break;
	case VERT_CLAIR:	//２１あるいは２４
		characters.Init("asset/image/Characters_Folder/21_dotMIYABI-VERT-CLAIR.png", splitX, splitY);
		HitPos = { 0.0f,0.0f };
		HitSize = { 0.0f,0.0f };
		break;
	case CALENDULA:		//２２あるいは２５
		characters.Init("asset/image/Characters_Folder/22_dotCHIKAGE-CALENDULA.png", splitX, splitY);
		HitPos = { 0.0f,0.0f };
		HitSize = { 0.0f,0.0f };
		break;
	default:
		//これでココが実行されるようなら、不正か未実装かの二択だよ本当に
		break;
	}

	//共通処理
	characters.SetPos(MakeFloat3(100.0f, -200.0f, 0.0f));
	characters.SetSize(DefaultSize);
	characters.SetAngle(0.0f);
	characters.SetColor("#ffffff");

	backGround.Init("asset/image/ui/panel.png");
	backGround.SetPos(MakeFloat3(100.0f, -200.0f, 0.0f));
	backGround.SetSize(MakeFloat3(HitSize.x, HitSize.y, 0.0f));
	backGround.SetColor("#947e65");

	//todo 全員描き終えないと、当たり判定の設定は無理だぞ

}
/**/
void Character::Update(void) {

}

//キャラクターって実際にはDraw関数居るんか？
//まぁいるんやろうなぁ……
void Character::Draw(void) {
	backGround.Draw();
	characters.Draw();

}

void Character::Uninit(void) {
	characters.Uninit();
}


void Character::SetPos(Vector3 pos) {
	characters.SetPos(pos);
	backGround.SetPos(pos + HitPos);
}

void Character::SetSize(Vector3 size) {
	characters.SetSize(size);
	//backGround.SetSize(size);
}

void Character::SetAngle(float a) {
	characters.SetAngle(a);
}

void Character::SetColor(Vector4 color) {
	characters.SetColor(color);
}

//【第16週-M2】板の見せ方Bの希望を、立ち絵と背景の両方へ同じ値で設定する
void Character::SetWantsBillboard(bool wantsBillboard) {
	characters.SetWantsBillboard(wantsBillboard);
	backGround.SetWantsBillboard(wantsBillboard);
}

void Character::SetAnimation(EmoteID emoteID) {

	//表情自体は全て同じ
	switch (emoteID) {
	case Character::Emote_NORMAL:
		characters.numU = 0;
		characters.numV = 0;
		break;
	case Character::Emote_BLINK_1:
		characters.numU = 1;
		characters.numV = 0;
		break;
	case Character::Emote_BLINK_2:
		characters.numU = 2;
		characters.numV = 0;
		break;
	case Character::Emote_JOY:
		characters.numU = 3;
		characters.numV = 0;
		break;
	case Character::Emote_HAPPINESS:
		characters.numU = 4;
		characters.numV = 0;
		break;
	case Character::Emote_WORRIES:
		characters.numU = 5;
		characters.numV = 0;
		break;
	case Character::Emote_SORROW:
		characters.numU = 6;
		characters.numV = 0;
		break;
	case Character::Emote_ANGER:
		characters.numU = 7;
		characters.numV = 0;
		break;
	case Character::Emote_QUESTION:
		characters.numU = 8;
		characters.numV = 0;
		break;
	case Character::Emote_SURPRISED_WHITE:
		characters.numU = 9;
		characters.numV = 0;
		break;
	case Character::Emote_SURPRISED_FA:
		characters.numU = 9;
		characters.numV = 2;
		break;
	case Character::LastAnimationID:
	default:
		break;
	}

	//左右の話もある
	characters.numV += (int)Right;

}

void Character::SetDirection(bool SetRight) {
	//右向きかどうか
	Right = SetRight;

	//キャラの向きをとりあえず左にする
	characters.numV = characters.numV - ((int)characters.numV % 2);

	//これで向きが適応される
	characters.numV += (int)Right;
}

Character::CharactersID Character::GetIDPermutation(int id, FrontiorePermutation PerFID) const {

	CharactersID retID = CharactersID::NOIR;

	//範囲制限。
	// RandomCharaID以上か、０より下ならID的にも配列的にも範囲外なので適当に０でも返しとく
	//すまんノワール、許せ。長女だろ君
	if (id < 0 || static_cast<int>(CharactersID::RandomCharaID) <= id)
		return retID;

	//メンバーは２５人なんで、１減らす
	size_t DesID = static_cast<int>(CharactersID::RandomCharaID) - 1;
	//ここでDesIDからid分を引くと逆順になる
	DesID = DesID - static_cast<CharactersID>(id);

	switch (PerFID)
	{
	case Character::PerF_DEFAULT:
		//DEFAULTなら変更なし
		//つかやるなよこれは
		retID = static_cast<CharactersID>(id);
		break;
	case Character::PerF_DEFAULT_Des:
		//DEFAULTでdesなら本来の順番の逆
		retID = static_cast<CharactersID>(DesID);
		break;
	case Character::Per_NORMAL:
		//本来のID順
		retID = FrontioreID[static_cast<size_t>(id)];
		break;
	case Character::Per_NORMAL_Des:
		//本来のID順の、逆順
		retID = FrontioreID[DesID];
		break;
	case Character::Per_HEIGHT_Asc:
		//身長順。低い方から高い方
		retID = FrontioreHEIGHT_AscD[static_cast<size_t>(id)];
		break;
	case Character::Per_HEIGHT_Des:
		//身長順。高い方から低い方
		retID = FrontioreHEIGHT_AscD[DesID];
		break;
	default:
		break;
	}

	return retID;
}

//【第17週-追加】元の大きさを返すだけ（値は変えない）
Vector3 Character::GetDefaultSize(void) const {
	return DefaultSize;
}
