#include "../../headerFolder/System/SoundBank.h"
#include "../../headerFolder/System/ConsoleLogger.h"
#include <fstream>
#include <iterator>
#include <cstring>
#include <algorithm>     //std::clamp
#include <filesystem>    //【サウンドの仕組み】拡張子を見る
#include <wrl/client.h>  //【サウンドの仕組み】ComPtr（Media Foundation の物を自動で手放す）
#include <mfapi.h>       //【サウンドの仕組み】Media Foundation（mp3 を PCM に変換）
#include <mfidl.h>
#include <mfreadwrite.h>
#include "imgui/imgui.h" //【サウンドの仕組み】Debug の窓「音」
#include "../../headerFolder/System/ToolUi.h" //【ツールの共通の土台】説明・幅の部品

#pragma comment(lib, "xaudio2.lib")
#pragma comment(lib, "mfplat.lib")      //【サウンドの仕組み】MFStartup・MFCreateMediaType など
#pragma comment(lib, "mfreadwrite.lib") //【サウンドの仕組み】MFCreateSourceReaderFromURL
#pragma comment(lib, "mfuuid.lib")      //【サウンドの仕組み】MFMediaType_Audio などの GUID

namespace {
	constexpr const char* kBgmFolder = "asset/sound/bgm/";
	constexpr const char* kSeFolder = "asset/sound/se/";

	//4文字の印（"RIFF" など）を数にする
	constexpr uint32_t FourCC(char a, char b, char c, char d)
	{
		return static_cast<uint32_t>(static_cast<uint8_t>(a)) | (static_cast<uint32_t>(static_cast<uint8_t>(b)) << 8)
			| (static_cast<uint32_t>(static_cast<uint8_t>(c)) << 16) | (static_cast<uint32_t>(static_cast<uint8_t>(d)) << 24);
	}
	uint32_t ReadU32(const std::vector<BYTE>& b, std::size_t at)
	{
		return static_cast<uint32_t>(b[at]) | (static_cast<uint32_t>(b[at + 1]) << 8) | (static_cast<uint32_t>(b[at + 2]) << 16) | (static_cast<uint32_t>(b[at + 3]) << 24);
	}

	//止める・消すの印（"" ・ "-" ・ "stop"）
	bool IsStopWord(const std::string& s) { return s.empty() || s == "-" || s == "stop"; }

	//【日本語のファイル名】UTF-8 の文字列 → ファイルのパス
	//★std::string をそのまま渡すと、Windows は「Shift-JIS などの昔の文字」として読むので、UTF-8 の日本語の名前が見つからない★
	//そこで一度ワイド文字（UTF-16）に直してからパスにする（会話の演出・Debug の窓から来る名前は UTF-8）
	std::filesystem::path Utf8ToPath(const std::string& utf8)
	{
		const int len = MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), static_cast<int>(utf8.size()), nullptr, 0);
		std::wstring wide(static_cast<std::size_t>((std::max)(len, 0)), L'\0');
		if (len > 0) MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), static_cast<int>(utf8.size()), wide.data(), len);
		return std::filesystem::path(wide);
	}
}

SoundBank& SoundBank::Get()
{
	static SoundBank instance;
	return instance;
}

