
#include "../../headerFolder/System/ExternalImageFinder.h"
//このcppに対応するヘッダー（結局さっき作ったh）

#include <filesystem>
//std::filesystem関連の機能一式を使うために必要
#include <algorithm>
//std::sort、std::transformを使うために必要
#include <cctype>
//std::tolower（小文字変換）を使うために必要
#include <unordered_set>
//pathHashの衝突検知に使うunordered_setのために必要
#include <system_error>
//std::error_codeを使うために必要（例外を投げないfilesystem関数に渡す）

#include "../../headerFolder/System/ConsoleLogger.h"
//件数ログを出すために必要（プロジェクトのパスに合わせて調整してください）


//namespaceが長いので短縮名をつけておく（このファイル内だけで有効）
namespace fs = std::filesystem;


//std::filesystem::pathを、文字化けせずにUTF-8のstd::stringへ変換するヘルパー関数
//（Windows環境ではpathが内部的にワイド文字を持っているため、単純な.string()だと
//　OS既定のロケール変換になり、ConsoleLogger側が期待するUTF-8と食い違って文字化けする。
//　ConsoleLogger.cppがやっているUTF-8→ワイド変換の、ちょうど逆方向の変換をここで行う）
static std::string ConvertPathToUtf8(const fs::path& path) {

	/*
	//区切り文字をOSのネイティブなもの（Windowsなら\）に統一してから変換する
	//make_preferred()は破壊的メンバ関数のため、いったんコピーを作ってから呼び出す
	fs::path preferredPath = path;
	preferredPath.make_preferred();

	//ワイド文字列（UTF-16）のまま取り出す
	std::wstring wide = preferredPath.wstring();
	*/

	//generic_wstring()：区切り文字を常に「/」で統一した状態のワイド文字列を取得する
	//（wstring()だとOSネイティブの区切り文字＝Windowsでは\になってしまうため、
	//　こちらを使うことでOSに関係なく/に統一される）
	std::wstring wide = path.generic_wstring();

	if (wide.empty()) {
		return std::string();
	}

	//①変換後に必要なバイト数だけを先に調べる（ConsoleLogger.cppの手法と対称的な流れ）
	int requiredSize = WideCharToMultiByte(
		CP_UTF8,        //変換先はUTF-8
		0,              //オプション無し
		wide.c_str(),
		-1,             //終端\0まで含めて自動判定
		nullptr,
		0,
		nullptr,
		nullptr
	);

	if (requiredSize <= 0) {
		return std::string();
	}

	//②必要なサイズ分のstd::stringを確保し、実際に変換する
	std::string utf8(requiredSize, '\0');
	WideCharToMultiByte(
		CP_UTF8,
		0,
		wide.c_str(),
		-1,
		utf8.data(),
		requiredSize,
		nullptr,
		nullptr
	);

	//終端\0が1文字分余分に乗るので取り除く
	if (!utf8.empty() && utf8.back() == '\0') {
		utf8.pop_back();
	}

	return utf8;
}


//巡回中の1件を調べ、対象の画像ファイルならFoundAssetFileを組み立てる内部専用のヘルパー関数（第10週-M1）
//戻り値：対象の画像ファイルだったか（falseならoutの中身は使わない）
//
//巡回ループの中に直接書かず関数に切り出したのは、
//「対象外なら何もしない」をreturnで素直に書けるようにするため。
//ループ側はincrement(ec)で自分で進める形になったので、途中でcontinueすると
//次へ進む処理ごと飛ばしてしまい、同じ場所を回り続ける
static bool TryMakeFoundAssetFile(const fs::directory_entry& entry, const std::string& folderPath,
	const std::vector<std::string>& allowedExtensions, FoundAssetFile& out) {

	std::error_code ec;

	//サブフォルダ自体はスキップし、ファイルのみを対象にする
	//（エラーコード版にしたので、権限が無い等で判定できなくても例外は飛ばない。
	//　その場合is_regular_file()はfalseを返すので、このファイルだけ飛ばすことになる＝巡回自体は続く）
	if (!entry.is_regular_file(ec)) {
		return false;
	}

	//拡張子を取得し、小文字に変換して比較する
	//（.string()ではなくConvertPathToUtf8を使うことで文字化けを防ぐ）
	std::string ext = ConvertPathToUtf8(entry.path().extension());
	std::transform(ext.begin(), ext.end(), ext.begin(),
		[](unsigned char c) { return std::tolower(c); });

	bool isAllowed = std::find(allowedExtensions.begin(), allowedExtensions.end(), ext) != allowedExtensions.end();
	if (!isAllowed) {
		return false;
	}

	//該当したのでファイル名とフルパスを詰める
	out.fileName = ConvertPathToUtf8(entry.path().filename());
	out.fullPath = ConvertPathToUtf8(entry.path());

	//displayName（外部画像フォルダからの相対パス）を作る
	//starts_with()はC++20から使える。「この文字列で始まっているか」をboolで返す
	//（それ以前はcompare()やsubstr()で書く必要があり、意図が読み取りにくかった）
	if (out.fullPath.starts_with(folderPath)) {
		//folderPathは末尾が"/"で終わっているので、切り出した結果は"Block/xxx.png"の形になる
		out.displayName = out.fullPath.substr(folderPath.size());
	}
	else {
		//想定外の呼ばれ方をした場合は、フルパスをそのまま表示名にしておく（空にはしない）
		out.displayName = out.fullPath;
	}

	return true;
}


