#include "../../headerFolder/mainHeader/TitleGif.h"
#include "../../headerFolder/System/ConsoleLogger.h"	//読み込みの失敗をコンソールに出すため
#include "../../headerFolder/mainHeader/TuningParamRegistration.h"	//GetCharaKeyName()（ファイル名のキャラ名の部分）
#include "../../headerFolder/System/Renderer.h"			//反転して描く間だけ、裏面カリングを切り替えるため
#include "DirectXTex/DirectXTex.h"						//DirectX::GetWICFactory()（WIC の部品を借りる）
#include <wincodec.h>									//WIC（GIF のデコーダー・メタデータ・形式の変換）
#include <algorithm>									//std::fill_n・std::ranges::copy
#include <span>											//std::span（配列の一部を、コピーせずに指し示す窓）
#include <string>										//std::string
#include <fstream>										//std::ifstream（設定ファイルを読む）
#include <cmath>										//std::isfinite
#include <nlohmann/json.hpp>							//設定ファイル（JSON）を読む
#include <chrono>										//std::chrono::steady_clock（読み込み時間を測る）
#include <unordered_set>								//組み立てた名前の一覧（名前の間違いの警告用）
#include <cctype>										//std::tolower（拡張子の大文字・小文字をそろえる）

//【第17週-追加】タイトルの GIF 演出

using Microsoft::WRL::ComPtr;	//長いので短く書く（このファイルの中だけ）

//======================================================
// このファイルの中だけで使う小さな道具
//======================================================
namespace {

	//パスを、ConsoleLogger が期待する UTF-8 の文字列にする
	//（.string() だと OS の既定の文字コードになり、日本語のファイル名が化けるため）
	std::string PathToUtf8(const std::filesystem::path& path) {
		//C++20 から u8string() は std::u8string（char8_t の文字列）を返すので、std::string へ詰め直す
		const std::u8string u8 = path.u8string();
		return std::string(u8.begin(), u8.end());
	}

	//GIF のメタデータ（数）を1つ読む
	//reader：読み手　name：読む場所（例：L"/grctlext/Delay"）　out：読めた値の出力先
	//戻り値：読めたら true（読めなければ out は変えない）
	bool ReadGifMetadataInt(IWICMetadataQueryReader* reader, const wchar_t* name, int& out) {
		//読み手が無ければ読めない
		if (reader == nullptr) {
			return false;
		}

		//PROPVARIANT：いろいろな型の値を1つ入れられる入れ物。使う前に必ず初期化する
		PROPVARIANT value;
		PropVariantInit(&value);

		bool found = false;
		if (SUCCEEDED(reader->GetMetadataByName(name, &value))) {
			//GIF の数は 2バイト（VT_UI2）か 1バイト（VT_UI1）で入っている
			if (value.vt == VT_UI2) {
				out = value.uiVal;
				found = true;
			}
			else if (value.vt == VT_UI1) {
				out = value.bVal;
				found = true;
			}
		}

		//★入れ物の後片付けは、読めても読めなくても必ず行う★
		PropVariantClear(&value);
		return found;
	}

	//RGBA の並びから、変更しないテクスチャと SRV を作る
	//pixels：幅×高さ×4バイトの RGBA　outSrv：作った SRV の出力先
	bool CreateFrameTexture(ID3D11Device* device, std::span<const uint8_t> pixels, int width, int height,
		ComPtr<ID3D11ShaderResourceView>& outSrv) {

		//テクスチャの形（1枚・ミップマップなし・作った後は書き換えない）
		D3D11_TEXTURE2D_DESC desc{};
		desc.Width = static_cast<UINT>(width);
		desc.Height = static_cast<UINT>(height);
		desc.MipLevels = 1;								//縮小版は作らない（ドット絵は最近傍で描くので要らない）
		desc.ArraySize = 1;
		desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;		//今の PNG と同じ「R・G・B・α」の並び
		desc.SampleDesc.Count = 1;
		desc.Usage = D3D11_USAGE_IMMUTABLE;				//作った後は書き換えない
		desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;	//シェーダーから読む

		//最初の中身（1行の長さは 幅×4バイト）
		D3D11_SUBRESOURCE_DATA initData{};
		initData.pSysMem = pixels.data();
		initData.SysMemPitch = static_cast<UINT>(width * 4);

		//テクスチャを作る
		ComPtr<ID3D11Texture2D> texture;
		if (FAILED(device->CreateTexture2D(&desc, &initData, texture.GetAddressOf()))) {
			return false;
		}

		//SRV を作る（★SRV がテクスチャを掴むので、texture は関数を出る時に手放してよい★）
		if (FAILED(device->CreateShaderResourceView(texture.Get(), nullptr, outSrv.ReleaseAndGetAddressOf()))) {
			return false;
		}
		return true;
	}

