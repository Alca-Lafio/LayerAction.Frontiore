#include "../../headerFolder/mainHeader/StageSettings.h"

#include <format> //std::format（読み捨てた理由の文字列の組み立て）を使うために必要
#include "../../headerFolder/System/ConsoleLogger.h" //ログ出力に使う

//========================================
//【第15週-M0】表示名・キー名
//========================================

const char* GetClearConditionDisplayName(ClearConditionType type) {
	//種類ごとの表示名（★種類を足したら、ここに1行足す★）
	switch (type) {
	case ClearConditionType::GoalReach:        return "ゴール到達";
	case ClearConditionType::DefeatAllEnemies: return "敵全滅";
	default:                                   return "?"; //範囲外の値でも落とさない
	}
}

const char* GetClearConditionKeyName(ClearConditionType type) {
	//JSONに書く英字の名前（★種類を足したら、ここに1行足す。一度決めた名前は変えない★）
	switch (type) {
	case ClearConditionType::GoalReach:        return "GoalReach";
	case ClearConditionType::DefeatAllEnemies: return "DefeatAllEnemies";
	default:                                   return "Unknown";
	}
}

const char* GetMarkerDisplayName(StageMarkerType type) {
	//マーカーの表示名（★マーカーを足したら、ここに1行足す★）
	switch (type) {
	case StageMarkerType::Start: return "スタート";
	case StageMarkerType::Goal:  return "ゴール";
	default:                     return "?";
	}
}

GoalSlotMatchMode ToGoalSlotMatchMode(int value) {
	//範囲内ならその値、範囲外なら完全一致（安全側＝厳しい方）
	if (value == static_cast<int>(GoalSlotMatchMode::LayerOnly)) {
		return GoalSlotMatchMode::LayerOnly;
	}
	return GoalSlotMatchMode::ExactSlot;
}

//========================================
//【第15週-M0】セーブデータ v6 のステージ設定の記録
//========================================

namespace {

	//マーカー1個分を記録の欄へ書く（有れば 1 と中身、無ければ 0 のまま）
	void WriteMarkerToRecord(const std::optional<StageMarkerData>& marker,
		int32_t& outHas, int32_t& outX, int32_t& outY, int32_t& outLayer, int32_t& outDepth) {
		//無いマーカーは「無い」の印だけ（他の欄は0のまま）
		if (!marker.has_value()) {
			outHas = 0;
			return;
		}
		outHas = 1;                                        //有る
		outX = static_cast<int32_t>(marker->gridX);        //足元のX
		outY = static_cast<int32_t>(marker->gridY);        //足元のY
		outLayer = static_cast<int32_t>(marker->layerID);  //レイヤー
		outDepth = static_cast<int32_t>(marker->depthID);  //depth
	}

	//記録の欄からマーカー1個分を読む（無い・スロットが範囲外なら空。範囲外は理由を足す）
	std::optional<StageMarkerData> ReadMarkerFromRecord(StageMarkerType type,
		int32_t has, int32_t x, int32_t y, int32_t layer, int32_t depth, std::vector<std::string>& outWarnings) {

		//「無い」の印なら空（0以外は有る扱いにせず、1だけを有るとする）
		if (has != 1) {
			return std::nullopt;
		}

		//★列挙型へ変換する前に、数値のまま範囲を確かめる★（範囲外の数値を列挙型にすると、値が何になるか決まっていないため）
		const bool isLayerValid = (0 <= layer) && (layer < static_cast<int32_t>(LayerID::LastLayer));
		const bool isDepthValid = (0 <= depth) && (depth < static_cast<int32_t>(DepthID::LastDepth));
		if (!isLayerValid || !isDepthValid) {
			const std::string reason = std::format("【注意】{}のレイヤー・depthが範囲外のため、読み捨てました（layer={}, depth={}）",
				GetMarkerDisplayName(type), layer, depth);
			ConsoleLogger::LogF("[StageSettings] {}", reason);
			outWarnings.push_back(reason);
			return std::nullopt;
		}

		//範囲内なら中身を組み立てる
		StageMarkerData marker;
		marker.gridX = static_cast<int>(x);
		marker.gridY = static_cast<int>(y);
		marker.layerID = static_cast<LayerID>(layer);
		marker.depthID = static_cast<DepthID>(depth);
		return marker;
	}

