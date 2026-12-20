
#include "../../headerFolder/System/cls_TerrainCube.h"
#include "../../headerFolder/mainHeader/RootGameData.h" //カメラ参照用
#include "../../headerFolder/System/ConsoleLogger.h"    //警告出力用

//--------------------------------------------------------------------------------------
// 24頂点の立方体データを構築する
//--------------------------------------------------------------------------------------
//★6面すべての巻き順を「外から見て時計回り」に統一すること★
//背面カリングがDirectXのデフォルトで有効（CULL_BACK・時計回りが表）なため、
//1面でも逆にするとその面だけが見えなくなる。
//しかもカメラが正面固定のため、背面・下面の誤りは目視で発見できない。
//必ずStep10の検証（カリングなしステートへの切り替え）を行うこと。
//
//★頂点の座標範囲は -0.5 〜 +0.5（中心が原点）★
//cls_Objectの板ポリは頂点Zが0.5固定だが、これをコピーしてはならない。
//中心が原点でないと、拡大時に片側にだけ膨らみ背面法アウトラインが成立しない
void cls_TerrainCube::BuildVertexList(void)
{
	//面ごとの明るさ。陰影を無効にする場合は全て1.0にする
	const float lightTop = m_isFlatVertexColor ? 1.0f : CUBE_LIGHT_TOP;
	const float lightFront = m_isFlatVertexColor ? 1.0f : CUBE_LIGHT_FRONT;
	const float lightSide = m_isFlatVertexColor ? 1.0f : CUBE_LIGHT_SIDE;
	const float lightBack = m_isFlatVertexColor ? 1.0f : CUBE_LIGHT_BACK;
	const float lightBottom = m_isFlatVertexColor ? 1.0f : CUBE_LIGHT_BOTTOM;

	//----------------------------------------
	//正面（-Z側。カメラに一番近い面）
	//----------------------------------------
	//         x      y      z     r          g          b          a     u     v
	m_vertexList[0] = { -0.5f,  0.5f, -0.5f, lightFront, lightFront, lightFront, 1.0f, 0.0f, 0.0f }; //左上
	m_vertexList[1] = { 0.5f,  0.5f, -0.5f, lightFront, lightFront, lightFront, 1.0f, 1.0f, 0.0f }; //右上
	m_vertexList[2] = { 0.5f, -0.5f, -0.5f, lightFront, lightFront, lightFront, 1.0f, 1.0f, 1.0f }; //右下
	m_vertexList[3] = { -0.5f, -0.5f, -0.5f, lightFront, lightFront, lightFront, 1.0f, 0.0f, 1.0f }; //左下

	//----------------------------------------
	//背面（+Z側。奥を向く面）
	//----------------------------------------
	//正面と左右が反転する（外から見て時計回りにするため）
	m_vertexList[4] = { 0.5f,  0.5f,  0.5f, lightBack, lightBack, lightBack, 1.0f, 0.0f, 0.0f };
	m_vertexList[5] = { -0.5f,  0.5f,  0.5f, lightBack, lightBack, lightBack, 1.0f, 1.0f, 0.0f };
	m_vertexList[6] = { -0.5f, -0.5f,  0.5f, lightBack, lightBack, lightBack, 1.0f, 1.0f, 1.0f };
	m_vertexList[7] = { 0.5f, -0.5f,  0.5f, lightBack, lightBack, lightBack, 1.0f, 0.0f, 1.0f };

	//----------------------------------------
	//上面（+Y側）
	//----------------------------------------
	//★ワールド座標で「上」は+Y。グリッド座標（Yが小さいほど上）と混同しないこと★
	//上下を取り違えると、地面が下から光っているような不自然な絵になる
	m_vertexList[8] = { -0.5f,  0.5f,  0.5f, lightTop, lightTop, lightTop, 1.0f, 0.0f, 0.0f };
	m_vertexList[9] = { 0.5f,  0.5f,  0.5f, lightTop, lightTop, lightTop, 1.0f, 1.0f, 0.0f };
	m_vertexList[10] = { 0.5f,  0.5f, -0.5f, lightTop, lightTop, lightTop, 1.0f, 1.0f, 1.0f };
	m_vertexList[11] = { -0.5f,  0.5f, -0.5f, lightTop, lightTop, lightTop, 1.0f, 0.0f, 1.0f };

	//----------------------------------------
	//下面（-Y側）
	//----------------------------------------
	m_vertexList[12] = { -0.5f, -0.5f, -0.5f, lightBottom, lightBottom, lightBottom, 1.0f, 0.0f, 0.0f };
	m_vertexList[13] = { 0.5f, -0.5f, -0.5f, lightBottom, lightBottom, lightBottom, 1.0f, 1.0f, 0.0f };
	m_vertexList[14] = { 0.5f, -0.5f,  0.5f, lightBottom, lightBottom, lightBottom, 1.0f, 1.0f, 1.0f };
	m_vertexList[15] = { -0.5f, -0.5f,  0.5f, lightBottom, lightBottom, lightBottom, 1.0f, 0.0f, 1.0f };

	//----------------------------------------
	//右面（+X側）
	//----------------------------------------
	m_vertexList[16] = { 0.5f,  0.5f, -0.5f, lightSide, lightSide, lightSide, 1.0f, 0.0f, 0.0f };
	m_vertexList[17] = { 0.5f,  0.5f,  0.5f, lightSide, lightSide, lightSide, 1.0f, 1.0f, 0.0f };
	m_vertexList[18] = { 0.5f, -0.5f,  0.5f, lightSide, lightSide, lightSide, 1.0f, 1.0f, 1.0f };
	m_vertexList[19] = { 0.5f, -0.5f, -0.5f, lightSide, lightSide, lightSide, 1.0f, 0.0f, 1.0f };

	//----------------------------------------
	//左面（-X側）
	//----------------------------------------
	m_vertexList[20] = { -0.5f,  0.5f,  0.5f, lightSide, lightSide, lightSide, 1.0f, 0.0f, 0.0f };
	m_vertexList[21] = { -0.5f,  0.5f, -0.5f, lightSide, lightSide, lightSide, 1.0f, 1.0f, 0.0f };
	m_vertexList[22] = { -0.5f, -0.5f, -0.5f, lightSide, lightSide, lightSide, 1.0f, 1.0f, 1.0f };
	m_vertexList[23] = { -0.5f, -0.5f,  0.5f, lightSide, lightSide, lightSide, 1.0f, 0.0f, 1.0f };

	//----------------------------------------
	//インデックスを構築する
	//----------------------------------------
	//各面は4頂点（左上・右上・右下・左下）の順で定義しているので、
	//「0,1,2」「0,2,3」の2三角形に分割すれば、面ごとの巻き順がそのまま保たれる
	for (int face = 0; face < 6; ++face) {
		const unsigned short base = static_cast<unsigned short>(face * 4);
		const int idx = face * 6;

		m_indexList[idx + 0] = base + 0;
		m_indexList[idx + 1] = base + 1;
		m_indexList[idx + 2] = base + 2;

		m_indexList[idx + 3] = base + 0;
		m_indexList[idx + 4] = base + 2;
		m_indexList[idx + 5] = base + 3;
	}
}

