
#define NOMINMAX
//windows.hのmax/minマクロを無効化する（std::min/std::maxと衝突するため。cls_Camera.cppと同じ対処）
//★必ずWindows.hが読み込まれるより前（＝どのincludeよりも前）に書くこと★

#include "../../headerFolder/System/ExternalTextureManager.h"
//このcppに対応するヘッダー

#include <algorithm>
//std::sortを使うために必要
#include <chrono>
//std::chrono::steady_clock（経過時間の計測）を使うために必要
#include <format>
//std::format（C++20。{}に値を差し込んで文字列を作る）を使うために必要
#include <utility>
//std::moveを使うために必要
#include <filesystem>
//std::filesystem::absolute()（第10週-M3：F2ガイド用の絶対パス）のために必要

#include "../../headerFolder/System/Texture.h"
//TryLoadTextureFromFile()を使うために必要
#include "../../headerFolder/System/ConsoleLogger.h"
//ログを出すために必要
#include "../../headerFolder/System/ToastNotification.h"
//起動時の失敗をトーストで知らせるために必要
#include "../../headerFolder/System/constantFile.h"
//EXTERNAL_TEXTURE_MAX_PIXELを使うために必要


//========================================================================
//第10週-M3：フォルダの自動監視まわりの内部専用ヘルパー
//========================================================================

//外部画像フォルダの監視ハンドルを開く
//成功したらm_watchHandleに入れてtrueを返す。失敗したらログを出してfalseを返す
bool ExternalTextureManager::OpenWatchHandle() {

	//UTF-8のパスをワイド文字列へ変換する（Windows APIはワイド文字列を要求するため）
	std::wstring widePath = ConsoleLogger::Utf8ToWide(EXTERNAL_IMAGE_PATH);

	//サブフォルダも含めて監視する（第2引数TRUE）。
	//ファイル名・フォルダ名の変更と、最終更新日時の変化を監視対象にする
	HANDLE handle = FindFirstChangeNotificationW(
		widePath.c_str(),
		TRUE,
		FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_DIR_NAME | FILE_NOTIFY_CHANGE_LAST_WRITE
	);

	//失敗の判定はINVALID_HANDLE_VALUEかどうか（nullptrではない）
	if (handle == INVALID_HANDLE_VALUE) {
		ConsoleLogger::Log("[ExternalTexture] 画像フォルダの自動監視を開始できませんでした。");
		return false;
	}

	m_watchHandle = handle;
	return true;
}

//外部画像フォルダの監視ハンドルを閉じる
//★FindCloseChangeNotification()を使う（CloseHandle()ではない）★
void ExternalTextureManager::CloseWatchHandle() {

	if (m_watchHandle != INVALID_HANDLE_VALUE) {
		FindCloseChangeNotification(m_watchHandle);
	}

	//二重に閉じないよう、無効値へ戻しておく
	m_watchHandle = INVALID_HANDLE_VALUE;
}


void ExternalTextureManager::Init(ID3D11Device* device) {

	//① 開始時刻を記録する
	//steady_clockは「時計合わせの影響を受けない時計」で、経過時間を測るのに使う
	//（現在時刻を知りたいときはsystem_clockだが、途中で時刻が調整されると差が狂う）
	const auto startTime = std::chrono::steady_clock::now();

	//デバイスが無ければSRVを1つも作れないので、何もせずに戻る
	//（初期化済みにもしないので、この後の利用側は「未初期化」として扱われる）
	if (device == nullptr) {
		ConsoleLogger::Log("[ExternalTexture] デバイスが無いため、外部画像の読み込みを行いません。");
		return;
	}

	//第10週-M3：Rescan()内で使うため、デバイスを保存しておく（所有はしない）
	m_device = device;

	//② 外部画像フォルダをスキャンする（同名警告あり・フォルダが無ければ作る）
	//　 戻り値（巡回の完了と.meta書き込み件数）は第10週-M3で使うので、ここでは受け取らない
	m_finder.Scan();

	//③ 見つかった画像を1件ずつ、登録条件で判定していく
	int registeredCount = 0;
	int sizeOverCount = 0;
	int unreadableCount = 0;

	for (const auto& file : m_finder.GetFoundFiles()) {

		RegisterOutcome outcome = TryRegister(device, file);

		switch (outcome) {

		case RegisterOutcome::Registered:
			registeredCount++;
			break;

		case RegisterOutcome::SizeOver:
			sizeOverCount++;
			ConsoleLogger::LogF(
				"[ExternalTexture] 画像サイズが上限（{}px）を超えているため登録しませんでした：{}（{}x{}）",
				EXTERNAL_TEXTURE_MAX_PIXEL, file.displayName, file.imageWidth, file.imageHeight);

			//第10週-M3：サイズ超過はリトライ表には入れず、通知済み集合に入れる
			//（起動時の失敗はエディタに入ったときに通知済みになるため、
			//　最初の自動再スキャンで知らせ直さないようにするため）
			m_notifiedSizeOverIDs.insert_or_assign(file.internalID, SizeOverInfo{ file.displayName, false });
			break;

		case RegisterOutcome::Unreadable:
			unreadableCount++;
			ConsoleLogger::LogF(
				"[ExternalTexture] 画像を読み込めなかったため登録しませんでした：{}", file.displayName);

			//第10週-M3：起動時の失敗も、リトライ表にNotified（通知済み）で入れておく
			//（起動時の失敗はエディタに入ったときに通知するため。M3の再登録もTryRegister()を
			//　通るので、直った場合はTryRegister()の中でこの表から消える）
			{
				RetryItem item;
				item.state = RetryState::Notified;
				item.kind = FailureKind::Unreadable;
				item.displayName = file.displayName;
				item.lastLastWriteTime = file.currentLastWriteTime;
				item.lastFileSize = file.currentFileSize;
				item.unchangedFailureCount = 0;
				m_retryTable.insert_or_assign(file.internalID, item);
			}
			break;
		}
	}

	//④ 並び順リストを作る
	RebuildSortedIDs();

	//⑤ 結果をログに出す
	const auto endTime = std::chrono::steady_clock::now();

	//2つの時刻の差は「長さ」を表すdurationになるので、ミリ秒に直してから数値として取り出す
	const auto elapsedMs = std::chrono::duration_cast<std::chrono::milliseconds>(endTime - startTime).count();

	ConsoleLogger::LogF(
		"[ExternalTexture] 外部画像の読み込みが完了しました。(登録={}件 / サイズ超過={}件 / 読み込み不可={}件 / 所要時間={}ms)",
		registeredCount, sizeOverCount, unreadableCount, elapsedMs);

	//⑥ 初期化済みにする
	m_isInitialized = true;

	//第10週-M3：監視ハンドルは、読み込みとログの後に作る
	//（先に作ると、起動時のスキャンで.metaを書き込んだこと自体が通知として立ってしまい、
	//　エディタに入った瞬間に無駄な再スキャンが1回走ってしまうため）
	if (!OpenWatchHandle()) {
		m_hasWatchStartFailed = true;
	}

	//F2ガイドに出す、外部画像フォルダの絶対パスをここで一度だけ求めておく
	{
		std::error_code ec;
		std::filesystem::path absolutePath = std::filesystem::absolute(EXTERNAL_IMAGE_PATH, ec);

		if (ec) {
			//求められなかった場合は、相対パスをそのまま使う
			m_externalFolderDisplayPath = EXTERNAL_IMAGE_PATH;
		}
		else {
			//C++20から、u8string()系の関数はstd::stringではなくstd::u8stringを返すようになった
			//（中身の文字の型がcharではなくchar8_tという新しい型になったため）。
			//中身のバイト列はUTF-8のままなので、reinterpret_castで型を読み替えるだけでよい
			std::u8string u8 = absolutePath.generic_u8string();
			m_externalFolderDisplayPath = std::string(reinterpret_cast<const char*>(u8.data()), u8.size());
		}
	}
}


