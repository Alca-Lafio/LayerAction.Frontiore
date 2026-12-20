
#include "../../headerFolder/mainHeader/PlayableCharacter.h"
#include "../../headerFolder/mainHeader/RootGameData.h" //RootGameData::charaData、RootGameData::playableDataを使うために必要
#include "../../headerFolder/System/constantFile.h" //GRID_CELL_SIZE、PLAYER_FOOT_ALIGN_OFFSET_Yを使うために必要
#include "../../headerFolder/System/ConsoleLogger.h" //【AL-6 13A2】1枚絵の読み込み失敗のログに使う
#include "../../headerFolder/System/Renderer.h" //【AL-7 A1】左向きの反転で、裏面カリングを切り替えるために必要
#include "../../headerFolder/System/Texture.h" //【AL-7 A1】GetImagePixelSize()（シートの画像の大きさ・あるかの確認）を使うために必要

#include "../../headerFolder/mainHeader/TuningParamRegistration.h" //【AL-7 A1】GetCharaKeyName()（ログに出すキャラ名）を使うために必要

#include <unordered_set> //【AL-7 A1】読み込みに失敗したシートのパスを覚えておく（同じパスで何度もログを出さない）ために必要
#include <cmath>         //【全アニメーション-1】std::fabs（横の速さの大きさ）を使うために必要

//【骨アニメ-1】骨で描くか（Debug の F4 で切り替える。初期値は切）
bool PlayableCharacter::s_drawWithBones = false;

//【骨アニメ-3a】エディタのプレビュー（エディタが開いている間だけ active）
PlayableCharacter::BonePreview PlayableCharacter::s_bonePreview;

namespace
{
	//【全アニメーション-1】左右の入力の大きさがこれより大きければ「進もうとしている」
	//キーボードの入力は -1・0・1 のどれかなので、浮動小数の誤差を避けるためだけの値（将来スティックの遊びにも使える）
	constexpr float MOVE_INPUT_EPSILON = 0.01f;

	//【髪の揺れの時計】固定ステップ1回の秒数（FPSController の固定ステップ 1/60 秒と同じ値）
	constexpr float SWAY_STEP_SECONDS = 1.0f / 60.0f;

	//【まばたき】数値（例。会話の立ち絵の 2.5〜5.5秒・120ミリ秒に合わせた。見た目合わせで決める）
	constexpr int BLINK_WAIT_MIN_FRAMES = 150;  //まばたきの間隔の最短（フレーム。2.5秒）
	constexpr int BLINK_WAIT_MAX_FRAMES = 330;  //まばたきの間隔の最長（フレーム。5.5秒）
	constexpr int BLINK_CLOSE_FRAMES = 7;       //目を閉じている長さ（フレーム。約120ミリ秒）
	constexpr float BLINK_SQUASH = 0.15f;       //閉じた目の絵が無い子の、仮のまばたき（目の枠の縦の大きさ）
}

void PlayableCharacter::Init(Character::CharactersID charaID, Vector3 startPos) {

	//自分がどのキャラかを覚えておく
	m_charaID = charaID;

	//RootGameData側に用意済みの、このキャラのデフォルトデータを取得する
	const CharacterPlayableData& data = RootGameData::playableData[static_cast<size_t>(charaID)];

	//物理・攻撃周りをPlayerActorへ委譲して初期化する
	m_playerActor.Init(startPos, data);

	//【AL-6 13A1】絵の読み込みは LoadCharacterImages() へ切り出した（キャラ切替と共通にするため。中身は今まで通り）
	LoadCharacterImages(charaID, data);
}

void PlayableCharacter::SwitchCharacter(Character::CharactersID charaID) {
	//【AL-6 13A1】キャラ切替：今の絵を後始末してから、新しいキャラの絵を読み込む（Uninit() → Init() の絵の部分だけ）
	ReleaseCharacterImages();

	//自分がどのキャラかを覚え直す
	m_charaID = charaID;

	//新しいキャラのデータ（RootGameData側に用意済み）
	const CharacterPlayableData& data = RootGameData::playableData[static_cast<size_t>(charaID)];

	//物理・攻撃はキャラデータだけを付け替える（位置・レイヤー・depth・クールダウン・ゲージは残す）
	m_playerActor.SwitchCharacterData(data);

	//新しいキャラの絵を読み込む
	LoadCharacterImages(charaID, data);
}

