#include "../../headerFolder/System/Texture.h"

#include "DirectXTex/DirectXTex.h"

#include <utility> //std::moveを使うため（第10週-M1）
#include <algorithm> //std::min/std::maxを使うため（第11週-M4）

//#include <string> //std::string / std::wstringを使うため

//UTF-8のstd::stringを、ワイド文字列（UTF-16のstd::wstring）へ変換する
//ExternalImageFinder.cppのConvertPathToUtf8()と逆方向の変換
//DirectXTexのWIC系関数（GetMetadataFromWICFile等）がワイド文字列でパスを
//要求するため、UTF-8で保持しているパスをここで橋渡しする
static std::wstring ConvertUtf8ToWide(const std::string& utf8Str) {

	//変換後に必要なwchar_tの個数だけを先に調べる
	int requiredSize = MultiByteToWideChar(
		CP_UTF8,        //変換元はUTF-8
		0,              //オプション無し
		utf8Str.c_str(),
		-1,             //終端\0まで含めて自動判定
		nullptr,
		0
	);

	//空文字列を渡した場合や、変換自体が失敗した場合は０になる
	//ここで早期リターンしないと、次のstd::wstring(requiredSize, L'\0')が不正なサイズで呼ばれてしまう可能性がある
	if (requiredSize <= 0) {
		return std::wstring();
	}

	//必要なサイズ分のstd::wstringを確保し、実際に変換する
	std::wstring wide(requiredSize, L'\0');
	MultiByteToWideChar(
		CP_UTF8,
		0,
		utf8Str.c_str(),
		-1,
		wide.data(),
		requiredSize
	);

	//終端\0が1文字分余分に乗るので取り除く
	if (!wide.empty() && wide.back() == L'\0') {
		wide.pop_back();
	}

	return wide;
}

//【前段】画像ファイルを読み込み、RGBA8に変換済みの画像を出力する（第10週-M1）
//このファイルの中だけで使う（DirectXTexの型をTexture.hに出さないためstaticにする）
//失敗してもダイアログは出さず、失敗コードを返すだけにする
static HRESULT LoadDecodedImageFromFile(const std::string& utf8FilePath, DirectX::ScratchImage& outImage) {

	//DirectXTexのWIC系関数はワイド文字列を要求するため変換する
	std::wstring widePath = ConvertUtf8ToWide(utf8FilePath);
	//変換失敗、もしくは元々空なら読み込めない
	if (widePath.empty()) {
		return E_INVALIDARG;
	}

	//画像ファイルを読み込む（デコードまで行う）
	DirectX::TexMetadata metadata;
	DirectX::ScratchImage image;
	//WIC_FLAGS_IGNORE_SRGBで、PNGに埋め込まれたsRGB情報を無視する（第10週追加修正）
	//無視しない場合、sRGBチャンクを書き込むツール（Windows標準のペイント等）で保存した画像が
	//R8G8B8A8_UNORM_SRGBとして読み込まれ、この後のConvert()でガンマ変換がかかり画素の値が変わってしまう
	HRESULT hr = DirectX::LoadFromWICFile(widePath.c_str(), DirectX::WIC_FLAGS_IGNORE_SRGB, &metadata, image);
	if (FAILED(hr)) {
		return hr;
	}

	//元からRGBA8なら、そのまま出力先へ移して終わり
	//（ScratchImageはコピーできないので、std::moveで中身ごと移す）
	if (metadata.format == DXGI_FORMAT_R8G8B8A8_UNORM) {
		outImage = std::move(image);
		return S_OK;
	}

	//1枚目の画像を取り出す（取れなければ変換できない）
	const DirectX::Image* srcImage = image.GetImage(0, 0, 0);
	if (srcImage == nullptr) {
		return E_FAIL;
	}

	//RGBA8へ変換する
	DirectX::ScratchImage convertedImage;
	hr = DirectX::Convert(
		*srcImage,
		DXGI_FORMAT_R8G8B8A8_UNORM,
		DirectX::TEX_FILTER_DEFAULT,
		DirectX::TEX_THRESHOLD_DEFAULT,
		convertedImage
	);
	if (FAILED(hr)) {
		return hr;
	}

	//変換後の画像を出力先へ移す
	outImage = std::move(convertedImage);
	return S_OK;
}