void ExternalTextureManager::Uninit() {

	//登録済みの画像をすべて手放す
	//中のComPtrが消えるときに自動でRelease()されるので、ここで明示的な解放は要らない
	m_entries.clear();

	//並び順リストも空にする
	m_sortedIDs.clear();

	//未登録IDの報告済み記録も空にする（第10週-M2）
	m_reportedMissingIDs.clear();

	//第10週-M3：監視ハンドルを閉じ、関連する状態をすべて初期値へ戻す
	CloseWatchHandle();
	m_hasWatchStartFailed = false;
	m_retryTable.clear();
	m_notifiedSizeOverIDs.clear();
	m_isAutoStopped = false;
	m_hasPendingNotify = false;
	m_currentIntervalSec = WATCH_BASE_INTERVAL_SECONDS;
	m_zeroDiffWriteStreak = 0;
	m_retryIntervalSec = RETRY_BASE_INTERVAL_SECONDS;
	m_hasScheduledRetry = false;
	m_device = nullptr;

	//未初期化の状態へ戻す
	m_isInitialized = false;

	//※2回呼ばれても、空のものを空にするだけなので安全
}


void ExternalTextureManager::FlushStartupNotifications() {

	//出す種類ごとに、画像名を集める入れ物を用意する
	std::vector<std::string> unreadableNames;
	std::vector<std::string> updateUnreadableNames;
	std::vector<std::string> metaInvalidNames;
	std::vector<std::string> sizeOverNames;
	std::vector<std::string> sizeOverUpdateNames;

	//m_retryTableを巡回し、通知済み（Notified）のものだけを種類ごとに振り分ける
	for (const auto& [id, item] : m_retryTable) {

		if (item.state != RetryState::Notified) {
			continue;
		}

		switch (item.kind) {
		case FailureKind::Unreadable:
			unreadableNames.push_back(item.displayName);
			break;
		case FailureKind::UpdateUnreadable:
			updateUnreadableNames.push_back(item.displayName);
			break;
		case FailureKind::MetaInvalid:
			metaInvalidNames.push_back(item.displayName);
			break;
		}
	}

	//m_notifiedSizeOverIDsを巡回し、isUpdateで振り分ける
	for (const auto& [id, info] : m_notifiedSizeOverIDs) {

		if (info.isUpdate) {
			sizeOverUpdateNames.push_back(info.displayName);
		}
		else {
			sizeOverNames.push_back(info.displayName);
		}
	}

	//unordered_map／unordered_setは巡回順が不定なので、並べ替えないと「先頭の画像名」が
	//呼ぶたびに変わってしまう。同じ状態なら同じ文言が出るよう、ここで並べておく
	std::sort(unreadableNames.begin(), unreadableNames.end());
	std::sort(updateUnreadableNames.begin(), updateUnreadableNames.end());
	std::sort(metaInvalidNames.begin(), metaInvalidNames.end());
	std::sort(sizeOverNames.begin(), sizeOverNames.end());
	std::sort(sizeOverUpdateNames.begin(), sizeOverUpdateNames.end());

	//空でないものだけ、文言を作ってトーストを出す
	if (!sizeOverNames.empty()) {
		ToastNotification::ShowFailure(BuildFailureMessageFromNames(
			std::format("画像サイズが上限（{}px）を超えています", EXTERNAL_TEXTURE_MAX_PIXEL),
			sizeOverNames));
	}
	if (!sizeOverUpdateNames.empty()) {
		ToastNotification::ShowFailure(BuildFailureMessageFromNames(
			std::format("上書きされた画像のサイズが上限（{}px）を超えています（前の画像を表示し続けます）", EXTERNAL_TEXTURE_MAX_PIXEL),
			sizeOverUpdateNames));
	}
	if (!unreadableNames.empty()) {
		ToastNotification::ShowFailure(BuildFailureMessageFromNames(
			"画像を読み込めませんでした（ファイルが壊れているか、対応していない形式です）",
			unreadableNames));
	}
	if (!updateUnreadableNames.empty()) {
		ToastNotification::ShowFailure(BuildFailureMessageFromNames(
			"上書きされた画像を読み込めませんでした（前の画像を表示し続けます）",
			updateUnreadableNames));
	}
	if (!metaInvalidNames.empty()) {
		ToastNotification::ShowFailure(BuildFailureMessageFromNames(
			"当たり判定の設定（.meta）が不正なため、前の設定を使い続けます",
			metaInvalidNames));
	}

	//第10週-M3：監視を開始できなかった場合の通知。
	//こちらは記録（bool）を消費したら毎回falseへ戻す（＝一度知らせたら二度と出ない、既存の作法どおり。
	//フォルダ監視の開始失敗は起動時の一度きりの事象で、状態として残り続けるものではないため）
	if (m_hasWatchStartFailed) {
		ToastNotification::ShowFailure("画像フォルダの自動監視を開始できませんでした（F5で手動読み込みできます）");
		m_hasWatchStartFailed = false;
	}
}


