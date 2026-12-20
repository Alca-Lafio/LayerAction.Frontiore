
#include "../../headerFolder/mainHeader/StageData.h"

#include <algorithm> //std::fillを使うために必要
#include <array>              //std::arrayを使うために必要（AttackHitboxDebugDraw内で使用）
#include "../../headerFolder/mainHeader/BlockData.h"     //get_vectorIndex()を使うために必要
#include "../../headerFolder/System/constantFile.h" //EDITOR_VECTOR_MAXSIZE・PANEL_PATHを使うために必要
#include "../../headerFolder/mainHeader/FileLoad.h" //LoadStageData・LoadStageResultを使うために必要
#include "../../headerFolder/System/ConsoleLogger.h" //ログ出力に使う
#include "../../headerFolder/mainHeader/Editor/GridSystem.h" //GridSystemを使うために必要
#include "../../headerFolder/mainHeader/RootGameData.h" //RootGameData::input（グローバル入力システム）を使うために必要
#include "../../headerFolder/System/StageJsonConverter.h" //ExportStageDataToDebugJson()を使うために必要
#include "../../headerFolder/System/ExternalTextureManager.h" //RootGameData::externalTexturesのメンバ関数を使うために必要（第10週-M2）

#include <utility> //std::move（第11週-M5：ロードした一時的な構造体からの入れ替え）を使うために必要
#include <cmath>   //【AL-3 10A3】std::abs（一番近い敵を探す時のX座標の差）を使うために必要
#include <format>  //【AL-5 11A2】std::format（スライド開始のログ）を使うために必要
#include <string>  //【AL-5 11A2】std::string（スライド開始のログ）を使うために必要
#include "../../headerFolder/System/HitboxCollision.h" //【AL-4 巻き込み】MakeQuadFromAABB()（飛んでいる敵の体を4点四角形にする）を使うために必要
#include "../../headerFolder/System/Renderer.h"        //【AL-6 13A2】GetPerspectiveProjectionMatrix()（必殺技の画面判定）を使うために必要
#include <DirectXMath.h>                               //【AL-6 13A2】XMVector4Transform（点に射影行列を掛ける）を使うために必要
#include "../../headerFolder/System/ShadowLight.h"     //【課題】落ち影：光の値・光のカメラの行列・Debug の窓
#include "../../headerFolder/System/SoundBank.h"       //【サウンドの仕組み】Debug の窓「開発用の調整」の「音」タブ
#include "../../headerFolder/System/ToolUi.h"          //【ツールの共通の土台】タブ付きの窓「開発用の調整」

//第11週-M5：Collision.hの枠ごとの形の配列の大きさと、対応表の配列の大きさが同じであることを確かめる
//（BuildTerrainList()へm_slotShapesをそのまま渡すため。片方を変えたら両方直すこと）
static_assert(TERRAIN_SLOT_SHAPE_COUNT == PALETTE_SLOT_ARRAY_SIZE, "枠ごとの形の配列の大きさは、対応表の配列の大きさと同じにすること");

void StageData::Init(void) {

	//ロードしたステージデータを入れる配列を、あらかじめ最大サイズで確保しておく
	vecBD_BlockDataList.resize(EDITOR_VECTOR_MAXSIZE);

	//地形ブロック表示用（デバッグ確認用。1個を使い回すスタンプ方式）
	Obj_TerrainPanel.Init(TERRAIN_BLOCK_PATH);

	//地形ブロック本体の立方体を初期化する（第13週-M1）
	Obj_TerrainCube.Init(TERRAIN_BLOCK_PATH);

	//背面法アウトラインの殻を初期化する（第13週-M1）
	//
	//★SetFlatVertexColor()はInit()より前に呼ぶこと★
	//頂点バッファはD3D11_USAGE_DEFAULT＋CPUAccessFlags=0で作るため、
	//作成後に中身を変更できない。Init()の中で頂点データが確定するので、
	//それより前に「陰影を無効にする」ことを伝えておく必要がある
	//
	//陰影入りの頂点バッファを殻に流用すると、
	//　最終色 ＝ 1.0 × 面ごとの明るさ × 定数バッファ色
	//となり、黒（定数バッファ0）なら結果が0なので偶然正しく動くが、
	//奥レイヤーのアウトラインを減衰色にするとき（M2）に
	//アウトラインの色が面ごとにバラバラになってしまう
	Obj_TerrainCubeOutline.SetFlatVertexColor(true);

	//【第13週-M3】12辺ラインを初期化する
	//テクスチャには PANEL_PATH（1×1・純白・不透明）を使う
	//線の色は定数バッファで決めるため、テクスチャは純白であればよい
	Obj_CubeWireframe.Init(PANEL_PATH);

	//テクスチャには既存のPANEL_PATH（1×1・純白・不透明）を使う
	//
	//★本体のテクスチャを使ってはいけない★
	//最終アルファ ＝ テクスチャのアルファ × 頂点のアルファ × 定数バッファのアルファ
	//であるため、テクスチャのアルファが0の場所には黒い殻も描かれない。
	//今のブロック画像は矩形いっぱいの不透明画像なので問題は出ないが、
	//第10週で外部PNGに対応すると、透明部分を持つ画像で輪郭が虫食いになる
	Obj_TerrainCubeOutline.Init(PANEL_PATH);

	//攻撃判定の可視化用（色は毎フレーム、段に応じてDraw側で切り替える）
	Obj_AttackHitboxPanel.Init(PANEL_PATH);

	//敵の当たり判定可視化用（色は敵ごと・ヒット状態に応じてDraw側で切り替える）
	Obj_EnemyHitboxPanel.Init(PANEL_PATH);

	//第8週-M5：ギミック表示用（色は種別・状態に応じてGimmickDraw側で切り替える）
	Obj_GimmickPanel.Init(PANEL_PATH);

	//【AL-2 ギミック描画の3D化】ギミック本体の立方体（白い画像に種類の色を掛けて描く。面ごとの陰影はブロックと同じく付ける）
	Obj_GimmickCube.Init(PANEL_PATH);

	//弾の見た目用画像を読み込んでおく
	projectileManager.Init();

	//【AL-3 10A1】仮の印を描く部品（演出の印・スマッシュの方向の印で共有）
	m_markDrawer.Init();

	//【AL-6 13A2】1枚絵が無い時の仮の帯（白の板に色を付けて、画面の中央を横切るように描く）
	Obj_OugiBand.Init(PANEL_PATH);

	//奥行き演出用の暗幕パネルは、プリセットに依存しない固定の見た目のため、ここで一度だけ初期化する
	Obj_BackgroundDepthOverlay.Init(PANEL_PATH);
	Obj_BackgroundDepthOverlay.SetPos(MakeFloat3(0.0f, 0.0f, 0.0f));
	Obj_BackgroundDepthOverlay.SetSize(MakeFloat3(SCREEN_WIDTH, SCREEN_HEIGHT, 1.0f));
	Obj_BackgroundDepthOverlay.SetColor(MakeColor4(0, 0, 0, 90)); //黒・半透明（0〜255中90）

	//【課題】落ち影：スカイドームの網目を作る（作れなければ、今までの2Dの背景のまま）
	Obj_SkyDome.Init();
}

void StageData::FixedUpdate(float dt) {

	//【第16週-M2】この固定ステップが全体ストップで止まったかの記録を、一番最初に下ろす（止まったら下の return の直前で立てる）
	m_wasGlobalStoppedThisStep = false;

	//【AL-5 11A2】スライドボタンを押している間か（クールダウン中は効かない）。押している間の印の描画にも使うので、全体ストップより前で求める
	m_isSlideModifierActive = RootGameData::input.GetInputPress(KeyID::Key_Slide) && playerController.IsSlideCooldownReady();

	//【AL-3】全体ストップ（図AL3-3の先頭）
	//要求をこのフレームの最初に反映する（要求は「次のフレームから」効く）
	m_hitStopController.ApplyPendingRequest();

	//全体ストップ中は、入力を覚える処理と残りを減らす処理だけを行い、ゲームの進行
	//（プレイヤー・敵・弾・ギミック・全てのタイマー）を行わない。描画・演出の時計は止めない
	//★プレイヤーの局所ストップの残りを減らす処理（下）より前で戻るので、局所ストップの残りも減らない★
	if (m_hitStopController.ConsumeFrame()) {
		//押した瞬間を覚えるだけ（全体ストップ中は「プレイヤーが止まっている」扱い。戻り値は何も入っていないので使わない）
		BuildFrameActionInput(true);

		//ジャンプを離した入力は、止まっている間もその場で通す（押しっぱなしの扱いを残さない）
		if (RootGameData::input.GetInputRelease(KeyID::Key_Jump)) {
			playerController.ReleaseJump();
		}

		//【第16週-M2】止まったことを記録する（sceneMainGame はこれを見て、このステップではカメラのXYを寄せない）
		m_wasGlobalStoppedThisStep = true;
		return;
	}

	//【第16週-M2】必殺技のカメラ演出の印を下ろす判定（図16-15）
	//★全体ストップの return より後★：ストップ中はここを通らないので、印が残る（ストップの間は必ず平行を求める）
	//★行動入力（＝ExecuteOugi()）より前★：押したフレームに「立てた直後に下ろす」ことが起きない
	//余韻が終わったら下ろす（余韻0のキャラは、ストップが明けた最初のステップで下ろす）
	if (m_isOugiCameraActive && !playerController.IsInOugiRecovery()) {
		m_isOugiCameraActive = false;
	}

	//【AL-3】プレイヤーの局所ストップ：このフレームに止まるかを、フレームの先頭で1回だけ求める
	//（残りを減らす関数を何か所からも呼ぶと1フレームに何回も減るので、結果をこのローカル変数で使い回す）
	const bool isPlayerStopped = playerController.ConsumeLocalHitStopFrame();

	//【AL-5 11A2】ゲームが進んだフレームの通し番号（プレイヤーが止まっていないフレームの最初で1増やす）
	//全体ストップ中は上で return しているので数えない。局所ストップ中もここで数えない
	if (!isPlayerStopped) {
		m_gameFrameCount++;
	}

	//【AL-6 13A2】必殺技の回復：押した後に、プレイヤーの更新が初めて進んだフレームで回復する（図D-11）
	//全体ストップ中は上で return するので、ストップ明けの最初のフレーム（ストップ0なら押した次のフレーム）になる
	if (!isPlayerStopped) {
		const int healAmount = playerController.TakePendingHeal();
		if (healAmount > 0) {
			playerController.Heal(healAmount);
			//回復の印（演出ID。0なら何もしない）
			PlayEffectAtPlayer(RootGameData::actionTuning.ougiHealEffectID);
		}
	}

	//【AL-3】このフレームのアクションの入力を1つにまとめる
	//止まっている間は覚えるだけ（何も入っていない）、再開した最初のフレームは覚えた物から1つ、普段は本物のキー
	const FrameActionInput frameInput = BuildFrameActionInput(isPlayerStopped);

	//【AL-5 11A2】スライドボタン：★クールダウン中の押下は完全に無視する★（方向も決めず、上下も預からず、取り消しもしない）
	const bool isSlidePressed = frameInput.slide && playerController.IsSlideCooldownReady();

	//【AL-5 11A2】スライドボタンを押している間は、上下をスライドの方向にする（depth移動に使わない。ルール2）
	//止まっている間は上下が来ないので見ない。クールダウン中は押していても効かない（明けた瞬間から効く）
	const bool isSlideModifierActive = !isPlayerStopped && m_isSlideModifierActive;

	//【AL-3 10A1】フレームの先頭で、このフレームにスマッシュボタンが押されたか（再開時に渡されたものを含む）だけを見て、
	//押されていれば、同じフレームの上下をdepth移動に使わず「方向」として預かる（図C不備-2）
	//最後のボタン処理（攻撃入力の位置）でスマッシュが始まったら使い、何も起きなければ捨てる（ローカル変数なので自然に消える）
	//【AL-5 11A2】スライドボタンでも預かる（図全体-10。預かった上下はdepth移動しないので、取り消しの対象にならない）
	const int reservedVertical = (frameInput.smash || isSlidePressed || isSlideModifierActive) ? frameInput.vertical : 0;

	//左右移動（同時押しは右優先の単純な作り）
	//【AL-3】押している間ずっとの入力なので、止まっている間は覚えない（呼ばないだけ。再開後そのまま効く）
	//【AL-5 11A2】外部移動制御中（レイヤー間移動中）は、横移動の関数の呼び出しごと飛ばす（St2.5のオートランの強制前進もこれで飛ばす）
	if (!isPlayerStopped && !playerController.IsExternalMovementControlled()) {
		float moveDir = 0.0f;
		if (RootGameData::input.GetInputPress(KeyID::Key_Left)) {
			moveDir = -1.0f;
		}
		if (RootGameData::input.GetInputPress(KeyID::Key_Right)) {
			moveDir = 1.0f;
		}
		playerController.MoveHorizontal(moveDir);
	}

	//ジャンプ（押した瞬間に開始、離した瞬間に上昇終了）
	//【AL-3】押した瞬間は frameInput から読む（止まっている間は入っていない。再開した最初のフレームは覚えていた分が入る）
	//【AL-5 11A2】外部移動制御中（レイヤー間移動中）はジャンプしない（離した入力は下でいつも通り通す）
	if (frameInput.jump && !playerController.IsExternalMovementControlled()) {
		playerController.Jump();

		//再開時に渡したジャンプで、ボタンがもう離されていれば、押しっぱなしの扱いを残さない
		//（止まっている間に押して離した場合。離した入力は止まっている間に通り過ぎているため）
		if (frameInput.isResumedFrame && !RootGameData::input.GetInputPress(KeyID::Key_Jump)) {
			playerController.ReleaseJump();
		}
	}
	//離した瞬間は、止まっている間もその場で通す
	if (RootGameData::input.GetInputRelease(KeyID::Key_Jump)) {
		playerController.ReleaseJump();
	}

	//【第13週-M3】レイヤー・ミニレイヤーの移動
	//
	//★レイヤー移動（Q/E）は _DEBUG 限定の操作★
	//【AL-5 11A2】中身は「クールダウンを無視したスライド」（要求を立てるだけ。下の #ifdef _DEBUG の中）
	//
	//★ミニレイヤー移動（W/S）は本実装★
	//レイヤー内の奥行き移動は、プレイヤーの通常操作として扱う。
	//ピラー②「移動する瞬間、それは常に攻めか守りかの答えになっている」に基づき、
	//単押しで即座に反応させる（修飾キーを要求しない）。

	//【AL-3 10A1】スマッシュの方向受付中（スマッシュ実行中で、1回目の判定をまだ出していない）は、
	//上下をdepth移動に使わず、スマッシュの方向にする（上＝奥、下＝手前。最後に押した方）
	const bool isDirectionInputReserved = playerController.IsDirectionInputReserved();
	if (isDirectionInputReserved && frameInput.vertical != 0) {
		const SmashDirection direction = (frameInput.vertical > 0) ? SmashDirection::Back : SmashDirection::Front;
		playerController.SetSmashDirection(direction);
		ConsoleLogger::LogF("[DEBUG] スマッシュの方向：{}", (direction == SmashDirection::Back) ? "奥" : "手前");
	}

	//【AL-5 11A2】スライドボタン（押した瞬間・押している間）と上下から、スライドの方向を決める（depth移動より前。仕様書3-2）
	//止まっている間は何もしない（frameInput も空）
	if (!isPlayerStopped) {
		UpdateSlideDirectionInput(frameInput, isSlidePressed, isSlideModifierActive);
	}

	//【AL-3】上下は frameInput から読む（止まっている間は入っていない＝depth移動しない）
	//スマッシュボタンが押されたフレームの上下は、depth移動に使わない（図C不備-2。方向として預かる）
	//【AL-3 10A1】方向受付中も、depth移動に使わない（上で方向にした）
	//【AL-5 11A2】レイヤー間移動中もdepth移動しない（仕様書2-4。方向受付中と並べて、depth移動の処理の頭で両方を見る）
	//【AL-5 11A2】スライドボタンが押されたフレーム・スライドボタンを押している間の上下も、depth移動に使わない
	//（スライドの方向の受付＝ボタンを押している間は、PlayerActor::IsDirectionInputReserved() と StageData の側でORしている）
	//※再開した最初のフレームにスライドを渡した時の上下は、止まっている間の「最後の上下」なので、クールダウン中でもdepth移動に使わない
	const bool canMoveDepth = !frameInput.smash && !isDirectionInputReserved && !playerController.IsInLayerTransition()
		&& !isSlidePressed && !isSlideModifierActive && !(frameInput.isResumedFrame && frameInput.slide);

	//【AL-5 11A2】depth移動の前のdepth（記録に残す）
	const DepthID depthBeforeMove = playerController.GetDepthID();

	//W：ミニレイヤーを奥へ
	if (canMoveDepth && frameInput.vertical > 0) {
		int next = static_cast<int>(playerController.GetDepthID()) + 1;

		//★範囲の端ではクランプする★
		//クランプのロジックは、第7週-Act3の TryGetDepthSpreadTargetDepthID() と
		//同じ考え方（範囲外なら移動しない）
		//【depth の凍結】行き先が使わない depth なら動かない（凍結中は W/S で depth が動かない）
		if (next < static_cast<int>(DepthID::LastDepth) && IsDepthActive(static_cast<DepthID>(next))) {
			//【第16週-M2】判定は即座、見た目だけ数フレームかけて移す
			playerController.StepDepthWithVisual(static_cast<DepthID>(next));
		}
	}

	//S：ミニレイヤーを手前へ
	if (canMoveDepth && frameInput.vertical < 0) {
		int prev = static_cast<int>(playerController.GetDepthID()) - 1;

		if (prev >= 0 && IsDepthActive(static_cast<DepthID>(prev))) { //【depth の凍結】行き先が使わない depth なら動かない
			//【第16週-M2】判定は即座、見た目だけ数フレームかけて移す
			playerController.StepDepthWithVisual(static_cast<DepthID>(prev));
		}
	}

	//【AL-5 11A2】実際にdepth移動したら記録を残す（最後の1回だけ。スライドの「直前のdepth移動の取り消し」に使う）
	if (playerController.GetDepthID() != depthBeforeMove) {
		m_lastDepthMove.isValid = true;
		m_lastDepthMove.frame = m_gameFrameCount;
		m_lastDepthMove.fromDepth = depthBeforeMove;
		m_lastDepthMove.direction = (frameInput.vertical > 0) ? 1 : -1;
	}

#ifdef _DEBUG
	//【AL-1 Act17】ImGuiの文字入力中（パラメータ調整の窓の数値欄・検索欄など）は、Q/Eを止める
	const bool isKeyboardBlockedByUI = RootGameData::input.IsGameInputBlockedByUI(UIInputDevice::Keyboard);

	//【AL-5 11A2】Q/Eの中身を「クールダウンを無視したスライド」に差し替えた（仕様書2-11）
	//ここでは要求を立てるだけ。実行は普通のスライドと同じ位置（攻撃入力の位置）で行うので、
	//置けるか・無敵・カメラの補間・敵に狙われない処理・演出は、全て普通のスライドと同じ道を通る
	//（カメラZは FixedUpdate() の最後で毎フレーム設定するので、ここでは SetLayerZ() しない）
	//【第17週-M2-2】固定ステップの中なので、押した瞬間は InFixedStep の方で読む（二重・取りこぼしを防ぐ）
	//Q：奥へ
	if (!isKeyboardBlockedByUI && RootGameData::input.GetKeyTriggerInFixedStep(VK_Q)) {
		m_debugSlideRequest = 1;
	}

	//E：手前へ
	if (!isKeyboardBlockedByUI && RootGameData::input.GetKeyTriggerInFixedStep(VK_E)) {
		m_debugSlideRequest = -1;
	}
#endif

	//【AL-2 敵基盤1】敵の更新は、地形一覧を作った直後（プレイヤーの更新の前）へ移した

	//第8週-M5：ギミックの状態（常時ダメージ型のクールタイム、破壊可能型のフラッシュ演出）
	//【第9週-M3】＋動く床の往復移動更新を毎フレーム更新する
	//動く床の「このフレームの移動量」を、プレイヤー追従処理（後述）で使うため一時保存しておく
	std::vector<Vector2> gimmickMoveDeltaThisFrame(vecGimmick_TestList.size(), Vector2{ 0.0f, 0.0f });

	for (size_t i = 0; i < vecGimmick_TestList.size(); ++i) {
		StageGimmickData& gimmick = vecGimmick_TestList[i];

		//種別ごとに更新する内容が異なるため、switchで分岐する
		switch (gimmick.gimmickType) {

		case Gimmick_ConstantDamage:
			//次にダメージを与えられるまでの残り時間を減らす（0未満にはしない）
			gimmick.currentDamageCooldown = (std::max)(0.0f, gimmick.currentDamageCooldown - dt);
			break;

		case Gimmick_Destructible:
			//破壊済み（isDestroyed）の間だけ、フラッシュ演出の残り時間を減らす（0未満にはしない）
			if (gimmick.isDestroyed) {
				gimmick.destroyFlashTimer = (std::max)(0.0f, gimmick.destroyFlashTimer - dt);
			}
			break;

		case Gimmick_MovingFloor:
			//往復移動ロジック本体はGimmickData.cpp側の関数に切り出し済み
			//このフレームの実際の移動量を受け取り、プレイヤー追従処理で使う一時配列に記録する
			gimmickMoveDeltaThisFrame[i] = UpdateMovingFloor(gimmick, dt);
			break;

		default:
			//反射壁・None（今回動きなし）は何もしない
			break;
		}
	}

	//第8週-M5：地形当たり判定に使うリストを、毎フレーム
	//「固定ブロック分（vecTerrain_StageAABB）＋地形衝突を持つギミック分」で合成する（案③：都度合成方式）
	//【第9週-M3】組み立てタイミングをplayerController.Update()より前に前倒しした
	//（SweepAABB()の判定対象をterrainListWithGimmicksへ拡張するため）
	//vecTerrain_StageAABB自体はコピーするだけで、書き換えない
	std::vector<TerrainAABB> terrainListWithGimmicks = vecTerrain_StageAABB;

	for (const StageGimmickData& gimmick : vecGimmick_TestList) {

		//【AL-2 ギミック描画の3D化】種別ごとの判定は DoesGimmickCollideAsTerrain()（GimmickData.cpp）へ移した
		//（描画の「不透明か半透明か」と同じ関数を使い、当たり判定と見た目を食い違わせない）
		if (DoesGimmickCollideAsTerrain(gimmick)) {
			terrainListWithGimmicks.push_back(BuildGimmickAABB(gimmick));
		}
	}

	//【AL-2 敵基盤1】敵の更新（光る・物理・状態・撃破吹っ飛び）と攻撃を、地形一覧を作った直後に行う
	//（動く床はもう動き終わっていて、プレイヤーの攻撃は「このフレームに動いた後の敵」に当たる）
	//★ここは必ず「被弾より前」に置くこと★
	//被弾（近接はプレイヤーの更新・攻撃入力の中、弾は弾の更新の中）がこの後に起きるので、
	//ノックバックは速度を入れるだけで「被弾した次のフレームから」動く決まりが自然に守られている
	//（専用の「進めない印」は作らない。作ると1フレーム余計に止まる）
	//将来、被弾が敵の更新より前に起きる場所を作るタスク（10A3以降）は、ここを確かめること
	for (EnemyActor& enemy : vecEnemy_TestList) {
		//【AL-3】局所ストップ中の敵は、このフレームは更新も攻撃もしない（物理・状態のタイマー・撃破吹っ飛び・攻撃が止まる）
		//被弾（重み・カウンタ）は止めない。残りを減らすのはここの1回だけ
		if (enemy.ConsumeLocalHitStopFrame()) {
			continue;
		}

		//【AL-2 敵基盤2】追跡型が追う相手として、プレイヤーの位置・レイヤーも渡す
		//（プレイヤーの更新より前なので、前のフレームの終わりの位置を追う）
		enemy.Update(dt, terrainListWithGimmicks, m_fallOutOfBoundsY,
			playerController.GetPos(), playerController.GetLayerID());

		//敵の攻撃判定・発射処理も、同じループの中で毎フレーム呼び出す（通常行動の時だけ動く）
		//【第13週-M3】depthID の引数を追加した
		//【AL-5 11A2】プレイヤーを狙えるか（レイヤー間移動中はfalse＝撃つ判断だけ飛ばす）も渡す
		enemy.UpdateAttack(dt, playerController.GetPos(),
			playerController.GetLayerID(), playerController.GetDepthID(),
			playerController.IsTargetableByEnemies(),
			projectileManager);
	}

	//【AL-4 10A2】敵の更新のループの直後に、「壁に着いた」敵を処理する（演出・全体ストップの要求・重み・段階2の開始）
	//全体ストップは次のフレームから効き、段階2の部品は全体ストップが明けた最初のフレームから進む（図AL4-1）
	ProcessWallArrivals();

	//【AL-4 巻き込み】壁に着いた時の処理の後で、飛んでいる敵（印あり）が通り道の敵を巻き込む
	//巻き込まれた側の局所ストップ・ノックバックは、敵の更新の後なので「次のフレームから」効く（被弾と同じ）
	//演出は巻き込まれた側に積むだけで、弾の更新の後の PlayPendingHitEffects() がまとめて再生する
	ProcessInvolvement();

	//【第9週-M1】高速移動時の床抜け検知のため、移動前の座標を退避しておく
	Vector3 prevPos = playerController.GetPos();

	//Projectile生成タイプの段に対応するため、projectileManagerも一緒に渡す
	//【AL-3】局所ストップ中は呼ばない（物理・攻撃の経過・踏み込み・無敵時間が止まる）
	//呼ばなければ prevPos と endPos が同じになるので、下の床抜けの判定は何もしない（そのままでよい）
	//地形の押し戻し・動く床の追従・常時ダメージは、止まっている間も今まで通り行う
	if (!isPlayerStopped) {
		playerController.Update(dt, vecEnemy_TestList, vecGimmick_TestList, projectileManager);
	}

	//【AL-5 11A2】このフレームの更新でレイヤー間移動が終わった（到着した）なら、現れる瞬間の演出を出す
	//到着した瞬間に地形と重なっていたらログだけ出す（この後の押し戻しに任せる）
	if (playerController.TakeArrival()) {
		const Vector3 arrivedPos = playerController.GetPos();
		const CharacterPlayableData& data = RootGameData::playableData[static_cast<size_t>(PlayerCharaID)];
		//現れる演出ID（0ならキャラの既定の演出ID）。【AL-5 11A1】実行中の種類がチェイスならチェイスの、そうでなければスライドの
		const int appearEffectID = (playerController.GetExecutingKind() == PlayerActionKind::Chase)
			? data.chase.appearEffectID : data.slide.appearEffectID;
		PlayEffectAtSlot(ResolveActionEffectID(appearEffectID, data), MakeFloat2(arrivedPos.x, arrivedPos.y),
			playerController.GetLayerID(), playerController.GetDepthID());

		if (TerrainCollider::IsOverlappingAny(arrivedPos, playerController.GetSize(),
			playerController.GetLayerID(), playerController.GetDepthID(), terrainListWithGimmicks)) {
			ConsoleLogger::LogF("[StageData] 到着した瞬間に地形と重なっています（位置=({:.2f}, {:.2f})）。押し戻しに任せます",
				arrivedPos.x, arrivedPos.y);
		}
	}

	//【AL-5 11A2】レイヤー間移動中か（プレイヤーの更新の後で求める。到着したフレームはもう移動中ではない＝押し戻しが効く）
	//移動中は、床抜けの確認・地形の押し戻し・動く床への追従・左右の端のクランプを飛ばす（仕様書2-2）
	//常時ダメージ型ギミックの判定（無敵なので効かない）・落下死の判定は、今まで通り行う
	const bool isInLayerTransition = playerController.IsInLayerTransition();

	//【第9週-M1】移動後の座標との間でSwept AABB判定を行い、床抜け（トンネリング）を検知する
	//【第9週-M2】endPosをローカル変数として保持し、この後の座標補正でも使い回す
	//【第9週-M3】判定対象をvecTerrain_StageAABBからterrainListWithGimmicksへ拡張
	Vector3 endPos = playerController.GetPos();
	TerrainSweepHit sweepResult = TerrainCollider::SweepAABB(
		prevPos,
		endPos,
		playerController.GetSize(),
		playerController.GetLayerID(),
		playerController.GetDepthID(),
		terrainListWithGimmicks);

	//【AL-5 11A2】移動中は飛ばす（移動中は位置が変わらないので、そもそも当たらない。念のため明示する）
	if (!isInLayerTransition && sweepResult.hit) {
		//【第9週-M1】衝突を検知した場合、コンソールにログを出力する
		ConsoleLogger::LogF(
			"[SweepAABB] 床抜け検知：terrainIndex={}, t={:.3f}, normal=({}, {}, {})",
			sweepResult.hitTerrainIndex, sweepResult.t,
			sweepResult.normal.x, sweepResult.normal.y, sweepResult.normal.z);

		//【第9週-M2】検知したt地点まで、行き過ぎた移動を巻き戻す（速度は変更しない。Resolve()側に任せる）
		Vector3 correctedPos = prevPos + (endPos - prevPos) * sweepResult.t;
		playerController.SetPos(correctedPos);
	}

	//変更前：TerrainCollider::Resolve(playerController.GetPlayerActorRef(), vecTerrain_StageAABB);
	//変更後：合成したリストを渡す
	//【AL-5 11A2】移動中は押し戻さない（判定上の位置はもう到着側。到着したフレームから押し戻す）
	if (!isInLayerTransition) {
		TerrainCollider::Resolve(playerController.GetPlayerActorRef(), terrainListWithGimmicks);
	}

	//【第9週-M3】動く床に乗っているプレイヤーを、床のX移動に追従させる
	//【AL-5 11A2】移動中は追従しない
	if (!isInLayerTransition && playerController.IsGrounded()) {

		for (size_t i = 0; i < vecGimmick_TestList.size(); ++i) {
			const StageGimmickData& gimmick = vecGimmick_TestList[i];

			//動く床以外は対象外
			if (gimmick.gimmickType != Gimmick_MovingFloor) {
				continue;
			}

			TerrainAABB gimmickAABB = BuildGimmickAABB(gimmick);

			bool isStanding = TerrainCollider::IsStandingOnTop(
				playerController.GetPos(),
				playerController.GetSize(),
				playerController.GetLayerID(),
				playerController.GetDepthID(),
				gimmickAABB);

			if (isStanding) {
				//このフレームの床のX移動量だけ、プレイヤー座標のXに加算する（Yは触らない）
				Vector3 newPos = playerController.GetPos();
				newPos.x += gimmickMoveDeltaThisFrame[i].x;
				playerController.SetPos(newPos);

				//先着1件で打ち切り（複数の動く床に同時に乗ることは想定しない）
				break;
			}
		}
	}

	//【全アニメーション-1】見た目の状態（歩き等）を決める
	//★地形の押し戻し・動く床の後★（壁に押し当てている時は横の速さが0になっているので歩きにならない）
	//局所ストップ中は呼ばない（コマも止める）。全体ストップ中は、この関数の先頭で return しているのでここまで来ない
	if (!isPlayerStopped) {
		playerController.UpdateVisualState();
	}

	//第8週-M5：常時ダメージ型ギミックとプレイヤーの接触判定・ダメージ処理
	//（TerrainCollider::Resolve()の直後、確定したプレイヤー座標を使って判定する）
	for (StageGimmickData& gimmick : vecGimmick_TestList) {

		//常時ダメージ型以外は対象外
		if (gimmick.gimmickType != Gimmick_ConstantDamage) {
			continue;
		}

		//このギミックのAABBを組み立てる（Step4と同じヘルパー関数を再利用）
		TerrainAABB gimmickAABB = BuildGimmickAABB(gimmick);

		//hasTerrainCollisionがtrueの場合、TerrainCollider::Resolveによってプレイヤーが
		//「めり込みゼロ・ぴったり接するだけ」の状態まで押し出されてしまい、
		//そのままだと重なり判定が常に不成立になってしまう。
		//接触ダメージの判定にだけ、わずかな余裕（マージン）を持たせて対応する
		if (gimmick.params.hasTerrainCollision) {
			constexpr float CONTACT_DAMAGE_MARGIN = 4.0f / GRID_CELL_SIZE; //数ピクセル分を抽象単位に変換
			gimmickAABB.size.x += CONTACT_DAMAGE_MARGIN * 2.0f;
			gimmickAABB.size.y += CONTACT_DAMAGE_MARGIN * 2.0f;
		}

		//IsOverlappingAny()は「地形リストのどれかと重なっているか」を見る関数なので、
		//1件だけのリストを作って渡すことで、ギミック1件との重なり判定に流用する
		std::vector<TerrainAABB> singleGimmickList = { gimmickAABB };
		bool isOverlapping = TerrainCollider::IsOverlappingAny(
			playerController.GetPos(),
			playerController.GetSize(),
			playerController.GetLayerID(),
			playerController.GetDepthID(),
			singleGimmickList
		);

		if (isOverlapping) {
			//重なっていて、プレイヤーへの効果が有効で、クールタイムが明けているならダメージを与える
			if (gimmick.params.affectsPlayer && gimmick.currentDamageCooldown <= 0.0f) {
				playerController.TakeDamage(static_cast<float>(gimmick.params.contactDamage));
				gimmick.currentDamageCooldown = gimmick.params.damageInterval;
			}

			//敵への効果（affectsEnemy）は、敵HP未実装のため今回は処理なし
			//TODO：決定事項13（敵HP本実装）完了後、ここに敵へのダメージ処理を接続する
		}
		else {
			//離れたら、次に触れた瞬間また即ダメージが入るようクールタイムをリセットする
			gimmick.currentDamageCooldown = 0.0f;
		}
	}

	//左右のステージ範囲内にプレイヤー座標をクランプする（画面端より外へは出さない）
	//【AL-5 11A2】移動中はクランプしない（着き先は置けるかの確認でステージの中に決まっている）
	if (!isInLayerTransition) {
		Vector3 playerPos = playerController.GetPos();
		Vector3 playerSize = playerController.GetSize();
		float halfWidth = playerSize.x * 0.5f;

		//0〜EditorSize_WIDTHではなく、GridToWorld()経由で求めた実際の左右端を使う
		float minX = m_stageMinX + halfWidth;
		float maxX = m_stageMaxX - halfWidth;

		if (playerPos.x < minX) {
			playerPos.x = minX;
			playerController.SetPos(playerPos);
		}
		else if (playerPos.x > maxX) {
			playerPos.x = maxX;
			playerController.SetPos(playerPos);
		}
	}

	//通常攻撃コンボの入力受付（押した瞬間のみ反応）
	//Projectile生成タイプの段に対応するため、projectileManagerも一緒に渡す
	//【AL-3】押した瞬間は frameInput から読む（止まっている間は入っていない。再開した最初のフレームは覚えていた分が入る）
	//【AL-3 10A1】スマッシュボタンの意味（始める・派生・先行入力）も、通常攻撃と同じこの場所（プレイヤーの更新と地形判定の後）で決める
	//スマッシュを先に処理する（止まっている間の入力の優先順と同じく、スマッシュが優先）
	//フレームの先頭で預かった上下（reservedVertical）は、スマッシュが始まった時だけ方向に使われる（始まらなければ捨てる）
	//【AL-5 11A2】デバッグのQ/E：クールダウンを無視したスライド（普通のスライドと同じ位置・同じ関数で実行する）
	//プレイヤーが止まっている間は消費しない（再開した後のフレームで実行する）。実行できなくても要求は消す
	//スライドを始めたフレームの通常攻撃・スマッシュのボタンは、スライド中の押下と同じく先行入力になる（到着した瞬間に出る）
	if (m_debugSlideRequest != 0 && !isPlayerStopped) {
		SlideRequest debugRequest;
		debugRequest.direction = m_debugSlideRequest;
		TryExecuteSlide(debugRequest, true, terrainListWithGimmicks);
		m_debugSlideRequest = 0;
	}

	//【AL-5 11A2】スライド：方向の決まったスライドを実行する（出せなければ先行入力にする）。先行入力の実行の知らせもここで実行する
	//止まっている間は、方向も決まらず知らせも立たないので、何も起きない
	//★通常攻撃・スマッシュより先★（止まっている間の入力の優先順と同じく、スライドが優先。始めたフレームは他のボタンが先行入力になる）
	if (!isPlayerStopped) {
		ProcessSlideExecution(terrainListWithGimmicks);
	}

	//【AL-6 13A2】必殺技：先行入力の「実行したい」知らせ（受付ウィンドウ・段の終了・スライドの到着・余韻の終わり）→ 押した瞬間、の順に処理する
	//★スライドの後・スマッシュボタンの前★（止まっている間の入力の優先順「スライド→必殺技→スマッシュボタン→通常攻撃」と同じ）
	//発動した時、同じフレームのスマッシュ・通常攻撃のボタンは、余韻があれば先行入力になる（余韻0なら普段どおり始まる）
	if (!isPlayerStopped && playerController.TakeBufferedOugiRequest()) {
		ProcessOugiButton(true);
	}
	if (frameInput.ougi) {
		ProcessOugiButton(false);
	}

	//【AL-5 11A1】先行入力のスマッシュボタンの「実行したい」知らせ（受付ウィンドウが開いた瞬間・スライドの到着の瞬間）
	//その瞬間に候補がいればチェイス、いなければスマッシュ（出せなければ捨てる）
	if (!isPlayerStopped && playerController.TakeBufferedSmashButtonRequest()) {
		ProcessSmashButton(true, 0, terrainListWithGimmicks);
	}

	//【AL-5 11A1】スマッシュボタンは、ここで「候補がいればチェイス、いなければスマッシュ」として扱う（仕様書4-4）
	//チェイスになった時は、フレームの先頭で預かった上下を捨てる（depth移動もしていない）
	bool hasSmashStarted = false;
	if (frameInput.smash) {
		hasSmashStarted = ProcessSmashButton(false, reservedVertical, terrainListWithGimmicks);
	}
	//同じフレームにスマッシュが始まった時は、通常攻撃のボタンは使わない
	if (frameInput.normalAttack && !hasSmashStarted) {
		playerController.AttackInput(vecEnemy_TestList, vecGimmick_TestList, projectileManager);
	}

	//【AL-1 Act17 P3】「この段を実行」の要求があれば、ここで1回だけ消費する
	//（通常攻撃の入力処理の直後。敵・ギミック・弾の一覧が要るため、ここで行う）
	//攻撃中なら始まらない（普通の入力で攻撃を始める時と同じ条件）。要求は始まらなくても消す
	//【AL-3】プレイヤーが止まっている間は消費しない（攻撃入力と同じく止める。再開した後のフレームで消費する）
	if (m_debugAttackStepRequest >= 0 && !isPlayerStopped) {
		playerController.DebugStartAttackFromStep(m_debugAttackStepRequest, vecEnemy_TestList, vecGimmick_TestList, projectileManager);
		m_debugAttackStepRequest = -1;
	}

	//【AL-3 10A1 P3】「この技を実行」（スマッシュ）の要求があれば、ここで1回だけ消費する（「この段を実行」と同じ扱い）
	//出せる条件は普通の入力と同じ（何もしていない・クールダウンが明けている）。始まらなくても要求は消す
	if (m_isDebugSmashRequested && !isPlayerStopped) {
		playerController.DebugStartSmash(vecEnemy_TestList, vecGimmick_TestList, projectileManager);
		m_isDebugSmashRequested = false;
	}

	//【AL-5 11A1 P3】チェイスの実行の要求：押した瞬間の処理は本番と同じ（候補がいて、今チェイスを出せる時だけ始まる）。始まらなくても要求は消す
	if (m_isDebugChaseRequested && !isPlayerStopped) {
		const int target = FindChaseTarget();
		if (target >= 0 && playerController.CanStartChaseNow()) {
			TryStartChase(target, terrainListWithGimmicks);
		}
		else {
			ConsoleLogger::LogF("[StageData] P3：チェイスの候補がいない・今は出せないので、実行しません");
		}
		m_isDebugChaseRequested = false;
	}

	//毎フレーム、生存中の弾を更新する（移動・射程判定・当たり判定・地形判定）
	//敵の弾がプレイヤーに当たったか判定するため、playerControllerも渡す
	//【弾で破壊可能型を壊す修正】弾が破壊可能型ギミックに当たるよう、ギミックの一覧も渡す
	projectileManager.Update(dt, vecEnemy_TestList, vecTerrain_StageAABB, playerController.GetPlayerActorRef(), vecGimmick_TestList);

	//【AL-3 10A1】吹っ飛ばしの行き先を決める（図AL3-3のI。弾の更新の後＝このフレームの被弾が全部済んだ後）
	//要求を持つ敵ごとに行き先を決め、決まれば吹っ飛び移動を始め、塞がっていれば壁ドンを始める（【AL-4 10A2】）
	//敵の更新の後なので、吹っ飛び移動は次のフレームの敵の更新から進む（開始したフレームには進めない）
	//【AL-3 10A1】その前に、当たりの演出を当たった位置で再生する（吹っ飛び移動を始めると判定上の位置が到着側へ移るため）
	PlayPendingHitEffects();
	ProcessPendingLaunches(terrainListWithGimmicks);

	//【AL-3 10A3】開発用：「一番近い敵を飛ばす」の要求があれば、ここで1回だけ消費する
	//【AL-3 10A1】本番と同じ行き先の決め方を使う形にした（塞がっていれば飛ばない）
	ProcessDebugLaunchRequest(terrainListWithGimmicks);

	//【AL-6 13A1】必殺技のゲージを集める（このフレームの被弾・壁ドン・巻き込みが全部済んだ後）
	//★死亡・落下の判定より前★（死亡判定の return で飛ばされると、敵の記録が次のフレームへ持ち越されるため）
	CollectOugiGauge(dt);

	//死亡、または画面外への落下を検知したら、復活する
	//【AL-6 13A1】RestartStage()（やり直し）から RespawnPlayer()（復活）へ変えた（ゲージを残す）
	if (playerController.IsDead() || playerController.GetPos().y < m_fallOutOfBoundsY) {
		RespawnPlayer();
		return;
	}

	//【第15週-M0】ゴールに触れたか・スロット違いの点滅を求める（プレイヤー・敵の更新が全部済んだ後。図SG-27）
	UpdateGoalContact();

	//【第15週-M0】クリア条件に、このフレームの情報を渡して判定させる（図CC-2）
	//C++20の補足：{ .enemies = ..., .isTouchingGoal = ... } は指示付き初期化子。どのメンバに何を入れたかが名前で読める
	if (m_clearCondition) {
		m_clearCondition->Update(ClearConditionContext{ .enemies = vecEnemy_TestList, .isTouchingGoal = m_isTouchingGoal });
	}

	//クリアが成立したら、1回だけログを出す（【第15週-M0】条件の種類も出し、成立した瞬間の知らせを立てる）
	if (IsCleared() && !m_hasLoggedClear) {
		ConsoleLogger::LogF("[StageData] ステージクリア（{}）", GetClearConditionDisplayName(m_clearCondition->GetType()));
		m_hasLoggedClear = true;

		//★将来、ゴール到達時のキャラ演出はここ（クリアが成立した瞬間）に差し込む★
		m_hasPendingClearedMoment = true;
	}

	//【AL-5 11A2】今フレームのカメラZを、毎フレームここ（FixedUpdate() の最後・クリア判定の後）で設定する（図全体-10の最後）
	//レイヤー間移動中は出発→到着をスムーズステップで補間し、カメラが一瞬で跳ばないようにする
	//※死亡したフレームは上で return するので、復活（RespawnPlayer()）・やり直し（RestartStage()）では SnapCameraToPlayer()（【第16週-M2】XY・Zを即座に合わせる）を呼んでいる
	RootGameData::camera.SetLayerZ(CalcCurrentCameraLayerZ());

	//【第16週-M2】平行の要求をカメラへ渡す（カメラZの設定のすぐ隣。図16-17）
	//全体ストップ中は上で return するのでここを通らない（カメラは最後に受け取った値を覚えたまま、角度を寄せ続ける）
	const bool isFlatCameraRequested = IsFlatCameraRequested();
	if (isFlatCameraRequested != m_wasFlatCameraRequested) {
		//変わった瞬間だけログを出す
		ConsoleLogger::LogF("[StageData] 平行の要求：{}", isFlatCameraRequested ? "開始" : "終了");
		m_wasFlatCameraRequested = isFlatCameraRequested;
	}
	RootGameData::camera.SetFlatRequested(isFlatCameraRequested);

	//注意：camera.SnapTo()・FollowTo() はここに含めない
	//（グローバル系のカメラ操作のため、sceneMainGame::FixedUpdate()側に残す。実装仕様書3.1.1節）
}

