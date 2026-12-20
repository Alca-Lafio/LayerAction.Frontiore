#include "glaze/glaze.hpp"   //★一番先に読む★（後に Windows.h の min/max マクロが入ると glaze が壊れるため）
#include "../../../headerFolder/mainHeader/scene/sceneStoryEditor.h"
#include "../../../headerFolder/textUtility/UiSystem.h"
#include "../../../headerFolder/System/ConsoleLogger.h"
#include "../../../headerFolder/System/ToastNotification.h"
#include "../../../headerFolder/mainHeader/Character.h"               //【キャラ選択】キャラの数
#include "../../../headerFolder/mainHeader/TuningParamRegistration.h" //【キャラ選択】GetCharaKeyName()
#include <nlohmann/json.hpp> //保存する時の文字のエスケープ
#include <filesystem>
#include <fstream>
#include <sstream>
#include <algorithm>
#include <cmath>
#include <set>

//【マップ・章のエディタ】ストーリーのマップ（Map.json）と章（<章の名前>.json）を読み書きする
//★ファイルの形はゲームが読む形と同じ★（sceneStoryMap の MapJson・StoryFlow の StoryChapterJson）。キーの対応もそちらと合わせる

namespace {
	constexpr const char* kStoryFolder = "asset/bin/scenario/story/";
	constexpr const char* kMapFile = "Map.json";
	constexpr const char* kScenarioJsonFolder = "asset/bin/scenario/json/";
	constexpr const char* kStageFolder = "asset/bin/data/SaveDataFolder/";

	//マップの画面（ゲームのマップと同じ 1600x900・中心が原点・上が＋）
	constexpr float kMapWidth = 1600.0f;
	constexpr float kMapHeight = 900.0f;

	std::string Quote(const std::string& s) { return nlohmann::json(s).dump(); }

	//小数を JSON に書く（整数ならそのまま、そうでなければ小数1桁まで）
	std::string Num(float v)
	{
		const float r = std::round(v);
		if (std::fabs(v - r) < 0.001f) return std::to_string(static_cast<int>(r));
		std::ostringstream o;
		o << std::round(v * 10.0f) / 10.0f;
		return o.str();
	}

	//【キャラ選択】キャラ名の並びを JSON の配列に（["CAESIUS", "AURUM"]）
	std::string NameArray(const std::vector<std::string>& names)
	{
		std::string s = "[";
		for (std::size_t k = 0; k < names.size(); ++k) s += (k > 0 ? ", " : "") + Quote(names[k]);
		return s + "]";
	}

	//【キャラ選択】子を選ぶ欄：ボタンに今の並びを出し、押すと26人のチェックの窓を開く（並びはキャラ番号の順にそろえる）
	//変えたら true
	bool CharaPicker(const char* id, const char* emptyLabel, std::vector<std::string>& names)
	{
		bool changed = false;
		ImGui::PushID(id);
		std::string summary;
		for (const std::string& n : names) summary += (summary.empty() ? "" : ", ") + n;
		if (ImGui::Button((summary.empty() ? std::string(emptyLabel) : summary).c_str())) ImGui::OpenPopup("pick");
		if (ImGui::BeginPopup("pick")) {
			for (int i = 0; i < Character::RandomCharaID; ++i) {
				const std::string key = GetCharaKeyName(static_cast<Character::CharactersID>(i));
				bool on = std::find(names.begin(), names.end(), key) != names.end();
				if (i % 4 != 0) ImGui::SameLine(static_cast<float>(i % 4) * 150.0f + 8.0f);
				if (ImGui::Checkbox(key.c_str(), &on)) {
					//入れ直す時は、キャラ番号の順に並べ直す（ファイルの並びを毎回同じにする）
					std::vector<std::string> sorted;
					for (int k = 0; k < Character::RandomCharaID; ++k) {
						const std::string kk = GetCharaKeyName(static_cast<Character::CharactersID>(k));
						const bool keep = (kk == key) ? on : (std::find(names.begin(), names.end(), kk) != names.end());
						if (keep) sorted.push_back(kk);
					}
					names = std::move(sorted);
					changed = true;
				}
			}
			ImGui::EndPopup();
		}
		ImGui::PopID();
		return changed;
	}

	//読む時の形（章：ゲームの StoryChapterJson と同じキー）
	struct ChapterFileJson
	{
		std::string chapter;
		std::vector<StoryChapterStepEdit> steps;
	};
}

