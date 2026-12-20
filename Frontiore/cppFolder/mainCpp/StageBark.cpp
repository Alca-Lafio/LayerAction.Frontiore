#include "../../headerFolder/mainHeader/StageBark.h"
#include "../../headerFolder/mainHeader/RootGameData.h"                   //RootGameData::camera（吹き出しの位置を画面に写す）
#include "../../headerFolder/textUtility/Scenario/ScenarioCompiler.h"     //JSON → .beve（Debugのみ）
#include "../../headerFolder/textUtility/Scenario/ScenarioBinaryLoader.h" //.beve → ノード
#include "../../headerFolder/System/ConsoleLogger.h"                      //ログはコンソールへ
#include "../../headerFolder/System/Renderer.h"                           //透視投影の行列
#include "../../headerFolder/System/constantFile.h"                       //SCREEN_WIDTH・SCREEN_HEIGHT・GRID_CELL_SIZE
#include "../../headerFolder/mainHeader/CharaColor.h"                     //話し手のイメージカラー
#include "imgui/imgui.h"                                                  //一番手前の絵に描く
#include <filesystem>
#include <algorithm> //std::clamp・std::min

namespace {
	//シナリオの置き場所（会話の決まりと同じ。元は json/<名前>.json、実行用は <名前>.beve）
	std::filesystem::path BevePath(const std::string& name) { return "asset/bin/scenario/" + name + ".beve"; }
	std::filesystem::path JsonPath(const std::string& name) { return "asset/bin/scenario/json/" + name + ".json"; }

	//UTF-8 の文字数（続きのバイト 10xxxxxx は数えない）
	int CountUtf8Chars(const std::string& text) {
		int count = 0;
		for (unsigned char c : text) {
			if ((c & 0xC0) != 0x80) ++count;
		}
		return count;
	}

	//話し手が「立ち絵を出さない」印か（"-"・空＝ナレーション）
	bool IsNarration(const std::string& speaker) { return speaker.empty() || speaker == "-"; }

	//出る・消える時の濃さ（0〜1）
	float CalcAlpha(float age, float life, float fade) {
		const float in = std::clamp(age / fade, 0.0f, 1.0f);           //出始め
		const float out = std::clamp((life - age) / fade, 0.0f, 1.0f); //消え際
		return (std::min)(in, out);
	}

	//色（0〜1）を ImGui の色にする（a：濃さ 0〜1）
	ImU32 ToImColor(const CharaColor::RGB& c, float a) {
		return IM_COL32(static_cast<int>(c.r * 255.0f), static_cast<int>(c.g * 255.0f), static_cast<int>(c.b * 255.0f), static_cast<int>(a * 255.0f));
	}

	//話し手の色（表に無い子・ナレーションは今までの金色）
	CharaColor::RGB SpeakerColor(const std::string& speaker) {
		CharaColor::RGB color{ 1.0f, 0.80f, 0.43f };
		CharaColor::Find(speaker, color);
		return color;
	}

	//濃い下地の上で読める明るさまで、白へ寄せる（暗い子＝NOIR・BRUNO・AZUR など）
	//minLum：この明るさより暗ければ、足りない分だけ白を混ぜる
	CharaColor::RGB LiftForDark(const CharaColor::RGB& c, float minLum) {
		const float lum = CharaColor::Luminance(c);
		if (lum >= minLum) return c;
		const CharaColor::RGB white{ 1.0f, 1.0f, 1.0f };
		return CharaColor::Mix(c, white, (minLum - lum) / (1.0f - lum + 0.0001f));
	}

	//白い吹き出しの上で見える暗さまで、黒へ寄せる（明るい子＝BLANCHE・CHAIR・JAUNE など）
	CharaColor::RGB DropForLight(const CharaColor::RGB& c, float maxLum) {
		const float lum = CharaColor::Luminance(c);
		if (lum <= maxLum) return c;
		const CharaColor::RGB black{ 0.0f, 0.0f, 0.0f };
		return CharaColor::Mix(c, black, (lum - maxLum) / (lum + 0.0001f));
	}
}

