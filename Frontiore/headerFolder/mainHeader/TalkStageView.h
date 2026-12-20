#pragma once
#include <string>
#include <array>
#include <vector>
#include <set>
#include <map>
#include <memory>                                   //【St7 骨の立ち絵】std::unique_ptr（骨組みはコピーできないため）
#include <chrono>                                   //【St7 骨の立ち絵】動きの経過時間
#include <random>                                   //【口パク・まばたき】まばたきの間隔を散らす
#include "Character.h"                              //Character::CharactersID（立ち絵に出す子）
#include "BoneSkeleton.h"                           //【St7 骨の立ち絵】骨組み（ステージ・骨アニメのエディタと同じ物）
#include "BoneMotion.h"                             //【St7 骨の立ち絵】会話の動き（Talk_<名前>）
#include "../System/cls_Object.h"                   //背景の板
#include "../textUtility/Scenario/NovelTypes.h"     //ノード（立ち絵・背景の指定を読む）

//【St7】会話の「舞台」：背景と、左右それぞれ最大3人の立ち絵を描く
//会話の文字（D2D）はこの上に UiSystem が描く。ここは D3D の板で描く。
//立ち絵はゲーム中のドット絵（RootGameData::charaData）を整数倍で拡大して使う（ドットが崩れないように）。
//※骨アニメ・メッシュの立ち絵ができたら、DrawPortrait() の中の描き方を差し替えるだけで済むように、
//　「誰をどちら側の何番目に・明るく／暗く」の決め方（Apply）と描き方（Draw）を分けてある
//
//決め方（ノードごと）：
//　① 背景が別の画像に変わったら、場面転換として全員いったん下がる
//　② "left" / "right" が書いてあれば、その側をその並びにする（先に書いた子ほど中央寄り。["-"] で空にする）
//　③ 話し手（portrait → 無ければ speaker）がもう立っていれば、その子を明るくするだけ
//　④ 立っていなければ、さっき話した子の反対側に1人で入る（その側にいた子とは入れ替わる＝1対1の掛け合い）
class TalkStageView
{
public:
	//会話を始める時：背景を既定に戻し、立ち絵を空にする
	void Begin();

	//表示するノードが変わった時に呼ぶ（立ち絵の並び・話している子・背景を決め直す）
	void Apply(const NovelNode& node);

	//【会話の文字送り】会話を始める時に、全ノードに出てくる骨の立ち絵を先に読む
	//（初めて描く時に読むと画面が止まり、止まった分だけ文字送りが一気に進むため）
	//★Begin() の後に呼ぶ（Begin() は最初に End() を呼んで、読んだ骨の立ち絵を手放すため）★
	void Preload(const std::vector<NovelNode>& nodes);

	//背景と立ち絵を描き、最後に暗転の黒い板を重ねる（2D の正射影で。fadeAlpha：0＝そのまま、1＝真っ黒）
	void Draw(float fadeAlpha);

	//会話を終える時：背景の画像を手放し、借りていたキャラの見た目を元に戻す
	void End();

	//【口パク・まばたき】話し手の文字が送られている途中か（毎フレーム、Draw() の前に渡す。途中なら話し手の口が開け閉めする）
	void SetSpeakerTyping(bool typing) { m_speakerTyping = typing; }

	//【第21週-M6 止めて会話】ステージの上に重ねる見せ方にする（Begin() の前に呼ぶ。ふだんの会話シーンは false のまま＝今まで通り）
	//・背景は描かず、下のステージを暗くして見せる
	//・台詞に背景の指定（"background"）が出てきたら、そこからは背景を描く（回想などで場面を変えたい時）
	void SetOverlayMode(bool on) { m_overlayMode = on; }

private:
	//【第21週-M6】重ねる見せ方か・背景の指定が出てきたか
	bool m_overlayMode = false;
	bool m_overlayShowBackground = false;
	static constexpr float kOverlayDimAlpha = 0.45f; //重ねる時に、下のステージを暗くする濃さ（例）

	//左右（0＝左・1＝右）
	static constexpr int kLeft = 0;
	static constexpr int kRight = 1;

	//片側に並べられる人数
	static constexpr std::size_t kMaxPerSide = 3;

