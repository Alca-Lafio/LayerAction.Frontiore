#pragma once

//このファイルが担当するもの（第11週-M2。共通事項2「対応表」）：
//・PaletteSlotKind／PaletteSlot（対応表の1枠分の状態）
//・SlotFrameInfo（枠ごとの、描画に使うフレーム情報。1フレームに1回まとめて作る）
//・PaletteAssetTable（対応表本体。枠の割り当て・回収・使用数・フレーム情報の組み立てを受け持つ）
//
//第11週-M5で追加したもの：
//・PaletteAssetFileRecord（セーブデータに書く、対応表の1枠分の固定長の記録。M5-5）
//・ResolveReport（対応表の引き直しの結果。M5-8）
//・BuildFileRecords()／BuildFromLoad()（記録との相互変換。M5-5・M5-7）
//・ResolveAll()／ShowResolveToasts()（引き直しとトースト。M5-8）
//
//UndoManagerは知らない：回収してよいかの判断は、呼び出し側（sceneEditor）が
//ラムダで渡す「問い合わせ関数」に委ねる（つまずきやすい点。PaletteAssetTableとUndoManagerが
//お互いを知らずに済むようにするため）

#include <array>
#include <string>
#include <cstdint>
#include <vector>
#include <functional>

#include "EditorAssetPalette.h"
//PaletteAssetRef・ExtractFileName()を使うために必要

#include "BlockShape.h"
//BlockShape・BlockShapeInput・CalcBlockShape()を使うために必要（SlotFrameInfoで使う）

//SRVの実体はcpp側でしか使わないため、ヘッダーでは前方宣言だけにする
struct ID3D11ShaderResourceView;
//ExternalTextureManagerの実体もcpp側でのみ使う（d3d11やComPtrへの依存を広げないため）
class ExternalTextureManager;
//第11週-M4：MakeShapeInput()の引数のためだけに前方宣言する（ExternalTextureManager.hをここでincludeすると、
//BlockShape.h→AssetMetaData.h→ExternalTextureManager.h…と循環includeになってしまうため）
struct ExternalTextureEntry;

//枠の状態（共通事項2：「無し」は状態で表す。IDの値では表さない＝不62）
enum class PaletteSlotKind : int32_t {
	Unassigned = 0, //未使用
	BuiltIn = 1,    //内蔵（標準ブロック）
	External = 2,   //外部画像
};

//対応表の枠として実際に使う番号の範囲（1〜119。0番と120〜127番は使わない）
constexpr int PALETTE_SLOT_MIN = 1;
constexpr int PALETTE_SLOT_MAX = 119;

//対応表全体の配列サイズ（0番・120〜127番の未使用ぶんも込みで128）
constexpr int PALETTE_SLOT_ARRAY_SIZE = 128;

//対応表の1枠分の情報
struct PaletteSlot {
	PaletteSlotKind kind = PaletteSlotKind::Unassigned;
	uint32_t assetID = 0;     //外部画像のときだけ意味を持つ（内蔵・未使用のときは0のまま）
	uint32_t originHash = 0;  //第11週-M4以降：1件分の情報のoriginHash（画像を移動しても変わらない）
	std::string displayName;  //トースト等に出す表示名
};

//枠ごとのフレーム情報（SRV・形・欠損か・内蔵か）。描画のたびに検索しないよう、1フレームに1回まとめて作る
//★フレームをまたいで保持しないこと（第10週のルール。SRVポインタが古くなる可能性があるため）★
struct SlotFrameInfo {
	ID3D11ShaderResourceView* srv = nullptr;
	BlockShape shape;
	bool isMissing = false; //描く元の画像が無い（未使用の枠・見つからない外部画像）→第11週-M5からは欠損用の画像（srv）で描く
	bool isBuiltIn = false;
};

//========================================================================
//第11週-M5（M5-5）：セーブデータに書く、対応表の1枠分の固定長の記録
//========================================================================
//「固定長」にしている理由：バイナリファイルから件数×sizeofで一括で読めるようにするため
//（可変長の文字列を混ぜると、1件ずつ長さを読んでは進む形になり、壊れたファイルの検査もしにくい）

