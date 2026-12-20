#include "../../headerFolder/System/PsdReader.h"
#include "../../headerFolder/System/ConsoleLogger.h" //ログはコンソールへ

#include <algorithm> //(std::max)
#include <fstream>
#include <iterator>

namespace {
	//PSD はビッグエンディアン（大きい桁が先）。読み出しは全部この小さな読み手で行い、範囲外は「壊れている」にする
	struct Reader
	{
		const std::vector<uint8_t>& data;
		std::size_t pos = 0;
		bool ok = true;

		bool Has(std::size_t n) { if (pos + n > data.size()) ok = false; return ok; }
		uint8_t U8() { if (!Has(1)) return 0; return data[pos++]; }
		uint16_t U16() { if (!Has(2)) return 0; const uint16_t v = static_cast<uint16_t>((data[pos] << 8) | data[pos + 1]); pos += 2; return v; }
		int16_t I16() { return static_cast<int16_t>(U16()); }
		uint32_t U32() { if (!Has(4)) return 0; const uint32_t v = (uint32_t(data[pos]) << 24) | (uint32_t(data[pos + 1]) << 16) | (uint32_t(data[pos + 2]) << 8) | uint32_t(data[pos + 3]); pos += 4; return v; }
		int32_t I32() { return static_cast<int32_t>(U32()); }
		std::string Str(std::size_t n) { if (!Has(n)) return {}; std::string s(reinterpret_cast<const char*>(&data[pos]), n); pos += n; return s; }
		void Skip(std::size_t n) { if (Has(n)) pos += n; }
	};

	//UTF-16 の1文字（BMP の範囲）を UTF-8 にして足す（レイヤー名・グループ名用）
	void AppendUtf8(std::string& out, uint32_t c)
	{
		if (c < 0x80) out += static_cast<char>(c);
		else if (c < 0x800) { out += static_cast<char>(0xC0 | (c >> 6)); out += static_cast<char>(0x80 | (c & 0x3F)); }
		else { out += static_cast<char>(0xE0 | (c >> 12)); out += static_cast<char>(0x80 | ((c >> 6) & 0x3F)); out += static_cast<char>(0x80 | (c & 0x3F)); }
	}

	//レイヤー1枚分の記録（点は後ろにまとめて並んでいるので、先に記録だけ読む）
	struct LayerRecord
	{
		PsdLayer layer;
		struct Channel { int16_t id; uint32_t length; };
		std::vector<Channel> channels;
		bool isSection = false; //グループの始まり・区切り（中身の無いレイヤー）
	};

	//1チャンネル分の点を読む（無圧縮・RLE）。outPlane は width × height
	bool ReadChannel(Reader& r, uint32_t length, int width, int height, std::vector<uint8_t>& outPlane)
	{
		const std::size_t start = r.pos;
		const std::size_t end = start + length;
		outPlane.assign(static_cast<std::size_t>(width) * height, 0);
		if (length < 2) { r.pos = end; return true; }

		const uint16_t compression = r.U16();
		if (width > 0 && height > 0) {
			if (compression == 0) {
				//無圧縮：そのまま並んでいる
				for (std::size_t i = 0; i < outPlane.size(); ++i) outPlane[i] = r.U8();
			}
			else if (compression == 1) {
				//RLE（PackBits）：先に行ごとの長さ、続いて行の中身。n>=0 なら続く n+1 個をそのまま、n<0 なら次の1個を 1-n 回
				std::vector<uint16_t> rowLength(height);
				for (int y = 0; y < height; ++y) rowLength[y] = r.U16();
				for (int y = 0; y < height && r.ok; ++y) {
					const std::size_t rowEnd = r.pos + rowLength[y];
					int x = 0;
					while (r.pos < rowEnd && r.ok) {
						const int8_t n = static_cast<int8_t>(r.U8());
						if (n >= 0) {
							for (int k = 0; k <= n; ++k) { const uint8_t v = r.U8(); if (x < width) outPlane[static_cast<std::size_t>(y) * width + x] = v; ++x; }
						}
						else if (n != -128) {
							const uint8_t v = r.U8();
							for (int k = 0; k < 1 - n; ++k) { if (x < width) outPlane[static_cast<std::size_t>(y) * width + x] = v; ++x; }
						}
					}
					r.pos = rowEnd;
				}
			}
			else {
				ConsoleLogger::LogF("[PSD] unsupported compression {} (only raw and RLE)", compression);
				r.pos = end;
				return false;
			}
		}
		r.pos = end; //チャンネルの長さで次へ（読み残し・読み過ぎがあっても次は正しい位置から）
		return r.ok;
	}
}

