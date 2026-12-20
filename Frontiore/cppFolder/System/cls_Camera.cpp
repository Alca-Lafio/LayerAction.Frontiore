#define NOMINMAX  // windows.hのmax/minマクロを無効化（std::max/min/clampと衝突するため）
//↑これは必ず windows.h（または間接的にそれをincludeするheader）より前 に書く必要がある
#include "../../headerFolder/System/cls_Camera.h"
#include "../../headerFolder/System/constantFile.h" // GRID_CELL_SIZE（パスはプロジェクト構成に合わせて調整）
#include "../../headerFolder/System/Renderer.h" //【課題】落ち影：影の描き込みの途中か・光のカメラの行列
#include <algorithm>    // std::clamp
#include <cmath>        // std::sin, std::cos, std::pow, std::fabs（【第16週-M2】見下ろし角度・追従の計算）


void cls_Camera::Init()
{
	// 全メンバを初期値に設定
	m_pos = { 0.0f, 0.0f, 0.0f };
	m_targetPos = { 0.0f, 0.0f, 0.0f };
	m_stageWidthInBlocks = 0;
	m_stageHeightInBlocks = 0;
	m_bMiddleDragging = false;

	//【第16週-M2】見下ろし角度・平行の要求・調整値を既定（角度0・全て0／false）に戻す
	m_pitchDegree = 0.0f;
	m_isFlatRequested = false;
	m_tuning = CameraTuningValues{};
	m_shakeOffsetPixels = { 0.0f, 0.0f }; //【第16週-M3】揺れのずれも0に戻す
}

void cls_Camera::Uninit()
{
	// 現状は解放するリソースが無いので空のまま
}

void cls_Camera::Update(float dt, cls_Input& input)
{
	//スクロール「しない」場合を作らないと、タイトルとかで動いてしまうので気を付ける
	if (!m_Scroll)
		return;

	// ==============================
	// WASD / 矢印キーで追従目標地点を移動
	// ==============================
	float speed = CAMERA_MOVE_SPEED * dt;

	//Shift押下中はキーボードによるカメラ移動を行わない
	//Shift+W/Sはエディタのミニレイヤー切替に、Shift+ドラッグは範囲操作に割り当てているため
	//（ドラッグ中のカメラ移動は、この下のエッジスクロールが担うので移動手段は失われない）
	if (!input.GetKeyPress(VK_SHIFT))
	{

		// 上方向（Yはワールド座標で上が＋）
		if (input.GetKeyPress(VK_W) || input.GetKeyPress(VK_UP))
			m_targetPos.y += speed;
		// 下方向
		if (input.GetKeyPress(VK_S) || input.GetKeyPress(VK_DOWN))
			m_targetPos.y -= speed;
		// 左方向
		if (input.GetKeyPress(VK_A) || input.GetKeyPress(VK_LEFT))
			m_targetPos.x -= speed;
		// 右方向
		if (input.GetKeyPress(VK_D) || input.GetKeyPress(VK_RIGHT))
			m_targetPos.x += speed;

	}

	// ==============================
	// エッジスクロール（範囲ドラッグ中のみ発動）
	// ==============================
	//このFrameUpdate側で呼ぶことで、毎フレーム必ず1回だけ実行される
	//（sceneEditor側の固定ステップから呼ぶと、フレームレートで速度が変動してしまう）
	//有効・無効の判定は関数の中で行っているので、ここでは無条件に呼ぶ
	UpdateEdgeScroll(dt, input);

	// ==============================
	// 中クリックドラッグでカメラを直接移動
	// ==============================
	//ドラッグフラグがonの時だけ行える
	if (input.GetMousePress(MOUSE_CENTER) && m_DragScroll)
	{
		if (!m_bMiddleDragging)
		{
			// ドラッグ開始フレームのみフラグを立てる
			m_bMiddleDragging = true;
		}

		// マウスの移動量を取得（Raw Input準拠の相対移動量）
		Vector2 mouseMove = input.GetMouseMove();

		// ドラッグ方向と逆にカメラが動く（世界を掴んで動かす感覚）
		// Y軸はワールド座標と画面Y軸が反転しているため符号を逆にする
		m_targetPos.x -= mouseMove.x;
		m_targetPos.y += mouseMove.y;
	}
	else
	{
		// ドラッグ解除
		m_bMiddleDragging = false;
	}

	// 追従目標に即座に合わせる（Lerp補間は第16週で対応予定）
	m_pos = m_targetPos;

	// ステージ範囲内にクランプ
	ClampPos();
}