template <>
struct glz::meta<StoryMapNodeEdit>
{
	using T = StoryMapNodeEdit;
	static constexpr auto value = object(
		"id", &T::id, "name", &T::name, "description", &T::description,
		"x", &T::x, "y", &T::y, "requires", &T::needs, "chapter", &T::chapter, "comment", &T::comment, "joins", &T::joins);
};

template <>
struct glz::meta<StoryMapEdit>
{
	using T = StoryMapEdit;
	static constexpr auto value = object("comment", &T::comment, "background", &T::background, "nodes", &T::nodes, "startParty", &T::startParty);
};

template <>
struct glz::meta<StoryChapterStepEdit>
{
	using T = StoryChapterStepEdit;
	static constexpr auto value = object("type", &T::type, "name", &T::name, "path", &T::path, "comment", &T::comment, "charas", &T::charas);
};

template <>
struct glz::meta<ChapterFileJson>
{
	using T = ChapterFileJson;
	static constexpr auto value = object("chapter", &T::chapter, "steps", &T::steps);
};

//--------------------------------------------------------------------------------------
// 読む
//--------------------------------------------------------------------------------------
bool sceneStoryEditor::LoadMap()
{
	const std::string path = std::string(kStoryFolder) + kMapFile;
	std::ifstream file(path, std::ios::binary);
	m_map = StoryMapEdit{};
	m_mapLoaded = true;
	m_mapDirty = false;
	m_mapSelected = -1;
	if (!file) {
		ConsoleLogger::LogF("[StoryEditor] map not found: {} (start empty)", path);
		RevalidateMap();
		return false;
	}
	std::stringstream ss;
	ss << file.rdbuf();
	std::string json = ss.str();
	if (json.size() >= 3 && static_cast<unsigned char>(json[0]) == 0xEF) json.erase(0, 3); //BOM
	if (const auto err = glz::read<glz::opts{ .error_on_unknown_keys = false }>(m_map, json)) {
		ConsoleLogger::LogF("[StoryEditor] map json error:\n{}", glz::format_error(err, json));
		ToastNotification::ShowFailure("マップの JSON が読めませんでした（コンソールを見てください）");
		m_map = StoryMapEdit{};
		RevalidateMap();
		return false;
	}
	m_mapSelected = m_map.nodes.empty() ? -1 : 0;
	m_chapters.clear();
	RevalidateMap();
	return true;
}

StoryChapterEdit* sceneStoryEditor::GetChapter(const std::string& name)
{
	if (name.empty()) return nullptr;
	auto it = m_chapters.find(name);
	if (it != m_chapters.end()) return &it->second;

	const std::string path = std::string(kStoryFolder) + name + ".json";
	std::ifstream file(path, std::ios::binary);
	if (!file) return nullptr;
	std::stringstream ss;
	ss << file.rdbuf();
	std::string json = ss.str();
	if (json.size() >= 3 && static_cast<unsigned char>(json[0]) == 0xEF) json.erase(0, 3);
	ChapterFileJson loaded{};
	if (const auto err = glz::read<glz::opts{ .error_on_unknown_keys = false }>(loaded, json)) {
		ConsoleLogger::LogF("[StoryEditor] chapter json error: {}\n{}", path, glz::format_error(err, json));
		return nullptr;
	}
	StoryChapterEdit c{};
	c.chapter = loaded.chapter.empty() ? name : loaded.chapter;
	c.steps = std::move(loaded.steps);
	return &m_chapters.emplace(name, std::move(c)).first->second;
}

void sceneStoryEditor::RefreshChapterAndStageFiles()
{
	m_chapterFiles.clear();
	m_stageFiles.clear();
	std::error_code ec;
	for (const auto& e : std::filesystem::directory_iterator(kStoryFolder, ec)) {
		if (e.is_regular_file() && e.path().extension() == ".json" && e.path().filename() != kMapFile) m_chapterFiles.push_back(e.path().stem().string());
	}
	for (const auto& e : std::filesystem::directory_iterator(kStageFolder, ec)) {
		if (e.is_regular_file() && e.path().extension() == ".bin") m_stageFiles.push_back(std::string(kStageFolder) + e.path().filename().string());
	}
	//まだ保存していない新しい章も候補に入れる
	for (const auto& [name, c] : m_chapters) {
		if (std::find(m_chapterFiles.begin(), m_chapterFiles.end(), name) == m_chapterFiles.end()) m_chapterFiles.push_back(name);
	}
	std::sort(m_chapterFiles.begin(), m_chapterFiles.end());
	std::sort(m_stageFiles.begin(), m_stageFiles.end());
}