ExternalTextureManager::RegisterOutcome ExternalTextureManager::TryRegister(ID3D11Device* device, const FoundAssetFile& file) {

	//条件1：.metaの解決が正常に終わっていること
	//　　　 壊れている・更新に追従できていない画像を登録すると、
	//　　　 見た目と当たり所が食い違ったまま配置できてしまう（ピラー③）
	if (file.resolveStatus != AssetMetaResolveStatus::Ok) {
		return RegisterOutcome::Unreadable;
	}

	//条件2：コライダーの幅・高さがともに0より大きいこと
	//　　　 「見た目だけで当たり所を持たない画像」を作らないための番人
	if (file.colliderSizeX <= 0.0f || file.colliderSizeY <= 0.0f) {
		return RegisterOutcome::Unreadable;
	}

	//条件3：画像の幅・高さが上限以下であること
	//　　　 ★条件4（実際の読み込み）より先に判定する
	//　　　 .metaに記録済みのサイズで判定できるので、巨大な画像をデコードする前に弾ける
	if (file.imageWidth > EXTERNAL_TEXTURE_MAX_PIXEL || file.imageHeight > EXTERNAL_TEXTURE_MAX_PIXEL) {
		return RegisterOutcome::SizeOver;
	}

	//条件4：実際に読み込めること
	//ComPtrで受けておけば、この後どこでreturnしても自動でRelease()される
	Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> srv;
	int loadedWidth = -1;
	int loadedHeight = -1;

	//第11週-M4：透過・外接矩形も同時に求める（M4-5・M4-6のステップ6）
	TextureDecodeInfo decodeInfo;
	HRESULT hr = TryLoadTextureFromFile(device, file.fullPath, srv.GetAddressOf(), loadedWidth, loadedHeight, &decodeInfo);
	if (FAILED(hr)) {
		return RegisterOutcome::Unreadable;
	}

	//条件5：読み込んだ実際のサイズが、.metaの記録と一致すること
	//　　　 一致しない＝スキャンしてから読み込むまでの間に画像が差し替わったということ
	//　　　 このまま登録すると、新しい見た目に古いコライダーが付く
	//　　　 （読み込んだSRVはComPtrが持っているので、ここで戻れば自動的に捨てられる）
	if (loadedWidth != file.imageWidth || loadedHeight != file.imageHeight) {
		return RegisterOutcome::Unreadable;
	}

	//すべての条件を満たしたので、1件分の情報を組み立てる
	ExternalTextureEntry entry;

	//srvはもう使わないので、参照カウントを増やさずに所有権ごと移す
	entry.srv = std::move(srv);

	entry.displayName = file.displayName;
	entry.fullPath = file.fullPath;
	entry.assetType = file.assetType;

	entry.imageWidth = file.imageWidth;
	entry.imageHeight = file.imageHeight;

	entry.colliderOffsetX = file.colliderOffsetX;
	entry.colliderOffsetY = file.colliderOffsetY;
	entry.colliderSizeX = file.colliderSizeX;
	entry.colliderSizeY = file.colliderSizeY;

	entry.sourceLastWriteTime = file.sourceLastWriteTime;
	entry.sourceFileSize = file.sourceFileSize;

	//第10週-M1の時点では、出どころはフォルダのみ。消えている判定もM3から
	entry.origin = ExternalTextureOrigin::Folder;
	entry.isMissing = false;

	//第11週-M4：.metaから来る値（4つの経路のうち2つ目・4つ目：TryRegister()自体と、これを呼ぶReRegister()）
	entry.originHash = file.originHash;
	entry.pivotAnchor = file.pivotAnchor;
	entry.pivotOffsetX = file.pivotOffsetX;
	entry.pivotOffsetY = file.pivotOffsetY;

	//第11週-M4：画像から求めた値（TryRegister()／ReRegister()でだけ設定する。M4-4）
	entry.hasTransparency = decodeInfo.hasTransparency;
	entry.hasOpaqueBounds = decodeInfo.hasOpaqueBounds;
	entry.opaqueMinX = decodeInfo.opaqueMinX;
	entry.opaqueMinY = decodeInfo.opaqueMinY;
	entry.opaqueMaxX = decodeInfo.opaqueMaxX;
	entry.opaqueMaxY = decodeInfo.opaqueMaxY;

	//★判定と読み込みにすべて成功した「最後に」mapへ入れる
	//　こうしておくと、第10週-M3の登録し直しが失敗したとき、
	//　mapには手を付けずに済み、古いSRVとコライダーが揃ったまま残る
	//　insert_or_assign()は「無ければ追加、あれば上書き」（C++17から）
	m_entries.insert_or_assign(file.internalID, std::move(entry));

	//このIDが以前「未登録」として報告済みだった場合、登録された今は報告済みの意味が無いので消す
	//（無ければ何も起きない。第10週-M3の再登録もこの関数を通るため、ここに書いておけば済む）
	m_reportedMissingIDs.erase(file.internalID);

	return RegisterOutcome::Registered;
}


