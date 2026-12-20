#pragma once
#include "../RootGameData.h"
#include "../BlockData.h"

#include "../Editor/EditorCoordinateConverter.h"
#include "../Editor/GridSystem.h"
#include "../../System/BackGoundPreset.h"

#include "../../System/UIAreaGuard.h"
#include "../../System/UndoManager.h"

#include "../GimmickData.h"	// StageGimmickDataを使うために必要（他のincludeと並べて追加）
#include "../PlacementPalette.h" // PlacementPalette・PlaceableCategoryを使うために必要
#include "../EditorAssetPalette.h" // 第11週-M1：右パネル（全画像の一覧）とアクティブ画像を使うために必要
#include "../PaletteAssetTable.h" // 第11週-M2：対応表（枠→画像）・枠ごとのフレーム情報を使うために必要
#include "../FileLoad.h" // 第11週-M5：StageFileContent（セーブ・ロードの中身をまとめた構造体）を使うために必要
#include "../StageSettings.h" // 【第15週-M0】StageSettings（クリア条件の種類・スタート・ゴール）を使うために必要
#include "../TalkMarkerPanel.h" // 【第21週-M6 掛け合い③】会話の印の窓

#include "../../System/constantFile.h" //第11週-M7：調整値の定数（EDITOR_PRESS_HOLD_SECONDS等）を、構造体の初期値に使うために必要

#include <array>
//std::array（枠ごとの使用数）を使うために必要
#include <unordered_set>
//std::unordered_set（第11週-M6：動かす中身が占めているマスの集合）を使うために必要
#include <chrono>
//std::chrono::steady_clock（第11週-M7：判定待ちで押した瞬間の時刻）を使うために必要（FPSController.hと同じ）
#include <optional>
//std::optional（第12週-M1：パネルのボタンで押されたスロットの「要求」。値がある／無いを型で表す）を使うために必要

//第12週-M1：編集スロット（レイヤー×depthの組）の総数（今は3×5＝15）
//★15・5・3を直接書かず、必ずBlockData.hのenumの末尾（LastLayer・LastDepth）から計算する★
//C++20の補足（厳密にはC++17から）：inline constexprにすると、複数の.cppから読み込まれても1つの定数として扱われる
//（constexprなのでコンパイル時に値が決まり、std::arrayの大きさにも使える）
//クラスの外に置くのは、sceneEditor.cppの無名namespaceの関数からもそのまま使えるようにするため
inline constexpr int EDIT_SLOT_COUNT = static_cast<int>(LastLayer) * static_cast<int>(LastDepth);

//第11週-M2：Undoの記録と一緒に持つ、配置物の追加・削除一覧（UndoManagerの2つ目の型引数）
//マスの変化（diffs）だけでは「どの配置物のインスタンスが増減したか」を戻せないため、
//操作1回につき、この構造体を1つ添えて記録する
//【AL-2 敵基盤3a】ギミック専用の GimmickUndoExtra { added, removed } を、種類ごとの記録を持つ形にした
//★メンバ名は PlacedObjectLists と揃える（gimmicks・enemies…）★
//（sceneEditor::ForEachPlacedObjectList() が、このメンバ名で種類ごとの記録を取り出すため）
//新しい種類を足す時は、メンバと ForEachIn() に1行ずつ足す

//【第15週-M0】ステージ設定の変化（1回の操作の前と後を丸ごと写す）
//マーカーの配置・移動・削除・クリア条件の変更が、全部この1つの仕組みで戻せる（StageSettings は小さいので写しても軽い）
struct StageSettingsChange {
	StageSettings before;   //操作の前
	StageSettings after;    //操作の後
	bool hasChange = false; //変化があったか（前と後が違う時だけ true）
};

struct PlacedObjectUndoExtra {
	PlacedObjectChanges<StageGimmickData> gimmicks; //ギミックの追加・削除
	PlacedObjectChanges<StageEnemyData> enemies;    //【AL-2 敵基盤3b】敵の追加・削除

	//【第15週-M0】ステージ設定の変化
	//★ForEachIn() には入れない★（配置物の「追加・削除の一覧」とは形が違うため。Undo・Redo の適用の所で別に扱う）
	StageSettingsChange settings;

	//種類ごとの記録に、同じ処理をする（constでもconstでなくても使えるよう、自分自身を引数で受け取る）
	//C++の補足：Self をテンプレートにすると、const の入れ物を渡せば const のまま、そうでなければ書き換えられる形で受け取れる
	template <typename Self, typename Func>
	static void ForEachIn(Self& self, Func&& func) {
		func(self.gimmicks);
		func(self.enemies); //【AL-2 敵基盤3b】
	}

	//どの種類も、足した物・消した物が無いか
	bool IsEmpty() const {
		bool isEmpty = true;
		//C++の補足：引数に auto を書いたラムダは「ジェネリックラムダ」（C++14）。種類ごとの型が違っても同じ1つの処理で書ける
		ForEachIn(*this, [&](const auto& changes) { if (!changes.IsEmpty()) { isEmpty = false; } });
		//【第15週-M0】ステージ設定の変化があれば空でない
		if (settings.hasChange) {
			isEmpty = false;
		}
		return isEmpty;
	}
};

//マスの変化1件分の型（UndoManager<int, PlacedObjectUndoExtra>::Diff）に短い名前を付ける
using EditorDiff = UndoManager<int, PlacedObjectUndoExtra>::Diff;

//【第17週-M2-3】1回の操作の記録（UndoManager<int, PlacedObjectUndoExtra>::Action）に短い名前を付ける（Peekで見る時に使う）
using EditorUndoAction = UndoManager<int, PlacedObjectUndoExtra>::Action;

//【第17週-M2-3】ギミック1個分の範囲（原点と幅・高さ。マス）
struct GimmickRect {
	int originX = 0; //原点X
	int originY = 0; //原点Y
	int width = 1;   //幅
	int height = 1;  //高さ
};

//第11週-M2：1回の操作（配置・削除・範囲操作等）の記録をまとめて集める入れ物
//操作の途中はこれへ書き込み、最後にCommitEdit()で確定する（不50のWriteCell一本化）
struct EditorEdit {
	std::vector<EditorDiff> diffs;
	PlacedObjectUndoExtra placed; //【AL-2 敵基盤3a】gimmicks から改名（全種類の配置物の追加・削除）
};

//【AL-2 敵基盤3a】種類ごとの配置物の写しの一覧（移動で動かす物・上書きで消える物に使う）
//★メンバ名は PlacedObjectUndoExtra と揃える★（理由は同上）
//新しい種類を足す時は、メンバと ForEachIn() に1行ずつ足す
struct PlacedObjectLists {
	std::vector<StageGimmickData> gimmicks; //ギミック（インスタンス全体の写し）
	std::vector<StageEnemyData> enemies;    //【AL-2 敵基盤3b】敵（配置データの写し）

	//種類ごとの一覧に、同じ処理をする（使い方は PlacedObjectUndoExtra::ForEachIn と同じ）
	template <typename Self, typename Func>
	static void ForEachIn(Self& self, Func&& func) {
		func(self.gimmicks);
		func(self.enemies); //【AL-2 敵基盤3b】
	}

	//全種類の合計の件数（ログ用）
	size_t Count() const {
		size_t count = 0;
		ForEachIn(*this, [&](const auto& list) { count += list.size(); });
		return count;
	}

	//どの種類も空か
	bool IsEmpty() const { return Count() == 0; }

	//全種類を空にする
	void Clear() { ForEachIn(*this, [](auto& list) { list.clear(); }); }
};

//========================================
//第11週-M6：配置済みオブジェクトの移動・選択モードで使う型
//========================================

