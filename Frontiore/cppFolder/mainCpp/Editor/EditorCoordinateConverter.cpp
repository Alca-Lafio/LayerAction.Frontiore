#include "../../../headerFolder/mainHeader/Editor/EditorCoordinateConverter.h"
#include "../../../headerFolder/System/constantFile.h" //SCREEN_WIDTH, SCREEN_HEIGHTを使うために必要
#include <cmath> //std::absを使うために必要

//コンストラクタ：メンバー変数をとりあえず単位行列で初期化しておく
EditorCoordinateConverter::EditorCoordinateConverter()
	: m_matrixView(DirectX::XMMatrixIdentity())
	, m_matrixProj(DirectX::XMMatrixIdentity())
{
}

//ビュー行列・射影行列を実際の値で組み立てる
void EditorCoordinateConverter::Init(void)
{
	//ビュー行列：現状Renderer側にもカメラの視点変換（LookAt等）が存在しない＝実質固定のため、
	//ここでも単位行列のままにしておき、描画側と挙動を完全に一致させる
	m_matrixView = DirectX::XMMatrixIdentity();

	//射影行列：cls_Object::Draw()内で使われている正射影と全く同じ値で作る
	//（ここの値が描画側とズレると「見た目の位置」と「変換で求まる位置」がズレてしまう）
	//ニア・ファークリップ面を名前付き定数から取得するよう変更（第13週-M1）
	//Renderer::GetProjectionMatrix() と同じ定数を参照することで、
	//片方だけ変更してマウスのクリック位置がズレる事故を防ぐ
	//（XMVector3Unprojectに行列を直接渡す必要があるため、行列の自前保持は維持する）
	m_matrixProj = DirectX::XMMatrixOrthographicLH(
		static_cast<float>(SCREEN_WIDTH),
		static_cast<float>(SCREEN_HEIGHT),
		ORTHO_NEAR_Z,
		ORTHO_FAR_Z
	);
}

//マウスのスクリーン座標→ワールド座標への変換本体
std::optional<Vector3> EditorCoordinateConverter::ScreenToWorld(const Vector2& screenPos, float targetPlaneZ) const
{
	//ワールド行列：ここではオブジェクト固有の変形は考えないため単位行列を渡す
	DirectX::XMMATRIX matWorld = DirectX::XMMatrixIdentity();

	//Unprojectする際の深度値の範囲：0.0が手前側、1.0が奥側（D3Dの標準的な深度範囲）
	constexpr float DEPTH_NEAR = 0.0f;
	constexpr float DEPTH_FAR = 1.0f;

	//スクリーン座標＋手前側の深度をひとまとめにする
	DirectX::XMVECTOR screenNear = DirectX::XMVectorSet(screenPos.x, screenPos.y, DEPTH_NEAR, 0.0f);
	//スクリーン座標＋奥側の深度をひとまとめにする
	DirectX::XMVECTOR screenFar = DirectX::XMVectorSet(screenPos.x, screenPos.y, DEPTH_FAR, 0.0f);

	//手前側をワールド座標へ変換（これがレイの始点になる）
	DirectX::XMVECTOR worldNearV = DirectX::XMVector3Unproject(
		screenNear,
		0.0f, 0.0f,                                //ビューポート開始位置（左上原点）
		static_cast<float>(SCREEN_WIDTH),          //ビューポート幅
		static_cast<float>(SCREEN_HEIGHT),         //ビューポート高さ
		0.0f, 1.0f,                                //ビューポートの深度範囲(MinZ, MaxZ)
		m_matrixProj, m_matrixView, matWorld
	);

	//奥側をワールド座標へ変換（これがレイの通過点になる）
	DirectX::XMVECTOR worldFarV = DirectX::XMVector3Unproject(
		screenFar,
		0.0f, 0.0f,
		static_cast<float>(SCREEN_WIDTH),
		static_cast<float>(SCREEN_HEIGHT),
		0.0f, 1.0f,
		m_matrixProj, m_matrixView, matWorld
	);

	//XMVECTOR→XMFLOAT3へ変換（x, y, zの成分に直接アクセスできるようにするため）
	DirectX::XMFLOAT3 worldNear, worldFar;
	DirectX::XMStoreFloat3(&worldNear, worldNearV);
	DirectX::XMStoreFloat3(&worldFar, worldFarV);

	//レイの方向ベクトル（始点→通過点）を計算
	Vector3 rayDir = {
		worldFar.x - worldNear.x,
		worldFar.y - worldNear.y,
		worldFar.z - worldNear.z
	};

	//レイのZ方向成分がほぼ0＝対象平面とレイが平行＝交点が求まらないので失敗扱いにする
	if (std::abs(rayDir.z) < VECTOR_EPSILON)
	{
		return std::nullopt;
	}

	//レイの始点から、対象平面(targetPlaneZ)まで進む割合(t)を計算
	float t = (targetPlaneZ - worldNear.z) / rayDir.z;

	//始点からt倍進んだ位置が、求めたいワールド座標になる
	Vector3 result = {
		worldNear.x + rayDir.x * t,
		worldNear.y + rayDir.y * t,
		targetPlaneZ //Zは指定した平面の値そのまま
	};

	return result;
}