	//読み込みの失敗をまとめて扱う：作りかけを捨て、ログを1回出して false を返す
	bool FailLoad(TitleGifClip& out, const std::filesystem::path& gifPath, const char* reason, HRESULT hr) {
		out.Clear();
		ConsoleLogger::LogF("[TitleGif] {} を読めませんでした（{}。hr=0x{:08X}）。この GIF は無し扱いにします",
			PathToUtf8(gifPath.filename()), reason, static_cast<unsigned>(hr));
		return false;
	}
}

//======================================================
// TitleGifClip
//======================================================

void TitleGifClip::Clear(void) {
	//既定の値の物で丸ごと上書きする
	//（frames の中の ComPtr がここで手放され、SRV が Release() される）
	*this = TitleGifClip{};
}

const TitleGifFrame* TitleGifClip::FirstFrame(void) const {
	//コマが無ければ nullptr、あれば1コマ目
	return frames.empty() ? nullptr : &frames.front();
}

const TitleGifFrame* TitleGifClip::FrameAt(int64_t elapsedMs) const {
	//1. コマが無ければ nullptr。1周の長さが 0 以下なら1コマ目（割り算できないため）
	if (frames.empty()) {
		return nullptr;
	}
	if (totalMs <= 0) {
		return &frames.front();
	}

	//2. 1周の中の時刻（ループする。elapsedMs は 0 以上で渡す約束）
	const int t = static_cast<int>(elapsedMs % totalMs);

	//3. startMs が t より大きい最初のコマを探し、その1つ前を返す
	//   （startMs は小さい順に並んでいるので、半分ずつ絞って探せる）
	//   C++20の補足：{} は「既定の比べ方（<）」、&TitleGifFrame::startMs は「各コマの startMs で比べる」という指定（射影）
	const auto next = std::ranges::upper_bound(frames, t, {}, &TitleGifFrame::startMs);
	//1コマ目の startMs は 0 なので、next が先頭になることは無い（念のため先頭なら1コマ目を返す）
	if (next == frames.begin()) {
		return &frames.front();
	}
	return &*std::prev(next);
}

//======================================================
// GIF を1本読む（仕様書4章・図G-12）
//======================================================

