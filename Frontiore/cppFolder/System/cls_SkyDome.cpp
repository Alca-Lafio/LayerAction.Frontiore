#include "../../headerFolder/System/cls_SkyDome.h"
#include "../../headerFolder/System/Renderer.h"         //Vertex・ConstBuffer・デバイス
#include "../../headerFolder/System/ConsoleLogger.h"    //失敗した時のログ
#include "../../headerFolder/mainHeader/RootGameData.h" //ゲームのカメラ
#include <vector>
#include <cmath>
#include <algorithm>

namespace
{
	//高さ（-1 下 ～ 0 地平 ～ 1 真上）から空の色を決める
	//上は濃い青 → 地平は白に近い水色 → 下は少しくすんだ青（地面の下が真っ黒にならないように）
	void SkyColor(float height, float& r, float& g, float& b)
	{
		if (height >= 0.0f) {
			//地平 → 真上：明るい水色から濃い青へ（上ほど早く青くなるように、高さを少し持ち上げる）
			const float t = std::pow(height, 0.6f);
			r = 0.80f + (0.22f - 0.80f) * t;
			g = 0.90f + (0.45f - 0.90f) * t;
			b = 1.00f + (0.88f - 1.00f) * t;
		}
		else {
			//地平 → 真下：明るい水色から、くすんだ青へ
			const float t = (std::min)(-height * 2.0f, 1.0f); //（）で囲むのは、Windows の min マクロとぶつからないようにするため
			r = 0.80f + (0.45f - 0.80f) * t;
			g = 0.90f + (0.55f - 0.90f) * t;
			b = 1.00f + (0.70f - 1.00f) * t;
		}
	}
}

//--------------------------------------------------------------------------------------
// 網目・白い絵を作る
//--------------------------------------------------------------------------------------
void cls_SkyDome::Init(void)
{
	//二重に作らないよう、前に作った物があれば先に手放す（GetAddressOf() は前の中身を解放しないため）
	Uninit();

	ID3D11Device* device = Renderer::GetDevice();
	if (device == nullptr) {
		return;
	}

	//1. 頂点：縦（緯度）kStacks+1 段 × 横（経度）kSlices+1 列の点を、半径1の球の上に並べる
	std::vector<Vertex> vertices;
	vertices.reserve((kStacks + 1) * (kSlices + 1));
	const float pi = 3.14159265f;
	for (int i = 0; i <= kStacks; ++i) {
		const float phi = pi * static_cast<float>(i) / kStacks; //0＝真上 ～ π＝真下
		const float y = std::cos(phi);                           //高さ（1 ～ -1）
		const float ring = std::sin(phi);                        //その高さの輪の半径
		for (int j = 0; j <= kSlices; ++j) {
			const float theta = 2.0f * pi * static_cast<float>(j) / kSlices;
			Vertex v{};
			v.x = ring * std::cos(theta);
			v.y = y;
			v.z = ring * std::sin(theta);
			SkyColor(y, v.r, v.g, v.b); //高さで色を決める
			v.a = 1.0f;
			v.u = static_cast<float>(j) / kSlices;
			v.v = static_cast<float>(i) / kStacks;
			vertices.push_back(v);
		}
	}

	//2. 三角形の並び：隣り合う4点の四角を、三角形2つに分ける（内側から見るのでカリングは描く時に切る）
	std::vector<unsigned short> indices;
	indices.reserve(kStacks * kSlices * 6);
	for (int i = 0; i < kStacks; ++i) {
		for (int j = 0; j < kSlices; ++j) {
			const unsigned short a = static_cast<unsigned short>(i * (kSlices + 1) + j);
			const unsigned short b = static_cast<unsigned short>(a + kSlices + 1);
			indices.push_back(a); indices.push_back(b); indices.push_back(static_cast<unsigned short>(a + 1));
			indices.push_back(static_cast<unsigned short>(a + 1)); indices.push_back(b); indices.push_back(static_cast<unsigned short>(b + 1));
		}
	}
	m_indexCount = static_cast<unsigned int>(indices.size());

	//3. 頂点バッファ・インデックスバッファを作る（中身は変えないので IMMUTABLE）
	D3D11_BUFFER_DESC desc = {};
	desc.Usage = D3D11_USAGE_IMMUTABLE;
	desc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
	desc.ByteWidth = static_cast<UINT>(sizeof(Vertex) * vertices.size());
	D3D11_SUBRESOURCE_DATA data = {};
	data.pSysMem = vertices.data();
	HRESULT hr = device->CreateBuffer(&desc, &data, m_pVertexBuffer.GetAddressOf());
	if (FAILED(hr)) { ConsoleLogger::Log("[SkyDome] 頂点バッファを作れませんでした（空は出ません）"); Uninit(); return; }

	desc.BindFlags = D3D11_BIND_INDEX_BUFFER;
	desc.ByteWidth = static_cast<UINT>(sizeof(unsigned short) * indices.size());
	data.pSysMem = indices.data();
	hr = device->CreateBuffer(&desc, &data, m_pIndexBuffer.GetAddressOf());
	if (FAILED(hr)) { ConsoleLogger::Log("[SkyDome] インデックスバッファを作れませんでした（空は出ません）"); Uninit(); return; }

	//4. 1×1 の白い絵（テクスチャ×頂点の色 のシェーダーで、頂点の色だけが出るようにする）
	const unsigned int white = 0xFFFFFFFF;
	D3D11_TEXTURE2D_DESC texDesc = {};
	texDesc.Width = 1;
	texDesc.Height = 1;
	texDesc.MipLevels = 1;
	texDesc.ArraySize = 1;
	texDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	texDesc.SampleDesc.Count = 1;
	texDesc.Usage = D3D11_USAGE_IMMUTABLE;
	texDesc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
	D3D11_SUBRESOURCE_DATA texData = {};
	texData.pSysMem = &white;
	texData.SysMemPitch = 4;
	Microsoft::WRL::ComPtr<ID3D11Texture2D> texture;
	hr = device->CreateTexture2D(&texDesc, &texData, texture.GetAddressOf());
	if (SUCCEEDED(hr)) hr = device->CreateShaderResourceView(texture.Get(), nullptr, m_pWhiteSRV.GetAddressOf());
	if (FAILED(hr)) { ConsoleLogger::Log("[SkyDome] 白い絵を作れませんでした（空は出ません）"); Uninit(); return; }
}

