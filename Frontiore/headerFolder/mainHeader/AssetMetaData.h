#pragma once

#include "../System/constantFile.h"
#include <cstdint>
#include <ctime>
#include <string>
#include <unordered_set>

#include "BlockShape.h"
//PivotAnchor（寄せ位置の列挙型。第11週-M2）を使うために必要（第11週-M4でv2の.metaに持たせる）

//アセットの型というか、アセットに設定できるブロックの種類
//後に変更が起こらないように、数値を明示しておく
//後々との整合性を取るため、数値の変更は厳禁
//追加の場合は、末尾に番号と共に追加すること
enum class AssetType {
	Unknown = 0,	// フォルダ規約に該当しない、または未判定
	Block = 1,		// asset/image/ExternalImageFolder/Block/ 配下
	Enemy = 2,		// asset/image/ExternalImageFolder/Enemy/ 配下
};

//第11週-M4：.metaのv1（第7週〜第10週の間に作られた版）のレイアウトをそのまま凍結したもの
//★この構造体の中身は今後一切変更しないこと★
//既存のディスク上の.meta（v1）は、このレイアウトそのままのバイト列で書かれているため、
//1項目でも足す・並びを変える・型を変えると、既存の.metaが正しく読めなくなる（不18）
struct AssetMetaHeaderV1 {

	// .metaファイルであることの識別用マジックナンバー
	// ロード時にこの値と一致するかを確認し、違うファイルの誤読み込みを防ぐ
	uint32_t magicNumber = ASSET_META_MAGIC_NUMBER;

	// .metaのフォーマットバージョン（凍結後のこの構造体では、常に1のまま固定する）
	int metaVersion = 1;

	// フルパスから算出したハッシュ値（主キー・internalIDの実体）
	// 生成時にその場で計算して上書きする想定のため、初期値は0で仮置き
	uint32_t pathHash = 0;

	// ファイル名のみから算出したハッシュ値（移動検知用の補助情報）
	// こちらも生成時にその場で計算して上書きする想定
	uint32_t nameHash = 0;

	// 元PNGファイルの最終更新日時（将来の差し替え検知用。今回は記録のみ）
	time_t sourceLastWriteTime = 0;

	// 元PNGファイルのサイズ（同上、差し替え検知の裏付け用）
	uint64_t sourceFileSize = 0;

	// 画像の種別（Block/Enemy/Unknown）
	AssetType assetType = AssetType::Unknown;

	// assetTypeが手動指定済みかどうか
	// trueの場合、以後フォルダ規約による自動判定で上書きしない
	bool isAssetTypeManuallySet = false;

	// 画像の横幅ピクセル数（第7週-M2用プレースホルダー）
	// -1は「まだ未計算」であることを明示するための値（0だと実際の幅0と区別できないため）
	int imageWidth = -1;

	// 画像の縦幅ピクセル数（第7週-M2用プレースホルダー、意味はimageWidthと同様）
	int imageHeight = -1;

	// 当たり判定（AABB）の中心オフセットX（第7週-M3用プレースホルダー）
	float colliderOffsetX = 0.0f;

	// 当たり判定（AABB）の中心オフセットY（第7週-M3用プレースホルダー）
	float colliderOffsetY = 0.0f;

	// 当たり判定（AABB）の幅（第7週-M3用プレースホルダー）
	// -1.0fは「まだ未計算」であることを明示するための値
	float colliderSizeX = -1.0f;

	// 当たり判定（AABB）の高さ（第7週-M3用プレースホルダー、意味はcolliderSizeXと同様）
	float colliderSizeY = -1.0f;
};

//v1凍結時点のバイト数がずれていないかを確かめる（不18）
//★offsetofではなく、必ずこのsizeofで比べること★
//　構造体の末尾には「詰め物（パディング）」が入ることがあり、最後に足した項目のoffsetofだけを見ると
//　このズレを見落とす。sizeofなら詰め物ごと含めた実際のファイルサイズと必ず一致する
static_assert(sizeof(AssetMetaHeaderV1) == 64,
	"AssetMetaHeaderV1のレイアウトが変わっています。既存のv1の.metaが読めなくなるため、このstatic_assertが失敗したらv1側を元に戻すこと");