//ドラッグの種類（M6-1。既存の範囲塗りつぶし・範囲削除は別のフラグ（m_isRectDragging等）のまま）
enum class EditorDragKind {
	None,          //ドラッグしていない
	PressPending,  //第11週-M7：通常モードで埋まっているマスを押した直後。上書き・1個移動・取り消しのどれになるかを待っている
	MoveSingle,    //通常モードの1個移動（埋まっているマスを掴んで動かす）
	SelectPress,   //選択モードで押下中（まだクリックかドラッグか分からない）
	SelectRect,    //選択モードの範囲選択（範囲の外から押して動かした）
	MoveSelection, //選択モードの選択範囲の移動（範囲の中から押して動かした）
};

//選択範囲（M6-1）。位置だけを持ち、中身は持たない（共通事項2「選択範囲」）
//x0,y0が左上・x1,y1が右下になるよう、作るときにmin/maxで正規化して持つ
struct GridRect {
	bool valid = false;
	int x0 = 0;
	int y0 = 0;
	int x1 = 0;
	int y1 = 0;

	//そのマスが範囲の中か
	bool Contains(int x, int y) const { return valid && (x0 <= x && x <= x1) && (y0 <= y && y <= y1); }
};

//動かすブロック1マス分（M6-6）
struct MoveBlockItem {
	int x = 0;
	int y = 0;
	int value = 0; //枠番号（1〜119）
};

//動かす中身（M6-6）。押している間だけ持つ（押している間はドラッグ中なので、Undo等で古くなることは無い。新5）
struct MovePayload {
	std::vector<MoveBlockItem> blocks;        //動かすブロックのマス
	PlacedObjectLists placed;                 //【AL-2 敵基盤3a】動かす配置物（種類ごとの写しの一覧。旧 gimmicks）
	std::unordered_set<size_t> selfCells;     //移動元の自分自身が占めているマス（配列の添字）。移動先の検査で「自分は空き扱い」にするため
	//【第15週-M0】動かすマーカーの種類（位置はエディタの m_stageSettings から読む。マーカーはマスに書かないので selfCells には入らない）
	//移動先の検査では、動かすマーカー自身の占有範囲を「守られていない」とみなす（そうしないと1マス隣へずらせない）
	std::vector<StageMarkerType> markers;

	bool IsEmpty() const { return blocks.empty() && placed.IsEmpty() && markers.empty(); }
	void Clear() { blocks.clear(); placed.Clear(); selfCells.clear(); markers.clear(); }
};

//マスの位置1つ分（第11週-M7：移動先で邪魔しているマス・上書きで消えるブロックのマスの一覧に使う）
struct GridCell {
	int x = 0;
	int y = 0;
};

//第11週-M7（仕様書5-3）：移動先の調べ結果（M6のMoveCheckResultの置き換え）
//M6のCheckMoveDestination()は「最初に見つかった問題だけ」を返していたが、上書きする移動では
//「はみ出しがあるか」を全マス調べないと、ステージの外へ書き込んでしまう。そのため全マスを調べた結果をまとめて持つ
struct MoveObstacles {
	bool hasOutOfStage = false;                  //ステージの外にはみ出すマスが1つでもあるか（あればどちらの設定でも移動不可）
	std::vector<GridCell> blockedCells;          //移動先で邪魔しているマス（空きでも自分自身のマスでもないもの）の位置
	std::vector<GridCell> overwrittenBlocks;     //上書きで消えるブロックのマスの位置
	PlacedObjectLists overwrittenPlaced;         //【AL-2 敵基盤3a】上書きで消える配置物（種類ごと・重複なし。旧 overwrittenGimmicks）。★番号ではなく写しで持つ★（消していく途中でリストの番号がずれるため）
	//【第15週-M0】移動先が、動かさないマーカーの占有範囲に掛かるか（掛かればどちらの設定でも移動不可。マーカーは上書きされない）
	bool hasProtectedCell = false;

	//邪魔しているマスがあるか
	bool IsBlocked() const { return !blockedCells.empty(); }
};

//第11週-M7：エディタの操作感の調整値をまとめた構造体（仕様書8章）
//★調整値を使うときは、定数（constantFile.h）を直接使わず、必ずこの構造体のメンバを読む★
//（デバッグビルドのF8の調整ウィンドウで、実行中に書き換えられるようにするため。リリースビルドは既定値のまま）
//C++20の補足（厳密にはC++11から）：メンバ宣言の右側の「= 定数名」は「既定のメンバ初期化子」。
//EditorFeelTuning{} と作るだけで、全メンバがこの値で初期化される（「既定値に戻す」ボタンはこれを代入するだけで済む）
struct EditorFeelTuning {
	float pressHoldSeconds = EDITOR_PRESS_HOLD_SECONDS;                 //長押しのしきい値（秒）
	float pressGaugeAppearRatio = EDITOR_PRESS_GAUGE_APPEAR_RATIO;      //円のゲージが出始める割合（しきい値に対する）
	float pressGaugeFadeSeconds = EDITOR_PRESS_GAUGE_FADE_SECONDS;      //円のゲージのフェードイン時間（秒）
	float pressGaugeRadius = EDITOR_PRESS_GAUGE_RADIUS;                 //円のゲージの半径（ピクセル）
	float pressGaugeThickness = EDITOR_PRESS_GAUGE_THICKNESS;           //円のゲージの太さ（ピクセル）
	float pressGaugeOutlineThickness = EDITOR_PRESS_GAUGE_OUTLINE_THICKNESS; //円のゲージの黒い縁取りの太さ（ピクセル）
	float moveLiftOffsetRatio = EDITOR_MOVE_LIFT_OFFSET_RATIO;          //移動中に浮かせる量（マス1個に対する割合）
	float moveLiftScale = EDITOR_MOVE_LIFT_SCALE;                       //移動中の拡大率
	float moveOriginDimAlpha = EDITOR_MOVE_ORIGIN_DIM_ALPHA;            //元の位置を暗くする板の濃さ（α）
	float moveLandingFrameThickness = EDITOR_MOVE_LANDING_FRAME_THICKNESS; //着地点の白い枠の太さ（ピクセル）
	//第12週-M2：他のスロットの透かし（メンバを足すだけで「既定値に戻す」ボタンにも自動で対応する）
	float ghostBackAlphaNear = EDITOR_GHOST_BACK_ALPHA_NEAR;            //奥の透かし：一番近いスロットの濃さ（α）
	float ghostBackAlphaFar = EDITOR_GHOST_BACK_ALPHA_FAR;              //奥の透かし：一番遠いスロットの濃さ（α）
	float ghostFrontAlpha = EDITOR_GHOST_FRONT_ALPHA;                   //手前の枠の濃さ（α）
	float ghostFrontThickness = EDITOR_GHOST_FRONT_THICKNESS;           //手前の枠の太さ（ピクセル）
};

//第12週-M2：マス1つの辺の向き（手前の透かしの外周の枠を、辺ごとに描くときに使う）
//C++11の補足：enum classは、CellEdge::Topのように必ず型名を付けて使う列挙型。普通のenumと違い、他の列挙型の名前とぶつからない
//★グリッドのYは下向き、ワールドのYは上向き。Topは「ワールドで上」＝グリッドで(x, y-1)の隣との境目★
enum class CellEdge {
	Top,    //上の辺（隣：グリッドの(x, y-1)）
	Bottom, //下の辺（隣：グリッドの(x, y+1)）
	Left,   //左の辺（隣：グリッドの(x-1, y)）
	Right,  //右の辺（隣：グリッドの(x+1, y)）
};

class sceneEditor : public RootGameData
{
public:
	void Init(void);	//初期化
	void Update(void);	//更新（第11週-M2：中身は空。処理はFrameUpdate()へ丸ごと移した）