	//キャラ名（"CAESIUS" など）からキャラ番号を探す。見つからなければ false
	static bool FindChara(const std::string& name, Character::CharactersID& outChara);

	//"left" / "right" の指定で、その側の並びを決め直す
	void SetSideFromNames(int side, const std::vector<std::string>& names);

	//その子がどちら側の何番目に立っているか（立っていなければ false）
	bool FindOnStage(Character::CharactersID chara, int& outSide, std::size_t& outIndex) const;

	//全員下げる（場面転換）
	void ClearAll();

	//背景を差し替える（asset/image/background/<fileName>）。別の画像に変わったら true
	bool SetBackground(const std::string& fileName);

	//立ち絵を1人描く（【St7 骨の立ち絵】骨組みがある子は骨で、無い子は今まで通りドット絵で）
	//【出入りの動き】位置・跳ね・透明度・明るさは、動きの途中の値を渡す（決めるのは UpdatePortraitAnims()）
	void DrawPortrait(Character::CharactersID chara, bool isLeft, float x, float yOffset, float alpha, float brightness);

	//その側の並びの index 番目の、止まった時の位置（横・画面の中心が原点）
	float TargetX(int side, std::size_t index) const;

	//----- 【出入りの動き】 -----
	//立ち絵1人分の動きの途中の値（キャラ番号ごと。並びに居なくなっても、出て行く間は残る）
	struct PortraitAnim
	{
		int side = 0;               //左右（0＝左・1＝右）
		float x = 0.0f;             //今の横の位置
		float alpha = 0.0f;         //今の透明度（0＝見えない）
		float brightness = 1.0f;    //今の明るさ（話し手 1・聞き手 kListenerBrightness へ寄る）
		float yOffset = 0.0f;       //跳ねの高さ
		float hopTime = 0.0f;       //跳ねの残り時間（秒）
		bool leaving = false;       //出て行く途中か
		float leaveTargetX = 0.0f;  //出て行く先
	};
	std::map<int, PortraitAnim> m_anims;
	int m_prevActiveId = -1;                               //前の話し手（替わった瞬間を見つける）
	std::chrono::steady_clock::time_point m_lastAnimTime;  //前に動かした時刻
	bool m_animClockStarted = false;

	//位置・透明度・明るさを目標へ寄せる（Draw() の最初に毎フレーム）
	void UpdatePortraitAnims(float dt);

	//【出入りの動き】数値（例。見た目合わせで決める）
	static constexpr float kEnterOffsetX = 140.0f;  //現れる・消える時に、外側から（外側へ）滑る距離
	static constexpr float kSpeakerStepX = 18.0f;   //話している子が中央へ出る距離
	static constexpr float kMoveSpeed = 12.0f;      //位置の寄り方（大きいほど早い。約0.25秒でほぼ着く）
	static constexpr float kFadeSpeed = 10.0f;      //透明度・明るさの寄り方
	static constexpr float kHopHeight = 10.0f;      //話し手になった瞬間に跳ねる高さ
	static constexpr float kHopSeconds = 0.2f;      //跳ねの長さ

	//----- 【St7 骨の立ち絵】 -----
	//骨で描く立ち絵1人分（その子が初めて立った時に読む。骨組みが無い子は tried だけ立てて、以後はドット絵）
	struct BonePortrait
	{
		BoneSkeleton skeleton;    //骨組み（<キャラ名>.psd・_Rig.json。ステージと同じ物）
		BoneMotionSet motions;    //動き（<キャラ名>_Motion.json の Talk_<名前>）
		std::string talk = kDefaultTalk; //今の会話の動きの名前
		std::chrono::steady_clock::time_point start; //今の動きを始めた時刻
		//【会話の文字送り】動きの時計（start・nextBlink）を、初めて描いた時に始めたか
		//（先読みしても、入ってきた時の見た目＝動きの頭・最初のまばたきまでの間を、今と同じにする）
		bool clockStarted = false;

