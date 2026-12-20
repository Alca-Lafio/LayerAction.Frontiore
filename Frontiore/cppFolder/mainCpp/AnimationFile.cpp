#include "../../headerFolder/mainHeader/AnimationData.h"
#include "../../headerFolder/mainHeader/RootGameData.h"            //RootGameData::animationSets を使うために必要
#include "../../headerFolder/mainHeader/TuningParamRegistration.h" //GetCharaKeyName()（キャラ名。Act17のCSVと同じ英字）を使うために必要
#include "../../headerFolder/System/constantFile.h"                //ANIMATION_DATA_FOLDER を使うために必要
#include "../../headerFolder/System/ConsoleLogger.h"               //読み込みのログに使う

#include <algorithm>  //std::stable_sort（コマの列の並べ替え）を使うために必要
#include <filesystem> //【AL-7 A2】保存先フォルダの作成・一時ファイルの置き換えに使うために必要
#include <fstream>    //std::ifstream（ファイルを丸ごと読む）・std::ofstream（書く）を使うために必要
#include <iterator>  //std::istreambuf_iterator（ファイルを丸ごと文字列にする）を使うために必要

//【AL-7 A1】JSONの読み書きは nlohmann/json（ヘッダー1枚。MITライセンス。External/include/nlohmann/）
//json.hpp は大きいので、.h ではインクルードせず、このファイルだけでインクルードする
//外部のヘッダーの中で警告が出ても、このファイルの中だけ抑える（push で今の設定を覚え、0＝全部抑える → pop で元に戻す）
#pragma warning(push, 0)
#include <nlohmann/json.hpp>
#pragma warning(pop)

namespace
{
	//長い型名を短く呼ぶ別名
	using Json = nlohmann::json;

	//整数の項目を読む（無ければ既定値。型が違えばログを出して既定値）
	//★j[key] は項目が無いと例外になる場合があるので、先に contains() で確かめる★
	int ReadIntOrDefault(const Json& j, const char* key, int defaultValue, const std::string& where)
	{
		//項目が無い：省略された＝既定値（ログは出さない）
		if (!j.contains(key)) {
			return defaultValue;
		}
		//型が整数でない：ログを出して既定値（get<int>() を呼ぶと例外になるため）
		if (!j[key].is_number_integer()) {
			ConsoleLogger::LogF("[Animation] {}：{} が整数ではありません。既定値 {} を使います", where, key, defaultValue);
			return defaultValue;
		}
		return j[key].get<int>();
	}

	//小数の項目を読む（無ければ既定値。型が違えばログを出して既定値）。整数で書かれていても読む
	float ReadFloatOrDefault(const Json& j, const char* key, float defaultValue, const std::string& where)
	{
		//項目が無い：省略された＝既定値
		if (!j.contains(key)) {
			return defaultValue;
		}
		//型が数でない：ログを出して既定値
		if (!j[key].is_number()) {
			ConsoleLogger::LogF("[Animation] {}：{} が数ではありません。既定値 {} を使います", where, key, defaultValue);
			return defaultValue;
		}
		return j[key].get<float>();
	}

	//【全アニメーション-1】真偽の項目を読む（無ければ既定値。型が違えばログを出して既定値）
	bool ReadBoolOrDefault(const Json& j, const char* key, bool defaultValue, const std::string& where)
	{
		//項目が無い：省略された＝既定値（ログは出さない）
		if (!j.contains(key)) {
			return defaultValue;
		}
		//型が真偽でない：ログを出して既定値（get<bool>() を呼ぶと例外になるため）
		if (!j[key].is_boolean()) {
			ConsoleLogger::LogF("[Animation] {}：{} が true／false ではありません。既定値 {} を使います", where, key, defaultValue);
			return defaultValue;
		}
		return j[key].get<bool>();
	}