//【AL-3】このフレームのアクションの入力を作る（仕様書2-6・図D-10）
StageData::FrameActionInput StageData::BuildFrameActionInput(bool isPlayerStopped) {
	cls_Input& input = RootGameData::input;

	//本物のキーの、このフレームの押した瞬間
	FrameActionInput raw;
	raw.slide = input.GetInputTrigger(KeyID::Key_Slide); //【AL-5 11A2】
	raw.ougi = input.GetInputTrigger(KeyID::Key_Ougi);   //【AL-6 13A2】
	raw.smash = input.GetInputTrigger(KeyID::Key_Smash);
	raw.normalAttack = input.GetInputTrigger(KeyID::Key_NormalAttack);
	raw.jump = input.GetInputTrigger(KeyID::Key_Jump);
	//上と下を同じフレームに押したら打ち消し合って0（今までの「奥へ1つ→手前へ1つ」と同じ結果）
	raw.vertical = (input.GetInputTrigger(KeyID::Key_Up) ? 1 : 0) - (input.GetInputTrigger(KeyID::Key_Down) ? 1 : 0);

	//【AL-5 11A2】最後に押された上下を覚える（止まっている間も。ルール3「上下が両方押されていれば後から押した方」に使う）
	if (raw.vertical != 0) {
		m_lastPressedVertical = raw.vertical;
	}

	//前のフレームで止まっていたかを取り出してから、このフレームの値で更新しておく
	const bool wasPlayerStopped = m_wasPlayerStopped;
	m_wasPlayerStopped = isPlayerStopped;

	//【AL-6 13A2】止まっている間・再開した最初のフレームに押された必殺技ボタン：満タンの時だけ覚え、満タンでなければその場で光らせる
	//（止まっている間に押しても光らせる。先行入力にもしない）
	//C++の補足：[&] は「外の変数を参照でつかまえる」ラムダ。この関数の中だけで使う小さな関数として書いている
	auto holdOugiIfFull = [&]() {
		if (playerController.IsOugiGaugeFull()) {
			m_heldInputs.ougi = true;
		}
		else {
			m_ougiGaugeFlashFramesLeft = RootGameData::actionTuning.ougiGaugeFlashFrames;
		}
	};

	//----- 止まっている間：ボタンごとに1回分だけ覚え、何も渡さない -----
	if (isPlayerStopped) {
		//押されたボタンを覚える（何回押しても1回分）
		if (raw.slide) {
			m_heldInputs.slide = true; //【AL-5 11A2】
		}
		if (raw.ougi) {
			holdOugiIfFull(); //【AL-6 13A2】
		}
		if (raw.smash) {
			m_heldInputs.smash = true;
		}
		if (raw.normalAttack) {
			m_heldInputs.normalAttack = true;
		}
		if (raw.jump) {
			m_heldInputs.jump = true;
		}
		//上下は「最後に押された1つ」で上書きする
		if (raw.vertical != 0) {
			m_heldInputs.lastVertical = raw.vertical;
		}

		//このフレームは何も渡さない（ジャンプ・depth移動・攻撃入力は起きない）
		return FrameActionInput{};
	}

	//----- 普段：本物のキーをそのまま渡す -----
	if (!wasPlayerStopped) {
		return raw;
	}

	//----- 再開した最初のフレーム -----
	//このフレームに押した分も、止まっている間に押したものと同じに扱う（優先順で選ぶ候補に入れる）
	if (raw.slide) {
		m_heldInputs.slide = true; //【AL-5 11A2】
	}
	if (raw.ougi) {
		holdOugiIfFull(); //【AL-6 13A2】
	}
	if (raw.smash) {
		m_heldInputs.smash = true;
	}
	if (raw.normalAttack) {
		m_heldInputs.normalAttack = true;
	}
	if (raw.jump) {
		m_heldInputs.jump = true;
	}
	if (raw.vertical != 0) {
		m_heldInputs.lastVertical = raw.vertical;
	}

	FrameActionInput resumed;
	resumed.isResumedFrame = true;

	//アクション：優先順で1つだけ選び、「このフレームで押された」ものとして渡す。残りは捨てる
	//【AL-6 13A2】必殺技（満タン時）を、スマッシュの前に足した（スライド→必殺技→スマッシュボタン→通常攻撃）
	//【AL-5 11A2】スライドを先頭に足した
	//止まっている間にスライドボタンを押した時に加えて、スライドボタンを押したまま止まり、止まっている間に上下を押した時もスライドを渡す
	//（ボタンを押している間の上下はスライドの方向になる決まりを、止まっている間にも通す）
	const bool isSlideHeldWithVertical = input.GetInputPress(KeyID::Key_Slide) && m_heldInputs.lastVertical != 0;
	if (m_heldInputs.slide || isSlideHeldWithVertical) {
		resumed.slide = true;
		//上下：渡すアクションがスライドなら、最後の上下を方向として使う（depth移動にはしない）
		resumed.vertical = m_heldInputs.lastVertical;
	}
	else if (m_heldInputs.ougi) {
		//【AL-6 13A2】必殺技（押した時に満タンだった物だけ覚えている）。上下は捨てる
		//満タンかは、渡した先（ProcessOugiButton()）でもう一度確かめる
		resumed.ougi = true;
	}
	else if (m_heldInputs.smash) {
		resumed.smash = true;
		//上下：渡すアクションがスマッシュなら、方向として使う（depth移動にはしない。方向として使うのは10A1）
		resumed.vertical = m_heldInputs.lastVertical;
	}
	else if (m_heldInputs.normalAttack) {
		resumed.normalAttack = true;
		//上下：スマッシュ以外を渡す時は捨てる（vertical は 0 のまま）
	}

	//ジャンプ：優先順とは別枠。覚えていれば「このフレームで押された」として渡す
	resumed.jump = m_heldInputs.jump;

	//渡した後・捨てた後は、覚えた物を全て消す（その後はコンボの先行入力が普段どおり扱う）
	m_heldInputs = HeldInputs{};

	return resumed;
}

//【AL-3 10A1】スマッシュで覚えた吹っ飛ばしの要求を、敵ごとに処理する
void StageData::ProcessPendingLaunches(const std::vector<TerrainAABB>& terrainList) {
	for (EnemyActor& enemy : vecEnemy_TestList) {
		//要求を取り出す（取り出したら敵の側は空になる。無ければ次の敵へ）
		const std::optional<LaunchRequest> request = enemy.TakePendingLaunch();
		if (!request) {
			continue;
		}

		//行き先を決める（当たった瞬間に一度だけ）。飛べれば吹っ飛び移動、塞がっていれば壁ドンを始める（図AL4-3）
		if (StartLaunchOrWallSlam(enemy, *request, terrainList)) {
			continue;
		}

		//【AL-4 10A2】壁ドンを始められなかった：スマッシュの段のノックバック（当たった瞬間にコピーした値）＋ログ
		ConsoleLogger::LogF("[StageData] 壁ドンを始められないので、ノックバックにします（ID={}）", enemy.GetEnemyID());
		enemy.StartKnockback(MakeFloat2(request->directionX * request->knockbackVelocity.x, request->knockbackVelocity.y));
	}
}

//【AL-4 10A2】行き先を決め、吹っ飛び移動か壁ドンを始める
bool StageData::StartLaunchOrWallSlam(EnemyActor& enemy, const LaunchRequest& request, const std::vector<TerrainAABB>& terrainList) {
	const LaunchDecision decision = DecideLaunch(enemy, request, terrainList);

	//飛べる：今まで通り吹っ飛び移動（AL-3）
	//※失敗するのは部品の開始に失敗した時だけ（ログは部品・敵が出す）。今まで通り、その時は何もしない
	if (decision.kind == LaunchDecisionKind::Launch) {
		enemy.StartLaunch(request, decision.arrival);
		return true;
	}

	//壁（レイヤーの端を含む）：段取りを全て決めてから、壁ドンを始める
	const WallSlamPlan plan = BuildWallSlamPlan(enemy, request, decision, terrainList);
	return enemy.StartWallSlam(request, plan);
}

//【AL-3 10A3】開発用の「一番近い敵を飛ばす」要求を処理する
void StageData::ProcessDebugLaunchRequest(const std::vector<TerrainAABB>& terrainList) {
	//要求が無ければ何もしない
	if (m_debugLaunchDirection == 0) {
		return;
	}

	//要求を取り出して消す（飛ばせなくても消す。1回だけ消費する）
	const int direction = m_debugLaunchDirection;
	m_debugLaunchDirection = 0;

	//プレイヤーに一番近い敵を探す（X座標の差が最小の、撃破・退場・吹っ飛び移動中でない敵）
	const float playerX = playerController.GetPos().x;
	EnemyActor* nearestEnemy = nullptr;
	float nearestDistanceX = 0.0f;
	for (EnemyActor& enemy : vecEnemy_TestList) {
		if (enemy.IsGone() || enemy.GetState() == EnemyState::Launched) {
			continue;
		}
		const float distanceX = std::abs(enemy.GetPos().x - playerX);
		if (nearestEnemy == nullptr || distanceX < nearestDistanceX) {
			nearestEnemy = &enemy;
			nearestDistanceX = distanceX;
		}
	}

	if (nearestEnemy == nullptr) {
		ConsoleLogger::LogF("[StageData] 開発用：飛ばせる敵がいません");
		return;
	}

	//要求を作る（本番では、スマッシュが当たった瞬間に敵が作る）
	LaunchRequest request;
	request.direction = (direction > 0) ? SmashDirection::Back : SmashDirection::Front;
	//飛ばす向き：攻撃側（プレイヤー）から見て、敵がいる側（敵のX ≧ プレイヤーのX なら右）。撃破吹っ飛びと同じ決め方
	request.directionX = (nearestEnemy->GetPos().x >= playerX) ? 1.0f : -1.0f;
	request.defeatFlySpeed = RootGameData::actionTuning.defeatFlyInitialSpeed;

	//行き先を決めて、吹っ飛び移動か壁ドンを始める（【AL-4 10A2】本番と同じ。塞がっていれば壁ドン）
	//壁ドンを始められなかった時は、開発用はノックバックもしない（ログだけ）
	if (!StartLaunchOrWallSlam(*nearestEnemy, request, terrainList)) {
		ConsoleLogger::LogF("[StageData] 開発用：壁ドンを始められないので飛ばしません");
	}
}

//【AL-3 10A1】吹っ飛ばしの行き先を決める（仕様書4-13・図AL3-6）
//【AL-4 10A2】結果を LaunchDecision に広げ、塞がっていた時の壁の情報も返す（仕様書2-2・図AL4-2）
LaunchDecision StageData::DecideLaunch(const EnemyActor& enemy, const LaunchRequest& request,
	const std::vector<TerrainAABB>& terrainList) const {

	LaunchDecision decision;

	//到着のレイヤー：奥＝レイヤー番号+1、手前＝−1
	const int layerStep = (request.direction == SmashDirection::Back) ? 1 : -1;
	const int arrivalLayer = static_cast<int>(enemy.GetLayerID()) + layerStep;

	//【AL-4 10A2】隣のレイヤーがあるか（一番奥で奥へ、一番手前で手前へなら無い＝レイヤーの端という壁）
	const bool hasNextLayer = (arrivalLayer >= 0 && arrivalLayer < static_cast<int>(LayerID::LastLayer));

	//出発の位置・大きさ
	const Vector3 departurePos = enemy.GetPos();
	const Vector3 enemySize = enemy.GetSize();

	//スロットの通し番号（手前から奥へ 0〜14。SlotToWorldZ() の元と同じ「レイヤー×5＋depth」）
	const int depthCount = static_cast<int>(DepthID::LastDepth);
	const int departureDepth = static_cast<int>(enemy.GetDepthID());
	const int departureSlot = static_cast<int>(enemy.GetLayerID()) * depthCount + departureDepth;

	//通し番号を1つずつ進める向き（奥へなら+1、手前へなら−1）
	const int slotStep = layerStep;

	//調べるスロットの数と、最後のスロットの横位置
	//・隣のレイヤーがある：途中の4スロット＋到着地点＝5。横は「出発のX＋飛ばす向き×横のずれ」（ずれは使う瞬間に読む）
	//・隣のレイヤーが無い：レイヤーの端のスロットまで（奥へなら 4−depth、手前へなら depth）。横は出発のXのまま（到着のXが決まらないため）
	int slotMoves = depthCount;
	float endX = departurePos.x + request.directionX * RootGameData::actionTuning.launchOffsetX;
	if (!hasNextLayer) {
		slotMoves = (slotStep > 0) ? (depthCount - 1 - departureDepth) : departureDepth;
		endX = departurePos.x;
	}

	//k番目（出発から数えて何番目）のスロットの横位置：出発〜最後を直線で割り振った位置（k＝0なら出発のX）
	//C++の補足：[&] は「外の変数を参照で使う」ラムダ式（その場で作る小さな関数）
	auto calcSlotX = [&](int k) -> float {
		if (slotMoves <= 0) {
			return departurePos.x;
		}
		const float t = static_cast<float>(k) / static_cast<float>(slotMoves);
		return departurePos.x + (endX - departurePos.x) * t;
	};

	//k番目のスロットの通し番号から、レイヤーとdepthを戻す（割り算の商がレイヤー、余りがdepth）
	auto toSlotPoint = [&](int k, float x, float y) -> SlotPoint {
		const int slot = departureSlot + slotStep * k;
		SlotPoint point;
		point.pos = MakeFloat2(x, y);
		point.layer = static_cast<LayerID>(slot / depthCount);
		point.depth = static_cast<DepthID>(slot % depthCount);
		return point;
	};

	//その高さで、最初に塞がったスロットが何番目かを返す（全部空いていれば slotMoves+1＝最後の向こう）
	auto findFirstBlocked = [&](float flightY) -> int {
		for (int k = 1; k <= slotMoves; ++k) {
			const SlotPoint point = toSlotPoint(k, calcSlotX(k), flightY);
			if (IsLaunchPointBlocked(point.pos.x, point.pos.y, enemySize, point.layer, point.depth, terrainList)) {
				return k;
			}
		}
		return slotMoves + 1;
	};

	//飛行の高さの候補：「出発時の高さ」を優先し、だめなら「1マス上」（隣のレイヤーがある時だけ飛べる）
	//★最初に塞がった k は、出発時の高さの方だけ覚えておく（壁にするのは出発時の高さ）★
	const int firstBlockedAtDeparture = findFirstBlocked(departurePos.y);
	if (hasNextLayer) {
		const float heightCandidates[] = { departurePos.y, departurePos.y + 1.0f };
		const int firstBlocked[] = { firstBlockedAtDeparture, findFirstBlocked(departurePos.y + 1.0f) };
		for (int i = 0; i < 2; ++i) {
			//全部通った高さを使う（今まで通り）
			if (firstBlocked[i] > slotMoves) {
				decision.kind = LaunchDecisionKind::Launch;
				decision.arrival.pos = MakeFloat2(endX, heightCandidates[i]);
				decision.arrival.layer = static_cast<LayerID>(arrivalLayer);
				decision.arrival.depth = enemy.GetDepthID();
				return decision;
			}
		}
	}

	//----- 壁：出発時の高さで最初に塞がったスロット（k）を壁とする -----
	const int k = firstBlockedAtDeparture;
	decision.kind = LaunchDecisionKind::Wall;

	//段階1の行き先：k−1番目のスロット（最後に空いていたスロット。k＝1なら出発地点）。縦は出発時の高さ
	//【depth の凍結】そのスロットが使わない depth なら、出発の側へ戻って、最初に見つかる使う depth のスロットにする
	//（使わない depth に止めると、敵が見えない・当たらない所へ行ってしまうため。出発のスロットは必ず使う depth）
	int stageEndK = k - 1;
	while (stageEndK > 0 && !IsDepthActive(toSlotPoint(stageEndK, 0.0f, 0.0f).depth)) {
		--stageEndK;
	}
	decision.wallStageEnd = toSlotPoint(stageEndK, calcSlotX(stageEndK), departurePos.y);
	const float lastClearZ = SlotToWorldZ(decision.wallStageEnd.layer, decision.wallStageEnd.depth);

	if (k <= slotMoves) {
		//途中で塞がっていた：境目は、最後に空いていたスロットと最初に塞がったスロットのZの中間
		const SlotPoint blocked = toSlotPoint(k, calcSlotX(k), departurePos.y);
		decision.wallBoundaryZ = (lastClearZ + SlotToWorldZ(blocked.layer, blocked.depth)) * 0.5f;

		//最初に塞がった地点が反射壁と重なれば反射壁（他の地形とも重なっていても、反射壁を優先する）
		decision.reflectGimmickIndex = FindOverlappingReflectWall(blocked.pos.x, blocked.pos.y, enemySize, blocked.layer, blocked.depth);
		decision.isReflectWall = (decision.reflectGimmickIndex >= 0);
	}
	else {
		//レイヤーの端の向こう（端まで空いていた）：端そのものは簡易な壁
		//境目は、端のスロットのZから、隣のスロット（1つ内側）との間隔の半分だけ外側
		const SlotPoint inner = toSlotPoint(k - 2, departurePos.x, departurePos.y);
		const float innerZ = SlotToWorldZ(inner.layer, inner.depth);
		decision.wallBoundaryZ = lastClearZ + (lastClearZ - innerZ) * 0.5f;
	}

	ConsoleLogger::LogF("[StageData] 吹っ飛ばしの行き先が塞がっています（ID={}）：{}番目のスロットが壁{}、段階1の行き先 layer={} depth={}、境目のZ={:.1f}、{}",
		enemy.GetEnemyID(), k, (k > slotMoves) ? "（レイヤーの端）" : "",
		static_cast<int>(decision.wallStageEnd.layer), static_cast<int>(decision.wallStageEnd.depth),
		decision.wallBoundaryZ, decision.isReflectWall ? "反射壁" : "簡易な壁");
	return decision;
}

