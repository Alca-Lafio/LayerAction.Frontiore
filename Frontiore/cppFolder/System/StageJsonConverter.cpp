//ステージデータのデバッグ用バイナリ⇒JSON変換（第6週-M3）
//あくまでデバッグ確認用。実際のセーブ/ロードにはFileLoad.cppを使うこと。

#include "../../headerFolder/System/StageJsonConverter.h"

#ifdef _DEBUG

#include <filesystem>
#include <fstream>
#include <ctime>
#include <cstring>
#include <array> //std::array（枠ごとの使用数。第11週-M5）を使うために必要

#include "glaze/glaze.hpp" //JSON変換に使用（External/includeにパスが通っている前提）

#include "../../headerFolder/System/ConsoleLogger.h"
#include "../../headerFolder/System/constantFile.h"
#include "../../headerFolder/mainHeader/TuningParamRegistration.h" //【AL-2 敵基盤3b】GetEnemyTypeKeyName()（敵の種類名）を使うために必要

using namespace std;

//LayerIDを文字列に変換する
const char* LayerIDToString(LayerID id) {
	switch (id) {
	case LayerID::Layer_Default: return "Layer_Default";
	case LayerID::Layer_Front:   return "Layer_Front";
	case LayerID::Layer_Back:    return "Layer_Back";
	}
	//想定外の値が来た場合の保険
	return "Unknown_Layer";
}

//DepthIDを文字列に変換する
const char* DepthIDToString(DepthID id) {
	switch (id) {
	case DepthID::Depth_Near:     return "Depth_Near";
	case DepthID::Depth_MidNear:  return "Depth_MidNear";
	case DepthID::Depth_Middle:   return "Depth_Middle";
	case DepthID::Depth_MidFar:   return "Depth_MidFar";
	case DepthID::Depth_Far:      return "Depth_Far";
	}
	//想定外の値が来た場合の保険
	return "Unknown_Depth";
}

//time_t（保存時刻）を、人間が読める日付文字列に変換する
static string FormatSaveDataTime(time_t rawTime) {

	//time_t → struct tm（年月日時分秒がバラバラに入った構造体）へ変換
	struct tm timeInfo = {};
	errno_t err = localtime_s(&timeInfo, &rawTime);

	//変換に失敗した場合は諦めて生の数値を文字列化して返す
	if (err != 0) {
		return std::to_string(rawTime);
	}

	//"YYYY-MM-DD HH:MM:SS" の形式に整形する
	char buffer[64] = {};
	strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M:%S", &timeInfo);

	return string(buffer);
}

//dense array（vecBD_BlockDataList相当）から、非0マスのみを抽出してリスト化する
static vector<BlockDebugEntry> BuildNonZeroBlockList(const std::vector<int>& blockData) {

	vector<BlockDebugEntry> result;

	//get_vectorIndex()（BlockData.cpp）の計算式の逆算に使う、塊のサイズを先に求めておく
	//配列番号 = (layerID × layerSize) + (depthID × layerSizeMini) + (y × STAGE_X_MAX) + x
	const size_t layerSizeMini = static_cast<size_t>(STAGE_X_MAX) * static_cast<size_t>(STAGE_Y_MAX);
	const size_t layerSize = layerSizeMini * static_cast<size_t>(DepthID::LastDepth);

	for (size_t index = 0; index < blockData.size(); ++index) {

		const int textureID = blockData[index];

		//空白マスは対象外（デバッグ確認用なので、配置されているマスだけで十分）
		if (textureID == 0) {
			continue;
		}

		//インデックスから (layerID, depthID, x, y) を逆算する
		const int layerID = static_cast<int>(index / layerSize);
		const size_t remainder1 = index % layerSize;

		const int depthID = static_cast<int>(remainder1 / layerSizeMini);
		const size_t remainder2 = remainder1 % layerSizeMini;

		const int y = static_cast<int>(remainder2 / STAGE_X_MAX);
		const int x = static_cast<int>(remainder2 % STAGE_X_MAX);

		BlockDebugEntry entry;
		entry.gridX = x;
		entry.gridY = y;
		entry.layerName = LayerIDToString(static_cast<LayerID>(layerID));
		entry.depthName = DepthIDToString(static_cast<DepthID>(depthID));
		entry.textureID = textureID;

		result.push_back(entry);
	}

	return result;
}

