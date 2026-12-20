#pragma once

//【AL-1 Act0】全体共通のアクション調整値をまとめた構造体
//キャラ・敵の種類に依存しない「ゲーム全体で1つだけの値」をここへ集める
//実体は RootGameData::actionTuning（playableData と同じ置き場所）
//※float・int・boolしか使わないため、何もインクルードしない（Windows.hを巻き込まないため）
//※既定値はメンバ初期化子に書く（移す前の定数の値そのまま＝挙動は変わらない）
struct ActionTuning
{
	//===== 被弾 =====
	//被弾後の無敵時間（秒）。被弾した瞬間に PlayerActor の残り時間へコピーする
	//移す元：PlayerActor::INVINCIBLE_DURATION_SECONDS
	float invincibleDurationSeconds = 1.0f;

	//===== 撃破 =====
	//撃破吹っ飛びの初速（マス/秒）。撃破した瞬間に EnemyActor へコピーする
	//移す元：EnemyActor::KNOCKBACK_INITIAL_SPEED
	//【AL-2 敵基盤1】単位をマス/フレーム→マス/秒へ揃えた（0.75マス/F × 60 ＝ 45マス/秒。dtは1/60秒固定なので見た目は同じ）
	float defeatFlyInitialSpeed = 45.0f;

	//撃破吹っ飛びの減衰率（倍/フレーム）。毎フレーム読む
	//移す元：EnemyActor::KNOCKBACK_DECAY_RATE
	float defeatFlyDecayRate = 0.9f;

	//撃破時に1フレームごとに減らす不透明度（不透明度/フレーム）。毎フレーム読む
	//移す元：EnemyActor::ALPHA_DECAY_PER_FRAME
	float defeatFadePerFrame = 0.02f;

	//被弾時に光る長さ（フレーム）。被弾した瞬間に EnemyActor へコピーする
	//移す元：EnemyActor::HIT_FLASH_DURATION_FRAMES
	int hitFlashDurationFrames = 10;

	//===== 【AL-2 敵基盤1】敵の物理・ノックバック =====
	//敵共通の重力（マス/秒²）。毎フレーム読む
	float enemyGravity = 40.0f;

	//敵の1フレームの移動量の上限（マス/F）。横・縦それぞれ、この大きさを超えたら切る
	//半マス未満にしておくことで、薄い床・壁をすり抜けないようにする
	float enemyMaxMovePerFrame = 0.45f;

	//既定のノックバックの速さ（横、マス/秒）。攻撃が上書きしない時に使う。被弾した瞬間にコピーする
	float knockbackSpeedX = 4.0f;

	//既定のノックバックの速さ（縦、マス/秒）。★上向き（正の値）必須★
	//（地上で殴られた瞬間に「着地」と判定されないよう、上向きの速さで浮かせる）
	float knockbackSpeedY = 6.0f;

	//復帰中の長さ（フレーム）。着地してから通常行動へ戻るまで
	int knockbackRecoveryFrames = 20;

	//===== 【AL-2 敵基盤2】敵の移動 =====
	//追跡型が止まる距離（マス）。プレイヤーとのX座標の差がこれ以下なら歩かない
	//（これが無いと、行き過ぎ→戻る→行き過ぎ…を毎フレーム繰り返して左右に震える）
	float chaseStopDistance = 0.2f;

	//===== 【AL-3】ヒットストップ =====
	//全体ストップの安全上限（F）。これを超える要求は切ってログを出す（要求した瞬間に読む）
	int globalHitStopMaxFrames = 600;

	//===== 【AL-3 10A3】吹っ飛び移動（隣のレイヤーへ飛ぶ） =====
	//吹っ飛び移動の長さ（F）。飛ばし始めた瞬間に読む
	int launchDurationFrames = 28;

	//吹っ飛び移動の弧の高さ（マス）。進み具合の真ん中で、この高さだけ上に持ち上がる。飛ばし始めた瞬間に読む
	float launchArcHeight = 1.5f;

	//吹っ飛び移動で、横にずらす量（マス）。攻撃側から見て奥（敵がいる側）へずらす。行き先を決める瞬間に読む
	float launchOffsetX = 1.0f;