	//【全アニメーション-1】向きの項目（facing）を読む（無ければ Flip。知らない値・2行1組で縦の分割数が奇数ならログを出して Flip）
	AnimationFacing ReadFacingOrDefault(const Json& j, int splitY, const std::string& where)
	{
		//項目が無い：省略された＝反転（AL-7のまま）
		if (!j.contains("facing")) {
			return AnimationFacing::Flip;
		}
		//文字列でなければログを出して反転
		if (!j["facing"].is_string()) {
			ConsoleLogger::LogF("[Animation] {}：facing が文字列ではありません。\"flip\" として扱います", where);
			return AnimationFacing::Flip;
		}
		const std::string facingName = j["facing"].get<std::string>();
		//反転
		if (facingName == "flip") {
			return AnimationFacing::Flip;
		}
		//2行1組：縦の分割数が奇数なら組を作れないので、ログを出して反転
		if (facingName == "rows") {
			if (splitY % 2 != 0) {
				ConsoleLogger::LogF("[Animation] {}：2行1組なのに縦の分割数が奇数です（{}）。反転として扱います", where, splitY);
				return AnimationFacing::Flip;
			}
			return AnimationFacing::Rows;
		}
		//知らない値
		ConsoleLogger::LogF("[Animation] {}：知らない facing です（{}）。\"flip\" として扱います（使えるのは flip・rows）", where, facingName);
		return AnimationFacing::Flip;
	}

	//コマの列を読む（1つずつ確かめ、不正なコマはログを出して飛ばす）
	//並べ替え・同じ start のまとめもここで行う
	std::vector<AnimationFrame> ReadFrames(const Json& framesJson, const std::string& where)
	{
		std::vector<AnimationFrame> frames;

		for (size_t i = 0; i < framesJson.size(); ++i) {
			const Json& frameJson = framesJson[i];
			//ログに出す「どのコマか」
			const std::string frameWhere = std::format("{} の frames[{}]", where, i);

			//コマは {"start":…, "cell":…} の形でなければ飛ばす
			if (!frameJson.is_object()) {
				ConsoleLogger::LogF("[Animation] {}：形が違います（{{\"start\":…, \"cell\":…}} の形で書きます）。このコマを飛ばします", frameWhere);
				continue;
			}
			//start・cell はどちらも必須の整数
			if (!frameJson.contains("start") || !frameJson["start"].is_number_integer()
				|| !frameJson.contains("cell") || !frameJson["cell"].is_number_integer()) {
				ConsoleLogger::LogF("[Animation] {}：start・cell が無いか、整数ではありません。このコマを飛ばします", frameWhere);
				continue;
			}

			AnimationFrame frame;
			frame.start = frameJson["start"].get<int>();
			frame.cell = frameJson["cell"].get<int>();

			//開始フレームは0以上（負なら0に補正してログ）
			if (frame.start < 0) {
				ConsoleLogger::LogF("[Animation] {}：start が負です（{}）。0にします", frameWhere, frame.start);
				frame.start = 0;
			}
			//※cell の範囲（分割数の外・負）は、描く時に補正してログを出す（A2で分割数とコマを別々に変えても守れるように）

			frames.push_back(frame);
		}

		//start の小さい順に並べ直す（ファイルの順番に頼らない）
		//同じ start の物は、ファイルに書いた順のまま並ぶ（＝「後の方」が後ろに来る）
		SortAnimationFrames(frames);

		//同じ start が続く所は、後の方だけを残す（ログを出す）
		std::vector<AnimationFrame> uniqueFrames;
		for (const AnimationFrame& frame : frames) {
			if (!uniqueFrames.empty() && uniqueFrames.back().start == frame.start) {
				ConsoleLogger::LogF("[Animation] {}：start {} のコマが2つあります。後の方（cell={}）を使います", where, frame.start, frame.cell);
				uniqueFrames.back() = frame;
				continue;
			}
			uniqueFrames.push_back(frame);
		}
		return uniqueFrames;
	}