void ExternalTextureManager::RebuildSortedIDs() {

	//前回の並び順を捨てる
	m_sortedIDs.clear();

	//登録済みのIDをすべて集める
	//構造化束縛（C++17）で、mapのキーと値にそれぞれ名前を付けて取り出せる
	for (const auto& [id, entry] : m_entries) {
		m_sortedIDs.push_back(id);
	}

	//displayName順に並べる
	//unordered_mapは名前のとおり並び順を持たないため、表示のたびに順番が変わってしまう
	//見る側が毎回同じ順番で見られるよう、ここで明示的に並べておく
	std::sort(m_sortedIDs.begin(), m_sortedIDs.end(),
		[this](uint32_t a, uint32_t b) {
			//at()は「必ずあるもの」を取り出す書き方（無ければ例外）
			//ここで回しているIDはm_entriesから集めたものなので、必ず存在する
			return m_entries.at(a).displayName < m_entries.at(b).displayName;
		});
}


void ExternalTextureManager::AddFailure(FailureSummary& summary, const std::string& displayName) {

	//まだ1件も記録が無いときだけ、先頭の画像名として覚えておく
	if (summary.count == 0) {
		summary.firstName = displayName;
	}

	summary.count++;
}


std::string ExternalTextureManager::BuildFailureMessage(const std::string& reasonText, const FailureSummary& summary) {

	//1件も無ければ、文言そのものを作らない
	if (summary.count <= 0) {
		return std::string();
	}

	//「理由：先頭の画像名」までは共通
	std::string message = reasonText + "：" + summary.firstName;

	//2件以上あるときだけ、残りの件数を添える
	if (summary.count >= 2) {
		message += " 他" + std::to_string(summary.count - 1) + "件";
	}

	return message;
}


std::string ExternalTextureManager::BuildFailureMessageFromNames(const std::string& reasonText, const std::vector<std::string>& names) {

	//1件も無ければ、文言そのものを作らない
	if (names.empty()) {
		return std::string();
	}

	//「理由：先頭の画像名」までは共通
	//呼び出し側でdisplayName順に並べてあるので、先頭は毎回同じ名前になる
	std::string message = reasonText + "：" + names.front();

	//2件以上あるときだけ、残りの件数を添える
	if (names.size() >= 2) {
		message += " 他" + std::to_string(names.size() - 1) + "件";
	}

	return message;
}


//========================================================================
//第10週-M2：マネージャーの取得用の公開関数
//========================================================================

ID3D11ShaderResourceView* ExternalTextureManager::GetSRV(uint32_t id) {

	//未初期化なら何も無いので、ログも出さずにnullptrを返す
	if (!m_isInitialized) {
		return nullptr;
	}

	auto it = m_entries.find(id);
	if (it != m_entries.end()) {
		//登録済み。ComPtrの中の生ポインタを返す（所有権は渡さない）
		return it->second.srv.Get();
	}

	//未登録：このIDでまだログを出していなければ出す
	//unordered_set::insert()は「入れたもの（イテレータ）」と「新しく入ったか（bool）」の組を返す。
	//構造化束縛（C++17）で受け取り、boolがtrue（＝今回初めて入った）のときだけログを出せば、
	//「探す」と「入れる」を1回で済ませられる
	auto [iter, inserted] = m_reportedMissingIDs.insert(id);
	if (inserted) {
		ConsoleLogger::LogF(
			"[ExternalTexture] 登録されていない画像IDが要求されました（以後このIDでは出しません）：{}", id);
	}

	return nullptr;
}


const ExternalTextureEntry* ExternalTextureManager::FindEntry(uint32_t id) const {

	//未初期化なら何も無い
	if (!m_isInitialized) {
		return nullptr;
	}

	auto it = m_entries.find(id);
	if (it == m_entries.end()) {
		//見つからないのは普通のことなので、ログは出さない
		//（GetSRV()と違い、こちらは「あるかどうか調べる」用途のため）
		return nullptr;
	}

	//mapの値部分（ExternalTextureEntry）のアドレスを返す
	return &it->second;
}


const std::vector<uint32_t>& ExternalTextureManager::GetSortedIDs() const {
	return m_sortedIDs;
}


//========================================================================
//第10週-M3：差分の判定・反映・リトライ表・トースト・ログ
//========================================================================

//失敗をリトライ表へ記録する（仕様書§7.2のとおり）
void ExternalTextureManager::RecordFailure(uint32_t id, const FoundAssetFile& file, FailureKind kind, RescanStats& stats) {

	auto it = m_retryTable.find(id);

	if (it == m_retryTable.end()) {
		//表に無い：初めて失敗した画像として追加する
		RetryItem item;
		item.state = RetryState::Retrying;
		item.kind = kind;
		item.displayName = file.displayName;
		item.lastLastWriteTime = file.currentLastWriteTime;
		item.lastFileSize = file.currentFileSize;
		item.unchangedFailureCount = 0;
		m_retryTable.insert_or_assign(id, item);

		//初めて失敗状態になった画像だけを「新しい失敗」として数える
		//（同期ソフトが壊れた画像を触り続けると毎回失敗するが、それを毎回数えると
		//　差分ありと判定され続け、間隔延長が毎回リセットされて高頻度の再スキャンが止まらなくなる）
		stats.newFailures++;
		return;
	}

	RetryItem& existing = it->second;
	existing.kind = kind;
	existing.displayName = file.displayName;

	const bool unchanged = (existing.lastLastWriteTime == file.currentLastWriteTime)
		&& (existing.lastFileSize == file.currentFileSize);

	if (existing.state == RetryState::Retrying) {

		if (unchanged) {
			//変化の無い失敗が続いている
			existing.unchangedFailureCount++;

			if (existing.unchangedFailureCount >= RETRY_MAX_FAILURE_COUNT) {
				//諦めて通知済みにする
				existing.state = RetryState::Notified;

				switch (kind) {
				case FailureKind::Unreadable:
					AddFailure(stats.unreadable, existing.displayName);
					break;
				case FailureKind::UpdateUnreadable:
					AddFailure(stats.updateUnreadable, existing.displayName);
					break;
				case FailureKind::MetaInvalid:
					AddFailure(stats.metaInvalid, existing.displayName);
					break;
				}
			}
		}
		else {
			//書き込み中と判断し、回数は増やさず値だけ更新する
			existing.lastLastWriteTime = file.currentLastWriteTime;
			existing.lastFileSize = file.currentFileSize;
			stats.hasChangingRetry = true;
		}
	}
	else {
		//Notified：今の値が前回と違えば、ユーザーが直した可能性があるのでRetrying・回数0に戻す
		//（一致していれば通知済みのままで何もしない）
		if (!unchanged) {
			existing.state = RetryState::Retrying;
			existing.lastLastWriteTime = file.currentLastWriteTime;
			existing.lastFileSize = file.currentFileSize;
			existing.unchangedFailureCount = 0;
		}
	}
}