void cls_Camera::Reset()
{
	// カメラ位置を原点に戻す（シーン退出時に他シーンへの影響を防ぐ）
	m_pos = { 0.0f, 0.0f, 0.0f };
	m_targetPos = { 0.0f, 0.0f, 0.0f };
	m_bMiddleDragging = false;

	//【第16週-M2】見下ろし角度・平行の要求・調整値も既定に戻す（インゲームの角度がエディタ等へ持ち越されないように）
	//【第16週-M3】揺れのずれも0に戻す（揺れている途中で抜けても、エディタ等へ持ち越さないように）
	m_pitchDegree = 0.0f;
	m_isFlatRequested = false;
	m_tuning = CameraTuningValues{};
	m_shakeOffsetPixels = { 0.0f, 0.0f };
}

//【第16週-M2】計算の芯：基準位置と見下ろし角度から、ビュー行列を作る（仕様書2.2節・図16-10）
//
//　注視点 ＝ (basePos.x, basePos.y, basePos.z + D)　　D ＝ CAMERA_LAYER_DISTANCE
//　目の位置 ＝ 注視点 ＋ (0, D×sinθ, −D×cosθ)
//　行列 ＝ 平行移動(−目の位置) × X軸回転(−θ)
//
//★XMMatrixLookAtLH() は使わない★（角度0でもわずかな誤差が出る可能性があり、「今と1ピクセルも変わらない」が崩れるため）
DirectX::XMMATRIX cls_Camera::CalcViewMatrix(Vector3 basePos, float pitchDegree) const
{
	//目の位置を求める
	const Vector3 eyePos = CalcEyePos(basePos, pitchDegree);

	//先に目の位置を原点へ移し（平行移動）、次に目の向きを真正面へ戻す（X軸回転。下を向いた目を −θ で戻す）
	//C++の補足：DirectXMath は「行ベクトル × 行列」なので、左の行列から順に効く
	const float pitchRadian = DirectX::XMConvertToRadians(pitchDegree);
	const DirectX::XMMATRIX matrixTranslate = DirectX::XMMatrixTranslation(-eyePos.x, -eyePos.y, -eyePos.z);
	const DirectX::XMMATRIX matrixRotate = DirectX::XMMatrixRotationX(-pitchRadian);
	return matrixTranslate * matrixRotate;
}

//【第16週-M2】基準位置と見下ろし角度から、目の位置を求める（図16-10）
Vector3 cls_Camera::CalcEyePos(const Vector3& basePos, float pitchDegree)
{
	//角度をラジアンにする
	const float pitchRadian = DirectX::XMConvertToRadians(pitchDegree);

	//目の位置 ＝ 注視点 ＋ (0, D×sinθ, −D×cosθ) を、基準位置からのずれとして書いたもの
	//★「注視点を求めてから D を引く」と書かないのは、(z + D) − D が浮動小数点で z に戻らないことがあるため★
	//基準位置からのずれで書けば、角度0のとき (0, 0, D×(1−1)) ＝ (0, 0, 0) が足されるだけなので、目の位置 ＝ basePos ちょうどになる
	Vector3 eyePos = basePos;
	eyePos.y += CAMERA_LAYER_DISTANCE * std::sin(pitchRadian);
	eyePos.z += CAMERA_LAYER_DISTANCE * (1.0f - std::cos(pitchRadian));
	return eyePos;
}

//【第16週-M2】見下ろし角度を目標へ1回寄せる（図16-11）
void cls_Camera::AdvancePitch(void)
{
	const float target = GetTargetPitchDegree();

	//目標へ、半減期から求めた割合だけ寄せる
	m_pitchDegree += (target - m_pitchDegree) * HalfLifeToRate(m_tuning.pitchHalfLifeFrames);

	//十分近ければ目標ちょうどに揃える（いつまでも小さな端数で動き続けないように）
	if (std::fabs(target - m_pitchDegree) < CAMERA_SNAP_EPSILON_DEGREE) {
		m_pitchDegree = target;
	}
}

