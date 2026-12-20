//csvファイルの読み込み関連
//文字コード「utf-8(BOM付き)」対応済み
//クラス含めた詳細なのは「ED.P」の「Fileload.cpp」を見ろ
//実際にファイルから読み込むのは「ランキングデータ」と
//「ストーリーモード進捗データ」などのストーリーモード関係のデータ

#include <fstream>
#include <sstream>
#include <sys/stat.h>
#include <vector>
#include <iomanip>
#include <iostream>
#include <string>
#include <cstdint>
#include <algorithm> //std::fill・std::minのために必要

//ファイルをセーブしたりロードしたりする場所というか、なんというかわからん
#include "../../headerFolder/mainHeader/FileLoad.h"
#include "../../headerFolder/mainHeader/BlockData.h"
#include "../../headerFolder/System/ConsoleLogger.h" //ログ出力に使う

#include "../../headerFolder/System/StageJsonConverter.h" //デバッグ用JSON出力に使う
#include "../../headerFolder/System/DebugFaultInjection.h" //第11週-M5：失敗注入スイッチ（FAULT_STAGE_SAVE_AFTER_HEADER・FAULT_STAGE_SAVE_RENAME）

#include <filesystem> //第11週-M5：std::filesystem::file_size・rename・remove（すべてerror_code版）を使うために必要
#include <array>      //第11週-M5：std::array（枠ごとの使用数）を使うために必要
#include <cstddef>    //第11週-M5：offsetof（件数の欄の位置のログ）を使うために必要
#include <system_error> //第11週-M5：std::error_code・std::make_error_code（失敗注入）を使うために必要




using namespace std;


//utf8のBOMをスキップするための関数
static void skip_utf8_bom(ifstream& fs) {
	char bom[3] = { 0 };
	fs.read(bom, 3);
	if (!(bom[0] == char(0xEF) && bom[1] == char(0xBB) && bom[2] == char(0xBF))) {
		fs.seekg(0);  // BOMがなければ先頭に戻す
	}
	/*
	int dst[3];
	for (auto& i : dst) i = fs.get();
	constexpr int utf8[] = { 0xEF, 0xBB, 0xBF };
	if (!equal(begin(dst), end(dst), utf8)) fs.seekg(0);
	*/
}

//改行文字を削除する
static string nrErase(string targetStr) {
	const string CRLF = "\r\n";
	const string CR = "\r";
	const string LF = "\n";
	string::size_type pos = 0;
	while (pos = targetStr.find(CRLF, pos), pos != string::npos) {
		targetStr.replace(pos, CRLF.length(), "");
		pos += CRLF.length();
	}
	pos = 0;
	while (pos = targetStr.find(CR, pos), pos != string::npos) {
		targetStr.replace(pos, CR.length(), "");
		pos += CR.length();
	}
	pos = 0;
	while (pos = targetStr.find(LF, pos), pos != string::npos) {
		targetStr.replace(pos, LF.length(), "");
		pos += LF.length();
	}

	return targetStr;
}

//========================================================================
//第11週-M5：セーブ（M5-3・M5-4・M5-5・M5-6）
//========================================================================