//--------------------------------------------------------------------------------------
// XAudio2 を作る（1回だけ試す。COM は MainApplication が初期化済み）
//--------------------------------------------------------------------------------------
bool SoundBank::EnsureInit()
{
	if (m_xaudio != nullptr) return true;
	if (m_initTried) return false;
	m_initTried = true;
	HRESULT hr = XAudio2Create(&m_xaudio, 0);
	if (FAILED(hr)) {
		ConsoleLogger::LogF("[SoundBank] XAudio2 could not be created ({:#010x}). talk sounds are disabled", static_cast<uint32_t>(hr));
		m_xaudio = nullptr;
		return false;
	}
	hr = m_xaudio->CreateMasteringVoice(&m_master);
	if (FAILED(hr)) {
		ConsoleLogger::LogF("[SoundBank] mastering voice could not be created ({:#010x}). talk sounds are disabled", static_cast<uint32_t>(hr));
		m_xaudio->Release();
		m_xaudio = nullptr;
		return false;
	}

	//【サウンドの仕組み】BGM・効果音の音量をまとめて変えるサブミックスの声（マスターと同じチャンネル数・サンプルレート）
	//作れなければ、音量の分けは効かないが、マスターへ直接送って鳴らす（音全体は止めない）
	XAUDIO2_VOICE_DETAILS masterDetails{};
	m_master->GetVoiceDetails(&masterDetails);
	if (FAILED(m_xaudio->CreateSubmixVoice(&m_bgmSubmix, masterDetails.InputChannels, masterDetails.InputSampleRate))) {
		ConsoleLogger::Log("[SoundBank] bgm submix could not be created (bgm volume is not separated)");
		m_bgmSubmix = nullptr;
	}
	if (FAILED(m_xaudio->CreateSubmixVoice(&m_seSubmix, masterDetails.InputChannels, masterDetails.InputSampleRate))) {
		ConsoleLogger::Log("[SoundBank] se submix could not be created (se volume is not separated)");
		m_seSubmix = nullptr;
	}
	ApplyVolumes(); //作る前に決めた音量も、ここで当てる
	return true;
}

//--------------------------------------------------------------------------------------
//【サウンドの仕組み】BGM・効果音のサブミックスへ送る声を作る（サブミックスが無ければマスターへ直接）
//--------------------------------------------------------------------------------------
bool SoundBank::CreateVoice(IXAudio2SourceVoice** outVoice, const Clip& clip, bool isBgm)
{
	IXAudio2SubmixVoice* submix = isBgm ? m_bgmSubmix : m_seSubmix;
	XAUDIO2_SEND_DESCRIPTOR send{ 0, submix };
	XAUDIO2_VOICE_SENDS sends{ 1, &send };
	return SUCCEEDED(m_xaudio->CreateSourceVoice(outVoice, reinterpret_cast<const WAVEFORMATEX*>(&clip.format), 0,
		XAUDIO2_DEFAULT_FREQ_RATIO, nullptr, (submix != nullptr) ? &sends : nullptr));
}

//--------------------------------------------------------------------------------------
//【サウンドの仕組み】音量（全体＝マスター・BGM／効果音＝サブミックス）
//--------------------------------------------------------------------------------------
void SoundBank::SetVolume(VolumeKind kind, float volume)
{
	m_volumes[static_cast<int>(kind)] = std::clamp(volume, 0.0f, 1.0f);
	ApplyVolumes();
}

void SoundBank::ApplyVolumes()
{
	if (m_master != nullptr) m_master->SetVolume(m_volumes[static_cast<int>(VolumeKind::Master)]);
	if (m_bgmSubmix != nullptr) m_bgmSubmix->SetVolume(m_volumes[static_cast<int>(VolumeKind::Bgm)]);
	if (m_seSubmix != nullptr) m_seSubmix->SetVolume(m_volumes[static_cast<int>(VolumeKind::Se)]);
}