	//アニメーション1件を読む。読めたら outClip に入れて true。不正で飛ばす時はログを出して false
	bool ReadClip(const Json& clipJson, const std::string& where, AnimationClip& outClip)
	{
		//1件は {…} の形でなければ飛ばす
		if (!clipJson.is_object()) {
			ConsoleLogger::LogF("[Animation] {}：形が違います（{{…}} の形で書きます）。この件を飛ばします", where);
			return false;
		}

		//----- action（必須） -----
		if (!clipJson.contains("action") || !clipJson["action"].is_string()) {
			ConsoleLogger::LogF("[Animation] {}：action が無いか、文字列ではありません。この件を飛ばします", where);
			return false;
		}
		const std::string actionName = clipJson["action"].get<std::string>();
		//先にアクションの名前で探す（見つかれば攻撃の件。visualState は None のまま）
		if (!TryParseAnimationActionKeyName(actionName, outClip.actionKind)) {
			//【全アニメーション-1】無ければ見た目の状態の名前で探す（見つかれば状態の件。actionKind は None）
			if (TryParseAnimationVisualStateKeyName(actionName, outClip.visualState)) {
				outClip.actionKind = PlayerActionKind::None;
			}
			else {
				//どちらにも無い
				ConsoleLogger::LogF("[Animation] {}：知らない action です（{}）。この件を飛ばします（使えるのは NormalAttack・Smash・Chase・Walk）", where, actionName);
				return false;
			}
		}

		//----- step（省略時0） -----
		outClip.step = ReadIntOrDefault(clipJson, "step", 0, where);
		if (outClip.step < 0) {
			ConsoleLogger::LogF("[Animation] {}：step が負です（{}）。この件を飛ばします", where, outClip.step);
			return false;
		}
		//スマッシュ・チェイスの段は0だけ（0以外は0に補正してログ）
		//【全アニメーション-1】見た目の状態の件も、actionKind が None なのでここで0だけになる
		if (outClip.actionKind != PlayerActionKind::NormalAttack && outClip.step != 0) {
			ConsoleLogger::LogF("[Animation] {}：{} の step は0だけです（{}）。0にします", where, GetAnimationClipKeyName(outClip), outClip.step);
			outClip.step = 0;
		}

		//----- sheet（必須） -----
		if (!clipJson.contains("sheet") || !clipJson["sheet"].is_string() || clipJson["sheet"].get<std::string>().empty()) {
			ConsoleLogger::LogF("[Animation] {}：sheet が無いか、空・文字列ではありません。この件を飛ばします", where);
			return false;
		}
		outClip.sheet.imagePath = clipJson["sheet"].get<std::string>();

		//----- splitX・splitY（省略時1。0以下は1に補正してログ） -----
		outClip.sheet.splitX = ReadIntOrDefault(clipJson, "splitX", 1, where);
		if (outClip.sheet.splitX <= 0) {
			ConsoleLogger::LogF("[Animation] {}：splitX が0以下です（{}）。1にします", where, outClip.sheet.splitX);
			outClip.sheet.splitX = 1;
		}
		outClip.sheet.splitY = ReadIntOrDefault(clipJson, "splitY", 1, where);
		if (outClip.sheet.splitY <= 0) {
			ConsoleLogger::LogF("[Animation] {}：splitY が0以下です（{}）。1にします", where, outClip.sheet.splitY);
			outClip.sheet.splitY = 1;
		}

		//----- drawScale（省略時1.0。0以下は1.0に補正してログ） -----
		outClip.drawScale = ReadFloatOrDefault(clipJson, "drawScale", 1.0f, where);
		if (outClip.drawScale <= 0.0f) {
			ConsoleLogger::LogF("[Animation] {}：drawScale が0以下です（{}）。1.0にします", where, outClip.drawScale);
			outClip.drawScale = 1.0f;
		}

		//----- footOffsetY（省略時0） -----
		outClip.footOffsetY = ReadFloatOrDefault(clipJson, "footOffsetY", 0.0f, where);

		//----- 【全アニメーション-1】loop（省略時 false） -----
		outClip.loop = ReadBoolOrDefault(clipJson, "loop", false, where);

		//----- 【全アニメーション-1】length（省略時0。★ここではまだ決めない★：既定値が「最後のコマの開始＋1」なので、コマの列を読んだ後で決める） -----
		outClip.length = ReadIntOrDefault(clipJson, "length", 0, where);

		//----- 【全アニメーション-1】facing（省略時 flip。縦の分割数は補正済みの値で確かめる） -----
		outClip.facing = ReadFacingOrDefault(clipJson, outClip.sheet.splitY, where);

		//----- frames（必須。空なら「アニメーション無し」と同じ） -----
		if (!clipJson.contains("frames") || !clipJson["frames"].is_array()) {
			ConsoleLogger::LogF("[Animation] {}：frames が無いか、配列ではありません。この件を飛ばします", where);
			return false;
		}
		outClip.frames = ReadFrames(clipJson["frames"], where);

		//----- 【全アニメーション-1】length を決める（コマの列を読んだ後） -----
		//最後のコマの開始フレーム（コマが無ければ0）
		const int lastStart = outClip.frames.empty() ? 0 : outClip.frames.back().start;
		//0以下は既定値（最後のコマの開始＋1）。0以下が書かれていた時だけログ（省略は普通のことなのでログを出さない）
		if (outClip.length <= 0) {
			if (clipJson.contains("length")) {
				ConsoleLogger::LogF("[Animation] {}：length が0以下です（{}）。{} にします", where, outClip.length, lastStart + 1);
			}
			outClip.length = lastStart + 1;
		}
		//ループするのに、1周が最後のコマの開始までに終わる：最後のコマが見えない（値はそのまま使う）
		if (outClip.loop && outClip.length <= lastStart) {
			ConsoleLogger::LogF("[Animation] {}：length（{}）が最後のコマの開始（{}）以下なので、最後のコマが見えません", where, outClip.length, lastStart);
		}

		return true;
	}
}