//--------------------------------------------------------------------------------------
// ステージに入った時：全部初めに戻す（台詞は入るたびに読み直す＝Debug で JSON を直して入り直すと反映される）
//--------------------------------------------------------------------------------------
void StageBarkSystem::Reset(void) {
	m_loaded.clear();
	m_exists.clear();
	m_reportedMissing.clear();
	m_queue.clear();
	m_queueIndex = 0;
	m_shown.clear();
	m_playerKey.clear();
	m_started = false;
	m_startDelay = 0.0f;
	m_wasOugiActive = false;
	m_wasCleared = false;
	m_pinchArmed = true;
	m_lastPlayerKey.clear();
	m_stageTalkRequest.clear();
	m_playedStageTalks.clear();
	m_markerFired.clear();
	m_markerInside.clear();

	//イメージカラーの表も読み直す（JSON を直して入り直すと反映される）
	CharaColor::Reload();

#ifdef _DEBUG
	//Debug は、入るたびに Bark_*.json・StageTalk_*.json を全部 .beve へ書き出しておく
	//（Release は .beve しか読まないので、Debug でまだ一度も出ていない台詞も Release で出るように）
	std::error_code ec;
	for (const auto& entry : std::filesystem::directory_iterator("asset/bin/scenario/json", ec)) {
		const std::filesystem::path& path = entry.path();
		const std::string stem = path.stem().string();
		const bool isStageFile = stem.starts_with("Bark_") || stem.starts_with("StageTalk_"); //C++20：starts_with で「先頭が～か」
		if (path.extension() != ".json" || !isStageFile) continue;
		if (!CompileScenarioFile(path, BevePath(stem), 1)) {
			ConsoleLogger::LogF("[Bark] compile failed: {}", path.string());
		}
	}
#endif
}

//--------------------------------------------------------------------------------------
// 固定ステップの更新：出来事の変わり目を見つけて台詞を流し、表示中の台詞の時間を進める
//--------------------------------------------------------------------------------------
void StageBarkSystem::Update(float dt, const StageBarkView& view) {
	//吹き出しの位置・吹き出しにするかの判定に使う値を覚える
	m_playerKey = view.playerKey;
	m_playerCellX = view.playerCellX;
	m_playerCellY = view.playerCellY;
	m_playerDrawZ = view.playerDrawZ;

	//【掛け合い③】会話の印（置いた場所の会話。出来事より先に見る＝止めて会話の頼みが出来事の頼みに上書きされないように）
	CheckTalkMarkers(view);
	if (!m_stageTalkRequest.empty()) return; //止めて会話が始まるので、このステップの出来事は見ない

	//----- 出来事の見張り（大事な物から。打ち切って出す物＝必殺技・クリア） -----
	//クリア（立ち上がりの1回だけ）
	if (view.isCleared && !m_wasCleared) {
		Fire("Clear", view.playerKey, true);
	}
	//必殺技（演出の印の立ち上がり＝出した瞬間）
	else if (view.isOugiActive && !m_wasOugiActive) {
		Fire("Ougi", view.playerKey, true);
	}
	//子の交代（初めの1回は交代ではない）
	else if (!m_lastPlayerKey.empty() && view.playerKey != m_lastPlayerKey) {
		Fire("Switch", view.playerKey, false);
	}
	//ピンチ（一度出したら、HP が戻るまで出さない。HP 0 は倒れた所なので出さない）
	else if (m_pinchArmed && view.hpRatio > 0.0f && view.hpRatio <= kPinchRatio) {
		m_pinchArmed = false;
		Fire("Pinch", view.playerKey, false);
	}
	m_wasCleared = view.isCleared;
	m_wasOugiActive = view.isOugiActive;
	m_lastPlayerKey = view.playerKey;
	if (view.hpRatio > kPinchRearmRatio) m_pinchArmed = true;

	//ステージ開始（入ってから少し待つ。ほかの出来事で流れていたら出さない）
	if (!m_started) {
		m_startDelay += dt;
		if (m_startDelay >= kStartDelaySeconds) {
			m_started = true;
			Fire("Start", view.playerKey, false);
		}
	}

	//----- 表示中の台詞の時間を進める -----
	for (ShownLine& line : m_shown) line.age += dt;

	//一番新しい台詞を読み終わったら、並びの次を出す（掛け合いは1つずつ順に）
	const bool latestRead = m_shown.empty() || m_shown.back().age >= m_shown.back().readTime;
	if (latestRead && m_queueIndex < m_queue.size()) {
		ShowNextLine();
	}

	//消える時間を過ぎた台詞を片付ける
	std::erase_if(m_shown, [](const ShownLine& line) { return line.age >= line.life; });
}

