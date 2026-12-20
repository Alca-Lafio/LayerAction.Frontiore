#include "../../headerFolder/System/cls_Object.h"
#include "../../headerFolder/System/main.h"
#include "../../headerFolder/mainHeader/RootGameData.h"

#include <cmath>
#include <stdio.h>
#include "../../headerFolder/System/ConsoleLogger.h"


extern const double dpl_glb_codeChenge = (double)1 / (double)255;

//☆文字列切り抜き(string型をchar配列に変える)
//split("charにしたい文字列","変換後に入れるchar配列")
static void split(std::string text, char* P_x, size_t bufferSize) {
	int max = static_cast<int>(bufferSize / sizeof(char)); //char配列の要素数確保

	int i = 0;

	//文字列分割
	while (!text.empty() && i <= max) {
		P_x[i] = text[0];
		text.erase(0, 1);
		i++;
	}
}

//☆16から10に変換
static int8_t ColorCodeChanger(const char& code16) {
	int8_t supNum_Code10 = 0;

	switch (code16) {
	case '0':
		supNum_Code10 = 0;
		break;
	case '1':
		supNum_Code10 = 1;
		break;
	case '2':
		supNum_Code10 = 2;
		break;
	case '3':
		supNum_Code10 = 3;
		break;
	case '4':
		supNum_Code10 = 4;
		break;
	case '5':
		supNum_Code10 = 5;
		break;
	case '6':
		supNum_Code10 = 6;
		break;
	case '7':
		supNum_Code10 = 7;
		break;
	case '8':
		supNum_Code10 = 8;
		break;
	case '9':
		supNum_Code10 = 9;
		break;
	case 'A':
		supNum_Code10 = 10;
		break;
	case 'B':
		supNum_Code10 = 11;
		break;
	case 'C':
		supNum_Code10 = 12;
		break;
	case 'D':
		supNum_Code10 = 13;
		break;
	case 'E':
		supNum_Code10 = 14;
		break;
	case 'F':
		supNum_Code10 = 15;
		break;
	default:
		break;
	}

	return supNum_Code10;
}

//☆10から16に変換
static std::string ColorCodeChanger(const int& code10) {
	std::string supNum_Code16 = "";

	switch (code10) {
	case 0:
		supNum_Code16 = "0";
		break;
	case 1:
		supNum_Code16 = "1";
		break;
	case 2:
		supNum_Code16 = "2";
		break;
	case 3:
		supNum_Code16 = "3";
		break;
	case 4:
		supNum_Code16 = "4";
		break;
	case 5:
		supNum_Code16 = "5";
		break;
	case 6:
		supNum_Code16 = "6";
		break;
	case 7:
		supNum_Code16 = "7";
		break;
	case 8:
		supNum_Code16 = "8";
		break;
	case 9:
		supNum_Code16 = "9";
		break;
	case 10:
		supNum_Code16 = "A";
		break;
	case 11:
		supNum_Code16 = "B";
		break;
	case 12:
		supNum_Code16 = "C";
		break;
	case 13:
		supNum_Code16 = "D";
		break;
	case 14:
		supNum_Code16 = "E";
		break;
	case 15:
		supNum_Code16 = "F";
		break;
	default:
		break;
	}

	return supNum_Code16;
}


HRESULT cls_Object::Init(const char* imgname, int sx, int sy) {
	//初期設定とデフォルト設定を行っておく

	//UV座標を設定
	m_splitX = sx;
	m_splitY = sy;
	m_vertexList[1].u = 1.0f / m_splitX;
	m_vertexList[2].v = 1.0f / m_splitY;
	m_vertexList[3].u = 1.0f / m_splitX;
	m_vertexList[3].v = 1.0f / m_splitY;

	// 頂点バッファを作成する
	// ※頂点バッファ→VRAMに頂点データを置くための機能
	D3D11_BUFFER_DESC bufferDesc = {};
	bufferDesc.ByteWidth = sizeof(m_vertexList);// 確保するバッファサイズを指定
	bufferDesc.Usage = D3D11_USAGE_DEFAULT;
	bufferDesc.BindFlags = D3D11_BIND_VERTEX_BUFFER;// 頂点バッファ作成を指定
	bufferDesc.CPUAccessFlags = 0;
	bufferDesc.MiscFlags = 0;
	bufferDesc.StructureByteStride = 0;

	D3D11_SUBRESOURCE_DATA subResourceData = {};
	subResourceData.pSysMem = m_vertexList;// VRAMに送るデータを指定
	subResourceData.SysMemPitch = 0;
	subResourceData.SysMemSlicePitch = 0;

	HRESULT hr = Renderer::GetDevice()->CreateBuffer(&bufferDesc, &subResourceData, &m_pVertexBuffer);
	if (FAILED(hr)) return hr;

	// テクスチャ読み込み
	hr = LoadTexture(Renderer::GetDevice(), imgname, &m_pTextureView);
	if (FAILED(hr)) {
		MessageBoxW(NULL, ConsoleLogger::Utf8ToWide("テクスチャ読み込み失敗").c_str(), ConsoleLogger::Utf8ToWide("エラー").c_str(), MB_ICONERROR | MB_OK);
		return hr;
	}

	SetPos();
	SetSize();
	SetAngle();
	SetColor();
	numU = 0;
	numV = 0;


	return hr;
}

