#include "../../headerFolder/System/ToolUi.h"
#include "../../headerFolder/System/Renderer.h"     //Renderer::IsImGuiInitialized
#include "../../headerFolder/System/constantFile.h" //UI_FONT_SIZE_NORMAL

namespace ToolUi
{
	//--------------------------------------------------------------------------------------
	//文字 n 個分の幅
	//--------------------------------------------------------------------------------------
	float Em(float n)
	{
		//GetFontSize() は今の文字の大きさ（FontScope で切り替えた後の値）
		return n * ImGui::GetFontSize();
	}

	//--------------------------------------------------------------------------------------
	//直前の操作に乗せた時の説明
	//--------------------------------------------------------------------------------------
	void ItemHelp(const char* text)
	{
		//直前の物に乗っている時だけ true（吹き出しを開く）
		if (ImGui::BeginItemTooltip()) {
			//文字 25 個分で折り返す（長い説明が横に伸びきらないように）
			ImGui::PushTextWrapPos(Em(25.0f));
			ImGui::TextUnformatted(text);
			ImGui::PopTextWrapPos();
			ImGui::EndTooltip();
		}
	}

	//--------------------------------------------------------------------------------------
	//「(?)」と説明
	//--------------------------------------------------------------------------------------
	void HelpMarker(const char* text)
	{
		//直前の物と同じ行の右に「(?)」を薄い色で出す
		ImGui::SameLine();
		ImGui::TextDisabled("(?)");
		//「(?)」に乗せた時に説明を出す
		ItemHelp(text);
	}

	//--------------------------------------------------------------------------------------
	//ここでできること（1行）
	//--------------------------------------------------------------------------------------
	void TabLead(const char* what, const char* howTo)
	{
		ImGui::TextUnformatted(what);
		//手順・くわしい説明があれば「(?)」に入れる
		if (howTo != nullptr) {
			HelpMarker(howTo);
		}
		//ここでできることと、操作の間に線を引く
		ImGui::Separator();
	}

	//--------------------------------------------------------------------------------------
	//【ステージエディタの道具箱】左に名前・右に入力欄
	//--------------------------------------------------------------------------------------
	void RowLabel(const char* label, float labelEm)
	{
		//文字の高さを、横に並ぶ入力欄（枠付き）の高さにそろえる
		ImGui::AlignTextToFramePadding();
		ImGui::TextUnformatted(label);
		//窓の左端から文字 labelEm 個分の所へ進める（名前の長さが違っても、入力欄の左がそろう）
		ImGui::SameLine(Em(labelEm));
		//次の1つの入力欄を、右端から「(?)」1つ分だけ空けて伸ばす（マイナスは「右端からの距離」の意味）
		ImGui::SetNextItemWidth(-Em(1.5f));
	}

	//--------------------------------------------------------------------------------------
	//タブ付きの窓
	//--------------------------------------------------------------------------------------
	void DrawTabWindow(const char* title, std::span<const ToolTab> tabs)
	{
		//ImGui が使えない時・タブが無い時は何もしない
		if (!Renderer::IsImGuiInitialized() || tabs.empty()) {
			return;
		}

		//★窓を開く前に文字の大きさを切り替える★（この関数を抜ける時に自動で元に戻る）
		FontScope font(UI_FONT_SIZE_NORMAL);

		//窓の幅は文字 20 個分
		const float width = Em(20.0f);

		//最初の起動時だけ：画面の右上（右の端から 10px・上から 40px）に、たたんだ状態で出す
		const ImGuiIO& io = ImGui::GetIO();
		ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x - width - 10.0f, 40.0f), ImGuiCond_FirstUseEver);
		ImGui::SetNextWindowSize(ImVec2(width, 0.0f), ImGuiCond_FirstUseEver); //高さ 0＝中身に合わせる
		ImGui::SetNextWindowCollapsed(true, ImGuiCond_FirstUseEver);

		//たたんでいる時は false が返る（その時も End() は呼ぶ決まり）
		if (!ImGui::Begin(title)) {
			ImGui::End();
			return;
		}

		//タブを並べる（BeginTabBar は true の時だけ EndTabBar を呼ぶ）
		if (ImGui::BeginTabBar("##ToolTabs")) {
			for (const ToolTab& tab : tabs) {
				//選ばれているタブだけ true（その時だけ中身を描き、EndTabItem を呼ぶ）
				if (tab.draw != nullptr && ImGui::BeginTabItem(tab.name)) {
					//スライダーなどの幅を文字 10 個分にそろえる
					ImGui::PushItemWidth(Em(10.0f));
					tab.draw();
					ImGui::PopItemWidth();
					ImGui::EndTabItem();
				}
			}
			ImGui::EndTabBar();
		}

		ImGui::End();
		//ここで font が消えて、文字の大きさが元に戻る
	}
}