//--------------------------------------------------------------------------------------
// 検証（ゲームが止まる・おかしくなる所を、保存の前に見つける）
//--------------------------------------------------------------------------------------
void sceneStoryEditor::RevalidateMap()
{
	m_mapErrors.clear();
	std::set<int> ids;
	for (const StoryMapNodeEdit& n : m_map.nodes) {
		if (!ids.insert(n.id).second) m_mapErrors.push_back("ノードID " + std::to_string(n.id) + " が2つあります");
	}
	for (const StoryMapNodeEdit& n : m_map.nodes) {
		const std::string who = "ノード " + std::to_string(n.id) + "（" + n.name + "）";
		for (int need : n.needs) {
			if (!ids.contains(need)) m_mapErrors.push_back(who + "：解放の条件のノード " + std::to_string(need) + " がありません");
			if (need == n.id) m_mapErrors.push_back(who + "：自分を解放の条件にしています（ずっと選べません）");
		}
		if (n.chapter.empty()) { m_mapErrors.push_back(who + "：章が決まっていません"); continue; }
		const StoryChapterEdit* c = GetChapter(n.chapter);
		if (c == nullptr) { m_mapErrors.push_back(who + "：章「" + n.chapter + "」のファイルがありません"); continue; }
	}
	//章の中身（ゲームの StoryFlow::Start() と同じ決まり）
	for (const auto& [name, c] : m_chapters) {
		if (c.steps.empty()) m_mapErrors.push_back("章「" + name + "」：段が1つもありません");
		for (std::size_t i = 0; i < c.steps.size(); ++i) {
			const StoryChapterStepEdit& s = c.steps[i];
			const std::string where = "章「" + name + "」の " + std::to_string(i + 1) + " 段目";
			if (s.type == "talk") {
				if (s.name.empty()) m_mapErrors.push_back(where + "：会話のシナリオが決まっていません");
				else if (!std::filesystem::exists(std::string(kScenarioJsonFolder) + s.name + ".json")) m_mapErrors.push_back(where + "：シナリオ「" + s.name + "」がありません");
			}
			else if (s.type == "stage") {
				if (s.path.empty()) m_mapErrors.push_back(where + "：ステージのファイルが決まっていません");
				else if (!std::filesystem::exists(s.path)) m_mapErrors.push_back(where + "：ステージ「" + s.path + "」がありません");
				if (i > 0 && c.steps[i - 1].type == "stage") m_mapErrors.push_back(where + "：ステージが2つ続いています（間に会話を挟む決まり）");
			}
			else {
				m_mapErrors.push_back(where + "：種類「" + s.type + "」は知りません（talk か stage）");
			}
		}
	}
}