// 外部画像1枚につき1つ生成される、.metaファイル本体のデータ構造（第11週-M4でv2に更新）
// StageSaveHeaderと同じ考え方で、構造体をまるごとバイナリで読み書きする想定
// 先頭からv1と完全に同じ並び（=AssetMetaHeaderV1と同じ項目・同じ順）にし、末尾にv2の項目を足すこと
// （読み込み側がv1のバイト列をそのままv2の前半へ流し込めるようにするため）
struct AssetMetaHeader {

	// .metaファイルであることの識別用マジックナンバー
	// ロード時にこの値と一致するかを確認し、違うファイルの誤読み込みを防ぐ
	uint32_t magicNumber = ASSET_META_MAGIC_NUMBER;

	// .metaのフォーマットバージョン（将来項目が増えた際のマイグレーション判定に使用）
	int metaVersion = Now_AssetMetaVersion;

	// フルパスから算出したハッシュ値（主キー・internalIDの実体）
	// 生成時にその場で計算して上書きする想定のため、初期値は0で仮置き
	uint32_t pathHash = 0;

	// ファイル名のみから算出したハッシュ値（移動検知用の補助情報）
	// こちらも生成時にその場で計算して上書きする想定
	uint32_t nameHash = 0;

	// 元PNGファイルの最終更新日時（将来の差し替え検知用。今回は記録のみ）
	time_t sourceLastWriteTime = 0;

	// 元PNGファイルのサイズ（同上、差し替え検知の裏付け用）
	uint64_t sourceFileSize = 0;

	// 画像の種別（Block/Enemy/Unknown）
	AssetType assetType = AssetType::Unknown;

	// assetTypeが手動指定済みかどうか
	// trueの場合、以後フォルダ規約による自動判定で上書きしない
	bool isAssetTypeManuallySet = false;

	// 画像の横幅ピクセル数（第7週-M2用プレースホルダー）
	// -1は「まだ未計算」であることを明示するための値（0だと実際の幅0と区別できないため）
	int imageWidth = -1;

	// 画像の縦幅ピクセル数（第7週-M2用プレースホルダー、意味はimageWidthと同様）
	int imageHeight = -1;

	// 当たり判定（AABB）の中心オフセットX（第7週-M3用プレースホルダー）
	float colliderOffsetX = 0.0f;

	// 当たり判定（AABB）の中心オフセットY（第7週-M3用プレースホルダー）
	float colliderOffsetY = 0.0f;

	// 当たり判定（AABB）の幅（第7週-M3用プレースホルダー）
	// -1.0fは「まだ未計算」であることを明示するための値
	float colliderSizeX = -1.0f;

	// 当たり判定（AABB）の高さ（第7週-M3用プレースホルダー、意味はcolliderSizeXと同様）
	float colliderSizeY = -1.0f;

	//────────────────────────────────────────
	//ここから第11週-M4で追加（v2）
	//────────────────────────────────────────

	// 最初にこの.metaが作られたときのpathHash（M4-3）
	// 移動を検知しても書き換えない：画像を移動してもこの値を追えば「同じ画像」だと分かる
	uint32_t originHash = 0;

	// マスのどこに寄せるか（PivotAnchorの値。既定は足元）
	int32_t pivotAnchor = static_cast<int32_t>(PivotAnchor::Bottom);

	// 寄せ位置の微調整量（マスに対する割合。既定は0）
	float pivotOffsetX = 0.0f;
	float pivotOffsetY = 0.0f;
};

// 文字列から、環境に依存しない安定した32bitハッシュ値を計算する関数
// （FNV-1aアルゴリズムの自前実装。std::hashは使わない）
// 引数：ハッシュ化したい文字列（フルパス・ファイル名のどちらでも可）
// 戻り値：計算されたハッシュ値
uint32_t CalculateStableHash32(const std::string& str);

//metaの読み込み結果を纏める為の構造体
//いわゆる、ステージデータの読み込みのあれと同じ考え方をしている
//成功の可否と中身をセットで渡すためのもの
struct AssetMetaLoadResult {
	bool success = false;			// ① 読み込みに成功したかどうか
	AssetMetaHeader header;			// ② 成功した場合の中身（失敗時はデフォルト値のまま）
};

