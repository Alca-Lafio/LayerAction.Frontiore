#include "../../headerFolder/mainHeader/TitleWalker.h"
#include "../../headerFolder/System/ConsoleLogger.h"	//警告をコンソールに出すため

#include <vector>		//割り当て表
#include <algorithm>	//std::clamp, std::min, std::ranges::sort
#include <cmath>		//std::abs

//======================================================
// キャラ割り当て表（仕様書 3.5／2026/11/10 決定・2026/11/14 速さ倍率とひとり歩きを追加）
//======================================================
//書き方：{ .charaID = 誰, .personality = 性格, .row = 列, .followTarget = 追う相手, .speedScale = 速さの倍率, .wanders = ひとり歩きするか }
//・★書く時は必ずこの順番（宣言の順）。途中の欄は飛ばしてよい★
//・.row を省くと Auto（ついていく子は先頭と同じ列、それ以外は中の列）
//・.followTarget は Follower のときだけ書く
//・.speedScale を省くと 1.0、.wanders を省くと true（ひとり歩きの番がある）
//・★同じ先頭を、同じ列で2人以上が追わない（目標点が同じになって重なる）★
//・表に無い子は「のんびり・中の列」で動く
static const std::vector<TitleWalkerAssign> s_titleWalkerAssigns = {
	//---- 手前の列：一章の6人＋絵麻 ----
	{ .charaID = Character::NOIR,          .personality = TitlePersonality::Easygoing, .row = TitleRow::Front,                                      .speedScale = 1.0f },	//紗夜
	{ .charaID = Character::BLANCHE,       .personality = TitlePersonality::Follower,  .followTarget = Character::NOIR,          .speedScale = 0.9f, .wanders = false },	//澄香 → 紗夜（ひとり歩きしない）
	{ .charaID = Character::PALE_BLUE,     .personality = TitlePersonality::Hasty,     .row = TitleRow::Front,                                      .speedScale = 1.2f },	//静
	{ .charaID = Character::CAESIUS,       .personality = TitlePersonality::Whimsical, .row = TitleRow::Front,                                      .speedScale = 1.2f },	//継
	{ .charaID = Character::AURUM,         .personality = TitlePersonality::Follower,  .followTarget = Character::CAESIUS,       .speedScale = 1.2f },	//昴 → 継
	{ .charaID = Character::ARGENTO,       .personality = TitlePersonality::Follower,  .followTarget = Character::AURUM,         .speedScale = 1.0f },	//律 → 昴
	{ .charaID = Character::JAUNE,         .personality = TitlePersonality::Follower,  .followTarget = Character::ARGENTO,       .speedScale = 1.0f },	//絵麻 → 律

	//---- 中の列：無限周回組の6人ほか ----
	{ .charaID = Character::AZUR,          .personality = TitlePersonality::Whimsical, .row = TitleRow::Middle,                                     .speedScale = 1.0f },	//優希
	{ .charaID = Character::VERDE,         .personality = TitlePersonality::Follower,  .followTarget = Character::AZUR,          .speedScale = 0.8f },	//雪乃 → 優希
	{ .charaID = Character::VERMILION,     .personality = TitlePersonality::Whimsical, .row = TitleRow::Middle,                                     .speedScale = 1.1f },	//千里
	{ .charaID = Character::CHAIR,         .personality = TitlePersonality::Follower,  .followTarget = Character::VERMILION,     .speedScale = 0.9f },	//柚 → 千里
	{ .charaID = Character::VERT_CLAIR,    .personality = TitlePersonality::Whimsical, .row = TitleRow::Middle,                                     .speedScale = 1.3f },	//雅
	{ .charaID = Character::CALENDULA,     .personality = TitlePersonality::Hasty,     .row = TitleRow::Middle,                                     .speedScale = 1.3f },	//千景
	{ .charaID = Character::INDIGO_VIOLET, .personality = TitlePersonality::Hasty,     .row = TitleRow::Middle,                                     .speedScale = 1.3f },	//湊
	{ .charaID = Character::CERULEAN,      .personality = TitlePersonality::Follower,  .followTarget = Character::INDIGO_VIOLET, .speedScale = 1.0f },	//伊吹 → 湊
	{ .charaID = Character::TRASPARENZA,   .personality = TitlePersonality::Easygoing, .row = TitleRow::Middle,                                     .speedScale = 0.9f },	//千鶴
	{ .charaID = Character::RUBICUNDULUS,  .personality = TitlePersonality::Follower,  .followTarget = Character::TRASPARENZA,   .speedScale = 1.0f },	//紬 → 千鶴

	//---- 奥の列 ----
	{ .charaID = Character::ROT,           .personality = TitlePersonality::Easygoing, .row = TitleRow::Back,                                       .speedScale = 1.0f },	//薫
	{ .charaID = Character::LILA,          .personality = TitlePersonality::Follower,  .followTarget = Character::ROT,           .speedScale = 1.1f },	//雛 → 薫
	{ .charaID = Character::LINTEUS,       .personality = TitlePersonality::Easygoing, .row = TitleRow::Back,                                       .speedScale = 0.6f },	//霞
	{ .charaID = Character::RUBORVINI,     .personality = TitlePersonality::Follower,  .followTarget = Character::LINTEUS,       .speedScale = 0.9f },	//美羽 → 霞
	{ .charaID = Character::BRUNO,         .personality = TitlePersonality::Easygoing, .row = TitleRow::Back,                                       .speedScale = 0.8f },	//澪
	{ .charaID = Character::ORANGE,        .personality = TitlePersonality::Follower,  .followTarget = Character::BRUNO,         .speedScale = 0.9f },	//文乃 → 澪
	{ .charaID = Character::AMBRE,         .personality = TitlePersonality::Easygoing, .row = TitleRow::Back,                                       .speedScale = 0.9f },	//聡美
	{ .charaID = Character::KYUANOS,       .personality = TitlePersonality::Follower,  .followTarget = Character::AMBRE,         .speedScale = 0.9f },	//沙織 → 聡美
	{ .charaID = Character::CREMISI,       .personality = TitlePersonality::Follower,  .followTarget = Character::KYUANOS,       .speedScale = 1.0f },	//彩乃 → 沙織
};