//--------------------------------------------------------------------------------------
//【サウンドの仕組み】Media Foundation で mp3 などを 16bit PCM に変換する（丸ごと変換して Clip に入れる）
//--------------------------------------------------------------------------------------
bool SoundBank::DecodeWithMediaFoundation(const std::string& path, Clip& out)
{
	using Microsoft::WRL::ComPtr;

	//UTF-8 のパス → ワイド文字（Media Foundation はワイド文字のパスを受け取る）
	const int wideLen = MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, nullptr, 0);
	if (wideLen <= 0) return false;
	std::wstring widePath(static_cast<std::size_t>(wideLen), L'\0');
	MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, widePath.data(), wideLen);

	//ファイルを読む物（音の流れだけを選ぶ）
	ComPtr<IMFSourceReader> reader;
	if (FAILED(MFCreateSourceReaderFromURL(widePath.c_str(), nullptr, reader.GetAddressOf()))) return false;
	reader->SetStreamSelection(static_cast<DWORD>(MF_SOURCE_READER_ALL_STREAMS), FALSE);
	reader->SetStreamSelection(static_cast<DWORD>(MF_SOURCE_READER_FIRST_AUDIO_STREAM), TRUE);

	//出してほしい形：PCM・16bit（チャンネル数とサンプルレートは元のまま）
	ComPtr<IMFMediaType> request;
	if (FAILED(MFCreateMediaType(request.GetAddressOf()))) return false;
	request->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio);
	request->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_PCM);
	request->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, 16);
	if (FAILED(reader->SetCurrentMediaType(static_cast<DWORD>(MF_SOURCE_READER_FIRST_AUDIO_STREAM), nullptr, request.Get()))) return false;

	//実際に出てくる形を、XAudio2 に渡す WAVEFORMATEX にする
	ComPtr<IMFMediaType> actual;
	if (FAILED(reader->GetCurrentMediaType(static_cast<DWORD>(MF_SOURCE_READER_FIRST_AUDIO_STREAM), actual.GetAddressOf()))) return false;
	WAVEFORMATEX* wfx = nullptr;
	UINT32 wfxSize = 0;
	if (FAILED(MFCreateWaveFormatExFromMFMediaType(actual.Get(), &wfx, &wfxSize)) || wfx == nullptr) return false;
	std::memset(&out.format, 0, sizeof(out.format));
	std::memcpy(&out.format, wfx, (std::min)(static_cast<std::size_t>(wfxSize), sizeof(out.format)));
	CoTaskMemFree(wfx); //Media Foundation が確保した物は、これで手放す

	//終わりまで読んで、PCM を後ろへつなげていく
	out.data.clear();
	while (true) {
		DWORD flags = 0;
		ComPtr<IMFSample> sample;
		if (FAILED(reader->ReadSample(static_cast<DWORD>(MF_SOURCE_READER_FIRST_AUDIO_STREAM), 0, nullptr, &flags, nullptr, sample.GetAddressOf()))) return false;
		if (flags & MF_SOURCE_READERF_ENDOFSTREAM) break;
		if (!sample) continue;
		ComPtr<IMFMediaBuffer> buffer;
		if (FAILED(sample->ConvertToContiguousBuffer(buffer.GetAddressOf()))) return false;
		BYTE* bytes = nullptr;
		DWORD length = 0;
		if (FAILED(buffer->Lock(&bytes, nullptr, &length))) return false;
		out.data.insert(out.data.end(), bytes, bytes + length);
		buffer->Unlock();
	}
	return !out.data.empty();
}

//--------------------------------------------------------------------------------------
//【サウンドの仕組み】先に読んでおく
//--------------------------------------------------------------------------------------
void SoundBank::Preload(const std::string& file, bool isBgm)
{
	if (IsStopWord(file)) return;
	LoadClip(std::string(isBgm ? kBgmFolder : kSeFolder) + file);
}

