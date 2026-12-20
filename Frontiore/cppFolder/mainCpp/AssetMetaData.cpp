
#include <Windows.h>
//MultiByteToWideCharを使うために必要

#include <fstream>
#include <sstream>
#include <iostream>

#include "../../headerFolder/mainHeader/AssetMetaData.h"
#include "../../headerFolder/System/ConsoleLogger.h"
#include <filesystem>
#include <chrono>
//std::chrono::clock_cast（C++20）とsystem_clockを使うために必要
//（実際は<filesystem>が内部で読み込んでいるが、使う以上は明示しておく）
#include <system_error>
//std::error_codeを使うために必要（例外を投げないfilesystem関数に渡す）
#include <vector>
//第11週-M4：.metaを大きさ判定のためいったんバイト列として丸ごと読むために必要
#include <cstring>
//第11週-M4：std::memcpy（バイト列から構造体へ写す）を使うために必要

#include "../../headerFolder/System/Texture.h" //GetImagePixelSize()を使うため
#include "../../headerFolder/mainHeader/AssetColliderCalculator.h" //CalculateInitialCollider()を使うため
#include "../../headerFolder/System/DebugFaultInjection.h" //第11週-M4：FAULT_META_SAVE_RENAMEを使うため

// UTF-8のstd::stringを、正しいstd::filesystem::pathへ変換するヘルパー関数
// （ConvertPathToUtf8の逆方向。ExternalImageFinder.cppが持つfullPath等は
// 　UTF-8のstd::stringのため、std::filesystem系の関数へ渡す前に必ずこれを通すこと）
static std::filesystem::path ConvertUtf8ToPath(const std::string& utf8Str) {

	if (utf8Str.empty()) {
		return std::filesystem::path();
	}

	// 変換後に必要な文字数だけを先に調べる
	int requiredSize = MultiByteToWideChar(
		CP_UTF8,		//変換元はUTF-8
		0,
		utf8Str.c_str(),
		-1,				//終端\0まで含めて自動判定
		nullptr,
		0
	);

	if (requiredSize <= 0) {
		return std::filesystem::path();
	}

	// 必要なサイズ分のstd::wstringを確保し、実際に変換する
	std::wstring wide(requiredSize, L'\0');
	MultiByteToWideChar(
		CP_UTF8,
		0,
		utf8Str.c_str(),
		-1,
		wide.data(),
		requiredSize
	);

	// 終端\0が1文字分余分に乗るので取り除く
	if (!wide.empty() && wide.back() == L'\0') {
		wide.pop_back();
	}

	// ワイド文字列からstd::filesystem::pathを直接構築する
	//   （fs::pathのwchar_tコンストラクタは、常にネイティブなワイド文字として正しく扱われる）
	return std::filesystem::path(wide);
}

// UTF-8のフルパス文字列から、ファイル名部分だけを取り出すヘルパー関数
// （fullPathは常に区切り文字が"/"に統一されている前提。fs::pathのロケール変換を
// 　経由しないことで、日本語ファイル名でも例外を起こさず安全に処理する）
static std::string ExtractFileNameFromFullPath(const std::string& fullPath) {

	size_t lastSlashPos = fullPath.rfind('/');

	// "/"が見つからない場合は、fullPath自体がファイル名だけとみなしてそのまま返す
	if (lastSlashPos == std::string::npos) {
		return fullPath;
	}

	// 見つかった"/"より後ろの部分だけを切り出す
	return fullPath.substr(lastSlashPos + 1);
}

// FNV-1a(32bit)の規格で決まっているオフセットベーシス（計算開始時の初期値）
constexpr uint32_t FNV_OFFSET_BASIS_32 = 2166136261u;

// FNV-1a(32bit)の規格で決まっているプライム（1バイトごとに掛ける乗数）
constexpr uint32_t FNV_PRIME_32 = 16777619u;

// 文字列から安定した32bitハッシュ値を計算する
uint32_t CalculateStableHash32(const std::string& str) {

	// まずはオフセットベーシスから計算をスタートする
	uint32_t hash = FNV_OFFSET_BASIS_32;

	// 文字列を先頭から1バイトずつ処理していく
	for (char c : str) {

		// charのまま扱うと符号拡張で値が化けることがあるため、
		// 必ずunsigned charへ変換してからXORする
		unsigned char byte = static_cast<unsigned char>(c);

		// 今の値と、今読んだ1バイトをXORする
		hash ^= static_cast<uint32_t>(byte);

		// .XOR後の値に、規格で決まったプライムを掛ける
		// （uint32_tは符号なしなのでオーバーフローしても安全に巻き戻る）
		hash *= FNV_PRIME_32;
	}

	// 文字列全体を処理し終えた後の値が、最終的なハッシュ値になる
	return hash;
}
//ここで実際に作られているハッシュ生成関数を使っていないのは、
// 制作環境が変わったタイミングなどで同じ値から生成されるハッシュ値が変わる可能性を無くすため。