//スキャン結果1件ごとの判定（仕様書§6.2のとおり）
void ExternalTextureManager::ProcessFoundFile(ID3D11Device* device, const FoundAssetFile& file, RescanStats& stats) {

	auto it = m_entries.find(file.internalID);

	if (it != m_entries.end()) {
		//────────── 登録済みの場合 ──────────
		ExternalTextureEntry& entry = it->second;

		//① フォルダから消えていた印が付いている、またはパスが違う（移動）→ 登録し直す
		if (entry.isMissing || entry.fullPath != file.fullPath) {
			ReRegister(device, file, stats);
			return;
		}

		//② 更新に追従できなかった（新しい画像のサイズが取れない）→ 何も変えずリトライ表へ
		if (file.resolveStatus == AssetMetaResolveStatus::StaleImageUnreadable) {
			RecordFailure(file.internalID, file, FailureKind::UpdateUnreadable, stats);
			return;
		}

		//③ .metaの更新日時・ファイルサイズが、1件分の情報と違う → 登録し直す
		if (entry.sourceLastWriteTime != file.sourceLastWriteTime || entry.sourceFileSize != file.sourceFileSize) {
			ReRegister(device, file, stats);
			return;
		}

		//④ 画像サイズかコライダーかピボットが、1件分の情報と違う（.metaのみ変更）
		//　 float の比較：.metaファイルから読んだ値をそのまま比べるので、==／!=で比べてよい
		//　 第11週-M4（不1）：ピボットの3項目もこの判定に加えた
		const bool sizeChanged = (entry.imageWidth != file.imageWidth) || (entry.imageHeight != file.imageHeight);
		const bool colliderChanged =
			(entry.colliderOffsetX != file.colliderOffsetX) || (entry.colliderOffsetY != file.colliderOffsetY) ||
			(entry.colliderSizeX != file.colliderSizeX) || (entry.colliderSizeY != file.colliderSizeY);
		const bool pivotChanged =
			(entry.pivotAnchor != file.pivotAnchor) ||
			(entry.pivotOffsetX != file.pivotOffsetX) || (entry.pivotOffsetY != file.pivotOffsetY);

		if (sizeChanged || colliderChanged || pivotChanged) {

			//コライダーが有効（幅・高さとも0より大きい）なら、値だけ更新する。SRVは作り直さない
			if (file.colliderSizeX > 0.0f && file.colliderSizeY > 0.0f) {
				entry.imageWidth = file.imageWidth;
				entry.imageHeight = file.imageHeight;
				entry.colliderOffsetX = file.colliderOffsetX;
				entry.colliderOffsetY = file.colliderOffsetY;
				entry.colliderSizeX = file.colliderSizeX;
				entry.colliderSizeY = file.colliderSizeY;

				//第11週-M4：.metaから来る値だけを書き写す（経路3。透過・外接矩形は画像由来なのでここでは触らない）
				entry.originHash = file.originHash;
				entry.pivotAnchor = file.pivotAnchor;
				entry.pivotOffsetX = file.pivotOffsetX;
				entry.pivotOffsetY = file.pivotOffsetY;

				stats.changed++;
				stats.metaOnly++;
			}
			else {
				//無効なら、何も変えず「.metaの値が不正」の失敗として扱う
				RecordFailure(file.internalID, file, FailureKind::MetaInvalid, stats);
			}
			return;
		}

		//⑤ どれにも当たらない：変化なし。ただしリトライ表に残っていれば消す（直ったため）
		m_retryTable.erase(file.internalID);
		return;
	}

	//────────── 未登録の場合 ──────────
	RegisterOutcome outcome = TryRegister(device, file);

	switch (outcome) {

	case RegisterOutcome::Registered:
		stats.added++;
		m_retryTable.erase(file.internalID);
		m_notifiedSizeOverIDs.erase(file.internalID);
		break;

	case RegisterOutcome::SizeOver: {
		//リトライ表には入れず、すぐに通知の対象にする（書き込み中でもサイズは変わらないため）。
		//ただし通知済みのIDは覚えておき、二度目以降は通知せず「新しい失敗」にも数えない
		//（置きっぱなしの大きすぎる画像で、フォルダが変わるたびにトーストと間隔延長リセットが
		//　起きるのを防ぐため）
		//insert_or_assign()はunordered_set::insert()と同様、「新しく入ったか」を表すboolを返す
		auto [iter, inserted] = m_notifiedSizeOverIDs.insert_or_assign(file.internalID, SizeOverInfo{ file.displayName, false });
		if (inserted) {
			AddFailure(stats.sizeOver, file.displayName);
			stats.newFailures++;
		}
		break;
	}

	case RegisterOutcome::Unreadable:
		RecordFailure(file.internalID, file, FailureKind::Unreadable, stats);
		break;
	}
}


//登録し直す（仕様書§6.4のとおり。第10週追加修正でSizeOverを専用扱いに分ける）
void ExternalTextureManager::ReRegister(ID3D11Device* device, const FoundAssetFile& file, RescanStats& stats) {

	RegisterOutcome outcome = TryRegister(device, file);

	//★TryRegister()は全ての判定・読み込みに成功した最後にmapへ入れる。
	//　失敗した場合はmapに一切触れないため、古い1件分の情報（SRVとコライダー）がそのまま残る。
	//　ここで古いものを消したりしないこと（古い見た目のまま使い続けさせるのが狙い）

	switch (outcome) {

	case RegisterOutcome::Registered:
		stats.changed++;
		m_retryTable.erase(file.internalID);
		break;

	case RegisterOutcome::SizeOver: {
		//サイズ超過は、ファイルの書き込みが途中かどうかに関係なく確定する。
		//何度試しても結果は変わらないため、リトライ表には入れず新規追加と同じ扱いにする
		m_retryTable.erase(file.internalID);
		auto [iter, inserted] = m_notifiedSizeOverIDs.insert_or_assign(file.internalID, SizeOverInfo{ file.displayName, true });
		if (inserted) {
			AddFailure(stats.sizeOverUpdate, file.displayName);
			stats.newFailures++;
		}
		break;
	}

	case RegisterOutcome::Unreadable:
		RecordFailure(file.internalID, file, FailureKind::UpdateUnreadable, stats);
		break;
	}
}


