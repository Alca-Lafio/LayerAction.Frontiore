#include "../../../headerFolder/mainHeader/Effect/EffectCommand.h"
#include "../../../headerFolder/mainHeader/Effect/TemporaryMarkDrawer.h" //印を描くために必要
#include "../../../headerFolder/System/ConsoleLogger.h"                   //不正値のログに使う
#include <cmath>   //【第16週-M3】std::sin・std::cos（全方向の揺れの向き）を使うために必要
#include <cstdint> //【第16週-M3】uint32_t（ハッシュ関数）を使うために必要
#include <numbers> //【第16週-M3】std::numbers::pi_v（円周率）を使うために必要

namespace {
	//【第16週-M3】横・縦の揺れの、1区間の強さの下限（幅に対する割合。数値は例）
	//★0付近にしない★（当たった瞬間の区間にほとんど揺れない演出が「毎回」できてしまうため）
	constexpr float SHAKE_MIN_STRENGTH_RATE = 0.6f;

	//【第16週-M3】整数を入れると、ぐちゃぐちゃに混ぜた整数を返す（ハッシュ関数。乱数生成器の代わり）
	//同じ値を入れれば必ず同じ値が返るので、同じ演出なら毎回同じ揺れになる
	//中身は、ビットをずらして混ぜる→大きな奇数を掛ける、を繰り返す一般的な混ぜ方（数値は決まった定数）
	uint32_t HashFrameIndex(uint32_t value) {
		value ^= value >> 16;  //上位のビットを下位へ混ぜる
		value *= 0x7feb352dU;  //掛け算でビット全体に広げる
		value ^= value >> 15;  //もう一度混ぜる
		value *= 0x846ca68bU;  //もう一度広げる
		value ^= value >> 16;  //最後に混ぜる
		return value;
	}

	//【第16週-M3】ハッシュの値を 0以上1未満 の小数に直す
	//上位24ビットだけを使い、2の24乗（16777216）で割る（float は24ビットまでなら整数を誤差なく持てるため、1.0ちょうどにならない）
	float HashToUnit(uint32_t hash) {
		return static_cast<float>(hash >> 8) / 16777216.0f;
	}
}

//========================================
// 印を出すコマンド
//========================================
ShowMarkCommand::ShowMarkCommand(const EffectCommandSpec& spec)
	: m_color(spec.color)
	, m_sizeCells(spec.sizeCells)
	, m_durationFrames((spec.durationFrames > 0) ? spec.durationFrames : 1) //長さは1以上（0以下は1として扱う）
{
}

void ShowMarkCommand::Start(const EffectContext& context) {
	//起点位置に出す。経過は0から
	m_pos = context.originPos;
	m_elapsedFrames = 0;
}

void ShowMarkCommand::Update(void) {
	//経過を1進める（長さに達したら終わり）
	m_elapsedFrames++;
}

bool ShowMarkCommand::IsFinished(void) const {
	return m_elapsedFrames >= m_durationFrames;
}

void ShowMarkCommand::DrawWorld(TemporaryMarkDrawer& markDrawer) const {
	//終わりに向かって薄くする（経過0で元の不透明度、長さに近づくほど透明に）
	const float remainRate = 1.0f - static_cast<float>(m_elapsedFrames) / static_cast<float>(m_durationFrames);
	Vector4_ColorCode color = m_color;
	color.alpha = static_cast<uint8_t>(static_cast<float>(m_color.alpha) * remainRate);

	markDrawer.Draw(m_pos, color, m_sizeCells);
}

//========================================
//【第16週-M3】画面を揺らすコマンド
//========================================
CameraShakeCommand::CameraShakeCommand(const EffectCommandSpec& spec)
	: m_amplitudeCells(!(spec.shakeAmplitudeCells >= 0.0f) ? 0.0f : spec.shakeAmplitudeCells) //幅は0以上（負・nan は0。nan はどんな比較も偽になるので「!(値 >= 0)」の形で捕まえる）
	, m_pattern(spec.shakePattern)
	, m_intervalFrames((spec.shakeIntervalFrames > 0) ? spec.shakeIntervalFrames : 1) //間隔は1以上（0以下は1として扱う。0で割らないように）
	, m_durationFrames((spec.durationFrames > 0) ? spec.durationFrames : 1)           //長さは1以上（ShowMarkCommand と同じ）
{
}

void CameraShakeCommand::Start(const EffectContext& /*context*/) {
	//文脈（位置・向き）は使わない（画面全体を揺らすので、どこで起きたかに関係しない）
	//経過を0にし、区間0（当たった瞬間）の向きを決める
	m_elapsedFrames = 0;
	UpdateDirectionForInterval(0);
}

