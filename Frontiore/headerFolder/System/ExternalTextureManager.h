#pragma once
//このファイルが二重に読み込まれるのを防ぐおまじない

#include <d3d11.h>
//ID3D11Device／ID3D11ShaderResourceViewを使うために必要
#include <wrl/client.h>
//Microsoft::WRL::ComPtr（自動でRelease()するスマートポインタ）を使うために必要
#include <unordered_map>
//assetIDから1件分の情報を引くために必要
#include <unordered_set>
//未登録IDの報告済み集合のために必要（第10週-M2）
#include <vector>
//並び順リストのために必要
#include <string>
//表示名・フルパスのために必要
#include <cstdint>
//uint32_t／uint64_tのために必要
#include <ctime>
//time_tのために必要
#include <chrono>
//std::chrono::steady_clock（第10週-M3：監視の間隔・リトライの予定時刻の計測）のために必要

#include "ExternalImageFinder.h"
//探索器を内包するために必要（FoundAssetFile／AssetTypeもここから辿れる）
#include "NonCopyable.h"
//コピー禁止にするために必要


//登録された画像の「出どころ」を表す列挙型（第10週-M1）
//第10週-M3の差分判定が、フォルダ由来の画像だけを「消えた」候補にするために使う
enum class ExternalTextureOrigin {

	//外部画像フォルダから読み込んだもの
	Folder,

	//※第20週でアセットパッケージ由来の Package を追加する予定
};


//登録済みの外部画像1件分の情報（第10週-M1）
//
//【重要】実行中はこの1件分の情報が「正」であり、.metaファイルではない
//　　　　ゲーム中に画像サイズやコライダーを参照するときは、必ずここの値を使う
struct ExternalTextureEntry {

	//GPU側のテクスチャ（この構造体が所有する。消えるときに自動でRelease()される）
	Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> srv;

	//外部画像フォルダからの相対パス（例："Enemy/BR114.png"）。一覧表示やトーストで使う
	std::string displayName;

	//画像ファイルのフルパス
	std::string fullPath;

	//画像の種別（Block／Enemy／Unknown）
	AssetType assetType = AssetType::Unknown;

	//画像の横幅・縦幅ピクセル数
	int imageWidth = -1;
	int imageHeight = -1;

	//当たり判定(AABB)。ピラー③のとおり、SRVとこの値は必ず同じIDで一緒に引ける
	float colliderOffsetX = 0.0f;
	float colliderOffsetY = 0.0f;
	float colliderSizeX = -1.0f;
	float colliderSizeY = -1.0f;

	//読み込んだ時点の、元画像の更新日時とファイルサイズ
	//第10週-M3の差分判定で「.metaが変わったか」を見るのに使う
	time_t sourceLastWriteTime = 0;
	uint64_t sourceFileSize = 0;

	//この画像の出どころ
	ExternalTextureOrigin origin = ExternalTextureOrigin::Folder;

	//フォルダから消えているか
	//第10週-M3以降、MarkMissingEntries()で実際に付け外しされる
	//（印が付いてもSRVは残すので、配置済みブロックの見た目は保たれる）
	bool isMissing = false;

	//──────── ここから第11週-M4で追加 ────────

	//最初にこの.metaが作られたときのpathHash（画像を移動しても変わらない。.metaから来る値）
	uint32_t originHash = 0;

	//マスのどこに寄せるか・微調整量（.metaから来る値。画像の設定ウィンドウで変えられる）
	int32_t pivotAnchor = static_cast<int32_t>(PivotAnchor::Bottom);
	float pivotOffsetX = 0.0f;
	float pivotOffsetY = 0.0f;

	//透過を含むか（画像から求める値。TryRegister()／ReRegister()でだけ設定する）
	bool hasTransparency = false;

	//外接矩形があるか（無ければ完全に透明な画像）と、その範囲（ピクセル座標。画像から求める値）
	bool hasOpaqueBounds = false;
	int opaqueMinX = 0;
	int opaqueMinY = 0;
	int opaqueMaxX = 0;
	int opaqueMaxY = 0;
};


