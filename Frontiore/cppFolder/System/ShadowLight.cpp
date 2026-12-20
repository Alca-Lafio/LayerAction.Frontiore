#include "../../headerFolder/System/ShadowLight.h"
#include "../../headerFolder/System/cls_Camera.h"    //ゲームのカメラ（見ている所・ビュー行列）
#include "../../headerFolder/System/constantFile.h"  //CAMERA_LAYER_DISTANCE
#include "imgui/imgui.h"                              //Debug の窓
#include "../../headerFolder/System/ToolUi.h"        //【ツールの共通の土台】説明・幅の部品
#include <algorithm>                                  //std::clamp
#include <cmath>                                      //std::floor

namespace ShadowLight
{
	//--------------------------------------------------------------------------------------
	// 今の値（関数の中の static：初めて呼ばれた時に1回だけ作られる）
	//--------------------------------------------------------------------------------------
	Settings& Get(void)
	{
		static Settings s_settings;
		return s_settings;
	}

	//--------------------------------------------------------------------------------------
	// このフレームの光のカメラと、影を受ける時の行列を作る
	//--------------------------------------------------------------------------------------
	void BuildMatrices(const cls_Camera& camera, DirectX::XMMATRIX& outLightView, DirectX::XMMATRIX& outLightProj, DirectX::XMMATRIX& outViewToLight)
	{
		using namespace DirectX;
		const Settings& s = Get();

		//1. 光の進む向き（下向き＋奥向き。角度は窓で変えた値を、真上・真横にならないように丸めて使う）
		const float elevation = XMConvertToRadians(std::clamp(s.elevationDeg, 20.0f, 85.0f));
		const float yaw = XMConvertToRadians(std::clamp(s.yawDeg, -60.0f, 60.0f));
		const XMVECTOR lightDir = XMVector3Normalize(XMVectorSet(
			std::sin(yaw) * std::cos(elevation), //横（＋で右へ進む）
			-std::sin(elevation),                //下へ進む
			std::cos(yaw) * std::cos(elevation), //奥へ進む（画面の手前から奥へ影が伸びる）
			0.0f));

		//2. 向きだけの行列（光の向きを「前」にする。位置は 4. で決める）
		const XMMATRIX matrixRotate = XMMatrixLookToLH(XMVectorZero(), lightDir, XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f));

		//3. 光のカメラの中心＝ゲームのカメラが見ている所（基準位置から、今のレイヤーまでの距離だけ奥）
		const Vector3 basePos = camera.GetPos();
		const XMVECTOR target = XMVectorSet(basePos.x, basePos.y, basePos.z + CAMERA_LAYER_DISTANCE, 1.0f);

		//4. 中心を光の向きで見た位置にし、シャドウマップの1ドット単位にそろえる
		//　（カメラが少し動くたびに影の縁がチラチラ揺れるのを防ぐ。1ドットより細かく動かさない）
		XMFLOAT3 center;
		XMStoreFloat3(&center, XMVector3TransformCoord(target, matrixRotate));
		const float texelWorld = s.areaSize / static_cast<float>(Renderer::GetShadowMapSize());
		center.x = std::floor(center.x / texelWorld) * texelWorld;
		center.y = std::floor(center.y / texelWorld) * texelWorld;

		//5. ビュー行列：向きを合わせてから、中心が真ん中・光のカメラが distance だけ手前に来るようにずらす
		outLightView = matrixRotate * XMMatrixTranslation(-center.x, -center.y, -(center.z - s.distance));

		//6. 正射影：縦横 areaSize、奥行きは中心の前後 distance ずつ（光は平行なので、遠くても大きさが変わらない）
		outLightProj = XMMatrixOrthographicLH(s.areaSize, s.areaSize, 1.0f, s.distance * 2.0f);