//--------------------------------------------------------------------------------------
// 出来事が起きた：その子の台詞（無ければ共通の台詞）から1つ選んで、並びとして流し始める
//--------------------------------------------------------------------------------------
void StageBarkSystem::Fire(const std::string& eventName, const std::string& playerKey, bool interrupt) {
	//【掛け合い②】止めて会話（StageTalk_<子>_<出来事>）が置いてあれば、そちらを優先する（流れている掛け合いがあっても出す）
	//同じ物はこのステージで1回だけ（ピンチのたびに止まらないように）
	for (const std::string& talkName : FindScenarioNames("StageTalk", eventName, playerKey)) {
		if (m_playedStageTalks.insert(talkName).second) { //C++17：insert の戻り値の second＝新しく入ったか
			m_stageTalkRequest = talkName;
			return;
		}
	}

	//流れている途中なら、打ち切って出す物だけが割り込む（ほかは出さない＝台詞が重なり過ぎない）
	const bool busy = m_queueIndex < m_queue.size() || (!m_shown.empty() && m_shown.back().age < m_shown.back().readTime);
	if (busy && !interrupt) return;

	//台詞のファイルを探す
	const std::vector<std::string> names = FindScenarioNames("Bark", eventName, playerKey);
	if (names.empty()) {
		//書き手向けのログ（どの名前で置けば出るか）。1つの出来事につき1回だけ
		const std::string key = eventName + "/" + playerKey;
		if (m_reportedMissing.insert(key).second) {
			ConsoleLogger::LogF("[Bark] {}: 台詞なし（Bark_{}_{} か Bark_Common_{} を置くと出ます。止めて会話は StageTalk_{}_{}）", eventName, playerKey, eventName, eventName, playerKey, eventName);
		}
		return;
	}

	//候補から1つ選んで流す
	std::uniform_int_distribution<std::size_t> pick(0, names.size() - 1);
	StartLines(names[pick(m_random)], eventName, interrupt);
}

//--------------------------------------------------------------------------------------
// 名前の決まったシナリオを掛け合いとして流し始める（出来事・会話の印の両方から使う）
//--------------------------------------------------------------------------------------
bool StageBarkSystem::StartLines(const std::string& scenarioName, const std::string& label, bool interrupt) {
	const std::vector<BarkLine>& lines = LoadLines(scenarioName);
	if (lines.empty()) return false;

	//割り込む時は、頭の上の吹き出しだけ消す（右上の窓は流れが追えるように、消えるまで残す）
	if (interrupt) {
		std::erase_if(m_shown, [](const ShownLine& line) { return line.overHead; });
	}

	//並びを差し替えて、すぐ1つ目を出す
	m_queue = lines;
	m_queueIndex = 0;
	ConsoleLogger::LogF("[Bark] {}: {}（{} 行）", label, scenarioName, lines.size());
	ShowNextLine();
	return true;
}