const AnimationClip* AnimationSet::Find(PlayerActionKind kind, int step) const {
	//一覧を前から見て、種類・段番号が同じ物を返す（同じ物は読み込みの時に1件にまとめてある）
	//【全アニメーション-1】見た目の状態の件（visualState が None でない）は対象にしない（状態の件を攻撃として引かないための守り）
	for (const AnimationClip& clip : clips) {
		if (clip.visualState == PlayerVisualState::None && clip.actionKind == kind && clip.step == step) {
			return &clip;
		}
	}
	//無ければ nullptr（呼ぶ側は今まで通りの描画にする）
	return nullptr;
}

AnimationClip* AnimationSet::Find(PlayerActionKind kind, int step) {
	//const 版と同じ。const を外して呼び、結果の const を外す（同じ処理を2回書かないため）
	const AnimationSet& constThis = *this;
	return const_cast<AnimationClip*>(constThis.Find(kind, step));
}

const AnimationClip* AnimationSet::FindVisual(PlayerVisualState state) const {
	//【全アニメーション-1】None は「状態のアニメーションを描かない」なので、引かない
	if (state == PlayerVisualState::None) {
		return nullptr;
	}
	//一覧を前から見て、見た目の状態が同じ物を返す（同じ物は読み込みの時に1件にまとめてある）
	for (const AnimationClip& clip : clips) {
		if (clip.visualState == state) {
			return &clip;
		}
	}
	//無ければ nullptr（呼ぶ側は今まで通りの立ち絵にする）
	return nullptr;
}

AnimationClip* AnimationSet::FindVisual(PlayerVisualState state) {
	//Find() の非 const 版と同じ作り（const 版を呼んで、結果の const を外す）
	const AnimationSet& constThis = *this;
	return const_cast<AnimationClip*>(constThis.FindVisual(state));
}

const AnimationFrame* SelectAnimationFrame(const AnimationClip& clip, int elapsedFrame) {
	//コマが無ければ選べない
	if (clip.frames.empty()) {
		return nullptr;
	}
	//最初のコマから始め、start が経過フレーム以下のコマへ順に進む（最初の start より前なら最初のコマのまま）
	const AnimationFrame* selected = &clip.frames.front();
	for (const AnimationFrame& frame : clip.frames) {
		//start の小さい順に並んでいるので、経過フレームを越えたらそこで止める
		if (frame.start > elapsedFrame) {
			break;
		}
		selected = &frame;
	}
	return selected;
}