// v1として読めた1件を、v2の構造体へ項目ごとに移し、追加項目を既定値で埋める内部専用のヘルパー関数（第11週-M4）
// originHashだけはpathHashにする（不40：0のままにすると、M5の引き直しの2段目が既存の画像で効かなくなる）
static AssetMetaHeader UpgradeV1ToV2(const AssetMetaHeaderV1& v1) {

	AssetMetaHeader upgraded;

	upgraded.magicNumber = v1.magicNumber;
	upgraded.metaVersion = Now_AssetMetaVersion; //読んだだけでは.metaは書き直さないが、メモリ上は現行版として扱う
	upgraded.pathHash = v1.pathHash;
	upgraded.nameHash = v1.nameHash;
	upgraded.sourceLastWriteTime = v1.sourceLastWriteTime;
	upgraded.sourceFileSize = v1.sourceFileSize;
	upgraded.assetType = v1.assetType;
	upgraded.isAssetTypeManuallySet = v1.isAssetTypeManuallySet;
	upgraded.imageWidth = v1.imageWidth;
	upgraded.imageHeight = v1.imageHeight;
	upgraded.colliderOffsetX = v1.colliderOffsetX;
	upgraded.colliderOffsetY = v1.colliderOffsetY;
	upgraded.colliderSizeX = v1.colliderSizeX;
	upgraded.colliderSizeY = v1.colliderSizeY;

	//v2で追加した項目（既定値で埋める）
	upgraded.originHash = v1.pathHash;
	upgraded.pivotAnchor = static_cast<int32_t>(PivotAnchor::Bottom);
	upgraded.pivotOffsetX = 0.0f;
	upgraded.pivotOffsetY = 0.0f;

	return upgraded;
}

