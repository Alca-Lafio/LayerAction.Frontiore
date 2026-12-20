#include "../../headerFolder/System/TuningRegistry.h"
#include "../../headerFolder/System/ConsoleLogger.h" //ログ出力に使う

#include <format>      //std::format（C++20）：CSVの1行・値の文字列化に使う
#include <fstream>     //std::ofstream / std::ifstream：CSVの書き込み・読み込みに使う
#include <filesystem>  //std::filesystem：フォルダ作成・一時ファイルの置き換えに使う
#include <charconv>    //std::from_chars：文字列→数値の変換に使う（例外を投げない）
#include <cmath>       //std::isfinite：無限大・非数を弾くのに使う
#include <system_error> //std::error_code：filesystemを例外なしで使うのに使う

//========================================
// ファイル内だけで使う小さな道具
//========================================
namespace
{
	//前後の空白・タブを取り除く（手で書いたCSVの「, 15」のような空白を許すため）
	std::string TrimSpaces(const std::string& text) {
		size_t begin = text.find_first_not_of(" \t");
		if (begin == std::string::npos) {
			return ""; //空白だけなら空文字列
		}
		size_t end = text.find_last_not_of(" \t");
		return text.substr(begin, end - begin + 1);
	}

	//1行を "," で区切る（末尾の空の項目も1つと数える）
	std::vector<std::string> SplitByComma(const std::string& line) {
		std::vector<std::string> columns;
		size_t start = 0;
		while (true) {
			size_t commaPos = line.find(',', start);
			if (commaPos == std::string::npos) {
				//最後の項目（空でも1つと数える）
				columns.push_back(TrimSpaces(line.substr(start)));
				break;
			}
			columns.push_back(TrimSpaces(line.substr(start, commaPos - start)));
			start = commaPos + 1;
		}
		return columns;
	}

	//文字列全体をintとして読む。全部読めた時だけtrue（"12abc"・"1.5" は弾く）
	bool TryParseInt(const std::string& text, int& outValue) {
		if (text.empty()) {
			return false;
		}
		const char* first = text.data();
		const char* last = text.data() + text.size();
		auto [ptr, ec] = std::from_chars(first, last, outValue);
		return ec == std::errc{} && ptr == last;
	}

	//文字列全体をfloatとして読む。全部読めて、有限の値の時だけtrue（"nan"・"inf" は弾く）
	bool TryParseFloat(const std::string& text, float& outValue) {
		if (text.empty()) {
			return false;
		}
		const char* first = text.data();
		const char* last = text.data() + text.size();
		auto [ptr, ec] = std::from_chars(first, last, outValue);
		return ec == std::errc{} && ptr == last && std::isfinite(outValue);
	}

	//boolとして読む（true / false / 1 / 0 を受け付ける）
	bool TryParseBool(const std::string& text, bool& outValue) {
		if (text == "true" || text == "1") {
			outValue = true;
			return true;
		}
		if (text == "false" || text == "0") {
			outValue = false;
			return true;
		}
		return false;
	}
}

//========================================
// 対象種別の名前
//========================================
const char* ToKeyName(TuningTargetKind kind) {
	//CSV・連結キーに書く英字の名前を返す
	switch (kind) {
	case TuningTargetKind::Common: return "Common";
	case TuningTargetKind::Player: return "Player";
	case TuningTargetKind::Enemy:  return "Enemy";
	}
	//ここには来ない想定（列挙子を足した時の書き忘れ用）
	return "Unknown";
}

std::string TuningRegistry::MakeKeyString(const std::string& kindName, const std::string& targetID,
	const std::string& actionKind, int stepIndex, const std::string& paramName) {
	//段番号は -1（段なし）なら空、それ以外は数字にする
	std::string stepText = (stepIndex < 0) ? std::string() : std::to_string(stepIndex);

	//CSVの区切り（,）と混ざらないよう "|" でつなぐ
	return std::format("{}|{}|{}|{}|{}", kindName, targetID, actionKind, stepText, paramName);
}