int ResolveAnimationCell(int cell, int cellCount) {
	//範囲（0〜cellCount−1）の外・負なら0
	return (cell < 0 || cell >= cellCount) ? 0 : cell;
}

int ResolveAnimationElapsedFrame(const AnimationClip& clip, int frameCount) {
	//【全アニメーション-1】ループで1周の長さがあれば、1周の中のフレーム（余り）にする
	if (clip.loop && clip.length > 0) {
		return frameCount % clip.length;
	}
	//ループしない：そのまま（最後のコマを過ぎたら最後のコマのまま。SelectAnimationFrame() の決まり）
	return frameCount;
}

int GetAnimationCellCount(AnimationFacing facing, int splitX, int splitY) {
	//【全アニメーション-1】2行1組は、組ごとに1行分だけ数える（向きの違う絵は同じ番号で組の中の上下から取る）
	if (facing == AnimationFacing::Rows) {
		return splitX * (splitY / 2);
	}
	//反転：シートの全部のコマ
	return splitX * splitY;
}

void GetAnimationCellColumnRow(AnimationFacing facing, int cell, int splitX, bool isFacingRight, int& outColumn, int& outRow) {
	//【全アニメーション-1】列はどちらも「番号÷横の分割数の余り」
	outColumn = cell % splitX;
	if (facing == AnimationFacing::Rows) {
		//2行1組：組の番号×2 ＋（左向きなら上の行0・右向きなら下の行1）
		outRow = (cell / splitX) * 2 + (isFacingRight ? 1 : 0);
	}
	else {
		//反転：番号÷横の分割数の商（AL-7のまま）
		outRow = cell / splitX;
	}
}

void SortAnimationFrames(std::vector<AnimationFrame>& frames) {
	//stable_sort：同じ start の物は、元の並びのまま（並べ替えの前後で順番が入れ替わらない）
	std::stable_sort(frames.begin(), frames.end(),
		[](const AnimationFrame& a, const AnimationFrame& b) { return a.start < b.start; });
}

