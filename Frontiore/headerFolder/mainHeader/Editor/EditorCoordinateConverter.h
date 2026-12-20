#pragma once
//===================================================================
// エディタ上でのマウス座標→ワールド座標変換を担当するクラス
// 【第3週-M1】マウスの画面位置を3D空間のワールド座標へ変換
//===================================================================

#include <optional>              //std::optionalを使うために必要（値があるかないかを型で表現するため）
#include <DirectXMath.h>         //DirectXの行列・ベクトル計算関連
#include "../../System/Vector.h" //自作のVector2・Vector3を使うために必要

//マウスのスクリーン座標を、指定した奥行き平面上のワールド座標へ変換するクラス
//現状カメラは完全固定・正射影のみだが、将来カメラが動く／3D的な奥行き表現になっても
//このクラスの中身（ビュー・射影行列の作り方）だけ差し替えれば対応できる設計にしている
class EditorCoordinateConverter
{
public:
	//コンストラクタ（行列をとりあえず単位行列で初期化する）
	EditorCoordinateConverter();
	//デストラクタ（特に解放するものが無いのでデフォルトのままでよい）
	~EditorCoordinateConverter() = default;

	//ビュー行列・射影行列を実際の値で組み立てる初期化関数（一度だけ呼ぶ想定）
	void Init(void);

	//マウスのスクリーン座標(screenPos)と、交点を求めたい平面のZ座標(targetPlaneZ)を受け取り、
	//ワールド座標を返す。レイと平面が交差しない場合はstd::nulloptを返す
	//[[nodiscard]]：戻り値を使わず呼び出すとコンパイラが警告を出してくれる属性（判定漏れ防止）
	[[nodiscard]] std::optional<Vector3> ScreenToWorld(const Vector2& screenPos, float targetPlaneZ) const;

private:
	//ビュー行列（現状カメラは完全固定のため、Rendererと同じく実質「単位行列」を使う）
	DirectX::XMMATRIX m_matrixView;

	//射影行列（cls_Object::Draw()内の正射影と同じ値で作る。描画結果とズレないようにするため）
	DirectX::XMMATRIX m_matrixProj;
};