//--------------------------------------------------------------------------------------
//【掛け合い③】会話の印に入った瞬間を見つけて流す
//・掛け合いの印：その場で流す（置いた場所で話す＝わざわざ置いた物なので、流れている掛け合いがあっても割り込む）
//・止めて会話の印：シーンへ頼む（TakeStageTalkRequest()）
//--------------------------------------------------------------------------------------
void StageBarkSystem::CheckTalkMarkers(const StageBarkView& view) {
	if (view.talkMarkers == nullptr) return;
	const std::vector<StageTalkMarker>& markers = *view.talkMarkers;

	//印の数が変わっていたら（ステージに入った直後）、覚えを作り直す
	if (m_markerFired.size() != markers.size()) {
		m_markerFired.assign(markers.size(), false);
		m_markerInside.assign(markers.size(), false);
	}

	for (std::size_t i = 0; i < markers.size(); ++i) {
		const StageTalkMarker& marker = markers[i];

		//中にいるか（範囲が重なり、スロットも合っている）
		//【depth の凍結】使わない depth に置いた印は、同じレイヤーの Middle の印として比べる（D2。会話が出ないステージを作らないように）
		const bool isSlotOk = marker.anySlot || (marker.layerID == view.layerID && ActiveDepthOf(marker.depthID) == view.depthID);
		const bool isInside = isSlotOk && IsOverlappingTalkMarker(marker, view.hitX, view.hitY, view.hitSizeX, view.hitSizeY);
		const bool justEntered = isInside && !m_markerInside[i];
		m_markerInside[i] = isInside;
		if (!justEntered) continue;

		//1回だけの印で、もう流していれば何もしない
		if (marker.once && m_markerFired[i]) continue;
		if (marker.scenario.empty()) continue;
		m_markerFired[i] = true;

		if (marker.mode == StageTalkMode::StopTalk) {
			m_stageTalkRequest = marker.scenario; //シーンが受け取り、ステージを止めて会話を流す
			ConsoleLogger::LogF("[Bark] 会話の印 {}：止めて会話 {}", i + 1, marker.scenario);
		}
		else {
			StartLines(marker.scenario, "会話の印 " + std::to_string(i + 1), true);
		}
		return; //1ステップに1つだけ（重なった印が同時に流れないように）
	}
}

//--------------------------------------------------------------------------------------
// 出来事の台詞の候補：Bark_<子>_<出来事>、_2 〜 _9。無ければ Bark_Common_<出来事> の同じ並び
//--------------------------------------------------------------------------------------
std::vector<std::string> StageBarkSystem::FindScenarioNames(const std::string& prefix, const std::string& eventName, const std::string& playerKey) {
	for (const std::string& who : { playerKey, std::string("Common") }) {
		if (who.empty()) continue;
		std::vector<std::string> found;
		const std::string base = prefix + "_" + who + "_" + eventName;
		if (ScenarioExists(base)) found.push_back(base);
		for (int i = 2; i <= kMaxVariants; ++i) {
			const std::string variant = base + "_" + std::to_string(i);
			if (ScenarioExists(variant)) found.push_back(variant);
		}
		if (!found.empty()) return found; //その子の物があれば、共通の物は見ない
	}
	return {};
}

//--------------------------------------------------------------------------------------
// ファイルの有無（調べた結果を覚えて、毎回ディスクを見ない）
//--------------------------------------------------------------------------------------
bool StageBarkSystem::ScenarioExists(const std::string& name) {
	auto it = m_exists.find(name);
	if (it != m_exists.end()) return it->second;
	std::error_code ec; //例外を投げない版を使う
	bool exists = std::filesystem::exists(BevePath(name), ec);
#ifdef _DEBUG
	//Debug は JSON だけあっても良い（読む時に書き出す）
	exists = exists || std::filesystem::exists(JsonPath(name), ec);
#endif
	m_exists[name] = exists;
	return exists;
}

