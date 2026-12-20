#pragma once
#include "Vector.h"
#include <string>

#include "Renderer.h"     //Vertex構造体、ConstBuffer、SAFE_RELEASE
#include "Texture.h"      //テクスチャ読み込み
#include "constantFile.h" //GRID_CELL_SIZE


//立方体の12辺を線分として描画するクラス（第13週-M3）
//
//★用途：アクティブレイヤーより手前にあるレイヤーの表示★
//
//手前のレイヤーに地形が置かれていると、プレイヤーが完全に隠れてしまう。
//本作はマリオメーカーオマージュであり、フリービルドモードでは
//プレイヤーが好きなところに好きな物を置けるため、
//「手前に邪魔な物を置かない」というレベルデザインでの回避が使えない。
//プレイヤーが最悪の配置をしても破綻しないことを、技術側で担保する必要がある。
//
//対処として「中身を描かず、輪郭線だけ描く」方式を採る。
//　・中身を描かないので遮蔽が消える
//　・枠が残るので地形の形が読める
//
//★背面法（cls_TerrainCubeの殻）は使えない★
//背面法は「殻を描いた上に本体を重ねる」ことで初めて輪郭になる。
//本体を描かない手前レイヤーでは、殻の黒い塊がそのまま残ってしまい、
//遮蔽を消すどころか悪化させる。
//
//★線の太さは1ピクセル固定★
//DirectX11の仕様上、ラインの太さは指定できない。
//ただし手前レイヤーは「そこに何があるか分かればいい」補助表示であり、
//細い方がむしろ望ましい（太いとアクティブレイヤーが見づらくなる）
class cls_CubeWireframe {

public:
	//初期化。シグネチャは cls_Object / cls_TerrainCube と同じ形にしている
	HRESULT Init(const char* imgname);
	HRESULT Init(std::string imgname);

	//描画
	void Draw();

	//終了
	void Uninit();

	//座標をセットする（ピクセル単位）
	void SetPos(Vector3 pos = { 0.0f, 0.0f, 0.0f });

	//大きさをセットする（ピクセル単位）
	//★Z成分に必ず非0の値を渡すこと★
	//頂点Zが -0.5〜+0.5 の範囲にあるため、0を掛けると立方体が潰れて平面になる
	void SetSize(Vector3 size = { GRID_CELL_SIZE, GRID_CELL_SIZE, GRID_CELL_SIZE });

	//色をセットする（定数バッファ経由）
	void SetColor(Vector4 color = { 1.0f, 1.0f, 1.0f, 1.0f });

private:
	//頂点データを構築する（Init()から呼ばれる）
	void BuildVertexList(void);

	//24頂点（12辺 × 2端点）
	//★三角形ではなく線分として描くため、インデックスバッファは持たない★
	//頂点を2つずつペアで読んで、そのまま線分になる
	Vertex m_vertexList[24] = {};

	//座標（ピクセル単位）
	DirectX::XMFLOAT3 m_pos = { 0.0f, 0.0f, 0.0f };

	//大きさ（ピクセル単位）
	DirectX::XMFLOAT3 m_size = { GRID_CELL_SIZE, GRID_CELL_SIZE, GRID_CELL_SIZE };

	//色（定数バッファへ渡す）
	DirectX::XMFLOAT4 m_color = { 1.0f, 1.0f, 1.0f, 1.0f };

	//頂点バッファ
	ID3D11Buffer* m_pVertexBuffer = nullptr;

	//テクスチャ用変数
	ID3D11ShaderResourceView* m_pTextureView = nullptr;
};
