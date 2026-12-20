#include "../../../headerFolder/mainHeader/scene/sceneCharaSelect.h"
#include "../../../headerFolder/mainHeader/StoryFlow.h"               //今のステージの段・選んだ子を渡す
#include "../../../headerFolder/mainHeader/StoryParty.h"              //選べる子
#include "../../../headerFolder/mainHeader/CharaColor.h"              //名前のイメージカラー
#include "../../../headerFolder/mainHeader/TuningParamRegistration.h" //GetCharaKeyName()（キャラ番号 → 名前）
#include "../../../headerFolder/System/ConsoleLogger.h"               //ログはコンソールへ
#include "../../../headerFolder/System/constantFile.h"                //SCREEN_WIDTH・SCREEN_HEIGHT
#include "imgui/imgui.h"                                               //名前・案内の文字
#include <algorithm>

void sceneCharaSelect::Init(void) {
}

void sceneCharaSelect::Uninit(void) {
	//立ち絵の舞台を片付ける（借りたキャラの見た目を戻す）
	m_stage.End();
}

//--------------------------------------------------------------------------------------
// 入ってきた時：選べる子を求め、前に選んだ子（無ければ先頭）を選ぶ
//--------------------------------------------------------------------------------------
void sceneCharaSelect::SceneTrans(void) {
	const StoryFlow::Step* step = StoryFlow::GetCurrentStep();
	m_choices = StoryParty::GetChoices((step != nullptr) ? step->charas : std::vector<std::string>{});
	ConsoleLogger::LogF("[CharaSelect] 選べる子：{}人", m_choices.size());

	//舞台を用意する（背景は会話の既定・立ち絵は空から）
	m_stage.Begin();

	//前に選んだ子がいれば、その子から（同じ章でステージに入り直した時に、選び直す手間を減らす）
	const auto it = std::find(m_choices.begin(), m_choices.end(), StoryFlow::GetChosenChara());
	m_selected = (it != m_choices.end()) ? static_cast<int>(it - m_choices.begin()) : 0;
	PresentSelected();

	//これが最後に必須となる
	RootGameData::gloInt_oldSceneID = RootGameData::gloInt_nowSceneID;
}

//--------------------------------------------------------------------------------------
// 出て行く時：舞台を片付ける（借りたキャラの大きさ・色を戻す。インゲームも同じ charaData を使うため）
//--------------------------------------------------------------------------------------
void sceneCharaSelect::SceneTrans_After(void) {
	m_stage.End();
}

//--------------------------------------------------------------------------------------
// 選ぶ・決める・戻る（固定ステップ用の「押した瞬間」で読む）
//--------------------------------------------------------------------------------------
void sceneCharaSelect::Update(void) {
	//選べる子がいない（ここには来ない決まりだが、念のため）：ステージへ今の子のまま送る
	if (m_choices.empty()) {
		RootGameData::gloInt_nowSceneID = MAIN_GAME;
		return;
	}

	const int count = static_cast<int>(m_choices.size());

	//←→（A/D）で選ぶ（端は反対側へ回る）
	if (RootGameData::input.GetKeyTriggerInFixedStep(VK_LEFT) || RootGameData::input.GetKeyTriggerInFixedStep(VK_A)) {
		Select((m_selected + count - 1) % count);
	}
	if (RootGameData::input.GetKeyTriggerInFixedStep(VK_RIGHT) || RootGameData::input.GetKeyTriggerInFixedStep(VK_D)) {
		Select((m_selected + 1) % count);
	}

	//クリック：ドット絵の上ならその子を選ぶ。選んでいる子をもう一度押したら決める
	bool decide = false;
	if (RootGameData::input.GetMouseTriggerInFixedStep(MOUSE_LEFT)) {
		const Vector2 mouse = RootGameData::input.GetMousePos(); //左上原点の 1600x900
		const float worldX = mouse.x - SCREEN_WIDTH * 0.5f;      //画面の真ん中が原点に直す
		const float worldY = SCREEN_HEIGHT * 0.5f - mouse.y;
		const Vector3 baseSize = charaData[0].GetDefaultSize();
		for (int i = 0; i < count; ++i) {
			const float halfW = baseSize.x * kSelectedScale * 0.5f;
			const bool isInside = std::abs(worldX - SlotX(i)) <= halfW &&
				worldY >= kRowY && worldY <= kRowY + baseSize.y * kSelectedScale;
			if (!isInside) continue;
			if (i == m_selected) decide = true;
			else Select(i);
			break;
		}
	}

	//決める：選んだ子を StoryFlow に渡して、ステージへ
	if (decide || RootGameData::input.GetKeyTriggerInFixedStep(VK_RETURN) || RootGameData::input.GetKeyTriggerInFixedStep(VK_SPACE) ||
		RootGameData::input.GetKeyTriggerInFixedStep(VK_Z)) {
		const int chara = m_choices[static_cast<std::size_t>(m_selected)];
		StoryFlow::SetChosenChara(chara);
		ConsoleLogger::LogF("[CharaSelect] {} に決めました", GetCharaKeyName(static_cast<Character::CharactersID>(chara)));
		RootGameData::gloInt_nowSceneID = MAIN_GAME;
		return;
	}

	//戻る：マップへ（マップに入る時に章をやめる＝フラグも章の始めに戻る）
	//【ESC の固定】Esc はアプリの終了だけに使うので、戻るのは Backspace だけ
	if (RootGameData::input.GetKeyTriggerInFixedStep(VK_BACK)) {
		ConsoleLogger::Log("[CharaSelect] 選ぶのをやめて、マップへ戻ります");
		RootGameData::gloInt_nowSceneID = STORY_MAP;
	}
}

