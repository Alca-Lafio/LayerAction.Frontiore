#include "glaze/glaze.hpp" //マップの JSON を読む（★一番先に読む★：後に Windows.h の min/max マクロが入ると glaze が壊れるため）
#include "../../../headerFolder/mainHeader/scene/sceneStoryMap.h"
#include "../../../headerFolder/mainHeader/StoryFlow.h"          //章を始める・クリア済みかを聞く
#include "../../../headerFolder/textUtility/UiSystem.h"          //名前・説明をウィンドウに出す
#include "../../../headerFolder/System/ConsoleLogger.h"          //ログはコンソールへ
#include "../../../headerFolder/System/ToastNotification.h"      //始められなかった時の知らせ
#include "../../../headerFolder/System/constantFile.h"           //SCREEN_WIDTH / SCREEN_HEIGHT
#include "imgui/imgui.h"                                         //【クリック操作】右上の操作の案内
#include <cmath>
#include <fstream>
#include <sstream>

//--------------------------------------------------------------------------------------
// マップの JSON の形（読み込み専用）
//--------------------------------------------------------------------------------------
namespace {
	struct MapNodeJson
	{
		int id = -1;
		std::string name;
		std::string description;
		float x = 0.0f;
		float y = 0.0f;
		std::vector<int> needs;
		std::string chapter;
		std::string comment; //メモ（読むだけ）
		std::vector<std::string> joins; //【キャラ選択】このノードをクリアすると合流する子（読むのは StoryParty。ここでは読み飛ばすだけ）
	};

	struct MapJson
	{
		std::string background;
		std::vector<MapNodeJson> nodes;
		std::string comment; //メモ（読むだけ）
		std::vector<std::string> startParty; //【キャラ選択】最初から居る子（読むのは StoryParty。ここでは読み飛ばすだけ）
	};

	//マップの JSON の場所
	constexpr const char* kMapPath = "asset/bin/scenario/story/Map.json";
}

template <>
struct glz::meta<MapNodeJson>
{
	using T = MapNodeJson;
	static constexpr auto value = object(
		"id", &T::id, "name", &T::name, "description", &T::description,
		"x", &T::x, "y", &T::y, "requires", &T::needs, "chapter", &T::chapter, "comment", &T::comment, "joins", &T::joins);
};

template <>
struct glz::meta<MapJson>
{
	using T = MapJson;
	static constexpr auto value = object("background", &T::background, "nodes", &T::nodes, "comment", &T::comment, "startParty", &T::startParty);
};

//--------------------------------------------------------------------------------------
// 初期化・終了（画像は入ってきた時に読み、出る時に手放す）
//--------------------------------------------------------------------------------------
void sceneStoryMap::Init(void) {
	//【St6】ストーリーのセーブを読む（シーンの Init は起動時に1回だけ。無ければ最初から）
	StoryFlow::LoadProgress();
}

void sceneStoryMap::Uninit(void) {
	SceneTrans_After();
}

//--------------------------------------------------------------------------------------
// 入ってきた時
//--------------------------------------------------------------------------------------
void sceneStoryMap::SceneTrans(void) {

	//章を終えて戻ってきた印を下ろす（ここに着いたので役目は終わり）
	StoryFlow::Abort();

	//マップを読む（失敗してもシーンは開く。ノードが無いだけ）
	if (!LoadMap()) {
		ToastNotification::ShowFailure("ストーリーのマップを読み込めませんでした");
	}

	//線とノードに使う白い板
	if (SUCCEEDED(m_panel.Init("asset/image/ui/panel.png"))) {
		m_panelLoaded = true;
	}

	//最初に選ぶノード：最後にクリアしたノード → 無ければ、解放済みで未クリアの最初のノード → 無ければ先頭
	m_selected = -1;
	const int lastCleared = FindNodeIndex(StoryFlow::GetLastClearedMapNode());
	if (lastCleared >= 0) {
		m_selected = lastCleared;
	}
	else {
		for (int i = 0; i < static_cast<int>(m_nodes.size()); ++i) {
			if (IsUnlocked(m_nodes[i]) && !StoryFlow::IsMapNodeCleared(m_nodes[i].id)) { m_selected = i; break; }
		}
		if (m_selected < 0 && !m_nodes.empty()) m_selected = 0;
	}

	//カーソルは選んだノードの上から始める（寄っていく動きは、移った時だけ）
	if (m_selected >= 0) {
		m_cursorX = m_nodes[m_selected].x;
		m_cursorY = m_nodes[m_selected].y;
	}
	m_frameCount = 0;

	//カメラはマップでは使わない（タイトルと同じく原点）
	RootGameData::camera.Reset();

	//選んでいるノードの名前・説明を出す
	ShowSelectedInfo();

	//これが最後に必須となる
	RootGameData::gloInt_oldSceneID = RootGameData::gloInt_nowSceneID;
}