//ステージデータをバイナリファイルへ保存する関数
//書く順番：ヘッダ → マス → ギミック → 対応表の記録。一時ファイルに書いてからrenameで入れ替える（共通事項8）
bool SaveStageData(const StageFileContent& content, const std::string& savePath) {

	//----------------------------------------
	//対応表の記録を作る（使用数が1以上の枠だけ。M5-5）
	//----------------------------------------
	//使用数は、保存するマスの配列そのものから数え直す（エディタが持つ使用数と食い違う可能性を無くすため。約1ms）
	std::array<int, PALETTE_SLOT_ARRAY_SIZE> usage{};
	content.paletteTable.CountUsage(content.blockData, usage);
	const std::vector<PaletteAssetFileRecord> records = content.paletteTable.BuildFileRecords(usage);

	//----------------------------------------
	//書き込むヘッダーの中身を組み立てる
	//----------------------------------------
	StageSaveHeader header;

	//識別用マジックナンバーをセット
	header.magicNumber = STAGE_SAVE_MAGIC_NUMBER;

	//セーブデータのフォーマットバージョン（第11週-M5：4）
	header.SaveDataVersion = Now_SaveDataVersion;

	//保存する配列の要素数（ロード時の整合性チェック用）
	header.dataElementCount = content.blockData.size();

	//保存するギミック配列の要素数
	header.gimmickElementCount = content.gimmickData.size();

	//第11週-M5（M5-4）：保存する対応表の記録の件数
	header.paletteAssetElementCount = records.size();

	//【AL-2 敵基盤3b】保存する敵の記録の件数
	header.enemyElementCount = content.enemyData.size();

	//【第15週-M0】ステージ設定の記録は常に1件書く（マーカーが無くても、クリア条件の種類を残すため）
	header.stageSettingsElementCount = 1;
	const StageSettingsFileRecord stageSettingsRecord = ToFileRecord(content.stageSettings);

	//【第21週-M6 掛け合い③】会話の印の記録（上限を超えた分は保存しない。エディタでも上限までしか足せない）
	std::vector<StageTalkMarkerFileRecord> talkMarkerRecords;
	for (const StageTalkMarker& marker : content.stageSettings.talkMarkers) {
		if (static_cast<int>(talkMarkerRecords.size()) >= STAGE_TALK_MARKER_MAX) {
			ConsoleLogger::LogF("[SaveStageData] 会話の印が上限（{}）を超えたので、残りは保存しません", STAGE_TALK_MARKER_MAX);
			break;
		}
		talkMarkerRecords.push_back(ToTalkMarkerRecord(marker));
	}
	header.talkMarkerElementCount = talkMarkerRecords.size();

	//保存した瞬間の時刻を記録
	header.SaveDataTime = time(nullptr);

	//ステージ名（現状は仮の固定値。文字列の代入はできないのでstrcpy_sでコピーする）
	strcpy_s(header.stageName, sizeof(header.stageName), "TestStage");

	//現状のステージサイズを収めておく
	//理由としては、（変える気は無いけど）いつかどこかで変更して配列ズレたりすると困るし
	header.save_STAGEX_MAX = STAGE_X_MAX;
	header.save_STAGEY_MAX = STAGE_Y_MAX;
	header.save_LayerCount = static_cast<int>(LayerID::LastLayer);
	header.save_DepthCount = static_cast<int>(DepthID::LastDepth);

	//実際のステージの大きさ
	header.save_EditorWidth = content.editorWidth;
	header.save_EditorHeight = content.editorHeight;

	//ステージに使っている背景プリセットのID
	header.save_EditorPreset = content.editorBGPresetID;

#ifdef _DEBUG
	//壊れたファイルの作り方（共通事項9.4）で使う、件数の欄の位置（バイト数）を1回だけログに出す
	//C++20の補足：関数内のstatic変数は最初に通ったとき1回だけ初期化され、以後は値を保つ（「1回だけ出す」の定番の書き方）
	static bool s_loggedOffsets = false;
	if (!s_loggedOffsets) {
		s_loggedOffsets = true;
		ConsoleLogger::LogF("[SaveStageData] ヘッダの件数の欄の位置（バイト）：dataElementCount={} / gimmickElementCount={} / paletteAssetElementCount={} / enemyElementCount={} / ヘッダ全体={}",
			offsetof(StageSaveHeader, dataElementCount), offsetof(StageSaveHeader, gimmickElementCount),
			offsetof(StageSaveHeader, paletteAssetElementCount), offsetof(StageSaveHeader, enemyElementCount), sizeof(StageSaveHeader));
	}
#endif

	//----------------------------------------
	//一時ファイルへ全部書く（共通事項8：元のファイルには触れない）
	//----------------------------------------
	const std::string tmpPath = savePath + ".tmp";

	//一時ファイルを消す小さなラムダ（失敗したときに何度も同じことを書かないため）
	//std::filesystem::removeは例外を投げない版（error_codeを受け取るもの）を使う（不70）
	auto removeTmp = [&tmpPath]() {
		std::error_code removeEc;
		std::filesystem::remove(tmpPath, removeEc);
		};

	{
		//バイナリモードで一時ファイルを開く（この{ }のブロックを抜けるとofsが閉じる＝書き込みが確定する）
		std::ofstream ofs(tmpPath, std::ios::binary);

		//ファイルが開けなかった場合は失敗として抜ける
		if (!ofs.is_open()) {
			ConsoleLogger::LogF("[SaveStageData] 一時ファイルを開けませんでした：{}", tmpPath);
			return false;
		}

		//①ヘッダー部分を一括で書き込む（v4：paletteAssetElementCountまで全部）
		ofs.write(reinterpret_cast<const char*>(&header), sizeof(header));

		//失敗注入スイッチ（_DEBUG限定・既定false）：ヘッダを書いた直後に失敗したことにする
		if (FAULT_STAGE_SAVE_AFTER_HEADER) {
			ConsoleLogger::LogF("[SaveStageData] 失敗注入スイッチにより、ヘッダを書いた直後に失敗させました（FAULT_STAGE_SAVE_AFTER_HEADER）");
			ofs.close();
			removeTmp();
			return false;
		}

		//②配列本体を一括で書き込む（1マスずつではなく、まとめて出力）
		if (!content.blockData.empty()) {
			ofs.write(reinterpret_cast<const char*>(content.blockData.data()), content.blockData.size() * sizeof(int));
		}

		//③ブロック配列セクションの直後に、ギミックセクションを書き込む（第9週-M4）
		if (!content.gimmickData.empty()) {
			ofs.write(reinterpret_cast<const char*>(content.gimmickData.data()), content.gimmickData.size() * sizeof(StageGimmickData));
		}

		//④ギミックの記録の後ろに、対応表の記録を件数分並べる（第11週-M5）
		if (!records.empty()) {
			ofs.write(reinterpret_cast<const char*>(records.data()), records.size() * sizeof(PaletteAssetFileRecord));
		}

		//⑤【AL-2 敵基盤3b】対応表の記録の後ろに、敵の記録を件数分並べる（StageEnemyDataを丸ごとバイナリで。ギミックと同じ）
		if (!content.enemyData.empty()) {
			if (FAULT_ENEMY_TYPE_UNKNOWN_ON_SAVE) {
				//失敗注入スイッチ（_DEBUG限定・既定false）：種類番号を知らない値（200）にした写しを書く（エディタのデータは変えない）
				std::vector<StageEnemyData> faultyEnemies = content.enemyData;
				for (StageEnemyData& enemy : faultyEnemies) {
					enemy.typeID = static_cast<EnemyTypeID>(200);
				}
				ConsoleLogger::LogF("[SaveStageData] 失敗注入スイッチにより、敵の種類番号を200で保存しました（FAULT_ENEMY_TYPE_UNKNOWN_ON_SAVE）");
				ofs.write(reinterpret_cast<const char*>(faultyEnemies.data()), faultyEnemies.size() * sizeof(StageEnemyData));
			}
			else {
				ofs.write(reinterpret_cast<const char*>(content.enemyData.data()), content.enemyData.size() * sizeof(StageEnemyData));
			}
		}

		//⑥【第15週-M0】敵の記録の後ろに、ステージ設定の記録を1件書く（全部 int32_t の素朴な構造体なので、丸ごとバイナリで書ける）
		ofs.write(reinterpret_cast<const char*>(&stageSettingsRecord), sizeof(StageSettingsFileRecord));

		//⑦【第21週-M6 掛け合い③】ステージ設定の記録の後ろに、会話の印の記録を件数分並べる
		if (!talkMarkerRecords.empty()) {
			ofs.write(reinterpret_cast<const char*>(talkMarkerRecords.data()), talkMarkerRecords.size() * sizeof(StageTalkMarkerFileRecord));
		}

		//書き込みが正常に完了したかを確認し、閉じる。閉じた後の状態も確かめる（閉じるときに書き出しが失敗することもある）
		const bool writeOk = ofs.good();
		ofs.close();
		if (!writeOk || ofs.fail()) {
			ConsoleLogger::LogF("[SaveStageData] 一時ファイルへの書き込みに失敗しました：{}", tmpPath);
			removeTmp();
			return false;
		}
	}

	//----------------------------------------
	//renameで入れ替える（一時ファイル → 保存先。保存先が既にあれば上書きされる）
	//----------------------------------------
	std::error_code renameEc;
	if (FAULT_STAGE_SAVE_RENAME) {
		//失敗注入スイッチ（_DEBUG限定・既定false）：入れ替えで失敗したことにする
		renameEc = std::make_error_code(std::errc::io_error);
		ConsoleLogger::LogF("[SaveStageData] 失敗注入スイッチにより、入れ替え（rename）を失敗させました（FAULT_STAGE_SAVE_RENAME）");
	}
	else {
		std::filesystem::rename(tmpPath, savePath, renameEc);
	}

	if (renameEc) {
		ConsoleLogger::LogF("[SaveStageData] 入れ替え（rename）に失敗しました：{} → {}（{}）", tmpPath, savePath, renameEc.message());
		removeTmp();
		return false;
	}

	//ここまで来たら成功
	ConsoleLogger::LogF("[SaveStageData] Save completed. Path: {} / Element count: {} / Gimmicks: {} / PaletteAssets: {} / Enemies: {}",
		savePath, content.blockData.size(), content.gimmickData.size(), records.size(), content.enemyData.size());
	//【第15週-M0】ステージ設定の中身もログに出す（保存→読み込みで同じ内容に戻るかの確認用）
	ConsoleLogger::LogF("[SaveStageData] ステージ設定：クリア条件={} / スタート={}({}, {}, layer={}, depth={}) / ゴール={}({}, {}, layer={}, depth={})",
		GetClearConditionDisplayName(content.stageSettings.clearCondition),
		stageSettingsRecord.hasStart, stageSettingsRecord.startX, stageSettingsRecord.startY, stageSettingsRecord.startLayer, stageSettingsRecord.startDepth,
		stageSettingsRecord.hasGoal, stageSettingsRecord.goalX, stageSettingsRecord.goalY, stageSettingsRecord.goalLayer, stageSettingsRecord.goalDepth);

	//デバッグ用：セーブ成功時、同じ内容をJSONでも出力しておく（第6週-M3。第11週-M5：対応表も出す。AL-2 敵基盤3b：敵も出す）
#ifdef _DEBUG
	ExportStageDataToDebugJson(header, content.blockData, records, content.enemyData, content.stageSettings, savePath); //【第15週-M0】ステージ設定も出す
#endif

	return true;
}

//========================================================================
//第11週-M5：ロード（M5-4・M5-7）
//========================================================================

//ギミックセクションを読み込む（LoadStageData内の2つの経路共通）
//第11週-M5：成否を返す形にした。失敗ならロード全体を失敗にする
static bool LoadGimmickSection(std::ifstream& ifs, const StageSaveHeader& header, std::vector<StageGimmickData>& gimmickData) {

	gimmickData.clear();

	//バージョン1のファイルにはギミックセクションが存在しないため、空のまま成功を返す（後方互換）
	if (header.SaveDataVersion < 2) {
		return true;
	}

	gimmickData.resize(header.gimmickElementCount);

	if (gimmickData.empty()) {
		return true;
	}

	ifs.read(reinterpret_cast<char*>(gimmickData.data()), gimmickData.size() * sizeof(StageGimmickData));

	if (ifs.gcount() != static_cast<std::streamsize>(gimmickData.size() * sizeof(StageGimmickData))) {
		ConsoleLogger::LogF("[LoadStageData] Gimmick data read failed (file may be corrupted).");
		gimmickData.clear();
		return false;
	}

	return true;
}