//【AL-4 10A2】その位置・スロットで重なる反射壁を探す（仕様書2-3）
int StageData::FindOverlappingReflectWall(float x, float y, const Vector3& size, LayerID layer, DepthID depth) const {
	for (size_t i = 0; i < vecGimmick_TestList.size(); ++i) {
		const StageGimmickData& gimmick = vecGimmick_TestList[i];

		//反射壁だけを見る
		if (gimmick.gimmickType != Gimmick_ReflectWall) {
			continue;
		}

		//IsOverlappingAny() は「地形リストのどれかと重なっているか」を見る関数なので、
		//1件だけのリストを作って渡し、反射壁1件との重なり判定に流用する（常時ダメージ型の接触判定と同じやり方）
		const std::vector<TerrainAABB> singleGimmickList = { BuildGimmickAABB(gimmick) };
		if (TerrainCollider::IsOverlappingAny(MakeFloat3(x, y, 0.0f), size, layer, depth, singleGimmickList)) {
			return static_cast<int>(i);
		}
	}

	//重なる反射壁は無かった
	return -1;
}

namespace
{
	//【AL-4 10A2】反射壁の追加の重み：小数点以下を切り上げて整数にする
	//浮動小数の誤差（例：2.0のはずが2.0000001）で1つ多く切り上がらないよう、整数に十分近ければその整数を使う
	int CeilWeight(float value) {
		const float rounded = std::round(value);
		if (std::abs(value - rounded) < 0.0001f) {
			return static_cast<int>(rounded);
		}
		return static_cast<int>(std::ceil(value));
	}
}

//【AL-4 10A2】壁ドンの段取りを作る（仕様書2-4・2-6〜2-8）
WallSlamPlan StageData::BuildWallSlamPlan(const EnemyActor& enemy, const LaunchRequest& request, const LaunchDecision& decision,
	const std::vector<TerrainAABB>& terrainList) const {

	//共通値は使う瞬間（＝当たった瞬間）に読み、段取りにコピーする（Act17で変えると、次の壁ドンから効く）
	const ActionTuning& tuning = RootGameData::actionTuning;
	WallSlamPlan plan;

	//段階1の行き先と、壁の演出を出す位置（XY＝段階1の行き先、Z＝境目の描画Z）
	plan.stageEnd = decision.wallStageEnd;
	plan.boundaryPos = MakeFloat3(decision.wallStageEnd.pos.x, decision.wallStageEnd.pos.y, decision.wallBoundaryZ);

	//撃破吹っ飛びの速さは、当たった瞬間にコピーした値をそのまま使う
	plan.defeatFlySpeed = request.defeatFlySpeed;

	//出発地点（判定上の位置・レイヤー・depth。段階2のレイヤー・depthは常に出発側）
	SlotPoint departure;
	departure.pos = MakeFloat2(enemy.GetPos().x, enemy.GetPos().y);
	departure.layer = enemy.GetLayerID();
	departure.depth = enemy.GetDepthID();

	//反射壁なら、向き・威力補正を読む（データの不正値は、使う瞬間に補正してログ）
	bool isReflectWall = false;
	Vector2 reflectDirection = { 0.0f, 0.0f };
	float powerModifier = 0.0f;
	if (decision.isReflectWall && decision.reflectGimmickIndex >= 0 &&
		decision.reflectGimmickIndex < static_cast<int>(vecGimmick_TestList.size())) {
		const GimmickParams& params = vecGimmick_TestList[decision.reflectGimmickIndex].params;
		reflectDirection = params.reflectDirection;
		powerModifier = params.powerModifier;
		isReflectWall = true;

		//向き(0,0)は、簡易な壁として扱う（長さがほぼ0なら正規化できないため、先に弾く）
		if (VectorMath::LengthSq(reflectDirection) < 0.000001f) {
			ConsoleLogger::LogF("[StageData] 反射壁の向きが(0,0)です（ギミック番号={}）。簡易な壁として扱います", decision.reflectGimmickIndex);
			isReflectWall = false;
		}
		//威力補正が負なら0として扱う
		else if (powerModifier < 0.0f) {
			ConsoleLogger::LogF("[StageData] 反射壁の powerModifier が負の値です（値={:.2f}, ギミック番号={}）。0として扱います",
				powerModifier, decision.reflectGimmickIndex);
			powerModifier = 0.0f;
		}
	}
	plan.isReflectWall = isReflectWall;

	if (!isReflectWall) {
		//----- 簡易な壁 -----
		plan.extraWeight = tuning.simpleWallExtraWeight;
		plan.hitStopFrames = tuning.simpleWallHitStopFrames;
		plan.effectID = tuning.simpleWallEffectID;

		//段階2：出発地点（出発側の同じdepth）へ小さな弧で戻る
		plan.bounceEnd = departure;
		plan.bounceArcHeight = tuning.simpleWallBounceArcHeight;

		//撃破の向き：飛ばした向きの逆
		plan.defeatDirectionX = -request.directionX;
		return plan;
	}

	//----- 反射壁 -----
	//追加の重み：簡易な壁の値×powerModifier を小数点以下切り上げ
	plan.extraWeight = CeilWeight(static_cast<float>(tuning.simpleWallExtraWeight) * powerModifier);
	plan.hitStopFrames = tuning.reflectWallHitStopFrames;
	plan.effectID = tuning.reflectWallEffectID;

	//段階2：段階1の行き先のXYから、向き（正規化）×基準距離×powerModifier の位置。レイヤー・depthは出発側、弧は無し
	const Vector2 direction = VectorMath::Normalized(reflectDirection);
	plan.bounceEnd.layer = departure.layer;
	plan.bounceEnd.depth = departure.depth;
	plan.bounceEnd.pos = decision.wallStageEnd.pos; //戻し切ったら段階1の行き先のXY
	plan.bounceArcHeight = 0.0f;

	//埋まる・範囲外なら、向きに沿って1マスずつ戻し、空いた所で止める（0まで戻ったら段階1の行き先のXY）
	const Vector3 enemySize = enemy.GetSize();
	for (float distance = tuning.reflectBaseDistance * powerModifier; distance > 0.0f; distance -= 1.0f) {
		const float x = decision.wallStageEnd.pos.x + direction.x * distance;
		const float y = decision.wallStageEnd.pos.y + direction.y * distance;
		if (!IsLaunchPointBlocked(x, y, enemySize, departure.layer, departure.depth, terrainList)) {
			plan.bounceEnd.pos = MakeFloat2(x, y);
			break;
		}
	}

	//撃破の向き：reflectDirection の横の符号。横が0なら、飛ばした向きの逆
	if (std::abs(direction.x) > 0.0001f) {
		plan.defeatDirectionX = (direction.x > 0.0f) ? 1.0f : -1.0f;
	}
	else {
		plan.defeatDirectionX = -request.directionX;
	}
	return plan;
}

//【AL-4 10A2】「壁に着いた」敵を処理する（仕様書2-6）
void StageData::ProcessWallArrivals(void) {
	for (EnemyActor& enemy : vecEnemy_TestList) {
		//壁に着いた知らせを取り出す（無ければ次の敵へ）
		if (!enemy.TakeWallArrival()) {
			continue;
		}

		//段取りをコピーしておく（この後で敵の状態が変わっても、読む値が変わらないように）
		const WallSlamPlan plan = enemy.GetWallSlamPlan();

		//1. 壁の演出を、境目の位置で再生する（演出IDが0なら何もしない）。Zは少し手前へ出す
		if (plan.effectID != 0) {
			EffectContext context;
			context.originPos = MakeFloat3(plan.boundaryPos.x, plan.boundaryPos.y, plan.boundaryPos.z + DRAW_OFFSET_Z_EFFECT_MARK);
			context.directionX = plan.defeatDirectionX;
			context.ownerID = enemy.GetEnemyID();
			m_effectPlayer.Play(plan.effectID, context);
		}

		//2. 全体ストップを要求する（次のフレームから止まる。止まっている間も演出は動く）
		m_hitStopController.Request(plan.hitStopFrames);

		//3. 出どころ「壁ドン」のヒットの情報：重み＝追加の重み、向き＝撃破の向き、撃破吹っ飛びの速さ＝コピーした値、ノックバック0
		HitInfo info;
		info.weight = plan.extraWeight;
		info.source = AttackSource::WallSlam;
		info.directionX = plan.defeatDirectionX;
		info.knockbackVelocity = { 0.0f, 0.0f };
		info.defeatFlySpeed = plan.defeatFlySpeed;

		//4. 重みを直接足す（被弾ではないので CanBeHitBy() を通さない。吹っ飛び移動中でも足される）
		enemy.ApplyWeight(info);

		//5. 撃破されていたら、壁の所（段階1の行き先）へ移す。撃破されていなければ段階2（跳ね返る）を始める
		if (enemy.IsDefeated()) {
			enemy.SnapToWallPoint();
		}
		else {
			enemy.StartWallBounce();
		}

		ConsoleLogger::LogF("[StageData] 壁に着きました（ID={}）：{}、追加の重み={}、全体ストップ={}F、{}",
			enemy.GetEnemyID(), plan.isReflectWall ? "反射壁" : "簡易な壁", plan.extraWeight, plan.hitStopFrames,
			enemy.IsDefeated() ? "撃破" : "跳ね返り");
	}
}

//【AL-4 巻き込み】飛んでいる敵が、通り道の敵を巻き込む（仕様書3-2・3-3）
void StageData::ProcessInvolvement(void) {
	//★同じ一覧を2重に回す★（飛んでいる側 × 巻き込まれる側）
	//ループの中で一覧に足したり消したりはしない（敵の一覧の要素数は変えない）ので、参照のまま書き換えてよい
	for (EnemyActor& flyer : vecEnemy_TestList) {
		//巻き込める印が立っている敵だけが、飛んでいる側になる
		if (!flyer.CanInvolve()) {
			continue;
		}

		//【AL-5 11A1】到着地点でチェイスの一撃を待っている敵は、巻き込みをしない（止まっているので、通り道ではない）
		if (flyer.IsWaitingForChase()) {
			continue;
		}

		//飛んでいる側の体：見た目上の位置のXYを中心に、当たり判定の大きさの箱（4点四角形にして被弾矩形と重ねる）
		const Vector3 flyerVisualPos = flyer.GetVisualPos();
		const Vector3 flyerSize = flyer.GetSize();
		const std::array<Vector2, 4> flyerQuad = HitboxCollision::MakeQuadFromAABB(
			MakeFloat2(flyerVisualPos.x, flyerVisualPos.y), MakeFloat2(flyerSize.x, flyerSize.y));

		//奥行き：見た目上のZに一番近いスロット（見た目で判定する。判定上のレイヤー・depthは使わない）
		LayerID flyerLayer = LayerID::Layer_Default;
		DepthID flyerDepth = DepthID::Depth_Middle;
		FindNearestSlotForWorldZ(flyerVisualPos.z, flyerLayer, flyerDepth);

		for (EnemyActor& target : vecEnemy_TestList) {
			//自分自身は巻き込まない
			if (&flyer == &target) {
				continue;
			}

			//巻き込まれてよいか（飛んでいる敵・撃破・退場は不可。飛んでいる敵同士が交差しても巻き込まない）
			if (!target.CanBeHitBy(AttackSource::Involve)) {
				continue;
			}

			//この飛行でまだ巻き込んでいないか（同じ飛行で同じ敵は1回だけ）
			if (flyer.HasInvolved(target.GetEnemyID())) {
				continue;
			}

			//XY：飛んでいる側の体と、巻き込まれる側の被弾矩形が重なるか（追加の重みは巻き込みでは使わない）
			int unusedExtraWeight = 0;
			if (!target.FindHurtboxOverlap(flyerQuad, unusedExtraWeight)) {
				continue;
			}

			//奥行き：一番近いスロットが、巻き込まれる側のスロット（レイヤー・depth）と一致するか
			if (flyerLayer != target.GetLayerID() || flyerDepth != target.GetDepthID()) {
				continue;
			}

			//----- 巻き込む -----
			//共通値は巻き込んだ瞬間に読む（Act17で変えると、その場で効く）
			const ActionTuning& tuning = RootGameData::actionTuning;
			HitInfo info;
			info.weight = tuning.involveHitWeight;
			info.source = AttackSource::Involve;
			//向き：飛んでいる側の見た目上のXから見て、巻き込まれる側がいる側（敵のX ≧ 飛んでいる側のX なら右）
			info.directionX = (target.GetPos().x >= flyerVisualPos.x) ? 1.0f : -1.0f;
			info.knockbackVelocity = MakeFloat2(tuning.involveKnockbackSpeedX, tuning.involveKnockbackSpeedY);
			info.defeatFlySpeed = tuning.involveDefeatFlySpeed;
			//局所ストップは巻き込まれた側だけ（飛んでいる側には何も要求しない＝止まらない）
			info.hitStopFrames = tuning.involveHitStopFrames;
			//演出は巻き込まれた側に積み、PlayPendingHitEffects() が被弾矩形の中心で再生する（当たりの演出と同じ形）
			info.hitEffectID = tuning.involveEffectID;

			//光る・局所ストップ・重み。届かなければノックバック、届けば撃破（巻き込みで撃破された敵には印は立たない＝連鎖しない）
			target.NotifyHit(info);

			//この飛行で巻き込んだ敵として覚える
			flyer.AddInvolved(target.GetEnemyID());

			ConsoleLogger::LogF("[StageData] 巻き込み（飛んでいる敵ID={} → 巻き込まれた敵ID={}）：{}",
				flyer.GetEnemyID(), target.GetEnemyID(), target.IsDefeated() ? "撃破" : "ノックバック");
		}
	}
}

//【AL-3 10A1】吹っ飛ばしの経路の1か所が塞がっているか
bool StageData::IsLaunchPointBlocked(float x, float y, const Vector3& size, LayerID layer, DepthID depth,
	const std::vector<TerrainAABB>& terrainList) const {

	//ステージの範囲外（左右の端・上下の端）なら塞がっている（敵の当たり判定の大きさがはみ出すか）
	const float halfWidth = size.x * 0.5f;
	const float halfHeight = size.y * 0.5f;
	if (x - halfWidth < m_stageMinX || x + halfWidth > m_stageMaxX ||
		y - halfHeight < m_stageMinY || y + halfHeight > m_stageMaxY) {
		return true;
	}

	//その位置・そのスロットで、地形一覧（ブロック＋当たるギミック。反射壁は常に当たる扱い）と重なれば塞がっている
	//※一方通行・通り抜けの地形はまだ無い（St2.5で足す時は「塞がっていない」扱いにする）
	return TerrainCollider::IsOverlappingAny(MakeFloat3(x, y, 0.0f), size, layer, depth, terrainList);
}

void StageData::Draw(void) {

#ifdef _DEBUG
	//【ツールの共通の土台】Debug の窓「開発用の調整」（影・光・空・音をタブで切り替える）
	//新しい調整は、タブの中身を描く関数を作って、この一覧に1行足す（窓の作りには触らない）
	{
		const ToolUi::ToolTab tabs[] = {
			{ "影", ShadowLight::DrawShadowTab },
			{ "光", ShadowLight::DrawLightTab },
			{ "空", ShadowLight::DrawSkyTab },
			{ "音", [] { SoundBank::Get().DrawDebugTab(); } }, //メンバ関数なので、何も取り込まないラムダで包む
		};
		ToolUi::DrawTabWindow("開発用の調整###DevTuning", tabs);
	}
#endif

	//【課題】落ち影：このフレームの光のカメラを作る（★影の描き込みより前★：描き込みの間はカメラの行列が光のカメラに替わるため）
	DirectX::XMMATRIX lightView, lightProj, viewToLight;
	ShadowLight::BuildMatrices(RootGameData::camera, lightView, lightProj, viewToLight);
	const bool useShadow = ShadowLight::Get().shadowEnabled && Renderer::IsShadowAvailable();

	//【課題】落ち影：【フェーズ⓪】影の描き込み ── 光のカメラから、影を落とす物の深さをシャドウマップに描く（図K-5）
	//物は透視投影のつもりで描く（キャラの板の起こし等がいつも通りに効く）。行列・深度・シェーダーは Renderer が光のカメラ用に替える
	if (useShadow) {
		Renderer::SetProjectionMode(Projection_Perspective3D);
		Renderer::BeginShadowPass(lightView, lightProj);
		ShadowPassDraw();
		Renderer::EndShadowPass();
	}

	//【課題】落ち影：スカイドームを使うなら、2Dの背景の代わりに空を描く（透視投影・深度なし・一番奥）
	if (ShadowLight::Get().skyDomeEnabled && Obj_SkyDome.IsReady()) {
		Renderer::SetProjectionMode(Projection_Perspective3D);
		Renderer::SetDepthMode(DepthMode_None);
		Obj_SkyDome.Draw();
	}
	else {

	//【フェーズ①】背景 ── 正射影＋深度なし
	//★背景を透視投影で描いてはいけない★
	//BackgroundDraw() は、カメラ座標・画面サイズ・パララックス係数から
	//タイルの位置とサイズをピクセル単位で毎フレーム計算しており、
	//「1ピクセル＝1ワールド単位」という正射影の前提に全面的に依存している。
	//また Obj_BackgroundDepthOverlay は画面サイズちょうどの半透明パネルであり、
	//透視投影では画面を覆いきれない。
	//正射影で先に描くことで、BackgroundDraw() を1行も触らずに従来通り動作する
	Renderer::SetProjectionMode(Projection_Ortho2D);
	Renderer::SetDepthMode(DepthMode_None);

	//背景 → 奥行き演出用の暗幕、の順に一番奥へ描画する
	if (m_isBackgroundInitialized) {
		//背景本体は、パララックス付きのスクロール処理に任せる
		BackgroundDraw();

		//暗幕オーバーレイは、背景と違い「常に画面全体を覆う」ものなので、
		//カメラに合わせて座標をセットし直し、画面に固定表示する
		Vector3 cameraPos = RootGameData::camera.GetPos();

		//【第13週-M2】カメラ座標をそのまま渡すのをやめ、Zだけ固定値にした
		//
		//★M2でカメラZが非ゼロになるため★
		//従来は SetPos(cameraPos) としていたが、そのままだと暗幕のZも一緒に動いて
		//正射影のZ範囲から外れ、画面を覆えなくなる。
		//.XYだけカメラに追従させ、Zは固定値にする
		Obj_BackgroundDepthOverlay.SetPos(
			MakeFloat3(cameraPos.x, cameraPos.y, BACKGROUND_OVERLAY_DRAW_Z)
		);


		//★SetSizeのZ成分（1.0f）は絶対に変更しないこと★
		//板ポリの頂点Zが0.5であるため、実際の描画Zは 0.5 × m_size.z + m_pos.z となる。
		//0.0fに変えると頂点Zが0になり、正射影のニアクリップ面に乗って消える可能性がある
		Obj_BackgroundDepthOverlay.SetSize(MakeFloat3(SCREEN_WIDTH, SCREEN_HEIGHT, 1.0f));
		Obj_BackgroundDepthOverlay.SetColor(MakeColor4(0, 0, 0, 90));
		Obj_BackgroundDepthOverlay.Draw();
	}

	} //【課題】落ち影：スカイドームを使わない時（今までの2Dの背景）の終わり

	//Block / Gimmic → Player → 攻撃判定 → 敵判定 → 弾、の順に描画する

	//【フェーズ②】地形 ── 透視投影＋深度テスト＋書き込み
	//立方体の6面の前後関係、およびブロック同士の前後関係を深度バッファに任せる。
	//これが無いと、後から描いたブロックの側面が手前のブロックを上書きしてしまう
	Renderer::SetProjectionMode(Projection_Perspective3D);
	Renderer::SetDepthMode(DepthMode_TestWrite);

	//【第17週-追加】シースルーの準備（使うかを決め、穴の中心・半径を Renderer へ渡す。1フレームに1回）
	//★BlockDraw()・GimmickDrawOpaque() より前に呼ぶ★（どちらも m_isSeeThroughActiveThisFrame を見るため）
	PrepareSeeThroughForFrame();

	//【課題】落ち影：ここから地形を描き終えるまで、影を受ける（シャドウマップを調べて、影の中を暗くする）
	if (useShadow) {
		Renderer::BeginShadowReceive(viewToLight, ShadowLight::MakeReceiveParams());
	}

	BlockDraw();

	//【AL-2 ギミック描画の3D化】地形として当たるギミックは、ブロックと同じく不透明な立方体＋殻で描く（深度を書く）
	GimmickDrawOpaque();

	//【課題】落ち影：影を受けるのは地形だけ（この後のキャラ・弾・UI は、ドット絵の色が濁らないように受けない）
	if (useShadow) {
		Renderer::EndShadowReceive();
	}

	//【フェーズ③】半透明 ── 透視投影＋深度テストのみ（書き込まない）
	//★描画順を「奥 → 手前」に並べ替えた★
	//このフェーズは深度を書き込まないため、フェーズ③のオブジェクト同士は
	//深度テストで互いを弾けず、描いた順に上書きされる。
	//そのため描画Zが大きい（奥にある）ものから順に描く必要がある。
	//従来の描画順は、Z順とほぼ逆になっていた。
	//　従来：ギミック(-4) → 攻撃判定(-5) → 敵(-2) → 弾(-3) → プレイヤー(-1)
	//　正解：プレイヤー(-1) → 敵(-2) → 弾(-3) → ギミック(-4) → 攻撃判定(-5)
	//深度テストが無効だった頃は描画順が前後関係そのものだったため
	//偶然成立していたが、フェーズ③では色の混ざり方が変わる
	Renderer::SetDepthMode(DepthMode_TestOnly);

	//プレイヤー（オフセット -1。このグループで最も奥）
	//※sceneMainGame::PlayerDraw() から移動してきた
	DrawPlayer();

	//敵（オフセット -2）
	EnemyHitboxDebugDraw();

	//弾（オフセット -3）
	projectileManager.Draw();

	//ギミック（オフセット -4）
	//【AL-2 ギミック描画の3D化】地形として当たらないギミック（半透明の立方体）と、反射壁の矢印
	GimmickDrawTranslucent();

	//【第15週-M0】ゴール（ギミックと同じグループ。半透明の立方体。スタートは描かない）
	GoalDraw();

	//【AL-1 Act17 P4】選んでいる段の判定（薄い白）。攻撃中の判定より先に描き、攻撃中は色付きの判定が上に重なる
	HitboxPreviewDebugDraw();

	//攻撃判定パネル（オフセット -5）
	AttackHitboxDebugDraw();

	//【AL-3 10A1】演出の仮の印（オフセット -6。このグループで最も手前）
	m_effectPlayer.DrawWorld(m_markDrawer);

	//【AL-3 10A1】状態に付く印：スマッシュの方向（方向受付中だけ。オフセット -6）
	SmashDirectionMarkDraw();

	//【AL-5 11A2】状態に付く印：スライドボタンを押している間（オフセット -6）
	SlideDirectionMarkDraw();

	//【AL-5 11A1】状態に付く印：チェイスの対象になる敵（オフセット -6）
	ChaseTargetMarkDraw();

	//【AL-6 13A2】状態に付く印：撃破の予約中の敵（オフセット -6）
	DefeatReservedMarkDraw();

	//注意：StageData::PlayerDraw()の実装はここから削除
	//（RootGameData::charaDataがprotectedであり、RootGameDataを継承していないStageDataからは
	//　直接アクセスできないため。実装仕様書3.1.1節の判断基準に基づき、sceneMainGame側へ移動）
}

//--------------------------------------------------------------------------------------
//【課題】落ち影：影の描き込み（Renderer::BeginShadowPass() と EndShadowPass() の間で呼ぶ）
//--------------------------------------------------------------------------------------
//★いつもの描画の関数をそのまま呼ぶ★
//行列（光のカメラ）・描く先（シャドウマップ）・シェーダー（深さを書く）は Renderer が替えているので、
//影のための描き方を書き写さなくてよい（描き方を直せば、影もそのまま付いて来る＝ピラー④）
void StageData::ShadowPassDraw(void) {

	//地形：ブロック・当たるギミックの立方体（描き込みの間は、殻と輪郭線を飛ばして本体だけを描く。BlockDraw() の中で分ける）
	BlockDraw();
	GimmickDrawOpaque();

	//キャラ：プレイヤー・敵（透明な所を捨てて深さを書くので、ドット絵のシルエットどおりの影になる）
	DrawPlayer();
	EnemyHitboxDebugDraw();
}

void StageData::Uninit(void) {

	//地形ブロック表示用オブジェクトの後始末
	Obj_TerrainPanel.Uninit();
	//【第13週-M3】12辺ラインの解放
	Obj_CubeWireframe.Uninit();

	//立方体の解放（第13週-M1）
	//★Init()で初期化したものは必ずUninit()で解放すること★
	//廃止したcls_IsoTopFace / cls_IsoSideFaceのUninit()も、
	//セットで削除し忘れないよう注意する
	Obj_TerrainCube.Uninit();
	Obj_TerrainCubeOutline.Uninit();

	//攻撃判定可視化用パネルの後始末
	Obj_AttackHitboxPanel.Uninit();

	//【判定の表示を形通りに】判定の形用の頂点バッファも返す（次に入った時、また作り直す）
	if (m_hitboxShapeVB != nullptr) { m_hitboxShapeVB->Release(); m_hitboxShapeVB = nullptr; }
	m_hitboxShapeVBTried = false;

	//【AL-3 10A1】仮の印を描く部品の後始末（再生中の演出も空にしておく）
	m_effectPlayer.Clear();
	m_markDrawer.Uninit();

	//【AL-6 13A2】1枚絵が無い時の仮の帯の後始末
	Obj_OugiBand.Uninit();

	//敵の当たり判定可視化用パネルの後始末
	Obj_EnemyHitboxPanel.Uninit();

	Obj_GimmickPanel.Uninit();
	Obj_GimmickCube.Uninit(); //【AL-2 ギミック描画の3D化】

	//弾の見た目用画像リソースの後始末
	projectileManager.Uninit();

	if (m_isBackgroundInitialized) {
		Obj_Background.Uninit();
		m_isBackgroundInitialized = false;
	}
	Obj_BackgroundDepthOverlay.Uninit();

	//【課題】落ち影：スカイドームを手放す
	Obj_SkyDome.Uninit();
}