//--------------------------------------------------------------------------------------
// 出て行く時
//--------------------------------------------------------------------------------------
void sceneStoryMap::SceneTrans_After(void) {

	//ウィンドウを閉じる（g_UiSystem はグローバルなので、閉じないと次のシーンに残る）
	g_UiSystem.CloseDialogue();
	g_UiSystem.ClearDialogueFinished();

	//カーソルに借りたキャラの見た目を戻す
	//★ゲーム終了時は、シーンの Uninit() より先に RootGameData::Uninit() が charaData を空にしている★
	//（Game::Uninit() の順番）。空の配列を [] で読むと範囲外になるので、まだある時だけ戻す
	if (static_cast<std::size_t>(kCursorChara) < RootGameData::charaData.size()) {
		Character& c = RootGameData::charaData[kCursorChara];
		c.SetSize(c.GetDefaultSize());
		c.SetColor(Vector4{ 1.0f, 1.0f, 1.0f, 1.0f });
	}

	//画像を手放す（メモリ完全リセットの方針）
	if (m_backgroundLoaded) { m_background.Uninit(); m_backgroundLoaded = false; }
	if (m_panelLoaded) { m_panel.Uninit(); m_panelLoaded = false; }
	m_nodes.clear();
	m_selected = -1;
}

//--------------------------------------------------------------------------------------
// 更新（固定ステップ）
//--------------------------------------------------------------------------------------
void sceneStoryMap::Update(void) {

	++m_frameCount;

	//ノードが無ければ何もできない（T でタイトルへは sceneManager が共通で扱う）
	if (m_selected < 0) return;

	//ImGui の入力欄に文字を打っている間は読まない
	const bool blocked = RootGameData::input.IsGameInputBlockedByUI(UIInputDevice::Keyboard);

	if (!blocked) {
		//矢印キー：その向きにある隣のノードへ（上が＋）
		if (RootGameData::input.GetKeyTriggerInFixedStep(VK_LEFT))  MoveSelection(-1.0f, 0.0f);
		if (RootGameData::input.GetKeyTriggerInFixedStep(VK_RIGHT)) MoveSelection(1.0f, 0.0f);
		if (RootGameData::input.GetKeyTriggerInFixedStep(VK_UP))    MoveSelection(0.0f, 1.0f);
		if (RootGameData::input.GetKeyTriggerInFixedStep(VK_DOWN))  MoveSelection(0.0f, -1.0f);

#ifdef _DEBUG
		//【St6】Ctrl＋Delete：ストーリーの進みを消して最初からにする（開発用。セーブも書き直す）
		if (RootGameData::input.GetKeyPress(VK_CONTROL) && RootGameData::input.GetKeyTriggerInFixedStep(VK_DELETE)) {
			StoryFlow::ResetProgress();
			m_selected = 0;
			for (std::size_t i = 0; i < m_nodes.size(); ++i) {
				if (IsUnlocked(m_nodes[i])) { m_selected = static_cast<int>(i); break; }
			}
			ShowSelectedInfo(); //説明の窓も、選び直したノード（「クリア済み」が外れた形）に出し直す
			ToastNotification::ShowSuccess("ストーリーの進みを消しました（最初から）");
		}
#endif

		//Enter／Space：選んでいるノードの章を始める
		if (RootGameData::input.GetKeyTriggerInFixedStep(VK_RETURN) || RootGameData::input.GetKeyTriggerInFixedStep(VK_SPACE)) {
			StartSelectedNode();
		}
	}

	//【クリック操作】ノードをクリック：まだ選んでいなければ選ぶ／選んでいるノードなら、その章を始める
	//（ImGui の窓の上のクリックは読まない。未解放のノード・ノードの外は何もしない）
	if (!RootGameData::input.IsGameInputBlockedByUI(UIInputDevice::Mouse) && RootGameData::input.GetMouseTriggerInFixedStep(MOUSE_LEFT)) {
		//マウスの位置（左上原点の 1600x900）を、マップの座標（画面の真ん中が原点・上が＋）に直す
		const Vector2 mouse = RootGameData::input.GetMousePos();
		const float mapX = mouse.x - SCREEN_WIDTH * 0.5f;
		const float mapY = SCREEN_HEIGHT * 0.5f - mouse.y;

		//その下のノード（解放済みだけ）
		const int hit = HitTestNode(mapX, mapY);
		if (hit >= 0 && IsUnlocked(m_nodes[hit])) {
			if (hit == m_selected) {
				//選んでいるノード：始める（Enter と同じ）
				StartSelectedNode();
			}
			else {
				//別のノード：選び直す（カーソルはそこへ歩いていく。線でつながっていなくても直接選べる）
				m_selected = hit;
				ShowSelectedInfo();
			}
		}
	}

	//カーソルを選んだノードへ少しずつ寄せる（線に沿って歩いていくように見せる）
	const MapNode& target = m_nodes[m_selected];
	m_cursorX += (target.x - m_cursorX) * 0.18f;
	m_cursorY += (target.y - m_cursorY) * 0.18f;
}

