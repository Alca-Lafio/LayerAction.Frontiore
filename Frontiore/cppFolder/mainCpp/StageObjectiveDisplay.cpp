#include "../../headerFolder/mainHeader/StageObjectiveDisplay.h"
#include "../../headerFolder/mainHeader/StageObjective.h" //見出し・進み具合の文を作る（エディタと共通）
#include "../../headerFolder/mainHeader/RootGameData.h"   //【目指す場所の案内】RootGameData::camera（目印の位置を画面に写す）
#include "../../headerFolder/System/Renderer.h"           //Renderer::IsImGuiInitialized()・透視投影の行列
#include "../../headerFolder/System/constantFile.h"       //SCREEN_WIDTH・SCREEN_HEIGHT・GRID_CELL_SIZE
#include "imgui/imgui.h"                                  //一番手前の絵に描く
#include <DirectXMath.h> //【目指す場所の案内】XMVector4Transform（点に行列を掛ける）
#include <algorithm>     //std::clamp・std::min
#include <cfloat>        //FLT_MAX（文字の幅を測る時の「折り返さない」）
#include <cmath>         //【目指す場所の案内】std::atan2・std::sin・std::cos・std::exp
#include <numbers>       //【目指す場所の案内】std::numbers::pi_v（C++20）
#include <string>        //std::string（小表示の文の組み立て）

namespace {
	//円周率（C++20の補足：std::numbers::pi_v<float> は C++20 で入った円周率の定数。<float> で float の π になる）
	constexpr float kPi = std::numbers::pi_v<float>;