//表示名の欄の大きさ（バイト数。UTF-8。末尾の0を含めて260＝Windowsのパスの上限MAX_PATHと同じ値）
constexpr size_t PALETTE_ASSET_RECORD_NAME_SIZE = 260;

struct PaletteAssetFileRecord {
	int32_t slotIndex = 0;   //枠番号（1〜119）
	int32_t kind = 0;        //枠の状態（PaletteSlotKindの値。0=未使用・1=内蔵・2=外部。未使用は書き出さない）
	uint32_t assetID = 0;    //外部画像のID（.metaのpathHash）。内蔵は0
	uint32_t originHash = 0; //外部画像のoriginHash（移動しても変わらない）。内蔵は0
	char displayName[PALETTE_ASSET_RECORD_NAME_SIZE] = {}; //表示名（UTF-8。末尾は必ず0）
};

//大きさが仕様どおり（4+4+4+4+260＝276バイト）であることをコンパイル時に確かめる
//（メンバの並びや型をうっかり変えると、ここでビルドが止まる＝ファイルの互換性が壊れたことにすぐ気づける）
static_assert(sizeof(PaletteAssetFileRecord) == 276, "PaletteAssetFileRecordの大きさは276バイトでなければならない（セーブデータの互換性）");

//========================================================================
//第11週-M5（M5-8）：対応表の引き直しの結果
//========================================================================

//付け替え1件分（旧ID→新ID）
struct ResolveRebind {
	uint32_t oldID = 0;
	uint32_t newID = 0;
	std::string displayName; //付け替え後の表示名
};

//1回の引き直しの結果（トーストの文言を組み立てる材料。個々の内容はログにも出す）
struct ResolveReport {
	std::vector<ResolveRebind> rebound;  //付け替えた枠（旧ID→新ID）
	std::vector<std::string> notFound;   //見つからない画像（表示名）
	std::vector<std::string> ambiguous;  //同じファイル名の候補が複数あって付け替えられなかった画像（表示名）
};

//対応表（枠→画像）本体
class PaletteAssetTable {
public:

	//新規ステージ用に初期化する（1番の枠だけ内蔵、残りは未使用）
	void ResetForNewStage();

	//指定した画像が入っている枠を探す（無ければ-1）
	//内蔵：状態が内蔵の最初の枠／外部：状態が外部かつIDが一致する枠
	int FindSlot(const PaletteAssetRef& ref) const;

	//指定した画像が入っている枠を探し、無ければ割り当てる（探すか割り当てるかをまとめて行う）
	//usage：枠ごとの使用数（sceneEditor側が数え直したものをそのまま渡す）
	//canReclaim：その枠番号を回収してよいか問い合わせる関数
	//　　　　　　（sceneEditorが「undoManager.ContainsValue(枠番号)がfalseか」を返すラムダを渡す想定）
	//戻り値：割り当てられた枠番号（1～119）。119種類使い切っていて空きが作れないときは-1
	int FindOrAllocateSlot(
		const PaletteAssetRef& ref,
		const std::string& displayName,
		uint32_t originHash,
		const std::array<int, PALETTE_SLOT_ARRAY_SIZE>& usage,
		const std::function<bool(int)>& canReclaim);

	//マスの配列を1回走査して、枠ごとの使用数を数え直す（値が1〜119以外のマスは数えない）
	void CountUsage(const std::vector<int>& cells, std::array<int, PALETTE_SLOT_ARRAY_SIZE>& outUsage) const;

	//枠ごとのフレーム情報を、1〜119の全枠についてまとめて作る
	//builtinSrv：標準ブロックのSRV。missingSrv：欠損用の画像のSRV（Renderer::GetMissingTextureSRV()。第11週-M5）
	//textures：外部画像マネージャー
	//第11週-M5（M5-10）：1件分の情報が無い外部の枠と、未使用の枠は、missingSrvで描く（isMissing=true）
	void BuildFrameInfo(
		const ExternalTextureManager& textures,
		ID3D11ShaderResourceView* builtinSrv,
		ID3D11ShaderResourceView* missingSrv,
		std::array<SlotFrameInfo, PALETTE_SLOT_ARRAY_SIZE>& out) const;