//--------------------------------------------------------------------------------------
// 選んでいる子を変える
//--------------------------------------------------------------------------------------
void sceneCharaSelect::Select(int index) {
	if (index == m_selected) return;
	m_selected = index;
	PresentSelected();
}

//--------------------------------------------------------------------------------------
// 舞台に、選んでいる子を左に1人で出す（話している扱い＝明るく・跳ねる。入れ替わる時は会話と同じ出入りの動き）
//--------------------------------------------------------------------------------------
void sceneCharaSelect::PresentSelected(void) {
	if (m_choices.empty()) return;
	const std::string key = GetCharaKeyName(static_cast<Character::CharactersID>(m_choices[static_cast<std::size_t>(m_selected)]));
	NovelNode node;
	node.speakerUtf8 = key;     //話し手＝明るく
	node.leftUtf8 = { key };    //左はこの子だけ
	node.rightUtf8 = { "-" };   //右は空
	m_stage.Apply(node);
}

//--------------------------------------------------------------------------------------
// 下に並べるドット絵の i 番目の中心X（並び全体を画面の真ん中にそろえる）
//--------------------------------------------------------------------------------------
float sceneCharaSelect::SlotX(int i) const {
	const float count = static_cast<float>(m_choices.size());
	return (static_cast<float>(i) - (count - 1.0f) * 0.5f) * kSlotSpacing;
}

//--------------------------------------------------------------------------------------
// 描画：背景・骨の立ち絵 → ドット絵の並び → 名前・案内
//--------------------------------------------------------------------------------------
void sceneCharaSelect::Draw(void) {
	//背景と立ち絵（TalkStageView が正射影・深度なしにする）
	m_stage.Draw(0.0f);

	//ドット絵の並び（選んでいる子は大きく、ほかは少し暗く）
	const Vector3 baseSize = charaData[0].GetDefaultSize();
	for (int i = 0; i < static_cast<int>(m_choices.size()); ++i) {
		Character& c = charaData[static_cast<std::size_t>(m_choices[static_cast<std::size_t>(i)])];
		const bool isSelected = (i == m_selected);
		const float scale = isSelected ? kSelectedScale : kRowScale;
		c.SetSize(MakeFloat3(baseSize.x * scale, baseSize.y * scale, 0.0f));
		c.SetPos(MakeFloat3(SlotX(i), kRowY + baseSize.y * scale * 0.5f, 0.0f)); //立ち絵の位置は中心基準なので、足元から半分上げる
		c.SetDirection(true);
		const float shade = isSelected ? 1.0f : 0.55f;
		c.SetColor(Vector4{ shade, shade, shade, 1.0f });
		c.Draw();
		c.SetColor(Vector4{ 1.0f, 1.0f, 1.0f, 1.0f }); //色は戻しておく（ほかのシーンも同じ charaData を使う）
		c.SetSize(baseSize);
	}

	DrawLabels();
}