bool LoadTitleGifClip(ID3D11Device* device, const std::filesystem::path& gifPath, TitleGifClip& out) {
	//1. 前の中身を捨ててから始める
	out.Clear();

	//デバイスが無ければ作れない
	if (device == nullptr) {
		return FailLoad(out, gifPath, "デバイスがありません", E_POINTER);
	}

	//2. WIC の部品を借りる（★DirectXTex の持ち物なので Release() しない★）
	bool isWic2 = false;
	IWICImagingFactory* factory = DirectX::GetWICFactory(isWic2);
	if (factory == nullptr) {
		return FailLoad(out, gifPath, "WIC の部品がありません", E_FAIL);
	}

	//3. デコーダー（GIF を読む係）を作る
	ComPtr<IWICBitmapDecoder> decoder;
	HRESULT hr = factory->CreateDecoderFromFilename(gifPath.c_str(), nullptr, GENERIC_READ,
		WICDecodeMetadataCacheOnLoad, decoder.GetAddressOf());
	if (FAILED(hr)) {
		return FailLoad(out, gifPath, "ファイルを開けません", hr);
	}

	//4. 種類が GIF かを確かめる（拡張子だけ .gif の別の画像を弾く）
	GUID containerFormat{};
	hr = decoder->GetContainerFormat(&containerFormat);
	if (FAILED(hr) || containerFormat != GUID_ContainerFormatGif) {
		return FailLoad(out, gifPath, "GIF ではありません", hr);
	}

	//5. コマの数
	UINT frameCount = 0;
	hr = decoder->GetFrameCount(&frameCount);
	if (FAILED(hr) || frameCount == 0) {
		return FailLoad(out, gifPath, "コマがありません", hr);
	}

	//6. キャンバスの大きさ（GIF 全体の大きさ。読めなければ1コマ目の大きさ）
	int canvasWidth = 0;
	int canvasHeight = 0;
	{
		ComPtr<IWICMetadataQueryReader> globalReader;
		if (SUCCEEDED(decoder->GetMetadataQueryReader(globalReader.GetAddressOf()))) {
			ReadGifMetadataInt(globalReader.Get(), L"/logscrdesc/Width", canvasWidth);
			ReadGifMetadataInt(globalReader.Get(), L"/logscrdesc/Height", canvasHeight);
		}
		if (canvasWidth <= 0 || canvasHeight <= 0) {
			ComPtr<IWICBitmapFrameDecode> firstFrame;
			UINT w = 0;
			UINT h = 0;
			if (SUCCEEDED(decoder->GetFrame(0, firstFrame.GetAddressOf())) && SUCCEEDED(firstFrame->GetSize(&w, &h))) {
				canvasWidth = static_cast<int>(w);
				canvasHeight = static_cast<int>(h);
			}
		}
	}
	if (canvasWidth <= 0 || canvasHeight <= 0) {
		return FailLoad(out, gifPath, "キャンバスの大きさが分かりません", E_FAIL);
	}

	//7. 作業用の絵（全部透明）と、消し方 3 用の控え
	std::vector<uint8_t> canvas(static_cast<size_t>(canvasWidth) * canvasHeight * 4, 0);
	std::vector<uint8_t> restore;

	//8. ここまでのコマの表示時間の合計（＝次のコマの開始時刻）
	int elapsedMs = 0;
	out.frames.reserve(frameCount);

	//9. コマごとに組み立てる
	for (UINT i = 0; i < frameCount; i++) {

		//9-1. コマを取り出す
		ComPtr<IWICBitmapFrameDecode> frame;
		hr = decoder->GetFrame(i, frame.GetAddressOf());
		if (FAILED(hr)) {
			return FailLoad(out, gifPath, "コマを取り出せません", hr);
		}

		//9-2. コマのメタデータ（無い物は 0 のまま）
		int left = 0;		//キャンバスの中のコマの左端
		int top = 0;		//キャンバスの中のコマの上端
		int delayCs = 0;	//表示時間（1/100秒）
		int disposal = 0;	//このコマの後の消し方（0・1：残す／2：透明に戻す／3：前の絵に戻す）
		{
			ComPtr<IWICMetadataQueryReader> frameReader;
			if (SUCCEEDED(frame->GetMetadataQueryReader(frameReader.GetAddressOf()))) {
				ReadGifMetadataInt(frameReader.Get(), L"/imgdesc/Left", left);
				ReadGifMetadataInt(frameReader.Get(), L"/imgdesc/Top", top);
				ReadGifMetadataInt(frameReader.Get(), L"/grctlext/Delay", delayCs);
				ReadGifMetadataInt(frameReader.Get(), L"/grctlext/Disposal", disposal);
			}
		}

		//9-3. コマの大きさ
		UINT frameWidth = 0;
		UINT frameHeight = 0;
		hr = frame->GetSize(&frameWidth, &frameHeight);
		if (FAILED(hr)) {
			return FailLoad(out, gifPath, "コマの大きさが分かりません", hr);
		}

		//9-4. 消し方が 3 なら、重ねる「前」の絵を控えておく
		if (disposal == 3) {
			restore = canvas;
		}

		//9-5. コマを「R・G・B・α」の並びに変換する（GIF の透過色は α=0 になる）
		ComPtr<IWICFormatConverter> converter;
		hr = factory->CreateFormatConverter(converter.GetAddressOf());
		if (SUCCEEDED(hr)) {
			hr = converter->Initialize(frame.Get(), GUID_WICPixelFormat32bppRGBA,
				WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom);
		}
		if (FAILED(hr)) {
			return FailLoad(out, gifPath, "色の並びを変換できません", hr);
		}

		//9-6. ピクセルを取り出す
		const UINT frameStride = frameWidth * 4;
		std::vector<uint8_t> pixels(static_cast<size_t>(frameStride) * frameHeight);
		hr = converter->CopyPixels(nullptr, frameStride, static_cast<UINT>(pixels.size()), pixels.data());
		if (FAILED(hr)) {
			return FailLoad(out, gifPath, "ピクセルを取り出せません", hr);
		}

		//9-7. 不透明な点だけを、作業用の絵の (left, top) の位置に重ねる（キャンバスの外は捨てる）
		for (UINT y = 0; y < frameHeight; y++) {
			const int canvasY = top + static_cast<int>(y);
			if (canvasY < 0 || canvasY >= canvasHeight) {
				continue;
			}
			for (UINT x = 0; x < frameWidth; x++) {
				const int canvasX = left + static_cast<int>(x);
				if (canvasX < 0 || canvasX >= canvasWidth) {
					continue;
				}
				const size_t src = (static_cast<size_t>(y) * frameWidth + x) * 4;
				//α が 0（透明）の点は重ねない（下の絵が見えたまま）
				if (pixels[src + 3] == 0) {
					continue;
				}
				const size_t dst = (static_cast<size_t>(canvasY) * canvasWidth + canvasX) * 4;
				std::copy_n(&pixels[src], 4, &canvas[dst]);
			}
		}

		//9-8. 完成した絵の中で、不透明な点を囲む一番小さい長方形を求める
		int minX = canvasWidth;
		int minY = canvasHeight;
		int maxX = -1;
		int maxY = -1;
		for (int y = 0; y < canvasHeight; y++) {
			for (int x = 0; x < canvasWidth; x++) {
				if (canvas[(static_cast<size_t>(y) * canvasWidth + x) * 4 + 3] != 0) {
					minX = (std::min)(minX, x);
					minY = (std::min)(minY, y);
					maxX = (std::max)(maxX, x);
					maxY = (std::max)(maxY, y);
				}
			}
		}

		//9-9. コマを作る（全部透明なら SRV は作らない）
		TitleGifFrame gifFrame{};
		if (maxX >= 0) {
			gifFrame.offsetX = minX;
			gifFrame.offsetY = minY;
			gifFrame.width = maxX - minX + 1;
			gifFrame.height = maxY - minY + 1;

			//その範囲だけを、行ごとに書き写す
			const size_t cropStride = static_cast<size_t>(gifFrame.width) * 4;
			std::vector<uint8_t> crop(cropStride * gifFrame.height);
			const std::span<const uint8_t> canvasView(canvas);	//作業用の絵を、コピーせずに見る窓
			for (int row = 0; row < gifFrame.height; row++) {
				//書き写す元：作業用の絵の (minX, minY + row) から 幅×4バイト
				const size_t srcOffset = (static_cast<size_t>(minY + row) * canvasWidth + minX) * 4;
				std::ranges::copy(canvasView.subspan(srcOffset, cropStride), crop.begin() + row * cropStride);
			}

			//テクスチャにする
			if (!CreateFrameTexture(device, crop, gifFrame.width, gifFrame.height, gifFrame.srv)) {
				return FailLoad(out, gifPath, "テクスチャを作れません", E_FAIL);
			}
			out.textureBytes += crop.size();
		}

		//9-10. 表示時間（10ms 以下は 100ms として使う：ブラウザと同じ慣例）
		int delayMs = delayCs * 10;
		if (delayMs <= kTitleGifTinyDelayMs) {
			delayMs = kTitleGifFallbackDelayMs;
		}

		//9-11. コマを足す（開始時刻はここまでの合計）
		gifFrame.startMs = elapsedMs;
		out.frames.push_back(std::move(gifFrame));
		elapsedMs += delayMs;

		//9-12. このコマの消し方を、次のコマのために行う
		if (disposal == 2) {
			//コマの範囲（キャンバスの外は切る）を透明に戻す
			const int x0 = (std::max)(left, 0);
			const int y0 = (std::max)(top, 0);
			const int x1 = (std::min)(left + static_cast<int>(frameWidth), canvasWidth);
			const int y1 = (std::min)(top + static_cast<int>(frameHeight), canvasHeight);
			for (int y = y0; y < y1; y++) {
				if (x1 > x0) {
					std::fill_n(&canvas[(static_cast<size_t>(y) * canvasWidth + x0) * 4], (x1 - x0) * 4, uint8_t{ 0 });
				}
			}
		}
		else if (disposal == 3 && !restore.empty()) {
			//重ねる前の絵に戻す
			canvas = restore;
		}
		//0・1 は何もしない（そのまま残す）
	}

	//10. 仕上げ（足元の基準点の既定値は、キャンバスの下端の中央）
	out.canvasWidth = canvasWidth;
	out.canvasHeight = canvasHeight;
	out.totalMs = elapsedMs;
	out.anchorX = canvasWidth * 0.5f;
	out.anchorY = static_cast<float>(canvasHeight);
	out.scale = 1.0f;
	out.loaded = true;
	return true;
}