bool StageData::Load(const std::string& path, PlayerInitMode mode) {

	//以後のリスポーン時にも同じパスを使い回せるよう、まず覚えておく
	m_currentStagePath = path;

	//----------------------------------------
	//第11週-M5（M5-9）：一時的な構造体に読む → 成功なら引き直す → StageDataのデータと入れ替える
	//----------------------------------------
	//★失敗したら今の状態を保つ★
	//LoadStageData()は一時的な入れ物（loaded）にだけ書くため、失敗してもvecBD_BlockDataList等は一切変わらない。
	//テストプレイ中にファイルの名前を変えてリスポーンしても、今のステージのまま続けられる（確認項目18）
	StageFileContent loaded;
	if (!LoadStageData(loaded, path)) {
		return false;
	}

	//対応表の引き直し（M5-8）：外部画像のIDを、今のマネージャーの中身に合わせて付け替える。結果はトーストとログへ
	ResolveReport resolveReport = loaded.paletteTable.ResolveAll(RootGameData::externalTextures);
	PaletteAssetTable::ShowResolveToasts(resolveReport, true);

	//入れ替える
	//C++20の補足：std::moveは「中身を移す」ための道具。約4MBのマスの配列を写さずに、所有権だけを移す。
	//移した後のloadedの中身は空（未規定）になるが、この関数を抜ければloadedは消えるので問題ない
	vecBD_BlockDataList = std::move(loaded.blockData);
	vecGimmick_TestList = std::move(loaded.gimmickData);

	//【depth の凍結】使わない depth のギミックは、実行中の一覧から外す（ファイルのデータは残る。StageData は保存しないので安全）
	//（必殺技・巻き込み・ギミックの更新・当たりが、まとめて「無い物」として扱える）
	{
		const std::size_t before = vecGimmick_TestList.size();
		std::erase_if(vecGimmick_TestList, [](const StageGimmickData& g) { return !IsDepthActive(g.depthID); });
		if (vecGimmick_TestList.size() != before) {
			ConsoleLogger::LogF("[StageData] depth の凍結：使わない depth のギミック {} 個を、ゲームでは使いません（データは残っています）", before - vecGimmick_TestList.size());
		}
	}
	m_paletteTable = std::move(loaded.paletteTable);
	EditorSize_WIDTH = loaded.editorWidth;
	EditorSize_HEIGHT = loaded.editorHeight;
	now_BgPresetID = static_cast<BackgroundPresetID>(loaded.editorBGPresetID);

	//【第15週-M0】ステージ設定（クリア条件の種類・スタート・ゴール）と、読み込み時に読み捨てた理由を受け取る
	m_stageSettings = loaded.stageSettings;
	m_stageSettingsWarnings = std::move(loaded.stageSettingsWarnings);

	//【第15週-M0】クリア条件の実体を、種類から作る
	//★やり直し・シーンに入る時（Full）だけ作り直す★（＝覚えたことを消す。手引きの「RestartStage() で Reset()」に当たる）
	//復活（Respawn）では作り直さない（一度触れたゴール・一度全滅させた記録は、復活しても満たされたまま）
	//ただし実体が無い・種類が変わった時は、復活でも作る（保険）
	if (mode == PlayerInitMode::Full || !m_clearCondition || m_clearCondition->GetType() != m_stageSettings.clearCondition) {
		m_clearCondition = CreateClearCondition(m_stageSettings.clearCondition);
		m_hasLoggedClear = false;           //クリアログ済みの印も戻す（やり直し＝クリア済み状態もリセット）
		m_hasPendingClearedMoment = false;  //まだ取り出していない「クリアした瞬間」も捨てる
	}

	//【第15週-M0】使うゴールを決める（ステージの大きさ・クリア条件が決まった後）
	ResolveActiveGoal();
	m_isTouchingGoal = false;
	m_isGoalHintActive = false;

	//枠ごとの形を作る（M5-11。当たり判定の組み立て（下のBuildTerrainList）より前に必要）
	BuildSlotShapes();

	//背景画像を、確定したプリセットの画像で（作り直して）初期化する
	//Load()は死亡時・落下時のリスタートでも呼ばれるため、二重Initを避けて必ずUninitしてから作り直す
	if (m_isBackgroundInitialized) {
		Obj_Background.Uninit();
		m_isBackgroundInitialized = false;
	}

	if (now_BgPresetID != BackgroundPresetID::BG_NONE) {
		Obj_Background.Init(BgPreset.Bg_Preset[now_BgPresetID].imgPath);
		//座標・サイズは、毎フレームBackgroundDraw()側で計算し直すため、ここでは設定しない
		m_isBackgroundInitialized = true;
	}

	//確認用ログ（成功時：サイズと要素数を出力）
	ConsoleLogger::LogF("[StageData] テストプレイ用データのロードに成功。Width={} Height={} 要素数={}",
		EditorSize_WIDTH, EditorSize_HEIGHT, vecBD_BlockDataList.size());

	//ステージ配列と共にステージサイズ・枠ごとの形も渡して、地形当たり判定を構築する（第11週-M5：形を渡す。M5-12）
	vecTerrain_StageAABB = BuildTerrainList(vecBD_BlockDataList, EditorSize_WIDTH, EditorSize_HEIGHT, m_slotShapes);

	//地形と全く同じ変換式でスポーン地点を計算する（座標空間を確実に一致させるため）
	GridSystem gridSystem;
	Vector2 spawnWorldPos = gridSystem.GridToWorld(SPAWN_GRID_X, SPAWN_GRID_Y);

	//【第13週-M2】Z を 0.5f から 0.0f へ整理した
	//spawnPos は「プレイヤーの初期ワールド座標（抽象単位）」であり、描画Zではない。
	//他の座標（敵の配置座標など）はすべて Z=0 で統一されているため、これに揃える。
	//プレイヤーの描画Zは PlayableCharacter::Draw() 側で SlotToWorldZ() から算出するため、
	//ここに値を入れる必要は無い
	spawnPos = MakeFloat3(spawnWorldPos.x / GRID_CELL_SIZE, spawnWorldPos.y / GRID_CELL_SIZE, 0.0f);

	//左右端も、spawnPosと全く同じ変換式（GridToWorld→GRID_CELL_SIZEで割る）で求める
	//これにより、地形・スポーン地点・境界のすべてが同じ座標空間で一致する
	Vector2 leftEdgeWorldPos = gridSystem.GridToWorld(0, 0);
	Vector2 rightEdgeWorldPos = gridSystem.GridToWorld(EditorSize_WIDTH, 0);
	m_stageMinX = leftEdgeWorldPos.x / GRID_CELL_SIZE;
	m_stageMaxX = rightEdgeWorldPos.x / GRID_CELL_SIZE;

	//【AL-3 10A1】上下端も同じ変換式で求める（グリッドYは下に行くほど大きいので、0行目が上端、Height行目が下端）
	m_stageMaxY = leftEdgeWorldPos.y / GRID_CELL_SIZE;
	m_stageMinY = gridSystem.GridToWorld(0, EditorSize_HEIGHT).y / GRID_CELL_SIZE;

	//下限は、ステージ下端からさらに数マス分下に余裕を持たせる
	//（グリッドYは下に行くほど大きい値になるため、下端は EditorSize_HEIGHT + 余裕マス数 の位置になる）
	Vector2 bottomEdgeWorldPos = gridSystem.GridToWorld(0, EditorSize_HEIGHT + static_cast<int>(FALL_MARGIN_GRID_CELLS));
	m_fallOutOfBoundsY = bottomEdgeWorldPos.y / GRID_CELL_SIZE;

	//計算したスポーン座標でプレイヤーを初期化する
	//【AL-6 13A1】初期化の種類で分ける
	//Full：今まで通り、キャラデータ・絵・命ごとの状態・ゲージを全て初期化する
	//Respawn：★Init() は呼ばない★（絵を作り直さない・ゲージを残す）。命ごとの状態だけを開始座標で戻す
	if (mode == PlayerInitMode::Respawn) {
		playerController.Respawn(spawnPos);
	}
	else {
		playerController.Init(PlayerCharaID, spawnPos); //引数順が「キャラID→座標」に変わっている点に注意
	}

	//【第15週-M0】スタートがあれば、スタートの足元・スタートのスロットから開始・復活する（仕様書7-1）
	//スタートが無ければ、上の既定の位置（SPAWN_GRID_X, SPAWN_GRID_Y）・中層・Middle のまま（今までと全く同じ）
	if (m_stageSettings.start.has_value()) {
		const StageMarkerData& start = *m_stageSettings.start;

		//足元のマスの中心（抽象単位）。横はマスの中心、縦は「キャラの足元（判定の下端）をマスの下端に合わせる」（敵の生成と同じ置き方）
		//★キャラの大きさは、上の初期化の後で読む★（初期化の前はキャラデータを指していないため）
		//地面にぴったり重なって押し戻しが起きないよう、ほんの少しだけ浮かせる
		constexpr float START_FOOT_LIFT = 0.01f; //マス（例の値）
		const Vector2 footCellCenter = gridSystem.GridToWorld(start.gridX, start.gridY);
		const float footBottomY = footCellCenter.y / GRID_CELL_SIZE - 0.5f;
		const Vector3 playerSize = playerController.GetSize();
		spawnPos = MakeFloat3(footCellCenter.x / GRID_CELL_SIZE, footBottomY + playerSize.y * 0.5f + START_FOOT_LIFT, 0.0f);

		//覚えた開始位置へ置き直し、開始・復活のスロットもスタートのスロットにする
		playerController.SetPos(spawnPos);
		m_spawnLayer = start.layerID;
		m_spawnDepth = ActiveDepthOf(start.depthID); //【depth の凍結】使わない depth のスタートは、同じレイヤーの Middle で使う（D2）
	}
	else {
		//スタートが無い：今まで通り中層・Middle
		m_spawnLayer = LayerID::Layer_Default;
		m_spawnDepth = DepthID::Depth_Middle;
	}

	//開始・復活のスロットへ置く（スタートが無ければ Layer_Default・Depth_Middle のままなので、何も変わらない）
	ApplySpawnSlot();

	//5A2動作確認用の仮配置敵を、毎回作り直す（前回シーン滞在分が残らないよう先にクリア）
	vecEnemy_TestList.clear();

	//第9週-M4：ロードしたギミックデータをそのまま採用する
	//（第11週-M5：ギミックの一覧は、上の「入れ替える」でvecGimmick_TestListへ移し済み）


	//【第15週-M0】クリアログ済みフラグは、上のクリア条件の作り直しと一緒に戻すようにした（復活では戻さない）

	//【AL-1 Act17 P3】「この段を実行」の要求も戻す（インゲームに入る時・やり直しで残さない）
	m_debugAttackStepRequest = -1;

	//【AL-3】全体ストップの残り・要求、止まっている間に覚えた入力も戻す（インゲームに入る時・やり直しで残さない）
	m_hitStopController.Clear();
	m_heldInputs = HeldInputs{};
	m_wasPlayerStopped = false;

	//【第16週-M2】必殺技のカメラ演出の印・前回渡した平行の要求も戻す（必殺技の途中でやり直し・復活しても、平行が残らないように）
	m_isOugiCameraActive = false;
	m_wasFlatCameraRequested = false;

	//【AL-3 10A3】開発用の「一番近い敵を飛ばす」要求も戻す
	m_debugLaunchDirection = 0;

	//【AL-3 10A1】再生中の演出・「この技を実行」の要求も戻す
	m_effectPlayer.Clear();
	m_isDebugSmashRequested = false;

	//【AL-5 11A2】デバッグのQ/Eのスライドの要求も戻す
	m_debugSlideRequest = 0;

	//【AL-5 11A2】スライドの要求（受付中・先行入力）・depth移動の記録・ゲームのフレーム番号・最後の上下も戻す
	m_slideRequest = SlideRequest{};
	m_lastDepthMove = DepthMoveRecord{};
	m_gameFrameCount = 0;
	m_lastPressedVertical = 0;

	//【AL-5 11A1】P3のチェイスの要求も戻す
	m_isDebugChaseRequested = false;

	//【AL-6 13A2】1枚絵の表示の残り・ゲージが光る残りも戻す（復活・やり直しで残さない）
	m_ougiImageFramesLeft = 0;
	m_ougiGaugeFlashFramesLeft = 0;

	//【AL-2 敵基盤3b】直書きの12体（テスト敵）を削除し、ステージファイルから読んだ敵の一覧で作る形にした
	//（今までの配置は、TestStage をエディタで置き直して保存する。仕様書5-7）
	{
		//変換専用のGridSystemを1つ用意する（spawnPos計算と同じ使い方。既定はマスの中心）
		GridSystem enemyGridSystem;

		for (const StageEnemyData& enemyData : loaded.enemyData) {

			//【depth の凍結】使わない depth の敵は生成しない（ファイルのデータは残る。全滅のクリア条件にも数えない）
			if (!IsDepthActive(enemyData.depthID)) {
				ConsoleLogger::LogF("[StageData] depth の凍結：使わない depth の敵（マス=({}, {}), depth={}）は、ゲームでは使いません",
					enemyData.gridX, enemyData.gridY, static_cast<int>(enemyData.depthID));
				continue;
			}

			//判定の高さは、種類の定義表から読む（Act17で変えた値も、生成した瞬間の値で位置を決める）
			const Vector2 collisionSize = GetEnemyTypeDefinition(enemyData.typeID).collisionSize;

			//位置：横はマスの中心、縦は「足元（判定の下端）をマスの下端に合わせる」
			//マスの中心（抽象単位）から半マス下がマスの下端。そこから判定の高さの半分だけ上が、敵の中心
			const Vector2 cellCenterWorld = enemyGridSystem.GridToWorld(enemyData.gridX, enemyData.gridY);
			const float cellCenterX = cellCenterWorld.x / GRID_CELL_SIZE;
			const float cellBottomY = cellCenterWorld.y / GRID_CELL_SIZE - 0.5f;
			const Vector3 enemyPos = MakeFloat3(cellCenterX, cellBottomY + collisionSize.y * 0.5f, 0.0f);

			EnemyActor enemy;
			enemy.Init(enemyPos, enemyData.layerID, enemyData.depthID, enemyData.typeID);

			//生成した時に地形（ブロック）と重なっていたら、ログで警告する（敵は消さない）
			//※ギミックとは同じマスに置けない（エディタの1マス1物の決まり）ので、ブロックだけを見ればよい
			if (TerrainCollider::IsOverlappingAny(enemy.GetPos(), enemy.GetSize(), enemy.GetLayerID(), enemy.GetDepthID(), vecTerrain_StageAABB)) {
				ConsoleLogger::LogF("[StageData] 警告：敵が地形に埋まった位置にいます（マス=({}, {}), layer={}, depth={}）",
					enemyData.gridX, enemyData.gridY, static_cast<int>(enemyData.layerID), static_cast<int>(enemyData.depthID));
			}

			vecEnemy_TestList.push_back(enemy);
		}

		ConsoleLogger::LogF("[StageData] 敵を{}体生成しました", vecEnemy_TestList.size());
	}

	//ここまで到達していれば読み込み成功
	return true;
}

void StageData::Reset(void) {

	//【第5週-M3】プレイ中断時のメモリ完全リセット処理
	//遷移先を問わず、テストプレイで使った論理的な状態を無条件でリセットする

	//①ロード済みステージデータを全て0埋めする（clearだとサイズが変わってしまうためfillを使う）
	std::fill(vecBD_BlockDataList.begin(), vecBD_BlockDataList.end(), 0);

	//②地形当たり判定キャッシュを空にする（次回ロード成功時にBuildTerrainList()で作り直される）
	vecTerrain_StageAABB.clear();

	//③プレイヤーの状態（速度・接地フラグ・ジャンプ保持フラグ）を初期状態に戻す
	//TODO: 8A2でPlayableCharacter経由の呼び出しへ置き換える
	playerController.Init(PlayerCharaID, playerController.GetPos()); //PlayerCharaIDは変更しない（persist方式）

	//5A2動作確認用の仮配置敵も、シーン退場時にリセットする（第5週-M3のメモリ完全リセット方針を踏襲）
	vecEnemy_TestList.clear();

	//④ステージサイズ・背景プリセットの前回値を持ち越さないようにする
	EditorSize_WIDTH = 0;
	EditorSize_HEIGHT = 0;
	now_BgPresetID = BackgroundPresetID::BG_NONE;

	//⑤生成済みの弾を全て消去する（第5週-M3のメモリ完全リセット方針を踏襲）
	projectileManager.Clear();

	//⑥第11週-M5（M5-9）：対応表と枠ごとの形もリセットする（前のステージの画像の紐付けを持ち越さない）
	m_paletteTable.ResetForNewStage();
	m_slotShapes.fill(CalcBlockShape(BlockShapeInput{}));

	//⑦【AL-1 Act17 P3】「この段を実行」の要求も戻す（エディタへ戻る・シーン切り替えで残さない）
	m_debugAttackStepRequest = -1;

	//⑧【AL-3】全体ストップの残り・要求、止まっている間に覚えた入力も戻す（エディタへ戻る・シーン切り替えで残さない）
	m_hitStopController.Clear();
	m_heldInputs = HeldInputs{};
	m_wasPlayerStopped = false;

	//【第16週-M2】必殺技のカメラ演出の印・前回渡した平行の要求も戻す（エディタへ戻る・シーン切り替えで残さない）
	m_isOugiCameraActive = false;
	m_wasFlatCameraRequested = false;

	//⑨【AL-3 10A3】開発用の「一番近い敵を飛ばす」要求も戻す
	m_debugLaunchDirection = 0;

	//⑩【AL-3 10A1】再生中の演出・「この技を実行」の要求も戻す
	m_effectPlayer.Clear();
	m_isDebugSmashRequested = false;

	//⑪【AL-5 11A2】デバッグのQ/Eのスライドの要求も戻す（プレイヤーの移動の部品は、上の playerController.Init() で戻る）
	m_debugSlideRequest = 0;

	//⑫【AL-5 11A2】スライドの要求（受付中・先行入力）・depth移動の記録・ゲームのフレーム番号・最後の上下も戻す
	m_slideRequest = SlideRequest{};
	m_lastDepthMove = DepthMoveRecord{};
	m_gameFrameCount = 0;
	m_lastPressedVertical = 0;

	//⑬【AL-5 11A1】P3のチェイスの要求も戻す（敵の対象の印は、敵の一覧ごと作り直すので残らない）
	m_isDebugChaseRequested = false;

	//⑭【AL-6 13A2】1枚絵の表示の残り・ゲージが光る残りも戻す（余韻・回復待ち・必殺技の先行入力は、上の playerController.Init() で戻る。
	//敵の撃破の予約は、敵の一覧ごと作り直すので残らない）
	m_ougiImageFramesLeft = 0;
	m_ougiGaugeFlashFramesLeft = 0;

	//⑮【第15週-M0】ステージ設定・クリア条件・使うゴール・開始のスロットも戻す（前のステージのクリア状態を持ち越さない）
	m_stageSettings = StageSettings{};
	m_stageSettingsWarnings.clear();
	m_clearCondition.reset();
	m_hasLoggedClear = false;
	m_hasPendingClearedMoment = false;
	m_activeGoal.reset();
	m_isTouchingGoal = false;
	m_isGoalHintActive = false;
	m_goalHintFrameCounter = 0;
	m_spawnLayer = LayerID::Layer_Default;
	m_spawnDepth = DepthID::Depth_Middle;
}

//第11週-M5（M5-11）：対応表から、枠ごとの形（BlockShape）を作り直す
void StageData::BuildSlotShapes(void) {

	//まず全枠を「1マスいっぱい」（内蔵・欠損・未使用の既定）にする
	const BlockShape fullCellShape = CalcBlockShape(BlockShapeInput{});
	m_slotShapes.fill(fullCellShape);

	for (int i = PALETTE_SLOT_MIN; i <= PALETTE_SLOT_MAX; ++i) {

		const PaletteSlot* slot = m_paletteTable.GetSlot(i);
		if (slot == nullptr || slot->kind != PaletteSlotKind::External) {
			continue; //内蔵・未使用は既定のまま
		}

		//外部：1件分の情報があれば、エディタと同じMakeShapeInput()→CalcBlockShape()で形を求める（不28・ピラー③）
		//（isMissingでもSRVと画像の情報は残っているので、形は求められる。1件分の情報そのものが無いときだけ既定のまま）
		const ExternalTextureEntry* entry = RootGameData::externalTextures.FindEntry(slot->assetID);
		if (entry != nullptr) {
			m_slotShapes[i] = CalcBlockShape(MakeShapeInput(*entry));
		}
	}
}

void StageData::ExportDebugJson(void) const {

#ifdef _DEBUG
	//自分自身が持つステージデータを、そのままJSON出力する（第11週-M5：対応表も一緒に出す）
	ExportStageDataToDebugJson(vecBD_BlockDataList, m_paletteTable, EditorSize_WIDTH, EditorSize_HEIGHT, static_cast<int>(now_BgPresetID), TESTPLAY_SAVE_PATH,
		{}, m_stageSettings); //【第15週-M0】ステージ設定も出す（敵の配置データはインゲーム側に無いので空のまま）
#endif
}

Vector3 StageData::GetPlayerVisualPos(void) const {
	//カメラの追従（sceneMainGame側の camera.FollowTo()・SnapCameraToPlayer()）用に、プレイヤーの見た目上の位置だけを返す
	//【AL-5 11A2】移動中は部品の見た目上の位置（出発→到着の直線）、それ以外は判定上の位置
	return playerController.GetVisualPos();
}

int StageData::GetPlayerHP(void) const {
	return playerController.GetHP();
}

int StageData::GetPlayerMaxHP(void) const {
	return playerController.GetMaxHP();
}

bool StageData::IsPlayerFacingRight(void) const {
	//sceneMainGame側のPlayerDraw()呼び出し用に、向きだけを返す
	return playerController.IsFacingRight();
}

Character::CharactersID StageData::GetPlayerCharaID(void) const {
	//sceneMainGame::PlayerDraw()がcharaData配列にアクセスするための添え字を渡す
	return PlayerCharaID;
}

void StageData::DrawPlayer(void) {
	//playerControllerがprivateのため、sceneMainGame側から直接Draw()を呼べない。
	//この公開関数を経由して橋渡しする
	playerController.Draw();
}

void StageData::DebugSwitchCharacter(void) {
	//現在CAESIUSならNOIRへ、それ以外（＝NOIR）ならCAESIUSへトグルする
	if (PlayerCharaID == Character::CharactersID::CAESIUS) {
		PlayerCharaID = Character::CharactersID::NOIR;
	}
	else {
		PlayerCharaID = Character::CharactersID::CAESIUS;
	}

	//【AL-6 13A1】旧 DebugToggleTestCharacter()（Uninit() → Init()）を置き換えた（仕様書2-6）
	//絵を読み込み直し、キャラデータだけを付け替える。位置・レイヤー・depth・クールダウン・ゲージは残す
	//（今までは Init() でレイヤーが Default に戻り、カメラZだけ残る不具合があった。レイヤーが変わらないので SetLayerZ() は要らない）
	playerController.SwitchCharacter(PlayerCharaID);

	//【AL-5 11A2】スライドの要求（受付中・先行入力）も残さない（プレイヤー側の先行入力は SwitchCharacterData() で破棄される）
	m_slideRequest = SlideRequest{};

	ConsoleLogger::LogF("[StageData] キャラを切り替えました（位置・レイヤー・depth・ゲージは保持）");
}

PlayerAttackDebugInfo StageData::GetPlayerAttackDebugInfo(void) const {
	//パラメータ調整の窓に渡す、攻撃の今の状態をまとめて返す
	PlayerAttackDebugInfo info;
	info.charaIndex = static_cast<int>(PlayerCharaID);
	info.isAttacking = playerController.IsAttacking();
	info.stepIndex = playerController.GetCurrentComboStep();
	info.stepFrameCount = playerController.GetCurrentStepFrameCount();
	//【AL-3 10A1】今のアクションの種類・スマッシュのクールダウンの残り
	info.executingKind = playerController.GetExecutingKind();
	info.smashCooldownRemainingSeconds = playerController.GetSmashCooldownRemainingSeconds();
	//【AL-5 11A2】無敵の内訳（被弾後・アクション中）
	info.isPostHitInvincible = playerController.IsPostHitInvincible();
	info.isActionInvincible = playerController.IsActionInvincible();
	//【AL-5 11A1】チェイスの移動フレーム数・今チェイスを出せて候補がいるか
	info.chaseTravelFrames = playerController.GetChaseTravelFrames();
	info.hasChaseCandidate = playerController.CanStartChaseNow() && FindChaseTarget() >= 0;
	return info;
}

void StageData::PlayEffectAtPlayer(int effectID) {
	//プレイヤーの位置（XYはマス、Zはプレイヤーのスロットの描画Zを少し手前へ）で再生する
	const Vector3 playerPos = playerController.GetPos();
	EffectContext context;
	context.originPos = MakeFloat3(playerPos.x, playerPos.y,
		SlotToWorldZ(playerController.GetLayerID(), playerController.GetDepthID()) + DRAW_OFFSET_Z_EFFECT_MARK);
	context.directionX = playerController.IsFacingRight() ? 1.0f : -1.0f;
	m_effectPlayer.Play(effectID, context);
}

//【AL-6 13A1】必殺技のゲージを集める（仕様書2-2〜2-4・図D-1）
void StageData::CollectOugiGauge(float dt) {
	//共通値は使う瞬間に読む
	const ActionTuning& tuning = RootGameData::actionTuning;

	//出どころごとの倍率（添字は AttackSource を数にしたもの）。必殺技は0（必殺技自身のヒットでは溜まらない）
	std::array<float, ATTACK_SOURCE_COUNT> rates{};
	rates[static_cast<size_t>(AttackSource::NormalAttack)] = tuning.ougiRateNormalAttack;
	rates[static_cast<size_t>(AttackSource::Smash)] = tuning.ougiRateSmash;
	rates[static_cast<size_t>(AttackSource::Chase)] = tuning.ougiRateChase;
	rates[static_cast<size_t>(AttackSource::Ougi)] = 0.0f;
	rates[static_cast<size_t>(AttackSource::Involve)] = tuning.ougiRateInvolve;
	rates[static_cast<size_t>(AttackSource::WallSlam)] = tuning.ougiRateWallSlam;

	//倍率の不正値（負）は0として扱う。ログは出どころごとに最初の1回だけ（毎フレーム出さないため）
	//C++の補足：関数の中の static 変数は、最初に通った時に1回だけ作られ、関数を抜けても値が残る
	static std::array<bool, ATTACK_SOURCE_COUNT> s_hasLoggedNegativeRate{};
	for (size_t i = 0; i < ATTACK_SOURCE_COUNT; ++i) {
		if (rates[i] < 0.0f) {
			if (!s_hasLoggedNegativeRate[i]) {
				ConsoleLogger::LogF("[StageData] 必殺技のゲージの倍率が負の値です（出どころ={}, 値={}）。0として扱います", i, rates[i]);
				s_hasLoggedNegativeRate[i] = true;
			}
			rates[i] = 0.0f;
		}
	}

	//全ての敵の記録を取り出して（記録は空になる）、重み×倍率を合計する（1体ごと・1ヒットごとに足された重みの合計）
	float amount = 0.0f;
	for (EnemyActor& enemy : vecEnemy_TestList) {
		const std::array<int, ATTACK_SOURCE_COUNT> weights = enemy.TakeWeightThisFrame();
		for (size_t i = 0; i < ATTACK_SOURCE_COUNT; ++i) {
			amount += static_cast<float>(weights[i]) * rates[i];
		}
	}

	//時間経過の分（スイッチがオンの時だけ）。量の不正値（負）は0として扱う（ログは最初の1回だけ）
	if (tuning.ougiGaugeTimeFillEnabled) {
		float perSecond = tuning.ougiGaugeTimeFillPerSecond;
		static bool s_hasLoggedNegativeTimeFill = false;
		if (perSecond < 0.0f) {
			if (!s_hasLoggedNegativeTimeFill) {
				ConsoleLogger::LogF("[StageData] 時間で溜まる量が負の値です（値={}）。0として扱います", perSecond);
				s_hasLoggedNegativeTimeFill = true;
			}
			perSecond = 0.0f;
		}
		amount += perSecond * dt;
	}

	//足す物が無ければ何もしない
	if (amount <= 0.0f) {
		return;
	}

	//ゲージへ足す。このフレームで満タンになったら1回だけログを出す（確認用）
	const bool wasFull = playerController.IsOugiGaugeFull();
	playerController.AddOugiGauge(amount);
	if (!wasFull && playerController.IsOugiGaugeFull()) {
		ConsoleLogger::LogF("[StageData] 必殺技のゲージが満タンになりました（値={:.2f}）", playerController.GetOugiGaugeValue());
	}
}

//【第16週-M3】再生中の演出の画面の揺れの合計（マス）を返すだけ（足し合わせは演出の実行器が行う）
Vector2 StageData::CalcCameraShakeOffsetCells(void) const {
	return m_effectPlayer.CalcCameraShakeOffsetCells();
}

//【AL-6 13A2】演出の時計（1描画フレームに1回）
void StageData::AdvanceEffects(void) {
	//演出の実行器を1フレーム進める（今まで通り）
	m_effectPlayer.Advance();

	//1枚絵の表示の残り・ゲージが光る残りを1減らす（全体ストップ中も減る＝演出の時計で数える）
	if (m_ougiImageFramesLeft > 0) {
		m_ougiImageFramesLeft--;
	}
	if (m_ougiGaugeFlashFramesLeft > 0) {
		m_ougiGaugeFlashFramesLeft--;
	}

	//【第15週-M0】ゴールの点滅の時計を進める（演出の時計なので、一時停止中・詳細ガイド表示中は止まる）
	//あふれないよう、十分大きな数で0へ戻す（点滅の周期の倍数にしておけば、戻した瞬間も見た目が跳ばない）
	m_goalHintFrameCounter = (m_goalHintFrameCounter + 1) % 3600;
}

//【AL-6 13A2】必殺技ボタンを処理する（図D-3）
bool StageData::ProcessOugiButton(bool isBufferedExecution) {
	//満タンでない
	if (!playerController.IsOugiGaugeFull()) {
		if (isBufferedExecution) {
			//先行入力の実行の瞬間に満タンでなければ捨てる（光らせない）
			ConsoleLogger::LogF("[StageData] 必殺技の先行入力を捨てました（ゲージが満タンではありません）");
		}
		else {
			//押した瞬間なら、ゲージを一瞬光らせる（先行入力にもしない）
			m_ougiGaugeFlashFramesLeft = RootGameData::actionTuning.ougiGaugeFlashFrames;
		}
		return false;
	}

	//満タンで、今出せるなら発動する
	if (playerController.CanExecuteOugiNow()) {
		ExecuteOugi();
		return true;
	}

	//今出せない：押した瞬間なら先行入力として覚える（受付ウィンドウが開いた瞬間か段の終了の早い方・到着・余韻の終わりに出る）
	if (!isBufferedExecution) {
		playerController.BufferOugi();
	}
	else {
		ConsoleLogger::LogF("[StageData] 必殺技の先行入力を捨てました（今は出せません）");
	}
	return false;
}