//対応表の記録のセクションを読み込む（第11週-M5。版が4未満なら空のまま成功）
static bool LoadPaletteSection(std::ifstream& ifs, const StageSaveHeader& header, std::vector<PaletteAssetFileRecord>& records) {

	records.clear();

	//版が4未満のファイルには対応表のセクションが無い（後方互換。対応表はBuildFromLoad()が内蔵で組み立てる）
	if (header.SaveDataVersion < 4) {
		return true;
	}

	records.resize(header.paletteAssetElementCount);

	if (records.empty()) {
		return true;
	}

	ifs.read(reinterpret_cast<char*>(records.data()), records.size() * sizeof(PaletteAssetFileRecord));

	if (ifs.gcount() != static_cast<std::streamsize>(records.size() * sizeof(PaletteAssetFileRecord))) {
		ConsoleLogger::LogF("[LoadStageData] Palette asset record read failed (file may be corrupted).");
		records.clear();
		return false;
	}

	//表示名の末尾は必ず0にしておく（壊れたファイルで0が無くても、文字列として読み過ぎないようにする保険）
	for (PaletteAssetFileRecord& record : records) {
		record.displayName[PALETTE_ASSET_RECORD_NAME_SIZE - 1] = '\0';
	}

	return true;
}

//【AL-2 敵基盤3b】敵の記録のセクションを読み込む（LoadGimmickSectionを真似たもの。版が5未満なら空のまま成功＝敵0件）
//読んだ後に種類番号を確かめ、知らない番号（Count以上）は Default に置き換えてログを出す（敵は消さない）
static bool LoadEnemySection(std::ifstream& ifs, const StageSaveHeader& header, std::vector<StageEnemyData>& enemyData) {

	enemyData.clear();

	//版が5未満のファイルには敵のセクションが無い（後方互換。敵0件）
	if (header.SaveDataVersion < 5) {
		return true;
	}

	enemyData.resize(header.enemyElementCount);

	if (enemyData.empty()) {
		return true;
	}

	ifs.read(reinterpret_cast<char*>(enemyData.data()), enemyData.size() * sizeof(StageEnemyData));

	if (ifs.gcount() != static_cast<std::streamsize>(enemyData.size() * sizeof(StageEnemyData))) {
		ConsoleLogger::LogF("[LoadStageData] Enemy data read failed (file may be corrupted).");
		enemyData.clear();
		return false;
	}

	//種類番号の確認：知らない番号は Default に置き換える（データの不正値は使う瞬間に補正してログ）
	int replacedCount = 0;
	for (StageEnemyData& enemy : enemyData) {
		if (static_cast<size_t>(enemy.typeID) >= static_cast<size_t>(EnemyTypeID::Count)) {
			ConsoleLogger::LogF("[LoadStageData] 知らない敵の種類の番号です（番号={}, マス=({}, {})）。Defaultに置き換えます",
				static_cast<int>(enemy.typeID), enemy.gridX, enemy.gridY);
			enemy.typeID = EnemyTypeID::Default;
			replacedCount++;
		}
	}
	if (replacedCount > 0) {
		ConsoleLogger::LogF("[LoadStageData] 敵の種類の番号を{}件、Defaultに置き換えました", replacedCount);
	}

	return true;
}

//【第15週-M0】ステージ設定のセクションを読み込む（LoadEnemySection と同じ形）。失敗ならロード全体を失敗にする
//版が6未満のファイルには無いので「クリア条件＝敵全滅・スタート／ゴール＝無し」で成功（今までの遊び方を変えない）
//読み捨てたマーカーの理由は outWarnings に足す（ログは FromFileRecord() の中で出る）
static bool LoadStageSettingsSection(std::ifstream& ifs, const StageSaveHeader& header,
	StageSettings& outSettings, std::vector<std::string>& outWarnings) {

	//版が6未満（v5以下）：敵全滅・マーカー無し
	if (header.SaveDataVersion < 6) {
		outSettings = StageSettings{};
		outSettings.clearCondition = ClearConditionType::DefeatAllEnemies;
		return true;
	}

	//件数が0（記録が無い）：v6だが設定を書かなかったファイル。新しいステージと同じ既定値（ゴール到達・マーカー無し）
	if (header.stageSettingsElementCount == 0) {
		outSettings = StageSettings{};
		return true;
	}

	//記録を1件読む
	StageSettingsFileRecord record;
	ifs.read(reinterpret_cast<char*>(&record), sizeof(StageSettingsFileRecord));
	if (ifs.gcount() != static_cast<std::streamsize>(sizeof(StageSettingsFileRecord))) {
		ConsoleLogger::LogF("[LoadStageData] Stage settings read failed (file may be corrupted).");
		return false;
	}

	//記録 → ステージ設定（クリア条件の種類の確認・スロットが範囲外のマーカーの読み捨てもこの中）
	outSettings = FromFileRecord(record, outWarnings);
	return true;
}

//【第15週-M0】マーカーの占有範囲に、ブロック・敵・ギミックがあればログだけ出す（両方残す。仕様書5-3）
static void LogMarkerFootprintConflicts(const StageFileContent& content) {
	//マーカー1個分を調べる小さなラムダ
	auto check = [&](StageMarkerType type, const std::optional<StageMarkerData>& marker) {
		if (!marker.has_value()) {
			return;
		}
		const MarkerGridRect rect = CalcFootprintRect(type, *marker);
		int occupiedCount = 0;
		for (int y = rect.y0; y <= rect.y1; ++y) {
			for (int x = rect.x0; x <= rect.x1; ++x) {
				//読み込み時の確認ではみ出す物は読み捨て済みだが、配列の外は念のため読まない
				if (x < 0 || x >= STAGE_X_MAX || y < 0 || y >= STAGE_Y_MAX) {
					continue;
				}
				if (content.blockData[get_vectorIndex(marker->layerID, marker->depthID, x, y)] != 0) {
					++occupiedCount;
				}
			}
		}
		if (occupiedCount > 0) {
			ConsoleLogger::LogF("[LoadStageData] {}の占有範囲に、ブロック・敵・ギミックのマスが{}個あります（両方残します。足元=({}, {})）",
				GetMarkerDisplayName(type), occupiedCount, marker->gridX, marker->gridY);
		}
	};
	check(StageMarkerType::Start, content.stageSettings.start);
	check(StageMarkerType::Goal, content.stageSettings.goal);
}

//【AL-2 敵基盤3a】ロード時の印の付け直し（M5-7の5）。全種類の配置物を扱う（旧 RebuildGimmickMarkers()）
//  ① マスの中の、全ての配置物の印（原点の値120〜127と、占有マスの-1）を0にする
//  ② 種類の順（ギミック→敵）に、一覧の順で置く（はみ出し・重なりは捨てる。ブロックは印で上書き）
//★①を全種類まとめて先に行う★（種類ごとに①②を繰り返すと、後の種類の①で前の種類の印まで消えてしまう）
//新しい種類を足す時は、②に1行足す
//戻り値：実際に置いた件数（全種類の合計）。捨てた件数・上書きしたブロックのマス数も全種類の合計
static int RebuildPlacedObjectMarkers(StageFileContent& content, int& outDroppedCount, int& outOverwrittenBlockCount) {

	outDroppedCount = 0;
	outOverwrittenBlockCount = 0;

	//① 全ての配置物の印を0にする
	//（こうしておけば、②の途中で「配置物の印が残っているマス」は、この処理で置いたものだけになる）
	for (int& value : content.blockData) {
		if (value == -1 || IsPlacedObjectPaletteValue(value)) {
			value = 0;
		}
	}

	//② 種類の順に置く（1種類分の手順は PlacedObject.h の PlacePlacedObjectMarkers()）
	int placedCount = 0;
	placedCount += PlacePlacedObjectMarkers(content.blockData, content.gimmickData, outDroppedCount, outOverwrittenBlockCount);
	placedCount += PlacePlacedObjectMarkers(content.blockData, content.enemyData, outDroppedCount, outOverwrittenBlockCount); //【AL-2 敵基盤3b】敵

	return placedCount;
}