//--------------------------------------------------------------------------------------
// 保存（今の手書きの JSON と同じ見た目：1ノード・1段を1行）
//--------------------------------------------------------------------------------------
bool sceneStoryEditor::SaveMapAndChapters()
{
	auto writeFile = [](const std::string& path, const std::string& text) {
		const std::string temp = path + ".tmp";
		{
			std::ofstream out(temp, std::ios::binary | std::ios::trunc);
			if (!out) return false;
			out << text;
		}
		std::error_code ec;
		std::filesystem::rename(temp, path, ec);
		return !ec;
	};

	bool ok = true;

	//マップ
	{
		std::ostringstream out;
		out << "{\n";
		out << "    \"comment\": " << Quote(m_map.comment) << ",\n";
		out << "    \"background\": " << Quote(m_map.background) << ",\n";
		if (!m_map.startParty.empty()) out << "    \"startParty\": " << NameArray(m_map.startParty) << ",\n"; //【キャラ選択】最初から居る子
		out << "    \"nodes\":\n    [\n";
		for (std::size_t i = 0; i < m_map.nodes.size(); ++i) {
			const StoryMapNodeEdit& n = m_map.nodes[i];
			std::string needs = "[";
			for (std::size_t k = 0; k < n.needs.size(); ++k) needs += (k > 0 ? ", " : "") + std::to_string(n.needs[k]);
			needs += "]";
			out << "        { \"id\": " << n.id << ", \"name\": " << Quote(n.name) << ", \"description\": " << Quote(n.description)
				<< ", \"x\": " << Num(n.x) << ", \"y\": " << Num(n.y) << ", \"requires\": " << needs << ", \"chapter\": " << Quote(n.chapter);
			if (!n.joins.empty()) out << ", \"joins\": " << NameArray(n.joins); //【キャラ選択】合流する子
			if (!n.comment.empty()) out << ", \"comment\": " << Quote(n.comment);
			out << " }" << (i + 1 < m_map.nodes.size() ? "," : "") << "\n";
		}
		out << "    ]\n}\n";
		if (m_mapDirty) {
			if (writeFile(std::string(kStoryFolder) + kMapFile, out.str())) m_mapDirty = false;
			else ok = false;
		}
	}

	//直した章
	for (auto& [name, c] : m_chapters) {
		if (!c.dirty) continue;
		std::ostringstream out;
		out << "{\n";
		out << "    \"chapter\": " << Quote(name) << ",\n";
		out << "    \"steps\":\n    [\n";
		for (std::size_t i = 0; i < c.steps.size(); ++i) {
			const StoryChapterStepEdit& s = c.steps[i];
			out << "        { \"type\": " << Quote(s.type);
			if (s.type == "stage") {
				out << ", \"path\": " << Quote(s.path);
				if (!s.charas.empty()) out << ", \"charas\": " << NameArray(s.charas); //【キャラ選択】このステージで選べる子
			}
			else out << ", \"name\": " << Quote(s.name);
			if (!s.comment.empty()) out << ", \"comment\": " << Quote(s.comment);
			out << " }" << (i + 1 < c.steps.size() ? "," : "") << "\n";
		}
		out << "    ]\n}\n";
		if (writeFile(std::string(kStoryFolder) + name + ".json", out.str())) c.dirty = false;
		else ok = false;
	}

	RefreshChapterAndStageFiles();
	RevalidateMap();
	if (ok) ToastNotification::ShowSuccess(m_mapErrors.empty() ? "マップと章を保存しました" : "マップと章を保存しました（検証の問題が残っています）");
	else ToastNotification::ShowFailure("マップか章を保存できませんでした");
	return ok;
}

