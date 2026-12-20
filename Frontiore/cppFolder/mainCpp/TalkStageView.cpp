#include "../../headerFolder/mainHeader/TalkStageView.h"
#include "../../headerFolder/mainHeader/RootGameData.h"             //RootGameData::charaData（立ち絵に使うドット絵）
#include "../../headerFolder/mainHeader/TuningParamRegistration.h"  //GetCharaKeyName()（キャラ番号 → "CAESIUS" 等の名前）
#include "../../headerFolder/System/Renderer.h"                     //2D の正射影・深度なし
#include "../../headerFolder/System/ConsoleLogger.h"                //ログはコンソールへ
#include <algorithm>                                                  //std::remove・std::find（並びから外す・探す）
#include <cmath>                                                      //【出入りの動き】std::exp・std::sin・std::round

//--------------------------------------------------------------------------------------
// 会話を始める
//--------------------------------------------------------------------------------------
void TalkStageView::Begin()
{
	//前の会話が残っていれば片付ける
	End();

	//立ち絵は空・誰も話していない
	ClearAll();

	//【第21週-M6】重ねる見せ方は、背景の指定が出てくるまで背景を描かない
	m_overlayShowBackground = false;

	//背景は既定から始める
	SetBackground(kDefaultBackground);

	//【St7】暗転の板を用意する（読めなければ暗転なしで続ける）
	if (FAILED(m_fadePanel.Init("asset/image/ui/panel.png"))) {
		ConsoleLogger::Log("[TalkStage] fade panel load failed: asset/image/ui/panel.png (fade is disabled)");
	}
	else {
		m_fadePanel.SetPos(MakeFloat3(0.0f, 0.0f, 0.0f));
		m_fadePanel.SetSize(MakeFloat3(SCREEN_WIDTH, SCREEN_HEIGHT, 0.0f));
		m_fadePanelLoaded = true;
	}

	m_begun = true;
}

//--------------------------------------------------------------------------------------
//【会話の文字送り】会話を始める時に、全ノードに出てくる骨の立ち絵を先に読む
//--------------------------------------------------------------------------------------
void TalkStageView::Preload(const std::vector<NovelNode>& nodes)
{
#ifdef _DEBUG
	//かかった時間を測るため、始めた時刻を取っておく
	const auto t0 = std::chrono::steady_clock::now();
#endif

	//もう調べた子（同じ子は1回だけ調べる）と、骨の立ち絵の人数（読み済みの子も数える）
	std::set<int> visited;
	int boneCount = 0;

	//名前1つを調べて、骨の立ち絵なら読む（読み方は GetBonePortrait() をそのまま使う）
	//C++20の補足：[&] は外の変数を参照で取り込む。メンバ関数の中なので this も一緒に取り込まれる（[=] での暗黙の this は C++20 で非推奨）
	const auto tryLoad = [&](const std::string& name) {
		//空・"-"（立ち絵を出さない）は何もしない
		if (name.empty() || name == "-") return;

		//キャラ名でない話し手（ナレーションなど）は何もしない
		Character::CharactersID chara{};
		if (!FindChara(name, chara)) return;

		//もう調べた子は何もしない（insert の .second が false＝もう入っていた）
		if (!visited.insert(static_cast<int>(chara)).second) return;

		//読む（骨組みが無い子は nullptr を覚えて、以後はドット絵＝今まで通り）
		if (GetBonePortrait(chara) != nullptr) ++boneCount;
	};

	//全ノードを回す（名前の決め方は Apply() とそろえる）
	for (const NovelNode& node : nodes) {
		//left・right の並びは、ノードの種類に関係なく読む（Apply() も種類を見る前に並びを決めている）
		for (const std::string& name : node.leftUtf8)  tryLoad(name);
		for (const std::string& name : node.rightUtf8) tryLoad(name);

		//話し手は台詞のノードだけ：portrait の指定 → 無ければ speaker
		if (node.type == NovelNodeType::Dialogue) {
			tryLoad(node.portraitUtf8.empty() ? node.speakerUtf8 : node.portraitUtf8);
		}
	}

#ifdef _DEBUG
	//人数とかかった時間（ミリ秒）を出す
	const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
	ConsoleLogger::LogF("[TalkStage] 先読み 骨の立ち絵 {}人 ({}ms)", boneCount, ms);
#else
	(void)boneCount; //Release では使わないので、「使っていない変数」の警告を出さないようにする
#endif
}