//マスの掃除（M5-7の6）：0・1〜119・配置物の印（120〜127）・-1 以外の値のマスを0にする。戻り値は掃除した件数
//【AL-2 敵基盤3a】124〜127（敵など）を消さなくなった（今までのファイルに124〜127は無いので、結果は同じ）
static int SanitizeCells(std::vector<int>& cells) {

	int cleaned = 0;

	for (int& value : cells) {

		const bool isEmpty = (value == 0);
		const bool isBlock = (PALETTE_SLOT_MIN <= value && value <= PALETTE_SLOT_MAX);
		const bool isPlacedMark = (value == -1) || IsPlacedObjectPaletteValue(value);

		if (!isEmpty && !isBlock && !isPlacedMark) {
			value = 0;
			cleaned++;
		}
	}

	return cleaned;
}

//ステージデータをバイナリファイルから復元する関数（第11週-M5：M5-7の手順。順番を変えないこと）
bool LoadStageData(StageFileContent& outContent, const std::string& savePath) {

	//----------------------------------------
	//0. 出力先の構造体を空にする（呼び出し元のデータには触れない。ステップ3の1）
	//----------------------------------------
	outContent.blockData.clear();
	outContent.gimmickData.clear();
	outContent.enemyData.clear(); //【AL-2 敵基盤3b】
	outContent.paletteTable.ResetForNewStage();
	outContent.editorWidth = 0;
	outContent.editorHeight = 0;
	outContent.editorBGPresetID = 0;
	outContent.stageSettings = StageSettings{};    //【第15週-M0】
	outContent.stageSettingsWarnings.clear();      //【第15週-M0】

	//ファイル全体の大きさ（件数の検査で使う）。例外を投げない版を使う（不70）
	std::error_code sizeEc;
	const std::uintmax_t fileSize = std::filesystem::file_size(savePath, sizeEc);
	if (sizeEc) {
		ConsoleLogger::LogF("[LoadStageData] Failed to get file size: {} ({})", savePath, sizeEc.message());
		return false;
	}

	//バイナリモードでファイルを開く
	std::ifstream ifs(savePath, std::ios::binary);

	//ファイルが開けなかった場合は失敗を返す
	if (!ifs.is_open()) {
		ConsoleLogger::LogF("[LoadStageData] Failed to open file: {}", savePath);
		return false;
	}

	//----------------------------------------
	//1. ヘッダを読む（M5-4）
	//----------------------------------------
	StageSaveHeader header;

	//バイナリ互換性のため、まずv1と共通の大きさ分だけ読む
	//（V1の大きさは offsetof(gimmickElementCount) で求める。sizeof−sizeofで求めてはいけない＝⑥）
	ifs.read(reinterpret_cast<char*>(&header), STAGE_SAVE_HEADER_V1_SIZE);

	if (ifs.gcount() != static_cast<std::streamsize>(STAGE_SAVE_HEADER_V1_SIZE)) {
		ConsoleLogger::LogF("[LoadStageData] Header read failed (file may be corrupted).");
		return false;
	}

	if (header.magicNumber != STAGE_SAVE_MAGIC_NUMBER) {
		ConsoleLogger::LogF("[LoadStageData] Magic number mismatch. This may not be a valid stage file.");
		return false;
	}

	//版が2以上なら gimmickElementCount を読む（読まなかった項目は0のまま）
	if (header.SaveDataVersion >= 2) {
		ifs.read(reinterpret_cast<char*>(&header.gimmickElementCount), sizeof(header.gimmickElementCount));

		if (ifs.gcount() != static_cast<std::streamsize>(sizeof(header.gimmickElementCount))) {
			ConsoleLogger::LogF("[LoadStageData] Gimmick element count read failed (file may be corrupted).");
			return false;
		}
	}

	//版が4以上なら paletteAssetElementCount を読む（第11週-M5）
	if (header.SaveDataVersion >= 4) {
		ifs.read(reinterpret_cast<char*>(&header.paletteAssetElementCount), sizeof(header.paletteAssetElementCount));

		if (ifs.gcount() != static_cast<std::streamsize>(sizeof(header.paletteAssetElementCount))) {
			ConsoleLogger::LogF("[LoadStageData] Palette asset element count read failed (file may be corrupted).");
			return false;
		}
	}

	//【AL-2 敵基盤3b】版が5以上なら enemyElementCount を読む（5未満は0のまま＝敵0件）
	if (header.SaveDataVersion >= 5) {
		ifs.read(reinterpret_cast<char*>(&header.enemyElementCount), sizeof(header.enemyElementCount));

		if (ifs.gcount() != static_cast<std::streamsize>(sizeof(header.enemyElementCount))) {
			ConsoleLogger::LogF("[LoadStageData] Enemy element count read failed (file may be corrupted).");
			return false;
		}
	}

	//【第15週-M0】版が6以上なら stageSettingsElementCount を読む（6未満は0のまま＝記録無し）
	if (header.SaveDataVersion >= 6) {
		ifs.read(reinterpret_cast<char*>(&header.stageSettingsElementCount), sizeof(header.stageSettingsElementCount));

		if (ifs.gcount() != static_cast<std::streamsize>(sizeof(header.stageSettingsElementCount))) {
			ConsoleLogger::LogF("[LoadStageData] Stage settings element count read failed (file may be corrupted).");
			return false;
		}
	}

	//【第21週-M6】版が7以上なら talkMarkerElementCount を読む（7未満は0のまま＝会話の印0件）
	if (header.SaveDataVersion >= 7) {
		ifs.read(reinterpret_cast<char*>(&header.talkMarkerElementCount), sizeof(header.talkMarkerElementCount));

		if (ifs.gcount() != static_cast<std::streamsize>(sizeof(header.talkMarkerElementCount))) {
			ConsoleLogger::LogF("[LoadStageData] Talk marker element count read failed (file may be corrupted).");
			return false;
		}
	}

	//----------------------------------------
	//2. 件数の検査（M5-7の2。外れたら失敗。壊れたファイルで落ちない・巨大な確保をしないための関門）
	//----------------------------------------

	//サイズ系はすべて1以上。さらに掛け算があふれないよう、上限（4096）も設けておく
	constexpr int SANE_SIZE_MAX = 4096;
	auto isSaneSize = [](int value) { return (1 <= value) && (value <= SANE_SIZE_MAX); };

	if (!isSaneSize(header.save_STAGEX_MAX) || !isSaneSize(header.save_STAGEY_MAX) ||
		!isSaneSize(header.save_LayerCount) || !isSaneSize(header.save_DepthCount) ||
		!isSaneSize(header.save_EditorWidth) || !isSaneSize(header.save_EditorHeight)) {
		ConsoleLogger::LogF("[LoadStageData] ヘッダのサイズが不正です（X={} Y={} Layer={} Depth={} W={} H={}）",
			header.save_STAGEX_MAX, header.save_STAGEY_MAX, header.save_LayerCount, header.save_DepthCount,
			header.save_EditorWidth, header.save_EditorHeight);
		return false;
	}

	//対応表の件数は119以下
	if (header.paletteAssetElementCount > static_cast<size_t>(PALETTE_SLOT_MAX)) {
		ConsoleLogger::LogF("[LoadStageData] 対応表の件数が不正です（{}）", header.paletteAssetElementCount);
		return false;
	}

	//【第15週-M0】ステージ設定の記録の件数は0か1
	if (header.stageSettingsElementCount > 1) {
		ConsoleLogger::LogF("[LoadStageData] ステージ設定の記録の件数が不正です（{}）", header.stageSettingsElementCount);
		return false;
	}

	//【第21週-M6】会話の印の記録の件数は上限以下
	if (header.talkMarkerElementCount > static_cast<size_t>(STAGE_TALK_MARKER_MAX)) {
		ConsoleLogger::LogF("[LoadStageData] 会話の印の記録の件数が不正です（{}）", header.talkMarkerElementCount);
		return false;
	}

	//マスの件数は、ヘッダのサイズの積と一致すること（高速の経路でも変換の経路でも）
	//C++20の補足：uint64_tは64bitの符号なし整数。4つのintを掛けてもあふれないよう、先に大きい型へ直してから掛ける
	const uint64_t expectedCellCount =
		static_cast<uint64_t>(header.save_STAGEX_MAX) * static_cast<uint64_t>(header.save_STAGEY_MAX) *
		static_cast<uint64_t>(header.save_LayerCount) * static_cast<uint64_t>(header.save_DepthCount);

	if (static_cast<uint64_t>(header.dataElementCount) != expectedCellCount) {
		ConsoleLogger::LogF("[LoadStageData] マスの件数がヘッダのサイズの積と一致しません（件数={} 積={}）", header.dataElementCount, expectedCellCount);
		return false;
	}

	//ファイルの残りの大きさ ＝ ファイル全体の大きさ − 今の読み位置
	//（tellg()の戻り値は位置を表す型なので、いったん整数（std::streamoff）へ直してから比べる）
	const std::streamoff nowOffset = static_cast<std::streamoff>(ifs.tellg());
	if (nowOffset < 0 || static_cast<std::uintmax_t>(nowOffset) > fileSize) {
		ConsoleLogger::LogF("[LoadStageData] 読み位置の取得に失敗しました");
		return false;
	}
	const uint64_t remaining = static_cast<uint64_t>(fileSize) - static_cast<uint64_t>(nowOffset);

	//必要な大きさ ＝ マスの件数×4 ＋ ギミックの件数×sizeof(StageGimmickData) ＋ 対応表の件数×276
	//掛け算があふれないよう、1項ずつ「残りを超えていないか」を確かめてから足す
	const uint64_t cellCount = static_cast<uint64_t>(header.dataElementCount);
	const uint64_t gimmickCount = static_cast<uint64_t>(header.gimmickElementCount);
	const uint64_t paletteCount = static_cast<uint64_t>(header.paletteAssetElementCount);
	const uint64_t enemyCount = static_cast<uint64_t>(header.enemyElementCount); //【AL-2 敵基盤3b】

	if (cellCount > remaining / sizeof(int) ||
		gimmickCount > remaining / sizeof(StageGimmickData) ||
		paletteCount > remaining / sizeof(PaletteAssetFileRecord) ||
		enemyCount > remaining / sizeof(StageEnemyData)) {
		ConsoleLogger::LogF("[LoadStageData] 件数がファイルの大きさに対して多すぎます（マス={} ギミック={} 対応表={} 敵={} 残り={}バイト）",
			cellCount, gimmickCount, paletteCount, enemyCount, remaining);
		return false;
	}

	//【AL-2 敵基盤3b】敵の記録の分も足す（4つの項はどれも残りの大きさ以下なので、足してもあふれない）
	//【第15週-M0】ステージ設定の記録の分も足す（件数は0か1なので、あふれない）
	const uint64_t requiredBytes =
		cellCount * sizeof(int) + gimmickCount * sizeof(StageGimmickData) + paletteCount * sizeof(PaletteAssetFileRecord) +
		enemyCount * sizeof(StageEnemyData) +
		static_cast<uint64_t>(header.stageSettingsElementCount) * sizeof(StageSettingsFileRecord) +
		static_cast<uint64_t>(header.talkMarkerElementCount) * sizeof(StageTalkMarkerFileRecord); //【第21週-M6】件数は上限以下なので、あふれない

	if (requiredBytes > remaining) {
		ConsoleLogger::LogF("[LoadStageData] 件数から求めた大きさ（{}バイト）がファイルの残り（{}バイト）を超えています", requiredBytes, remaining);
		return false;
	}

	//----------------------------------------
	//3. マス・ギミック・対応表の記録を読む
	//----------------------------------------

	//実際のステージサイズが現状の最大値を超えている場合には、現状の最大値の方に合わせないと、
	//領域外アクセスが起こりうる事になってしまう
	const int EditorSize_WIDTH = min(header.save_EditorWidth, STAGE_X_MAX);
	const int EditorSize_HEIGHT = min(header.save_EditorHeight, STAGE_Y_MAX);

	//プリセットの方も合わせておく
	int EditorSize_Preset = header.save_EditorPreset;
	if (EditorSize_Preset < 0 || BackgroundPresetID::BG_PRESET_Last <= EditorSize_Preset) {
		EditorSize_Preset = static_cast<int>(BackgroundPresetID::BG_NONE);
	}

	//出力先のマスの配列を、現在の形の大きさで用意する（全部0）
	outContent.blockData.assign(EDITOR_VECTOR_MAXSIZE, 0);

	//保存時の形と、現在の形が完全に一致しているかどうかを判定する
	//★【第13週-M2】SaveDataVersionの一致も条件に加えてある★
	//レイヤー「数」が同じでも並びの意味が変わった版（v3未満）を、変換の経路へ通すため。
	//第11週-M5でv4になったが、v3→v4でマスの並びは変わっていないので、v3のファイルも変換の経路で
	//そのまま（変換なしの座標のコピー）読める
	//【AL-2 敵基盤3b】v5になったので、v4のファイルも変換の経路で読む（v4→v5でもマスの並びは変えていないので、結果は同じ）
	//【第15週-M0】v6になったので、v5のファイルも変換の経路で読む（v5→v6でもマスの並びは変えていないので、結果は同じ）
	const bool isSameShape =
		(header.SaveDataVersion == Now_SaveDataVersion) &&
		(header.save_STAGEX_MAX == STAGE_X_MAX) &&
		(header.save_STAGEY_MAX == STAGE_Y_MAX) &&
		(header.save_LayerCount == static_cast<int>(LayerID::LastLayer)) &&
		(header.save_DepthCount == static_cast<int>(DepthID::LastDepth));

	if (isSameShape) {

		//=== 形が完全に同じ場合：高速の経路（一括コピー） ===
		//（件数の検査で dataElementCount == 積 == EDITOR_VECTOR_MAXSIZE が保証されている）
		ifs.read(reinterpret_cast<char*>(outContent.blockData.data()), outContent.blockData.size() * sizeof(int));

		if (ifs.gcount() != static_cast<std::streamsize>(outContent.blockData.size() * sizeof(int))) {
			ConsoleLogger::LogF("[LoadStageData] Data read failed (file may be corrupted).");
			return false;
		}
	}
	else {

		//=== 形が違う場合：変換の経路（座標変換） ===
		ConsoleLogger::LogF("[LoadStageData] Shape mismatch detected (v{}). Using coordinate conversion path.", header.SaveDataVersion);

		//保存時の形から、レイヤー1つ分・ミニレイヤー1つ分のサイズを計算しておく
		//（0割りは、件数の検査でサイズが1以上であることを確かめているので起きない）
		const int oldLayerSizeMini = header.save_STAGEX_MAX * header.save_STAGEY_MAX;
		const int oldLayerSize = oldLayerSizeMini * header.save_DepthCount;

		//保存データを1要素(int)ずつ読み込みながら、座標変換して書き込んでいく
		for (size_t oldIndex = 0; oldIndex < header.dataElementCount; ++oldIndex) {

			//1マス分の値を読み込む
			int textureID = 0;
			ifs.read(reinterpret_cast<char*>(&textureID), sizeof(textureID));

			//読み込みに失敗した場合（ファイルがdataElementCountより短い＝壊れている）は打ち切る
			if (ifs.gcount() != static_cast<std::streamsize>(sizeof(textureID))) {
				ConsoleLogger::LogF("[LoadStageData] Data read failed during conversion (file may be corrupted).");
				return false;
			}

			//空白マス(textureID == 0)は変換する意味が無いのでスキップする（高速化のため）
			if (textureID == 0) {
				continue;
			}

			//oldIndexから、保存時の形を使って(layerID, depthID, x, y)を逆算する
			int layerID = static_cast<int>(oldIndex / oldLayerSize);

			//v3未満のセーブデータなら、layerIDを新しい並びへ変換する
			//第13週-M2でLayerID enumを空間順（Front/Default/Back）へ並べ替えたため
			if (header.SaveDataVersion < 3) {
				//【確認用】変換が効いているかを最初の1回だけ出す
				static bool s_logged = false;
				if (!s_logged) {
					s_logged = true;
					ConsoleLogger::LogF("[M2] v{}のセーブデータを読み込み中。layerIDを変換します", header.SaveDataVersion);
				}
				layerID = ConvertOldLayerIDToNew(layerID);
			}

			const int remainder1 = static_cast<int>(oldIndex % oldLayerSize);

			const int depthID = remainder1 / oldLayerSizeMini;
			const int remainder2 = remainder1 % oldLayerSizeMini;

			const int oldY = remainder2 / header.save_STAGEX_MAX;
			const int oldX = remainder2 % header.save_STAGEX_MAX;

			//.X座標はそのまま（左端＝0が起点なので変換不要）
			const int newX = oldX;

			//Y座標は下端（地面）基準に変換する
			//保存時点での「地面からの距離」を求める
			//Y座標は「配列全体(STAGE_Y_MAX)」ではなく「エディタの編集許可範囲(EditorHeight)」を基準に変換する
			//（実際にブロックが置かれるのはEditorHeightの範囲内だけなので、そこを基準にしないと
			//　配列全体からすると常に上寄りな配置データが、下端基準の計算で範囲外に弾かれてしまうため）
			const int oldBottomDistance = header.save_EditorHeight - 1 - oldY;
			const int newY = EditorSize_HEIGHT - 1 - oldBottomDistance;

			//現在の配列の範囲内に収まっているかを判定する（収まっていなければこのマスは捨てる）
			const bool isInRange =
				(0 <= newX && newX < STAGE_X_MAX) &&
				(0 <= newY && newY < STAGE_Y_MAX) &&
				(0 <= layerID && layerID < static_cast<int>(LayerID::LastLayer)) &&
				(0 <= depthID && depthID < static_cast<int>(DepthID::LastDepth));

			//範囲外なら次のマスへ
			if (!isInRange) {
				continue;
			}

			//現在の配列のインデックスを求めて書き込む
			const size_t newIndex = get_vectorIndex(static_cast<LayerID>(layerID), static_cast<DepthID>(depthID), newX, newY);
			outContent.blockData[newIndex] = textureID;
		}
	}

	//ギミックの記録（失敗ならロード全体を失敗にする）
	if (!LoadGimmickSection(ifs, header, outContent.gimmickData)) {
		return false;
	}

	//対応表の記録（同じく失敗ならロード全体を失敗にする）
	std::vector<PaletteAssetFileRecord> paletteRecords;
	if (!LoadPaletteSection(ifs, header, paletteRecords)) {
		return false;
	}

	//【AL-2 敵基盤3b】敵の記録（対応表の後ろ。同じく失敗ならロード全体を失敗にする。種類番号の確認もこの中で行う）
	if (!LoadEnemySection(ifs, header, outContent.enemyData)) {
		return false;
	}

	//【第15週-M0】ステージ設定の記録（敵の後ろ。同じく失敗ならロード全体を失敗にする。v5以下は敵全滅・マーカー無し）
	if (!LoadStageSettingsSection(ifs, header, outContent.stageSettings, outContent.stageSettingsWarnings)) {
		return false;
	}

	//【第21週-M6 掛け合い③】会話の印の記録（ステージ設定の後ろ。v6以下は0件。範囲外の値の記録は読み捨てる）
	for (size_t i = 0; i < header.talkMarkerElementCount; ++i) {
		StageTalkMarkerFileRecord record;
		ifs.read(reinterpret_cast<char*>(&record), sizeof(StageTalkMarkerFileRecord));
		if (ifs.gcount() != static_cast<std::streamsize>(sizeof(StageTalkMarkerFileRecord))) {
			ConsoleLogger::LogF("[LoadStageData] Talk marker read failed (file may be corrupted).");
			return false;
		}
		StageTalkMarker marker;
		if (FromTalkMarkerRecord(record, marker, outContent.stageSettingsWarnings)) {
			outContent.stageSettings.talkMarkers.push_back(std::move(marker));
		}
	}

	//----------------------------------------
	//4. 版が3未満なら、ギミックのlayerIDをConvertOldLayerIDToNewで変換する（マスの変換と同じ条件）
	//----------------------------------------
	if (header.SaveDataVersion < 3) {
		for (StageGimmickData& gimmick : outContent.gimmickData) {
			gimmick.layerID = static_cast<LayerID>(ConvertOldLayerIDToNew(static_cast<int>(gimmick.layerID)));
		}
	}

	//----------------------------------------
	//5. 配置物の印の付け直し（このファイルのRebuildPlacedObjectMarkers()。捨てた件数・上書きした件数をログ）
	//【AL-2 敵基盤3a】ギミックだけの RebuildGimmickMarkers() から、全種類を扱う形にした（今はギミックだけなので結果は同じ）
	//----------------------------------------
	{
		int droppedCount = 0;
		int overwrittenBlockCount = 0;
		const int placedCount = RebuildPlacedObjectMarkers(outContent, droppedCount, overwrittenBlockCount);
		ConsoleLogger::LogF("[LoadStageData] 配置物の印を付け直しました：置いた{}件／捨てた{}件／ブロックを上書きしたマス{}個",
			placedCount, droppedCount, overwrittenBlockCount);
	}

	//----------------------------------------
	//6. 掃除：想定外の値のマスを0にする（件数をログ）
	//----------------------------------------
	{
		const int cleanedCount = SanitizeCells(outContent.blockData);
		if (cleanedCount > 0) {
			ConsoleLogger::LogF("[LoadStageData] 想定外の値のマスを{}個、空白(0)に戻しました", cleanedCount);
		}
	}

	//----------------------------------------
	//7. 対応表の組み立て
	//----------------------------------------
	outContent.paletteTable.BuildFromLoad(header.SaveDataVersion, paletteRecords, outContent.blockData);

	//エディタの幅・高さ・背景
	outContent.editorWidth = EditorSize_WIDTH;
	outContent.editorHeight = EditorSize_HEIGHT;
	outContent.editorBGPresetID = EditorSize_Preset;

	//----------------------------------------
	//8.【第15週-M0】ステージ設定の読み込み時の確認（仕様書5-3）
	//★ステージの大きさが決まった後で行う★（はみ出しの確認に使うため）
	//----------------------------------------
	ValidateStageSettings(outContent.stageSettings, EditorSize_WIDTH, EditorSize_HEIGHT, outContent.stageSettingsWarnings);
	LogMarkerFootprintConflicts(outContent);

	//ここまで来たら成功（一部が範囲外で捨てられていても、処理自体は成功扱い）
	ConsoleLogger::LogF("[LoadStageData] Load completed (v{}, {}). Cells: {} / Gimmicks: {} / PaletteAssets: {} / Enemies: {}",
		header.SaveDataVersion, isSameShape ? "same shape" : "coordinate conversion",
		outContent.blockData.size(), outContent.gimmickData.size(), paletteRecords.size(), outContent.enemyData.size());

	return true;
}