//========================================
// 登録
//========================================
void TuningRegistry::RegisterFloat(const TuningKey& key, float* pValue, float sliderMin, float sliderMax,
	const std::string& displayName, const std::string& unit, const std::string& overrideFlagParamName) {
	//種類に合わせて、項目の中身を組み立てる（ポインタは float* だけを入れる）
	TuningEntry entry;
	entry.type = TuningValueType::Float;
	entry.pFloat = pValue;
	entry.defaultFloat = (pValue != nullptr) ? *pValue : 0.0f; //登録した瞬間の値＝既定値
	entry.sliderMin = sliderMin;
	entry.sliderMax = sliderMax;
	entry.displayName = displayName;
	entry.unit = unit;
	//【AL-2 敵基盤1】従う上書きの印（パラメータ名が空なら従わない）
	entry.overrideFlagIndex = FindOverrideFlagIndex(key, overrideFlagParamName);

	//共通の確認・追加処理へ
	RegisterCommon(key, std::move(entry), pValue == nullptr);
}

void TuningRegistry::RegisterInt(const TuningKey& key, int* pValue, int sliderMin, int sliderMax,
	const std::string& displayName, const std::string& unit, const std::string& overrideFlagParamName) {
	//種類に合わせて、項目の中身を組み立てる（ポインタは int* だけを入れる）
	TuningEntry entry;
	entry.type = TuningValueType::Int;
	entry.pInt = pValue;
	entry.defaultInt = (pValue != nullptr) ? *pValue : 0; //登録した瞬間の値＝既定値
	entry.sliderMin = static_cast<float>(sliderMin);
	entry.sliderMax = static_cast<float>(sliderMax);
	entry.displayName = displayName;
	entry.unit = unit;
	//【AL-2 敵基盤1】従う上書きの印（パラメータ名が空なら従わない）
	entry.overrideFlagIndex = FindOverrideFlagIndex(key, overrideFlagParamName);

	//共通の確認・追加処理へ
	RegisterCommon(key, std::move(entry), pValue == nullptr);
}

void TuningRegistry::RegisterOverrideFlag(const TuningKey& key, bool* pValue, const std::string& displayName,
	const std::string& commonValueNote) {
	//中身は RegisterBool と同じ（範囲・単位は使わない）
	TuningEntry entry;
	entry.type = TuningValueType::Bool;
	entry.pBool = pValue;
	entry.defaultBool = (pValue != nullptr) ? *pValue : false; //登録した瞬間の値＝既定値
	entry.displayName = displayName;
	//＋「これは上書きの印」と記録する（従う値の登録で、この印を探せるようにするため）
	entry.isOverrideFlag = true;
	entry.overrideCommonNote = commonValueNote;

	//共通の確認・追加処理へ
	RegisterCommon(key, std::move(entry), pValue == nullptr);
}

std::optional<size_t> TuningRegistry::FindOverrideFlagIndex(const TuningKey& key, const std::string& flagParamName) const {
	//パラメータ名が空なら、従う印は無い（普通の値）
	if (flagParamName.empty()) {
		return std::nullopt;
	}

	//同じ対象・アクション・段のまま、パラメータ名だけを印の名前にした連結キーで探す
	std::string flagKeyString = MakeKeyString(ToKeyName(key.kind), key.targetID, key.actionKind, key.stepIndex, flagParamName);
	std::optional<size_t> flagIndex = FindIndex(flagKeyString);

	//見つからない（印の登録を忘れた・順番が逆）なら、ログを出して普通の値として登録する
	if (!flagIndex) {
		ConsoleLogger::LogF("[Tuning] 従う上書きの印が見つかりません（{}）。普通の値として登録します", flagKeyString);
		return std::nullopt;
	}

	//見つかったが、上書きの印として登録されていない（RegisterBool で登録した）なら、同じく普通の値にする
	if (!m_entries[*flagIndex].isOverrideFlag) {
		ConsoleLogger::LogF("[Tuning] {} は上書きの印ではありません。普通の値として登録します", flagKeyString);
		return std::nullopt;
	}

	return flagIndex;
}

