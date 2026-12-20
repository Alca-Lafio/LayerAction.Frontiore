
#include "../../headerFolder/System/cls_CubeWireframe.h"
#include "../../headerFolder/mainHeader/RootGameData.h" //カメラ参照用
#include "../../headerFolder/System/ConsoleLogger.h"    //警告出力用

//--------------------------------------------------------------------------------------
// 立方体の12辺を、線分として構築する
//--------------------------------------------------------------------------------------
//★頂点の座標範囲は -0.5 〜 +0.5（立方体の中心が原点）★
//cls_TerrainCube と同じ基準にしておくことで、同じ SetPos / SetSize で
//ぴったり重なる位置に描ける
//
//立方体の8つの角を、以下の番号で扱う
//
//        4 ────── 5        奥（+Z）
//       /|        /|
//      0 ────── 1 |
//      | 7 ─────|─ 6
//      |/        |/
//      3 ────── 2         手前（-Z）
//
//  0: 左上手前  1: 右上手前  2: 右下手前  3: 左下手前
//  4: 左上奥    5: 右上奥    6: 右下奥    7: 左下奥
void cls_CubeWireframe::BuildVertexList(void)
{
	//8つの角の座標を、先に定義しておく
	const DirectX::XMFLOAT3 corner[8] = {
		{ -0.5f,  0.5f, -0.5f }, //0: 左上手前
		{  0.5f,  0.5f, -0.5f }, //1: 右上手前
		{  0.5f, -0.5f, -0.5f }, //2: 右下手前
		{ -0.5f, -0.5f, -0.5f }, //3: 左下手前
		{ -0.5f,  0.5f,  0.5f }, //4: 左上奥
		{  0.5f,  0.5f,  0.5f }, //5: 右上奥
		{  0.5f, -0.5f,  0.5f }, //6: 右下奥
		{ -0.5f, -0.5f,  0.5f }, //7: 左下奥
	};

	//12本の辺を、どの角とどの角を結ぶかで定義する
	//　手前の面：4本、奥の面：4本、手前と奥をつなぐ：4本
	const int edge[12][2] = {
		//手前の面の4辺
		{ 0, 1 }, { 1, 2 }, { 2, 3 }, { 3, 0 },
		//奥の面の4辺
		{ 4, 5 }, { 5, 6 }, { 6, 7 }, { 7, 4 },
		//手前と奥をつなぐ4辺
		{ 0, 4 }, { 1, 5 }, { 2, 6 }, { 3, 7 },
	};

	//12本の辺を、24頂点（2頂点ずつのペア）として展開する
	for (int i = 0; i < 12; i++) {

		const int startCorner = edge[i][0];
		const int endCorner = edge[i][1];

		//線分の始点
		m_vertexList[i * 2 + 0] = {
			corner[startCorner].x, corner[startCorner].y, corner[startCorner].z,
			1.0f, 1.0f, 1.0f, 1.0f, //頂点カラーは全て1.0（色は定数バッファで決める）
			0.0f, 0.0f              //UVは使わない（PANEL_PATHは1×1の純白のため）
		};

		//線分の終点
		m_vertexList[i * 2 + 1] = {
			corner[endCorner].x, corner[endCorner].y, corner[endCorner].z,
			1.0f, 1.0f, 1.0f, 1.0f,
			0.0f, 0.0f
		};
	}
}

//--------------------------------------------------------------------------------------
// 初期化
//--------------------------------------------------------------------------------------
HRESULT cls_CubeWireframe::Init(const char* imgname)
{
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

	//テクスチャ読み込み
	//★PANEL_PATH（1×1・純白・不透明）を使う★
	//線の色は定数バッファで決めるため、テクスチャは純白であればよい
	hr = LoadTexture(Renderer::GetDevice(), imgname, &m_pTextureView);
	if (FAILED(hr)) {
		MessageBoxW(NULL,
			ConsoleLogger::Utf8ToWide("ワイヤーフレーム用テクスチャ読み込み失敗").c_str(),
			ConsoleLogger::Utf8ToWide("エラー").c_str(),
			MB_ICONERROR | MB_OK);
		return hr;
	}

	SetPos();
	SetSize();
	SetColor();

	return hr;
}

HRESULT cls_CubeWireframe::Init(std::string imgname)
{
	return Init(imgname.c_str());
}