//外部画像フォルダの画像を読み込み、assetIDからSRVを引けるようにして保持するクラス
//
//SRVというGPUリソースを所有するため、NonCopyableを継承してコピーを禁止する
//（うっかりコピーすると、同じSRVを2つの持ち主がRelease()しようとして壊れる）
class ExternalTextureManager : public NonCopyable {

public:

	//外部画像フォルダをスキャンし、登録条件を満たす画像をすべてGPUテクスチャにする
	//アプリ起動時に1回だけ呼ばれる想定（RootGameData::Init(HWND&)から呼ぶ）
	//device：SRVを作るのに使うデバイス。所有はしない
	void Init(ID3D11Device* device);

	//保持しているものをすべて手放す
	//中のComPtrが自動でRelease()するので、明示的な解放処理は要らない
	//2回呼ばれても安全（空のものを空にするだけ）
	void Uninit();

	//呼ばれた時点で残っている失敗（m_retryTableのNotified・m_notifiedSizeOverIDs）を、
	//理由ごとにまとめて失敗トーストを出す
	//
	//起動直後はタイトル画面で、その場でトーストを出しても文脈が分からないため、
	//外部画像を扱う場所であるエディタに入ったときに呼ぶ（sceneEditor::SceneTrans()）
	//
	//【第10週追加修正】呼ぶたびに、その時点の状態から文言を組み立て直す（記録を消費しない）。
	//そのため、直った・消えた画像は次に呼ばれたときには含まれなくなる。
	//「テストプレイ往復では出さない・タイトル経由の再入場では出す」という制御は、
	//呼び出し側（sceneEditor::SceneTrans()）で遷移元シーンを見て絞る形にしている。
	//ここを呼ぶかどうかの判断はここでは行わない
	void FlushStartupNotifications();

	//========================================================================
	//以下3つは第10週-M2で追加した、マネージャーの取得用の公開関数
	//
	//【利用側が守るルール】（すべてここに共通）
	//・返ってきたSRVポインタ・1件分の情報へのポインタ・並び順リストへの参照は、
	//　フレームをまたいで保持しない。使うたびに毎回引き直すこと
	//　（第10週-M3で差し替え・削除が起きたとき、古いポインタが消えたものを指すため）
	//・返ってきたSRVを Release() しない（所有者はこのマネージャーであるため）
	//・マネージャーの中身の追加・差し替え・削除は、Updateフェーズでのみ行う
	//　（ImGui::Image() は実際の描画がフレーム末尾まで遅れるため、描画フェーズで
	//　差し替えるとImGuiが消えたSRVを描こうとする。第10週-M3の実装で守るルール）
	//========================================================================

	//IDからSRVを引く（描画のたびに呼ばれる前提）
	//登録済みならSRV、未登録（または未初期化）ならnullptrを返す
	//未登録のときはログを出す（IDごとに1回だけ。§4のルール）
	ID3D11ShaderResourceView* GetSRV(uint32_t id);

	//IDから1件分の情報を引く（「あるかどうか調べる」用途。F9の一覧、第11週のパレット等）
	//登録済みならその情報へのポインタ、未登録ならnullptrを返す。ログは出さない
	//（見つからないのが普通の使い方であるため、GetSRV()とは扱いを分けている）
	const ExternalTextureEntry* FindEntry(uint32_t id) const;

	//表示名（displayName）順に並べた登録済みIDのリストを返す
	const std::vector<uint32_t>& GetSortedIDs() const;

	//========================================================================
	//以下、第10週-M3で追加した、フォルダの自動監視まわりの公開関数
	//========================================================================

	//毎フレーム呼ぶ（sceneEditor::Update()の先頭、ガイド表示中の分岐より前）
	//監視ハンドルを覗き、発火条件を満たせば自動で再スキャンする
	void UpdateWatch();