//--------------------------------------------------------------------------------------
// ノードが変わった時
//--------------------------------------------------------------------------------------
void TalkStageView::Apply(const NovelNode& node)
{
	//【第21週-M6】重ねる見せ方：背景の指定が出てきたら、そこからは背景を描く
	if (!node.backgroundUtf8.empty()) {
		m_overlayShowBackground = true;
	}

	//① 背景の指定があれば差し替える。別の画像に変わったら、場面転換として全員いったん下がる
	if (!node.backgroundUtf8.empty() && SetBackground(node.backgroundUtf8)) {
		ClearAll();
	}

	//② 並びの指定があれば、その側を決め直す
	if (!node.leftUtf8.empty())  SetSideFromNames(kLeft, node.leftUtf8);
	if (!node.rightUtf8.empty()) SetSideFromNames(kRight, node.rightUtf8);

	//選択肢のノードは、話し手をそのままにする（直前に話していた子が明るいまま）
	if (node.type != NovelNodeType::Dialogue) return;

	//誰が話すか：portrait の指定 → 無ければ speaker の名前。"-" は「立ち絵を出さない」（ナレーション・画面外の声など）
	const std::string& who = node.portraitUtf8.empty() ? node.speakerUtf8 : node.portraitUtf8;
	Character::CharactersID chara{};
	if (who == "-" || !FindChara(who, chara)) {
		//キャラでない話し手：誰も明るくしない。並びはそのまま
		m_hasActive = false;
		return;
	}

	//【St7 骨の立ち絵】表情の指定があれば、話し手の会話の動きを替える（"expression": "Surprised" → Talk_Surprised）
	if (!node.expressionUtf8.empty()) SetTalkMotion(chara, node.expressionUtf8);

	//③ もう立っていれば、その子を明るくするだけ
	int side = -1;
	std::size_t index = 0;
	if (FindOnStage(chara, side, index)) {
		m_hasActive = true;
		m_active = chara;
		m_lastSpeakerSide = side;
		return;
	}

	//④ 立っていなければ、さっき話した子の反対側に1人で入る（その側にいた子とは入れ替わる）
	//　まだ誰も話していなければ、空いている側（両方空いていれば左）
	if (m_lastSpeakerSide == kLeft) side = kRight;
	else if (m_lastSpeakerSide == kRight) side = kLeft;
	else side = (m_sides[kLeft].empty() || !m_sides[kRight].empty()) ? kLeft : kRight;

	m_sides[side].clear();
	m_sides[side].push_back(chara);
	m_touched.insert(chara);
	m_hasActive = true;
	m_active = chara;
	m_lastSpeakerSide = side;
}