	//第11週-M2：1フレームに必ず1回だけ呼ばれる更新（不50・作1）
	//Update()（旧）はFixedUpdate系のループから1フレームに0回〜N回呼ばれることがあったため、
	//「必ず1回」を要求するエディタの入力処理はこちらへ移した
	void FrameUpdate(void) override;

	void Draw(void);	//描画
	void Uninit(void);	//終了

	void SceneTrans(void);//シーン遷移時の実行(初期化)
	void SceneTrans_After(void); //シーンから変更する時に実行する必要があるもののコード

	void SetObject(void); //左クリックで配置する
	void DeleteObject(void); //右クリックで削除する

	void SetObjectRect(void); //Shift+ドラッグで範囲塗りつぶし配置する
	void DeleteObjectRect(void); //Shift+右ドラッグで範囲削除する

private: //関数
	void GridDraw(int xMin, int xMax, int yMin, int yMax); //グリッド線の表示用

	void BgDraw(); //背景の表示用

	void UIAreaDraw(); //UIエリアの表示用

	void UIDraw();

	void DeleteDraw(); //削除の描画

	//Ctrl+S・セーブボタン共通の保存処理（保存の実行とトースト表示をまとめて行う）
	void ExecuteSave() const;

	//========================================
	//第11週-M5：セーブ・ロード・引き直し（M5-9・M5-10・M5-14）
	//========================================

	//エディタのデータ（ブロック・ギミック・対応表・幅・高さ・背景）から、保存用の構造体を作る
	//（マスの配列は約4MBの写しになるが、保存はユーザーの操作のときだけなので問題にしない）
	StageFileContent BuildStageFileContent() const;

	//Ctrl+Lのロード（M5-9）：一時的な構造体に読む → 成功なら引き直す → エディタのデータと入れ替える →
	//Undoの履歴をリセット → 使用数を数え直す → トースト。失敗なら失敗トーストだけ出し、何も変えない
	void ExecuteLoad();

	//FrameUpdateの2番目（共通事項5）：マネージャーの中身の番号が前回と違えば、対応表を引き直す（M5-10）
	void ResolvePaletteIfContentChanged();

	//引き直しの結果をエディタの状態へ反映する（M5-10）：
	//アクティブ画像が旧IDなら新IDへ、設定ウィンドウの対象が旧IDなら閉じてトースト
	void ApplyResolveReportToEditorState(const ResolveReport& report);

	//完全に透明な画像のブロックのマスに、外周の点線の枠を描く（M5-14。4辺を短い線分に分けて1つおきに描く）
	//cellCenterは、gridSystem.GridToWorld()が返すそのマスの中心（ワールド座標。Y+が上）
	void DrawDottedCellFrame(const Vector2& cellCenter);

	//========================================
	//第11週-M6：配置済みオブジェクトの移動（1個・選択モード・ギミック含む）
	//========================================

	//1マスから「動かす中身」を集める（ブロックならそのマス1つ、ギミックならインスタンス全体。M6-6）
	MovePayload CollectPayloadAtCell(int x, int y) const;

	//矩形から「動かす中身」を集める（矩形をステージの内側に切り詰め、範囲内のブロックと、一部でもかかるギミック全体。M6-6）
	MovePayload CollectPayloadInRect(const GridRect& rect) const;

	//第11週-M7（仕様書5-3）：移動先の調べ（移動量dx,dy）。M6のCheckMoveDestination()の置き換え
	//動かすブロックの各マス・ギミックの占有範囲の各マスの移動先を「全部」調べ、はみ出し・邪魔なマス・上書きで消える物を集める
	//★消えるギミックは矩形ではなくマス1つずつ調べて集める★（選択範囲がまばらなとき、動かす物と重ならないギミックまで消さないため）
	MoveObstacles CollectMoveObstacles(const MovePayload& payload, int dx, int dy) const;

	//移動の実行（M6-6。不60の順番：調べる→移動元をすべて空ける→上書きで消える物を消す→移動先へすべて書く→確定）
	//移動量が0・はみ出す・（「移動：上書きしない」がオンで）邪魔な物があるときは何もしない（記録もしない。理由のトースト）
	//戻り値：実際に移動したらtrue
	bool ExecuteMove(const MovePayload& payload, int dx, int dy);

	//マウスの下のマスで、ドラッグ中の現在地点（m_dragCurrentGridX/Y）を更新する（UIエリアの上などで取れないときは前の値を保つ）
	void UpdateDragCurrentCell();

	//通常モードの1個移動のドラッグを進める（強制解除・右クリックの取り消し・離した瞬間の実行。M6-2・M6-8）
	//★DeleteObject()より前に呼ぶこと（ドラッグ中の右クリックを削除より先に拾うため）★
	void UpdateMoveSingleDrag();

	//選択モードのマウス操作（左ボタンの押下・ドラッグ・離した瞬間、右クリック。M6-4・M6-5）
	void UpdateSelectionModeInput();

	//選択モードのDelete（選択範囲の中身を削除する。Undoの1操作。何も消えなければ記録しない。M6-5）
	void HandleSelectionDeleteKey();

	//選択モードのオン／オフを切り替える（オフにしたら選択範囲を外す。M6-3）
	void SetSelectionMode(bool enabled);

	//選択範囲を外す
	void ClearSelection();

	//4辺の枠を描く（選択範囲・マウスの下のマス・一部だけかかっているギミックの強調に共通で使う）
	//x0,y0〜x1,y1はマスの範囲（両端を含む）。thicknessはピクセル
	void DrawGridRectFrame(int x0, int y0, int x1, int y1, const Vector4& color, float thickness);

	//ギミックの占有範囲を半透明で描く（M3の配置プレビューと、M6の移動のプレビューで共通に使う）
	//第11週-M7：liftWorldY（上へずらす量。ワールド座標）とscale（拡大率）を足した。移動中に「浮いて見せる」ために使う
	//★既定値はヘッダのこの宣言にだけ書く（.cpp側の定義にも書くとコンパイルエラーになる）★
	//既定値のおかげで、既存の呼び出し（配置のプレビュー等）は書き換えなくても今まで通り動く
	void DrawGimmickFootprintPreview(int originX, int originY, int width, int height, const Vector4& color,
		float liftWorldY = 0.0f, float scale = 1.0f);

	//選択モードの表示：選択範囲の青い枠、一部だけかかっているギミックの強調、マウスの下のマスの枠、範囲選択中の矩形（M6-3・M6-7）
	void SelectionDraw();

	//移動のドラッグ中のプレビュー：動かす中身を移動先に半透明で描く。検査に通らなければ全体を赤にする（M6-7）
	void MovePreviewDraw();

	//UIエリアを隠しているときに、画面左上に今の状態を小さくまとめて出す（M6-3の「モード：選択」を第11週-M7で広げた。仕様書6-3）
	//第12週-M1：1行目に常に「今：<スロット名>」を出し、その下に選択モード・「範囲塗り：空きマスだけ」・「移動：上書きしない」のうち
	//有効なものだけを1行ずつ。ガイド表示中は出さない
	void EditorStatusLabelDraw() const;

	//========================================
	//第11週-M7：上書き配置・長押しの1個移動・範囲塗りの上書き・移動の見た目・調整ウィンドウ
	//========================================

	//判定待ち（PressPending）を毎フレーム進める。上書き・1個移動への移行・取り消しを判定する（仕様書4-2）
	//★FrameUpdate()の、SetScroll(true)とVの切替より後、UpdateMoveSingleDrag()より前で呼ぶこと★
	//（HandleLeftButton()やSetObject()の中に書くと、Ctrl・ImGuiの早期リターンで更新が止まるため）
	void UpdatePressPending();