//【後段】RGBA8に変換済みの画像から、Texture2DとSRVを作る（第10週-M1）
//このファイルの中だけで使う
//成功した場合だけ、outWidth/outHeightに画像の幅・高さを入れる
static HRESULT CreateSRVFromDecodedImage(ID3D11Device* device, const DirectX::ScratchImage& decodedImage,
	ID3D11ShaderResourceView** outSrv, int& outWidth, int& outHeight) {

	//1枚目の画像を取り出す
	const DirectX::Image* srcImage = decodedImage.GetImage(0, 0, 0);
	if (srcImage == nullptr) {
		return E_FAIL;
	}

	//作るテクスチャの設定（既存のLoadTexture()と同じ内容）
	D3D11_TEXTURE2D_DESC desc{};
	desc.Width = static_cast<UINT>(srcImage->width);
	desc.Height = static_cast<UINT>(srcImage->height);
	desc.MipLevels = 1;
	desc.ArraySize = 1;
	desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM; // RGBA
	desc.SampleDesc.Count = 1;
	desc.Usage = D3D11_USAGE_DEFAULT;
	desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
	desc.CPUAccessFlags = 0;

	//テクスチャに流し込む画素データ
	D3D11_SUBRESOURCE_DATA subResource{};
	subResource.pSysMem = srcImage->pixels;
	subResource.SysMemPitch = static_cast<UINT>(srcImage->rowPitch); // 1行あたりのバイト数（DirectXTexが計算済みの値を使う）
	subResource.SysMemSlicePitch = 0;

	//テクスチャ2Dリソースを作る
	ID3D11Texture2D* pTexture = nullptr;
	HRESULT hr = device->CreateTexture2D(&desc, &subResource, &pTexture);
	if (FAILED(hr)) {
		return hr;
	}

	//SRVを作る
	hr = device->CreateShaderResourceView(pTexture, nullptr, outSrv);

	//SRVの作成に成功しても失敗しても、pTexture自体はもう使わないので必ず解放する
	//（成功時は、SRVの内部でテクスチャの参照カウントが加算されているので、テクスチャ自体は消えない）
	//（既存コードはSRVの作成に失敗したとき、ここを通らずに戻っていた＝失敗経路限定のリーク）
	pTexture->Release();

	if (FAILED(hr)) {
		return hr;
	}

	//成功したので、読み込んだ画像の幅・高さを出力する
	outWidth = static_cast<int>(srcImage->width);
	outHeight = static_cast<int>(srcImage->height);
	return S_OK;
}

//デコード済み画像（RGBA8）を1回走査し、透過を含むか・不透明部分の外接矩形を求める（第11週-M4。M4-5）
//このファイルの中だけで使う
static TextureDecodeInfo AnalyzeDecodedImagePixels(const DirectX::Image& image) {

	TextureDecodeInfo info;

	//αを持たない形式なら、透過なし・外接矩形＝画像全体
	//（LoadDecodedImageFromFile()は常にRGBA8まで変換してから返すため、通常はここを通らない。
	//　将来この関数が別の場所からも呼ばれた場合に備えた安全策）
	if (!DirectX::HasAlpha(image.format)) {
		info.hasTransparency = false;
		info.hasOpaqueBounds = true;
		info.opaqueMinX = 0;
		info.opaqueMinY = 0;
		info.opaqueMaxX = static_cast<int>(image.width);
		info.opaqueMaxY = static_cast<int>(image.height);
		return info;
	}

	//外接矩形（不透明側）を求めるための、最小・最大の一時変数
	//minは「まだ何も見つかっていない」を表すため画像の大きさそのもので初期化し、
	//見つかるたびに小さい方へ、maxInclusiveは大きい方へ寄せていく
	int minX = static_cast<int>(image.width);
	int minY = static_cast<int>(image.height);
	int maxXInclusive = -1;
	int maxYInclusive = -1;
	bool anyTransparentPixel = false;

	for (size_t y = 0; y < image.height; ++y) {

		//1行の先頭アドレス（rowPitchはDirectXTexが計算済みの、1行あたりの実際のバイト数）
		//★width×4と一致するとは限らないので、必ずrowPitchを使って1行ずつ進むこと★
		const uint8_t* row = image.pixels + y * image.rowPitch;

		for (size_t x = 0; x < image.width; ++x) {

			//R8G8B8A8系・B8G8R8A8系のどちらも、4バイト目（インデックス3）がα
			uint8_t alpha = row[x * 4 + 3];

			//透過を含む：α<255のピクセルが1つでもある
			if (alpha < 255) {
				anyTransparentPixel = true;
			}

			//不透明の基準：α≥128（0.5相当）。M5のアルファテストのしきい値（ALPHA_TEST_THRESHOLD）と必ず一致させる
			if (alpha >= 128) {
				minX = (std::min)(minX, static_cast<int>(x));
				minY = (std::min)(minY, static_cast<int>(y));
				maxXInclusive = (std::max)(maxXInclusive, static_cast<int>(x));
				maxYInclusive = (std::max)(maxYInclusive, static_cast<int>(y));
			}
		}
	}

	info.hasTransparency = anyTransparentPixel;

	if (maxXInclusive < 0) {
		//不透明なピクセルが1つも無い＝完全に透明。外接矩形なし
		info.hasOpaqueBounds = false;
		info.opaqueMinX = 0;
		info.opaqueMinY = 0;
		info.opaqueMaxX = 0;
		info.opaqueMaxY = 0;
	}
	else {
		info.hasOpaqueBounds = true;
		info.opaqueMinX = minX;
		info.opaqueMinY = minY;
		//Max側は「その1つ手前まで含む」排他的な上限にする（画像全体を指すときの0~widthと同じ約束に揃える）
		info.opaqueMaxX = maxXInclusive + 1;
		info.opaqueMaxY = maxYInclusive + 1;
	}

	return info;
}