/*

//開発ツール時に使う、ボタンの配置を読み込む
bool sceneMainDeveloperTools::ToolPosSet(void) {

	//機能No.,機能ID,モニターID,左x座標,上y座標,右x座標,下y座標の順番

	string str_buf;
	string str_coonma_buf;
	string input_csv_file_path = "asset/developer_AssetFolder/Toolpos.bin";
	int line_num = 0;
	int line_i = 0;
	//縦237,横316

	//読み込む
	ifstream ifs_csv_file(input_csv_file_path, std::ios::binary);

	if (!ifs_csv_file.is_open()) {
		cout << "ファイルを開けませんでした。" << endl;
		//これ(DirectX_2Dver)だと上のエラーメッセージが出てこないので、テキストボックスで表示しておく
		MessageBoxA(NULL, "ファイルを開けませんでした。", "読み込みエラー", MB_OK);
		return false;
	}
	skip_utf8_bom(ifs_csv_file); //BomSkip



	//１行目は捨てデータ
	getline(ifs_csv_file, str_buf); //１行目の取得


	//配置一覧を取得する
	for (int i = 0; i < ToolID_Last; i++) {
		//機能No.,機能ID,モニターID,左x座標,上y座標,右x座標,下y座標の順番。
		//ここの座標は左上原点で取られているので気を付ける
		//この内、機能No.と機能ID,だけはすでに「enum_ToolID」で設定されているので必要ない
		//そもそもIDの方は要らないけどね！！

		ColorListData supVecl4_Set;
		objPos_dev supObjPos_Set;

		getline(ifs_csv_file, str_buf); //n行目の取得
		str_buf = nrErase(str_buf); //改行文字を削除する
		istringstream i_stream(str_buf);//データ回収

		//要らない最初のnoとID名の切り取り
		getline(i_stream, str_coonma_buf, ','); //機能No.
		getline(i_stream, str_coonma_buf, ','); //機能ID
		//getline(i_stream, str_coonma_buf, ','); //なんかもう一個要るらしい(IDでコンマ入れてるから空白もう一個要る)


		getline(i_stream, str_coonma_buf, ','); //コンマ区切りの取得
		int sup_num = atoi(str_coonma_buf.c_str());
		//ここが2の時は設定画面なので変える
		if (sup_num == 2) {
			supObjPos_Set.MoniterSetting = true;
		}

		getline(i_stream, str_coonma_buf, ','); //コンマ区切りの取得
		supObjPos_Set.start.x = atoi(str_coonma_buf.c_str());

		getline(i_stream, str_coonma_buf, ','); //コンマ区切りの取得
		supObjPos_Set.start.y = atoi(str_coonma_buf.c_str());

		getline(i_stream, str_coonma_buf, ','); //コンマ区切りの取得
		supObjPos_Set.end.x = atoi(str_coonma_buf.c_str());

		getline(i_stream, str_coonma_buf, ','); //コンマ区切りの取得
		supObjPos_Set.end.y = atoi(str_coonma_buf.c_str());

		//ここの位置とサイズ確保で＋１しているのはサイズがズレるから

		//中心位置を確保する
		Vector2 sup_Pos;
		sup_Pos.x = (supObjPos_Set.start.x + supObjPos_Set.end.x + 1) / 2.0f;
		sup_Pos.y = (supObjPos_Set.start.y + supObjPos_Set.end.y + 1) / 2.0f;
		//これを左上原点に変える
		sup_Pos = UpleftToCenter(MakeFloat2(sup_Pos.x, sup_Pos.y));
		//その後、センター位置に代入しておく
		supObjPos_Set.Center.x = sup_Pos.x;
		supObjPos_Set.Center.y = sup_Pos.y;

		//サイズの確保（endの方が大きいのでそこから引く）
		supObjPos_Set.Size.x = (supObjPos_Set.end.x - supObjPos_Set.start.x) + 1;
		supObjPos_Set.Size.y = (supObjPos_Set.end.y - supObjPos_Set.start.y) + 1;

		ToolButton.push_back(supObjPos_Set);
	}

}


//色ごとのスコアランキング情報の取得
int8_t getRankingData(int* rankingData, const int8_t colorCount) {
	//ランキングはバイナリデータで各色１０行ずつ保管されている

	string str_buf;
	string input_csv_file_path = "asset/BinaryData/ScoreRanking.bin";
	int line_num = 0;
	int line_i = 0;
	//縦237,横316

	//二色から六色の間
	int startID = (colorCount - 2) * 10;
	int endID = startID + 10;

	//読み込む
	ifstream ifs_csv_file(input_csv_file_path, std::ios::binary);

	if (!ifs_csv_file.is_open()) {
		cout << "ファイルを開けませんでした。" << endl;
		return -1;
	}
	skip_utf8_bom(ifs_csv_file);

	while (getline(ifs_csv_file, str_buf)) {
		istringstream i_stream(str_buf);

		if (startID <= line_i)
		{
			str_buf = nrErase(str_buf);
			rankingData[line_num] = stoi(str_buf);
			line_num++;
		}
		//収集場所を超えた場合はループを終える
		if (endID <= line_i) {
			break;
		}

		line_i++;
	}

	return 0;

}*/