//--------------------------------------------------------------------------------------
// 描く
//--------------------------------------------------------------------------------------
void TalkStageView::Draw(float fadeAlpha)
{
	//会話中でなければ描かない
	if (!m_begun) return;

	//2D の正射影・深度なし（他のシーンと同じ作法。毎フレーム明示する）
	Renderer::SetProjectionMode(Projection_Ortho2D);
	Renderer::SetDepthMode(DepthMode_None);

	//背景
	//【第21週-M6】重ねる見せ方では、背景の指定が出てくるまで背景を描かず、下のステージを暗くするだけにする
	if (m_overlayMode && !m_overlayShowBackground) {
		if (m_fadePanelLoaded) {
			m_fadePanel.SetColor(Vector4{ 0.0f, 0.0f, 0.0f, kOverlayDimAlpha });
			m_fadePanel.Draw();
		}
	}
	else if (m_backgroundLoaded) {
		m_background.Draw();
	}

	//【出入りの動き】前に描いてからの時間（会話は止まらないので時計の時間。長く止まっていた後は跳ばないように抑える）
	const auto now = std::chrono::steady_clock::now();
	float dt = m_animClockStarted ? std::chrono::duration<float>(now - m_lastAnimTime).count() : 0.0f;
	m_lastAnimTime = now;
	m_animClockStarted = true;
	if (dt > 0.1f) dt = 0.1f;
	UpdatePortraitAnims(dt);

	//立ち絵：先に出て行く途中の子（一番奥）→ 外側（奥）から内側（手前）へ → 話している子は最後に描いて一番手前にする
	for (const auto& [id, a] : m_anims) {
		if (a.leaving) DrawPortrait(static_cast<Character::CharactersID>(id), a.side == kLeft, a.x, a.yOffset, a.alpha, a.brightness);
	}
	int activeSide = -1;
	for (int side = 0; side < 2; ++side) {
		const auto& members = m_sides[side];
		for (std::size_t k = members.size(); k-- > 0;) {
			if (m_hasActive && members[k] == m_active) { activeSide = side; continue; }
			const PortraitAnim& a = m_anims[static_cast<int>(members[k])];
			DrawPortrait(members[k], side == kLeft, a.x, a.yOffset, a.alpha, a.brightness);
		}
	}
	if (activeSide >= 0) {
		const PortraitAnim& a = m_anims[static_cast<int>(m_active)];
		DrawPortrait(m_active, activeSide == kLeft, a.x, a.yOffset, a.alpha, a.brightness);
	}

	//【St7】暗転：黒い板を、暗さの分だけ重ねる（会話の文字は D2D でこの上に描かれる）
	if (m_fadePanelLoaded && fadeAlpha > 0.0f) {
		m_fadePanel.SetColor(Vector4{ 0.0f, 0.0f, 0.0f, (fadeAlpha < 1.0f) ? fadeAlpha : 1.0f });
		m_fadePanel.Draw();
	}
}

//--------------------------------------------------------------------------------------
// 会話を終える
//--------------------------------------------------------------------------------------
void TalkStageView::End()
{
	//借りていたキャラの見た目（大きさ・色）を元に戻す（タイトル・インゲームが同じ charaData を使うため）
	//★ゲーム終了時は、シーンの Uninit() より先に charaData が空になっている（Game::Uninit() の順番）。まだある時だけ戻す★
	for (int id : m_touched) {
		if (static_cast<std::size_t>(id) >= RootGameData::charaData.size()) continue;
		Character& c = RootGameData::charaData[id];
		c.SetSize(c.GetDefaultSize());
		c.SetColor(Vector4{ 1.0f, 1.0f, 1.0f, 1.0f });
	}
	m_touched.clear();

	//【St7 骨の立ち絵】骨組み・動きを手放す（テクスチャも一緒に。メモリ完全リセットの方針）
	m_bonePortraits.clear();

	//背景の画像を手放す（メモリ完全リセットの方針）
	if (m_backgroundLoaded) {
		m_background.Uninit();
		m_backgroundLoaded = false;
	}
	m_backgroundName.clear();

	//【St7】暗転の板も手放す
	if (m_fadePanelLoaded) {
		m_fadePanel.Uninit();
		m_fadePanelLoaded = false;
	}

	ClearAll();
	m_begun = false;
}

//--------------------------------------------------------------------------------------
// キャラ名 → キャラ番号
//--------------------------------------------------------------------------------------
bool TalkStageView::FindChara(const std::string& name, Character::CharactersID& outChara)
{
	//空は誰でもない
	if (name.empty()) return false;

	//名前の表（Act17 の CSV と同じ英字）を前から見る
	for (int i = 0; i < Character::RandomCharaID; ++i) {
		const auto id = static_cast<Character::CharactersID>(i);
		if (name == GetCharaKeyName(id)) {
			outChara = id;
			return true;
		}
	}
	return false;
}