HRESULT cls_Object::Init(std::string imgname, int sx, int sy) {
	//初期設定とデフォルト設定を行っておく
	//ここはこれをぶん投げるだけで良いはず
	HRESULT hr = Init(imgname.c_str(), sx, sy);
	//ここでこれを返さなきゃエラーになる
	if (FAILED(hr)) return hr;

	return hr;
}

void cls_Object::Draw() {
	//第10週-M2：中身をまるごとDrawWithTexture()へ移した。
	//自前のテクスチャ(m_pTextureView)で描くのは、DrawWithTexture(nullptr)と同じ意味になる
	DrawWithTexture(m_pTextureView);
}

void cls_Object::DrawWithTexture(ID3D11ShaderResourceView* srv) {

	//頂点バッファを設定
	UINT strides = sizeof(Vertex);
	UINT offsets = 0;
	Renderer::GetDeviceContext()->IASetVertexBuffers(0, 1, &m_pVertexBuffer, &strides, &offsets);

	//────────────────────────────────────────
	//【使うSRVを決める、この関数の中で唯一の箇所】（第11週-M5・M5-1で欠損表示を追加）
	//1. 引数のSRVが渡されていればそれを使う
	//2. 渡されていなければ自前のテクスチャ（m_pTextureView）を使う
	//3. 自前も空（内蔵画像の読み込み失敗等）なら、Rendererの欠損用の画像（マゼンタ・黒の市松模様）を使う
	//4. 欠損用の画像も作れていなければ、nullptrのまま＝画像なしで描く（落ちはしない）
	//Draw()もこの関数を経由するため、内蔵画像の読み込み失敗も同じ欠損表示になる（望ましい副作用として扱う）。
	//外部画像の欠損（1件分の情報が無い）・未使用の枠を指すマスは、呼び出し側が欠損用の画像を明示的に渡してくる
	//────────────────────────────────────────
	ID3D11ShaderResourceView* useSrv = (srv != nullptr) ? srv : m_pTextureView;
	if (useSrv == nullptr) {
		useSrv = Renderer::GetMissingTextureSRV();
	}

	//テクスチャをピクセルシェーダーに渡す
	//★PSSetShaderResources()の第3引数は「SRVポインタの配列の先頭アドレス」を受け取るため、
	//　メンバ変数(&m_pTextureView)ではなく、上で決めたローカル変数(&useSrv)のアドレスを渡す
	Renderer::GetDeviceContext()->PSSetShaderResources(0, 1, &useSrv);

	//プロジェクション変換行列をRendererから受け取る（第13週-M1）
	//自前で XMMatrixOrthographicLH() を作るのをやめ、Renderer側へ一元化した
	DirectX::XMMATRIX matrixProj = Renderer::GetProjectionMatrix();

	// ワールド変換行列を作成
	DirectX::XMMATRIX matrixScale = DirectX::XMMatrixScaling(m_size.x, m_size.y, m_size.z);//大きさ
	DirectX::XMMATRIX matrixAngle = DirectX::XMMatrixRotationZ(m_angle * 3.14f / 180);//向き
	DirectX::XMMATRIX matrixPositioin = DirectX::XMMatrixTranslation(m_pos.x, m_pos.y, m_pos.z);//位置

	//【第16週-M2】カメラ行列は cls_Camera::BuildRenderViewMatrix() に集約した
	//（正射影のときにカメラZを無視する理由【第13週-M2】も、そちらのコメントへ移した）
	//透視投影で描いているかは、ここで1回求めて渡す（カメラは Renderer を読まないため）
	const bool isPerspective = (Renderer::GetProjectionMode() == Projection_Perspective3D);

	//【第16週-M2】板の見せ方B：足元を軸に、板を見下ろし角度ぶんカメラへ起こす（図16-6）
	//透視投影で描いている かつ Bを希望している時だけ。それ以外は単位行列（＝今まで通り垂直に立てたまま）
	//　(0, +h/2) 上げて足元を原点へ → X軸で +φ 倒す（板の上端が奥へ） → (0, −h/2) 下げて元の高さへ
	//板は中心が原点で作られていて、足元が −h/2 にあるため、h/2 上げると足元が軸になる
	//★h は縦の大きさの絶対値★（アニメーションのコマは横を負にして左右反転しているが、X軸まわりの回転はXに触らないので干渉しない）
	//★m_angle の変換（3.14f / 180）は変えない★。Bの角度だけ XMConvertToRadians() を使う（既存の動作を変えないため）
	DirectX::XMMATRIX matrixBillboard = DirectX::XMMatrixIdentity();
	if (isPerspective && m_wantsBillboard) {
		const float billboardRadian = DirectX::XMConvertToRadians(RootGameData::camera.GetBillboardPitchDegree());
		const float halfHeight = std::fabs(m_size.y) * 0.5f;
		matrixBillboard =
			DirectX::XMMatrixTranslation(0.0f, halfHeight, 0.0f)
			* DirectX::XMMatrixRotationX(billboardRadian)
			* DirectX::XMMatrixTranslation(0.0f, -halfHeight, 0.0f);
	}

	// カメラ行列をワールド行列に掛ける（ConstBuffer構造体・シェーダーは無変更）
	//掛ける順番：大きさ → 向き → 【第16週-M2】Bの回転 → 位置 → カメラ（左から順に効く）
	DirectX::XMMATRIX matrixCamera = RootGameData::camera.BuildRenderViewMatrix(isPerspective);
	DirectX::XMMATRIX matrixWorld = matrixScale * matrixAngle * matrixBillboard * matrixPositioin * matrixCamera; //ワールド変換行列を作成

	//UVアニメーションの行列作成
	float u = static_cast<float>(numU) / m_splitX;
	float v = static_cast<float>(numV) / m_splitY;
	DirectX::XMMATRIX matrixTex = DirectX::XMMatrixTranslation(u, v, 0.0f);

	//定数バッファを更新
	ConstBuffer cb = {};;
	cb.matrixProj = DirectX::XMMatrixTranspose(matrixProj);
	cb.matrixWorld = DirectX::XMMatrixTranspose(matrixWorld);
	cb.matrixTex = DirectX::XMMatrixTranspose(matrixTex);//UVアニメーション行列
	cb.color = m_color;//頂点カラーのデータを作成

	// 行列をシェーダーに渡す
	Renderer::GetDeviceContext()->UpdateSubresource(Renderer::GetConstantBuffer(), 0, NULL, &cb, 0, 0);

	Renderer::GetDeviceContext()->Draw(4, 0); // 描画命令
}