//色ごとのスコアランキング情報の更新
/*int8_t setRankingData(int* rankingData, const int8_t colorCount) {
	//ランキングはバイナリデータで各色１０行ずつ保管されている

	//一度データを全て取り出す
	const int endNum = (6 - 1) * 10;
	int ranking[endNum];

	string str_buf;
	string input_csv_file_path = "asset/BinaryData/ScoreRanking.bin";
	int line_num = 0;
	int line_i = 0;
	//縦237,横316

	//二色から六色の間
	int startID = (colorCount - 2) * 10;
	int endID = startID + 10;

	//読み込む
	ifstream ifs_csv_file(input_csv_file_path, std::ios::binary);

	if (!ifs_csv_file.is_open()) {
		cout << "ファイルを開けませんでした。" << endl;
		return -1;
	}
	skip_utf8_bom(ifs_csv_file);

	while (getline(ifs_csv_file, str_buf)) {
		istringstream i_stream(str_buf);

		str_buf = nrErase(str_buf);

		//エラー対策、あるいは最後の改行対策
		if (str_buf != "") {
			ranking[line_i] = stoi(str_buf);
		}

		line_i++;
	}

	for (int i = startID; i < endID; i++) {
		ranking[i] = rankingData[i - startID];
	}

	//読み込む
	ofstream outFile(input_csv_file_path, std::ios::binary);

	if (!outFile.is_open()) {
		cout << "データがありません" << endl;
		return -1;
	}


	//utf-8 BOM　のための二行
	const unsigned char UTF8_BOM[] = { 0xEF, 0xBB, 0xBF };
	outFile.write(reinterpret_cast<const char*>(UTF8_BOM), 3);

	for (int i = 0; i < endNum; i++) {
		str_buf = to_string(ranking[i]);

		outFile << str_buf << endl;

		line_i++;
	}

	return 0;

}*/