//キャラの人数（何度も使うので短い名前を付けておく）
static constexpr int kCharaCount = static_cast<int>(Character::RandomCharaID);

//======================================================
// コンストラクタ・乱数の道具
//======================================================

TitleWalkerGroup::TitleWalkerGroup()
	: m_rng(std::random_device{}())	//起動のたびに違う種を入れる
{
}

float TitleWalkerGroup::RandFloat(float min, float max) {
	//min〜max の一様な小数を1つ作る
	return std::uniform_real_distribution<float>(min, max)(m_rng);
}

int TitleWalkerGroup::RandInt(int min, int max) {
	//範囲が逆なら min を返す（分布の作成で落ちないように）
	if (min > max) return min;
	//min〜max の一様な整数を1つ作る（max も含む）
	return std::uniform_int_distribution<int>(min, max)(m_rng);
}

bool TitleWalkerGroup::RandChance(float chance) {
	//確率0以下なら乱数を回さずに false
	if (chance <= 0.0f) return false;
	//0〜1 の乱数が確率より小さければ当たり
	return RandFloat(0.0f, 1.0f) < chance;
}

const TitlePersonalityParam& TitleWalkerGroup::ParamOf(const TitleWalker& w) const {
	//【調整1】ひとり歩きの番の間は、のんびりの値で歩く（止まる時間・途中で止まる確率を借りる）
	if (w.isWandering) {
		return kTitlePersonalityParams[static_cast<size_t>(TitlePersonality::Easygoing)];
	}
	//性格の番号で表を引く（★表と列挙の並び順が揃っている前提★）
	return kTitlePersonalityParams[static_cast<size_t>(w.personality)];
}

//======================================================
// Reset：表を読む・確かめる・列を決める・並べる
//======================================================