void cls_Object::Uninit() {
	//開放処理
	SAFE_RELEASE(m_pTextureView);
	SAFE_RELEASE(m_pVertexBuffer);
}

void cls_Object::SetPos(Vector3 pos) {
	//座標をセットする
	m_pos.x = pos.x;
	m_pos.y = pos.y;
	m_pos.z = pos.z;
}

void cls_Object::SetSize(Vector3 size) {
	//大きさをセットする
	m_size.x = size.x;
	m_size.y = size.y;
	m_size.z = size.z;
}

void cls_Object::SetObjPos(objPos inPos) {
	//座標とサイズをセットする。
	//objPosは左上と右下の２点の座標が設定され大阪ているので、計算すれば使える

	Vector2 sup_pos = {};
	Vector2 sup_size = {};

	objPos supObjPos = inPos;

	//startが数値の低い方、なはずなんだけど不安なので判定して合わせておく
	if (inPos.end.x < inPos.start.x) { //両方がスタート未満なら、それはおかしいので入れ替える
		supObjPos.start.x = inPos.end.x;
		supObjPos.end.x = inPos.start.x;
	}
	if (inPos.end.y < inPos.start.y) { //両方がスタート未満なら、それはおかしいので入れ替える
		supObjPos.start.y = inPos.end.y;
		supObjPos.end.y = inPos.start.y;
	}

	//ポジションに関しては、startかendにサイズの半分を足すか引くかすればいい
	//なので先にサイズから計算する
	sup_size.x = supObjPos.end.x - supObjPos.start.x;
	sup_size.y = supObjPos.end.y - supObjPos.start.y;

	sup_pos.x = supObjPos.start.x + (sup_size.x * 0.5f);
	sup_pos.y = supObjPos.start.y + (sup_size.y * 0.5f);

	//計算結果の代入
	m_pos.x = sup_pos.x;
	m_pos.y = sup_pos.y;

	m_size.x = sup_size.x;
	m_size.y = sup_size.y;
}

void cls_Object::SetAngle(float angle) {
	//角度をセットする
	m_angle = angle;
}

void cls_Object::SetColor(Vector4 color) {

	float r = 0.2126f * color.r;
	float g = 0.7152f * color.g;
	float b = 0.0722f * color.b;

	num_grayCode = static_cast<uint8_t>(r + g + b);

	//HSVCheckerがtrueなら、HSVで色入力がされたことになるので、HSVの設定をしない
	if (!HSVChecker) {
		SetColor_HSV();
	}
	HSVChecker = false;

	//色をセットする
	m_color.x = color.r;
	m_color.y = color.g;
	m_color.z = color.b;
	m_color.w = color.a;
}

