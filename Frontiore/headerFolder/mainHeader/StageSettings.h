#pragma once
#include <optional>    //std::optionalを使うために必要（スタート・ゴールは「無いこともある」）
#include <cstdint>     //uint8_t・int32_tを使うために必要
#include <string>      //std::string（読み捨てた理由の文字列）を使うために必要
#include <vector>      //std::vector（読み捨てた理由の一覧）を使うために必要
#include "BlockData.h" //LayerID・DepthIDを使うために必要
#include "StageTalkMarker.h" //【第21週-M6 掛け合い③】会話の印

//【第15週-M0】ステージの設定（クリア条件の種類・スタート・ゴール）のデータ定義
//★マーカー（スタート・ゴール）はマスの配列には書き込まない★
//　「有るか無いか」と位置・スロットのデータだけを正とし、占有されているかはこのデータから計算する
//　（マスとデータの2か所に同じ情報を持つと、片方だけ更新されてズレるため。設計判断ログ 2026/10/14）
//★範囲の計算は必ず CalcFootprintRect() / CalcWorkAreaRect() を使う★（各所に直書きしない）

//クリア条件の種類（1ステージにつき1つ）
//★値はファイルに保存されるため、既存の値の番号は変えない。新しい種類は Count の手前（末尾）に足す★
//C++の補足：enum class は「名前の前に型名が必要な列挙型」。ClearConditionType::GoalReach のように書く。
//　他の列挙型と取り違えにくく、int への暗黙の変換も起きない（数値にする時は static_cast<int>() を使う）
enum class ClearConditionType : uint8_t {
	GoalReach = 0,        //ゴール到達
	DefeatAllEnemies = 1, //敵全滅

	Count,                //番兵（種類の数。範囲の確認に使う）
};

//数値がクリア条件の種類として正しい範囲か（壊れたファイル等の確認に使う）
inline bool IsValidClearConditionType(int value) {
	return (0 <= value) && (value < static_cast<int>(ClearConditionType::Count));
}

//マーカーの種類
//パレットの categoryLocalID にこの値を入れる（Step8）
enum class StageMarkerType : uint8_t {
	Start = 0, //スタート（プレイヤーが開始・復活する位置とスロット）
	Goal = 1,  //ゴール（クリア条件がゴール到達のときだけ働く）

	Count,     //番兵（種類の数）
};

//ゴールに「同じスロットにいる」とみなす基準（判定の細かさ）
//調整値 goalSlotMatchMode（int）をこの型に読み替えて使う（Step3）
//将来「どのレイヤーでもOK」を足す時は、末尾に足して調整値の範囲と表示名を広げる
enum class GoalSlotMatchMode : uint8_t {
	ExactSlot = 0, //レイヤーとdepthが両方同じ（完全一致）
	LayerOnly = 1, //レイヤーが同じ（レイヤー一致）
};

//マーカー1個分のデータ（足元のマスとスロット）
struct StageMarkerData {
	int gridX = 0;                            //足元のマスのX（マス単位）
	int gridY = 0;                            //足元のマスのY（マス単位。上が0、下へ行くほど増える）
	LayerID layerID = LayerID::Layer_Default; //置いたレイヤー（★ゼロ初期化に頼らない。Layer_Default は 0 ではない★）
	DepthID depthID = DepthID::Depth_Middle;  //置いたdepth

	//C++20の補足：「= default」の比較演算子を書くと、全メンバを上から順に比べる == をコンパイラが自動で作ってくれる
	//（Undoの「変化があったか」の判定や、保存→読み込みの一致確認に使う）
	bool operator==(const StageMarkerData&) const = default;
};

//ステージの設定（エディタ（sceneEditor）とプレイ（StageData）がそれぞれ1つ持つ）
struct StageSettings {
	ClearConditionType clearCondition = ClearConditionType::GoalReach; //クリア条件の種類（新しいステージの初期値はゴール到達）
	std::optional<StageMarkerData> start; //スタート（無いこともある）
	std::optional<StageMarkerData> goal;  //ゴール（無いこともある）
	std::vector<StageTalkMarker> talkMarkers; //【第21週-M6 掛け合い③】会話の印（無ければ空。保存は v7 の別の記録）

