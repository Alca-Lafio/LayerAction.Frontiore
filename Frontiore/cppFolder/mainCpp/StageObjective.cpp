#include "../../headerFolder/mainHeader/StageObjective.h"
#include <format> //std::format（「残り N 体」の組み立て。C++20）

//--------------------------------------------------------------------------------------
// 見出し：クリア条件ごとに決まった文を返す
//--------------------------------------------------------------------------------------
const char* GetStageObjectiveHeadline(ClearConditionType type) {
	switch (type) {
	case ClearConditionType::GoalReach:        return "ゴールを目指せ"; //ゴール到達
	case ClearConditionType::DefeatAllEnemies: return "敵を全滅させろ"; //敵全滅
	default:                                   return "?";              //範囲外の値（落とさずに "?" を出す）
	}
}

//--------------------------------------------------------------------------------------
// 進み具合：クリア済みを最初に見てから、種類で分ける
//--------------------------------------------------------------------------------------
std::string BuildStageObjectiveProgress(ClearConditionType type, int aliveEnemyCount, bool isCleared) {
	//クリアしたら、種類に関係なく「達成！」（先に見ておくと、種類ごとに書き忘れることがない）
	if (isCleared) return "達成！";

	switch (type) {
	case ClearConditionType::DefeatAllEnemies:
		//敵全滅：あと何体倒せばよいか（0体でもそのまま出す。注意は ShowStageStartNotices() が出している）
		return std::format("残り {} 体", aliveEnemyCount);
	default:
		//ゴール到達・範囲外：進み具合は出さない（空の文字列）
		//C++の補足：return {}; は「既定の値で作った物を返す」の意味。ここでは空の std::string になる
		return {};
	}
}
