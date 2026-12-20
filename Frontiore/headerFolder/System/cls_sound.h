#pragma once

#include <Windows.h>
#include <xaudio2.h>

#include <array>
#include <cstdint>

#include "NonCopyable.h"

// サウンドファイル
typedef enum
{
	SOUND_LABEL_BGM000,         // サンプルBGM
	SOUND_LABEL_BGM001,         // サンプルBGM
	SOUND_LABEL_SE000,          // サンプルSE
	SOUND_LABEL_SE001,          // サンプルSE
	SOUND_LABEL_SE002,          // サンプルSE

	SOUND_LABEL_MAX,
} SOUND_LABEL;

class cls_Sound : public  NonCopyable {
private:
	//=========================
	// 設定
	//=========================
	static constexpr int SE_POLYPHONY = 8; // 同一SEの同時発音数（連打対策）

	//=========================
	// パラメータ
	//=========================
	struct PARAM
	{
		LPCSTR filename;    // 音声ファイルまでのパス
		bool bLoop;         // BGMはtrue、SEはfalse
	};

	PARAM m_param[SOUND_LABEL_MAX] =
	{
		{"asset/sound/bgm/Kawara.wav", true},                 // BGM（ループ）
		{"asset/sound/bgm/Kawara2.wav", true},               // BGM（ループ）
		{"asset/sound/se/CursorMove_1.wav", false},           // SE
		{"asset/sound/se/PushDecision_46.wav", false},        // SE
		{"asset/sound/se/PushDecision_53.wav", false},        // SE
	};

	//=========================
	// XAudio2
	//=========================
	IXAudio2* m_pXAudio2 = nullptr;
	IXAudio2MasteringVoice* m_pMasteringVoice = nullptr;

	// BGM/SE の音量分離
	IXAudio2SubmixVoice* m_pSubmixBGM = nullptr;
	IXAudio2SubmixVoice* m_pSubmixSE = nullptr;

	// BGMは「専用Voice 1本」で運用（切替が安定）
	IXAudio2SourceVoice* m_pBgmVoice = nullptr;
	SOUND_LABEL m_currentBgm = SOUND_LABEL_MAX;

	// SEは「同一ラベルごとに複数Voice（プール）」で同時再生
	std::array<std::array<IXAudio2SourceVoice*, SE_POLYPHONY>, SOUND_LABEL_MAX> m_seVoices{};
	std::array<int, SOUND_LABEL_MAX> m_seRRIndex{}; // ラウンドロビン用

	//=========================
	// WAVデータ
	//=========================
	WAVEFORMATEXTENSIBLE m_wfx[SOUND_LABEL_MAX]{};
	XAUDIO2_BUFFER       m_buffer[SOUND_LABEL_MAX]{};
	BYTE* m_DataBuffer[SOUND_LABEL_MAX]{};

	//=========================
	// フェード制御
	//=========================
	struct FadeValue
	{
		float current = 1.0f;
		float target = 1.0f;
		float speedPerSec = 0.0f; // 0なら即時
	};

	FadeValue m_bgmVol;
	FadeValue m_seVol;
	FadeValue m_masterVol;

	// BGM切替フェード用
	bool        m_bgmSwitchActive = false;
	SOUND_LABEL m_bgmNext = SOUND_LABEL_MAX;
	float       m_bgmFadeOutSec = 0.0f;
	float       m_bgmFadeInSec = 0.0f;

	//=========================
	// WAVユーティリティ
	//=========================
	HRESULT FindChunk(HANDLE, DWORD, DWORD&, DWORD&);
	HRESULT ReadChunkData(HANDLE, void*, DWORD, DWORD);

private:
	bool IsBgmLabel(SOUND_LABEL label) const
	{
		return (label == SOUND_LABEL_BGM000 || label == SOUND_LABEL_BGM001);
	}
	bool IsSeLabel(SOUND_LABEL label) const
	{
		return !IsBgmLabel(label);
	}

	// Voice生成（出力先Submix指定）
	HRESULT CreateVoiceToSubmix(IXAudio2SourceVoice** outVoice, const WAVEFORMATEX* wfx, IXAudio2Voice* dest);

	//【第17週-M2-1】初期化がどの段階まで進んだかの記録（失敗した時のログに使う）
	//★const char* で持つ★（指す先は文字列リテラルと m_param の表だけで、どちらもプログラムの最後まで消えない）
	struct SoundInitProgress
	{
		const char* stage = "開始前"; //今の段階の名前
		const char* fileName = "なし"; //今読んでいるWAVのファイル名（WAVの段階以外は「なし」）
	};

	//【第17週-M2-1】初期化の本体（中身は旧 Init()。段階に入るたびに progress を書き換える）
	HRESULT InitCore(SoundInitProgress& progress);

	// フェード更新
	static float Clamp01(float v)
	{
		if (v < 0.0f) return 0.0f;
		if (v > 1.0f) return 1.0f;
		return v;
	}
	static void UpdateFade(FadeValue& fv, float dt);

	// BGM再生（内部）
	void StartBgmNow(SOUND_LABEL label);
	void StopBgmNow(bool resetToHead);

public:
	//=========================
	// ライフサイクル
	//=========================
	HRESULT Init(void);
	void Uninit(void);

	// 毎フレーム呼ぶ（dt秒）
	void Update(float dt);

	//=========================
	// 既存互換API（Play/Stop/Resume）
	//=========================
	void Play(SOUND_LABEL label);   // SEは同時再生、BGMは専用で再生
	void Stop(SOUND_LABEL label);   // 停止（BGM/SE）
	void Resume(SOUND_LABEL label); // 一時停止から再開（BGM/SE）

	//=========================
	// 3) 再生中チェック
	//=========================
	bool IsPlaying(SOUND_LABEL label) const;

	//=========================
	// 4) BGM切替専用関数
	//=========================
	void PlayBgm(SOUND_LABEL label);                                  // 即時切替（フェードなし）
	void PlayBgmFade(SOUND_LABEL label, float fadeOutSec, float fadeInSec); // フェード切替
	void PauseBgm();                                                  // 続きから再開できる停止
	void StopBgm();                                                   // 完全停止（頭に戻す）
	void ResumeBgm();                                                 // BGM再開

	//=========================
	// 1) フェード（BGM/SE/MASTER）
	//=========================
	void SetBgmVolume(float vol);                 // 即時
	void FadeBgmTo(float targetVol, float sec);   // フェード
	void SetSeVolume(float vol);                  // 即時
	void FadeSeTo(float targetVol, float sec);    // フェード
	void SetMasterVolume(float vol);              // 即時（5に該当）
	void FadeMasterTo(float targetVol, float sec);// フェード
};