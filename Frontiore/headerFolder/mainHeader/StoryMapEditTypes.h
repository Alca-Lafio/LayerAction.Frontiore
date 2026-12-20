#pragma once
#include <string>
#include <vector>

//【マップ・章のエディタ】ストーリーのマップ（asset/bin/scenario/story/Map.json）と章（<章の名前>.json）を、エディタで持つ形
//★ファイルの形は、ゲームが読む形（sceneStoryMap・StoryFlow の JSON）とまったく同じ★（読み書きは sceneStoryEditor_Map.cpp）
//glaze はここでは読まない（シーンの一覧から読まれるヘッダーに入るため。glaze は Windows.h より先に読む決まり）

//マップのノード1つ
struct StoryMapNodeEdit
{
	int id = -1;                 //ノードID（クリアの記録・解放の条件で使う）
	std::string name;            //名前
	std::string description;     //説明
	float x = 0.0f, y = 0.0f;    //位置（画面 1600x900 の中心が原点・上が＋）
	std::vector<int> needs;      //先にクリアしておくノード（JSON のキーは "requires"。C++20 では requires が予約語なので名前を変えた）
	std::string chapter;         //中身の章
	std::string comment;         //メモ
	std::vector<std::string> joins; //【キャラ選択】このノードをクリアすると合流する子（キャラ名）
};

//マップ全体
struct StoryMapEdit
{
	std::string comment;         //メモ
	std::string background;      //背景（asset/image/background/ の中）
	std::vector<StoryMapNodeEdit> nodes;
	std::vector<std::string> startParty; //【キャラ選択】最初から居る子（空ならゲームは CAESIUS 1人から）
};

//章の段1つ（type は "talk" か "stage"）
struct StoryChapterStepEdit
{
	std::string type = "talk";
	std::string name;            //会話：シナリオ名
	std::string path;            //ステージ：ステージのファイル（.bin）
	std::string comment;         //メモ
	std::vector<std::string> charas; //【キャラ選択】ステージ：このステージで選べる子（空＝合流済みの全員）
};

//章1つ
struct StoryChapterEdit
{
	std::string chapter;         //章の名前（ファイル名と同じ）
	std::vector<StoryChapterStepEdit> steps;
	bool dirty = false;          //保存していない変更があるか（エディタだけが使う。ファイルには書かない）
};