void TitleWalkerGroup::Reset(const std::array<Character::CharactersID, Character::RandomCharaID>& heightOrderDesc, Vector3 defaultSize) {

	//1. 全員を「のんびり・Auto・追う相手なし」で初期化する
	for (int i = 0; i < kCharaCount; i++) {
		m_walkers[i] = TitleWalker{};										//中身を全部初期値に戻す
		m_walkers[i].charaID = static_cast<Character::CharactersID>(i);	//番号＝charaID
		m_walkers[i].personality = TitlePersonality::Easygoing;
		m_walkers[i].row = TitleRow::Auto;									//列は後で決める
		m_walkers[i].leaderIndex = -1;
	}

	//2. 割り当て表を読む
	ApplyAssignTable();
	//3. ついていく子の追う相手を確かめる（だめなら のんびり に落とす）
	ValidateFollowers();
	//4. Auto の列を決める（★落とす処理の後に行う★）
	ResolveRows();

	//5. 身長順に一列に並べる
	for (int rank = 0; rank < kCharaCount; rank++) {
		//身長順で rank 番目の子
		TitleWalker& w = m_walkers[static_cast<size_t>(heightOrderDesc[rank])];
		//その子の性格プリセットと列の値
		const TitlePersonalityParam& param = ParamOf(w);
		const TitleRowParam& rowParam = kTitleRowParams[static_cast<size_t>(w.row)];

		w.heightRank = rank;													//身長順の順位
		w.x = kLineupStartX + (kLineupWidth / kCharaCount) * rank;			//今までと同じ並び
		w.moveDir = 1;															//右向きで並ぶ
		w.facingRight = true;
		w.state = TitleWalkerState::Lineup;									//出発待ち
		w.hopOffset = 0.0f;
		w.hopLeft = 0;
		w.pausedAtEdge = false;
		w.timer = rank * kDepartInterval + RandInt(0, kDepartJitter);		//左から順に、少しずつ時間差で出発
		//【調整1】速さ＝性格の速さ × その子の倍率 × ばらつき（タイトルに来るたびに決め直す）
		w.speed = param.walkSpeed * w.speedScale * RandFloat(1.0f - kSpeedJitter, 1.0f + kSpeedJitter);
		w.halfWidth = defaultSize.x * rowParam.scale * 0.5f;				//列の大きさに合わせた半分の横幅
		w.isWandering = false;													//【調整1】最初は ついていく番（から始まる）
		w.turnTimer = 0;														//【調整1】番のタイマーは出発の時に入れる
		w.walkCooldown = 0;														//【調整1】クールダウンは歩き出す時に入れる
		w.prevX = w.x;															//【タイトルGIF】整列中に「動いている」と判定されないよう、今の x にそろえる
	}

	//6. リセットしたことをコンソールに出す
	ConsoleLogger::LogF("[TitleWalker] タイトル歩行をリセット（割り当て表 {} 行）", s_titleWalkerAssigns.size());
}

void TitleWalkerGroup::ApplyAssignTable(void) {
	//同じ子が2回書かれていないかを見るための印
	std::array<bool, Character::RandomCharaID> written{};

	for (const TitleWalkerAssign& a : s_titleWalkerAssigns) {
		const int id = static_cast<int>(a.charaID);

		//範囲外の charaID は飛ばす
		if (id < 0 || kCharaCount <= id) {
			ConsoleLogger::LogF("[TitleWalker] 警告：割り当て表に範囲外の charaID（{}）があるため飛ばします", id);
			continue;
		}
		//2回目なら警告（後の行で上書きする）
		if (written[id]) {
			ConsoleLogger::LogF("[TitleWalker] 警告：charaID {} が割り当て表に2回以上あります。後の行を使います", id);
		}
		written[id] = true;

		//性格と列を入れる
		TitleWalker& w = m_walkers[id];
		w.personality = a.personality;
		w.row = a.row;
		w.leaderIndex = -1;
		w.speedScale = a.speedScale;	//【調整1】速さの倍率
		//【調整1】ひとり歩きの番は ついていく子だけが持てる
		w.wanders = (a.personality == TitlePersonality::Follower) && a.wanders;

		//ついていく子なら、追う相手の番号を入れる（範囲外なら -1 のまま。次の確認で落とす）
		const int target = static_cast<int>(a.followTarget);
		if (a.personality == TitlePersonality::Follower && 0 <= target && target < kCharaCount) {
			w.leaderIndex = target;
		}
	}
}