	//===== 【AL-4 10A2】壁ドン =====
	//※全て「行き先を決めた瞬間（当たった瞬間）」に読み、段取りにコピーする（Act17で変えると、次の壁ドンから効く）
	//壁到達の長さ（F）。段階1（壁へ向かう）の長さ
	int wallArrivalFrames = 10;

	//簡易な壁の追加の重み（回）。反射壁は、これ×powerModifier を小数点以下切り上げ
	int simpleWallExtraWeight = 1;

	//簡易な壁に着いた時の全体ストップの長さ（F）
	int simpleWallHitStopFrames = 12;

	//反射壁に着いた時の全体ストップの長さ（F）
	int reflectWallHitStopFrames = 18;

	//簡易な壁の跳ね返り（段階2）の弧の高さ（マス）
	float simpleWallBounceArcHeight = 0.5f;

	//反射壁の跳ね返りの基準距離（マス）。実際の距離は、これ×powerModifier
	float reflectBaseDistance = 3.0f;

	//簡易な壁の演出ID（0＝なし。【第16週-M3】既定は 6：印＋縦の揺れ）
	int simpleWallEffectID = 6;

	//反射壁の演出ID（0＝なし。【第16週-M3】既定は 7：印＋全方向の揺れ）
	int reflectWallEffectID = 7;

	//===== 【AL-4】巻き込み（飛んでいる敵が、通り道の敵に当たった時） =====
	//※全て巻き込んだ瞬間に読む（Act17で変えると、その場で効く）
	//巻き込みの重み（回）
	int involveHitWeight = 1;

	//巻き込まれた敵のノックバックの速さ（横、マス/秒）。向きは「飛んでいる敵から見て、巻き込まれた敵がいる側」
	float involveKnockbackSpeedX = 5.0f;

	//巻き込まれた敵のノックバックの速さ（縦、マス/秒）。上向きが正
	float involveKnockbackSpeedY = 5.0f;

	//巻き込みで撃破した時の撃破吹っ飛びの速さ（マス/秒）
	float involveDefeatFlySpeed = 45.0f;

	//巻き込まれた敵だけが止まる局所ストップの長さ（F）。飛んでいる敵は止まらない
	int involveHitStopFrames = 6;

	//巻き込みの演出ID（0＝なし。既定は仮の印・小）。巻き込まれた敵の被弾矩形の中心で再生する
	int involveEffectID = 1;

	//===== 【AL-5 11A2】プレイヤーを置けるか（スライドの着き先・チェイスの再出現位置で共通） =====
	//※置けるかを調べる瞬間に読む（Act17で変えると、次の判定から効く）
	//埋まりの縮める量（マス）。体の箱を上下左右ともこれだけ縮めて、地形と重ならなければ「埋まらない」
	float placeOverlapTolerance = 0.0625f; //4ピクセル

	//嵌りの広げる量（マス）。体の両側にこの幅の細い箱を作り、軸ごとに両側とも地形に重なれば「嵌る」
	//★縮める量より大きくすること★（縮める量 ≧ 広げる量ならログを出す）
	float placeClearanceMargin = 0.125f; //8ピクセル

	//===== 【AL-5 11A2】スライド =====
	//スライドの移動フレーム数（既定。F）。キャラごとの上書きが無い時に使う。スライドを始める瞬間に読む
	int defaultSlideTravelFrames = 16;

	//スライドのクールダウン（既定。秒）。キャラごとの上書きが無い時に使う。実際に出発した瞬間に読む
	float defaultSlideCooldownSeconds = 1.5f;

	//depth移動の取り消し（F）。上下でdepth移動した直後、このフレーム数以内にスライドボタンを押すと、そのdepth移動を取り消した位置から出発する
	//※2026/10/08 ルール2の変更で「上下を待つ長さ」の意味は無くなった（押している間の上下が方向になる）。キー名は保存済みのCSVのためそのまま
	int slideDirectionWindowFrames = 5;

	//「行けない」の仮の印の演出ID（0＝なし。既定は仮の印・汎用）。不発の瞬間にプレイヤーの位置で再生する
	int slideFailEffectID = 3;

	//===== 【AL-5 11A1】チェイス =====
	//チェイスの移動フレーム数（既定。F）。キャラごとの上書きが無い時に使う。チェイスを始める瞬間に読む
	//既定は吹っ飛び移動と同じ28F（★キーは launchDurationFrames とは別★。片方を変えてももう片方は変わらない）
	int defaultChaseTravelFrames = 28;

