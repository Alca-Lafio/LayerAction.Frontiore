#pragma once
//このファイルが二重に読み込まれるのを防ぐおまじない

#include <string>
//FoundAssetFileの中でstd::stringを使うために必要
#include <vector>
//ExternalImageFinderの中でstd::vectorを使うために必要
#include <cstdint>
//uint32_t／uint64_tを使うために必要
#include <ctime>
//time_tを使うために必要

#include "constantFile.h"

#include "../mainHeader/AssetMetaData.h"


//フォルダ巡回1回分の結果をまとめる構造体（第10週-M1）
//「何件見つかったか」はGetFoundFiles()で分かるので、ここには巡回そのものの結果だけを入れる
struct ExternalImageScanResult
{
	//フォルダを最後まで巡回できたか
	//途中でエラーが起きてtrueにならなかった場合、「見つからなかった＝消えた」という判断はできない
	//（第10週-M3の「消えた画像の判定」は、これがtrueのときだけ行う）
	bool completed = false;

	//このスキャンで.metaを実際に書き込んだ件数
	//第10週-M3の自動監視で「自分の書き込みが次の通知を呼んでいるだけではないか」を判定するのに使う
	int metaWriteCount = 0;
};


//探索で見つかった1件分の画像ファイル情報をまとめる構造体
//外から自由に読み書きしたいだけの「データの入れ物」なのでstructにしている
struct FoundAssetFile
{
	std::string fileName; //拡張子込みのファイル名（例："sample.png"）
	std::string fullPath;  //相対パス込みのフルパス

	//int internalID = 0; //見つけたファイルのID
	// フルパスから算出した固定ID（.metaのpathHashをそのまま複製したもの）
	// 型をintからuint32_tへ変更（pathHash自体がuint32_tのため、符号の不整合を避ける）
	uint32_t internalID = 0;

	// 画像の種別（Block/Enemy/Unknown）。.metaのassetTypeを複製して持たせる
	// 他クラスがいちいち.metaを開き直さなくても種別を参照できるようにするため
	AssetType assetType = AssetType::Unknown;

	//──────── ここから下は第10週-M1で追加 ────────
	//初期値は、対応するAssetMetaHeaderのメンバと完全に同じ値にしてある
	//（「-1は未計算」という約束事を、複製先でも崩さないため）

	// 外部画像フォルダからの相対パス（例："Enemy/BR114.png"）
	// fileNameだけだと別フォルダの同名ファイルを区別できないため、一覧表示やトーストではこちらを使う
	std::string displayName;

	// .metaに記録されている画像の横幅・縦幅ピクセル数（-1は未計算）
	int imageWidth = -1;
	int imageHeight = -1;

	// .metaに記録されている当たり判定(AABB)。サイズの-1.0fは未計算を表す
	float colliderOffsetX = 0.0f;
	float colliderOffsetY = 0.0f;
	float colliderSizeX = -1.0f;
	float colliderSizeY = -1.0f;

	// .metaに「記録されている」元画像の更新日時とファイルサイズ
	// 第10週-M3の差分判定で、登録済みの情報と突き合わせるのに使う
	time_t sourceLastWriteTime = 0;
	uint64_t sourceFileSize = 0;

	//──────── ここから第11週-M4で追加 ────────
	//初期値は、対応するAssetMetaHeader（v2）のメンバと完全に同じ値にしてある

	// 最初にこの.metaが作られたときのpathHash（画像を移動しても変わらない）
	uint32_t originHash = 0;

	// マスのどこに寄せるか（PivotAnchorの値）
	int32_t pivotAnchor = static_cast<int32_t>(PivotAnchor::Bottom);

	// 寄せ位置の微調整量（マスに対する割合）
	float pivotOffsetX = 0.0f;
	float pivotOffsetY = 0.0f;

	// .metaの解決がどういう状態で終わったか（この値がOkでない画像は登録できない）
	AssetMetaResolveStatus resolveStatus = AssetMetaResolveStatus::Ok;

	// 画像ファイルの「今の」更新日時とファイルサイズ（上のsource...とは別物）
	// 壊れた画像の.metaは初回以降書き直されず記録が古いまま止まるため、
	// 第10週-M3のリトライが「前回の試行からファイルが変化したか」を見るにはこちらの生の値が要る
	time_t currentLastWriteTime = 0;
	uint64_t currentFileSize = 0;
};


//指定フォルダ内の画像ファイルを探索し、結果を保持しておくクラス
class ExternalImageFinder
{
public:
	//フォルダ以下を再帰的に探索し、m_foundFilesを作り直す関数
	//引数を省略するとconstantFile.hのEXTERNAL_IMAGE_PATHが使われる
	//folderPath   ：探索するフォルダ（末尾は"/"で終わっている前提。displayNameの切り出しに使う）
	//logDuplicates：同名ファイルの警告ログを出すか
	//               第10週-M3の自動再スキャンは毎回同じ警告が出ると邪魔なのでfalseで呼ぶ
	//createIfMissing：フォルダが存在しないとき作るか（第10週-M3）
	//               true （起動時・F5）：今までどおり作る
	//               false（自動の再スキャン）：作らず、0件・completed=trueで返す。
	//               　ユーザーがフォルダを消した／名前を変えた直後に、アプリが同じ名前の
	//               　空フォルダを勝手に作り直すとユーザーの操作を妨げるため
	//戻り値：巡回を完了できたかと、.metaを書き込んだ件数
	//【変更・第10週-M1】戻り値をvoidからExternalImageScanResultへ変更した
	//　　（既存の呼び出し元は戻り値を無視しているだけなので、そのままビルドが通る）
	ExternalImageScanResult Scan(const std::string& folderPath = EXTERNAL_IMAGE_PATH, bool logDuplicates = true,
		bool createIfMissing = true);

	//探索結果を外部から参照するための関数（コピーを避けるため参照で返す）
	const std::vector<FoundAssetFile>& GetFoundFiles() const;

	//外部から入力されたIDを元にして検索し、抽出されたデータを参照型として渡された変数に、データの有無を返り値として渡す変数
	bool FindFileByID(uint32_t id, FoundAssetFile& out) const;

private:
	//見つかったファイルの情報を溜め込んでおく箱（Scan()を通してのみ更新される）
	std::vector<FoundAssetFile> m_foundFiles;
};