//--------------------------------------------------------------------------------------
// 初期化
//--------------------------------------------------------------------------------------
HRESULT cls_TerrainCube::Init(const char* imgname)
{
	//頂点データを構築する
	//※SetFlatVertexColor()はInit()より前に呼ぶこと（頂点バッファは作成後に変更できないため）
	BuildVertexList();

	//頂点バッファを作成する
	D3D11_BUFFER_DESC bufferDesc = {};
	bufferDesc.ByteWidth = sizeof(m_vertexList);
	bufferDesc.Usage = D3D11_USAGE_DEFAULT;
	bufferDesc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
	bufferDesc.CPUAccessFlags = 0;
	bufferDesc.MiscFlags = 0;
	bufferDesc.StructureByteStride = 0;

	D3D11_SUBRESOURCE_DATA subResourceData = {};
	subResourceData.pSysMem = m_vertexList;
	subResourceData.SysMemPitch = 0;
	subResourceData.SysMemSlicePitch = 0;

	HRESULT hr = Renderer::GetDevice()->CreateBuffer(&bufferDesc, &subResourceData, &m_pVertexBuffer);
	if (FAILED(hr)) return hr;

	//インデックスバッファを作成する
	D3D11_BUFFER_DESC indexBufferDesc = {};
	indexBufferDesc.ByteWidth = sizeof(m_indexList);
	indexBufferDesc.Usage = D3D11_USAGE_DEFAULT;
	indexBufferDesc.BindFlags = D3D11_BIND_INDEX_BUFFER;
	indexBufferDesc.CPUAccessFlags = 0;
	indexBufferDesc.MiscFlags = 0;
	indexBufferDesc.StructureByteStride = 0;

	D3D11_SUBRESOURCE_DATA indexSubResourceData = {};
	indexSubResourceData.pSysMem = m_indexList;
	indexSubResourceData.SysMemPitch = 0;
	indexSubResourceData.SysMemSlicePitch = 0;

	hr = Renderer::GetDevice()->CreateBuffer(&indexBufferDesc, &indexSubResourceData, &m_pIndexBuffer);
	if (FAILED(hr)) return hr;

	//テクスチャ読み込み
	hr = LoadTexture(Renderer::GetDevice(), imgname, &m_pTextureView);
	if (FAILED(hr)) {
		MessageBoxW(NULL,
			ConsoleLogger::Utf8ToWide("立方体用テクスチャ読み込み失敗").c_str(),
			ConsoleLogger::Utf8ToWide("エラー").c_str(),
			MB_ICONERROR | MB_OK);
		return hr;
	}

	SetPos();
	SetSize();
	SetColor();

	return hr;
}