//--------------------------------------------------------------------------------------
// 作った物を手放す（ComPtr なので Reset() で解放される）
//--------------------------------------------------------------------------------------
void cls_SkyDome::Uninit(void)
{
	m_pVertexBuffer.Reset();
	m_pIndexBuffer.Reset();
	m_pWhiteSRV.Reset();
	m_indexCount = 0;
}

//--------------------------------------------------------------------------------------
// 空を描く
//--------------------------------------------------------------------------------------
void cls_SkyDome::Draw(void)
{
	if (!IsReady()) {
		return;
	}
	ID3D11DeviceContext* context = Renderer::GetDeviceContext();

	//1. 球の置き方：半径 kRadius に広げ、カメラの基準位置に置く（カメラに付いて動く）→ ゲームのカメラ
	const Vector3 cameraPos = RootGameData::camera.GetPos();
	const DirectX::XMMATRIX matrixWorld =
		DirectX::XMMatrixScaling(kRadius, kRadius, kRadius) *
		DirectX::XMMatrixTranslation(cameraPos.x, cameraPos.y, cameraPos.z) *
		RootGameData::camera.BuildRenderViewMatrix(true);

	//2. 定数バッファ（色は白＝頂点の色のまま、UV はそのまま、投影は今の透視投影）
	ConstBuffer cb;
	cb.color = DirectX::XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f);
	cb.matrixTex = DirectX::XMMatrixTranspose(DirectX::XMMatrixIdentity());
	cb.matrixProj = DirectX::XMMatrixTranspose(Renderer::GetProjectionMatrix());
	cb.matrixWorld = DirectX::XMMatrixTranspose(matrixWorld);
	context->UpdateSubresource(Renderer::GetConstantBuffer(), 0, NULL, &cb, 0, 0);

	//3. 三角形のリストで描く（★描いたら TRIANGLESTRIP へ戻す。戻し忘れると後の板が全部崩れる★）
	context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	UINT stride = sizeof(Vertex);
	UINT offset = 0;
	context->IASetVertexBuffers(0, 1, m_pVertexBuffer.GetAddressOf(), &stride, &offset);
	context->IASetIndexBuffer(m_pIndexBuffer.Get(), DXGI_FORMAT_R16_UINT, 0);
	context->PSSetShaderResources(0, 1, m_pWhiteSRV.GetAddressOf());

	//4. 球の内側から見るので、カリングを切って描く（描いたら元に戻す）
	const CullMode previousCull = Renderer::GetCullMode();
	Renderer::SetCullMode(CullMode_None);
	context->DrawIndexed(m_indexCount, 0, 0);
	Renderer::SetCullMode(previousCull);

	context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
}