//【第16週-M2】画面の4隅から出る視線と、Zが planeZ の面との交点の範囲（仕様書2.6節）
bool cls_Camera::CalcVisibleWorldRectOnPlane(float planeZ,
	float& worldLeftX, float& worldRightX,
	float& worldTopY, float& worldBottomY) const
{
	//目の位置（描画と同じ求め方）
	const Vector3 eyePos = CalcEyePos(m_pos, m_pitchDegree);

	//画角の半分のtanと、画面の縦横比
	const float tanHalfFov = std::tan(DirectX::XMConvertToRadians(PERSPECTIVE_FOV_DEGREE * 0.5f));
	const float aspect = static_cast<float>(SCREEN_WIDTH) / static_cast<float>(SCREEN_HEIGHT);

	//ビュー空間の向きをワールドの向きに戻す回転（ビュー行列は −θ で回しているので、逆の +θ）
	const DirectX::XMMATRIX viewToWorldRotate = DirectX::XMMatrixRotationX(DirectX::XMConvertToRadians(m_pitchDegree));

	//画面の4隅（正規化した画面座標で (±1, ±1)）
	constexpr float CORNER_SIGNS[4][2] = { { -1.0f, -1.0f }, { 1.0f, -1.0f }, { -1.0f, 1.0f }, { 1.0f, 1.0f } };

	float minX = 0.0f, maxX = 0.0f, minY = 0.0f, maxY = 0.0f;
	for (int i = 0; i < 4; ++i) {
		//ビュー空間の向き（Zが1になる長さで作る）
		const DirectX::XMVECTOR viewDir = DirectX::XMVectorSet(
			CORNER_SIGNS[i][0] * tanHalfFov * aspect,
			CORNER_SIGNS[i][1] * tanHalfFov,
			1.0f,
			0.0f);

		//ワールドの向きにする（向きなので平行移動を含まない TransformNormal を使う）
		const DirectX::XMVECTOR worldDir = DirectX::XMVector3TransformNormal(viewDir, viewToWorldRotate);
		const float dirX = DirectX::XMVectorGetX(worldDir);
		const float dirY = DirectX::XMVectorGetY(worldDir);
		const float dirZ = DirectX::XMVectorGetZ(worldDir);

		//向きのZが0以下（奥へ進まない＝面と交わらない）視線があれば、範囲を求められない
		if (dirZ <= 0.0f) {
			return false;
		}

		//目の位置から、面に届くまで進む（進む量 ＝ (面のZ − 目のZ) ÷ 向きのZ）
		const float travel = (planeZ - eyePos.z) / dirZ;
		const float hitX = eyePos.x + dirX * travel;
		const float hitY = eyePos.y + dirY * travel;

		//4つの交点の外接する範囲を広げる
		if (i == 0) {
			minX = maxX = hitX;
			minY = maxY = hitY;
		}
		else {
			minX = (std::min)(minX, hitX);
			maxX = (std::max)(maxX, hitX);
			minY = (std::min)(minY, hitY);
			maxY = (std::max)(maxY, hitY);
		}
	}

	//ワールドYは上が＋なので、上端＝最大、下端＝最小
	worldLeftX = minX;
	worldRightX = maxX;
	worldTopY = maxY;
	worldBottomY = minY;
	return true;
}

//【第16週-M2】ワールド座標の範囲 → グリッド番号の範囲（margin マス広げ、ステージ範囲でクランプ）
void cls_Camera::WorldRectToGridRange(float worldLeftX, float worldRightX, float worldTopY, float worldBottomY, int margin,
	int& xMin, int& xMax, int& yMin, int& yMax) const
{
	//GridSystem::SnapToGrid と同じ変換式（中央原点のワールド座標 → 左上原点のグリッド番号）
	//　gridX ＝ (worldX ＋ 画面幅の半分) ÷ マス
	//　gridY ＝ (画面高さの半分 − worldY) ÷ マス　（ワールドYは上が＋、グリッドYは下が＋なので反転）
	//小さい側は切り捨て、大きい側は切り上げ（端のマスを取りこぼさないように）
	const float halfW = SCREEN_WIDTH * 0.5f;
	const float halfH = SCREEN_HEIGHT * 0.5f;

	xMin = static_cast<int>(std::floor((worldLeftX + halfW) / GRID_CELL_SIZE)) - margin;
	xMax = static_cast<int>(std::ceil((worldRightX + halfW) / GRID_CELL_SIZE)) + margin;
	//画面上端（worldTopY）が yMin、画面下端（worldBottomY）が yMax に対応する
	yMin = static_cast<int>(std::floor((halfH - worldTopY) / GRID_CELL_SIZE)) - margin;
	yMax = static_cast<int>(std::ceil((halfH - worldBottomY) / GRID_CELL_SIZE)) + margin;

	//0〜ステージサイズの範囲内にクランプ（範囲外のループを防ぐ。今の GetViewableGridRange() と同じ扱い）
	xMin = std::max(xMin, 0);
	xMax = std::min(xMax, m_stageWidthInBlocks - 1);
	yMin = std::max(yMin, 0);
	yMax = std::min(yMax, m_stageHeightInBlocks - 1);
}