//--------------------------------------------------------------------------------------
// シナリオから台詞の並びを読む（読み込みは会話と同じ：Debug は JSON から書き出し直し、Release は .beve だけ）
//--------------------------------------------------------------------------------------
const std::vector<StageBarkSystem::BarkLine>& StageBarkSystem::LoadLines(const std::string& name) {
	//読んだ物があればそれを返す（失敗した物も空の並びとして覚える）
	auto it = m_loaded.find(name);
	if (it != m_loaded.end()) return it->second;
	std::vector<BarkLine>& lines = m_loaded[name];

#ifdef _DEBUG
	//Debug は JSON があれば書き出し直す（台詞を直して入り直すだけで反映される）
	std::error_code ec;
	if (std::filesystem::exists(JsonPath(name), ec) && !CompileScenarioFile(JsonPath(name), BevePath(name), 1)) {
		ConsoleLogger::LogF("[Bark] compile failed: {}", JsonPath(name).string());
		return lines;
	}
#endif

	//実行用のバイナリを読む
	std::vector<NovelNode> nodes;
	if (!ScenarioBinaryLoader::Load(BevePath(name), nodes)) {
		ConsoleLogger::LogF("[Bark] load failed: {}", BevePath(name).string());
		return lines;
	}

	//id=1 から、台詞（Dialogue）と飛び先（Jump）を next でたどる。選択肢・条件は掛け合いでは使わないので、そこで止める
	int id = 1;
	for (int guard = 0; guard < 64 && id >= 0; ++guard) { //輪になっていても止まるように、たどる数に上限
		const auto node = std::find_if(nodes.begin(), nodes.end(), [id](const NovelNode& n) { return n.id == id; });
		if (node == nodes.end()) break;
		if (node->type == NovelNodeType::Dialogue) {
			lines.push_back({ node->speakerUtf8, node->bodyUtf8 });
		}
		else if (node->type != NovelNodeType::Jump) {
			break;
		}
		id = node->nextNodeId;
	}
	return lines;
}

//--------------------------------------------------------------------------------------
// 並びの次の台詞を表示に出す（話し手が今の子なら頭の上、それ以外は右上の窓）
//--------------------------------------------------------------------------------------
void StageBarkSystem::ShowNextLine(void) {
	const BarkLine& src = m_queue[m_queueIndex++];
	ShownLine line;
	line.speaker = IsNarration(src.speaker) ? std::string() : src.speaker;
	line.body = src.body;
	line.overHead = !line.speaker.empty() && line.speaker == m_playerKey;
	line.readTime = CalcReadTime(src.body);
	line.life = line.readTime + (line.overHead ? 0.0f : kWindowLingerSeconds);

	//吹き出しは1つだけ（前の吹き出しは消す）
	if (line.overHead) {
		std::erase_if(m_shown, [](const ShownLine& l) { return l.overHead; });
	}
	m_shown.push_back(line);
}

//--------------------------------------------------------------------------------------
//【掛け合い②】止めて会話の頼みを1回だけ渡す
//--------------------------------------------------------------------------------------
bool StageBarkSystem::TakeStageTalkRequest(std::string& outName) {
	if (m_stageTalkRequest.empty()) return false;
	outName = m_stageTalkRequest;
	m_stageTalkRequest.clear();
	return true;
}

//--------------------------------------------------------------------------------------
// 読み終わるまでの時間：基本 ＋ 1文字ごと（長い台詞はゆっくり読めるように。値は例）
//--------------------------------------------------------------------------------------
float StageBarkSystem::CalcReadTime(const std::string& body) {
	return std::clamp(1.2f + 0.08f * static_cast<float>(CountUtf8Chars(body)), 1.8f, 5.5f);
}