//======================================================
// 足元の基準点・倍率の設定ファイルを読む（仕様書6章）
//======================================================

void LoadTitleGifSettings(const std::filesystem::path& jsonPath, TitleGifClip& clip) {
	//1. ファイルが無ければ何もしない（ログも出さない。設定ファイルは任意）
	std::error_code ec;	//exists() を例外なしで使うための入れ物
	if (!std::filesystem::exists(jsonPath, ec)) {
		return;
	}

	//ログに出すファイル名（UTF-8）
	const std::string fileName = PathToUtf8(jsonPath.filename());

	//2. 開いて JSON として読む（第3引数 false：壊れていても例外を投げず「壊れた値」を返す）
	std::ifstream file(jsonPath);
	if (!file) {
		ConsoleLogger::LogF("[TitleGif] {} を開けません。足元・倍率は既定のまま使います", fileName);
		return;
	}
	const nlohmann::json root = nlohmann::json::parse(file, nullptr, false);
	if (root.is_discarded() || !root.is_object()) {
		ConsoleLogger::LogF("[TitleGif] {} が JSON として読めません。足元・倍率は既定のまま使います", fileName);
		return;
	}

	//3. 鍵を1つ読む小さなラムダ（3つとも同じ手順なのでまとめる）
	//key：鍵の名前　out：通った時に入れる先　mustBePositive：0 以下を不正とするか（scale 用）
	//C++の補足：[&] は「周りの変数（root・fileName）を参照で使える」という意味
	auto readNumber = [&](const char* key, float& out, bool mustBePositive) {
		//鍵が無ければ、その値だけ既定のまま（ログなし）
		if (!root.contains(key)) {
			return;
		}
		const nlohmann::json& value = root[key];
		//数でなければログを出して既定のまま
		if (!value.is_number()) {
			ConsoleLogger::LogF("[TitleGif] {} の {} が数ではないので、既定の値を使います", fileName, key);
			return;
		}
		const float number = value.get<float>();
		//有限でない・（scale なら）0 以下ならログを出して既定のまま
		if (!std::isfinite(number) || (mustBePositive && number <= 0.0f)) {
			ConsoleLogger::LogF("[TitleGif] {} の {} が不正な値（{}）なので、既定の値を使います", fileName, key, number);
			return;
		}
		//通ったので上書きする（★基準点はキャンバスの外でもそのまま使う★）
		out = number;
	};

	readNumber("anchorX", clip.anchorX, false);
	readNumber("anchorY", clip.anchorY, false);
	readNumber("scale", clip.scale, true);
}