bool LoadPsdLayers(const std::string& utf8Path, int& outCanvasWidth, int& outCanvasHeight, std::vector<PsdLayer>& outLayers)
{
	outLayers.clear();
	outCanvasWidth = outCanvasHeight = 0;

	//ファイルを丸ごと読む
	std::ifstream file(utf8Path, std::ios::binary);
	if (!file) {
		ConsoleLogger::LogF("[PSD] cannot open: {}", utf8Path);
		return false;
	}
	const std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
	Reader r{ bytes };

	//----- 見出し -----
	if (r.Str(4) != "8BPS" || r.U16() != 1) {
		ConsoleLogger::LogF("[PSD] not a PSD (version 1): {}", utf8Path);
		return false;
	}
	r.Skip(6);
	r.U16(); //チャンネル数（合成画像のもの。使わない）
	outCanvasHeight = static_cast<int>(r.U32());
	outCanvasWidth = static_cast<int>(r.U32());
	const uint16_t depth = r.U16();
	const uint16_t mode = r.U16();
	if (depth != 8 || mode != 3) {
		ConsoleLogger::LogF("[PSD] only 8-bit RGB is supported (depth {}, mode {}): {}", depth, mode, utf8Path);
		return false;
	}

	//色の表・画像の情報は使わないので飛ばす
	r.Skip(r.U32());
	r.Skip(r.U32());

	//----- レイヤーの情報 -----
	r.U32(); //レイヤーとマスクの情報の長さ
	r.U32(); //レイヤーの情報の長さ
	int layerCount = r.I16();
	if (layerCount < 0) layerCount = -layerCount; //負の時は「最初のアルファが合成画像の透明度」という印。数は絶対値
	if (!r.ok) {
		ConsoleLogger::LogF("[PSD] broken header: {}", utf8Path);
		return false;
	}

	std::vector<LayerRecord> records(layerCount);
	for (LayerRecord& rec : records) {
		const int top = r.I32(), left = r.I32(), bottom = r.I32(), right = r.I32();
		rec.layer.left = left;
		rec.layer.top = top;
		rec.layer.width = (std::max)(right - left, 0);
		rec.layer.height = (std::max)(bottom - top, 0);

		const uint16_t channelCount = r.U16();
		for (uint16_t c = 0; c < channelCount; ++c) {
			LayerRecord::Channel ch{};
			ch.id = r.I16();
			ch.length = r.U32();
			rec.channels.push_back(ch);
		}
		r.Skip(4); //"8BIM"
		r.Skip(4); //合成の方式
		r.U8();    //不透明度
		r.U8();    //クリッピング
		const uint8_t flags = r.U8();
		rec.layer.isHidden = (flags & 0x02) != 0;
		r.U8();    //埋め草

		const uint32_t extraLength = r.U32();
		const std::size_t extraEnd = r.pos + extraLength;
		r.Skip(r.U32()); //マスク
		r.Skip(r.U32()); //合成の範囲

		//名前（パスカル文字列。長さ＋1 を4の倍数に合わせる）
		const uint8_t nameLength = r.U8();
		rec.layer.name = r.Str(nameLength);
		r.Skip((4 - ((nameLength + 1) % 4)) % 4);

		//追加の情報：Unicode の名前（luni）と、グループの印（lsct / lsdk）
		while (r.ok && r.pos + 12 <= extraEnd) {
			r.Skip(4); //"8BIM" か "8B64"
			const std::string key = r.Str(4);
			const uint32_t length = r.U32();
			const std::size_t blockStart = r.pos;
			if (key == "luni") {
				const uint32_t count = r.U32();
				std::string name;
				for (uint32_t i = 0; i < count; ++i) AppendUtf8(name, r.U16());
				while (!name.empty() && name.back() == '\0') name.pop_back();
				rec.layer.name = name;
			}
			else if (key == "lsct" || key == "lsdk") {
				const uint32_t type = r.U32();
				rec.isSection = (type == 1 || type == 2 || type == 3); //1・2＝グループ（開・閉）、3＝区切り
			}
			r.pos = blockStart + length + (length % 2);
		}
		r.pos = extraEnd;
		if (!r.ok) {
			ConsoleLogger::LogF("[PSD] broken layer record: {}", utf8Path);
			return false;
		}
	}

	//----- 点（レイヤーの順・チャンネルの順に並んでいる） -----
	//PSD のレイヤーは「下（奥）から上（手前）」の順に入っている
	std::vector<uint8_t> plane;
	for (LayerRecord& rec : records) {
		PsdLayer& L = rec.layer;
		const std::size_t pixelCount = static_cast<std::size_t>(L.width) * L.height;
		L.rgba.assign(pixelCount * 4, 0);
		bool hasAlpha = false;
		for (const auto& ch : rec.channels) {
			if (!ReadChannel(r, ch.length, L.width, L.height, plane)) {
				ConsoleLogger::LogF("[PSD] broken channel in layer \"{}\": {}", L.name, utf8Path);
				return false;
			}
			int offset = -1;
			if (ch.id == 0) offset = 0;
			else if (ch.id == 1) offset = 1;
			else if (ch.id == 2) offset = 2;
			else if (ch.id == -1) { offset = 3; hasAlpha = true; }
			if (offset < 0) continue; //マスク（-2 など）は使わない
			for (std::size_t i = 0; i < pixelCount; ++i) L.rgba[i * 4 + offset] = plane[i];
		}
		//透明度の欄が無いレイヤーは不透明
		if (!hasAlpha) for (std::size_t i = 0; i < pixelCount; ++i) L.rgba[i * 4 + 3] = 255;
	}

	//グループの印を除き、上（手前）から順に並べ直して渡す
	for (auto it = records.rbegin(); it != records.rend(); ++it) {
		if (it->isSection) continue;
		outLayers.push_back(std::move(it->layer));
	}
	return true;
}