	//C++20の補足：std::optional 同士の == も「両方空なら等しい／片方だけ空なら違う／両方あれば中身を比べる」として自動で使われる
	bool operator==(const StageSettings&) const = default;
};

//C++の補足：std::optional<T>（<optional>）は「Tが入っているか、空か」を表す。
//　has_value() で有るかを調べ、value() か * で中身を取る。空にする時は reset()、入れる時は代入する

//マーカーの種類から、そのマーカーを取り出す（Start → start、Goal → goal）
//（種類で分岐する所をここに集めて、呼ぶ側が if を書かずに済むようにする）
inline std::optional<StageMarkerData>& GetMarkerSlot(StageSettings& settings, StageMarkerType type) {
	return (type == StageMarkerType::Start) ? settings.start : settings.goal;
}
inline const std::optional<StageMarkerData>& GetMarkerSlot(const StageSettings& settings, StageMarkerType type) {
	return (type == StageMarkerType::Start) ? settings.start : settings.goal;
}

//マーカーの定義（種類ごとの大きさ。すべて「足元のマスからの相対」で持つ）
//★範囲の計算はすべて「足元＋この定義表」から出す★
//
//  図SG-16：占有範囲と働く範囲（行番号は上が0）
//        列: x-1   x   x+1
//  行 y-3   [░░]  [░░]  [░░]
//  行 y-2   [░░]  [▓▓]  [░░]
//  行 y-1   [░░]  [▓▓]  [░░]
//  行 y     [░░]  [▓▓]  [░░]   ← 足元(x, y)
//  ░＋▓：占有範囲（横3×縦4）　▓：ゴールの働く範囲（横1×縦3）
struct MarkerDefinition {
	int footprintLeft = 0;   //占有範囲の左端：足元から左へ何マス
	int footprintWidth = 1;  //占有範囲の幅（マス数）
	int footprintHeight = 1; //占有範囲の高さ：足元を含めて上へ何マス
	int workAreaLeft = 0;    //働く範囲の左端：足元から左へ何マス
	int workAreaWidth = 1;   //働く範囲の幅（マス数）
	int workAreaHeight = 1;  //働く範囲の高さ：足元を含めて上へ何マス
};

//マーカーの定義表（StageMarkerType の並びと同じ順。★順番を変えない★）
//新しいマーカーを足す時は、StageMarkerType に種類を足し、ここに1行足す
//C++20の補足：{ .名前 = 値 } は「指示付き初期化子」。どのメンバに何を入れたかが名前で読めるので、表の取り違えを防げる
//　（メンバの宣言順どおりに並べる必要がある）
inline constexpr MarkerDefinition MARKER_DEFINITIONS[static_cast<int>(StageMarkerType::Count)] = {
	//Start：占有 横3×縦4、働く範囲は足元（キャラが立つ位置）
	{ .footprintLeft = 1, .footprintWidth = 3, .footprintHeight = 4, .workAreaLeft = 0, .workAreaWidth = 1, .workAreaHeight = 1 },
	//Goal：占有 横3×縦4、働く範囲は真ん中の列の横1×縦3（足元から上へ3マス）
	{ .footprintLeft = 1, .footprintWidth = 3, .footprintHeight = 4, .workAreaLeft = 0, .workAreaWidth = 1, .workAreaHeight = 3 },
};

//種類から定義を引く（範囲外の値が来たらスタートの定義を返す。安全側）
inline const MarkerDefinition& GetMarkerDefinition(StageMarkerType type) {
	const int index = static_cast<int>(type);
	//範囲外なら先頭（Start）を使う
	if (index < 0 || index >= static_cast<int>(StageMarkerType::Count)) { return MARKER_DEFINITIONS[0]; }
	return MARKER_DEFINITIONS[index];
}