void PlayableCharacter::LoadCharacterImages(Character::CharactersID charaID, const CharacterPlayableData& data) {
	//見た目（立ち絵）は、既にRootGameData::Init()内でInit済みのCharacterを指すだけ（新規Initはしない）
	m_character = &RootGameData::charaData[static_cast<size_t>(charaID)];

	//【第16週-M2】プレイヤーの立ち絵は、板の見せ方B（足元を軸にカメラへ起こす）を希望する（F8で B を選んだ時だけ起きる）
	//Init()・SwitchCharacter() はどちらもここを通るので、キャラを切り替えても印は付く
	m_character->SetWantsBillboard(true);

	//【AL-1 Act0】足元合わせオフセットはコピーしない（Draw()で元データから読む）

	//【AL-7 A1】このキャラのアニメーションが使うシートを読み込む（使われていなかった actionSprites のループは置き換えた）
	LoadAnimationSheets(charaID);

	//【骨アニメ-1】骨組みを読む（書き出しが無い子は読めないだけで、今まで通り）
	m_boneSkeleton.Load(GetCharaKeyName(charaID));

	//【骨アニメ-2】動きを読む（無い・壊れている時は空＝止まった形）
	m_boneMotions.Load(GetCharaKeyName(charaID));

	//【まばたき】目の枠を名前で集める（会話の立ち絵と同じ探し方）。キャラ切替でも集め直す
	m_eyeSlots = m_boneSkeleton.FindSlotKeys("_eye_Front");
	for (const std::string& key : m_boneSkeleton.FindSlotKeys("_eye_Back")) m_eyeSlots.push_back(key);
	//最初のまばたきまでの時間も散らす（目を開けた状態から始める）
	m_blinkWaitFrames = std::uniform_int_distribution<int>(30, BLINK_WAIT_MAX_FRAMES)(m_blinkRng);
	m_blinkCloseFrames = 0;

	//必殺技イラストを初期化する（画像パスが未設定の場合はスキップする。分割不要のため常に1,1）
	if (!data.ougiImagePath.empty()) {
		m_ougiIllustration.Init(data.ougiImagePath, 1, 1);
		//バグ修正：このtrue代入が抜けていたため、Uninit()時にm_ougiIllustrationが
		//後始末されないリソースリークになっていた（8A1で発生・8A2で発見・修正）
		m_hasOugiIllustration = true;

		//【AL-6 13A2】読み込みに失敗したら（画像が無い）ログを1回出す（表示は仮の帯になる）
		if (m_ougiIllustration.GetTextureSRV() == nullptr) {
			ConsoleLogger::LogF("[PlayableCharacter] 必殺技の1枚絵の読み込みに失敗しました（パス={}）。仮の帯を出します", data.ougiImagePath);
		}
	}
}

void PlayableCharacter::LoadAnimationSheets(Character::CharactersID charaID) {
	//このキャラのアニメーションの表（起動時・A2の読み直しで読んだもの）
	const AnimationSet& animationSet = RootGameData::animationSets[static_cast<size_t>(charaID)];

	//読み込みに失敗したパス（同じパスを使うアニメーションが複数あっても、試すのもログも1回だけにする）
	std::unordered_set<std::string> failedPaths;

	for (const AnimationClip& clip : animationSet.clips) {
		const ActionSpriteData& sheetData = clip.sheet;

		//前に失敗したパスは試さない（ログも出さない）
		//（contains()：その鍵が入っているかを true/false で返す。C++20 で足された関数。前は count() != 0 と書いていた）
		if (failedPaths.contains(sheetData.imagePath)) {
			continue;
		}

		//同じパスのシートは1回だけ読む
		auto found = m_animationSheets.find(sheetData.imagePath);
		if (found != m_animationSheets.end()) {
			//同じパスで分割数が違う指定は約束事の外：最初の指定で読んだまま使い、ログを出す
			if (found->second.splitX != sheetData.splitX || found->second.splitY != sheetData.splitY) {
				ConsoleLogger::LogF("[Animation] {} の {}段目：シート {} の分割数（{}×{}）が、先に読んだ指定（{}×{}）と違います。先の指定で使います",
					GetAnimationClipKeyName(clip), clip.step, sheetData.imagePath, //【全アニメーション-1】状態の件も名前が出るように
					sheetData.splitX, sheetData.splitY, found->second.splitX, found->second.splitY);
			}
			continue;
		}

		//画像の大きさを先に読む（ヘッダーだけ読む軽い関数。読めなければ、ファイルが無いか画像ではない）
		//★cls_Object::Init() は読み込みに失敗するとダイアログを出すので、先にここで確かめてログだけにする★
		int pixelWidth = -1;
		int pixelHeight = -1;
		if (!GetImagePixelSize(sheetData.imagePath, pixelWidth, pixelHeight)) {
			ConsoleLogger::LogF("[Animation] シート {} が読めません（ファイルが無いか、画像ではありません）。このシートを使うアニメーションは無し扱いにします", sheetData.imagePath);
			failedPaths.insert(sheetData.imagePath);
			continue;
		}

		//表に場所を作ってから、その場で板を作る（cls_Object を後からコピーしないため）
		//try_emplace：鍵が無ければ、中身を既定の形で作って入れる。返り値は「入った場所」と「新しく入れたか」の組
		AnimationSheet& sheet = m_animationSheets.try_emplace(sheetData.imagePath).first->second;
		const HRESULT hr = sheet.object.Init(sheetData.imagePath, sheetData.splitX, sheetData.splitY);
		if (FAILED(hr) || sheet.object.GetTextureSRV() == nullptr) {
			//作りかけの板を後始末して、表から外す
			sheet.object.Uninit();
			m_animationSheets.erase(sheetData.imagePath);
			ConsoleLogger::LogF("[Animation] シート {} の読み込みに失敗しました。このシートを使うアニメーションは無し扱いにします", sheetData.imagePath);
			failedPaths.insert(sheetData.imagePath);
			continue;
		}

		//【第16週-M2】アニメーションのコマも、立ち絵と同じく板の見せ方Bを希望する（攻撃アニメ中も起きているように）
		//ReloadAnimationSheets() もここを通るので、読み直しても印は付く
		sheet.object.SetWantsBillboard(true);

		//読み込んだ時の分割数・画像の大きさを覚える（描く時のコマの大きさに使う）
		sheet.splitX = sheetData.splitX;
		sheet.splitY = sheetData.splitY;
		sheet.pixelWidth = pixelWidth;
		sheet.pixelHeight = pixelHeight;
	}

	//読み込んだシートの数をログに出す（確かめ用。アニメーションが無いキャラは出さない）
	if (!animationSet.clips.empty()) {
		ConsoleLogger::LogF("[Animation] {} のシートを {}枚 読み込みました（アニメーション {}件）",
			GetCharaKeyName(charaID), m_animationSheets.size(), animationSet.clips.size());
	}
}