bool cls_Object::SetColor(Vector4_ColorCode color) {
	Vector4 supFlt_color = {};;

	//コードチェック、多分要らない
	if (color.red < 0 || 255 < color.red) {
		return false;
	}
	if (color.green < 0 || 255 < color.green) {
		return false;
	}
	if (color.blue < 0 || 255 < color.blue) {
		return false;
	}
	if (color.alpha < 0 || 255 < color.alpha) {
		return false;
	}

	supFlt_color.r = static_cast<float>(static_cast<double>(color.red) * dpl_glb_codeChenge);
	supFlt_color.g = static_cast<float>(static_cast<double>(color.green) * dpl_glb_codeChenge);
	supFlt_color.b = static_cast<float>(static_cast<double>(color.blue) * dpl_glb_codeChenge);
	supFlt_color.a = static_cast<float>(static_cast<double>(color.alpha) * dpl_glb_codeChenge);


	//２５５だと最大値にならないので、どうにかするためのやつ
	if (color.red == 255) {
		supFlt_color.r = 1.0f;
	}

	if (color.green == 255) {
		supFlt_color.g = 1.0f;
	}

	if (color.blue == 255) {
		supFlt_color.b = 1.0f;
	}

	if (color.alpha == 255) {
		supFlt_color.a = 1.0f;
	}

	SetColor(supFlt_color);

	return true;
}

//「#」アリも対応、大文字小文字も対応、透明度はそのまま
bool cls_Object::SetColor(const char* colorCode) {
	Vector4_ColorCode num_Code = GetColor_int();
	char supTxt_colorCode[6] = {};;

	int8_t supNum_maxSize = 6;
	if (colorCode[0] == '#') {
		supNum_maxSize++;
	}

	//コードのチェックであり、想定外の文字があれば不正コードとして以降のコードを実行しない
	for (int i = 0; i < supNum_maxSize; i++) {

		//コードをチェックした時の判定用
		bool supBool_CheckCode = true;

		//「#」は最初以降は全て不正コードになる
		if (i == 0 && colorCode[i] == '#') {
			supBool_CheckCode = false;
		}

		if ('0' <= colorCode[i] && colorCode[i] <= '9') {
			supBool_CheckCode = false;
		}

		if ('A' <= colorCode[i] && colorCode[i] <= 'F') {
			supBool_CheckCode = false;
		}

		if ('a' <= colorCode[i] && colorCode[i] <= 'f') {
			supBool_CheckCode = false;
		}

		if (colorCode[i] == '\0') {
			supBool_CheckCode = false;
		}

		if (supBool_CheckCode) {
			return false;
		}
	}

	//ここまで実行されたなら、コード変換の用意をする
	for (int i = 0; i < 6; i++) {
		int j = i;
		if (colorCode[0] == '#') {
			j++;
		}

		supTxt_colorCode[i] = colorCode[j];
		if ('a' <= supTxt_colorCode[i] && supTxt_colorCode[i] <= 'f') {
			supTxt_colorCode[i] -= 32;
		}
	}

	//コードの変更
	num_Code.red = ColorCodeChanger(supTxt_colorCode[0]) * 16;
	num_Code.red += ColorCodeChanger(supTxt_colorCode[1]);
	num_Code.green = ColorCodeChanger(supTxt_colorCode[2]) * 16;
	num_Code.green += ColorCodeChanger(supTxt_colorCode[3]);
	num_Code.blue = ColorCodeChanger(supTxt_colorCode[4]) * 16;
	num_Code.blue += ColorCodeChanger(supTxt_colorCode[5]);

	SetColor(num_Code);
	return true;
}

void cls_Object::SetColor(const char* colorCode, float alpha) {
	Vector4 Flt_color = GetColor_float();
	Flt_color.a = alpha;
	SetColor(Flt_color);

	SetColor(colorCode);
}

bool cls_Object::SetColor(const char* colorCode, uint8_t alpha) {
	Vector4 Flt_color = GetColor_float();
	Flt_color.a = alpha;

	if (alpha < 0 || 255 < alpha) {
		return false;
	}

	Flt_color.a = static_cast<float>(static_cast<double>(alpha) * dpl_glb_codeChenge);
	SetColor(Flt_color);

	SetColor(colorCode);

	return true;
}

void cls_Object::SetColor(std::string colorCode) {
	char ptr_Code[8];
	split(colorCode, ptr_Code, sizeof(ptr_Code));
	SetColor(ptr_Code);
}

void cls_Object::SetColor(const std::string colorCode, float alpha) {
	Vector4 Flt_color = GetColor_float();
	Flt_color.a = alpha;
	SetColor(Flt_color);

	SetColor(colorCode);
}

bool cls_Object::SetColor(const std::string colorCode, uint8_t alpha) {
	Vector4 Flt_color = GetColor_float();
	Flt_color.a = alpha;

	if (alpha < 0 || 255 < alpha) {
		return false;
	}

	Flt_color.a = static_cast<float>(static_cast<double>(alpha) * dpl_glb_codeChenge);
	SetColor(Flt_color);

	SetColor(colorCode);

	return true;
}