void TitleWalkerGroup::ValidateFollowers(void) {
	//★先に全員を調べてから、まとめて落とす（調べる順番で結果が変わらないように）★
	std::array<bool, Character::RandomCharaID> demote{};

	for (int i = 0; i < kCharaCount; i++) {
		const TitleWalker& w = m_walkers[i];
		//ついていく子だけ調べる
		if (w.personality != TitlePersonality::Follower) continue;

		//追う相手がいない
		if (w.leaderIndex < 0) {
			ConsoleLogger::LogF("[TitleWalker] 警告：charaID {} は追う相手がいないため、のんびりにします", i);
			demote[i] = true;
			continue;
		}
		//自分自身を追っている
		if (w.leaderIndex == i) {
			ConsoleLogger::LogF("[TitleWalker] 警告：charaID {} が自分自身を追っているため、のんびりにします", i);
			demote[i] = true;
			continue;
		}

		//一周の確認：追う相手をたどって、自分に戻ってきたら輪の中にいる
		//（★上限26回。i を含まない輪に入っても無限ループにならない★）
		int cur = w.leaderIndex;
		for (int step = 0; step < kCharaCount; step++) {
			//自分に戻ってきた → 一周している
			if (cur == i) {
				ConsoleLogger::LogF("[TitleWalker] 警告：charaID {} の追う相手が一周しているため、のんびりにします", i);
				demote[i] = true;
				break;
			}
			const TitleWalker& c = m_walkers[cur];
			//ついていく子でない・追う相手がいない → つながりはここで終わる（輪ではない）
			if (c.personality != TitlePersonality::Follower || c.leaderIndex < 0) break;
			//次の先頭へ
			cur = c.leaderIndex;
		}
		//※26回たどっても終わらない＝自分を含まない輪の先にいるだけ。その輪の子は落とされて先頭になるので、この子は残す
	}

	//まとめて落とす
	for (int i = 0; i < kCharaCount; i++) {
		if (!demote[i]) continue;
		m_walkers[i].personality = TitlePersonality::Easygoing;
		m_walkers[i].leaderIndex = -1;
		m_walkers[i].wanders = false;		//【調整1】のんびりになったので、番の切り替えもしない
		m_walkers[i].isWandering = false;
	}
}

void TitleWalkerGroup::ResolveRows(void) {
	//1周目：ついていく子以外で Auto の子 → 中の列
	for (TitleWalker& w : m_walkers) {
		if (w.personality != TitlePersonality::Follower && w.row == TitleRow::Auto) {
			w.row = TitleRow::Middle;
		}
	}

	//2周目：ついていく子で Auto の子 → 先頭をたどって、最初に見つかった列
	for (TitleWalker& w : m_walkers) {
		if (w.personality != TitlePersonality::Follower || w.row != TitleRow::Auto) continue;

		TitleRow found = TitleRow::Middle;	//見つからなかったときは中の列
		int cur = w.leaderIndex;
		//輪は ValidateFollowers で消えているので必ず止まるが、念のため上限26回
		for (int step = 0; step < kCharaCount && 0 <= cur; step++) {
			if (m_walkers[cur].row != TitleRow::Auto) {
				found = m_walkers[cur].row;	//列が決まっている先頭が見つかった
				break;
			}
			cur = m_walkers[cur].leaderIndex;	//さらに先頭へ
		}
		w.row = found;
	}
}

//======================================================
// Update：歩く・止まる・振り返る・跳ねる・追う
//======================================================

void TitleWalkerGroup::Update(void) {
	//番号順に1人ずつ進める（先頭より後に処理される子は、1フレーム遅れて追うが見た目には問題ない）
	for (TitleWalker& w : m_walkers) {
		//【タイトルGIF】動く前の x を覚える（描く時に「この固定ステップで動いたか」を比べるため）
		w.prevX = w.x;

		//【調整1】先に番（ついていく／ひとり歩き）を切り替える。切り替わった結果の状態で、下の振り分けを行う
		UpdateTurn(w);

		if (w.state == TitleWalkerState::Follow) {
			UpdateFollow(w);	//ついていく子
		}
		else {
			UpdateSolo(w);		//それ以外（整列中のついていく子も、ここで出発させる）
		}
	}
}