void CameraShakeCommand::Update(void) {
	//経過を1進める
	m_elapsedFrames++;

	//まだ終わっていない かつ 新しい区間に入った（経過が間隔で割り切れた）なら、向きを入れ替える
	if (!IsFinished() && (m_elapsedFrames % m_intervalFrames) == 0) {
		UpdateDirectionForInterval(m_elapsedFrames / m_intervalFrames);
	}
}

bool CameraShakeCommand::IsFinished(void) const {
	return m_elapsedFrames >= m_durationFrames;
}

void CameraShakeCommand::DrawWorld(TemporaryMarkDrawer& /*markDrawer*/) const {
	//何も描かない（揺れは GetCameraShakeOffsetCells() でカメラへ渡すだけ）
}

Vector2 CameraShakeCommand::GetCameraShakeOffsetCells(void) const {
	//終わりに向かって幅を0へ小さくする（終わった瞬間に画面が跳ねて戻らないように。印が薄くなっていくのと同じ考え方）
	const float remainRate = 1.0f - static_cast<float>(m_elapsedFrames) / static_cast<float>(m_durationFrames);
	const float scale = m_amplitudeCells * remainRate;

	//今の区間の向き×強さ に、幅×残りの割合 を掛ける（Vector2 には小数との掛け算が無いので、X・Y別々に掛ける）
	return MakeFloat2(m_currentDirection.x * scale, m_currentDirection.y * scale);
}

void CameraShakeCommand::UpdateDirectionForInterval(int intervalIndex) {
	//区間の番号から、0以上1未満の疑似乱数を作る（同じ番号なら必ず同じ値）
	const float r = HashToUnit(HashFrameIndex(static_cast<uint32_t>(intervalIndex)));

	//C++20の補足：std::numbers::pi_v<float> は <numbers> にある円周率の定数（float 版）
	constexpr float PI = std::numbers::pi_v<float>;

	//横・縦の、この区間の向き（偶数の区間は＋、奇数の区間は−。前の区間と必ず逆になるので、前の向きを覚えなくてよい）と強さ
	const float sign = ((intervalIndex % 2) == 0) ? 1.0f : -1.0f;
	const float strength = SHAKE_MIN_STRENGTH_RATE + (1.0f - SHAKE_MIN_STRENGTH_RATE) * r;

	//揺れ方を足す時は、ここに case を1つ足す（EffectTypes.h の CameraShakePattern にも1つ足す）
	switch (m_pattern) {
	case CameraShakePattern::Horizontal:
		//横だけ
		m_currentDirection = MakeFloat2(sign * strength, 0.0f);
		return;

	case CameraShakePattern::Vertical:
		//縦だけ
		m_currentDirection = MakeFloat2(0.0f, sign * strength);
		return;

	case CameraShakePattern::Omni:
		break; //全方向は switch の後ろで扱う（知らない種類と共通）

	default: {
		//知らない揺れ方は全方向として扱う（ログは1回だけ）
		static bool hasLoggedUnknownPattern = false;
		if (!hasLoggedUnknownPattern) {
			ConsoleLogger::LogF("[Effect] 知らない揺れ方です（番号={}）。全方向として扱います", static_cast<int>(m_pattern));
			hasLoggedUnknownPattern = true;
		}
		break;
	}
	}

	//全方向：区間0は好きな向き、それ以降は前の向きから90°〜270°回した所（だいたい反対側）
	//角度は大きくなり続けてよい（sin・cos は何周しても同じ値。揺れは数十フレームなので桁あふれもしない）
	if (intervalIndex == 0) {
		m_angleRadians = r * 2.0f * PI;
	}
	else {
		m_angleRadians += PI * 0.5f + r * PI;
	}
	m_currentDirection = MakeFloat2(std::cos(m_angleRadians), std::sin(m_angleRadians)); //全方向は強さ1
}

//========================================
// 表の指定から本物のコマンドを作る
//========================================
std::unique_ptr<EffectCommand> CreateEffectCommand(const EffectCommandSpec& spec) {
	//種類を見て、本物のコマンドを作る（種類を足した時は、ここに1つ case を足す）
	//C++の補足：std::make_unique<型>(引数) は「new して unique_ptr に入れる」のを1行で安全に書く書き方
	switch (spec.type) {
	case EffectCommandType::ShowMark:
		return std::make_unique<ShowMarkCommand>(spec);
	case EffectCommandType::CameraShake: //【第16週-M3】画面を揺らす
		return std::make_unique<CameraShakeCommand>(spec);
	}

	//ここには来ない想定（種類を足して case を書き忘れた時）
	ConsoleLogger::LogF("[Effect] 作れないコマンドの種類です（番号={}）", static_cast<int>(spec.type));
	return nullptr;
}