//--------------------------------------------------------------------------------------
// WAV を読む（RIFF の中の "fmt " と "data" を探す）
//--------------------------------------------------------------------------------------
bool SoundBank::ParseWav(const std::vector<BYTE>& b, Clip& out)
{
	if (b.size() < 12 || ReadU32(b, 0) != FourCC('R', 'I', 'F', 'F') || ReadU32(b, 8) != FourCC('W', 'A', 'V', 'E')) return false;
	bool hasFormat = false, hasData = false;
	std::size_t pos = 12;
	while (pos + 8 <= b.size()) {
		const uint32_t id = ReadU32(b, pos);
		const uint32_t size = ReadU32(b, pos + 4);
		const std::size_t body = pos + 8;
		if (body + size > b.size()) break;
		if (id == FourCC('f', 'm', 't', ' ')) {
			std::memset(&out.format, 0, sizeof(out.format));
			std::memcpy(&out.format, &b[body], (std::min)(static_cast<std::size_t>(size), sizeof(out.format)));
			hasFormat = true;
		}
		else if (id == FourCC('d', 'a', 't', 'a')) {
			out.data.assign(b.begin() + static_cast<std::ptrdiff_t>(body), b.begin() + static_cast<std::ptrdiff_t>(body + size));
			hasData = true;
		}
		pos = body + size + (size & 1); //チャンクは2バイト区切り
	}
	return hasFormat && hasData && !out.data.empty();
}

