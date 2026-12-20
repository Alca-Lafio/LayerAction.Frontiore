#pragma once

//このファイルが担当するもの（第11週-M1）：
//・PaletteAssetRef（アクティブ画像を「内蔵か外部か」＋IDの組で覚えるための小さな構造体）
//・LibraryPanelContext（右パネルの描画に必要な情報をまとめた文脈構造体）
//・EditorAssetPalette（右パネルの描画とアクティブ画像の保持を受け持つクラス）
//
//ピラー③（エディタとアクションの直結）の入口：
//「置く前に、どの画像を置くのかが見える」ようにするためのパレットUI。
//配置そのものへの反映はM2で行うため、このクラスは今のところ「アクティブ画像を覚える」ところまでを担当する。

#include <cstdint>
//uint32_tを使うために必要
#include <string>
//std::string（第11週-M2：上のパレットのツールチップ表示名）を使うために必要
#include <vector>
//std::vector（第11週-M2：上のパレットに並べる項目一覧）を使うために必要

//SRVの実体（ID3D11ShaderResourceView）はcpp側でしか使わないため、ヘッダーでは前方宣言だけにする
//（d3d11.hをここでincludeすると、このヘッダーを見るだけのファイルにまでDirectXへの依存が波及してしまうため）
struct ID3D11ShaderResourceView;

#include "PlacementPalette.h"
//PlaceableCategory（カテゴリの列挙型。Category_Block等）を使うために必要

#include "BlockShape.h"
//PivotAnchor（寄せ位置の列挙型）を使うために必要（第11週-M4：画像の設定ウィンドウ）

//1件分の情報（ExternalTextureEntry）の実体はcpp側でのみ使う（ExternalTextureManager.hへの依存を
//ヘッダーへ広げないため）。DrawSettingsWindow()の引数の型としてだけ前方宣言する
struct ExternalTextureEntry;

//相対パス（表示名）から、最後の区切り文字（/ または \）より後ろ＝ファイル名だけを取り出す
//第11週-M1で右パネルの表示用に作ったもの。第11週-M5の対応表の引き直し（4段目：ファイル名の一致）でも
//同じ関数を共有する（別々に書くと切り方が食い違うため。M5ステップ4）
std::string ExtractFileName(const std::string& relativePath);

//パレットで選ばれているアクティブ画像を表す（共通事項2：「内蔵か外部か」とIDの組で覚える。並び順の番号では覚えない）
struct PaletteAssetRef {

	bool isBuiltIn = true; //true＝内蔵（標準ブロック）、false＝外部画像フォルダの画像
	uint32_t assetID = 0;  //外部画像のときだけ意味を持つID（内蔵のときは未使用のまま0にしておく）

	//C++20の機能：operator==をdefaultで宣言すると、メンバ同士（isBuiltIn・assetID）を
	//順番に比較する処理をコンパイラが自動で作ってくれる（isBuiltIn/assetIDの両方が一致していれば「同じ画像」）
	bool operator==(const PaletteAssetRef&) const = default;
};

//画像の一覧（DrawLibraryContents）の描画に必要な情報をまとめた文脈構造体
//パレットがsceneEditorのメンバを直接触りにいくと依存が絡むため、必要な値だけを引数として渡す形にする
//【ステージエディタの道具箱】窓の位置・大きさ（posX・posY・width・height）は消した（窓は道具箱が開く）
struct LibraryPanelContext {

	//標準ブロック（内蔵）のサムネイルに使うSRV。sceneEditor側が持つオブジェクトから渡してもらう
	ID3D11ShaderResourceView* builtinSrv = nullptr;

	//今選ばれているカテゴリ。ギミックが選ばれている状態で画像を押されたら「ブロックへ戻したい」と判断するために使う
	PlaceableCategory currentCategory = Category_Block;
};

//第11週-M2：上のパレット（このステージで使っている画像）に並べる1項目分
//PaletteAssetTable・ExternalTextureManagerには依存させず、sceneEditor側で作ってもらった値をそのまま受け取る
//（EditorAssetPaletteがPaletteAssetTableを知ると、ヘッダー同士が循環includeになってしまうため）
struct StagePaletteItem {
	PaletteAssetRef ref;                       //クリックでアクティブにする対象
	ID3D11ShaderResourceView* srv = nullptr;   //サムネイルに使うSRV
	int imageWidth = -1;
	int imageHeight = -1;
	bool isMissing = false;                    //画像が見つからない枠（赤枠・押せない）
	bool hasNoOpaqueBounds = false;            //第11週-M4：外接矩形なし＝完全に透明な画像（黄色の枠）
	std::string displayName;                   //ツールチップに出す表示名
};

//上のパレット（DrawStagePaletteStrip）の描画に必要な情報をまとめた文脈構造体
struct StagePaletteStripContext {
	std::vector<StagePaletteItem> items; //使用数1以上の枠（＋アクティブ画像の枠）。枠番号順に並べておく
	int usedCount = 0;                   //「使用中 N／119」のN
	PlaceableCategory currentCategory = Category_Block;
};

//第11週-M4：右パネル・上のパレットの描画結果（カテゴリ切り替え要求と、右クリックの検知）
struct PaletteDrawResult {
	bool wantsSwitchToBlockCategory = false; //今回のクリックで「カテゴリをブロックへ切り替えてほしい」

