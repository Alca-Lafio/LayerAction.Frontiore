#include "../../../headerFolder/mainHeader/Effect/EffectTable.h"
#include "../../../headerFolder/System/ConsoleLogger.h" //見つからないIDのログに使う

#include <unordered_set> //ログを出したIDを覚えておくために必要

namespace
{
	//印を出すコマンドの指定を1行で書くための小さな関数（色・大きさ・長さ）
	EffectCommandSpec MakeShowMark(Vector4_ColorCode color, float sizeCells, int durationFrames) {
		EffectCommandSpec spec;
		spec.type = EffectCommandType::ShowMark;
		spec.color = color;
		spec.sizeCells = sizeCells;
		spec.durationFrames = durationFrames;
		return spec;
	}

	//【第16週-M3】画面を揺らすコマンドの指定を1行で書くための小さな関数（揺れ方・幅・長さ・向きを変える間隔）
	EffectCommandSpec MakeCameraShake(CameraShakePattern pattern, float amplitudeCells, int durationFrames, int intervalFrames) {
		EffectCommandSpec spec;
		spec.type = EffectCommandType::CameraShake;
		spec.shakePattern = pattern;
		spec.shakeAmplitudeCells = amplitudeCells;
		spec.durationFrames = durationFrames; //揺れの長さ（印の長さと同じ項目を使う）
		spec.shakeIntervalFrames = intervalFrames;
		return spec;
	}

	//【第16週-M3】ID 2（HitLarge）と同じ印。★ID 2を変える時はここも直す★
	EffectCommandSpec MakeHitLargeMark(void) {
		return MakeShowMark(MakeColor4(255, 140, 40, 220), 1.6f, 18);
	}

	//【第16週-M3】ID 3（Mark）と同じ印。★ID 3を変える時はここも直す★
	EffectCommandSpec MakeGenericMark(void) {
		return MakeShowMark(MakeColor4(90, 220, 255, 220), 1.0f, 24);
	}
}

const std::vector<EffectDefinition>& GetEffectTable(void) {
	//関数の中の static const な変数として、最初に呼ばれた時に1回だけ作る（エディタの操作説明の表と同じ作り）
	//★要素数は起動後に変えない★（実行器が要素の住所を持つため）
	//仮の印は全て「印を出す」1つで、色・大きさ・長さが違うだけ（数値は全て仮）
	static const std::vector<EffectDefinition> table = {
		//1：ヒット（小）＝黄色の小さめの印
		{ .id = 1, .name = "HitSmall",
		  .steps = { { .commands = { MakeShowMark(MakeColor4(255, 230, 90, 220), 0.8f, 12) } } } },

		//2：ヒット（大）＝橙の大きめの印（スマッシュの仮の当たりの演出）
		{ .id = 2, .name = "HitLarge",
		  .steps = { { .commands = { MakeShowMark(MakeColor4(255, 140, 40, 220), 1.6f, 18) } } } },

		//3：印（汎用）＝水色の印（P2の確認用など）
		{ .id = 3, .name = "Mark",
		  .steps = { { .commands = { MakeShowMark(MakeColor4(90, 220, 255, 220), 1.0f, 24) } } } },

		//【第16週-M3】ここから下は、印と画面の揺れを同じステップに並べた演出（数値は全て仮。実数値はF8・Act17で決める）
		//吹っ飛ばす一撃（スマッシュ・チェイス）は横に揺らす（縦だと、奥へ飛ばした敵が上へ飛んだように見えやすいため。ピラー②）

		//4：スマッシュの当たり＝ID 2の印＋弱い横の揺れ
		{ .id = 4, .name = "SmashHit",
		  .steps = { { .commands = { MakeHitLargeMark(), MakeCameraShake(CameraShakePattern::Horizontal, 0.08f, 10, 2) } } } },

		//5：チェイスの当たり＝ID 2の印＋弱い横の揺れ
		{ .id = 5, .name = "ChaseHit",
		  .steps = { { .commands = { MakeHitLargeMark(), MakeCameraShake(CameraShakePattern::Horizontal, 0.08f, 10, 2) } } } },

		//6：簡易な壁の壁ドン＝ID 2の印＋縦の揺れ（壁に叩きつけた重さ）
		{ .id = 6, .name = "WallSlamSimple",
		  .steps = { { .commands = { MakeHitLargeMark(), MakeCameraShake(CameraShakePattern::Vertical, 0.15f, 14, 2) } } } },

		//7：反射壁の壁ドン＝ID 2の印＋全方向の揺れ
		{ .id = 7, .name = "WallSlamReflect",
		  .steps = { { .commands = { MakeHitLargeMark(), MakeCameraShake(CameraShakePattern::Omni, 0.20f, 16, 2) } } } },

		//8：必殺技を出した時＝ID 3の印＋強い全方向の揺れ（全体ストップ中も演出の時計で揺れる）
		{ .id = 8, .name = "OugiStart",
		  .steps = { { .commands = { MakeGenericMark(), MakeCameraShake(CameraShakePattern::Omni, 0.25f, 30, 3) } } } },
	};
	return table;
}

const EffectDefinition* FindEffectDefinition(int effectID) {
	//0は「なし」（ログも出さない）
	if (effectID == 0) {
		return nullptr;
	}

	for (const EffectDefinition& definition : GetEffectTable()) {
		if (definition.id == effectID) {
			return &definition;
		}
	}

	//見つからない：1つのIDにつき1回だけログを出す（毎回の当たりで流さない）
	static std::unordered_set<int> s_loggedIDs;
	if (s_loggedIDs.insert(effectID).second) {
		ConsoleLogger::LogF("[Effect] 演出ID {} は表にありません。何も再生しません", effectID);
	}
	return nullptr;
}

int FindEffectIDByName(const std::string& name) {
	for (const EffectDefinition& definition : GetEffectTable()) {
		if (definition.name == name) {
			return definition.id;
		}
	}
	return 0;
}

int GetMaxEffectID(void) {
	int maxID = 0;
	for (const EffectDefinition& definition : GetEffectTable()) {
		if (definition.id > maxID) {
			maxID = definition.id;
		}
	}
	return maxID;
}