//--------------------------------------------------------------------------------------
// 描画
//--------------------------------------------------------------------------------------
void cls_CubeWireframe::Draw()
{
	ID3D11DeviceContext* context = Renderer::GetDeviceContext();

	//----------------------------------------
	//プリミティブトポロジを LINELIST へ切り替える
	//----------------------------------------
	//RendererDrawStart() で TRIANGLESTRIP が設定されているため、
	//線分として描くには切り替えが必要。
	//LINELIST は「頂点を2つずつペアで読んで、それぞれを線分にする」トポロジ
	context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_LINELIST);

	//頂点バッファを設定
	UINT strides = sizeof(Vertex);
	UINT offsets = 0;
	context->IASetVertexBuffers(0, 1, &m_pVertexBuffer, &strides, &offsets);

	//テクスチャをピクセルシェーダーに渡す
	context->PSSetShaderResources(0, 1, &m_pTextureView);

	//プロジェクション変換行列をRendererから受け取る
	DirectX::XMMATRIX matrixProj = Renderer::GetProjectionMatrix();

	//ワールド変換行列を作成（立方体と同じく回転は持たない）
	DirectX::XMMATRIX matrixScale = DirectX::XMMatrixScaling(m_size.x, m_size.y, m_size.z);
	DirectX::XMMATRIX matrixPosition = DirectX::XMMatrixTranslation(m_pos.x, m_pos.y, m_pos.z);

	//【第16週-M2】カメラ行列は cls_Camera::BuildRenderViewMatrix() に集約した
	//（cls_Object::Draw() / cls_TerrainCube::DrawWithTextureFaces() と同じ。正射影のときはカメラZを無視する）
	const bool isPerspective = (Renderer::GetProjectionMode() == Projection_Perspective3D);

	DirectX::XMMATRIX matrixCamera = RootGameData::camera.BuildRenderViewMatrix(isPerspective);

	DirectX::XMMATRIX matrixWorld = matrixScale * matrixPosition * matrixCamera;

	//UV変換行列は使わないため単位行列を渡す
	DirectX::XMMATRIX matrixTex = DirectX::XMMatrixIdentity();

	//定数バッファを更新
	ConstBuffer cb = {};
	cb.matrixProj = DirectX::XMMatrixTranspose(matrixProj);
	cb.matrixWorld = DirectX::XMMatrixTranspose(matrixWorld);
	cb.matrixTex = DirectX::XMMatrixTranspose(matrixTex);
	cb.color = m_color;

	context->UpdateSubresource(Renderer::GetConstantBuffer(), 0, NULL, &cb, 0, 0);

	//24頂点（12辺 × 2端点）を線分として描画する
	//★インデックスバッファは使わない★
	//頂点を頭から2つずつ読むだけで、そのまま12本の線分になるため
	context->Draw(24, 0);

	//----------------------------------------
	//★プリミティブトポロジを TRIANGLESTRIP へ戻す★
	//----------------------------------------
	//戻し忘れると、この後に描かれる全てのパネル
	//（プレイヤー・敵・弾・UI・背景）が崩壊する
	context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
}

//--------------------------------------------------------------------------------------
// 終了
//--------------------------------------------------------------------------------------
void cls_CubeWireframe::Uninit()
{
	SAFE_RELEASE(m_pTextureView);
	SAFE_RELEASE(m_pVertexBuffer);
}

//--------------------------------------------------------------------------------------
// 各種セッター
//--------------------------------------------------------------------------------------
void cls_CubeWireframe::SetPos(Vector3 pos)
{
	m_pos.x = pos.x;
	m_pos.y = pos.y;
	m_pos.z = pos.z;
}

void cls_CubeWireframe::SetSize(Vector3 size)
{
	m_size.x = size.x;
	m_size.y = size.y;

	//Zスケールが0以下なら、1マス分で代替する（cls_TerrainCubeと同じ防御）
#ifdef _DEBUG
	if (size.z <= 0.0f) {
		ConsoleLogger::LogF("[cls_CubeWireframe] SetSize()のZ成分が{}です。GRID_CELL_SIZEで代替しました。", size.z);
		m_size.z = GRID_CELL_SIZE;
		return;
	}
#endif

	m_size.z = (size.z > 0.0f) ? size.z : GRID_CELL_SIZE;
}

void cls_CubeWireframe::SetColor(Vector4 color)
{
	m_color.x = color.r;
	m_color.y = color.g;
	m_color.z = color.b;
	m_color.w = color.a;
}