ExternalImageScanResult ExternalImageFinder::Scan(const std::string& folderPath, bool logDuplicates, bool createIfMissing) {

	//戻り値を先に作っておく（completedはfalse始まり＝「最後まで回れていない」が既定）
	ExternalImageScanResult result;

	//前回の結果をクリアしてから再スキャンする
	m_foundFiles.clear();

	//フォルダが存在するか確認する（error_code版なので例外は投げない）
	std::error_code ec;
	bool folderExists = fs::exists(folderPath, ec);

	//存在しない場合の扱い（第10週-M3：createIfMissingで分岐する）
	if (!folderExists) {

		if (!createIfMissing) {
			//自動の再スキャンではフォルダを作り直さない。
			//「無い＝空である」ことは確実なので、0件・完了扱いで返す
			//（登録済みの画像は、この後の消えた画像の判定で「見つからない」扱いになる）
			ConsoleLogger::Log("外部画像フォルダが見つかりません。");
			result.completed = true;
			return result;
		}

		//フォルダを自動生成して、0件のまま終了する（起動時・F5）
		fs::create_directories(folderPath, ec);
		ConsoleLogger::LogF("外部画像フォルダが存在しなかったため新規作成しました。(path={})", folderPath);

		//作成できたなら「中身が空であることを確かめられた」ので、巡回は完了扱いにする
		//（作成に失敗した場合は、空なのかどうかも分からないのでfalseのまま）
		result.completed = !ec;
		return result;
	}

	//許可する拡張子の一覧（すべて小文字で統一しておく）
	const std::vector<std::string> allowedExtensions = { ".png", ".jpg", ".jpeg", ".bmp" };

	//フォルダ以下を全階層再帰的に巡回する
	//
	//【変更・第10週-M1】範囲forをやめ、イテレータを自分で進める書き方にした
	//　範囲forは内部で ++ を使うが、この ++ はエラーコード版が無く例外を投げる版しかない。
	//　つまり「始めるところだけエラーコード版、次へ進むところは例外を投げる版」という
	//　中途半端な状態だった（巡回中にフォルダが消されるとその場でクラッシュする）。
	//　increment(ec)で1件ずつ進めれば、全経路が例外を投げない形に揃う
	//
	//skip_permission_denied：アクセス権の無いフォルダに当たっても、そこで止まらず飛ばして続ける
	fs::recursive_directory_iterator it(folderPath, fs::directory_options::skip_permission_denied, ec);
	if (ec) {
		//そもそも巡回を始められなかった（completedはfalseのまま）
		ConsoleLogger::LogF("外部画像フォルダの巡回を開始できませんでした。(path={} / reason={})",
			folderPath, ec.message());
		return result;
	}

	//引数なしで作ったイテレータが「終端」を表す
	const fs::recursive_directory_iterator endIt;

	//最後まで回り切れたか（途中で中断したらfalseにする）
	bool traverseCompleted = true;

	while (it != endIt) {

		//今のエントリを調べ、対象の画像なら一覧に積む
		FoundAssetFile found;
		if (TryMakeFoundAssetFile(*it, folderPath, allowedExtensions, found)) {
			m_foundFiles.push_back(found);
		}

		//次のエントリへ進む（ここが例外を投げない版の ++ にあたる）
		it.increment(ec);
		if (ec) {
			//巡回中にフォルダが消された等。ここまでに集めた分はそのまま使うが、
			//「最後まで見た」とは言えないので完了フラグを下げて打ち切る
			ConsoleLogger::LogF("外部画像フォルダの巡回が中断されました。(reason={})", ec.message());
			traverseCompleted = false;
			break;
		}
	}

	result.completed = traverseCompleted;

	//ファイル名順にソートする
	std::sort(m_foundFiles.begin(), m_foundFiles.end(),
		[](const FoundAssetFile& a, const FoundAssetFile& b) {
			return a.fileName < b.fileName;
		});

	//IDの採番処理処理
	// スキャン全体を通して使う、pathHash重複チェック用の集合をここで1つだけ用意する
	// （ResolveAssetMeta・ResolveUniquePathHashへ参照渡しし、ファイルごとに更新していく）
	std::unordered_set<uint32_t> usedPathHashes;

	// .metaの解決処理（新規生成／そのまま利用／移動検知／作り直し）を1ファイルずつ実行する
	for (size_t i = 0; i < m_foundFiles.size(); i++) {

		//【変更・第10週-M1】ResolveAssetMeta()の戻り値がAssetMetaHeaderから構造体に変わった
		AssetMetaResolveResult metaResult = ResolveAssetMeta(m_foundFiles[i].fullPath, usedPathHashes);

		//.metaを実際に書き込んだ件数を数える（第10週-M3の自動停止の判定に使う）
		if (metaResult.wroteMeta) {
			result.metaWriteCount++;
		}

		//解決の状態は、取り除く判定にも使うので必ず先に移しておく
		m_foundFiles[i].resolveStatus = metaResult.status;

		//画像ファイル自体にアクセスできなかった場合
		//（一覧を取った直後に消された等。ResolveAssetMeta側は.metaに一切触れていない）
		//この要素はループの後でまとめて取り除くので、ここでは他の値を移さない
		if (metaResult.status == AssetMetaResolveStatus::FileInaccessible) {
			continue;
		}

		// .metaから確定した内容を、FoundAssetFile側にも複製して持たせる
		m_foundFiles[i].internalID = metaResult.header.pathHash;
		m_foundFiles[i].assetType = metaResult.header.assetType;

		m_foundFiles[i].imageWidth = metaResult.header.imageWidth;
		m_foundFiles[i].imageHeight = metaResult.header.imageHeight;

		m_foundFiles[i].colliderOffsetX = metaResult.header.colliderOffsetX;
		m_foundFiles[i].colliderOffsetY = metaResult.header.colliderOffsetY;
		m_foundFiles[i].colliderSizeX = metaResult.header.colliderSizeX;
		m_foundFiles[i].colliderSizeY = metaResult.header.colliderSizeY;

		//.metaに「記録されている」更新日時・ファイルサイズ
		m_foundFiles[i].sourceLastWriteTime = metaResult.header.sourceLastWriteTime;
		m_foundFiles[i].sourceFileSize = metaResult.header.sourceFileSize;

		//画像ファイルの「今の」更新日時・ファイルサイズ（.metaの記録とは別物）
		m_foundFiles[i].currentLastWriteTime = metaResult.currentLastWriteTime;
		m_foundFiles[i].currentFileSize = metaResult.currentFileSize;

		//第11週-M4：.metaから来るoriginHash・ピボットを複製する（4つの経路のうち1つ目。M4-4）
		m_foundFiles[i].originHash = metaResult.header.originHash;
		m_foundFiles[i].pivotAnchor = metaResult.header.pivotAnchor;
		m_foundFiles[i].pivotOffsetX = metaResult.header.pivotOffsetX;
		m_foundFiles[i].pivotOffsetY = metaResult.header.pivotOffsetY;
	}

	//アクセスできなかったファイルを、一覧からまとめて取り除く
	//ループの途中でerase()すると添字がずれるため、必ずループが終わってから消す
	//std::erase_if()はC++20から使える（条件に合う要素を全部消してくれる。<vector>に入っている）
	std::erase_if(m_foundFiles, [](const FoundAssetFile& file) {
		return file.resolveStatus == AssetMetaResolveStatus::FileInaccessible;
		});

	//同名ファイルが複数フォルダに存在していないかチェックする
	//（ソート済みなので、同名なら必ず隣り合っているはず。両方とも消さずに残し、警告ログのみ出す）
	//【変更・第10週-M1】第10週-M3の自動再スキャンでは毎回同じ警告が出て邪魔になるため、出すかどうかを選べるようにした
	if (logDuplicates) {
		for (size_t i = 1; i < m_foundFiles.size(); ++i) {
			if (m_foundFiles[i].fileName == m_foundFiles[i - 1].fileName) {
				ConsoleLogger::LogF(
					"警告：同名のファイルが複数見つかりました。(fileName={} / path1={} / path2={} / ID1={} / ID2={})",
					m_foundFiles[i].fileName,
					m_foundFiles[i - 1].fullPath,
					m_foundFiles[i].fullPath,
					m_foundFiles[i - 1].internalID,
					m_foundFiles[i].internalID
				);
			}
		}
	}

	//検出件数をログ出力する
	ConsoleLogger::LogF("外部画像フォルダのスキャンが完了しました。(検出件数={}件)", m_foundFiles.size());

	return result;
}


const std::vector<FoundAssetFile>& ExternalImageFinder::GetFoundFiles() const {
	return m_foundFiles;
}

bool ExternalImageFinder::FindFileByID(uint32_t id, FoundAssetFile& out) const {

	//ID検索なので範囲forで問題ない
	for (const auto& file : m_foundFiles) {
		//ファイルIDが入力された検索IDを同じならoutに入れてtrueを返す
		if (file.internalID == id) {
			out = file; //代入だけで返せる
			return true;
			//この場合、以降はもうやらない
		}
	}

	//ここまで通る場合はファイルが無いのでfalseを返す
	return false;
}