//--------------------------------------------------------------------------------------
// 描画
//--------------------------------------------------------------------------------------
void sceneStoryMap::Draw(void) {

	//2D の正射影・深度なし（他のシーンと同じ作法）
	Renderer::SetProjectionMode(Projection_Ortho2D);
	Renderer::SetDepthMode(DepthMode_None);

	//背景
	if (m_backgroundLoaded) m_background.Draw();

	//線とノードは白い板で描く（読めなければ描かない）
	if (m_panelLoaded) {
		//線：各ノードと、その needs のノードを結ぶ（どちらかが未解放なら暗く）
		for (const MapNode& n : m_nodes) {
			for (int reqId : n.needs) {
				const int r = FindNodeIndex(reqId);
				if (r < 0) continue;
				const bool open = IsUnlocked(n);
				const float c = open ? 1.0f : 0.35f;
				DrawLine(m_nodes[r].x, m_nodes[r].y, n.x, n.y, c, c * 0.92f, c * 0.75f, 0.9f);
			}
		}

		//ノード：ひし形（45度回した四角）。未解放＝灰、解放＝金、クリア済み＝水色。選んでいるものは大きく、ゆっくり脈打つ
		for (int i = 0; i < static_cast<int>(m_nodes.size()); ++i) {
			const MapNode& n = m_nodes[i];
			float r = 0.4f, g = 0.4f, b = 0.4f;                    //未解放
			if (StoryFlow::IsMapNodeCleared(n.id)) { r = 0.45f; g = 0.85f; b = 1.0f; } //クリア済み
			else if (IsUnlocked(n)) { r = 1.0f; g = 0.82f; b = 0.3f; }                 //解放済み

			float size = kNodeSize;
			if (i == m_selected) {
				size *= 1.25f + 0.08f * std::sin(m_frameCount * 0.1f);
			}

			//縁取り（黒い一回り大きい板）→ 中身
			m_panel.SetAngle(45.0f);
			m_panel.SetPos(MakeFloat3(n.x, n.y, 0.0f));
			m_panel.SetSize(MakeFloat3(size + 8.0f, size + 8.0f, 0.0f));
			m_panel.SetColor(Vector4{ 0.05f, 0.05f, 0.08f, 1.0f });
			m_panel.Draw();
			m_panel.SetSize(MakeFloat3(size, size, 0.0f));
			m_panel.SetColor(Vector4{ r, g, b, 1.0f });
			m_panel.Draw();
		}
		m_panel.SetAngle(0.0f);
	}

	//カーソル：一章の主人公が、選んだノードの上に立つ（右向き）
	if (m_selected >= 0) {
		Character& c = RootGameData::charaData[kCursorChara];
		const Vector3 size = c.GetDefaultSize() * kCursorScale;
		c.SetSize(size);
		c.SetPos(MakeFloat3(m_cursorX, m_cursorY + size.y * 0.5f + 10.0f, 0.0f));
		c.SetDirection(true);
		c.SetColor(Vector4{ 1.0f, 1.0f, 1.0f, 1.0f });
		c.Draw();
	}

	//【クリック操作】操作の案内
	DrawHint();
}