	//F5で呼ぶ（手動の再スキャン）。状態を全部初期化してから再スキャンする
	void ManualRescan();

	//F2ガイドに表示する、外部画像フォルダの絶対パス（求められなかった場合は相対パスのまま）
	//Init()のときに一度だけ求めて文字列で持っておいたものを返す
	const std::string& GetExternalFolderDisplayPath() const { return m_externalFolderDisplayPath; }

	//========================================================================
	//以下、第11週-M4で追加した公開関数
	//========================================================================

	//中身が変わるたびに増える番号を返す（M5の引き直しで、変わったかどうかの判定に使う想定）
	//再スキャンで追加・変更・.metaのみの変更・消えた画像の変化が1件以上あったとき、
	//および ApplyPivotEdit() が成功したときに1増える
	uint64_t GetContentVersion() const { return m_contentVersion; }

	//画像の設定ウィンドウの「適用」から呼ぶ、ピボットの書き換え（M4-8）
	//手順：1件分の情報を探す（無い・isMissingなら失敗）→.metaを読み直す→ピボットを書き換えて保存する
	//　　　→保存できたときだけ1件分の情報とmetaVersionを更新し、中身の番号を1増やす
	//★Update（FrameUpdate）からだけ呼ぶこと。Drawの中で呼ばない（第10週のルール）★
	//id      ：対象の画像のID
	//anchor  ：新しい寄せ位置
	//offsetX/Y：新しい微調整量
	//outErrorName：失敗したとき、トーストに出す画像名の出力先
	//戻り値：成功したらtrue
	bool ApplyPivotEdit(uint32_t id, int32_t anchor, float offsetX, float offsetY, std::string& outErrorName);


private:

	//1件の登録を試みた結果
	enum class RegisterOutcome {

		//登録できた
		Registered,

		//画像サイズが上限を超えていた
		SizeOver,

		//読み込めなかった（.metaが不正・コライダーが無効・デコード失敗・サイズ不一致）
		Unreadable,
	};

	//失敗の記録（理由ごとに1つ持つ）
	//トーストには「先頭の画像名 他{N}件」としか出さないので、全部の名前を覚えておく必要はない
	struct FailureSummary {

		//その理由で失敗した件数
		int count = 0;

		//最初に失敗した画像の表示名
		std::string firstName;
	};

	//1件の画像について登録条件を判定し、満たしていればm_entriesへ入れる
	RegisterOutcome TryRegister(ID3D11Device* device, const FoundAssetFile& file);

	//m_entriesの中身から、並び順リスト（displayName順）を作り直す
	//第10週-M3では再スキャンのたびに呼ぶため、関数に切り出してある
	void RebuildSortedIDs();

	//失敗の記録を1件ぶん足す（件数が0のときだけ先頭の画像名を覚える）
	static void AddFailure(FailureSummary& summary, const std::string& displayName);

	//失敗の記録から、トーストに出す文言を組み立てる
	//件数が1なら「理由：画像名」、2以上なら「理由：画像名 他{件数-1}件」
	static std::string BuildFailureMessage(const std::string& reasonText, const FailureSummary& summary);

	//画像名のリストから、トーストに出す文言を組み立てる（第10週追加修正）
	//FlushStartupNotifications()が、その時点のm_retryTable・m_notifiedSizeOverIDsから
	//文言を組み立て直すために使う。中身はBuildFailureMessage()とほぼ同じ
	//リストが空なら空文字列を返す。呼び出し前に names は displayName順に並べておくこと
	static std::string BuildFailureMessageFromNames(const std::string& reasonText, const std::vector<std::string>& names);


	//========================================================================
	//以下、第10週-M3で追加した、フォルダの自動監視まわりの型・補助関数・メンバ
	//========================================================================

	//長い型名に短い名前を付ける（時刻・経過秒数の扱いで多用するため）
	using Clock = std::chrono::steady_clock;