void PlayableCharacter::ReleaseAnimationSheets(void) {
	//シートの板を全部後始末してから、表自体も空にする
	//（構造化束縛 [path, sheet]：対応表の1組を「鍵」と「中身」に分けて受け取る書き方。C++17から）
	for (auto& [path, sheet] : m_animationSheets) {
		sheet.object.Uninit();
	}
	m_animationSheets.clear();
}

void PlayableCharacter::ReloadAnimationSheets(void) {
	//【AL-7 A2】今のシートを後始末して、今のキャラのアニメーションの表から読み直す
	//（ファイルの読み直しの後に呼ぶ。シートのパス・分割数が変わっていても、新しい指定で読み込まれる）
	ReleaseAnimationSheets();
	LoadAnimationSheets(m_charaID);
}

bool PlayableCharacter::HasOugiIllustration(void) const {
	//【AL-6 13A2】初期化していて、画像が読み込めている時だけ
	return m_hasOugiIllustration && m_ougiIllustration.GetTextureSRV() != nullptr;
}

void PlayableCharacter::DrawOugiIllustration(Vector3 pixelPos, Vector3 pixelSize) {
	//【AL-6 13A2】読み込めていなければ何もしない（呼ぶ側が仮の帯を描く）
	if (!HasOugiIllustration()) {
		return;
	}
	m_ougiIllustration.SetPos(pixelPos);
	m_ougiIllustration.SetSize(pixelSize);
	m_ougiIllustration.Draw();
}

void PlayableCharacter::Uninit(void) {
	//【AL-6 13A1】中身は ReleaseCharacterImages() へ切り出した（キャラ切替と共通にするため）
	ReleaseCharacterImages();
}

void PlayableCharacter::ReleaseCharacterImages(void) {
	//自分が新規に所有しているものだけ後始末する
	//m_characterはRootGameData::charaData側の持ち物（参照しているだけ）のため、ここではUninitしない
	//【AL-7 A1】アニメーションのシートの板を後始末する（A2の読み直しと共通にするため、関数に分けた）
	ReleaseAnimationSheets();

	//【骨アニメ-1】骨組みの画像・板を手放す（キャラ切替・終了。デバイスが消える前に呼ばれる）
	m_boneSkeleton.Release();

	if (m_hasOugiIllustration) {
		m_ougiIllustration.Uninit();
		//【AL-6 13A1】後始末したので印を下ろす（キャラ切替で、パスが空のキャラへ替えた後に二重に後始末しないため）
		m_hasOugiIllustration = false;
	}
}

void PlayableCharacter::Update(float deltaTime, std::vector<EnemyActor>& enemies, std::vector<StageGimmickData>& gimmicks, ProjectileManager& projectileManager) {
	//物理・攻撃の更新をPlayerActorへそのまま委譲する
	m_playerActor.Update(deltaTime, enemies, gimmicks, projectileManager);
}