	//【目指す場所の案内】ワールドの位置を画面（1600x900）に写す。カメラの後ろなら false
	//★式は掛け合いの StageBarkSystem::CalcHeadScreenPos() と同じ★（違う式にすると、吹き出しと目印でずれ方が変わる）
	//pos：横・縦はマス、奥行きはピクセル。upCells：そこから上へずらす量（マス）
	bool ProjectToScreen(const Vector3& pos, float upCells, float& outX, float& outY) {
		using namespace DirectX;
		const XMVECTOR world = XMVectorSet(pos.x * GRID_CELL_SIZE, (pos.y + upCells) * GRID_CELL_SIZE, pos.z, 1.0f);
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

	//【目指す場所の案内】「奥」「手前」の文（同じレイヤーなら空）
	//LayerID は Front=0・Default=1・Back=2 の順なので、大きいほど奥
	const char* LayerHintText(LayerID target, LayerID player) {
		if (target > player) return "奥";
		if (target < player) return "手前";
		return "";
	}

	//【目指す場所の案内】向きのある矢印（三角）を描く。小表示の右の矢印と、放置の窓の矢印が同じ物を使う
	//angle：ワールドの向き（右が0、上が＋）。radius：中心から先端まで（1600x900 の座標）
	//★画面は下が＋なので、縦だけ符号を反転する★（反転を忘れると、上のゴールに下向きの矢印が出る）
	void DrawDirectionArrow(ImDrawList* dl, const ImVec2& center, float angle, float radius, float sx, float sy, float alpha) {
		auto pointAt = [&](float a, float r) {
			return ImVec2(center.x + std::cos(a) * r * sx, center.y - std::sin(a) * r * sy);
		};
		const ImVec2 tip = pointAt(angle, radius);                                  //先端
		const ImVec2 backL = pointAt(angle + kPi * 7.0f / 9.0f, radius * 0.8f);     //後ろの角（+140°）
		const ImVec2 backR = pointAt(angle - kPi * 7.0f / 9.0f, radius * 0.8f);     //後ろの角（-140°）
		dl->AddTriangleFilled(tip, backL, backR, IM_COL32(255, 255, 255, static_cast<int>(255 * alpha)));
		dl->AddTriangle(tip, backL, backR, IM_COL32(10, 14, 26, static_cast<int>(220 * alpha)), 1.5f * sy); //縁（明るい背景でも見える）
	}

	//【目指す場所の案内】下向きの三角（▼）を描く。下の先端が tip に来る（フォントに ▼ が無いことがあるので、三角で描く）
	void DrawDownTriangle(ImDrawList* dl, const ImVec2& tip, float halfWidth, float sx, float sy, ImU32 fill, float alpha) {
		const ImVec2 left(tip.x - halfWidth * sx, tip.y - halfWidth * 1.4f * sy);
		const ImVec2 right(tip.x + halfWidth * sx, tip.y - halfWidth * 1.4f * sy);
		dl->AddTriangleFilled(tip, left, right, fill);
		dl->AddTriangle(tip, left, right, IM_COL32(10, 14, 26, static_cast<int>(220 * alpha)), 1.5f * sy);
	}

	//【目指す場所の案内】影付きの文字（1ピクセルずらした濃い影を先に描く＝どの背景でも読める）
	void AddTextWithShadow(ImDrawList* dl, ImFont* font, float size, const ImVec2& pos, float alpha, const char* text) {
		dl->AddText(font, size, ImVec2(pos.x + 1.5f, pos.y + 1.5f), IM_COL32(0, 0, 0, static_cast<int>(200 * alpha)), text);
		dl->AddText(font, size, pos, IM_COL32(255, 255, 255, static_cast<int>(255 * alpha)), text);
	}
}

//--------------------------------------------------------------------------------------
// 帯を最初から出す（【目指す場所の案内】時計・向きも初めに戻す）
//--------------------------------------------------------------------------------------
void StageObjectiveDisplay::Reset(void) {
	m_elapsed = 0.0f;
	m_animTime = 0.0f;
	m_idleTime = 0.0f;
	m_hintStrength = 0.0f;
	m_arrowAngle = 0.0f;
	m_hasArrowAngle = false;
}

//--------------------------------------------------------------------------------------
// 経過時間を進める（帯が終わったら、終わりの値で止める）＋【目指す場所の案内】放置・矢印の向き
//--------------------------------------------------------------------------------------
void StageObjectiveDisplay::Update(float dt, const View& view) {
	const float bannerTotal = kBannerFadeIn + kBannerHold + kBannerFadeOut; //帯の全体の長さ
	m_elapsed = (std::min)(m_elapsed + dt, bannerTotal); //それ以上は増やさない（小表示はこの値で濃さ1のまま）

	//跳ねる・脈打つための時計
	m_animTime += dt;

	//----- 放置（図G-6）：操作キーを押していれば0に戻し、押していなければ増やす -----
	m_idleTime = view.hasGameInput ? 0.0f : (m_idleTime + dt);
	const float hintGoal = (m_idleTime >= kIdleHintSeconds) ? 1.0f : 0.0f; //ヒントの強さの目標
	if (m_hintStrength < hintGoal) {
		m_hintStrength += dt / kHintFadeIn;  //出る時はふわっと
	}
	else if (m_hintStrength > hintGoal) {
		m_hintStrength -= dt / kHintFadeOut; //消える時は素早く
	}
	m_hintStrength = std::clamp(m_hintStrength, 0.0f, 1.0f);

	//----- 矢印の向き（図G-8） -----
	//目指す場所が無ければ、向きを忘れる（次に出る時は、追いかけずにぴったり出す）
	if (!view.target.has_value()) {
		m_hasArrowAngle = false;
		return;
	}
	//目指す向き（ワールド。右が0、上が＋）
	const float goalAngle = std::atan2(view.target->pos.y - view.playerPos.y, view.target->pos.x - view.playerPos.x);
	if (!m_hasArrowAngle) {
		//最初はぴったり（出た瞬間に回って見えないように）
		m_arrowAngle = goalAngle;
		m_hasArrowAngle = true;
		return;
	}
	//差を -π〜π に直す（★直さないと、170°→-170° で近い20°ではなく遠い340°を回る★）
	float diff = goalAngle - m_arrowAngle;
	while (diff > kPi) diff -= 2.0f * kPi;
	while (diff < -kPi) diff += 2.0f * kPi;
	//差の一部だけ近づける（1 - exp(-速さ×dt) は、ステップの長さが変わっても同じ速さで追いつく割合）
	m_arrowAngle += diff * (1.0f - std::exp(-kArrowFollowSpeed * dt));
}

//--------------------------------------------------------------------------------------
// 帯の濃さ（図O-1 の帯の段）
//--------------------------------------------------------------------------------------
float StageObjectiveDisplay::CalcBannerAlpha(void) const {
	float alpha = 0.0f;
	if (m_elapsed < kBannerFadeIn) {
		alpha = m_elapsed / kBannerFadeIn;                       //出てくる間：0→1
	}
	else if (m_elapsed < kBannerFadeIn + kBannerHold) {
		alpha = 1.0f;                                            //止まる間：1
	}
	else {
		const float fadeOutAge = m_elapsed - (kBannerFadeIn + kBannerHold); //消え始めてからの時間
		alpha = 1.0f - fadeOutAge / kBannerFadeOut;              //消える間：1→0
	}
	return std::clamp(alpha, 0.0f, 1.0f); //0〜1 に収める
}

//--------------------------------------------------------------------------------------
// 小表示の濃さ（図O-1 の小表示の段）
//--------------------------------------------------------------------------------------
float StageObjectiveDisplay::CalcCornerAlpha(void) const {
	const float fadeOutStart = kBannerFadeIn + kBannerHold; //帯が消え始める時刻
	if (m_elapsed < fadeOutStart) return 0.0f;              //それより前は出さない
	return std::clamp((m_elapsed - fadeOutStart) / kBannerFadeOut, 0.0f, 1.0f); //帯と入れ替わりに 0→1
}

//--------------------------------------------------------------------------------------
// 【目指す場所の案内】放置ヒントの脈打つ大きさ・目印の跳ねる量
//--------------------------------------------------------------------------------------
float StageObjectiveDisplay::CalcHintScale(void) const {
	const float wave = 0.5f + 0.5f * std::sin(2.0f * kPi * m_animTime / kHintPulsePeriod); //0〜1 の波
	return 1.0f + m_hintStrength * kHintPulseScale * wave; //ヒントが無い時（強さ0）は 1 のまま
}

float StageObjectiveDisplay::CalcBobOffset(void) const {
	const float wave = 0.5f + 0.5f * std::sin(2.0f * kPi * m_animTime / kBobPeriod); //0〜1 の波
	return kBobAmplitude * wave; //上へだけ跳ねる
}

//--------------------------------------------------------------------------------------
// 描画：中央の帯と、上の小表示（＋矢印・目印）。ImGui の一番手前の絵に描く（窓を作らないので、クリックの邪魔をしない）
//--------------------------------------------------------------------------------------
void StageObjectiveDisplay::Draw(const View& view) const {
	if (!Renderer::IsImGuiInitialized()) return;

	//1600x900 の座標を、ImGui の表示の大きさに直す倍率
	const ImGuiIO& io = ImGui::GetIO();
	const float sx = io.DisplaySize.x / static_cast<float>(SCREEN_WIDTH);
	const float sy = io.DisplaySize.y / static_cast<float>(SCREEN_HEIGHT);
	ImDrawList* dl = ImGui::GetForegroundDrawList();
	ImFont* font = ImGui::GetFont();

	//見出し（エディタのステージ設定と同じ関数）
	const char* headline = GetStageObjectiveHeadline(view.clearCondition);

	//----- 帯（画面の横いっぱい・中央の高さ） -----
	const float bannerAlpha = CalcBannerAlpha();
	if (bannerAlpha > 0.0f) {
		const float top = (kBannerCenterY - kBannerHeight * 0.5f) * sy;    //帯の上端
		const float bottom = (kBannerCenterY + kBannerHeight * 0.5f) * sy; //帯の下端
		const float right = static_cast<float>(SCREEN_WIDTH) * sx;         //帯の右端

		//濃い下地と、上下の細い明るい線（「帯」らしく見せる）
		dl->AddRectFilled(ImVec2(0.0f, top), ImVec2(right, bottom), IM_COL32(10, 14, 26, static_cast<int>(190 * bannerAlpha)));
		dl->AddLine(ImVec2(0.0f, top), ImVec2(right, top), IM_COL32(255, 255, 255, static_cast<int>(170 * bannerAlpha)), 2.0f * sy);
		dl->AddLine(ImVec2(0.0f, bottom), ImVec2(right, bottom), IM_COL32(255, 255, 255, static_cast<int>(170 * bannerAlpha)), 2.0f * sy);

		//見出しを画面の中央にそろえて描く
		const float textSize = kBannerTextSize * sy;
		const ImVec2 ext = font->CalcTextSizeA(textSize, FLT_MAX, 0.0f, headline); //文字の幅・高さ
		const ImVec2 pos((right - ext.x) * 0.5f, kBannerCenterY * sy - ext.y * 0.5f);
		dl->AddText(font, textSize, pos, IM_COL32(255, 255, 255, static_cast<int>(255 * bannerAlpha)), headline);
	}

	//----- 小表示（上の中央より左寄り。右側は矢印の場所→スコアの予定地） -----
	const float cornerAlpha = CalcCornerAlpha();
	if (cornerAlpha <= 0.0f) return; //帯の間は、小表示も矢印も目印も出さない

	//出す文：「【目標】見出し」＋（進み具合があれば）「　進み具合」
	const std::string progress = BuildStageObjectiveProgress(view.clearCondition, view.aliveEnemyCount, view.isCleared);
	std::string text = std::string("【目標】") + headline;
	if (!progress.empty()) text += "　" + progress;

	//文の右端を、小表示の右端にそろえる
	const float textSize = kCornerTextSize * sy;
	const ImVec2 ext = font->CalcTextSizeA(textSize, FLT_MAX, 0.0f, text.c_str());
	const float right = kCornerRight * sx;
	const ImVec2 pos(right - ext.x, kCornerTop * sy);

	//【目指す場所の案内】★下地を描く前に★、目指す場所が画面の中か外か（＝矢印を出すか）を決めておく
	//（ImGui の絵は描いた順に重なるので、後から下地を伸ばすと文字や矢印が隠れる）
	const bool hasTarget = view.target.has_value() && !view.isCleared; //クリアした後は出さない
	float markerX = 0.0f, markerY = 0.0f;                              //目印を出す点（1600x900）
	bool isOnScreen = false;
	if (hasTarget) {
		const bool projected = ProjectToScreen(view.target->pos, view.target->markerOffsetCells + kMarkerGapCells, markerX, markerY);
		isOnScreen = projected
			&& (kScreenMargin <= markerX) && (markerX <= static_cast<float>(SCREEN_WIDTH) - kScreenMargin)
			&& (kScreenMargin <= markerY) && (markerY <= static_cast<float>(SCREEN_HEIGHT) - kScreenMargin);
	}
	const bool showArrow = hasTarget && !isOnScreen && m_hasArrowAngle; //画面の外（カメラの後ろも含む）なら矢印
	const char* layerHint = hasTarget ? LayerHintText(view.target->layerID, view.playerLayerID) : "";
	const float scale = CalcHintScale(); //放置ヒントの脈打つ大きさ

	//読みやすくするための薄い下地（角の丸い四角）。矢印を出す時は、矢印の場所の幅だけ右へ伸ばす
	const float padX = 10.0f * sx, padY = 4.0f * sy;
	const float bgRight = right + padX + (showArrow ? kArrowAreaWidth * sx : 0.0f);
	dl->AddRectFilled(ImVec2(pos.x - padX, pos.y - padY), ImVec2(bgRight, pos.y + ext.y + padY),
		IM_COL32(10, 14, 26, static_cast<int>(150 * cornerAlpha)), 6.0f * sy);

	//クリア済みなら金色（達成したことがひと目で分かるように）、それまでは白
	const ImU32 color = view.isCleared
		? IM_COL32(255, 214, 90, static_cast<int>(255 * cornerAlpha))
		: IM_COL32(255, 255, 255, static_cast<int>(255 * cornerAlpha));
	dl->AddText(font, textSize, pos, color, text.c_str());

	//----- 【目指す場所の案内】画面の外：小表示の右に方向の矢印（＋奥・手前） -----
	if (showArrow) {
		//矢印の中心（小表示の右端のすぐ右・文の真ん中の高さ）。大きさは放置ヒントで脈打つ
		const ImVec2 center(right + (10.0f + kArrowSize) * sx, pos.y + ext.y * 0.5f);
		DrawDirectionArrow(dl, center, m_arrowAngle, kArrowSize * scale, sx, sy, cornerAlpha);

		//別のレイヤーなら、矢印の右に「奥」「手前」
		if (layerHint[0] != '\0') {
			const float layerSize = kLayerTextSize * sy;
			const ImVec2 layerExt = font->CalcTextSizeA(layerSize, FLT_MAX, 0.0f, layerHint);
			const ImVec2 layerPos(center.x + (kArrowSize + 8.0f) * sx, center.y - layerExt.y * 0.5f);
			dl->AddText(font, layerSize, layerPos, IM_COL32(255, 255, 255, static_cast<int>(255 * cornerAlpha)), layerHint);
		}
	}

	//----- 【目指す場所の案内】画面の中：目指す物の上で目印が跳ねる（＋奥・手前） -----
	//並び（上から）：ゴールは「ゴール」→ ▼ → 物、敵は ▼ → 物。▼ の先端が目指す物を指す（図G-9）
	if (hasTarget && isOnScreen) {
		const float bob = CalcBobOffset() * sy;      //跳ねる量
		const float baseX = markerX * sx;            //目印の真ん中の横位置
		const ImVec2 tip(baseX, markerY * sy - bob); //▼ の先端（目指す物のすぐ上。跳ねた分だけ上へ）
		const float half = kMarkerArrowHalf * scale; //▼ の横幅の半分（放置ヒントで脈打つ）
		const float triTop = tip.y - half * 1.4f * sy; //▼ の上端

		//▼：ゴールは白、敵は赤（敵に付いた印と分かるように）
		const ImU32 fill = (view.target->kind == ObjectiveTargetKind::Goal)
			? IM_COL32(255, 255, 255, static_cast<int>(255 * cornerAlpha))
			: IM_COL32(255, 90, 90, static_cast<int>(255 * cornerAlpha));
		DrawDownTriangle(dl, tip, half, sx, sy, fill, cornerAlpha);

		//見出しの行（▼ の上）：ゴールは「ゴール」の文字、敵は無し。別のレイヤーなら、その右に「奥」「手前」
		const char* label = (view.target->kind == ObjectiveTargetKind::Goal) ? "ゴール" : "";
		const float labelSize = kMarkerTextSize * scale * sy;
		const ImVec2 labelExt = (label[0] != '\0') ? font->CalcTextSizeA(labelSize, FLT_MAX, 0.0f, label) : ImVec2(0.0f, 0.0f);
		const float lineBottom = triTop - 2.0f * sy; //見出しの行の下端
		if (label[0] != '\0') {
			AddTextWithShadow(dl, font, labelSize, ImVec2(baseX - labelExt.x * 0.5f, lineBottom - labelExt.y), cornerAlpha, label);
		}
		if (layerHint[0] != '\0') {
			const float layerSize = kLayerTextSize * sy;
			const ImVec2 layerExt = font->CalcTextSizeA(layerSize, FLT_MAX, 0.0f, layerHint);
			//ゴールは「ゴール」の右、敵は ▼ の右（文字が無いので、▼ の横に並べる）
			const ImVec2 layerPos = (label[0] != '\0')
				? ImVec2(baseX + labelExt.x * 0.5f + 4.0f * sx, lineBottom - layerExt.y)
				: ImVec2(baseX + (half + 4.0f) * sx, tip.y - layerExt.y);
			AddTextWithShadow(dl, font, layerSize, layerPos, cornerAlpha, layerHint);
		}
	}

	//----- 【目指す場所の案内】放置の窓：目指す場所の方向の画面の端に「〜はこっち！」（画面の外の時だけ） -----
	//濃さは放置ヒントの強さ（出る時はふわっと、操作したら素早く消える）×小表示の濃さ
	const float idleAlpha = m_hintStrength * cornerAlpha;
	if (showArrow && idleAlpha > 0.0f) {
		//窓の中身：「ゴールはこっち！」＋矢印（＋奥・手前）
		const char* message = (view.target->kind == ObjectiveTargetKind::Goal) ? "ゴールはこっち！" : "敵はこっち！";
		const float msgSize = kIdleWindowTextSize * sy;
		const ImVec2 msgExt = font->CalcTextSizeA(msgSize, FLT_MAX, 0.0f, message);
		const float layerSize = kLayerTextSize * sy;
		const ImVec2 layerExt = (layerHint[0] != '\0') ? font->CalcTextSizeA(layerSize, FLT_MAX, 0.0f, layerHint) : ImVec2(0.0f, 0.0f);
		const float arrowR = kArrowSize * 1.4f;      //窓の矢印は、小表示の矢印より少し大きく
		const float pad = 12.0f;                     //窓の内側の余白（1600x900）
		const float gap = 10.0f;                     //文・矢印・奥手前の間
		//窓の大きさ（1600x900）：文の幅＋矢印＋（奥・手前）
		const float boxW = msgExt.x / sx + gap + arrowR * 2.0f + ((layerHint[0] != '\0') ? gap + layerExt.x / sx : 0.0f) + pad * 2.0f;
		const float boxH = (std::max)(msgExt.y / sy, arrowR * 2.0f) + pad * 2.0f;

		//窓の中心：画面の真ん中から目指す向きへ伸ばした線が、「窓を置ける範囲」の端に当たる所（図G-11）
		//置ける範囲は、上の HUD・下の操作説明とボタンを避けた内側（窓の大きさの半分だけさらに内側）
		const float minX = kIdleEdgeSide + boxW * 0.5f, maxX = static_cast<float>(SCREEN_WIDTH) - kIdleEdgeSide - boxW * 0.5f;
		const float minY = kIdleEdgeTop + boxH * 0.5f, maxY = static_cast<float>(SCREEN_HEIGHT) - kIdleEdgeBottom - boxH * 0.5f;
		const float cx0 = static_cast<float>(SCREEN_WIDTH) * 0.5f, cy0 = static_cast<float>(SCREEN_HEIGHT) * 0.5f;
		const float dirX = std::cos(m_arrowAngle), dirY = -std::sin(m_arrowAngle); //画面の向き（縦は反転）
		float t = FLT_MAX; //中心から端まで伸ばす長さ（横と縦で、先に端に当たる方）
		if (dirX > 0.0001f) t = (std::min)(t, (maxX - cx0) / dirX);
		if (dirX < -0.0001f) t = (std::min)(t, (minX - cx0) / dirX);
		if (dirY > 0.0001f) t = (std::min)(t, (maxY - cy0) / dirY);
		if (dirY < -0.0001f) t = (std::min)(t, (minY - cy0) / dirY);
		const float boxCX = std::clamp(cx0 + dirX * t, minX, maxX);
		const float boxCY = std::clamp(cy0 + dirY * t, minY, maxY);

		//窓（角の丸い濃い下地＋白い縁）
		const ImVec2 p0((boxCX - boxW * 0.5f) * sx, (boxCY - boxH * 0.5f) * sy);
		const ImVec2 p1((boxCX + boxW * 0.5f) * sx, (boxCY + boxH * 0.5f) * sy);
		dl->AddRectFilled(p0, p1, IM_COL32(10, 14, 26, static_cast<int>(210 * idleAlpha)), 8.0f * sy);
		dl->AddRect(p0, p1, IM_COL32(255, 255, 255, static_cast<int>(200 * idleAlpha)), 8.0f * sy, 0, 2.0f * sy);

		//中身を左から並べる：文 → 矢印（脈打つ）→ 奥・手前
		const float midY = boxCY * sy;
		float x = p0.x + pad * sx;
		dl->AddText(font, msgSize, ImVec2(x, midY - msgExt.y * 0.5f), IM_COL32(255, 255, 255, static_cast<int>(255 * idleAlpha)), message);
		x += msgExt.x + gap * sx;
		DrawDirectionArrow(dl, ImVec2(x + arrowR * sx, midY), m_arrowAngle, arrowR * scale, sx, sy, idleAlpha);
		x += arrowR * 2.0f * sx + gap * sx;
		if (layerHint[0] != '\0') {
			dl->AddText(font, layerSize, ImVec2(x, midY - layerExt.y * 0.5f), IM_COL32(255, 255, 255, static_cast<int>(255 * idleAlpha)), layerHint);
		}
	}
}