//--------------------------------------------------------------------------------------
// 頭の上の位置を画面（1600x900）に写す。インゲームはいつも透視投影なので、今の描画モードに頼らず透視投影の行列を使う
//（必殺技の画面判定 StageData::IsRectOnScreenThisFrame() と同じ考え方）
//--------------------------------------------------------------------------------------
bool StageBarkSystem::CalcHeadScreenPos(float& outX, float& outY) const {
	using namespace DirectX;
	const XMVECTOR world = XMVectorSet(m_playerCellX * GRID_CELL_SIZE, (m_playerCellY + kHeadOffsetCells) * GRID_CELL_SIZE, m_playerDrawZ, 1.0f);
	const XMMATRIX viewProj = RootGameData::camera.BuildRenderViewMatrix(true) * Renderer::GetPerspectiveProjectionMatrix();
	const XMVECTOR clip = XMVector4Transform(world, viewProj);
	const float w = XMVectorGetW(clip);
	if (w <= 0.0001f) return false; //カメラの後ろ
	const float ndcX = XMVectorGetX(clip) / w;
	const float ndcY = XMVectorGetY(clip) / w;
	outX = (ndcX * 0.5f + 0.5f) * static_cast<float>(SCREEN_WIDTH);
	outY = (0.5f - ndcY * 0.5f) * static_cast<float>(SCREEN_HEIGHT);
	return true;
}