void PlayableCharacter::UpdateVisualState(void) {
	//【全アニメーション-1】このステップの見た目の状態を決める
	const PlayerVisualState next = DecideVisualState();

	//【髪の揺れの時計】ゲームが1ステップ進んだ（Draw() で、この数の分だけ揺れを進める）
	++m_swayPendingSteps;

	//【まばたき】まばたきもゲームの時計で進める（局所ストップ・全体ストップ中は、この関数が呼ばれないので目も止まる）
	UpdateBlink();

	//覚えた入力はこのステップで使い終わったので0に戻す
	//（レイヤー間移動中など、MoveHorizontal() が呼ばれないステップに古い入力が残らないように）
	m_moveInputDirection = 0.0f;

	//状態が変わった：入れ替えて、フレーム数を0から数え直す（歩き始めは最初のコマから）
	if (next != m_visualState) {
		m_visualState = next;
		m_visualStateFrameCount = 0;
		return;
	}

	//同じ状態のまま：1増やす
	++m_visualStateFrameCount;
}

void PlayableCharacter::UpdateBlink(void) {
	//【まばたき】目の枠が無い子（骨組みが無い・目の枠が無い）は何もしない
	if (m_eyeSlots.empty()) {
		return;
	}

	//閉じている間：残りを減らす（0になったら開く）
	if (m_blinkCloseFrames > 0) {
		--m_blinkCloseFrames;
		return;
	}

	//開いている間：次のまばたきまでの残りを減らし、0になったら閉じて、次の間隔を散らして決める
	if (--m_blinkWaitFrames <= 0) {
		m_blinkCloseFrames = BLINK_CLOSE_FRAMES;
		m_blinkWaitFrames = std::uniform_int_distribution<int>(BLINK_WAIT_MIN_FRAMES, BLINK_WAIT_MAX_FRAMES)(m_blinkRng);
	}
}

PlayerVisualState PlayableCharacter::DecideVisualState(void) const {
	//【全アニメーション-1】上から順に見て、1つでも当てはまったら立ち絵（None）。最後まで来たら歩き

	//レイヤー間移動中（スライド・チェイスの移動中）：消えている。到着した時に歩きの途中のコマから始まらないように None にする
	if (m_playerActor.IsInLayerTransition()) {
		return PlayerVisualState::None;
	}
	//アクションを実行している（攻撃の踏み込み・必殺技の余韻）：攻撃のアニメが無いキャラが、踏み込みで歩きの絵にならないように
	if (m_playerActor.GetExecutingKind() != PlayerActionKind::None) {
		return PlayerVisualState::None;
	}
	//空中（ジャンプ・落下）：今は立ち絵でつなぐ（将来は JumpUp・Fall の状態）
	if (!m_playerActor.IsGrounded()) {
		return PlayerVisualState::None;
	}
	//左右キーを押していない（手を離した・動く床で運ばれているだけ）
	//【全アニメーション-1・実機確認で変更 2026/11/14】横の速さではなく入力で見る
	//（速さで見ると、壁に押し当てた時に立ち絵になり、床の継ぎ目で速さが一瞬0になると立ち絵が挟まってガタガタした）
	if (std::fabs(m_moveInputDirection) <= MOVE_INPUT_EPSILON) {
		return PlayerVisualState::None;
	}
	//接地して、左右キーを押している
	return PlayerVisualState::Walk;
}