//--------------------------------------------------------------------------------------
// 左の窓：マップ・章のタブ
//--------------------------------------------------------------------------------------
void sceneStoryEditor::DrawMapTab()
{
	const ImGuiIO& io = ImGui::GetIO();

	//保存・読み直し・マップで遊んでみる
	bool anyChapterDirty = false;
	for (const auto& [name, c] : m_chapters) anyChapterDirty |= c.dirty;
	if (ImGui::Button("保存（Ctrl+S）") || (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_S))) {
		SaveMapAndChapters();
	}
	ImGui::SameLine();
	if (ImGui::Button("読み直し（保存していない変更は消える）")) LoadMap();
	ImGui::SameLine();
	if (ImGui::Button("マップで遊んでみる")) {
		if (m_mapDirty || anyChapterDirty) SaveMapAndChapters();
		RootGameData::gloInt_nowSceneID = STORY_MAP;
	}

	//マップの背景・メモ
	ImGui::SetNextItemWidth(320.0f);
	if (ImGui::BeginCombo("マップの背景", m_map.background.empty() ? "（なし）" : m_map.background.c_str())) {
		for (const std::string& b : m_backgrounds) {
			if (ImGui::Selectable(b.c_str(), m_map.background == b)) { m_map.background = b; MarkMapChanged(); }
		}
		ImGui::EndCombo();
	}
	if (InputString("マップのメモ", m_map.comment)) MarkMapChanged();

	//【キャラ選択】最初から居る子（ノードの「合流する子」と合わせて、キャラ選択で選べる子になる）
	ImGui::TextUnformatted("最初から居る子：");
	ImGui::SameLine();
	if (CharaPicker("startParty", "（無し＝CAESIUS 1人・押して選ぶ）", m_map.startParty)) MarkMapChanged();
	ImGui::Separator();

	//ノードの一覧（解放の条件の順に並べる必要は無い。見取り図でも選べる）
	if (ImGui::BeginChild("##MapNodes", ImVec2(0.0f, io.DisplaySize.y * 0.18f), ImGuiChildFlags_Borders)) {
		for (int i = 0; i < static_cast<int>(m_map.nodes.size()); ++i) {
			const StoryMapNodeEdit& n = m_map.nodes[static_cast<std::size_t>(i)];
			const std::string label = "#" + std::to_string(n.id) + " " + n.name + "　→ " + (n.chapter.empty() ? "（章なし）" : n.chapter);
			ImGui::PushID(i);
			if (ImGui::Selectable(label.c_str(), i == m_mapSelected)) m_mapSelected = i;
			ImGui::PopID();
		}
	}
	ImGui::EndChild();

	if (ImGui::Button("ノードを足す")) {
		StoryMapNodeEdit n{};
		int maxId = 0;
		for (const StoryMapNodeEdit& m : m_map.nodes) maxId = (std::max)(maxId, m.id);
		n.id = maxId + 1;
		n.name = "新しいノード";
		//選んでいるノードの右に置き、そのノードを解放の条件にする（流れの続きとして足すことが多いので）
		if (m_mapSelected >= 0) {
			const StoryMapNodeEdit& sel = m_map.nodes[static_cast<std::size_t>(m_mapSelected)];
			n.x = (std::min)(sel.x + 200.0f, kMapWidth * 0.5f - 60.0f);
			n.y = sel.y;
			n.needs.push_back(sel.id);
			n.chapter = sel.chapter;
		}
		m_map.nodes.push_back(n);
		m_mapSelected = static_cast<int>(m_map.nodes.size()) - 1;
		MarkMapChanged();
	}
	ImGui::SameLine();
	if (ImGui::Button("ノードを消す") && m_mapSelected >= 0) {
		const int removedId = m_map.nodes[static_cast<std::size_t>(m_mapSelected)].id;
		m_map.nodes.erase(m_map.nodes.begin() + m_mapSelected);
		//消したノードを解放の条件にしていた所からも外す
		for (StoryMapNodeEdit& n : m_map.nodes) n.needs.erase(std::remove(n.needs.begin(), n.needs.end(), removedId), n.needs.end());
		if (m_mapSelected >= static_cast<int>(m_map.nodes.size())) m_mapSelected = static_cast<int>(m_map.nodes.size()) - 1;
		MarkMapChanged();
	}
	ImGui::SameLine();
	ImGui::TextDisabled("（右の見取り図：ドラッグで動かす）");
	ImGui::Separator();

	//選んだノードと、その章
	if (ImGui::BeginChild("##MapDetail", ImVec2(0.0f, m_mapErrors.empty() ? -30.0f : -120.0f))) {
		if (m_mapSelected >= 0 && m_mapSelected < static_cast<int>(m_map.nodes.size())) {
			StoryMapNodeEdit& node = m_map.nodes[static_cast<std::size_t>(m_mapSelected)];
			DrawMapNodeDetail(node);
			ImGui::SeparatorText(("章「" + node.chapter + "」の中身（上から順に流れる）").c_str());
			DrawChapterEditor(node.chapter);
		}
		else {
			ImGui::TextDisabled("ノードを選んでください");
		}
	}
	ImGui::EndChild();

	//検証
	ImGui::Separator();
	if (m_mapErrors.empty()) {
		ImGui::TextColored(ImVec4(0.5f, 1.0f, 0.6f, 1.0f), "検証：問題なし%s", (m_mapDirty || anyChapterDirty) ? "（保存していない変更があります）" : "");
	}
	else {
		ImGui::TextColored(ImVec4(1.0f, 0.5f, 0.4f, 1.0f), "検証：%d 件", static_cast<int>(m_mapErrors.size()));
		if (ImGui::BeginChild("##MapErrors", ImVec2(0.0f, 0.0f), ImGuiChildFlags_Borders)) {
			for (const std::string& e : m_mapErrors) ImGui::TextWrapped("%s", e.c_str());
		}
		ImGui::EndChild();
	}
}

