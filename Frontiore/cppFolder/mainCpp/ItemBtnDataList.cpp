#include "../../headerFolder/mainHeader/ItemBtnDataList.h"
#include "../../headerFolder/mainHeader/RootGameData.h"

//ファイルをロードする（基本的な釣果物のデータと、ボタンの位置のみ）
//void ItemBtnDataList::FileLoad_ItemBtn(void) {}
//ファイルをロードする（釣果物の成果データのみ）
//void ItemBtnDataList::FileLoad_result(void) {}
//ファイルをセーブする（釣果物の成果データのみ）
//void ItemBtnDataList::FileSave_result(void) {}
/*

void ItemBtnDataList::Init(void) {
	//ファイルをロードする
	FileLoad_ItemBtn();
	FileLoad_result();
}

void ItemBtnDataList::Uninit(void) {

	//データをセーブしておく
	FileSave_result();

	//リストの中身を消しておく
	ItemList.clear();
	RodItemList.clear();
	categoryList.clear();
	BtnList.clear();

}

//どのボタンがクリックされたのか
enum_ButtonID ItemBtnDataList::ClickButton(void) {

	//マウス位置を取得する
	Vector2 mousePos;
	mousePos = RootGameData::input.GetMousePos();//これは元々左上原点なので、そのままで良い

	//ボタンID
	enum_ButtonID nowToolID = LastBtn;

	for (int i = 0; i < LastBtn; i++) {
		//今の画面がなんなのか
		//ここが同じなら次へ
		if (BtnList[i].pageID == nowPageID) {
			//startが左上、endが右下。
			//なので、startの方が値は小さく、endの方が値が大きい
			//次に、現IDのｘ座標内部に居るかを確認
			if (BtnList[i].start.x <= mousePos.x && mousePos.x <= BtnList[i].end.x) {
				//更に、現IDのy座標内部に居るかを確認
				if (BtnList[i].start.y <= mousePos.y && mousePos.y <= BtnList[i].end.y) {
					//いるならここのIDを確保して、以降のループを飛ばす
					//↑飛ばすのはやめてください。リスト内のどれを選択したのかが分かんなくなります
					nowToolID = (enum_ButtonID)i;
				}
			}
		}
		//いないならやらない。上で初期値は決められているから
	}

	//取得したIDを返す
	return nowToolID;
}

//釣れたもののデータをセットする
bool ItemBtnDataList::AddFishing(ItemDataID ID, float setSize) {
	ItemList[ID].FishingCount++;
	if (ItemList[ID].FishingSize < setSize) {
		ItemList[ID].FishingSize = setSize;
		return true;
	}
	return false;
}
*/