//出力先のJSONパスを組み立てる（DEBUG_JSON_OUTPUT_FOLDER ＋ 元のファイル名＋拡張子だけ.json）
static string BuildDebugJsonPath(const std::string& sourceBinPath) {

	std::filesystem::path srcPath(sourceBinPath);

	//ファイル名部分だけを取り出し、拡張子を.jsonに差し替える
	std::filesystem::path fileNameOnly = srcPath.filename();
	fileNameOnly.replace_extension(".json");

	//出力先フォルダ（constantFile.hの定数）と結合する
	std::filesystem::path outPath = std::filesystem::path(DEBUG_JSON_OUTPUT_FOLDER) / fileNameOnly;

	return outPath.string();
}

//第11週-M5：対応表の記録（固定長）を、JSON用の一覧に詰め替える
static vector<PaletteAssetDebugEntry> BuildPaletteAssetList(const std::vector<PaletteAssetFileRecord>& records) {

	vector<PaletteAssetDebugEntry> result;
	result.reserve(records.size());

	for (const PaletteAssetFileRecord& record : records) {

		PaletteAssetDebugEntry entry;
		entry.slotIndex = record.slotIndex;
		entry.assetID = record.assetID;
		entry.originHash = record.originHash;

		//状態を文字列にする
		switch (static_cast<PaletteSlotKind>(record.kind)) {
		case PaletteSlotKind::BuiltIn:  entry.kind = "BuiltIn"; break;
		case PaletteSlotKind::External: entry.kind = "External"; break;
		default:                        entry.kind = "Unknown"; break;
		}

		//表示名（固定長・末尾0）をstd::stringへ。0が無くても欄の大きさで止まるようにする
		size_t length = 0;
		while (length < PALETTE_ASSET_RECORD_NAME_SIZE && record.displayName[length] != '\0') {
			length++;
		}
		entry.displayName = string(record.displayName, length);

		result.push_back(entry);
	}

	return result;
}

//【AL-2 敵基盤3b】敵の配置の一覧を、JSON用の一覧に詰め替える（種類名・マス座標・レイヤー名・depth名）
static vector<EnemyDebugEntry> BuildEnemyList(const std::vector<StageEnemyData>& enemies) {

	vector<EnemyDebugEntry> result;
	result.reserve(enemies.size());

	for (const StageEnemyData& enemy : enemies) {
		EnemyDebugEntry entry;
		entry.typeName = GetEnemyTypeKeyName(enemy.typeID);
		entry.gridX = enemy.gridX;
		entry.gridY = enemy.gridY;
		entry.layerName = LayerIDToString(enemy.layerID);
		entry.depthName = DepthIDToString(enemy.depthID);
		result.push_back(entry);
	}

	return result;
}

//【第15週-M0】マーカー1個分を、JSON用に詰め替える（無ければ空のまま）
static std::optional<MarkerDebugEntry> BuildMarkerEntry(const std::optional<StageMarkerData>& marker) {
	if (!marker.has_value()) {
		return std::nullopt;
	}
	MarkerDebugEntry entry;
	entry.gridX = marker->gridX;
	entry.gridY = marker->gridY;
	entry.layerName = LayerIDToString(marker->layerID);
	entry.depthName = DepthIDToString(marker->depthID);
	return entry;
}

//【第15週-M0】ステージ設定を、JSON用に詰め替える（クリア条件の種類は名前で出す）
static StageSettingsDebugEntry BuildStageSettingsEntry(const StageSettings& settings) {
	StageSettingsDebugEntry entry;
	entry.clearCondition = GetClearConditionKeyName(settings.clearCondition);
	entry.start = BuildMarkerEntry(settings.start);
	entry.goal = BuildMarkerEntry(settings.goal);
	return entry;
}