//--------------------------------------------------------------------------------------
// マップの JSON を読む
//--------------------------------------------------------------------------------------
bool sceneStoryMap::LoadMap(void) {

	m_nodes.clear();

	//ファイルを丸ごと読む
	std::ifstream file(kMapPath);
	if (!file) {
		ConsoleLogger::LogF("[StoryMap] map file not found: {}", kMapPath);
		return false;
	}
	std::stringstream ss;
	ss << file.rdbuf();
	const std::string json = ss.str();

	//JSON を読む
	MapJson map{};
	if (const auto err = glz::read_json(map, json)) {
		ConsoleLogger::LogF("[StoryMap] map json error:\n{}", glz::format_error(err, json));
		return false;
	}

	//ノードに直す（ID の重なりはログを出して後の方を捨てる）
	for (const MapNodeJson& src : map.nodes) {
		if (FindNodeIndex(src.id) >= 0) {
			ConsoleLogger::LogF("[StoryMap] duplicate node id: {} (ignored)", src.id);
			continue;
		}
		MapNode n{};
		n.id = src.id;
		n.name = src.name;
		n.description = src.description;
		n.x = src.x;
		n.y = src.y;
		n.needs = src.needs;
		n.chapter = src.chapter;
		m_nodes.push_back(std::move(n));
	}

	//needs に無い ID が書かれていたらログ（線は引かない。解放の条件からも外す）
	for (MapNode& n : m_nodes) {
		std::vector<int> valid;
		for (int reqId : n.needs) {
			if (FindNodeIndex(reqId) >= 0) valid.push_back(reqId);
			else ConsoleLogger::LogF("[StoryMap] node {} needs missing node {} (ignored)", n.id, reqId);
		}
		n.needs = std::move(valid);
	}

	//背景（無くても続ける）
	if (!map.background.empty()) {
		const std::string path = "asset/image/background/" + map.background;
		if (SUCCEEDED(m_background.Init(path))) {
			m_background.SetPos(MakeFloat3(0.0f, 0.0f, 0.0f));
			m_background.SetSize(MakeFloat3(SCREEN_WIDTH, SCREEN_HEIGHT, 0.0f));
			m_backgroundLoaded = true;
		}
		else {
			ConsoleLogger::LogF("[StoryMap] background load failed: {}", path);
		}
	}

	ConsoleLogger::LogF("[StoryMap] loaded: {} nodes", m_nodes.size());
	return true;
}

//--------------------------------------------------------------------------------------
// 小さな道具
//--------------------------------------------------------------------------------------
int sceneStoryMap::FindNodeIndex(int id) const {
	for (int i = 0; i < static_cast<int>(m_nodes.size()); ++i) {
		if (m_nodes[i].id == id) return i;
	}
	return -1;
}

bool sceneStoryMap::IsUnlocked(const MapNode& node) const {
	//先にクリアしておく必要があるノードが、全部クリア済みなら解放
	for (int reqId : node.needs) {
		if (!StoryFlow::IsMapNodeCleared(reqId)) return false;
	}
	return true;
}

std::vector<int> sceneStoryMap::GetNeighbors(int index) const {
	std::vector<int> result;
	const MapNode& self = m_nodes[index];

	//自分の needs（手前のノード）
	for (int reqId : self.needs) {
		const int r = FindNodeIndex(reqId);
		if (r >= 0) result.push_back(r);
	}
	//自分を needs に持つノード（先のノード）
	for (int i = 0; i < static_cast<int>(m_nodes.size()); ++i) {
		for (int reqId : m_nodes[i].needs) {
			if (reqId == self.id) { result.push_back(i); break; }
		}
	}
	return result;
}

//--------------------------------------------------------------------------------------
//【クリック操作】選んでいるノードの章を始める（Enter と、もう一度クリックの共通の入口）
//--------------------------------------------------------------------------------------
void sceneStoryMap::StartSelectedNode(void) {
	if (m_selected < 0) return;
	const MapNode& node = m_nodes[m_selected];
	if (IsUnlocked(node) && StoryFlow::Start(node.chapter, node.id)) {
		RootGameData::gloInt_nowSceneID = StoryFlow::GetSceneToGo(); //最初の段のシーンへ
	}
	else {
		ToastNotification::ShowFailure("このノードは始められません");
	}
}

//--------------------------------------------------------------------------------------
//【クリック操作】点がどのノードの上か
//--------------------------------------------------------------------------------------
int sceneStoryMap::HitTestNode(float mapX, float mapY) const {
	//ひし形（45度回した正方形）の、中心から角までの長さ。縁取り（＋8）まで含めた大きさで当てる
	//★選んでいるノードは描く時に大きくなるので、当たりもその分広げる（脈打つ分は入れない）★
	for (int i = 0; i < static_cast<int>(m_nodes.size()); ++i) {
		const float size = kNodeSize * ((i == m_selected) ? 1.25f : 1.0f) + 8.0f;
		const float halfDiagonal = size * 0.70710678f; //一辺 × √2 ÷ 2

		//ひし形の中：横のずれと縦のずれの和が、中心から角までの長さ以下
		const float dx = std::fabs(mapX - m_nodes[i].x);
		const float dy = std::fabs(mapY - m_nodes[i].y);
		if (dx + dy <= halfDiagonal) return i;
	}
	return -1;
}