		//【口パク・まばたき】
		std::vector<std::string> mouthSlots; //口の枠（名前が "_mouth" で終わる枠）
		std::vector<std::string> eyeSlots;   //目の枠（"_eye_Front"・"_eye_Back" で終わる枠）
		std::chrono::steady_clock::time_point nextBlink;  //次にまばたきする時刻
		std::chrono::steady_clock::time_point blinkUntil; //まばたきを終える時刻
	};

	//【口パク・まばたき】その子の顔（口・目）を、今の時刻で決める（talking：この子が話していて、文字が送られている途中か）
	void UpdateFace(BonePortrait& p, bool talking, bool facingRight);

	//【口パク・まばたき】話し手の文字が送られている途中か（シーンが毎フレーム渡す）
	bool m_speakerTyping = false;

	//【口パク・まばたき】まばたきの間隔を散らす乱数
	std::mt19937 m_rng{ std::random_device{}() };

	//【口パク・まばたき】数値（例。見た目合わせで決める）
	static constexpr int kBlinkMinMs = 2500;   //まばたきの間隔の最短（ミリ秒）
	static constexpr int kBlinkMaxMs = 5500;   //まばたきの間隔の最長
	static constexpr int kBlinkLengthMs = 120; //目を閉じている長さ（約7フレーム）
	static constexpr int kMouthFlipMs = 110;   //口を開け閉めする間隔（文字送りの速さに近い）
	static constexpr float kBlinkSquash = 0.15f; //閉じた目の絵が無い子の、仮のまばたき（目の枠の縦の大きさ）

	//その子の骨の立ち絵（初めてなら読む。骨組みが無ければ nullptr）
	BonePortrait* GetBonePortrait(Character::CharactersID chara);

	//【会話の文字送り】動きの時計とまばたきの最初の時刻を、今から始める（初めて描いた時に DrawPortrait() から呼ぶ）
	void StartPortraitClock(BonePortrait& p);

	//その子の会話の動きを替える（同じ名前なら、続きから動かす）
	void SetTalkMotion(Character::CharactersID chara, const std::string& talk);

	//今の動き：名前の動き → Normal → Idle の順に探す（無ければ nullptr＝止まった形）
	static const BoneMotion* ResolveTalkMotion(const BonePortrait& p);

	//骨の立ち絵（キャラ番号 → 中身。nullptr＝骨組みが無い子＝もう探さない）
	std::map<int, std::unique_ptr<BonePortrait>> m_bonePortraits;

	//表情の指定が無い時の会話の動き
	static constexpr const char* kDefaultTalk = "Normal";

	//左右の並び（先頭ほど中央寄り＝手前）
	std::array<std::vector<Character::CharactersID>, 2> m_sides{};

	//今話している子（m_hasActive が false なら誰も話していない＝ナレーション）
	bool m_hasActive = false;
	Character::CharactersID m_active = Character::NOIR;

	//最後に話した子が立っていた側（次の新しい話し手を反対側に入れるため。-1＝まだ）
	int m_lastSpeakerSide = -1;

	//一度でも立ち絵に使った子（End() で見た目を戻すため）
	std::set<int> m_touched;

	//背景の板と、今の画像のファイル名
	cls_Object m_background;
	std::string m_backgroundName;
	bool m_backgroundLoaded = false;

	//会話中か
	bool m_begun = false;

	//【St7】暗転の黒い板（白い板を黒く塗り、透明度で暗さを出す）
	cls_Object m_fadePanel;
	bool m_fadePanelLoaded = false;

	//既定の背景（会話の JSON で指定が無い時）
	static constexpr const char* kDefaultBackground = "Pier-in-a-port-town1.jpg";

	//立ち絵の拡大率（整数にしてドットの粒をそろえる。96x192 → 288x576）
	static constexpr float kPortraitScale = 3.0f;

	//立ち絵の位置（画面の中心が原点・上が＋。数値は例。見た目合わせで決める）
	static constexpr float kSideCenterX = 480.0f; //片側の並びの真ん中（中心からの距離）
	static constexpr float kMemberStepX = 180.0f; //並んだ子どうしの間隔
	static constexpr float kPortraitY = -160.0f;  //足元は会話ウィンドウの裏に隠れる高さ

	//聞いている子の暗さ（1.0＝そのまま）
	static constexpr float kListenerBrightness = 0.45f;
};