// CSV風に1行をカンマで分割（キャラデータ）
// 文字列を「,」で分割して vector<string> に格納
/*void splitByComma(const string& input, class_CharaDatas* p_Chara_Database, int DatabaseID) {
	vector<string> result;
	stringstream ss(input);
	string token;

	int line_j = 0;


	while (getline(ss, token, ',')) {

		//データの最後のみ改行コード削除
		if (line_j == Dataend_Chara - 1) {
			token = nrErase(token);
		}

		p_Chara_Database[DatabaseID].CharaDefaultDataWrite(line_j, token);
		line_j++;
	}
}*/

// CSV風に1行をカンマで分割（プレイヤーデータ）
// 文字列を「,」で分割して vector<string> に格納
/*
int splitByComma(const string& input, class_PlayerData* p_playerDatabase) {
	vector<string> result;
	stringstream ss(input);
	string token;

	int line_j = 0;
	int Gamemode = 0;

	while (getline(ss, token, ',')) {

		//データの最後のみ改行コード削除
		if (line_j == Dataend_player - 1) {
			token = nrErase(token);
		}

		if (line_j == ID_GameMode) {
			p_playerDatabase->PlayDataWrite(line_j, stoi(token));

			//ゲームモードによってキャラデータのデータ容量を変える必要がある
			//なので、ゲームモードの数字を返す必要があり、その分を別でおいておく必要がある
			Gamemode = stoi(token);

			//ゲームモードの調査
			//それ以外のモードは現状存在しない
			if (Gamemode != mode_Normal && Gamemode != mode_Hard && Gamemode != mode_Endless) {
				cout << "不正なモードを検知しました" << endl;
				return 0;
			}
		}
		else {
			p_playerDatabase->PlayDataWrite(line_j, stoi(token));
		}
		line_j++;
	}

	return Gamemode;
}

// 指定されたファイルから、指定した行番号の行を取得（BOM対応、UTF-8、改行付き）
string getLineFromUTF8BOMFile(const string& filename, size_t targetLine) {
	const unsigned char UTF8_BOM[] = { 0xEF, 0xBB, 0xBF };

	ifstream file(filename, ios::binary);
	if (!file) {
		cerr << "ファイルを開けません: " << filename << endl;
		return "";
	}

	// BOM確認
	char bom[3];
	file.read(bom, 3);
	if (!(static_cast<unsigned char>(bom[0]) == UTF8_BOM[0] &&
		static_cast<unsigned char>(bom[1]) == UTF8_BOM[1] &&
		static_cast<unsigned char>(bom[2]) == UTF8_BOM[2])) {
		// BOMがなければ先頭に戻す
		file.seekg(0);
	}

	string line;
	size_t currentLine = 1;
	char ch;
	while (file.get(ch)) {
		line += ch;

		if (ch == '\n') {
			if (currentLine == targetLine) {
				// 改行を取り除く
				if (!line.empty() && line.back() == '\n') line.pop_back();
				if (!line.empty() && line.back() == '\r') line.pop_back();
				return line;
			}
			line.clear();
			++currentLine;
		}
	}

	// 最後の行（末尾に改行がない場合）
	if (!line.empty() && currentLine == targetLine) {
		if (!line.empty() && line.back() == '\r') line.pop_back();
		return line;
	}

	cerr << "指定された行（" << targetLine << "）はファイルに存在しません。" << endl;
	return "";
}

//データの一部を読み込む
int CharaDefaultDataLoad(int charaID, int dataid, string* filedata) {
	string str_buf;
	string str_coonma_buf;
	string input_csv_file_path = "asset/BinaryData/ScoreRanking.txt";
	int line_num = 0;
	int line_i = 0, line_j = 0;
	//縦237,横316

	//読み込む
	ifstream ifs_csv_file(input_csv_file_path);

	if (!ifs_csv_file.is_open()) {
		cout << "ファイルを開けませんでした。" << endl;
		return -1;
	}
	skip_utf8_bom(ifs_csv_file);

	while (getline(ifs_csv_file, str_buf)) {
		istringstream i_stream(str_buf);

		if (line_i == charaID || charaID == -1)
		{
			while (getline(i_stream, str_coonma_buf, ',')) {
				if (line_j == dataid || dataid == -1) {
					str_coonma_buf = nrErase(str_coonma_buf);
					filedata[line_num] = str_coonma_buf;
					line_num++;
				}
				//データ全体の収集ではなく、そのデータIDを超えたときにはループを終わる
				if (line_j > dataid && dataid != -1) {
					break;
				}
				line_j++;
			}
		}
		//キャラ全体の収集ではなく、そのキャラデータIDを超えたときにはループを終わる
		if (line_j > charaID && charaID != -1) {
			break;
		}

		line_i++;
		line_j = 0;
	}
}

//データを一行ずつ読み込む
int CharaDefaultDataLoad(int charaID, int DatabaseID, class_CharaDatas* p_Chara_Database) {

	string filename = "DataFiles/EroDungeon-Precure_Datas.bin";

	//１行目は列名なんで飛ばす必要性がある
	size_t lineToRead = charaID + 1;  // ← ★ ここで行番号を指定（1行目から数える）

	// 指定行を取得
	string line = getLineFromUTF8BOMFile(filename, lineToRead);

	if (!line.empty()) {
		// カンマで分割
		splitByComma(line, p_Chara_Database, DatabaseID);
	}

	return 0;

}*/