bool SaveAnimationSet(const std::string& path, const AnimationSet& set) {
	//----- JSONを組み立てる -----
	//ordered_json：項目を「入れた順」のまま書く版（普通の json は名前の順に並べ替えてしまい、cell が start より前に来て読みにくい）
	nlohmann::ordered_json root;
	root["version"] = 1;
	root["animations"] = nlohmann::ordered_json::array();

	for (const AnimationClip& clip : set.clips) {
		nlohmann::ordered_json clipJson;
		//【全アニメーション-1】名前は件の種類で決める（状態の件は状態の名前。★これが無いと歩きの件が空の名前で書かれ、次に読むと消える★）
		clipJson["action"] = GetAnimationClipKeyName(clip);
		clipJson["step"] = clip.step;
		clipJson["sheet"] = clip.sheet.imagePath;
		clipJson["splitX"] = clip.sheet.splitX;
		clipJson["splitY"] = clip.sheet.splitY;
		clipJson["drawScale"] = clip.drawScale;
		clipJson["footOffsetY"] = clip.footOffsetY;
		//【全アニメーション-1】3項目は攻撃の件にも書く（読み込みで既定値が入っているので、意味は変わらない）
		clipJson["loop"] = clip.loop;
		clipJson["length"] = clip.length;
		clipJson["facing"] = (clip.facing == AnimationFacing::Rows) ? "rows" : "flip"; //読み込みと同じ綴り（小文字）

		//コマの列は start の小さい順に書く（編集の途中で並びが崩れていても、ファイルは必ず並んだ形にする）
		std::vector<AnimationFrame> sortedFrames = clip.frames;
		SortAnimationFrames(sortedFrames);
		clipJson["frames"] = nlohmann::ordered_json::array();
		for (const AnimationFrame& frame : sortedFrames) {
			nlohmann::ordered_json frameJson;
			frameJson["start"] = frame.start;
			frameJson["cell"] = frame.cell;
			clipJson["frames"].push_back(frameJson);
		}

		root["animations"].push_back(clipJson);
	}

	//dump(2)：字下げ2つで、読みやすく改行して文字列にする
	//後ろの3つの引数：字下げの文字は空白・日本語はそのまま（\uXXXXにしない）・UTF-8として壊れた文字は置き換える
	//★最後の replace が無いと、パスに壊れた文字があった時に例外を投げる（例外を使わない約束を守るため）★
	const std::string text = root.dump(2, ' ', false, nlohmann::ordered_json::error_handler_t::replace);

	//----- 書く（AL-1のCSVの保存と同じ作り） -----
	//例外を投げない版の filesystem を使うため、失敗の理由を受け取る入れ物を用意する
	std::error_code errorCode;

	//パスからフォルダを取り出し、無ければ途中のフォルダごと作る
	const std::filesystem::path filePath(path);
	const std::filesystem::path folderPath = filePath.parent_path();
	if (!folderPath.empty()) {
		std::filesystem::create_directories(folderPath, errorCode);
		if (errorCode) {
			ConsoleLogger::LogF("[Animation] 保存先フォルダを作れませんでした（{}）", folderPath.string());
			return false;
		}
	}

	//一時ファイル（本来の名前＋.tmp）に書く（途中で失敗しても元のファイルが壊れないように）
	const std::string tempPath = path + ".tmp";
	{
		//binary：改行を書き換えずにそのまま書く
		std::ofstream file(tempPath, std::ios::binary);
		if (!file) {
			ConsoleLogger::LogF("[Animation] 一時ファイルを開けませんでした（{}）", tempPath);
			return false;
		}
		file << text << '\n';

		//書き込みに失敗していないか確かめる（ディスクがいっぱい等）
		file.flush();
		if (!file) {
			ConsoleLogger::LogF("[Animation] 一時ファイルへの書き込みに失敗しました（{}）", tempPath);
			return false;
		}
	} //ここで file が閉じられる（置き換えの前に必ず閉じる）

	//一時ファイルを本来の名前に置き換える（Windowsでは、先が既にあれば置き換わる）
	std::filesystem::rename(tempPath, filePath, errorCode);
	if (errorCode) {
		ConsoleLogger::LogF("[Animation] 一時ファイルの置き換えに失敗しました（{} → {}）", tempPath, path);
		return false;
	}

	ConsoleLogger::LogF("[Animation] {} を保存しました（{}件）", path, set.clips.size());
	return true;
}

const char* GetAnimationActionKeyName(PlayerActionKind kind) {
	//Act17のアクション種別（TuningKeyBase::actionKind）と同じ名前にそろえる
	switch (kind) {
	case PlayerActionKind::NormalAttack: return "NormalAttack";
	case PlayerActionKind::Smash:        return "Smash";
	case PlayerActionKind::Chase:        return "Chase";
	default:                             return ""; //アニメーションを持てない種類
	}
}

bool TryParseAnimationActionKeyName(const std::string& name, PlayerActionKind& outKind) {
	//アニメーションを持てる種類を全部回して、名前を比べる
	for (PlayerActionKind kind : ANIMATION_ACTION_KINDS) {
		if (name == GetAnimationActionKeyName(kind)) {
			outKind = kind;
			return true;
		}
	}
	//知らない名前
	return false;
}

const char* GetAnimationVisualStateKeyName(PlayerVisualState state) {
	//【全アニメーション-1】状態を足した時は、ここに1行足す
	switch (state) {
	case PlayerVisualState::Walk: return "Walk";
	default:                      return ""; //None（状態のアニメーションを持たない）
	}
}

bool TryParseAnimationVisualStateKeyName(const std::string& name, PlayerVisualState& outState) {
	//【全アニメーション-1】アニメーションを持てる状態を全部回して、名前を比べる（TryParseAnimationActionKeyName() と同じ作り）
	for (PlayerVisualState state : ANIMATION_VISUAL_STATES) {
		if (name == GetAnimationVisualStateKeyName(state)) {
			outState = state;
			return true;
		}
	}
	//知らない名前
	return false;
}