//【第16週-M2】指定したレイヤーで今のカメラに映るワールド座標の範囲（隕石の発生高さ・消滅ライン用）
void cls_Camera::GetViewableWorldRangeForLayer(LayerID layerID,
	float& worldLeftX, float& worldRightX,
	float& worldTopY, float& worldBottomY,
	int margin) const
{
	int gridXMin = 0, gridXMax = 0, gridYMin = 0, gridYMax = 0;

	//そのレイヤーの中央スロットの面で、映る範囲を求める
	const float planeZ = SlotToWorldZ(layerID, DepthID::Depth_Middle);
	float left = 0.0f, right = 0.0f, top = 0.0f, bottom = 0.0f;
	if (CalcVisibleWorldRectOnPlane(planeZ, left, right, top, bottom)) {
		//margin マス広げてグリッド番号に直し、ステージ範囲でクランプする
		WorldRectToGridRange(left, right, top, bottom, margin, gridXMin, gridXMax, gridYMin, gridYMax);
	}
	else {
		//交わらない視線がある（起きない想定）：安全側としてステージ全体
		gridXMin = 0;
		gridXMax = m_stageWidthInBlocks - 1;
		gridYMin = 0;
		gridYMax = m_stageHeightInBlocks - 1;
	}

	//グリッド番号→ワールド座標（中央原点）へ戻す（今の GetViewableWorldRange() と同じ戻し方）
	const float halfW = SCREEN_WIDTH * 0.5f;
	const float halfH = SCREEN_HEIGHT * 0.5f;
	worldLeftX = static_cast<float>(gridXMin) * GRID_CELL_SIZE - halfW;
	worldRightX = static_cast<float>(gridXMax) * GRID_CELL_SIZE - halfW;
	//gridYMin（画面上端）→worldTopY、gridYMax（画面下端）→worldBottomY
	worldTopY = halfH - static_cast<float>(gridYMin) * GRID_CELL_SIZE;
	worldBottomY = halfH - static_cast<float>(gridYMax) * GRID_CELL_SIZE;
}

//【第16週-M2】描画用の入口：描画3か所のカメラ行列をここに集めた（仕様書2.2節・3章）
DirectX::XMMATRIX cls_Camera::BuildRenderViewMatrix(bool isPerspective) const
{
	//透視投影：今の基準位置と今の角度で作る（角度0なら今までの XMMatrixTranslation(-x, -y, -z) と同じ）
	//【第16週-M3】画面の揺れは、ビュー行列の「後ろ」に平行移動を掛けて足す（＝ビュー空間でずらす）
	//・ビュー空間でずらすので、見下ろし角度に関係なく、画面の横・縦のずれになる（奥行き方向には動かない）
	//・マイナスなのは、揺れを「カメラが動く向き」で持っているから（カメラが右へ動く＝物は左へずれて見える）
	//・★CalcViewMatrix() には入れない★（必殺技の画面判定も使うので、入れると「映っている敵」の判定まで揺れる）
	//・揺れが (0, 0) なら、今までとまったく同じ行列になる

	//【課題】落ち影：影の描き込みの間は、光のカメラのビュー行列を返す
	//（3Dの物は全部ここを通るので、物の側の描画コードに触れずに、光から見た深さを描ける）
	if (Renderer::IsShadowPass()) {
		return Renderer::GetShadowLightView();
	}

	if (isPerspective) {
		return CalcViewMatrix(m_pos, m_pitchDegree) *
			DirectX::XMMatrixTranslation(-m_shakeOffsetPixels.x, -m_shakeOffsetPixels.y, 0.0f);
	}

	//正射影：今まで通り、XYだけずらす（Zは0。角度も入れない）
	//★正射影でカメラZを適用してはいけない★（【第13週-M2】から引き継いだ注意）
	//この行列は cls_Object::Draw() から、正射影で描くUI・背景にも使われる。
	//　UIの例：SetPos(worldX, worldY, 0.0f)
	//　　→ ビュー空間のZ ＝ 0 − (-332) ＝ 332
	//　　→ 正射影のZ範囲（ORTHO_NEAR_Z 〜 ORTHO_FAR_Z）から外れる
	//　　→ ★UI4種が全部消える★
	//UIも背景も「画面に貼り付いた絵」であり、カメラの奥行き位置に
	//影響されるべきではないため、正射影モードではカメラZを無視する
	return DirectX::XMMatrixTranslation(-m_pos.x, -m_pos.y, 0.0f);
}

