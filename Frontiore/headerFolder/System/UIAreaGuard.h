#pragma once

#include "Vector.h"
#include "../mainHeader//RootGameData.h"

enum enum_UIAreaID {
	UI_AREA_TOP_PALETTE, //エディタの上のテクスチャパレットエリア
	UI_AREA_RIGHT_TAB, //エディタの右のいろいろとしたタブエリア
	UI_AREA_LEFT, //エディタの左のエリア。現状(20260714時点)では無し
	UI_AREA_BOTTOM, //エディタの下のエリア。現状(20260714時点)では無し
	LastUIArea,
};

struct UIAreaData {
	enum_UIAreaID AreaID = LastUIArea; //エリアの識別子
	objPos AreaPos = {}; //エリアの位置
	//シーン間共通じゃ無いので、シーンIDは要らない
};

class UIAreaGuard {
public:
	//追加。リストに新しいエリアを追加する
	void AddArea(enum_UIAreaID id, objPos area);

	//渡された座標が、リスト内のどれかのエリアに入っているかを判定してtrue/falseを返す
	bool IsInsideUIArea(Vector2 screenPos) const; //該当したらtrue

	//各配置の位置。後で範囲の描画の時にデータが必要になるので、一括取得を出来るように
	const std::vector<UIAreaData>& GetAreaList() const { return vecAreaList; };

private:
	std::vector<UIAreaData> vecAreaList;
};