//彩度のセット
void cls_Object::SetColor_HSV(void) {
	Vector4_ColorCode num_SetColor = GetColor_int();
	uint8_t num_MaxValue = 0, num_MinValue = 255;

	float supFltNum = 0.0f;

	bool MaxRed = false, MaxGreen = false, MaxBlue = false;

	//計算式のサイト　https://zenn.dev/hk_ilohas/articles/rgb-hsv-convert

	//全体的に、彩度明度が必要
	//後最大値がどの色なのかも必要（色相に使う）
	if (num_MaxValue < num_SetColor.red) {
		num_MaxValue = num_SetColor.red;
		MaxRed = true;
	}
	if (num_SetColor.red < num_MinValue) {
		num_MinValue = num_SetColor.red;
	}

	if (num_MaxValue < num_SetColor.green) {
		num_MaxValue = num_SetColor.green;
		MaxRed = false;
		MaxGreen = true;
	}
	if (num_SetColor.green < num_MinValue) {
		num_MinValue = num_SetColor.green;
	}

	if (num_MaxValue < num_SetColor.blue) {
		num_MaxValue = num_SetColor.blue;
		MaxRed = false;
		MaxGreen = false;
		MaxBlue = true;
	}
	if (num_SetColor.blue < num_MinValue) {
		num_MinValue = num_SetColor.blue;
	}

	//値が同じかどうかも確保しておく
	if ((num_SetColor.red == num_SetColor.green) && (num_SetColor.green == num_SetColor.blue)) {
		//他の最大値判定を外しておく。じゃないと、０除算が起きる
		MaxRed = false;
		MaxGreen = false;
		MaxBlue = false;
	}

	//色相の計算式
	supFltNum = 0.0f; //全て同じ値なら０になる
	if (MaxRed) {
		//赤が最大値
		supFltNum = ((static_cast<float>(num_SetColor.green) - static_cast<float>(num_SetColor.blue)) / (static_cast<float>(num_MaxValue) - static_cast<float>(num_MinValue))) * 60.0f;
	}
	else if (MaxGreen) {
		//緑が最大値
		supFltNum = ((static_cast<float>(num_SetColor.blue) - static_cast<float>(num_SetColor.red)) / (static_cast<float>(num_MaxValue) - static_cast<float>(num_MinValue))) * 60.0f + 120.0f;
	}
	else if (MaxBlue) {
		//青が最大値
		supFltNum = ((static_cast<float>(num_SetColor.red) - static_cast<float>(num_SetColor.green)) / (static_cast<float>(num_MaxValue) - static_cast<float>(num_MinValue))) * 60.0f + 240.0f;
	}
	//計算結果がマイナスの場合は360を加算する必要がある
	if (supFltNum < 0.0f) {
		supFltNum += 360.0f;
	}
	int_Hue = static_cast<int>(std::round(supFltNum));

	//彩度の計算式
	//純黒(0,0,0)の彩度は０
	supFltNum = 0.0f;
	if (num_MaxValue != 0.0f) {
		supFltNum = (static_cast<float>(num_MaxValue) - static_cast<float>(num_MinValue)) / static_cast<float>(num_MaxValue);
	}
	int_Saturation = static_cast<int>(std::round(supFltNum * 100.0f));

	//明度の計算式
	//明度に関しては、普通の計算式と人間の視覚的な計算式が存在する。
	//ただし、視覚的な方は「こんなのあるんだな」にしてください。
	//じゃないと変換コードを作るのがバカ程めんどくさくなるんで
	supFltNum = 0;
	//普通の計算式
	supFltNum = static_cast<float>(num_MaxValue) / 255.0f;
	int_Value = static_cast<int>(std::round(supFltNum * 100.0f));

}

//黒、白、灰の三つのみ実装済み
void cls_Object::SetColor_achromatic(char color) {
	Vector4 num_SetColor = GetColor_float();
	float num_SetCode = 0;

	switch (color)
	{
	case 'b':
	case 'B':
		num_SetCode = 0.0f;
		break;
	case 'g':
	case 'G':
		num_SetCode = 0.5f;
		break;
	case 'w':
	case 'W':
		num_SetCode = 1.0f;
		break;
	default:
		break;
	}

	num_SetColor.r = num_SetCode;
	num_SetColor.g = num_SetCode;
	num_SetColor.b = num_SetCode;
	SetColor(num_SetColor);
}

//無彩色のコード入力で切り替えてくれる
void cls_Object::SetColor_achromatic(uint8_t color) {
	Vector4 num_SetColor = GetColor_float();
	float GrayColor = static_cast<float>(static_cast<double>(color) * dpl_glb_codeChenge);

	num_SetColor.r = GrayColor;
	num_SetColor.g = GrayColor;
	num_SetColor.b = GrayColor;
	SetColor(num_SetColor);
}