	//到着地点で待つ上限（F）。張り直した吹っ飛び移動が終わった敵が、チェイスの一撃を待つ長さ。これ以上待ったら復帰中へ
	int chaseArrivalWaitMaxFrames = 12;

	//再出現の位置（マス）：分類ごとの（横距離・高さ）。横距離には「来た側」の向き（左から来たら−1、右なら+1）を掛け、
	//敵の到着地点に足す。左右型・特殊型は通常位置型と同じ値を使う（差は演出だけ）。チェイスを始める瞬間に読む
	float chaseAppearOffsetX_Normal = 1.0f;        //通常位置型：来た側の、敵の横
	float chaseAppearOffsetY_Normal = 0.0f;
	float chaseAppearOffsetX_Behind = -1.0f;       //背後型：来た側の反対
	float chaseAppearOffsetY_Behind = 0.0f;
	float chaseAppearOffsetX_Above = 0.0f;         //真上型
	float chaseAppearOffsetY_Above = 2.0f;
	float chaseAppearOffsetX_OverheadNear = 0.8f;  //頭上寄り型
	float chaseAppearOffsetY_OverheadNear = 1.2f;

	//===== 【AL-6 13A1】必殺技のゲージ =====
	//※全て使う瞬間に読む（Act17で変えると、その場で効く）
	//ゲージの最大値。0以下なら1として扱う（ログ1回）
	float ougiGaugeMax = 100.0f;

	//出どころごとの倍率（1ヒットごとに「その攻撃の重み × 倍率」だけ溜まる）。負なら0として扱う（ログ）
	//必殺技自身のヒットは溜まらない（倍率を持たない）
	float ougiRateNormalAttack = 1.0f; //通常攻撃
	float ougiRateSmash = 1.0f;        //スマッシュ
	float ougiRateChase = 1.0f;        //チェイス
	float ougiRateInvolve = 1.0f;      //巻き込み
	float ougiRateWallSlam = 1.0f;     //壁ドン

	//時間で溜まるか（既定オフ）と、1秒あたりの量（負なら0として扱う）。全体ストップ中は止まる
	bool ougiGaugeTimeFillEnabled = false;
	float ougiGaugeTimeFillPerSecond = 0.0f;

	//===== 【AL-6 13A2】必殺技の発動 =====
	//※キャラの OugiData で上書きしない時に使う共通値は、押した瞬間に読んでコピーする（Act17で変えると、次に撃った分から効く）
	//画面の端の余裕（画面の割合。0＝画面ちょうど）。負なら0として扱う
	float ougiScreenMargin = 0.0f;

	//必殺技の重み（既定。回）。普通の雑魚（必要カウント1）を1回で倒せる程度。負なら0
	int defaultOugiHitWeight = 1;

	//必殺技のノックバック（既定。マス/秒）。生き残った敵だけ。縦は上向きが正
	float ougiKnockbackSpeedX = 6.0f;
	float ougiKnockbackSpeedY = 8.0f;

	//必殺技の撃破吹っ飛び（既定。マス/秒）
	float ougiDefeatFlySpeed = 60.0f;

	//必殺技の全体ストップ（既定。F）。負なら0。上限は globalHitStopMaxFrames（HitStopController が切る）
	int defaultOugiStopFrames = 60;

	//必殺技の余韻（既定。F）。ストップ明けから数える。負なら0
	int defaultOugiRecoveryFrames = 0;

	//1枚絵の表示（F。演出の時計で数える）。負なら0
	int ougiImageDisplayFrames = 40;

	//敵の弾が消える印・回復の印の演出ID（0＝なし。既定は仮の印・汎用）
	int ougiBulletClearEffectID = 3;
	int ougiHealEffectID = 3;

	//ゲージが光る長さ（F。演出の時計で数える。満タンでない時に必殺技ボタンを押した時）
	int ougiGaugeFlashFrames = 12;

	//===== 【第15週-M0】ゴール・テストプレイ =====
	//※判定・待ち時間の計算の瞬間に読む（Act17で変えると、その場で効く）
	//ゴールに「同じスロットにいる」とみなす基準（0：スロット完全一致　1：レイヤー一致）
	//中身は列挙型 GoalSlotMatchMode として ToGoalSlotMatchMode() で読む（範囲外は完全一致）
	//★列挙型を直接登録しない★（登録の仕組みに選択肢の型が無いため。設計判断ログ 2026/10/14）
	int goalSlotMatchMode = 0;