	//枠の中身を直接参照する（表示名の取得・スポイト等に使う）。範囲外ならnullptrを返す
	const PaletteSlot* GetSlot(int slotIndex) const;

	//========================================================================
	//第11週-M5：セーブデータの記録との相互変換（M5-5・M5-7）
	//========================================================================

	//セーブデータに書く記録の配列を作る（使用数が1以上の枠だけ。内蔵・外部とも。未使用は書かない）
	//usage：枠ごとの使用数（CountUsage()で数えたもの）
	//表示名がPALETTE_ASSET_RECORD_NAME_SIZE-1バイトを超える場合は、UTF-8の文字の区切りで切り、ログを出す
	std::vector<PaletteAssetFileRecord> BuildFileRecords(const std::array<int, PALETTE_SLOT_ARRAY_SIZE>& usage) const;

	//ロードしたセーブデータから対応表を組み立てる（M5-7の7。LoadStageData()の中からだけ呼ぶ）
	//saveDataVersion：ファイルの版
	//　・4以上：recordsから作る。枠番号が1〜119でない・状態が内蔵/外部でない・同じ枠番号の2回目以降は捨ててログ
	//　　　　　 マスが「未使用」の枠を指している場合はそのままにする（描画時に欠損表示）。件数をログ
	//　・4未満：cellsで使われている枠をすべて内蔵にする。1つも無ければ新規ステージと同じ（1番だけ内蔵）
	//cells：ロードした（印の付け直し・掃除が済んだ）マスの配列
	void BuildFromLoad(int saveDataVersion, const std::vector<PaletteAssetFileRecord>& records, const std::vector<int>& cells);

	//========================================================================
	//第11週-M5（M5-8）：対応表の引き直し
	//========================================================================

	//外部の枠ごとに、次の順で1件分の情報を探し、当たったらその枠のIDを新しいものにして表示名・originHashを更新する
	//  1. IDで1件分の情報が見つかり、isMissingでない
	//  2. originHashが一致し、isMissingでないものが、ちょうど1件
	//  3. 表示名が完全に一致し、isMissingでないもの
	//  4. ファイル名（表示名の最後の区切りより後ろ）が一致し、isMissingでないものが、ちょうど1件（2件以上なら「曖昧」）
	//どれにも当たらない場合：IDで1件分の情報がある（isMissing。SRVは残っている）ならそのまま、無ければ「見つからない」。
	//記録（枠）は消さない。
	//戻り値：付け替え（旧ID→新ID）・見つからない・曖昧の一覧
	ResolveReport ResolveAll(const ExternalTextureManager& textures);

	//引き直しの結果からトーストを出す（共通事項7。1回の引き直しにつき種類ごとに1つずつまで。個々はログへ）
	//showSuccessToast：付け替えが1件以上あったとき、成功トースト「画像の紐付けを更新しました（付け替え○件）」を出すか
	//　　　　　　　　　（Ctrl+Lのように、呼び出し側が別の成功トーストを出す場合はfalseにする）
	static void ShowResolveToasts(const ResolveReport& report, bool showSuccessToast);

private:
	std::array<PaletteSlot, PALETTE_SLOT_ARRAY_SIZE> m_slots;
};

//第11週-M4（M4-12）：1件分の情報（ExternalTextureEntry）から、BlockShapeInputを組み立てる
//M2のフレーム情報・M3のプレビュー・画像の設定ウィンドウのプレビュー・M5のインゲームの形が、
//全部この1つの関数を通すことで、ピボット・透過・外接矩形の入れ忘れが起きないようにする（ステップ10のつまずきやすい点）
BlockShapeInput MakeShapeInput(const ExternalTextureEntry& entry);
