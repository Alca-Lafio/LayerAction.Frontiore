#pragma once
#include "../RootGameData.h"
#include <string>
#include <vector>

//【St3・St4】ストーリーのノードマップ
//asset/bin/scenario/story/Map.json に並べたノード（＝章）を線でつないで表示し、
//矢印キーで線に沿って隣のノードへ移り、Enter でそのノードの章（会話 → ステージ → 会話）を始める。
//【クリック操作】ノードをクリックすると選び、選んでいるノードをもう一度クリックすると始める（キャラ選択と同じ決まり）。
//章を最後まで終えるとマップへ戻り、そのノードがクリア済みになって、先のノードが解放される。
//  例：{ "background": "xxx.jpg", "nodes": [ { "id": 1, "name": "旅立ち", "description": "…", "x": -500, "y": 100, "requires": [], "chapter": "Chapter1" } ] }
class sceneStoryMap : public RootGameData {

public:
	void Init(void);	//初期化
	void Update(void);	//更新（固定ステップ）
	void Draw(void);	//描画
	void Uninit(void);	//終了

	void SceneTrans(void);		  //シーン遷移時の実行（入ってきた時）
	void SceneTrans_After(void) override; //このシーンから出て行く時

private:
	//マップの1ノード
	struct MapNode
	{
		int id = -1;                //ノードID（クリアの記録・解放の条件で使う）
		std::string name;           //名前（ウィンドウの話者名の欄に出す）
		std::string description;    //説明（ウィンドウの本文に出す）
		float x = 0.0f, y = 0.0f;   //画面上の位置（画面の中心が原点・上が＋）
		std::vector<int> needs;     //先にクリアしておく必要があるノード（JSON のキーは "requires"。C++20 では requires が予約語なので名前を変えた。空＝最初から選べる）
		std::string chapter;        //中身の章（asset/bin/scenario/story/<chapter>.json）
	};

	//マップの JSON を読む（失敗したら false。ノードは空のまま）
	bool LoadMap(void);

	//ノードの番号（配列の添字）を ID から探す（無ければ -1）
	int FindNodeIndex(int id) const;

	//解放されているか（needs が全部クリア済み）
	bool IsUnlocked(const MapNode& node) const;

	//index のノードと線でつながっているノードの添字（needs の向きも、その逆も）
	std::vector<int> GetNeighbors(int index) const;

	//矢印キーの向き (dx, dy) に一番近い、解放済みの隣のノードへ選択を移す
	void MoveSelection(float dx, float dy);

	//選んでいるノードの名前・説明をウィンドウに出す
	void ShowSelectedInfo(void);

	//【クリック操作】選んでいるノードの章を始める（Enter・Space と、もう一度クリックの共通の入口）
	void StartSelectedNode(void);

	//【クリック操作】マップの座標（画面の中心が原点・上が＋）の点が、どのノードの上か（-1＝どれの上でもない）
	//★当たりは描いているひし形と同じ形（縁取りの大きさ）★
	int HitTestNode(float mapX, float mapY) const;

	//【クリック操作】右上に操作の案内を出す（下は説明のウィンドウがあるので、上に出す）
	void DrawHint(void) const;

	//線を1本描く（2点の間に細長い板を回して置く）
	void DrawLine(float x0, float y0, float x1, float y1, float r, float g, float b, float a);

	//読み込んだノード
	std::vector<MapNode> m_nodes;

	//選んでいるノードの添字（-1＝ノードが無い）
	int m_selected = -1;

	//カーソル（キャラのアイコン）の見た目の位置（選んだノードへ少しずつ寄る）
	float m_cursorX = 0.0f, m_cursorY = 0.0f;

	//点滅などに使う経過フレーム
	int m_frameCount = 0;

	//背景・板（線とノードは同じ白い板を色と大きさを変えて使い回す）
	cls_Object m_background;
	cls_Object m_panel;
	bool m_backgroundLoaded = false;
	bool m_panelLoaded = false;

	//カーソルに使うキャラ（一章の主人公）
	static constexpr Character::CharactersID kCursorChara = Character::CAESIUS;

	//カーソルのキャラの大きさ（元の大きさに掛ける）
	static constexpr float kCursorScale = 0.75f;

	//ノードの大きさ（ピクセル）
	static constexpr float kNodeSize = 44.0f;

	//線の太さ（ピクセル）
	static constexpr float kLineWidth = 8.0f;
};