void TuningRegistry::RegisterBool(const TuningKey& key, bool* pValue, const std::string& displayName) {
	//種類に合わせて、項目の中身を組み立てる（ポインタは bool* だけを入れる。範囲・単位は使わない）
	TuningEntry entry;
	entry.type = TuningValueType::Bool;
	entry.pBool = pValue;
	entry.defaultBool = (pValue != nullptr) ? *pValue : false; //登録した瞬間の値＝既定値
	entry.displayName = displayName;

	//共通の確認・追加処理へ
	RegisterCommon(key, std::move(entry), pValue == nullptr);
}

void TuningRegistry::RegisterCommon(const TuningKey& key, TuningEntry&& entry, bool isPointerNull) {
	//キーの5つの部品から連結キーを作る
	std::string keyString = MakeKeyString(ToKeyName(key.kind), key.targetID, key.actionKind, key.stepIndex, key.paramName);

	//締め切り後の登録は無視する（締め切った後に項目が増えると、窓の木・CSVの扱いがずれるため）
	if (m_isClosed) {
		ConsoleLogger::LogF("[Tuning] 締め切り後の登録を無視しました（{}）", keyString);
		return;
	}

	//ポインタがnullptrの登録は無視する（参照先が空の状態を作らない）
	if (isPointerNull) {
		ConsoleLogger::LogF("[Tuning] 値の場所がnullptrの登録を無視しました（{}）", keyString);
		return;
	}

	//同じキーの2回目は無視する
	if (m_keyToIndex.find(keyString) != m_keyToIndex.end()) {
		ConsoleLogger::LogF("[Tuning] 同じキーの2回目の登録を無視しました（{}）", keyString);
		return;
	}

	//キーの部品を項目に写す
	entry.kind = key.kind;
	entry.targetID = key.targetID;
	entry.actionKind = key.actionKind;
	entry.stepIndex = key.stepIndex;
	entry.paramName = key.paramName;
	entry.keyString = keyString;

	//配列の最後に足し、表に番号を入れる
	m_keyToIndex.emplace(keyString, m_entries.size());
	m_entries.push_back(std::move(entry));
}

void TuningRegistry::CloseRegistration(void) {
	//2回目の締め切りは何もしない（ログだけ）
	if (m_isClosed) {
		ConsoleLogger::LogF("[Tuning] 登録は既に締め切られています");
		return;
	}
	m_isClosed = true;
	ConsoleLogger::LogF("[Tuning] 登録を締め切りました（{}件）", m_entries.size());
}

//========================================
// 検索・項目に対する操作
//========================================
std::optional<size_t> TuningRegistry::FindIndex(const std::string& keyString) const {
	//表から探し、無ければ「値が無い」を返す
	auto it = m_keyToIndex.find(keyString);
	if (it == m_keyToIndex.end()) {
		return std::nullopt;
	}
	return it->second;
}

bool TuningRegistry::IsChanged(size_t index) const {
	const TuningEntry& entry = m_entries[index];
	switch (entry.type) {
	case TuningValueType::Float: return *entry.pFloat != entry.defaultFloat;
	case TuningValueType::Int:   return *entry.pInt != entry.defaultInt;
	case TuningValueType::Bool:  return *entry.pBool != entry.defaultBool;
	}
	return false;
}

void TuningRegistry::ResetToDefault(size_t index) {
	//種類に応じたポインタの先へ、既定値を書き戻す
	const TuningEntry& entry = m_entries[index];
	switch (entry.type) {
	case TuningValueType::Float: *entry.pFloat = entry.defaultFloat; break;
	case TuningValueType::Int:   *entry.pInt = entry.defaultInt;     break;
	case TuningValueType::Bool:  *entry.pBool = entry.defaultBool;   break;
	}
}

void TuningRegistry::ResetAll(void) {
	//全項目を1つずつ既定値へ戻す
	for (size_t i = 0; i < m_entries.size(); ++i) {
		ResetToDefault(i);
	}
}