//マス単位の矩形（両端を含む。エディタの GridRect と同じ考え方）
//※StageSettings.h はエディタ（sceneEditor.h）を読み込まないため、ここに同じ形の型を持つ
struct MarkerGridRect {
	int x0 = 0; //左端の列
	int y0 = 0; //上端の行
	int x1 = 0; //右端の列（含む）
	int y1 = 0; //下端の行（含む）

	//そのマスが範囲の中か
	bool Contains(int x, int y) const { return (x0 <= x && x <= x1) && (y0 <= y && y <= y1); }

	//別の矩形と1マスでも重なるか
	bool Overlaps(const MarkerGridRect& other) const {
		return (x0 <= other.x1) && (other.x0 <= x1) && (y0 <= other.y1) && (other.y0 <= y1);
	}
};

//足元のマスと種類から、占有範囲のマス矩形を求める
//行番号は上が0なので、「足元から上へ高さ分」は y が減る方向
inline MarkerGridRect CalcFootprintRect(StageMarkerType type, int footX, int footY) {
	const MarkerDefinition& def = GetMarkerDefinition(type);
	MarkerGridRect rect;
	rect.x0 = footX - def.footprintLeft;           //左端：足元から左へ footprintLeft マス
	rect.x1 = rect.x0 + def.footprintWidth - 1;    //右端：左端から幅分
	rect.y1 = footY;                               //下端：足元の行
	rect.y0 = footY - (def.footprintHeight - 1);   //上端：足元から上へ高さ分
	return rect;
}
//マーカーのデータから占有範囲を求める（上の関数の省略形）
inline MarkerGridRect CalcFootprintRect(StageMarkerType type, const StageMarkerData& marker) {
	return CalcFootprintRect(type, marker.gridX, marker.gridY);
}

//足元のマスと種類から、働く範囲のマス矩形を求める
inline MarkerGridRect CalcWorkAreaRect(StageMarkerType type, int footX, int footY) {
	const MarkerDefinition& def = GetMarkerDefinition(type);
	MarkerGridRect rect;
	rect.x0 = footX - def.workAreaLeft;            //左端：足元から左へ workAreaLeft マス
	rect.x1 = rect.x0 + def.workAreaWidth - 1;     //右端：左端から幅分
	rect.y1 = footY;                               //下端：足元の行
	rect.y0 = footY - (def.workAreaHeight - 1);    //上端：足元から上へ高さ分
	return rect;
}
//マーカーのデータから働く範囲を求める（上の関数の省略形）
inline MarkerGridRect CalcWorkAreaRect(StageMarkerType type, const StageMarkerData& marker) {
	return CalcWorkAreaRect(type, marker.gridX, marker.gridY);
}

//足元のマスと種類から、占有範囲がステージ（幅 stageWidth × 高さ stageHeight）に収まるか
//エディタの配置可否・読み込み時の確認・仮ゴールの位置決めの3か所で使う
inline bool IsFootprintInsideStage(StageMarkerType type, int footX, int footY, int stageWidth, int stageHeight) {
	const MarkerGridRect rect = CalcFootprintRect(type, footX, footY);
	//4辺すべてがステージの内側にあれば収まっている
	return (0 <= rect.x0) && (rect.x1 < stageWidth) && (0 <= rect.y0) && (rect.y1 < stageHeight);
}

//レイヤー・depthが範囲内か（読み込み時の確認に使う）
inline bool IsMarkerSlotValid(const StageMarkerData& marker) {
	const int layer = static_cast<int>(marker.layerID);
	const int depth = static_cast<int>(marker.depthID);
	//どちらも 0〜(数-1) に入っていれば正しい
	return (0 <= layer && layer < static_cast<int>(LayerID::LastLayer)) &&
		(0 <= depth && depth < static_cast<int>(DepthID::LastDepth));
}

//2つのマーカーが「同じスロットで、占有範囲が重なる」か（スタートとゴールの重なりの確認に使う）
inline bool AreMarkerFootprintsOverlapping(StageMarkerType typeA, const StageMarkerData& a,
	StageMarkerType typeB, const StageMarkerData& b) {
	//別のスロットなら重ならない（占有範囲はスロットごと）
	if (a.layerID != b.layerID || a.depthID != b.depthID) { return false; }
	//同じスロットなら、占有範囲の矩形同士を比べる
	return CalcFootprintRect(typeA, a).Overlaps(CalcFootprintRect(typeB, b));
}