HRESULT cls_TerrainCube::Init(std::string imgname)
{
	return Init(imgname.c_str());
}

//--------------------------------------------------------------------------------------
// 描画
//--------------------------------------------------------------------------------------
void cls_TerrainCube::Draw()
{
	//第10週-M2：中身をまるごとDrawWithTexture()へ移した
	DrawWithTexture(m_pTextureView);
}

void cls_TerrainCube::DrawWithTexture(ID3D11ShaderResourceView* srv)
{
	//第11週-M5：全6面を、UV変換なし（単位行列）で1回で描く
	DrawWithTextureFaces(srv, 0, INDEX_COUNT_ALL, DirectX::XMMatrixIdentity());
}

//面を選んで、UV変換付きで描く（第11週-M5。M5-11）
//従来のDrawWithTexture()の中身をこちらへ移し、「どの面を・どのUV変換で」を引数にしたもの
void cls_TerrainCube::DrawWithTextureFaces(ID3D11ShaderResourceView* srv, unsigned int startIndex, unsigned int indexCount, const DirectX::XMMATRIX& uvTransform)
{
	ID3D11DeviceContext* context = Renderer::GetDeviceContext();

	//----------------------------------------
	//プリミティブトポロジをTRIANGLELISTへ切り替える
	//----------------------------------------
	//RendererDrawStart()でTRIANGLESTRIPが設定されており、全描画がストリップ前提になっている。
	//24頂点の立方体（6面が独立）はストリップでは描けないため、ここで切り替える
	context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

	//頂点バッファを設定
	UINT strides = sizeof(Vertex);
	UINT offsets = 0;
	context->IASetVertexBuffers(0, 1, &m_pVertexBuffer, &strides, &offsets);

	//インデックスバッファを設定（16bit＝unsigned short）
	context->IASetIndexBuffer(m_pIndexBuffer, DXGI_FORMAT_R16_UINT, 0);

	//使うSRVを決める、この関数の中で唯一の箇所（cls_Object::DrawWithTexture()と同じ考え方）
	//第11週-M5（M5-1）：引数→自前→Rendererの欠損用の画像（マゼンタ・黒の市松模様）の順で代替する。
	//欠損用の画像も作れていなければnullptrのまま＝画像なしで描く
	ID3D11ShaderResourceView* useSrv = (srv != nullptr) ? srv : m_pTextureView;
	if (useSrv == nullptr) {
		useSrv = Renderer::GetMissingTextureSRV();
	}

	//テクスチャをピクセルシェーダーに渡す
	//★PSSetShaderResources()の第3引数はSRVポインタの配列の先頭アドレスを受け取るため、
	//　メンバ変数ではなく、上で決めたローカル変数(&useSrv)のアドレスを渡す
	context->PSSetShaderResources(0, 1, &useSrv);

	//プロジェクション変換行列をRendererから受け取る
	DirectX::XMMATRIX matrixProj = Renderer::GetProjectionMatrix();

	//ワールド変換行列を作成
	//★立方体は回転を持たない（地形ブロックは常に軸並行のため）★
	DirectX::XMMATRIX matrixScale = DirectX::XMMatrixScaling(m_size.x, m_size.y, m_size.z);
	DirectX::XMMATRIX matrixPosition = DirectX::XMMatrixTranslation(m_pos.x, m_pos.y, m_pos.z);

	//【第16週-M2】カメラ行列は cls_Camera::BuildRenderViewMatrix() に集約した
	//（正射影のときにカメラZを無視する理由も、そちらのコメントを参照）
	const bool isPerspective = (Renderer::GetProjectionMode() == Projection_Perspective3D);

	//カメラ行列を受け取る
	DirectX::XMMATRIX matrixCamera = RootGameData::camera.BuildRenderViewMatrix(isPerspective);


	DirectX::XMMATRIX matrixWorld = matrixScale * matrixPosition * matrixCamera;

	//DirectX::XMMATRIX matrixWorld = matrixScale * matrixPosition * matrixCamera;

	//UV変換行列（第11週-M5：引数で受け取る。全面を普通に描くときは単位行列、
	//正方形になる1対の面を切り抜いて貼るときは「拡大×移動」の行列が来る）
	//頂点シェーダー側は uv = mul(uv, matrixTex) と行ベクトル×行列で掛けるため、
	//他の行列（ワールド・射影）と同じく、定数バッファへ入れる前に転置する
	const DirectX::XMMATRIX& matrixTex = uvTransform;

	//定数バッファを更新
	ConstBuffer cb = {};
	cb.matrixProj = DirectX::XMMatrixTranspose(matrixProj);
	cb.matrixWorld = DirectX::XMMatrixTranspose(matrixWorld);
	cb.matrixTex = DirectX::XMMatrixTranspose(matrixTex);
	cb.color = m_color;

	context->UpdateSubresource(Renderer::GetConstantBuffer(), 0, NULL, &cb, 0, 0);

	//インデックスを使って、指定した範囲の面だけを描く（全面なら 6面 × 2三角形 × 3頂点 = 36）
	//DrawIndexed(描くインデックス数, 開始インデックス, 頂点番号のオフセット)
	context->DrawIndexed(indexCount, startIndex, 0);

	//★UV変換の後片付けについて（不54）★
	//定数バッファのmatrixTexは、cls_Object::DrawWithTexture()・cls_CubeWireframe::Draw()・この関数の
	//いずれも「描くたびに自分の行列で書き直す」作りになっているため、ここで単位行列へ戻す処理は要らない
	//（確認済み：cls_Objectは自分のUVアニメーション行列、cls_CubeWireframeは単位行列を毎回設定している）

	//----------------------------------------
	//★プリミティブトポロジをTRIANGLESTRIPへ戻す★
	//----------------------------------------
	//戻し忘れると、この後に描かれる全てのパネル
	//（プレイヤー・敵・弾・UI・背景）が崩壊する。
	//しかも症状は「立方体は正常なのに、なぜか敵とUIだけ壊れる」という形で出るため、
	//原因が立方体クラスにあると気づけない
	context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
}