	//監視ハンドルを開く（成功したらm_watchHandleに入れてtrueを返す）
	bool OpenWatchHandle();

	//監視ハンドルを閉じる（FindCloseChangeNotification()を使う。CloseHandle()ではない）
	void CloseWatchHandle();

	//リトライ表の1件の状態
	enum class RetryState {
		Retrying, //再試行中
		Notified, //諦めて通知済み
	};

	//リトライ表に載る失敗の種類（サイズ超過はリトライ表に入らないので、ここには含めない）
	enum class FailureKind {
		Unreadable,       //読み込み不可
		UpdateUnreadable, //上書きされた画像を読み込めない（前の画像を使い続ける）
		MetaInvalid,      //.metaの値が不正（コライダー無効）
	};

	//リトライ表の1件分の情報
	struct RetryItem {
		RetryState state = RetryState::Retrying;
		FailureKind kind = FailureKind::Unreadable;
		std::string displayName;

		//前回の「今の」更新日時・サイズ（変化していたかの判定に使う）
		time_t lastLastWriteTime = 0;
		uint64_t lastFileSize = 0;

		//変化の無い失敗の回数
		int unchangedFailureCount = 0;
	};

	//サイズ超過を通知済みの1件分の情報（第10週追加修正）
	struct SizeOverInfo {
		std::string displayName;
		bool isUpdate = false; //上書きで超過したならtrue、新規追加ならfalse
	};

	//再スキャンのきっかけ
	enum class RescanTrigger {
		Notification, //フォルダ監視の通知
		Retry,        //リトライの予定時刻
		Manual,       //F5
	};

	//1回の再スキャンの集計
	struct RescanStats {
		int added = 0;
		int changed = 0;   //.metaのみ変更も含める
		int missing = 0;
		int metaOnly = 0;  //ログ用（.metaのみ変更の件数）
		int newFailures = 0; //差分の判定に使う（新規に失敗状態になった件数）

		FailureSummary sizeOver;       //新規追加でのサイズ超過
		FailureSummary sizeOverUpdate; //上書きでのサイズ超過（第10週追加修正）
		FailureSummary unreadable;
		FailureSummary updateUnreadable;
		FailureSummary metaInvalid;

		bool hasChangingRetry = false; //リトライ表で「変化中」の印が付いた画像があったか
	};

	//Rescan()の戻り値（Scan()の結果とRescanStatsをまとめたもの）
	struct RescanResult {
		ExternalImageScanResult scanResult;
		RescanStats stats;
	};

	//「差分があるか」を判定する小さな関数
	static bool HasDiff(const RescanStats& stats) {
		return (stats.added + stats.changed + stats.missing + stats.newFailures) > 0;
	}

	//失敗をリトライ表へ記録する（仕様書§7.2のとおり）
	void RecordFailure(uint32_t id, const FoundAssetFile& file, FailureKind kind, RescanStats& stats);

	//スキャン結果1件ごとの判定（登録済み／未登録で処理を振り分ける）
	void ProcessFoundFile(ID3D11Device* device, const FoundAssetFile& file, RescanStats& stats);

	//登録し直す（TryRegister()を呼び、結果に応じてchanged／リトライ表を扱う）
	void ReRegister(ID3D11Device* device, const FoundAssetFile& file, RescanStats& stats);

	//消えた画像の判定（スキャンが最後まで巡回できたときだけ呼ぶ）
	void MarkMissingEntries(const std::vector<FoundAssetFile>& found, RescanStats& stats);

	//再スキャン本体（差分の判定・反映・リトライ表の更新・並び順の作り直し・トースト・ログ）
	//UpdateWatch()・ManualRescan()の両方から呼ばれる
	RescanResult Rescan(RescanTrigger trigger);

	//成功系トーストの文言を組み立てる
	static std::string BuildSuccessMessage(const RescanStats& stats, int retryingCount, bool isManual);

