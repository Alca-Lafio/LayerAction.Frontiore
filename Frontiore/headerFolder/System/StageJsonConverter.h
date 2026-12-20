
#pragma once

#include <string>
#include <vector>

#include "../mainHeader/BlockData.h" //StageSaveHeader・LayerID・DepthIDを使うため
#include "../mainHeader/PaletteAssetTable.h" //PaletteAssetTable・PaletteAssetFileRecord（第11週-M5：対応表の出力）を使うため
#include "../mainHeader/EnemyPlacementData.h" //【AL-2 敵基盤3b】StageEnemyData（敵の一覧の出力）を使うため
#include "../mainHeader/StageSettings.h" //【第15週-M0】StageSettings（ステージ設定の出力）を使うため

#include <optional> //【第15週-M0】std::optional（無いマーカー）を使うため

#ifdef _DEBUG

//======================================================
// デバッグ用JSON出力：1マス分のデータ（非0マスのみが対象）
//======================================================
struct BlockDebugEntry {
	int gridX = 0;
	int gridY = 0;
	std::string layerName;   //LayerIDを文字列化したもの（例："Layer_Front"）
	std::string depthName;   //DepthIDを文字列化したもの（例："Depth_Middle"）
	int textureID = 0;
};

//======================================================
// デバッグ用JSON出力：対応表の1枠分（第11週-M5）
//======================================================
struct PaletteAssetDebugEntry {
	int slotIndex = 0;        //枠番号（1〜119）
	std::string kind;         //枠の状態を文字列化したもの（"BuiltIn"／"External"／"Unknown"）
	uint32_t assetID = 0;     //外部画像のID
	uint32_t originHash = 0;  //外部画像のoriginHash
	std::string displayName;  //表示名
};

//======================================================
// デバッグ用JSON出力：敵1体分（【AL-2 敵基盤3b】）
//======================================================
struct EnemyDebugEntry {
	std::string typeName;  //種類名（CSV・連結キーと同じ英字。例："Default"）
	int gridX = 0;
	int gridY = 0;
	std::string layerName; //LayerIDを文字列化したもの
	std::string depthName; //DepthIDを文字列化したもの
};

//======================================================
// デバッグ用JSON出力：マーカー1個分（【第15週-M0】）
//======================================================
struct MarkerDebugEntry {
	int gridX = 0;         //足元のX
	int gridY = 0;         //足元のY
	std::string layerName; //LayerIDを文字列化したもの
	std::string depthName; //DepthIDを文字列化したもの
};

//======================================================
// デバッグ用JSON出力：ステージ設定（【第15週-M0】）
//======================================================
//無いマーカーは std::optional の空で表す（glaze は空の optional を書かない＝項目が無ければ「無い」）
struct StageSettingsDebugEntry {
	std::string clearCondition;           //クリア条件のキー名（例："GoalReach"。手で書き換えやすいよう名前で出す）
	std::optional<MarkerDebugEntry> start; //スタート（無ければ空）
	std::optional<MarkerDebugEntry> goal;  //ゴール（無ければ空）
};

//======================================================
// デバッグ用JSON出力：ルート構造体（ヘッダー相当＋非0マス一覧＋対応表＋敵）
//======================================================
struct StageDebugJsonRoot {
	uint32_t magicNumber = 0;
	int saveDataVersion = 0;
	size_t dataElementCount = 0;
	size_t gimmickElementCount = 0;      //第11週-M5：ギミックの件数
	size_t paletteAssetElementCount = 0; //第11週-M5：対応表の記録の件数
	size_t enemyElementCount = 0;        //【AL-2 敵基盤3b】敵の記録の件数
	size_t stageSettingsElementCount = 0; //【第15週-M0】ステージ設定の記録の件数
	std::string saveDataTime;     //time_tを人間可読な日付文字列に変換したもの
	std::string stageName;        //char[128]をstd::stringに変換したもの
	int save_STAGEX_MAX = 0;
	int save_STAGEY_MAX = 0;
	int save_LayerCount = 0;
	int save_DepthCount = 0;
	int save_EditorWidth = 0;
	int save_EditorHeight = 0;
	int save_EditorPreset = 0;

	std::vector<BlockDebugEntry> blocks; //非0マスのみのリスト
	std::vector<PaletteAssetDebugEntry> paletteAssets; //第11週-M5：対応表（使用数1以上の枠）
	std::vector<EnemyDebugEntry> enemies; //【AL-2 敵基盤3b】敵の一覧
	StageSettingsDebugEntry stageSettings; //【第15週-M0】ステージ設定（クリア条件の種類・スタート・ゴール）
};

//LayerIDを文字列に変換する
const char* LayerIDToString(LayerID id);

//DepthIDを文字列に変換する
const char* DepthIDToString(DepthID id);

//ステージデータ（既に組み立て済みのヘッダー＋dense array＋対応表の記録）を、
//デバッグ用JSONファイルへ書き出す
//戻り値：成功したらtrue
//引数：
//  header         … SaveStageData()内で組み立て済みのヘッダーをそのまま渡す想定
//  blockData      … dense array本体（vecBD_BlockDataList）
//  paletteRecords … 対応表の記録（SaveStageData()内でBuildFileRecords()したもの。第11週-M5）
//  enemies        … 敵の配置の一覧（【AL-2 敵基盤3b】）
//  stageSettings  … ステージ設定（【第15週-M0】クリア条件の種類・スタート・ゴール）
//  sourceBinPath  … 変換元となった.binファイルのパス（出力ファイル名の元にする）
bool ExportStageDataToDebugJson(const StageSaveHeader& header, const std::vector<int>& blockData,
	const std::vector<PaletteAssetFileRecord>& paletteRecords, const std::vector<StageEnemyData>& enemies,
	const StageSettings& stageSettings, const std::string& sourceBinPath);

//上記のオーバーロード：ヘッダーをまだ組み立てていない場面（Ctrl+Jでの単発確認等）用。
//内部で一時的なヘッダーと対応表の記録（使用数はblockDataから数え直す）を組み立ててから、上のオーバーロードを呼び出す
//【AL-2 敵基盤3b】最後に敵の一覧を渡せるようにした（渡さなければ0件。インゲーム側は配置データを持たないため）
//【第15週-M0】最後にステージ設定を渡せるようにした（渡さなければ新しいステージの既定値）
bool ExportStageDataToDebugJson(const std::vector<int>& blockData, const PaletteAssetTable& paletteTable,
	int editorWidth, int editorHeight, int editorBGPresetID, const std::string& sourceBinPath,
	const std::vector<StageEnemyData>& enemies = {}, const StageSettings& stageSettings = StageSettings{});

#endif //_DEBUG