//--------------------------------------------------------------------------------------
// ノード1つ
//--------------------------------------------------------------------------------------
void sceneStoryEditor::DrawMapNodeDetail(StoryMapNodeEdit& node)
{
	ImGui::Text("#%d", node.id);
	ImGui::SameLine();
	ImGui::SetNextItemWidth(260.0f);
	if (InputString("名前", node.name)) MarkMapChanged();
	if (InputMultiline("説明", node.description, ImVec2(-1.0f, 56.0f))) MarkMapChanged();

	float pos[2] = { node.x, node.y };
	ImGui::SetNextItemWidth(220.0f);
	if (ImGui::DragFloat2("位置（中心が原点・上が＋）", pos, 1.0f, -kMapWidth * 0.5f, kMapWidth * 0.5f, "%.0f")) {
		node.x = pos[0]; node.y = pos[1];
		MarkMapChanged();
	}

	//解放の条件：ほかのノードをチェックで選ぶ
	ImGui::TextUnformatted("先にクリアしておくノード（全部クリアで選べる。無し＝最初から選べる）");
	int column = 0;
	for (const StoryMapNodeEdit& other : m_map.nodes) {
		if (other.id == node.id) continue;
		bool on = std::find(node.needs.begin(), node.needs.end(), other.id) != node.needs.end();
		const std::string label = "#" + std::to_string(other.id) + " " + other.name;
		if (column % 3 != 0) ImGui::SameLine();
		ImGui::PushID(other.id);
		if (ImGui::Checkbox(label.c_str(), &on)) {
			if (on) node.needs.push_back(other.id);
			else node.needs.erase(std::remove(node.needs.begin(), node.needs.end(), other.id), node.needs.end());
			std::sort(node.needs.begin(), node.needs.end());
			MarkMapChanged();
		}
		ImGui::PopID();
		++column;
	}

	//【キャラ選択】このノードをクリアすると合流する子（キャラ選択で選べるようになる）
	ImGui::TextUnformatted("クリアすると合流する子：");
	ImGui::SameLine();
	if (CharaPicker("joins", "（無し・押して選ぶ）", node.joins)) MarkMapChanged();

	//章：今ある章から選ぶ／新しい章を作る
	ImGui::SetNextItemWidth(260.0f);
	if (ImGui::BeginCombo("章", node.chapter.empty() ? "（選ぶ）" : node.chapter.c_str())) {
		for (const std::string& c : m_chapterFiles) {
			if (ImGui::Selectable(c.c_str(), node.chapter == c)) { node.chapter = c; MarkMapChanged(); }
		}
		ImGui::EndCombo();
	}
	ImGui::SetNextItemWidth(200.0f);
	ImGui::InputTextWithHint("##newChapter", "新しい章の名前（例 Chapter2）", m_newChapterName, sizeof(m_newChapterName));
	ImGui::SameLine();
	if (ImGui::Button("新しい章を作ってこのノードに") && m_newChapterName[0] != '\0') {
		const std::string name = m_newChapterName;
		if (GetChapter(name) != nullptr) {
			ToastNotification::ShowFailure("その名前の章は、もうあります");
		}
		else {
			StoryChapterEdit c{};
			c.chapter = name;
			c.steps.push_back(StoryChapterStepEdit{ "talk", "", "", "" });
			c.dirty = true;
			m_chapters.emplace(name, std::move(c));
			node.chapter = name;
			m_newChapterName[0] = '\0';
			RefreshChapterAndStageFiles();
			MarkMapChanged();
		}
	}
}