//【AL-6 13A2】必殺技を発動する（押したフレームの処理。図D-4）
void StageData::ExecuteOugi(void) {
	//共通値・キャラのデータは、押した瞬間に読んで全てコピーする（設定値は参照、発生した瞬間の値はコピー）
	const ActionTuning& tuning = RootGameData::actionTuning;
	const CharacterPlayableData& data = RootGameData::playableData[static_cast<size_t>(PlayerCharaID)];
	const OugiData& ougi = data.ougi;

	//【第16週-M2】必殺技のカメラ演出の印を立てる（全体ストップが明けて余韻が終わるまで、カメラに平行を求める）
	//※このステップの画面判定（下の IsRectOnScreenThisFrame()）は、まだ斜めの今の角度で行う
	m_isOugiCameraActive = true;

	//----- ① ゲージを全部使う -----
	playerController.ConsumeOugiGauge();

	//----- ② OugiData を全部コピーする（上書きの組は ResolveTuning() で決める。不正値は使う瞬間に補正してログ） -----
	const int hitWeight = ResolveTuning(ougi.overrideHitWeight, ougi.hitWeight, tuning.defaultOugiHitWeight); //負の補正は敵の ApplyWeight() が行う
	const Vector2 knockbackVelocity = MakeFloat2(
		ResolveTuning(ougi.overrideKnockback, ougi.knockbackSpeedX, tuning.ougiKnockbackSpeedX),
		ResolveTuning(ougi.overrideKnockback, ougi.knockbackSpeedY, tuning.ougiKnockbackSpeedY));
	const float defeatFlySpeed = ResolveTuning(ougi.overrideDefeatFlySpeed, ougi.defeatFlySpeed, tuning.ougiDefeatFlySpeed);
	const OugiKnockbackDirMode dirMode = ougi.knockbackDirMode;

	//全体ストップ（負なら0。上限は HitStopController が globalHitStopMaxFrames で切る）
	int stopFrames = ResolveTuning(ougi.overrideStopFrames, ougi.stopFrames, tuning.defaultOugiStopFrames);
	if (stopFrames < 0) {
		ConsoleLogger::LogF("[StageData] 必殺技の全体ストップが負の値です（値={}）。0として扱います", stopFrames);
		stopFrames = 0;
	}

	//余韻（負なら0）
	int recoveryFrames = ResolveTuning(ougi.overrideRecoveryFrames, ougi.recoveryFrames, tuning.defaultOugiRecoveryFrames);
	if (recoveryFrames < 0) {
		ConsoleLogger::LogF("[StageData] 必殺技の余韻が負の値です（値={}）。0として扱います", recoveryFrames);
		recoveryFrames = 0;
	}

	//回復の割合（0〜1の外は補正）・固定値（負なら0）
	float healRatio = ougi.healRatio;
	if (healRatio < 0.0f || healRatio > 1.0f) {
		const float clamped = (healRatio < 0.0f) ? 0.0f : 1.0f;
		ConsoleLogger::LogF("[StageData] 必殺技の回復の割合が範囲外です（値={}）。{}として扱います", healRatio, clamped);
		healRatio = clamped;
	}
	int healAmount = ougi.healAmount;
	if (healAmount < 0) {
		ConsoleLogger::LogF("[StageData] 必殺技の回復の固定値が負の値です（値={}）。0として扱います", healAmount);
		healAmount = 0;
	}

	//回復の量＝最大HP×割合（切り上げ）＋固定値。押した瞬間に決めて覚える（図D-11）
	const int pendingHeal = static_cast<int>(std::ceil(static_cast<float>(playerController.GetMaxHP()) * healRatio)) + healAmount;

	//----- ③ 一括判定：プレイヤーの判定上のレイヤーの全depthで、画面に映っている敵（仕様書3-5・3-6） -----
	const LayerID playerLayer = playerController.GetLayerID();
	int hitEnemyCount = 0;
	for (EnemyActor& enemy : vecEnemy_TestList) {
		//撃破・退場は当たらない
		if (enemy.IsGone()) {
			continue;
		}

		//判定に使うスロットと描画Z・見た目上のずれ
		//吹っ飛び移動中は見た目上で判定する（見た目上のZに一番近いスロットのレイヤー・見た目上の位置。図全体-3）
		const Vector3 visualPos = enemy.GetVisualPos();
		LayerID slotLayer = enemy.GetLayerID();
		float drawZ = SlotToWorldZ(enemy.GetLayerID(), enemy.GetDepthID());
		Vector2 visualOffset = MakeFloat2(0.0f, 0.0f);
		if (enemy.GetState() == EnemyState::Launched) {
			DepthID nearestDepth = DepthID::Depth_Middle;
			FindNearestSlotForWorldZ(visualPos.z, slotLayer, nearestDepth);
			drawZ = visualPos.z;
			visualOffset = MakeFloat2(visualPos.x - enemy.GetPos().x, visualPos.y - enemy.GetPos().y);
		}

		//別のレイヤーは当たらない
		if (slotLayer != playerLayer) {
			continue;
		}

		//被弾判定の矩形のどれかが画面に映っているか。追加の重みは、映っている矩形のうち最大の1つ
		bool isOnScreen = false;
		int maxExtraWeight = 0;
		for (const Hurtbox& hurtbox : enemy.GetHurtboxes()) {
			const Vector2 center = MakeFloat2(hurtbox.center.x + visualOffset.x, hurtbox.center.y + visualOffset.y);
			if (!IsRectOnScreenThisFrame(center, hurtbox.size, drawZ)) {
				continue;
			}
			if (!isOnScreen || hurtbox.extraWeight > maxExtraWeight) {
				maxExtraWeight = hurtbox.extraWeight;
			}
			isOnScreen = true;
		}
		if (!isOnScreen) {
			continue;
		}

		//被弾してよいか（吹っ飛び移動中も必殺技なら可）
		if (!enemy.CanBeHitBy(AttackSource::Ougi)) {
			continue;
		}

		//OugiData の写しから HitInfo を組み立てる（局所ストップ0・演出IDなし・巻き込みの印は立たない・隣のレイヤーへは飛ばさない）
		HitInfo info;
		info.weight = hitWeight + maxExtraWeight;
		info.source = AttackSource::Ougi;
		info.directionX = DecideOugiDirectionX(visualPos.x, dirMode);
		info.knockbackVelocity = knockbackVelocity;
		info.defeatFlySpeed = defeatFlySpeed;
		info.hitStopFrames = 0;
		info.hitEffectID = 0;
		info.isLaunchHit = false;
		enemy.NotifyHit(info);
		hitEnemyCount++;
	}

	//----- ④ 破壊可能ギミック：同じレイヤーで画面に映っている、壊れていない破壊可能型を壊す（仕様書3-8。ゲージは溜まらない） -----
	int destroyedGimmickCount = 0;
	for (StageGimmickData& gimmick : vecGimmick_TestList) {
		if (gimmick.gimmickType != Gimmick_Destructible || gimmick.isDestroyed || gimmick.layerID != playerLayer) {
			continue;
		}
		const TerrainAABB aabb = BuildGimmickAABB(gimmick);
		if (!IsRectOnScreenThisFrame(MakeFloat2(aabb.pos.x, aabb.pos.y), MakeFloat2(aabb.size.x, aabb.size.y),
			SlotToWorldZ(gimmick.layerID, gimmick.depthID))) {
			continue;
		}
		//耐久を0にして、既存の破壊の流れへ（ダメージ0で呼べば、耐久0以下なので壊れる）
		gimmick.currentDurability = 0;
		ApplyDamageToDestructible(gimmick, 0.0f);
		destroyedGimmickCount++;
	}

	//----- ⑤ 敵の弾：同じレイヤーで画面に映っている敵の弾を消し、消えた位置に仮の印を出す（仕様書3-8） -----
	//C++の補足：[&] は外の変数（playerLayer・this）を参照でつかまえるラムダ。ProjectileManager は「消すか」をこれに聞くだけ
	const std::vector<Projectile> clearedBullets = projectileManager.DeactivateEnemyProjectilesIf(
		[&](const Projectile& projectile) {
			return projectile.layerID == playerLayer &&
				IsRectOnScreenThisFrame(MakeFloat2(projectile.pos.x, projectile.pos.y), projectile.hitboxSize,
					SlotToWorldZ(projectile.layerID, projectile.depthID));
		});
	for (const Projectile& bullet : clearedBullets) {
		PlayEffectAtSlot(tuning.ougiBulletClearEffectID, MakeFloat2(bullet.pos.x, bullet.pos.y), bullet.layerID, bullet.depthID);
	}

	//----- ⑥ 全体ストップを要求する（次のフレームから。0なら止まらない。上限は HitStopController が切ってログ） -----
	if (stopFrames > 0) {
		m_hitStopController.Request(stopFrames);
	}

	//----- ⑦ 演出：1枚絵（ストップの最初から、演出の時計で数える）→ キャラの必殺技の演出（0ならキャラの effectID） -----
	m_ougiImageFramesLeft = (tuning.ougiImageDisplayFrames > 0) ? tuning.ougiImageDisplayFrames : 0;
	PlayEffectAtPlayer(ResolveActionEffectID(data.ougiEffectID, data));

	//----- ⑧ 余韻と回復の量をプレイヤーに渡す（攻撃の段の最中なら、その段は終わる） -----
	playerController.StartOugi(recoveryFrames, pendingHeal);

	ConsoleLogger::LogF("[StageData] 必殺技を発動：敵{}体・ギミック{}個・敵の弾{}発、ストップ{}F・余韻{}F・回復{}",
		hitEnemyCount, destroyedGimmickCount, clearedBullets.size(), stopFrames, recoveryFrames, pendingHeal);
}

//【AL-6 13A2】矩形が今フレームのカメラで画面に映っているか（図全体-8）
bool StageData::IsRectOnScreenThisFrame(Vector2 center, Vector2 size, float worldZ) const {
	//画面の端の余裕（負なら0。ログは毎回出さない＝呼ばれる回数が多いため、補正だけする）
	const float margin = (std::max)(RootGameData::actionTuning.ougiScreenMargin, 0.0f);

	//今フレームのカメラ：XYはプレイヤーの見た目上の位置を、追従とクランプに通した値（カメラ自体は動かさない）。Zは今フレームのカメラZ
	//【第16週-M2】sceneMainGame が FixedUpdate() の後で FollowTo() に渡すのと同じ位置を、CalcFollowedPos() で予測する
	//（遅れて付いてくるカメラで「このステップの最後に実際に映る範囲」に合わせる。攻撃入力の位置ではプレイヤーの位置はもう決まっている）
	const Vector3 followedPos = RootGameData::camera.CalcFollowedPos(playerController.GetVisualPos() * GRID_CELL_SIZE);
	const Vector3 predictedBasePos = MakeFloat3(followedPos.x, followedPos.y, CalcCurrentCameraLayerZ());

	//【第16週-M2】ビュー行列は、描画と同じ計算の芯（CalcViewMatrix()）で作る（手で描画の計算を再現しない）
	//見下ろし角度は今の角度（このフレームの FrameUpdate() で寄せた後の値。押したフレームなので、まだ斜め）
	//平行になり終わってから判定し直すことはしない
	const DirectX::XMMATRIX view = RootGameData::camera.CalcViewMatrix(predictedBasePos, RootGameData::camera.GetPitchDegree());

	//射影は、今の描画モードに関係なく透視投影（インゲームの描画と同じ行列）
	//ビュー × 射影 を1つの行列にまとめておく（4隅すべてに同じ行列を掛けるため）
	const DirectX::XMMATRIX viewProjection = view * Renderer::GetPerspectiveProjectionMatrix();

	//矩形の4隅（マス）
	const float halfW = size.x * 0.5f;
	const float halfH = size.y * 0.5f;
	const std::array<Vector2, 4> corners = {
		MakeFloat2(center.x - halfW, center.y + halfH),
		MakeFloat2(center.x + halfW, center.y + halfH),
		MakeFloat2(center.x + halfW, center.y - halfH),
		MakeFloat2(center.x - halfW, center.y - halfH),
	};

	//4隅をワールド座標（マス×セルの大きさ、Zはスロットの描画Z）にして、ビュー × 射影 を掛け、wで割る
	bool hasPoint = false;
	float minX = 0.0f, maxX = 0.0f, minY = 0.0f, maxY = 0.0f;
	for (const Vector2& corner : corners) {
		const DirectX::XMVECTOR point = DirectX::XMVectorSet(
			corner.x * GRID_CELL_SIZE,
			corner.y * GRID_CELL_SIZE,
			worldZ,
			1.0f);
		const DirectX::XMVECTOR projected = DirectX::XMVector4Transform(point, viewProjection);

		//w が0以下（カメラの前にない点）は映っていない扱い
		const float w = DirectX::XMVectorGetW(projected);
		if (w <= 0.0f) {
			continue;
		}
		const float x = DirectX::XMVectorGetX(projected) / w;
		const float y = DirectX::XMVectorGetY(projected) / w;

		//射影後の範囲（最小〜最大）を広げる
		if (!hasPoint) {
			minX = maxX = x;
			minY = maxY = y;
			hasPoint = true;
		}
		else {
			minX = (std::min)(minX, x);
			maxX = (std::max)(maxX, x);
			minY = (std::min)(minY, y);
			maxY = (std::max)(maxY, y);
		}
	}
	if (!hasPoint) {
		return false;
	}

	//射影後の範囲と、画面の範囲（−1−余裕〜1＋余裕）が重なれば映っている
	//（4隅だけで見ないので、画面より大きな矩形が画面を覆っている時も拾える）
	const float limit = 1.0f + margin;
	return maxX >= -limit && minX <= limit && maxY >= -limit && minY <= limit;
}

//【AL-6 13A2】必殺技で飛ばす向きを決める（仕様書3-6の表）
float StageData::DecideOugiDirectionX(float enemyX, OugiKnockbackDirMode mode) const {
	const float facing = playerController.IsFacingRight() ? 1.0f : -1.0f;
	switch (mode) {
	case OugiKnockbackDirMode::PlayerFacing:
		return facing;
	case OugiKnockbackDirMode::OppositeOfFacing:
		return -facing;
	case OugiKnockbackDirMode::AwayFromPlayer:
	default: {
		//敵がプレイヤーより左なら左、右なら右、同じXならプレイヤーの向き
		const float playerX = playerController.GetVisualPos().x;
		if (enemyX < playerX) {
			return -1.0f;
		}
		if (enemyX > playerX) {
			return 1.0f;
		}
		return facing;
	}
	}
}

//【AL-6 13A2】状態に付く印：撃破の予約中の敵の上（チェイスの対象の印より少し上）に、金色の仮の印を描く
void StageData::DefeatReservedMarkDraw(void) {
	for (const EnemyActor& enemy : vecEnemy_TestList) {
		if (!enemy.IsDefeatReserved()) {
			continue;
		}
		const Vector3 visualPos = enemy.GetVisualPos();
		const float markY = visualPos.y + enemy.GetSize().y * 0.5f + 1.2f;
		m_markDrawer.Draw(MakeFloat3(visualPos.x, markY, visualPos.z + DRAW_OFFSET_Z_EFFECT_MARK), MakeColor4(255, 210, 40, 230), 0.5f);
	}
}

//【AL-6 13A2】画面に貼り付く物（必殺技の1枚絵・仮の帯）を描く（フェーズ④）
void StageData::DrawScreenOverlay(void) {
	//表示の残りが無ければ何もしない
	if (m_ougiImageFramesLeft <= 0) {
		return;
	}

	//画面の中央：正射影では cls_Object::Draw() がカメラのXYを引くので、カメラのXYを足して打ち消す（UIのボタンと同じ置き方）
	//Zは0（正射影のZ範囲の中。カメラZは正射影では使われない）
	const Vector3 cameraPos = RootGameData::camera.GetPos();
	const Vector3 screenCenter = MakeFloat3(cameraPos.x, cameraPos.y, 0.0f);

	//1枚絵が読み込めていれば、画面の中央に大きく描く（大きさは仮）
	if (playerController.HasOugiIllustration()) {
		playerController.DrawOugiIllustration(screenCenter, MakeFloat3(SCREEN_WIDTH * 0.8f, SCREEN_HEIGHT * 0.6f, 0.0f));
		return;
	}

	//パスが空・読み込みに失敗：画面の中央を横切る半透明の帯（仮）
	Obj_OugiBand.SetPos(screenCenter);
	Obj_OugiBand.SetSize(MakeFloat3(SCREEN_WIDTH, SCREEN_HEIGHT * 0.25f, 0.0f));
	Obj_OugiBand.SetColor(MakeColor4(255, 220, 120, 140));
	Obj_OugiBand.Draw();
}

//【AL-5 11A2】演出を、指定した位置・スロットで再生する
void StageData::PlayEffectAtSlot(int effectID, Vector2 pos, LayerID layer, DepthID depth) {
	//XYはマス、Zはそのスロットの描画Zを少し手前へ（PlayEffectAtPlayer() と同じ出し方）
	EffectContext context;
	context.originPos = MakeFloat3(pos.x, pos.y, SlotToWorldZ(layer, depth) + DRAW_OFFSET_Z_EFFECT_MARK);
	context.directionX = playerController.IsFacingRight() ? 1.0f : -1.0f;
	m_effectPlayer.Play(effectID, context);
}

//【AL-5 11A2】今フレームのカメラZを求める（図全体-8）
float StageData::CalcCurrentCameraLayerZ(void) const {
	//移動していない時：判定上のレイヤーのZ
	if (!playerController.IsInLayerTransition()) {
		return CalcCameraZForLayer(playerController.GetLayerID());
	}

	//移動中：出発のレイヤーのZ → 到着のレイヤーのZ を補間する
	const LayerTransition& transition = playerController.GetLayerTransition();
	const float departureZ = CalcCameraZForLayer(transition.GetDeparture().layer);
	const float arrivalZ = CalcCameraZForLayer(transition.GetArrival().layer);

	//スムーズステップ：t × t × (3 − 2t)。始めと終わりがゆっくり、真ん中が速い（急に動き出さず、急に止まらない）
	const float t = transition.GetProgress();
	const float smoothT = t * t * (3.0f - 2.0f * t);
	return departureZ + (arrivalZ - departureZ) * smoothT;
}

//【AL-5 11A2】プレイヤーをその位置・スロットに置けるか（仕様書2-10・図AL5-3）
bool StageData::CanPlacePlayerAt(LayerID layer, DepthID depth, Vector2 pos, const std::vector<TerrainAABB>& terrainList) const {
	//共通値は使う瞬間に読む
	const ActionTuning& tuning = RootGameData::actionTuning;
	const float tolerance = tuning.placeOverlapTolerance;
	const float margin = tuning.placeClearanceMargin;

	//縮める量 ≧ 広げる量なら、大小関係が崩れているのでログ（1回だけ。値は直さずそのまま使う）
	if (tolerance >= margin) {
		static bool s_hasLoggedOrder = false; //関数の中のstatic変数：プログラム中ずっと1つだけ残る
		if (!s_hasLoggedOrder) {
			ConsoleLogger::LogF("[StageData] 埋まりの縮める量（{}）が嵌りの広げる量（{}）以上です。縮める量 < 広げる量にしてください",
				tolerance, margin);
			s_hasLoggedOrder = true;
		}
	}

	//プレイヤーの体の大きさ（マス）
	const Vector3 bodySize = playerController.GetSize();
	const float halfWidth = bodySize.x * 0.5f;
	const float halfHeight = bodySize.y * 0.5f;

	//ステージの左右の端・上下の端（上はステージの高さ、下は落下判定の高さ）の外なら置けない
	if (pos.x - halfWidth < m_stageMinX || pos.x + halfWidth > m_stageMaxX ||
		pos.y + halfHeight > m_stageMaxY || pos.y - halfHeight < m_fallOutOfBoundsY) {
		return false;
	}

	//判定①埋まらないか：体の箱を上下左右とも tolerance だけ縮め（幅・高さは2倍ずつ減る）、地形と重なれば埋まる
	//縮めすぎて0以下にならないよう、最小でもごく小さい箱にする
	constexpr float MIN_BOX_SIZE = 0.01f;
	const float shrunkWidth = (std::max)(bodySize.x - tolerance * 2.0f, MIN_BOX_SIZE);
	const float shrunkHeight = (std::max)(bodySize.y - tolerance * 2.0f, MIN_BOX_SIZE);
	if (TerrainCollider::IsOverlappingAny(MakeFloat3(pos.x, pos.y, 0.0f), MakeFloat3(shrunkWidth, shrunkHeight, 0.0f),
		layer, depth, terrainList)) {
		return false;
	}

	//判定②嵌らないか：軸ごとに、体の両側へ幅 margin の細い箱を作り、両側とも地形に重なれば嵌る（片側だけなら普通）
	//細い箱の「軸に沿わない方向の長さ」は、判定①の縮めた体の長さにする
	//（床に立っている時、左右の細い箱が床の表面にわずかに触れただけで「両側に地形がある」と見なさないため）
	if (margin > 0.0f) {
		//左右の軸：左の箱の中心X＝体の左端から margin/2 だけ外、右も同じ
		const Vector3 sideBoxSize = MakeFloat3(margin, shrunkHeight, 0.0f);
		const bool isLeftBlocked = TerrainCollider::IsOverlappingAny(
			MakeFloat3(pos.x - halfWidth - margin * 0.5f, pos.y, 0.0f), sideBoxSize, layer, depth, terrainList);
		const bool isRightBlocked = TerrainCollider::IsOverlappingAny(
			MakeFloat3(pos.x + halfWidth + margin * 0.5f, pos.y, 0.0f), sideBoxSize, layer, depth, terrainList);
		if (isLeftBlocked && isRightBlocked) {
			return false;
		}

		//上下の軸：上の箱の中心Y＝体の上端から margin/2 だけ外、下も同じ
		const Vector3 verticalBoxSize = MakeFloat3(shrunkWidth, margin, 0.0f);
		const bool isTopBlocked = TerrainCollider::IsOverlappingAny(
			MakeFloat3(pos.x, pos.y + halfHeight + margin * 0.5f, 0.0f), verticalBoxSize, layer, depth, terrainList);
		const bool isBottomBlocked = TerrainCollider::IsOverlappingAny(
			MakeFloat3(pos.x, pos.y - halfHeight - margin * 0.5f, 0.0f), verticalBoxSize, layer, depth, terrainList);
		if (isTopBlocked && isBottomBlocked) {
			return false;
		}
	}

	//どれにも当たらなければ置ける
	return true;
}

//【AL-5 11A2】スライドを実行する（仕様書3-1・3-3）
bool StageData::TryExecuteSlide(const SlideRequest& request, bool ignoreCooldown, const std::vector<TerrainAABB>& terrainList) {
	const int direction = request.direction;

	//方向は+1（奥）か−1（手前）だけ
	if (direction != 1 && direction != -1) {
		return false;
	}

	//すでにレイヤー間移動中なら何もしない（移動中の押下は先行入力になるので、普段はここまで来ない）
	if (playerController.IsInLayerTransition()) {
		return false;
	}

	//実行する瞬間にクールダウン中なら捨てる（先行入力の実行の瞬間など。不発ではないので印も出さない）
	if (!ignoreCooldown && !playerController.IsSlideCooldownReady()) {
		ConsoleLogger::LogF("[StageData] スライドを捨てました（クールダウン中）");
		return false;
	}

	//共通値・キャラのデータは使う瞬間に読む
	const ActionTuning& tuning = RootGameData::actionTuning;
	const CharacterPlayableData& data = RootGameData::playableData[static_cast<size_t>(PlayerCharaID)];

	//出発＝今の判定上の位置・スロット（見えている位置。消える演出はここに出す）
	const Vector3 playerPos = playerController.GetPos();
	const LayerID departureLayer = playerController.GetLayerID();
	const DepthID visibleDepth = playerController.GetDepthID();

	//取り消し（仕様書3-3）：押した時に取り消し候補になっていて、押した後に別のdepth移動が無ければ（記録のフレームが押したフレームより後でなければ）、
	//depthを戻した位置から出発する。★実際に戻すのは移動を始める瞬間★（その瞬間に消えるので見えない。不発なら戻さない）
	const bool shouldRestoreDepth = request.cancelDepthMove && m_lastDepthMove.isValid && m_lastDepthMove.frame <= request.pressFrame;
	const DepthID departureDepth = shouldRestoreDepth ? request.depthToRestore : visibleDepth;

	//到着のレイヤー＝今のレイヤー＋方向（奥＝+1）。範囲外（端のレイヤーからさらに外）なら不発
	const int arrivalLayerIndex = static_cast<int>(departureLayer) + direction;
	bool canSlide = (arrivalLayerIndex >= 0 && arrivalLayerIndex < static_cast<int>(LayerID::LastLayer));

	//着き先：隣のレイヤーの同じdepth番号、XYは今の位置のまま。「今の高さ」→「1マス上」の順で置けるかを試す
	//★経路は調べない★（消えているので、突き抜ける絵が出ない）
	SlotPoint arrival;
	if (canSlide) {
		arrival.layer = static_cast<LayerID>(arrivalLayerIndex);
		arrival.depth = departureDepth;

		const float candidateHeights[] = { playerPos.y, playerPos.y + 1.0f };
		canSlide = false;
		for (float candidateY : candidateHeights) {
			const Vector2 candidatePos = MakeFloat2(playerPos.x, candidateY);
			if (CanPlacePlayerAt(arrival.layer, arrival.depth, candidatePos, terrainList)) {
				arrival.pos = candidatePos;
				canSlide = true;
				break;
			}
		}
	}

	//不発：クールダウンを消費しない・取り消しもしない。「行けない」の仮の印をプレイヤーの位置に出す
	if (!canSlide) {
		ConsoleLogger::LogF("[StageData] スライド不発（方向={}）：行き先に置けません", (direction > 0) ? "奥" : "手前");
		PlayEffectAtSlot(tuning.slideFailEffectID, MakeFloat2(playerPos.x, playerPos.y), departureLayer, visibleDepth);
		return false;
	}

	//攻撃中なら、その段を終える（通常のキャンセルと同じ。出た弾は飛び続け、多段の残りは出ない）
	playerController.CancelCurrentAction();

	//取り消し：直前のdepth移動を戻してから出発する（StartLayerTransition() は今のdepthを出発として覚えるため、先に戻す）
	if (shouldRestoreDepth) {
		playerController.SetDepthID(departureDepth);
		ConsoleLogger::LogF("[StageData] 直前のdepth移動を取り消しました（depth {}→{}）",
			static_cast<int>(visibleDepth), static_cast<int>(departureDepth));
	}

	//移動フレーム数：キャラの上書きの組（上書きしなければ共通値）
	const int travelFrames = ResolveTuning(data.slide.overrideTravelFrames, data.slide.travelFrames, tuning.defaultSlideTravelFrames);

	//移動を始める（判定上の位置・レイヤー・depthは、この瞬間に到着側へ切り替わる）
	if (!playerController.StartLayerTransition(arrival, travelFrames)) {
		return false;
	}

	//消える瞬間の演出（見えていた位置・スロット。演出IDが0ならキャラの既定の演出ID）
	PlayEffectAtSlot(ResolveActionEffectID(data.slide.vanishEffectID, data), MakeFloat2(playerPos.x, playerPos.y), departureLayer, visibleDepth);

	//クールダウン：実際に出発した瞬間に消費する（デバッグのQ/Eは消費しない）
	float cooldownSeconds = 0.0f;
	if (!ignoreCooldown) {
		cooldownSeconds = ResolveTuning(data.slide.overrideCooldown, data.slide.cooldownSeconds, tuning.defaultSlideCooldownSeconds);
		playerController.StartSlideCooldown(cooldownSeconds);
	}

	ConsoleLogger::LogF("[StageData] スライド開始（方向={}、レイヤー{}→{}、{}F、{}）",
		(direction > 0) ? "奥" : "手前", static_cast<int>(departureLayer), arrivalLayerIndex, travelFrames,
		ignoreCooldown ? std::string("クールダウン無視") : std::format("クールダウン{}秒", cooldownSeconds));
	return true;
}

//【AL-5 11A2】スライドボタン（押した瞬間・押している間）と上下から、スライドの方向を決める（仕様書3-2。2026/10/08 ルール2を変更）
void StageData::UpdateSlideDirectionInput(const FrameActionInput& frameInput, bool isSlidePressed, bool isSlideModifierActive) {
	//直前のdepth移動を取り消す期間（負の値は0として扱う。Act17の登録は0以上なので、普通は起きない）
	const int cancelWindowFrames = (std::max)(RootGameData::actionTuning.slideDirectionWindowFrames, 0);

	//このフレームに方向が決まったか（スマッシュの方向受付中なら、同じ方向をスマッシュにも設定するため）
	bool isDirectionDecidedThisFrame = false;

	if (isSlidePressed) {
		//----- スライドボタンを押した瞬間（ルール1・3）：同じフレームの上下か、前から押している上下で方向を決める -----
		//上下が押されていなければ何もしない（ボタンを押している間に上下が来れば、下の「押している間」で決まる）
		const int direction = DecideSlideDirectionAtPress(frameInput.vertical);
		if (direction != 0) {
			//前の要求（先行入力）は、新しい押下で上書きする
			SlideRequest request;
			request.pressFrame = m_gameFrameCount;
			request.hasDirection = true;
			request.direction = direction;
			isDirectionDecidedThisFrame = true;

			//取り消しの候補（ルール1）：方向が「前から押している上下」で決まり、その上下で直近Nフレーム以内にdepth移動していたら
			//（同じフレームに押した上下は預かっていてdepth移動しないので、取り消しの対象にならない）
			if (frameInput.vertical == 0 && m_lastDepthMove.isValid && m_lastDepthMove.direction == direction &&
				m_gameFrameCount - m_lastDepthMove.frame <= cancelWindowFrames) {
				request.cancelDepthMove = true;
				request.depthToRestore = m_lastDepthMove.fromDepth;
			}

			m_slideRequest = request;
		}
	}
	else if (isSlideModifierActive && frameInput.vertical != 0) {
		//----- スライドボタンを押している間に上下が押された（ルール2）：その方向に決める -----
		//（押している間の上下はdepth移動していないので、取り消しの対象は無い。前の要求（先行入力）は上書きする）
		SlideRequest request;
		request.pressFrame = m_gameFrameCount;
		request.hasDirection = true;
		request.direction = frameInput.vertical;
		isDirectionDecidedThisFrame = true;
		m_slideRequest = request;
	}

	//上下の共有：スマッシュの方向受付中に方向の決まったスライドが来たら、同じ方向をスマッシュにも設定する
	if (isDirectionDecidedThisFrame && playerController.IsDirectionInputReserved()) {
		const SmashDirection smashDirection = (m_slideRequest.direction > 0) ? SmashDirection::Back : SmashDirection::Front;
		playerController.SetSmashDirection(smashDirection);
	}

	if (isDirectionDecidedThisFrame) {
		ConsoleLogger::LogF("[DEBUG] スライドの方向：{}{}", (m_slideRequest.direction > 0) ? "奥" : "手前",
			m_slideRequest.cancelDepthMove ? "（直前のdepth移動を取り消す候補）" : "");
	}
}

//【AL-5 11A2】スライドボタンを押した瞬間の方向を決める（ルール1・3）
int StageData::DecideSlideDirectionAtPress(int sameFrameVertical) const {
	//同じフレームに押された上下（フレームの先頭で預かった分。再開時は止まっている間の最後の上下）
	if (sameFrameVertical != 0) {
		return sameFrameVertical;
	}

	//前から押している上下
	const bool isUpHeld = RootGameData::input.GetInputPress(KeyID::Key_Up);
	const bool isDownHeld = RootGameData::input.GetInputPress(KeyID::Key_Down);

	//両方押されていれば、後から押した方（ルール3）
	if (isUpHeld && isDownHeld) {
		return m_lastPressedVertical;
	}
	if (isUpHeld) {
		return 1;
	}
	if (isDownHeld) {
		return -1;
	}

	//押されていなければ決まらない
	return 0;
}

//【AL-5 11A2】方向の決まったスライドを実行する／先行入力にする（仕様書3-4・3-5）
void StageData::ProcessSlideExecution(const std::vector<TerrainAABB>& terrainList) {
	//先行入力のスライドの「実行したい」知らせ（受付ウィンドウが開いた瞬間・段が終わった瞬間・スライドの到着の瞬間）
	//知らせが来ても、覚えている要求が先行入力のものでなければ（後から押し直して方向が決まらなかった等）何もしない
	if (playerController.TakeBufferedSlideRequest() && m_slideRequest.isBuffered) {
		const SlideRequest request = m_slideRequest;
		m_slideRequest = SlideRequest{};
		TryExecuteSlide(request, false, terrainList);
	}

	//このフレームに方向が決まったスライド
	if (m_slideRequest.hasDirection && !m_slideRequest.isBuffered) {
		if (playerController.CanExecuteSlideNow()) {
			//今出せる（何もしていない・受付ウィンドウ中）：実行する
			const SlideRequest request = m_slideRequest;
			m_slideRequest = SlideRequest{};
			TryExecuteSlide(request, false, terrainList);
		}
		else {
			//今は出せない（受付ウィンドウ外・スライド中）：先行入力として覚える（方向・取り消しの情報はここに残す）
			m_slideRequest.isBuffered = true;
			playerController.BufferSlide();
			ConsoleLogger::LogF("[StageData] スライドを先行入力として覚えました（方向={}）", (m_slideRequest.direction > 0) ? "奥" : "手前");
		}
	}
}

//【AL-5 11A2】状態に付く印：スライドボタンを押している間（上下がスライドの方向になる間）
void StageData::SlideDirectionMarkDraw(void) {
	//押している間（クールダウン中は効かないので出さない）・スライド中でない時だけ描く
	if (!m_isSlideModifierActive || playerController.IsSliding()) {
		return;
	}

	//プレイヤーの頭の上（スマッシュの方向の印より少し上）に出す。Zはプレイヤーのスロットの描画Zを少し手前へ
	const Vector3 playerPos = playerController.GetPos();
	const float markY = playerPos.y + playerController.GetSize().y * 0.5f + 1.2f;
	const float drawZ = SlotToWorldZ(playerController.GetLayerID(), playerController.GetDepthID()) + DRAW_OFFSET_Z_EFFECT_MARK;

	//紫の印（仮。色・大きさは仮）
	m_markDrawer.Draw(MakeFloat3(playerPos.x, markY, drawZ), MakeColor4(190, 110, 255, 230), 0.6f);
}