void TitleWalkerGroup::UpdateSolo(TitleWalker& w) {
	const TitlePersonalityParam& param = ParamOf(w);

	switch (w.state) {
	case TitleWalkerState::Lineup:
		//出発待ち
		if (--w.timer <= 0) {
			//進む向きを半々で決める
			w.moveDir = RandChance(0.5f) ? 1 : -1;
			w.facingRight = (w.moveDir > 0);
			if (w.personality == TitlePersonality::Follower) {
				//ついていく子は Follow へ
				w.state = TitleWalkerState::Follow;
				//【調整1】ひとり歩きの番がある子は、最初の ついていく番 の長さを1人ずつ乱数で決める（一斉に離れないように）
				if (w.wanders) {
					w.turnTimer = RandInt(kFollowTurnMin, kFollowTurnMax);
				}
			}
			else {
				//【調整1】それ以外はクールダウンを入れて歩き出す
				EnterWalk(w);
			}
		}
		break;

	case TitleWalkerState::Walk: {
		//進む向きへ歩く
		w.x += w.moveDir * w.speed;
		w.facingRight = (w.moveDir > 0);

		//範囲の端（画面の外の余白の先）を越えたら、端に合わせて立ち止まる
		const float minX = -(kStageHalfWidth + kOffscreenMargin) + w.halfWidth;
		const float maxX = (kStageHalfWidth + kOffscreenMargin) - w.halfWidth;
		if (w.x < minX || maxX < w.x) {
			ClampToStage(w);
			w.pausedAtEdge = true;											//端で止まった印（出る時に折り返す）
			w.timer = RandInt(param.pauseMinFrames, param.pauseMaxFrames);
			w.state = TitleWalkerState::Pause;
			break;
		}
		//【調整1】クールダウン中は「途中で止まる」「振り返る」を判定しない（★端の判定は上で済ませてある★）
		if (w.walkCooldown > 0) {
			--w.walkCooldown;
			break;
		}
		//途中で立ち止まる（のんびり）
		if (RandChance(param.midPauseChance)) {
			w.pausedAtEdge = false;											//途中なので折り返さない
			w.timer = RandInt(param.pauseMinFrames, param.pauseMaxFrames);
			w.state = TitleWalkerState::Pause;
			break;
		}
		//振り返る（気まぐれ）
		if (RandChance(param.lookBackChance)) {
			w.timer = kLookBackFrames;
			w.state = TitleWalkerState::LookBack;
		}
		break;
	}

	case TitleWalkerState::Pause:
		//立ち止まっている
		if (--w.timer <= 0) {
			//端で止まっていたなら、内側へ折り返す
			if (w.pausedAtEdge) {
				w.moveDir = -w.moveDir;
			}
			//【調整1】クールダウンを入れて歩き出す
			EnterWalk(w);
		}
		break;

	case TitleWalkerState::LookBack:
		//見た目だけ進む向きの反対を向く（★進む向きは変えない★）
		w.facingRight = (w.moveDir < 0);
		if (--w.timer <= 0) {
			//跳ねの準備
			w.hopLeft = param.hopCount;
			w.timer = param.hopFrames;
			w.state = TitleWalkerState::Hop;
		}
		break;

	case TitleWalkerState::Hop: {
		//跳ねの設定が無ければ、すぐ向き直る（0 で割らないように）
		if (param.hopFrames <= 0 || w.hopLeft <= 0) {
			w.hopOffset = 0.0f;
			w.timer = kTurnBackFrames;
			w.state = TitleWalkerState::TurnBack;
			break;
		}
		//進み具合 t（0→1）。★int 同士で割らないように float にする★
		const float t = 1.0f - static_cast<float>(w.timer) / static_cast<float>(param.hopFrames);
		//山なりの高さ：t=0 と 1 で 0、t=0.5 で一番高い
		w.hopOffset = param.hopHeight * 4.0f * t * (1.0f - t);

		if (--w.timer <= 0) {
			//1回ぶん終わり
			if (--w.hopLeft > 0) {
				w.timer = param.hopFrames;	//まだ残っている → 次の1回
			}
			else {
				//全部終わった → 足元に戻して向き直る
				w.hopOffset = 0.0f;
				w.timer = kTurnBackFrames;
				w.state = TitleWalkerState::TurnBack;
			}
		}
		break;
	}

	case TitleWalkerState::TurnBack:
		//進む向きに向き直る
		w.facingRight = (w.moveDir > 0);
		if (--w.timer <= 0) {
			//【調整1】クールダウンを入れて歩き出す（跳ねた直後にすぐまた跳ねないように）
			EnterWalk(w);
		}
		break;

	case TitleWalkerState::Follow:
	default:
		//Follow は UpdateFollow で扱う
		break;
	}
}

void TitleWalkerGroup::UpdateFollow(TitleWalker& w) {
	//追う相手がいない（Reset の確認で起きないはず）なら、一人で歩かせる
	if (w.leaderIndex < 0) {
		EnterWalk(w);	//【調整1】歩き出す入口は EnterWalk にそろえる
		return;
	}

	const TitleWalker& leader = m_walkers[w.leaderIndex];
	const TitlePersonalityParam& param = ParamOf(w);

	//1. 目標点：先頭の「進む向きの後ろ」（★見た目の向きではなく進む向きを使う★）
	const float target = leader.x - leader.moveDir * param.followDistance;
	//2. 目標点までの差
	const float diff = target - w.x;

	if (std::abs(diff) > param.followDeadZone) {
		//3. 遊びの外：目標点へ向かって歩く（★行き過ぎないよう min を取る★）
		//※(std::min) と括弧で囲むのは、Windows.h の min マクロに置き換えられないようにするため
		const float step = (std::min)(w.speed, std::abs(diff));
		const int dir = (diff > 0.0f) ? 1 : -1;
		w.x += dir * step;
		w.moveDir = dir;
		w.facingRight = (dir > 0);
	}
	else {
		//4. 遊びの中：止まって、先頭の方を向く
		const float toLeader = leader.x - w.x;
		if (toLeader != 0.0f) {
			w.facingRight = (toLeader > 0.0f);
		}
	}

	//5. 歩ける範囲に収める
	ClampToStage(w);
}