bool TuningRegistry::IsOutOfRange(size_t index) const {
	const TuningEntry& entry = m_entries[index];
	switch (entry.type) {
	case TuningValueType::Float:
		return *entry.pFloat < entry.sliderMin || *entry.pFloat > entry.sliderMax;
	case TuningValueType::Int:
		return static_cast<float>(*entry.pInt) < entry.sliderMin || static_cast<float>(*entry.pInt) > entry.sliderMax;
	case TuningValueType::Bool:
		return false; //boolに範囲は無い
	}
	return false;
}

std::string TuningRegistry::FormatValue(size_t index) const {
	//std::format の {} は、floatなら「読み直すと同じ値に戻る最短の書き方」、boolなら true/false になる
	const TuningEntry& entry = m_entries[index];
	switch (entry.type) {
	case TuningValueType::Float: return std::format("{}", *entry.pFloat);
	case TuningValueType::Int:   return std::format("{}", *entry.pInt);
	case TuningValueType::Bool:  return std::format("{}", *entry.pBool);
	}
	return "";
}

std::string TuningRegistry::FormatDefaultValue(size_t index) const {
	const TuningEntry& entry = m_entries[index];
	switch (entry.type) {
	case TuningValueType::Float: return std::format("{}", entry.defaultFloat);
	case TuningValueType::Int:   return std::format("{}", entry.defaultInt);
	case TuningValueType::Bool:  return std::format("{}", entry.defaultBool);
	}
	return "";
}

//========================================
// CSVの保存（差分だけ）
//========================================
bool TuningRegistry::SaveCsv(const std::string& path) const {
	//例外を投げない版の filesystem を使うため、失敗の理由を受け取る入れ物を用意する
	std::error_code errorCode;

	//パスからフォルダを取り出し、無ければ途中のフォルダごと作る
	std::filesystem::path filePath(path);
	std::filesystem::path folderPath = filePath.parent_path();
	if (!folderPath.empty()) {
		std::filesystem::create_directories(folderPath, errorCode);
		if (errorCode) {
			ConsoleLogger::LogF("[Tuning] 保存先フォルダを作れませんでした（{}）", folderPath.string());
			return false;
		}
	}

	//一時ファイル（本来の名前＋.tmp）に書く（途中で失敗しても元のファイルが壊れないように）
	std::string tempPath = path + ".tmp";
	{
		std::ofstream file(tempPath);
		if (!file) {
			ConsoleLogger::LogF("[Tuning] 一時ファイルを開けませんでした（{}）", tempPath);
			return false;
		}

		//1行目は見出し
		file << "TargetKind,TargetID,ActionKind,StepIndex,ParamName,Value\n";

		//既定値から変わっている項目だけを1行ずつ書く
		int writtenCount = 0;
		for (size_t i = 0; i < m_entries.size(); ++i) {
			if (!IsChanged(i)) {
				continue;
			}
			const TuningEntry& entry = m_entries[i];

			//段番号は -1（段なし）なら空にする
			std::string stepText = (entry.stepIndex < 0) ? std::string() : std::to_string(entry.stepIndex);

			file << std::format("{},{},{},{},{},{}\n",
				ToKeyName(entry.kind), entry.targetID, entry.actionKind, stepText, entry.paramName, FormatValue(i));
			writtenCount++;
		}

		//書き込みに失敗していないか確かめる（ディスクがいっぱい等）
		file.flush();
		if (!file) {
			ConsoleLogger::LogF("[Tuning] 一時ファイルへの書き込みに失敗しました（{}）", tempPath);
			return false;
		}
		ConsoleLogger::LogF("[Tuning] CSVへ{}件を書きました", writtenCount);
	} //ここで file が閉じられる（置き換えの前に必ず閉じる）

	//一時ファイルを本来の名前に置き換える（Windowsでは、先が既にあれば置き換わる）
	std::filesystem::rename(tempPath, filePath, errorCode);
	if (errorCode) {
		ConsoleLogger::LogF("[Tuning] 一時ファイルの置き換えに失敗しました（{} → {}）", tempPath, path);
		return false;
	}

	ConsoleLogger::LogF("[Tuning] CSVを保存しました（{}）", path);
	return true;
}