//--------------------------------------------------------------------------------------
// "left" / "right" の指定で、その側の並びを決め直す
//--------------------------------------------------------------------------------------
void TalkStageView::SetSideFromNames(int side, const std::vector<std::string>& names)
{
	std::vector<Character::CharactersID> members;
	for (const std::string& name : names) {
		//"-" は「その側を空にする」
		if (name == "-") continue;

		//知らない名前はログを出して飛ばす（落ちない）
		Character::CharactersID chara{};
		if (!FindChara(name, chara)) {
			ConsoleLogger::LogF("[TalkStage] unknown character name: \"{}\" (ignored)", name);
			continue;
		}

		//反対側に立っていたら、そちらからは下げる（同じ子が2人に見えないように）
		auto& other = m_sides[1 - side];
		other.erase(std::remove(other.begin(), other.end(), chara), other.end());

		//同じ側に同じ子を2回書いても1人だけ
		if (std::find(members.begin(), members.end(), chara) != members.end()) continue;

		//片側の人数を超えた分は飛ばす
		if (members.size() >= kMaxPerSide) {
			ConsoleLogger::LogF("[TalkStage] too many characters on one side (max {}): \"{}\" (ignored)", kMaxPerSide, name);
			continue;
		}

		members.push_back(chara);
		m_touched.insert(chara);
	}
	m_sides[side] = std::move(members);

	//今話している子がいなくなったら、話し手なしにする
	int s = -1;
	std::size_t i = 0;
	if (m_hasActive && !FindOnStage(m_active, s, i)) m_hasActive = false;
}

//--------------------------------------------------------------------------------------
// その子がどちら側の何番目に立っているか
//--------------------------------------------------------------------------------------
bool TalkStageView::FindOnStage(Character::CharactersID chara, int& outSide, std::size_t& outIndex) const
{
	for (int side = 0; side < 2; ++side) {
		for (std::size_t k = 0; k < m_sides[side].size(); ++k) {
			if (m_sides[side][k] == chara) {
				outSide = side;
				outIndex = k;
				return true;
			}
		}
	}
	return false;
}

//--------------------------------------------------------------------------------------
// 全員下げる
//--------------------------------------------------------------------------------------
void TalkStageView::ClearAll()
{
	m_sides[kLeft].clear();
	m_sides[kRight].clear();
	m_hasActive = false;
	m_lastSpeakerSide = -1;

	//【出入りの動き】場面転換（全員下がる）は、出て行く動きを見せずにすぐ消す（暗転の裏で場面が変わるため）
	m_anims.clear();
	m_prevActiveId = -1;
}