		//7. 影を受ける時の行列：カメラから見た位置 →（カメラの逆）→ ワールド → 光のカメラ → 光の正射影
		//　★描き込みの前に呼ぶので、BuildRenderViewMatrix() はまだゲームのカメラ（揺れ込み）を返す★
		const XMMATRIX cameraView = camera.BuildRenderViewMatrix(true);
		outViewToLight = XMMatrixInverse(nullptr, cameraView) * outLightView * outLightProj;
	}

	//--------------------------------------------------------------------------------------
	//【エディタの影の目安】光が1下へ進む間の横の進み（BuildMatrices() と同じ向き・同じ丸め方で求める）
	//--------------------------------------------------------------------------------------
	float HorizontalShiftPerDrop(void)
	{
		const Settings& s = Get();
		const float elevation = DirectX::XMConvertToRadians(std::clamp(s.elevationDeg, 20.0f, 85.0f));
		const float yaw = DirectX::XMConvertToRadians(std::clamp(s.yawDeg, -60.0f, 60.0f));
		//光の向き（横 sin(yaw)cos(elev)・下 sin(elev)）の、横 ÷ 下
		return std::sin(yaw) * std::cos(elevation) / std::sin(elevation);
	}

	//--------------------------------------------------------------------------------------
	// 影を受ける時にピクセルシェーダーへ送る値
	//--------------------------------------------------------------------------------------
	ShadowReceiveParams MakeReceiveParams(void)
	{
		const Settings& s = Get();
		ShadowReceiveParams p;
		p.enabled = s.shadowEnabled ? 1.0f : 0.0f;
		p.bias = s.bias;
		p.darkness = s.darkness;
		p.pcfRadius = static_cast<float>(std::clamp(s.pcfRadius, 0, 3)); //7×7 まで（それより広いと重くなる）
		p.texelSize = 1.0f / static_cast<float>(Renderer::GetShadowMapSize());
		return p;
	}

	//--------------------------------------------------------------------------------------
	//【ツールの共通の土台】Debug の窓「開発用の調整」の「影」タブ
	//--------------------------------------------------------------------------------------
	void DrawShadowTab(void)
	{
#ifdef _DEBUG
		Settings& s = Get();

		//ここでできること（U5）
		ToolUi::TabLead("本編の影を、その場で調整する", "値は保存されない。Release では初期値のまま。");

		//影に使う物が作れていない時だけ、赤い注意を出す
		if (!Renderer::IsShadowAvailable()) {
			ImGui::TextColored(ImVec4(1.0f, 0.5f, 0.4f, 1.0f), "影に使う物が作れていません（ログを確認）");
		}

		//よく使う物
		ImGui::Checkbox("影を出す", &s.shadowEnabled);
		ImGui::SliderFloat("影の明るさ", &s.darkness, 0.0f, 1.0f, "%.2f");
		ToolUi::ItemHelp("影の中の明るさ。0 で真っ黒、1 で影が見えなくなる。");

		//めったに使わない物（U2：最初は閉じている）
		if (ImGui::CollapsingHeader("詳しい設定")) {
			ImGui::SliderInt("ぼかし", &s.pcfRadius, 0, 3, s.pcfRadius == 0 ? "0：くっきり" : "%d");
			ToolUi::HelpMarker("影の縁をぼかす広さ。0 はくっきり（授業で習った作り方と同じ）。1 は 3×3、2 は 5×5 の点で平均する（PCF という方法）。");
			ImGui::SliderFloat("ずれの補正", &s.bias, 0.0f, 0.01f, "%.4f");
			ToolUi::HelpMarker("比べる深さを少し手前に寄せる量（バイアス）。小さすぎると物の表面に縞模様が出て（シャドウアクネ）、大きすぎると影が足元から浮く。");
			ImGui::Checkbox("シャドウマップを見る", &s.showShadowMap);
			ToolUi::HelpMarker("光から見た深さの絵。赤いほど光から遠い。黒っぽい所に物がある。");
			if (s.showShadowMap && Renderer::GetShadowMapSRV() != nullptr) {
				//画像の指定はSRVのポインタを整数にして渡す（sceneEditor の ImGui::Image() と同じ約束）。大きさは文字 11 個分の正方形
				const float side = ToolUi::Em(11.0f);
				ImGui::Image((ImTextureID)(intptr_t)Renderer::GetShadowMapSRV(), ImVec2(side, side));
			}
		}
#endif
	}

	//--------------------------------------------------------------------------------------
	//【ツールの共通の土台】「光」タブ
	//--------------------------------------------------------------------------------------
	void DrawLightTab(void)
	{
#ifdef _DEBUG
		Settings& s = Get();

		ToolUi::TabLead("影を落とす光の向きを調整する");

		//単位はラベルでなく値の方に付ける（24px でも窓の幅に収めるため）
		ImGui::SliderFloat("光の高さ", &s.elevationDeg, 20.0f, 85.0f, "%.0f度");
		ToolUi::ItemHelp("地面からの角度。90 で真上。小さいほど影が長く伸びる。");
		ImGui::SliderFloat("光の横の向き", &s.yawDeg, -60.0f, 60.0f, "%.0f度");
		ToolUi::ItemHelp("0 で真っすぐ奥へ。プラスで右寄り。");

		if (ImGui::CollapsingHeader("詳しい設定")) {
			ImGui::SliderFloat("光の範囲", &s.areaSize, 1200.0f, 5000.0f, "%.0f px");
			ToolUi::HelpMarker("影を計算する広さ（ピクセル）。広いほど遠くまで影が出るが、影の粒が粗くなる。");
		}
#endif
	}

	//--------------------------------------------------------------------------------------
	//【ツールの共通の土台】「空」タブ
	//--------------------------------------------------------------------------------------
	void DrawSkyTab(void)
	{
#ifdef _DEBUG
		Settings& s = Get();

		ToolUi::TabLead("背景の空の出し方を切り替える");

		ImGui::Checkbox("スカイドーム", &s.skyDomeEnabled);
		ToolUi::ItemHelp("3D の空を出す。切ると今までの 2D の背景になる。");
#endif
	}
}