//消えた画像の判定（仕様書§6.3のとおり。スキャンが最後まで巡回できたときだけ呼ぶ）
void ExternalTextureManager::MarkMissingEntries(const std::vector<FoundAssetFile>& found, RescanStats& stats) {

	//スキャン結果のIDを集合に集める（1件ずつ一覧を探すと遅いため）
	std::unordered_set<uint32_t> foundIDs;
	foundIDs.reserve(found.size());
	for (const FoundAssetFile& file : found) {
		foundIDs.insert(file.internalID);
	}

	//登録済みのうち、フォルダ由来・まだ消えている印が無い・スキャン結果に無いものへ印を付ける
	//（SRVは残すので、配置済みブロックの見た目は保たれる）
	for (auto& [id, entry] : m_entries) {
		if (entry.origin != ExternalTextureOrigin::Folder) {
			continue;
		}
		if (entry.isMissing) {
			continue;
		}
		if (foundIDs.count(id) > 0) {
			continue;
		}

		entry.isMissing = true;
		stats.missing++;
	}

	//リトライ表・サイズ超過の通知済み集合から、スキャン結果に無いものを消す（ファイルが消えたため）
	//std::erase_if()はunordered_map／unordered_setにも使える（C++20）
	std::erase_if(m_retryTable, [&foundIDs](const auto& pair) {
		return foundIDs.count(pair.first) == 0;
		});
	std::erase_if(m_notifiedSizeOverIDs, [&foundIDs](const auto& pair) {
		return foundIDs.count(pair.first) == 0;
		});
}


//成功系トーストの文言を組み立てる（仕様書§9.1のとおり）
std::string ExternalTextureManager::BuildSuccessMessage(const RescanStats& stats, int retryingCount, bool isManual) {

	std::vector<std::string> parts;

	if (stats.added > 0) {
		parts.push_back(std::format("追加{}件", stats.added));
	}
	if (stats.changed > 0) {
		parts.push_back(std::format("変更{}件", stats.changed));
	}
	if (stats.missing > 0) {
		parts.push_back(std::format("見つからない{}件", stats.missing));
	}
	//「読み込み待ち」は手動（F5）のときだけ加える
	if (isManual && retryingCount > 0) {
		parts.push_back(std::format("読み込み待ち{}件", retryingCount));
	}

	//何も無ければ空文字列（呼び出し側で「変更なし」等の扱いを判断する）
	if (parts.empty()) {
		return std::string();
	}

	std::string message = "画像を更新しました：";
	for (size_t i = 0; i < parts.size(); i++) {
		if (i > 0) {
			message += "／";
		}
		message += parts[i];
	}

	//「見つからない」が1件以上のときは、末尾に補足を付ける
	if (stats.missing > 0) {
		message += "（見つからない画像の表示は維持されます）";
	}

	return message;
}


//第11週-M4ステップ0（作9）で確認済み：この関数は「探す→差分の反映」までを1回の呼び出し内で完結させており、
//フレームをまたいで途中の状態を持たない（UpdateWatch()・ManualRescan()のどちらから呼ばれても同期的に完了する）。
//そのため、M4-8の適用処理（ApplyPivotEdit）を「スキャン中でないときだけ」に絞る特別な条件は不要と判断した
//再スキャン本体（仕様書§1.2のとおり）
ExternalTextureManager::RescanResult ExternalTextureManager::Rescan(RescanTrigger trigger) {

	RescanResult result;

	//① Finderでスキャンする
	//　 同名警告とフォルダの自動作成は、手動（F5）のときだけ行う
	const bool isManual = (trigger == RescanTrigger::Manual);
	result.scanResult = m_finder.Scan(EXTERNAL_IMAGE_PATH, /*logDuplicates=*/isManual, /*createIfMissing=*/isManual);

	RescanStats& stats = result.stats;

	//② スキャン結果を1件ずつ判定する
	for (const FoundAssetFile& file : m_finder.GetFoundFiles()) {
		ProcessFoundFile(m_device, file, stats);
	}

	//③ 巡回が完了しているときだけ、消えた画像を判定する
	if (result.scanResult.completed) {
		MarkMissingEntries(m_finder.GetFoundFiles(), stats);
	}

	//④ 並び順リストを作り直す
	RebuildSortedIDs();

	//第11週-M4（M4-6）：追加・変更（.metaのみの変更を含む）・消えた画像の変化が1件以上あれば、
	//中身が変わるたびに増える番号を1増やす（「新しい失敗」だけの場合は中身自体は変わっていないので含めない）
	if ((stats.added + stats.changed + stats.missing) > 0) {
		m_contentVersion++;
	}

	//⑤ 最後の再スキャン時刻を更新する
	m_lastRescanTime = Clock::now();

	//⑥ 失敗系トースト（理由ごとに分ける）
	if (stats.sizeOver.count > 0) {
		ToastNotification::ShowFailure(BuildFailureMessage(
			std::format("画像サイズが上限（{}px）を超えています", EXTERNAL_TEXTURE_MAX_PIXEL),
			stats.sizeOver));
	}
	if (stats.sizeOverUpdate.count > 0) {
		ToastNotification::ShowFailure(BuildFailureMessage(
			std::format("上書きされた画像のサイズが上限（{}px）を超えています（前の画像を表示し続けます）", EXTERNAL_TEXTURE_MAX_PIXEL),
			stats.sizeOverUpdate));
	}
	if (stats.unreadable.count > 0) {
		ToastNotification::ShowFailure(BuildFailureMessage(
			"画像を読み込めませんでした（ファイルが壊れているか、対応していない形式です）",
			stats.unreadable));
	}
	if (stats.updateUnreadable.count > 0) {
		ToastNotification::ShowFailure(BuildFailureMessage(
			"上書きされた画像を読み込めませんでした（前の画像を表示し続けます）",
			stats.updateUnreadable));
	}
	if (stats.metaInvalid.count > 0) {
		ToastNotification::ShowFailure(BuildFailureMessage(
			"当たり判定の設定（.meta）が不正なため、前の設定を使い続けます",
			stats.metaInvalid));
	}

	//⑦ 成功系トースト
	const int retryingCount = static_cast<int>(std::count_if(m_retryTable.begin(), m_retryTable.end(),
		[](const auto& pair) { return pair.second.state == RetryState::Retrying; }));

	std::string successMessage = BuildSuccessMessage(stats, retryingCount, isManual);

	if (!successMessage.empty()) {
		ToastNotification::ShowSuccess(successMessage);
	}
	else if (isManual
		&& stats.sizeOver.count == 0 && stats.sizeOverUpdate.count == 0 && stats.unreadable.count == 0
		&& stats.updateUnreadable.count == 0 && stats.metaInvalid.count == 0) {
		//手動で、成功系が空で、失敗も0件なら「変更なし」
		//（失敗が1件でもあった手動の再スキャンでは、この文言は出さない）
		ToastNotification::ShowSuccess("画像の再読み込みが完了しました（変更なし）");
	}

	//⑧ ログ
	ConsoleLogger::LogF(
		"[ExternalTexture] 再スキャン完了。(きっかけ={} / 完了={} / 追加={} / 変更={} / .metaのみ={} / "
		"見つからない={} / 新しい失敗={} / .meta書き込み={}件 / 現在の間隔={}秒)",
		static_cast<int>(trigger), result.scanResult.completed, stats.added, stats.changed, stats.metaOnly,
		stats.missing, stats.newFailures, result.scanResult.metaWriteCount, m_currentIntervalSec);

	return result;
}