//ここで２５５が入力されたモノのみ反転
//「alpha」は透明度を変更するかどうかで、trueが変更
//「fixed」のboolは０，あるいは２５５を固定するかどうか
//普段は固定無しで、固定するならtrueを
void cls_Object::SetColor_Reverse(Vector4_ColorCode color, bool fixed, bool alpha) {
	Vector4_ColorCode num_SetColor = GetColor_int();
	//中央値かどうかを取得する必要がある

	//ここと、StageData.cppでの反転計算式（特に「２５５ー値」の部分）が違うと、おかしくなるので注意

	//一回全部反転させて、後で固定値をチェックして戻す
	if (color.red == 255) {
		num_SetColor.red = 255 - num_SetColor.red;
	}

	if (color.blue == 255) {
		num_SetColor.blue = 255 - num_SetColor.blue;
	}

	if (color.green == 255) {
		num_SetColor.green = 255 - num_SetColor.green;
	}

	if (color.alpha == 255 && alpha) {
		num_SetColor.alpha = 255 - num_SetColor.alpha;
	}

	//固定値を固定するかどうかの判定
	if (fixed) {
		if (color.red == 255 && (num_SetColor.red == 0.0f || num_SetColor.red == 1.0f)) {
			num_SetColor.red = 255 - num_SetColor.red;
		}

		if (color.blue == 255 && (num_SetColor.blue == 0.0f || num_SetColor.blue == 1.0f)) {
			num_SetColor.blue = 255 - num_SetColor.blue;
		}

		if (color.green == 255 && (num_SetColor.green == 0.0f || num_SetColor.green == 1.0f)) {
			num_SetColor.green = 255 - num_SetColor.green;
		}

		if (color.alpha == 255 && alpha && (num_SetColor.alpha == 0.0f || num_SetColor.alpha == 1.0f)) {
			num_SetColor.alpha = 255 - num_SetColor.alpha;
		}
	}

	SetColor(num_SetColor);
}

void cls_Object::SetColor_Complementary() {
	Vector4_ColorCode num_SetColor = GetColor_int();
	uint8_t num_MaxValue = 0, num_MinValue = 255;

	if (num_MaxValue < num_SetColor.red) {
		num_MaxValue = num_SetColor.red;
	}
	if (num_SetColor.red < num_MinValue) {
		num_MinValue = num_SetColor.red;
	}

	if (num_MaxValue < num_SetColor.green) {
		num_MaxValue = num_SetColor.green;
	}
	if (num_SetColor.green < num_MinValue) {
		num_MinValue = num_SetColor.green;
	}

	if (num_MaxValue < num_SetColor.blue) {
		num_MaxValue = num_SetColor.blue;
	}
	if (num_SetColor.blue < num_MinValue) {
		num_MinValue = num_SetColor.blue;
	}

	//・補色計算（現在のカラーの RGB 値のうち最大と最小の値が合計、その値から各構成要素の値を引く）
	int num_Value = num_MaxValue + num_MinValue;

	num_SetColor.red = num_Value - num_SetColor.red;
	num_SetColor.green = num_Value - num_SetColor.green;
	num_SetColor.blue = num_Value - num_SetColor.blue;


	SetColor(num_SetColor);
}

void cls_Object::SetColor_HSV(int Hue, int Saturation, int Value) {
	//計算式の元のサイト　https://zenn.dev/hk_ilohas/articles/rgb-hsv-convert

	int_Hue = Hue;
	int_Saturation = Saturation;
	int_Value = Value;

	float supFltMax = 0, supFltMin = 0;
	Vector4_ColorCode supData = GetColor_int(); //アルファ値/透明度確保の為に必要

	supFltMax = std::round((static_cast<float>(int_Value) / 100.0f) * 255.0f);
	supFltMin = std::round(supFltMax * (1.0f - ((int_Saturation) / 100.0f)));

	//色は、色相がいくらなのかで計算式が変わる
	if (0 <= int_Hue && int_Hue <= 60) {
		supData.red = static_cast<uint8_t>(static_cast<uint8_t>(supFltMax));
		supData.green = static_cast<uint8_t>(std::round((static_cast<float>(int_Hue) / 60.0f) * (supFltMax - supFltMin) + supFltMin));
		supData.blue = static_cast<uint8_t>(supFltMin);
	}
	else if (60 <= int_Hue && int_Hue <= 120) {
		supData.red = static_cast<uint8_t>(std::round(((120.0f - static_cast<float>(int_Hue)) / 60.0f) * (supFltMax - supFltMin) + supFltMin));
		supData.green = static_cast<uint8_t>(supFltMax);
		supData.blue = static_cast<uint8_t>(supFltMin);
	}
	else if (120 <= int_Hue && int_Hue <= 180) {
		supData.red = static_cast<uint8_t>(supFltMin);
		supData.green = static_cast<uint8_t>(supFltMax);
		supData.blue = static_cast<uint8_t>(std::round(((static_cast<float>(int_Hue) - 120.0f) / 60.0f) * (supFltMax - supFltMin) + supFltMin));
	}
	else if (180 <= int_Hue && int_Hue <= 240) {
		supData.red = static_cast<uint8_t>(supFltMin);
		supData.green = static_cast<uint8_t>(std::round(((240.0f - static_cast<float>(int_Hue)) / 60.0f) * (supFltMax - supFltMin) + supFltMin));
		supData.blue = static_cast<uint8_t>(supFltMax);
	}
	else if (240 <= int_Hue && int_Hue <= 300) {
		supData.red = static_cast<uint8_t>(std::round(((static_cast<float>(int_Hue) - 240.0f) / 60.0f) * (supFltMax - supFltMin) + supFltMin));
		supData.blue = static_cast<uint8_t>(supFltMin);
		supData.green = static_cast<uint8_t>(supFltMax);
	}
	else if (300 <= int_Hue && int_Hue <= 360) {
		supData.red = static_cast<uint8_t>(supFltMax);
		supData.green = static_cast<uint8_t>(supFltMin);
		supData.blue = static_cast<uint8_t>(std::round((360.0f - static_cast<float>(int_Hue) / 60.0f) * (supFltMax - supFltMin) + supFltMin));
	}

	//これをやっておかないと、後でズレる
	HSVChecker = true;

	SetColor(supData);
}