// 指定した.metaファイルを読み込む関数
// 引数：.metaファイルそのもののフルパス
// 戻り値：読み込み結果（成否と中身）
AssetMetaLoadResult LoadAssetMeta(const std::string& metaFilePath);

// .metaファイルを書き込む関数
// 引数：.metaファイルそのもののフルパス、書き込みたい中身
// 戻り値：書き込みに成功したらtrue、失敗したらfalse
bool SaveAssetMeta(const std::string& metaFilePath, const AssetMetaHeader& header);

// 集合内で重複しないpathHashを確定させる関数
// 引数：元になるフルパス文字列、既に使用済みのpathHash集合（Scan()全体で共有する想定）
// 戻り値：重複しないことが保証されたpathHash
uint32_t ResolveUniquePathHash(const std::string& fullPath, std::unordered_set<uint32_t>& usedPathHashes);

// .metaの解決が、どういう状態で終わったかを表す列挙型（第10週-M1）
// 「.metaの中身が信用できるかどうか」を、呼び出し側が1つの値で判断できるようにするためのもの
enum class AssetMetaResolveStatus {

	// .metaの中身は画像と一致しており、画像サイズも取れている（登録してよい状態）
	Ok,

	// 画像サイズが取れない（壊れている・非対応の形式・書き込み途中など）。以前の有効な値も無い
	ImageUnreadable,

	// 画像が更新された（更新日時かサイズが変わった）が、新しい画像のサイズが取れない
	// .metaは古い値のまま据え置く（見た目と当たり所を食い違わせないため）
	StaleImageUnreadable,

	// 画像ファイル自体にアクセスできない（一覧を取った直後に消された等）。.metaには一切触れない
	FileInaccessible,
};

// .metaの解決結果をまとめて返すための構造体（第10週-M1）
// 従来はAssetMetaHeaderだけを返していたが、
// 「書き込んだか」「信用できる状態か」「今のファイルの更新日時・サイズ」も呼び出し側が必要になったため構造体にした
struct AssetMetaResolveResult {

	// 解決した.metaの中身（従来の戻り値にあたる部分）
	AssetMetaHeader header;

	// このファイルの処理で.metaを実際に書き込んだか（保存に成功したときだけtrue）
	// 第10週-M3の「自動監視の自己トリガー判定」で件数を数えるのに使う
	bool wroteMeta = false;

	// 解決がどういう状態で終わったか
	AssetMetaResolveStatus status = AssetMetaResolveStatus::Ok;

	// 画像ファイルの「今の」更新日時（.metaに記録された値とは別に持つ）
	// 壊れた画像の.metaは初回以降書き直さないため、記録側の値は古いまま止まる。
	// 第10週-M3のリトライで「前回の試行からファイルが変化したか」を見るには、こちらの生の値が要る
	time_t currentLastWriteTime = 0;

	// 画像ファイルの「今の」ファイルサイズ（用途はcurrentLastWriteTimeと同じ）
	uint64_t currentFileSize = 0;
};

// .metaの状態を解決する関数
// 新規生成・そのまま利用・移動検知後の更新・破損時の作り直しをすべてこの1関数の中で判断する
//　つまり一番使うやつ
// 引数：画像のフルパス
// 戻り値：解決結果（中身・書き込みの有無・状態・今の更新日時とサイズ）
// 【変更】ResolveAssetMetaの引数に、使用済みpathHash集合への参照を追加する
// 【変更・第10週-M1】戻り値をAssetMetaHeaderからAssetMetaResolveResultへ変更した
AssetMetaResolveResult ResolveAssetMeta(const std::string& fullPath, std::unordered_set<uint32_t>& usedPathHashes);

// フォルダ規約から、画像のassetTypeを自動判定する関数
// 引数：画像のフルパス
// 戻り値：規約に該当すればBlock/Enemy、該当しなければUnknown
AssetType DetermineAssetTypeFromFolder(const std::string& fullPath);