void PlayableCharacter::Draw(void) {

	//【AL-5 11A2】レイヤー間移動中は描かない（消えている。消える・現れる瞬間の演出は StageData が再生する）
	if (m_playerActor.IsInLayerTransition()) {
		return;
	}

	//向きをPlayerActorから取得する
	bool isFacingRight = m_playerActor.IsFacingRight();

	//【第17週-追加】描く位置の計算は CalcDrawPixelPos() へ移した（シースルーの穴の中心と同じ計算を使うため。値は今までと同じ）
	const Vector3 playerPixelPos = CalcDrawPixelPos();

	//【骨アニメ-1・2】骨で描く（F4 で入の時・骨組みがある子だけ）：段・状態の動きがあれば動かし、無ければ止まった姿
	//足元（root）は、立ち絵の板の下端（板の中心から、元の大きさの半分だけ下）
	//★コマ送りより先に試す★（F4 入の時は、骨組みがある子は、動きの無い段・状態も止まった姿の骨で描いて見比べる）
	//【骨アニメ-4】今の段・状態に骨アニメがあれば、F4 が切でも骨で描く（無ければ今まで通りのコマ送り・立ち絵）
	int selectedFrame = 0;
	const BoneMotion* selectedMotion = (m_boneSkeleton.IsLoaded() && m_character != nullptr) ? SelectBoneMotion(selectedFrame) : nullptr;
	if ((s_drawWithBones || s_bonePreview.active || selectedMotion != nullptr) && m_boneSkeleton.IsLoaded() && m_character != nullptr) {
		Vector3 footPos = playerPixelPos;
		footPos.y -= m_character->GetDefaultSize().y * 0.5f;
		int elapsedFrame = selectedFrame;
		const BoneMotion* motion = selectedMotion;
		if (s_bonePreview.active) {
			//【骨アニメ-3a】エディタのプレビュー：エディタが選んだ動きとフレーム（番号が範囲外なら止まった形）
			const int index = s_bonePreview.motionIndex;
			motion = nullptr;
			if (index >= 0 && index < static_cast<int>(m_boneMotions.motions.size())) motion = &m_boneMotions.motions[index];
			elapsedFrame = s_bonePreview.frame;

			//【骨アニメ-追加②】エディタで隠した枠を、描く間だけ隠す（★最後に必ず空に戻す★）
			m_boneSkeleton.SetSlotHidden(s_bonePreview.hiddenSlots);

			//【骨アニメ-3b】オニオンスキン：前のフレームの姿を赤み、後ろのフレームの姿を青みで薄く先に描く（今の姿はその上に描く）
			//（【課題】落ち影：薄い姿（α 0.35）は、影の描き込みのアルファテストで捨てられるので影にならない）
			//【骨アニメ-追加②】「絵」を切っている時は描かない
			if (s_bonePreview.showImages && s_bonePreview.onionPrevFrame >= 0) {
				m_boneSkeleton.Draw(footPos, isFacingRight, 1.0f, Vector4{ 1.0f, 0.55f, 0.55f, 0.35f }, motion, s_bonePreview.onionPrevFrame);
			}
			if (s_bonePreview.showImages && s_bonePreview.onionNextFrame >= 0) {
				m_boneSkeleton.Draw(footPos, isFacingRight, 1.0f, Vector4{ 0.55f, 0.75f, 1.0f, 0.35f }, motion, s_bonePreview.onionNextFrame);
			}
		}
		//【課題】落ち影：揺れものは1フレームに1回だけ進める（影の描き込みでも Draw() が呼ばれるので、そこでは進めない。進めると揺れが2倍速になる）
		//（【骨アニメ-追加②】絵を描かない時も進める。止めると、絵を出し直した時に揺れが一気に動くため）
		if (!Renderer::IsShadowPass()) {
			if (s_bonePreview.active) {
				//エディタのプレビュー：今まで通り実時間で進める（一時停止中もプレビューの揺れを見られるように）
				m_boneSkeleton.StepSway(footPos, isFacingRight, 1.0f, motion, elapsedFrame); //【骨アニメ-3c】揺れもの（走る・跳ぶ・攻撃の勢いで髪・裾が遅れて揺れる）
				m_swayPendingSteps = 0; //プレビューの間に溜まった分は捨てる（戻った時に一度に進めない）
			}
			else if (m_swayPendingSteps > 0) {
				//【髪の揺れの時計】ゲーム本編：体が動いた固定ステップの分だけ、その秒数で進める
				//（実時間で進めると、固定ステップが0回・2回のフレームで根元の速さが 0・2倍に見え、髪が蹴られてびくびくする）
				//ゲームが進まなかったフレーム（固定ステップ0回・ヒットストップ中）は揺れも進めない＝体と一緒に止まる
				m_boneSkeleton.StepSway(footPos, isFacingRight, 1.0f, motion, elapsedFrame, m_swayPendingSteps * SWAY_STEP_SECONDS);
				m_swayPendingSteps = 0;
			}
		}

		//【まばたき】目を閉じている間だけ、目の枠を閉じた目の絵（"@close"）に差し替える。絵が無い子は縦につぶす（会話の立ち絵と同じ見せ方）
		//毎回いったん全部やめてから決める（影の描き込みと本番の描画のどちらも、同じ顔で描く）。エディタのプレビュー中は瞬かない
		m_boneSkeleton.ClearSlotOverrides();
		if (!s_bonePreview.active && m_blinkCloseFrames > 0) {
			for (const std::string& eye : m_eyeSlots) {
				const std::string closed = eye + "@close"; //閉じた目の差分の絵の名前
				if (m_boneSkeleton.HasAttachment(eye, closed, isFacingRight)) m_boneSkeleton.SetSlotOverride(eye, closed);
				else m_boneSkeleton.SetSlotSquash(eye, BLINK_SQUASH);
			}
		}
		//【骨アニメ-追加②】プレビュー中は、「絵」の切り替えと「絵の濃さ」を今の姿に当てる（プレビューでない時は今まで通り）
		const bool drawImage = !s_bonePreview.active || s_bonePreview.showImages;
		const float imageAlpha = s_bonePreview.active ? s_bonePreview.imageAlpha : 1.0f;
		if (drawImage) {
			m_boneSkeleton.Draw(footPos, isFacingRight, 1.0f, Vector4{ 1.0f, 1.0f, 1.0f, imageAlpha }, motion, elapsedFrame);
		}
		//【骨アニメ-追加②】隠す一覧を空に戻す（ゲーム本番の描画に残さない）
		if (s_bonePreview.active) m_boneSkeleton.ClearSlotHidden();
		return;
	}

	//【AL-7 A1】実行中の段にアニメーションがあれば、そのコマを描いて終わる（使われていなかった actionSprites の分岐は置き換えた）
	if (DrawAnimationFrame(playerPixelPos, isFacingRight)) {
		return;
	}

	//【全アニメーション-1】段を持つアクションで描かなかった時、見た目の状態（歩き等）にアニメーションがあれば、そのコマを描いて終わる
	if (DrawVisualStateFrame(playerPixelPos, isFacingRight)) {
		return;
	}

	if (m_character != nullptr) {
		//【AL-7 A1】アニメーションで描かなかった時（段を持つアクション以外・アニメーションが無い）は、既存の立ち絵で描画する
		m_character->SetPos(playerPixelPos);
		m_character->SetDirection(isFacingRight);
		m_character->Draw();
	}
}

