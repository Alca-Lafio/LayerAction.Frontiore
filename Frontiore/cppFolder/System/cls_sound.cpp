#include "../../headerFolder/System/cls_sound.h"
#include "../../headerFolder/System/ConsoleLogger.h" //【第17週-M2-1】初期化の失敗をログに出すため

#include <cstring>
#include <cstdint> //【第17週-M2-1】uint32_t（HRESULTを符号なしに直してログに出す）を使うために必要

#ifdef _XBOX //Big-Endian
#define fourccRIFF 'RIFF'
#define fourccDATA 'data'
#define fourccFMT  'fmt '
#define fourccWAVE 'WAVE'
#define fourccXWMA 'XWMA'
#define fourccDPDS 'dpds'
#endif
#ifndef _XBOX //Little-Endian
#define fourccRIFF 'FFIR'
#define fourccDATA 'atad'
#define fourccFMT  ' tmf'
#define fourccWAVE 'EVAW'
#define fourccXWMA 'AMWX'
#define fourccDPDS 'sdpd'
#endif

//=========================
// Fade更新
//=========================
void cls_Sound::UpdateFade(FadeValue& fv, float dt)
{
	if (fv.speedPerSec <= 0.0f)
	{
		fv.current = fv.target;
		return;
	}

	const float diff = fv.target - fv.current;
	const float step = fv.speedPerSec * dt;

	if (diff > 0.0f)
	{
		fv.current = (diff <= step) ? fv.target : (fv.current + step);
	}
	else if (diff < 0.0f)
	{
		fv.current = (-diff <= step) ? fv.target : (fv.current - step);
	}
}

//=========================
// Voice生成（Submixへ接続）
//=========================
HRESULT cls_Sound::CreateVoiceToSubmix(IXAudio2SourceVoice** outVoice, const WAVEFORMATEX* wfx, IXAudio2Voice* dest)
{
	if (!outVoice || !wfx || !dest) return E_INVALIDARG;

	XAUDIO2_SEND_DESCRIPTOR sendDesc{};
	sendDesc.Flags = 0;
	sendDesc.pOutputVoice = dest;

	XAUDIO2_VOICE_SENDS sends{};
	sends.SendCount = 1;
	sends.pSends = &sendDesc;

	return m_pXAudio2->CreateSourceVoice(
		outVoice,
		wfx,
		0,
		XAUDIO2_DEFAULT_FREQ_RATIO,
		nullptr,
		&sends,
		nullptr
	);
}

//=========================
// BGM内部
//=========================
void cls_Sound::StartBgmNow(SOUND_LABEL label)
{
	if (!IsBgmLabel(label)) return;
	if (!m_pBgmVoice) return;

	// 頭から再生（切替時）
	m_pBgmVoice->Stop(0);
	m_pBgmVoice->FlushSourceBuffers();

	HRESULT hr = m_pBgmVoice->SubmitSourceBuffer(&m_buffer[(int)label]);
	if (FAILED(hr)) return;

	m_pBgmVoice->Start(0);
	m_currentBgm = label;
}

void cls_Sound::StopBgmNow(bool resetToHead)
{
	if (!m_pBgmVoice) return;

	m_pBgmVoice->Stop(0);
	if (resetToHead)
	{
		m_pBgmVoice->FlushSourceBuffers();
	}
}

//=============================================================================
// 初期化（入口）
//【第17週-M2-1】本体は InitCore()。ここでは結果を見て、失敗なら1回だけログを出す
//=============================================================================
HRESULT cls_Sound::Init()
{
	//どの段階まで進んだかの記録を用意する
	SoundInitProgress progress;

	//本体を呼ぶ（失敗した時も、本体の中で Uninit() による後始末は済んでいる）
	const HRESULT hr = InitCore(progress);

	//★S_OK 以外は全部失敗として扱う★（WAVでない時に返る S_FALSE は、FAILED() では失敗にならないため）
	if (hr != S_OK) {
		//HRESULTは符号付きなので、uint32_t に直してから16進数で出す（{:#010x}＝0x付き・0埋め・全体10文字）
		ConsoleLogger::LogF("[Sound] 初期化に失敗しました（段階={}, ファイル={}, HRESULT={:#010x}）。サウンドを無効にして続行します",
			progress.stage, progress.fileName, static_cast<uint32_t>(hr));
	}
	return hr;
}