//【第16週-M3】画面の揺れの合計（ピクセル）を受け取り、有限チェック → 上限（長さ）→ 倍率 の順で計算して覚える（仕様書5.3・図S-16）
void cls_Camera::SetShakeOffset(Vector2 rawPixels)
{
	//1. X・Yのどちらかが有限の数でなければ（nan・無限大）、揺らさない
	if (!std::isfinite(rawPixels.x) || !std::isfinite(rawPixels.y)) {
		m_shakeOffsetPixels = { 0.0f, 0.0f };
		return;
	}

	//2. 長さが上限を超えていたら、向きを保ったまま長さを上限にする（どの向きでも同じ強さが上限。図S-17）
	//   上限が0の時も、この式で (0, 0) になる
	Vector2 offset = rawPixels;
	const float length = std::sqrt(offset.x * offset.x + offset.y * offset.y);
	if (length > m_tuning.shakeMaxPixels && length > 0.0f) {
		const float rate = m_tuning.shakeMaxPixels / length;
		offset.x *= rate;
		offset.y *= rate;
	}

	//3. 倍率を最後に掛ける（倍率0.5なら、一番強い揺れも必ず半分になる）
	offset.x *= m_tuning.shakeScale;
	offset.y *= m_tuning.shakeScale;

	m_shakeOffsetPixels = offset;
}

void cls_Camera::SetStageSize(int widthInBlocks, int heightInBlocks)
{
	m_stageWidthInBlocks = widthInBlocks;
	m_stageHeightInBlocks = heightInBlocks;
}

void cls_Camera::GetViewableGridRange(
	int& xMin, int& xMax,
	int& yMin, int& yMax,
	int margin) const
{
	// ================================================================
	// カメラ中心(m_pos.x, m_pos.y)から見える世界座標の範囲を算出し、
	// GridSystem::SnapToGridと同じ変換式でグリッド番号に変換する
	//
	// 変換式（GridSystem.cppから流用）：
	//   gridX = floor((worldX + SCREEN_WIDTH  / 2) / GRID_CELL_SIZE)
	//   gridY = floor((-worldY + SCREEN_HEIGHT / 2) / GRID_CELL_SIZE)
	//
	// カメラ中心がm_pos.xのとき、画面に映るワールドXの範囲は
	//   [m_pos.x - SCREEN_WIDTH/2, m_pos.x + SCREEN_WIDTH/2]
	// ================================================================

	const float halfW = SCREEN_WIDTH * 0.5f;
	const float halfH = SCREEN_HEIGHT * 0.5f;

	// X方向のグリッド番号範囲
	xMin = static_cast<int>(std::floor((m_pos.x - halfW + halfW * 2.0f - halfW) / GRID_CELL_SIZE)) - margin;
	// ↑整理すると floor(m_pos.x / GRID_CELL_SIZE) - margin
	xMin = static_cast<int>(std::floor(m_pos.x / GRID_CELL_SIZE)) - margin;
	xMax = static_cast<int>(std::floor((m_pos.x + SCREEN_WIDTH) / GRID_CELL_SIZE)) + margin;

	// Y方向のグリッド番号範囲（ワールドYとグリッドYは上下反転）
	// 画面上端（worldY最大値 = m_pos.y + halfH）が yMin（グリッド番号の最小値）に対応
	yMin = static_cast<int>(std::floor(-m_pos.y / GRID_CELL_SIZE)) - margin;
	yMax = static_cast<int>(std::floor((-m_pos.y + SCREEN_HEIGHT) / GRID_CELL_SIZE)) + margin;

	// 0〜ステージサイズの範囲内にクランプ（範囲外のループを防ぐ）
	xMin = std::max(xMin, 0);
	xMax = std::min(xMax, m_stageWidthInBlocks - 1);
	yMin = std::max(yMin, 0);
	yMax = std::min(yMax, m_stageHeightInBlocks - 1);
}