//マーカーの種類から、そのマーカーの占有範囲に (x, y) が入っているか（同じスロットかどうかは呼ぶ側で見る）
inline bool IsInsideMarkerFootprint(StageMarkerType type, const StageMarkerData& marker, int x, int y) {
	return CalcFootprintRect(type, marker).Contains(x, y);
}

//========================================
//【第15週-M0】表示名・キー名
//========================================

//クリア条件の表示名（プルダウン・ログ用。例："ゴール到達"）。範囲外なら "?"
const char* GetClearConditionDisplayName(ClearConditionType type);

//クリア条件のキー名（JSON用の英字。例："GoalReach"）。範囲外なら "Unknown"
const char* GetClearConditionKeyName(ClearConditionType type);

//マーカーの表示名（例："スタート"）
const char* GetMarkerDisplayName(StageMarkerType type);

//調整値 goalSlotMatchMode（int）を判定の細かさに読み替える（範囲外なら ExactSlot＝完全一致として扱う）
GoalSlotMatchMode ToGoalSlotMatchMode(int value);

//========================================
//【第15週-M0】セーブデータ v6 のステージ設定の記録
//========================================
//★全部を固定サイズの整数（int32_t）で持つ★
//　std::optional や bool をそのまま write() すると、型の大きさや詰め物（パディング）がコンパイラ次第になるため。
//　std::optional との変換は、読み書きの外（ToFileRecord / FromFileRecord）で行う
//★メンバを後から足す・並び順を変えると、既存のファイルが読めなくなる★（足す時は新しい版で別の記録にすること）
struct StageSettingsFileRecord {
	int32_t clearCondition = 0; //クリア条件の種類（ClearConditionType の値）

	int32_t hasStart = 0;   //スタートが有るか（0：無い／1：有る）
	int32_t startX = 0;     //スタートの足元のX
	int32_t startY = 0;     //スタートの足元のY
	int32_t startLayer = 0; //スタートのレイヤー（LayerID の値）
	int32_t startDepth = 0; //スタートのdepth（DepthID の値）

	int32_t hasGoal = 0;    //ゴールが有るか（0：無い／1：有る）
	int32_t goalX = 0;      //ゴールの足元のX
	int32_t goalY = 0;      //ゴールの足元のY
	int32_t goalLayer = 0;  //ゴールのレイヤー
	int32_t goalDepth = 0;  //ゴールのdepth
};

//記録の大きさが「int32_t × 11個」ぴったり（詰め物が無い）ことをコンパイル時に確かめる
static_assert(sizeof(StageSettingsFileRecord) == sizeof(int32_t) * 11,
	"StageSettingsFileRecord：詰め物が入らないよう、int32_t だけで作ること");

//ステージ設定 → ファイルの記録（保存の時に使う）
StageSettingsFileRecord ToFileRecord(const StageSettings& settings);

//ファイルの記録 → ステージ設定（読み込みの時に使う）
//・クリア条件の種類が不明なら、敵全滅として扱いログを出す
//・レイヤー・depthが範囲外のマーカーは読み捨て、理由を outWarnings に足す（ログも出す）
StageSettings FromFileRecord(const StageSettingsFileRecord& record, std::vector<std::string>& outWarnings);

//読み込み時の確認（仕様書5-3）。読み捨てたマーカーの理由を outWarnings に足す（ログも出す）
//・占有範囲がステージ（stageWidth × stageHeight）からはみ出すマーカーは読み捨てる
//・スタートとゴールが同じスロットで占有範囲が重なるなら、ゴールを読み捨てる
//※「占有範囲にブロック・敵・ギミックがある」はマスの配列が要るので、ここでは見ない（呼ぶ側がログだけ出す）
void ValidateStageSettings(StageSettings& settings, int stageWidth, int stageHeight, std::vector<std::string>& outWarnings);