//画像ファイルを読み込み、SRVを作る（第10週-M1。外部画像用。宣言はTexture.h）
HRESULT TryLoadTextureFromFile(ID3D11Device* device, const std::string& utf8FilePath,
	ID3D11ShaderResourceView** outSrv, int& outWidth, int& outHeight, TextureDecodeInfo* outDecodeInfo) {

	//失敗時の値をあらかじめ入れておく
	//これで、以降どこで失敗して戻っても、呼び出し側には必ず失敗の値が返る（GetImagePixelSize()と同じ作法）
	outWidth = -1;
	outHeight = -1;

	//SRVの出力先が無ければ何もできない
	if (outSrv == nullptr) {
		return E_INVALIDARG;
	}
	*outSrv = nullptr;

	//デバイスが無ければSRVを作れない
	if (device == nullptr) {
		return E_INVALIDARG;
	}

	//前段：ファイル → RGBA8の画像
	DirectX::ScratchImage decodedImage;
	HRESULT hr = LoadDecodedImageFromFile(utf8FilePath, decodedImage);
	if (FAILED(hr)) {
		return hr;
	}

	//第11週-M4：SRVを作る前に、透過・外接矩形を求める（呼び出し側が求めたいときだけ。M4-5）
	if (outDecodeInfo != nullptr) {
		const DirectX::Image* srcImage = decodedImage.GetImage(0, 0, 0);
		if (srcImage != nullptr) {
			*outDecodeInfo = AnalyzeDecodedImagePixels(*srcImage);
		}
	}

	//後段：RGBA8の画像 → SRV
	return CreateSRVFromDecodedImage(device, decodedImage, outSrv, outWidth, outHeight);
}

// テクスチャをロード（内蔵画像用）
//第10週-M1で、TryLoadTextureFromFile()を呼ぶだけの薄いラッパーにした
//失敗時はファイル名入りのダイアログを出し、失敗コードを返す（以前はS_FALSE＝成功扱いのコードを返していた）
HRESULT LoadTexture(ID3D11Device* device, const char* filename, ID3D11ShaderResourceView** srv) {

	//ファイル名が無い場合は読み込めない（std::stringにnullptrを渡すと未定義動作になるため先に弾く）
	if (filename == nullptr) {
		MessageBoxA(NULL, "(ファイル名なし)", "load error", MB_OK);
		return E_INVALIDARG;
	}

	//幅・高さは内蔵画像では使わないので、受け取って捨てる
	int width = -1;
	int height = -1;

	//本体を呼ぶ
	HRESULT hr = TryLoadTextureFromFile(device, std::string(filename), srv, width, height);
	if (FAILED(hr)) {
		//今までどおり、ファイル名入りのダイアログで知らせる
		MessageBoxA(NULL, filename, "load error", MB_OK);
		//受け取った失敗コードをそのまま返す（呼び出し側のFAILED()で検知できるようにする）
		return hr;
	}

	return S_OK;
}

//指定した画像ファイルの横幅・縦幅ピクセルサイズを取得する
bool GetImagePixelSize(const std::string& utf8FilePath, int& outWidth, int& outHeight) {

	//失敗時のデフォルト値をあらかじめ入れておく
	//これで、以降どこでreturn falseしても呼び出し元には必ず未計算を表す-1が返される
	outWidth = -1;
	outHeight = -1;

	//DirectXTexのWIC系関数はワイド文字列を要求するため変換する
	std::wstring widePath = ConvertUtf8ToWide(utf8FilePath);
	//変換失敗、もしくは元々空ならこの先の意味がないので戻る
	if (widePath.empty()) {
		return false;
	}

	//画像全体をデコードせず、ヘッダ情報（サイズ等）だけを取得する
	//ここが一番大事
	//画像の幅・高さを含むヘッダ情報が格納
	DirectX::TexMetadata metadata;
	HRESULT hr = DirectX::GetMetadataFromWICFile(widePath.c_str(), DirectX::WIC_FLAGS_NONE, metadata);
	//これは対応していない画像フォーマット、ファイルがないなど、つまりファイルを開けなかったときに通る
	if (FAILED(hr)) {
		return false;
	}

	//画像サイズの取り出し
	//TexMetadataのwidth/heightはsize_t型のため、int型へ変換して受け取る
	outWidth = static_cast<int>(metadata.width);
	outHeight = static_cast<int>(metadata.height);
	return true;
}
