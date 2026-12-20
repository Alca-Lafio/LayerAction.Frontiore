#pragma once
#include <optional>
#include <string>
#include <vector>
#include "StageTalkMarker.h" //会話の印

//【第21週-M6 掛け合い③】エディタの「会話の印」（【ステージエディタの道具箱】から、道具箱の「会話」タブの中身）
//・一覧から選んで、範囲（左上・幅・高さ）・流す会話・出し方・1回だけか・スロットを直す。「クリックで置く／置き直す」も始める
//・★窓の中ではエディタの状態を直接書き換えない★（エディタの決まり：ImGui のボタンでは要求を記録し、FrameUpdate() の先頭で取り出す）
//　直した後の一覧を outRequest に入れて返すだけ。エディタがそれをステージ設定へ入れ、Undo に1回の操作として記録する
class TalkMarkerPanel
{
public:
	//中身を描く。markers：今の一覧（エディタのステージ設定の物）。nowLayer/nowDepth：今の編集スロット
	//何か直されたら、直した後の一覧を outRequest に入れる
	//【ステージエディタの道具箱】旧 Draw。窓は開かない（道具箱の「会話」タブの中で呼ぶ）
	void DrawContents(const std::vector<StageTalkMarker>& markers, LayerID nowLayer, DepthID nowDepth,
		std::optional<std::vector<StageTalkMarker>>& outRequest);

	//クリックで置く（新しく足す／選んでいる印を置き直す）の途中か
	bool IsPlacing(void) const { return m_placing != PlaceKind::None; }

	//置く途中をやめる（右クリック・Esc・ドラッグの開始など）
	void CancelPlacing(void) { m_placing = PlaceKind::None; }

	//クリックされたマス（足元＝範囲の下の真ん中）に置いた後の一覧を作る（置く途中を終え、置いた印を選ぶ）
	std::vector<StageTalkMarker> MakePlacedList(const std::vector<StageTalkMarker>& markers, int clickGridX, int clickGridY,
		LayerID nowLayer, DepthID nowDepth);

	//選んでいる印の番号（無ければ -1）。エディタの枠の描き分けに使う
	int GetSelectedIndex(void) const { return m_selected; }

private:
	enum class PlaceKind { None, New, Move };
	PlaceKind m_placing = PlaceKind::None; //クリックで置く途中か（何を置くか）
	int m_selected = -1;                   //選んでいる印

	//流す会話の候補（asset/bin/scenario/json の *.json の名前）。初めて開いた時と「読み直す」で集める
	std::vector<std::string> m_scenarioNames;
	bool m_scanned = false;
	void ScanScenarioNames(void);
};