//【骨アニメ-2】骨で描く時の動きと経過フレームを選ぶ
//時計は今のコマ送りと同じ（専用のタイマーを持たない）：段の動き → 段の経過フレーム（ヒットストップで止まる）、
//見た目の状態の動き・Idle → 状態に入ってからのフレーム数
const BoneMotion* PlayableCharacter::SelectBoneMotion(int& outElapsedFrame) const {
	outElapsedFrame = 0;

	//① 実行中の段（通常攻撃・スマッシュ・チェイス）
	const PlayerActionKind kind = m_playerActor.GetExecutingKind();
	int step = -1;
	if (kind == PlayerActionKind::NormalAttack) step = m_playerActor.GetCurrentComboStep();
	else if (kind == PlayerActionKind::Smash || kind == PlayerActionKind::Chase) step = 0;
	if (step >= 0) {
		if (const BoneMotion* m = m_boneMotions.FindAction(kind, step)) {
			outElapsedFrame = m_playerActor.GetCurrentStepFrameCount();
			return m;
		}
	}

	//② 見た目の状態（歩き等）
	if (const BoneMotion* m = m_boneMotions.FindVisual(m_visualState)) {
		outElapsedFrame = m_visualStateFrameCount;
		return m;
	}

	//③ 止まっている時（骨アニメだけの Idle）。状態が何も無い時だけ
	if (m_visualState == PlayerVisualState::None && kind == PlayerActionKind::None) {
		if (const BoneMotion* m = m_boneMotions.FindIdle()) {
			outElapsedFrame = m_visualStateFrameCount;
			return m;
		}
	}
	return nullptr;
}

//【第17週-追加】描く時の位置（ピクセル。Zは描画Z）を返す（Draw() の中の計算をそのまま移した。値は今までと同じ）
Vector3 PlayableCharacter::CalcDrawPixelPos(void) const {

	//抽象単位の座標をPlayerActorから取得する
	Vector3 playerAbstractPos = m_playerActor.GetPos();

	//【第13週-M2】プレイヤーの描画Zを SlotToWorldZ() ベースへ置き換えた
	//【第16週-M2】W/Sのdepth移動の見た目のずれを足す（補間していない時は0。立ち絵・アニメのコマのどちらもこのZを使う）
	const float playerDrawZ =
		SlotToWorldZ(m_playerActor.GetLayerID(), m_playerActor.GetDepthID())
		+ m_playerActor.GetDepthVisualOffsetZ()
		+ DRAW_OFFSET_Z_PLAYER;

	//【AL-1 Act0】このキャラ専用の足元合わせオフセットを、描画の時に元データから読む
	const float footAlignOffsetY = RootGameData::playableData[static_cast<size_t>(m_charaID)].footAlignOffsetY;

	//ピクセル単位に変換する（sceneMainGame::PlayerDrawと同じ計算式）
	Vector3 playerPixelPos = MakeFloat3(
		playerAbstractPos.x * GRID_CELL_SIZE,
		playerAbstractPos.y * GRID_CELL_SIZE + footAlignOffsetY, //旧：+ PLAYER_FOOT_ALIGN_OFFSET_Y
		playerDrawZ
	);
	playerPixelPos.y += 2.0f;

	return playerPixelPos;
}