const SoundBank::Clip* SoundBank::LoadClip(const std::string& path)
{
	auto it = m_clips.find(path);
	if (it != m_clips.end()) return it->second.ok ? &it->second : nullptr;

	Clip clip{};
	//【サウンドの仕組み】拡張子で読み分ける（.wav は今まで通り。それ以外（.mp3 など）は Media Foundation で変換する）
	//【日本語のファイル名】パスは UTF-8 → ワイド文字に直してから使う（日本語の名前でも見つかるように）
	const std::filesystem::path fsPath = Utf8ToPath(path);
	std::wstring wideExt = fsPath.extension().wstring();
	std::string ext;
	for (wchar_t c : wideExt) ext.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c < 128 ? c : 0)))); //拡張子は英字なので、そのまま小文字にする
	std::ifstream file(fsPath, std::ios::binary);
	if (!file) {
		ConsoleLogger::LogF("[SoundBank] file not found: {}", path);
	}
	else if (ext != ".wav") {
		file.close();
		if (!m_mfStarted) {
			//Media Foundation は、初めて使う時に1回だけ始める（COM は MainApplication が STA で初期化済み）
			m_mfStarted = SUCCEEDED(MFStartup(MF_VERSION, MFSTARTUP_NOSOCKET));
			if (!m_mfStarted) ConsoleLogger::Log("[SoundBank] Media Foundation could not be started (mp3 is disabled)");
		}
		clip.ok = m_mfStarted && DecodeWithMediaFoundation(path, clip);
		if (!clip.ok) ConsoleLogger::LogF("[SoundBank] could not decode: {}", path);
		else ConsoleLogger::LogF("[SoundBank] decoded: {} ({} bytes PCM)", path, clip.data.size());
	}
	else {
		const std::vector<BYTE> bytes((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
		clip.ok = ParseWav(bytes, clip);
		if (!clip.ok) ConsoleLogger::LogF("[SoundBank] not a PCM WAV: {}", path);
	}
	//読めなかった物も覚える（毎回探してログを出し直さない）
	it = m_clips.emplace(path, std::move(clip)).first;
	return it->second.ok ? &it->second : nullptr;
}

//--------------------------------------------------------------------------------------
// BGM
//--------------------------------------------------------------------------------------
void SoundBank::PlayBgm(const std::string& file, float fadeSeconds)
{
	if (IsStopWord(file)) { StopBgm(fadeSeconds); return; }
	if (file == m_bgm[0].file && m_bgm[0].voice != nullptr) return; //同じ曲は続きのまま
	if (!EnsureInit()) return;
	const Clip* clip = LoadClip(std::string(kBgmFolder) + file);
	if (clip == nullptr) return;

	//今の曲は下げる側へ（前に下げていた曲は、すぐ止める）
	DestroyBgm(m_bgm[1]);
	m_bgm[1] = m_bgm[0];
	m_bgm[0] = BgmVoice{};
	if (m_bgm[1].voice != nullptr) {
		m_bgm[1].target = 0.0f;
		m_bgm[1].speed = (fadeSeconds > 0.0f) ? 1.0f / fadeSeconds : 0.0f;
	}

	//次の曲を作って、0 から上げる
	IXAudio2SourceVoice* voice = nullptr;
	if (!CreateVoice(&voice, *clip, true)) { //【サウンドの仕組み】BGM のサブミックスへ送る
		ConsoleLogger::LogF("[SoundBank] bgm voice could not be created: {}", file);
		return;
	}
	XAUDIO2_BUFFER buffer{};
	buffer.AudioBytes = static_cast<UINT32>(clip->data.size());
	buffer.pAudioData = clip->data.data();
	buffer.Flags = XAUDIO2_END_OF_STREAM;
	buffer.LoopCount = XAUDIO2_LOOP_INFINITE;
	voice->SubmitSourceBuffer(&buffer);
	const float startVolume = (fadeSeconds > 0.0f) ? 0.0f : 1.0f;
	voice->SetVolume(startVolume);
	voice->Start(0);
	m_bgm[0] = BgmVoice{ voice, file, startVolume, 1.0f, (fadeSeconds > 0.0f) ? 1.0f / fadeSeconds : 0.0f };
	ConsoleLogger::LogF("[SoundBank] bgm: {} (fade {}s)", file, fadeSeconds);
}

void SoundBank::StopBgm(float fadeSeconds)
{
	for (BgmVoice& b : m_bgm) {
		if (b.voice == nullptr) continue;
		if (fadeSeconds <= 0.0f) { DestroyBgm(b); continue; }
		b.target = 0.0f;
		b.speed = 1.0f / fadeSeconds;
	}
	//今の曲を「下げる側」へ回す（次の PlayBgm で同じ曲を頼まれた時に、頭から流し直せるように）
	if (m_bgm[0].voice != nullptr) {
		DestroyBgm(m_bgm[1]);
		m_bgm[1] = m_bgm[0];
		m_bgm[0] = BgmVoice{};
	}
	m_bgm[0].file.clear();
}

void SoundBank::DestroyBgm(BgmVoice& b)
{
	if (b.voice != nullptr) {
		b.voice->Stop(0);
		b.voice->DestroyVoice();
	}
	b = BgmVoice{};
}

//--------------------------------------------------------------------------------------
// 効果音
//--------------------------------------------------------------------------------------
void SoundBank::PlaySe(const std::string& file)
{
	if (IsStopWord(file) || !EnsureInit()) return;
	const Clip* clip = LoadClip(std::string(kSeFolder) + file);
	if (clip == nullptr) return;

	//鳴らせる数を超えたら、一番古い物を止める
	if (m_seVoices.size() >= kMaxSeVoices) {
		m_seVoices.front()->Stop(0);
		m_seVoices.front()->DestroyVoice();
		m_seVoices.erase(m_seVoices.begin());
	}
	IXAudio2SourceVoice* voice = nullptr;
	if (!CreateVoice(&voice, *clip, false)) { //【サウンドの仕組み】効果音のサブミックスへ送る
		ConsoleLogger::LogF("[SoundBank] se voice could not be created: {}", file);
		return;
	}
	XAUDIO2_BUFFER buffer{};
	buffer.AudioBytes = static_cast<UINT32>(clip->data.size());
	buffer.pAudioData = clip->data.data();
	buffer.Flags = XAUDIO2_END_OF_STREAM;
	voice->SubmitSourceBuffer(&buffer);
	voice->Start(0);
	m_seVoices.push_back(voice);
}

//--------------------------------------------------------------------------------------
// 毎フレーム
//--------------------------------------------------------------------------------------
void SoundBank::Update(float dt)
{
	if (m_xaudio == nullptr) return;

	//BGM のフェード
	for (BgmVoice& b : m_bgm) {
		if (b.voice == nullptr) continue;
		if (b.speed <= 0.0f) b.volume = b.target;
		else if (b.volume < b.target) b.volume = (std::min)(b.volume + b.speed * dt, b.target);
		else if (b.volume > b.target) b.volume = (std::max)(b.volume - b.speed * dt, b.target);
		b.voice->SetVolume(b.volume);
	}
	//下げきった前の曲は止める
	if (m_bgm[1].voice != nullptr && m_bgm[1].volume <= 0.0f) DestroyBgm(m_bgm[1]);

	//鳴り終わった効果音を片付ける
	for (auto it = m_seVoices.begin(); it != m_seVoices.end();) {
		XAUDIO2_VOICE_STATE state{};
		(*it)->GetState(&state, XAUDIO2_VOICE_NOSAMPLESPLAYED);
		if (state.BuffersQueued == 0) {
			(*it)->DestroyVoice();
			it = m_seVoices.erase(it);
		}
		else {
			++it;
		}
	}
}

//--------------------------------------------------------------------------------------
// 手放す
//--------------------------------------------------------------------------------------
void SoundBank::Release()
{
	DestroyBgm(m_bgm[0]);
	DestroyBgm(m_bgm[1]);
	for (IXAudio2SourceVoice* v : m_seVoices) { v->Stop(0); v->DestroyVoice(); }
	m_seVoices.clear();
	//【サウンドの仕組み】サブミックスは、送ってくる声を全部消した後・マスターより先に消す
	if (m_bgmSubmix != nullptr) { m_bgmSubmix->DestroyVoice(); m_bgmSubmix = nullptr; }
	if (m_seSubmix != nullptr) { m_seSubmix->DestroyVoice(); m_seSubmix = nullptr; }
	if (m_master != nullptr) { m_master->DestroyVoice(); m_master = nullptr; }
	if (m_xaudio != nullptr) { m_xaudio->Release(); m_xaudio = nullptr; }
	m_clips.clear();
	m_initTried = false;
	//【サウンドの仕組み】Media Foundation も終える（COM の終了より前に呼ばれる）
	if (m_mfStarted) { MFShutdown(); m_mfStarted = false; }
}

//--------------------------------------------------------------------------------------
//【ツールの共通の土台】Debug の窓「開発用の調整」の「音」タブ（窓は ToolUi::DrawTabWindow が開く）
//--------------------------------------------------------------------------------------
void SoundBank::DrawDebugTab()
{
#ifdef _DEBUG
	//ここでできること（U5）
	ToolUi::TabLead("音量の調整と、音を試しに鳴らす");

	//音量（全体・BGM・効果音）
	ImGui::SeparatorText("音量");
	const char* names[] = { "全体", "BGM", "効果音" };
	for (int i = 0; i < static_cast<int>(VolumeKind::Count); ++i) {
		float v = m_volumes[i];
		if (ImGui::SliderFloat(names[i], &v, 0.0f, 1.0f, "%.2f")) SetVolume(static_cast<VolumeKind>(i), v);
	}

	//試しに鳴らす（入力欄は文字 14 個分にして、横の「(?)」の場所を残す）
	ImGui::SeparatorText("試しに鳴らす");
	ImGui::SetNextItemWidth(ToolUi::Em(14.0f));
	ImGui::InputTextWithHint("##soundFile", "ファイル名（例 Stage1.mp3）", m_debugFile, IM_ARRAYSIZE(m_debugFile));
	ToolUi::HelpMarker("BGM は asset/sound/bgm/、効果音は asset/sound/se/ の中のファイル名（.wav・.mp3）。");

	//ボタンは2行に分ける（3つを1行にすると、24px では窓の幅を超える）
	if (ImGui::Button("BGM を流す")) PlayBgm(m_debugFile, 1.0f);
	ImGui::SameLine();
	if (ImGui::Button("BGM を止める")) StopBgm(1.0f);
	if (ImGui::Button("効果音を鳴らす")) PlaySe(m_debugFile);
	ImGui::Text("今の BGM：%s", m_bgm[0].file.empty() ? "なし" : m_bgm[0].file.c_str());
#endif
}