//--------------------------------------------------------------------------------------
//【クリック操作】右上に操作の案内（会話の案内と同じ位置・大きさ）
//--------------------------------------------------------------------------------------
void sceneStoryMap::DrawHint(void) const {
	if (!Renderer::IsImGuiInitialized() || m_selected < 0) return;
	const ImGuiIO& io = ImGui::GetIO();
	const float s = io.DisplaySize.y / static_cast<float>(SCREEN_HEIGHT); //画面 900 の高さに対する倍率
	ImDrawList* dl = ImGui::GetForegroundDrawList();
	ImFont* font = ImGui::GetFont();

	//文字と、読みやすくする暗い下地
	const char* hint = "←→↑↓・クリック：選ぶ　　Enter・Space・もう一度クリック：始める";
	const float size = 18.0f * s;
	const ImVec2 ext = font->CalcTextSizeA(size, FLT_MAX, 0.0f, hint);
	const ImVec2 pos(io.DisplaySize.x - ext.x - 16.0f * s, 10.0f * s);
	dl->AddRectFilled(ImVec2(pos.x - 8.0f * s, pos.y - 3.0f * s), ImVec2(pos.x + ext.x + 8.0f * s, pos.y + ext.y + 3.0f * s), IM_COL32(0, 0, 0, 140), 4.0f * s);
	dl->AddText(font, size, pos, IM_COL32(255, 255, 255, 220), hint);
}

//--------------------------------------------------------------------------------------
// 選択を移す：押した向きに一番近い、解放済みの隣のノードへ
//--------------------------------------------------------------------------------------
void sceneStoryMap::MoveSelection(float dx, float dy) {
	const MapNode& from = m_nodes[m_selected];

	int best = -1;
	float bestScore = 0.3f; //押した向きから大きく外れた（約70度より外）ノードには行かない
	for (int i : GetNeighbors(m_selected)) {
		if (!IsUnlocked(m_nodes[i])) continue;

		//隣のノードへの向き（長さ1にする）
		float vx = m_nodes[i].x - from.x;
		float vy = m_nodes[i].y - from.y;
		const float len = std::sqrt(vx * vx + vy * vy);
		if (len <= 0.0f) continue;
		vx /= len; vy /= len;

		//押した向きとの近さ（内積。1＝同じ向き）
		const float score = vx * dx + vy * dy;
		if (score > bestScore) { bestScore = score; best = i; }
	}

	//見つかったら移って、ウィンドウの中身も替える
	if (best >= 0) {
		m_selected = best;
		ShowSelectedInfo();
	}
}

//--------------------------------------------------------------------------------------
// 選んでいるノードの名前・説明を出す
//--------------------------------------------------------------------------------------
void sceneStoryMap::ShowSelectedInfo(void) {
	if (m_selected < 0) {
		g_UiSystem.CloseDialogue();
		return;
	}
	const MapNode& n = m_nodes[m_selected];
	std::string body = n.description;
	if (StoryFlow::IsMapNodeCleared(n.id)) body = "【クリア済み】" + body;
	g_UiSystem.SetDialogueSpeaker(n.name);
	g_UiSystem.SetDialogueBody(body);
}

//--------------------------------------------------------------------------------------
// 線を1本描く
//--------------------------------------------------------------------------------------
void sceneStoryMap::DrawLine(float x0, float y0, float x1, float y1, float r, float g, float b, float a) {
	const float dx = x1 - x0;
	const float dy = y1 - y0;
	const float len = std::sqrt(dx * dx + dy * dy);
	if (len <= 0.0f) return;

	//2点の真ん中に、長さ len・太さ kLineWidth の板を、2点を結ぶ向きに回して置く（角度は度）
	m_panel.SetPos(MakeFloat3((x0 + x1) * 0.5f, (y0 + y1) * 0.5f, 0.0f));
	m_panel.SetSize(MakeFloat3(len, kLineWidth, 0.0f));
	m_panel.SetAngle(std::atan2(dy, dx) * 180.0f / 3.14159265f);
	m_panel.SetColor(Vector4{ r, g, b, a });
	m_panel.Draw();
}
