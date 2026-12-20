#include "../../headerFolder/mainHeader/TalkMarkerPanel.h"
#include "../../headerFolder/System/ConsoleLogger.h" //ログはコンソールへ
#include "imgui/imgui.h"
#include "../../headerFolder/System/ToolUi.h" //【ステージエディタの道具箱】説明・幅の部品
#include <filesystem>
#include <algorithm> //std::sort・std::clamp・std::max

namespace {
	//スロットの表示（"通常 / depth 2" のような短い文字）
	std::string SlotLabel(LayerID layer, DepthID depth) {
		const char* layerName = (layer == LayerID::Layer_Front) ? "手前" : (layer == LayerID::Layer_Back) ? "奥" : "通常";
		return std::string(layerName) + " / depth " + std::to_string(static_cast<int>(depth));
	}
}

//--------------------------------------------------------------------------------------
// 流す会話の候補を集める（asset/bin/scenario/json の *.json の名前を、名前の順に）
//--------------------------------------------------------------------------------------
void TalkMarkerPanel::ScanScenarioNames(void) {
	m_scenarioNames.clear();
	std::error_code ec;
	for (const auto& entry : std::filesystem::directory_iterator("asset/bin/scenario/json", ec)) {
		if (entry.path().extension() == ".json") m_scenarioNames.push_back(entry.path().stem().string());
	}
	std::sort(m_scenarioNames.begin(), m_scenarioNames.end());
	m_scanned = true;
}

//--------------------------------------------------------------------------------------
// クリックされたマスに置く（クリックしたマスが、範囲の下の真ん中＝足元になるように）
//--------------------------------------------------------------------------------------
std::vector<StageTalkMarker> TalkMarkerPanel::MakePlacedList(const std::vector<StageTalkMarker>& markers, int clickGridX, int clickGridY,
	LayerID nowLayer, DepthID nowDepth) {
	std::vector<StageTalkMarker> result = markers;

	//置き直し：選んでいる印の大きさ・中身はそのまま、場所とスロットだけ変える
	const bool isMove = (m_placing == PlaceKind::Move) && (0 <= m_selected) && (m_selected < static_cast<int>(result.size()));
	StageTalkMarker marker = isMove ? result[static_cast<std::size_t>(m_selected)] : StageTalkMarker{};
	marker.gridX = (std::max)(0, clickGridX - marker.width / 2);
	marker.gridY = (std::max)(0, clickGridY - (marker.height - 1));
	marker.layerID = nowLayer;
	marker.depthID = nowDepth;

	if (isMove) {
		result[static_cast<std::size_t>(m_selected)] = marker;
	}
	else {
		//新しい印：流す会話は、候補の最初の物を仮に入れておく（窓で選び直す）
		if (!m_scanned) ScanScenarioNames();
		if (!m_scenarioNames.empty()) marker.scenario = m_scenarioNames.front();
		result.push_back(marker);
		m_selected = static_cast<int>(result.size()) - 1;
	}
	m_placing = PlaceKind::None;
	ConsoleLogger::LogF("[TalkMarker] 会話の印を{}ました（左上=({}, {})・{}）", isMove ? "置き直し" : "置き", marker.gridX, marker.gridY, marker.scenario);
	return result;
}