//=============================================================================
// 初期化（本体）
//【第17週-M2-1】旧 Init() の中身をそのまま移し、段階に入るたびに progress を書き換えるようにした
//=============================================================================
HRESULT cls_Sound::InitCore(SoundInitProgress& progress)
{
	HRESULT hr;

	HANDLE hFile;
	DWORD  dwChunkSize = 0;
	DWORD  dwChunkPosition = 0;
	DWORD  filetype = 0;

	//【第17週-M2-1】COMは MainApplication::InitApp() が初期化し、UninitApp() が終了する
	//★このクラスではCOMに触らない★（ここで初期化・終了すると回数がずれ、ゲームの終了処理の途中でCOMが終わってしまう）

	// XAudio2
	progress.stage = "XAudio2の作成";
	hr = XAudio2Create(&m_pXAudio2, 0);
	if (FAILED(hr)) {
		return hr;
	}

	// Mastering Voice
	progress.stage = "マスターボイスの作成";
	hr = m_pXAudio2->CreateMasteringVoice(&m_pMasteringVoice);
	if (FAILED(hr)) {
		if (m_pXAudio2) { m_pXAudio2->Release(); m_pXAudio2 = nullptr; }
		return hr;
	}

	// Submix（BGM/SE分離）
	// ※簡易設定：2ch/44100。素材が異なる場合は合わせるのが理想。
	progress.stage = "サブミックス（BGM）の作成";
	hr = m_pXAudio2->CreateSubmixVoice(&m_pSubmixBGM, 2, 44100);
	if (FAILED(hr)) { Uninit(); return hr; }
	progress.stage = "サブミックス（SE）の作成";
	hr = m_pXAudio2->CreateSubmixVoice(&m_pSubmixSE, 2, 44100);
	if (FAILED(hr)) { Uninit(); return hr; }

	// 初期ボリューム
	m_bgmVol.current = m_bgmVol.target = 1.0f;
	m_seVol.current = m_seVol.target = 1.0f;
	m_masterVol.current = m_masterVol.target = 1.0f;

	// 配列初期化
	for (int i = 0; i < SOUND_LABEL_MAX; ++i)
	{
		m_DataBuffer[i] = nullptr;
		m_seRRIndex[i] = 0;
		for (int k = 0; k < SE_POLYPHONY; ++k)
		{
			m_seVoices[i][k] = nullptr;
		}
		std::memset(&m_wfx[i], 0, sizeof(WAVEFORMATEXTENSIBLE));
		std::memset(&m_buffer[i], 0, sizeof(XAUDIO2_BUFFER));
	}

	// WAVロード
	for (int i = 0; i < SOUND_LABEL_MAX; i++)
	{
		//今どのファイルを読んでいるかを記録する（失敗のログで、どのファイルで止まったかが分かるように）
		progress.stage = "WAVの読み込み";
		progress.fileName = m_param[i].filename;

		hFile = CreateFileA(m_param[i].filename, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
		if (hFile == INVALID_HANDLE_VALUE) {
			hr = HRESULT_FROM_WIN32(GetLastError());
			Uninit();
			return hr;
		}

		if (SetFilePointer(hFile, 0, NULL, FILE_BEGIN) == INVALID_SET_FILE_POINTER) {
			hr = HRESULT_FROM_WIN32(GetLastError());
			CloseHandle(hFile);
			Uninit();
			return hr;
		}

		hr = FindChunk(hFile, fourccRIFF, dwChunkSize, dwChunkPosition);
		if (FAILED(hr)) { CloseHandle(hFile); Uninit(); return hr; }

		hr = ReadChunkData(hFile, &filetype, sizeof(DWORD), dwChunkPosition);
		if (FAILED(hr)) { CloseHandle(hFile); Uninit(); return hr; }

		if (filetype != fourccWAVE) {
			CloseHandle(hFile);
			Uninit();
			return S_FALSE;
		}

		hr = FindChunk(hFile, fourccFMT, dwChunkSize, dwChunkPosition);
		if (FAILED(hr)) { CloseHandle(hFile); Uninit(); return hr; }

		hr = ReadChunkData(hFile, &m_wfx[i], dwChunkSize, dwChunkPosition);
		if (FAILED(hr)) { CloseHandle(hFile); Uninit(); return hr; }

		hr = FindChunk(hFile, fourccDATA, dwChunkSize, dwChunkPosition);
		if (FAILED(hr)) { CloseHandle(hFile); Uninit(); return hr; }

		m_DataBuffer[i] = new BYTE[dwChunkSize];
		hr = ReadChunkData(hFile, m_DataBuffer[i], dwChunkSize, dwChunkPosition);
		if (FAILED(hr)) { CloseHandle(hFile); Uninit(); return hr; }

		CloseHandle(hFile);

		// XAUDIO2_BUFFER
		m_buffer[i].AudioBytes = dwChunkSize;
		m_buffer[i].pAudioData = m_DataBuffer[i];
		m_buffer[i].Flags = XAUDIO2_END_OF_STREAM;
		m_buffer[i].LoopBegin = 0;
		m_buffer[i].LoopLength = 0;
		m_buffer[i].LoopCount = (m_param[i].bLoop) ? XAUDIO2_LOOP_INFINITE : 0;
	}

	//WAVの段階を抜けたので、ファイル名を「なし」に戻す
	progress.fileName = "なし";

	// BGM専用Voice作成（BGM000のフォーマットで作成：BGM間で形式が違う場合は注意）
	{
		progress.stage = "BGM用ボイスの作成";
		const SOUND_LABEL base = SOUND_LABEL_BGM000;
		hr = CreateVoiceToSubmix(&m_pBgmVoice, &m_wfx[(int)base].Format, (IXAudio2Voice*)m_pSubmixBGM);
		if (FAILED(hr)) { Uninit(); return hr; }
		m_currentBgm = SOUND_LABEL_MAX;
	}

	// SE用Voiceプール作成（ラベルごとに SE_POLYPHONY 本）
	progress.stage = "SE用ボイスの作成";
	for (int i = 0; i < SOUND_LABEL_MAX; ++i)
	{
		SOUND_LABEL label = (SOUND_LABEL)i;
		if (!IsSeLabel(label)) continue;

		for (int k = 0; k < SE_POLYPHONY; ++k)
		{
			hr = CreateVoiceToSubmix(&m_seVoices[i][k], &m_wfx[i].Format, (IXAudio2Voice*)m_pSubmixSE);
			if (FAILED(hr)) { Uninit(); return hr; }
		}
	}

	return S_OK;
}

//=============================================================================
// 開放処理
//=============================================================================
void cls_Sound::Uninit(void)
{
	// BGM voice
	if (m_pBgmVoice)
	{
		m_pBgmVoice->Stop(0);
		m_pBgmVoice->FlushSourceBuffers();
		m_pBgmVoice->DestroyVoice();
		m_pBgmVoice = nullptr;
	}

	// SE voices
	for (int i = 0; i < SOUND_LABEL_MAX; ++i)
	{
		for (int k = 0; k < SE_POLYPHONY; ++k)
		{
			if (m_seVoices[i][k])
			{
				m_seVoices[i][k]->Stop(0);
				m_seVoices[i][k]->FlushSourceBuffers();
				m_seVoices[i][k]->DestroyVoice();
				m_seVoices[i][k] = nullptr;
			}
		}
	}

	// WAV data
	for (int i = 0; i < SOUND_LABEL_MAX; ++i)
	{
		delete[] m_DataBuffer[i];
		m_DataBuffer[i] = nullptr;
	}

	// Submix
	if (m_pSubmixBGM) { m_pSubmixBGM->DestroyVoice(); m_pSubmixBGM = nullptr; }
	if (m_pSubmixSE) { m_pSubmixSE->DestroyVoice();  m_pSubmixSE = nullptr; }

	// Master
	if (m_pMasteringVoice) { m_pMasteringVoice->DestroyVoice(); m_pMasteringVoice = nullptr; }

	// Engine
	if (m_pXAudio2) { m_pXAudio2->Release(); m_pXAudio2 = nullptr; }

	//【第17週-M2-1】CoUninitialize() は呼ばない（COMの終了は MainApplication::UninitApp() の1か所だけ）
}

//=============================================================================
// Update（毎フレーム）
//=============================================================================
void cls_Sound::Update(float dt)
{
	if (dt < 0.0f) dt = 0.0f;

	// フェード更新
	UpdateFade(m_bgmVol, dt);
	UpdateFade(m_seVol, dt);
	UpdateFade(m_masterVol, dt);

	// 反映
	if (m_pSubmixBGM) m_pSubmixBGM->SetVolume(Clamp01(m_bgmVol.current));
	if (m_pSubmixSE)  m_pSubmixSE->SetVolume(Clamp01(m_seVol.current));
	if (m_pMasteringVoice) m_pMasteringVoice->SetVolume(Clamp01(m_masterVol.current));

	// BGM切替フェード（フェードアウト→切替→フェードイン）
	if (m_bgmSwitchActive)
	{
		// フェードアウト中：BGM音量が0付近になったら切替
		if (m_bgmVol.current <= 0.001f)
		{
			StopBgmNow(true);
			StartBgmNow(m_bgmNext);

			// フェードイン設定
			FadeBgmTo(1.0f, m_bgmFadeInSec);

			m_bgmSwitchActive = false;
			m_bgmNext = SOUND_LABEL_MAX;
		}
	}
}

//=============================================================================
// Play（互換API）
//=============================================================================
void cls_Sound::Play(SOUND_LABEL label)
{
	if (IsBgmLabel(label))
	{
		PlayBgm(label);
		return;
	}

	// SE：同時再生（ラウンドロビンでvoiceを選ぶ）
	const int idx = (int)label;
	int& rr = m_seRRIndex[idx];
	rr = (rr + 1) % SE_POLYPHONY;

	IXAudio2SourceVoice* v = m_seVoices[idx][rr];
	if (!v) return;

	v->Stop(0);
	v->FlushSourceBuffers();

	HRESULT hr = v->SubmitSourceBuffer(&m_buffer[idx]);
	if (FAILED(hr)) return;

	v->Start(0);
}

//=============================================================================
// Stop（互換API）
//=============================================================================
void cls_Sound::Stop(SOUND_LABEL label)
{
	if (IsBgmLabel(label))
	{
		PauseBgm();
		return;
	}

	// SE：そのラベルの全Voiceを止める
	const int idx = (int)label;
	for (int k = 0; k < SE_POLYPHONY; ++k)
	{
		IXAudio2SourceVoice* v = m_seVoices[idx][k];
		if (!v) continue;
		v->Stop(0);
	}
}

//=============================================================================
// Resume（互換API）
//=============================================================================
void cls_Sound::Resume(SOUND_LABEL label)
{
	if (IsBgmLabel(label))
	{
		ResumeBgm();
		return;
	}

	// SE：resumeは基本使わない想定だが、全Voiceを再開するならこう
	const int idx = (int)label;
	for (int k = 0; k < SE_POLYPHONY; ++k)
	{
		IXAudio2SourceVoice* v = m_seVoices[idx][k];
		if (!v) continue;
		v->Start(0);
	}
}

//=============================================================================
// IsPlaying（3）
//=============================================================================
bool cls_Sound::IsPlaying(SOUND_LABEL label) const
{
	if (IsBgmLabel(label))
	{
		if (!m_pBgmVoice) return false;

		XAUDIO2_VOICE_STATE st{};
		m_pBgmVoice->GetState(&st);
		return st.BuffersQueued > 0;
	}

	const int idx = (int)label;
	for (int k = 0; k < SE_POLYPHONY; ++k)
	{
		IXAudio2SourceVoice* v = m_seVoices[idx][k];
		if (!v) continue;

		XAUDIO2_VOICE_STATE st{};
		v->GetState(&st);
		if (st.BuffersQueued > 0) return true;
	}
	return false;
}

//=============================================================================
// BGM専用（4）
//=============================================================================
void cls_Sound::PlayBgm(SOUND_LABEL label)
{
	if (!IsBgmLabel(label)) return;
	if (!m_pBgmVoice) return;

	// もしBGM間でフォーマットが違う場合、ここで作り直す必要がある。
	// 今回は「同形式」想定で最小構成。
	StartBgmNow(label);
	FadeBgmTo(1.0f, 0.0f); // 念のためターゲットを1に
}

void cls_Sound::PlayBgmFade(SOUND_LABEL label, float fadeOutSec, float fadeInSec)
{
	if (!IsBgmLabel(label)) return;
	if (!m_pBgmVoice) return;

	fadeOutSec = (fadeOutSec < 0.0f) ? 0.0f : fadeOutSec;
	fadeInSec = (fadeInSec < 0.0f) ? 0.0f : fadeInSec;

	// すでに同じBGMなら、フェードインだけ
	if (m_currentBgm == label)
	{
		FadeBgmTo(1.0f, fadeInSec);
		return;
	}

	// 切替予約してフェードアウト開始
	m_bgmSwitchActive = true;
	m_bgmNext = label;
	m_bgmFadeOutSec = fadeOutSec;
	m_bgmFadeInSec = fadeInSec;

	FadeBgmTo(0.0f, fadeOutSec);
}

void cls_Sound::PauseBgm()
{
	StopBgmNow(false); // 続きから
}

void cls_Sound::StopBgm()
{
	StopBgmNow(true);  // 頭に戻す
	m_currentBgm = SOUND_LABEL_MAX;
}

void cls_Sound::ResumeBgm()
{
	if (!m_pBgmVoice) return;
	m_pBgmVoice->Start(0);
}

//=============================================================================
// フェード/音量（1,5）
//=============================================================================
void cls_Sound::SetBgmVolume(float vol)
{
	vol = Clamp01(vol);
	m_bgmVol.current = m_bgmVol.target = vol;
	m_bgmVol.speedPerSec = 0.0f;
	if (m_pSubmixBGM) m_pSubmixBGM->SetVolume(vol);
}

void cls_Sound::FadeBgmTo(float targetVol, float sec)
{
	targetVol = Clamp01(targetVol);
	if (sec <= 0.0f)
	{
		SetBgmVolume(targetVol);
		return;
	}
	m_bgmVol.target = targetVol;
	m_bgmVol.speedPerSec = (targetVol >= m_bgmVol.current)
		? ((targetVol - m_bgmVol.current) / sec)
		: ((m_bgmVol.current - targetVol) / sec);
}

void cls_Sound::SetSeVolume(float vol)
{
	vol = Clamp01(vol);
	m_seVol.current = m_seVol.target = vol;
	m_seVol.speedPerSec = 0.0f;
	if (m_pSubmixSE) m_pSubmixSE->SetVolume(vol);
}

void cls_Sound::FadeSeTo(float targetVol, float sec)
{
	targetVol = Clamp01(targetVol);
	if (sec <= 0.0f)
	{
		SetSeVolume(targetVol);
		return;
	}
	m_seVol.target = targetVol;
	m_seVol.speedPerSec = (targetVol >= m_seVol.current)
		? ((targetVol - m_seVol.current) / sec)
		: ((m_seVol.current - targetVol) / sec);
}

void cls_Sound::SetMasterVolume(float vol)
{
	vol = Clamp01(vol);
	m_masterVol.current = m_masterVol.target = vol;
	m_masterVol.speedPerSec = 0.0f;
	if (m_pMasteringVoice) m_pMasteringVoice->SetVolume(vol);
}

void cls_Sound::FadeMasterTo(float targetVol, float sec)
{
	targetVol = Clamp01(targetVol);
	if (sec <= 0.0f)
	{
		SetMasterVolume(targetVol);
		return;
	}
	m_masterVol.target = targetVol;
	m_masterVol.speedPerSec = (targetVol >= m_masterVol.current)
		? ((targetVol - m_masterVol.current) / sec)
		: ((m_masterVol.current - targetVol) / sec);
}

//=============================================================================
// WAV Utility（FindChunk/ReadChunkData）
//  - 元コードの bytesRead が更新されない問題を修正
//=============================================================================
HRESULT cls_Sound::FindChunk(HANDLE hFile, DWORD fourcc, DWORD& dwChunkSize, DWORD& dwChunkDataPosition)
{
	if (INVALID_SET_FILE_POINTER == SetFilePointer(hFile, 0, NULL, FILE_BEGIN))
		return HRESULT_FROM_WIN32(GetLastError());

	DWORD dwChunkType = 0;
	DWORD dwChunkDataSize = 0;
	DWORD dwRIFFDataSize = 0;
	DWORD dwFileType = 0;

	DWORD bytesReadTotal = 0;
	DWORD dwOffset = 0;

	while (true)
	{
		DWORD dwRead = 0;

		if (0 == ReadFile(hFile, &dwChunkType, sizeof(DWORD), &dwRead, NULL))
			return HRESULT_FROM_WIN32(GetLastError());
		if (dwRead != sizeof(DWORD)) return S_FALSE;
		bytesReadTotal += dwRead;

		if (0 == ReadFile(hFile, &dwChunkDataSize, sizeof(DWORD), &dwRead, NULL))
			return HRESULT_FROM_WIN32(GetLastError());
		if (dwRead != sizeof(DWORD)) return S_FALSE;
		bytesReadTotal += dwRead;

		switch (dwChunkType)
		{
		case fourccRIFF:
		{
			dwRIFFDataSize = dwChunkDataSize;
			dwChunkDataSize = 4; // 'WAVE'
			if (0 == ReadFile(hFile, &dwFileType, sizeof(DWORD), &dwRead, NULL))
				return HRESULT_FROM_WIN32(GetLastError());
			if (dwRead != sizeof(DWORD)) return S_FALSE;
			bytesReadTotal += dwRead;
			break;
		}
		default:
			if (INVALID_SET_FILE_POINTER == SetFilePointer(hFile, dwChunkDataSize, NULL, FILE_CURRENT))
				return HRESULT_FROM_WIN32(GetLastError());
			bytesReadTotal += dwChunkDataSize;
			break;
		}

		dwOffset += sizeof(DWORD) * 2;

		if (dwChunkType == fourcc)
		{
			dwChunkSize = dwChunkDataSize;
			dwChunkDataPosition = dwOffset;
			return S_OK;
		}

		dwOffset += dwChunkDataSize;

		// 異常ファイル対策：RIFF領域を超えたら終了
		if (dwRIFFDataSize != 0 && bytesReadTotal >= (dwRIFFDataSize + 8))
			return S_FALSE;
	}
}

HRESULT cls_Sound::ReadChunkData(HANDLE hFile, void* buffer, DWORD buffersize, DWORD bufferoffset)
{
	if (INVALID_SET_FILE_POINTER == SetFilePointer(hFile, bufferoffset, NULL, FILE_BEGIN))
		return HRESULT_FROM_WIN32(GetLastError());

	DWORD dwRead = 0;
	if (0 == ReadFile(hFile, buffer, buffersize, &dwRead, NULL))
		return HRESULT_FROM_WIN32(GetLastError());

	return S_OK;
}