	//押したマスを、アクティブな物（ブロック／ギミック）で上書きする入口（仕様書5章）。カテゴリで下の2つへ分ける
	void ExecuteOverwriteAt(int gridX, int gridY);

	//ブロックで上書き：ギミックのマスならそのインスタンスを丸ごと消してから、押したマスにブロックを書く
	void ExecuteOverwriteWithBlock(int gridX, int gridY);

	//ギミックで上書き：押したマスを原点に置く。完全に同じギミックが既にあれば何もしない（履歴も積まない）
	void ExecuteOverwriteWithGimmick(int gridX, int gridY);

	//【AL-2 ギミック描画の3D化】反射壁の向きの矢印を、エディタ（2D）の板の上に描く（向き(0,0)なら描かない）
	//板の位置・角度の計算は、インゲームと共通の BuildReflectArrowParts()（GimmickData.cpp）を使う
	//centerPixel：ギミックの板の中心（ワールド座標・ピクセル）、boxShortSidePixel：板の短い辺の長さ（ピクセル）
	void DrawReflectArrow2D(const StageGimmickData& gimmick, Vector2 centerPixel, float boxShortSidePixel);

	//【AL-2 敵基盤3b】敵で上書き：押したマスに選んでいる種類の敵を置く。同じ種類の敵が既にあれば何もしない（履歴も積まない）
	void ExecuteOverwriteWithEnemy(int gridX, int gridY);

	//【第15週-M0】マーカーで上書き：押したマスを足元にして、選んでいるマーカーを置く（同じ場所なら何もしない）
	void ExecuteOverwriteWithMarker(int gridX, int gridY);

	//指定した範囲（両端を含む）に掛かって消える配置物の占有範囲を、オレンジの枠で囲む（仕様書7-2・7-3）
	//【AL-2 敵基盤3a】DrawGimmickRemovalFrames から改名し、全種類の配置物を描く形にした
	void DrawPlacedRemovalFrames(int x0, int y0, int x1, int y1);

	//判定待ち中、カーソルを囲む円のゲージを描く（ImGuiの前面の描画リストに描く。仕様書7-4）
	void PressGaugeDraw() const;

	//移動中、動かしている物の元の位置に半透明の黒い板を重ねて暗くする（仕様書7-5）
	//★MovePreviewDraw()より前に描くこと（後に描くと、浮いている本体まで暗くなる）★
	void MoveOriginDimDraw();


	//調整値のスライダーを並べたウィンドウ（F8。デバッグビルド限定）
	//宣言自体は#ifdefで囲まない（DrawExternalTextureDebugWindow()と同じ作法。クラスの形を変えないため）
	void TuningWindowDraw();

	//指定した原点・サイズでギミックを1個配置する（配置範囲のはみ出し・既存物の後片付けも内部で行う）
	//第11週-M2：1回の操作の入れ物（EditorEdit）を引数で受け取る形にした。呼び出し元が1回の操作につき1回だけCommitEditする
	//戻り値：実際に配置できたらtrue（範囲外などで配置できなければfalse）
	bool PlaceSingleGimmick(EditorEdit& edit, int originX, int originY, int width, int height);

	//【第17週-M2-3】その範囲にギミックを置けるか（ステージの外へはみ出さない・スタート/ゴールの占有範囲に掛からない）
	//★置く処理（PlaceSingleGimmick）とプレビューの両方がこれを使う★（見た目と結果を同じ計算にするため）
	bool CanPlaceGimmickRect(int originX, int originY, int width, int height) const;

	//【第17週-M2-3】SingleFootprint の範囲ドラッグ（両端を含む）から、置かれる1個分の範囲を求める（原点は(minX,minY)、幅・高さは最大 SINGLE_FOOTPRINT_MAX_CELLS）
	//★置く処理（SetObjectRect）とプレビューの両方がこれを使う★
	GimmickRect CalcSingleFootprintRect(int minX, int minY, int maxX, int maxY) const;

	//【第17週-M2-3】今のカテゴリ・種類が、範囲ドラッグ（Shift＋左ドラッグ）で置けるか（置けない種類は範囲の板を赤にする）
	bool IsRectDragPlacementSupported() const;

	//【第17週-M2-3】次に Undo・Redo する操作が触るスロットの番号（ToGlobalSlotIndex の番号。重複なし）を集める
	std::vector<int> CollectUndoActionSlots(const EditorUndoAction& action) const;

	//【第17週-M2-3】Undo・Redo で戻したスロットが見えていなければ、切り替える（1つの時）かトーストで知らせる（仕様書3.4）
	void FollowUndoneSlots(const std::vector<int>& slots, bool isRedo);

	//【AL-2 敵基盤3b】選んでいる種類の敵を、指定したマスに1体置く（ギミックの PlaceSingleGimmick と同じ規則）
	//そのマスの配置物（ギミック・敵）は丸ごと消し、ブロックは0にしてから置く。呼び出し元が CommitEdit する
	//戻り値：実際に配置できたらtrue（ステージの外ならfalse）
	bool PlaceSingleEnemy(EditorEdit& edit, int gridX, int gridY);


	//========================================
	//【第15週-M0】スタート・ゴール（マーカー）
	//★マーカーはマスの配列に書かない★（m_stageSettings だけが正。占有されているかはここの関数で計算する）
	//========================================

	//そのスロットのそのマスを占めているマーカーの種類を返す（無ければ空）
	//スタートとゴールは同じスロットで重ならないので、1マスを占めるマーカーは多くても1つ
	std::optional<StageMarkerType> FindMarkerAt(int x, int y, LayerID layer, DepthID depth) const;

	//そのスロットのそのマスが、マーカーの占有範囲か（★守る処理はすべてこれを使う★。マーカーが無ければ常に false＝今まで通り）
	//ignoredMarkers：守られていないとみなすマーカー（移動中のマーカー自身。自分の元の占有範囲へ1マスずらせるようにするため）
	bool IsProtectedCell(int x, int y, LayerID layer, DepthID depth, const std::vector<StageMarkerType>& ignoredMarkers = {}) const;

	//矩形（両端を含む）のどれか1マスでも、今のスロットで守られているか（ギミックの占有範囲の確認に使う）
	bool IsAnyCellProtectedInRect(int x0, int y0, int x1, int y1) const;

	//そのマーカーを、今のスロットのその足元に置けるか（ステージに収まる・相手のマーカーと同じスロットで重ならない）
	//★同じ種類の古いマーカーは見ない★（置き直すと古い方は消えて移るため）
	bool CanPlaceMarkerAt(StageMarkerType type, int footX, int footY) const;

	//マーカーを今のスロットのその足元に置く（置けなければ何もせず false）。呼び出し元が CommitEdit する
	//占有範囲のブロック・敵は消え、ギミックは一部でも掛かればインスタンスごと消える。同じ種類の古いマーカーは消えて移る
	//「古い方を消す」と「新しい方を置く」は、ステージ設定の前後の写しとして1回の操作に入る（Undo1回で戻る）
	bool PlaceMarker(EditorEdit& edit, StageMarkerType type, int footX, int footY);

	//ステージ設定の変化を、1回の操作の入れ物へ記録する（before：この操作で最初に変える前の設定）
	//同じ操作の中で何度呼んでも、「前」は最初の値のまま、「後」は今の値になる
	void RecordStageSettingsChange(EditorEdit& edit, const StageSettings& before);

	//今のスロットで、矩形（両端を含む）に占有範囲が一部でも掛かるマーカーを消す（範囲削除・選択範囲の削除で使う）
	//戻り値：1つでも消したらtrue
	bool RemoveMarkersInRect(EditorEdit& edit, int x0, int y0, int x1, int y1);

