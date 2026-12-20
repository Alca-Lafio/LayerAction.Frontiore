#pragma once
/*
#include "Data.h" //釣れるものリストとか、釣果リストとかのデータが入っている
#include "Character.h" //キャラクター関係は全部この中にある

class ItemBtnDataList {

	//アイテムのデータと、ボタン位置のリストを取ってきて保管しておく
	//その上で、どのボタンがクリックされたのかを判別するためだけのクラス

private:
	//アイテムデータのリスト
	std::vector<ItemData> ItemList;

	//各釣り竿で釣れるものリスト
	std::vector<RodItem> RodItemList;

	//カテゴリ内のIDリスト
	std::vector<CategoryItem> categoryList;

	//こっちは変えたらバグるので外には出さない
	//結局forで回すから、ここはvectorにしておく
	//enumもあるし
	std::vector<ButtonData> BtnList;

	bool FileLoad_ItemBtn(void); //固定アイテムデータとボタンリストをファイルから取ってくる
	bool FileLoad_result(void); //実際に釣れたかと最大サイズをファイルから取ってくる

public:
	bool FileSave_result(void); //釣果物のデータをファイルに保存する
	bool FileSave_Delete(void); //釣果物のデータを消す。セーブを消す。

	void Init(void);	//初期化
	void Uninit(void);	//終了
	//これは描画も更新も必要ない

	enum_ButtonID ClickButton(void); //どのボタンがクリックされたのか

	//今どのページなのか
	enum_PageID nowPageID = LastPage;

	//ファイルデータを引っ張ってくる
	const ItemData& operator[](ItemDataID i) const {
		return ItemList[i];
	}

	const RodItem& operator[](FishingRodID i) const {
		return RodItemList[i];
	}

	const CategoryItem& operator[](CategoryID i) const {
		return categoryList[i];
	}

	bool AddFishing(ItemDataID ID, float setSize);

	FishingRodID nowRod = ROD_NORMAL;
	//キャラID
	Character::CharactersID nowCharaID = Character::CharactersID::CAESIUS;

};
*/