bool ExportStageDataToDebugJson(const StageSaveHeader& header, const std::vector<int>& blockData,
	const std::vector<PaletteAssetFileRecord>& paletteRecords, const std::vector<StageEnemyData>& enemies,
	const StageSettings& stageSettings, const std::string& sourceBinPath) {

	//ヘッダー相当の情報を、JSON用の構造体に詰め替える
	StageDebugJsonRoot debugRoot;
	debugRoot.magicNumber = header.magicNumber;
	debugRoot.saveDataVersion = header.SaveDataVersion;
	debugRoot.dataElementCount = header.dataElementCount;
	debugRoot.gimmickElementCount = header.gimmickElementCount;
	debugRoot.paletteAssetElementCount = header.paletteAssetElementCount;
	debugRoot.enemyElementCount = header.enemyElementCount; //【AL-2 敵基盤3b】
	debugRoot.stageSettingsElementCount = header.stageSettingsElementCount; //【第15週-M0】
	debugRoot.saveDataTime = FormatSaveDataTime(header.SaveDataTime);
	debugRoot.stageName = string(header.stageName); //char[128] → std::string
	debugRoot.save_STAGEX_MAX = header.save_STAGEX_MAX;
	debugRoot.save_STAGEY_MAX = header.save_STAGEY_MAX;
	debugRoot.save_LayerCount = header.save_LayerCount;
	debugRoot.save_DepthCount = header.save_DepthCount;
	debugRoot.save_EditorWidth = header.save_EditorWidth;
	debugRoot.save_EditorHeight = header.save_EditorHeight;
	debugRoot.save_EditorPreset = header.save_EditorPreset;

	//dense arrayから、非0マスのみを抽出する
	debugRoot.blocks = BuildNonZeroBlockList(blockData);

	//第11週-M5：対応表の記録を詰め替える
	debugRoot.paletteAssets = BuildPaletteAssetList(paletteRecords);

	//【AL-2 敵基盤3b】敵の一覧を詰め替える
	debugRoot.enemies = BuildEnemyList(enemies);

	//【第15週-M0】ステージ設定を詰め替える
	debugRoot.stageSettings = BuildStageSettingsEntry(stageSettings);

	//出力先パスを組み立てる
	const string jsonPath = BuildDebugJsonPath(sourceBinPath);

	//JSON文字列へ変換する
	//※glazeのバージョン差でAPIのシグネチャが変わる可能性がある。
	//　もしここでコンパイルエラーが出た場合は、External/include/glaze/内のヘッダーか
	//　ドキュメントでwrite_json系の正確な書き方を確認すること（v2.8.4時点のもの）。
	string jsonBuffer;
	auto writeError = glz::write_json(debugRoot, jsonBuffer);

	if (writeError) {
		ConsoleLogger::LogF("[ExportStageDataToDebugJson] JSON変換に失敗しました。Path: {}", jsonPath);
		return false;
	}

	//ファイルへ書き込む
	std::ofstream ofs(jsonPath);
	if (!ofs.is_open()) {
		ConsoleLogger::LogF("[ExportStageDataToDebugJson] JSONファイルを開けませんでした。Path: {}", jsonPath);
		return false;
	}

	ofs << jsonBuffer;

	ConsoleLogger::LogF("[ExportStageDataToDebugJson] JSON出力完了。Path: {} / 配置マス数: {}", jsonPath, debugRoot.blocks.size());

	return true;
}

bool ExportStageDataToDebugJson(const std::vector<int>& blockData, const PaletteAssetTable& paletteTable,
	int editorWidth, int editorHeight, int editorBGPresetID, const std::string& sourceBinPath,
	const std::vector<StageEnemyData>& enemies, const StageSettings& stageSettings) {

	//第11週-M5：対応表の記録を、SaveStageData()と同じやり方（使用数1以上の枠だけ）で作る
	std::array<int, PALETTE_SLOT_ARRAY_SIZE> usage{};
	paletteTable.CountUsage(blockData, usage);
	const std::vector<PaletteAssetFileRecord> records = paletteTable.BuildFileRecords(usage);

	//SaveStageData()と同じ組み立て方で、一時的なヘッダーを作る
	//（あくまでデバッグ表示用の一時データであり、実際のバイナリファイルには一切書き込まない）
	StageSaveHeader tempHeader;
	tempHeader.magicNumber = STAGE_SAVE_MAGIC_NUMBER;
	tempHeader.SaveDataVersion = Now_SaveDataVersion;
	tempHeader.dataElementCount = blockData.size();
	tempHeader.gimmickElementCount = 0; //この経路ではギミックの一覧を受け取らないため0のまま
	tempHeader.paletteAssetElementCount = records.size();
	tempHeader.enemyElementCount = enemies.size(); //【AL-2 敵基盤3b】
	tempHeader.stageSettingsElementCount = 1;      //【第15週-M0】保存と同じく常に1件
	tempHeader.SaveDataTime = time(nullptr);
	strcpy_s(tempHeader.stageName, sizeof(tempHeader.stageName), "TestStage");
	tempHeader.save_STAGEX_MAX = STAGE_X_MAX;
	tempHeader.save_STAGEY_MAX = STAGE_Y_MAX;
	tempHeader.save_LayerCount = static_cast<int>(LayerID::LastLayer);
	tempHeader.save_DepthCount = static_cast<int>(DepthID::LastDepth);
	tempHeader.save_EditorWidth = editorWidth;
	tempHeader.save_EditorHeight = editorHeight;
	tempHeader.save_EditorPreset = editorBGPresetID;

	return ExportStageDataToDebugJson(tempHeader, blockData, records, enemies, stageSettings, sourceBinPath);
}

#endif //_DEBUG