//--------------------------------------------------------------------------------------
// 中身を描く（直されたら、直した後の一覧を outRequest へ）
//【ステージエディタの道具箱】窓を開く所（位置・大きさ・たたみ・Begin/End）は無くした（道具箱の「会話」タブの中で呼ばれる）
//--------------------------------------------------------------------------------------
void TalkMarkerPanel::DrawContents(const std::vector<StageTalkMarker>& markers, LayerID nowLayer, DepthID nowDepth,
	std::optional<std::vector<StageTalkMarker>>& outRequest) {
	if (!m_scanned) ScanScenarioNames();

	//Undo などで一覧が短くなっていたら、選んでいる番号を範囲に収める
	if (m_selected >= static_cast<int>(markers.size())) m_selected = static_cast<int>(markers.size()) - 1;

	//ここでできること（U5。旧：一覧の上の薄い字のヒント）
	ToolUi::TabLead("触れたら会話が流れる範囲（会話の印）を置く",
		"会話のファイルは asset/bin/scenario/json に置く。「+ クリックで置く」を押してからステージをクリックする。");

	//置く途中なら、何をすればよいかを出す
	if (IsPlacing()) {
		ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.3f, 1.0f), "ステージをクリックして置く（右クリックでやめる）");
	}

	//足す（クリックで置く）
	const bool isFull = static_cast<int>(markers.size()) >= STAGE_TALK_MARKER_MAX;
	ImGui::BeginDisabled(isFull);
	if (ImGui::Button("+ クリックで置く")) m_placing = PlaceKind::New;
	ImGui::EndDisabled();
	//【ステージエディタの道具箱】24px では2つが1行に入らないので、次の行に置く（旧：SameLine）
	if (ImGui::Button("会話の一覧を読み直す")) ScanScenarioNames();
	ToolUi::ItemHelp("会話のファイルを足した・消した時に押す。");

	//一覧（番号・会話の名前・出し方）。高さは文字 5 個分（【ステージエディタの道具箱】旧：110px）
	ImGui::Separator();
	if (ImGui::BeginListBox("##talkMarkers", ImVec2(-1.0f, ToolUi::Em(5.0f)))) {
		for (int i = 0; i < static_cast<int>(markers.size()); ++i) {
			const StageTalkMarker& m = markers[static_cast<std::size_t>(i)];
			const std::string label = std::to_string(i + 1) + ". " + (m.scenario.empty() ? "（会話を選んでいない）" : m.scenario) +
				(m.mode == StageTalkMode::StopTalk ? "  [止めて会話]" : "  [掛け合い]") + "##marker" + std::to_string(i);
			if (ImGui::Selectable(label.c_str(), i == m_selected)) m_selected = i;
		}
		ImGui::EndListBox();
	}

	//選んでいる印の中身
	if (m_selected < 0) {
		ImGui::TextDisabled("一覧から選ぶと、中身を直せます");
		return; //【ステージエディタの道具箱】窓を開かなくなったので End() は呼ばない
	}
	StageTalkMarker edited = markers[static_cast<std::size_t>(m_selected)]; //写しを直し、変わったら要求に出す
	bool changed = false;

	//流す会話（【ステージエディタの道具箱】左に名前・右に入力欄の形。ラベルは ## で隠す）
	ToolUi::RowLabel("会話");
	if (ImGui::BeginCombo("##scenario", edited.scenario.empty() ? "（選ぶ）" : edited.scenario.c_str())) {
		for (const std::string& name : m_scenarioNames) {
			if (ImGui::Selectable(name.c_str(), name == edited.scenario)) { edited.scenario = name; changed = true; }
		}
		ImGui::EndCombo();
	}

	//出し方
	int modeIndex = static_cast<int>(edited.mode);
	const char* modeNames[] = { GetStageTalkModeDisplayName(StageTalkMode::Bark), GetStageTalkModeDisplayName(StageTalkMode::StopTalk) };
	ToolUi::RowLabel("出し方");
	if (ImGui::Combo("##mode", &modeIndex, modeNames, static_cast<int>(StageTalkMode::Count))) {
		edited.mode = static_cast<StageTalkMode>(modeIndex);
		changed = true;
	}
	ToolUi::HelpMarker("掛け合い：動きながら会話が流れる。止めて会話：プレイを止めて会話を見せる。");

	//1回だけか（説明はラベルから外し、乗せた時に出す：U3）
	if (ImGui::Checkbox("1回だけ", &edited.once)) changed = true;
	ToolUi::ItemHelp("外すと、範囲から出て入り直すたびに流す。");

	//範囲（数値で直す。+/- でも直せる）
	int pos[2] = { edited.gridX, edited.gridY };
	ToolUi::RowLabel("左上のマス");
	if (ImGui::InputInt2("##pos", pos)) { edited.gridX = (std::max)(0, pos[0]); edited.gridY = (std::max)(0, pos[1]); changed = true; }
	int size[2] = { edited.width, edited.height };
	ToolUi::RowLabel("幅・高さ");
	if (ImGui::InputInt2("##size", size)) { edited.width = std::clamp(size[0], 1, 64); edited.height = std::clamp(size[1], 1, 64); changed = true; }
	ToolUi::ItemHelp("マスの数（1〜64）。");

	//スロット（どこでも／置いたスロットだけ）
	if (ImGui::Checkbox("どのスロットでも触れる", &edited.anySlot)) changed = true;
	ToolUi::ItemHelp("外すと、置いたスロット（レイヤーと奥行き）にいる時だけ流れる。");
	if (!edited.anySlot) {
		ImGui::Text("スロット：%s", SlotLabel(edited.layerID, edited.depthID).c_str());
		//【ステージエディタの道具箱】24px では1行に入らないので、次の行に置く（旧：SameLine）
		if (ImGui::SmallButton("今のスロットにする")) { edited.layerID = nowLayer; edited.depthID = nowDepth; changed = true; }
	}

	//置き直す・消す
	if (ImGui::Button("クリックで置き直す")) m_placing = PlaceKind::Move;
	//【ステージエディタの道具箱】24px では2つが1行に入らないので、次の行に置く（旧：SameLine）
	if (ImGui::Button("この印を消す")) {
		std::vector<StageTalkMarker> result = markers;
		result.erase(result.begin() + m_selected);
		m_selected = -1;
		outRequest = std::move(result);
		return; //【ステージエディタの道具箱】窓を開かなくなったので End() は呼ばない
	}

	//変わったら、直した後の一覧を要求に出す
	if (changed) {
		std::vector<StageTalkMarker> result = markers;
		result[static_cast<std::size_t>(m_selected)] = edited;
		outRequest = std::move(result);
	}
}