void cls_Camera::GetViewableGridRange(objPos& cameraPos, int margin) const {
	int xMin = 0, xMax = 0, yMin = 0, yMax = 0;
	//位置を取得
	GetViewableGridRange(xMin, xMax, yMin, yMax, margin);
	//取得したものをobjPosに入れて返す

	cameraPos.start.x = static_cast<float>(xMin);
	cameraPos.start.y = static_cast<float>(yMin);
	cameraPos.end.x = static_cast<float>(xMax);
	cameraPos.end.y = static_cast<float>(yMax);
}

//【第13週-M2 Step10】指定したレイヤー用の描画カリング範囲を返す
void cls_Camera::GetViewableGridRangeForLayer(LayerID layerID,
	int& xMin, int& xMax, int& yMin, int& yMax) const
{
	//【第16週-M2】距離比からマージンを出す計算をやめ、視線と面の交点で求める（仕様書2.6節(1)）
	//面のZ ＝ そのレイヤーの一番奥のスロットのZ ＋ 0.5マス（ブロックの奥の面まで含める）
	//一番奥の面で求めれば、それより手前のスロットに映る範囲は全てその中に収まる
	//（見下ろし角度は上限30度まで。その範囲なら、画面上端の視線も水平より下を向かないため）
	const float planeZ = SlotToWorldZ(layerID, DepthID::Depth_Far) + GRID_CELL_SIZE * 0.5f;

	float left = 0.0f, right = 0.0f, top = 0.0f, bottom = 0.0f;
	if (!CalcVisibleWorldRectOnPlane(planeZ, left, right, top, bottom)) {
		//交わらない視線がある（起きない想定）：安全側としてステージ全体を返す
		xMin = 0;
		xMax = m_stageWidthInBlocks - 1;
		yMin = 0;
		yMax = m_stageHeightInBlocks - 1;
		return;
	}

	//★必要量より明確に大きく取る★
	//見落としやすい確認になるため、VIEWABLE_RANGE_EXTRA_MARGIN マスの余裕を持たせておく
	WorldRectToGridRange(left, right, top, bottom, VIEWABLE_RANGE_EXTRA_MARGIN, xMin, xMax, yMin, yMax);
}

void cls_Camera::SnapTo(const Vector3& targetPos)
{
	//【第13週-M2】XYのみ代入するよう変更した
	//変更前：m_targetPos = targetPos;（Vector3を丸ごと代入）
	//sceneMainGame から SnapTo(GetPlayerPos() * GRID_CELL_SIZE) が毎フレーム呼ばれるが、
	//プレイヤーの抽象座標のZは 0 のため、Vector3を丸ごと代入すると
	//★カメラZが毎フレーム 0 に上書きされる★
	//SnapTo() の責務は「プレイヤーを画面内に追う」ことであり、
	//奥行き（レイヤー）はまったく別の関心事。
	//カメラZは SetLayerZ() で別途管理する
	m_targetPos.x = targetPos.x;
	m_targetPos.y = targetPos.y;
	//Zは意図的に代入しない（SetLayerZ()の値を保持するため）

	//ステージ範囲内にクランプする
	//（ClampPos()内でm_pos = m_targetPosまで行われるので、これで反映完了）
	ClampPos();
}

//【第16週-M2】XYを目標へ1回寄せる（仕様書2.3節）
void cls_Camera::FollowTo(const Vector3& targetPos)
{
	const FollowStepResult result = CalcFollowStep(targetPos);

	//XYだけ書き換える（Zは SetLayerZ() が管理するので触らない）
	m_pos.x = result.followedPos.x;
	m_pos.y = result.followedPos.y;
	m_targetPos.x = result.clampedTarget.x;
	m_targetPos.y = result.clampedTarget.y;
}

//【第16週-M2】FollowTo() が今呼ばれたら、どこになるかを返すだけ
Vector3 cls_Camera::CalcFollowedPos(const Vector3& targetPos) const
{
	return CalcFollowStep(targetPos).followedPos;
}

