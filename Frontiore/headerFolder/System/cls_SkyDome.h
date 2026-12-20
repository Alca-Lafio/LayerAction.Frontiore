#pragma once
#include <d3d11.h>        //ID3D11Buffer 等
#include <wrl/client.h>   //ComPtr（自動で解放する）

//【課題】落ち影：スカイドーム（カメラを包む空の球）
//・網目は C++ で作る（縦 kStacks × 横 kSlices の球）。色は頂点の色でグラデーション（上＝青、地平＝明るい色、下＝少しくすんだ色）
//・絵は使わない（1×1 の白い絵を貼り、頂点の色だけが出るようにする）
//・カメラの位置に付いて動くので、どれだけ歩いても空の端に着かない
//・描くのはフェーズ①（背景の代わり）。深度は使わず一番奥に描く
class cls_SkyDome
{
public:
	//網目・白い絵を作る（失敗したらログを出して描かないだけ）
	void Init(void);

	//作った物を手放す
	void Uninit(void);

	//空を描く（透視投影の時に呼ぶ。カメラの位置に付いて動く）
	void Draw(void);

	//作れているか
	bool IsReady(void) const { return m_pVertexBuffer && m_pIndexBuffer && m_pWhiteSRV; }

private:
	static constexpr int kStacks = 16;       //縦の分け方（多いほど丸い）
	static constexpr int kSlices = 32;       //横の分け方
	static constexpr float kRadius = 2400.0f; //球の半径（ピクセル。透視投影の奥の限界 3000 より内側）

	Microsoft::WRL::ComPtr<ID3D11Buffer> m_pVertexBuffer;           //頂点
	Microsoft::WRL::ComPtr<ID3D11Buffer> m_pIndexBuffer;            //三角形の並び
	Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_pWhiteSRV;   //1×1 の白い絵
	unsigned int m_indexCount = 0;                                  //三角形の頂点番号の数
};