//--------------------------------------------------------------------------------------
//【出入りの動き】立ち絵の位置・透明度・明るさ・跳ねを、目標へ少しずつ寄せる
//・新しく立った子：外側から滑り込みながら現れる
//・いなくなった子：外側へ滑りながら消える（消えきったら忘れる）
//・並びが変わった子：新しい位置へ滑る
//・話している子：少し中央へ出て、明るくなる。話し手になった瞬間に小さく跳ねる
//--------------------------------------------------------------------------------------
void TalkStageView::UpdatePortraitAnims(float dt)
{
	//目標へ寄せる割合（時間が違っても同じ速さで寄るように、指数で求める）
	const float moveRate = 1.0f - std::exp(-dt * kMoveSpeed);
	const float fadeRate = 1.0f - std::exp(-dt * kFadeSpeed);

	//今立っている子
	std::set<int> onStage;
	for (int side = 0; side < 2; ++side) {
		for (std::size_t k = 0; k < m_sides[side].size(); ++k) {
			const int id = static_cast<int>(m_sides[side][k]);
			onStage.insert(id);
			const bool isActive = m_hasActive && m_sides[side][k] == m_active;
			const float outward = (side == kLeft) ? -1.0f : 1.0f; //画面の外の向き
			float target = TargetX(side, k);
			if (isActive) target -= outward * kSpeakerStepX; //話している子は少し中央へ

			auto it = m_anims.find(id);
			if (it == m_anims.end() || it->second.leaving || it->second.side != side) {
				//新しく立った（または反対側へ移った・出て行く途中から戻った）：外側から現れる
				PortraitAnim a{};
				a.side = side;
				a.x = (it != m_anims.end() && it->second.leaving && it->second.side == side) ? it->second.x : target + outward * kEnterOffsetX;
				a.alpha = (it != m_anims.end() && it->second.leaving && it->second.side == side) ? it->second.alpha : 0.0f;
				a.brightness = isActive ? 1.0f : kListenerBrightness;
				m_anims[id] = a;
				it = m_anims.find(id);
			}
			PortraitAnim& a = it->second;
			a.x += (target - a.x) * moveRate;
			a.alpha += (1.0f - a.alpha) * fadeRate;
			a.brightness += ((isActive ? 1.0f : kListenerBrightness) - a.brightness) * fadeRate;
		}
	}

	//話し手が替わった瞬間：新しい話し手が小さく跳ねる
	const int activeId = m_hasActive ? static_cast<int>(m_active) : -1;
	if (activeId != m_prevActiveId) {
		if (activeId >= 0) {
			auto it = m_anims.find(activeId);
			if (it != m_anims.end()) it->second.hopTime = kHopSeconds;
		}
		m_prevActiveId = activeId;
	}

	//いなくなった子は出て行く。跳ねの時間も進める
	for (auto it = m_anims.begin(); it != m_anims.end();) {
		PortraitAnim& a = it->second;
		if (!onStage.contains(it->first)) {
			if (!a.leaving) {
				a.leaving = true;
				a.leaveTargetX = a.x + ((a.side == kLeft) ? -1.0f : 1.0f) * kEnterOffsetX;
			}
			a.x += (a.leaveTargetX - a.x) * moveRate;
			a.alpha += (0.0f - a.alpha) * fadeRate;
			if (a.alpha < 0.02f) { it = m_anims.erase(it); continue; }
		}
		if (a.hopTime > 0.0f) {
			a.hopTime = (std::max)(a.hopTime - dt, 0.0f);
			const float t = 1.0f - a.hopTime / kHopSeconds; //0→1
			a.yOffset = std::sin(t * 3.14159265f) * kHopHeight;
		}
		else {
			a.yOffset = 0.0f;
		}
		++it;
	}
}

//--------------------------------------------------------------------------------------
// 背景の差し替え（別の画像に変わったら true）
//--------------------------------------------------------------------------------------
bool TalkStageView::SetBackground(const std::string& fileName)
{
	//同じ画像なら読み直さない（場面転換ではない）
	if (m_backgroundLoaded && fileName == m_backgroundName) return false;

	//前の画像を手放す
	if (m_backgroundLoaded) {
		m_background.Uninit();
		m_backgroundLoaded = false;
	}

	//読む（失敗したらログを出して、背景なし＝黒のまま続ける）
	const std::string path = "asset/image/background/" + fileName;
	if (FAILED(m_background.Init(path))) {
		ConsoleLogger::LogF("[TalkStage] background load failed: {}", path);
		m_backgroundName.clear();
		return true;
	}

	//画面いっぱいに置く（画面の中心が原点）
	m_background.SetPos(MakeFloat3(0.0f, 0.0f, 0.0f));
	m_background.SetSize(MakeFloat3(SCREEN_WIDTH, SCREEN_HEIGHT, 0.0f));
	m_backgroundName = fileName;
	m_backgroundLoaded = true;
	return true;
}

//--------------------------------------------------------------------------------------
// 立ち絵を1人描く
//--------------------------------------------------------------------------------------
float TalkStageView::TargetX(int side, std::size_t index) const
{
	//位置：その側の並びの真ん中を中心に、先頭（index 0）ほど中央寄り。1人なら真ん中
	const std::size_t n = m_sides[side].size();
	const float fromCenter = kSideCenterX - (static_cast<float>(n) - 1.0f) * kMemberStepX * 0.5f + static_cast<float>(index) * kMemberStepX;
	return (side == kLeft) ? -fromCenter : fromCenter;
}