//【第16週-M2】XYを1回寄せた結果を計算する（図16-21）
cls_Camera::FollowStepResult cls_Camera::CalcFollowStep(const Vector3& targetPos) const
{
	//目標をステージ範囲でクランプする（ステージサイズ未設定なら、そのまま返ってくる＝クランプ無しで追従）
	const Vector3 clampedTarget = CalcClampedPos(targetPos);

	//1軸ぶんの計算（横・縦で半減期と最大の遅れが違うだけなので、同じ手順を2回使う）
	auto followAxis = [](float current, float target, float halfLifeFrames, float maxLag) {
		//① 寄せる：新 ＝ 今 ＋ (目標 − 今) × 割合
		float next = current + (target - current) * HalfLifeToRate(halfLifeFrames);

		//② 最大の遅れ：目標から maxLag より離れていたら、maxLag の所まで引き寄せる（maxLag が0なら目標ちょうど）
		//C++17の補足：std::clamp(値, 下限, 上限) は値を範囲の中に収めて返す
		const float lag = std::clamp(target - next, -maxLag, maxLag);
		next = target - lag;

		//③ 十分近ければ目標ちょうどに揃える（いつまでも小さな端数で動き続けないように）
		if (std::fabs(target - next) < CAMERA_SNAP_EPSILON_PIXELS) {
			next = target;
		}
		return next;
	};

	FollowStepResult result;
	result.clampedTarget = clampedTarget;
	result.followedPos = m_pos; //Zは今の m_pos.z のまま
	result.followedPos.x = followAxis(m_pos.x, clampedTarget.x, m_tuning.followHalfLifeFramesX, m_tuning.followMaxLagPixelsX);
	result.followedPos.y = followAxis(m_pos.y, clampedTarget.y, m_tuning.followHalfLifeFramesY, m_tuning.followMaxLagPixelsY);
	return result;
}

//【第16週-M2】半減期（フレーム）→ 1フレームで寄せる割合
float cls_Camera::HalfLifeToRate(float halfLifeFrames)
{
	//0以下（nan はシーン側で0に補正済み）なら即座
	if (halfLifeFrames <= 0.0f) {
		return 1.0f;
	}
	return 1.0f - std::pow(0.5f, 1.0f / halfLifeFrames);
}

void cls_Camera::GetViewableWorldRange(
	float& worldLeftX, float& worldRightX,
	float& worldTopY, float& worldBottomY,
	int margin) const
{
	//まず既存の実績あるグリッド番号版を呼び、ステージ範囲内にクランプ済みの値を取得する
	int gridXMin = 0, gridXMax = 0, gridYMin = 0, gridYMax = 0;
	GetViewableGridRange(gridXMin, gridXMax, gridYMin, gridYMax, margin);

	//グリッド番号→ワールド座標（中央原点）への逆変換
	//GridSystem::GridToWorldと同じ考え方：worldX = gridX*CELL - halfW、worldY = halfH - gridY*CELL
	//（ワールドYは上が＋、グリッドYは下が＋のため、Yだけ符号が反転する）
	const float halfW = SCREEN_WIDTH * 0.5f;
	const float halfH = SCREEN_HEIGHT * 0.5f;

	worldLeftX = static_cast<float>(gridXMin) * GRID_CELL_SIZE - halfW;
	worldRightX = static_cast<float>(gridXMax) * GRID_CELL_SIZE - halfW;

	//gridYMin（画面上端）→worldTopY、gridYMax（画面下端）→worldBottomYに対応させる
	worldTopY = halfH - static_cast<float>(gridYMin) * GRID_CELL_SIZE;
	worldBottomY = halfH - static_cast<float>(gridYMax) * GRID_CELL_SIZE;
}

void cls_Camera::ClampPos()
{
	// ステージサイズが未設定の場合はクランプしない（m_pos も更新しない。今まで通り）
	if (m_stageWidthInBlocks <= 0 || m_stageHeightInBlocks <= 0) return;

	//【AL-6 13A2】計算は CalcClampedPos() へ移した（必殺技の画面判定で「今フレームのカメラXY」を求めるのに使うため）
	//ここは「計算した位置を代入する部分」だけ（挙動は変わらない）
	m_targetPos = CalcClampedPos(m_targetPos);
	m_pos = m_targetPos;
}