//【AL-5 11A1】チェイスの対象になる敵を選ぶ（仕様書4-3）
int StageData::FindChaseTarget(void) const {
	//プレイヤーの見た目上の位置（移動中なら部品の位置）
	const Vector3 playerVisualPos = playerController.GetVisualPos();
	const int playerLayer = static_cast<int>(playerController.GetLayerID());

	int bestIndex = -1;
	float bestDistanceSq = 0.0f;
	for (size_t i = 0; i < vecEnemy_TestList.size(); ++i) {
		const EnemyActor& enemy = vecEnemy_TestList[i];

		//吹っ飛び移動中の敵だけ
		if (enemy.GetState() != EnemyState::Launched) {
			continue;
		}

		//壁ドンの段階1（壁へ向かう）の間は候補にならない（段階2に入るとなる）
		if (enemy.GetLaunchPhase() == LaunchPhase::WallApproach) {
			continue;
		}

		//既に対象になっている敵（到着地点で待っている敵を含む）は候補にならない
		if (enemy.IsChaseTarget() || enemy.IsWaitingForChase()) {
			continue;
		}

		//プレイヤーと敵の判定上のレイヤー差が1以下（スライドで差が2になった敵は候補にならない）
		const int layerDiff = std::abs(static_cast<int>(enemy.GetLayerID()) - playerLayer);
		if (layerDiff > 1) {
			continue;
		}

		//見た目上の位置のXY距離（比べるだけなので2乗のまま）。同じ距離なら先に見つけた方（一覧の順）を残す
		const Vector3 enemyVisualPos = enemy.GetVisualPos();
		const float dx = enemyVisualPos.x - playerVisualPos.x;
		const float dy = enemyVisualPos.y - playerVisualPos.y;
		const float distanceSq = dx * dx + dy * dy;
		if (bestIndex < 0 || distanceSq < bestDistanceSq) {
			bestIndex = static_cast<int>(i);
			bestDistanceSq = distanceSq;
		}
	}
	return bestIndex;
}

//【AL-5 11A1】チェイスを始める（仕様書4-5）
bool StageData::TryStartChase(int enemyIndex, const std::vector<TerrainAABB>& terrainList) {
	//番号が範囲外なら何もしない
	if (enemyIndex < 0 || enemyIndex >= static_cast<int>(vecEnemy_TestList.size())) {
		return false;
	}
	EnemyActor& enemy = vecEnemy_TestList[enemyIndex];

	//共通値・キャラのデータは使う瞬間に読む
	const ActionTuning& tuning = RootGameData::actionTuning;
	const CharacterPlayableData& data = RootGameData::playableData[static_cast<size_t>(PlayerCharaID)];

	//移動フレーム数：キャラの上書きの組（上書きしなければ共通値）
	const int travelFrames = ResolveTuning(data.chase.overrideTravelFrames, data.chase.travelFrames, tuning.defaultChaseTravelFrames);

	//1. 到着スロット＝敵の判定上のレイヤー・depth（敵の判定上の位置は、もう到着地点にある）
	const Vector3 enemyPos = enemy.GetPos();
	SlotPoint arrival;
	arrival.layer = enemy.GetLayerID();
	arrival.depth = enemy.GetDepthID();

	//2. 来た側：押した瞬間に、プレイヤーが敵の到着地点の左右どちらにいたか（左なら −1、右なら +1）
	//同じXならプレイヤーの向き（右向きなら −1＝左から来た扱い）
	const Vector3 playerPos = playerController.GetPos();
	float comeFromSide = 0.0f;
	if (playerPos.x < enemyPos.x) {
		comeFromSide = -1.0f;
	}
	else if (playerPos.x > enemyPos.x) {
		comeFromSide = 1.0f;
	}
	else {
		comeFromSide = playerController.IsFacingRight() ? -1.0f : 1.0f;
	}

	//分類ごとの（横距離・高さ）をActionTuningから引く（左右型・特殊型は通常位置型と同じ）
	auto getAppearOffset = [&tuning](ChaseAppearType type) {
		switch (type) {
		case ChaseAppearType::Behind:       return MakeFloat2(tuning.chaseAppearOffsetX_Behind, tuning.chaseAppearOffsetY_Behind);
		case ChaseAppearType::Above:        return MakeFloat2(tuning.chaseAppearOffsetX_Above, tuning.chaseAppearOffsetY_Above);
		case ChaseAppearType::OverheadNear: return MakeFloat2(tuning.chaseAppearOffsetX_OverheadNear, tuning.chaseAppearOffsetY_OverheadNear);
		case ChaseAppearType::Normal:
		case ChaseAppearType::Side:
		case ChaseAppearType::Special:
		default:                            return MakeFloat2(tuning.chaseAppearOffsetX_Normal, tuning.chaseAppearOffsetY_Normal);
		}
	};

	//3. 再出現位置の候補：自分の分類 → 通常位置型 → 敵の到着地点と同じX（高さ0）
	//横距離には来た側の向きを掛け、敵の到着地点（判定上の位置）に足す
	const Vector2 ownOffset = getAppearOffset(data.chase.appearType);
	const Vector2 normalOffset = getAppearOffset(ChaseAppearType::Normal);
	const Vector2 candidates[] = {
		MakeFloat2(enemyPos.x + ownOffset.x * comeFromSide, enemyPos.y + ownOffset.y),
		MakeFloat2(enemyPos.x + normalOffset.x * comeFromSide, enemyPos.y + normalOffset.y),
		MakeFloat2(enemyPos.x, enemyPos.y),
	};

	bool isPlaced = false;
	for (const Vector2& candidate : candidates) {
		if (CanPlacePlayerAt(arrival.layer, arrival.depth, candidate, terrainList)) {
			arrival.pos = candidate;
			isPlaced = true;
			break;
		}
	}

	//全部だめなら3番目（敵の到着地点と同じX）に出して、押し戻しに任せる
	if (!isPlaced) {
		arrival.pos = candidates[2];
		ConsoleLogger::LogF("[StageData] チェイスの再出現位置がどれも置けません。敵の到着地点（{:.2f}, {:.2f}）に出して押し戻しに任せます",
			arrival.pos.x, arrival.pos.y);
	}

	//到着した時の向きは、常に敵の方（同じXなら今の向きのまま）
	bool faceRight = playerController.IsFacingRight();
	if (enemyPos.x > arrival.pos.x) {
		faceRight = true;
	}
	else if (enemyPos.x < arrival.pos.x) {
		faceRight = false;
	}

	//出発（消える瞬間の演出の位置）を、移動を始める前に覚える
	const LayerID departureLayer = playerController.GetLayerID();
	const DepthID departureDepth = playerController.GetDepthID();

	//6. プレイヤーのチェイスを始める（実行中の種類＝チェイス、段＝チェイスの段、経過0、レイヤー間移動）
	if (!playerController.StartChase(arrival, travelFrames, faceRight, vecEnemy_TestList, vecGimmick_TestList, projectileManager)) {
		return false;
	}

	//4・5. 敵の吹っ飛び移動を張り直し、対象の印を立てる（プレイヤーが始められた時だけ）
	enemy.BeginChased(travelFrames);

	//消える瞬間・移動中の演出（演出IDが0ならキャラの既定の演出ID）
	//※移動中の演出も、今は出発の位置で1回再生する（「移動と同時に◯◯」の仮の印）
	PlayEffectAtSlot(ResolveActionEffectID(data.chase.vanishEffectID, data), MakeFloat2(playerPos.x, playerPos.y), departureLayer, departureDepth);
	PlayEffectAtSlot(ResolveActionEffectID(data.chase.travelEffectID, data), MakeFloat2(playerPos.x, playerPos.y), departureLayer, departureDepth);

	ConsoleLogger::LogF("[StageData] チェイス開始（敵ID={}、{}F、再出現=({:.2f}, {:.2f}) layer={} depth={}）",
		enemy.GetEnemyID(), travelFrames, arrival.pos.x, arrival.pos.y, static_cast<int>(arrival.layer), static_cast<int>(arrival.depth));
	return true;
}

//【AL-5 11A1】スマッシュボタンを処理する（候補がいればチェイス、いなければスマッシュ）
bool StageData::ProcessSmashButton(bool isBufferedExecution, int reservedVertical, const std::vector<TerrainAABB>& terrainList) {
	//その瞬間に候補がいればチェイス（チェイスにクールダウンは無い）
	const int target = FindChaseTarget();
	if (target >= 0) {
		//今出せる（何もしていない・受付ウィンドウ中）ならチェイスを始める
		if (playerController.CanStartChaseNow()) {
			return TryStartChase(target, terrainList);
		}

		//今は出せない（受付ウィンドウ外・移動中）：押した瞬間なら先行入力として覚える（実行する瞬間に、もう一度決める）
		//先行入力の実行の瞬間に出せなければ捨てる
		if (!isBufferedExecution) {
			playerController.BufferSmashButton();
		}
		return false;
	}

	//候補がいなければスマッシュ
	if (isBufferedExecution) {
		//先行入力：出せなければ（クールダウン中など）捨てる
		return playerController.ExecuteBufferedSmash(vecEnemy_TestList, vecGimmick_TestList, projectileManager);
	}

	//押した瞬間：今まで通り（始める・派生・先行入力。クールダウン中は何もしない）
	return playerController.SmashInput(reservedVertical, vecEnemy_TestList, vecGimmick_TestList, projectileManager);
}

//【AL-5 11A1】状態に付く印：チェイスの対象になる敵
void StageData::ChaseTargetMarkDraw(void) {
	//プレイヤーがチェイスを出せる状況（何もしていない・受付ウィンドウ中）の時だけ
	if (!playerController.CanStartChaseNow()) {
		return;
	}

	//今押したら対象になる敵（毎フレーム選び直す）。いなければ描かない
	const int target = FindChaseTarget();
	if (target < 0) {
		return;
	}

	//その敵の見た目上の位置の、頭の少し上（Zは敵の見た目上のZを少し手前へ。単位はピクセル）
	const EnemyActor& enemy = vecEnemy_TestList[target];
	const Vector3 visualPos = enemy.GetVisualPos();
	const float markY = visualPos.y + enemy.GetSize().y * 0.5f + 0.5f;

	//赤い印（仮。色・大きさは仮）
	m_markDrawer.Draw(MakeFloat3(visualPos.x, markY, visualPos.z + DRAW_OFFSET_Z_EFFECT_MARK), MakeColor4(255, 70, 70, 230), 0.6f);
}

void StageData::PlayPendingHitEffects(void) {
	for (EnemyActor& enemy : vecEnemy_TestList) {
		//この敵が覚えた当たりの演出を取り出す（無ければ空）
		const std::vector<int> effectIDs = enemy.TakePendingHitEffects();
		if (effectIDs.empty()) {
			continue;
		}

		//当たった位置＝敵の被弾矩形の中心（今は体の矩形1つ＝敵の描く位置）。Zは少し手前へ出す
		const Vector3 visualPos = enemy.GetVisualPos();
		EffectContext context;
		context.originPos = MakeFloat3(visualPos.x, visualPos.y, visualPos.z + DRAW_OFFSET_Z_EFFECT_MARK);
		context.ownerID = enemy.GetEnemyID();

		for (int effectID : effectIDs) {
			m_effectPlayer.Play(effectID, context);
		}
	}
}

void StageData::SmashDirectionMarkDraw(void) {
	//方向受付中（スマッシュ実行中で、1回目の判定をまだ出していない）だけ描く
	if (!playerController.IsDirectionInputReserved()) {
		return;
	}

	//プレイヤーの頭の少し上に出す（Zはプレイヤーのスロットの描画Zを少し手前へ）
	const Vector3 playerPos = playerController.GetPos();
	const float headY = playerPos.y + playerController.GetSize().y * 0.5f + 0.6f;
	const float drawZ = SlotToWorldZ(playerController.GetLayerID(), playerController.GetDepthID()) + DRAW_OFFSET_Z_EFFECT_MARK;

	//奥＝青で小さめ（遠くへ）、手前＝橙で大きめ（近くへ）。色・大きさは仮
	const bool isBack = (playerController.GetSmashDirection() == SmashDirection::Back);
	const Vector4_ColorCode color = isBack ? MakeColor4(80, 160, 255, 230) : MakeColor4(255, 150, 50, 230);
	const float sizeCells = isBack ? 0.45f : 0.8f;

	//ShowMarkCommand と同じ描き方（仮の印を描く部品を共有）
	m_markDrawer.Draw(MakeFloat3(playerPos.x, headY, drawZ), color, sizeCells);
}

int StageData::GetStageWidth(void) const {
	return EditorSize_WIDTH;
}

int StageData::GetStageHeight(void) const {
	return EditorSize_HEIGHT;
}

bool StageData::IsCleared(void) const {
	//【第15週-M0】クリア条件の枠組みに「満たされたか」を聞くだけ（種類ごとの中身は ClearCondition の派生クラス）
	//（今までの敵全滅の判定は DefeatAllEnemiesCondition::AreAllEnemiesGone() へそのまま移した）
	//ステージを読み込む前（実体が無い）はクリアではない
	return m_clearCondition && m_clearCondition->IsSatisfied();
}

int StageData::GetTotalEnemyCount(void) const {
	//配置されている敵の総数を、そのままvectorのサイズとして返す
	return static_cast<int>(vecEnemy_TestList.size());
}

int StageData::GetAliveEnemyCount(void) const {
	//生存数をここでカウントしていく（初期値0から積み上げる）
	int aliveCount = 0;

	//全ての敵を1体ずつ確認する
	for (const EnemyActor& enemy : vecEnemy_TestList) {

		//撃破も退場もしていない（＝生きている）敵だけをカウントする
		//【AL-2 敵基盤1】落下で退場した敵も、残り数から減らす
		if (!enemy.IsGone()) {
			aliveCount++;
		}
	}

	//数え終わった生存数を返す
	return aliveCount;
}

//【目指す場所の案内】今目指す場所を決める（読むだけ。図G-4）
std::optional<ObjectiveTarget> StageData::FindObjectiveTarget(void) const {
	//クリアした後は、目指す場所は無し（矢印も目印も出さない）
	if (IsCleared()) return std::nullopt;

	switch (m_stageSettings.clearCondition) {
	case ClearConditionType::GoalReach: {
		//使うゴールが無ければ無し（クリア条件がゴール到達でない時・ゴールを作れなかった時。仮ゴールはここに入っている）
		if (!m_activeGoal.has_value()) return std::nullopt;

		//働く範囲の中心（★GoalDraw() と同じ求め方★。違う式にすると、描いたゴールと目印がずれる）
		const MarkerGridRect area = CalcWorkAreaRect(StageMarkerType::Goal, *m_activeGoal);
		GridSystem gridSystem;
		const Vector2 cornerA = gridSystem.GridToWorld(area.x0, area.y0);
		const Vector2 cornerB = gridSystem.GridToWorld(area.x1, area.y1);

		ObjectiveTarget target;
		target.kind = ObjectiveTargetKind::Goal;
		//GridToWorld() はピクセルのワールド座標なので、マスに直す（プレイヤーの見た目の位置と同じ単位）
		target.pos = MakeFloat3((cornerA.x + cornerB.x) * 0.5f / GRID_CELL_SIZE, (cornerA.y + cornerB.y) * 0.5f / GRID_CELL_SIZE,
			SlotToWorldZ(m_activeGoal->layerID, m_activeGoal->depthID));
		target.layerID = m_activeGoal->layerID;
		//中心から働く範囲の上端まで（マス。縦のマスの数の半分）
		target.markerOffsetCells = static_cast<float>(area.y1 - area.y0 + 1) * 0.5f;
		return target;
	}
	case ClearConditionType::DefeatAllEnemies: {
		//プレイヤーに一番近い、生きている敵を探す
		const Vector3 playerPos = GetPlayerVisualPos();
		const EnemyActor* nearest = nullptr; //今までで一番近い敵（まだ無ければ nullptr）
		float bestDistSq = 0.0f;             //その距離の2乗

		for (const EnemyActor& enemy : vecEnemy_TestList) {
			//撃破・退場した敵は飛ばす（★残り数 GetAliveEnemyCount() と同じ基準★。ずれると「残り 0 体」なのに矢印が出る）
			if (enemy.IsGone()) continue;

			//横と縦の距離だけで比べる（奥行き＝レイヤーの違いは数えない）。比べるだけなので2乗のまま（平方根は要らない）
			const Vector3 p = enemy.GetVisualPos();
			const float dx = p.x - playerPos.x;
			const float dy = p.y - playerPos.y;
			const float distSq = dx * dx + dy * dy;
			if (nearest == nullptr || distSq < bestDistSq) {
				nearest = &enemy;
				bestDistSq = distSq;
			}
		}
		if (nearest == nullptr) return std::nullopt; //生きている敵がいない

		ObjectiveTarget target;
		target.kind = ObjectiveTargetKind::Enemy;
		target.pos = nearest->GetVisualPos();                   //見た目の位置（吹っ飛び中も正しい。横・縦はマス、奥行きはピクセル）
		target.layerID = nearest->GetLayerID();
		target.markerOffsetCells = nearest->GetSize().y * 0.5f; //位置を敵の中心と考えて、当たり判定の上端まで（ずれたらここで合わせる）
		return target;
	}
	default:
		//それ以外の種類：目指す場所は無し（★種類を足したら、ここに1行足す★）
		return std::nullopt;
	}
}

//【第13週-M3】そのブロックが6方向すべてを他のブロックに囲まれているかを判定する
//★これは「正しさの担保」ではなく「純粋な最適化」である★
//2D描画ではZ値のリテラルで重なり順を手動管理していたため、
//埋まっているブロックの上面を描くと地面を突き抜けた絵になっていた。
//3D化して深度テストが有効になった今は、GPUが自動で前後を判定するため、
//この判定を捨てても絵は一切壊れない。GPUに送る三角形の数を減らすだけ。
//★面単位ではなくブロック単位にした理由★
//24頂点方式は「立方体1個を、1回の描画命令で6面まとめて描く」やり方であり、
//頂点バッファが6面ぶん固定で入っているため「上面だけ描かない」という
//部分的な省略ができない。面単位の判定を維持するには24頂点方式を諦め、
//面ごとに描画を分割する必要がある（1ブロック最大6回の描画命令）。
//★埋没判定は同一レイヤー内に限定する★
//奥・手前の隣接をグローバルスロット番号で単純に±1として判定すると、
//レイヤーの境界をまたいでしまう。
//手前レイヤーは輪郭線のみ描画されるため、その奥のブロックは見えるべきであり、
//埋没扱いで消すと地形に穴が開く。
//レイヤーの端（Depth_Near の手前側、Depth_Far の奥側）は、
//隣にブロックがあってもなくても「露出している」として扱う。
//layerID / depthID : 判定対象のブロックが所属するスロット
//.x / y             : 判定対象のブロックのグリッド座標
//戻り値            : 6方向すべてが埋まっていれば true（＝描画をスキップしてよい）
bool StageData::IsBlockFullyBuried(LayerID layerID, DepthID depthID, int x, int y) const
{
	//----------------------------------------
	//指定マスに「遮蔽物となるブロック」があるかを調べるための内部処理
	//----------------------------------------
	//★IsBlockCell() が true のマスだけを遮蔽物として数える★
	//ギミック（半透明・アルファ130で描かれる）を遮蔽物に数えると、
	//ギミック越しに穴が見えてしまうため。
	//
	//ブロック配列に入る値
	//　 0       空白              → 数えない
	//　 1〜119  通常ブロック       → ★数える★
	//　120〜123 ギミックの原点マス → 数えない（Category_Gimmick のため）
	//　124〜127 敵（予約枠、未使用）→ 数えない
	//　-1       ギミックの占有マス → 数えない（負の値のため）
	//
	//第13週-M3 Step1 で IsBlockCell() の範囲チェックを「<= 0」へ修正したため、
	//0 を先に弾く必要が無くなり、この関数を呼ぶだけで上記の仕分けが正しくなる
	//
	//★第11週-M5（M5-13）：さらに、形のisOccluderが真のブロックだけを「覆っている」と数える★
	//半ブロック（1マスいっぱいでない）や、透過を含む画像のブロックの隣は、隙間や透けた部分から奥が見えるため、
	//覆っている扱いにすると隣のブロックの面が欠けて見える（確認項目17）
	auto isSolidAt = [this](LayerID checkLayer, DepthID checkDepth, int checkX, int checkY) -> bool {

		//ステージ範囲外は「隣接ブロックなし＝露出している」として扱う
		if (checkX < 0 || STAGE_X_MAX <= checkX || checkY < 0 || STAGE_Y_MAX <= checkY) {
			return false;
		}

		const size_t vecIndex = get_vectorIndex(checkLayer, checkDepth, checkX, checkY);

		//念のため配列の範囲外をガード
		if (vecIndex >= vecBD_BlockDataList.size()) {
			return false;
		}

		const int value = vecBD_BlockDataList[vecIndex];

		//IsBlockCell()が真なら値は1～119なので、m_slotShapesの添字として安全に使える
		return IsBlockCell(value) && m_slotShapes[value].isOccluder;
		};

	//----------------------------------------
	//第11週-M5（M5-13）：自分の形のisOccluderが偽なら、自分は埋没扱いにしない
	//----------------------------------------
	//（半ブロック・透過を含むブロックは、周りが全部埋まっていても隙間から自分が見えるため）
	{
		const size_t selfIndex = get_vectorIndex(layerID, depthID, x, y);
		if (selfIndex < vecBD_BlockDataList.size()) {
			const int selfValue = vecBD_BlockDataList[selfIndex];
			if (!IsBlockCell(selfValue) || !m_slotShapes[selfValue].isOccluder) {
				return false;
			}
		}
	}

	//----------------------------------------
	//上下左右の4方向（同一スロット内）
	//----------------------------------------
	//★グリッド座標は「Yが小さいほど上」★
	//ワールド座標（Yが大きいほど上）と逆なので混同しないこと
	if (!isSolidAt(layerID, depthID, x, y - 1)) return false; //上
	if (!isSolidAt(layerID, depthID, x, y + 1)) return false; //下
	if (!isSolidAt(layerID, depthID, x - 1, y)) return false; //左
	if (!isSolidAt(layerID, depthID, x + 1, y)) return false; //右

	//----------------------------------------
	//奥・手前の2方向（同一レイヤー内のdepth）
	//----------------------------------------
	const int depthIndex = static_cast<int>(depthID);

	//手前方向（depthインデックスが小さくなる方向）
	//★レイヤーの端（Depth_Near）なら、隣のレイヤーは見ずに「露出している」として扱う★
	if (depthIndex <= 0) {
		return false;
	}
	//【修正_手前スロットの埋没判定】手前のスロットが普通に描かれない（プレイヤーより手前＝輪郭線だけ）なら、ふたにならないので「露出している」
	//★輪郭線だけのブロックを「塞いでいる」と数えると、その奥のブロックが丸ごと省かれ、正面から中が見える穴になる★
	//（結果として、プレイヤーと同じスロットのブロックは手前の隣が必ず輪郭線だけなので、全部描かれる。それより奥は今まで通り省ける）
	//上下左右は同じスロット、奥は自分より奥なので、どちらも自分と同じく普通に描かれる。直すのは手前方向だけでよい
	const DepthID frontDepthID = static_cast<DepthID>(depthIndex - 1);
	if (DecideLayerDrawStyle(playerController.GetLayerID(), playerController.GetDepthID(), layerID, frontDepthID) != Style_Normal) {
		return false;
	}
	if (!isSolidAt(layerID, frontDepthID, x, y)) return false;

	//奥方向（depthインデックスが大きくなる方向）
	//★レイヤーの端（Depth_Far）なら、同じく「露出している」として扱う★
	if (depthIndex >= static_cast<int>(DepthID::LastDepth) - 1) {
		return false;
	}
	//【depth の凍結】奥の隣が使わない depth なら、描かれないのでふたにならない＝「露出している」
	//（奥にデータが残っていても、Middle のブロックが埋もれた扱いで消えないように）
	if (!IsDepthActive(static_cast<DepthID>(depthIndex + 1))) return false;
	if (!isSolidAt(layerID, static_cast<DepthID>(depthIndex + 1), x, y)) return false;

	//----------------------------------------
	//6方向すべてが埋まっている
	//----------------------------------------
	return true;
}

//【第17週-追加】シースルーのフレームごとの準備（仕様書6章・図S-4・図S-7）
//Draw() のフェーズ② の頭（透視投影・深度テスト＋書き込みにした直後、BlockDraw() の前）で1フレームに1回呼ぶ
void StageData::PrepareSeeThroughForFrame(void)
{
	const ActionTuning& tuning = RootGameData::actionTuning;

	//----------------------------------------
	//1. このフレームでシースルーを使うかを決める
	//----------------------------------------
	//Debug：シェーダー等が作れている かつ 調整値の切り替えがオン（見比べ用）
	//Release：シェーダー等が作れていれば常に使う（調整値の切り替えは読まない）
#ifdef _DEBUG
	m_isSeeThroughActiveThisFrame = Renderer::IsSeeThroughAvailable() && tuning.seeThroughEnabled;
#else
	m_isSeeThroughActiveThisFrame = Renderer::IsSeeThroughAvailable();
#endif

	//使わないなら、ここで終わる（b1 は書き換えない。どの物も Style_SeeThrough にならないので使われない）
	if (!m_isSeeThroughActiveThisFrame) {
		return;
	}

	//----------------------------------------
	//2. 調整値を読んで補正する（仕様書8.2。ここの値そのものは書き換えない）
	//----------------------------------------
	//補正した時のログは、値ごとに最初の1回だけ出す（毎フレーム出さない）
	static bool s_hasLoggedRadiusFix = false;
	static bool s_hasLoggedEdgeFix = false;
	static bool s_hasLoggedOffsetFix = false;

	//半径：有限でない・負 → 0（穴なし）
	float radius = tuning.seeThroughRadiusPixels;
	if (!std::isfinite(radius) || radius < 0.0f) {
		if (!s_hasLoggedRadiusFix) {
			ConsoleLogger::LogF("[SeeThrough] 穴の半径が不正な値なので0として使います（値={}）", radius);
			s_hasLoggedRadiusFix = true;
		}
		radius = 0.0f;
	}

	//縁の幅：有限でない・負 → 0、半径より大きい → 半径
	float edgeWidth = tuning.seeThroughEdgeWidthPixels;
	if (!std::isfinite(edgeWidth) || edgeWidth < 0.0f || edgeWidth > radius) {
		const float fixedEdge = (std::isfinite(edgeWidth) && edgeWidth > radius) ? radius : 0.0f;
		if (!s_hasLoggedEdgeFix) {
			ConsoleLogger::LogF("[SeeThrough] 縁の幅が範囲外なので {} として使います（値={}、半径={}）", fixedEdge, edgeWidth, radius);
			s_hasLoggedEdgeFix = true;
		}
		edgeWidth = fixedEdge;
	}

	//中心の上下のずれ：有限でない → 0
	float centerOffsetY = tuning.seeThroughCenterOffsetY;
	if (!std::isfinite(centerOffsetY)) {
		if (!s_hasLoggedOffsetFix) {
			ConsoleLogger::LogF("[SeeThrough] 穴の中心のずれが不正な値なので0として使います（値={}）", centerOffsetY);
			s_hasLoggedOffsetFix = true;
		}
		centerOffsetY = 0.0f;
	}

	//----------------------------------------
	//3. 穴の中心を求める（プレイヤーの描画位置を、描画と同じ行列で画面へ投影する。図S-7）
	//----------------------------------------
	//プレイヤーの描画位置（ピクセル）。Draw() と同じ計算（CalcDrawPixelPos()）を使う
	Vector3 playerPos = playerController.CalcDrawPixelPos();
	playerPos.y += centerOffsetY; //＋＝上（ワールドのYは上が＋）

	//★ビュー行列は描画と同じ BuildRenderViewMatrix(true)（画面の揺れ入り）★
	//必殺技の画面判定の行列（予測した位置から作る CalcViewMatrix()）を使うと、揺れ・追従の分だけ穴がずれる
	//DirectXMath は「行ベクトル × 行列」なので、点 × ビュー × 射影 の順に掛ける（cls_TerrainCube::Draw と同じ順）
	const DirectX::XMMATRIX viewProjection =
		RootGameData::camera.BuildRenderViewMatrix(true) * Renderer::GetPerspectiveProjectionMatrix();

	//点（w=1）に掛けて、クリップ座標 (x, y, z, w) を得る
	const DirectX::XMVECTOR clip = DirectX::XMVector4Transform(
		DirectX::XMVectorSet(playerPos.x, playerPos.y, playerPos.z, 1.0f), viewProjection);
	const float clipX = DirectX::XMVectorGetX(clip);
	const float clipY = DirectX::XMVectorGetY(clip);
	const float clipW = DirectX::XMVectorGetW(clip);

	//w が小さすぎる（カメラの後ろ・真横）・どれかが有限でない → 穴なし（割り算で値が飛ぶため）
	constexpr float MIN_CLIP_W = 0.0001f;
	float centerX = 0.0f;
	float centerY = 0.0f;
	if (!std::isfinite(clipX) || !std::isfinite(clipY) || !std::isfinite(clipW) || clipW <= MIN_CLIP_W) {
		radius = 0.0f;
	}
	else {
		//w で割って正規化デバイス座標（NDC：-1〜1、上が＋）にする（透視除算。GPUが自動でやっている計算）
		const float ndcX = clipX / clipW;
		const float ndcY = clipY / clipW;

		//画面のピクセル（左上が0、下が＋）に直す。NDCは上が＋なので、Yは上下を返す
		//※ビューポートが画面全体（左上(0,0)・SCREEN_WIDTH×SCREEN_HEIGHT）であることが前提（Renderer の m_viewport）
		centerX = (ndcX * 0.5f + 0.5f) * static_cast<float>(SCREEN_WIDTH);
		centerY = (1.0f - (ndcY * 0.5f + 0.5f)) * static_cast<float>(SCREEN_HEIGHT);
	}

	//----------------------------------------
	//4. Renderer へ渡す（ピクセルシェーダーの b1）
	//----------------------------------------
	//C++20の補足：{ .centerX = ... } は指示付き初期化子（宣言の順に書く）
	Renderer::SetSeeThroughParams(SeeThroughParams{
		.centerX = centerX,
		.centerY = centerY,
		.radius = radius,
		.edgeWidth = edgeWidth,
		});
}