	//占有範囲がステージに収まらないマーカーを読み捨てる（理由を足す）
	void DropMarkerIfOutOfStage(std::optional<StageMarkerData>& marker, StageMarkerType type,
		int stageWidth, int stageHeight, std::vector<std::string>& outWarnings) {
		//無ければ調べない
		if (!marker.has_value()) {
			return;
		}
		//収まっていれば残す
		if (IsFootprintInsideStage(type, marker->gridX, marker->gridY, stageWidth, stageHeight)) {
			return;
		}
		const std::string reason = std::format("【注意】{}の占有範囲がステージからはみ出すため、読み捨てました（足元=({}, {})）",
			GetMarkerDisplayName(type), marker->gridX, marker->gridY);
		ConsoleLogger::LogF("[StageSettings] {}", reason);
		outWarnings.push_back(reason);
		marker.reset(); //空にする
	}

} //無名namespace

StageSettingsFileRecord ToFileRecord(const StageSettings& settings) {
	StageSettingsFileRecord record;
	//クリア条件の種類は、番号のまま書く
	record.clearCondition = static_cast<int32_t>(settings.clearCondition);
	//スタート・ゴール
	WriteMarkerToRecord(settings.start, record.hasStart, record.startX, record.startY, record.startLayer, record.startDepth);
	WriteMarkerToRecord(settings.goal, record.hasGoal, record.goalX, record.goalY, record.goalLayer, record.goalDepth);
	return record;
}

StageSettings FromFileRecord(const StageSettingsFileRecord& record, std::vector<std::string>& outWarnings) {
	StageSettings settings;

	//クリア条件の種類：知らない番号なら敵全滅として扱い、ログを出す（トーストは出さない。仕様書5-3）
	if (IsValidClearConditionType(record.clearCondition)) {
		settings.clearCondition = static_cast<ClearConditionType>(record.clearCondition);
	}
	else {
		ConsoleLogger::LogF("[StageSettings] 知らないクリア条件の番号です（番号={}）。敵全滅として扱います", record.clearCondition);
		settings.clearCondition = ClearConditionType::DefeatAllEnemies;
	}

	//スタート・ゴール（スロットが範囲外なら読み捨て）
	settings.start = ReadMarkerFromRecord(StageMarkerType::Start,
		record.hasStart, record.startX, record.startY, record.startLayer, record.startDepth, outWarnings);
	settings.goal = ReadMarkerFromRecord(StageMarkerType::Goal,
		record.hasGoal, record.goalX, record.goalY, record.goalLayer, record.goalDepth, outWarnings);

	return settings;
}

void ValidateStageSettings(StageSettings& settings, int stageWidth, int stageHeight, std::vector<std::string>& outWarnings) {

	//1. 占有範囲がステージからはみ出すマーカーを読み捨てる
	DropMarkerIfOutOfStage(settings.start, StageMarkerType::Start, stageWidth, stageHeight, outWarnings);
	DropMarkerIfOutOfStage(settings.goal, StageMarkerType::Goal, stageWidth, stageHeight, outWarnings);

	//2. スタートとゴールが同じスロットで重なるなら、ゴールを読み捨てる（スタートを優先する）
	if (settings.start.has_value() && settings.goal.has_value() &&
		AreMarkerFootprintsOverlapping(StageMarkerType::Start, *settings.start, StageMarkerType::Goal, *settings.goal)) {
		const std::string reason = std::format("【注意】ゴールがスタートと同じスロットで重なっているため、ゴールを読み捨てました（足元=({}, {})）",
			settings.goal->gridX, settings.goal->gridY);
		ConsoleLogger::LogF("[StageSettings] {}", reason);
		outWarnings.push_back(reason);
		settings.goal.reset();
	}

	//3.【第21週-M6 掛け合い③】範囲がステージからはみ出す会話の印を読み捨てる
	std::erase_if(settings.talkMarkers, [&](const StageTalkMarker& marker) {
		const bool isInside = (marker.gridX >= 0) && (marker.gridY >= 0) &&
			(marker.gridX + marker.width <= stageWidth) && (marker.gridY + marker.height <= stageHeight);
		if (isInside) return false;
		const std::string reason = std::format("【注意】会話の印がステージからはみ出しているため、読み捨てました（左上=({}, {})・{}）",
			marker.gridX, marker.gridY, marker.scenario);
		ConsoleLogger::LogF("[StageSettings] {}", reason);
		outWarnings.push_back(reason);
		return true;
	});
}