//--------------------------------------------------------------------------------------
// 終了
//--------------------------------------------------------------------------------------
void cls_TerrainCube::Uninit()
{
	SAFE_RELEASE(m_pTextureView);
	SAFE_RELEASE(m_pIndexBuffer);
	SAFE_RELEASE(m_pVertexBuffer);
}

//--------------------------------------------------------------------------------------
// 各種セッター・ゲッター
//--------------------------------------------------------------------------------------
void cls_TerrainCube::SetPos(Vector3 pos)
{
	m_pos.x = pos.x;
	m_pos.y = pos.y;
	m_pos.z = pos.z;
}

void cls_TerrainCube::SetSize(Vector3 size)
{
	m_size.x = size.x;
	m_size.y = size.y;

	//★Zスケールが0以下なら警告を出し、1マス分で代替する★
	//立方体の頂点Zは-0.5〜+0.5の範囲にあるため、0を掛けると全頂点のZが0になり、
	//潰れて板になる。しかし板ポリとして正常に描画されるため
	//「なんか立体に見えないな」で終わってしまい、原因に気づけない。
	//渡し忘れた瞬間にコンソールへ出るようにしておく
#ifdef _DEBUG
	if (size.z <= 0.0f) {
		ConsoleLogger::LogF("[cls_TerrainCube] SetSize()のZ成分が{}です。立方体が潰れるため、GRID_CELL_SIZEで代替しました。", size.z);
		m_size.z = GRID_CELL_SIZE;
		return;
	}
#endif

	m_size.z = (size.z > 0.0f) ? size.z : GRID_CELL_SIZE;
}

void cls_TerrainCube::SetColor(Vector4 color)
{
	m_color.x = color.r;
	m_color.y = color.g;
	m_color.z = color.b;
	m_color.w = color.a;
}

Vector3 cls_TerrainCube::GetPos(void) const
{
	return MakeFloat3(m_pos.x, m_pos.y, m_pos.z);
}

Vector3 cls_TerrainCube::GetSize(void) const
{
	return MakeFloat3(m_size.x, m_size.y, m_size.z);
}