AssetMetaLoadResult LoadAssetMeta(const std::string& metaFilePath) {
	//戻り値。デフォ値はsuccess = falseなので、変えないとロードが失敗していることになる
	//先に作っておくとその時点での状態を返すことが出来る
	AssetMetaLoadResult result;

	//バイナリモードでファイルを開く
	//事前のexists確認はせず、開けたかどうかで判断する
	std::ifstream ifs(ConvertUtf8ToPath(metaFilePath), std::ios::binary);

	//開けなかったら「metaが存在しない」か「metaが開けない」ってことにする
	//実際その二点になるんだろうけども、こうなった場合はこれ以降を行わずに終了する
	if (!ifs.is_open()) {
		ConsoleLogger::LogF("[AssetMeta] .metaファイルが開けませんでした：{}", metaFilePath.c_str());
		return result;
	}

	//第11週-M4：版を見て読む方式に変更。まずファイルの中身を、大きさ分だけバイト列として丸ごと読む
	//（istreambuf_iteratorで、ファイルの残り全部を一度にstd::vector<char>へ流し込む）
	std::vector<char> rawBytes((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());

	//版が1、かつ大きさがv1のsizeofと一致 → v1として読み、v2へ項目を移して足りない分を既定値で埋める
	if (rawBytes.size() == sizeof(AssetMetaHeaderV1)) {

		AssetMetaHeaderV1 loadedV1;
		std::memcpy(&loadedV1, rawBytes.data(), sizeof(loadedV1));

		if (loadedV1.magicNumber != ASSET_META_MAGIC_NUMBER || loadedV1.metaVersion != 1) {
			ConsoleLogger::LogF("[AssetMeta] マジックナンバーまたは版が一致しません（.metaではない可能性）：{}", metaFilePath.c_str());
			return result;
		}

		//読んだだけではこの.meta自体は書き直さない（v1はv1のまま）。メモリ上の値だけv2形式にして返す
		result.success = true;
		result.header = UpgradeV1ToV2(loadedV1);
		return result;
	}

	//版が2、かつ大きさがv2のsizeofと一致 → v2としてそのまま読む
	if (rawBytes.size() == sizeof(AssetMetaHeader)) {

		AssetMetaHeader loadedV2;
		std::memcpy(&loadedV2, rawBytes.data(), sizeof(loadedV2));

		if (loadedV2.magicNumber != ASSET_META_MAGIC_NUMBER || loadedV2.metaVersion != Now_AssetMetaVersion) {
			ConsoleLogger::LogF("[AssetMeta] マジックナンバーまたは版が一致しません（.metaではない可能性）：{}", metaFilePath.c_str());
			return result;
		}

		result.success = true;
		result.header = loadedV2;
		return result;
	}

	//それ以外：既知のどの版の大きさとも一致しない → 今までどおり破損扱い
	ConsoleLogger::LogF("[AssetMeta] .metaファイルの大きさが既知のどの版とも一致しません（破損の可能性）：{}（サイズ={}バイト）",
		metaFilePath.c_str(), rawBytes.size());
	return result;
}

bool SaveAssetMeta(const std::string& metaFilePath, const AssetMetaHeader& header) {

	//保存するときは必ず版の番号を現行にする（M4-2）
	AssetMetaHeader headerToSave = header;
	headerToSave.metaVersion = Now_AssetMetaVersion;

	//第11週-M4：一時ファイル（〜.meta.tmp）に書いてから入れ替える方式にした（共通事項8：不19・不64）
	std::filesystem::path targetPath = ConvertUtf8ToPath(metaFilePath);
	std::filesystem::path tmpPath = ConvertUtf8ToPath(metaFilePath + ".tmp");

	//① 一時ファイルへ書く（このブロックを抜けるとofsのデストラクタが閉じる。閉じてから成功を確かめる）
	{
		std::ofstream ofs(tmpPath, std::ios::binary);

		// 開けなかった場合は、書き込み先のフォルダが存在しない等の異常とみなして終了
		//「ファイル」が、じゃなくて「フォルダ」が無いんだと思うよ
		if (!ofs.is_open()) {
			ConsoleLogger::LogF("[AssetMeta] .metaの一時ファイルを作成できませんでした：{}", metaFilePath.c_str());
			return false;
		}

		// 構造体をまるごと一括で書き込む（StageSaveHeaderの書き込みと同じやり方）
		ofs.write(reinterpret_cast<const char*>(&headerToSave), sizeof(headerToSave));

		// 書き込み中にエラーが起きていないか確認する
		// ディスク容量不足等の異常検知
		// 特にディスク容量の問題は大事だぞぉ！！
		if (ofs.fail()) {
			ConsoleLogger::LogF("[AssetMeta] .metaの一時ファイルへの書き込みに失敗しました：{}", metaFilePath.c_str());
			ofs.close();

			std::error_code removeEc;
			std::filesystem::remove(tmpPath, removeEc);
			return false;
		}
	}

	//② 一時ファイルを本来のパスへ入れ替える（rename）
	std::error_code renameEc;

	if (FAULT_META_SAVE_RENAME) {
		//失敗注入スイッチ：_DEBUGでtrueにすると、ここをわざと失敗させられる（M4確認項目7）
		renameEc = std::make_error_code(std::errc::io_error);
	}
	else {
		std::filesystem::rename(tmpPath, targetPath, renameEc);
	}

	//③ どこかで失敗したら、一時ファイルを消してfalseを返す（元のファイルには一切触れない）
	if (renameEc) {
		ConsoleLogger::LogF("[AssetMeta] .metaの入れ替えに失敗しました：{}", metaFilePath.c_str());

		std::error_code removeEc;
		std::filesystem::remove(tmpPath, removeEc);
		return false;
	}

	// ここまで通過すれば正常に書き込めたとみなす
	return true;
}

//【第17週-M2-1】「このパスから作られうるID」として試す接尾辞の上限（#1〜#16）
//#2以上が付く確率は天文学的に低いので、余裕のある値で足りる（超えた画像は今まで通り毎回書き直しになるが、第10週-M3の自動停止で止まる）
static constexpr int MAX_PATH_HASH_SUFFIX_CHECK = 16;

//【第17週-M2-1】そのIDが、このパスから作られうるIDかを調べる関数
//（素の値 Hash(パス)、または衝突回避の Hash(パス#1)〜Hash(パス#16) のどれかと一致すれば true）
//★接尾辞の作り方は ResolveUniquePathHash() と1文字も変えないこと★（変えると同じIDを作れず、毎回「移動」扱いに戻る）
static bool IsPathHashDerivedFromPath(uint32_t pathHash, const std::string& fullPath) {

	//まず素の値と比べる（普段の画像はここで一致するので、計算は今まで通り1回で済む）
	if (pathHash == CalculateStableHash32(fullPath)) {
		return true;
	}

	//一致しなければ、衝突回避で付けたかもしれない接尾辞を順に試す
	for (int suffixCount = 1; suffixCount <= MAX_PATH_HASH_SUFFIX_CHECK; ++suffixCount) {
		std::string candidateSource = fullPath + "#" + std::to_string(suffixCount);
		if (pathHash == CalculateStableHash32(candidateSource)) {
			return true;
		}
	}

	//どれとも一致しない＝このパスのために決めたIDではない
	return false;
}

//【第17週-M2-1】失敗注入スイッチ（FAULT_FORCE_PATH_HASH_～）を効かせる画像かを調べる関数
//呼ぶ側では必ず「スイッチ && この関数」の順で書く（スイッチが false なら呼ばれず、Releaseでは丸ごと消える）
static bool IsPathHashFaultTarget(const std::string& fullPath) {

	//フルパスはPCごとに変わるので、ファイル名だけで比べる
	return ExtractFileNameFromFullPath(fullPath) == FAULT_PATH_HASH_TARGET_FILE_NAME;
}

// 重複しないpathHashを確定させる関数
uint32_t ResolveUniquePathHash(const std::string& fullPath, std::unordered_set<uint32_t>& usedPathHashes) {

	uint32_t candidateHash = CalculateStableHash32(fullPath);	// まずはそのままのフルパスで計算してみる
	int suffixCount = 0;

	//【第17週-M2-1】失敗注入スイッチ：対象の画像なら、素の値を使用済みとみなして#1から試す（_DEBUG限定・既定false）
	bool forceSkipFirst = FAULT_FORCE_PATH_HASH_COLLISION && IsPathHashFaultTarget(fullPath);

	// 既に使用済みの値と衝突している間（またはスイッチで素の値を飛ばす時）、接尾辞を変えながら計算し直す
	while (forceSkipFirst || usedPathHashes.count(candidateHash) > 0) {
		forceSkipFirst = false; //素の値を飛ばすのは最初の1回だけ（#1以降は普通に使用済みかを見る）
		suffixCount++;
		std::string candidateSource = fullPath + "#" + std::to_string(suffixCount);
		candidateHash = CalculateStableHash32(candidateSource);

		//ConsoleLogger::LogF()はstd::format（C++20）の書式なので、値を差し込む場所は{}で書く
		//（printf系の%dが混ざっていると、そこだけ文字としてそのまま出てしまい表示が崩れる）
		ConsoleLogger::LogF("[AssetMeta] pathHashの衝突を検知、再計算します：{}（試行{}回目）",
			fullPath.c_str(), suffixCount);
	}

	usedPathHashes.insert(candidateHash);	// 確定した値を、以後の重複チェック用に登録しておく
	return candidateHash;
}

// std::filesystemのファイル時刻(file_time_type)を、.metaに記録するtime_tへ変換する関数（第10週-M1）
//
//【この関数を切り出すことが、第10週-M1のステップ3で最も重要な作業】
// 新規生成側と鮮度チェック側で別々に変換処理を書くと、1文字違っただけで同じ画像でも値がずれ、
// 全画像が毎回「更新された」と判定されて起動のたびに全.metaが書き直される。
// 第10週-M3まで進むと、その書き込みがそのままフォルダ監視の自己トリガーになって止まらなくなる。
// そうならないよう、変換は必ずこの1か所だけを通す。
static time_t ConvertFileTimeToTimeT(std::filesystem::file_time_type fileTime) {

	//ファイル時計(file_clock)から、時刻の基準が違うシステム時計(system_clock)へ載せ替える
	//（clock_castはC++20で入った機能。時計の種類をまたぐ変換を型安全に行うためのもの）
	auto sysTime = std::chrono::clock_cast<std::chrono::system_clock>(fileTime);

	//system_clockの時刻を、C言語からある秒数表現(time_t)へ落とす
	return std::chrono::system_clock::to_time_t(sysTime);
}

// 画像ファイルの「今の」更新日時とファイルサイズを、例外を投げずに取得する関数（第10週-M1）
// 引数：UTF-8のフルパス、更新日時の出力先、ファイルサイズの出力先
// 戻り値：両方取れたらtrue。1つでも取れなければfalse（出力先は0のまま）
//
// 既存コードはlast_write_time()／file_size()の例外を投げる版を使っており、try/catchも無かった。
// 一覧を取った直後にファイルが消されるとその場でクラッシュするため、error_code版に統一する。
static bool TryGetSourceFileStamp(const std::string& utf8FullPath, time_t& outLastWriteTime, uint64_t& outFileSize) {

	//失敗時の値をあらかじめ入れておく（どこで戻っても呼び出し側には0が返る）
	outLastWriteTime = 0;
	outFileSize = 0;

	//UTF-8のstd::stringを直接filesystemへ渡すとロケール変換で日本語パスが壊れるため、必ず変換を通す
	std::filesystem::path path = ConvertUtf8ToPath(utf8FullPath);

	//std::filesystemの多くの関数は、最後にstd::error_codeを渡すと例外を投げずにecへ失敗を入れて返る（C++17から）
	//（std::error_codeは、エラーがあるときif(ec)でtrueとして扱える）
	std::error_code ec;

	//更新日時を取る
	auto fileTime = std::filesystem::last_write_time(path, ec);
	if (ec) {
		return false;
	}

	//ファイルサイズを取る
	auto fileSize = std::filesystem::file_size(path, ec);
	if (ec) {
		return false;
	}

	//両方取れたので、変換して出力する
	outLastWriteTime = ConvertFileTimeToTimeT(fileTime);
	outFileSize = static_cast<uint64_t>(fileSize);
	return true;
}

// 新規生成用のAssetMetaHeaderを組み立てる内部専用のヘルパー関数
//   .h側には公開せず、このcppファイル内だけで使う関数
// BuildNewAssetMetaHeaderも、集合を受け取ってpathHash計算に使うよう変更する
//【変更】BuildNewAssetMetaHeaderの、assetType決定部分を差し替える
//【変更・第10週-M1】更新日時とファイルサイズを引数で受け取るようにした
//　　この関数の中でlast_write_time()／file_size()を呼ぶのをやめ（例外を投げる版だったため）、
//　　呼び出し側がTryGetSourceFileStamp()で取った値をそのまま使う
static AssetMetaHeader BuildNewAssetMetaHeader(const std::string& fullPath, std::unordered_set<uint32_t>& usedPathHashes,
	time_t sourceLastWriteTime, uint64_t sourceFileSize) {

	AssetMetaHeader newHeader;

	// ⑦【変更】pathHashは単純計算ではなく、衝突回避付きの関数で確定させる
	newHeader.pathHash = ResolveUniquePathHash(fullPath, usedPathHashes);

	//fs::pathの.string()はロケール変換を経由し日本語パスで例外を起こすため、
	//文字列操作のみで安全なExtractFileNameFromFullPath()を使う
	newHeader.nameHash = CalculateStableHash32(ExtractFileNameFromFullPath(fullPath));

	//更新日時・ファイルサイズは、呼び出し側（ResolveAssetMetaの①）がTryGetSourceFileStamp()で
	//取得済みの値をそのまま受け取る。ここで取り直すと、
	//　・例外を投げる版の呼び出しが復活してしまう
	//　・鮮度チェック側と取得タイミングがずれ、同じ画像なのに値が食い違う
	//の2点が起きるため、必ず渡された値を使う
	newHeader.sourceLastWriteTime = sourceLastWriteTime;
	newHeader.sourceFileSize = sourceFileSize;

	//第11週-M4（M4-3）：新規作成では originHash = pathHash。寄せ位置・微調整は構造体の既定値（足元・0）のまま
	newHeader.originHash = newHeader.pathHash;

	//フォルダからアセットタイプを取得できるかを取得する
	//newHeader.assetType = AssetType::Unknown;
	newHeader.assetType = DetermineAssetTypeFromFolder(fullPath);
	newHeader.isAssetTypeManuallySet = false;	// 自動判定した場合は「手動指定していない」ことを明示しておく

	//画像の横幅・縦幅ピクセルサイズを取得する
	//失敗時はGetImagePixelSize内で-1がセットされるため、ここでは呼ぶだけでよい
	int width = -1;
	int height = -1;
	if (GetImagePixelSize(fullPath, width, height)) {
		newHeader.imageWidth = width;
		newHeader.imageHeight = height;

		//画像サイズが正しく取れた場合のみ、当たり判定の初期値も併せて計算する
		InitialColliderResult colliderResult = CalculateInitialCollider(width, height);
		newHeader.colliderOffsetX = colliderResult.offsetX;
		newHeader.colliderOffsetY = colliderResult.offsetY;
		newHeader.colliderSizeX = colliderResult.sizeX;
		newHeader.colliderSizeY = colliderResult.sizeY;
	}
	else {
		ConsoleLogger::LogF("[AssetMeta] 画像サイズの取得に失敗しました：{}", fullPath.c_str());
	}

	return newHeader;
}

// 既存の.metaに対して、⑥鮮度チェックと⑦未計算の補完を行う内部専用のヘルパー関数（第10週-M1）
//
// 通常ケース（pathHash一致）と移動検知ケースの両方から呼ばれるため、static関数として切り出してある
// 引数：
//   header  ：解決中の.metaの中身（必要なら書き換える）
//   fullPath：画像のフルパス
//   currentLastWriteTime／currentFileSize：①で取得した、画像ファイルの今の更新日時・サイズ
//   result  ：解決結果（statusをここで設定する）
// 戻り値：.metaを保存し直す必要があるか
static bool RefreshMetaIfNeeded(AssetMetaHeader& header, const std::string& fullPath,
	time_t currentLastWriteTime, uint64_t currentFileSize, AssetMetaResolveResult& result) {

	bool needsSave = false;

	//────────────────────────────────────────
	//⑥ 鮮度チェック（第10週-M1で新設）
	//　画像が上書きされたのに.metaの画像サイズ・コライダーが古いままだと、
	//　見た目と当たり所が食い違う（ピラー③の穴）。それを塞ぐための処理
	//────────────────────────────────────────
	if (header.sourceLastWriteTime != currentLastWriteTime || header.sourceFileSize != currentFileSize) {

		//画像が変わっているので、新しい画像のサイズを取りに行く
		int width = -1;
		int height = -1;
		if (GetImagePixelSize(fullPath, width, height)) {

			//取れた：画像サイズ・コライダー・更新日時・ファイルサイズをまとめて新しい値にする
			header.imageWidth = width;
			header.imageHeight = height;

			InitialColliderResult colliderResult = CalculateInitialCollider(width, height);
			header.colliderOffsetX = colliderResult.offsetX;
			header.colliderOffsetY = colliderResult.offsetY;
			header.colliderSizeX = colliderResult.sizeX;
			header.colliderSizeY = colliderResult.sizeY;

			header.sourceLastWriteTime = currentLastWriteTime;
			header.sourceFileSize = currentFileSize;

			needsSave = true;
			ConsoleLogger::LogF("[AssetMeta] 画像の更新を検知し、画像サイズとコライダーを更新しました：{}", fullPath.c_str());
		}
		else {
			//取れない：書き込み途中や破損の可能性がある
			//ここで中途半端に書き換えると「新しい見た目・古い当たり所」が生まれるため、何も変えない
			//（.metaは古い値のまま据え置き、保存もしない）
			result.status = AssetMetaResolveStatus::StaleImageUnreadable;
			ConsoleLogger::LogF("[AssetMeta] 画像が更新されましたが、新しい画像サイズを取得できませんでした（.metaは更新しません）：{}", fullPath.c_str());
		}
	}

	//────────────────────────────────────────
	//⑦ 未計算の補完（既存の処理を修正したもの）
	//　旧バージョンの.meta等で、画像サイズ・当たり判定のどちらかが未計算のまま残っている場合に埋める
	//　（第7週-M2時点で生成された.metaは、imageWidthは正常値だがcolliderSizeXが-1のまま、
	//　　というケースがあり得るため、2つの未計算判定をあえて分離してそれぞれチェックする）
	//────────────────────────────────────────

	//⑦-1 画像サイズが未計算なら、まずこちらを埋める
	if (header.imageWidth == -1 || header.imageHeight == -1) {
		int width = -1;
		int height = -1;
		if (GetImagePixelSize(fullPath, width, height)) {
			header.imageWidth = width;
			header.imageHeight = height;
			needsSave = true;
			ConsoleLogger::LogF("[AssetMeta] 画像サイズ未計算を検知し、再計算しました：{}", fullPath.c_str());
		}
		else {
			ConsoleLogger::LogF("[AssetMeta] 画像サイズの再計算に失敗しました：{}", fullPath.c_str());
		}
	}

	//⑦-2 当たり判定(AABB)が未計算なら、その時点で有効な画像サイズを使って再計算する
	//　　（⑦-1で直前に画像サイズが埋まっていれば、その新しい値がここでそのまま使われる）
	//
	//【修正点1】判定を「== -1」から「幅か高さが0以下」に変えた
	//　　　　　 計算結果が0や負になった.metaも未計算とみなして拾えるようにするため
	//【修正点2】★画像サイズが有効なときだけ再計算する
	//　　　　　 旧コードは画像サイズが-1のままでも再計算し、結果も-1のまま「保存が必要」にしていた。
	//　　　　　 つまり壊れた画像が1枚あるだけで、スキャンのたびに同じ.metaを書き続けていた。
	//　　　　　 第10週-M3のフォルダ監視と組み合わさると、その書き込みが次の監視通知を呼び、
	//　　　　　 再スキャン→書き込み→通知…と無限ループになる。ここがその原因箇所
	if (header.colliderSizeX <= 0.0f || header.colliderSizeY <= 0.0f) {

		if (header.imageWidth > 0 && header.imageHeight > 0) {
			InitialColliderResult colliderResult = CalculateInitialCollider(header.imageWidth, header.imageHeight);
			header.colliderOffsetX = colliderResult.offsetX;
			header.colliderOffsetY = colliderResult.offsetY;
			header.colliderSizeX = colliderResult.sizeX;
			header.colliderSizeY = colliderResult.sizeY;
			needsSave = true;
			ConsoleLogger::LogF("[ColliderCalc] コライダー未計算を検知し、再計算しました：{}", fullPath.c_str());
		}
		//画像サイズが無効な場合は、再計算も保存もしない（上記の無限ループ対策）
	}

	//最終的に画像サイズが埋まらなかったなら、この.metaは信用できない状態として印を付ける
	//（⑥でStaleImageUnreadableが立っている場合は、そちらの方が状況を正確に表すので優先する）
	if (header.imageWidth <= 0 || header.imageHeight <= 0) {
		if (result.status != AssetMetaResolveStatus::StaleImageUnreadable) {
			result.status = AssetMetaResolveStatus::ImageUnreadable;
		}
	}

	return needsSave;
}

// .metaの状態を解決するメイン関数
// ResolveAssetMetaも、集合を受け取り、各分岐で登録・衝突回避を行うよう変更する
//【変更・第10週-M1】戻り値を構造体化し、①ファイル情報の安全な取得と⑥⑦の処理を追加した
AssetMetaResolveResult ResolveAssetMeta(const std::string& fullPath, std::unordered_set<uint32_t>& usedPathHashes) {

	//戻り値を先に作っておく（途中でreturnしても、その時点の状態をそのまま返せる）
	AssetMetaResolveResult result;

	//────────────────────────────────────────
	//① 画像ファイルの更新日時・サイズを、例外を投げない方法で取得する
	//────────────────────────────────────────
	time_t currentLastWriteTime = 0;
	uint64_t currentFileSize = 0;
	if (!TryGetSourceFileStamp(fullPath, currentLastWriteTime, currentFileSize)) {

		//取れない＝一覧を取った直後にファイルが消された等
		//この状態で.metaを触ると、消えたファイルの情報を勝手に書き換えることになるため、一切触れずに返す
		result.status = AssetMetaResolveStatus::FileInaccessible;
		return result;
	}

	//取れた値は、.metaに記録された値とは別に結果へ持たせておく
	//（第10週-M3のリトライが「前回の試行からファイルが変化したか」を見るのに使う）
	result.currentLastWriteTime = currentLastWriteTime;
	result.currentFileSize = currentFileSize;

	// metaのパスを組み立てる（単純な文字列連結。拡張子の置き換えではない点に注意）
	std::string metaFilePath = fullPath + ".meta";

	// 現在のファイル名から、改めてハッシュ値を計算しておく（⑤の移動の判定に使う）
	//【第17週-M2-1】currentPathHash は消した（④は IsPathHashDerivedFromPath() の中で素の値を計算するため）
	uint32_t currentNameHash = CalculateStableHash32(ExtractFileNameFromFullPath(fullPath));

	//────────────────────────────────────────
	//② 既存の.metaを読み込んでみる
	//────────────────────────────────────────
	AssetMetaLoadResult loadResult = LoadAssetMeta(metaFilePath);

	//────────────────────────────────────────
	//③ metaが存在しない（または破損して読めない）→ 新規生成ケース
	//　 画像サイズが取れなくても保存する（IDを確定させるため。サイズは-1のまま）
	//────────────────────────────────────────
	if (!loadResult.success) {

		result.header = BuildNewAssetMetaHeader(fullPath, usedPathHashes, currentLastWriteTime, currentFileSize);

		//保存に成功したときだけ「書き込んだ」と記録する（M3の自己トリガー判定に使うため）
		if (SaveAssetMeta(metaFilePath, result.header)) {
			result.wroteMeta = true;
		}
		ConsoleLogger::LogF("[AssetMeta] 新規.metaを生成しました：{}", metaFilePath.c_str());

		//画像サイズが取れなかったなら、この.metaは信用できない状態
		if (result.header.imageWidth <= 0 || result.header.imageHeight <= 0) {
			result.status = AssetMetaResolveStatus::ImageUnreadable;
		}
		return result;
	}

	// ここから先は.metaの読み込みに成功したケース
	AssetMetaHeader loadedHeader = loadResult.header;

	//────────────────────────────────────────
	//④ pathHashが「このパスから作られうるID」と一致 → 通常ケース
	//　【第17週-M2-1】素の値だけでなく、衝突回避の#1〜#16も含める（「#1」付きの画像が毎回⑤に落ちて書き直されていたのを直す）
	//　　さらに、そのIDを今回のスキャンで他の画像が先に使っていたら、本当の衝突として決め直す
	//────────────────────────────────────────
	if (IsPathHashDerivedFromPath(loadedHeader.pathHash, fullPath)) {

		//失敗注入スイッチ：対象の画像なら、保存済みのIDを「他の画像が先に使った」状態にする（_DEBUG限定・既定false）
		//★1回の起動で1回だけ★（毎スキャン効くと、素の値と#1の間でIDが行ったり来たりし、.metaを書き続けるため）
		static bool hasInjectedDuplicate = false;
		if (FAULT_FORCE_PATH_HASH_DUPLICATE && !hasInjectedDuplicate && IsPathHashFaultTarget(fullPath)) {
			usedPathHashes.insert(loadedHeader.pathHash);
			hasInjectedDuplicate = true;
			ConsoleLogger::LogF("[AssetMeta] 失敗注入スイッチにより、IDを使用済みにしました（FAULT_FORCE_PATH_HASH_DUPLICATE）：{}",
				ExtractFileNameFromFullPath(fullPath));
		}

		//★登録する前に確かめる★（先に登録すると、自分自身と重複していると判断してしまう）
		if (usedPathHashes.count(loadedHeader.pathHash) == 0) {

			usedPathHashes.insert(loadedHeader.pathHash);	// 既存の値も集合へ登録しておく（書き直さない）
		}
		else {
			//別の画像が先に使っている＝本当の衝突。IDを決め直す（決めた値の登録は ResolveUniquePathHash() の中で行われる）
			loadedHeader.pathHash = ResolveUniquePathHash(fullPath, usedPathHashes);

			//決め直したIDで上書き保存（保存に成功した時だけ「書き込んだ」と記録する。⑤と同じ作法）
			if (SaveAssetMeta(metaFilePath, loadedHeader)) {
				result.wroteMeta = true;
			}
			ConsoleLogger::LogF("[AssetMeta] IDの重複を検知し、決め直しました：{}", metaFilePath.c_str());
		}
	}
	//────────────────────────────────────────
	//⑤ pathHashは不一致だが、nameHashが一致 → ファイル移動とみなす
	//────────────────────────────────────────
	else if (loadedHeader.nameHash == currentNameHash) {

		// 移動後のpathHashも、衝突回避付きの関数で確定させる
		loadedHeader.pathHash = ResolveUniquePathHash(fullPath, usedPathHashes);

		// 更新後の内容で上書き保存
		if (SaveAssetMeta(metaFilePath, loadedHeader)) {
			result.wroteMeta = true;
		}
		ConsoleLogger::LogF("[AssetMeta] ファイル移動を検知し、.metaを更新しました：{}", metaFilePath.c_str());

		//このあとの⑥⑦で保存が必要になれば、もう一度書くことになる
		//（2回書くのは「移動」と「画像の更新」が同時に起きた珍しい場合だけなので許容する）
	}
	//────────────────────────────────────────
	// 両方不一致 → ファイル名変更、または想定外の破損とみなし、新規.metaとして作り直す
	//────────────────────────────────────────
	else {
		result.header = BuildNewAssetMetaHeader(fullPath, usedPathHashes, currentLastWriteTime, currentFileSize);

		if (SaveAssetMeta(metaFilePath, result.header)) {
			result.wroteMeta = true;
		}
		ConsoleLogger::LogF("[AssetMeta] pathHash/nameHashとも不一致のため、.metaを再生成しました：{}", metaFilePath.c_str());

		if (result.header.imageWidth <= 0 || result.header.imageHeight <= 0) {
			result.status = AssetMetaResolveStatus::ImageUnreadable;
		}
		return result;
	}

	//────────────────────────────────────────
	//⑥⑦ 通常ケース・移動検知ケースに共通の処理
	//　　（鮮度チェック → 未計算の補完。必要なら保存し直す）
	//────────────────────────────────────────
	if (RefreshMetaIfNeeded(loadedHeader, fullPath, currentLastWriteTime, currentFileSize, result)) {
		if (SaveAssetMeta(metaFilePath, loadedHeader)) {
			result.wroteMeta = true;
		}
	}

	result.header = loadedHeader;
	return result;
}

// フォルダ規約から、画像のassetTypeを自動判定する
AssetType DetermineAssetTypeFromFolder(const std::string& fullPath) {

	// フルパスの中に、規約フォルダのパス文字列が含まれているかを順番に確認する
	if (fullPath.find(ASSET_FOLDER_BLOCK_PATH) != std::string::npos) {
		return AssetType::Block;
	}

	if (fullPath.find(ASSET_FOLDER_ENEMY_PATH) != std::string::npos) {
		return AssetType::Enemy;
	}

	// どの規約にも該当しなければUnknown
	return AssetType::Unknown;
}