Vector3 cls_Camera::CalcClampedPos(Vector3 target) const
{
	//【AL-6 13A2】旧 ClampPos() の計算部分。target のXYをステージ範囲内に収めた位置を返すだけ（メンバは書き換えない）
	//Zはそのまま返す

	// ステージサイズが未設定の場合はクランプしない
	if (m_stageWidthInBlocks <= 0 || m_stageHeightInBlocks <= 0) return target;

	const float stageW = m_stageWidthInBlocks * GRID_CELL_SIZE;
	const float stageH = m_stageHeightInBlocks * GRID_CELL_SIZE;

	// .X方向クランプ（カメラX = 0のとき画面左端がステージ左端に一致）
	//=========================================
	// ☆Claude使用コード　ここから
	//=========================================
	//【第13週-M3】透視投影用のマージンぶん、可動範囲を広げる
	//
	//手前のレイヤーは拡大されて画面外へはみ出すため、
	//ステージ端でも余分にカメラを動かせるようにする。
	//正射影のシーン（エディタ・タイトル等）では
	//m_clampMargin が 0 のままなので、従来と完全に同じ挙動になる
	float camXMin = 0.0f - m_clampMarginX;
	float camXMax = (stageW - SCREEN_WIDTH) + m_clampMarginX;
	//=========================================
	// ここまで　Claude使用コード
	//=========================================
	if (camXMax < camXMin) camXMax = camXMin;

	// Y方向クランプ（カメラY = 0のとき画面上端がステージ上端に一致）
	// ワールドY軸は上が＋のため、カメラYはマイナス方向に動く
	//=========================================
	// ☆Claude使用コード　ここから
	//=========================================
	float camYMax = 0.0f + m_clampMarginY;
	float camYMin = -(stageH - SCREEN_HEIGHT) - m_clampMarginY;
	//=========================================
	// ここまで　Claude使用コード
	//=========================================
	if (camYMin > camYMax) camYMin = camYMax;

	target.x = std::clamp(target.x, camXMin, camXMax);
	target.y = std::clamp(target.y, camYMin, camYMax);
	return target;
}

//マウスが画面端からどれだけ離れているかに応じて、スクロール速度を決める
//このファイル内だけで使うのでstaticにしている
static float DecideEdgeScrollSpeed(float distanceFromEdge)
{
	//最も外側の帯（画面端から1ブロック分以内）は高速
	//マウスが画面外に出た場合はdistanceFromEdgeが負の値になるため、この条件に自然に含まれる
	if (distanceFromEdge < EDGE_SCROLL_BAND_WIDTH)
		return EDGE_SCROLL_SPEED_FAST;

	//2段目の帯（1〜2ブロック分）は低速。微調整用
	if (distanceFromEdge < EDGE_SCROLL_BAND_WIDTH * 2.0f)
		return EDGE_SCROLL_SPEED_SLOW;

	//帯の外なので停止
	return 0.0f;
}

void cls_Camera::UpdateEdgeScroll(float dt, cls_Input& input)
{
	//範囲ドラッグ中でなければ何もしない
	if (!m_EdgeScroll)
		return;

	//マウスのクライアント座標を取得する
	//GetCursorPos()＋ScreenToClient()で取っているため、ウィンドウ外でも
	//負の値やSCREEN_WIDTHを超える値がそのまま返る（画面外判定に追加処理が要らない）
	Vector2 mousePos = input.GetMousePos();

	//画面の各辺からの距離を求める（負の値＝その辺より外側にマウスがある）
	const float distLeft = mousePos.x;
	const float distRight = static_cast<float>(SCREEN_WIDTH) - mousePos.x;
	const float distTop = mousePos.y;
	const float distBottom = static_cast<float>(SCREEN_HEIGHT) - mousePos.y;

	//各辺について、帯のどこにいるかから速度を求める
	const float speedLeft = DecideEdgeScrollSpeed(distLeft);
	const float speedRight = DecideEdgeScrollSpeed(distRight);
	const float speedTop = DecideEdgeScrollSpeed(distTop);
	const float speedBottom = DecideEdgeScrollSpeed(distBottom);

	//X方向の移動量を決める（左端が優先。左右同時に成立することは画面幅的にありえない）
	float moveX = 0.0f;
	if (speedLeft > 0.0f)
		moveX -= speedLeft * dt;
	else if (speedRight > 0.0f)
		moveX += speedRight * dt;

	//Y方向の移動量を決める
	//画面座標は下が＋、ワールド座標は上が＋なので符号を反転させる
	float moveY = 0.0f;
	if (speedTop > 0.0f)
		moveY += speedTop * dt;
	else if (speedBottom > 0.0f)
		moveY -= speedBottom * dt;

	//追従目標地点を動かす（実際の反映とクランプはUpdate()末尾のClampPos()が行う）
	m_targetPos.x += moveX;
	m_targetPos.y += moveY;
}