bool PlayableCharacter::DrawAnimationFrame(Vector3 standPixelPos, bool isFacingRight) {
	//----- 実行中のアクションの種類・段番号を決める -----
	//段を持つアクション（通常攻撃・スマッシュ・チェイス）だけ。それ以外（何もしていない・余韻中等）は立ち絵
	//※スライド中・チェイスの移動中は、Draw() の先頭で return しているので、ここまで来ない
	const PlayerActionKind kind = m_playerActor.GetExecutingKind();
	int step = 0;
	switch (kind) {
	case PlayerActionKind::NormalAttack:
		step = m_playerActor.GetCurrentComboStep(); //通常攻撃は今の段番号
		break;
	case PlayerActionKind::Smash:
	case PlayerActionKind::Chase:
		step = 0; //スマッシュ・チェイスの段は0だけ
		break;
	default:
		return false;
	}
	if (step < 0) {
		return false;
	}

	//----- アニメーションを引く（★描く時に毎回表を引く★：A2での編集がその場で効く） -----
	const AnimationClip* clip = RootGameData::animationSets[static_cast<size_t>(m_charaID)].Find(kind, step);
	if (clip == nullptr || clip->frames.empty()) {
		return false; //この段にはアニメーションが無い（今まで通りの立ち絵）
	}

	//----- コマを選ぶ時計：段の経過フレーム -----
	//経過フレームは判定と同じ時計（専用のタイマーを持たない）。ヒットストップ中は進まないので、コマも止まる
	//段が縮んでコマの列の方が長い時は、最後に届いたコマのまま（段が終われば立ち絵に戻る）
	//【全アニメーション-1】ここから先（シートを引いて描く所）は、見た目の状態と共通の DrawClipFrame() へ切り出した
	return DrawClipFrame(*clip, m_playerActor.GetCurrentStepFrameCount(), standPixelPos, isFacingRight);
}

bool PlayableCharacter::DrawVisualStateFrame(Vector3 standPixelPos, bool isFacingRight) {
	//【全アニメーション-1】状態のアニメーションを描かない状態（立ち絵）
	if (m_visualState == PlayerVisualState::None) {
		return false;
	}

	//----- アニメーションを引く（★描く時に毎回表を引く★：Act17の窓の読み直しがその場で効く） -----
	const AnimationClip* clip = RootGameData::animationSets[static_cast<size_t>(m_charaID)].FindVisual(m_visualState);
	if (clip == nullptr || clip->frames.empty()) {
		return false; //この状態にはアニメーションが無い（今まで通りの立ち絵。下の状態へは落とさない）
	}

	//----- コマを選ぶ時計：状態に入ってからのフレーム数（ループなら1周の中のフレームに畳む） -----
	const int elapsedFrame = ResolveAnimationElapsedFrame(*clip, m_visualStateFrameCount);
	return DrawClipFrame(*clip, elapsedFrame, standPixelPos, isFacingRight);
}

bool PlayableCharacter::DrawClipFrame(const AnimationClip& clip, int elapsedFrame, Vector3 standPixelPos, bool isFacingRight) {
	//シートの板（読み込みに失敗したシートは表に無い＝無し扱い）
	auto found = m_animationSheets.find(clip.sheet.imagePath);
	if (found == m_animationSheets.end()) {
		return false;
	}
	AnimationSheet& sheet = found->second;

	//----- コマを選ぶ：経過フレーム以下で一番大きい start のコマ -----
	//最初の start より前（最初の start が0でない時）は、最初のコマを使う
	//【AL-7 A2】選び方は、P1のコマの帯・プレビュー再生と同じ共通の関数（SelectAnimationFrame()）にした
	const AnimationFrame* frame = SelectAnimationFrame(clip, elapsedFrame);
	if (frame == nullptr) {
		return false; //コマが無い（呼ぶ側で確かめているが、念のための守り）
	}

	//----- 【全アニメーション-1】向きの描き分けを決める -----
	//読み込みで直しているが、実際に読み込んだ板の縦の分割数が奇数なら2行1組を作れないので、反転として描く
	//（同じパスを分割数違いで指定した時は、先に読んだ分割数の板になるため）
	AnimationFacing facing = clip.facing;
	if (facing == AnimationFacing::Rows && sheet.splitY % 2 != 0) {
		facing = AnimationFacing::Flip;
	}

	//----- コマの番号を確かめる（範囲外・負は0に補正してログ。1件につき1回） -----
	//範囲は、実際に読み込んだ板の分割数で決める（板の分割は読み込んだ時の数で固定のため）
	//【全アニメーション-1】2行1組は組ごとに1行分だけ数える（GetAnimationCellCount()）
	const int cellCount = GetAnimationCellCount(facing, sheet.splitX, sheet.splitY);
	const int cell = ResolveAnimationCell(frame->cell, cellCount);
	if (cell != frame->cell && !frame->invalidCellLogged) {
		ConsoleLogger::LogF("[Animation] {} の {} {}段目：start {} の cell {} が範囲外です（0〜{}）。0として描きます",
			GetCharaKeyName(m_charaID), GetAnimationClipKeyName(clip), clip.step, frame->start, frame->cell, cellCount - 1);
		frame->invalidCellLogged = true;
	}

	//----- コマの指定：列・行は共通の関数で求める（反転：AL-7のまま／2行1組：向きで行を選ぶ） -----
	int column = 0;
	int row = 0;
	GetAnimationCellColumnRow(facing, cell, sheet.splitX, isFacingRight, column, row);
	sheet.object.numU = static_cast<float>(column);
	sheet.object.numV = static_cast<float>(row);

	//----- 位置：立ち絵と同じ位置（足元合わせ済み）に、このアニメーションの足元のずれを足す -----
	Vector3 drawPos = standPixelPos;
	drawPos.y += clip.footOffsetY;

	//----- 大きさ：コマのピクセルの大きさ（シートの幅÷横の分割数、高さ÷縦の分割数）× 倍率 -----
	const float cellWidth = static_cast<float>(sheet.pixelWidth) / static_cast<float>(sheet.splitX) * clip.drawScale;
	const float cellHeight = static_cast<float>(sheet.pixelHeight) / static_cast<float>(sheet.splitY) * clip.drawScale;

	//----- 左右の向き：反転の時だけ、左向きは横の大きさを負にして反転する -----
	//【全アニメーション-1】2行1組は左向きの絵が別の行にあるので、反転しない（横の大きさは常に正）
	const bool shouldFlip = (facing == AnimationFacing::Flip) && !isFacingRight;
	sheet.object.SetPos(drawPos);
	sheet.object.SetSize(MakeFloat3(shouldFlip ? -cellWidth : cellWidth, cellHeight, 0.0f));

	if (!shouldFlip) {
		sheet.object.Draw();
	}
	else {
		//横の大きさを負にすると、頂点の並びの向きが逆になり「裏向き」と判断されて描かれない
		//★この描画の間だけ裏面カリングを切り、描いたらすぐ元に戻す★（戻さないとブロックの立方体の裏面まで描かれる）
		const CullMode previousCullMode = Renderer::GetCullMode(); //今の設定（通常は CullMode_Back）を覚える
		Renderer::SetCullMode(CullMode_None);
		sheet.object.Draw();
		Renderer::SetCullMode(previousCullMode);
	}
	return true;
}