//--------------------------------------------------------------------------------------
// 描画：右上の窓（A）と頭の上の吹き出し（B）。ImGui の一番手前の絵に描く（窓を作らないので、クリックの邪魔をしない）
//--------------------------------------------------------------------------------------
void StageBarkSystem::Draw(void) const {
	if (m_shown.empty() || !Renderer::IsImGuiInitialized()) return;

	//1600x900 の座標を、ImGui の表示の大きさに直す倍率
	const ImGuiIO& io = ImGui::GetIO();
	const float sx = io.DisplaySize.x / static_cast<float>(SCREEN_WIDTH);
	const float sy = io.DisplaySize.y / static_cast<float>(SCREEN_HEIGHT);
	ImDrawList* dl = ImGui::GetForegroundDrawList();
	ImFont* font = ImGui::GetFont();

	//----- A：右上の窓（新しい台詞を下に積む。残り敵の表示の下から） -----
	{
		const float boxW = 430.0f * sx;      //窓の幅
		const float pad = 10.0f * sy;        //内側の余白
		const float nameSize = 17.0f * sy;   //名前の文字の大きさ
		const float bodySize = 22.0f * sy;   //本文の文字の大きさ
		const float right = (SCREEN_WIDTH - 24.0f) * sx;
		float y = 70.0f * sy;

		//窓に出す台詞（新しい方から kMaxWindowLines 個）を、古い順に並べる
		std::vector<const ShownLine*> lines;
		for (auto it = m_shown.rbegin(); it != m_shown.rend() && static_cast<int>(lines.size()) < kMaxWindowLines; ++it) {
			if (!it->overHead) lines.insert(lines.begin(), &*it);
		}
		for (const ShownLine* line : lines) {
			const float a = CalcAlpha(line->age, line->life, kFadeSeconds);
			const float wrap = boxW - pad * 2.0f;
			const ImVec2 bodyExt = font->CalcTextSizeA(bodySize, FLT_MAX, wrap, line->body.c_str());
			const float nameH = line->speaker.empty() ? 0.0f : nameSize + 2.0f * sy;
			const float boxH = pad * 2.0f + nameH + bodyExt.y;
			const ImVec2 p0(right - boxW, y), p1(right, y + boxH);

			//話し手のイメージカラー（下地は濃い色にうっすら混ぜる、帯・縁・名前は暗い子だけ明るめに寄せる＝白い本文が読めるように）
			const CharaColor::RGB base = SpeakerColor(line->speaker);
			const CharaColor::RGB dark{ 18.0f / 255.0f, 22.0f / 255.0f, 34.0f / 255.0f };
			const CharaColor::RGB tint = CharaColor::Mix(dark, base, 0.28f); //下地
			const CharaColor::RGB accent = LiftForDark(base, 0.35f);         //帯・縁
			const CharaColor::RGB nameColor = LiftForDark(base, 0.55f);      //名前の文字

			//下地・縁と、左の細い色の帯（話し手の印）
			dl->AddRectFilled(p0, p1, ToImColor(tint, 0.82f * a), 8.0f * sy);
			dl->AddRect(p0, p1, ToImColor(accent, 0.75f * a), 8.0f * sy, 0, 1.5f * sy);
			dl->AddRectFilled(p0, ImVec2(p0.x + 6.0f * sx, p1.y), ToImColor(accent, 0.95f * a), 8.0f * sy, ImDrawFlags_RoundCornersLeft);
			//名前（ナレーションは出さない）と本文
			if (!line->speaker.empty()) {
				dl->AddText(font, nameSize, ImVec2(p0.x + pad + 4.0f * sx, p0.y + pad), ToImColor(nameColor, a), line->speaker.c_str());
			}
			dl->AddText(font, bodySize, ImVec2(p0.x + pad + 4.0f * sx, p0.y + pad + nameH), IM_COL32(255, 255, 255, static_cast<int>(255 * a)),
				line->body.c_str(), nullptr, wrap);
			y += boxH + 8.0f * sy;
		}
	}

	//----- B：頭の上の吹き出し（1つだけ） -----
	for (const ShownLine& line : m_shown) {
		if (!line.overHead) continue;
		float hx = 0.0f, hy = 0.0f;
		if (!CalcHeadScreenPos(hx, hy)) continue;
		const float a = CalcAlpha(line.age, line.life, kFadeSeconds);
		const float bodySize = 22.0f * sy;
		const float pad = 9.0f * sy;
		const float wrap = 320.0f * sx;
		const ImVec2 ext = font->CalcTextSizeA(bodySize, FLT_MAX, wrap, line.body.c_str());
		const float w = ext.x + pad * 2.0f, h = ext.y + pad * 2.0f;
		const float tail = 10.0f * sy; //しっぽの長さ

		//頭の上に置き、画面からはみ出さないように寄せる
		float cx = hx * sx;
		const float bottom = hy * sy - tail;
		cx = std::clamp(cx, w * 0.5f + 8.0f * sx, io.DisplaySize.x - w * 0.5f - 8.0f * sx);
		const float top = (std::max)(8.0f * sy, bottom - h);
		const ImVec2 p0(cx - w * 0.5f, top), p1(cx + w * 0.5f, top + h);

		//白い吹き出しと、話し手の方へ向くしっぽ・縁取り
		//縁取りは話し手のイメージカラー（明るい子＝BLANCHE・CHAIR などは、白の上で見えるように暗めに寄せる）
		//中は白に、イメージカラーをほんの少しだけ混ぜる（本文の黒が読めるように薄く）
		const CharaColor::RGB base = SpeakerColor(line.speaker);
		const CharaColor::RGB white{ 1.0f, 1.0f, 1.0f };
		const ImU32 fill = ToImColor(CharaColor::Mix(white, base, 0.10f), 0.92f * a);
		const ImU32 edge = ToImColor(DropForLight(base, 0.70f), 0.95f * a);
		const float tx = std::clamp(hx * sx, p0.x + 14.0f * sx, p1.x - 14.0f * sx);
		dl->AddRectFilled(p0, p1, fill, 10.0f * sy);
		dl->AddRect(p0, p1, edge, 10.0f * sy, 0, 2.5f * sy);
		dl->AddTriangleFilled(ImVec2(tx - 8.0f * sx, p1.y - 1.0f), ImVec2(tx + 8.0f * sx, p1.y - 1.0f), ImVec2(hx * sx, p1.y + tail), fill);
		dl->AddLine(ImVec2(tx - 8.0f * sx, p1.y), ImVec2(hx * sx, p1.y + tail), edge, 2.0f * sy);
		dl->AddLine(ImVec2(tx + 8.0f * sx, p1.y), ImVec2(hx * sx, p1.y + tail), edge, 2.0f * sy);
		dl->AddText(font, bodySize, ImVec2(p0.x + pad, p0.y + pad), IM_COL32(30, 30, 45, static_cast<int>(255 * a)), line.body.c_str(), nullptr, wrap);
	}
}
