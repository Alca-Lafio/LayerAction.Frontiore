#include "../../headerFolder/mainHeader/TalkHud.h"
#include "../../headerFolder/System/Renderer.h"     //ImGui が使えるか
#include "../../headerFolder/System/constantFile.h" //SCREEN_HEIGHT（文字の大きさを画面に合わせる）
#include "imgui/imgui.h"                             //履歴の窓・画面の案内
#include <string>

//--------------------------------------------------------------------------------------
// 画面の案内とバックログの窓（sceneItemTalk::DrawTalkOverlay() から移した）
//--------------------------------------------------------------------------------------
void TalkHud::Draw(const TalkController& talk, bool& backlogWasOpen) {
	if (!Renderer::IsImGuiInitialized() || !talk.IsActive()) return;
	const ImGuiIO& io = ImGui::GetIO();
	const float s = io.DisplaySize.y / static_cast<float>(SCREEN_HEIGHT); //画面 900 の高さに対する倍率（文字の大きさをそろえる）
	ImDrawList* dl = ImGui::GetForegroundDrawList();
	ImFont* font = ImGui::GetFont();

	//右上：今の状態（オート・スキップ）と操作の案内
	std::string state;
	if (talk.IsSkipping()) state = "▶▶ スキップ中";
	else if (talk.IsSkipStoppedAtUnread()) state = "未読の台詞で止まりました（Ctrl+Shift で未読も飛ばす）";
	else if (talk.IsAuto()) state = "▶ オート";
	const char* hint = "クリック・Space：送る  A：オート  Ctrl：既読スキップ  L：履歴"; //【クリック操作】クリックで送れることも出す
	const float hintSize = 18.0f * s;
	const ImVec2 hintExtent = font->CalcTextSizeA(hintSize, FLT_MAX, 0.0f, hint);
	dl->AddText(font, hintSize, ImVec2(io.DisplaySize.x - hintExtent.x - 16.0f * s, 10.0f * s), IM_COL32(255, 255, 255, 170), hint);
	if (!state.empty()) {
		const float stateSize = 22.0f * s;
		const ImVec2 stateExtent = font->CalcTextSizeA(stateSize, FLT_MAX, 0.0f, state.c_str());
		const ImVec2 pos(io.DisplaySize.x - stateExtent.x - 16.0f * s, 10.0f * s + hintExtent.y + 4.0f * s);
		dl->AddRectFilled(ImVec2(pos.x - 8.0f * s, pos.y - 2.0f * s), ImVec2(pos.x + stateExtent.x + 8.0f * s, pos.y + stateExtent.y + 2.0f * s), IM_COL32(0, 0, 0, 140), 4.0f * s);
		dl->AddText(font, stateSize, pos, IM_COL32(255, 230, 140, 255), state.c_str());
	}

	//バックログの窓：画面の真ん中に、読んだ台詞を古い順に。開いた時は一番下（新しい所）から
	if (!talk.IsBacklogOpen()) { backlogWasOpen = false; return; }
	ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.47f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
	ImGui::SetNextWindowSize(ImVec2(io.DisplaySize.x * 0.72f, io.DisplaySize.y * 0.78f), ImGuiCond_Always);
	ImGui::SetNextWindowBgAlpha(0.88f);
	const ImGuiWindowFlags flags = ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings;
	if (ImGui::Begin("履歴（L・Backspace で閉じる）###TalkBacklog", nullptr, flags)) {
		ImGui::SetWindowFontScale(1.35f * s);
		for (const TalkController::BacklogEntry& e : talk.GetBacklog()) {
			if (!e.speaker.empty()) ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.55f, 1.0f), "%s", e.speaker.c_str());
			ImGui::PushTextWrapPos(0.0f);
			ImGui::TextUnformatted(e.body.c_str());
			ImGui::PopTextWrapPos();
			ImGui::Spacing();
			ImGui::Separator();
			ImGui::Spacing();
		}
		if (!backlogWasOpen) ImGui::SetScrollHereY(1.0f); //開いた瞬間だけ一番下へ（後はホイールで自由に読める）
		backlogWasOpen = true;
	}
	ImGui::End();
}