Vector3 PlayableCharacter::GetPos(void) const {
	return m_playerActor.GetPos();
}

bool PlayableCharacter::IsFacingRight(void) const {
	return m_playerActor.IsFacingRight();
}

void PlayableCharacter::MoveHorizontal(float direction) {
	//【全アニメーション-1】見た目の状態（歩き）のために、このステップの入力を覚える（PlayerActor には持たせない）
	m_moveInputDirection = direction;
	m_playerActor.MoveHorizontal(direction);
}

void PlayableCharacter::Jump(void) {
	m_playerActor.Jump();
}

void PlayableCharacter::ReleaseJump(void) {
	m_playerActor.ReleaseJump();
}

LayerID PlayableCharacter::GetLayerID(void) const {
	return m_playerActor.GetLayerID();
}

DepthID PlayableCharacter::GetDepthID(void) const {
	return m_playerActor.GetDepthID();
}

Vector3 PlayableCharacter::GetSize(void) const {
	return m_playerActor.GetSize();
}

bool PlayableCharacter::IsGrounded(void) const {
	return m_playerActor.IsGrounded();
}

void PlayableCharacter::TakeDamage(float damage) {
	m_playerActor.TakeDamage(damage);
}

void PlayableCharacter::SetPos(Vector3 pos) {
	m_playerActor.SetPos(pos);
}

void PlayableCharacter::AttackInput(std::vector<EnemyActor>& enemies, std::vector<StageGimmickData>& gimmicks, ProjectileManager& projectileManager) {
	m_playerActor.AttackInput(enemies, gimmicks, projectileManager);
}

bool PlayableCharacter::IsDead(void) const {
	return m_playerActor.IsDead();
}

int PlayableCharacter::GetHP(void) const {
	return m_playerActor.GetHP();
}

int PlayableCharacter::GetMaxHP(void) const {
	return m_playerActor.GetMaxHP();
}

bool PlayableCharacter::TryGetCurrentAttackDebugHitbox(std::array<Vector2, 4>& outWorldPoints, int& outStepIndex) const {
	return m_playerActor.TryGetCurrentAttackDebugHitbox(outWorldPoints, outStepIndex);
}

PlayerActor& PlayableCharacter::GetPlayerActorRef(void) {
	return m_playerActor;
}

//【骨アニメ-3a】エディタが触る物を渡す（エディタは StageData・PlayerActor を知らない）
PlayableCharacter::BoneEditTarget PlayableCharacter::GetBoneEditTarget(void) {
	BoneEditTarget t;
	if (m_boneSkeleton.IsLoaded()) t.skeleton = &m_boneSkeleton;
	t.motions = &m_boneMotions;
	t.charaKey = GetCharaKeyName(m_charaID);
	t.facingRight = m_playerActor.IsFacingRight();
	t.charaIndex = static_cast<int>(m_charaID); //【骨アニメ-4】
	return t;
}
