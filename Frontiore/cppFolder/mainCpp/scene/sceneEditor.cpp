#include "../../../headerFolder/mainHeader/scene/sceneEditor.h"

#include "../../../headerFolder/System/constantFile.h"
#include "../../../headerFolder/System/ConsoleLogger.h" //ログ出力に使う
#include "../../../headerFolder/mainHeader/FileLoad.h" //ファイルロードのために使う
#include "../../../headerFolder/System/StageJsonConverter.h" //デバッグ用JSON出力に使う
#include "../../../headerFolder/System/ToastNotification.h" //トースト表示（通知みたいなもの）に使う
#include "../../../headerFolder/System/ExternalTextureManager.h"
//RootGameData::externalTextures のメンバ関数を呼ぶために必要
//（RootGameData.hは前方宣言だけなので、実際に中身を使う側でこのincludeが要る）

//ImGui::GetIO().WantCaptureMouseを使うために読み込む
#include "imgui/imgui.h"

#include "../../../headerFolder/mainHeader/Editor/EditorHelpTable.h" //第11週-M7：F1・F2の操作説明の表を使うために必要

#include <algorithm> //std::clampを使うために必要
#include <utility>   //std::move（第11週-M5：ロードした一時的な構造体からの入れ替え）を使うために必要
#include <numbers>   //std::numbers::pi_v（第11週-M7：円のゲージの角度の計算。C++20で入った数学定数）を使うために必要
#include <string>    //std::string（第12週-M1：スロット名）を使うために必要
#include <format>    //std::format（第12週-M1：スロット名の組み立て。C++20）を使うために必要
#include <cstddef>   //std::ptrdiff_t（第12週-M1：イテレータに足す数の型）を使うために必要
#include "../../../headerFolder/System/ShadowLight.h" //【エディタの影の目安】光の向き（インゲームの落ち影と同じ値）
#include "../../../headerFolder/mainHeader/StageObjective.h" //【ステージ目標の表示】プレイ時の目標の文（本編と同じ関数）
#include "../../../headerFolder/System/ToolUi.h" //【ステージエディタの道具箱】文字の大きさ・説明・幅の部品
//EditorDiff・EditorEdit・GimmickUndoExtra（AL-2 敵基盤3aで PlacedObjectUndoExtra に改名）は、第11週-M2でsceneEditor.h側へ移した（UndoDirection等の
//新しい型と一緒に使うため、ヘッダーで定義してPaletteAssetTable関連のシグネチャからも参照できるようにしてある）

namespace {

	//割合（0～1、左=0・右=1、下=0・上=1）のマス内座標を、実際の画面上の位置・大きさへ変換してcls_Objectへ適用する
	//第11週-M2のブロック表示・第11週-M3の配置前プレビューの両方から呼ぶ共通処理（M3ステップ3のつまずきやすい点：
	//書き直すと食い違うため、必ずこの1つだけを通す）
	//cellCenterは、gridSystem.GridToWorld()が返すそのマスの中心（ワールド座標。Y+が上）
	void ApplyBlockShapeToObject(cls_Object& obj, const Vector2& cellCenter, const BlockShape& shape, float drawZ) {
		float minX = cellCenter.x - (GRID_CELL_SIZE * 0.5f) + shape.drawMin.x * GRID_CELL_SIZE;
		float maxX = cellCenter.x - (GRID_CELL_SIZE * 0.5f) + shape.drawMax.x * GRID_CELL_SIZE;
		float minY = cellCenter.y - (GRID_CELL_SIZE * 0.5f) + shape.drawMin.y * GRID_CELL_SIZE;
		float maxY = cellCenter.y - (GRID_CELL_SIZE * 0.5f) + shape.drawMax.y * GRID_CELL_SIZE;

		obj.SetPos(MakeFloat3((minX + maxX) * 0.5f, (minY + maxY) * 0.5f, drawZ));
		obj.SetSize(MakeFloat3(maxX - minX, maxY - minY, 0.0f));
	}

	//第11週-M7（仕様書7-1）：エディタ全体で統一する枠の色と太さ
	//（SelectionDraw()用に第11週-M6で下の方に置いていたものを、配置のプレビュー（PlacementPreviewDraw()）からも
	//　使うため、ファイルの上の方のここへ移した）
	//★MakeFloat4()はconstexprではないので、Vector4はconstexprではなくconstで宣言する★
	const Vector4 PARTIAL_GIMMICK_FRAME_COLOR = MakeFloat4(1.0f, 0.6f, 0.1f, 1.0f); //オレンジ：ギミックが丸ごと動く・丸ごと消える
	const Vector4 LANDING_FRAME_COLOR = MakeFloat4(1.0f, 1.0f, 1.0f, 1.0f);         //白：長押しで掴んだ物の着地点
	constexpr float SELECTION_FRAME_THICKNESS = 3.0f;                                //選択範囲・オレンジの枠の太さ（ピクセル）

	//【第17週-M2-3】SingleFootprint のギミックを範囲ドラッグで置く時の、幅・高さの上限（マス。今まで SetObjectRect() に直接書かれていた9）
	constexpr int SINGLE_FOOTPRINT_MAX_CELLS = 9;

	//第12週-M2（仕様書3章）：他のスロットの透かしの色
	//★ここではRGBだけを決める（αの欄は1.0で置いておく）。αは描くときに調整値（m_tuning）から入れ直す★
	const Vector4 GHOST_BACK_COLOR = MakeFloat4(0.6f, 0.6f, 0.6f, 1.0f);  //灰色：今のスロットより奥にある物（空きマスにだけ塗る）
	const Vector4 GHOST_FRONT_COLOR = MakeFloat4(0.7f, 0.4f, 1.0f, 1.0f); //紫：今のスロットより手前にある物（まとまりの外周の枠）

	//第12週-M2（仕様書4章）：奥の透かしの濃さを補間するときに割る数（距離1〜EDIT_SLOT_COUNT-1 を 0.0〜1.0 にするため）
	//C++11の補足：static_assertは「コンパイル時に」条件を確かめ、偽ならビルドエラーにする（実行してから0で割って落ちる前に気付ける）
	//条件はコンパイル時に決まる値（constexpr）でなければならないので、この定数もconstexprにしている
	constexpr int GHOST_FAR_DISTANCE_SPAN = EDIT_SLOT_COUNT - 2;
	static_assert(GHOST_FAR_DISTANCE_SPAN > 0, "奥の透かしの濃さの補間には、編集スロットが3つ以上必要です（0で割らないため）");

	//========================================
	//第12週-M1：スロット番号の変換とスロット名（仕様書4章・5章）
	//★ここの関数はメンバを一切読まない・書かない（const関数のEditorStatusLabelDraw()からも呼ぶため）★
	//========================================

	//レイヤー・depthから全体の番号を求める（0が最も手前、EDIT_SLOT_COUNT-1が最も奥）
	//BlockData.hのGetLayerDepthZ()・get_vectorIndex()のレイヤー・depth部分と同じ並び
	int ToGlobalSlotIndex(LayerID layer, DepthID depth) {
		return static_cast<int>(layer) * static_cast<int>(LastDepth) + static_cast<int>(depth);
	}

	//全体の番号からレイヤー・depthへ戻す
	//★static_castは範囲チェックをしないので、呼ぶ側で必ず0〜EDIT_SLOT_COUNT-1にしておくこと★
	void FromGlobalSlotIndex(int globalIndex, LayerID& outLayer, DepthID& outDepth) {
		outLayer = static_cast<LayerID>(globalIndex / static_cast<int>(LastDepth)); //商がレイヤー
		outDepth = static_cast<DepthID>(globalIndex % static_cast<int>(LastDepth)); //余りがdepth
	}

	//レイヤーの表示名（Release版でも使える表示専用。StageJsonConverterのデバッグ用関数は使わない）
	const char* GetLayerDisplayName(LayerID layer) {
		switch (layer) {
		case Layer_Front:   return "手前";
		case Layer_Default: return "通常";
		case Layer_Back:    return "奥";
		default:            return "?"; //範囲外の値でも落とさない
		}
	}

	//depthの表示名（同上）
	const char* GetDepthDisplayName(DepthID depth) {
		switch (depth) {
		case Depth_Near:    return "最も手前";
		case Depth_MidNear: return "手前寄り";
		case Depth_Middle:  return "中間";
		case Depth_MidFar:  return "奥寄り";
		case Depth_Far:     return "最も奥";
		default:            return "?"; //範囲外の値でも落とさない
		}
	}

	//「今：<スロット名>」の行の文字色（パネルと、UIを隠したときの状態表示の両方で使う。目立たせるため）
	//★同じウィンドウに出る他の行（選択モード＝水色、範囲塗り・移動＝黄色）と見分けが付き、
	//　かつ赤のように「エラー」に見えないよう、黄緑にしている★
	const ImVec4 CURRENT_SLOT_TEXT_COLOR = ImVec4(0.6f, 1.0f, 0.3f, 1.0f);

	//スロット名（例：「通常レイヤー / depth 2（中間）」）
	//C++20の補足：std::formatは、書式の{}の所に値を順番に埋めたstd::stringを作る（ConsoleLogger::LogFの中身と同じ仕組み）
	std::string GetEditSlotDisplayName(LayerID layer, DepthID depth) {
		return std::format("{}レイヤー / depth {}（{}）",
			GetLayerDisplayName(layer), static_cast<int>(depth), GetDepthDisplayName(depth));
	}

	//【AL-2 敵基盤3b】敵の種類の色（定義表の editorColor。0〜255）を、描画用の色（0.0〜1.0）にする
	//エディタの表示・配置のプレビュー・移動のプレビューで同じ色を使うため、1つにまとめた
	//alpha：使う不透明度（表示は1.0、プレビューは0.5）。定義表のαは使わない（ギミックの色と同じ扱い）
	Vector4 EnemyEditorColor(EnemyTypeID typeID, float alpha) {
		const Vector4_ColorCode& color = GetEnemyTypeDefinition(typeID).editorColor;
		return MakeFloat4(color.red / 255.0f, color.green / 255.0f, color.blue / 255.0f, alpha);
	}

	//【第15週-M0】マーカーの色（仮の見た目。スタート＝緑、ゴール＝金色）。alpha：使う不透明度
	Vector4 MarkerEditorColor(StageMarkerType type, float alpha) {
		if (type == StageMarkerType::Goal) {
			return MakeFloat4(1.0f, 0.85f, 0.2f, alpha); //ゴール：金色（インゲームのゴールと同じ色）
		}
		return MakeFloat4(0.2f, 0.9f, 0.4f, alpha);      //スタート：緑
	}

	//【第15週-M0】マーカーの見た目の濃さ（仮の値）
	constexpr float MARKER_FOOTPRINT_FILL_ALPHA = 0.15f;  //占有範囲の薄い塗り
	constexpr float MARKER_FOOTPRINT_FRAME_ALPHA = 0.8f;  //占有範囲の枠
	constexpr float MARKER_WORK_AREA_ALPHA = 0.75f;       //働く範囲の濃い塗り
	constexpr float MARKER_FRAME_THICKNESS = 2.0f;        //占有範囲の枠の太さ（ピクセル）
	constexpr float MARKER_UNUSED_GOAL_ALPHA_SCALE = 0.35f; //クリア条件がゴール到達でない時のゴールの濃さ（半透明。図SG-11）
	constexpr float MARKER_GHOST_ALPHA_SCALE = 0.25f;     //編集中でないスロットのマーカーの濃さ（うっすら）

	//【第15週-M0】マーカーの種類の一覧（全種類に同じ処理をする時に使う。★マーカーを足したら、ここに1つ足す★）
	constexpr StageMarkerType ALL_MARKER_TYPES[] = { StageMarkerType::Start, StageMarkerType::Goal };

	//【第15週-M0】マーカーの種類の一覧に、その種類が入っているか
	bool ContainsMarkerType(const std::vector<StageMarkerType>& list, StageMarkerType type) {
		return std::find(list.begin(), list.end(), type) != list.end();
	}

} //無名namespace

//========================================
//【AL-2 敵基盤3a】種類を問わない配置物の操作（メンバ関数テンプレートの定義）
//★このファイルの中で使うより前に書く★（テンプレートは使う所で型が決まって作られるため、使う時点で中身が見えている必要がある）
//中身は、置き換える前のギミック専用の関数と同じ。ギミックの項目（gridX・params.widthInCells等）を GetFootprint() に、
//GetGimmickPaletteID() を GetPaletteValue() に、vecGM_StageGimmickList を引数の一覧に置き換えただけ
//========================================

template <typename T>
bool sceneEditor::IsSamePlacedKey(const T& a, const T& b) const {
	//占有範囲の原点・レイヤー・depthが同じなら「同じもの」（旧 IsSameGimmickKey）
	const PlacementFootprint fa = GetFootprint(a);
	const PlacementFootprint fb = GetFootprint(b);
	return fa.layerID == fb.layerID && fa.depthID == fb.depthID && fa.gridX == fb.gridX && fa.gridY == fb.gridY;
}

template <typename T>
int sceneEditor::FindPlacedIndexAt(const std::vector<T>& list, LayerID layer, DepthID depth, int x, int y) const {
	//旧 FindGimmickIndexAt
	for (size_t i = 0; i < list.size(); ++i) {
		const PlacementFootprint fp = GetFootprint(list[i]);

		if (fp.layerID != layer || fp.depthID != depth) {
			continue;
		}

		bool inRangeX = (x >= fp.gridX) && (x < fp.gridX + fp.width);
		bool inRangeY = (y >= fp.gridY) && (y < fp.gridY + fp.height);

		if (inRangeX && inRangeY) {
			return static_cast<int>(i);
		}
	}
	return -1;
}

template <typename T>
std::vector<int> sceneEditor::CollectPlacedIndicesInRect(const std::vector<T>& list, LayerID layer, DepthID depth, int x0, int y0, int x1, int y1) const {
	//旧 CollectGimmickIndicesInRect
	std::vector<int> result;

	for (size_t i = 0; i < list.size(); ++i) {
		const PlacementFootprint fp = GetFootprint(list[i]);

		if (fp.layerID != layer || fp.depthID != depth) {
			continue;
		}

		int minX = fp.gridX;
		int maxX = fp.gridX + fp.width - 1;
		int minY = fp.gridY;
		int maxY = fp.gridY + fp.height - 1;

		//2つの矩形（指定範囲と配置物の占有範囲）が重なっているかを判定する
		bool overlapX = (minX <= x1) && (x0 <= maxX);
		bool overlapY = (minY <= y1) && (y0 <= maxY);

		if (overlapX && overlapY) {
			result.push_back(static_cast<int>(i));
		}
	}

	return result;
}

template <typename T>
void sceneEditor::AddPlaced(EditorEdit& edit, std::vector<T>& list, std::vector<T>& addedLog, const T& obj) {
	//旧 AddGimmick
	//原点に枠番号（ギミックは120〜123）、それ以外の占有マスに-1をWriteCellで書く
	const PlacementFootprint fp = GetFootprint(obj);
	const int paletteValue = GetPaletteValue(obj);

	for (int y = fp.gridY; y < fp.gridY + fp.height; ++y) {
		for (int x = fp.gridX; x < fp.gridX + fp.width; ++x) {
			size_t vecID = get_vectorIndex(fp.layerID, fp.depthID, x, y);
			bool isOrigin = (x == fp.gridX) && (y == fp.gridY);
			WriteCell(edit, vecID, isOrigin ? paletteValue : -1);
		}
	}

	list.push_back(obj);
	addedLog.push_back(obj);
}

template <typename T>
void sceneEditor::RemovePlacedByIndex(EditorEdit& edit, std::vector<T>& list, std::vector<T>& removedLog, int listIndex) {
	//旧 RemoveGimmickByIndex
	if (listIndex < 0 || listIndex >= static_cast<int>(list.size())) {
		return; //範囲外の番号は何もしない（呼び出し元のミス対策）
	}

	//消す前に丸ごとコピーしておく（eraseで一覧が書き換わり、参照が無効になるため）
	const T removedObj = list[listIndex];
	const PlacementFootprint fp = GetFootprint(removedObj);

	//このインスタンスが占有する全マス（原点＋占有マスすべて）を、WriteCellで空(0)に戻す
	for (int y = fp.gridY; y < fp.gridY + fp.height; ++y) {
		for (int x = fp.gridX; x < fp.gridX + fp.width; ++x) {
			size_t vecID = get_vectorIndex(fp.layerID, fp.depthID, x, y);
			WriteCell(edit, vecID, 0);
		}
	}

	removedLog.push_back(removedObj);
	list.erase(list.begin() + listIndex);
}

template <typename T>
void sceneEditor::RemovePlacedByKey(EditorEdit& edit, std::vector<T>& list, std::vector<T>& removedLog, const T& obj) {
	//取り除くたびに一覧の番号がずれるので、1個ずつキー（レイヤー・depth・原点）で探し直して取り除く
	//（今まで ExecuteMove 等に同じ形で何度も書かれていたループを1つにしたもの）
	for (size_t i = 0; i < list.size(); ++i) {
		if (IsSamePlacedKey(list[i], obj)) {
			RemovePlacedByIndex(edit, list, removedLog, static_cast<int>(i));
			break;
		}
	}
}

template <typename Func, typename... Companions>
void sceneEditor::ForEachPlacedObjectList(Func&& func, Companions&... companions) {
	//種類ごとに1行ずつ呼ぶ（新しい種類を足す時は、ここに1行足す）
	//companions.gimmicks... は「渡された入れ物それぞれの gimmicks メンバ」を並べて渡す書き方（パック展開）
	func(vecGM_StageGimmickList, companions.gimmicks...);
	func(vecEN_StageEnemyList, companions.enemies...); //【AL-2 敵基盤3b】敵
}

template <typename Func, typename... Companions>
void sceneEditor::ForEachPlacedObjectList(Func&& func, Companions&... companions) const {
	//const版（一覧を読むだけの関数から使う）。中身は上と同じ
	func(vecGM_StageGimmickList, companions.gimmicks...);
	func(vecEN_StageEnemyList, companions.enemies...); //【AL-2 敵基盤3b】敵
}

void sceneEditor::Init(void)
{
	Obj_BackGround.Init(BgPreset.Bg_Preset[now_BgPresetID].imgPath);

	//Obj_BackGround.Init(PANEL_PATH); //分かりやすいように単色に
	//Obj_BackGround.SetColor(MakeColor4(70, 70, 70, 255));
	Obj_BackGround.SetColor(MakeColor4(0, 0, 0, 255));

	//グリッド線
	Obj_gridLine_WIDTH.Init(PANEL_PATH);
	Obj_gridLine_WIDTH.SetColor(MakeColor4(70, 70, 70, 255));
	Obj_gridLine_HEIGHT.Init(PANEL_PATH);
	Obj_gridLine_HEIGHT.SetColor(MakeColor4(70, 70, 70, 255));

	//パネル。いわゆるブロック？
	Obj_Panel.Init(PANEL_PATH);
	Obj_Panel.SetColor(MakeFloat4(1.0f, 1.0f, 1.0f, 1.0f));

	Obj_GimmickPanel.Init(PANEL_PATH);

	//第11週-M1：右パネルの先頭に出す標準ブロック（内蔵）用。第11週-M2からは、エディタ上のブロック表示本体にも使う
	Obj_BuiltinBlock.Init(TERRAIN_BLOCK_PATH);

	//第11週-M2：外部画像のブロックを描くための、白色にした描画用オブジェクト（M2-5。DrawWithTexture(SRV)で使う）
	Obj_ExternalBlockPanel.Init(PANEL_PATH);
	Obj_ExternalBlockPanel.SetColor(MakeFloat4(1.0f, 1.0f, 1.0f, 1.0f));

	//第11週-M3：配置前のマウス追従プレビュー用（色は毎回描画時に決めるので既定のまま）
	Obj_PlacementPreview.Init(PANEL_PATH);

	//第11週-M2：対応表（枠→画像）を新規ステージ用に初期化する（1番の枠だけ内蔵、残りは未使用）
	m_paletteTable.ResetForNewStage();

	editorCooCon.Init();

	Obj_RectPreviewPanel.Init(PANEL_PATH);

	//UIエリア
	Obj_UIAreaPanel.Init(PANEL_PATH);
	Obj_UIAreaPanel.SetColor(MakeColor4(255, 255, 255, 100));

	objPos AreaPos = {};

	//上エリア
	AreaPos = { .start = MakeFloat2(0,0), .end = MakeFloat2(SCREEN_WIDTH, UIArea_TopHeight) };
	uiAreaGuard.AddArea(enum_UIAreaID::UI_AREA_TOP_PALETTE, AreaPos);

	//右エリア
	//上のパレットエリアと被ってほしくないので、その分だけ高さを低くする
	AreaPos = { .start = MakeFloat2(SCREEN_WIDTH - UIArea_RightWidth, UIArea_TopHeight), .end = MakeFloat2(SCREEN_WIDTH, SCREEN_HEIGHT) };
	uiAreaGuard.AddArea(enum_UIAreaID::UI_AREA_RIGHT_TAB, AreaPos);

	//左エリア
	AreaPos = { .start = MakeFloat2(0, 0), .end = MakeFloat2(UIArea_LeftWidth, SCREEN_HEIGHT) };
	uiAreaGuard.AddArea(enum_UIAreaID::UI_AREA_LEFT, AreaPos);

	//下エリア
	AreaPos = { .start = MakeFloat2(0, SCREEN_HEIGHT - UIArea_BottomHeight), .end = MakeFloat2(SCREEN_WIDTH, SCREEN_HEIGHT) };
	uiAreaGuard.AddArea(enum_UIAreaID::UI_AREA_BOTTOM, AreaPos);

	//削除関係
	// 半透明パネル（白・アルファ100）
	Obj_ClearPanel.Init(PANEL_PATH);
	Obj_ClearPanel.SetColor(MakeColor4(255, 255, 255, 100));
	// ガイド画像（不透明でOK、絵自体に透過があるならそのまま活きる）
	Obj_ClearPanelGuide.Init(CLEAR_PANEL_GUIDE_PATH);
	Obj_ClearPanelGuide.SetColor(MakeColor4(255, 255, 255, 255));

	//テストプレイ用
	Obj_TestPlayButton.Init(PANEL_PATH);
	Obj_TestPlayButton.SetColor("#BCE2E8");
	Obj_TestPlayButton.SetObjPos(TestPlayButtonPos);

	//セーブボタン用（テストプレイボタンと同じ方式で初期化）
	Obj_SaveButton.Init(PANEL_PATH);
	Obj_SaveButton.SetColor("#E2D8BC"); //テストプレイボタンと見分けが付くよう別色にしておく
	Obj_SaveButton.SetObjPos(SaveButtonPos);

	//エディタのサイズはMAXより上にはならないように常に監視する
	//じゃないとふとした表紙に領域外アクセスでエラー出かねないよ
	if (STAGE_X_MAX < EditorSize_WIDTH) {
		EditorSize_WIDTH = STAGE_X_MAX;
	}
	if (STAGE_Y_MAX < EditorSize_HEIGHT) {
		EditorSize_HEIGHT = STAGE_Y_MAX;
	}
}

void sceneEditor::Update(void) {
	//第11週-M2（不50・作1）：処理はFrameUpdate()へ丸ごと移した。ここは意図的に空にしてある
	//（sceneManager::FixedUpdate()から1フレームに0回〜N回呼ばれることがあり、
	//　「必ず1回」を要求するエディタの入力処理をここに置いてはいけない）
}

void sceneEditor::FrameUpdate(void) {

	//見張り役（M2-0-1）：前回処理した入力の回数と同じなら、1フレームに0回〜N回呼ばれる不具合が起きている
	//（Update()（旧）は固定ステップのループから複数回・あるいは0回呼ばれることがあったため、その検知用）
	uint64_t nowInputCount = RootGameData::input.GetUpdateCount();
	if (nowInputCount == m_lastProcessedInputCount) {
		ConsoleLogger::LogF("[sceneEditor::FrameUpdate] 警告：前回と同じ入力回数で呼ばれました（入力回数={}）。今回の処理を飛ばします。", nowInputCount);
		return;
	}
	m_lastProcessedInputCount = nowInputCount;

	//第12週-M1（仕様書8章）：パネルのボタンの要求を取り出し、メンバはすぐに空にする
	//★見張り役の後：見張り役でreturnしたフレームは「無かったフレーム」なので、要求は次の正しいフレームへ回ってよい★
	//★ガイドの分岐より前：ここより後に置くと、ガイド表示中に要求が残り、閉じた瞬間に処理されてしまう★
	//（処理は通常の分岐の中だけで行うので、ガイド中・削除パネル中のフレームでは、この要求は使われずに捨てられる）
	const std::optional<int> requestedSlot = m_requestedEditSlot; //ローカル変数へ写す
	m_requestedEditSlot.reset();                                   //メンバは空にする（持ち越さない）

	//【第15週-M0】クリア条件のプルダウンの要求も、同じく取り出してメンバは空にする（処理は通常の分岐の中だけ）
	const std::optional<ClearConditionType> requestedClearCondition = m_requestedClearCondition;
	m_requestedClearCondition.reset();

	//【第21週-M6 掛け合い③】会話の印の窓の要求も、同じく取り出してメンバは空にする（処理は通常の分岐の中だけ）
	std::optional<std::vector<StageTalkMarker>> requestedTalkMarkers = std::move(m_requestedTalkMarkers);
	m_requestedTalkMarkers.reset();

	//フォーカスが無い状態でドラッグ中なら、そのドラッグを取り消す（不44）
	//（フォーカスを失った間もマウスの状態は前フレームのまま止まっているため、そのまま続けると意図しない範囲になる）
	if (!RootGameData::input.IsFocused() && IsAnyDragActive()) {
		CancelAllDrags();
	}

	//第11週-M6：このフレームの右クリックの使い切りフラグを毎フレーム下ろす
	m_consumedRightClickThisFrame = false;

	//第11週-M6（M6-3）：選択モードが自動で終わる場面
	//・パレット（右・上）で画像を押したとき（前のフレームのDrawで押された分を、ここで取り出す）
	//・カテゴリが切り替わったとき（前のフレームと比べる）
	if (m_assetPalette.ConsumeActivatedFlag()) {
		SetSelectionMode(false);
	}
	if (m_selectedCategory != m_prevSelectedCategory) {
		SetSelectionMode(false);
	}
	m_prevSelectedCategory = m_selectedCategory;

	//外部画像フォルダの自動監視（第10週-M3）
	//★共通事項5の順番の1番目：F2ガイドの分岐より前に置く★（ガイド表示中も監視を止めないため）
	RootGameData::externalTextures.UpdateWatch();

	//マネージャーの中身が変わっていれば、対応表を引き直す（共通事項5の順番の2番目。M5-10）
	ResolvePaletteIfContentChanged();

	//アクティブ画像がまだ有効かを確認する（共通事項5の順番の3番目。M2-7）
	//★これもF2ガイドの分岐より前に置く：ガイド表示中に画像が消えても、次に見た時にはちゃんと反映させるため
	CheckActiveAssetValidity();

	//画像の設定の「適用」の要求を処理する（共通事項5の順番の4番目。M4-8）
	//★Drawの中で呼ばない。ここ（FrameUpdate）からだけ呼ぶこと（第10週のルール）★
	ProcessPendingPivotApplyRequest();

	//【第17週-M2-2】Tでタイトルへ戻る処理は、sceneManager::FrameUpdate() が共通で扱う（ここには書かない）

	//【第17週-M2-2】ImGuiの入力欄に文字・数値を打っている最中か（インゲームと同じ決まり。中身は WantTextInput）
	//打っている最中は、文字・数字・Ctrlの組み合わせ・↑↓のショートカットを止める。Fキーは止めない（打っている途中でも窓やヘルプを開閉したいため）
	//★WantCaptureKeyboard は使わない★（窓を触っただけで止まり、画面をクリックし直す必要があったため）
	const bool isKeyboardBlockedByUI = RootGameData::input.IsGameInputBlockedByUI(UIInputDevice::Keyboard);

	//ガイド（M2）表示中は、F2キーの判定だけ行い、それ以外の処理は一切行わない
	if (isShowGuideOverlay) {

		//ガイド表示中はカメラのスクロールを止める
		RootGameData::camera.SetScroll(false);

		//F2キーが押されたらガイドを閉じる
		if (RootGameData::input.GetKeyTrigger(VK_F2)) {
			isShowGuideOverlay = false;
			//【ステージエディタの道具箱】旧：退避しておいた常時ヘルプの表示状態を戻す処理（常時ヘルプは道具箱の「操作」タブになったので無くした）
		}

		//第11週-M7（仕様書10-3）：↑↓キーで詳細ガイドの項目を切り替える（端で止める。ループしない）
		//見える項目の数は、描画側と同じBuildVisibleHelpCategories()の結果から取る（リリースではデバッグの項目が無い）
		const int visibleCategoryCount = static_cast<int>(BuildVisibleHelpCategories().size());
		//【第17週-M2-2】文字入力中は止める（↑↓は入力欄の中でも使うキーのため）
		if (!isKeyboardBlockedByUI && RootGameData::input.GetKeyTrigger(VK_UP)) {
			m_guidePageIndex = (std::max)(m_guidePageIndex - 1, 0); //0未満にはしない
		}
		if (!isKeyboardBlockedByUI && RootGameData::input.GetKeyTrigger(VK_DOWN)) {
			m_guidePageIndex = (std::min)(m_guidePageIndex + 1, visibleCategoryCount - 1); //見える項目の数以上にはしない
		}

	}
	else {

		// Ctrl+Deleteが押されている間だけ、パネル表示状態にする（ドラッグ中はパネル自体を開かない。作13）
		//【第17週-M2-2】文字入力中も開かない（入力欄の中の Ctrl+Delete は、欄の文字を消す操作のため）
		if (!IsAnyDragActive()) {
			isShowClearPanel = !isKeyboardBlockedByUI && RootGameData::input.GetKeyPress(VK_CONTROL) && RootGameData::input.GetKeyPress(VK_DELETE);
		}

		if (isShowClearPanel) {

			//カメラは動かさない
			RootGameData::camera.SetScroll(false);

			// パネル表示中は、削除の選択操作以外は一切行わない

			//【第17週-M2-2】文字入力中は止める（パネルは文字入力中は開かないが、念のため数字キーそのものにも付ける）
			if (!isKeyboardBlockedByUI && RootGameData::input.GetKeyTrigger(VK_1)) {
				ClearAllBlocks();
			}
			if (!isKeyboardBlockedByUI && RootGameData::input.GetKeyTrigger(VK_2)) {
				ClearLayerBlocks(nowLayer);
			}
			if (!isKeyboardBlockedByUI && RootGameData::input.GetKeyTrigger(VK_3)) {
				ClearDepthBlocks(nowLayer, nowDepth);
			}

		}
		else {

			//削除中じゃなければ移動させていい
			RootGameData::camera.SetScroll(true);

			//第11週-M6（M6-3）：Vで選択モードを切り替える（ドラッグ中・ImGuiの入力中は受け付けない。ガイド中・パネル中はこの分岐に来ない）
			//【第17週-M2-2】ImGuiの入力中の判定を、WantCaptureKeyboard から文字入力中（isKeyboardBlockedByUI）に揃えた
			if (!IsAnyDragActive() && !isKeyboardBlockedByUI && RootGameData::input.GetKeyTrigger(VK_V)) {
				SetSelectionMode(!m_isSelectionMode);
			}

			//【ステージエディタの道具箱】スロットの窓の「置く」「選ぶ」ボタンの要求（V キーと同じ条件：ドラッグ中は切り替えない）
			//要求は必ず空にする（ドラッグ中で切り替えなかった時も、押した要求を後まで残さない）
			if (m_requestedSelectionMode) {
				if (!IsAnyDragActive()) {
					SetSelectionMode(*m_requestedSelectionMode);
				}
				m_requestedSelectionMode.reset();
			}

			//第11週-M7（仕様書4-2）：判定待ち（埋まっているマスを押した直後）を進める
			//★置き場所の理由★
			//・上のSetScroll(true)より後：前に置くと、中で渡すSetScroll(false)が同じフレームのうちに上書きされて効かない
			//・UpdateMoveSingleDrag()より前：長押しが成立したフレームのうちに、1個移動の処理まで進められる
			//・DeleteObject()より前：右クリックの取り消しを、削除より先に拾うため（既存の1個移動と同じ理由）
			UpdatePressPending();

			//第11週-M6（M6-2・M6-8）：通常モードの1個移動のドラッグを進める
			//★DeleteObject()より前に呼ぶ（ドラッグ中の右クリック＝取り消しを、削除より先に拾うため）★
			UpdateMoveSingleDrag();

			if (m_isSelectionMode) {
				//第11週-M6（M6-3）：選択モード中は、単体の配置と削除・Shift+ドラッグの塗りつぶしと範囲削除・スポイトを行わない
				UpdateSelectionModeInput();
				HandleSelectionDeleteKey();
			}
			else if (m_talkMarkerPanel.IsPlacing()) {
				//【第21週-M6 掛け合い③】会話の印を「クリックで置く」途中：左クリックで置き、右クリックでやめる
				//（この間はブロックの配置・削除・範囲の操作をしない＝置くつもりのクリックでブロックが置かれないように）
				//【ESC の固定】Esc はアプリの終了だけに使うので、やめるのは右クリックだけ
				if (RootGameData::input.GetMouseTrigger(MOUSE_RIGHT)) {
					m_talkMarkerPanel.CancelPlacing();
				}
				else if (RootGameData::input.GetMouseTrigger(MOUSE_LEFT) && !ImGui::GetIO().WantCaptureMouse) {
					GridSnapResult snapResult;
					if (TryGetGridUnderMouse(RootGameData::input.GetMousePos(), snapResult)) {
						ApplyTalkMarkerChange(m_talkMarkerPanel.MakePlacedList(m_stageSettings.talkMarkers, snapResult.gridX, snapResult.gridY, nowLayer, nowDepth));
					}
				}
			}
			else {
				//第11週-M2：左クリックの入り口をHandleLeftButton()にまとめた（優先順位はM2-10）
				//Ctrl中はスポイト（または何もしない）、それ以外は今まで通りSetObject()に委ねる
				HandleLeftButton();
				DeleteObject();

				SetObjectRect();
				DeleteObjectRect();
			}

			//キーを押すとグリッドの表示非表示を入れ替える（【第17週-M2-2】文字入力中は止める）
			if (!isKeyboardBlockedByUI && RootGameData::input.GetKeyTrigger(VK_G)) {
				isShowGrid = !isShowGrid;
			}

			//キーを押すとUIの表示非表示を入れ替える（【第17週-M2-2】文字入力中は止める）
			if (!isKeyboardBlockedByUI && RootGameData::input.GetKeyTrigger(VK_H)) {
				isShowUIArea = !isShowUIArea;
			}

			//第12週-M2（仕様書7章）：Xで他のスロットの透かしの表示を入れ替える
			//ImGuiの入力欄に文字を打っている間は受け付けない。表示の切り替えだけなので、ドラッグ中でも受け付ける（Gキーと同じ扱い）
			//【第17週-M2-2】判定を WantCaptureKeyboard から文字入力中（isKeyboardBlockedByUI）に揃えた
			if (!isKeyboardBlockedByUI && RootGameData::input.GetKeyTrigger(VK_X)) {
				m_showGhost = !m_showGhost;
			}

			//第12週-M1（仕様書8章）：パネルのボタンで押されたスロットへ切り替える（取り出しはFrameUpdate()の先頭）
			//範囲内の番号のときだけ、レイヤー・depthに戻して入口の関数へ渡す（FromGlobalSlotIndex()は範囲チェックをしないため）
			if (requestedSlot.has_value() && *requestedSlot >= 0 && *requestedSlot < EDIT_SLOT_COUNT) {
				LayerID requestedLayer = LayerID::Layer_Default; //ゼロ初期化するとLayer_Frontになるので明示する
				DepthID requestedDepth = DepthID::Depth_Middle;
				FromGlobalSlotIndex(*requestedSlot, requestedLayer, requestedDepth);
				ChangeEditSlot(requestedLayer, requestedDepth); //ドラッグ中・同じスロットなら中で何もしない
			}

			//【第15週-M0】クリア条件のプルダウンで選び直された：その瞬間を1回の操作としてUndoに記録する（仕様書6-5）
			//ドラッグ中は受け付けない（ドラッグの途中の状態と、Undoの記録が混ざらないように）
			if (requestedClearCondition.has_value() && !IsAnyDragActive() && *requestedClearCondition != m_stageSettings.clearCondition) {
				EditorEdit edit;
				const StageSettings before = m_stageSettings;
				m_stageSettings.clearCondition = *requestedClearCondition;
				RecordStageSettingsChange(edit, before);
				CommitEdit(edit);
				ConsoleLogger::LogF("[sceneEditor] クリア条件を「{}」にしました", GetClearConditionDisplayName(m_stageSettings.clearCondition));
			}

			//【第21週-M6 掛け合い③】会話の印の窓で直された：1回の操作としてUndoに記録する（クリア条件と同じくドラッグ中は受け付けない）
			if (requestedTalkMarkers.has_value() && !IsAnyDragActive()) {
				ApplyTalkMarkerChange(std::move(*requestedTalkMarkers));
			}

			//【第13週-M3】レイヤー・ミニレイヤーの切り替え
			//第12週-M1：直接nowLayer・nowDepthを書き換えるのをやめ、入口の関数（ChangeEditSlot()）経由に置き換えた
			//★エディタでは Shift を足した形にする★
			//インゲームでは Q/E（レイヤー）・W/S（depth）を単押しで使うが、
			//エディタでは W/S がカメラ移動に使われているため衝突する。
			//操作頻度を見ると、エディタではカメラ移動が高頻度・depth切替は低頻度、
			//インゲームでは移動が最も高頻度でカメラ操作は存在しない。
			//一番良い位置（WASD）は、それぞれの画面で最も頻度の高い操作に与えるのが
			//操作性として正しいため、エディタ側に修飾キーを付ける。
			//覚え方は「インゲームの奥行き操作に、エディタでは Shift を足すだけ」の1つだけ。
			//Shift + Q / E ：レイヤーを奥へ／手前へ
			//第11週-M2：ドラッグ中は受け付けない（作13）
			//第12週-M1：ImGuiの入力欄に文字を打っている間も受け付けない（ギミックの数値欄でShift+Eを打つとレイヤーが変わっていたため。Vキーと同じ書き方）
			//【第17週-M2-2】判定を WantCaptureKeyboard から文字入力中（isKeyboardBlockedByUI）に揃えた
			if (!IsAnyDragActive() && !isKeyboardBlockedByUI && RootGameData::input.GetKeyPress(VK_SHIFT)) {

				//★範囲の端ではクランプし、ループさせない★
				//ループすると「一番奥から一番手前へ一気に飛ぶ」ことになり、
				//どこにいるか分からなくなるため
				//（範囲の確認はChangeEditSlot()の中でも行うが、-1や上限をstatic_castしないよう呼ぶ側でも念押しする）

				//Q：奥へ（Front → Default → Back）
				if (RootGameData::input.GetKeyTrigger(VK_Q)) {
					const int next = static_cast<int>(nowLayer) + 1;
					if (next < static_cast<int>(LayerID::LastLayer)) {
						ChangeEditSlot(static_cast<LayerID>(next), nowDepth);
					}
				}

				//E：手前へ（Back → Default → Front）
				if (RootGameData::input.GetKeyTrigger(VK_E)) {
					const int prev = static_cast<int>(nowLayer) - 1;
					if (prev >= 0) {
						ChangeEditSlot(static_cast<LayerID>(prev), nowDepth);
					}
				}

				//W：ミニレイヤー（depth）を奥へ
				if (RootGameData::input.GetKeyTrigger(VK_W)) {
					const int next = static_cast<int>(nowDepth) + 1;
					if (next < static_cast<int>(DepthID::LastDepth)) {
						ChangeEditSlot(nowLayer, static_cast<DepthID>(next));
					}
				}

				//S：ミニレイヤー（depth）を手前へ
				if (RootGameData::input.GetKeyTrigger(VK_S)) {
					const int prev = static_cast<int>(nowDepth) - 1;
					if (prev >= 0) {
						ChangeEditSlot(nowLayer, static_cast<DepthID>(prev));
					}
				}

				//第12週-M1：選択範囲を外す処理（旧：Q/E/W/Sのどれかが押されたらClearSelection()）は削除した
				//選択範囲の解除は、実際に切り替わったときだけChangeEditSlot()が行う（端で押しても選択範囲は外れない）
			}

			//【ステージエディタの道具箱】F1：道具箱の「操作」タブを開く／前のタブに戻る（旧：左下のヘルプUIの表示非表示の切り替え）
			if (RootGameData::input.GetKeyTrigger(VK_F1)) {
				ToggleHelpTab();
			}

			//キーを押すと詳細ガイド（M2）を開く
			//第11週-M7（B-3）：ドラッグ中（判定待ちを含む）は開かない（V・Ctrl+L・Ctrl+Z／Yと同じ書き方）
			//（開けてしまうと、閉じたときにドラッグが続きから再開し、判定待ちでは閉じた瞬間に長押しが成立しうる）
			//【ステージエディタの道具箱】「操作」タブの「詳細ガイドを開く」の要求（m_requestOpenGuide）でも開く
			if (!IsAnyDragActive() && (RootGameData::input.GetKeyTrigger(VK_F2) || m_requestOpenGuide)) {
				isShowGuideOverlay = true;
			}
			//要求は必ず空にする（ドラッグ中で開かなかった時も、押した要求を後まで残さない）
			m_requestOpenGuide = false;

			//キーを押すと外部画像フォルダを手動で再読み込みする（第10週-M3）
			//通常の機能なので#ifdef _DEBUGでは囲まない
			if (RootGameData::input.GetKeyTrigger(VK_F5)) {
				RootGameData::externalTextures.ManualRescan();
			}

			//【第17週-M2-2】ここから下の Ctrl の組み合わせ（S・L・J・Z・Y）は、文字入力中は止める
			//（入力欄の中の Ctrl+Z は欄の取り消しなので、エディタの Undo まで動かないように）

			//キーを押すとエディタの保存を行う
			if (!isKeyboardBlockedByUI && RootGameData::input.GetKeyPress(VK_CONTROL) && RootGameData::input.GetKeyTrigger(VK_S)) {
				//実際の保存処理・トースト表示はExecuteSave()にまとめてある（セーブボタンと共通化するため）
				ExecuteSave();
			}

			//キーを押すとエディタのロードを行う（第11週-M2：ドラッグ中は受け付けない。作13）
			//第11週-M5（M5-9）：手順（一時的な構造体に読む→引き直す→入れ替える→…）はExecuteLoad()にまとめた
			if (!IsAnyDragActive() && !isKeyboardBlockedByUI && RootGameData::input.GetKeyPress(VK_CONTROL) && RootGameData::input.GetKeyTrigger(VK_L)) {
				ExecuteLoad();
			}

			//キーを押すとデバッグ用JSONを出力する（第6週-M3で追加。第11週-M5：対応表も一緒に出す）
#ifdef _DEBUG
			if (!isKeyboardBlockedByUI && RootGameData::input.GetKeyPress(VK_CONTROL) && RootGameData::input.GetKeyTrigger(VK_J)) {
				ExportStageDataToDebugJson(vecBD_BlockDataList, m_paletteTable, EditorSize_WIDTH, EditorSize_HEIGHT, static_cast<int>(now_BgPresetID), SAVE_PATH, vecEN_StageEnemyList,
					m_stageSettings); //【AL-2 敵基盤3b】敵の一覧も出す。【第15週-M0】ステージ設定も出す
			}
#endif

			//キーを押すと読み込み済み外部画像の一覧の表示・非表示を切り替える（第10週-M2・_DEBUG限定機能）
#ifdef _DEBUG
			if (RootGameData::input.GetKeyTrigger(VK_F9)) {
				isShowExternalTextureDebug = !isShowExternalTextureDebug;
			}
#endif

			//第11週-M7：キーを押すと操作感の調整ウィンドウの表示・非表示を切り替える（_DEBUG限定機能。F9と同じ書き方）
			//（F8は第10週-M2のインゲームの画像順送りテストに使っていたが、M7で撤去したので空いた）
#ifdef _DEBUG
			if (RootGameData::input.GetKeyTrigger(VK_F8)) {
				isShowTuningWindow = !isShowTuningWindow;
			}
#endif

			//キーを押すとundo/redoを行う（第11週-M2：ドラッグ中は受け付けない。ギミックの変化も一緒に戻す）
			if (!IsAnyDragActive() && !isKeyboardBlockedByUI && RootGameData::input.GetKeyPress(VK_CONTROL) && RootGameData::input.GetKeyTrigger(VK_Z)) {

				//【第17週-M2-3】戻す操作が触るスロットを、Undo の前に集めておく（Undo した後は redo 側へ移り、ここでは見えないため）
				std::vector<int> undoneSlots;
				if (const EditorUndoAction* nextAction = undoManager.PeekUndo()) {
					undoneSlots = CollectUndoActionSlots(*nextAction);
				}

				UndoResult result = undoManager.Undo(vecBD_BlockDataList,
					[this](const PlacedObjectUndoExtra& extra, UndoDirection dir) { return CanApplyPlacedUndo(extra, dir); },
					[this](const PlacedObjectUndoExtra& extra, UndoDirection dir) { ApplyPlacedUndo(extra, dir); });

				if (result == UndoResult::Blocked) {
					ToastNotification::ShowFailure("Undoできませんでした（データの食い違いを検出）");
					ConsoleLogger::LogF("[Undo] データの食い違いを検出したため中止しました");
				}
				else if (result == UndoResult::Done) {
					RecountUsage();
					//【第17週-M2-3】戻したスロットが見えていなければ、切り替えるか知らせる（中止・空の時は何もしない）
					FollowUndoneSlots(undoneSlots, false);
				}
			}
			if (!IsAnyDragActive() && !isKeyboardBlockedByUI && RootGameData::input.GetKeyPress(VK_CONTROL) && RootGameData::input.GetKeyTrigger(VK_Y)) {

				//【第17週-M2-3】やり直す操作が触るスロットを、Redo の前に集めておく（Undo と同じ理由）
				std::vector<int> redoneSlots;
				if (const EditorUndoAction* nextAction = undoManager.PeekRedo()) {
					redoneSlots = CollectUndoActionSlots(*nextAction);
				}

				UndoResult result = undoManager.Redo(vecBD_BlockDataList,
					[this](const PlacedObjectUndoExtra& extra, UndoDirection dir) { return CanApplyPlacedUndo(extra, dir); },
					[this](const PlacedObjectUndoExtra& extra, UndoDirection dir) { ApplyPlacedUndo(extra, dir); });

				if (result == UndoResult::Blocked) {
					ToastNotification::ShowFailure("Undoできませんでした（データの食い違いを検出）");
					ConsoleLogger::LogF("[Redo] データの食い違いを検出したため中止しました");
				}
				else if (result == UndoResult::Done) {
					RecountUsage();
					//【第17週-M2-3】やり直したスロットが見えていなければ、切り替えるか知らせる
					FollowUndoneSlots(redoneSlots, true);
				}
			}

			//テストプレイ用
			Vector2 mousePos = RootGameData::input.GetMousePos();
			bool TestPlayChecker = (TestPlayButtonPos.start.x <= mousePos.x) && (mousePos.x < TestPlayButtonPos.end.x) &&
				(TestPlayButtonPos.start.y <= mousePos.y) && (mousePos.y < TestPlayButtonPos.end.y);
			//ImGui側がマウスを使いたがっている場合は、クリックによるテストプレイ開始を無効化する
			bool testPlayClickAccepted = TestPlayChecker && input.GetMouseTrigger(MOUSE_LEFT) && !ImGui::GetIO().WantCaptureMouse;
			if ((!RootGameData::input.GetKeyPress(VK_SHIFT) && RootGameData::input.GetKeyTrigger(VK_SPACE)) || testPlayClickAccepted) {
				//一回仮保存を行う（第11週-M5：構造体にまとめて渡す）
				const bool testPlaySaved = SaveStageData(BuildStageFileContent(), TESTPLAY_SAVE_PATH);

				//第11週-M5（M5-9・不21）：保存に失敗したら、失敗トーストを出して遷移しない
				//（古いテストプレイ用のファイルで遊んでしまい「直したのに反映されない」と混乱するのを防ぐ）
				if (!testPlaySaved) {
					ToastNotification::ShowFailure("テストプレイ用の保存に失敗しました");
					ConsoleLogger::LogF("テストプレイ用の保存に失敗したため、テストプレイを開始しませんでした。");
				}
				else {
					//メインゲームシーンに映す
					RootGameData::gloInt_nowSceneID = MAIN_GAME;
					//テストプレイモードの起動
					RootGameData::gloBool_isTestPlayMode = true;

					ConsoleLogger::LogF("テストプレイ開始。ステージデータを一時保存しました。");
				}
			}

			//セーブボタン用のクリック判定（テストプレイボタンと同じ書き方。mousePosは上で取得済みのものをそのまま使う）
			bool SaveButtonChecker = (SaveButtonPos.start.x <= mousePos.x) && (mousePos.x < SaveButtonPos.end.x) &&
				(SaveButtonPos.start.y <= mousePos.y) && (mousePos.y < SaveButtonPos.end.y);
			bool saveButtonClickAccepted = SaveButtonChecker && input.GetMouseTrigger(MOUSE_LEFT) && !ImGui::GetIO().WantCaptureMouse;
			if (saveButtonClickAccepted) {
				ExecuteSave();
			}

		}
	}

	//エディタのサイズはMAXより上にはならないように常に監視する
	//じゃないとふとした表紙に領域外アクセスでエラー出かねないよ
	if (STAGE_X_MAX < EditorSize_WIDTH) {
		EditorSize_WIDTH = STAGE_X_MAX;
	}
	if (STAGE_Y_MAX < EditorSize_HEIGHT) {
		EditorSize_HEIGHT = STAGE_Y_MAX;
	}

}

void sceneEditor::Draw(void) {

	//投影モードと深度モードを毎フレーム明示的に設定する（第13週-M1）
	//「前フレームの状態が残っている」ことに依存させないため
	//
	//★エディタで深度テストを有効にしてはいけない★
	//グリッド線（Z=0.5）とブロック（Z=0.5）が同じZで描かれており、
	//前後関係は描画順で決まる前提で組まれている。有効にするとグリッド線がちらつく
	Renderer::SetProjectionMode(Projection_Ortho2D);
	Renderer::SetDepthMode(DepthMode_None);

	BgDraw(); //背景描画

	//画面の配列の範囲を取得する
	int xMin = 0, xMax = 0, yMin = 0, yMax = 0;
	RootGameData::camera.GetViewableGridRange(xMin, xMax, yMin, yMax);


	//この下の一個のオブジェクトを使いまわす方式って許されるんすね
	// ↑らしい。正直良く分からんけど、なんか良いんだって

	//第11週-M2：枠ごとのフレーム情報（SRV・形・欠損か・内蔵か）を、Drawの最初に1回だけまとめて作る（M2-4）
	//★フレームをまたいで保持しない（第10週のルール）ため、必ずローカル変数にすること★
	//第11週-M5（M5-10）：1件分の情報が無い外部の枠・未使用の枠は、欠損用の画像（Renderer::GetMissingTextureSRV()）で描く
	std::array<SlotFrameInfo, PALETTE_SLOT_ARRAY_SIZE> frameInfo;
	m_paletteTable.BuildFrameInfo(RootGameData::externalTextures, Obj_BuiltinBlock.GetTextureSRV(), Renderer::GetMissingTextureSRV(), frameInfo);

	//取得した配列範囲の描画処理を行う
	for (int x = xMin; x <= xMax; x++) {
		for (int y = yMin; y <= yMax; y++) {

			//配列の場所のIDを取得
			size_t vecIndex = get_vectorIndex(nowLayer, nowDepth, x, y);
			//配置されているパレット値を取得する（第11週-M2：テクスチャIDではなく、対応表(PaletteAssetTable)の枠番号）
			int paletteValue = vecBD_BlockDataList[vecIndex];

			//空白マス（0）は、背景が透けて見えて分かりにくいため、黒いパネルで明示的に塗りつぶす
			if (paletteValue == 0) {

				//【第13週-M2】定数化。あわせてコメントの誤りを修正
				//（0.4は0.5より「手前」なので、従来のコメント「少し奥に置く」は実態と逆だった）
				Vector3 EmptyPos = { 0.0f, 0.0f, EDITOR_DRAW_Z_EMPTY }; //ブロックより少し手前に置く
				EmptyPos = gridSystem.GridToWorld(x, y);

				Obj_Panel.SetColor(MakeFloat4(0.0f, 0.0f, 0.0f, 1.0f));
				Obj_Panel.SetPos(EmptyPos);
				Obj_Panel.SetSize(MakeFloat3(GRID_CELL_SIZE, GRID_CELL_SIZE, 0.0f));
				Obj_Panel.Draw();
			}
			//第11週-M2：白いパネルをやめ、枠ごとのフレーム情報（実際の画像）で描く（M2-5）
			else if (IsBlockCell(paletteValue)) {

				//paletteValueは対応表の枠番号そのものなので、そのままframeInfoの添字に使える
				const SlotFrameInfo& info = frameInfo[paletteValue];
				Vector2 cellCenter = gridSystem.GridToWorld(x, y);

				if (info.isBuiltIn) {
					//内蔵：標準ブロック用のオブジェクト自身のテクスチャで描く
					ApplyBlockShapeToObject(Obj_BuiltinBlock, cellCenter, info.shape, EDITOR_DRAW_Z_BLOCK);
					Obj_BuiltinBlock.Draw();
				}
				else {
					//外部（欠損時は欠損用の画像＝マゼンタ・黒の市松模様。第11週-M5）：色を白にしたオブジェクトへ、SRVを都度渡して描く
					Obj_ExternalBlockPanel.SetColor(MakeFloat4(1.0f, 1.0f, 1.0f, 1.0f));
					ApplyBlockShapeToObject(Obj_ExternalBlockPanel, cellCenter, info.shape, EDITOR_DRAW_Z_BLOCK);
					Obj_ExternalBlockPanel.DrawWithTexture(info.srv);

					//第11週-M5（M5-14）：完全に透明な画像（外接矩形なし＝当たり判定なし）のブロックは、
					//置いても何も見えないので、そのマスの外周に点線の枠を描いて「ここに置いてある」ことを示す
					//（欠損の枠はhasColliderが既定のtrueなので対象にならない）
					if (!info.isMissing && !info.shape.hasCollider) {
						DrawDottedCellFrame(cellCenter);
					}
				}
			}
			//ギミックの原点・占有マス（-1）は、ここでは何も描かない。
			//第11週-M2：ギミックの描画は、マスの走査とは別にこの後で1回だけ行う（不13・不58）

		}
	}

	//第12週-M2（仕様書12章）：他のスロットの奥にある物の透かし（今のスロットの空きマスにだけ灰色で塗る）
	//★マスのループの直後・ギミックの前：空きマスの黒の上に重ね、今のスロットのギミックには隠れるようにする★
	//範囲は、マスのループと同じ変数をそのまま渡す（別の範囲を取らない）
	GhostBackDraw(xMin, xMax, yMin, yMax);

	//【エディタの影の目安】ブロックと透かしの上・ギミックの下に描く（ギミックの見た目は隠さない）
	if (m_showShadowHint) ShadowHintDraw(xMin, xMax, yMin, yMax, frameInfo);

	//第11週-M2：ギミックの描画を、マスの走査とは別に1回だけ行う（不58）
	//今のレイヤー・depthかつ画面内（xMin~xMax, yMin~yMax）のものだけを、今までと同じ見た目で描く
	for (const StageGimmickData& gimmick : vecGM_StageGimmickList) {

		if (gimmick.layerID != nowLayer || gimmick.depthID != nowDepth) {
			continue;
		}
		if (gimmick.gridX < xMin || gimmick.gridX > xMax || gimmick.gridY < yMin || gimmick.gridY > yMax) {
			continue;
		}

		//M3のGimmickDraw()と同じ、BuildGimmickAABB()を再利用する
		TerrainAABB aabb = BuildGimmickAABB(gimmick);
		Vector3 drawPos = MakeFloat3(aabb.pos.x * GRID_CELL_SIZE, aabb.pos.y * GRID_CELL_SIZE, 0.5f);
		Vector3 drawSize = MakeFloat3(aabb.size.x * GRID_CELL_SIZE, aabb.size.y * GRID_CELL_SIZE, 0.0f);

		Obj_GimmickPanel.SetPos(drawPos);
		Obj_GimmickPanel.SetSize(drawSize);

		//【AL-2 ギミック描画の3D化】色はインゲームと共通の GetGimmickColor() を使う（直書きの色分けをやめた）
		Obj_GimmickPanel.SetColor(GetGimmickColor(gimmick));

		Obj_GimmickPanel.Draw();

		//【AL-2 ギミック描画の3D化】反射壁なら、向きの矢印を板の上に描く（インゲームと同じ計算の関数を使う）
		if (gimmick.gimmickType == Gimmick_ReflectWall) {
			DrawReflectArrow2D(gimmick, MakeFloat2(drawPos.x, drawPos.y), (std::min)(drawSize.x, drawSize.y));
		}
	}

	//【AL-2 敵基盤3b】敵の描画：種類の色の単色パネル（1マス）。今のレイヤー・depthかつ画面内のものだけ（ギミックと同じ）
	//描画オブジェクトはギミックの板を使い回す（位置・大きさ・色を毎回設定する）
	for (const StageEnemyData& enemy : vecEN_StageEnemyList) {

		if (enemy.layerID != nowLayer || enemy.depthID != nowDepth) {
			continue;
		}
		if (enemy.gridX < xMin || enemy.gridX > xMax || enemy.gridY < yMin || enemy.gridY > yMax) {
			continue;
		}

		//マスの中心のワールド座標（ピクセル）に、1マス分の大きさで描く
		const Vector2 cellCenter = gridSystem.GridToWorld(enemy.gridX, enemy.gridY);
		Obj_GimmickPanel.SetPos(MakeFloat3(cellCenter.x, cellCenter.y, 0.5f));
		Obj_GimmickPanel.SetSize(MakeFloat3(GRID_CELL_SIZE, GRID_CELL_SIZE, 0.0f));
		Obj_GimmickPanel.SetColor(EnemyEditorColor(enemy.typeID, 1.0f));
		Obj_GimmickPanel.Draw();
	}

	//【第15週-M0】スタート・ゴール（占有範囲の薄い枠＋働く範囲の濃い塗り。他のスロットの物は透かしがオンの時だけうっすら）
	//★ギミック・敵の後：同じ「配置物」のグループとして描く。グリッド線より前なので、線が上に重なる★
	MarkerDraw();

	//【第21週-M6 掛け合い③】会話の印（スタート・ゴールと同じ「配置物」のグループとして、グリッド線より前に描く）
	TalkMarkerDraw();

	//グリッド配置
	GridDraw(xMin, xMax, yMin, yMax);

	//第12週-M2（仕様書12章）：他のスロットの手前にある物の透かし（まとまりの外周の紫の枠）
	//★グリッド線の後・MoveOriginDimDraw()の前：今のスロットのブロックやグリッド線の上に出し、移動・範囲塗りの表示はさらにその上に重ねる★
	GhostFrontDraw(xMin, xMax, yMin, yMax);

	//第11週-M7（仕様書7-5）：移動中、動かしている物の元の位置を半透明の黒い板で暗くする
	//★MovePreviewDraw()より前に描く★（エディタは深度テストを切っていて前後は描く順で決まるため、後に描くと浮いている本体まで暗くなる）
	MoveOriginDimDraw();

	//第11週-M3：配置前のマウス追従・半透明プレビュー（ブロック・グリッド線より手前、UIより奥。M3-5）
	PlacementPreviewDraw(xMin, xMax, yMin, yMax);

	//範囲の見た目は位置
	RectDragPreviewDraw();

	//第11週-M6：選択範囲・マウスの下のマスの枠・範囲選択中の矩形（M6-3・M6-7）
	SelectionDraw();

	//第11週-M6：移動のドラッグ中のプレビュー（動かす中身を移動先に半透明で描く。M6-7）
	MovePreviewDraw();

	//第11週-M7（仕様書7-4）：判定待ち中の円のゲージ（ImGuiの前面の描画リストに描くので、どのウィンドウよりも手前に出る）
	PressGaugeDraw();

	//UIエリア配置
	UIAreaDraw();

	//第9週-M4：パレット選択・パラメータ入力UI
	PaletteUIDraw();

	//【ステージエディタの道具箱】右の列の道具箱（旧：右パネル・左下の操作ヘルプ・浮いていた会話の印の窓をまとめた）
	ToolboxDraw();

	//第11週-M4：画像の設定ウィンドウ（開いているときだけ描く）
	AssetSettingsWindowDraw();

	//テストプレイ用
	UIDraw();

	//【ステージエディタの道具箱】操作ヘルプUI（左下）は道具箱の「操作」タブへ移した

	//詳細ガイド（画面暗転オーバーレイ）の表示
	GuideOverlayDraw();

	// 一括削除パネル（最前面）
	DeleteDraw();

	//第12週-M1：編集スロット切替パネル（旧LayerStatusDraw()の置き換え。場所はそのまま）
	EditSlotPanelDraw();

	//【第21週-M6 掛け合い③】会話の印の窓は、【ステージエディタの道具箱】で道具箱の「会話」タブへ移した

	//第11週-M6（M6-3）：UIエリアを隠しているときの「モード：選択」の表示
	//第11週-M7（仕様書6-3）：状態の表示をまとめた（選択モード・範囲塗り：空きマスだけ・移動：上書きしない）
	EditorStatusLabelDraw();

	//読み込み済み外部画像の一覧（第10週-M2・_DEBUG限定機能）
#ifdef _DEBUG
	if (isShowExternalTextureDebug) {
		DrawExternalTextureDebugWindow();
	}
#endif

	//第11週-M7：操作感の調整ウィンドウ（F8・_DEBUG限定機能。F9の一覧と同じ扱い）
#ifdef _DEBUG
	if (isShowTuningWindow) {
		TuningWindowDraw();
	}
#endif
}

void sceneEditor::Uninit(void) {
	Obj_BackGround.Uninit();
	Obj_Panel.Uninit();
	Obj_GimmickPanel.Uninit();
	Obj_BuiltinBlock.Uninit(); //第11週-M1で追加したcls_Objectの後片付け
	Obj_ExternalBlockPanel.Uninit(); //第11週-M2で追加したcls_Objectの後片付け
	Obj_PlacementPreview.Uninit(); //第11週-M3で追加したcls_Objectの後片付け
	Obj_RectPreviewPanel.Uninit();


	Obj_gridLine_WIDTH.Uninit();
	Obj_gridLine_HEIGHT.Uninit();

	Obj_ClearPanel.Uninit();
	Obj_ClearPanelGuide.Uninit();

	undoManager.ResetHistory();

	Obj_TestPlayButton.Uninit();
	Obj_SaveButton.Uninit();
}

//いわゆるコピー用
//ポインタでシーンの管理をやろうと思ったら必要になった
//中身は万が一のストッパー要因的な、あるいはシーン切り替えでの初期化事項的な
void sceneEditor::SceneTrans(void) {

	//第11週-M2（M2-11）：失敗トーストの表示位置を、上のエリアの下端+10に下げる
	//★この後で呼ぶFlushStartupNotifications()（起動時の失敗トースト）にも効かせるため、先頭付近に置く★
	ToastNotification::SetFailureTopOffset(static_cast<float>(UIArea_TopHeight) + 10.0f);

	//第11週-M4（M4-11）：設定ウィンドウを閉じ、処理していない適用の要求を捨てる（不49）
	m_assetPalette.CloseSettingsWindowAndDiscardRequest();

	//第11週-M6（M6-9・不8）：すべてのドラッグの状態・選択範囲・選択モードをリセットする
	//（ドラッグの途中でテストプレイへ行って戻ってきても、途中の状態が残らないようにする）
	CancelAllDrags();
	m_isSelectionMode = false;
	ClearSelection();
	m_prevSelectedCategory = m_selectedCategory;
	m_assetPalette.ConsumeActivatedFlag(); //残っていたフラグも捨てる

	//【第13週-M3】エディタは正射影のため、クランプマージンを 0 に戻す
	//マージンが残っていると、ステージ外まで自由にスクロールできてしまい、
	//編集時に「どこまでが有効範囲か」が分からなくなる
	RootGameData::camera.SetClampMargin(0.0f, 0.0f);

	// カメラにステージサイズを渡す（クランプ計算に必要）
	RootGameData::camera.SetStageSize(EditorSize_WIDTH, EditorSize_HEIGHT);

	//【第15週-M0】どこを映すか（図SG-8・図SG-25の②）
	//★ステージの大きさ・余白の設定より後に置く★（範囲の制限が今のステージの大きさで掛かるように）
	//前のシーンがゲーム（テストプレイから戻った）で、覚えた位置があれば、出る直前の位置に戻す
	//（gloBool_isTestPlayMode は戻る時点でゲーム側が下ろしているので使わない。gloInt_oldSceneID はこの関数の最後まで遷移元のまま）
	//それ以外（タイトルから入った等）は、スタート（無ければ左下）を映す
	if (RootGameData::gloInt_oldSceneID == MAIN_GAME && RootGameData::gloBool_hasEditorCameraPos) {
		RootGameData::camera.SnapTo(RootGameData::gloVec3_editorCameraPos);
	}
	else {
		FocusInitialView();
	}
	//使い終わった印は下ろす（どちらの場合も）
	RootGameData::gloBool_hasEditorCameraPos = false;

	//カメラのスクロールとドラッグのスクロールを許可する
	RootGameData::camera.SetScroll(true);
	RootGameData::camera.SetDragScroll(true);

	//シーン切り替え時にはグリッドとUIの表示をOnにしておく
	isShowGrid = true;
	isShowUIArea = true;
	m_showGhost = true; //第12週-M2：他のスロットの透かしもオンに戻す

	//シーンをまたいで詳細ガイドの表示状態が残らないようにリセットする
	isShowGuideOverlay = false;

	//【ステージエディタの道具箱】エディタに入り直したら「置く」タブから始める（T1）。ガイドを開く要求も残さない
	m_toolboxTab = ToolboxTab::Place;
	m_toolboxPrevTab = ToolboxTab::Place;
	m_requestedToolboxTab = ToolboxTab::Place;
	m_requestOpenGuide = false;
	m_requestedSelectionMode.reset(); //スロットの窓の「置く」「選ぶ」の要求も残さない

	//第11週-M7（仕様書10-3）：詳細ガイドの項目は、エディタに入り直したら先頭（配置・編集）に戻す
	m_guidePageIndex = 0;

	//第11週-M7（仕様書6-1）：チェックボックス2つ（「範囲塗り：空きマスだけ」「移動：上書きしない」）は、
	//エディタに入るたびにオフへ戻す（ファイルには保存しない）
	m_fillEmptyOnly = false;
	m_moveNoOverwrite = false;

	//undo/redoの履歴も消しておく
	undoManager.ResetHistory();

	//第12週-M1（仕様書8章・9章）：パネルの要求を空にし、スロットごとの「*」の印を数え直す
	//★nowLayer・nowDepthはここで初期化しない（テストプレイから戻っても同じスロットで続けるため）★
	m_requestedEditSlot.reset();
	RecountUsage();

	RootGameData::gloBool_isTestPlayMode = false;

	//読み込めなかった外部画像があれば、ここでトーストとして知らせる（第10週-M1）
	//起動直後はタイトル画面で、その場でトーストを出しても文脈が分からないため、
	//外部画像を扱う場所であるエディタに入ったこのタイミングで出す
	//
	//【遷移元をタイトルに限定する理由】
	//テストプレイからエディタへ戻ってきたときにまで毎回出ると鬱陶しいため、そちらは出さない。
	//一方、タイトルへ戻ってから改めてエディタに入ったときは、そのユーザー操作の区切りとして
	//もう一度知らせてほしいという要望に応じ、こちらは毎回出す
	//（gloInt_oldSceneIDは、この関数の最後で更新されるまでは「遷移元のシーンID」を保持している）
	//※第10週-M3で「フォルダの自動監視を開始できなかった」通知も同じ仕組みでここに加わった
	//　（後から探しやすいよう、あえて関数の最後の方に置いている）
	if (RootGameData::gloInt_oldSceneID == TITLE) {
		RootGameData::externalTextures.FlushStartupNotifications();
	}

	//これが最後に必須となる
	RootGameData::gloInt_oldSceneID = RootGameData::gloInt_nowSceneID;
}

//このシーンから変えるとき、これを実行する必要アリ
void sceneEditor::SceneTrans_After() {
	//【第15週-M0】★camera.Reset() より前に★、今の画面位置と「覚えた」印を書く（図SG-25の①）
	//（戻すかどうかは、エディタに入る時に前のシーンを見て決める。タイトル等へ出た時に書いても、そちらでは使われない）
	RootGameData::gloVec3_editorCameraPos = RootGameData::camera.GetPos();
	RootGameData::gloBool_hasEditorCameraPos = true;

	// エディタ退出時にカメラを原点にリセット（他シーンへの影響を防ぐ）
	RootGameData::camera.Reset();
	RootGameData::camera.SetScroll(false);
	RootGameData::camera.SetDragScroll(false);

	//undo/redoの履歴も消しておく
	undoManager.ResetHistory();

	//第11週-M2（M2-11）：失敗トーストの位置を既定値に戻す
	ToastNotification::ResetFailureTopOffset();
}

void sceneEditor::SetObject(void) {

	//ImGui側（ヘルプUI等）がマウス入力を使いたがっている場合は、配置処理を行わない
	if (ImGui::GetIO().WantCaptureMouse)
		return;

	//Shiftキーを押している間は、範囲塗りつぶしモード（SetObjectRect）に処理を譲る
	if (RootGameData::input.GetKeyPress(VK_SHIFT))
		return;

	//左クリックがされていないなら戻す
	if (!RootGameData::input.GetMouseTrigger(MOUSE_LEFT))
		return;

	// マウスのスクリーン座標を取得する(左上原点)
	Vector2 mouseScreenPos = input.GetMousePos();

	//第11週-M2：一連のガード処理（範囲外・UIエリア内・座標変換・ステージ範囲外）を
	//TryGetGridUnderMouse()にまとめて任せる（DeleteObject()等と同じ処理の重複を避ける）
	GridSnapResult snapResult;
	if (!TryGetGridUnderMouse(mouseScreenPos, snapResult)) {
		return;
	}

	//第11週-M7（仕様書4-1。M2-10の優先順位の4番目）：埋まっているマスで左ボタンを押したら、判定待ちを始める
	//（第11週-M6では押した瞬間に1個移動を始めていたが、M7で「離したら上書き・押し続けたら1個移動」に変えた）
	//上書き・1個移動・取り消しのどれになるかは、毎フレームUpdatePressPending()が判定する
	//★中身を集める（CollectPayloadAtCell()）のと、エッジスクロールの有効化は、ここではしない★
	//（長押しが成立した時点へ移した。判定待ちの間はカメラを止めておくため）
	//（カテゴリがブロックでもギミックでも同じ。配置の前に判定する）
	//【第15週-M0】マーカーの占有範囲のマス（マスの値は0）も「埋まっているマス」として扱う
	//（離したら上書き＝マーカーなら置き直し・他の物なら置けない、押し続けたら1個移動＝マーカーごと動く）
	{
		size_t pressVecID = get_vectorIndex(nowLayer, nowDepth, snapResult.gridX, snapResult.gridY);
		if (vecBD_BlockDataList[pressVecID] != 0 || IsProtectedCell(snapResult.gridX, snapResult.gridY, nowLayer, nowDepth)) {

			m_dragKind = EditorDragKind::PressPending;
			m_pressGridX = snapResult.gridX;
			m_pressGridY = snapResult.gridY;
			m_dragCurrentGridX = snapResult.gridX;
			m_dragCurrentGridY = snapResult.gridY;

			//押した瞬間の時刻を記録する（経過時間＝今の時刻−この時刻。UpdatePressPending()で毎フレーム計算する）
			m_pressStartTime = std::chrono::steady_clock::now();
			m_pressElapsedSeconds = 0.0f;
			return;
		}
	}

	//第9週-M4：選択中のカテゴリがギミックの場合、ブロックとは別処理を行い、ここで完結させる
	if (m_selectedCategory == Category_Gimmick) {

		//TileFill種別（破壊可能型・常時ダメージ型）は常に1×1固定。それ以外はImGuiで設定した値を使う
		const GimmickDefinition& def = GetGimmickDefinitionTable().Table[m_selectedGimmickType];
		int placeWidth = def.allowSizeEdit ? m_pendingWidthInCells : 1;
		int placeHeight = def.allowSizeEdit ? m_pendingHeightInCells : 1;

		EditorEdit edit;
		if (!PlaceSingleGimmick(edit, snapResult.gridX, snapResult.gridY, placeWidth, placeHeight)) {
			ConsoleLogger::LogF("[SetObject] ギミック配置失敗：ステージ範囲外にはみ出すか、スタート・ゴールの占有範囲に掛かります");
			return;
		}
		CommitEdit(edit);

		ConsoleLogger::LogF("[SetObject] ギミック配置しました。(gridX={}, gridY={}, type={})",
			snapResult.gridX, snapResult.gridY, static_cast<int>(m_selectedGimmickType));

		return;
	}

	//【AL-2 敵基盤3b】選択中のカテゴリが敵の場合：そのマスに1体置き、ここで完結させる
	//★ここで return しないと、下のブロックの配置に落ちてしまう★（今までは「ギミックでなければブロック」だったため）
	if (m_selectedCategory == Category_Enemy) {

		EditorEdit edit;
		if (!PlaceSingleEnemy(edit, snapResult.gridX, snapResult.gridY)) {
			ConsoleLogger::LogF("[SetObject] 敵配置失敗：ステージ範囲外か、スタート・ゴールの占有範囲です");
			return;
		}
		CommitEdit(edit);

		ConsoleLogger::LogF("[SetObject] 敵を配置しました。(gridX={}, gridY={}, 種類={})",
			snapResult.gridX, snapResult.gridY, GetEnemyTypeDefinition(m_selectedEnemyType).displayName);
		return;
	}

	//【第15週-M0】選択中のカテゴリがマーカーの場合：クリックしたマスを足元にして置き、ここで完結させる
	//★ここで return しないと、下のブロックの配置に落ちてしまう★（敵と同じ理由）
	if (m_selectedCategory == Category_Marker) {
		EditorEdit edit;
		if (!PlaceMarker(edit, m_selectedMarkerType, snapResult.gridX, snapResult.gridY)) {
			ConsoleLogger::LogF("[SetObject] {}を置けません：占有範囲がステージからはみ出すか、相手のマーカーと重なります",
				GetMarkerDisplayName(m_selectedMarkerType));
			return;
		}
		CommitEdit(edit);

		ConsoleLogger::LogF("[SetObject] {}を置きました。(足元=({}, {}), layer={}, depth={})", GetMarkerDisplayName(m_selectedMarkerType),
			snapResult.gridX, snapResult.gridY, static_cast<int>(nowLayer), static_cast<int>(nowDepth));
		return;
	}


	// 現在のレイヤー・depth・グリッド番号から、配列の位置を求める
	size_t vecID = get_vectorIndex(nowLayer, nowDepth, snapResult.gridX, snapResult.gridY);

	//埋まっているマスは、上の判定待ちの開始で既に処理している（ここに来るのは空きマスだけ）

	//第11週-M2：アクティブ画像の枠を得る（この1回の操作につき1回だけ。M2-6）
	int slotIndex = ResolveActiveSlotForPlacement();
	if (slotIndex == -1) {
		ToastNotification::ShowFailure("このステージで使える画像は119種類までです");
		return;
	}

	EditorEdit edit;
	WriteCell(edit, vecID, slotIndex);
	CommitEdit(edit);

	// デバッグ確認用に、コンソールへログを出す
	ConsoleLogger::LogF("配置しました。(gridX={}, gridY={}, layer={}, depth={}) 総数：{}個", snapResult.gridX, snapResult.gridY, static_cast<int>(nowLayer), static_cast<int>(nowDepth), vecBD_BlockDataList.size());

}

void sceneEditor::DeleteObject(void) {

	//ImGui側（ヘルプUI等）がマウス入力を使いたがっている場合は、削除処理を行わない
	if (ImGui::GetIO().WantCaptureMouse)
		return;

	//Shiftキーを押している間は、範囲削除モード（DeleteObjectRect）に処理を譲る
	if (RootGameData::input.GetKeyPress(VK_SHIFT))
		return;

	//右クリックがされていないなら戻す
	if (!RootGameData::input.GetMouseTrigger(MOUSE_RIGHT))
		return;

	//第11週-M6：このフレームの右クリックを、1個移動の取り消しで使い切っていたら削除しない（M6-2）
	if (m_consumedRightClickThisFrame)
		return;

	//第11週-M6：1個移動のドラッグ中は削除しない（保険。通常は上の取り消しで先に拾われる）
	if (m_dragKind != EditorDragKind::None)
		return;

	// マウスのスクリーン座標を取得する(左上原点)
	Vector2 mouseScreenPos = input.GetMousePos();

	GridSnapResult snapResult;
	if (!TryGetGridUnderMouse(mouseScreenPos, snapResult)) {
		return;
	}

	//【第15週-M0】マーカーの占有範囲のどのマスでも、右クリックでそのマーカーが消える（仕様書6-4）
	//（マーカーはマスに何も書かないので、マスの値を見る前に調べる）
	if (IsProtectedCell(snapResult.gridX, snapResult.gridY, nowLayer, nowDepth)) {
		EditorEdit markerEdit;
		RemoveMarkersInRect(markerEdit, snapResult.gridX, snapResult.gridY, snapResult.gridX, snapResult.gridY);
		CommitEdit(markerEdit);
		return;
	}

	// 現在のレイヤー・depth・グリッド番号から、配列の位置を求める
	size_t vecID = get_vectorIndex(nowLayer, nowDepth, snapResult.gridX, snapResult.gridY);

	//入力前に数値を取得しておく
	int oldValue = vecBD_BlockDataList[vecID];

	//何もない場合は削除処理自体を行わない
	if (oldValue == 0) {
		return;
	}

	//占有マーカー(-1)、または配置物の原点の枠番号（120〜127）なら、
	//単独のマスではなくインスタンス全体を削除する
	//【AL-2 敵基盤3a】パレットのカテゴリ（Category_Gimmick）で見ていた所を、配置物全般の判定にした
	const bool isPlacedCell = (oldValue == -1) || IsPlacedObjectPaletteValue(oldValue);

	EditorEdit edit;

	if (isPlacedCell) {
		//第11週-M2：レイヤー・depthを条件に含めて探す（不13）。全種類の一覧から探して取り除く
		if (!RemovePlacedAt(edit, nowLayer, nowDepth, snapResult.gridX, snapResult.gridY)) {
			return; //データの食い違いの保険（通常は起きない）
		}
		CommitEdit(edit);

		ConsoleLogger::LogF("[DeleteObject] 配置物を削除しました。(gridX={}, gridY={})", snapResult.gridX, snapResult.gridY);
		return;
	}

	// 0は空白用の予約値なので、固定で良い
	WriteCell(edit, vecID, 0);
	CommitEdit(edit);

	// デバッグ確認用に、コンソールへログを出す
	ConsoleLogger::LogF("削除しました。(gridX={}, gridY={}, layer={}, depth={})", snapResult.gridX, snapResult.gridY, static_cast<int>(nowLayer), static_cast<int>(nowDepth));
}

void sceneEditor::SetObjectRect(void) {

	//ドラッグ中フラグが立っているのに、マウスボタンが押されてもいないし
	//離された瞬間でもない場合は、リリースを取りこぼしている可能性が高いので強制解除する
	//（SetCapture()を使っていないため、ウィンドウ外でボタンを離すと検知できないことがある）
	//※GetMouseRelease()も条件に入れているのは、通常のリリース処理より先にここが動いて
	//　塗りつぶしがキャンセルされてしまうのを防ぐため
	if (m_isRectDragging
		&& !RootGameData::input.GetMousePress(MOUSE_LEFT)
		&& !RootGameData::input.GetMouseRelease(MOUSE_LEFT)) {
		m_isRectDragging = false;
		RootGameData::camera.SetEdgeScroll(false);
	}

	//ImGui側がマウスを使いたがっている場合は行わない
	if (ImGui::GetIO().WantCaptureMouse)
		return;

	//Shiftキーは「ドラッグの開始条件」としてのみ要求する
	//ドラッグ開始後は、途中でShiftを離しても継続させる
	//（エッジスクロールの導入でドラッグがステージ全体に及ぶようになり、
	//　Shiftを押し続ける時間が大幅に伸びたため。うっかり離しただけで
	//　選択した広範囲が全部やり直しになるのを防ぐ）
	//Ctrl+Delete（パネルを開いた後はCtrlを離してよい）と同じ扱いに揃えている
	if (!m_isRectDragging && !RootGameData::input.GetKeyPress(VK_SHIFT)) {
		return;
	}

	//第11週-M2（M2-10）：Ctrlを押している間は、範囲塗りつぶしを新しく開始しない
	//（開始済みのドラッグは、そのまま継続させる）
	if (!m_isRectDragging && RootGameData::input.GetKeyPress(VK_CONTROL)) {
		return;
	}

	Vector2 mouseScreenPos = RootGameData::input.GetMousePos();

	//Shift＋左クリックの瞬間：ドラッグ開始地点を記録する（まだ配置はしない）
	if (RootGameData::input.GetMouseTrigger(MOUSE_LEFT)) {
		GridSnapResult startResult;
		if (TryGetGridUnderMouse(mouseScreenPos, startResult)) {
			m_isRectDragging = true;
			//ドラッグ開始に合わせて、エッジスクロールを有効にする
			RootGameData::camera.SetEdgeScroll(true);
			m_rectStartGridX = startResult.gridX;
			m_rectStartGridY = startResult.gridY;
			//プレビュー用の現在地点も、ひとまず開始地点と同じにしておく
			m_rectPreviewGridX = startResult.gridX;
			m_rectPreviewGridY = startResult.gridY;
		}
		return;
	}

	if (m_isRectDragging) {

		//ドラッグ中は毎フレーム、現在のマウス位置をプレビュー用に更新する
		GridSnapResult currentResult;
		if (TryGetGridUnderMouse(mouseScreenPos, currentResult)) {
			m_rectPreviewGridX = currentResult.gridX;
			m_rectPreviewGridY = currentResult.gridY;
		}

		//左クリックを離した瞬間：実際に範囲塗りつぶしを行う
		if (RootGameData::input.GetMouseRelease(MOUSE_LEFT)) {
			m_isRectDragging = false;
			//ドラッグ終了に合わせて、エッジスクロールを止める
			RootGameData::camera.SetEdgeScroll(false);

			int minX = (std::min)(m_rectStartGridX, m_rectPreviewGridX);
			int maxX = (std::max)(m_rectStartGridX, m_rectPreviewGridX);
			int minY = (std::min)(m_rectStartGridY, m_rectPreviewGridY);
			int maxY = (std::max)(m_rectStartGridY, m_rectPreviewGridY);

			//第9週-M4：選択中のカテゴリがギミックの場合、dragBehaviorに応じて分岐する
			if (m_selectedCategory == Category_Gimmick) {

				const GimmickDefinition& def = GetGimmickDefinitionTable().Table[m_selectedGimmickType];

				if (def.dragBehavior == DragBehavior_Disabled) {
					//ドラッグ操作自体を無視する
					ConsoleLogger::LogF("[SetObjectRect] この種別はドラッグ配置に対応していません");
					return;
				}

				if (def.dragBehavior == DragBehavior_TileFill) {
					//ドラッグ範囲の各マスに、独立した1×1のギミックをそれぞれ配置する
					EditorEdit edit;
					int placedCount = 0;
					for (int y = minY; y <= maxY; ++y) {
						for (int x = minX; x <= maxX; ++x) {
							//第11週-M7（仕様書6章）：「範囲塗り：空きマスだけ」がオンなら、空いていないマスは飛ばす
							//（オフなら今まで通り、PlaceSingleGimmick()がそのマスの物を消してから置く＝上書き）
							if (m_fillEmptyOnly && vecBD_BlockDataList[get_vectorIndex(nowLayer, nowDepth, x, y)] != 0) {
								continue;
							}
							if (PlaceSingleGimmick(edit, x, y, 1, 1)) {
								++placedCount;
							}
						}
					}
					CommitEdit(edit);
					ConsoleLogger::LogF("[SetObjectRect] TileFill配置：{}マス", placedCount);
					return;
				}

				if (def.dragBehavior == DragBehavior_SingleFootprint) {
					//ドラッグ範囲全体を1個のギミックのサイズとして扱う（9×9でクランプ）
					//【第17週-M2-3】範囲の計算は CalcSingleFootprintRect() にまとめた（プレビューと同じ計算にするため。結果は今まで通り）
					const GimmickRect rect = CalcSingleFootprintRect(minX, minY, maxX, maxY);
					EditorEdit edit;
					PlaceSingleGimmick(edit, rect.originX, rect.originY, rect.width, rect.height);
					CommitEdit(edit);
					ConsoleLogger::LogF("[SetObjectRect] SingleFootprint配置：({},{}) {}x{}", rect.originX, rect.originY, rect.width, rect.height);
					return;
				}
			}
			//【AL-2 敵基盤3b】敵はShift＋ドラッグで置かない（1体ずつ置く）
			//★ここで return しないと、下のブロックの範囲塗りに落ちてしまう★
			else if (m_selectedCategory == Category_Enemy) {
				ConsoleLogger::LogF("[SetObjectRect] 敵はドラッグ配置に対応していません（1体ずつ置いてください）");
				return;
			}
			//【第15週-M0】マーカーもShift＋ドラッグで置かない（各1個まで。クリックで置く）
			//★ここで return しないと、下のブロックの範囲塗りに落ちてしまう★（敵と同じ理由）
			else if (m_selectedCategory == Category_Marker) {
				ConsoleLogger::LogF("[SetObjectRect] スタート・ゴールはドラッグ配置に対応していません（クリックで置いてください）");
				return;
			}

			//第11週-M2：アクティブ画像の枠を得るのは、この範囲塗りつぶし1回につき1回だけ（M2-6）
			int slotIndex = ResolveActiveSlotForPlacement();
			if (slotIndex == -1) {
				ToastNotification::ShowFailure("このステージで使える画像は119種類までです");
				return;
			}

			EditorEdit edit;

			if (m_fillEmptyOnly) {
				//「範囲塗り：空きマスだけ」オン：今まで通り、空きマスにだけ塗る（第9週-M4の動作）
				for (int y = minY; y <= maxY; y++) {
					for (int x = minX; x <= maxX; x++) {
						size_t vecID = get_vectorIndex(nowLayer, nowDepth, x, y);

						//空きマスでなければスキップする（第9週-M4で追加）
						if (vecBD_BlockDataList[vecID] != 0) {
							continue;
						}

						//【第15週-M0】マーカーの占有範囲のマスだけ飛ばし、周りは塗る（仕様書6-3）
						if (IsProtectedCell(x, y, nowLayer, nowDepth)) {
							continue;
						}

						WriteCell(edit, vecID, slotIndex);
					}
				}
			}
			else {
				//第11週-M7（仕様書6章）：「範囲塗り：空きマスだけ」オフ（初期値）：範囲内をすべて上書きする
				//★先に、範囲に掛かるギミックを丸ごと消す★
				//（消さずにマスだけ書き換えると、インスタンスがリストに残る「幽霊化」が起きる。第9週-M4で防いだ問題）
				//★番号の大きい方から消す★（小さい方から消すと、消すたびにリストが詰まって残りの番号がずれる）
				//【AL-2 敵基盤3a】全種類の配置物を、番号の大きい方から取り除く関数にまとめた
				RemovePlacedInRect(edit, nowLayer, nowDepth, minX, minY, maxX, maxY);

				//範囲の全マスに書く（空きマスの判定をしない。同じ値のマスはWriteCell()が何もしない）
				for (int y = minY; y <= maxY; y++) {
					for (int x = minX; x <= maxX; x++) {
						//【第15週-M0】マーカーの占有範囲のマスだけ飛ばし、周りは塗る（マーカーは上書きされない。仕様書6-3）
						if (IsProtectedCell(x, y, nowLayer, nowDepth)) {
							continue;
						}
						WriteCell(edit, get_vectorIndex(nowLayer, nowDepth, x, y), slotIndex);
					}
				}
			}

			CommitEdit(edit);

			ConsoleLogger::LogF("範囲塗りつぶし配置しました。({}, {})～({}, {}) 計{}マス変更",
				minX, minY, maxX, maxY, edit.diffs.size());
		}
	}
}

void sceneEditor::DeleteObjectRect(void) {

	//SetObjectRect()と同じ保険。右クリック版
	if (m_isRectDragging_Delete
		&& !RootGameData::input.GetMousePress(MOUSE_RIGHT)
		&& !RootGameData::input.GetMouseRelease(MOUSE_RIGHT)) {
		m_isRectDragging_Delete = false;
		RootGameData::camera.SetEdgeScroll(false);
	}

	if (ImGui::GetIO().WantCaptureMouse)
		return;

	//SetObjectRect()と同じく、Shiftは開始条件としてのみ要求する
	if (!m_isRectDragging_Delete && !RootGameData::input.GetKeyPress(VK_SHIFT)) {
		return;
	}

	Vector2 mouseScreenPos = RootGameData::input.GetMousePos();

	//Shift＋右クリックの瞬間：ドラッグ開始地点を記録する
	//第11週-M7（B-2）：このフレームの右クリックを、移動・判定待ちの取り消しで使い切っていたら始めない
	//（関数の先頭で早期リターンにすると、上の強制解除の保険まで飛ばされるため、開始条件にだけ加える）
	if (!m_isRectDragging_Delete && !m_consumedRightClickThisFrame && RootGameData::input.GetMouseTrigger(MOUSE_RIGHT)) {
		GridSnapResult startResult;
		if (TryGetGridUnderMouse(mouseScreenPos, startResult)) {
			m_isRectDragging_Delete = true;
			RootGameData::camera.SetEdgeScroll(true);
			m_rectStartGridX_Delete = startResult.gridX;
			m_rectStartGridY_Delete = startResult.gridY;
			m_rectPreviewGridX = startResult.gridX;
			m_rectPreviewGridY = startResult.gridY;
		}
		return;
	}

	if (m_isRectDragging_Delete) {

		GridSnapResult currentResult;
		if (TryGetGridUnderMouse(mouseScreenPos, currentResult)) {
			m_rectPreviewGridX = currentResult.gridX;
			m_rectPreviewGridY = currentResult.gridY;
		}

		//右クリックを離した瞬間：実際に範囲削除を行う
		if (RootGameData::input.GetMouseRelease(MOUSE_RIGHT)) {
			m_isRectDragging_Delete = false;

			//ドラッグ終了に合わせて、エッジスクロールを止める
			RootGameData::camera.SetEdgeScroll(false);

			int minX = (std::min)(m_rectStartGridX_Delete, m_rectPreviewGridX);
			int maxX = (std::max)(m_rectStartGridX_Delete, m_rectPreviewGridX);
			int minY = (std::min)(m_rectStartGridY_Delete, m_rectPreviewGridY);
			int maxY = (std::max)(m_rectStartGridY_Delete, m_rectPreviewGridY);

			EditorEdit edit;

			//範囲にかかる配置物を先に、番号の大きい方から取り除く（第11週-M2ステップ0-6のつまずきやすい点）
			//【AL-2 敵基盤3a】全種類の配置物を取り除く関数にまとめた
			RemovePlacedInRect(edit, nowLayer, nowDepth, minX, minY, maxX, maxY);

			//【第15週-M0】占有範囲が一部でも掛かるマーカーも消す（ギミックと同じ）
			RemoveMarkersInRect(edit, minX, minY, maxX, maxY);

			//残りの通常ブロックを0にする
			for (int y = minY; y <= maxY; y++) {
				for (int x = minX; x <= maxX; x++) {
					size_t vecID = get_vectorIndex(nowLayer, nowDepth, x, y);
					if (vecBD_BlockDataList[vecID] == 0) {
						continue;
					}
					WriteCell(edit, vecID, 0);
				}
			}

			CommitEdit(edit);

			ConsoleLogger::LogF("範囲削除しました。({}, {})～({}, {}) 計{}マス変更{}",
				minX, minY, maxX, maxY, edit.diffs.size(), edit.placed.settings.hasChange ? "（マーカーも削除）" : "");
		}
	}
}

void sceneEditor::GridDraw(int xMin, int xMax, int yMin, int yMax) {
	//全て一番上に描画したいので、for文含めてここでやる必要がある

	//グリッドを表示する場合のみ行う
	if (!isShowGrid)
		return;

	//取得した配列範囲の描画処理を行う
	for (int x = xMin; x <= xMax; x++) {
		for (int y = yMin; y <= yMax; y++) {

			//別変数な理由はブロック位置を使う必要があるから
			Vector3 GridPos = { 0.0f, 0.0f, EDITOR_DRAW_Z_GRID };
			//グリッド位置は境界の座標を中心とする
			GridPos.x = (x * GRID_CELL_SIZE) - (SCREEN_WIDTH * 0.5f);
			GridPos.y = (SCREEN_HEIGHT * 0.5f) - (y * GRID_CELL_SIZE);

			//その上でグリッドが横方向か縦方向かによってそれぞれの方向にブロックサイズの半分の値を足す、あるいは引く必要アリ
			Vector3 glPos = {}; //なので別の変数を作る必要アリ

			//グリッドの横方向
			glPos = GridPos;
			glPos.x += (GRID_CELL_SIZE * 0.5f); //横方向は足す
			Obj_gridLine_WIDTH.SetPos(glPos);
			Obj_gridLine_WIDTH.SetSize(MakeFloat3(GRID_CELL_SIZE, 2, 0));
			Obj_gridLine_WIDTH.Draw();

			//グリッドの縦方向
			glPos = GridPos;
			glPos.y -= (GRID_CELL_SIZE * 0.5f); //縦方向は引く
			Obj_gridLine_HEIGHT.SetPos(glPos);
			Obj_gridLine_HEIGHT.SetSize(MakeFloat3(2, GRID_CELL_SIZE, 0));
			Obj_gridLine_HEIGHT.Draw();
		}
	}

}

void sceneEditor::BgDraw() {

	//なしの時はとりあえず確認の為に一回表示しておく
	if (now_BgPresetID == BackgroundPresetID::BG_NONE) {
		Obj_BackGround.Draw();
		return;
	}

	const BackgroundPresetParam& param = BgPreset.Bg_Preset[now_BgPresetID];

	Vector3 camPos = RootGameData::camera.GetPos();
	float screenHalfW = SCREEN_WIDTH * 0.5f;
	float screenHalfH = SCREEN_HEIGHT * 0.5f;
	float screenLeft = camPos.x - screenHalfW;
	float screenRight = camPos.x + screenHalfW;
	float screenBottom = camPos.y - screenHalfH;
	float screenTop = camPos.y + screenHalfH;

	switch (param.scrDir)
	{
	case ScrollDirection::HorizontalScroll:
	{
		// 視差係数に応じて必要なタイル高さを計算（最低でも画面高さは保証）
		float camScrollRangeY = EditorSize_HEIGHT * GRID_CELL_SIZE - SCREEN_HEIGHT;
		float requiredH = SCREEN_HEIGHT + camScrollRangeY * (1.0f - param.parallaxY);

		// 視差Y: カメラ移動量に係数をかけた分だけ背景を動かす
		float tileY = camPos.y * param.parallaxY - (camScrollRangeY * 0.5f) * (1.0f - param.parallaxY);

		float tileH = requiredH > SCREEN_HEIGHT ? requiredH : (float)SCREEN_HEIGHT;

		// アスペクト比を保ちつつ幅を計算（最低でも画面幅は保証）
		float scaleRatio = tileH / param.imageSize.y;
		float tileW = param.imageSize.x * scaleRatio;
		tileW = tileW > SCREEN_WIDTH ? tileW : (float)SCREEN_WIDTH;

		// ステージ左端を基点にX方向へタイルを並べる
		float stageLeft = -SCREEN_WIDTH * 0.5f;
		float relLeft = screenLeft - stageLeft;
		float relRight = screenRight - stageLeft;

		int firstX = (int)floorf(relLeft / tileW) - 1;
		int lastX = (int)ceilf(relRight / tileW) + 1;

		for (int i = firstX; i <= lastX; i++)
		{
			float tileX = stageLeft + i * tileW + tileW * 0.5f;
			Obj_BackGround.SetPos({ tileX, tileY, 0.0f });
			Obj_BackGround.SetSize({ tileW, tileH, 0.0f });
			Obj_BackGround.Draw();
		}
		break;
	}
	case ScrollDirection::VerticalScroll:
	{

		// 視差係数に応じて必要なタイル幅を計算（最低でも画面幅は保証）
		float camScrollRangeX = EditorSize_WIDTH * GRID_CELL_SIZE - SCREEN_WIDTH;
		float requiredW = SCREEN_WIDTH + camScrollRangeX * (1.0f - param.parallaxX);

		// 視差X: カメラ横移動量に係数をかけた分だけ背景を動かす
		float tileX = camPos.x * param.parallaxX - (camScrollRangeX * 0.5f) * (1.0f - param.parallaxX);

		float tileW = requiredW > SCREEN_WIDTH ? requiredW : (float)SCREEN_WIDTH;

		// アスペクト比を保ちつつ高さを計算（最低でも画面高さは保証）
		float scaleRatio = tileW / param.imageSize.x;
		float tileH = param.imageSize.y * scaleRatio;
		tileH = tileH > SCREEN_HEIGHT ? tileH : (float)SCREEN_HEIGHT;

		// ステージ上端を基点にY方向（上→下）へタイルを並べる
		float stageTop = SCREEN_HEIGHT * 0.5f;
		float relTop = stageTop - screenTop;
		float relBottom = stageTop - screenBottom;

		int firstY = (int)floorf(relTop / tileH) - 1;
		int lastY = (int)ceilf(relBottom / tileH) + 1;

		for (int i = firstY; i <= lastY; i++)
		{
			float tileY = stageTop - i * tileH - tileH * 0.5f;
			Obj_BackGround.SetPos({ tileX, tileY, 0.0f });
			Obj_BackGround.SetSize({ tileW, tileH, 0.0f });
			Obj_BackGround.Draw();
		}
		break;
	}
	case ScrollDirection::STATIC:
	default:
	{
		// 固定背景: カメラに追従して常に画面中央に1枚
		Vector2 tileSize = BgPreset.GetTileSize(param);
		Obj_BackGround.SetPos({ camPos.x, camPos.y, 0.0f });
		Obj_BackGround.SetSize({ tileSize.x, tileSize.y, 0.0f });
		Obj_BackGround.Draw();
		break;
	}
	}
}

void sceneEditor::UIAreaDraw() {

	//UI表示する場合にのみ行う
	if (!isShowUIArea)
		return;

	//カメラの現在位置を取得（ループ内で毎回使うのでループの外で1回だけ行う）
	Vector3 camPos = RootGameData::camera.GetPos();

	//登録済みのUI領域リストを1個ずつ処理する
	for (const auto& area : uiAreaGuard.GetAreaList()) {

		//左上原点の画面座標系での横幅・縦幅を計算
		float width = area.AreaPos.end.x - area.AreaPos.start.x;
		float height = area.AreaPos.end.y - area.AreaPos.start.y;

		//サイズが0以下（未使用の左・下エリア想定）なら描画をスキップ
		if (width <= 0.0f || height <= 0.0f)
			continue;

		//左上原点の画面座標系での矩形の中心点を計算
		float centerScreenX = area.AreaPos.start.x + width * 0.5f;
		float centerScreenY = area.AreaPos.start.y + height * 0.5f;

		//GridDraw()と同じ変換式で、画面中心が原点の座標系へ変換
		float worldX = centerScreenX - (SCREEN_WIDTH * 0.5f);
		float worldY = (SCREEN_HEIGHT * 0.5f) - centerScreenY;

		//カメラのオフセット相殺（cls_Object::Draw()側で自動的に引かれる分を打ち消す）
		//これでカメラが動いても、UI領域は画面に固定されたまま表示される
		worldX += camPos.x;
		worldY += camPos.y;

		//求めた位置・サイズをパネルにセットして描画
		Obj_UIAreaPanel.SetPos(MakeFloat3(worldX, worldY, 0.0f));
		Obj_UIAreaPanel.SetSize(MakeFloat3(width, height, 0.0f));
		Obj_UIAreaPanel.Draw();
	}

}

void sceneEditor::UIDraw() {
	//UI表示する場合にのみ行う
	if (!isShowUIArea)
		return;

	//カメラの現在位置を取得（ループ内で毎回使うのでループの外で1回だけ行う）
	Vector3 camPos = RootGameData::camera.GetPos();

	//左上原点の画面座標系での横幅・縦幅を計算
	objPos supObjPos = TestPlayButtonPos;
	float width = supObjPos.end.x - supObjPos.start.x;
	float height = supObjPos.end.y - supObjPos.start.y;

	//サイズが0以下（未使用の左・下エリア想定）なら描画をスキップ
	if (width <= 0.0f || height <= 0.0f)
		return;

	//左上原点の画面座標系での矩形の中心点を計算
	float centerScreenX = supObjPos.start.x + width * 0.5f;
	float centerScreenY = supObjPos.start.y + height * 0.5f;

	//GridDraw()と同じ変換式で、画面中心が原点の座標系へ変換
	float worldX = centerScreenX - (SCREEN_WIDTH * 0.5f);
	float worldY = (SCREEN_HEIGHT * 0.5f) - centerScreenY;

	//カメラのオフセット相殺（cls_Object::Draw()側で自動的に引かれる分を打ち消す）
	//これでカメラが動いても、UI領域は画面に固定されたまま表示される
	worldX += camPos.x;
	worldY += camPos.y;

	//求めた位置・サイズをパネルにセットして描画
	Obj_TestPlayButton.SetPos(MakeFloat3(worldX, worldY, 0.0f));
	Obj_TestPlayButton.SetSize(MakeFloat3(width, height, 0.0f));
	Obj_TestPlayButton.Draw();

	//セーブボタンの描画（テストプレイボタンと同じ変換ロジックを、変数名だけ変えて流用）
	//既存のwidth/height等の変数名と衝突しないよう、独自のスコープ{}で囲っている
	{
		objPos supObjPos2 = SaveButtonPos;
		float width2 = supObjPos2.end.x - supObjPos2.start.x;
		float height2 = supObjPos2.end.y - supObjPos2.start.y;

		if (width2 > 0.0f && height2 > 0.0f) {
			float centerScreenX2 = supObjPos2.start.x + width2 * 0.5f;
			float centerScreenY2 = supObjPos2.start.y + height2 * 0.5f;

			float worldX2 = centerScreenX2 - (SCREEN_WIDTH * 0.5f);
			float worldY2 = (SCREEN_HEIGHT * 0.5f) - centerScreenY2;

			worldX2 += camPos.x;
			worldY2 += camPos.y;

			Obj_SaveButton.SetPos(MakeFloat3(worldX2, worldY2, 0.0f));
			Obj_SaveButton.SetSize(MakeFloat3(width2, height2, 0.0f));
			Obj_SaveButton.Draw();
		}
	}
}

void sceneEditor::DeleteDraw() {

	//削除判定中の場合のみ表示する
	if (!isShowClearPanel)
		return;

	Vector3 camPos = RootGameData::camera.GetPos();

	// 一括削除パネル（最前面）
	Obj_ClearPanel.SetPos(MakeFloat3(camPos.x, camPos.y, 0.0f));
	Obj_ClearPanel.Draw();

	Obj_ClearPanelGuide.SetPos(MakeFloat3(camPos.x, camPos.y, 0.0f));
	Obj_ClearPanelGuide.Draw();
}

//Ctrl+Sキー・セーブボタンのどちらからも呼ばれる、保存処理の共通化関数
void sceneEditor::ExecuteSave() const {
	//第11週-M5（M5-9）：エディタのデータから構造体を作って保存を実行し、成功したかどうかを受け取る
	bool saveResult = SaveStageData(BuildStageFileContent());

	//結果に応じて、対応する種別のトーストを表示する（成功のトーストは、trueのときだけ呼び出し元＝ここが出す）
	if (saveResult) {
		ToastNotification::ShowSuccess("ステージデータを保存しました");
	}
	else {
		ToastNotification::ShowFailure("保存に失敗しました");
	}
}

//========================================
//第11週-M5：セーブ・ロード・引き直し（M5-9・M5-10・M5-14）
//========================================

StageFileContent sceneEditor::BuildStageFileContent() const {

	StageFileContent content;

	//マスの配列・ギミックの一覧・対応表は写し（const関数なので移せない。保存はユーザーの操作のときだけなので約4MBの写しは許容する）
	content.blockData = vecBD_BlockDataList;
	content.gimmickData = vecGM_StageGimmickList;
	content.enemyData = vecEN_StageEnemyList; //【AL-2 敵基盤3b】敵の配置の一覧
	content.paletteTable = m_paletteTable;

	content.editorWidth = EditorSize_WIDTH;
	content.editorHeight = EditorSize_HEIGHT;
	content.editorBGPresetID = static_cast<int>(now_BgPresetID);

	//【第15週-M0】ステージ設定（クリア条件の種類・スタート・ゴール）。保存とテストプレイの両方がこの関数を通る
	content.stageSettings = m_stageSettings;

	return content;
}

void sceneEditor::ExecuteLoad() {

	//一時的な構造体に読む（失敗しても、エディタのデータには一切触れない）
	StageFileContent loaded;
	if (!LoadStageData(loaded)) {
		ToastNotification::ShowFailure("ステージデータの読み込みに失敗しました");
		ConsoleLogger::LogF("[sceneEditor::ExecuteLoad] ロードに失敗したため、エディタのデータは変えていません");
		return;
	}

	//成功なら引き直す（M5-8）。今のマネージャーの中身に合わせて外部画像のIDを付け替える
	ResolveReport report = loaded.paletteTable.ResolveAll(RootGameData::externalTextures);

	//エディタのデータ（ブロック・ギミック・対応表・幅・高さ・背景）と入れ替える
	//C++20の補足：std::moveは「中身を移す」ための道具。約4MBのマスの配列を写さずに所有権だけを移す。
	//移した後のloadedの中身は空（未規定）になるが、この関数を抜ければloadedは消えるので問題ない
	vecBD_BlockDataList = std::move(loaded.blockData);
	vecGM_StageGimmickList = std::move(loaded.gimmickData);
	vecEN_StageEnemyList = std::move(loaded.enemyData); //【AL-2 敵基盤3b】敵の配置の一覧
	m_paletteTable = std::move(loaded.paletteTable);
	EditorSize_WIDTH = loaded.editorWidth;
	EditorSize_HEIGHT = loaded.editorHeight;
	now_BgPresetID = static_cast<BackgroundPresetID>(loaded.editorBGPresetID);
	m_stageSettings = loaded.stageSettings; //【第15週-M0】ステージ設定（v5以下は敵全滅・マーカー無し）

	//undo/redoの履歴も消しておく（既存）
	undoManager.ResetHistory();

	//枠の使用数を数え直す（M2-2）
	RecountUsage();

	//引き直したばかりなので、中身の番号を今の値に揃える（次のフレームで二重に引き直さないため）
	m_lastResolvedContentVersion = RootGameData::externalTextures.GetContentVersion();

	//アクティブ画像・設定ウィンドウを、付け替えに追従させる（ロード前から選んでいた画像が付け替わることもあるため）
	ApplyResolveReportToEditorState(report);

	//第11週-M6（M6-9・不43）：選択範囲を外す（ロードでステージの大きさが変わっても、外の範囲が残らないようにする）
	ClearSelection();

	//【第15週-M0】カメラにステージの大きさを渡し直してから、スタート（無ければ左下）を映す（図SG-8）
	//（ロードでステージの大きさが変わると、範囲の制限も変わるため）
	RootGameData::camera.SetStageSize(EditorSize_WIDTH, EditorSize_HEIGHT);
	FocusInitialView();

	//トースト：成功系は1回の出来事につき1つにまとめる（付け替えがあれば件数を添える）。失敗系は理由ごとに出す
	if (report.rebound.empty()) {
		ToastNotification::ShowSuccess("ステージデータを読み込みました");
	}
	else {
		ToastNotification::ShowSuccess("ステージデータを読み込みました（画像の付け替え" + std::to_string(report.rebound.size()) + "件）");
	}
	PaletteAssetTable::ShowResolveToasts(report, false);

	//【第15週-M0】読み込み時の確認で読み捨てたマーカーがあれば、理由を失敗トーストで出す（キューに積まれるので順に出る）
	for (const std::string& warning : loaded.stageSettingsWarnings) {
		ToastNotification::ShowFailure(warning);
	}
}

void sceneEditor::ResolvePaletteIfContentChanged() {

	//マネージャーの中身の番号が前回と同じなら、引き直すものは無い
	const uint64_t nowVersion = RootGameData::externalTextures.GetContentVersion();
	if (nowVersion == m_lastResolvedContentVersion) {
		return;
	}
	m_lastResolvedContentVersion = nowVersion;

	//引き直す（M5-8）。自動の処理なので、何も無ければトーストは出さない（共通事項7）
	ResolveReport report = m_paletteTable.ResolveAll(RootGameData::externalTextures);

	//付け替えがあった場合：アクティブ画像と設定ウィンドウを追従させる（M5-10）
	ApplyResolveReportToEditorState(report);

	//トースト（付け替えがあれば成功トースト、見つからない・曖昧があれば失敗トースト）
	PaletteAssetTable::ShowResolveToasts(report, true);
}

void sceneEditor::ApplyResolveReportToEditorState(const ResolveReport& report) {

	for (const ResolveRebind& rebind : report.rebound) {

		//アクティブ画像が旧IDなら新IDへ
		const PaletteAssetRef& activeRef = m_assetPalette.GetActiveRef();
		if (!activeRef.isBuiltIn && activeRef.assetID == rebind.oldID) {
			m_assetPalette.SetActiveRef(PaletteAssetRef{ .isBuiltIn = false, .assetID = rebind.newID });
			ConsoleLogger::LogF("[sceneEditor] アクティブ画像を付け替えに追従させました：ID {} → {}", rebind.oldID, rebind.newID);
		}

		//設定ウィンドウの対象が旧IDなら閉じてトースト（不31。編集中の値が別の画像に適用されるのを防ぐ）
		if (m_assetPalette.IsSettingsWindowOpen()) {
			const PaletteAssetRef& target = m_assetPalette.GetSettingsTarget();
			if (!target.isBuiltIn && target.assetID == rebind.oldID) {
				m_assetPalette.CloseSettingsWindowAndDiscardRequest();
				ToastNotification::ShowFailure("画像が付け替えられたため、画像の設定ウィンドウを閉じました：" + rebind.displayName);
			}
		}
	}
}

void sceneEditor::DrawDottedCellFrame(const Vector2& cellCenter) {

	//マスの4辺の位置（ワールド座標。Y+が上）
	const float half = GRID_CELL_SIZE * 0.5f;
	const float left = cellCenter.x - half;
	const float right = cellCenter.x + half;
	const float bottom = cellCenter.y - half;
	const float top = cellCenter.y + half;

	//1辺を8等分した短い線分を、1つおき（0・2・4・6番目）に描く＝点線に見える
	constexpr int SEGMENTS_PER_EDGE = 8;
	constexpr float LINE_THICKNESS = 2.0f;
	const float segmentLength = GRID_CELL_SIZE / SEGMENTS_PER_EDGE;

	//枠の色（黄色。上のパレットの「完全に透明な画像」の警告の枠と揃える）
	Obj_Panel.SetColor(MakeFloat4(1.0f, 1.0f, 0.0f, 1.0f));

	for (int i = 0; i < SEGMENTS_PER_EDGE; i += 2) {

		//この線分の、辺に沿った中心位置（左端／下端からの距離）
		const float along = (static_cast<float>(i) + 0.5f) * segmentLength;

		//横方向の線分（上の辺・下の辺）
		Obj_Panel.SetSize(MakeFloat3(segmentLength, LINE_THICKNESS, 0.0f));
		Obj_Panel.SetPos(MakeFloat3(left + along, top, EDITOR_DRAW_Z_BLOCK));
		Obj_Panel.Draw();
		Obj_Panel.SetPos(MakeFloat3(left + along, bottom, EDITOR_DRAW_Z_BLOCK));
		Obj_Panel.Draw();

		//縦方向の線分（左の辺・右の辺）
		Obj_Panel.SetSize(MakeFloat3(LINE_THICKNESS, segmentLength, 0.0f));
		Obj_Panel.SetPos(MakeFloat3(left, bottom + along, EDITOR_DRAW_Z_BLOCK));
		Obj_Panel.Draw();
		Obj_Panel.SetPos(MakeFloat3(right, bottom + along, EDITOR_DRAW_Z_BLOCK));
		Obj_Panel.Draw();
	}
}

//========================================
//第11週-M2：ステップ0（土台の修正）で追加した関数
//========================================

bool sceneEditor::IsAnyDragActive() const {
	//ドラッグの種類を足すときは、この関数だけを直す（作13）
	//第11週-M6（M6-1）：1個移動・選択モードの押下中・範囲選択・選択範囲の移動も「ドラッグ中」
	//（選択モードは押した瞬間からドラッグ中とみなす。共通事項6）
	return m_isRectDragging || m_isRectDragging_Delete || (m_dragKind != EditorDragKind::None);
}

void sceneEditor::CancelAllDrags() {
	//フラグを下ろすだけで、塗り・削除・移動は一切行わない
	if (m_isRectDragging) {
		m_isRectDragging = false;
	}
	if (m_isRectDragging_Delete) {
		m_isRectDragging_Delete = false;
	}
	//第11週-M6：移動・選択モードのドラッグも取り消す（動かす中身を捨て、種類をNoneにする）
	m_dragKind = EditorDragKind::None;
	m_movePayload.Clear();
	m_pressedInsideSelection = false;

	//第11週-M7：判定待ちの経過時間も0に戻す（円のゲージが残らないようにする）
	m_pressElapsedSeconds = 0.0f;

	//エッジスクロールも止める（どのドラッグも同じ呼び方で止められる）
	RootGameData::camera.SetEdgeScroll(false);
}

//【AL-2 敵基盤3a】IsSameGimmickKey・FindGimmickIndexAt・CollectGimmickIndicesInRect・RemoveGimmickByIndex・AddGimmick は、
//ファイルの上の方のメンバ関数テンプレート（IsSamePlacedKey 等）へ置き換えた

void sceneEditor::RemovePlacedInRect(EditorEdit& edit, LayerID layer, DepthID depth, int x0, int y0, int x1, int y1) {
	//種類ごとに、矩形にかかる物を集めて取り除く
	//★番号の大きい方から消す★（小さい方から消すと、消すたびに一覧が詰まって残りの番号がずれる。0-6のつまずきやすい点）
	ForEachPlacedObjectList([&](auto& list, auto& changes) {
		std::vector<int> overlapping = CollectPlacedIndicesInRect(list, layer, depth, x0, y0, x1, y1);
		std::sort(overlapping.rbegin(), overlapping.rend());
		for (int idx : overlapping) {
			RemovePlacedByIndex(edit, list, changes.removed, idx);
		}
	}, edit.placed);
}

bool sceneEditor::RemovePlacedAt(EditorEdit& edit, LayerID layer, DepthID depth, int x, int y) {
	//種類の順に探し、最初に見つかった1つだけを取り除く（1つのマスを2つの配置物が占めることは無い）
	bool isRemoved = false;
	ForEachPlacedObjectList([&](auto& list, auto& changes) {
		if (isRemoved) {
			return; //既に前の種類で見つかった
		}
		const int index = FindPlacedIndexAt(list, layer, depth, x, y);
		if (index != -1) {
			RemovePlacedByIndex(edit, list, changes.removed, index);
			isRemoved = true;
		}
	}, edit.placed);
	return isRemoved;
}

void sceneEditor::WriteCell(EditorEdit& edit, size_t index, int value) {
	int oldValue = vecBD_BlockDataList[index];
	if (oldValue == value) {
		return; //同じ値なら何もしない（無駄な記録を残さないため）
	}
	vecBD_BlockDataList[index] = value;
	edit.diffs.push_back({ .index = index, .oldValue = oldValue, .nowValue = value });
}

//【第17週-M2-3】その範囲にギミックを置けるか（PlaceSingleGimmick() の先頭にあった2つの判定を、そのまま移した）
bool sceneEditor::CanPlaceGimmickRect(int originX, int originY, int width, int height) const {

	//配置範囲がステージサイズをはみ出していないか確認する
	if (originX + width > EditorSize_WIDTH || originY + height > EditorSize_HEIGHT) {
		return false;
	}

	//【第15週-M0】占有範囲がマーカーの占有範囲に一部でも掛かるなら置けない（マーカーは上書きされない。仕様書6-3）
	if (IsAnyCellProtectedInRect(originX, originY, originX + width - 1, originY + height - 1)) {
		return false;
	}
	return true;
}

//【第17週-M2-3】SingleFootprint の範囲ドラッグから、置かれる1個分の範囲を求める（今まで SetObjectRect() にあった計算）
GimmickRect sceneEditor::CalcSingleFootprintRect(int minX, int minY, int maxX, int maxY) const {
	GimmickRect rect;
	rect.originX = minX; //原点はドラッグ範囲の (minX, minY)
	rect.originY = minY;
	rect.width = std::clamp(maxX - minX + 1, 1, SINGLE_FOOTPRINT_MAX_CELLS);  //幅は1〜上限に切る
	rect.height = std::clamp(maxY - minY + 1, 1, SINGLE_FOOTPRINT_MAX_CELLS); //高さも同じ
	return rect;
}

//【第17週-M2-3】今のカテゴリ・種類が、範囲ドラッグで置けるか（SetObjectRect() の左クリックを離した時の分岐と同じ区別）
bool sceneEditor::IsRectDragPlacementSupported() const {
	//敵・スタート/ゴールは範囲ドラッグで置かない（1つずつクリックで置く）
	if (m_selectedCategory == Category_Enemy || m_selectedCategory == Category_Marker) {
		return false;
	}
	//ギミックは種類の定義で決まる（Disabled なら置かない）
	if (m_selectedCategory == Category_Gimmick) {
		const GimmickDefinition& def = GetGimmickDefinitionTable().Table[m_selectedGimmickType];
		return def.dragBehavior != DragBehavior_Disabled;
	}
	//ブロックは置ける
	return true;
}

bool sceneEditor::PlaceSingleGimmick(EditorEdit& edit, int originX, int originY, int width, int height) {

	//【第17週-M2-3】置けるかの判定は CanPlaceGimmickRect() にまとめた（プレビューと同じ計算にするため。結果は今まで通り）
	if (!CanPlaceGimmickRect(originX, originY, width, height)) {
		return false;
	}

	//占有範囲にかかる既存の配置物を集めて取り除く（番号の大きい方から。0-6のつまずきやすい点）
	//【AL-2 敵基盤3a】ギミックだけでなく、全種類の配置物を取り除く形にした（今はギミックだけなので結果は同じ）
	RemovePlacedInRect(edit, nowLayer, nowDepth, originX, originY, originX + width - 1, originY + height - 1);

	//範囲内に残っている通常ブロックも0にしておく
	for (int y = originY; y < originY + height; ++y) {
		for (int x = originX; x < originX + width; ++x) {
			size_t cellVecID = get_vectorIndex(nowLayer, nowDepth, x, y);
			WriteCell(edit, cellVecID, 0);
		}
	}

	//新規StageGimmickDataを組み立て、AddPlaced()でマスへの書き込みと一覧への追加を行う
	StageGimmickData newGimmick;
	newGimmick.gridX = originX;
	newGimmick.gridY = originY;
	newGimmick.layerID = nowLayer;
	newGimmick.depthID = nowDepth;
	newGimmick.gimmickType = m_selectedGimmickType;
	newGimmick.params = m_pendingGimmickParams;
	newGimmick.params.widthInCells = width;
	newGimmick.params.heightInCells = height;

	if (m_selectedGimmickType == Gimmick_Destructible) {
		newGimmick.currentDurability = newGimmick.params.durability;
	}

	AddPlaced(edit, vecGM_StageGimmickList, edit.placed.gimmicks.added, newGimmick);
	return true;
}

bool sceneEditor::PlaceSingleEnemy(EditorEdit& edit, int gridX, int gridY) {

	//ステージの外なら置かない（敵は常に1×1マス）
	if (gridX < 0 || gridY < 0 || gridX >= EditorSize_WIDTH || gridY >= EditorSize_HEIGHT) {
		return false;
	}

	//【第15週-M0】マーカーの占有範囲なら置けない（マーカーは上書きされない。仕様書6-3）
	if (IsProtectedCell(gridX, gridY, nowLayer, nowDepth)) {
		return false;
	}

	//そのマスにかかる既存の配置物（ギミック・敵）を丸ごと取り除く（ギミックの1個配置と同じ規則）
	RemovePlacedInRect(edit, nowLayer, nowDepth, gridX, gridY, gridX, gridY);

	//そのマスに残っている通常ブロックも0にしておく
	WriteCell(edit, get_vectorIndex(nowLayer, nowDepth, gridX, gridY), 0);

	//配置データを組み立て、AddPlaced()でマスへの書き込み（124）と一覧への追加を行う
	//C++20の補足：{ .gridX = ... } は「指示付き初期化子」。メンバ名を書いて初期化できる（宣言順に書く）
	const StageEnemyData newEnemy{
		.gridX = gridX,
		.gridY = gridY,
		.layerID = nowLayer,
		.depthID = nowDepth,
		.typeID = m_selectedEnemyType,
	};
	AddPlaced(edit, vecEN_StageEnemyList, edit.placed.enemies.added, newEnemy);
	return true;
}

//========================================
//【第15週-M0】スタート・ゴール（マーカー）
//========================================

std::optional<StageMarkerType> sceneEditor::FindMarkerAt(int x, int y, LayerID layer, DepthID depth) const {
	//全種類のマーカーを順に調べ、そのスロットで占有範囲に入っていれば、その種類を返す
	for (StageMarkerType type : ALL_MARKER_TYPES) {
		const std::optional<StageMarkerData>& marker = GetMarkerSlot(m_stageSettings, type);
		if (!marker.has_value()) {
			continue; //置かれていない
		}
		//守られるのは、マーカーが属するスロットの中だけ（別のスロットの同じ位置には何でも置ける。図SG-18）
		if (marker->layerID != layer || marker->depthID != depth) {
			continue;
		}
		if (IsInsideMarkerFootprint(type, *marker, x, y)) {
			return type;
		}
	}
	return std::nullopt;
}

bool sceneEditor::IsProtectedCell(int x, int y, LayerID layer, DepthID depth, const std::vector<StageMarkerType>& ignoredMarkers) const {
	//そのマスを占めているマーカーが無ければ守られていない（マーカーの無いステージでは常にここで false＝今まで通り）
	const std::optional<StageMarkerType> marker = FindMarkerAt(x, y, layer, depth);
	if (!marker.has_value()) {
		return false;
	}
	//守られていないとみなすマーカー（移動中のマーカー自身）なら false
	return !ContainsMarkerType(ignoredMarkers, *marker);
}

bool sceneEditor::IsAnyCellProtectedInRect(int x0, int y0, int x1, int y1) const {
	//矩形の全マスを調べ、1マスでも守られていれば true
	for (int y = y0; y <= y1; ++y) {
		for (int x = x0; x <= x1; ++x) {
			if (IsProtectedCell(x, y, nowLayer, nowDepth)) {
				return true;
			}
		}
	}
	return false;
}

bool sceneEditor::CanPlaceMarkerAt(StageMarkerType type, int footX, int footY) const {

	//占有範囲がステージからはみ出す場所には置けない
	if (!IsFootprintInsideStage(type, footX, footY, EditorSize_WIDTH, EditorSize_HEIGHT)) {
		return false;
	}

	//相手のマーカー（スタートに対するゴール、ゴールに対するスタート）と、同じスロットで占有範囲が重なる場所には置けない
	//★同じ種類の古いマーカーは見ない★（置き直すと古い方は消えて新しい場所へ移るため）
	const StageMarkerData candidate{ .gridX = footX, .gridY = footY, .layerID = nowLayer, .depthID = nowDepth };
	for (StageMarkerType otherType : ALL_MARKER_TYPES) {
		if (otherType == type) {
			continue;
		}
		const std::optional<StageMarkerData>& other = GetMarkerSlot(m_stageSettings, otherType);
		if (other.has_value() && AreMarkerFootprintsOverlapping(type, candidate, otherType, *other)) {
			return false;
		}
	}
	return true;
}

bool sceneEditor::PlaceMarker(EditorEdit& edit, StageMarkerType type, int footX, int footY) {

	//置けない場所なら何もしない（プレビューは赤になっている）
	if (!CanPlaceMarkerAt(type, footX, footY)) {
		return false;
	}

	//置く前の設定を写しておく（Undoの「前」に使う）
	const StageSettings before = m_stageSettings;

	//1. 占有範囲にある配置物（ギミックは一部でも掛かればインスタンスごと・敵）を丸ごと取り除く（第11週-M7と同じ「置いた物が勝つ」）
	const MarkerGridRect rect = CalcFootprintRect(type, footX, footY);
	RemovePlacedInRect(edit, nowLayer, nowDepth, rect.x0, rect.y0, rect.x1, rect.y1);

	//2. 占有範囲に残っているブロックも0にする（マーカー自身はマスに何も書かない）
	for (int y = rect.y0; y <= rect.y1; ++y) {
		for (int x = rect.x0; x <= rect.x1; ++x) {
			WriteCell(edit, get_vectorIndex(nowLayer, nowDepth, x, y), 0);
		}
	}

	//3. 同じ種類の古いマーカーは、代入で上書きされて消える（＝新しい場所へ移る。図SG-10）
	GetMarkerSlot(m_stageSettings, type) = StageMarkerData{ .gridX = footX, .gridY = footY, .layerID = nowLayer, .depthID = nowDepth };

	//4. 「古い方を消す」と「新しい方を置く」を、設定の前後の写しとして1回の操作に記録する
	RecordStageSettingsChange(edit, before);
	return true;
}

void sceneEditor::RecordStageSettingsChange(EditorEdit& edit, const StageSettings& before) {
	//同じ操作の中で既に記録していれば「前」はそのまま（最初の値）。まだなら今回の「前」を入れる
	if (!edit.placed.settings.hasChange) {
		edit.placed.settings.before = before;
	}
	//「後」は常に今の値
	edit.placed.settings.after = m_stageSettings;

	//前と後が違う時だけ「変化あり」（同じ場所に置き直した等で変わらなければ、履歴を積まない）
	//C++20の補足：StageSettings の == は「= default」で自動で作った比較（全メンバを比べる）
	edit.placed.settings.hasChange = !(edit.placed.settings.before == edit.placed.settings.after);
}

std::vector<StageMarkerType> sceneEditor::CollectMarkersInRect(int x0, int y0, int x1, int y1) const {
	std::vector<StageMarkerType> result;
	const MarkerGridRect range{ .x0 = x0, .y0 = y0, .x1 = x1, .y1 = y1 };

	//今のスロットのマーカーのうち、占有範囲が矩形に一部でも掛かる物を集める（ギミックの「一部でも掛かれば丸ごと」と同じ）
	for (StageMarkerType type : ALL_MARKER_TYPES) {
		const std::optional<StageMarkerData>& marker = GetMarkerSlot(m_stageSettings, type);
		if (!marker.has_value() || marker->layerID != nowLayer || marker->depthID != nowDepth) {
			continue;
		}
		if (CalcFootprintRect(type, *marker).Overlaps(range)) {
			result.push_back(type);
		}
	}
	return result;
}

bool sceneEditor::RemoveMarkersInRect(EditorEdit& edit, int x0, int y0, int x1, int y1) {
	//消すマーカーを集める
	const std::vector<StageMarkerType> targets = CollectMarkersInRect(x0, y0, x1, y1);
	if (targets.empty()) {
		return false;
	}

	//消す前の設定を写してから、空にする
	const StageSettings before = m_stageSettings;
	for (StageMarkerType type : targets) {
		GetMarkerSlot(m_stageSettings, type).reset();
		ConsoleLogger::LogF("[sceneEditor] {}を削除しました", GetMarkerDisplayName(type));
	}
	RecordStageSettingsChange(edit, before);
	return true;
}

void sceneEditor::DrawMarkerShape(StageMarkerType type, int footX, int footY, float alphaScale, bool isRed,
	float liftWorldY, float scale) {

	//色（赤＝置けない・動かせない）
	auto colorWithAlpha = [&](float alpha) {
		return isRed ? MakeFloat4(1.0f, 0.0f, 0.0f, alpha * alphaScale) : MarkerEditorColor(type, alpha * alphaScale);
		};

	//占有範囲（3×4）：薄い塗り＋枠
	const MarkerGridRect footprint = CalcFootprintRect(type, footX, footY);
	DrawGimmickFootprintPreview(footprint.x0, footprint.y0, footprint.x1 - footprint.x0 + 1, footprint.y1 - footprint.y0 + 1,
		colorWithAlpha(MARKER_FOOTPRINT_FILL_ALPHA), liftWorldY, scale);
	DrawGridRectFrame(footprint.x0, footprint.y0, footprint.x1, footprint.y1, colorWithAlpha(MARKER_FOOTPRINT_FRAME_ALPHA), MARKER_FRAME_THICKNESS);

	//働く範囲（スタート＝足元1マス、ゴール＝1×3）：濃い塗り
	const MarkerGridRect workArea = CalcWorkAreaRect(type, footX, footY);
	DrawGimmickFootprintPreview(workArea.x0, workArea.y0, workArea.x1 - workArea.x0 + 1, workArea.y1 - workArea.y0 + 1,
		colorWithAlpha(MARKER_WORK_AREA_ALPHA), liftWorldY, scale);
}

void sceneEditor::MarkerDraw() {

	//全種類のマーカーを描く（今のスロットは普通に、他のスロットは透かしがオンの時だけうっすら）
	for (StageMarkerType type : ALL_MARKER_TYPES) {
		const std::optional<StageMarkerData>& marker = GetMarkerSlot(m_stageSettings, type);
		if (!marker.has_value()) {
			continue;
		}

		const bool isCurrentSlot = (marker->layerID == nowLayer && marker->depthID == nowDepth);

		//編集中でないスロットのマーカーは、透かし表示（X）がオフなら描かない
		if (!isCurrentSlot && !m_showGhost) {
			continue;
		}

		//濃さ：今のスロットは普通、他のスロットはうっすら（第12週-M2の非アクティブレイヤーと同じ考え方）
		float alphaScale = isCurrentSlot ? 1.0f : MARKER_GHOST_ALPHA_SCALE;

		//クリア条件がゴール到達でない時のゴールは、半透明で描く（データは残す。図SG-11）
		if (type == StageMarkerType::Goal && m_stageSettings.clearCondition != ClearConditionType::GoalReach) {
			alphaScale *= MARKER_UNUSED_GOAL_ALPHA_SCALE;
		}

		DrawMarkerShape(type, marker->gridX, marker->gridY, alphaScale);
	}
}

//--------------------------------------------------------------------------------------
//【第21週-M6 掛け合い③】会話の印を、直した後の一覧に入れ替えて Undo に1回の操作として記録する
//--------------------------------------------------------------------------------------
void sceneEditor::ApplyTalkMarkerChange(std::vector<StageTalkMarker> markers) {
	EditorEdit edit;
	const StageSettings before = m_stageSettings;
	m_stageSettings.talkMarkers = std::move(markers);
	RecordStageSettingsChange(edit, before); //前と同じなら履歴を積まない
	CommitEdit(edit);
}

//--------------------------------------------------------------------------------------
//【第21週-M6 掛け合い③】会話の印の枠と名前
//・色：掛け合い＝橙、止めて会話＝桃。選んでいる印は太い枠
//・置いたスロットだけの印で、今と違うスロットの物は薄く（どこでも触れる印は、どのスロットでも普通の濃さ）
//--------------------------------------------------------------------------------------
void sceneEditor::TalkMarkerDraw() {
	const std::vector<StageTalkMarker>& markers = m_stageSettings.talkMarkers;
	if (markers.empty()) return;

	//名前を出す位置（ワールド → 画面）：エディタは正射影なので、カメラとの差を画面の真ん中から足すだけ
	const Vector3 cameraPos = RootGameData::camera.GetPos();
	const bool canDrawLabel = Renderer::IsImGuiInitialized();
	const ImGuiIO& io = ImGui::GetIO();
	const float sx = io.DisplaySize.x / static_cast<float>(SCREEN_WIDTH);
	const float sy = io.DisplaySize.y / static_cast<float>(SCREEN_HEIGHT);

	for (int i = 0; i < static_cast<int>(markers.size()); ++i) {
		const StageTalkMarker& m = markers[static_cast<std::size_t>(i)];
		const bool isOtherSlot = !m.anySlot && (m.layerID != nowLayer || m.depthID != nowDepth);
		const float alpha = isOtherSlot ? 0.25f : 0.9f;
		const bool isSelected = (i == m_talkMarkerPanel.GetSelectedIndex());
		const Vector4 color = (m.mode == StageTalkMode::StopTalk) ? Vector4{ 1.0f, 0.45f, 0.75f, alpha } : Vector4{ 1.0f, 0.65f, 0.2f, alpha };
		DrawGridRectFrame(m.gridX, m.gridY, m.gridX + m.width - 1, m.gridY + m.height - 1, color, isSelected ? 6.0f : 3.0f);

		//左上の角に「番号. 会話の名前」（ImGui の一番奥の絵に描く＝窓の下に隠れる）
		if (!canDrawLabel) continue;
		const Vector2 topLeftCenter = gridSystem.GridToWorld(m.gridX, m.gridY);
		const float wx = topLeftCenter.x - GRID_CELL_SIZE * 0.5f;
		const float wy = topLeftCenter.y + GRID_CELL_SIZE * 0.5f;
		const float screenX = (wx - cameraPos.x + SCREEN_WIDTH * 0.5f) * sx;
		const float screenY = (SCREEN_HEIGHT * 0.5f - (wy - cameraPos.y)) * sy;
		const std::string label = std::to_string(i + 1) + ". " + (m.scenario.empty() ? "?" : m.scenario);
		ImGui::GetBackgroundDrawList()->AddText(ImVec2(screenX + 4.0f, screenY + 2.0f),
			IM_COL32(static_cast<int>(color.r * 255), static_cast<int>(color.g * 255), static_cast<int>(color.b * 255), static_cast<int>(alpha * 255)),
			label.c_str());
	}
}

void sceneEditor::FocusInitialView() {
	//スタートがあればスタートの足元、無ければ左下（一番下の行・一番左の列）のマスの中心を映す
	//cls_Camera::SnapTo() に渡す位置は「画面の中心に映したいワールド座標」（ゲーム側はプレイヤーの位置を渡している）
	//★範囲の制限（CalcClampedPos()）は SnapTo() の中で掛かる★ので、左下を渡すと、左端・下端に寄せた位置で止まる
	Vector2 focus;
	if (m_stageSettings.start.has_value()) {
		focus = gridSystem.GridToWorld(m_stageSettings.start->gridX, m_stageSettings.start->gridY);
	}
	else {
		focus = gridSystem.GridToWorld(0, EditorSize_HEIGHT - 1);
	}
	RootGameData::camera.SnapTo(MakeFloat3(focus.x, focus.y, 0.0f)); //Zは SnapTo() が使わない
}

void sceneEditor::CommitEdit(EditorEdit& edit, bool isBulkClear) {

	//【AL-2 敵基盤3a】配置物の変化は、全種類まとめて「空か」を見る
	bool hasChange = !edit.diffs.empty() || !edit.placed.IsEmpty();

	//一括削除は、対象が元々0件でも履歴をリセットする（既存のClearAllBlocks等と同じ挙動を維持する）
	if (!hasChange && !isBulkClear) {
		return;
	}

	undoManager.RecordAction(edit.diffs, edit.placed, isBulkClear);

	//操作の確定の後は、枠の使用数を数え直す（M2-2）
	RecountUsage();
}

bool sceneEditor::CanApplyPlacedUndo(const PlacedObjectUndoExtra& extra, UndoDirection direction) const {

	//★全種類を先に確認する★（種類ごとに確認→適用をすると、途中で失敗した時に半分だけ戻った状態になる）
	//どれか1つの種類でも確認できなければ、全体を中止する
	bool canApply = true;

	ForEachPlacedObjectList([&](const auto& list, const auto& changes) {
		if (!canApply) {
			return; //既に前の種類で中止が決まった
		}

		//Undo方向なら「追加された分」、Redo方向なら「消された分」が、全部一覧にあるかを確認する
		const auto& mustExist = (direction == UndoDirection::Undo) ? changes.added : changes.removed;

		for (const auto& target : mustExist) {
			bool found = false;
			for (const auto& existing : list) {
				if (IsSamePlacedKey(existing, target)) {
					found = true;
					break;
				}
			}
			if (!found) {
				canApply = false; //1つでも無ければ中止
				return;
			}
		}
	}, extra);

	return canApply;
}

void sceneEditor::ApplyPlacedUndo(const PlacedObjectUndoExtra& extra, UndoDirection direction) {

	//全種類それぞれに、次の順で適用する（確認は CanApplyPlacedUndo() で全種類済んでいる）
	//Undo：追加された分を一覧から取り除く→消された分を一覧へ戻す
	//Redo：消された分を一覧から取り除く→追加された分を一覧へ戻す
	ForEachPlacedObjectList([&](auto& list, const auto& changes) {
		const auto& toRemove = (direction == UndoDirection::Undo) ? changes.added : changes.removed;
		const auto& toRestore = (direction == UndoDirection::Undo) ? changes.removed : changes.added;

		for (const auto& target : toRemove) {
			for (size_t i = 0; i < list.size(); ++i) {
				if (IsSamePlacedKey(list[i], target)) {
					list.erase(list.begin() + i);
					break;
				}
			}
		}

		for (const auto& target : toRestore) {
			list.push_back(target);
		}
	}, extra);

	//【第15週-M0】ステージ設定の変化：Undoでは「前」を、Redoでは「後」を入れ直す（丸ごと写しているので、確認は要らない＝常に適用できる）
	//★カメラは動かさない★（スタートを置いた・動かした・Undoした時に画面が跳ばないように。図SG-8）
	if (extra.settings.hasChange) {
		m_stageSettings = (direction == UndoDirection::Undo) ? extra.settings.before : extra.settings.after;
	}
}

void sceneEditor::RecountUsage() {
	//全マスを走査して、枠ごとの使用数を数え直す（約98万マス、1ms程度。M2-2）
	m_paletteTable.CountUsage(vecBD_BlockDataList, m_slotUsage);

	//第12週-M1（仕様書9章）：スロットごとに「何か置いてあるか」を数え直す（パネルのボタンの「*」）
	//★最初に必ず全部falseへ戻す（戻さないと、空になったスロットの「*」が消えない）★
	m_editSlotHasContent.fill(false);

	//1スロット分のマスの数（x × y）
	const size_t cellsPerSlot = static_cast<size_t>(STAGE_X_MAX) * static_cast<size_t>(STAGE_Y_MAX);

	for (int slot = 0; slot < EDIT_SLOT_COUNT; ++slot) {
		//全体の番号からレイヤー・depthへ戻す（slotは0〜EDIT_SLOT_COUNT-1なので範囲内）
		LayerID layer = LayerID::Layer_Default;
		DepthID depth = DepthID::Depth_Middle;
		FromGlobalSlotIndex(slot, layer, depth);

		//そのスロットの先頭の位置（get_vectorIndex()は範囲チェックをしないので、範囲内のlayer・depthと0,0だけを渡す）
		const size_t head = get_vectorIndex(layer, depth, 0, 0);

		//範囲の終わりが配列の大きさを超えるなら、このスロットは調べない（安全のため）
		if (head + cellsPerSlot > vecBD_BlockDataList.size()) {
			continue;
		}

		//範囲の中に0でない値が1つでもあればtrue（見つかった時点で打ち切られる）
		//C++20の補足（厳密にはC++11から）：std::any_ofは「条件を満たす要素が1つでもあるか」を調べる。
		//条件の所の[](int value){...}はラムダ式（その場で作る小さな関数）。[]が空なのは外の変数を使わないため
		//イテレータに足す数は符号付きの型なので、std::ptrdiff_tへ合わせる（警告を消すため）
		const auto first = vecBD_BlockDataList.begin() + static_cast<std::ptrdiff_t>(head);
		const auto last = first + static_cast<std::ptrdiff_t>(cellsPerSlot);
		m_editSlotHasContent[static_cast<size_t>(slot)] = std::any_of(first, last, [](int value) { return value != 0; });
	}

	//【第15週-M0】マーカーはマスに書かないので、マーカーだけがあるスロットにも「*」を付ける
	for (StageMarkerType type : ALL_MARKER_TYPES) {
		const std::optional<StageMarkerData>& marker = GetMarkerSlot(m_stageSettings, type);
		if (marker.has_value()) {
			m_editSlotHasContent[static_cast<size_t>(ToGlobalSlotIndex(marker->layerID, marker->depthID))] = true;
		}
	}
}

//========================================
//第11週-M2：本体（対応表・配置・エディタ表示・上のパレット・スポイト）で追加した関数
//========================================

int sceneEditor::ResolveActiveSlotForPlacement() {

	const PaletteAssetRef& activeRef = m_assetPalette.GetActiveRef();

	std::string displayName = "標準ブロック（内蔵）";
	uint32_t originHash = 0;

	if (!activeRef.isBuiltIn) {
		const ExternalTextureEntry* entry = RootGameData::externalTextures.FindEntry(activeRef.assetID);
		if (entry != nullptr) {
			displayName = entry->displayName;
			//第11週-M4（M4-12）：仮のID直入れをやめ、1件分の情報のoriginHashを使う
			originHash = entry->originHash;
		}
	}

	//回収してよいかの問い合わせ：Undo・Redoどちらの履歴にも無ければ回収してよい
	//（PaletteAssetTableがUndoManagerを知らずに済むよう、ラムダで渡す。つまずきやすい点）
	auto canReclaim = [this](int slotNumber) {
		return !undoManager.ContainsValue(slotNumber);
		};

	return m_paletteTable.FindOrAllocateSlot(activeRef, displayName, originHash, m_slotUsage, canReclaim);
}

void sceneEditor::CheckActiveAssetValidity() {

	const PaletteAssetRef& activeRef = m_assetPalette.GetActiveRef();
	if (activeRef.isBuiltIn) {
		return; //内蔵は常に有効
	}

	const ExternalTextureEntry* entry = RootGameData::externalTextures.FindEntry(activeRef.assetID);
	if (entry != nullptr && !entry->isMissing) {
		return; //有効
	}

	//無効：標準ブロックに戻す（M2-7）
	m_assetPalette.SetActiveRef(PaletteAssetRef{ .isBuiltIn = true, .assetID = 0 });
	ToastNotification::ShowFailure("この画像は外部画像フォルダにありません（標準ブロックに戻しました）");
}

void sceneEditor::HandleLeftButton() {

	//ImGui側（ヘルプUI等）がマウス入力を使いたがっている場合は何もしない（SetObject等と同じガード）
	if (ImGui::GetIO().WantCaptureMouse) {
		return;
	}

	//M2-10：Ctrlを押している間は、単体配置も範囲塗りつぶしも行わない
	if (RootGameData::input.GetKeyPress(VK_CONTROL)) {

		if (!RootGameData::input.GetMouseTrigger(MOUSE_LEFT)) {
			return;
		}

		if (RootGameData::input.GetKeyPress(VK_SHIFT)) {
			return; //Ctrl+Shiftは何もしない
		}

		//スポイト
		Vector2 mouseScreenPos = RootGameData::input.GetMousePos();
		GridSnapResult snapResult;
		if (TryGetGridUnderMouse(mouseScreenPos, snapResult)) {
			PickWithEyedropper(snapResult.gridX, snapResult.gridY);
		}
		return;
	}

	//Ctrlを押していなければ、通常の配置処理へ（Shiftの有無による範囲塗りつぶしとの切り分けはSetObject自身が行う）
	SetObject();
}

void sceneEditor::PickWithEyedropper(int gridX, int gridY) {

	size_t vecID = get_vectorIndex(nowLayer, nowDepth, gridX, gridY);
	int value = vecBD_BlockDataList[vecID];

	//【第15週-M0】マーカーの占有範囲のマスなら、パレットのそのマーカー（125か127）を選ぶ（マスの値は0なので、先に調べる）
	const std::optional<StageMarkerType> marker = FindMarkerAt(gridX, gridY, nowLayer, nowDepth);
	if (marker.has_value()) {
		m_selectedMarkerType = *marker;
		m_selectedCategory = Category_Marker;
		ConsoleLogger::LogF("[PickWithEyedropper] {}を選びました。(gridX={}, gridY={})", GetMarkerDisplayName(*marker), gridX, gridY);
		return;
	}

	//空きマス：何もしない（M2-9）
	if (value == 0) {
		return;
	}

	//【AL-2 敵基盤3a】パレットのカテゴリ（Category_Gimmick）で見ていた所を、配置物全般の判定にした
	const bool isPlacedCell = (value == -1) || IsPlacedObjectPaletteValue(value);

	if (isPlacedCell) {
		//配置物のマス：どの種類かは、種類ごとの一覧から探して決める

		//【AL-2 敵基盤3b】敵：カテゴリを敵、種類をその敵の種類にする
		const int enemyIndex = FindPlacedIndexAt(vecEN_StageEnemyList, nowLayer, nowDepth, gridX, gridY);
		if (enemyIndex != -1) {
			m_selectedEnemyType = vecEN_StageEnemyList[enemyIndex].typeID;
			m_selectedCategory = Category_Enemy;

			ConsoleLogger::LogF("[PickWithEyedropper] 敵の種類を写しました。(gridX={}, gridY={}, 種類={})",
				gridX, gridY, GetEnemyTypeDefinition(m_selectedEnemyType).displayName);
			return;
		}

		//ギミック（原点でも占有マスからでも）：種別・パラメータ・大きさを配置前の入力欄に写す
		int gimmickIndex = FindPlacedIndexAt(vecGM_StageGimmickList, nowLayer, nowDepth, gridX, gridY);
		if (gimmickIndex == -1) {
			return; //データの食い違いの保険（通常は起きない）
		}

		const StageGimmickData& gimmick = vecGM_StageGimmickList[gimmickIndex];

		m_selectedGimmickType = gimmick.gimmickType;
		m_pendingGimmickParams = gimmick.params;
		m_pendingWidthInCells = gimmick.params.widthInCells;
		m_pendingHeightInCells = gimmick.params.heightInCells;
		m_selectedCategory = Category_Gimmick;

		ConsoleLogger::LogF("[PickWithEyedropper] ギミックの設定を写しました。(gridX={}, gridY={}, type={})",
			gridX, gridY, static_cast<int>(gimmick.gimmickType));
		return;
	}

	//ブロック：枠の状態からPaletteAssetRefを作る
	const PaletteSlot* slot = m_paletteTable.GetSlot(value);
	if (slot == nullptr || slot->kind == PaletteSlotKind::Unassigned) {
		return; //データの食い違いの保険（通常は起きない）
	}

	if (slot->kind == PaletteSlotKind::BuiltIn) {
		m_assetPalette.SetActiveRef(PaletteAssetRef{ .isBuiltIn = true, .assetID = 0 });
		m_selectedCategory = Category_Block;
		return;
	}

	//外部：フォルダから消えていないか確かめる
	const ExternalTextureEntry* entry = RootGameData::externalTextures.FindEntry(slot->assetID);
	if (entry == nullptr || entry->isMissing) {
		ToastNotification::ShowFailure("この画像は外部画像フォルダにありません：" + slot->displayName);
		return;
	}

	m_assetPalette.SetActiveRef(PaletteAssetRef{ .isBuiltIn = false, .assetID = slot->assetID });
	m_selectedCategory = Category_Block;
}

StagePaletteStripContext sceneEditor::BuildStagePaletteStripContext() {

	StagePaletteStripContext ctx;
	ctx.currentCategory = m_selectedCategory;

	//枠ごとのフレーム情報（SRV・サイズ算出用の形）を、この一覧専用にもう一度作る
	//（Draw()で作ったものはローカル変数のため、ここでは使えない。フレームをまたいで保持しないルールのため毎回作り直す）
	//第11週-M5：欠損の枠は欠損用の画像（マゼンタ・黒の市松模様）のSRVになる
	std::array<SlotFrameInfo, PALETTE_SLOT_ARRAY_SIZE> frameInfo;
	m_paletteTable.BuildFrameInfo(RootGameData::externalTextures, Obj_BuiltinBlock.GetTextureSRV(), Renderer::GetMissingTextureSRV(), frameInfo);

	const PaletteAssetRef& activeRef = m_assetPalette.GetActiveRef();

	for (int i = PALETTE_SLOT_MIN; i <= PALETTE_SLOT_MAX; ++i) {

		const PaletteSlot* slot = m_paletteTable.GetSlot(i);
		if (slot == nullptr || slot->kind == PaletteSlotKind::Unassigned) {
			continue;
		}

		PaletteAssetRef slotRef = (slot->kind == PaletteSlotKind::BuiltIn)
			? PaletteAssetRef{ .isBuiltIn = true, .assetID = 0 }
		: PaletteAssetRef{ .isBuiltIn = false, .assetID = slot->assetID };

		//使用数1以上の枠、＋アクティブ画像の枠（使用数0でも見えるようにする）だけを並べる
		bool isUsed = (m_slotUsage[i] > 0);
		bool isActiveSlot = (slotRef == activeRef);
		if (!isUsed && !isActiveSlot) {
			continue;
		}

		StagePaletteItem item;
		item.ref = slotRef;
		item.displayName = slot->displayName;

		const SlotFrameInfo& info = frameInfo[i];
		item.srv = info.srv;
		item.isMissing = info.isMissing;

		if (slot->kind == PaletteSlotKind::External) {
			const ExternalTextureEntry* entry = RootGameData::externalTextures.FindEntry(slot->assetID);
			if (entry != nullptr) {
				item.imageWidth = entry->imageWidth;
				item.imageHeight = entry->imageHeight;
				//第11週-M4：完全に透明な画像の警告（M4-9）
				item.hasNoOpaqueBounds = !entry->hasOpaqueBounds;
			}
		}

		ctx.items.push_back(item);
	}

	//「使用中 N／119」のNは、実際に使用数1以上の枠だけを数える
	//（ctx.items.size()は使用数0のアクティブ画像も含みうるため、そのまま使うとズレる）
	int usedCount = 0;
	for (int i = PALETTE_SLOT_MIN; i <= PALETTE_SLOT_MAX; ++i) {
		if (m_slotUsage[i] > 0) {
			++usedCount;
		}
	}
	ctx.usedCount = usedCount;

	return ctx;
}

void sceneEditor::ClearAllBlocks(void) {

	EditorEdit edit;

	//範囲内（＝全体）の配置物を一覧から取り除く（番号の大きい方から。つまずきやすい点：0-6）
	//【AL-2 敵基盤3a】全種類の配置物を、入口を通して取り除く形にした
	ForEachPlacedObjectList([&](auto& list, auto& changes) {
		for (int i = static_cast<int>(list.size()) - 1; i >= 0; --i) {
			RemovePlacedByIndex(edit, list, changes.removed, i);
		}
	}, edit.placed);

	// 配列全体を空白(0)で埋める＝全消去
	for (size_t i = 0; i < vecBD_BlockDataList.size(); i++) {
		WriteCell(edit, i, 0);
	}

	//今までどおり履歴をリセットしてから、その1操作だけを積む
	CommitEdit(edit, true);
}

void sceneEditor::ClearLayerBlocks(LayerID layer) {
	//【depth の凍結】今までは「レイヤー1つ分（全 depth）」を一度に消していたが、使う depth だけを1つずつ消す形にした（下のループ）

	EditorEdit edit;

	//このレイヤーに属する配置物だけを一覧から取り除く（番号の大きい方から）
	//【AL-2 敵基盤3a】全種類の配置物を、入口を通して取り除く形にした
	//【depth の凍結】使う depth の物だけを消す（凍結中は Middle だけ。残しておく Middle 以外のデータを消さない。D7）
	ForEachPlacedObjectList([&](auto& list, auto& changes) {
		for (int i = static_cast<int>(list.size()) - 1; i >= 0; --i) {
			const PlacementFootprint fp = GetFootprint(list[i]);
			if (fp.layerID == layer && IsDepthActive(fp.depthID)) {
				RemovePlacedByIndex(edit, list, changes.removed, i);
			}
		}
	}, edit.placed);

	//マスも depth ごとに見て、使う depth の範囲だけを消す（1つの depth の範囲は連続しているので、その分だけ書く）
	const size_t depthSize = static_cast<size_t>(STAGE_X_MAX) * STAGE_Y_MAX;
	for (int d = 0; d < static_cast<int>(DepthID::LastDepth); ++d) {
		if (!IsDepthActive(static_cast<DepthID>(d))) continue;
		const size_t depthStart = get_vectorIndex(layer, static_cast<DepthID>(d), 0, 0);
		for (size_t i = depthStart; i < depthStart + depthSize; i++) {
			WriteCell(edit, i, 0);
		}
	}
	//（凍結していない時は、全 depth を順に消すので、今までと同じ結果になる）

	CommitEdit(edit, true);
}

void sceneEditor::ClearDepthBlocks(LayerID layer, DepthID depth) {
	// このdepthの範囲は、x0・y0の位置から「ミニレイヤー1つ分のサイズ」だけ連続している
	size_t startIndex = get_vectorIndex(layer, depth, 0, 0);
	size_t layerSizeMini = static_cast<size_t>(STAGE_X_MAX) * STAGE_Y_MAX;

	EditorEdit edit;

	//このスロット（レイヤー×depth）に属する配置物だけを一覧から取り除く（番号の大きい方から）
	//【AL-2 敵基盤3a】全種類の配置物を、入口を通して取り除く形にした
	ForEachPlacedObjectList([&](auto& list, auto& changes) {
		for (int i = static_cast<int>(list.size()) - 1; i >= 0; --i) {
			const PlacementFootprint fp = GetFootprint(list[i]);
			if (fp.layerID == layer && fp.depthID == depth) {
				RemovePlacedByIndex(edit, list, changes.removed, i);
			}
		}
	}, edit.placed);

	for (size_t i = startIndex; i < startIndex + layerSizeMini; i++) {
		WriteCell(edit, i, 0);
	}

	CommitEdit(edit, true);
}

//【ステージエディタの道具箱】左下の操作ヘルプUI（HelpUIDraw）は、道具箱の「操作」タブ（ToolboxHelpTab）へ移した

void sceneEditor::GuideOverlayDraw() {
	//非表示設定なら何もしない
	if (!isShowGuideOverlay)
		return;

	//ウィンドウ位置を画面左上(0,0)に、サイズを画面全体に固定する
	ImGui::SetNextWindowPos(ImVec2(0.0f, 0.0f), ImGuiCond_Always);
	ImGui::SetNextWindowSize(ImVec2(static_cast<float>(SCREEN_WIDTH), static_cast<float>(SCREEN_HEIGHT)), ImGuiCond_Always);

	//背景色を半透明の黒に上書きする（＝画面暗転を兼ねる）
	//RGBは0（黒）、アルファ値0.85で「奥がうっすら透ける暗転」を表現
	ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.0f, 0.0f, 0.0f, 0.85f));

	//このウィンドウを必ず最前面に表示する
	ImGui::SetNextWindowFocus();

	//移動・リサイズ・タイトルバー・折りたたみを禁止する
	ImGuiWindowFlags flags = ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize
		| ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse;

	//ウィンドウ開始（名前はM1の"OperationHelp"と重複しないようにする）
	ImGui::Begin(GUIDE_OVERLAY_WINDOW_NAME, nullptr, flags);

	//このウィンドウ内のフォントを拡大する
	//画面全体を使う詳細ガイドなので、通常のUIより大きい文字で読みやすくする
	//Begin()の直後・Text()より前に呼ぶ必要がある（このウィンドウ以降の描画に適用されるため）
	ImGui::SetWindowFontScale(GUIDE_OVERLAY_FONT_SCALE);

	//第11週-M7（仕様書10-3）：EditorHelpTableの表から描く。左に項目の一覧、右に選んだ項目の本文（長い説明）

	//1. 見える項目の一覧を作る。選んでいる番号が範囲外なら収める
	const std::vector<HelpCategory> visibleCategories = BuildVisibleHelpCategories();
	if (visibleCategories.empty()) {
		m_guidePageIndex = 0; //表が空になることは通常無いが、下で[0]を読まないための保険
	}
	else {
		m_guidePageIndex = std::clamp(m_guidePageIndex, 0, static_cast<int>(visibleCategories.size()) - 1);
	}

	//2. 下部に残す高さ（パス2行＋案内1行ぶん＋区切り線の余白）を、1行の高さから計算する
	//（文字の倍率を設定した後に測るので、2.0倍の文字の1行分の高さになる）
	const float lineHeight = ImGui::GetTextLineHeightWithSpacing();
	const float footerHeight = lineHeight * 3.0f + ImGui::GetStyle().ItemSpacing.y * 2.0f;

	//3. 本文の高さ ＝ 残りの高さ − 下部の高さ
	const float bodyHeight = (std::max)(ImGui::GetContentRegionAvail().y - footerHeight, lineHeight);

	//左の子ウィンドウの幅：項目名がいちばん長いものが収まる幅（＋左右の余白）
	float listWidth = 0.0f;
	for (HelpCategory category : visibleCategories) {
		listWidth = (std::max)(listWidth, ImGui::CalcTextSize(GetHelpCategoryName(category)).x);
	}
	listWidth += ImGui::GetStyle().WindowPadding.x * 2.0f + ImGui::GetStyle().FramePadding.x * 2.0f;

	//4. 左の子ウィンドウ（項目の一覧）
	//★BeginChild()を呼んだら、戻り値に関係なく必ずEndChild()を呼ぶ（Begin()／End()と同じ決まり）★
	//★子ウィンドウの名前は左右で違う固定の名前にする（同じだと中身が混ざる）★
	ImGui::BeginChild("GuideCategoryList", ImVec2(listWidth, bodyHeight), ImGuiChildFlags_Borders);

	//5. 子ウィンドウは別のウィンドウなので、中でもう一度文字の倍率を設定する（しないと中の文字が等倍に戻る）
	ImGui::SetWindowFontScale(GUIDE_OVERLAY_FONT_SCALE);

	//6. 項目ごとにSelectableを出し、押されたら番号を書き換える（UIの状態の切替。PaletteUIDraw()のコンボと同じ扱い）
	for (int i = 0; i < static_cast<int>(visibleCategories.size()); ++i) {
		if (ImGui::Selectable(GetHelpCategoryName(visibleCategories[i]), i == m_guidePageIndex)) {
			m_guidePageIndex = i;
		}
	}

	//7. 左の子ウィンドウを閉じ、右へ並べる
	ImGui::EndChild();
	ImGui::SameLine();

	//8. 右の子ウィンドウ（選んだ項目の本文）。幅0＝残り全部
	ImGui::BeginChild("GuideCategoryBody", ImVec2(0.0f, bodyHeight), ImGuiChildFlags_Borders);

	//9. 文字の倍率を設定し、ウィンドウの右端で折り返す（0.0fは「ウィンドウの右端で折り返す」の意味）
	ImGui::SetWindowFontScale(GUIDE_OVERLAY_FONT_SCALE);
	ImGui::PushTextWrapPos(0.0f);

	//10. 選んでいる項目の見出しを出し、その項目の見える行について、キー（色付き）と長い説明を出す
	//★説明文は書式の指定として読ませない（%が入っても壊れないよう、TextColoredは"%s"で渡し、本文はTextUnformattedで出す）★
	if (!visibleCategories.empty()) {
		const HelpCategory currentCategory = visibleCategories[m_guidePageIndex];
		ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.4f, 1.0f), "%s", GetHelpCategoryName(currentCategory));
		ImGui::Separator();

		for (const HelpEntry& entry : GetEditorHelpTable()) {
			if (entry.category != currentCategory || !IsHelpEntryVisible(entry)) {
				continue;
			}
			ImGui::TextColored(ImVec4(0.5f, 0.85f, 1.0f, 1.0f), "%s", entry.keyText);
			ImGui::Indent();
			ImGui::TextUnformatted(entry.longText); //TextUnformatted()もPushTextWrapPos()の折り返しに従う
			ImGui::Unindent();
		}
	}

	//11. 折り返し位置を戻し、右の子ウィンドウを閉じる
	ImGui::PopTextWrapPos();
	ImGui::EndChild();

	//12. 下部（固定）：外部画像フォルダのパス（下のブロックをそのまま流用）と、操作の案内
	ImGui::TextUnformatted("↑↓／クリック：項目の切替　F2：閉じる");

	//外部画像フォルダの絶対パス（第10週-M3）
	//ガイドは文字を2.0倍で表示しているため、右端からはみ出さないようPushTextWrapPos()で折り返す
	{
		ImGui::Text("外部画像フォルダ：");
		//残りの幅（ウィンドウの右端まで）を、今の書き出し位置に足した値を折り返し位置にする
		const float wrapPosX = ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x;
		ImGui::PushTextWrapPos(wrapPosX);
		ImGui::TextUnformatted(RootGameData::externalTextures.GetExternalFolderDisplayPath().c_str());
		ImGui::PopTextWrapPos();
	}

	//フォント倍率を元に戻す
	//SetWindowFontScale()はウィンドウごとの状態として保持されるため、
	//厳密には毎フレーム設定し直しているので戻さなくても動くが、
	//「Push/Popは対で呼ぶ」という下のPopStyleColorと同じ作法に揃えておく
	ImGui::SetWindowFontScale(1.0f);

	//ウィンドウ終了
	ImGui::End();

	//上で上書きした背景色を元に戻す（Push/Popは必ず対で呼ぶ）
	ImGui::PopStyleColor();
}

bool sceneEditor::TryGetGridUnderMouse(const Vector2& mouseScreenPos, GridSnapResult& outResult) {

	//実際の画面上における配置可能範囲の判定。範囲外なら失敗扱い
	if (mouseScreenPos.x < EditorSize.start.x || EditorSize.end.x <= mouseScreenPos.x ||
		mouseScreenPos.y < EditorSize.start.y || EditorSize.end.y <= mouseScreenPos.y)
		return false;

	//UIエリア内なら失敗扱い
	if (isShowUIArea && uiAreaGuard.IsInsideUIArea(mouseScreenPos))
		return false;

	//画面のどこをクリックしたのかをworld座標に変換
	std::optional<Vector3> worldPos = editorCooCon.ScreenToWorld(mouseScreenPos, EDITOR_PLACE_PLANE_Z);
	if (!worldPos.has_value())
		return false;

	//カメラの位置を換算して、画面とクリック位置を同期させる
	worldPos.value().x += RootGameData::camera.GetPos().x;
	worldPos.value().y += RootGameData::camera.GetPos().y;

	//ワールド座標をグリッド番号にスナップする
	GridSnapResult snapResult = gridSystem.SnapToGrid(worldPos.value());

	//ステージの実サイズ範囲外なら失敗扱い
	if (snapResult.gridX < 0 || EditorSize_WIDTH <= snapResult.gridX ||
		snapResult.gridY < 0 || EditorSize_HEIGHT <= snapResult.gridY)
		return false;

	outResult = snapResult;
	return true;
}

void sceneEditor::RectDragPreviewDraw(void) {

	//どちらのドラッグも行われていなければ、何も描画しない
	if (!m_isRectDragging && !m_isRectDragging_Delete)
		return;

	//現在進行中のドラッグの種類に応じて、開始地点を選ぶ
	int startX = m_isRectDragging ? m_rectStartGridX : m_rectStartGridX_Delete;
	int startY = m_isRectDragging ? m_rectStartGridY : m_rectStartGridY_Delete;

	int minX = (std::min)(startX, m_rectPreviewGridX);
	int maxX = (std::max)(startX, m_rectPreviewGridX);
	int minY = (std::min)(startY, m_rectPreviewGridY);
	int maxY = (std::max)(startY, m_rectPreviewGridY);

	//範囲の両端（グリッド中心基準）のワールド座標を取得する
	Vector2 startWorld = gridSystem.GridToWorld(minX, minY);
	Vector2 endWorld = gridSystem.GridToWorld(maxX, maxY);

	//中心座標＝両端の中間点
	Vector3 centerPos = MakeFloat3((startWorld.x + endWorld.x) * 0.5f, (startWorld.y + endWorld.y) * 0.5f, EDITOR_DRAW_Z_RECT_PREVIEW);

	//大きさ＝マス数×GRID_CELL_SIZE
	Vector3 size = MakeFloat3(
		static_cast<float>(maxX - minX + 1) * GRID_CELL_SIZE,
		static_cast<float>(maxY - minY + 1) * GRID_CELL_SIZE,
		0.0f
	);

	//配置プレビューは緑系、削除プレビューは赤系の半透明にする
	//【第17週-M2-3】範囲ドラッグで置けない種類（敵・スタート/ゴール・Disabledのギミック）は、離しても何も置かれないので赤にする
	if (m_isRectDragging && IsRectDragPlacementSupported()) {
		Obj_RectPreviewPanel.SetColor(MakeColor4(80, 220, 120, 110));
	}
	else {
		Obj_RectPreviewPanel.SetColor(MakeColor4(220, 80, 80, 110));
	}

	Obj_RectPreviewPanel.SetPos(centerPos);
	Obj_RectPreviewPanel.SetSize(size);
	Obj_RectPreviewPanel.Draw();
}

//========================================
//第11週-M3：配置前のマウス追従・半透明プレビュー
//========================================

bool sceneEditor::TryGetPreviewCell(GridSnapResult& outResult) {

	//M3-1：プレビューを出してよい条件を、すべて満たすときだけtrueを返す

	//ImGui側（ヘルプUI等）がマウス入力を使いたがっている場合は出さない
	if (ImGui::GetIO().WantCaptureMouse) {
		return false;
	}

	//一括削除パネルの表示中は出さない
	if (isShowClearPanel) {
		return false;
	}

	//F2ガイドの表示中は出さない
	if (isShowGuideOverlay) {
		return false;
	}

	//第11週-M7（仕様書7-4）：判定待ち中か（判定待ちの間は、上書きのプレビューを出したままにする）
	const bool isPressPending = (m_dragKind == EditorDragKind::PressPending);

	//Ctrlを押している間（スポイト中）は出さない
	//第11週-M7：ただし判定待ち中は無視する（後から押したCtrlは無視し、離すと上書きされるため。仕様書4-2）
	if (!isPressPending && RootGameData::input.GetKeyPress(VK_CONTROL)) {
		return false;
	}

	//第11週-M6（M6-3）：選択モード中は出さない（代わりにSelectionDraw()がマウスの下のマスに青い枠を出す）
	if (m_isSelectionMode) {
		return false;
	}

	//第11週-M6：1個移動のドラッグ中も出さない（代わりにMovePreviewDraw()が移動先のプレビューを出す）
	//第11週-M7：判定待ちのときは出す（離せば上書きになるので、何に置き換わるかを見せ続ける）
	if (m_dragKind != EditorDragKind::None && !isPressPending) {
		return false;
	}

	//残り（マウスがステージ上のマスを指しているか・UIエリアの上ではないか）は
	//実際の配置(SetObject等)と全く同じ判定を使う（つまずきやすい点：条件を突き合わせる）
	Vector2 mouseScreenPos = RootGameData::input.GetMousePos();
	return TryGetGridUnderMouse(mouseScreenPos, outResult);
}

bool sceneEditor::ResolveActivePreviewShape(ID3D11ShaderResourceView*& outSrv, BlockShape& outShape) {

	const PaletteAssetRef& activeRef = m_assetPalette.GetActiveRef();

	if (activeRef.isBuiltIn) {
		//内蔵：1マスいっぱい（M2のPaletteAssetTable::BuildFrameInfoの内蔵分岐と同じ既定値の呼び方）
		outSrv = Obj_BuiltinBlock.GetTextureSRV();
		outShape = CalcBlockShape(BlockShapeInput{});
		return true;
	}

	//外部：1件分の情報（ExternalTextureEntry）から求める
	const ExternalTextureEntry* entry = RootGameData::externalTextures.FindEntry(activeRef.assetID);
	if (entry == nullptr || entry->isMissing) {
		//通常はCheckActiveAssetValidity()が毎フレーム標準ブロックへ戻すため起きないはずだが、念のための保険
		return false;
	}

	outSrv = entry->srv.Get();

	//第11週-M4（M4-12）：ピボット・透過・外接矩形は、1件分の情報から本物の値を入れる（M2と同じMakeShapeInputを通す）
	outShape = CalcBlockShape(MakeShapeInput(*entry));
	return true;
}

void sceneEditor::PlacementPreviewDraw(int xMin, int xMax, int yMin, int yMax) {

	//M3-4：範囲塗りつぶしのドラッグ中は、この間はM3-2の単体プレビューを出さない
	if (m_isRectDragging) {

		//【第17週-M2-3】ギミックは専用の関数で描く（M3でスコープ外にしていたプレビューを付けた）
		if (m_selectedCategory == Category_Gimmick) {
			GimmickRectDragPreviewDraw(xMin, xMax, yMin, yMax);
			return;
		}

		//ブロックでもギミックでもなければ何も描かない（敵・スタート/ゴールは範囲ドラッグで置かない。範囲の板が赤になる）
		if (m_selectedCategory != Category_Block) {
			return;
		}

		ID3D11ShaderResourceView* srv = nullptr;
		BlockShape shape;
		if (!ResolveActivePreviewShape(srv, shape)) {
			return;
		}

		//本当の範囲（画面内に絞る前）。消えるギミックの枠は、範囲外にはみ出す部分も含めてこの範囲で探す（6-5のつまずきやすい点）
		const int fullMinX = (std::min)(m_rectStartGridX, m_rectPreviewGridX);
		const int fullMaxX = (std::max)(m_rectStartGridX, m_rectPreviewGridX);
		const int fullMinY = (std::min)(m_rectStartGridY, m_rectPreviewGridY);
		const int fullMaxY = (std::max)(m_rectStartGridY, m_rectPreviewGridY);

		//画面内だけに絞る（ステップ5のつまずきやすい点：範囲が大きいと描く数が増えるため）
		const int minX = (std::max)(fullMinX, xMin);
		const int maxX = (std::min)(fullMaxX, xMax);
		const int minY = (std::max)(fullMinY, yMin);
		const int maxY = (std::min)(fullMaxY, yMax);

		Obj_PlacementPreview.SetColor(MakeFloat4(1.0f, 1.0f, 1.0f, 0.5f));

		for (int y = minY; y <= maxY; ++y) {
			for (int x = minX; x <= maxX; ++x) {

				//第11週-M7（仕様書7-3）：「範囲塗り：空きマスだけ」がオンのときだけ、空きマスにだけ描く
				//（オフなら範囲内をすべて上書きするので、全マスに描く）
				if (m_fillEmptyOnly) {
					size_t vecID = get_vectorIndex(nowLayer, nowDepth, x, y);
					if (vecBD_BlockDataList[vecID] != 0) {
						continue;
					}
				}

				//【第15週-M0】マーカーの占有範囲のマスは塗られないので描かない（実際の範囲塗りと同じ。オン・オフどちらも）
				if (IsProtectedCell(x, y, nowLayer, nowDepth)) {
					continue;
				}

				Vector2 cellCenter = gridSystem.GridToWorld(x, y);
				ApplyBlockShapeToObject(Obj_PlacementPreview, cellCenter, shape, EDITOR_DRAW_Z_PLACEMENT_PREVIEW);
				Obj_PlacementPreview.DrawWithTexture(srv);
			}
		}

		//第11週-M7（仕様書7-3）：「範囲塗り：空きマスだけ」がオフなら、範囲に掛かって丸ごと消えるギミックをオレンジの枠で囲む
		//（画面外のギミックの枠は描かれないだけで害は無いので、本当の範囲をそのまま渡す）
		if (!m_fillEmptyOnly) {
			DrawPlacedRemovalFrames(fullMinX, fullMinY, fullMaxX, fullMaxY);
		}
		return;
	}

	//M3-1：表示条件を満たさなければ何も描かない
	GridSnapResult snapResult;
	if (!TryGetPreviewCell(snapResult)) {
		return;
	}

	if (m_selectedCategory == Category_Block) {

		//M3-2：ブロックのプレビュー
		size_t vecID = get_vectorIndex(nowLayer, nowDepth, snapResult.gridX, snapResult.gridY);
		Vector2 cellCenter = gridSystem.GridToWorld(snapResult.gridX, snapResult.gridY);

		//第11週-M7（仕様書7-2）：埋まっているマスでも赤にはしない（クリックで上書きできるようになったため）
		//空きマスでも埋まっているマスでも、アクティブ画像を、形（BlockShape）の描く矩形にα0.5で描く
		ID3D11ShaderResourceView* srv = nullptr;
		BlockShape shape;
		if (!ResolveActivePreviewShape(srv, shape)) {
			return;
		}

		//【第15週-M0】マーカーの占有範囲には置けないので、赤の半透明の板（1マス）にする
		if (IsProtectedCell(snapResult.gridX, snapResult.gridY, nowLayer, nowDepth)) {
			DrawGimmickFootprintPreview(snapResult.gridX, snapResult.gridY, 1, 1, MakeFloat4(1.0f, 0.0f, 0.0f, 0.5f));
			return;
		}

		Obj_PlacementPreview.SetColor(MakeFloat4(1.0f, 1.0f, 1.0f, 0.5f));
		ApplyBlockShapeToObject(Obj_PlacementPreview, cellCenter, shape, EDITOR_DRAW_Z_PLACEMENT_PREVIEW);
		Obj_PlacementPreview.DrawWithTexture(srv);

		//第11週-M7（仕様書7-2）：押すマスがギミックの一部なら、上書きでそのインスタンスが丸ごと消えるので、占有範囲をオレンジの枠で囲む
		//（ギミックのマス＝0でもブロックでもない値。原点（120〜）と占有マス（-1）のどちらも含む）
		const int cellValue = vecBD_BlockDataList[vecID];
		if (cellValue != 0 && !IsBlockCell(cellValue)) {
			DrawPlacedRemovalFrames(snapResult.gridX, snapResult.gridY, snapResult.gridX, snapResult.gridY);
		}
	}
	else if (m_selectedCategory == Category_Gimmick) {

		//M3-3：ギミックのプレビュー。原点＝マウスのマス、大きさ＝配置前の幅×高さ
		const GimmickDefinition& def = GetGimmickDefinitionTable().Table[m_selectedGimmickType];
		int placeWidth = def.allowSizeEdit ? m_pendingWidthInCells : 1;
		int placeHeight = def.allowSizeEdit ? m_pendingHeightInCells : 1;

		bool isOutOfBounds = (snapResult.gridX + placeWidth > EditorSize_WIDTH) || (snapResult.gridY + placeHeight > EditorSize_HEIGHT);

		//【第15週-M0】占有範囲がマーカーの占有範囲に一部でも掛かる時も、置けないので赤にする（変数名は今までのまま、意味は「置けない」）
		if (!isOutOfBounds && IsAnyCellProtectedInRect(snapResult.gridX, snapResult.gridY,
			snapResult.gridX + placeWidth - 1, snapResult.gridY + placeHeight - 1)) {
			isOutOfBounds = true;
		}

		Vector4 previewColor = MakeFloat4(1.0f, 1.0f, 1.0f, 0.5f);
		if (isOutOfBounds) {
			//ステージの外へはみ出す：赤の半透明
			previewColor = MakeFloat4(1.0f, 0.0f, 0.0f, 0.5f);
		}
		else {
			//既存のギミック表示と同じ色分け（既存物と重なっても、配置で上書きされるので赤にはしない）
			//【AL-2 ギミック描画の3D化】色は共通の GetGimmickColor() から取り、不透明度だけ0.5にする
			StageGimmickData previewGimmick;
			previewGimmick.gimmickType = m_selectedGimmickType;
			previewColor = GetGimmickColor(previewGimmick);
			previewColor.a = 0.5f;
		}

		//占有範囲を半透明で描く（第11週-M6：移動のプレビューと共通の関数にした）
		DrawGimmickFootprintPreview(snapResult.gridX, snapResult.gridY, placeWidth, placeHeight, previewColor);

		//第11週-M7（仕様書7-2）：占有範囲に掛かって丸ごと消えるギミックを、オレンジの枠で囲む
		//（ステージの外へはみ出して赤のときは、そもそも置けないので出さない）
		if (!isOutOfBounds) {
			DrawPlacedRemovalFrames(snapResult.gridX, snapResult.gridY,
				snapResult.gridX + placeWidth - 1, snapResult.gridY + placeHeight - 1);
		}
	}
	else if (m_selectedCategory == Category_Enemy) {

		//【AL-2 敵基盤3b】敵のプレビュー：種類の色の半透明（1マス）。はみ出しなら赤
		//【第15週-M0】マーカーの占有範囲の時も、置けないので赤にする
		const bool isOutOfBounds = (snapResult.gridX >= EditorSize_WIDTH) || (snapResult.gridY >= EditorSize_HEIGHT) ||
			IsProtectedCell(snapResult.gridX, snapResult.gridY, nowLayer, nowDepth);
		const Vector4 previewColor = isOutOfBounds
			? MakeFloat4(1.0f, 0.0f, 0.0f, 0.5f)
			: EnemyEditorColor(m_selectedEnemyType, 0.5f);

		DrawGimmickFootprintPreview(snapResult.gridX, snapResult.gridY, 1, 1, previewColor);

		//押すマスの配置物（ギミック・別の敵）は丸ごと消えるので、オレンジの枠で囲む（ギミックのプレビューと同じ）
		if (!isOutOfBounds) {
			DrawPlacedRemovalFrames(snapResult.gridX, snapResult.gridY, snapResult.gridX, snapResult.gridY);
		}
	}
	else if (m_selectedCategory == Category_Marker) {

		//【第15週-M0】マーカーのプレビュー：マウスのマスを足元にした形（占有範囲＋働く範囲）。置けなければ赤
		const bool canPlace = CanPlaceMarkerAt(m_selectedMarkerType, snapResult.gridX, snapResult.gridY);
		DrawMarkerShape(m_selectedMarkerType, snapResult.gridX, snapResult.gridY, 0.6f, !canPlace);

		//置いた時に占有範囲で丸ごと消えるギミック・敵、消えるブロックを、オレンジの枠で囲む（第11週-M7と同じ見せ方）
		if (canPlace) {
			const MarkerGridRect footprint = CalcFootprintRect(m_selectedMarkerType, snapResult.gridX, snapResult.gridY);
			DrawPlacedRemovalFrames(footprint.x0, footprint.y0, footprint.x1, footprint.y1);
			for (int y = footprint.y0; y <= footprint.y1; ++y) {
				for (int x = footprint.x0; x <= footprint.x1; ++x) {
					if (IsBlockCell(vecBD_BlockDataList[get_vectorIndex(nowLayer, nowDepth, x, y)])) {
						DrawGridRectFrame(x, y, x, y, PARTIAL_GIMMICK_FRAME_COLOR, SELECTION_FRAME_THICKNESS);
					}
				}
			}
		}
	}
}

//【第17週-M2-3】ギミックの範囲ドラッグ中のプレビュー（仕様書2.3・図M2-18）
//離した時の処理（SetObjectRect()）と同じ計算（CanPlaceGimmickRect()・CalcSingleFootprintRect()・空きマスだけの判定）で描く
void sceneEditor::GimmickRectDragPreviewDraw(int xMin, int xMax, int yMin, int yMax) {

	//本当の範囲（画面内に絞る前）。消える配置物の枠は、範囲外にはみ出す部分も含めてこの範囲で探す
	const int fullMinX = (std::min)(m_rectStartGridX, m_rectPreviewGridX);
	const int fullMaxX = (std::max)(m_rectStartGridX, m_rectPreviewGridX);
	const int fullMinY = (std::min)(m_rectStartGridY, m_rectPreviewGridY);
	const int fullMaxY = (std::max)(m_rectStartGridY, m_rectPreviewGridY);

	//ギミックの色（単体のプレビューと同じ：共通の GetGimmickColor() から取り、不透明度だけ0.5にする）
	const GimmickDefinition& def = GetGimmickDefinitionTable().Table[m_selectedGimmickType];
	StageGimmickData previewGimmick;
	previewGimmick.gimmickType = m_selectedGimmickType;
	Vector4 gimmickColor = GetGimmickColor(previewGimmick);
	gimmickColor.a = 0.5f;

	if (def.dragBehavior == DragBehavior_TileFill) {
		//画面内だけに絞る（1マスずつ描くので、範囲が大きいと描く数が増えるため。ブロックの範囲塗りと同じ）
		const int minX = (std::max)(fullMinX, xMin);
		const int maxX = (std::min)(fullMaxX, xMax);
		const int minY = (std::max)(fullMinY, yMin);
		const int maxY = (std::min)(fullMaxY, yMax);

		for (int y = minY; y <= maxY; ++y) {
			for (int x = minX; x <= maxX; ++x) {
				//「範囲塗り：空きマスだけ」がオンなら、空いていないマスには置かれないので描かない（置く処理と同じ）
				if (m_fillEmptyOnly && vecBD_BlockDataList[get_vectorIndex(nowLayer, nowDepth, x, y)] != 0) {
					continue;
				}
				//スタート/ゴールの占有範囲のマスには置かれないので描かない（PlaceSingleGimmick() が false になるマス）
				if (!CanPlaceGimmickRect(x, y, 1, 1)) {
					continue;
				}
				DrawGimmickFootprintPreview(x, y, 1, 1, gimmickColor);
			}
		}

		//「空きマスだけ」がオフなら上書きなので、範囲に掛かって丸ごと消える配置物をオレンジの枠で囲む
		if (!m_fillEmptyOnly) {
			DrawPlacedRemovalFrames(fullMinX, fullMinY, fullMaxX, fullMaxY);
		}
		return;
	}

	if (def.dragBehavior == DragBehavior_SingleFootprint) {
		//置かれる1個分の範囲（最大9×9に切った後）
		const GimmickRect rect = CalcSingleFootprintRect(fullMinX, fullMinY, fullMaxX, fullMaxY);
		const bool canPlace = CanPlaceGimmickRect(rect.originX, rect.originY, rect.width, rect.height);

		//置けるならギミックの色、置けない（はみ出す・スタート/ゴールに掛かる）なら赤
		DrawGimmickFootprintPreview(rect.originX, rect.originY, rect.width, rect.height,
			canPlace ? gimmickColor : MakeFloat4(1.0f, 0.0f, 0.0f, 0.5f));

		//★「空きマスだけ」は見ない★（SingleFootprint は置く処理がいつも上書きなので、オレンジの枠もいつも出す）
		if (canPlace) {
			DrawPlacedRemovalFrames(rect.originX, rect.originY, rect.originX + rect.width - 1, rect.originY + rect.height - 1);
		}
		return;
	}

	//Disabled：何も描かない（範囲の板が赤になる。RectDragPreviewDraw()）
}

//第11週-M7：指定した範囲（両端を含む）に掛かって消える配置物の占有範囲を、オレンジの枠で囲む（仕様書7-2・7-3）
//【AL-2 敵基盤3a】DrawGimmickRemovalFrames から改名し、全種類の配置物を入口を通して描く形にした
void sceneEditor::DrawPlacedRemovalFrames(int x0, int y0, int x1, int y1) {

	ForEachPlacedObjectList([&](const auto& list) {
		//範囲に掛かる配置物（今のレイヤー・depthのもの）を集める
		const std::vector<int> indices = CollectPlacedIndicesInRect(list, nowLayer, nowDepth, x0, y0, x1, y1);

		//それぞれの占有範囲（原点から幅・高さ分）を、オレンジの枠で囲む（範囲の外へはみ出す部分も含めて丸ごと）
		for (int index : indices) {
			const PlacementFootprint fp = GetFootprint(list[index]);
			DrawGridRectFrame(fp.gridX, fp.gridY, fp.gridX + fp.width - 1, fp.gridY + fp.height - 1,
				PARTIAL_GIMMICK_FRAME_COLOR, SELECTION_FRAME_THICKNESS);
		}
	});
}

//ギミックの占有範囲を半透明で描く（M3の配置プレビューと、M6の移動のプレビューで共通）
//第11週-M7：liftWorldY（上へずらす量）とscale（拡大率）を足した（既定値はヘッダの宣言側にだけ書いてある）
void sceneEditor::DrawGimmickFootprintPreview(int originX, int originY, int width, int height, const Vector4& color,
	float liftWorldY, float scale) {

	//占有範囲（原点マス～原点+大きさ-1のマス）の世界座標での外接矩形を求める
	//グリッドXは世界Xと同じ向き、グリッドYは世界Yと逆向き（GridSystem.cppの規約）なので、
	//両端のマスの中心を求めてからmin/maxを取れば、向きを気にせず矩形になる
	Vector2 originCenter = gridSystem.GridToWorld(originX, originY);
	Vector2 farCenter = gridSystem.GridToWorld(originX + width - 1, originY + height - 1);

	float minWorldX = (std::min)(originCenter.x, farCenter.x) - (GRID_CELL_SIZE * 0.5f);
	float maxWorldX = (std::max)(originCenter.x, farCenter.x) + (GRID_CELL_SIZE * 0.5f);
	float minWorldY = (std::min)(originCenter.y, farCenter.y) - (GRID_CELL_SIZE * 0.5f);
	float maxWorldY = (std::max)(originCenter.y, farCenter.y) + (GRID_CELL_SIZE * 0.5f);

	//第11週-M7：描く矩形の中心を上へずらし（ワールド座標は上が＋）、大きさに拡大率を掛ける（既定値なら今まで通り）
	Obj_PlacementPreview.SetColor(color);
	Obj_PlacementPreview.SetPos(MakeFloat3((minWorldX + maxWorldX) * 0.5f, (minWorldY + maxWorldY) * 0.5f + liftWorldY, EDITOR_DRAW_Z_PLACEMENT_PREVIEW));
	Obj_PlacementPreview.SetSize(MakeFloat3((maxWorldX - minWorldX) * scale, (maxWorldY - minWorldY) * scale, 0.0f));
	Obj_PlacementPreview.Draw();
}

//========================================
//第11週-M6：配置済みオブジェクトの移動（1個・選択モード・ギミック含む）
//========================================

namespace {

	//【AL-2 ギミック描画の3D化】ギミックのプレビューの色の直書き（GimmickPreviewColor）は、共通の GetGimmickColor() に置き換えた

	//【AL-2 敵基盤3a】配置物の種類ごとの、移動のプレビューの色（関数オーバーロード。種類を足す時は1つ足す）
	Vector4 PlacedPreviewColor(const StageGimmickData& gimmick, float alpha) {
		//種類の色の、不透明度だけをプレビュー用に変える
		Vector4 color = GetGimmickColor(gimmick);
		color.a = alpha;
		return color;
	}

	//【AL-2 敵基盤3b】敵の移動のプレビューの色＝種類の色
	Vector4 PlacedPreviewColor(const StageEnemyData& enemy, float alpha) {
		return EnemyEditorColor(enemy.typeID, alpha);
	}

	//押したマスと今のマスから、正規化した（x0,y0が左上・x1,y1が右下の）選択範囲を作る
	GridRect MakeNormalizedRect(int ax, int ay, int bx, int by) {
		GridRect rect;
		rect.valid = true;
		rect.x0 = (std::min)(ax, bx);
		rect.x1 = (std::max)(ax, bx);
		rect.y0 = (std::min)(ay, by);
		rect.y1 = (std::max)(ay, by);
		return rect;
	}

	//選択範囲の枠の色（青）・マウスの下のマスの枠の色（薄い青）
	//（一部だけかかっているギミックの強調の色（橙）と枠の太さは、第11週-M7でファイルの上の方の無名namespaceへ移した）
	const Vector4 SELECTION_FRAME_COLOR = MakeFloat4(0.2f, 0.6f, 1.0f, 1.0f);
	const Vector4 HOVER_FRAME_COLOR = MakeFloat4(0.4f, 0.75f, 1.0f, 0.8f);

} //無名namespace

MovePayload sceneEditor::CollectPayloadAtCell(int x, int y) const {

	MovePayload payload;

	const size_t vecID = get_vectorIndex(nowLayer, nowDepth, x, y);
	if (vecID >= vecBD_BlockDataList.size()) {
		return payload;
	}
	const int value = vecBD_BlockDataList[vecID];

	//【第15週-M0】マーカーの占有範囲のどこを掴んでも、マーカーごと動く（マスの値は0なので、先に調べる。仕様書6-4）
	const std::optional<StageMarkerType> marker = FindMarkerAt(x, y, nowLayer, nowDepth);
	if (marker.has_value()) {
		payload.markers.push_back(*marker);
		return payload;
	}

	if (value >= PALETTE_SLOT_MIN && value <= PALETTE_SLOT_MAX) {
		//ブロック：そのマス1つ
		payload.blocks.push_back(MoveBlockItem{ .x = x, .y = y, .value = value });
		payload.selfCells.insert(vecID);
		return payload;
	}

	if (value == -1 || IsPlacedObjectPaletteValue(value)) {
		//配置物（原点でも占有マスからでも）：その配置物のインスタンス全体
		//【AL-2 敵基盤3a】全種類の一覧を入口で探す（1つのマスを占める配置物は1つだけ）
		ForEachPlacedObjectList([&](const auto& list, auto& payloadList) {
			const int index = FindPlacedIndexAt(list, nowLayer, nowDepth, x, y);
			if (index == -1) {
				return;
			}
			payloadList.push_back(list[index]);

			//占有範囲の全マスを「自分自身のマス」として覚える
			const PlacementFootprint fp = GetFootprint(list[index]);
			for (int gy = fp.gridY; gy < fp.gridY + fp.height; ++gy) {
				for (int gx = fp.gridX; gx < fp.gridX + fp.width; ++gx) {
					payload.selfCells.insert(get_vectorIndex(nowLayer, nowDepth, gx, gy));
				}
			}
		}, payload.placed);
	}

	return payload;
}

MovePayload sceneEditor::CollectPayloadInRect(const GridRect& rect) const {

	MovePayload payload;
	if (!rect.valid) {
		return payload;
	}

	//矩形をステージの内側に切り詰める（ロードで小さいステージになった直後などの保険）
	const int x0 = std::clamp(rect.x0, 0, EditorSize_WIDTH - 1);
	const int x1 = std::clamp(rect.x1, 0, EditorSize_WIDTH - 1);
	const int y0 = std::clamp(rect.y0, 0, EditorSize_HEIGHT - 1);
	const int y1 = std::clamp(rect.y1, 0, EditorSize_HEIGHT - 1);
	if (x0 > x1 || y0 > y1) {
		return payload;
	}

	//範囲内のブロックのマス（値が1〜119）。ギミックの印（原点・-1）はブロックとしては集めない（ギミックとして丸ごと集める）
	for (int y = y0; y <= y1; ++y) {
		for (int x = x0; x <= x1; ++x) {
			const size_t vecID = get_vectorIndex(nowLayer, nowDepth, x, y);
			const int value = vecBD_BlockDataList[vecID];
			if (value >= PALETTE_SLOT_MIN && value <= PALETTE_SLOT_MAX) {
				payload.blocks.push_back(MoveBlockItem{ .x = x, .y = y, .value = value });
				payload.selfCells.insert(vecID);
			}
		}
	}

	//範囲に一部でもかかっている配置物（インスタンス全体）
	//【AL-2 敵基盤3a】全種類の一覧を入口で集める
	ForEachPlacedObjectList([&](const auto& list, auto& payloadList) {
		const std::vector<int> indices = CollectPlacedIndicesInRect(list, nowLayer, nowDepth, x0, y0, x1, y1);
		for (int index : indices) {
			payloadList.push_back(list[index]);

			const PlacementFootprint fp = GetFootprint(list[index]);
			for (int gy = fp.gridY; gy < fp.gridY + fp.height; ++gy) {
				for (int gx = fp.gridX; gx < fp.gridX + fp.width; ++gx) {
					payload.selfCells.insert(get_vectorIndex(nowLayer, nowDepth, gx, gy));
				}
			}
		}
	}, payload.placed);

	//【第15週-M0】範囲に占有範囲が一部でも掛かるマーカーも、丸ごと動かす物に入れる（ギミックと同じ）
	payload.markers = CollectMarkersInRect(x0, y0, x1, y1);

	return payload;
}

//第11週-M7（仕様書5-3）：移動先の調べ。M6のCheckMoveDestination()を置き換えた
//★M6の関数は「最初に見つかった問題だけ」を返していた★
//（先に「埋まっている」マスに当たると、別のマスが「はみ出し」ていてもそれを返さない。上書きする移動でその結果だけを見て
//　先へ進むと、ステージの外へ書き込んで配列の範囲外に触れる＝クラッシュの原因）。そのため、ここでは全マスを調べる
MoveObstacles sceneEditor::CollectMoveObstacles(const MovePayload& payload, int dx, int dy) const {

	MoveObstacles result;

	//1マス分の移動先を調べる小さなラムダ（ブロックのマスも、ギミックの占有範囲の各マスも同じ調べ方）
	//C++20の補足：[&]は外側の変数をすべて参照で使う指定。payload・result・thisのメンバをそのまま触れる
	auto checkCell = [&](int x, int y) {

		//2. ステージの外なら「はみ出し」の印を立てて、そのマスは飛ばす（配列の外は読まない）
		if (x < 0 || EditorSize_WIDTH <= x || y < 0 || EditorSize_HEIGHT <= y) {
			result.hasOutOfStage = true;
			return;
		}

		//2-2.【第15週-M0】動かさないマーカーの占有範囲に掛かるなら、どちらの設定でも移動不可の印を立てる（マーカーは上書きされない）
		//★動かすマーカー自身の占有範囲は守られていないとみなす★（そうしないと1マス隣へずらせない）
		if (IsProtectedCell(x, y, nowLayer, nowDepth, payload.markers)) {
			result.hasProtectedCell = true;
			return;
		}

		//3. 移動先のマスが空き、または移動元の自分自身が占めているマスなら飛ばす（重なった移動ができるように）
		const size_t vecID = get_vectorIndex(nowLayer, nowDepth, x, y);
		const int value = vecBD_BlockDataList[vecID];
		if (value == 0 || payload.selfCells.count(vecID) != 0) {
			return;
		}

		//4. それ以外は邪魔なマスとして記録する
		result.blockedCells.push_back(GridCell{ .x = x, .y = y });

		if (IsBlockCell(value)) {
			//ブロック：上書きで消えるブロックの一覧へ
			result.overwrittenBlocks.push_back(GridCell{ .x = x, .y = y });
			return;
		}

		//配置物のマス（原点・占有マスのどちらでも）：そのインスタンスを探し、まだ入っていなければ一覧へ
		//★配置物は複数のマスに重なるので、同じものが何度も出てくる。重複を除く★
		//【AL-2 敵基盤3a】全種類の一覧を入口で探す（見つからなければデータの食い違いの保険で何もしない）
		ForEachPlacedObjectList([&](const auto& list, auto& overwrittenList) {
			const int index = FindPlacedIndexAt(list, nowLayer, nowDepth, x, y);
			if (index == -1) {
				return;
			}
			const auto& obj = list[index];
			for (const auto& already : overwrittenList) {
				if (IsSamePlacedKey(already, obj)) {
					return; //既に入っている
				}
			}
			overwrittenList.push_back(obj); //番号ではなく写しで持つ（消す途中で番号がずれるため）
		}, result.overwrittenPlaced);
		};

	//1. 動かすブロックの各マス
	for (const MoveBlockItem& block : payload.blocks) {
		checkCell(block.x + dx, block.y + dy);
	}

	//1. 動かす配置物の占有範囲の各マス
	//★消える配置物をCollectPlacedIndicesInRect()（矩形で集める関数）で集めてはいけない★
	//（選択範囲の中身がまばらなとき、移動先の矩形の中にあっても、動かす物のマスと重ならない配置物まで消えてしまう。マス1つずつ調べる）
	//【AL-2 敵基盤3a】動かす物の一覧（payload.placed）の種類ごとに見る。ここではエディタの一覧は使わない
	PlacedObjectLists::ForEachIn(payload.placed, [&](const auto& payloadList) {
		for (const auto& obj : payloadList) {
			const PlacementFootprint fp = GetFootprint(obj);
			for (int gy = 0; gy < fp.height; ++gy) {
				for (int gx = 0; gx < fp.width; ++gx) {
					checkCell(fp.gridX + gx + dx, fp.gridY + gy + dy);
				}
			}
		}
	});

	//1.【第15週-M0】動かすマーカーの、移動先の占有範囲の各マス（ブロック・敵・ギミックは上書き、他のマーカー・はみ出しは移動不可。図SG-17）
	for (StageMarkerType type : payload.markers) {
		const std::optional<StageMarkerData>& marker = GetMarkerSlot(m_stageSettings, type);
		if (!marker.has_value()) {
			continue; //データの食い違いの保険（通常は起きない）
		}
		const MarkerGridRect footprint = CalcFootprintRect(type, *marker);
		for (int y = footprint.y0; y <= footprint.y1; ++y) {
			for (int x = footprint.x0; x <= footprint.x1; ++x) {
				checkCell(x + dx, y + dy);
			}
		}
	}

	return result;
}

bool sceneEditor::ExecuteMove(const MovePayload& payload, int dx, int dy) {

	//移動量が0なら何もしない（記録もしない）
	if (dx == 0 && dy == 0) {
		return false;
	}
	if (payload.IsEmpty()) {
		return false;
	}

	//2. 移動先を調べる（通らなければ理由のトーストを出して終わる。不67）
	//第11週-M7：★「3. 移動元をすべて空ける」の前に調べる★（空けた後だと、自分自身のマスの判定が変わるため）
	const MoveObstacles obstacles = CollectMoveObstacles(payload, dx, dy);

	//はみ出しがあれば、どちらの設定でも移動不可（仕様書5-3）
	if (obstacles.hasOutOfStage) {
		ToastNotification::ShowFailure("ステージの外には移動できません");
		return false;
	}

	//【第15週-M0】動かさないマーカーの占有範囲に掛かるなら、どちらの設定でも移動不可（マーカーは上書きされない）
	if (obstacles.hasProtectedCell) {
		ToastNotification::ShowFailure("スタート・ゴールの占有範囲には移動できません");
		return false;
	}

	//邪魔な物があり、「移動：上書きしない」がオンなら移動不可。オフなら上書きして続ける（仕様書5-3）
	if (obstacles.IsBlocked() && m_moveNoOverwrite) {
		ToastNotification::ShowFailure("移動先が埋まっています");
		return false;
	}

	//1回の操作の入れ物（Undoの1操作として、マスの変化とギミックの追加分・削除分をまとめて記録する）
	EditorEdit edit;

	//3. 移動元をすべて空ける（ギミックは取り除く、ブロックは0を書く）
	//★4より先に行うこと★（重なった移動で、書いたばかりのマスを空けてしまわないため。ステップ4のつまずきやすい点）
	//配置物は取り除くたびに一覧の番号がずれるので、1個ずつキー（レイヤー・depth・原点）で探して取り除く
	//【AL-2 敵基盤3a】全種類の配置物を入口で扱う（RemovePlacedByKey() がキーで探し直して取り除く）
	ForEachPlacedObjectList([&](auto& list, auto& changes, const auto& payloadList) {
		for (const auto& obj : payloadList) {
			RemovePlacedByKey(edit, list, changes.removed, obj);
		}
	}, edit.placed, payload.placed);
	for (const MoveBlockItem& block : payload.blocks) {
		WriteCell(edit, get_vectorIndex(nowLayer, nowDepth, block.x, block.y), 0);
	}

	//第11週-M7（仕様書5-3）：移動先に重なっていて上書きで消える配置物を、丸ごと消す
	//★番号ではなくキー（レイヤー・depth・原点）で探し直して消す★（上の「3.」で一覧の番号がずれているため。上と同じ書き方）
	//★これを飛ばすと、移動先の配置物のマスに下の「4.」が書き込み、インスタンスが一覧に残る（幽霊化）★
	//（上書きで消えるブロックは、下の「4.」のWriteCell()がそのまま上書きするので、ここでは何もしなくてよい）
	ForEachPlacedObjectList([&](auto& list, auto& changes, const auto& overwrittenList) {
		for (const auto& obj : overwrittenList) {
			RemovePlacedByKey(edit, list, changes.removed, obj);
		}
	}, edit.placed, obstacles.overwrittenPlaced);

	//【第15週-M0】上書きで消えるブロックのマスを0にする
	//（今までは下の「4.」で動かすブロックがそのまま上書きしていたが、マーカーの移動先の占有範囲にあるブロックは誰も上書きしないため。
	//　動かすブロックの移動先のマスは、この後の「4.」でまた書かれるので結果は今まで通り）
	for (const GridCell& cell : obstacles.overwrittenBlocks) {
		WriteCell(edit, get_vectorIndex(nowLayer, nowDepth, cell.x, cell.y), 0);
	}

	//4. 移動先へすべて書く（ブロックの値、配置物は原点をずらして加える）
	for (const MoveBlockItem& block : payload.blocks) {
		WriteCell(edit, get_vectorIndex(nowLayer, nowDepth, block.x + dx, block.y + dy), block.value);
	}
	ForEachPlacedObjectList([&](auto& list, auto& changes, const auto& payloadList) {
		for (const auto& obj : payloadList) {
			auto moved = obj; //写しを作り、原点だけをずらす（パラメータ・実行時の値はそのまま）
			OffsetPlacement(moved, dx, dy);
			AddPlaced(edit, list, changes.added, moved);
		}
	}, edit.placed, payload.placed);

	//4.【第15週-M0】動かすマーカーの足元をずらす（スロットはそのまま。マスには何も書かない）。設定の前後の写しとして同じ1回の操作に入れる
	if (!payload.markers.empty()) {
		const StageSettings before = m_stageSettings;
		for (StageMarkerType type : payload.markers) {
			std::optional<StageMarkerData>& marker = GetMarkerSlot(m_stageSettings, type);
			if (marker.has_value()) {
				marker->gridX += dx;
				marker->gridY += dy;
			}
		}
		RecordStageSettingsChange(edit, before);
	}

	//確定（移動・上書きのすべてが、Undo1回にまとまる）
	CommitEdit(edit);

	ConsoleLogger::LogF("[ExecuteMove] 移動しました。ブロック{}マス・配置物{}個・マーカー{}個、移動量=({}, {})、上書きで消したブロック{}マス・配置物{}個",
		payload.blocks.size(), payload.placed.Count(), payload.markers.size(), dx, dy,
		obstacles.overwrittenBlocks.size(), obstacles.overwrittenPlaced.Count());
	return true;
}

void sceneEditor::UpdateDragCurrentCell() {
	//マウスの下のマスが取れるときだけ更新する（UIエリアの上・画面外のときは前の値を保つ）
	GridSnapResult currentResult;
	if (TryGetGridUnderMouse(RootGameData::input.GetMousePos(), currentResult)) {
		m_dragCurrentGridX = currentResult.gridX;
		m_dragCurrentGridY = currentResult.gridY;
	}
}

void sceneEditor::UpdateMoveSingleDrag() {

	if (m_dragKind != EditorDragKind::MoveSingle) {
		return;
	}

	//強制解除（不9）：ドラッグ中なのに、左ボタンが押されておらず、離した瞬間でもないなら取り消す
	//（ウィンドウの外でボタンを離すと「離した瞬間」を取りこぼすことがある。既存の範囲ドラッグと同じ保険）
	if (!RootGameData::input.GetMousePress(MOUSE_LEFT) && !RootGameData::input.GetMouseRelease(MOUSE_LEFT)) {
		CancelAllDrags();
		return;
	}

	//ドラッグ中の右クリックで取り消す（削除はしない。同じフレームのDeleteObject()が動かないようフラグを立てる）
	if (RootGameData::input.GetMouseTrigger(MOUSE_RIGHT)) {
		CancelAllDrags();
		m_consumedRightClickThisFrame = true;
		return;
	}

	//毎フレーム、マウスの下のマスを現在地点にする（プレビューの移動量に使う）
	UpdateDragCurrentCell();

	//離した瞬間：押したマスと同じなら何もしない。違えば移動を実行する。どちらでもドラッグを終える
	if (RootGameData::input.GetMouseRelease(MOUSE_LEFT)) {
		const int dx = m_dragCurrentGridX - m_pressGridX;
		const int dy = m_dragCurrentGridY - m_pressGridY;

		if (dx != 0 || dy != 0) {
			ExecuteMove(m_movePayload, dx, dy);
		}

		CancelAllDrags(); //中身を捨て、種類をNoneにし、エッジスクロールを止める
	}
}

void sceneEditor::UpdateSelectionModeInput() {

	const bool isSelectionDrag =
		(m_dragKind == EditorDragKind::SelectPress) ||
		(m_dragKind == EditorDragKind::SelectRect) ||
		(m_dragKind == EditorDragKind::MoveSelection);

	//----------------------------------------
	//右クリック（M6-5）：移動のドラッグ中なら取り消し。それ以外なら選択範囲を外す
	//----------------------------------------
	if (RootGameData::input.GetMouseTrigger(MOUSE_RIGHT) && !ImGui::GetIO().WantCaptureMouse) {
		if (m_dragKind == EditorDragKind::MoveSelection) {
			CancelAllDrags();
		}
		else {
			if (isSelectionDrag) {
				CancelAllDrags(); //押下中・範囲選択の途中なら、そのドラッグも止める
			}
			ClearSelection();
		}
		return;
	}

	//----------------------------------------
	//押した瞬間（M6-4）：押下中にする。選択範囲の中なら、その時点で中身を集めておく
	//----------------------------------------
	if (!isSelectionDrag) {

		if (ImGui::GetIO().WantCaptureMouse) {
			return;
		}
		if (!RootGameData::input.GetMouseTrigger(MOUSE_LEFT)) {
			return;
		}

		GridSnapResult pressResult;
		if (!TryGetGridUnderMouse(RootGameData::input.GetMousePos(), pressResult)) {
			return;
		}

		m_dragKind = EditorDragKind::SelectPress;
		m_pressGridX = pressResult.gridX;
		m_pressGridY = pressResult.gridY;
		m_dragCurrentGridX = pressResult.gridX;
		m_dragCurrentGridY = pressResult.gridY;
		m_pressedInsideSelection = m_selectionRect.Contains(pressResult.gridX, pressResult.gridY);

		if (m_pressedInsideSelection) {
			m_movePayload = CollectPayloadInRect(m_selectionRect);
		}
		else {
			m_movePayload.Clear();
		}

		//押した瞬間からドラッグ中とみなし、エッジスクロールを有効にする（M6-8）
		RootGameData::camera.SetEdgeScroll(true);
		return;
	}

	//----------------------------------------
	//押下中・ドラッグ中
	//----------------------------------------

	//強制解除（不9）：左ボタンが押されておらず、離した瞬間でもないなら取り消す
	if (!RootGameData::input.GetMousePress(MOUSE_LEFT) && !RootGameData::input.GetMouseRelease(MOUSE_LEFT)) {
		CancelAllDrags();
		return;
	}

	UpdateDragCurrentCell();

	//押したマスから別のマスへ動いたら、押下中→（範囲の中から）選択範囲の移動／（範囲の外から）範囲選択 にする
	if (m_dragKind == EditorDragKind::SelectPress &&
		(m_dragCurrentGridX != m_pressGridX || m_dragCurrentGridY != m_pressGridY)) {
		m_dragKind = m_pressedInsideSelection ? EditorDragKind::MoveSelection : EditorDragKind::SelectRect;
	}

	//離した瞬間
	if (RootGameData::input.GetMouseRelease(MOUSE_LEFT)) {

		const int dx = m_dragCurrentGridX - m_pressGridX;
		const int dy = m_dragCurrentGridY - m_pressGridY;

		switch (m_dragKind) {

		case EditorDragKind::SelectPress:
			//同じマスで離した：集めた中身を捨て、押したマス1つを選択範囲にする（範囲の中でも外でも同じ）
			m_selectionRect = MakeNormalizedRect(m_pressGridX, m_pressGridY, m_pressGridX, m_pressGridY);
			break;

		case EditorDragKind::SelectRect:
			//範囲選択：押したマスと離したマスを対角とする矩形を選択範囲にする
			m_selectionRect = MakeNormalizedRect(m_pressGridX, m_pressGridY, m_dragCurrentGridX, m_dragCurrentGridY);
			break;

		case EditorDragKind::MoveSelection:
			//選択範囲の移動：移動を実行し、成功したら選択範囲も同じだけずらす
			if (ExecuteMove(m_movePayload, dx, dy)) {
				m_selectionRect.x0 += dx;
				m_selectionRect.x1 += dx;
				m_selectionRect.y0 += dy;
				m_selectionRect.y1 += dy;
			}
			break;

		default:
			break;
		}

		CancelAllDrags(); //中身を捨て、種類をNoneにし、エッジスクロールを止める
	}
}

void sceneEditor::HandleSelectionDeleteKey() {

	//Delete単独（Ctrlなし・ImGuiの入力中でない・ドラッグ中でない）のときだけ（M6-5）
	//（ギミックの耐久値の入力欄で押したDeleteは、文字入力中なのでここには来ない。確認項目13）
	if (IsAnyDragActive()) {
		return;
	}
	//【第17週-M2-2】判定を WantCaptureKeyboard から文字入力中（IsGameInputBlockedByUI）に揃えた（FrameUpdate() と同じ決まり）
	if (RootGameData::input.IsGameInputBlockedByUI(UIInputDevice::Keyboard)) {
		return;
	}
	if (RootGameData::input.GetKeyPress(VK_CONTROL)) {
		return;
	}
	if (!RootGameData::input.GetKeyTrigger(VK_DELETE)) {
		return;
	}
	if (!m_selectionRect.valid) {
		return;
	}

	//選択範囲の中身を集めて、すべて取り除く（何も消えなければCommitEditが記録しない。不73）
	const MovePayload payload = CollectPayloadInRect(m_selectionRect);
	if (payload.IsEmpty()) {
		return;
	}

	EditorEdit edit;

	//【AL-2 敵基盤3a】全種類の配置物を入口で、キーで探し直して取り除く
	ForEachPlacedObjectList([&](auto& list, auto& changes, const auto& payloadList) {
		for (const auto& obj : payloadList) {
			RemovePlacedByKey(edit, list, changes.removed, obj);
		}
	}, edit.placed, payload.placed);
	for (const MoveBlockItem& block : payload.blocks) {
		WriteCell(edit, get_vectorIndex(nowLayer, nowDepth, block.x, block.y), 0);
	}

	//【第15週-M0】範囲に一部でも掛かるマーカーも丸ごと消す（オレンジの枠で示していた物）
	RemoveMarkersInRect(edit, m_selectionRect.x0, m_selectionRect.y0, m_selectionRect.x1, m_selectionRect.y1);

	CommitEdit(edit);

	ConsoleLogger::LogF("[HandleSelectionDeleteKey] 選択範囲の中身を削除しました。ブロック{}マス・配置物{}個・マーカー{}個",
		payload.blocks.size(), payload.placed.Count(), payload.markers.size());
}

void sceneEditor::SetSelectionMode(bool enabled) {
	if (m_isSelectionMode == enabled) {
		return;
	}
	m_isSelectionMode = enabled;

	//オフにしたら選択範囲を外す（M6-3）
	if (!enabled) {
		ClearSelection();
	}

	ConsoleLogger::LogF("[sceneEditor] 選択モード：{}", enabled ? "オン" : "オフ");
}

void sceneEditor::ClearSelection() {
	m_selectionRect = GridRect{};
}

void sceneEditor::DrawGridRectFrame(int x0, int y0, int x1, int y1, const Vector4& color, float thickness) {

	//両端のマスの中心から、矩形のワールド座標の範囲を求める（グリッドYは世界Yと逆向きなのでmin/maxで揃える）
	Vector2 a = gridSystem.GridToWorld(x0, y0);
	Vector2 b = gridSystem.GridToWorld(x1, y1);
	const float half = GRID_CELL_SIZE * 0.5f;
	const float left = (std::min)(a.x, b.x) - half;
	const float right = (std::max)(a.x, b.x) + half;
	const float bottom = (std::min)(a.y, b.y) - half;
	const float top = (std::max)(a.y, b.y) + half;

	Obj_Panel.SetColor(color);

	//上下の辺（横長）
	Obj_Panel.SetSize(MakeFloat3(right - left, thickness, 0.0f));
	Obj_Panel.SetPos(MakeFloat3((left + right) * 0.5f, top, EDITOR_DRAW_Z_RECT_PREVIEW));
	Obj_Panel.Draw();
	Obj_Panel.SetPos(MakeFloat3((left + right) * 0.5f, bottom, EDITOR_DRAW_Z_RECT_PREVIEW));
	Obj_Panel.Draw();

	//左右の辺（縦長）
	Obj_Panel.SetSize(MakeFloat3(thickness, top - bottom, 0.0f));
	Obj_Panel.SetPos(MakeFloat3(left, (top + bottom) * 0.5f, EDITOR_DRAW_Z_RECT_PREVIEW));
	Obj_Panel.Draw();
	Obj_Panel.SetPos(MakeFloat3(right, (top + bottom) * 0.5f, EDITOR_DRAW_Z_RECT_PREVIEW));
	Obj_Panel.Draw();
}

void sceneEditor::SelectionDraw() {

	if (!m_isSelectionMode) {
		return;
	}

	//----------------------------------------
	//選択範囲の青い枠と、一部だけかかっているギミックの強調（M6-7）
	//----------------------------------------
	if (m_selectionRect.valid) {

		//選択範囲の移動のドラッグ中は、枠も移動先へ動かして見せる
		int offsetX = 0;
		int offsetY = 0;
		if (m_dragKind == EditorDragKind::MoveSelection) {
			offsetX = m_dragCurrentGridX - m_pressGridX;
			offsetY = m_dragCurrentGridY - m_pressGridY;
		}

		DrawGridRectFrame(m_selectionRect.x0 + offsetX, m_selectionRect.y0 + offsetY,
			m_selectionRect.x1 + offsetX, m_selectionRect.y1 + offsetY,
			SELECTION_FRAME_COLOR, SELECTION_FRAME_THICKNESS);

		//範囲に一部だけかかっている配置物は、別の色の枠で占有範囲を囲む（丸ごと動く・丸ごと消えることを示す）
		//【AL-2 敵基盤3a】全種類の配置物を入口で描く
		ForEachPlacedObjectList([&](const auto& list) {
			const std::vector<int> indices = CollectPlacedIndicesInRect(list, nowLayer, nowDepth,
				m_selectionRect.x0, m_selectionRect.y0, m_selectionRect.x1, m_selectionRect.y1);
			for (int index : indices) {
				const PlacementFootprint fp = GetFootprint(list[index]);
				const int gx1 = fp.gridX + fp.width - 1;
				const int gy1 = fp.gridY + fp.height - 1;

				const bool isFullyInside =
					m_selectionRect.Contains(fp.gridX, fp.gridY) && m_selectionRect.Contains(gx1, gy1);
				if (!isFullyInside) {
					DrawGridRectFrame(fp.gridX + offsetX, fp.gridY + offsetY, gx1 + offsetX, gy1 + offsetY,
						PARTIAL_GIMMICK_FRAME_COLOR, SELECTION_FRAME_THICKNESS);
				}
			}
		});

		//【第15週-M0】範囲に一部だけ掛かっているマーカーも、同じオレンジの枠で占有範囲を囲む（丸ごと動く・丸ごと消える。今のルールのまま）
		for (StageMarkerType type : CollectMarkersInRect(m_selectionRect.x0, m_selectionRect.y0, m_selectionRect.x1, m_selectionRect.y1)) {
			const MarkerGridRect footprint = CalcFootprintRect(type, *GetMarkerSlot(m_stageSettings, type));
			const bool isFullyInside =
				m_selectionRect.Contains(footprint.x0, footprint.y0) && m_selectionRect.Contains(footprint.x1, footprint.y1);
			if (!isFullyInside) {
				DrawGridRectFrame(footprint.x0 + offsetX, footprint.y0 + offsetY, footprint.x1 + offsetX, footprint.y1 + offsetY,
					PARTIAL_GIMMICK_FRAME_COLOR, SELECTION_FRAME_THICKNESS);
			}
		}
	}

	//----------------------------------------
	//範囲選択のドラッグ中：押したマスと今のマスを対角とする矩形を、薄い青の枠で見せる
	//----------------------------------------
	if (m_dragKind == EditorDragKind::SelectRect) {
		const GridRect pending = MakeNormalizedRect(m_pressGridX, m_pressGridY, m_dragCurrentGridX, m_dragCurrentGridY);
		DrawGridRectFrame(pending.x0, pending.y0, pending.x1, pending.y1, HOVER_FRAME_COLOR, SELECTION_FRAME_THICKNESS);
		return;
	}

	//----------------------------------------
	//マウスの下のマスの青い枠（配置のプレビューの代わり。M6-3）
	//----------------------------------------
	if (m_dragKind != EditorDragKind::None) {
		return; //ドラッグ中は出さない（移動中はMovePreviewDraw()が移動先を見せる）
	}
	if (ImGui::GetIO().WantCaptureMouse || isShowClearPanel || isShowGuideOverlay) {
		return;
	}
	GridSnapResult hover;
	if (TryGetGridUnderMouse(RootGameData::input.GetMousePos(), hover)) {
		DrawGridRectFrame(hover.gridX, hover.gridY, hover.gridX, hover.gridY, HOVER_FRAME_COLOR, 2.0f);
	}
}

void sceneEditor::MovePreviewDraw() {

	if (m_dragKind != EditorDragKind::MoveSingle && m_dragKind != EditorDragKind::MoveSelection) {
		return;
	}
	if (m_movePayload.IsEmpty()) {
		return;
	}

	const int dx = m_dragCurrentGridX - m_pressGridX;
	const int dy = m_dragCurrentGridY - m_pressGridY;

	//第11週-M7（仕様書5-3・7-5）：移動先を調べる（ExecuteMove()と同じ関数を使い、プレビューと実際の移動を食い違わせない）
	//毎フレーム呼ぶことになるが、画面に収まる程度の数のマスなら問題ない
	const MoveObstacles obstacles = CollectMoveObstacles(m_movePayload, dx, dy);

	//全体を赤で描くのは、ステージの外にはみ出すときだけ（第11週-M7：埋まっているだけなら赤にしない）
	//【第15週-M0】動かさないマーカーの占有範囲に掛かる時も赤（どちらの設定でも移動できないため）
	const bool canMove = !obstacles.hasOutOfStage && !obstacles.hasProtectedCell;

	//下から順に描く（エディタは深度テストを切っていて、前後は描く順で決まる）
	//1. 移動先で消える物のオレンジの枠（「移動：上書きしない」オフで、はみ出していないとき）
	//   ブロックはそのマス、ギミックは占有範囲を丸ごと囲む（既存のギミックの枠と同じ定数を使う）
	if (!m_moveNoOverwrite && canMove) {
		for (const GridCell& cell : obstacles.overwrittenBlocks) {
			DrawGridRectFrame(cell.x, cell.y, cell.x, cell.y, PARTIAL_GIMMICK_FRAME_COLOR, SELECTION_FRAME_THICKNESS);
		}
		//【AL-2 敵基盤3a】上書きで消える配置物（種類ごとの写しの一覧）の占有範囲を囲む
		PlacedObjectLists::ForEachIn(obstacles.overwrittenPlaced, [&](const auto& overwrittenList) {
			for (const auto& obj : overwrittenList) {
				const PlacementFootprint fp = GetFootprint(obj);
				DrawGridRectFrame(fp.gridX, fp.gridY, fp.gridX + fp.width - 1, fp.gridY + fp.height - 1,
					PARTIAL_GIMMICK_FRAME_COLOR, SELECTION_FRAME_THICKNESS);
			}
		});
	}

	//2. 着地点（1個移動のときだけ）。移動先のマス（ギミックは移動先の占有範囲）を白い枠で囲む
	//★本体を描く前に描く★（浮いた本体が枠の上に重なり、「ここに降りる」ように見せるため）
	//まとめて移動（MoveSelection）では描かない（SelectionDraw()の青い枠が移動先に付いてくるため）
	if (m_dragKind == EditorDragKind::MoveSingle) {
		for (const MoveBlockItem& block : m_movePayload.blocks) {
			DrawGridRectFrame(block.x + dx, block.y + dy, block.x + dx, block.y + dy,
				LANDING_FRAME_COLOR, m_tuning.moveLandingFrameThickness);
		}
		//【AL-2 敵基盤3a】動かす配置物（種類ごとの写しの一覧）の、移動先の占有範囲を囲む
		PlacedObjectLists::ForEachIn(m_movePayload.placed, [&](const auto& payloadList) {
			for (const auto& obj : payloadList) {
				const PlacementFootprint fp = GetFootprint(obj);
				DrawGridRectFrame(fp.gridX + dx, fp.gridY + dy,
					fp.gridX + dx + fp.width - 1, fp.gridY + dy + fp.height - 1,
					LANDING_FRAME_COLOR, m_tuning.moveLandingFrameThickness);
			}
		});
		//【第15週-M0】動かすマーカーの、移動先の占有範囲を囲む
		for (StageMarkerType type : m_movePayload.markers) {
			const std::optional<StageMarkerData>& marker = GetMarkerSlot(m_stageSettings, type);
			if (!marker.has_value()) {
				continue;
			}
			const MarkerGridRect footprint = CalcFootprintRect(type, *marker);
			DrawGridRectFrame(footprint.x0 + dx, footprint.y0 + dy, footprint.x1 + dx, footprint.y1 + dy,
				LANDING_FRAME_COLOR, m_tuning.moveLandingFrameThickness);
		}
	}

	//3. 浮かせた本体（常に描く）
	//第11週-M7（仕様書7-5）：本体を「浮いて」見せるための、上へずらす量（ワールド座標。マス1個の大きさ×割合）と拡大率
	//移動できない（赤）ときも、同じく浮かせる
	const float liftWorldY = GRID_CELL_SIZE * m_tuning.moveLiftOffsetRatio;
	const float liftScale = m_tuning.moveLiftScale;

	//ブロックの見た目（SRV・形）は、M2と同じ枠ごとのフレーム情報から引く（自分で形の計算を書き直さない）
	std::array<SlotFrameInfo, PALETTE_SLOT_ARRAY_SIZE> frameInfo;
	m_paletteTable.BuildFrameInfo(RootGameData::externalTextures, Obj_BuiltinBlock.GetTextureSRV(), Renderer::GetMissingTextureSRV(), frameInfo);

	//ブロック：形の描く矩形に、移動先の位置で描く
	for (const MoveBlockItem& block : m_movePayload.blocks) {

		const int destX = block.x + dx;
		const int destY = block.y + dy;

		//ステージの外へはみ出す分も、赤で「外に出ている」ことが分かるようそのまま描く（描画座標はGridToWorldで求められる）
		Vector2 cellCenter = gridSystem.GridToWorld(destX, destY);
		const SlotFrameInfo& info = frameInfo[block.value];

		//色だけを移動できるか（白の半透明）・できないか（赤の半透明）で変える
		Obj_PlacementPreview.SetColor(canMove ? MakeFloat4(1.0f, 1.0f, 1.0f, 0.5f) : MakeFloat4(1.0f, 0.0f, 0.0f, 0.5f));

		//形の描く矩形を求めてから（M2と同じ共通処理）、位置を上へずらし、大きさに拡大率を掛けて設定し直す
		//（ApplyBlockShapeToObject()自体は書き換えない。インゲーム・エディタ表示と形の計算を食い違わせないため）
		ApplyBlockShapeToObject(Obj_PlacementPreview, cellCenter, info.shape, EDITOR_DRAW_Z_PLACEMENT_PREVIEW);
		const Vector3 shapedPos = Obj_PlacementPreview.GetPos();
		const Vector3 shapedSize = Obj_PlacementPreview.GetSize();
		Obj_PlacementPreview.SetPos(MakeFloat3(shapedPos.x, shapedPos.y + liftWorldY, shapedPos.z)); //ワールド座標は上が＋
		Obj_PlacementPreview.SetSize(MakeFloat3(shapedSize.x * liftScale, shapedSize.y * liftScale, shapedSize.z));

		if (canMove) {
			Obj_PlacementPreview.DrawWithTexture(info.srv);
		}
		else {
			Obj_PlacementPreview.Draw(); //画像は貼らず、色だけの板で赤く見せる
		}
	}

	//配置物：種類の色で占有範囲を、移動先の位置で描く（第11週-M7：浮かせる量と拡大率も渡す）
	//【AL-2 敵基盤3a】種類ごとの色は PlacedPreviewColor()（関数オーバーロード）で決める
	PlacedObjectLists::ForEachIn(m_movePayload.placed, [&](const auto& payloadList) {
		for (const auto& obj : payloadList) {
			const Vector4 color = canMove
				? PlacedPreviewColor(obj, 0.5f)
				: MakeFloat4(1.0f, 0.0f, 0.0f, 0.5f);
			const PlacementFootprint fp = GetFootprint(obj);
			DrawGimmickFootprintPreview(fp.gridX + dx, fp.gridY + dy, fp.width, fp.height, color, liftWorldY, liftScale);
		}
	});

	//【第15週-M0】マーカー：エディタの表示と同じ形（占有範囲の枠＋働く範囲）を、移動先の位置で浮かせて描く（動かせなければ赤）
	for (StageMarkerType type : m_movePayload.markers) {
		const std::optional<StageMarkerData>& marker = GetMarkerSlot(m_stageSettings, type);
		if (!marker.has_value()) {
			continue;
		}
		DrawMarkerShape(type, marker->gridX + dx, marker->gridY + dy, 0.7f, !canMove, liftWorldY, liftScale);
	}

	//4. 邪魔しているマスの赤の半透明（「移動：上書きしない」オンで、はみ出していないとき）
	//   邪魔しているマスだけを赤く塗り、他の部分は通常の半透明のまま（どこが邪魔なのかを見せる）
	//★本体を描いた「後」に重ねる★（先に描くと本体に隠れる）
	//赤く塗るのは移動先の地面のマス（浮かせない）。Obj_PlacementPreviewは使い回しなので、色・位置・大きさを毎回設定する
	if (m_moveNoOverwrite && canMove) {
		for (const GridCell& cell : obstacles.blockedCells) {
			const Vector2 cellCenter = gridSystem.GridToWorld(cell.x, cell.y);
			Obj_PlacementPreview.SetColor(MakeFloat4(1.0f, 0.0f, 0.0f, 0.5f));
			Obj_PlacementPreview.SetPos(MakeFloat3(cellCenter.x, cellCenter.y, EDITOR_DRAW_Z_PLACEMENT_PREVIEW));
			Obj_PlacementPreview.SetSize(MakeFloat3(GRID_CELL_SIZE, GRID_CELL_SIZE, 0.0f));
			Obj_PlacementPreview.Draw();
		}
	}
}

//第11週-M7（仕様書7-5）：移動中、動かしている物の元の位置に半透明の黒い板を重ねて暗くする
void sceneEditor::MoveOriginDimDraw() {

	//移動中（1個移動・まとめて移動）で、中身が空でないときだけ描く
	if (m_dragKind != EditorDragKind::MoveSingle && m_dragKind != EditorDragKind::MoveSelection) {
		return;
	}
	if (m_movePayload.IsEmpty()) {
		return;
	}

	//黒・半透明（濃さは調整値から読む）
	const Vector4 dimColor = MakeFloat4(0.0f, 0.0f, 0.0f, m_tuning.moveOriginDimAlpha);

	//ブロック：中身の各マスの元の位置に、1マス分の板を描く
	//★Obj_PlacementPreviewは使い回しのオブジェクトで、前に描いたときの色・位置・大きさが残っているため、描くたびにすべて設定する★
	for (const MoveBlockItem& block : m_movePayload.blocks) {
		const Vector2 cellCenter = gridSystem.GridToWorld(block.x, block.y);
		Obj_PlacementPreview.SetColor(dimColor);
		Obj_PlacementPreview.SetPos(MakeFloat3(cellCenter.x, cellCenter.y, EDITOR_DRAW_Z_PLACEMENT_PREVIEW));
		Obj_PlacementPreview.SetSize(MakeFloat3(GRID_CELL_SIZE, GRID_CELL_SIZE, 0.0f));
		Obj_PlacementPreview.Draw();
	}

	//配置物：中身の各配置物の元の占有範囲に、黒・半透明を描く（浮かせない・拡大しない＝既定値のまま）
	//【AL-2 敵基盤3a】種類ごとの写しの一覧を入口で描く
	PlacedObjectLists::ForEachIn(m_movePayload.placed, [&](const auto& payloadList) {
		for (const auto& obj : payloadList) {
			const PlacementFootprint fp = GetFootprint(obj);
			DrawGimmickFootprintPreview(fp.gridX, fp.gridY, fp.width, fp.height, dimColor);
		}
	});

	//【第15週-M0】マーカー：元の占有範囲に、黒・半透明を描く
	for (StageMarkerType type : m_movePayload.markers) {
		const std::optional<StageMarkerData>& marker = GetMarkerSlot(m_stageSettings, type);
		if (!marker.has_value()) {
			continue;
		}
		const MarkerGridRect footprint = CalcFootprintRect(type, *marker);
		DrawGimmickFootprintPreview(footprint.x0, footprint.y0, footprint.x1 - footprint.x0 + 1, footprint.y1 - footprint.y0 + 1, dimColor);
	}
}

//第11週-M7（仕様書6-3）：M6のSelectionModeLabelDraw()を、状態をまとめて出す関数に広げた
void sceneEditor::EditorStatusLabelDraw() const {

	//UIエリアを表示しているときは、上のエリアの1段目（PaletteUIDraw）・左上のパネルに出ているのでここでは出さない
	//第12週-M1（仕様書11章）：ガイド表示中も出さない（ガイドの上に重なって出てしまうため）
	//★早期リターンは必ずImGui::Begin()より前★
	//（旧：「出す行が1つも無ければ開かない」判定は、今のスロットの行を常に出すようになったので削除した）
	if (isShowUIArea || isShowGuideOverlay) {
		return;
	}

	//画面左上に、小さなウィンドウ（固定の一意な名前・タイトルバーなし）で出す（位置・名前・フラグはM6のまま）
	//AlwaysAutoResizeが付いているので、行が増えると自動で縦に伸びる
	ImGui::SetNextWindowPos(ImVec2(10.0f, 10.0f), ImGuiCond_Always);
	ImGui::Begin("SelectionModeLabel", nullptr,
		ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize
		| ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_AlwaysAutoResize);

	//第12週-M1：1行目は常に今のスロット（無名namespaceの関数はメンバを触らないので、const関数からも呼べる）
	ImGui::TextColored(CURRENT_SLOT_TEXT_COLOR, "今：%s", GetEditSlotDisplayName(nowLayer, nowDepth).c_str()); //目立つよう色付きで出す

	//有効なものだけを1行ずつ並べる
	if (m_isSelectionMode) {
		ImGui::TextColored(ImVec4(0.3f, 0.8f, 1.0f, 1.0f), "モード：選択（V で解除）");
	}
	if (m_fillEmptyOnly) {
		ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.4f, 1.0f), "範囲塗り：空きマスだけ");
	}
	if (m_moveNoOverwrite) {
		ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.4f, 1.0f), "移動：上書きしない");
	}

	ImGui::End();
}

//========================================
//第11週-M7：上書き配置・長押しの1個移動
//========================================

void sceneEditor::UpdatePressPending() {

	//判定待ちでなければ何もしない
	if (m_dragKind != EditorDragKind::PressPending) {
		return;
	}

	//1. 左ボタンが押されておらず、離した瞬間でもない（ウィンドウの外で離した）なら取り消す（既存の強制解除と同じ保険）
	if (!RootGameData::input.GetMousePress(MOUSE_LEFT) && !RootGameData::input.GetMouseRelease(MOUSE_LEFT)) {
		CancelAllDrags();
		return;
	}

	//2. 右クリックで取り消す。同じフレームの削除・範囲削除が動かないよう、右クリックを使い切ったことにする
	if (RootGameData::input.GetMouseTrigger(MOUSE_RIGHT)) {
		CancelAllDrags();
		m_consumedRightClickThisFrame = true;
		return;
	}

	//3. 判定待ちの間はカメラを止める（WASD・矢印・中ボタンドラッグ・エッジスクロールのすべて。仕様書9章）
	//（FrameUpdate()で毎フレームSetScroll(true)を渡した後にここで上書きする。cls_Camera自体は変更しない）
	RootGameData::camera.SetScroll(false);

	//4. マウスの下のマスが取れない、または押したマスと違うなら取り消す（UIエリア・ステージ外に出た場合を含む）
	//★ImGui::GetIO().WantCaptureMouseは使わない★
	//（グリッドで押し始めたドラッグの間は、カーソルがImGuiのウィンドウに乗ってもWantCaptureMouseが真にならないため。
	//　UIエリアに出たことは、TryGetGridUnderMouse()の失敗で分かる）
	GridSnapResult currentResult;
	if (!TryGetGridUnderMouse(RootGameData::input.GetMousePos(), currentResult) ||
		currentResult.gridX != m_pressGridX || currentResult.gridY != m_pressGridY) {
		CancelAllDrags();
		return;
	}

	//5. 経過時間（秒）を計算する（円のゲージ（Draw側）はこの値を読むだけ）
	//C++20の補足（厳密にはC++11から）：時刻どうしの引き算は「期間（duration）」になる。
	//std::chrono::duration<float>に変換すると「秒をfloatで表した期間」になり、.count()でその数値を取り出せる
	const auto elapsed = std::chrono::steady_clock::now() - m_pressStartTime;
	m_pressElapsedSeconds = std::chrono::duration<float>(elapsed).count();

	//6. 押したマスの上で、左ボタンを離した瞬間：上書きを実行し、状態を戻して終わる
	//★7より先に判定する★（離した瞬間としきい値到達が同じフレームなら、上書きを優先する。仕様書4-2）
	if (RootGameData::input.GetMouseRelease(MOUSE_LEFT)) {
		ExecuteOverwriteAt(m_pressGridX, m_pressGridY);
		CancelAllDrags(); //種類をNoneにし、経過時間を0に戻す
		return;
	}

	//7. しきい値まで押し続けた：長押しの成立。押したマスの中身を集め、既存の1個移動（MoveSingle）へ移る
	//（以降は既存のUpdateMoveSingleDrag()がそのまま処理する。同じフレームのうちにそちらも呼ばれる）
	if (m_pressElapsedSeconds >= m_tuning.pressHoldSeconds) {

		m_movePayload = CollectPayloadAtCell(m_pressGridX, m_pressGridY);
		if (m_movePayload.IsEmpty()) {
			CancelAllDrags(); //データの食い違いの保険（通常は起きない）
			return;
		}

		m_dragKind = EditorDragKind::MoveSingle;

		//長押しが成立した時点から、エッジスクロールを有効にする（既存の範囲ドラッグと同じ呼び方。仕様書9章）
		RootGameData::camera.SetEdgeScroll(true);

		ConsoleLogger::LogF("[UpdatePressPending] 長押しが成立しました。1個移動を始めます。(gridX={}, gridY={})", m_pressGridX, m_pressGridY);
	}
}

void sceneEditor::ExecuteOverwriteAt(int gridX, int gridY) {

	//選択中のカテゴリで、ブロック・ギミック・敵のどれの上書きかに分ける（仕様書5-1）
	//【AL-2 敵基盤3b】「ギミックでなければブロック」だった所に、敵の分岐を足した
	if (m_selectedCategory == Category_Gimmick) {
		ExecuteOverwriteWithGimmick(gridX, gridY);
	}
	else if (m_selectedCategory == Category_Enemy) {
		ExecuteOverwriteWithEnemy(gridX, gridY);
	}
	//【第15週-M0】マーカー：押したマスを足元にして置く（★ここで分けないと、下のブロックの上書きに落ちてしまう★）
	else if (m_selectedCategory == Category_Marker) {
		ExecuteOverwriteWithMarker(gridX, gridY);
	}
	else {
		ExecuteOverwriteWithBlock(gridX, gridY);
	}
}

void sceneEditor::ExecuteOverwriteWithMarker(int gridX, int gridY) {

	//押したマスを足元にして置く（占有範囲のブロック・敵・ギミックは消え、同じ種類の古いマーカーは移る）
	//同じ場所・同じスロットに置き直しただけなら、設定が変わらないので履歴は積まれない（RecordStageSettingsChange()）
	EditorEdit edit;
	if (!PlaceMarker(edit, m_selectedMarkerType, gridX, gridY)) {
		ConsoleLogger::LogF("[ExecuteOverwriteWithMarker] {}を置けません：占有範囲がステージからはみ出すか、相手のマーカーと重なります",
			GetMarkerDisplayName(m_selectedMarkerType));
		return;
	}
	CommitEdit(edit);

	ConsoleLogger::LogF("[ExecuteOverwriteWithMarker] {}を置きました。(足元=({}, {}))", GetMarkerDisplayName(m_selectedMarkerType), gridX, gridY);
}

void sceneEditor::DrawReflectArrow2D(const StageGimmickData& gimmick, Vector2 centerPixel, float boxShortSidePixel) {

	//板3枚の位置・大きさ・角度を求める（向きが(0,0)なら描かない）
	std::array<ReflectArrowPart, 3> parts;
	if (!BuildReflectArrowParts(centerPixel, gimmick.params.reflectDirection, boxShortSidePixel, GRID_CELL_SIZE, parts)) {
		return;
	}

	//ギミックの板を使い回して、白い細長い板を3枚描く
	//★描き終えたら角度を0に戻す★（Obj_GimmickPanel はギミック・敵の板の描画でも使い回しているため）
	Obj_GimmickPanel.SetColor(MakeFloat4(1.0f, 1.0f, 1.0f, 1.0f));
	for (const ReflectArrowPart& part : parts) {
		Obj_GimmickPanel.SetPos(MakeFloat3(part.center.x, part.center.y, 0.5f));
		Obj_GimmickPanel.SetSize(MakeFloat3(part.size.x, part.size.y, 0.0f));
		Obj_GimmickPanel.SetAngle(part.angleDegrees);
		Obj_GimmickPanel.Draw();
	}
	Obj_GimmickPanel.SetAngle(0.0f);
}

void sceneEditor::ExecuteOverwriteWithEnemy(int gridX, int gridY) {

	//1. 「完全に同じ」判定：押したマスにちょうど同じ種類の敵がいるなら何もしない（履歴も積まない）
	//★PlaceSingleEnemy()より前に判定する★（「消して作り直す」ので、同じ物でも履歴が積まれてしまうため。ギミックと同じ理由）
	const int existingIndex = FindPlacedIndexAt(vecEN_StageEnemyList, nowLayer, nowDepth, gridX, gridY);
	if (existingIndex != -1 && vecEN_StageEnemyList[existingIndex].typeID == m_selectedEnemyType) {
		ConsoleLogger::LogF("[ExecuteOverwriteWithEnemy] 同じ種類の敵のため、何もしませんでした。(gridX={}, gridY={})", gridX, gridY);
		return;
	}

	//2. 押したマスに置き（ブロック・ギミック・別の種類の敵は丸ごと消える）、確定する
	EditorEdit edit;
	if (!PlaceSingleEnemy(edit, gridX, gridY)) {
		ConsoleLogger::LogF("[ExecuteOverwriteWithEnemy] 敵の上書き失敗：ステージ範囲外か、スタート・ゴールの占有範囲です");
		return;
	}
	CommitEdit(edit);

	ConsoleLogger::LogF("[ExecuteOverwriteWithEnemy] 敵で上書きしました。(gridX={}, gridY={}, 種類={})",
		gridX, gridY, GetEnemyTypeDefinition(m_selectedEnemyType).displayName);
}

void sceneEditor::ExecuteOverwriteWithBlock(int gridX, int gridY) {

	//0.【第15週-M0】マーカーの占有範囲には置けない（マーカーは上書きされない。プレビューは赤になっている）
	if (IsProtectedCell(gridX, gridY, nowLayer, nowDepth)) {
		ConsoleLogger::LogF("[ExecuteOverwriteWithBlock] スタート・ゴールの占有範囲には置けません。(gridX={}, gridY={})", gridX, gridY);
		return;
	}

	//1. アクティブ画像の枠を得る。119種類使い切っていたら、既存の配置と同じトーストで止める（仕様書5-2）
	const int slotIndex = ResolveActiveSlotForPlacement();
	if (slotIndex == -1) {
		ToastNotification::ShowFailure("このステージで使える画像は119種類までです");
		return;
	}

	//2. 押したマスの値を読む
	const size_t vecID = get_vectorIndex(nowLayer, nowDepth, gridX, gridY);
	const int oldValue = vecBD_BlockDataList[vecID];

	EditorEdit edit;

	//3. 配置物のマス（0でもブロックでもない値。原点でも占有マス（-1）でも）なら、そのインスタンスを丸ごと消す
	//【AL-2 敵基盤3a】全種類の一覧から探して取り除く
	if (oldValue != 0 && !IsBlockCell(oldValue)) {
		if (!RemovePlacedAt(edit, nowLayer, nowDepth, gridX, gridY)) {
			return; //データの食い違いの保険（通常は起きない）
		}
	}

	//4. 押したマスにブロックの枠番号を書く
	//（同じ画像なら、WriteCell()が「同じ値なら何もしない」ので差分が出ず、5のCommitEdit()も履歴を積まない。専用の判定は要らない）
	//（3→4の順で、同じマスに「ギミック→0」「0→ブロック」の2つの差分が積まれる。Undoは逆順・Redoは正順に戻すので正しく戻る）
	WriteCell(edit, vecID, slotIndex);

	//5. 確定する（1回の上書きは、Undo1回で丸ごと戻る）
	const bool hasChange = !edit.diffs.empty();
	CommitEdit(edit);

	if (hasChange) {
		ConsoleLogger::LogF("[ExecuteOverwriteWithBlock] ブロックで上書きしました。(gridX={}, gridY={}, 枠={})", gridX, gridY, slotIndex);
	}
	else {
		ConsoleLogger::LogF("[ExecuteOverwriteWithBlock] 同じ画像のため、何もしませんでした。(gridX={}, gridY={})", gridX, gridY);
	}
}

void sceneEditor::ExecuteOverwriteWithGimmick(int gridX, int gridY) {

	//1. 置く大きさを求める（SetObject()と同じ：大きさを変えられる種別なら設定値、そうでなければ1×1）
	const GimmickDefinition& def = GetGimmickDefinitionTable().Table[m_selectedGimmickType];
	const int placeWidth = def.allowSizeEdit ? m_pendingWidthInCells : 1;
	const int placeHeight = def.allowSizeEdit ? m_pendingHeightInCells : 1;

	//2. ステージの外にはみ出すなら、ログを出して終わる（PlaceSingleGimmick()と同じ条件）
	if (gridX + placeWidth > EditorSize_WIDTH || gridY + placeHeight > EditorSize_HEIGHT) {
		ConsoleLogger::LogF("[ExecuteOverwriteWithGimmick] ギミックの上書き失敗：ステージ範囲外にはみ出します");
		return;
	}

	//【第15週-M0】占有範囲がマーカーの占有範囲に一部でも掛かるなら置けない（PlaceSingleGimmick()と同じ条件）
	if (IsAnyCellProtectedInRect(gridX, gridY, gridX + placeWidth - 1, gridY + placeHeight - 1)) {
		ConsoleLogger::LogF("[ExecuteOverwriteWithGimmick] ギミックの上書き失敗：スタート・ゴールの占有範囲に掛かります");
		return;
	}

	//3. 「完全に同じ」判定：占有範囲に重なるギミックがちょうど1つで、原点・レイヤー・depth・種別・パラメータがすべて一致するなら何もしない
	//★必ず4（PlaceSingleGimmick()）より前に判定する★
	//（PlaceSingleGimmick()は「消して作り直す」ので、同じ物でも「消した」「足した」の記録が残り、履歴が積まれてしまうため）
	//【AL-2 敵基盤3a】「ちょうど1つ」は全種類の配置物で数える（ギミック以外の物が重なっていれば、同じではない）
	size_t overlappingPlacedCount = 0;
	ForEachPlacedObjectList([&](const auto& list) {
		overlappingPlacedCount += CollectPlacedIndicesInRect(list, nowLayer, nowDepth,
			gridX, gridY, gridX + placeWidth - 1, gridY + placeHeight - 1).size();
	});
	const std::vector<int> overlapping = CollectPlacedIndicesInRect(vecGM_StageGimmickList, nowLayer, nowDepth,
		gridX, gridY, gridX + placeWidth - 1, gridY + placeHeight - 1);
	if (overlappingPlacedCount == 1 && overlapping.size() == 1) {

		const StageGimmickData& existing = vecGM_StageGimmickList[overlapping[0]];

		//これから置くギミックの「位置の組」（IsSamePlacedKey()で比べる、レイヤー・depth・原点）
		StageGimmickData candidate;
		candidate.gridX = gridX;
		candidate.gridY = gridY;
		candidate.layerID = nowLayer;
		candidate.depthID = nowDepth;

		//比べるパラメータは、PlaceSingleGimmick()の中と同じく、設定中のパラメータに大きさを上書きしたもの
		GimmickParams candidateParams = m_pendingGimmickParams;
		candidateParams.widthInCells = placeWidth;
		candidateParams.heightInCells = placeHeight;

		//C++20の補足：existing.params == candidateParams は、GimmickData.hで「= default」にした比較演算子を使う（全メンバを比べる）
		if (IsSamePlacedKey(existing, candidate) &&
			existing.gimmickType == m_selectedGimmickType &&
			existing.params == candidateParams) {
			ConsoleLogger::LogF("[ExecuteOverwriteWithGimmick] 完全に同じギミックのため、何もしませんでした。(gridX={}, gridY={})", gridX, gridY);
			return;
		}
	}

	//4. 押したマスを原点として置き（占有範囲のブロックを消し、重なるギミックを丸ごと消す）、確定する
	//（押したマスを原点にするため、大きなギミックの原点以外を押した場合は位置がずれる＝仕様）
	EditorEdit edit;
	if (!PlaceSingleGimmick(edit, gridX, gridY, placeWidth, placeHeight)) {
		return; //2で弾いているので通常は来ない（保険）
	}
	CommitEdit(edit);

	ConsoleLogger::LogF("[ExecuteOverwriteWithGimmick] ギミックで上書きしました。(gridX={}, gridY={}, type={})",
		gridX, gridY, static_cast<int>(m_selectedGimmickType));
}

void sceneEditor::PressGaugeDraw() const {

	//1. 判定待ちでなければ何もしない
	if (m_dragKind != EditorDragKind::PressPending) {
		return;
	}

	//値はすべて調整値（m_tuning）から読む。経過時間はFrameUpdate()が計算した値を読むだけ（Draw()の中で時刻を測らない）
	const float holdSeconds = m_tuning.pressHoldSeconds;
	const float elapsed = m_pressElapsedSeconds;
	if (holdSeconds <= 0.0f) {
		return; //0で割らないための保険（スライダーの範囲では起きない）
	}

	//2. 進み具合 ＝ 経過時間 ÷ しきい値（0〜1に収める）
	const float progress = std::clamp(elapsed / holdSeconds, 0.0f, 1.0f);

	//3. 経過時間が「しきい値 × 出始める割合」未満なら、まだ出さない（普通のクリックでは円を見せない）
	const float appearSeconds = holdSeconds * m_tuning.pressGaugeAppearRatio;
	if (elapsed < appearSeconds) {
		return;
	}

	//4. 濃さ ＝（経過時間 − 出始める時間）÷ フェードイン時間（0〜1に収める。フェードイン時間が0なら最初から濃さ1）
	const float fadeSeconds = m_tuning.pressGaugeFadeSeconds;
	const float alpha = (fadeSeconds > 0.0f) ? std::clamp((elapsed - appearSeconds) / fadeSeconds, 0.0f, 1.0f) : 1.0f;

	//5. 描画リストを取る（前面の描画リスト＝どのImGuiウィンドウよりも手前に描かれる）
	ImDrawList* drawList = ImGui::GetForegroundDrawList();

	//6. 中心はマウスの位置
	const ImVec2 center = ImGui::GetIO().MousePos;
	const float radius = m_tuning.pressGaugeRadius;
	const float thickness = m_tuning.pressGaugeThickness;

	//色は IM_COL32(赤, 緑, 青, 不透明度)。不透明度に4の濃さを掛けてフェードインさせる
	const ImU32 baseColor = IM_COL32(255, 255, 255, static_cast<int>(70.0f * alpha));  //下地：薄い白
	const ImU32 arcColor = IM_COL32(255, 255, 255, static_cast<int>(235.0f * alpha));  //円弧：白
	const ImU32 outlineColor = IM_COL32(0, 0, 0, static_cast<int>(200.0f * alpha));    //縁取り：黒（白い物の上でも円が見えるようにする）

	//縁取りの太さ：白い線の両側に outline ずつはみ出すよう、白い線より 2×outline だけ太い黒い線を先に描く
	//（あとから白い線を同じ中心に重ねると、両側に黒い縁だけが残って見える）
	const float outline = m_tuning.pressGaugeOutlineThickness;
	const float outlinedThickness = thickness + outline * 2.0f;

	//7. 下地として、薄い色で円を1周描く（第3引数の0は「分割数を自動で決める」の意味）
	//下地にも黒い縁を付ける（まだ埋まっていない部分の輪郭も、白い物の上で見えるようにする）
	if (outline > 0.0f) {
		drawList->AddCircle(center, radius, outlineColor, 0, outlinedThickness);
	}
	drawList->AddCircle(center, radius, baseColor, 0, thickness);

	//8. 進み具合の分だけ円弧を描く（真上から時計回り）
	//角度はラジアン。画面の座標はYが下向きなので、−π/2が真上になり、角度を増やすと時計回りに進む
	//C++20の機能：std::numbers::pi_v<float> は、<numbers>に入った円周率の定数（float版）。自前で3.14159…と書かなくてよい
	constexpr float PI = std::numbers::pi_v<float>;
	const float startAngle = -PI * 0.5f;
	const float endAngle = startAngle + 2.0f * PI * progress;

	//★PathStroke()を呼ぶと、PathArcTo()で積んだ点は消える★ので、黒い縁取り用と白い本体用で2回PathArcTo()する
	//このプロジェクトのImGui（1.92.8）では、PathStroke(色, 太さ, フラグ)の順（古い版は色・フラグ・太さの順だったので注意）
	if (outline > 0.0f) {
		drawList->PathArcTo(center, radius, startAngle, endAngle);
		drawList->PathStroke(outlineColor, outlinedThickness); //先に黒い太い線
	}
	drawList->PathArcTo(center, radius, startAngle, endAngle);
	drawList->PathStroke(arcColor, thickness); //その上に白い線
}

void sceneEditor::PaletteUIDraw() {

	//UIエリア非表示（Hキー）のときは、パレットUIも描画しない
	//UIAreaDraw() / UIDraw() には同じガードが入っているが、
	//ImGuiで描画しているこの関数にだけ入れ忘れていた
	if (!isShowUIArea)
		return;

	//【ステージエディタの道具箱】上の帯：このステージの画像だけ
	//（カテゴリ・種別・数値・置き方のチェック・選択モードの表示は、道具箱の「置く」タブ・左上のスロットの窓へ移した）

	//★窓を開く前に文字の大きさを 24px にする★（旧：SetWindowFontScale(1.25f)。半端な倍率はドットが崩れるのでやめた）
	ToolUi::FontScope font(UI_FONT_SIZE_NORMAL);

	//UI_AREA_TOP_PALETTEと同じ範囲に固定表示する
	ImGui::SetNextWindowPos(ImVec2(0.0f, 0.0f), ImGuiCond_Always);
	ImGui::SetNextWindowSize(ImVec2(static_cast<float>(SCREEN_WIDTH), static_cast<float>(UIArea_TopHeight)), ImGuiCond_Always);

	//移動・リサイズ・タイトルバー・折りたたみを禁止した、常時表示の固定パネルにする
	ImGuiWindowFlags flags = ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize
		| ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse;

	ImGui::Begin("PlacementPalette", nullptr, flags);

	//上のパレット（このステージで使っている画像。第11週-M2ステップ7）
	{
		StagePaletteStripContext stripCtx = BuildStagePaletteStripContext();
		PaletteDrawResult stripResult = m_assetPalette.DrawStagePaletteStrip(stripCtx);
		if (stripResult.wantsSwitchToBlockCategory) {
			m_selectedCategory = Category_Block;
		}
		//第11週-M4：右クリックが有効なら、設定ウィンドウを開く（道具箱の「画像」タブと共通の処理）
		OpenSettingsWindowIfRightClicked(stripResult);
	}

	ImGui::End();
}

//========================================
//【ステージエディタの道具箱】右の列の道具箱
//========================================

//道具箱の窓とタブ
//★位置・大きさは毎フレーム固定。幅は UIArea_RightWidth（クリックしても置かれない右の範囲と同じ定数：ピラー③）★
void sceneEditor::ToolboxDraw() {

	//UIエリア非表示（Hキー）のときは出さない（上の帯と同じ扱い。★早期リターンは Begin より前だけ★）
	if (!isShowUIArea) {
		return;
	}

	//★窓を開く前に文字の大きさを 24px にする★（関数を抜ける時に自動で元に戻る）
	ToolUi::FontScope font(UI_FONT_SIZE_NORMAL);

	//右の列：上の帯の下端〜保存ボタンの上（EDITOR_TOOLBOX_BOTTOM）
	const float left = static_cast<float>(SCREEN_WIDTH - UIArea_RightWidth);
	const float top = static_cast<float>(UIArea_TopHeight);
	ImGui::SetNextWindowPos(ImVec2(left, top), ImGuiCond_Always);
	ImGui::SetNextWindowSize(ImVec2(static_cast<float>(UIArea_RightWidth), static_cast<float>(EDITOR_TOOLBOX_BOTTOM) - top), ImGuiCond_Always);

	//動かせない・大きさを変えられない・題名の帯なし・たためない（たためないので Begin の戻り値は見ず、いつも End を呼ぶ）
	ImGui::Begin("道具箱###EditorToolbox", nullptr,
		ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse);

	//タブの名前と中身の関数（並びは ToolboxTab の並びと同じ）
	//メンバ関数の場所（ポインタ）は「&クラス名::関数名」で取り、(this->*関数)() で呼ぶ
	struct TabDef { ToolboxTab tab; const char* name; void (sceneEditor::*draw)(); };
	const TabDef tabs[] = {
		{ ToolboxTab::Place, "置く",     &sceneEditor::ToolboxPlaceTab },
		{ ToolboxTab::Image, "画像",     &sceneEditor::ToolboxImageTab },
		{ ToolboxTab::Stage, "ステージ", &sceneEditor::ToolboxStageTab },
		{ ToolboxTab::Talk,  "会話",     &sceneEditor::ToolboxTalkTab },
		{ ToolboxTab::Help,  "操作",     &sceneEditor::ToolboxHelpTab },
	};

	if (ImGui::BeginTabBar("##ToolboxTabs")) {
		for (const TabDef& def : tabs) {
			//開きたいタブの要求がある時だけ、そのタブに「選ぶ」の印を付ける（★毎フレーム付けると、ほかのタブへ移れなくなる★）
			const ImGuiTabItemFlags tabFlags = (m_requestedToolboxTab == def.tab) ? ImGuiTabItemFlags_SetSelected : ImGuiTabItemFlags_None;
			//開いているタブだけ true（その時だけ中身を描き、EndTabItem を呼ぶ）
			if (ImGui::BeginTabItem(def.name, nullptr, tabFlags)) {
				m_toolboxTab = def.tab; //★今のタブは、描いた時に開いていたタブから覚える（クリックでも切り替わるため）★
				(this->*def.draw)();
				ImGui::EndTabItem();
			}
		}
		//要求は1回使ったら空にする
		m_requestedToolboxTab.reset();
		ImGui::EndTabBar();
	}

	ImGui::End();
}

//「置く」タブ：カテゴリ・種類・数値・置き方（旧：上の帯の1段目）
//★値は今まで通り m_pending… に直接書く（配置前の一時的な値。UIの状態の切替なので、既存と同じ扱い）★
void sceneEditor::ToolboxPlaceTab() {

	//ここでできること（U5）
	ToolUi::TabLead("置く物を選んで、グリッドをクリックして置く",
		"左クリック：置く／右クリック：消す／左ドラッグ：範囲に塗る。V で選択モードにすると、選んで動かせる。");

	//--- カテゴリ ---
	//【AL-2 敵基盤3b】「敵」を足して3つにした
	//【第15週-M0】「スタート・ゴール」を足して4つにした
	//★コンボの番号（0,1,2,3）と PlaceableCategory の値（Block=0, Enemy=1, Gimmick=2, Marker=3）は並びが違うので、表で対応させる★
	//★2つの配列は同じ順に並べる（ずれると別のカテゴリが選ばれる）★
	const char* categoryNames[] = { "ブロック", "ギミック", "敵", "スタート・ゴール" };
	const PlaceableCategory comboCategories[] = { Category_Block, Category_Gimmick, Category_Enemy, Category_Marker };
	constexpr int CATEGORY_COMBO_COUNT = 4;

	//今のカテゴリが、コンボの何番目かを探す（見つからなければブロック＝0番）
	int categoryIndex = 0;
	for (int i = 0; i < CATEGORY_COMBO_COUNT; ++i) {
		if (comboCategories[i] == m_selectedCategory) {
			categoryIndex = i;
		}
	}

	//左に名前・右に入力欄（ラベルは ## で隠す）
	ToolUi::RowLabel("カテゴリ");
	if (ImGui::Combo("##category", &categoryIndex, categoryNames, CATEGORY_COMBO_COUNT)) {
		m_selectedCategory = comboCategories[categoryIndex];

		//カテゴリを切り替えた瞬間、palletIDをそのカテゴリの先頭候補に合わせておく
		if (m_selectedCategory == Category_Block) {
			palletID = 1;
		}
		else if (m_selectedCategory == Category_Enemy) {
			//【AL-2 敵基盤3b】敵の枠番号は種類を問わず124。選んでいる種類は戻さない（エディタに入るたびにも戻さない）
			palletID = ENEMY_PALETTE_VALUE;
		}
		else if (m_selectedCategory == Category_Marker) {
			//【第15週-M0】マーカー：選んでいる種類（スタート／ゴール）は戻さない。マスには書かないので palletID は使わない
		}
		else if (m_selectedCategory == Category_Gimmick) {
			m_selectedGimmickType = Gimmick_Destructible;
			palletID = 120 + (m_selectedGimmickType - 1); //Gimmick_Destructible→120番

			//種別のデフォルト値一式を、配置前パラメータの一時変数へコピーしておく
			const GimmickDefinition& def = GetGimmickDefinitionTable().Table[m_selectedGimmickType];
			m_pendingGimmickParams = def.defaultParams;
			m_pendingWidthInCells = def.defaultWidthInCells;
			m_pendingHeightInCells = def.defaultHeightInCells;
		}
	}

	if (m_selectedCategory == Category_Block) {
		//第11週-M2：配置する画像は、道具箱の「画像」タブ・上の帯で選ぶ
		ImGui::TextWrapped("画像は「画像」タブか、上の帯から選ぶ");
	}
	else if (m_selectedCategory == Category_Gimmick) {
		//--- 種類 ---
		const char* gimmickNames[] = { "破壊可能型", "常時ダメージ型", "反射壁", "動く床" };
		int gimmickIndex = m_selectedGimmickType - 1; //Gimmick_Destructible(1)を0番目に合わせる

		ToolUi::RowLabel("種類");
		if (ImGui::Combo("##gimmickType", &gimmickIndex, gimmickNames, 4)) {
			m_selectedGimmickType = static_cast<GimmickType>(gimmickIndex + 1); //0始まりを元のenum値に戻す
			palletID = 120 + (m_selectedGimmickType - 1);

			const GimmickDefinition& def = GetGimmickDefinitionTable().Table[m_selectedGimmickType];
			m_pendingGimmickParams = def.defaultParams;
			m_pendingWidthInCells = def.defaultWidthInCells;
			m_pendingHeightInCells = def.defaultHeightInCells;
		}

		//--- 数値（種別ごとに出し分け。1行1項目） ---
		ImGui::SeparatorText("数値");
		switch (m_selectedGimmickType) {

		case Gimmick_Destructible:
			ToolUi::RowLabel("耐久値");
			ImGui::InputInt("##durability", &m_pendingGimmickParams.durability);
			ToolUi::ItemHelp("0 になると壊れる。");

			ToolUi::RowLabel("1回で減る量");
			ImGui::InputInt("##destroyDamagePerHit", &m_pendingGimmickParams.destroyDamagePerHit);
			ToolUi::HelpMarker("攻撃が当たるたびに耐久値から引く量。-1 にすると、当てた攻撃の威力の分だけ減る。");
			break;

		case Gimmick_ConstantDamage:
			ToolUi::RowLabel("ダメージ");
			ImGui::InputInt("##contactDamage", &m_pendingGimmickParams.contactDamage);
			ToolUi::ItemHelp("触れている間、間隔ごとに与えるダメージ。");

			//単位は名前ではなく値の表示に付ける（T4）
			ToolUi::RowLabel("間隔");
			ImGui::InputFloat("##damageInterval", &m_pendingGimmickParams.damageInterval, 0.0f, 0.0f, "%.2f秒");
			ToolUi::ItemHelp("ダメージを与える間隔。");

			ImGui::Checkbox("プレイヤーに当たる", &m_pendingGimmickParams.affectsPlayer);
			ToolUi::ItemHelp("プレイヤーにダメージを与えるか。");
			ImGui::Checkbox("敵に当たる", &m_pendingGimmickParams.affectsEnemy);
			ToolUi::ItemHelp("敵にダメージを与えるか。");
			ImGui::Checkbox("乗れる・ぶつかる", &m_pendingGimmickParams.hasTerrainCollision);
			ToolUi::HelpMarker("入れると、地面・壁と同じく乗ったりぶつかったりできる。外すと、すり抜けてダメージだけ与える。");
			break;

		case Gimmick_ReflectWall:
			ToolUi::RowLabel("跳ね返す向き");
			ImGui::InputFloat2("##reflectDirection", &m_pendingGimmickParams.reflectDirection.x);
			ToolUi::HelpMarker("横・縦の2つの数で矢印の向きを決める（横は＋が右、縦は＋が上。長さは関係ない）。0, 0 は向きの無い壁。");

			ToolUi::RowLabel("跳ね返す強さ");
			ImGui::InputFloat("##powerModifier", &m_pendingGimmickParams.powerModifier);
			ToolUi::HelpMarker("跳ね返る距離と重さに掛ける倍率。1 で基準どおり。");
			break;

		case Gimmick_MovingFloor:
			ToolUi::RowLabel("動く向き");
			ImGui::InputFloat2("##moveDirection", &m_pendingGimmickParams.moveDirection.x);
			ToolUi::HelpMarker("横・縦の2つの数で向きを決める（横は＋が右、縦は＋が上。長さは関係ない）。");

			ToolUi::RowLabel("動く距離");
			{
				//moveRange自体はfloat型のままだが、入力欄だけ整数専用にしたいという要望のため、
				//floatポインタをそのままInputIntには渡せない分、一時的なint変数を経由させる
				int moveRangeInt = static_cast<int>(m_pendingGimmickParams.moveRange);
				if (ImGui::InputInt("##moveRange", &moveRangeInt)) {
					//0マス以下（動かない・逆走扱い）を避けるため、最低1マスにクランプする
					moveRangeInt = (std::max)(moveRangeInt, 1);
					m_pendingGimmickParams.moveRange = static_cast<float>(moveRangeInt);
				}
			}
			ToolUi::ItemHelp("行って戻るまでの片道の距離（マス。1 以上）。");

			ToolUi::RowLabel("速さ");
			ImGui::InputFloat("##moveSpeed", &m_pendingGimmickParams.moveSpeed, 0.0f, 0.0f, "%.2f マス/秒");
			ToolUi::ItemHelp("1秒に進むマス数。");
			break;

		default:
			break;
		}

		//--- 大きさ（allowSizeEditがtrueの種別のみ表示） ---
		const GimmickDefinition& currentDef = GetGimmickDefinitionTable().Table[m_selectedGimmickType];
		if (currentDef.allowSizeEdit) {
			ToolUi::RowLabel("大きさ（横）");
			ImGui::InputInt("##widthInCells", &m_pendingWidthInCells);
			ToolUi::ItemHelp("マスの数（1〜9）。");

			ToolUi::RowLabel("大きさ（縦）");
			ImGui::InputInt("##heightInCells", &m_pendingHeightInCells);
			ToolUi::ItemHelp("マスの数（1〜9）。");

			//種別を問わず、最小1・最大9マスにクランプする（仕様共通の上限）
			m_pendingWidthInCells = std::clamp(m_pendingWidthInCells, 1, 9);
			m_pendingHeightInCells = std::clamp(m_pendingHeightInCells, 1, 9);
		}
	}
	else if (m_selectedCategory == Category_Enemy) {
		//【AL-2 敵基盤3b】--- 敵の種類の選択＋読み取り専用の情報 ---
		//種類の表示名の一覧を、定義表から作る（種類を足しても、ここは書き換えなくてよい）
		std::array<const char*, static_cast<size_t>(EnemyTypeID::Count)> enemyNames{};
		for (size_t i = 0; i < enemyNames.size(); ++i) {
			enemyNames[i] = GetEnemyTypeDefinition(static_cast<EnemyTypeID>(i)).displayName;
		}

		int enemyIndex = static_cast<int>(m_selectedEnemyType);
		ToolUi::RowLabel("種類");
		if (ImGui::Combo("##enemyType", &enemyIndex, enemyNames.data(), static_cast<int>(enemyNames.size()))) {
			m_selectedEnemyType = static_cast<EnemyTypeID>(enemyIndex);
		}

		//選んでいる種類の情報（読み取り専用。1行1項目）
		const EnemyTypeDefinition& enemyDef = GetEnemyTypeDefinition(m_selectedEnemyType);
		const char* moveTypeName = (enemyDef.moveType == EnemyMoveType::Chaser) ? "追跡型" : "据え置き型";
		const char* trackingName = (enemyDef.layerTracking == EnemyLayerTracking::AnyLayer) ? "レイヤーに関係なく追う" : "同じレイヤーのみ追う";
		ImGui::TextDisabled("必要カウント：%d", enemyDef.requiredHitCount);
		ImGui::TextDisabled("動き方：%s", moveTypeName);
		ImGui::TextDisabled("追い方：%s", trackingName);
		ToolUi::HelpMarker("ここは見るだけ。値は F8 の調整の窓で変える。");
	}
	else if (m_selectedCategory == Category_Marker) {
		//【第15週-M0】--- マーカーの種類の選択（125番＝スタート、127番＝ゴール） ---
		//★表示名の並びは StageMarkerType の並び（Start=0, Goal=1）と同じにする（ずれると別のマーカーが選ばれる）★
		const char* markerNames[] = { "スタート（125）", "ゴール（127）" };
		int markerIndex = static_cast<int>(m_selectedMarkerType);
		ToolUi::RowLabel("種類");
		if (ImGui::Combo("##markerType", &markerIndex, markerNames, static_cast<int>(StageMarkerType::Count))) {
			m_selectedMarkerType = static_cast<StageMarkerType>(markerIndex);
		}
		ToolUi::HelpMarker("クリックしたマスが足元（占有 横3×縦4）。置き直すと移る。右クリックで消える。一括削除では消えない。");
	}

	//--- 置き方（すべてのカテゴリで出す）。第11週-M7：範囲塗り・移動の上書きの切替 ---
	ImGui::SeparatorText("置き方");
	ImGui::Checkbox("範囲塗りは空きマスだけ", &m_fillEmptyOnly);
	ToolUi::HelpMarker("ドラッグで塗る時に、物がある所は上書きしない。");
	ImGui::Checkbox("移動しても上書きしない", &m_moveNoOverwrite);
	ToolUi::HelpMarker("選んだ物を動かす時に、動かした先の物を消さない。");
}

//「画像」タブ：全画像の一覧（旧：右パネル AssetLibraryPanelDraw）
void sceneEditor::ToolboxImageTab() {

	ToolUi::TabLead("置くブロックの画像を選ぶ",
		"左クリック：選ぶ／右クリック：画像の設定（描く基準の点）を開く。F5：フォルダを読み直す。");

	//標準ブロックのSRVと今のカテゴリを渡す（位置・大きさは道具箱が決めるので渡さない）
	LibraryPanelContext ctx;
	ctx.builtinSrv = Obj_BuiltinBlock.GetTextureSRV();
	ctx.currentCategory = m_selectedCategory;

	//パレットは自分でカテゴリを書き換えない。「切り替えてほしい」という結果だけを受け取って、ここで書き換える
	PaletteDrawResult drawResult = m_assetPalette.DrawLibraryContents(ctx);
	if (drawResult.wantsSwitchToBlockCategory) {
		m_selectedCategory = Category_Block;
	}

	//第11週-M4：右クリックが有効なら、設定ウィンドウを開く
	OpenSettingsWindowIfRightClicked(drawResult);
}

//「ステージ」タブ：クリア条件・プレイ時の目標・クリアしたらエディタへ戻る（旧：左上のスロットの窓の下側）
void sceneEditor::ToolboxStageTab() {

	ToolUi::TabLead("このステージ全体の決まり");

	//押せない条件：ドラッグ中・一括削除パネル中・ガイド表示中（スロットのボタンと同じ）
	const bool isDisabled = IsAnyDragActive() || isShowClearPanel || isShowGuideOverlay;

	//クリア条件
	ImGui::BeginDisabled(isDisabled);
	//★表示名の並びは ClearConditionType の並び（GoalReach=0, DefeatAllEnemies=1）と同じにする（ずれると別の条件が選ばれる）★
	const char* clearConditionNames[] = {
		GetClearConditionDisplayName(ClearConditionType::GoalReach),        //0：ゴール到達
		GetClearConditionDisplayName(ClearConditionType::DefeatAllEnemies), //1：敵全滅
	};
	int clearConditionIndex = static_cast<int>(m_stageSettings.clearCondition);
	ToolUi::RowLabel("クリア条件");
	if (ImGui::Combo("##clearCondition", &clearConditionIndex, clearConditionNames, static_cast<int>(ClearConditionType::Count))) {
		//★ここでは要求を記録するだけ（実際の変更とUndoへの記録は次のFrameUpdate()で行う）★
		m_requestedClearCondition = static_cast<ClearConditionType>(clearConditionIndex);
	}
	ImGui::EndDisabled();

	//【ステージ目標の表示】プレイ時に出る目標の見出し（本編の帯・小表示と同じ関数＝ピラー③。残り数はエディタでは出さない）
	//EndDisabled() の後に置く（ドラッグ中なども灰色にせず、いつも読めるように）。24px で幅を超えても折り返す
	const std::string objectiveLine = std::string("プレイ時の目標：") + GetStageObjectiveHeadline(m_stageSettings.clearCondition);
	ImGui::TextWrapped("%s", objectiveLine.c_str());

	//クリアしたらエディタへ戻る（値は RootGameData に持つ。シーンをまたいでゲーム側が読む。初期値オフ。Undoには記録しない）
	ImGui::Checkbox("クリアしたらエディタへ戻る", &RootGameData::gloBool_returnToEditorOnClear);
	ToolUi::ItemHelp("テストプレイでクリアした時に、少し待ってから自動でエディタへ戻る。外すと、クリアしても遊び続ける。");
}

//「会話」タブ：会話の印（直されたら要求に記録するだけ。実際の変更は次の FrameUpdate()）
void sceneEditor::ToolboxTalkTab() {
	m_talkMarkerPanel.DrawContents(m_stageSettings.talkMarkers, nowLayer, nowDepth, m_requestedTalkMarkers);
}

//「操作」タブ：F1 の早見（旧：左下の OperationHelp）と、詳細ガイドを開くボタン
void sceneEditor::ToolboxHelpTab() {

	ToolUi::TabLead("キーとマウスの操作の早見", "F1 でこのタブと前のタブを行き来する。");

	//第11週-M7：EditorHelpTableの表から描く（「F1にも出す」の行だけを、項目ごとにたたんで）
	HelpCategory lastCategory = HelpCategory::Count; //直前に見た行の項目（最初はどの項目とも違う値）
	bool isCategoryOpen = false;                     //今の項目のたたみが開いているか

	for (const HelpEntry& entry : GetEditorHelpTable()) {

		//見えない行（リリースビルドのデバッグ限定の行）・F1に出さない行は飛ばす
		if (!IsHelpEntryVisible(entry) || !entry.showInQuick) {
			continue;
		}

		//項目が変わったら、たたみの見出しを出す（表は項目の順に並んでいる前提。最初は閉じている）
		if (entry.category != lastCategory) {
			lastCategory = entry.category;
			ImGui::PushID(static_cast<int>(entry.category)); //項目ごとに ID を分ける（念のため）
			isCategoryOpen = ImGui::CollapsingHeader(GetHelpCategoryName(entry.category));
			ImGui::PopID();
		}

		//開いている項目の行だけ出す
		//★書式は固定の"%s：%s"にして、キーと説明は引数で渡す（説明に%が入っても壊れないように）★
		if (isCategoryOpen) {
			ImGui::TextWrapped("%s：%s", entry.keyText, entry.shortText);
		}
	}

	//一番下：詳細ガイドを開く（★ここでは開かず要求を記録するだけ。開く処理は次の FrameUpdate()（F2 と同じ所）★）
	ImGui::Separator();
	if (ImGui::Button("詳細ガイドを開く（F2）")) {
		m_requestOpenGuide = true;
	}
}

//F1：「操作」タブを開く（今のタブを覚える）。「操作」なら、覚えたタブに戻る
//H キーで隠している時は描かれないので、要求だけが残り、表示した時に反映される
void sceneEditor::ToggleHelpTab() {
	if (m_toolboxTab == ToolboxTab::Help) {
		m_requestedToolboxTab = m_toolboxPrevTab;
	}
	else {
		m_toolboxPrevTab = m_toolboxTab;
		m_requestedToolboxTab = ToolboxTab::Help;
	}
}

void sceneEditor::OpenSettingsWindowIfRightClicked(const PaletteDrawResult& drawResult) {

	if (!drawResult.rightClickedValid) {
		return;
	}

	//外部画像のみが対象（標準ブロック・消えた画像はEditorAssetPalette側で既に除外済み）
	const ExternalTextureEntry* entry = RootGameData::externalTextures.FindEntry(drawResult.rightClickedRef.assetID);
	if (entry == nullptr || entry->isMissing) {
		return; //右クリックした瞬間からこのフレームまでの間に消えた等の保険
	}

	m_assetPalette.OpenSettingsWindow(drawResult.rightClickedRef, entry->displayName,
		entry->pivotAnchor, entry->pivotOffsetX, entry->pivotOffsetY);
}

void sceneEditor::AssetSettingsWindowDraw() {

	if (!m_assetPalette.IsSettingsWindowOpen()) {
		return;
	}

	//対象の今の1件分の情報を、フレームをまたがず毎回引き直す（第10週のルール）
	const PaletteAssetRef& target = m_assetPalette.GetSettingsTarget();
	const ExternalTextureEntry* entry = target.isBuiltIn
		? nullptr //設定ウィンドウは外部画像専用（標準ブロックでは開かない。M4-7）
		: RootGameData::externalTextures.FindEntry(target.assetID);

	m_assetPalette.DrawSettingsWindow(entry);
}

void sceneEditor::ProcessPendingPivotApplyRequest() {

	PivotApplyRequest request;
	if (!m_assetPalette.TryPopApplyRequest(request)) {
		return;
	}

	std::string errorName;
	if (!RootGameData::externalTextures.ApplyPivotEdit(request.assetID, request.pivotAnchor,
		request.pivotOffsetX, request.pivotOffsetY, errorName)) {
		ToastNotification::ShowFailure("画像の設定を保存できませんでした：" + errorName);
	}
}

//========================================
//第12週-M1：編集スロット切替パネル
//（旧LayerStatusDraw()（第13週-M3の検証用の簡易表示）は、このパネルに置き換えたので削除した）
//========================================

//【第17週-M2-3】次に Undo・Redo する操作が触るスロットの番号を、重複なしで集める（仕様書3.3）
std::vector<int> sceneEditor::CollectUndoActionSlots(const EditorUndoAction& action) const {

	//スロットごとの「触ったか」の印（最後に、印の立った番号だけを並べて返す＝重複が出ない）
	std::vector<bool> isTouched(static_cast<size_t>(EDIT_SLOT_COUNT), false);

	//番号が範囲内なら印を立てる小さな関数（範囲外の値は数えない）
	auto markSlot = [&](int slot) {
		if (0 <= slot && slot < EDIT_SLOT_COUNT) {
			isTouched[static_cast<size_t>(slot)] = true;
		}
	};

	//ブロックのマスの変化：配列の番号 ÷ 1スロット分のマスの数 ＝ スロットの番号
	//（get_vectorIndex() の並びは「レイヤー×depth → y → x」で、ToGlobalSlotIndex() と同じ順。RecountUsage() と同じ前提）
	const size_t cellsPerSlot = static_cast<size_t>(STAGE_X_MAX) * static_cast<size_t>(STAGE_Y_MAX);
	for (const EditorDiff& diff : action.diffs) {
		markSlot(static_cast<int>(diff.index / cellsPerSlot));
	}

	//配置物（ギミック・敵）の追加・削除：それぞれが持つレイヤー・depth（種類を足しても ForEachIn() を通るので自動で追従する）
	PlacedObjectUndoExtra::ForEachIn(action.extra, [&](const auto& changes) {
		for (const auto& obj : changes.added) {
			const PlacementFootprint fp = GetFootprint(obj);
			markSlot(ToGlobalSlotIndex(fp.layerID, fp.depthID));
		}
		for (const auto& obj : changes.removed) {
			const PlacementFootprint fp = GetFootprint(obj);
			markSlot(ToGlobalSlotIndex(fp.layerID, fp.depthID));
		}
	});

	//ステージ設定：スタート/ゴールの前と後で、値がある方のレイヤー・depth（クリア条件の変化はどのスロットにも数えない）
	if (action.extra.settings.hasChange) {
		for (const StageSettings* settings : { &action.extra.settings.before, &action.extra.settings.after }) {
			for (StageMarkerType type : ALL_MARKER_TYPES) {
				const std::optional<StageMarkerData>& marker = GetMarkerSlot(*settings, type);
				if (marker.has_value()) {
					markSlot(ToGlobalSlotIndex(marker->layerID, marker->depthID));
				}
			}
		}
	}

	//印の立った番号だけを並べて返す
	std::vector<int> slots;
	for (int slot = 0; slot < EDIT_SLOT_COUNT; ++slot) {
		if (isTouched[static_cast<size_t>(slot)]) {
			slots.push_back(slot);
		}
	}
	return slots;
}

//【第17週-M2-3】Undo・Redo で戻したスロットが見えていなければ、切り替える（1つの時）かトーストで知らせる（仕様書3.4・図M2-19）
void sceneEditor::FollowUndoneSlots(const std::vector<int>& slots, bool isRedo) {

	//空（クリア条件だけの変化など）なら何もしない
	if (slots.empty()) {
		return;
	}

	//今のスロットが入っていれば、見えているので何もしない（今まで通り）
	const int currentSlot = ToGlobalSlotIndex(nowLayer, nowDepth);
	if (std::find(slots.begin(), slots.end(), currentSlot) != slots.end()) {
		return;
	}

	//戻した（やり直した）の言い方
	const char* verb = isRedo ? "やり直しました" : "戻しました";

	//ほかのスロットが1つだけ：そこへ切り替えて、戻ったものを見せる（切り替えは必ず入口の関数を通す。第12週の決まり）
	if (slots.size() == 1) {
		LayerID layer = LayerID::Layer_Default; //ゼロ初期化するとLayer_Frontになるので明示する
		DepthID depth = DepthID::Depth_Middle;
		FromGlobalSlotIndex(slots.front(), layer, depth); //slots は CollectUndoActionSlots() が範囲内だけを入れている
		ChangeEditSlot(layer, depth);

		const std::string message = std::format("見えていないスロット（{}）の操作を{}", GetEditSlotDisplayName(layer, depth), verb);
		ToastNotification::ShowSuccess(message);
		ConsoleLogger::LogF("[sceneEditor] {}（スロットを切り替えました）", message);
		return;
	}

	//ほかのスロットが複数（一括削除など）：どこへ切り替えるか決められないので、知らせるだけ
	const std::string message = std::format("見えていない複数のスロットの操作を{}", verb);
	ToastNotification::ShowSuccess(message);
	ConsoleLogger::LogF("[sceneEditor] {}（{}スロット）", message, slots.size());
}

//レイヤー・depthを切り替える唯一の入口（仕様書6章）
bool sceneEditor::ChangeEditSlot(LayerID layer, DepthID depth) {

	//1. ドラッグ中は切り替えない（作13。ドラッグの途中でスロットが変わると、塗り・移動の対象が食い違うため）
	if (IsAnyDragActive()) {
		return false;
	}

	//2. 範囲外の値なら何もしない（intにしてから比べる）
	const int layerIndex = static_cast<int>(layer);
	const int depthIndex = static_cast<int>(depth);
	if (layerIndex < 0 || layerIndex >= static_cast<int>(LastLayer) ||
		depthIndex < 0 || depthIndex >= static_cast<int>(LastDepth)) {
		return false;
	}

	//【depth の凍結】使わない depth へは切り替えない（ここがスロットを切り替える唯一の入口なので、ボタン・Shift+W/S・Undo の追従が全部ここで止まる）
	if (!IsDepthActive(depth)) {
		return false;
	}

	//3. 今のスロットと同じなら何もしない（選択範囲も外さない）
	if (layer == nowLayer && depth == nowDepth) {
		return false;
	}

	//4. 切り替えて、選択範囲を外す
	//（選択範囲は「今表示しているレイヤーとdepthの中」の位置なので、別のスロットへ持ち越さない。第11週-M6の不42）
	nowLayer = layer;
	nowDepth = depth;
	ClearSelection();

	//どこへ切り替えたかをコンソールへ出す（確認用）
	ConsoleLogger::LogF("[sceneEditor] 編集スロットを切り替えました：{}", GetEditSlotDisplayName(nowLayer, nowDepth));

	return true;
}

//左上の編集スロット切替パネル（仕様書10章）
//★ImGuiの組（Begin/End・PushID/PopID・BeginDisabled/EndDisabled・PushStyleColor/PopStyleColor）を必ず対にする★
//★早期リターンはBegin()より前だけ。ボタンのループの中でcontinue・break・returnを使わない★
void sceneEditor::EditSlotPanelDraw() {

	//UIエリア非表示（Hキー）のときは出さない（そのときはEditorStatusLabelDraw()が「今：」を出す）
	if (!isShowUIArea) {
		return;
	}

	//押せない条件：ドラッグ中・一括削除パネル中・ガイド表示中
	const bool isDisabled = IsAnyDragActive() || isShowClearPanel || isShowGuideOverlay;

	//【ステージエディタの道具箱】★窓を開く前に文字の大きさを 24px にする★（関数を抜ける時に自動で元に戻る）
	ToolUi::FontScope font(UI_FONT_SIZE_NORMAL);

	//位置は旧LayerStatusDraw()と同じ（上のエリアの下）。毎フレーム固定
	ImGui::SetNextWindowPos(ImVec2(10.0f, 150.0f), ImGuiCond_Always);
	ImGui::Begin("EditSlotPanel", nullptr,
		ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize
		| ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_AlwaysAutoResize);

	//【ステージエディタの道具箱】見出しと説明（「*」の意味・キーでも切り替えられること）
	ImGui::TextUnformatted("スロット");
	ToolUi::HelpMarker("* は物があるスロット。乗せると名前が出る。Q／E・W／S でも切り替えられる。");

	//今のスロットの全体の番号（強調するボタンを見分けるため）
	const int currentSlot = ToGlobalSlotIndex(nowLayer, nowDepth);

	//BeginDisabled(false)は「押せる状態のまま」になるだけなので、条件に関係なく常に呼んで組を崩さない
	ImGui::BeginDisabled(isDisabled);

	//レイヤーごとに「見出し＋depthのボタン5個」を1つのグループにし、横に並べる（左＝手前、右＝奥）
	for (int layerIndex = 0; layerIndex < static_cast<int>(LastLayer); ++layerIndex) {
		const LayerID layer = static_cast<LayerID>(layerIndex);

		//2つ目以降のグループは、前のグループの右に隙間を空けて並べる
		if (layerIndex > 0) {
			ImGui::SameLine(0.0f, ToolUi::Em(0.5f)); //【ステージエディタの道具箱】隙間は文字の大きさ基準（旧：12px）
		}

		//BeginGroup〜EndGroupの中身を1つの塊として扱う（塊ごとSameLineで横に並べられる）
		ImGui::BeginGroup();

		//見出し（手前／通常／奥）
		ImGui::TextUnformatted(GetLayerDisplayName(layer));

		bool isFirstButton = true; //【depth の凍結】このグループで最初に出すボタンか（使わない depth のボタンは出さないため、番号では決めない）
		for (int depthIndex = 0; depthIndex < static_cast<int>(LastDepth); ++depthIndex) {
			const DepthID depth = static_cast<DepthID>(depthIndex);

			//【depth の凍結】使わない depth のボタンは出さない（凍結中はレイヤーごとに1つ＝3つ）
			if (!IsDepthActive(depth)) {
				continue;
			}

			//2つ目以降のボタンは同じ行に並べる
			if (!isFirstButton) {
				ImGui::SameLine();
			}
			isFirstButton = false;

			//このボタンのスロットの全体の番号
			const int slot = ToGlobalSlotIndex(layer, depth);

			//ボタンの文字が同じ（「*」か空白）だとIDがぶつかるので、全体の番号を足して区別する
			ImGui::PushID(slot);

			//今のスロットなら、ボタンの背景を「押下中の色」にして強調する
			//Pushしたかをboolに覚えておき、同じboolでPopするかを決める（組が崩れないように）
			const bool isCurrent = (slot == currentSlot);
			if (isCurrent) {
				ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyle().Colors[ImGuiCol_ButtonActive]);
			}

			//中身のあるスロットは「*」、無いスロットは空白（●は日本語フォントの範囲に無く「?」になるので使わない）
			const char* label = m_editSlotHasContent[static_cast<size_t>(slot)] ? "*" : " ";
			//【ステージエディタの道具箱】大きさは文字 1.5 個分の正方形（旧：22px）
			if (ImGui::Button(label, ImVec2(ToolUi::Em(1.5f), ToolUi::Em(1.5f)))) {
				//★ここでは要求を記録するだけ（実際の切り替えは次のFrameUpdate()で行う）★
				m_requestedEditSlot = slot;
			}

			//強調色を戻す（Pushしたときだけ）
			if (isCurrent) {
				ImGui::PopStyleColor();
			}

			//マウスを乗せたらスロット名を出す（押せない状態でも出す）
			//SetTooltipの第1引数は書式なので、名前を直接渡さず"%s"を挟む（名前に%が入っても壊れないように）
			if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
				ImGui::SetTooltip("%s", GetEditSlotDisplayName(layer, depth).c_str());
			}

			ImGui::PopID();
		}

		ImGui::EndGroup();
	}

	ImGui::EndDisabled();

	//今のスロット名
	ImGui::TextColored(CURRENT_SLOT_TEXT_COLOR, "今：%s", GetEditSlotDisplayName(nowLayer, nowDepth).c_str()); //目立つよう色付きで出す

	//【ステージエディタの道具箱】モードの切り替えボタン「置く」「選ぶ」（仕様書 6-1。旧：上の帯の1段目「【モード：選択】」の表示）
	//今のモードの方を押された色にする（スロットのボタンと同じ見せ方）。押せない条件もスロットのボタンと同じ
	ImGui::BeginDisabled(isDisabled);
	{
		struct ModeButton { const char* label; bool selectionMode; };
		const ModeButton modeButtons[] = { { "置く", false }, { "選ぶ", true } };
		bool isFirst = true;
		for (const ModeButton& mb : modeButtons) {
			//2つ目は同じ行に並べる
			if (!isFirst) {
				ImGui::SameLine();
			}
			isFirst = false;

			//今のモードなら、ボタンの背景を「押下中の色」にする（Pushしたかを覚え、同じ値でPopするか決める）
			const bool isCurrentMode = (mb.selectionMode == m_isSelectionMode);
			if (isCurrentMode) {
				ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyle().Colors[ImGuiCol_ButtonActive]);
			}
			//★ここでは要求を記録するだけ（実際の切り替えは次のFrameUpdate()の V キーの所で、V キーと同じ条件で行う）★
			if (ImGui::Button(mb.label)) {
				m_requestedSelectionMode = mb.selectionMode;
			}
			if (isCurrentMode) {
				ImGui::PopStyleColor();
			}
		}
	}
	ImGui::EndDisabled();
	ToolUi::HelpMarker("置く：クリックで置く・消す。選ぶ：囲んで選び、ドラッグで動かす。V キーでも切り替えられる。");

	//【depth の凍結】使わない depth のスロットに物が残っていれば知らせる（D6。データは消えていない・ゲームでは使わない）
	{
		int unusedSlotsWithContent = 0;
		for (int s = 0; s < EDIT_SLOT_COUNT; ++s) {
			LayerID layer = LayerID::Layer_Default;
			DepthID depth = DepthID::Depth_Middle;
			FromGlobalSlotIndex(s, layer, depth);
			if (!IsDepthActive(depth) && m_editSlotHasContent[static_cast<size_t>(s)]) ++unusedSlotsWithContent;
		}
		if (unusedSlotsWithContent > 0) {
			ImGui::TextColored(ImVec4(1.0f, 0.75f, 0.35f, 1.0f), "凍結中：Middle 以外の %d スロットに物があります", unusedSlotsWithContent);
			if (ImGui::IsItemHovered()) ImGui::SetTooltip("depth を凍結しているので、Middle 以外に置いた物はゲームでは使いません（描かない・当たらない）。\nデータは消えていません。保存してもそのまま残ります。");
		}
	}

	//第12週-M2（仕様書7章）：透かしの表示切替のチェックボックス
	//★BeginDisabledの外に置く（表示の切り替えだけなので、ドラッグ中でも切り替えてよい。Gキーと同じ扱い）★
	//Checkboxは渡したboolを直接書き換える（第11週-M7の「範囲塗り：空きマスだけ」と同じ扱い。表示フラグの切り替えのみ）
	ImGui::Checkbox("透かし（X）", &m_showGhost);

	//【エディタの影の目安】表示の切り替えだけ（透かしと同じ扱い）
	ImGui::Checkbox("影の目安", &m_showShadowHint);
	if (ImGui::IsItemHovered()) {
		ImGui::SetTooltip("置いたブロック・当たるギミックの影が、真下の足場のどこに落ちるかを薄い帯で出します（近いほど濃い）。\n光の向きは、インゲームの落ち影と同じ値です（Debug の窓「開発用の調整」の「光」タブで変えると一緒に変わります）。\n※正面から見た目安です。インゲームでは、影は少し奥（奥行きの向き）にもずれます。");
	}

	//【ステージエディタの道具箱】ステージ設定（クリア条件・プレイ時の目標・クリアしたらエディタへ戻る）は、道具箱の「ステージ」タブへ移した

	ImGui::End();
}

//========================================
//第12週-M2：他のスロットの透かし表示
//========================================

//マス1つの1辺を描く（仕様書11章）
void sceneEditor::DrawCellEdge(int x, int y, CellEdge edge, const Vector4& color, float thickness) {

	//マスの中心（ワールド座標。Y+が上）と、マスの半分の大きさ
	const Vector2 center = gridSystem.GridToWorld(x, y);
	const float half = GRID_CELL_SIZE * 0.5f;

	//辺の中心と大きさ（マスの境界線を中心にして描く。DrawGridRectFrame()と同じ描き方）
	float posX = center.x;
	float posY = center.y;
	float sizeX = GRID_CELL_SIZE;
	float sizeY = thickness;

	switch (edge) {
	case CellEdge::Top:
		//グリッドで上の隣（y-1）との境目は、ワールドでは中心より上（グリッドのYは下向き、ワールドのYは上向きのため）
		posY = center.y + half;
		sizeX = GRID_CELL_SIZE;
		sizeY = thickness;
		break;
	case CellEdge::Bottom:
		posY = center.y - half;
		sizeX = GRID_CELL_SIZE;
		sizeY = thickness;
		break;
	case CellEdge::Left:
		posX = center.x - half;
		sizeX = thickness;
		sizeY = GRID_CELL_SIZE;
		break;
	case CellEdge::Right:
		posX = center.x + half;
		sizeX = thickness;
		sizeY = GRID_CELL_SIZE;
		break;
	}

	//★Obj_Panelは使い回しのオブジェクトで、前に描いたときの色・位置・大きさが残っているため、3つとも毎回設定する★
	Obj_Panel.SetColor(color);
	Obj_Panel.SetSize(MakeFloat3(sizeX, sizeY, 0.0f));
	Obj_Panel.SetPos(MakeFloat3(posX, posY, EDITOR_DRAW_Z_GHOST_FRONT));
	Obj_Panel.Draw();
}

//今のスロットより奥にある物を、空きマスに灰色で塗る（仕様書9章）
//--------------------------------------------------------------------------------------
//【エディタの影の目安】今のスロットの物の影が、真下の最初の足場の上面に落ちる所を薄い帯で描く
//--------------------------------------------------------------------------------------
void sceneEditor::ShadowHintDraw(int xMin, int xMax, int yMin, int yMax, const std::array<SlotFrameInfo, PALETTE_SLOT_ARRAY_SIZE>& frameInfo) {

	const float half = GRID_CELL_SIZE * 0.5f;
	const float shiftPerDrop = ShadowLight::HorizontalShiftPerDrop(); //光が1下へ進む間の横の進み（インゲームの落ち影と同じ向き）
	constexpr int kSearchRows = 16;         //下へ探すマスの数（これより下は影が薄すぎるので出さない）
	constexpr float kBandThickness = GRID_CELL_SIZE / 8.0f; //帯の厚さ（1/8 マス）
	constexpr float kMaxAlpha = 0.45f;      //一番近い時の濃さ

	//マス（今のスロット）のブロックの、描いている形の左右・上下（ワールド。上が＋）。ブロックでなければ false
	//★エディタの表示（ApplyBlockShapeToObject）・インゲームの calcCube と同じ式★（見えている形と影の形をずらさない）
	auto blockRect = [&](int gx, int gy, float& x0, float& x1, float& y0, float& y1) {
		if (gx < 0 || gx >= STAGE_X_MAX || gy < 0 || gy >= STAGE_Y_MAX) return false;
		const size_t index = get_vectorIndex(nowLayer, nowDepth, gx, gy);
		if (index >= vecBD_BlockDataList.size()) return false;
		const int value = vecBD_BlockDataList[index];
		if (!IsBlockCell(value)) return false;
		const SlotFrameInfo& info = frameInfo[value];
		if (!info.shape.hasCollider) return false; //完全に透明な画像（当たりの無いブロック）は、影を落とさない・受けない
		const Vector2 c = gridSystem.GridToWorld(gx, gy);
		x0 = c.x - half + info.shape.drawMin.x * GRID_CELL_SIZE;
		x1 = c.x - half + info.shape.drawMax.x * GRID_CELL_SIZE;
		y0 = c.y - half + info.shape.drawMin.y * GRID_CELL_SIZE;
		y1 = c.y - half + info.shape.drawMax.y * GRID_CELL_SIZE;
		return true;
		};

	//影を落とす物1つ分：下の面（spanMin〜spanMax・bottomY）から、光の向きにそって下へたどり、最初に当たった足場の上面に帯を描く
	auto castShadow = [&](float spanMin, float spanMax, float bottomY) {
		//下の面があるマスの行から探す（半ブロックなど、同じ行の下にある足場も拾う）
		const int startRow = static_cast<int>(std::floor((SCREEN_HEIGHT * 0.5f - bottomY) / GRID_CELL_SIZE));
		for (int gy = startRow; gy <= startRow + kSearchRows; ++gy) {
			bool hit = false;
			//この行の足場の上面ごとに、そこまで落ちた時の影の左右を求めて重なりを描く
			//（影は下へ行くほど横にずれるので、上面の高さごとに求める）
			const float rowTop = SCREEN_HEIGHT * 0.5f - static_cast<float>(gy) * GRID_CELL_SIZE; //この行の上端（ワールド）
			const float roughDrop = (std::max)(bottomY - rowTop, 0.0f);
			const float roughMin = (std::min)(spanMin, spanMin + shiftPerDrop * (roughDrop + GRID_CELL_SIZE));
			const float roughMax = (std::max)(spanMax, spanMax + shiftPerDrop * (roughDrop + GRID_CELL_SIZE));
			const int colMin = static_cast<int>(std::floor((roughMin + SCREEN_WIDTH * 0.5f) / GRID_CELL_SIZE));
			const int colMax = static_cast<int>(std::floor((roughMax + SCREEN_WIDTH * 0.5f) / GRID_CELL_SIZE));
			for (int gx = colMin; gx <= colMax; ++gx) {
				float bx0 = 0.0f, bx1 = 0.0f, by0 = 0.0f, by1 = 0.0f;
				if (!blockRect(gx, gy, bx0, bx1, by0, by1)) continue;
				if (by1 > bottomY + 0.01f) continue; //上面が影を落とす物より上（自分自身・横の物）は受けない
				const float drop = bottomY - by1;
				//すぐ下に積んである（すき間が無い）なら、上面は自分でふさがっていて影は見えない。光もそこで止まる
				if (drop < 1.0f) { hit = true; continue; }
				//その上面まで落ちた時の影の左右と、足場の左右の重なり
				const float sx0 = (std::max)(spanMin + shiftPerDrop * drop, bx0);
				const float sx1 = (std::min)(spanMax + shiftPerDrop * drop, bx1);
				if (sx1 - sx0 < 1.0f) continue;
				//近いほど濃く、遠いほど薄く（インゲームの「高いほど薄い」に合わせた目安）
				const float alpha = kMaxAlpha * std::clamp(1.0f - drop / (GRID_CELL_SIZE * 8.0f), 0.15f, 1.0f);
				Obj_Panel.SetColor(MakeFloat4(0.0f, 0.0f, 0.0f, alpha));
				Obj_Panel.SetPos(MakeFloat3((sx0 + sx1) * 0.5f, by1 - kBandThickness * 0.5f, EDITOR_DRAW_Z_BLOCK));
				Obj_Panel.SetSize(MakeFloat3(sx1 - sx0, kBandThickness, 0.0f));
				Obj_Panel.Draw();
				hit = true;
			}
			if (hit) return; //最初に当たった行で止める（その下には光が届かない）
		}
		};

	//① ブロック（画面に映っている所だけ）
	for (int gx = xMin; gx <= xMax; ++gx) {
		for (int gy = yMin; gy <= yMax; ++gy) {
			float x0 = 0.0f, x1 = 0.0f, y0 = 0.0f, y1 = 0.0f;
			if (blockRect(gx, gy, x0, x1, y0, y1)) castShadow(x0, x1, y0);
		}
	}

	//② 地形として当たるギミック（今のスロットだけ。当たるかの判定は、インゲームと同じ関数を通す）
	for (const StageGimmickData& gimmick : vecGM_StageGimmickList) {
		if (gimmick.layerID != nowLayer || gimmick.depthID != nowDepth) continue;
		if (!DoesGimmickCollideAsTerrain(gimmick)) continue;
		const TerrainAABB aabb = BuildGimmickAABB(gimmick); //ギミックの描画と同じ形（中心と大きさ・マス単位）
		castShadow((aabb.pos.x - aabb.size.x * 0.5f) * GRID_CELL_SIZE, (aabb.pos.x + aabb.size.x * 0.5f) * GRID_CELL_SIZE,
			(aabb.pos.y - aabb.size.y * 0.5f) * GRID_CELL_SIZE);
	}

	//Obj_Panel を使い回しているので、色を元（黒・不透明。空きマスの塗り）に戻しておく
	Obj_Panel.SetColor(MakeFloat4(0.0f, 0.0f, 0.0f, 1.0f));
}

void sceneEditor::GhostBackDraw(int xMin, int xMax, int yMin, int yMax) {

	//1. 透かしを隠しているなら何もしない
	if (!m_showGhost) {
		return;
	}

	//2. 範囲が空なら何もしない
	if (xMax < xMin || yMax < yMin) {
		return;
	}

	//3. 今のスロットが一番奥なら、奥には何も無い
	const int cur = ToGlobalSlotIndex(nowLayer, nowDepth);
	if (cur >= EDIT_SLOT_COUNT - 1) {
		return;
	}

	//4. 範囲内の各マス（Draw()のマスのループと同じ範囲）
	for (int x = xMin; x <= xMax; x++) {
		for (int y = yMin; y <= yMax; y++) {

			//今のスロットに何か置いてあるマスには出さない（空きマスにだけ出す）
			if (vecBD_BlockDataList[get_vectorIndex(nowLayer, nowDepth, x, y)] != 0) {
				continue;
			}

			//今のスロットのすぐ奥から順に、同じ(x, y)に物があるスロットを探す
			//（(x, y)は描画範囲の中なので、他のスロットの同じ(x, y)も必ず配列の範囲内）
			for (int s = cur + 1; s < EDIT_SLOT_COUNT; ++s) {
				LayerID layer = LayerID::Layer_Default; //ゼロ初期化するとLayer_Frontになるので明示する
				DepthID depth = DepthID::Depth_Middle;
				FromGlobalSlotIndex(s, layer, depth);
				if (!IsDepthActive(depth)) continue; //【depth の凍結】使わない depth の物は透かさない（ゲームでは見えないため）

				//物が無ければ、さらに奥を調べる
				if (vecBD_BlockDataList[get_vectorIndex(layer, depth, x, y)] == 0) {
					continue;
				}

				//見つかった：距離で濃さを決める（近いほど濃い）
				//★int同士で割ると小数が切り捨てられて0になるので、必ずfloatにしてから割る★
				const int distance = s - cur;                                                                   //1〜EDIT_SLOT_COUNT-1
				const float t = static_cast<float>(distance - 1) / static_cast<float>(GHOST_FAR_DISTANCE_SPAN); //0.0〜1.0
				const float alpha = m_tuning.ghostBackAlphaNear + (m_tuning.ghostBackAlphaFar - m_tuning.ghostBackAlphaNear) * t;

				//1マス分の灰色の塗り（RGBは定数から、αは上で計算した値）
				const Vector2 cellCenter = gridSystem.GridToWorld(x, y);
				Obj_Panel.SetColor(MakeFloat4(GHOST_BACK_COLOR.r, GHOST_BACK_COLOR.g, GHOST_BACK_COLOR.b, alpha));
				Obj_Panel.SetPos(MakeFloat3(cellCenter.x, cellCenter.y, EDITOR_DRAW_Z_GHOST_BACK));
				Obj_Panel.SetSize(MakeFloat3(GRID_CELL_SIZE, GRID_CELL_SIZE, 0.0f));
				Obj_Panel.Draw();

				//一番近い1件だけを使うので、奥を探すループ（内側）だけを抜ける
				break;
			}
		}
	}
}

//今のスロットより手前にある物のまとまりの、外周の辺だけを紫の枠で描く（仕様書10章）
void sceneEditor::GhostFrontDraw(int xMin, int xMax, int yMin, int yMax) {

	//1. 透かしを隠しているなら何もしない
	if (!m_showGhost) {
		return;
	}

	//2. 範囲が空なら何もしない
	if (xMax < xMin || yMax < yMin) {
		return;
	}

	//3. 今のスロットが一番手前なら、手前には何も無い
	const int cur = ToGlobalSlotIndex(nowLayer, nowDepth);
	if (cur <= 0) {
		return;
	}

	//4. 範囲の幅・高さで、一時配列を作る（この関数の中だけで使う。フレームをまたいで持たない）
	//★vector<bool>は1要素を1ビットに詰める特殊な作りで、普通の配列と挙動が違う所があるので、unsigned char（0か1）にしている★
	const int w = xMax - xMin + 1;
	const int h = yMax - yMin + 1;
	std::vector<unsigned char> isFront(static_cast<size_t>(w) * static_cast<size_t>(h), 0);

	//5. 印を付ける：手前側のスロット（全体の番号0〜cur-1）のどこかに物があるマスを「あり」にする
	//2次元を1次元の配列で持つので、添字は「行 × 幅 ＋ 列」（範囲の左上を0にずらしてから計算する）
	for (int x = xMin; x <= xMax; x++) {
		for (int y = yMin; y <= yMax; y++) {
			for (int s = 0; s < cur; ++s) {
				LayerID layer = LayerID::Layer_Default;
				DepthID depth = DepthID::Depth_Middle;
				FromGlobalSlotIndex(s, layer, depth);
				if (!IsDepthActive(depth)) continue; //【depth の凍結】使わない depth の物は枠を描かない

				if (vecBD_BlockDataList[get_vectorIndex(layer, depth, x, y)] != 0) {
					isFront[static_cast<size_t>(y - yMin) * static_cast<size_t>(w) + static_cast<size_t>(x - xMin)] = 1;
					break; //1つ見つかれば十分なので、このマスは終わり
				}
			}
		}
	}

	//6. 隣を見る小さな関数（ラムダ式）
	//★隣の判定は必ずこれを通す。範囲の外の位置を、一時配列にもget_vectorIndex()にも直接渡さない★
	//（get_vectorIndex()は範囲チェックをしないので、y-1をそのまま渡すと別のスロットを読んだり、一番手前のスロットで落ちたりする）
	//C++11の補足：[&]は「外の変数（xMin・w・isFrontなど）を参照で使う」という指定。ラムダの中から外の変数が読めるようになる
	auto isFrontAt = [&](int cx, int cy) -> bool {
		//範囲の外は「なし」とみなす（ステージの端では、ステージの端に辺が出る＝正しい見た目）
		if (cx < xMin || cx > xMax || cy < yMin || cy > yMax) {
			return false;
		}
		return isFront[static_cast<size_t>(cy - yMin) * static_cast<size_t>(w) + static_cast<size_t>(cx - xMin)] != 0;
	};

	//枠の色（RGBは定数から、αと太さは調整値から）
	const Vector4 frameColor = MakeFloat4(GHOST_FRONT_COLOR.r, GHOST_FRONT_COLOR.g, GHOST_FRONT_COLOR.b, m_tuning.ghostFrontAlpha);
	const float thickness = m_tuning.ghostFrontThickness;

	//7. 辺を描く：「あり」のマスで、隣が「なし」の向きの辺だけを描く（まとまりの外周だけになり、格子にならない）
	for (int x = xMin; x <= xMax; x++) {
		for (int y = yMin; y <= yMax; y++) {
			if (!isFrontAt(x, y)) {
				continue;
			}
			if (!isFrontAt(x, y - 1)) { DrawCellEdge(x, y, CellEdge::Top, frameColor, thickness); }    //グリッドで上（ワールドでも上）
			if (!isFrontAt(x, y + 1)) { DrawCellEdge(x, y, CellEdge::Bottom, frameColor, thickness); } //グリッドで下
			if (!isFrontAt(x - 1, y)) { DrawCellEdge(x, y, CellEdge::Left, frameColor, thickness); }   //左
			if (!isFrontAt(x + 1, y)) { DrawCellEdge(x, y, CellEdge::Right, frameColor, thickness); }  //右
		}
	}
}

//読み込み済み外部画像の一覧を表示する（第10週-M2・_DEBUG限定機能）
//M1〜M3の結果を目で確かめるためのもの。第11週-M1のサムネイルパレットの予行演習も兼ねる
//関数の宣言自体はsceneEditor.hで#ifdefに囲んでいないが、定義（中身）はここで丸ごと囲む。
//Releaseでは定義が無くなるが、呼び出し側（Draw()）もReleaseでは呼ばないため、リンクエラーにはならない
#ifdef _DEBUG

//AssetTypeを画面表示用の文字列に変換する（enum classなのでそのままでは文字にできない）
static const char* ExternalTextureAssetTypeToString(AssetType type) {
	switch (type) {
	case AssetType::Block:
		return "Block";
	case AssetType::Enemy:
		return "Enemy";
	case AssetType::Unknown:
	default:
		return "Unknown";
	}
}

//第11週-M4（M4-10）：PivotAnchorを画面表示用の文字列に変換する
static const char* PivotAnchorToString(int32_t anchor) {
	switch (static_cast<PivotAnchor>(anchor)) {
	case PivotAnchor::TopLeft:     return "左上";
	case PivotAnchor::Top:         return "上";
	case PivotAnchor::TopRight:    return "右上";
	case PivotAnchor::Left:        return "左";
	case PivotAnchor::Center:      return "中央";
	case PivotAnchor::Right:       return "右";
	case PivotAnchor::BottomLeft:  return "左下";
	case PivotAnchor::Bottom:      return "下（足元）";
	case PivotAnchor::BottomRight: return "右下";
	default:                       return "不明";
	}
}

void sceneEditor::DrawExternalTextureDebugWindow() {

	//画面右側に、縦長のウィンドウとして出す。初回だけ位置と大きさを決め、以後はユーザーが動かせる
	ImGui::SetNextWindowPos(ImVec2(static_cast<float>(SCREEN_WIDTH) - 380.0f, 50.0f), ImGuiCond_FirstUseEver);
	ImGui::SetNextWindowSize(ImVec2(360.0f, 700.0f), ImGuiCond_FirstUseEver);

	//第2引数にisShowExternalTextureDebugのアドレスを渡すと、ウィンドウに×ボタンが付き、
	//押すと自動でfalseになる（F9で開いた状態を×でも閉じられるようにする）
	ImGui::Begin("ExternalTextureDebug", &isShowExternalTextureDebug);

	const std::vector<uint32_t>& sortedIDs = RootGameData::externalTextures.GetSortedIDs();

	ImGui::Text("登録件数：%d件", static_cast<int>(sortedIDs.size()));
	ImGui::Separator();

	//サムネイルの長い辺（ピクセル）
	constexpr float THUMBNAIL_MAX_SIZE = 64.0f;

	//GetSortedIDs()の順（displayName順）に1件ずつ表示する
	for (uint32_t id : sortedIDs) {

		//フレームをまたいで保持しないルールどおり、ここで毎回引き直す
		const ExternalTextureEntry* entry = RootGameData::externalTextures.FindEntry(id);
		if (entry == nullptr) {
			//並び順リストに載っているのに見つからないことは通常起きないが、念のため1件飛ばす
			continue;
		}

		//サムネイルの表示サイズを計算する（長い辺をTHUMBNAIL_MAX_SIZEに合わせ、縦横比を保つ）
		//整数どうしの割り算にならないよう、floatにしてから計算する
		float thumbWidth = THUMBNAIL_MAX_SIZE;
		float thumbHeight = THUMBNAIL_MAX_SIZE;
		if (entry->imageWidth > 0 && entry->imageHeight > 0) {
			const float w = static_cast<float>(entry->imageWidth);
			const float h = static_cast<float>(entry->imageHeight);
			if (w >= h) {
				//横長（正方形を含む）：幅を基準に合わせる
				thumbWidth = THUMBNAIL_MAX_SIZE;
				thumbHeight = THUMBNAIL_MAX_SIZE * h / w;
			}
			else {
				//縦長：高さを基準に合わせる
				thumbHeight = THUMBNAIL_MAX_SIZE;
				thumbWidth = THUMBNAIL_MAX_SIZE * w / h;
			}
		}

		//ImGui::Image()の1つ目の引数はImTextureRef型（このプロジェクトのImGuiは1.92以降）。
		//imgui.hを確認したところ、ImTextureIDの実体はImU64（64bit整数）で、
		//ImTextureRefはImTextureIDから暗黙変換できるコンストラクタを持つため、
		//ImTextureIDの値をそのまま渡せばよい。
		//SRVポインタ→ImTextureIDの変換は、いったんintptr_t（ポインタと同じ大きさの整数）を
		//挟むことで、ImTextureIDの実体がvoid*/ImU64のどちらであってもビルドが通る
		ImGui::Image((ImTextureID)(intptr_t)entry->srv.Get(), ImVec2(thumbWidth, thumbHeight));

		//サムネイルの右に文字情報を並べる
		ImGui::SameLine();

		ImGui::BeginGroup();
		ImGui::Text("%s", entry->displayName.c_str());
		ImGui::Text("ID：%u", id);
		ImGui::Text("サイズ：%dx%d", entry->imageWidth, entry->imageHeight);
		ImGui::Text("種別：%s", ExternalTextureAssetTypeToString(entry->assetType));
		ImGui::Text("コライダー：offset(%.2f, %.2f) size(%.2f, %.2f)",
			entry->colliderOffsetX, entry->colliderOffsetY, entry->colliderSizeX, entry->colliderSizeY);

		//第11週-M4（M4-10）：originHash・ピボット・透過・外接矩形の列を追加
		ImGui::Text("originHash：%u", entry->originHash);
		ImGui::Text("ピボット：%s（微調整 %.2f, %.2f）", PivotAnchorToString(entry->pivotAnchor), entry->pivotOffsetX, entry->pivotOffsetY);
		ImGui::Text("透過：%s", entry->hasTransparency ? "あり" : "なし");
		if (entry->hasOpaqueBounds) {
			ImGui::Text("外接矩形：(%d, %d) - (%d, %d)", entry->opaqueMinX, entry->opaqueMinY, entry->opaqueMaxX, entry->opaqueMaxY);
		}
		else {
			ImGui::Text("外接矩形：なし");
		}

		if (entry->isMissing) {
			//第10週-M3以降、フォルダから消えた画像に付く印。MarkMissingEntries()で実際に付く
			ImGui::TextColored(ImVec4(1.0f, 0.5f, 0.5f, 1.0f), "フォルダから消えています");
		}
		ImGui::EndGroup();

		ImGui::Separator();
	}

	//件数が多い場合、ウィンドウの中身がウィンドウより長くなれば、ImGuiが自動でスクロールバーを出す
	//（スクロールのための特別な処理は不要）

	ImGui::End();
}

//第11週-M7：操作感の調整ウィンドウ（F8・_DEBUG限定機能。仕様書8章）
//値を変えると、次のフレームから即座に反映される（各処理がm_tuningを毎回読むため）。保存はしない
void sceneEditor::TuningWindowDraw() {

	//初回だけ位置を決め、以後はユーザーが動かせる（F9の一覧と同じ作法）
	ImGui::SetNextWindowPos(ImVec2(420.0f, 160.0f), ImGuiCond_FirstUseEver);

	//第2引数にisShowTuningWindowのアドレスを渡すと、×ボタンで閉じられる（押すと自動でfalseになる）
	ImGui::Begin("EditorFeelTuning", &isShowTuningWindow, ImGuiWindowFlags_AlwaysAutoResize);

	ImGui::TextUnformatted("操作感の調整（保存されません）");
	ImGui::Separator();

	//SliderFloatは、渡した変数を直接書き換える（なので構造体のメンバのアドレスを渡す）
	//範囲は「壊れない範囲」にしておく（しきい値を0にすると一瞬で長押しが成立する等を防ぐ）
	ImGui::TextUnformatted("長押し・円のゲージ");
	ImGui::SliderFloat("しきい値（秒）", &m_tuning.pressHoldSeconds, 0.1f, 2.0f, "%.2f");
	ImGui::SliderFloat("円が出始める割合", &m_tuning.pressGaugeAppearRatio, 0.0f, 1.0f, "%.2f");
	ImGui::SliderFloat("フェードイン（秒）", &m_tuning.pressGaugeFadeSeconds, 0.0f, 1.0f, "%.2f");
	ImGui::SliderFloat("円の半径（px）", &m_tuning.pressGaugeRadius, 4.0f, 48.0f, "%.1f");
	ImGui::SliderFloat("円の太さ（px）", &m_tuning.pressGaugeThickness, 1.0f, 10.0f, "%.1f");
	ImGui::SliderFloat("円の縁取りの太さ（px）", &m_tuning.pressGaugeOutlineThickness, 0.0f, 5.0f, "%.1f");

	ImGui::Separator();
	ImGui::TextUnformatted("移動の見た目");
	ImGui::SliderFloat("浮く量（マスに対する割合）", &m_tuning.moveLiftOffsetRatio, 0.0f, 0.5f, "%.2f");
	ImGui::SliderFloat("拡大率", &m_tuning.moveLiftScale, 1.0f, 1.5f, "%.2f");
	ImGui::SliderFloat("元の位置の暗さ（α）", &m_tuning.moveOriginDimAlpha, 0.0f, 1.0f, "%.2f");
	ImGui::SliderFloat("着地点の枠の太さ（px）", &m_tuning.moveLandingFrameThickness, 1.0f, 8.0f, "%.1f");

	//第12週-M2（仕様書6-3）：他のスロットの透かし
	ImGui::Separator();
	ImGui::TextUnformatted("透かし");
	ImGui::SliderFloat("奥の濃さ（近い）", &m_tuning.ghostBackAlphaNear, 0.0f, 1.0f, "%.2f");
	ImGui::SliderFloat("奥の濃さ（遠い）", &m_tuning.ghostBackAlphaFar, 0.0f, 1.0f, "%.2f");
	ImGui::SliderFloat("手前の枠の濃さ", &m_tuning.ghostFrontAlpha, 0.0f, 1.0f, "%.2f");
	ImGui::SliderFloat("手前の枠の太さ（px）", &m_tuning.ghostFrontThickness, 1.0f, 6.0f, "%.1f");

	ImGui::Separator();

	//既定値に戻す：構造体を既定の状態（constantFile.hの定数の値）で作り直して代入する
	if (ImGui::Button("既定値に戻す")) {
		m_tuning = EditorFeelTuning{};
	}

	ImGui::End();
}

#endif //_DEBUG
