#pragma once

#include <vector>
//std::vector（表そのもの・見える項目の一覧）を使うために必要

//========================================
//第11週-M7：エディタの操作説明の表（仕様書10章）
//========================================
//操作1件ずつを「項目・キー・短い説明（F1用）・長い説明（F2用）・F1にも出すか・デバッグビルド限定か」として
//一つの表に持ち、F1（クイックリファレンス）とF2（詳細ガイド）の両方をこの表から描く
//★操作を足すときは、EditorHelpTable.cppの表に1行足すだけで、F1・F2の両方に出る（ピラー④ 拡張性優先）★

//操作の項目（F2の左の一覧の並び順。表の行もこの順に並べること）
enum class HelpCategory {
	PlaceEdit,   //配置・編集
	Selection,   //選択モード
	CameraView,  //カメラ・表示
	Layer,       //レイヤー
	Palette,     //パレット
	FileScene,   //ファイル・シーン
	Help,        //ヘルプ
	Debug,       //デバッグ（デバッグビルドのみ）

	Count,       //項目の個数（ループの終わりに使う。項目を足すときは、この上に足す）
};

//操作1件分
//★メンバの宣言順を変えたら、EditorHelpTable.cppの指示付き初期化（.category = ...）の書く順番も合わせること★
struct HelpEntry {
	HelpCategory category = HelpCategory::PlaceEdit; //どの項目に属するか
	const char* keyText = "";                        //キー（例："Ctrl＋S"）
	const char* shortText = "";                      //短い説明（F1用。例："保存"）
	const char* longText = "";                       //長い説明（F2用）
	bool showInQuick = false;                        //F1（クイックリファレンス）にも出すか
	bool debugOnly = false;                          //デバッグビルド限定の操作か（リリースビルドでは出さない）
};

//表を返す（最初に呼ばれたときに1回だけ作られる）
const std::vector<HelpEntry>& GetEditorHelpTable();

//項目の表示名を返す
const char* GetHelpCategoryName(HelpCategory category);

//この行を出してよいか（デバッグ限定の行は、リリースビルドでは偽になる）
bool IsHelpEntryVisible(const HelpEntry& entry);

//見える行を1つ以上持つ項目だけを、並び順で返す（中身がすべて飛ばされた項目は、項目ごと出さないため）
std::vector<HelpCategory> BuildVisibleHelpCategories();
