#include "../../headerFolder/mainHeader/StageTalkMarker.h"
#include "../../headerFolder/mainHeader/Editor/GridSystem.h" //マス → ワールド（ゴールの判定と同じ直し方）
#include "../../headerFolder/System/constantFile.h"           //GRID_CELL_SIZE
#include "../../headerFolder/System/ConsoleLogger.h"          //ログはコンソールへ
#include <cstring>  //std::memcpy
#include <cmath>    //std::abs
#include <format>   //std::format（読み捨てた理由の文字列）

//--------------------------------------------------------------------------------------
// 会話の印 → ファイルの記録
//--------------------------------------------------------------------------------------
StageTalkMarkerFileRecord ToTalkMarkerRecord(const StageTalkMarker& marker) {
	StageTalkMarkerFileRecord record;
	record.gridX = marker.gridX;
	record.gridY = marker.gridY;
	record.width = marker.width;
	record.height = marker.height;
	record.anySlot = marker.anySlot ? 1 : 0;
	record.layerID = static_cast<int32_t>(marker.layerID);
	record.depthID = static_cast<int32_t>(marker.depthID);
	record.mode = static_cast<int32_t>(marker.mode);
	record.once = marker.once ? 1 : 0;

	//名前を文字の欄へ写す（終わりの 0 の分を残す。長すぎる時は切り詰めてログ）
	const std::size_t maxLength = STAGE_TALK_SCENARIO_CHARS - 1;
	std::size_t length = marker.scenario.size();
	if (length > maxLength) {
		ConsoleLogger::LogF("[StageTalkMarker] 会話の名前が長すぎるので切り詰めて保存します：{}", marker.scenario);
		length = maxLength;
	}
	std::memcpy(record.scenario, marker.scenario.data(), length);
	record.scenario[length] = '\0';
	return record;
}

//--------------------------------------------------------------------------------------
// ファイルの記録 → 会話の印（範囲外の値は読み捨てる）
//--------------------------------------------------------------------------------------
bool FromTalkMarkerRecord(const StageTalkMarkerFileRecord& record, StageTalkMarker& outMarker, std::vector<std::string>& outWarnings) {
	//スロット・出し方・大きさが範囲外なら読み捨てる（壊れたファイルで変な値を使わない）
	const bool isLayerOk = (0 <= record.layerID) && (record.layerID < static_cast<int32_t>(LayerID::LastLayer));
	const bool isDepthOk = (0 <= record.depthID) && (record.depthID < static_cast<int32_t>(DepthID::LastDepth));
	const bool isModeOk = (0 <= record.mode) && (record.mode < static_cast<int32_t>(StageTalkMode::Count));
	const bool isSizeOk = (record.width >= 1) && (record.height >= 1);
	if (!isLayerOk || !isDepthOk || !isModeOk || !isSizeOk) {
		const std::string reason = std::format("【注意】会話の印の値が範囲外なので読み捨てました（左上=({}, {})）", record.gridX, record.gridY);
		ConsoleLogger::LogF("[StageTalkMarker] {}", reason);
		outWarnings.push_back(reason);
		return false;
	}

	outMarker.gridX = record.gridX;
	outMarker.gridY = record.gridY;
	outMarker.width = record.width;
	outMarker.height = record.height;
	outMarker.anySlot = (record.anySlot != 0);
	outMarker.layerID = static_cast<LayerID>(record.layerID);
	outMarker.depthID = static_cast<DepthID>(record.depthID);
	outMarker.mode = static_cast<StageTalkMode>(record.mode);
	outMarker.once = (record.once != 0);

	//名前（終わりの 0 が無い壊れた記録でも、欄の外を読まない）
	std::size_t length = 0;
	while (length < static_cast<std::size_t>(STAGE_TALK_SCENARIO_CHARS) && record.scenario[length] != '\0') ++length;
	outMarker.scenario.assign(record.scenario, length);
	return true;
}

//--------------------------------------------------------------------------------------
// 印の範囲とプレイヤーの箱が重なるか（StageData::UpdateGoalContact() と同じ直し方）
//--------------------------------------------------------------------------------------
bool IsOverlappingTalkMarker(const StageTalkMarker& marker, float centerX, float centerY, float sizeX, float sizeY) {
	//両端のマスの中心を求めてから真ん中を取る（グリッドYは下向き・ワールドYは上向きなので、向きを気にせず済む）
	GridSystem gridSystem;
	const Vector2 cornerA = gridSystem.GridToWorld(marker.gridX, marker.gridY);
	const Vector2 cornerB = gridSystem.GridToWorld(marker.gridX + marker.width - 1, marker.gridY + marker.height - 1);
	const float markerCenterX = (cornerA.x + cornerB.x) * 0.5f / GRID_CELL_SIZE;
	const float markerCenterY = (cornerA.y + cornerB.y) * 0.5f / GRID_CELL_SIZE;
	const float halfW = static_cast<float>(marker.width) * 0.5f;
	const float halfH = static_cast<float>(marker.height) * 0.5f;

	//中心同士の距離が、半分の大きさの合計より小さければ重なっている
	return (std::abs(centerX - markerCenterX) < halfW + sizeX * 0.5f) &&
		(std::abs(centerY - markerCenterY) < halfH + sizeY * 0.5f);
}