//自動停止・間隔延長のカウンタを更新する（仕様書§8.2・§8.3のとおり）
void ExternalTextureManager::UpdateCounters(RescanTrigger trigger, bool completed, int metaWriteCount, const RescanStats& stats) {

	//通知・かつ最後まで巡回できたときだけ動かす（リトライ・手動では動かさない）
	if (trigger != RescanTrigger::Notification || !completed) {
		return;
	}

	if (HasDiff(stats)) {
		//差分あり：間隔を初期値に戻し、自動停止のカウントも0に戻す
		m_currentIntervalSec = WATCH_BASE_INTERVAL_SECONDS;
		m_zeroDiffWriteStreak = 0;
		return;
	}

	//差分なし：間隔を2倍にする（上限あり）
	m_currentIntervalSec = std::min(m_currentIntervalSec * 2.0f, WATCH_MAX_INTERVAL_SECONDS);

	if (metaWriteCount > 0) {
		//差分なし・.meta書き込みあり：自動停止のカウントを1増やす
		m_zeroDiffWriteStreak++;

		if (m_zeroDiffWriteStreak >= WATCH_AUTO_STOP_COUNT) {
			m_isAutoStopped = true;
			m_hasPendingNotify = false; //保留中を取り消す

			ConsoleLogger::Log("[ExternalTexture] 変化の無い書き込みが続いたため、自動監視を一時停止しました。");
			ToastNotification::ShowFailure("画像フォルダの自動監視を一時停止しました（F5で再開できます）");
		}
	}
	else {
		//差分なし・.meta書き込みなし：カウントを0に戻す
		m_zeroDiffWriteStreak = 0;
	}
}


//次のリトライの予定を立てる（仕様書§7.3のとおり。どのきっかけのRescan()の後でも呼ぶ）
void ExternalTextureManager::ScheduleRetry(const RescanStats& stats) {

	const bool hasRetrying = std::any_of(m_retryTable.begin(), m_retryTable.end(),
		[](const auto& pair) { return pair.second.state == RetryState::Retrying; });

	if (!hasRetrying) {
		m_hasScheduledRetry = false;
		return;
	}

	//そのスキャンで「変化中」の印が付いた画像があれば間隔を2倍（上限あり）。無ければ初期値に戻す
	if (stats.hasChangingRetry) {
		m_retryIntervalSec = std::min(m_retryIntervalSec * 2.0f, WATCH_MAX_INTERVAL_SECONDS);
	}
	else {
		m_retryIntervalSec = RETRY_BASE_INTERVAL_SECONDS;
	}

	m_nextRetryTime = Clock::now() +
		std::chrono::duration_cast<Clock::duration>(std::chrono::duration<float>(m_retryIntervalSec));
	m_hasScheduledRetry = true;
}


//手動再スキャン（F5）。仕様書§10.1のとおり
void ExternalTextureManager::ManualRescan() {

	//① 自動停止を解除する
	m_isAutoStopped = false;

	//② 現在の間隔・自動停止のカウント・リトライの間隔を初期値に戻す
	m_currentIntervalSec = WATCH_BASE_INTERVAL_SECONDS;
	m_zeroDiffWriteStreak = 0;
	m_retryIntervalSec = RETRY_BASE_INTERVAL_SECONDS;

	//③ リトライ表とサイズ超過の通知済み集合を空にする（通知済みの失敗も、もう一度試して知らせ直すため）
	m_retryTable.clear();
	m_notifiedSizeOverIDs.clear();

	//④ 保留中を取り消す
	m_hasPendingNotify = false;

	//⑤ 手動の再スキャンを実行する（同名警告あり・フォルダが無ければ作る）
	RescanResult rescanResult = Rescan(RescanTrigger::Manual);

	//⑥ 監視ハンドルが無効なら作り直す。有効なら溜まった通知を捨てる
	//　 ★⑤の後にする★：フォルダが消されていた場合、⑤のスキャンで作り直されるため
	if (m_watchHandle == INVALID_HANDLE_VALUE) {
		if (!OpenWatchHandle()) {
			m_hasWatchStartFailed = true;
		}
	}
	else {
		//次の通知を待つ状態に戻す（溜まった通知を1回分だけ消費する）
		if (!FindNextChangeNotification(m_watchHandle)) {
			//戻せなかった場合は閉じて作り直す
			CloseWatchHandle();
			if (!OpenWatchHandle()) {
				m_hasWatchStartFailed = true;
			}
		}
	}

	//手動ではカウンタ（自動停止・間隔延長）は動かさない（仕様書§8.2のとおり）。
	//リトライの予定は、どのきっかけの再スキャンの後でも立て直す
	ScheduleRetry(rescanResult.stats);
}