//--------------------------------------------------------------------------------------
// 章の中身（会話とステージの並び）
//--------------------------------------------------------------------------------------
void sceneStoryEditor::DrawChapterEditor(const std::string& chapterName)
{
	StoryChapterEdit* c = GetChapter(chapterName);
	if (c == nullptr) {
		ImGui::TextDisabled("章のファイルがありません（上で選ぶか、新しく作ってください）");
		return;
	}
	auto changed = [&]() { c->dirty = true; RevalidateMap(); };

	for (std::size_t i = 0; i < c->steps.size(); ++i) {
		StoryChapterStepEdit& s = c->steps[i];
		ImGui::PushID(static_cast<int>(i));
		ImGui::Text("%d.", static_cast<int>(i + 1));
		ImGui::SameLine();
		ImGui::SetNextItemWidth(90.0f);
		if (ImGui::BeginCombo("##type", s.type == "stage" ? "ステージ" : "会話")) {
			if (ImGui::Selectable("会話", s.type == "talk")) { s.type = "talk"; changed(); }
			if (ImGui::Selectable("ステージ", s.type == "stage")) { s.type = "stage"; changed(); }
			ImGui::EndCombo();
		}
		ImGui::SameLine();
		ImGui::SetNextItemWidth(240.0f);
		if (s.type == "stage") {
			if (ImGui::BeginCombo("##path", s.path.empty() ? "（ステージを選ぶ）" : std::filesystem::path(s.path).filename().string().c_str())) {
				for (const std::string& p : m_stageFiles) {
					if (ImGui::Selectable(std::filesystem::path(p).filename().string().c_str(), s.path == p)) { s.path = p; changed(); }
				}
				ImGui::EndCombo();
			}
		}
		else {
			if (ImGui::BeginCombo("##name", s.name.empty() ? "（会話を選ぶ）" : s.name.c_str())) {
				for (const std::string& f : m_files) {
					if (ImGui::Selectable(f.c_str(), s.name == f)) { s.name = f; changed(); }
				}
				ImGui::EndCombo();
			}
			//この会話をエディタで開く（会話のタブへ）
			ImGui::SameLine();
			if (ImGui::SmallButton("開く") && !s.name.empty()) {
				if (m_dirty) SaveScenario();
				if (LoadScenario(s.name)) m_mode = 0;
			}
		}
		//【キャラ選択】ステージ：このステージで選べる子（空＝合流済みの全員）
		if (s.type == "stage") {
			ImGui::SameLine();
			if (CharaPicker("charas", "選べる子：全員", s.charas)) changed();
			if (ImGui::IsItemHovered()) ImGui::SetTooltip("このステージで選べる子（合流済みの子のうち、ここで選んだ子だけ。無し＝全員）");
		}
		ImGui::SameLine();
		ImGui::SetNextItemWidth(130.0f);
		if (InputString("##comment", s.comment)) changed();
		if (ImGui::IsItemHovered()) ImGui::SetTooltip("メモ（ゲームでは使わない）");
		ImGui::SameLine();
		const bool up = ImGui::ArrowButton("##up", ImGuiDir_Up);
		ImGui::SameLine();
		const bool down = ImGui::ArrowButton("##down", ImGuiDir_Down);
		ImGui::SameLine();
		const bool remove = ImGui::SmallButton("消す");
		ImGui::PopID();
		if (up && i > 0) { std::swap(c->steps[i], c->steps[i - 1]); changed(); break; }
		if (down && i + 1 < c->steps.size()) { std::swap(c->steps[i], c->steps[i + 1]); changed(); break; }
		if (remove) { c->steps.erase(c->steps.begin() + static_cast<std::ptrdiff_t>(i)); changed(); break; }
	}
	if (ImGui::SmallButton("会話を足す")) { c->steps.push_back(StoryChapterStepEdit{ "talk", "", "", "" }); changed(); }
	ImGui::SameLine();
	if (ImGui::SmallButton("ステージを足す")) { c->steps.push_back(StoryChapterStepEdit{ "stage", "", m_stageFiles.empty() ? "" : m_stageFiles[0], "" }); changed(); }
	ImGui::SameLine();
	ImGui::TextDisabled(c->dirty ? "（この章は保存していません）" : "");
}