	//テストプレイでクリアしてから、エディタへ戻るまでの待ち時間（秒。仮の値）。「クリアしたらエディタへ戻る」がオンの時だけ使う
	float testPlayClearReturnDelay = 1.0f;

	//===== 【第16週-M2】カメラ =====
	//※毎フレーム sceneMainGame::ApplyCameraTuning() が読んでカメラへ渡す（Act17で変えると、その場で効く。一時停止中も）
	//★負・範囲外・nan は補正して使う★（補正するのは ApplyCameraTuning()。ここの値そのものは書き換えない）
	//通常時の見下ろし角度（度。0＝今までと同じ真正面。上限 CAMERA_PITCH_MAX_DEGREE）
	float cameraDefaultPitchDegree = 10.0f;

	//角度を目標へ寄せる半減期（F。残りが半分になるまでのフレーム数。0＝即座）
	float cameraPitchHalfLifeFrames = 4.0f;

	//XYの追従の半減期（F。横・縦それぞれ。0＝即座＝今までと同じ）
	float cameraFollowHalfLifeFramesX = 3.0f;
	float cameraFollowHalfLifeFramesY = 6.0f;

	//XYの追従で、カメラが目標から離れてよい距離の上限（マス。横・縦それぞれ。0＝即座）
	float cameraFollowMaxLagCellsX = 3.0f;
	float cameraFollowMaxLagCellsY = 3.0f;

	//2D板の見せ方（false：A＝垂直に立てたまま　true：B＝足元を軸にカメラへ起こす）。プレイヤーの立ち絵とコマだけに効く
	bool useBillboardForStanding = false;

	//【第16週-M3】画面の揺れの倍率（0で揺れが完全に無い。上限 CAMERA_SHAKE_SCALE_LIMIT）
	//将来オプション画面に「画面の揺れ：強・弱・なし」を出す時は、この値を使う（酔いやすい人への配慮）
	float cameraShakeScale = 1.0f;

	//【第16週-M3】重なった揺れの合計の上限（マス。長さで切る。上限 CAMERA_SHAKE_MAX_CELLS_LIMIT）
	float cameraShakeMaxCells = 0.5f;

	//===== 【第16週-M2】depth移動 =====
	//W/Sでdepthを移る時、見た目だけを滑らかに移す長さ（F。0＝今までと同じ瞬間移動）
	//★負は0に補正して使う★（補正するのは StepDepthWithVisual()。押した瞬間に読む）
	int depthVisualFrames = 6;

	//===== 【第17週-追加】シースルー =====
	//※毎フレーム StageData::PrepareSeeThroughForFrame() が読んで Renderer へ渡す（Act17で変えると、その場で効く）
	//★負・nan は補正して使う★（補正するのは PrepareSeeThroughForFrame()。ここの値そのものは書き換えない）
	//Debug の見比べ用。切ると今まで通りの線だけ表示。★Release では読まない（常にシースルー）★
	bool seeThroughEnabled = true;

	//穴の半径（画面のピクセル。0＝穴なし）
	float seeThroughRadiusPixels = 96.0f;

	//縁のディザの帯の幅（ピクセル。0＝縁はくっきり。半径より大きければ半径に補正）
	float seeThroughEdgeWidthPixels = 16.0f;

	//穴の中心の上下のずれ（ピクセル。＋＝上）
	float seeThroughCenterOffsetY = 0.0f;
};

//【AL-2 敵基盤1】上書きの組（boolと値）から、使う値を決める関数
//上書きするなら上書き値、しないなら共通値を返すだけ
//★初期化時に共通値をコピーしない★（共通値を後から変えても、上書きしていない所にだけ効くようにするため）
//C++の補足：template <typename T> は「関数テンプレート」。floatでもintでもVector2でも、同じ1つの関数で使える
//（使う所で型が決まって作られるので、中身までヘッダーに書く）
template <typename T>
T ResolveTuning(bool isOverride, T overrideValue, T commonValue) {
	//条件演算子（? :）：isOverrideがtrueなら左、falseなら右を返す
	return isOverride ? overrideValue : commonValue;
}