//地形ブロックの描画（第13週-M1で立方体化）
//
//従来は cls_Object（正面パネル）＋ cls_IsoTopFace（上面）＋ cls_IsoSideFace（右面）の
//板ポリ3枚で疑似的に立体を表現していたが、本物の立方体1つに置き換えた。
//
//★描画は「全部の殻 → 全部の本体」の2周で行う★
//ブロックごとに「殻 → 本体」を繰り返すと、ブロック1個につき
//ラスタライザステートを2回切り替えることになる。
//画面内に500個のブロックがあれば毎フレーム1000回のGPUステート変更が発生し、
//これは描画命令そのものより重い操作になる。2周に分ければ切り替えは2回で済む。
//なお深度テストが有効なため、絵としてはどちらの順序でも同じ結果になる
void StageData::BlockDraw(void) {

	//グリッド番号→ワールド座標の変換に使う
	GridSystem gridSystem;

	//【第13週-M3】レイヤーごとに描画スタイルが変わるため、
	//収集する配列を「通常描画用」と「輪郭線のみ用」に分ける
	//
	//通常描画用は減衰率も一緒に持つ（奥のレイヤーを暗くするため）
	//第11週-M5（M5-11）：直方体の大きさと、枠番号（SRV・形を引くため）も一緒に持つ
	struct CubeDrawTarget {
		Vector3 pos;       //直方体の中心（ピクセル）
		Vector3 size;      //直方体の大きさ（ピクセル。奥行きは1マス）
		float fadeRate;    //レイヤーの減衰率
		int slotIndex;     //枠番号（マスの値。m_slotShapes・枠ごとのSRVの添字）
	};
	static std::vector<CubeDrawTarget> s_normalDrawList;
	static std::vector<CubeDrawTarget> s_wireframeDrawList;
	static std::vector<CubeDrawTarget> s_seeThroughDrawList; //【第17週-追加】シースルー（普通に描く＋プレイヤーの周りの穴）
	s_normalDrawList.clear();
	s_wireframeDrawList.clear();
	s_seeThroughDrawList.clear();

	//----------------------------------------
	//第11週-M5（M5-11）：枠ごとのSRVを、このフレームの分だけ作る
	//----------------------------------------
	//★フレームをまたいで持たない（第10週のルール）ため、必ずローカル変数にする★
	//内蔵＝nullptr（cls_TerrainCube自前の石の画像で描く）／外部で見つかればそのSRV／見つからなければ欠損用の画像
	//未使用の枠を指すマスも欠損用の画像（M5-1：呼び出し側が欠損用の画像を明示的に渡す）
	std::array<ID3D11ShaderResourceView*, PALETTE_SLOT_ARRAY_SIZE> slotSrv{};
	{
		ID3D11ShaderResourceView* missingSrv = Renderer::GetMissingTextureSRV();
		slotSrv.fill(missingSrv);

		for (int i = PALETTE_SLOT_MIN; i <= PALETTE_SLOT_MAX; ++i) {
			const PaletteSlot* slot = m_paletteTable.GetSlot(i);
			if (slot == nullptr) {
				continue;
			}
			if (slot->kind == PaletteSlotKind::BuiltIn) {
				slotSrv[i] = nullptr; //内蔵：自前の画像
			}
			else if (slot->kind == PaletteSlotKind::External) {
				const ExternalTextureEntry* entry = RootGameData::externalTextures.FindEntry(slot->assetID);
				slotSrv[i] = (entry != nullptr) ? entry->srv.Get() : missingSrv;
			}
			//未使用：missingSrvのまま
		}
	}

	//----------------------------------------
	//第11週-M5（M5-11）：形（マス内の割合）から、直方体の中心と大きさ（ピクセル）を求める小さなラムダ
	//----------------------------------------
	//エディタのApplyBlockShapeToObject()と同じ式（cellCenterはマスの中心。割合は左=0・右=1、下=0・上=1、ワールドY+が上）
	//奥行きは常に1マス（GRID_CELL_SIZE）。★Zに0を渡すと立方体が潰れる（cls_TerrainCube::SetSizeの注意書き）★
	auto calcCube = [](const Vector2& cellCenter, float drawZ, const BlockShape& shape, Vector3& outPos, Vector3& outSize) {
		const float minX = cellCenter.x - (GRID_CELL_SIZE * 0.5f) + shape.drawMin.x * GRID_CELL_SIZE;
		const float maxX = cellCenter.x - (GRID_CELL_SIZE * 0.5f) + shape.drawMax.x * GRID_CELL_SIZE;
		const float minY = cellCenter.y - (GRID_CELL_SIZE * 0.5f) + shape.drawMin.y * GRID_CELL_SIZE;
		const float maxY = cellCenter.y - (GRID_CELL_SIZE * 0.5f) + shape.drawMax.y * GRID_CELL_SIZE;
		outPos = MakeFloat3((minX + maxX) * 0.5f, (minY + maxY) * 0.5f, drawZ);
		outSize = MakeFloat3(maxX - minX, maxY - minY, GRID_CELL_SIZE);
		};

	//【第13週-M3】プレイヤーが今いるスロットが、表示制御の基準になる
	//★レイヤーだけでなく depth も取得する★
	const LayerID activeLayer = playerController.GetLayerID();
	const DepthID activeDepth = playerController.GetDepthID();

	//【第13週-M3】埋没スキップの計測用カウンタ
	//★判定が緩すぎる（埋もれたブロックを描いている）場合、見た目は完全に正常★
	//ただ無駄に描いているだけなので、目視では確認できない。
	//数字が 0 なら判定が効いていないと即座に分かるようにしておく
#ifdef _DEBUG
	int buriedSkipCount = 0;
	int totalBlockCount = 0;
#endif

	//【第13週-M3】全レイヤー × 全depth を走査するよう変更した
	//
	//★当たり判定（BuildTerrainList）はStep4で全レイヤー対応にしたが、
	//　描画側が1スロット固定のままだった★
	//そのため「見えないのに乗れるブロック」が存在する状態になっていた。
	//
	//★ループ順序は「奥 → 手前」★
	//深度テストが有効なので絵としてはどちらでも同じ結果になるが、
	//奥から描く方が深度テストで弾かれる回数が減る（早期に手前が確定するため）。
	//またフェーズ③（半透明）の描画順と考え方を揃えておくと混乱しない
	for (int layer = static_cast<int>(LayerID::LastLayer) - 1; layer >= 0; layer--) {

		const LayerID nowLayerID = static_cast<LayerID>(layer);

		//【第13週-M3】減衰率はレイヤー単位なので、ここで1回だけ算出する
		//（スタイルの判定は depth ごとに変わるため、内側のループへ移動した）
		const float fadeRate = CalcLayerFadeRate(activeLayer, nowLayerID);

		//----------------------------------------
		//このレイヤー用のカリング範囲を算出する
		//----------------------------------------
		//★M2のStep10で作った関数を、ここで初めて使う★
		//透視投影では奥にあるものほど広い範囲が画面に映るため、
		//アクティブレイヤー基準のままだと奥のレイヤーで
		//画面端のブロックが湧いたり消えたりする
		int xMin = 0, xMax = 0, yMin = 0, yMax = 0;
		RootGameData::camera.GetViewableGridRangeForLayer(nowLayerID, xMin, xMax, yMin, yMax);

		for (int depth = static_cast<int>(DepthID::LastDepth) - 1; depth >= 0; depth--) {

			const DepthID nowDepthID = static_cast<DepthID>(depth);

			//【第13週-M3】このスロットの描画スタイルを、ここで1回だけ評価する
			//
			//★レイヤーのループではなく、depthのループの中で評価する★
			//同じレイヤー内でも、プレイヤーより手前のdepthは輪郭線になるため、
			//スタイルはスロット単位で変わる
			//【第17週-追加】結果を不透明の物用に読み替える（手前の「線だけ」が、シースルーを使うフレームだけ Style_SeeThrough になる）
			//★埋没スキップ（IsBlockFullyBuried()）は元の DecideLayerDrawStyle() のまま★（穴の奥のブロックが黒く抜けないように）
			const LayerDrawStyle drawStyle = ToOpaqueDrawStyle(
				DecideLayerDrawStyle(activeLayer, activeDepth, nowLayerID, nowDepthID),
				m_isSeeThroughActiveThisFrame);

			//描画しないスロットは丸ごとスキップする
			if (drawStyle == Style_Hidden) {
				continue;
			}

			//----------------------------------------
			//このスロットのZ座標を、1回だけ算出する
			//----------------------------------------
			//★マスごとに SlotToWorldZ() を呼ばないこと★
			//レイヤーとdepthはループの外で決まっているため、内側で毎回計算するのは無駄
			const float slotDrawZ = SlotToWorldZ(nowLayerID, nowDepthID) + DRAW_OFFSET_Z_TERRAIN;

			for (int y = yMin; y <= yMax; y++) {
				for (int x = xMin; x <= xMax; x++) {

					size_t vecIndex = get_vectorIndex(nowLayerID, nowDepthID, x, y);

					if (vecIndex >= vecBD_BlockDataList.size()) {
						continue;
					}

					int textureID = vecBD_BlockDataList[vecIndex];

					if (textureID == 0) {
						continue;
					}

					if (!IsBlockCell(textureID)) {
						continue;
					}

#ifdef _DEBUG
					totalBlockCount++;
#endif

					//完全に埋没しているブロックは描画をスキップする
					if (IsBlockFullyBuried(nowLayerID, nowDepthID, x, y)) {
#ifdef _DEBUG
						buriedSkipCount++;
#endif
						continue;
					}

					//第11週-M5（M5-11）：枠の形から、直方体の中心と大きさを決める
					//（IsBlockCell()を通った値は1～119なのでm_slotShapesの範囲内）
					const BlockShape& shape = m_slotShapes[textureID];
					Vector2 blockPos = gridSystem.GridToWorld(x, y);

					CubeDrawTarget target;
					calcCube(blockPos, slotDrawZ, shape, target.pos, target.size);
					target.fadeRate = fadeRate;
					target.slotIndex = textureID;

					//【第13週-M3】スタイルに応じて、別々の配列へ振り分ける
					if (drawStyle == Style_OutlineOnly) {
						s_wireframeDrawList.push_back(target);
					}
					else if (drawStyle == Style_SeeThrough) {
						//【第17週-追加】シースルーは別の配列へ（④で 殻→本体→線 を穴に合わせて描く）
						s_seeThroughDrawList.push_back(target);
					}
					else {
						s_normalDrawList.push_back(target);
					}
				}
			}
		}
	}

	//【第13週-M3】埋没スキップの計測結果を出力する
	//毎フレームだと邪魔なので、数秒に1回だけ出す
#ifdef _DEBUG
	static int s_buriedLogCount = 0;
	if (++s_buriedLogCount >= 180) {
		s_buriedLogCount = 0;
		//【第17週-追加】シースルーの数も出す
		ConsoleLogger::LogF("[3D] 通常 {} / 輪郭線 {} / シースルー {} / 埋没スキップ {} / 全体 {}",
			s_normalDrawList.size(), s_wireframeDrawList.size(), s_seeThroughDrawList.size(), buriedSkipCount, totalBlockCount);
	}
#endif

	//----------------------------------------
	//【第17週-追加】1個分の殻・本体の描き方を、ラムダにまとめた（①② と ④ の両方から呼ぶ）
	//----------------------------------------
	//★中身は今までの ①② のループの中身そのまま（絵は変わらない）★
	//④ のシースルーでも同じ描き方を使うため、書き写さずに1つの描き方を2か所から呼ぶ
	//（片方だけ直して食い違うのを防ぐ。ピラー③と同じ考え方）
	//C++の補足：[&] は「周りの変数（slotSrv・this など）を参照で使える」という意味

	//殻を1個描く（カリング・ピクセルシェーダーは呼ぶ側で設定しておく）
	auto drawShell = [&](const CubeDrawTarget& target) {

		//第11週-M5（M5-11）：殻は、透過を含まないブロックだけに描く
		//（透過を含む画像の殻を描くと、透けているはずの部分の後ろに黒い殻だけが残って見えてしまうため）
		//※ラムダの中なので continue ではなく return で抜ける
		if (m_slotShapes[target.slotIndex].hasTransparency) {
			return;
		}

		//直方体と同じ大きさに、既存の拡大率をかける
		Obj_TerrainCubeOutline.SetSize(MakeFloat3(
			target.size.x * CUBE_OUTLINE_SCALE,
			target.size.y * CUBE_OUTLINE_SCALE,
			target.size.z * CUBE_OUTLINE_SCALE
		));

		//★奥のレイヤーのアウトラインは、減衰させた色にする★
		//純黒のままだと、奥のレイヤーだけ輪郭が浮いて見えるため
		Obj_TerrainCubeOutline.SetColor(MakeFloat4(0.0f, 0.0f, 0.0f, target.fadeRate));
		Obj_TerrainCubeOutline.SetPos(target.pos);
		Obj_TerrainCubeOutline.Draw();
		};

	//本体を1個描く（カリング・ピクセルシェーダーは呼ぶ側で設定しておく）
	auto drawBody = [&](const CubeDrawTarget& target) {

		const BlockShape& shape = m_slotShapes[target.slotIndex];

		//★定数バッファの色で全体を暗くする★
		//面ごとの陰影は頂点カラーに焼き込まれており、
		//レイヤーの減衰は定数バッファで掛かるため、2つは互いに干渉しない
		Obj_TerrainCube.SetColor(
			MakeFloat4(target.fadeRate, target.fadeRate, target.fadeRate, 1.0f)
		);
		Obj_TerrainCube.SetPos(target.pos);
		Obj_TerrainCube.SetSize(target.size);

		//使うSRV：常に枠ごとのSRV（第11週-M7：インゲームのF8による差し替えは撤去した）
		ID3D11ShaderResourceView* srv = slotSrv[target.slotIndex];

		//第11週-M5（M5-11）：正方形になる1対の面が無ければ、全面を1回で描く（正方形の画像＝大多数はこちら）
		//※ラムダの中なので continue ではなく return で抜ける
		if (shape.squarePairAxis == SquarePairAxis::None) {
			Obj_TerrainCube.DrawWithTexture(srv);
			return;
		}

		//あれば、その1対の面だけ描画の呼び出しを分け、切り抜きUVで描く。他の面は通常のUV（単位行列）
		//切り抜きのUV変換 ＝ 拡大(U1−U0, V1−V0) → 移動(U0, V0)。
		//頂点シェーダーは uv×行列（行ベクトル）で掛けるため、DirectXMathの「拡大×移動」の順で作ればこの順に効く
		const DirectX::XMMATRIX cropTransform =
			DirectX::XMMatrixScaling(shape.cropU1 - shape.cropU0, shape.cropV1 - shape.cropV0, 1.0f) *
			DirectX::XMMatrixTranslation(shape.cropU0, shape.cropV0, 0.0f);
		const DirectX::XMMATRIX identity = DirectX::XMMatrixIdentity();

		//面の並び（cls_TerrainCube::CubeFace）：正面0・背面1・上面2・下面3・右面4・左面5
		//インデックスは面の番号順に6個ずつ並んでいるので、隣り合う面はまとめて1回で描ける
		if (shape.squarePairAxis == SquarePairAxis::TopBottom) {
			//横長の画像：天面と底面（面2・3＝インデックス12～23）を切り抜きで、正面・背面（0～11）と右・左（24～35）は通常
			Obj_TerrainCube.DrawWithTextureFaces(srv, cls_TerrainCube::IndexStartOfFace(cls_TerrainCube::Face_Front), cls_TerrainCube::INDEX_COUNT_PER_FACE * 2, identity);
			Obj_TerrainCube.DrawWithTextureFaces(srv, cls_TerrainCube::IndexStartOfFace(cls_TerrainCube::Face_Right), cls_TerrainCube::INDEX_COUNT_PER_FACE * 2, identity);
			Obj_TerrainCube.DrawWithTextureFaces(srv, cls_TerrainCube::IndexStartOfFace(cls_TerrainCube::Face_Top), cls_TerrainCube::INDEX_COUNT_PER_FACE * 2, cropTransform);
		}
		else {
			//縦長の画像：左右の側面（面4・5＝インデックス24～35）を切り抜きで、正面・背面・上面・下面（0～23）は通常
			Obj_TerrainCube.DrawWithTextureFaces(srv, cls_TerrainCube::IndexStartOfFace(cls_TerrainCube::Face_Front), cls_TerrainCube::INDEX_COUNT_PER_FACE * 4, identity);
			Obj_TerrainCube.DrawWithTextureFaces(srv, cls_TerrainCube::IndexStartOfFace(cls_TerrainCube::Face_Right), cls_TerrainCube::INDEX_COUNT_PER_FACE * 2, cropTransform);
		}
		};

	//----------------------------------------
	//【課題】落ち影：影の描き込みの時は、本体だけを描いて終わる
	//----------------------------------------
	//・殻・輪郭線は見た目の飾りなので影にしない（殻は本体より少し大きく、本体に自分の影を落としてしまうため）
	//・手前の「輪郭線だけ」「シースルー」のブロックも、物としてはそこにあるので、本体を描いて影を落とす
	if (Renderer::IsShadowPass()) {
		for (const CubeDrawTarget& target : s_normalDrawList) {
			drawBody(target);
		}
		for (const CubeDrawTarget& target : s_wireframeDrawList) {
			drawBody(target);
		}
		for (const CubeDrawTarget& target : s_seeThroughDrawList) {
			drawBody(target);
		}
		return;
	}

	//----------------------------------------
	//① アウトラインの殻を描く（通常描画のレイヤーのみ）
	//----------------------------------------
	if (!s_normalDrawList.empty()) {

		Renderer::SetCullMode(CullMode_Front);

		for (const CubeDrawTarget& target : s_normalDrawList) {
			drawShell(target); //【第17週-追加】中身はラムダへ移した（絵は同じ）
		}

		//----------------------------------------
		//② 本体を描く
		//----------------------------------------
		Renderer::SetCullMode(CullMode_Back);

		//第11週-M5（M5-2）：本体を描く間だけアルファテストに切り替える
		//（透明な部分のピクセルを捨てて、奥が見えるようにする。殻・輪郭線は既定のまま）
		Renderer::SetPixelShaderMode(PixelShaderMode::AlphaTest);

		for (const CubeDrawTarget& target : s_normalDrawList) {
			drawBody(target); //【第17週-追加】中身はラムダへ移した（絵は同じ）
		}

		//描き終えたら既定のピクセルシェーダーへ戻す（この後の輪郭線・キャラ・UIは既定で描く）
		Renderer::SetPixelShaderMode(PixelShaderMode::Default);
	}

	//----------------------------------------
	//③ 手前レイヤーの12辺ラインを描く
	//----------------------------------------
	if (!s_wireframeDrawList.empty()) {

		//カリングは線分描画に影響しないが、状態を明示しておく
		Renderer::SetCullMode(CullMode_Back);

		Obj_CubeWireframe.SetColor(MakeFloat4(
			LAYER_WIREFRAME_COLOR_R,
			LAYER_WIREFRAME_COLOR_G,
			LAYER_WIREFRAME_COLOR_B,
			1.0f
		));

		for (const CubeDrawTarget& target : s_wireframeDrawList) {
			//第11週-M5（M5-11）：輪郭線も直方体と同じ大きさと位置にする（半ブロックなら半ブロックの輪郭になる。確認項目16）
			Obj_CubeWireframe.SetSize(target.size);
			Obj_CubeWireframe.SetPos(target.pos);
			Obj_CubeWireframe.Draw();
		}
	}

	//----------------------------------------
	//④【第17週-追加】シースルーのブロックを描く（仕様書7.1・図S-2・図S-9）
	//----------------------------------------
	//普通に描くが、画面上のプレイヤーの周りの穴の中は殻・本体を描かず、代わりに12辺ラインを描く
	//穴の判定はシェーダーの共通関数 IsInSeeThroughHole() 1つだけ（殻・本体は「穴の外」、線は「穴の中」）
	//★「全部の殻 → 全部の本体 → 全部の線」の順★（①② と同じく、ステートの切り替えを各1回にするため）
	if (!s_seeThroughDrawList.empty()) {

		//殻：前面カリング＋穴の外だけ
		Renderer::SetCullMode(CullMode_Front);
		Renderer::SetPixelShaderMode(PixelShaderMode::SeeThroughOutside);
		for (const CubeDrawTarget& target : s_seeThroughDrawList) {
			drawShell(target);
		}

		//本体：背面カリング＋穴の外だけ＋アルファテスト（穴の外の見え方は②と同じ）
		Renderer::SetCullMode(CullMode_Back);
		Renderer::SetPixelShaderMode(PixelShaderMode::SeeThroughOutsideAlphaTest);
		for (const CubeDrawTarget& target : s_seeThroughDrawList) {
			drawBody(target);
		}

		//線：穴の中だけ（色・大きさ・位置は③の線と同じ）
		Renderer::SetPixelShaderMode(PixelShaderMode::SeeThroughInside);
		Obj_CubeWireframe.SetColor(MakeFloat4(
			LAYER_WIREFRAME_COLOR_R,
			LAYER_WIREFRAME_COLOR_G,
			LAYER_WIREFRAME_COLOR_B,
			1.0f
		));
		for (const CubeDrawTarget& target : s_seeThroughDrawList) {
			Obj_CubeWireframe.SetSize(target.size);
			Obj_CubeWireframe.SetPos(target.pos);
			Obj_CubeWireframe.Draw();
		}

		//描き終えたら既定のピクセルシェーダーへ戻す（この後のギミック・キャラ・UIは既定で描く）
		Renderer::SetPixelShaderMode(PixelShaderMode::Default);
	}
}

void StageData::AttackHitboxDebugDraw(void) {

	//攻撃中でなければ何も描画しない
	std::array<Vector2, 4> worldPoints;
	int stepIndex = -1;
	if (!playerController.TryGetCurrentAttackDebugHitbox(worldPoints, stepIndex)) {
		return;
	}

	//段ごとに色分け
	Vector4_ColorCode color = MakeColor4(255, 255, 255, 130);
	switch (stepIndex) {
	case 0: color = MakeColor4(55, 138, 221, 130); break;  //1段目 横薙ぎ：青
	case 1: color = MakeColor4(99, 153, 34, 130);  break;  //2段目 突き：緑
	case 2: color = MakeColor4(186, 117, 23, 130); break;  //3段目 縦薙ぎ：橙
	case 3: color = MakeColor4(226, 75, 74, 130);  break;  //4段目 大鎌AoE：赤
	default: break;                                        //それ以外：白
	}

	//【AL-1 Act17】4点から外接矩形を求めて描く部分は、P4と共通の関数へ切り出した
	DrawHitboxQuadPanel(worldPoints, color);
}

void StageData::HitboxPreviewDebugDraw(void) {
	//選んでいる段の判定の4点を、今の位置・向きで求める（範囲外なら描かない）
	//【AL-3 10A1】スマッシュの節を選んでいる時は、スマッシュの段の判定を描く
	std::array<Vector2, 4> worldPoints;
	//【AL-5 11A1】チェイスの節を選んでいる時は、チェイスの段の判定を描く
	if (m_isDebugPreviewChase) {
		if (!playerController.TryGetWorldHitboxPointsForChase(worldPoints)) {
			return;
		}
	}
	else if (m_isDebugPreviewSmash) {
		if (!playerController.TryGetWorldHitboxPointsForSmash(worldPoints)) {
			return;
		}
	}
	else {
		//表示する段が無ければ何もしない
		if (m_debugPreviewStep < 0) {
			return;
		}
		if (!playerController.TryGetWorldHitboxPointsForStep(m_debugPreviewStep, worldPoints)) {
			return;
		}
	}

	//薄い白（不透明度60/255）で描く
	DrawHitboxQuadPanel(worldPoints, MakeColor4(255, 255, 255, 60));
}

void StageData::DrawHitboxQuadPanel(const std::array<Vector2, 4>& worldPoints, const Vector4_ColorCode& color) {

	//【判定の表示を形通りに】まず4点そのままの形で描く（描けたらここで終わり。描けない時だけ、下の外側の長方形で描く）
	{
		const float drawZ = SlotToWorldZ(playerController.GetLayerID(), playerController.GetDepthID()) + DRAW_OFFSET_Z_HITBOX;
		if (DrawHitboxQuadShape(worldPoints, color, drawZ)) return;
	}

	//4点の最小/最大から中心座標とサイズを求める
	float minX = worldPoints[0].x, maxX = worldPoints[0].x;
	float minY = worldPoints[0].y, maxY = worldPoints[0].y;
	for (const Vector2& p : worldPoints) {
		minX = (std::min)(minX, p.x);
		maxX = (std::max)(maxX, p.x);
		minY = (std::min)(minY, p.y);
		maxY = (std::max)(maxY, p.y);
	}
	Vector2 centerAbstract = MakeFloat2((minX + maxX) * 0.5f, (minY + maxY) * 0.5f);
	Vector2 sizeAbstract = MakeFloat2(maxX - minX, maxY - minY);

	//【第13週-M2】攻撃判定パネルの描画Zを SlotToWorldZ() ベースへ置き換えた
	//攻撃判定はプレイヤーが出すものなので、プレイヤーの所属スロットを使う
	const float hitboxDrawZ =
		SlotToWorldZ(playerController.GetLayerID(), playerController.GetDepthID())
		+ DRAW_OFFSET_Z_HITBOX;

	Vector3 centerPixel = MakeFloat3(
		centerAbstract.x * GRID_CELL_SIZE,
		centerAbstract.y * GRID_CELL_SIZE,
		hitboxDrawZ
	);
	Vector3 sizePixel = MakeFloat3(sizeAbstract.x * GRID_CELL_SIZE, sizeAbstract.y * GRID_CELL_SIZE, 0.0f);

	//呼び出し元が決めた色で描く（パネルは1個を使い回すスタンプ方式）
	Obj_AttackHitboxPanel.SetColor(color);
	Obj_AttackHitboxPanel.SetPos(centerPixel);
	Obj_AttackHitboxPanel.SetSize(sizePixel);
	Obj_AttackHitboxPanel.Draw();
}