	//右クリックされ、かつ設定ウィンドウを開ける対象（内蔵・フォルダから消えた画像は含まない。M4-7）だったか
	bool rightClickedValid = false;
	PaletteAssetRef rightClickedRef;
};

//第11週-M4：画像の設定ウィンドウの「適用」要求（M4-8）
struct PivotApplyRequest {
	bool isValid = false; //要求が積まれているか（積まれていなければ他のメンバは意味を持たない）
	uint32_t assetID = 0;
	int32_t pivotAnchor = static_cast<int32_t>(PivotAnchor::Bottom);
	float pivotOffsetX = 0.0f;
	float pivotOffsetY = 0.0f;
};

//パレットUI（右パネル・上のパレット・画像の設定ウィンドウ）の描画と、アクティブ画像の保持を受け持つクラス
class EditorAssetPalette {
public:

	//全画像の一覧の中身を描く
	//【ステージエディタの道具箱】旧 DrawLibraryPanel。窓は開かない（道具箱の「画像」タブの中で呼ぶ）
	//戻り値：カテゴリの切り替え要求と、右クリックの検知結果
	//　　　　（パレット自身はsceneEditorのカテゴリを直接書き換えない。書き換えは呼び出し側で行う）
	PaletteDrawResult DrawLibraryContents(const LibraryPanelContext& ctx);

	//第11週-M2：上のパレット（このステージで使っている画像。64pxのサムネイルを横スクロールで並べる）を描く
	//呼び出し側（sceneEditor::PaletteUIDraw）が、既存の「PlacementPalette」ウィンドウの中で呼ぶ想定
	//（このウィンドウ自体は新設しない。既存の上のエリアの2段目にそのまま描く）
	PaletteDrawResult DrawStagePaletteStrip(const StagePaletteStripContext& ctx);

	//現在のアクティブ画像を取得する
	const PaletteAssetRef& GetActiveRef() const { return m_activeRef; }

	//アクティブ画像を外部から設定する（M2のスポイト・有効性チェック等、後のタスクで使う想定）
	void SetActiveRef(const PaletteAssetRef& ref) { m_activeRef = ref; }

	//========================================================================
	//第11週-M4：画像の設定ウィンドウ（M4-7・M4-8）
	//========================================================================

	//設定ウィンドウを開く（右クリックの受け口。標準ブロック・フォルダから消えた画像では呼ばないこと）
	//displayName・currentPivot〜：開いた瞬間の編集中の値へ写す、今の1件分の情報の値
	void OpenSettingsWindow(const PaletteAssetRef& ref, const std::string& displayName,
		int32_t currentPivotAnchor, float currentPivotOffsetX, float currentPivotOffsetY);

	//設定ウィンドウを描く（開いていなければ何もしない）
	//entry：対象の今の1件分の情報。フレームをまたいで保持しないルールのため、呼び出し側が毎回引き直して渡す
	//　　　（対象が見つからない場合はnullptrを渡してよい。M4ではそのままの扱いにする＝M5で付け替え追従を実装する）
	void DrawSettingsWindow(const ExternalTextureEntry* entry);

	//ウィンドウが開いているか
	bool IsSettingsWindowOpen() const { return m_isSettingsOpen; }

	//設定ウィンドウの対象（sceneEditorが、対象の1件分の情報を毎フレーム引き直すために使う）
	const PaletteAssetRef& GetSettingsTarget() const { return m_settingsTarget; }

	//保留中の適用要求を取り出す（無ければfalseを返す）
	//★sceneEditorのFrameUpdateからだけ呼ぶこと。Drawの中で呼ばない（第10週のルール）★
	bool TryPopApplyRequest(PivotApplyRequest& out);

	//設定ウィンドウを閉じ、処理していない適用の要求を捨てる（M4-11。sceneEditor::SceneTransから呼ぶ）
	void CloseSettingsWindowAndDiscardRequest();

	//第11週-M6（M6-3）：「パレット（右・上）で画像を押した」ことを知らせるフラグを取り出す
	//取り出すと同時にフラグは下りる（1回の押下につき1回だけtrueが返る）。
	//sceneEditorが選択モードを自動で終えるために、FrameUpdateで毎フレーム確認する
	bool ConsumeActivatedFlag();

private:

	//第11週-M6：右・上のパレットで画像が押された（アクティブ画像が書き換わった）ことを覚えておくフラグ
	bool m_activatedFlag = false;

	//アクティブ画像（最初は標準ブロック＝isBuiltIn trueのデフォルト値のまま）
	PaletteAssetRef m_activeRef;

	//第11週-M4：画像の設定ウィンドウの状態
	bool m_isSettingsOpen = false;
	PaletteAssetRef m_settingsTarget;
	std::string m_settingsDisplayName;
	int32_t m_editPivotAnchor = static_cast<int32_t>(PivotAnchor::Bottom);
	float m_editPivotOffsetX = 0.0f;
	float m_editPivotOffsetY = 0.0f;

	//保留中の「適用」要求（isValid=falseなら何も無い）
	PivotApplyRequest m_pendingApplyRequest;
};