//--------------------------------------------------------------------------------------
// 右側：マップの見取り図（ゲームのマップと同じ並び。ドラッグで動かす・クリックで選ぶ）
//--------------------------------------------------------------------------------------
void sceneStoryEditor::DrawMapPreview()
{
	const ImGuiIO& io = ImGui::GetIO();
	const float left = m_hideEditor ? 0.0f : io.DisplaySize.x * kEditorWidthRatio;
	const float areaW = io.DisplaySize.x - left;
	const float areaH = io.DisplaySize.y;
	const float scale = (std::min)(areaW / kMapWidth, areaH / kMapHeight) * 0.94f;
	const ImVec2 center(left + areaW * 0.5f, areaH * 0.5f);
	auto toScreen = [&](float x, float y) { return ImVec2(center.x + x * scale, center.y - y * scale); };
	auto toMap = [&](const ImVec2& p, float& x, float& y) { x = (p.x - center.x) / scale; y = (center.y - p.y) / scale; };

	ImDrawList* dl = ImGui::GetBackgroundDrawList();
	//マップの範囲（1600x900）
	dl->AddRectFilled(ImVec2(0.0f, 0.0f), io.DisplaySize, IM_COL32(18, 20, 26, 255));
	dl->AddRectFilled(toScreen(-kMapWidth * 0.5f, kMapHeight * 0.5f), toScreen(kMapWidth * 0.5f, -kMapHeight * 0.5f), IM_COL32(32, 44, 58, 255));
	dl->AddRect(toScreen(-kMapWidth * 0.5f, kMapHeight * 0.5f), toScreen(kMapWidth * 0.5f, -kMapHeight * 0.5f), IM_COL32(90, 110, 140, 255));
	dl->AddText(ImVec2(left + 12.0f, 10.0f), IM_COL32(220, 230, 255, 220), "マップの見取り図（ドラッグで動かす・クリックで選ぶ。位置は 10 ずつ）");

	//線：解放の条件のノード → このノード
	auto findIndex = [&](int id) { for (std::size_t i = 0; i < m_map.nodes.size(); ++i) if (m_map.nodes[i].id == id) return static_cast<int>(i); return -1; };
	for (const StoryMapNodeEdit& n : m_map.nodes) {
		for (int need : n.needs) {
			const int fi = findIndex(need);
			if (fi < 0) continue;
			const StoryMapNodeEdit& from = m_map.nodes[static_cast<std::size_t>(fi)];
			const ImVec2 a = toScreen(from.x, from.y), b = toScreen(n.x, n.y);
			dl->AddLine(a, b, IM_COL32(200, 200, 180, 200), 2.0f);
			//向きの印（線の真ん中に小さな三角）
			const float dx = b.x - a.x, dy = b.y - a.y, len = std::sqrt(dx * dx + dy * dy);
			if (len > 1.0f) {
				const ImVec2 m((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f);
				const float ux = dx / len, uy = dy / len;
				dl->AddTriangleFilled(ImVec2(m.x + ux * 8.0f, m.y + uy * 8.0f), ImVec2(m.x - uy * 5.0f, m.y + ux * 5.0f), ImVec2(m.x + uy * 5.0f, m.y - ux * 5.0f), IM_COL32(230, 230, 200, 230));
			}
		}
	}

	//ノード：ひし形と名前
	const float r = 12.0f;
	for (int i = 0; i < static_cast<int>(m_map.nodes.size()); ++i) {
		const StoryMapNodeEdit& n = m_map.nodes[static_cast<std::size_t>(i)];
		const ImVec2 p = toScreen(n.x, n.y);
		const bool selected = (i == m_mapSelected);
		const ImU32 fill = selected ? IM_COL32(255, 210, 60, 255) : (n.needs.empty() ? IM_COL32(120, 200, 255, 255) : IM_COL32(150, 150, 160, 255));
		dl->AddQuadFilled(ImVec2(p.x, p.y - r), ImVec2(p.x + r, p.y), ImVec2(p.x, p.y + r), ImVec2(p.x - r, p.y), fill);
		dl->AddQuad(ImVec2(p.x, p.y - r), ImVec2(p.x + r, p.y), ImVec2(p.x, p.y + r), ImVec2(p.x - r, p.y), IM_COL32(20, 20, 20, 255), 1.5f);
		const std::string label = "#" + std::to_string(n.id) + " " + n.name;
		dl->AddText(ImVec2(p.x + r + 4.0f, p.y - 8.0f), IM_COL32(255, 255, 255, 235), label.c_str());
	}

	//マウス：押した所のノードを選んでドラッグ、離したら止める（ImGui の窓の上は除く）
	if (m_mapDragging >= 0) {
		if (!ImGui::IsMouseDown(ImGuiMouseButton_Left) || m_mapDragging >= static_cast<int>(m_map.nodes.size())) {
			m_mapDragging = -1;
		}
		else {
			float x = 0.0f, y = 0.0f;
			toMap(io.MousePos, x, y);
			StoryMapNodeEdit& n = m_map.nodes[static_cast<std::size_t>(m_mapDragging)];
			const float nx = std::clamp(std::round(x / 10.0f) * 10.0f, -kMapWidth * 0.5f, kMapWidth * 0.5f);
			const float ny = std::clamp(std::round(y / 10.0f) * 10.0f, -kMapHeight * 0.5f, kMapHeight * 0.5f);
			if (nx != n.x || ny != n.y) { n.x = nx; n.y = ny; MarkMapChanged(); }
		}
	}
	else if (!io.WantCaptureMouse && ImGui::IsMouseClicked(ImGuiMouseButton_Left) && io.MousePos.x >= left) {
		for (int i = static_cast<int>(m_map.nodes.size()) - 1; i >= 0; --i) {
			const ImVec2 p = toScreen(m_map.nodes[static_cast<std::size_t>(i)].x, m_map.nodes[static_cast<std::size_t>(i)].y);
			if (std::fabs(io.MousePos.x - p.x) + std::fabs(io.MousePos.y - p.y) <= r + 4.0f) {
				m_mapSelected = i;
				m_mapDragging = i;
				break;
			}
		}
	}
}