//========================================
// CSVの読込
//========================================
TuningLoadResult TuningRegistry::LoadCsv(const std::string& path) {
	TuningLoadResult result;

	//読む前に全項目を既定値へ戻す（ファイルから消えた行の値が、前の値のまま残らないように）
	ResetAll();

	//ファイルを開く。無ければ全部既定値のまま（ログ1行）
	std::ifstream file(path);
	if (!file) {
		ConsoleLogger::LogF("[Tuning] CSVがありません。全て既定値で始めます（{}）", path);
		return result;
	}
	result.isFileFound = true;

	std::string line;
	int lineNumber = 0;

	//1行ずつ読む（ファイルの終わりで getline が false になる）
	while (std::getline(file, line)) {
		lineNumber++;

		//1行目の先頭にUTF-8のBOMがあれば取り除く（メモ帳等で保存した時のため）
		if (lineNumber == 1 && line.size() >= 3 &&
			static_cast<unsigned char>(line[0]) == 0xEF &&
			static_cast<unsigned char>(line[1]) == 0xBB &&
			static_cast<unsigned char>(line[2]) == 0xBF) {
			line.erase(0, 3);
		}

		//末尾の \r を取る（Windowsの改行対策）
		if (!line.empty() && line.back() == '\r') {
			line.pop_back();
		}

		//空行・# で始まる行・見出しの行は飛ばす（飛ばした行数には数えない）
		std::string trimmed = TrimSpaces(line);
		if (trimmed.empty() || trimmed[0] == '#' || trimmed.rfind("TargetKind,", 0) == 0) {
			continue;
		}

		//"," で区切って6つに分ける。6つでなければ飛ばす
		std::vector<std::string> columns = SplitByComma(line);
		if (columns.size() != 6) {
			ConsoleLogger::LogF("[Tuning] CSV {}行目：列の数が6つではありません（{}列）。飛ばします", lineNumber, columns.size());
			result.skippedLines++;
			continue;
		}

		//段番号：空なら -1、それ以外は整数として読む
		int stepIndex = -1;
		if (!columns[3].empty() && !TryParseInt(columns[3], stepIndex)) {
			ConsoleLogger::LogF("[Tuning] CSV {}行目：段番号が読めません（{}）。飛ばします", lineNumber, columns[3]);
			result.skippedLines++;
			continue;
		}

		//前の5つから連結キーを作り、登録簿から探す。無ければ飛ばす
		std::string keyString = MakeKeyString(columns[0], columns[1], columns[2], stepIndex, columns[4]);
		std::optional<size_t> index = FindIndex(keyString);
		if (!index) {
			ConsoleLogger::LogF("[Tuning] CSV {}行目：登録簿に無いキーです（{}）。飛ばします", lineNumber, keyString);
			result.skippedLines++;
			continue;
		}

		//項目の種類に合わせて値を読む。読めなければ飛ばす
		//（範囲の目安の外でもそのまま読む。範囲は目安のため、ログも出さない）
		const TuningEntry& entry = m_entries[*index];
		const std::string& valueText = columns[5];
		bool isParsed = false;
		switch (entry.type) {
		case TuningValueType::Float: {
			float value = 0.0f;
			isParsed = TryParseFloat(valueText, value);
			if (isParsed) { *entry.pFloat = value; }
			break;
		}
		case TuningValueType::Int: {
			int value = 0;
			isParsed = TryParseInt(valueText, value);
			if (isParsed) { *entry.pInt = value; }
			break;
		}
		case TuningValueType::Bool: {
			bool value = false;
			isParsed = TryParseBool(valueText, value);
			if (isParsed) { *entry.pBool = value; }
			break;
		}
		}

		if (!isParsed) {
			ConsoleLogger::LogF("[Tuning] CSV {}行目：値が読めません（{} = {}）。飛ばします", lineNumber, keyString, valueText);
			result.skippedLines++;
			continue;
		}

		result.appliedLines++;
	}

	//読み終えたら件数をログに出す
	ConsoleLogger::LogF("[Tuning] CSVを読みました（反映{}行・飛ばした{}行）", result.appliedLines, result.skippedLines);
	return result;
}
