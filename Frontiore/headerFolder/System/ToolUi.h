#pragma once
#include <span>          //std::span（タブの一覧を、コピーせずに渡す）
#include "imgui/imgui.h" //ImGui::PushFont / PopFont

//【ツールの共通の土台】ツールの画面の共通の部品
//・決まり U1〜U8 は 実装資料置き場/ツールの共通の土台/実装仕様書 の2章
//・文字の大きさは窓ごとに切り替える（ImGui 全体の大きさは変えない＝まだ直していない窓は今のまま）
namespace ToolUi
{
	//文字の大きさを切り替える係
	//作った時に文字の大きさを切り替え、範囲を抜けて消える時に自動で元に戻す（戻し忘れが起きない）
	//★窓を開く前（ImGui::Begin() より前）に作る★（後に作ると、題名とタブの文字が元の大きさのまま）
	//使い方：ToolUi::FontScope font(UI_FONT_SIZE_NORMAL);（名前を付けて作る）
	class FontScope
	{
	public:
		//作った時：今のフォントのまま、大きさだけ size にする
		[[nodiscard]] explicit FontScope(float size) { ImGui::PushFont(nullptr, size); }

		//消える時：元の大きさに戻す
		~FontScope() { ImGui::PopFont(); }

		//コピーは禁止（コピーできると、1回の Push に Pop が2回呼ばれて ImGui が止まる）
		FontScope(const FontScope&) = delete;
		FontScope& operator=(const FontScope&) = delete;
	};

	//今の文字の大きさ × n（文字 n 個分の幅。幅をピクセルの数字で直接書かないために使う：U7）
	float Em(float n);

	//直前の物の右に「(?)」を出し、乗せると説明を出す（U3・U4）
	void HelpMarker(const char* text);

	//直前の操作（スライダー・ボタンなど）に乗せた時に説明を出す（U3）
	void ItemHelp(const char* text);

	//「ここでできること」を1行出す。howTo があれば、その行に「(?)」を付ける（U5）
	void TabLead(const char* what, const char* howTo = nullptr);

	//【ステージエディタの道具箱】「左に名前・右に入力欄」の行を始める（T3）
	//名前を出し、窓の左端から文字 labelEm 個分の所へ進め、次の1つの入力欄を右端（「(?)」1つ分の手前）まで伸ばす
	//使い方：ToolUi::RowLabel("ダメージ"); ImGui::InputInt("##contactDamage", &v);（入力欄のラベルは ## で隠す）
	void RowLabel(const char* label, float labelEm = 7.0f);

	//タブ1つ分
	struct ToolTab
	{
		const char* name = "";    //タブの名前
		void (*draw)() = nullptr; //タブの中身を描く関数（引数なし・戻り値なし）
	};

	//24px の窓を開き、タブを並べて、選ばれたタブの中身を描く（U1・U6・U8）
	//どのタブを出すかは呼ぶ側が決める（新しい調整は、タブの一覧に1行足すだけ）
	//title：窓の題名（「題名###ID」の形にすると、題名を変えても同じ窓として扱われる）
	void DrawTabWindow(const char* title, std::span<const ToolTab> tabs);
}
