#pragma once
#include <Windows.h>
#include <xaudio2.h>
#include <string>
#include <vector>
#include <map>
#include "NonCopyable.h"

//【会話の音】名前で WAV を読んで鳴らす音の入れ物（会話の演出 PlayBgm・PlaySe が使う）
//・置き場所：BGM＝asset/sound/bgm/<ファイル名>、効果音＝asset/sound/se/<ファイル名>（PCM の WAV）
//・BGM は1本だけ流れ、替える時は前の曲を下げながら次の曲を上げる（クロスフェード）。同じ曲を頼まれたら何もしない（続きのまま）
//・効果音は重ねて鳴らせる（鳴り終わった物は Update() で片付ける）
//・一度読んだ WAV は覚えておく（同じ効果音を何度鳴らしても読み直さない）
//★今ある cls_Sound（固定の5つのラベル）とは別に、XAudio2 を自分で持つ★
//（cls_Sound は WAV が1つでも欠けると初期化に失敗して音全体が止まる作りなので、それに頼らない。コアの cls_Sound には触らない）
//・例外を投げない：XAudio2 が作れない・ファイルが無い時はログを出して鳴らさないだけ
class SoundBank : public NonCopyable
{
public:
	//ただ1つの入れ物（初めて使う時に作る）
	static SoundBank& Get();

	//BGM を流す（fadeSeconds 秒で前の曲と入れ替える。0 ならすぐ）。file が空・"-"・"stop" なら止める
	void PlayBgm(const std::string& file, float fadeSeconds);

	//BGM を止める（fadeSeconds 秒で下げてから止める。0 ならすぐ）
	void StopBgm(float fadeSeconds);

	//効果音を鳴らす
	void PlaySe(const std::string& file);

	//毎フレーム（固定ステップ）呼ぶ：フェードを進め、鳴り終わった効果音を片付ける
	void Update(float dt);

	//全部止めて手放す（ゲームを終える時。COM の終了より前に呼ぶ。何度呼んでもよい）
	void Release();

	//今流れている BGM のファイル名（空＝無し）
	const std::string& GetCurrentBgm() const { return m_bgm[0].file; }

	//----- 【サウンドの仕組み】-----
	//音量の種類（全体＝マスター・BGM・効果音＝サブミックス）
	enum class VolumeKind { Master, Bgm, Se, Count };
	//音量を決める（0〜1）。XAudio2 がまだ無くても覚えておき、作った時に当てる
	void SetVolume(VolumeKind kind, float volume);
	float GetVolume(VolumeKind kind) const { return m_volumes[static_cast<int>(kind)]; }

	//先に読んでおく（BGM の初めの1回の待ちを減らす。読めなければログを出すだけ）
	void Preload(const std::string& file, bool isBgm);

	//【ツールの共通の土台】Debug の窓「開発用の調整」の「音」タブの中身（音量・試しに鳴らす）
	//窓は開かない（窓とタブは ToolUi::DrawTabWindow が作る）。Debug ビルドだけ中身がある
	void DrawDebugTab();

private:
	SoundBank() = default;

	//読んだ WAV 1つ
	struct Clip
	{
		WAVEFORMATEXTENSIBLE format{};
		std::vector<BYTE> data;
		bool ok = false;
	};

	//BGM の声1本（今の曲＝[0]、下げている途中の前の曲＝[1]）
	struct BgmVoice
	{
		IXAudio2SourceVoice* voice = nullptr;
		std::string file;
		float volume = 0.0f;  //今の音量（0〜1）
		float target = 0.0f;  //目標の音量
		float speed = 0.0f;   //1秒に動く量（0＝すぐ）
	};

	bool EnsureInit();                                     //XAudio2 を作る（1回だけ試す）
	const Clip* LoadClip(const std::string& path);         //WAV を読む（覚えておく。読めなければ nullptr）
	static bool ParseWav(const std::vector<BYTE>& bytes, Clip& out);
	static bool DecodeWithMediaFoundation(const std::string& path, Clip& out); //【サウンドの仕組み】mp3 などを 16bit PCM に変換する
	bool CreateVoice(IXAudio2SourceVoice** outVoice, const Clip& clip, bool isBgm); //【サウンドの仕組み】BGM・効果音のサブミックスへ送る声を作る
	void ApplyVolumes();                                                            //【サウンドの仕組み】覚えている音量を声に当てる
	void DestroyBgm(BgmVoice& b);

	IXAudio2* m_xaudio = nullptr;
	IXAudio2MasteringVoice* m_master = nullptr;
	bool m_initTried = false;
	IXAudio2SubmixVoice* m_bgmSubmix = nullptr; //【サウンドの仕組み】BGM の音量をまとめて変える所
	IXAudio2SubmixVoice* m_seSubmix = nullptr;  //【サウンドの仕組み】効果音の音量をまとめて変える所
	bool m_mfStarted = false;                   //【サウンドの仕組み】Media Foundation を始めたか
	float m_volumes[static_cast<int>(VolumeKind::Count)] = { 1.0f, 1.0f, 1.0f }; //全体・BGM・効果音
	char m_debugFile[128] = "";                 //Debug の窓：試しに鳴らすファイル名

	BgmVoice m_bgm[2];
	std::vector<IXAudio2SourceVoice*> m_seVoices;          //鳴っている効果音
	std::map<std::string, Clip> m_clips;                   //読んだ WAV（パス → 中身）

	static constexpr std::size_t kMaxSeVoices = 16;        //同時に鳴らせる効果音の数（超えたら一番古い物を止める）
};