//======================================================
// TitleGifSet（仕様書7章）
//======================================================

TitleGifClip& TitleGifSet::At(Character::CharactersID charaID, TitleGifKind kind, TitleGifFacing facing) {
	//[キャラ][種類][向き] の順に番号で引く
	return m_clips[static_cast<size_t>(charaID)][static_cast<size_t>(kind)][static_cast<size_t>(facing)];
}

const TitleGifClip& TitleGifSet::At(Character::CharactersID charaID, TitleGifKind kind, TitleGifFacing facing) const {
	//const の関数（Pick など）から読む時は、こちらが選ばれる
	return m_clips[static_cast<size_t>(charaID)][static_cast<size_t>(kind)][static_cast<size_t>(facing)];
}

void TitleGifSet::Release(void) {
	//全部の GIF のコマを捨てる（中の ComPtr が SRV を Release() する）
	for (auto& byKind : m_clips) {
		for (auto& byFacing : byKind) {
			for (TitleGifClip& clip : byFacing) {
				clip.Clear();
			}
		}
	}
}

void TitleGifSet::Load(ID3D11Device* device) {
	//1. 前の中身を捨てる（二重に読んでも漏れないように）
	Release();

	//2. 時間を計り始める（時計の時刻合わせの影響を受けない steady_clock を使う）
	const auto startTime = std::chrono::steady_clock::now();

	//3. フォルダが無ければ、全員を立ち絵で描く
	const std::filesystem::path folder = kTitleGifFolder;
	std::error_code ec;	//例外を投げずに確かめるための入れ物
	if (!std::filesystem::is_directory(folder, ec)) {
		ConsoleLogger::LogF("[TitleGif] {} が見つかりません。全員を立ち絵で描きます", kTitleGifFolder);
		return;
	}

	//4. 期待する名前を組み立てながら、ある物を読む
	std::unordered_set<std::string> expectedNames;	//組み立てた名前（5. の警告に使う）
	int loadedCount = 0;							//読めた本数
	size_t totalBytes = 0;							//テクスチャの大きさの合計

	for (int c = 0; c < Character::RandomCharaID; c++) {
		const auto charaID = static_cast<Character::CharactersID>(c);
		for (size_t k = 0; k < kTitleGifKindNames.size(); k++) {
			for (const TitleGifFacing facing : { TitleGifFacing::Left, TitleGifFacing::Right }) {

				//名前：キャラ名_種類（右なら _R）.gif　例：CAESIUS_Walk.gif
				std::string name = std::string(GetCharaKeyName(charaID)) + "_" + kTitleGifKindNames[k];
				if (facing == TitleGifFacing::Right) {
					name += kTitleGifRightSuffix;
				}
				name += ".gif";
				expectedNames.insert(name);

				//無ければ次へ（無いのは普通のこと。ログは出さない）
				std::filesystem::path gifPath = folder / name;
				if (!std::filesystem::exists(gifPath, ec)) {
					continue;
				}

				//読む（失敗したら、中でログが出ている）
				TitleGifClip& clip = At(charaID, static_cast<TitleGifKind>(k), facing);
				if (!LoadTitleGifClip(device, gifPath, clip)) {
					continue;
				}

				//同じ名前の設定ファイル（任意）で、足元・倍率を上書きする
				LoadTitleGifSettings(std::filesystem::path(gifPath).replace_extension(".json"), clip);

				//1本ごとのログ
				ConsoleLogger::LogF("[TitleGif] {}：{}コマ・{}ms・テクスチャ {:.1f}MB（足元 {}, {}・倍率 {}）",
					name, clip.frames.size(), clip.totalMs, clip.textureBytes / (1024.0 * 1024.0),
					clip.anchorX, clip.anchorY, clip.scale);
				loadedCount++;
				totalBytes += clip.textureBytes;
			}
		}
	}

	//5. 名前の間違いの警告：フォルダの .gif のうち、組み立てたどの名前にも当たらない物
	for (const auto& entry : std::filesystem::directory_iterator(folder, ec)) {
		if (!entry.is_regular_file(ec)) {
			continue;
		}
		//拡張子を小文字にそろえて比べる（.GIF も GIF として扱う）
		std::string ext = PathToUtf8(entry.path().extension());
		for (char& ch : ext) {
			ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
		}
		if (ext != ".gif") {
			continue;
		}
		//名前の決まりに合わなければ知らせる（読み込みはしない）
		const std::string fileName = PathToUtf8(entry.path().filename());
		if (!expectedNames.contains(fileName)) {
			ConsoleLogger::LogF("[TitleGif] {} は名前の決まり（キャラ名_Walk/Action[_R].gif）に合いません。読み込みません", fileName);
		}
	}

	//6. 合計のログ（本数・テクスチャの合計・かかった時間）
	const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - startTime);
	ConsoleLogger::LogF("[TitleGif] {}本を読みました。テクスチャ合計 {:.1f}MB・かかった時間 {}ms",
		loadedCount, totalBytes / (1024.0 * 1024.0), elapsed.count());
}