//毎フレーム呼ぶ（仕様書§4.1のとおり）
void ExternalTextureManager::UpdateWatch() {

	//① 初期化されていなければ何もしない
	if (!m_isInitialized) {
		return;
	}

	const Clock::time_point now = Clock::now();

	//② 監視ハンドルを覗く（待ち時間0＝すぐ戻る）
	if (m_watchHandle != INVALID_HANDLE_VALUE) {

		DWORD waitResult = WaitForSingleObject(m_watchHandle, 0);

		if (waitResult == WAIT_OBJECT_0) {

			if (!m_hasPendingNotify) {
				m_firstNotifyTime = now;
				m_hasPendingNotify = true;
			}
			m_lastNotifyTime = now;

			//次の通知を待つ状態に戻す
			if (!FindNextChangeNotification(m_watchHandle)) {
				//戻せなかった場合：監視を無効化し、保留中を取り消し、知らせる
				CloseWatchHandle();
				m_hasPendingNotify = false;
				ConsoleLogger::Log("[ExternalTexture] 画像フォルダの自動監視が停止しました。");
				ToastNotification::ShowFailure("画像フォルダの自動監視が停止しました（F5で再開できます）");
			}
		}
	}

	//③ 自動停止中なら、保留中を取り消して④⑤を飛ばす（通知は②で受け取って捨てる。F5で再開する）
	if (m_isAutoStopped) {
		m_hasPendingNotify = false;
		return;
	}

	bool rescanned = false;

	//④ 保留中で、発火条件（仕様書§5）を満たせば → 通知による再スキャン
	if (m_hasPendingNotify) {

		const float sinceLastRescan = std::chrono::duration<float>(now - m_lastRescanTime).count();
		const bool intervalPassed = sinceLastRescan >= m_currentIntervalSec;

		const float sinceLastNotify = std::chrono::duration<float>(now - m_lastNotifyTime).count();
		const bool isQuiet = sinceLastNotify >= WATCH_QUIET_SECONDS;

		const float sinceFirstNotify = std::chrono::duration<float>(now - m_firstNotifyTime).count();
		const float maxWait = std::max(WATCH_MAX_WAIT_SECONDS, m_currentIntervalSec);
		const bool maxWaitPassed = sinceFirstNotify >= maxWait;

		if (intervalPassed && (isQuiet || maxWaitPassed)) {

			m_hasPendingNotify = false;

			RescanResult rescanResult = Rescan(RescanTrigger::Notification);
			UpdateCounters(RescanTrigger::Notification, rescanResult.scanResult.completed,
				rescanResult.scanResult.metaWriteCount, rescanResult.stats);
			ScheduleRetry(rescanResult.stats);

			rescanned = true;
		}
	}

	//⑤ ④で再スキャンしていなくて、リトライ表があり、次のリトライ予定時刻を過ぎていれば → リトライ
	if (!rescanned && m_hasScheduledRetry && !m_retryTable.empty()) {

		if (now >= m_nextRetryTime) {

			RescanResult rescanResult = Rescan(RescanTrigger::Retry);
			//リトライではカウンタ（自動停止・間隔延長）は動かさない（仕様書§8.2のとおり）
			ScheduleRetry(rescanResult.stats);
		}
	}
}


//========================================================================
//第11週-M4：画像の設定ウィンドウの「適用」から呼ぶ関数
//========================================================================

//ピボットの書き換え（M4-8のステップ8）
//★Update（FrameUpdate）からだけ呼ぶこと。Drawの中で呼ばない（第10週のルール）★
bool ExternalTextureManager::ApplyPivotEdit(uint32_t id, int32_t anchor, float offsetX, float offsetY, std::string& outErrorName) {

	//① 1件分の情報を探す。無い・isMissingなら失敗を返す
	auto it = m_entries.find(id);
	if (it == m_entries.end()) {
		outErrorName.clear();
		return false;
	}

	ExternalTextureEntry& entry = it->second;
	outErrorName = entry.displayName;

	if (entry.isMissing) {
		return false;
	}

	//② その画像の.metaをLoadAssetMetaで読み直す。失敗なら失敗を返す
	std::string metaFilePath = entry.fullPath + ".meta";
	AssetMetaLoadResult loadResult = LoadAssetMeta(metaFilePath);
	if (!loadResult.success) {
		ConsoleLogger::LogF("[ExternalTexture] 画像の設定の適用に失敗しました（.metaの再読み込みに失敗）：{}", entry.displayName.c_str());
		return false;
	}

	//③ ピボットの3項目を書き換えてSaveAssetMetaで保存する。失敗なら失敗を返す
	AssetMetaHeader header = loadResult.header;
	header.pivotAnchor = anchor;
	header.pivotOffsetX = offsetX;
	header.pivotOffsetY = offsetY;

	if (!SaveAssetMeta(metaFilePath, header)) {
		ConsoleLogger::LogF("[ExternalTexture] 画像の設定の適用に失敗しました（.metaの保存に失敗）：{}", entry.displayName.c_str());
		return false;
	}

	//④ 成功したら、1件分の情報のピボットを書き換え、中身の番号を1増やす
	//　 監視が後からこの保存を拾っても、値が同じなので差分にはならない（M4-8の最後の注記）
	entry.pivotAnchor = anchor;
	entry.pivotOffsetX = offsetX;
	entry.pivotOffsetY = offsetY;

	m_contentVersion++;

	ConsoleLogger::LogF("[ExternalTexture] 画像の設定を適用しました：{}", entry.displayName.c_str());
	return true;
}