//モード共通セーブデータロード
/*class_CharaDatas* LoadSaveData(int SaveDataID, class_PlayerData* p_playerDatabase, class_CharaDatas* p_Chara_Database_PLB) {
	string str_buf;
	string str_coonma_buf;
	string input_csv_file_path = "SaveDataFiles/Save_" + to_string(SaveDataID) + ".bin";
	int line_num = 0;
	int Gamemode = 0;
	int line_i = 0, line_j = 0;
	//縦237,横324

	//１行目は列名なんで飛ばす必要性がある
	size_t lineToRead = 1;  // ← ★ ここで行番号を指定（1行目から数える）

	// 最初のプレイヤーデータ
	string line = getLineFromUTF8BOMFile(input_csv_file_path, lineToRead);

	if (!line.empty()) {
		// カンマで分割
		Gamemode = splitByComma(line, p_playerDatabase);
	}

	//ゲームモードが0なら不正モードなのでロードをキャンセルする
	if (Gamemode == 0) {
		return NULL;
	}

	//そのゲームモードの人数に適したデータ数にする
	delete[] p_Chara_Database_PLB;
	p_Chara_Database_PLB = new class_CharaDatas[Gamemode];

	//行番号はプレイヤーデータとの通算になる
	lineToRead++;
	for (int i = 0; i < Gamemode; i++) {
		string line = getLineFromUTF8BOMFile(input_csv_file_path, lineToRead);
		splitByComma(line, p_Chara_Database_PLB, i);
		lineToRead++;
	}

	return p_Chara_Database_PLB;
}

//ノーマル、ハード、エンドレスモードのセーブデータ保存
int SaveDataSave(int SaveDataID, class_PlayerData* p_playerDatabase, class_CharaDatas* p_Chara_DatabasePLB) {
	string str_buf;
	string str_coonma_buf;
	string output_csv_file_path = "SaveDataFiles/Save_" + to_string(SaveDataID) + ".bin";
	//キャラデータのカウント
	int Datanum = 0;
	int line_i = 0, line_j = 0;
	//縦237,横316

	int Gamemode = p_playerDatabase->returnPlayData(ID_GameMode);

	//読み込む
	ofstream outFile(output_csv_file_path, std::ios::binary);

	if (!outFile.is_open()) {
		cout << "データがありません" << endl;
		return -1;
	}

	//utf-8 BOM　のための二行
	const unsigned char UTF8_BOM[] = { 0xEF, 0xBB, 0xBF };
	outFile.write(reinterpret_cast<const char*>(UTF8_BOM), 3);

	while (true) {
		str_buf = "";
		//istringstream i_stream(str_buf);

		//最初にプレイヤーデータを保存する
		if (line_i == 0) {

			//プレイヤーデータのデータ数まで繰り返す
			for (line_j = 0; line_j < Dataend_player; line_j++)
			{
				str_buf += to_string(p_playerDatabase->returnPlayData(line_j));

				if (line_j != Dataend_player - 1) {
					str_buf += ",";
				}
			}
		}
		else {
			//filedata[line_num] = str_coonma_buf;
			//p_Chara_DatabasePLB[line_i - 1].CharaDefaultDataWrite(line_j, str_coonma_buf);
			for (line_j = 0; line_j < Dataend_Chara; line_j++) {

				//bool型は途中から入り、データの最後まで他の型になることはない
				if (boolStart_charaData <= line_j) {
					if (p_Chara_DatabasePLB[Datanum].returnChDa_bool(line_j)) {
						str_buf += "TRUE";
					}
					else {
						str_buf += "FALSE";
					}
				}
				//str型は最初の方にある三つだけ
				else if (strStart_charaData <= line_j && line_j <= strEnd_charaData) {
					str_buf += p_Chara_DatabasePLB[Datanum].returnChDa_str(line_j);
				}
				//int型は最初の一つとstr,boolの間
				else {
					str_buf += to_string(p_Chara_DatabasePLB[Datanum].returnChDa_int(line_j));
				}

				if (line_j != Dataend_Chara - 1) {
					str_buf += ",";
				}
			}
			Datanum++;
		}
		outFile << str_buf << endl;

		line_i++;
		line_j = 0;

		//cout << "データ保存" << line_i << endl;
		//line_j = 0;

		//ゲームモードによって終了回数が変わるので注意
		//ゲームモード内部は各モードのキャラ人数となっているので、
		//キャラ人数＋プレイヤーデータ分で換算する
		if (line_i == Gamemode + 1) {
			break;
		}
	}
}

//ファイルがあるかどうか
bool FileCheck(int saveID) {

	string input_csv_file_path = "SaveDataFiles/Save_" + to_string(saveID) + ".bin";
	//読み込む
	ifstream ifs_csv_file(input_csv_file_path);

	if (!ifs_csv_file.is_open()) {
		//cout << "ファイルを開けませんでした。" << endl;
		return false;
	}

	return true;
}*/