const char* GetAnimationClipKeyName(const AnimationClip& clip) {
	//【全アニメーション-1】状態の件なら状態の名前、それ以外はアクションの名前
	if (clip.visualState != PlayerVisualState::None) {
		return GetAnimationVisualStateKeyName(clip.visualState);
	}
	return GetAnimationActionKeyName(clip.actionKind);
}

std::string MakeAnimationFilePath(const char* charaKeyName) {
	//置き場所 ＋ キャラ名 ＋ .json
	return std::string(ANIMATION_DATA_FOLDER) + charaKeyName + ".json";
}

bool LoadAnimationSet(const std::string& path, AnimationSet& out) {
	//前の中身は捨てる（失敗した時は空＝「アニメーション無し」のまま）
	out.clips.clear();

	//ファイルを開く（無ければ「アニメーション無し」。ログ1行）
	std::ifstream file(path, std::ios::binary);
	if (!file) {
		ConsoleLogger::LogF("[Animation] {} がありません。アニメーション無しで始めます", path);
		return false;
	}

	//ファイルを丸ごと文字列に読む（istreambuf_iterator：ファイルの先頭から終わりまでを1文字ずつ渡す道具）
	const std::string text((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());

	//★例外を使わない読み方★：3つ目の引数を false にすると、壊れていても例外を投げず、is_discarded() が true の値を返す
	//（2つ目の nullptr は「読みながら途中で手を加える関数」を渡さない、という意味）
	//※先頭のBOM（UTF-8の印）は nlohmann/json が読み飛ばす
	const Json root = Json::parse(text, nullptr, false);
	if (root.is_discarded()) {
		ConsoleLogger::LogF("[Animation] {} はJSONとして読めません（壊れています）。アニメーション無しで始めます", path);
		return false;
	}
	if (!root.is_object()) {
		ConsoleLogger::LogF("[Animation] {} の一番外側が {{…}} の形ではありません。アニメーション無しで始めます", path);
		return false;
	}

	//version（省略時1）。知らない版でも、読める所までは読む（ログだけ）
	const int version = ReadIntOrDefault(root, "version", 1, path);
	if (version != 1) {
		ConsoleLogger::LogF("[Animation] {} の version が知らない版です（{}）。版1として読みます", path, version);
	}

	//animations は配列でなければ読めない
	if (!root.contains("animations") || !root["animations"].is_array()) {
		ConsoleLogger::LogF("[Animation] {} に animations の配列がありません。アニメーション無しで始めます", path);
		return false;
	}
	const Json& animationsJson = root["animations"];

	//1件ずつ読む
	for (size_t i = 0; i < animationsJson.size(); ++i) {
		//ログに出す「どの件か」
		const std::string where = std::format("{} の animations[{}]", path, i);

		AnimationClip clip;
		if (!ReadClip(animationsJson[i], where, clip)) {
			continue; //不正な件は飛ばす（ログは ReadClip() の中で出した）
		}

		//同じ種類・段が既にあれば、後の方を使う（ログ）
		//【全アニメーション-1】鍵は、見た目の状態の件なら「状態」、攻撃の件なら「種類＋段」
		AnimationClip* existing = (clip.visualState != PlayerVisualState::None)
			? out.FindVisual(clip.visualState)
			: out.Find(clip.actionKind, clip.step);
		if (existing != nullptr) {
			ConsoleLogger::LogF("[Animation] {}：{} の {}段目 が2つあります。後の方を使います",
				where, GetAnimationClipKeyName(clip), clip.step);
			*existing = clip;
			continue;
		}
		out.clips.push_back(clip);
	}

	//読み込んだ件数をログに出す（確かめ用）
	ConsoleLogger::LogF("[Animation] {} を読み込みました（{}件）", path, out.clips.size());
	return true;
}

void LoadAllAnimationSets(void) {
	//26人分を、キャラ名のファイルから読む（ファイルが無いキャラは空＝アニメーション無し）
	for (int i = 0; i < Character::RandomCharaID; ++i) {
		const std::string path = MakeAnimationFilePath(GetCharaKeyName(static_cast<Character::CharactersID>(i)));
		LoadAnimationSet(path, RootGameData::animationSets[static_cast<size_t>(i)]);
	}
}