	//今のスロットで、矩形（両端を含む）に占有範囲が一部でも掛かるマーカーの種類を集める
	std::vector<StageMarkerType> CollectMarkersInRect(int x0, int y0, int x1, int y1) const;

	//エディタのマーカーの描画（今のスロットは普通に、他のスロットは透かし（X）がオンの時だけうっすら。仕様書6-7）
	void MarkerDraw();

	//【第21週-M6 掛け合い③】会話の印の枠と名前を描く（選んでいる印は太く。置いたスロットだけの印で、今と違うスロットの物は薄く）
	void TalkMarkerDraw();

	//【第21週-M6 掛け合い③】会話の印を、直した後の一覧に入れ替えて Undo に1回の操作として記録する
	void ApplyTalkMarkerChange(std::vector<StageTalkMarker> markers);

	//マーカー1個を描く（占有範囲の薄い枠＋働く範囲の濃い塗り）。alphaScale：全体の濃さ（1＝普通）
	//liftWorldY・scale：移動のプレビューで浮かせる量・拡大率（既定は浮かせない）
	//★既定値はヘッダのこの宣言にだけ書く★
	void DrawMarkerShape(StageMarkerType type, int footX, int footY, float alphaScale, bool isRed = false,
		float liftWorldY = 0.0f, float scale = 1.0f);

	//エディタの最初の画面位置：スタートがあればスタートの足元、無ければ左下を映す（範囲の制限に収める。仕様書6-8）
	//エディタに入った時（テストプレイから戻った時以外）と、エディタ内でステージをロードした時に呼ぶ
	void FocusInitialView();

	//削除系。外部から呼ぶものじゃない
	void ClearAllBlocks();
	void ClearLayerBlocks(LayerID layer);
	void ClearDepthBlocks(LayerID layer, DepthID depth);

	//【ステージエディタの道具箱】左下の操作ヘルプUI（HelpUIDraw）は無くした（道具箱の「操作」タブ＝ToolboxHelpTab へ）

	//詳細ガイド（画面暗転オーバーレイ）の表示処理
	//第11週-M7：EditorHelpTableの表から描く。左の項目の一覧をクリックすると選んでいる項目の番号を書き換えるため、constを外した
	//（PaletteUIDraw()のコンボと同じく、UIの状態の切替として扱う）
	void GuideOverlayDraw();

	//マウス座標からグリッド番号を求める共通処理（範囲外・UIエリア内なら失敗扱い）
	//SetObject()/DeleteObject()にある一連のガード処理を、範囲選択機能向けに切り出したもの
	bool TryGetGridUnderMouse(const Vector2& mouseScreenPos, GridSnapResult& outResult);

	void RectDragPreviewDraw(void); //範囲選択ドラッグ中のプレビュー矩形を描画する

	//========================================
	//第11週-M3：配置前のマウス追従・半透明プレビュー
	//========================================

	//プレビューを出してよいかをM3-1の条件でまとめて判定し、良ければマウスの下のマスを返す（M3ステップ1）
	//実際の配置(SetObject等)が見ている条件と食い違わないよう、TryGetGridUnderMouse()をそのまま使う
	bool TryGetPreviewCell(GridSnapResult& outResult);

	//アクティブ画像のSRVと形（BlockShape）を求める（内蔵なら1マスいっぱい、外部なら1件分の情報から。M3ステップ3）
	//戻り値：求められたらtrue（外部画像が消えている等で求められなければfalse）
	bool ResolveActivePreviewShape(ID3D11ShaderResourceView*& outSrv, BlockShape& outShape);

	//配置前のプレビュー本体を描く（ブロック・ギミック単体、範囲塗りつぶしドラッグ中の並び描画）
	//xMin~yMaxは画面内のマス範囲（ドラッグ中に画面外まで描かないよう絞るために使う。M3ステップ5のつまずきやすい点）
	void PlacementPreviewDraw(int xMin, int xMax, int yMin, int yMax);

	//【第17週-M2-3】ギミックの範囲ドラッグ中のプレビュー（離した時に本当に起きることをそのまま見せる。仕様書2.3）
	//xMin~yMaxは画面内のマス範囲（TileFillの1マスごとの描画を画面内に絞るため）
	void GimmickRectDragPreviewDraw(int xMin, int xMax, int yMin, int yMax);

	//UI_AREA_TOP_PALETTEに固定表示する上の帯（第11週-M2：上のパレットもこの中で呼ぶ）
	//【ステージエディタの道具箱】中身は「このステージの画像」だけ（カテゴリ・種別・数値は道具箱の「置く」タブへ移した）
	void PaletteUIDraw();

	//========================================
	//【ステージエディタの道具箱】右の列の道具箱（タブ：置く・画像・ステージ・会話・操作）
	//========================================

	//道具箱のタブの番号（並びは画面のタブの並びと同じ）
	enum class ToolboxTab : unsigned char { Place, Image, Stage, Talk, Help, Count };

	//道具箱の窓とタブを描く（位置・大きさは毎フレーム固定。幅は UIArea_RightWidth＝クリックしても置かれない範囲と同じ）
	void ToolboxDraw();

	//各タブの中身（★中では要求を記録するだけ。実際の変更は次の FrameUpdate()。エディタの決まり★）
	void ToolboxPlaceTab();  //置く：カテゴリ・種類・数値・置き方
	void ToolboxImageTab();  //画像：全画像の一覧（旧 AssetLibraryPanelDraw）
	void ToolboxStageTab();  //ステージ：クリア条件・プレイ時の目標・クリアしたらエディタへ戻る
	void ToolboxTalkTab();   //会話：会話の印
	void ToolboxHelpTab();   //操作：F1 の早見・詳細ガイドを開くボタン

	//F1：「操作」タブを開く（今のタブを覚える）。「操作」なら、覚えたタブに戻る
	void ToggleHelpTab();

	ToolboxTab m_toolboxTab = ToolboxTab::Place;     //今開いているタブ（★描いた時に ImGui から分かった物を覚える★）
	ToolboxTab m_toolboxPrevTab = ToolboxTab::Place; //F1 で「操作」を開く前のタブ
	std::optional<ToolboxTab> m_requestedToolboxTab = ToolboxTab::Place; //次に描く時に開きたいタブ（1回使ったら空にする。最初は「置く」）
	bool m_requestOpenGuide = false;                 //「操作」タブの「詳細ガイドを開く」が押された（次の FrameUpdate() で開く）
	std::optional<bool> m_requestedSelectionMode;    //スロットの窓の「置く」「選ぶ」で押されたモード（true＝選ぶ。次の FrameUpdate() の V キーの所で反映）

	//========================================
	//第12週-M1：編集スロット切替パネル
	//========================================

	//レイヤー・depthを切り替える唯一の入口（キーとパネルのボタンの両方がここを通る。仕様書6章）
	//ドラッグ中・範囲外・今と同じスロットなら何もせずfalse。切り替えたら選択範囲を外してtrue
	//★WantCaptureKeyboardの確認はここに入れない（入れるとボタンが効かなくなる。キーの経路の側だけに置く）★
	bool ChangeEditSlot(LayerID layer, DepthID depth);

	//左上の編集スロット切替パネル（15個のボタン＋今のスロット名。仕様書10章）
	//★constを付けない：押されたボタンの番号を要求（m_requestedEditSlot）へ書き込むため（書き換えてよいのはそれだけ）★
	void EditSlotPanelDraw();

	//========================================
	//第12週-M2：他のスロットの透かし表示
	//★3つともObj_Panel（メンバ）の色・位置・大きさを書き換えるので、constを付けない★
	//★透かしは表示だけ。配置・スポイト・選択・移動・削除の対象にはしない★
	//========================================