void TitleWalkerGroup::ClampToStage(TitleWalker& w) {
	//画面の外の余白まで含めた範囲（半分の横幅ぶん内側）に収める
	const float limit = kStageHalfWidth + kOffscreenMargin;
	w.x = std::clamp(w.x, -limit + w.halfWidth, limit - w.halfWidth);
}

void TitleWalkerGroup::EnterWalk(TitleWalker& w) {
	//【調整1】歩き出す入口（★止まった後・跳ねた後・出発した時・ひとり歩きに入った時は、すべてここを通る★）
	//止まった後に必ず歩き続ける時間を、1人ずつ乱数で決める
	w.walkCooldown = RandInt(kWalkCooldownMin, kWalkCooldownMax);
	w.facingRight = (w.moveDir > 0);	//進む向きを向く
	w.state = TitleWalkerState::Walk;
}

void TitleWalkerGroup::UpdateTurn(TitleWalker& w) {
	//【調整1】番を持たない子（ついていく子以外・澄香）と、出発前の子は何もしない
	if (w.personality != TitlePersonality::Follower || !w.wanders || w.state == TitleWalkerState::Lineup) {
		return;
	}
	//今の番の残りを減らす。まだ残っていれば何もしない
	if (--w.turnTimer > 0) {
		return;
	}

	if (!w.isWandering) {
		//ついていく番 → ひとり歩きの番
		w.isWandering = true;
		w.turnTimer = RandInt(kWanderTurnMin, kWanderTurnMax);
		w.moveDir = RandChance(0.5f) ? 1 : -1;	//どっちへ行くかは気分で
		EnterWalk(w);							//のんびりの決まりで歩き出す（ParamOf が のんびりの値を返す）
	}
	else {
		//ひとり歩きの番 → ついていく番
		w.isWandering = false;
		w.turnTimer = RandInt(kFollowTurnMin, kFollowTurnMax);
		w.hopOffset = 0.0f;						//念のため足元に戻す
		w.state = TitleWalkerState::Follow;		//離れていれば、先頭のところまで歩いて戻る
	}
}

//======================================================
// 描く順番
//======================================================

std::array<TitleWalkerView, Character::RandomCharaID> TitleWalkerGroup::GetViewsInDrawOrder(void) const {
	std::array<TitleWalkerView, Character::RandomCharaID> views{};

	//1. 26人ぶんの見た目を詰める
	for (int i = 0; i < kCharaCount; i++) {
		const TitleWalker& w = m_walkers[i];
		const TitleRowParam& rowParam = kTitleRowParams[static_cast<size_t>(w.row)];

		views[i].charaID = w.charaID;
		views[i].x = w.x;
		views[i].footY = rowParam.groundY + w.hopOffset;	//列の足元＋跳ねの高さ
		views[i].scale = rowParam.scale;
		views[i].facingRight = w.facingRight;
		//【タイトルGIF】
		views[i].groundY = rowParam.groundY;			//列の足元（跳ねを含まない）
		views[i].isMoving = (w.x != w.prevX);			//同じ変数を書き換えたかを見るだけなので、小数の == / != で比べてよい
	}

	//2. 描く順番に並べる（★後から描いた物が前に見える★）
	std::ranges::sort(views, [this](const TitleWalkerView& a, const TitleWalkerView& b) {
		const TitleWalker& wa = m_walkers[static_cast<size_t>(a.charaID)];
		const TitleWalker& wb = m_walkers[static_cast<size_t>(b.charaID)];
		//列が違う → 奥（番号が小さい方）が先
		if (wa.row != wb.row) {
			return static_cast<int>(wa.row) < static_cast<int>(wb.row);
		}
		//同じ列 → 背が高い方（順位が小さい方）が先。★同じなら false になるよう < で比べる★
		return wa.heightRank < wb.heightRank;
	});

	return views;
}