//--------------------------------------------------------------------------------------
// 名前（イメージカラー）・見出し・案内
//--------------------------------------------------------------------------------------
void sceneCharaSelect::DrawLabels(void) const {
	if (!Renderer::IsImGuiInitialized() || m_choices.empty()) return;
	const ImGuiIO& io = ImGui::GetIO();
	const float sx = io.DisplaySize.x / static_cast<float>(SCREEN_WIDTH);
	const float sy = io.DisplaySize.y / static_cast<float>(SCREEN_HEIGHT);
	ImDrawList* dl = ImGui::GetForegroundDrawList();
	ImFont* font = ImGui::GetFont();

	//見出し
	const char* title = "出かける子を選ぶ";
	dl->AddText(font, 34.0f * sy, ImVec2(60.0f * sx, 40.0f * sy), IM_COL32(255, 255, 255, 235), title);

	//選んでいる子の名前（イメージカラー。暗い色は読めるように明るめに寄せる）
	const std::string key = GetCharaKeyName(static_cast<Character::CharactersID>(m_choices[static_cast<std::size_t>(m_selected)]));
	CharaColor::RGB color{ 1.0f, 0.85f, 0.5f };
	CharaColor::Find(key, color);
	const float lum = CharaColor::Luminance(color);
	if (lum < 0.45f) color = CharaColor::Mix(color, CharaColor::RGB{ 1.0f, 1.0f, 1.0f }, (0.45f - lum) / (1.0f - lum));
	const ImU32 nameColor = IM_COL32(static_cast<int>(color.r * 255), static_cast<int>(color.g * 255), static_cast<int>(color.b * 255), 255);
	const float nameSize = 64.0f * sy;
	const ImVec2 namePos(880.0f * sx, 300.0f * sy);
	const ImVec2 nameExt = font->CalcTextSizeA(nameSize, FLT_MAX, 0.0f, key.c_str());
	dl->AddRectFilled(ImVec2(namePos.x - 20.0f * sx, namePos.y - 10.0f * sy), ImVec2(namePos.x + nameExt.x + 20.0f * sx, namePos.y + nameExt.y + 10.0f * sy),
		IM_COL32(10, 12, 20, 170), 10.0f * sy);
	dl->AddRectFilled(ImVec2(namePos.x - 20.0f * sx, namePos.y + nameExt.y + 6.0f * sy), ImVec2(namePos.x + nameExt.x + 20.0f * sx, namePos.y + nameExt.y + 12.0f * sy), nameColor);
	dl->AddText(font, nameSize, namePos, nameColor, key.c_str());

	//何人中の何人目か
	const std::string countText = std::to_string(m_selected + 1) + " / " + std::to_string(m_choices.size());
	dl->AddText(font, 24.0f * sy, ImVec2(namePos.x, namePos.y + nameExt.y + 24.0f * sy), IM_COL32(255, 255, 255, 200), countText.c_str());

	//案内（一番下）
	const char* hint = "←→ / A・D / クリック：選ぶ　　Enter・Space・Z：決める　　Backspace：マップへ戻る";
	const float hintSize = 20.0f * sy;
	const ImVec2 hintExt = font->CalcTextSizeA(hintSize, FLT_MAX, 0.0f, hint);
	const ImVec2 hintPos((io.DisplaySize.x - hintExt.x) * 0.5f, io.DisplaySize.y - hintExt.y - 16.0f * sy);
	dl->AddRectFilled(ImVec2(hintPos.x - 12.0f * sx, hintPos.y - 6.0f * sy), ImVec2(hintPos.x + hintExt.x + 12.0f * sx, hintPos.y + hintExt.y + 6.0f * sy),
		IM_COL32(0, 0, 0, 150), 6.0f * sy);
	dl->AddText(font, hintSize, hintPos, IM_COL32(255, 255, 255, 230), hint);
}