	//今のスロットより奥にある物を、今のスロットの空きマスにだけ灰色で塗る（奥側で一番近い物の距離で濃さが決まる。仕様書9章）
	//範囲は、Draw()のマスのループと同じxMin〜yMaxをそのまま受け取る
	void GhostBackDraw(int xMin, int xMax, int yMin, int yMax);

	//【エディタの影の目安】今のスロットのブロック・当たるギミックの影が、真下（光の横の傾きの分ずれる）の最初のブロックの上面に落ちる所を、薄い帯で描く
	//光の向きは落ち影と同じ ShadowLight の値。形はエディタの表示と同じ BlockShape（ApplyBlockShapeToObject と同じ式）から求める
	//正面図なので奥行きのずれ（インゲームでは影が少し奥にずれる）は扱わない。帯を描くだけで、データ・保存・当たり判定には触れない
	void ShadowHintDraw(int xMin, int xMax, int yMin, int yMax, const std::array<SlotFrameInfo, PALETTE_SLOT_ARRAY_SIZE>& frameInfo);
	bool m_showShadowHint = true; //「影の目安」のチェック（初期値は入）

	//今のスロットより手前にある物のまとまりの、外周の辺だけを紫の枠で描く（今のスロットのマスの状態に関係なく出す。仕様書10章）
	void GhostFrontDraw(int xMin, int xMax, int yMin, int yMax);

	//マス1つの1辺を、マスの境界線を中心にして描く（DrawGridRectFrame()と同じ描き方。仕様書11章）
	void DrawCellEdge(int x, int y, CellEdge edge, const Vector4& color, float thickness);

	//読み込み済み外部画像の一覧ウィンドウを描く（第10週-M2・_DEBUG限定機能）
	//宣言自体は#ifdefで囲まない。使う側（キー判定・呼び出し・中身）だけを囲むことで、
	//Debug/Releaseでクラスの形（メンバのレイアウト）が変わらないようにする
	void DrawExternalTextureDebugWindow();

	//【ステージエディタの道具箱】右パネル（AssetLibraryPanelDraw）は無くした（道具箱の「画像」タブ＝ToolboxImageTab へ）

	//========================================
	//第11週-M4：画像の設定ウィンドウ（M4-7・M4-8）
	//========================================

	//パレットの描画結果（PaletteDrawResult）を見て、右クリックが有効なら設定ウィンドウを開く
	//ToolboxImageTab・PaletteUIDraw（上のパレット側）の両方から呼ぶ共通処理
	void OpenSettingsWindowIfRightClicked(const PaletteDrawResult& drawResult);

	//画像の設定ウィンドウを描く（開いていなければ何もしない）。対象の1件分の情報を毎フレーム引き直して渡す
	void AssetSettingsWindowDraw();

	//保留中の「適用」要求を取り出し、ApplyPivotEditを呼ぶ（共通事項5の順番の4番目。FrameUpdateから呼ぶ）
	void ProcessPendingPivotApplyRequest();

	//========================================
	//第11週-M2：ステップ0（土台の修正）で追加した関数
	//========================================

	//「今、何らかのドラッグ中か」を1つにまとめて返す（作13）。ドラッグの種類を足すときはここだけ直す
	bool IsAnyDragActive() const;

	//現在進行中のすべてのドラッグを取り消す（フラグを下ろし、エッジスクロールを止める。塗り・削除は行わない）
	void CancelAllDrags();

	//========================================
	//【AL-2 敵基盤3a】種類を問わない配置物の操作（メンバ関数テンプレート）
	//今までのギミック専用の5関数（IsSameGimmickKey・FindGimmickIndexAt・CollectGimmickIndicesInRect・
	//AddGimmick・RemoveGimmickByIndex）を置き換えたもの。中身は同じで、ギミックの項目を GetFootprint() に置き換えただけ
	//★定義は sceneEditor.cpp の中（使うより前）に書く★（使うのが sceneEditor.cpp の中だけなので、ヘッダーに中身を書かなくてよい）
	//C++の補足：template <typename T> を付けたメンバ関数は「メンバ関数テンプレート」。渡した一覧の型に合わせて作られる
	//========================================

	//2つの配置物が「同じもの」かを、占有範囲の原点・レイヤー・depthの組で判定する（不13）
	template <typename T>
	bool IsSamePlacedKey(const T& a, const T& b) const;

	//指定したマス（レイヤー・depth・X・Y）を占めている配置物の、一覧上の番号を返す（無ければ-1）
	template <typename T>
	int FindPlacedIndexAt(const std::vector<T>& list, LayerID layer, DepthID depth, int x, int y) const;

	//指定した矩形にかかっている配置物の番号を、一覧を1回だけ走査して集める（不58）
	template <typename T>
	std::vector<int> CollectPlacedIndicesInRect(const std::vector<T>& list, LayerID layer, DepthID depth, int x0, int y0, int x1, int y1) const;

	//配置物を1個加える（原点に枠番号、他の占有マスに-1をWriteCellで書き、一覧へ足して写しをaddedLogへ積む）
	template <typename T>
	void AddPlaced(EditorEdit& edit, std::vector<T>& list, std::vector<T>& addedLog, const T& obj);

	//一覧上の番号を指定して配置物を1個取り除く（占有マス全体をWriteCellで0にし、写しをremovedLogへ積む）
	template <typename T>
	void RemovePlacedByIndex(EditorEdit& edit, std::vector<T>& list, std::vector<T>& removedLog, int listIndex);

	//写しと「同じもの」（IsSamePlacedKey）を一覧から探して1個取り除く（番号がずれる途中でも使えるよう、キーで探し直す）
	template <typename T>
	void RemovePlacedByKey(EditorEdit& edit, std::vector<T>& list, std::vector<T>& removedLog, const T& obj);

	//【AL-2 敵基盤3a】全種類の配置物の一覧に、同じ処理をする入口
	//func は「(種類の一覧, 付き添いの入れ物の同じ種類のメンバ...)」を受け取るジェネリックラムダ
	//companions（付き添いの入れ物）には PlacedObjectUndoExtra・PlacedObjectLists を渡せる。種類ごとに、メンバ（gimmicks…）を取り出して渡す
	//例：ForEachPlacedObjectList([&](auto& list, auto& changes) { ... }, edit.placed);
	//新しい種類を足す時は、定義（sceneEditor.cpp）に1行足す
	//C++の補足：typename... は「可変長テンプレート」（C++11）。付き添いの入れ物を0個でも2個でも渡せる
	template <typename Func, typename... Companions>
	void ForEachPlacedObjectList(Func&& func, Companions&... companions);
	template <typename Func, typename... Companions>
	void ForEachPlacedObjectList(Func&& func, Companions&... companions) const;

	//【AL-2 敵基盤3a】全種類の配置物のうち、指定した矩形にかかる物を丸ごと取り除く（番号の大きい方から）
	void RemovePlacedInRect(EditorEdit& edit, LayerID layer, DepthID depth, int x0, int y0, int x1, int y1);

	//【AL-2 敵基盤3a】指定したマスを占めている配置物（種類の順で最初に見つかった1つ）を丸ごと取り除く
	//戻り値：見つかって取り除いたらtrue（見つからなければ何もせずfalse＝データの食い違いの保険）
	bool RemovePlacedAt(EditorEdit& edit, LayerID layer, DepthID depth, int x, int y);

	//マスへの書き込みを一本化する（同じ値なら何もしない。違えば変化をeditへ積んでから書く）
	void WriteCell(EditorEdit& edit, size_t index, int value);

	//1回の操作を確定する（マスの変化も配置物の変化も空で、かつisBulkClearでなければ何もしない）
	//確定できたら、UndoManagerへ記録し、枠の使用数を数え直す
	void CommitEdit(EditorEdit& edit, bool isBulkClear = false);