void TalkStageView::DrawPortrait(Character::CharactersID chara, bool isLeft, float xIn, float yOffset, float alpha, float b)
{
	if (static_cast<std::size_t>(chara) >= RootGameData::charaData.size()) return;
	if (alpha <= 0.01f) return;
	Character& c = RootGameData::charaData[chara];

	//【出入りの動き】位置は動いている途中でも、画面の点にそろえる（ドット絵が半端な位置でにじまないように）
	const float x = std::round(xIn);

	//【St7 骨の立ち絵】骨組みがある子は骨で描く（向き・拡大・明るさはドット絵と同じ決まり）
	if (BonePortrait* p = GetBonePortrait(chara)) {
		//【会話の文字送り】初めて描く時に、動きの頭とまばたきの間隔を今から始める
		//★経過時間（elapsed）を計算するより前に行う（後だと、このフレームだけ先読みの時刻から数えてしまう）★
		if (!p->clockStarted) StartPortraitClock(*p);

		//足元：ドット絵の板の下の辺と同じ高さ（板は中心が kPortraitY。高さは元の大きさ × 倍率）
		const float footY = kPortraitY - c.GetDefaultSize().y * kPortraitScale * 0.5f + std::round(yOffset);
		//経過フレーム（60 フレーム／秒。会話は止まらないので、時計の時間で回す）
		const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - p->start).count();
		const int frame = static_cast<int>(elapsed * 60 / 1000);
		const BoneMotion* motion = ResolveTalkMotion(*p);
		UpdateFace(*p, m_hasActive && chara == m_active && m_speakerTyping, isLeft); //【口パク・まばたき】
		p->skeleton.StepSway(MakeFloat3(x, footY, 0.0f), isLeft, kPortraitScale, motion, frame); //【骨アニメ-3c】揺れもの（驚いて跳ねると髪が遅れて揺れる）
		p->skeleton.Draw(MakeFloat3(x, footY, 0.0f), isLeft, kPortraitScale, Vector4{ b, b, b, alpha }, motion, frame, true);
		return;
	}

	//大きさ：元の大きさの整数倍
	c.SetSize(c.GetDefaultSize() * kPortraitScale);
	c.SetPos(MakeFloat3(x, kPortraitY + std::round(yOffset), 0.0f));

	//向き：左の側は右を向き、右の側は左を向く（掛け合いの相手の方を向く）
	c.SetDirection(isLeft);

	c.SetColor(Vector4{ b, b, b, alpha });

	c.Draw();
}

//--------------------------------------------------------------------------------------
//【会話の文字送り】動きの時計とまばたきの最初の時刻を、今から始める
//--------------------------------------------------------------------------------------
void TalkStageView::StartPortraitClock(BonePortrait& p)
{
	//動きは今から頭で始める
	p.start = std::chrono::steady_clock::now();
	//最初のまばたきも子ごとにずらす（0.5秒〜kBlinkMaxMs の間で散らす）
	p.nextBlink = p.start + std::chrono::milliseconds(std::uniform_int_distribution<int>(500, kBlinkMaxMs)(m_rng));
	//始めた印（2回目からは始め直さない）
	p.clockStarted = true;
}