	//自動停止・間隔延長のカウンタを更新する（Rescan()の後で呼ぶ）
	void UpdateCounters(RescanTrigger trigger, bool completed, int metaWriteCount, const RescanStats& stats);

	//次のリトライの予定を立てる（どのきっかけのRescan()の後でも呼ぶ）
	void ScheduleRetry(const RescanStats& stats);


	//外部画像フォルダの探索器
	ExternalImageFinder m_finder;

	//登録済みの画像。キーはassetID（.metaのpathHash）
	std::unordered_map<uint32_t, ExternalTextureEntry> m_entries;

	//登録済みIDを、displayName順に並べたもの（エディタのF9の一覧表示やパレットに使う）
	std::vector<uint32_t> m_sortedIDs;

	//Init()が済んでいるか（Uninit()後に呼ばれても安全に何もしないための番人）
	bool m_isInitialized = false;

	//GetSRV()に未登録のIDが渡されたとき、ログを出し済みのIDを覚えておく集合（第10週-M2）
	//「IDごとに1回だけ」ログを出すために使う。登録されたとき（TryRegister()）に消す
	std::unordered_set<uint32_t> m_reportedMissingIDs;

	//========================================================================
	//以下、第10週-M3で追加したメンバ（フォルダの自動監視まわり）
	//========================================================================

	//Init()のときに受け取ったデバイスを保存しておく（Rescan()内で使うため）
	//アプリ終了までRendererが所有しているので、生ポインタで持って良い（所有はしない）
	ID3D11Device* m_device = nullptr;

	//監視ハンドル（無効値はnullptrではなくINVALID_HANDLE_VALUE。FindFirstChangeNotificationW()の
	//失敗時の戻り値に合わせてある。無効の値を1種類に揃えることで判定を1つで済ませる）
	HANDLE m_watchHandle = INVALID_HANDLE_VALUE;

	//起動時に監視を開始できなかったか（エディタに入ったときにFlushStartupNotifications()で通知する）
	bool m_hasWatchStartFailed = false;

	//F2ガイドに出す、外部画像フォルダの絶対パス（Init()のときに一度だけ求める）
	std::string m_externalFolderDisplayPath;

	//リトライ表。キーはassetID
	std::unordered_map<uint32_t, RetryItem> m_retryTable;

	//サイズ超過を通知済みのID→情報（起動時の失敗はエディタに入ったときに通知済みになるため、
	//最初の自動再スキャンで知らせ直さないようにする集合。第10週追加修正でisUpdateを持つmapに変更）
	std::unordered_map<uint32_t, SizeOverInfo> m_notifiedSizeOverIDs;

	//自動監視が一時停止中か（F5でのみ解除する。エディタの出入りでは解除しない）
	bool m_isAutoStopped = false;

	//通知が「保留中」か（最後の通知から静止待ち／最大待ち時間の判定をしている最中）
	bool m_hasPendingNotify = false;

	//自動再スキャンの現在の間隔（秒）。差分が無いたび2倍にし、差分があれば初期値に戻す
	float m_currentIntervalSec = WATCH_BASE_INTERVAL_SECONDS;

	//「差分なし・.meta書き込みあり」が連続した回数（自動停止の判定に使う）
	int m_zeroDiffWriteStreak = 0;

	//リトライの現在の間隔（秒）
	float m_retryIntervalSec = RETRY_BASE_INTERVAL_SECONDS;

	//次のリトライの予定が立っているか
	bool m_hasScheduledRetry = false;

	//時刻の記録（最初の通知・最後の通知・最後の再スキャン・次のリトライ予定）
	Clock::time_point m_firstNotifyTime{};
	Clock::time_point m_lastNotifyTime{};
	Clock::time_point m_lastRescanTime{};
	Clock::time_point m_nextRetryTime{};

	//第11週-M4：中身が変わるたびに増える番号（GetContentVersion()で取得する）
	uint64_t m_contentVersion = 0;
};