void cls_Object::SetColor_HSV(int Hue, int Saturation, int Value, uint8_t alpha) {
	//計算式の元のサイト　https://zenn.dev/hk_ilohas/articles/rgb-hsv-convert

	int_Hue = Hue;
	int_Saturation = Saturation;
	int_Value = Value;

	float supFltMax = 0, supFltMin = 0;
	Vector4_ColorCode supData = {};

	//アルファ値入力
	supData.alpha = alpha;

	supFltMax = std::round((static_cast<float>(int_Value) / 100.0f) * 255.0f);
	supFltMin = std::round(supFltMax * (1.0f - (static_cast<float>(int_Saturation) / 100.0f)));

	//色は、色相がいくらなのかで計算式が変わる
	if (0 <= int_Hue && int_Hue <= 60) {
		supData.red = static_cast<uint8_t>(supFltMax);
		supData.green = static_cast<uint8_t>(std::round((static_cast<float>(int_Hue) / 60.0f) * (supFltMax - supFltMin) + supFltMin));
		supData.blue = static_cast<uint8_t>(supFltMin);
	}
	else if (60 <= int_Hue && int_Hue <= 120) {
		supData.red = static_cast<uint8_t>(std::round(((120.0f - static_cast<float>(int_Hue)) / 60.0f) * (supFltMax - supFltMin) + supFltMin));
		supData.green = static_cast<uint8_t>(supFltMax);
		supData.blue = static_cast<uint8_t>(supFltMin);
	}
	else if (120 <= int_Hue && int_Hue <= 180) {
		supData.red = static_cast<uint8_t>(supFltMin);
		supData.green = static_cast<uint8_t>(supFltMax);
		supData.blue = static_cast<uint8_t>(std::round(((static_cast<float>(int_Hue) - 120.0f) / 60.0f) * (supFltMax - supFltMin) + supFltMin));
	}
	else if (180 <= int_Hue && int_Hue <= 240) {
		supData.red = static_cast<uint8_t>(supFltMin);
		supData.green = static_cast<uint8_t>(std::round(((240.0f - static_cast<float>(int_Hue)) / 60.0f) * (supFltMax - supFltMin) + supFltMin));
		supData.blue = static_cast<uint8_t>(supFltMax);
	}
	else if (240 <= int_Hue && int_Hue <= 300) {
		supData.red = static_cast<uint8_t>(std::round(((static_cast<float>(int_Hue) - 240.0f) / 60.0f) * (supFltMax - supFltMin) + supFltMin));
		supData.blue = static_cast<uint8_t>(supFltMin);
		supData.green = static_cast<uint8_t>(supFltMax);
	}
	else if (300 <= int_Hue && int_Hue <= 360) {
		supData.red = static_cast<uint8_t>(supFltMax);
		supData.green = static_cast<uint8_t>(supFltMin);
		supData.blue = static_cast<uint8_t>(std::round(((360.0f - static_cast<float>(int_Hue)) / 60.0f) * (supFltMax - supFltMin) + supFltMin));
	}

	//これをやっておかないと、後でズレる
	HSVChecker = true;

	SetColor(supData);
}

Vector3 cls_Object::GetPos(void) const {
	DirectX::XMFLOAT3 supNum_GetPos = m_pos;
	Vector3 supNum_pos = {};
	supNum_pos.x = supNum_GetPos.x;
	supNum_pos.y = supNum_GetPos.y;
	supNum_pos.z = supNum_GetPos.z;

	return supNum_pos;
}