//--------------------------------------------------------------------------------------
//【St7 骨の立ち絵】その子の骨の立ち絵（初めてなら読む）
//--------------------------------------------------------------------------------------
TalkStageView::BonePortrait* TalkStageView::GetBonePortrait(Character::CharactersID chara)
{
	const int key = static_cast<int>(chara);
	const auto it = m_bonePortraits.find(key);
	if (it != m_bonePortraits.end()) return it->second.get(); //読んだことがある（骨組みが無い子は nullptr）

	//初めて：骨組みと動きを読む。骨組みが無い子は nullptr を覚えて、以後はドット絵
	auto p = std::make_unique<BonePortrait>();
	const std::string charaKey = GetCharaKeyName(chara);
	if (!p->skeleton.Load(charaKey)) {
		m_bonePortraits[key] = nullptr;
		return nullptr;
	}
	p->motions.Load(charaKey);
	//【会話の文字送り】動きの時計とまばたきは、ここでは始めない
	//（初めて描いた時に DrawPortrait() で始める。先読みで読んだ時刻から数えると、入ってきた時に動きが途中から・すぐまばたきになるため）

	//【口パク・まばたき】口・目の枠を名前で探す（番号はテンプレートで決まっているが、名前の末尾で探す方が丈夫）
	p->mouthSlots = p->skeleton.FindSlotKeys("_mouth");
	p->eyeSlots = p->skeleton.FindSlotKeys("_eye_Front");
	for (const std::string& k : p->skeleton.FindSlotKeys("_eye_Back")) p->eyeSlots.push_back(k);
	ConsoleLogger::LogF("[TalkStage] {}: bone portrait ({} motions)", charaKey, p->motions.motions.size());
	BonePortrait* raw = p.get();
	m_bonePortraits[key] = std::move(p);
	return raw;
}

//--------------------------------------------------------------------------------------
//【St7 骨の立ち絵】会話の動きを替える
//--------------------------------------------------------------------------------------
void TalkStageView::SetTalkMotion(Character::CharactersID chara, const std::string& talk)
{
	BonePortrait* p = GetBonePortrait(chara);
	if (p == nullptr) return; //骨組みが無い子は、表情の指定を読むだけ（ドット絵のまま）
	if (p->talk == talk) return; //同じ動きなら続きから
	if (p->motions.FindTalk(talk) == nullptr) {
		ConsoleLogger::LogF("[TalkStage] {}: talk motion \"{}\" not found (Talk_{} in _Motion.json). {} is used", GetCharaKeyName(chara), talk, talk, kDefaultTalk);
	}
	p->talk = talk;
	p->start = std::chrono::steady_clock::now(); //新しい動きは頭から
}

//--------------------------------------------------------------------------------------
//【口パク・まばたき】その子の顔（口・目）を、今の時刻で決める
//差分の絵（PSD の "@close"・"@open"）があればそれに差し替える。閉じた目の絵が無い子は、目の枠を縦につぶして仮のまばたき
//--------------------------------------------------------------------------------------
void TalkStageView::UpdateFace(BonePortrait& p, bool talking, bool facingRight)
{
	using namespace std::chrono;
	const auto now = steady_clock::now();
	p.skeleton.ClearSlotOverrides();

	//まばたき：時刻が来たら閉じて、次の時刻を散らして決める（全員そろって瞬かないように）
	if (now >= p.nextBlink) {
		p.blinkUntil = now + milliseconds(kBlinkLengthMs);
		p.nextBlink = now + milliseconds(std::uniform_int_distribution<int>(kBlinkMinMs, kBlinkMaxMs)(m_rng));
	}
	if (now < p.blinkUntil) {
		for (const std::string& eye : p.eyeSlots) {
			const std::string closed = eye + "@close";
			if (p.skeleton.HasAttachment(eye, closed, facingRight)) p.skeleton.SetSlotOverride(eye, closed);
			else p.skeleton.SetSlotSquash(eye, kBlinkSquash);
		}
	}

	//口パク：話していて文字が送られている途中だけ、一定の間隔で開け閉め（開いた口の絵がある子だけ）
	if (talking) {
		const long long ms = duration_cast<milliseconds>(now.time_since_epoch()).count();
		if ((ms / kMouthFlipMs) % 2 == 0) {
			for (const std::string& mouth : p.mouthSlots) {
				const std::string open = mouth + "@open";
				if (p.skeleton.HasAttachment(mouth, open, facingRight)) p.skeleton.SetSlotOverride(mouth, open);
			}
		}
	}
}

const BoneMotion* TalkStageView::ResolveTalkMotion(const BonePortrait& p)
{
	if (const BoneMotion* m = p.motions.FindTalk(p.talk)) return m;
	if (const BoneMotion* m = p.motions.FindTalk(kDefaultTalk)) return m;
	return p.motions.FindIdle();
}