TitleGifPick TitleGifSet::Pick(Character::CharactersID charaID, TitleGifKind kind, bool facingRight) const {
	//欲しい向きと、その反対の向き
	const TitleGifFacing wanted = facingRight ? TitleGifFacing::Right : TitleGifFacing::Left;
	const TitleGifFacing other = facingRight ? TitleGifFacing::Left : TitleGifFacing::Right;

	//1. 欲しい向きの GIF があれば、そのまま描く
	const TitleGifClip& wantedClip = At(charaID, kind, wanted);
	if (wantedClip.loaded) {
		return TitleGifPick{ .clip = &wantedClip, .mirror = false };
	}

	//2. 反対の向きしか無ければ、反転して描く
	const TitleGifClip& otherClip = At(charaID, kind, other);
	if (otherClip.loaded) {
		return TitleGifPick{ .clip = &otherClip, .mirror = true };
	}

	//3. どちらも無い
	return TitleGifPick{};
}

//======================================================
// コマ1つを、足元に基準点が来るように描く（仕様書6.3・図G-7）
//======================================================

void DrawTitleGifFrame(cls_Object& board, const TitleGifClip& clip, const TitleGifFrame& frame,
	float footX, float footY, float rowScale, bool mirror) {

	//1. 全部透明なコマは何も描かない
	if (frame.srv == nullptr) {
		return;
	}

	//2. 倍率：列の倍率 × 設定ファイルの倍率
	const float s = rowScale * clip.scale;

	//3. コマの中心（キャンバスのピクセル。y は下が＋）
	const float cx = frame.offsetX + frame.width * 0.5f;
	const float cy = frame.offsetY + frame.height * 0.5f;

	//4. 基準点からコマの中心までのずれ（キャンバスのピクセル）
	const float dx = cx - clip.anchorX;
	const float dy = cy - clip.anchorY;

	//5. 画面の中心（画面は y が上で＋なので、縦のずれは引く。反転する時は横のずれを逆にする＝基準点を軸に左右を返す）
	const float drawX = footX + (mirror ? -dx : dx) * s;
	const float drawY = footY - dy * s;
	board.SetPos(MakeFloat3(drawX, drawY, 0.0f));

	//6. 大きさ（反転する時は横を負にする）
	const float sizeX = frame.width * s;
	const float sizeY = frame.height * s;
	board.SetSize(MakeFloat3(mirror ? -sizeX : sizeX, sizeY, 0.0f));

	//7. 描く
	if (!mirror) {
		board.DrawWithTexture(frame.srv.Get());
		return;
	}

	//横の大きさを負にすると、頂点の並びの向きが逆になり「裏向き」と判断されて描かれない
	//★この1枚を描く間だけ裏面カリングを切り、描いたらすぐ元に戻す★（PlayableCharacter::DrawClipFrame() と同じ作法）
	const CullMode previousCullMode = Renderer::GetCullMode();	//今の設定を覚える
	Renderer::SetCullMode(CullMode_None);
	board.DrawWithTexture(frame.srv.Get());
	Renderer::SetCullMode(previousCullMode);
}
