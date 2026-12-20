#pragma once
#include <d3d11.h>
#include <string>

//第11週-M4：画像を読み込んだときに求める、透過・外接矩形の結果（M4-5）
//外接矩形の座標は、画像全体を指すときの既定値（common事項4のBlockShapeInputと同じ約束）に合わせ、
//左上原点・Y下向きのピクセル座標。Max側は「その1つ手前まで含む」排他的な上限（＝画像全体なら0～width）
struct TextureDecodeInfo {
	bool hasTransparency = false;  //透過を含むか（α<255のピクセルが1つでもある）
	bool hasOpaqueBounds = false;  //外接矩形があるか（α≥128のピクセルが1つも無ければfalse＝完全に透明）
	int opaqueMinX = 0;
	int opaqueMinY = 0;
	int opaqueMaxX = 0;
	int opaqueMaxY = 0;
};

HRESULT LoadTexture(ID3D11Device* device, const char* filename, ID3D11ShaderResourceView** srv);

//画像ファイルを読み込み、SRVを作る（第10週-M1。外部画像用）
//LoadTexture()と違い、失敗してもダイアログを出さない
//device       ：SRVを作るデバイス
//utf8FilePath ：UTF-8のファイルパス
//outSrv       ：作ったSRVの出力先（失敗時はnullptrが入る）。呼び出し側がRelease()する
//outWidth/outHeight：読み込んだ画像の幅・高さ（失敗時は-1が入る）
//outDecodeInfo：透過・外接矩形の出力先（第11週-M4）。省略（nullptr）すると求めない＝既存の呼び出し側の動作を変えない
//戻り値：成功時S_OK。失敗時は必ずFAILED()が真になる値
HRESULT TryLoadTextureFromFile(ID3D11Device* device, const std::string& utf8FilePath,
	ID3D11ShaderResourceView** outSrv, int& outWidth, int& outHeight, TextureDecodeInfo* outDecodeInfo = nullptr);

//指定した画像ファイルの横幅・縦幅ピクセルサイズを取得する
//DirectXTexのGetMetadataFromWICFileを使い、画像全体をデコードせずヘッダ情報のみ読む
//戻り値：取得に成功したらtrue、失敗したらfalse（失敗時、outWidth/outHeightは-1のまま）
bool GetImagePixelSize(const std::string& utf8FilePath, int& outWidth, int& outHeight);