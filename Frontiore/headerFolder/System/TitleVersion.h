#pragma once

//タイトルのテキストの型のため
#include <Windows.h>

//アイコンのIDを呼び出す関係で使う
#include "../resource.h"

//ウィンドウアイコンのID 詳細は「resource.h」と「StackLack.Colors.rc」から
#define WINDOW_ICON_ID (IDI_ICON1)



//タイトルを保管するファイル
// バージョンが変わる度にわざわざ書き直すのも面倒だし、各バージョンの更新点みたいなのも書いておきたいから「sound.h」を参考にして生まれたファイル
//各バージョンの更新点を纏める時に便利だと思われ

//バージョンごとの違いみたいなのや、小噺なども書く予定

	//タイトル、あるいウィンドウ名


//todo バージョンアップは人力ぞ　一区切りごとに上げてってね　忘れるなよマジで


//ドット「.」はアンダーバー「_」で代用する
//タイトルID的なものかつ、呼び出しを楽にするためのもの(？)
enum GAME_Version {
	ver_0_1,
	ver_0_2,

	lastVersion,
};

//タイトル構造体の定義
struct TitleText {
	LPCWSTR text;
};

//タイトル構造体の中身定義ことタイトル設定
constexpr const TitleText title[lastVersion] = {
	L".Frontiore_ver.0.1",
	/*
	ベース。
	*/
	L"ActionGame.Frontiore_ver.0.2",
	/*
	プロトタイプを実装した、「2026/08/25(火)」までの制作バージョン
	プロトタイプですらない気がしている
	*/



};


//
/*これ以降でワンセット
	L".Frontiore_ver.0.0",
	/*
	を実装した、「//()」までの制作バージョン



	*/


	/*多分これが浮いているのは上の奴のせい

*/