Vector3 cls_Object::GetSize(void) const {
	DirectX::XMFLOAT3 supNum_GetSize = m_size;
	Vector3 supNum_size = {};
	supNum_size.x = supNum_GetSize.x;
	supNum_size.y = supNum_GetSize.y;
	supNum_size.z = supNum_GetSize.z;

	return supNum_size;
}

objPos cls_Object::GetObjPos(void) const {
	objPos supObjPos = {};

	supObjPos.start.x = m_pos.x - (m_size.x * 0.5f);
	supObjPos.start.y = m_pos.y - (m_size.y * 0.5f);
	supObjPos.end.x = m_pos.x + (m_size.x * 0.5f);
	supObjPos.end.y = m_pos.y + (m_size.y * 0.5f);

	return supObjPos;
}

float cls_Object::GetAngle(void) const {
	float supNum_angle = m_angle;
	return supNum_angle;
}

Vector4 cls_Object::GetColor_float(void) const {
	DirectX::XMFLOAT4 supNum_GetColor = m_color;
	Vector4 supNum_color = {};
	supNum_color.r = supNum_GetColor.x;
	supNum_color.g = supNum_GetColor.y;
	supNum_color.b = supNum_GetColor.z;
	supNum_color.a = supNum_GetColor.w;

	return supNum_color;
}

//大雑把なんだ、すまない
Vector4_ColorCode cls_Object::GetColor_int(void) const {
	Vector4 Num_color = GetColor_float();
	Vector4_ColorCode Num_color255 = {};
	double supNum_x = 0;
	uint8_t sup = 0;

	supNum_x = static_cast<double>(Num_color.r) / dpl_glb_codeChenge;
	sup = static_cast<uint8_t>(supNum_x);
	if (supNum_x < static_cast<double>(0)) {
		sup = 0;
	}
	if (supNum_x > static_cast<double>(255)) {
		sup = 255;
	}
	Num_color255.red = sup;

	supNum_x = static_cast<double>(Num_color.g) / dpl_glb_codeChenge;
	sup = static_cast<uint8_t>(supNum_x);
	if (supNum_x < static_cast<double>(0)) {
		sup = 0;
	}
	if (supNum_x > static_cast<double>(255)) {
		sup = 255;
	}
	Num_color255.green = sup;

	supNum_x = static_cast<double>(Num_color.b) / dpl_glb_codeChenge;
	sup = static_cast<uint8_t>(supNum_x);
	if (supNum_x < static_cast<double>(0)) {
		sup = 0;
	}
	if (supNum_x > static_cast<double>(255)) {
		sup = 255;
	}
	Num_color255.blue = sup;

	supNum_x = static_cast<double>(Num_color.a) / dpl_glb_codeChenge;
	sup = static_cast<uint8_t>(supNum_x);
	if (supNum_x < static_cast<double>(0)) {
		sup = 0;
	}
	if (supNum_x > static_cast<double>(255)) {
		sup = 255;
	}
	Num_color255.alpha = sup;

	return Num_color255;
}

//地味に違うかも……？
//「＃」付き大文字でしか出力しない状態
std::string cls_Object::GetColorCode(void) const {
	Vector4_ColorCode supNum_color = GetColor_int();
	std::string supTxt_Code = "#";
	uint8_t supNum_c;

	supNum_c = (supNum_color.red / 16);
	supTxt_Code += ColorCodeChanger(supNum_c);
	supNum_c = (supNum_color.red % 16);
	supTxt_Code += ColorCodeChanger(supNum_c);
	supNum_c = (supNum_color.green / 16);
	supTxt_Code += ColorCodeChanger(supNum_c);
	supNum_c = (supNum_color.green % 16);
	supTxt_Code += ColorCodeChanger(supNum_c);
	supNum_c = (supNum_color.blue / 16);
	supTxt_Code += ColorCodeChanger(supNum_c);
	supNum_c = (supNum_color.blue % 16);
	supTxt_Code += ColorCodeChanger(supNum_c);

	return supTxt_Code;
}

Vector2 cls_Object::GetUV(void) const {
	return MakeFloat2(numU, numV);
}

float cls_Object::GetUVnum(void) const {
	return uvnum;
}

uint8_t cls_Object::GetGrayBrightness(void) const {
	return num_grayCode;
}

int cls_Object::GetHue(void) const {
	return int_Hue;
}

int cls_Object::GetSaturation(void) const {
	return int_Saturation;
}

int cls_Object::GetValue(void) const {
	return int_Value;
}

//追加コード
void cls_Object::SetUV(Vector4 uv) {
	//多分「m_split」が1,1じゃないと無理
	if (m_splitX != 1 || m_splitY != 1) {
		return;
	}

	m_vertexList[0].u = uv.r;
	m_vertexList[0].v = uv.g;

	m_vertexList[1].u = uv.b;
	m_vertexList[1].v = uv.g;

	m_vertexList[2].u = uv.r;
	m_vertexList[2].v = uv.a;

	m_vertexList[3].u = uv.b;
	m_vertexList[3].v = uv.a;
}