	//Undo/Redoの「確認」：戻す／進める向きに応じて必要な配置物が、全種類の一覧に揃っているかを確かめる
	//【AL-2 敵基盤3a】CanApplyGimmickUndo から改名し、全種類を確認する形にした（どれか1つでも確認できなければ全体を中止）
	bool CanApplyPlacedUndo(const PlacedObjectUndoExtra& extra, UndoDirection direction) const;
	//Undo/Redoの「適用」：全種類の配置物の一覧だけを書き換える（マスはUndoManagerが戻す）
	//【AL-2 敵基盤3a】ApplyGimmickUndo から改名
	void ApplyPlacedUndo(const PlacedObjectUndoExtra& extra, UndoDirection direction);

	//マスの配列全体を走査して、枠ごとの使用数を数え直す（操作の確定・Undo・Redo・ロードの後に呼ぶ。約98万マス）
	void RecountUsage();

	//========================================
	//第11週-M2：本体（対応表・配置・エディタ表示・上のパレット・スポイト）で追加した関数
	//========================================

	//アクティブ画像の枠を「探すか割り当てる」。表示名・originHash（M2時点では仮値）の組み立てもここで行う
	//戻り値：割り当てられた枠番号（1～119）。119種類使い切っていて失敗したら-1
	int ResolveActiveSlotForPlacement();

	//アクティブ画像がまだ有効かを確認する（外部画像が消えていたら標準ブロックへ戻し、失敗トーストを出す。M2-7）
	void CheckActiveAssetValidity();

	//左クリックの入り口。優先順位（M2-10）に従って、スポイトか通常の配置(SetObject)へ分岐する
	void HandleLeftButton();

	//スポイト（Ctrl+左クリック、Shift無し）：指定したマスの内容を、アクティブ画像／ギミックの配置前パラメータへ写す
	void PickWithEyedropper(int gridX, int gridY);

	//上のパレット（このステージで使っている画像）に並べる項目一覧を作る（毎フレーム作り直す）
	StagePaletteStripContext BuildStagePaletteStripContext();

private: //変数
	cls_Object Obj_BackGround;
	BackGoundPreset BgPreset;
	BackgroundPresetID now_BgPresetID = BackgroundPresetID::BG_NONE;

	cls_Object Obj_Panel;

	cls_Object Obj_GimmickPanel; //第9週-M4：エディタ上でのギミック色分け表示用（Obj_Panelとは別オブジェクト）

	//第11週-M2：外部画像のブロックを描くための、白色にした描画用オブジェクト（Obj_Panelとは別。DrawWithTexture(SRV)で使う）
	cls_Object Obj_ExternalBlockPanel;

	cls_Object Obj_gridLine_WIDTH;
	cls_Object Obj_gridLine_HEIGHT;

	//後で変えやすいように、変数にしておく
	//第11週-M2：ブロックの配置には使わなくなった（アクティブ画像の枠を使う）。ギミックの配置ではまだ使う
	int palletID = 1;

	//範囲塗りつぶしのドラッグ状態管理用
	bool m_isRectDragging = false;
	int m_rectStartGridX = 0;
	int m_rectStartGridY = 0;

	//範囲削除（右ドラッグ）のドラッグ状態管理用
	bool m_isRectDragging_Delete = false;
	int m_rectStartGridX_Delete = 0;
	int m_rectStartGridY_Delete = 0;

	//ドラッグ中の現在地点（配置・削除どちらのプレビューにも共通で使う）
	int m_rectPreviewGridX = 0;
	int m_rectPreviewGridY = 0;

	//範囲選択プレビュー矩形の表示用
	cls_Object Obj_RectPreviewPanel;

	//第11週-M3：配置前のマウス追従プレビュー用（ブロック・ギミックどちらの半透明表示にも使い回す）
	cls_Object Obj_PlacementPreview;

	//実際の画面上における配置可能範囲
	//左上の位置と右下の位置
	//c++20だと「どのメンバに何を入れるか」を名前で明示出来る
	const objPos EditorSize = { .start = MakeFloat2(0.0f,0.0f), .end = MakeFloat2(SCREEN_WIDTH,SCREEN_HEIGHT) };

	//マウスの位置取得
	EditorCoordinateConverter editorCooCon;
	//座標変換
	GridSystem gridSystem;

	//計算式
	//要素数に関してレイヤー数＊ミニレイヤー数＊ｘ最大値＊ｙ最大値
	//最大値は[BlockData.h]のconstexpr使って計算済み
	std::vector<int> vecBD_BlockDataList = std::vector<int>(EDITOR_VECTOR_MAXSIZE);

	// ギミック配置データのスパースリスト（ギミックを持つマスだけを保持する）
	std::vector<StageGimmickData> vecGM_StageGimmickList;

	//【AL-2 敵基盤3b】敵の配置データの一覧（敵を置いたマスだけを保持する。ギミックと同じ扱い）
	std::vector<StageEnemyData> vecEN_StageEnemyList;

	//第9週-M4：パレットテーブル本体（128枠。コンストラクタで中身が埋まる）
	PlacementPalette m_palette;

	//第11週-M2：対応表（枠→画像）本体。メモリ側のみ（セーブへの記録はM5）
	PaletteAssetTable m_paletteTable;

	//第11週-M2：枠ごとの使用数。操作の確定・Undo・Redo・ロードの後に数え直す（RecountUsage()）
	std::array<int, PALETTE_SLOT_ARRAY_SIZE> m_slotUsage{};

	//第11週-M1：右パネル・上のパレットの描画とアクティブ画像の保持を受け持つ
	EditorAssetPalette m_assetPalette;

	//第11週-M1：右パネルの先頭に出す、標準ブロック（内蔵。TERRAIN_BLOCK_PATH）のSRVを得るためのオブジェクト
	//（第11週-M2で、エディタのブロック表示本体にもこのオブジェクトを使う）
	cls_Object Obj_BuiltinBlock;

	//第11週-M2：見張り役用。前回のFrameUpdate()で処理した入力の回数（cls_Input::GetUpdateCount()と比べる）
	uint64_t m_lastProcessedInputCount = 0;

	//第11週-M5（M5-10）：前回、対応表を引き直したときのマネージャーの中身の番号（GetContentVersion()と比べる）
	uint64_t m_lastResolvedContentVersion = 0;

	//========================================
	//第11週-M6：移動・選択モードの状態（M6-1）
	//========================================

	//今のドラッグの種類（1個移動・選択モードの押下中・範囲選択・選択範囲の移動）
	EditorDragKind m_dragKind = EditorDragKind::None;

	//押したマスと、ドラッグ中の現在地点のマス（移動量＝現在地点−押したマス）
	int m_pressGridX = 0;
	int m_pressGridY = 0;
	int m_dragCurrentGridX = 0;
	int m_dragCurrentGridY = 0;

	//選択モードで押したとき、選択範囲の中だったか（中なら移動、外なら範囲選択になる）
	bool m_pressedInsideSelection = false;

	//動かす中身（押している間だけ持つ）
	MovePayload m_movePayload;

	//選択モードのオン／オフと、選択範囲
	bool m_isSelectionMode = false;
	GridRect m_selectionRect;

	//前のフレームのカテゴリ（カテゴリが切り替わったら選択モードを終えるための比較用。M6-3）
	PlaceableCategory m_prevSelectedCategory = Category_Block;

	//このフレームの右クリックを、移動の取り消しで使い切ったか（同じフレームでDeleteObject()が削除しないようにするため）
	bool m_consumedRightClickThisFrame = false;

	//========================================
	//第11週-M7：判定待ち・範囲塗り・調整値・ヘルプの状態
	//========================================