//--------------------------------------------------------------------------------------
//【判定の表示を形通りに】判定の4点（マス・ワールド）をそのまま頂点にして描く
//並びは TL→TR→BR→BL。帯（TRIANGLESTRIP）で描くので TL→TR→BL→BR の順に入れる（左向きで並びが裏返っても、両面描くので見える）
//行列・定数バッファ・板の白い絵は、パネル（cls_Object）と同じ物を使う（色の出方・カメラの見え方をそろえる）
//--------------------------------------------------------------------------------------
bool StageData::DrawHitboxQuadShape(const std::array<Vector2, 4>& p, const Vector4_ColorCode& color, float drawZ) {
	ID3D11Device* device = Renderer::GetDevice();
	ID3D11DeviceContext* ctx = Renderer::GetDeviceContext();
	if (device == nullptr || ctx == nullptr) return false;

	//頂点バッファ（1回だけ作る。毎回 4 点を書き換えるので DYNAMIC）
	if (m_hitboxShapeVB == nullptr) {
		if (m_hitboxShapeVBTried) return false;
		m_hitboxShapeVBTried = true;
		D3D11_BUFFER_DESC bd{};
		bd.Usage = D3D11_USAGE_DYNAMIC;
		bd.ByteWidth = sizeof(Vertex) * 4;
		bd.BindFlags = D3D11_BIND_VERTEX_BUFFER;
		bd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
		if (FAILED(device->CreateBuffer(&bd, nullptr, &m_hitboxShapeVB))) {
			ConsoleLogger::Log("[StageData] hitbox shape buffer could not be created (the outer rectangle is drawn instead)");
			m_hitboxShapeVB = nullptr;
			return false;
		}
	}

	//4点をピクセルに直して書き込む（TL・TR・BL・BR の順）
	D3D11_MAPPED_SUBRESOURCE mapped{};
	if (FAILED(ctx->Map(m_hitboxShapeVB, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) return false;
	Vertex* v = static_cast<Vertex*>(mapped.pData);
	const int order[4] = { 0, 1, 3, 2 };
	const float uv[4][2] = { { 0.0f, 0.0f }, { 1.0f, 0.0f }, { 0.0f, 1.0f }, { 1.0f, 1.0f } };
	for (int i = 0; i < 4; ++i) {
		const Vector2& q = p[static_cast<std::size_t>(order[i])];
		v[i] = Vertex{ q.x * GRID_CELL_SIZE, q.y * GRID_CELL_SIZE, drawZ, 1.0f, 1.0f, 1.0f, 1.0f, uv[i][0], uv[i][1] };
	}
	ctx->Unmap(m_hitboxShapeVB, 0);

	//板と同じ置き方：ワールドは単位（頂点がもう位置を持つ）× カメラ、投影は今の投影
	const bool isPerspective = (Renderer::GetProjectionMode() == Projection_Perspective3D);
	ConstBuffer cb{};
	cb.matrixProj = DirectX::XMMatrixTranspose(Renderer::GetProjectionMatrix());
	cb.matrixWorld = DirectX::XMMatrixTranspose(RootGameData::camera.BuildRenderViewMatrix(isPerspective));
	cb.matrixTex = DirectX::XMMatrixTranspose(DirectX::XMMatrixIdentity());
	cb.color = DirectX::XMFLOAT4(color.red / 255.0f, color.green / 255.0f, color.blue / 255.0f, color.alpha / 255.0f);
	ctx->UpdateSubresource(Renderer::GetConstantBuffer(), 0, nullptr, &cb, 0, 0);

	UINT stride = sizeof(Vertex), offset = 0;
	ctx->IASetVertexBuffers(0, 1, &m_hitboxShapeVB, &stride, &offset);
	ID3D11ShaderResourceView* srv = Obj_AttackHitboxPanel.GetTextureSRV();
	if (srv == nullptr) srv = Renderer::GetMissingTextureSRV();
	ctx->PSSetShaderResources(0, 1, &srv);

	//並びの向きに関係なく見えるよう、描く間だけ裏面カリングを切る
	const CullMode previousCull = Renderer::GetCullMode();
	Renderer::SetCullMode(CullMode_None);
	ctx->Draw(4, 0);
	Renderer::SetCullMode(previousCull);
	return true;
}

void StageData::EnemyHitboxDebugDraw(void) {

	//【AL-2 敵基盤1】「リストの何番目か」で決めていた配色の表は消し、種類の定義表の editorColor を使う形にした

	//ヒットフラッシュ中に共通で使う色
	const Vector4_ColorCode flashColor = MakeColor4(230, 40, 40, 200);

	//敵リストを全走査し、1体ずつパネルを使い回して描画する
	for (size_t i = 0; i < vecEnemy_TestList.size(); ++i) {
		const EnemyActor& enemy = vecEnemy_TestList[i];

		//完全に透明（吹っ飛び演出が終わった）敵は、描画そのものをスキップする
		//【AL-2 敵基盤1】退場した敵（ステージの下へ落ちた敵）も描かない
		if (enemy.GetAlpha() <= 0.0f || enemy.IsExited()) {
			continue;
		}

		//抽象単位の座標・サイズを、ピクセル単位へ変換する
		//【AL-3 10A3】判定上の位置（GetPos）ではなく「描く位置」（GetVisualPos）を使う形にした
		//吹っ飛び移動中は、判定上の位置が既に到着側にあるため、見た目は部品が補間した位置で描く
		//（吹っ飛び移動中でなければ、今まで通り「判定上の位置のXY＋SlotToWorldZ」と同じ結果になる）
		//XYはマス、Zはピクセル（SlotToWorldZ() と同じ単位）
		const Vector3 enemyVisualPos = enemy.GetVisualPos();

		Vector3 enemyAbstractSize = enemy.GetSize();
		//【第13週-M2】敵の描画Zを SlotToWorldZ() ベースへ置き換えた
		//
		//★毎フレーム算出すること（キャッシュしない）★
		//EnemyActor は実行中にレイヤーが変化しうる（10A3の吹っ飛び移動）。
		//生成時に計算して保持すると、吹き飛ばして奥へ飛ばしたのに
		//見た目が手前のレイヤーに残ることになる
		const float enemyDrawZ = enemyVisualPos.z + DRAW_OFFSET_Z_ENEMY;

		Vector3 pixelPos = MakeFloat3(enemyVisualPos.x * GRID_CELL_SIZE, enemyVisualPos.y * GRID_CELL_SIZE, enemyDrawZ);
		Vector3 pixelSize = MakeFloat3(enemyAbstractSize.x * GRID_CELL_SIZE, enemyAbstractSize.y * GRID_CELL_SIZE, 0.0f);

		//【AL-2 敵基盤1】基本色は、その敵の種類の色（定義表を描く瞬間に読む。今は全て紫）
		Vector4_ColorCode color = GetEnemyTypeDefinition(enemy.GetTypeID()).editorColor;

		//ヒットフラッシュ中なら、基本色より優先してフラッシュ色で上書きする
		if (enemy.IsHitFlashing()) {
			color = flashColor;
		}

		//敵自身が持つアルファ値（0.0〜1.0）を、色のalpha成分（0〜255）に掛け合わせる
		//これにより、基本色・フラッシュ色どちらの状態でも、吹っ飛びの進行に応じて薄くなっていく
		color.alpha = static_cast<uint8_t>(color.alpha * enemy.GetAlpha());

		Obj_EnemyHitboxPanel.SetColor(color);
		Obj_EnemyHitboxPanel.SetPos(pixelPos);
		Obj_EnemyHitboxPanel.SetSize(pixelSize);
		Obj_EnemyHitboxPanel.Draw();
	}
}

void StageData::BackgroundDraw(void) {

	if (now_BgPresetID == BackgroundPresetID::BG_NONE) {
		Obj_Background.Draw();
		return;
	}

	const BackgroundPresetParam& param = BgPreset.Bg_Preset[now_BgPresetID];

	Vector3 camPos = RootGameData::camera.GetPos();
	float screenHalfW = SCREEN_WIDTH * 0.5f;
	float screenHalfH = SCREEN_HEIGHT * 0.5f;
	float screenLeft = camPos.x - screenHalfW;
	float screenRight = camPos.x + screenHalfW;
	float screenBottom = camPos.y - screenHalfH;
	float screenTop = camPos.y + screenHalfH;

	switch (param.scrDir) {
	case ScrollDirection::HorizontalScroll: {
		float camScrollRangeY = EditorSize_HEIGHT * GRID_CELL_SIZE - SCREEN_HEIGHT;
		float requiredH = SCREEN_HEIGHT + camScrollRangeY * (1.0f - param.parallaxY);

		float tileY = camPos.y * param.parallaxY - (camScrollRangeY * 0.5f) * (1.0f - param.parallaxY);

		float tileH = requiredH > SCREEN_HEIGHT ? requiredH : (float)SCREEN_HEIGHT;

		float scaleRatio = tileH / param.imageSize.y;
		float tileW = param.imageSize.x * scaleRatio;
		tileW = tileW > SCREEN_WIDTH ? tileW : (float)SCREEN_WIDTH;

		float stageLeft = -SCREEN_WIDTH * 0.5f;
		float relLeft = screenLeft - stageLeft;
		float relRight = screenRight - stageLeft;

		int firstX = (int)floorf(relLeft / tileW) - 1;
		int lastX = (int)ceilf(relRight / tileW) + 1;

		for (int i = firstX; i <= lastX; i++)
		{
			float tileX = stageLeft + i * tileW + tileW * 0.5f;
			Obj_Background.SetPos({ tileX, tileY, 0.0f });
			Obj_Background.SetSize({ tileW, tileH, 0.0f });
			Obj_Background.Draw();
		}
		break;
	}
	case ScrollDirection::VerticalScroll: {
		float camScrollRangeX = EditorSize_WIDTH * GRID_CELL_SIZE - SCREEN_WIDTH;
		float requiredW = SCREEN_WIDTH + camScrollRangeX * (1.0f - param.parallaxX);

		float tileX = camPos.x * param.parallaxX - (camScrollRangeX * 0.5f) * (1.0f - param.parallaxX);

		float tileW = requiredW > SCREEN_WIDTH ? requiredW : (float)SCREEN_WIDTH;

		float scaleRatio = tileW / param.imageSize.x;
		float tileH = param.imageSize.y * scaleRatio;
		tileH = tileH > SCREEN_HEIGHT ? tileH : (float)SCREEN_HEIGHT;

		float stageTop = SCREEN_HEIGHT * 0.5f;
		float relTop = stageTop - screenTop;
		float relBottom = stageTop - screenBottom;

		int firstY = (int)floorf(relTop / tileH) - 1;
		int lastY = (int)ceilf(relBottom / tileH) + 1;

		for (int i = firstY; i <= lastY; i++)
		{
			float tileY = stageTop - i * tileH - tileH * 0.5f;
			Obj_Background.SetPos({ tileX, tileY, 0.0f });
			Obj_Background.SetSize({ tileW, tileH, 0.0f });
			Obj_Background.Draw();
		}
		break;
	}
	case ScrollDirection::STATIC:
	default: {
		Vector2 tileSize = BgPreset.GetTileSize(param);
		Obj_Background.SetPos({ camPos.x, camPos.y, 0.0f });
		Obj_Background.SetSize({ tileSize.x, tileSize.y, 0.0f });
		Obj_Background.Draw();
		break;
	}
	}
}

void StageData::RestartStage(void) {
	//【弾で破壊可能型を壊す修正のついで】やり直しの時に、飛んでいる弾をすべて消す
	//（今まではシーンを出る時の Reset() でしか消しておらず、やり直した直後に前の弾が残っていた）
	//★Load() より前に消す★（Load() が失敗して今のステージのまま続ける場合でも、弾は消してよいため）
	projectileManager.Clear();

	//直近と同じパスでステージを読み込み直す
	//（テストプレイ経由ならTESTPLAY_SAVE_PATH、タイトル直プレイならSAVE_PATHのまま維持される）
	if (!Load(m_currentStagePath)) {
		ConsoleLogger::LogF("[StageData] ステージの再読み込みに失敗しました");
	}

	//【第13週-M3】リスポーン時に、カメラZをプレイヤーのレイヤーへ合わせ直す
	//
	//★Load() の中で playerController.Init() が呼ばれ、
	//　プレイヤーのレイヤーは Layer_Default へ戻る（第13週-M3 Step7）★
	//
	//しかしカメラZを設定しているのは sceneMainGame::SceneTrans() だけであり、
	//リスタート時にはそこを通らない。そのため
	//　プレイヤー：Layer_Default（中心Z=448）
	//　カメラZ　：Layer_Back用の -12 のまま
	//という食い違いが残り、カメラとの距離が 460px（本来780px）になって
	//★プレイヤーが1.7倍の大きさで表示される★
	//
	//「レイヤーが戻っていない」ように見えるが、実際はカメラが奥にいるだけ。
	//【第16週-M2】カメラXYも即座に合わせる（毎フレームの追従は FollowTo() で遅れて付いてくるため、
	//ここで合わせないと、やり直した瞬間に前の位置から開始地点まで滑ってしまう）。XY・Zは SnapCameraToPlayer() でまとめて扱う
	SnapCameraToPlayer();
}

//【第16週-M2】カメラをプレイヤーへ即座に合わせる（仕様書6.5節。この順番で行う）
void StageData::SnapCameraToPlayer(void) {
	//必殺技のカメラ演出の印と、前回渡した平行の要求の記録を下ろす
	//★角度を目標に合わせる（最後）より前に下ろす★（目標が「平行」のまま合わせてしまわないように）
	m_isOugiCameraActive = false;
	m_wasFlatCameraRequested = false;

	//カメラ側の平行の要求も下ろす（必殺技の余韻中に死んでも、復活後は斜めに戻る）
	RootGameData::camera.SetFlatRequested(false);

	//XYをプレイヤーの見た目上の位置へ即座に（ステージ範囲でクランプ）
	RootGameData::camera.SnapTo(GetPlayerVisualPos() * GRID_CELL_SIZE);

	//Zをプレイヤーのレイヤーへ
	RootGameData::camera.SetLayerZ(CalcCameraZForLayer(playerController.GetLayerID()));

	//【第16週-M2】見下ろし角度も目標ちょうどに（寄せている途中の角度を持ち越さない。上で平行の要求を下ろしたので、目標は通常の角度）
	RootGameData::camera.SnapPitchToTarget();
}

//【AL-6 13A1】復活（死亡・落下）。RestartStage() と同じ形で、プレイヤーの初期化だけ Respawn にする
void StageData::RespawnPlayer(void) {
	//飛んでいる弾をすべて消す（RestartStage() と同じ。Load() が失敗しても弾は消してよいので、Load() より前）
	projectileManager.Clear();

	//直近と同じパスでステージを読み込み直す。プレイヤーは命ごとの状態だけ戻す（キャラデータ・ゲージは残す）
	if (!Load(m_currentStagePath, PlayerInitMode::Respawn)) {
		ConsoleLogger::LogF("[StageData] 復活の時のステージの再読み込みに失敗しました。今のステージのまま、開始地点から復活します");

		//Load() が失敗すると、プレイヤーの初期化まで進まないので、ここで復活させる
		//（そうしないと死んだままになり、毎フレーム読み込み直しが続いてしまう）
		playerController.Respawn(spawnPos);

		//【第15週-M0】復活でスロットが中層・Middle に戻るので、開始・復活のスロット（スタートのスロット）へ置き直す
		ApplySpawnSlot();
	}

	//カメラをプレイヤー（復活で Layer_Default・開始地点）へ即座に合わせ直す（RestartStage() と同じ理由）
	//★必須★：死亡したフレームは FixedUpdate() の最後の SetLayerZ() を通らないため
	//【第16週-M2】XYも即座に合わせる（遅れて付いてくる追従のままだと、落ちた所から開始地点まで滑ってしまう）
	//★Load() の成功・失敗どちらの後でも通る、この位置に1回だけ置く★
	SnapCameraToPlayer();
}

//【AL-2 ギミック描画の3D化】ギミック1個分の、描く立方体と描画スタイル・フェード率を求める
StageData::GimmickCubeTarget StageData::BuildGimmickCubeTarget(const StageGimmickData& gimmick) const {

	GimmickCubeTarget target;

	//位置・大きさは、当たり判定と同じ BuildGimmickAABB() を再利用する（抽象単位。動く床の移動量も入っている）
	//描画はピクセル単位で行うため、GRID_CELL_SIZEを掛けて変換する
	const TerrainAABB aabb = BuildGimmickAABB(gimmick);

	//Zはスロットの中心（ブロックと同じ）。奥行き1マスなので、スロットの中心から前後に半マスずつ広がる
	//★aabb ではなく gimmick からレイヤー・depthを取ること★（BuildGimmickAABB() の layerID は描画の元データではないため。第13週-M2の注意）
	const float slotDrawZ = SlotToWorldZ(gimmick.layerID, gimmick.depthID) + DRAW_OFFSET_Z_TERRAIN;

	target.pos = MakeFloat3(aabb.pos.x * GRID_CELL_SIZE, aabb.pos.y * GRID_CELL_SIZE, slotDrawZ);
	//★Zに0を渡すと立方体が潰れる（cls_TerrainCube::SetSizeの注意書き）★ので、奥行きは必ず1マス分を入れる
	target.size = MakeFloat3(aabb.size.x * GRID_CELL_SIZE, aabb.size.y * GRID_CELL_SIZE, GRID_CELL_SIZE);

	//プレイヤーが今いるスロットを基準に、ブロックと同じ判定で描画スタイル・減衰率を決める
	const LayerID activeLayer = playerController.GetLayerID();
	const DepthID activeDepth = playerController.GetDepthID();
	target.drawStyle = DecideLayerDrawStyle(activeLayer, activeDepth, gimmick.layerID, gimmick.depthID);
	target.fadeRate = CalcLayerFadeRate(activeLayer, gimmick.layerID);

	return target;
}

void StageData::GimmickDrawOpaque(void) {

	//フェーズ②（透視投影＋深度テスト＋書き込み）の中、BlockDraw() の後で呼ばれる
	//地形として当たるギミックだけを、ブロックと同じ「殻 → 本体」の順で描く。輪郭だけのスロットは12辺ライン
	for (const StageGimmickData& gimmick : vecGimmick_TestList) {

		//地形として当たらない物は、半透明の方（GimmickDrawTranslucent）で描く
		//（破壊された破壊可能型も「当たらない」になるので、破壊演出中はそちらで半透明に描かれる）
		if (!DoesGimmickCollideAsTerrain(gimmick)) {
			continue;
		}

		//【第17週-追加】受け取った後で、描画スタイルを不透明の物用に読み替える（そのため const を外した）
		//★BuildGimmickCubeTarget() の中では読み替えない★（半透明側の GimmickDrawTranslucent() も同じ関数を使うため）
		GimmickCubeTarget target = BuildGimmickCubeTarget(gimmick);
		target.drawStyle = ToOpaqueDrawStyle(target.drawStyle, m_isSeeThroughActiveThisFrame);

		//「隠す」スロットは描かない
		if (target.drawStyle == Style_Hidden) {
			continue;
		}

		//【課題】落ち影：影の描き込みの時は、本体だけを描く（殻・輪郭線は飾りなので影にしない。BlockDraw() と同じ考え）
		if (Renderer::IsShadowPass()) {
			Obj_GimmickCube.SetColor(MakeFloat4(1.0f, 1.0f, 1.0f, 1.0f));
			Obj_GimmickCube.SetPos(target.pos);
			Obj_GimmickCube.SetSize(target.size);
			Obj_GimmickCube.Draw();
			continue;
		}

		//「輪郭だけ」スロット：ブロックと同じ色の12辺ライン
		if (target.drawStyle == Style_OutlineOnly) {
			Renderer::SetCullMode(CullMode_Back);
			Obj_CubeWireframe.SetColor(MakeFloat4(LAYER_WIREFRAME_COLOR_R, LAYER_WIREFRAME_COLOR_G, LAYER_WIREFRAME_COLOR_B, 1.0f));
			Obj_CubeWireframe.SetSize(target.size);
			Obj_CubeWireframe.SetPos(target.pos);
			Obj_CubeWireframe.Draw();
			continue;
		}

		//【第17週-追加】「シースルー」スロット：「通常」と同じ殻・本体を、穴の外だけ描く。最後に穴の中だけ12辺ラインを描く
		//殻・本体の描き方は書き写さず、下の「通常」の描き方をそのまま使い、前後でピクセルシェーダーだけ切り替える
		//（ギミックの本体はテクスチャの透過を使わないので、アルファテストの無い「穴の外だけ」で殻・本体の両方を描く）
		const bool isSeeThrough = (target.drawStyle == Style_SeeThrough);
		if (isSeeThrough) {
			Renderer::SetPixelShaderMode(PixelShaderMode::SeeThroughOutside);
		}

		//「通常」スロット：① 殻（表面を捨てて裏面だけ描く＝背面法アウトライン。BlockDraw() と同じ書き方）
		Renderer::SetCullMode(CullMode_Front);
		Obj_TerrainCubeOutline.SetSize(MakeFloat3(
			target.size.x * CUBE_OUTLINE_SCALE,
			target.size.y * CUBE_OUTLINE_SCALE,
			target.size.z * CUBE_OUTLINE_SCALE
		));
		Obj_TerrainCubeOutline.SetColor(MakeFloat4(0.0f, 0.0f, 0.0f, target.fadeRate));
		Obj_TerrainCubeOutline.SetPos(target.pos);
		Obj_TerrainCubeOutline.Draw();

		//② 本体：種類の色に、レイヤーの減衰率を掛けて暗くする（不透明。ブロックと同じく色で減衰させる）
		Renderer::SetCullMode(CullMode_Back);
		const Vector4 baseColor = GetGimmickColor(gimmick);
		Obj_GimmickCube.SetColor(MakeFloat4(
			baseColor.r * target.fadeRate,
			baseColor.g * target.fadeRate,
			baseColor.b * target.fadeRate,
			1.0f));
		Obj_GimmickCube.SetPos(target.pos);
		Obj_GimmickCube.SetSize(target.size);
		Obj_GimmickCube.Draw();

		//【第17週-追加】「シースルー」スロット：③ 穴の中だけ、ブロックと同じ色の12辺ライン → 既定のシェーダーへ戻す
		if (isSeeThrough) {
			Renderer::SetPixelShaderMode(PixelShaderMode::SeeThroughInside);
			Obj_CubeWireframe.SetColor(MakeFloat4(LAYER_WIREFRAME_COLOR_R, LAYER_WIREFRAME_COLOR_G, LAYER_WIREFRAME_COLOR_B, 1.0f));
			Obj_CubeWireframe.SetSize(target.size);
			Obj_CubeWireframe.SetPos(target.pos);
			Obj_CubeWireframe.Draw();
			Renderer::SetPixelShaderMode(PixelShaderMode::Default);
		}
	}

	//カリングを既定（裏面を捨てる）に戻しておく
	Renderer::SetCullMode(CullMode_Back);
}

void StageData::GimmickDrawTranslucent(void) {

	//フェーズ③（透視投影＋深度テストのみ）の中、今までの GimmickDraw() の位置で呼ばれる
	//地形として当たらないギミックを半透明の立方体（殻なし）で描き、反射壁には向きの矢印を描く
	Renderer::SetCullMode(CullMode_Back);

	//半透明の不透明度（例の値。見た目で調整する）
	constexpr float TRANSLUCENT_ALPHA = 0.5f;

	for (const StageGimmickData& gimmick : vecGimmick_TestList) {

		//破壊可能型：フラッシュ演出も終わったら、もう描画しない
		if (gimmick.gimmickType == Gimmick_Destructible && gimmick.isDestroyed && gimmick.destroyFlashTimer <= 0.0f) {
			continue;
		}

		const bool collides = DoesGimmickCollideAsTerrain(gimmick);
		const GimmickCubeTarget target = BuildGimmickCubeTarget(gimmick);

		//「隠す」スロットは描かない
		if (target.drawStyle == Style_Hidden) {
			continue;
		}

		//反射壁の矢印（スタイル「通常」の時だけ。反射壁は常に当たるので、本体は不透明の方で描かれている）
		if (gimmick.gimmickType == Gimmick_ReflectWall && target.drawStyle == Style_Normal) {
			DrawReflectArrow3D(gimmick, target);
		}

		//当たる物の本体は、不透明の方で描き終えている
		if (collides) {
			continue;
		}

		//「輪郭だけ」スロット：12辺ライン
		if (target.drawStyle == Style_OutlineOnly) {
			Obj_CubeWireframe.SetColor(MakeFloat4(LAYER_WIREFRAME_COLOR_R, LAYER_WIREFRAME_COLOR_G, LAYER_WIREFRAME_COLOR_B, 1.0f));
			Obj_CubeWireframe.SetSize(target.size);
			Obj_CubeWireframe.SetPos(target.pos);
			Obj_CubeWireframe.Draw();
			continue;
		}

		//「通常」スロット：半透明の立方体（不透明度0.5×フェード率。殻は描かない）
		const Vector4 baseColor = GetGimmickColor(gimmick);
		Obj_GimmickCube.SetColor(MakeFloat4(baseColor.r, baseColor.g, baseColor.b, TRANSLUCENT_ALPHA * target.fadeRate));
		Obj_GimmickCube.SetPos(target.pos);
		Obj_GimmickCube.SetSize(target.size);
		Obj_GimmickCube.Draw();
	}
}

void StageData::DrawReflectArrow3D(const StageGimmickData& gimmick, const GimmickCubeTarget& target) {

	//板3枚の位置・大きさ・角度を求める（エディタと共通の関数。向きが(0,0)なら描かない）
	std::array<ReflectArrowPart, 3> parts;
	const float shortSide = (std::min)(target.size.x, target.size.y);
	if (!BuildReflectArrowParts(MakeFloat2(target.pos.x, target.pos.y), gimmick.params.reflectDirection, shortSide, GRID_CELL_SIZE, parts)) {
		return;
	}

	//立方体の正面（スロットの中心から半マス手前）の、さらに少し手前に描く（手前＝Zが小さい側）
	//（ぴったり正面に置くと、深度テストで正面と同じ深さになり、ちらつくため）
	constexpr float ARROW_FRONT_MARGIN = 1.0f; //ピクセル（例の値）
	const float arrowZ = target.pos.z - target.size.z * 0.5f - ARROW_FRONT_MARGIN;

	//ギミックの板を使い回して、白い細長い板を3枚描く
	//★描き終えたら角度を0に戻す★（他の場所で使う時に、回ったまま残らないようにするため）
	Obj_GimmickPanel.SetColor(MakeFloat4(1.0f, 1.0f, 1.0f, target.fadeRate));
	for (const ReflectArrowPart& part : parts) {
		Obj_GimmickPanel.SetPos(MakeFloat3(part.center.x, part.center.y, arrowZ));
		Obj_GimmickPanel.SetSize(MakeFloat3(part.size.x, part.size.y, 0.0f));
		Obj_GimmickPanel.SetAngle(part.angleDegrees);
		Obj_GimmickPanel.Draw();
	}
	Obj_GimmickPanel.SetAngle(0.0f);
}


//========================================
//【第15週-M0】スタート・ゴール
//========================================

void StageData::ResolveActiveGoal(void) {

	//まず「ゴール無し」から始める
	m_activeGoal.reset();

	//クリア条件がゴール到達でなければ、ゴールは出さない（データにゴールがあっても使わない。図SG-11）
	if (m_stageSettings.clearCondition != ClearConditionType::GoalReach) {
		return;
	}

	//置いたゴールがあればそれを使う
	if (m_stageSettings.goal.has_value()) {
		m_activeGoal = m_stageSettings.goal;
		m_activeGoal->depthID = ActiveDepthOf(m_activeGoal->depthID); //【depth の凍結】使わない depth のゴールは、同じレイヤーの Middle で使う（D2。クリアできなくならないように）
		return;
	}

	//ゴールが無ければ仮ゴール：足元＝横は右端から2列目、縦は一番下の行。スロットは中層・Middle（データには書かない）
	StageMarkerData provisionalGoal;
	provisionalGoal.gridX = EditorSize_WIDTH - 2;
	provisionalGoal.gridY = EditorSize_HEIGHT - 1;
	provisionalGoal.layerID = LayerID::Layer_Default;
	provisionalGoal.depthID = DepthID::Depth_Middle;

	//ステージが小さすぎて仮ゴールの占有範囲が収まらない（幅3未満・高さ4未満）なら作れない
	if (!IsFootprintInsideStage(StageMarkerType::Goal, provisionalGoal.gridX, provisionalGoal.gridY, EditorSize_WIDTH, EditorSize_HEIGHT)) {
		ConsoleLogger::LogF("[StageData] ステージが小さすぎるため、仮ゴールを作れません（幅={}, 高さ={}）。ゴール無しとして扱います",
			EditorSize_WIDTH, EditorSize_HEIGHT);
		return;
	}

	m_activeGoal = provisionalGoal;
	ConsoleLogger::LogF("[StageData] ゴールが未配置のため、仮ゴールを使います（足元=({}, {})、中層・Middle）",
		provisionalGoal.gridX, provisionalGoal.gridY);
}

void StageData::UpdateGoalContact(void) {

	//毎フレーム求め直す（まず「触れていない・点滅しない」）
	m_isTouchingGoal = false;
	m_isGoalHintActive = false;

	//使うゴールが無ければ判定しない（図SG-27）
	if (!m_activeGoal.has_value()) {
		return;
	}
	const StageMarkerData& goal = *m_activeGoal;

	//働く範囲（マスの矩形）を、ワールドの箱（抽象単位。中心と大きさ）に直す
	//両端のマスの中心を求めてから真ん中を取る（グリッドYは下向き・ワールドYは上向きなので、向きを気にせず済む）
	const MarkerGridRect workArea = CalcWorkAreaRect(StageMarkerType::Goal, goal);
	GridSystem gridSystem;
	const Vector2 cornerA = gridSystem.GridToWorld(workArea.x0, workArea.y0);
	const Vector2 cornerB = gridSystem.GridToWorld(workArea.x1, workArea.y1);
	const float goalCenterX = (cornerA.x + cornerB.x) * 0.5f / GRID_CELL_SIZE;
	const float goalCenterY = (cornerA.y + cornerB.y) * 0.5f / GRID_CELL_SIZE;
	const float goalHalfW = static_cast<float>(workArea.x1 - workArea.x0 + 1) * 0.5f;
	const float goalHalfH = static_cast<float>(workArea.y1 - workArea.y0 + 1) * 0.5f;

	//プレイヤーの当たり判定の箱（中心と大きさ。抽象単位）
	const Vector3 playerPos = playerController.GetPos();
	const Vector3 playerSize = playerController.GetSize();

	//XYで少しでも重なるか（中心同士の距離が、半分の大きさの合計より小さい）
	const bool isOverlappingXY =
		(std::abs(playerPos.x - goalCenterX) < goalHalfW + playerSize.x * 0.5f) &&
		(std::abs(playerPos.y - goalCenterY) < goalHalfH + playerSize.y * 0.5f);
	if (!isOverlappingXY) {
		return; //触れていない・点滅しない
	}

	//スロットの条件（判定の細かさ。判定上のスロット＝地形の判定に使っているレイヤー・depth）
	const GoalSlotMatchMode matchMode = ToGoalSlotMatchMode(RootGameData::actionTuning.goalSlotMatchMode);
	const bool isSameLayer = (playerController.GetLayerID() == goal.layerID);
	const bool isSameDepth = (playerController.GetDepthID() == goal.depthID);
	const bool isSlotMatched = (matchMode == GoalSlotMatchMode::LayerOnly) ? isSameLayer : (isSameLayer && isSameDepth);

	if (isSlotMatched) {
		//XYもスロットも合っている：触れた
		m_isTouchingGoal = true;
		return;
	}

	//XYは合っているのにスロットだけ違う：レイヤー間移動中でなければ点滅させる（図SG-24）
	if (!playerController.IsInLayerTransition()) {
		m_isGoalHintActive = true;
	}
}

void StageData::ApplySpawnSlot(void) {
	//プレイヤーの初期化・復活は Layer_Default・Depth_Middle に戻すので、その後で開始・復活のスロットへ上書きする
	playerController.SetLayerID(m_spawnLayer);
	playerController.SetDepthID(m_spawnDepth);
}

void StageData::GoalDraw(void) {

	//使うゴールが無ければ描かない（クリア条件がゴール到達でない時も、ここで描かれなくなる。図SG-11）
	if (!m_activeGoal.has_value()) {
		return;
	}
	const StageMarkerData& goal = *m_activeGoal;

	//プレイヤーが今いるスロットを基準に、ブロック・ギミックと同じ判定で描画スタイル・減衰率を決める
	const LayerDrawStyle drawStyle = DecideLayerDrawStyle(playerController.GetLayerID(), playerController.GetDepthID(), goal.layerID, goal.depthID);
	if (drawStyle == Style_Hidden) {
		return; //「隠す」スロットは描かない
	}
	const float fadeRate = CalcLayerFadeRate(playerController.GetLayerID(), goal.layerID);

	//働く範囲（1×3）の大きさで、置いたスロットのZの位置に描く（見た目を占有範囲いっぱいにすると「端に触れればゴール」と誤解されるため）
	const MarkerGridRect workArea = CalcWorkAreaRect(StageMarkerType::Goal, goal);
	GridSystem gridSystem;
	const Vector2 cornerA = gridSystem.GridToWorld(workArea.x0, workArea.y0);
	const Vector2 cornerB = gridSystem.GridToWorld(workArea.x1, workArea.y1);
	const Vector3 pos = MakeFloat3((cornerA.x + cornerB.x) * 0.5f, (cornerA.y + cornerB.y) * 0.5f,
		SlotToWorldZ(goal.layerID, goal.depthID) + DRAW_OFFSET_Z_TERRAIN);
	//★Zに0を渡すと立方体が潰れる★ので、奥行きは1マス分を入れる（ギミックと同じ）
	const Vector3 size = MakeFloat3(static_cast<float>(workArea.x1 - workArea.x0 + 1) * GRID_CELL_SIZE,
		static_cast<float>(workArea.y1 - workArea.y0 + 1) * GRID_CELL_SIZE, GRID_CELL_SIZE);

	//「輪郭だけ」スロット：ギミックと同じ12辺ライン
	if (drawStyle == Style_OutlineOnly) {
		Renderer::SetCullMode(CullMode_Back);
		Obj_CubeWireframe.SetColor(MakeFloat4(LAYER_WIREFRAME_COLOR_R, LAYER_WIREFRAME_COLOR_G, LAYER_WIREFRAME_COLOR_B, 1.0f));
		Obj_CubeWireframe.SetSize(size);
		Obj_CubeWireframe.SetPos(pos);
		Obj_CubeWireframe.Draw();
		return;
	}

	//明るさ：普段は1。スロット違いの手がかり（点滅）の間は、時間で明るさを周期的に変える（仮の見た目）
	constexpr int GOAL_HINT_PERIOD_FRAMES = 30; //点滅の周期（F。例の値）
	float brightness = 1.0f;
	if (m_isGoalHintActive) {
		const float phase = static_cast<float>(m_goalHintFrameCounter % GOAL_HINT_PERIOD_FRAMES) / static_cast<float>(GOAL_HINT_PERIOD_FRAMES);
		brightness = 0.35f + 0.65f * (0.5f + 0.5f * std::sin(phase * 2.0f * 3.14159265f)); //0.35〜1.0の間を行き来する
	}

	//半透明の立方体（仮の色：金色。不透明度0.5×フェード率）
	constexpr float GOAL_ALPHA = 0.5f;
	Renderer::SetCullMode(CullMode_Back);
	Obj_GimmickCube.SetColor(MakeFloat4(1.0f * brightness, 0.85f * brightness, 0.2f * brightness, GOAL_ALPHA * fadeRate));
	Obj_GimmickCube.SetPos(pos);
	Obj_GimmickCube.SetSize(size);
	Obj_GimmickCube.Draw();
}