	//判定待ちで押した瞬間の時刻（押したマスは既存のm_pressGridX/Yをそのまま使う）
	//C++20の補足（厳密にはC++11から）：steady_clockは「巻き戻らない時計」。PCの時刻合わせの影響を受けないので、経過時間の計測に向く
	std::chrono::steady_clock::time_point m_pressStartTime{};

	//判定待ちの経過時間（秒）。FrameUpdate()で毎フレーム計算し、円のゲージ（Draw側）はこれを読むだけ
	float m_pressElapsedSeconds = 0.0f;

	//「範囲塗り：空きマスだけ」チェックボックスの値（オフ＝範囲塗りで上書きする。エディタに入るたびにオフへ戻す。保存しない）
	bool m_fillEmptyOnly = false;

	//「移動：上書きしない」チェックボックスの値（オフ＝移動先の物を上書きする。オン＝邪魔な物があれば移動不可。仕様書5-3）
	//（エディタに入るたびにオフへ戻す。保存しない。クリックでの上書きには影響しない）
	bool m_moveNoOverwrite = false;

	//操作感の調整値（デバッグビルドではF8のウィンドウで書き換えられる）
	EditorFeelTuning m_tuning;

	//調整ウィンドウを表示しているか（F8で反転。デバッグビルド限定。メンバ自体は#ifdefで囲まない）
	bool isShowTuningWindow = false;

	//F2の詳細ガイドで選んでいる項目の番号（見える項目の一覧の添字。エディタに入るたびに0へ戻す）
	int m_guidePageIndex = 0;

	//現在選択中のカテゴリ・ギミック種別
	PlaceableCategory m_selectedCategory = Category_Block;
	GimmickType m_selectedGimmickType = Gimmick_Destructible;

	//【AL-2 敵基盤3b】選んでいる敵の種類（エディタに入るたびに Default へ戻さない。ギミックの種別と同じ扱い）
	EnemyTypeID m_selectedEnemyType = EnemyTypeID::Default;

	//【第15週-M0】選んでいるマーカーの種類（パレットの125番＝スタート、127番＝ゴール）
	StageMarkerType m_selectedMarkerType = StageMarkerType::Start;

	//【第15週-M0】ステージ設定（クリア条件の種類・スタート・ゴール）。★マーカーはマスに書かず、これだけを正とする★
	//★既定値は新しいステージの値（ゴール到達・マーカー無し）★。ロードした時はファイルの値、保存・テストプレイの時は StageFileContent へ詰める
	StageSettings m_stageSettings;

	//【第15週-M0】クリア条件のプルダウンで選び直された種類（要求）。選び直されていなければ空
	//Draw()の中ではここに記録するだけで、実際の変更（Undoへの記録）は次のFrameUpdate()で行う（スロットの切替の要求と同じ形）
	std::optional<ClearConditionType> m_requestedClearCondition;

	//【第21週-M6 掛け合い③】会話の印の窓と、窓で直された後の一覧（要求。クリア条件と同じく、次の FrameUpdate() で取り出して記録する）
	TalkMarkerPanel m_talkMarkerPanel;
	std::optional<std::vector<StageTalkMarker>> m_requestedTalkMarkers;

	//配置前パラメータ入力用の一時変数（ImGuiが直接この変数を書き換える）
	GimmickParams m_pendingGimmickParams = {};
	int m_pendingWidthInCells = 1;
	int m_pendingHeightInCells = 1;

	//★第12週-M1：この2つを直接書き換えてよいのはChangeEditSlot()だけ★
	LayerID nowLayer = LayerID::Layer_Default;
	DepthID nowDepth = DepthID::Depth_Middle;

	//第12週-M1：パネルのボタンで押されたスロットの全体の番号（要求）。押されていなければ空
	//Draw()の中ではここに記録するだけで、実際の切り替えは次のFrameUpdate()で行う（Draw内で状態を変えないため）
	std::optional<int> m_requestedEditSlot;

	//第12週-M1：スロットごとに「何か置いてあるか」の印（パネルのボタンの「*」に使う。RecountUsage()で数え直す）
	//最後の{}で全要素がfalseで初期化される
	std::array<bool, EDIT_SLOT_COUNT> m_editSlotHasContent{};

	//エディタのサイズ（ちなみにブロック換算）
	//配列のサイズのためにも必要。なんなら最大値の設定もいる。
	int EditorSize_WIDTH = 100;
	int EditorSize_HEIGHT = 30;
	//エディタの最大サイズに関しては[constexprFile.h]でconstexpr使って仮置き済み

	//グリッドの表示非表示のため
	bool isShowGrid = true;

	//第12週-M2：他のスロットの透かしを表示するか（Xキー・パネルのチェックボックスで切り替え。エディタに入るたびにオンへ戻す。保存しない）
	bool m_showGhost = true;

	//ガード判定
	UIAreaGuard uiAreaGuard = {};
	cls_Object Obj_UIAreaPanel = {}; //UIエリアのパネルオブジェクト
	bool isShowUIArea = true; //UIを表示するかどうか

	//UI領域のサイズ変数４つ
	//第11週-M2：上のエリアに上のパレット（2段目）を置くため、100→140に変更
	int UIArea_TopHeight = 140;
	//【ステージエディタの道具箱】右の列は道具箱の幅（200→384）
	//★道具箱の窓の幅と、クリックしても置かれない右の範囲を、同じ定数で決める（食い違うと窓を押したつもりで置かれる：ピラー③）★
	int UIArea_RightWidth = EDITOR_TOOLBOX_WIDTH;
	int UIArea_LeftWidth = 0;
	int UIArea_BottomHeight = 0;

	//削除関係
	bool isShowClearPanel = false; // 一括削除パネルを表示中かどうか
	cls_Object Obj_ClearPanel; // 画面全体を覆う半透明パネル
	cls_Object Obj_ClearPanelGuide; //「1:全体 2:レイヤー 3:depth」のガイド画像

	//undo/redo機能
	//第11週-M2：ギミックの追加・削除もまとめて1つの操作として記録するため、2つ目の型引数を持たせた
	//【AL-2 敵基盤3a】2つ目の型引数を、全種類の配置物の記録（PlacedObjectUndoExtra）にした
	UndoManager<int, PlacedObjectUndoExtra> undoManager;

	//テストプレイ開始ボタンの見た目
	cls_Object Obj_TestPlayButton;
	//ボタンの当たり判定範囲（画面座標）
	const objPos TestPlayButtonPos = { .start = MakeFloat2(1430, 790), .end = MakeFloat2(1570, 870) };

	//セーブボタンの見た目
	cls_Object Obj_SaveButton;
	//ボタンの当たり判定範囲（画面座標）。テストプレイボタンの真上に配置
	const objPos SaveButtonPos = { .start = MakeFloat2(1430, 700), .end = MakeFloat2(1570, 780) };

	//【ステージエディタの道具箱】操作ヘルプUIの表示の切り替え（isShowHelpUI）と、ガイドを開く前の退避（savedHelpUIState）は無くした
	//（ヘルプは道具箱の「操作」タブになり、F1 はタブの切り替えになったため）

	//詳細ガイド（画面暗転オーバーレイ）を表示するかどうか（F2キーでトグル）
	bool isShowGuideOverlay = false;

	//ガイド用ImGuiウィンドウの名前（旧 M1 の"OperationHelp"と重複しないように定数化した物）
	static constexpr const char* GUIDE_OVERLAY_WINDOW_NAME = "OperationGuideOverlay";

	//読み込み済み外部画像の一覧を表示しているか（F9キーで反転。第10週-M2・_DEBUG限定機能）
	//メンバ自体は#ifdefで囲まない（Debug/Releaseでクラスの形を変えないため）
	bool isShowExternalTextureDebug = false;
protected:



};

