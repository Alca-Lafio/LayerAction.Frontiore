#pragma once
#include "Vector.h"   // Vector2, Vector3（パスはプロジェクト構成に合わせて調整）
#include "main.h"     // HWND等のWindows系（※SCREEN_WIDTH/HEIGHTはconstantFile.h側にある）
#include "constantFile.h" // SCREEN_WIDTH, SCREEN_HEIGHT, GRID_CELL_SIZE, EDGE_SCROLL_*
#include "cls_Input.h" // cls_Input（Update()の引数に使う）
#include "../mainHeader/BlockData.h" //LayerID、SlotToWorldZ()を使うために必要
#include <DirectXMath.h> //【第16週-M2】XMMATRIX（描画用のカメラ行列を戻り値で返すため）

// カメラ移動速度（px/秒）
constexpr float CAMERA_MOVE_SPEED = 400.0f;

//【第16週-M2】シーン側（sceneMainGame::ApplyCameraTuning()）からカメラへ渡す調整値
//★補正は渡す側が済ませている前提★（負・nan は0、角度は上限まで。カメラの中では補正しない）
//カメラは RootGameData::actionTuning を直接読まない（シーンの外の値に依存させないため）
//既定は全て0／false（＝角度0・即座追従・板の見せ方A＝今までと同じ）
struct CameraTuningValues
{
	float defaultPitchDegree = 0.0f;     //通常時の見下ろし角度（度）
	float pitchHalfLifeFrames = 0.0f;    //角度の半減期（F）
	float followHalfLifeFramesX = 0.0f;  //横の追従の半減期（F）
	float followHalfLifeFramesY = 0.0f;  //縦の追従の半減期（F）
	float followMaxLagPixelsX = 0.0f;    //横の最大の遅れ（ピクセル。マスから直した値）
	float followMaxLagPixelsY = 0.0f;    //縦の最大の遅れ（ピクセル。マスから直した値）
	bool useBillboardForStanding = false; //板の見せ方B（true）／A（false）
	float shakeScale = 0.0f;              //【第16週-M3】画面の揺れの倍率（補正済み。0で揺れない）
	float shakeMaxPixels = 0.0f;          //【第16週-M3】画面の揺れの上限（ピクセル。マスから直した値。長さで切る）
};

class cls_Camera
{
public:
	void Init();                        // 初期化
	void Uninit();                      // 終了（現状は空）
	void Update(float dt, cls_Input& input); // 毎フレーム更新（入力処理・クランプ）
	void Reset();                       // カメラ位置を原点にリセット（シーン退出時に呼ぶ）

	// ステージサイズをブロック数で設定（クランプ計算に使う）
	// sceneEditor側からEditorSize_WIDTH/HEIGHTを渡す
	void SetStageSize(int widthInBlocks, int heightInBlocks);

	//【第13週-M3】透視投影用の、クランプ範囲の余裕（ピクセル）
	//
	//★ClampPos() は正射影の前提で書かれている★
	//「画面には SCREEN_HEIGHT 分のワールドが映る」という計算になっているが、
	//これが成立するのはアクティブレイヤーだけ。
	//
	//手前のレイヤー・depthはカメラに近いぶん拡大されて映るため、
	//画面に収まるワールド範囲が狭くなる。
	//その結果、同じワールド座標にあるブロックでも
	//　アクティブ：画面の下端ぎりぎりに映る
	//　手前　　　：★画面の外へ押し出される★
	//という差が生まれる。
	//
	//ステージ端でカメラがクランプされると、押し出された手前のレイヤーを
	//画面内へ戻す手段が無くなる。
	//そのぶんカメラが余分に動けるよう、クランプ範囲を広げる
	void SetClampMargin(float marginX, float marginY) {
		m_clampMarginX = marginX;
		m_clampMarginY = marginY;
	}

	// カメラが映しているグリッド番号の範囲を返す（描画カリング用）
	// margin : 画面端での描画漏れを防ぐ余裕マス数
	void GetViewableGridRange(int& xMin, int& xMax, int& yMin, int& yMax, int margin = 2) const;
	//下のはObjPos版
	void GetViewableGridRange(objPos& cameraPos, int margin = 2) const;

	//【第13週-M2 Step10】指定したレイヤー用の描画カリング範囲を返す
	//★透視投影では、奥にあるものほど広い範囲が画面に映る★
	//従来の GetViewableGridRange() は「画面1ピクセル＝ワールド1単位」という
	//正射影の前提で計算しているため、アクティブレイヤーでは正しいが、
	//奥のレイヤーでは範囲が足りず、画面端でブロックが湧いたり消えたりする。
	//【第16週-M2】距離比からマージンを出す方法をやめ、画面の4隅から出る視線と
	//そのレイヤーの一番奥のスロットの面（＋0.5マス）との交点で求めるようにした（見下ろし角度も入る）。
	//一番奥の面で求めれば、それより手前のスロットに映る範囲は全てその中に収まる。
	//★マージンは必要量より明確に大きく取ること★
	//「足りているか」は画面端を注視して目視確認するしかなく、見落としやすい。
	//パフォーマンスは完全埋没判定（M3）とレイヤー単位のスキップで吸収できるため、
	//カリングを攻める意味がない
	void GetViewableGridRangeForLayer(LayerID layerID,
		int& xMin, int& xMax, int& yMin, int& yMax) const;

	//カメラの基準位置の取得
	//【第16週-M2】XY＝注視点のXY、Z＝見下ろし角度0のときの目のZ（注視点のZ − CAMERA_LAYER_DISTANCE）
	//★目の位置そのものではない★（角度が付くと、目は注視点を中心に上へ回り込む。目の位置は CalcViewMatrix() の中で求める）
	Vector3 GetPos() const { return m_pos; }

	//【第16週-M2】計算の芯：渡された基準位置と見下ろし角度（度）から、ビュー行列を作って返す（カメラは動かさない）
	//描画（BuildRenderViewMatrix()）と、必殺技の画面判定（予測した位置で作る）の両方がこれを使う
	//★角度0のとき、今までの XMMatrixTranslation(-x, -y, -z) と完全に一致する★
	//C++の補足：XMMATRIX はメンバに持たない（16の倍数の番地に置く必要があり、static の中だと保証されないため）。その場で計算して返す
	DirectX::XMMATRIX CalcViewMatrix(Vector3 basePos, float pitchDegree) const;

	//【第16週-M2】描画用の入口：描画3か所（cls_Object・cls_TerrainCube・cls_CubeWireframe）がカメラ行列を作る時に呼ぶ
	//isPerspective : 透視投影で描いているか（呼ぶ側が Renderer::GetProjectionMode() から求めて渡す。カメラは Renderer を読まない）
	//透視投影なら CalcViewMatrix(今の基準位置, 今の角度)、正射影なら今まで通りXYだけずらす行列を返す
	//M3の画面シェイクは、将来ここの中だけで足す（CalcViewMatrix() には入れない）
	DirectX::XMMATRIX BuildRenderViewMatrix(bool isPerspective) const;

	//【第16週-M2】調整値を受け取る（sceneMainGame が毎フレーム1回、補正済みの値を渡す）。覚えるだけ
	void ApplyTuning(const CameraTuningValues& values) { m_tuning = values; }

	//【第16週-M2】平行（角度0）を求められているかを覚える（StageData が FixedUpdate() の最後で毎ステップ渡す）
	//全体ストップ中は渡ってこないので、最後に受け取った値を覚えたまま、角度を寄せ続ける
	void SetFlatRequested(bool isFlat) { m_isFlatRequested = isFlat; }

	//【第16週-M3】画面の揺れの合計（ピクセル。カメラが動く向き：右・上が正）を受け取る（sceneMainGame::Draw() が描画の直前に毎フレーム渡す）
	//計算の順番：有限の数でなければ0 → 長さが上限を超えたら向きを保って上限に → 倍率を掛ける（仕様書5.3）
	void SetShakeOffset(Vector2 rawPixels);

	//【第16週-M3】上限・倍率を掛けた後の揺れのずれ（ピクセル）を返す（確認・ログ用）
	Vector2 GetShakeOffset(void) const { return m_shakeOffsetPixels; }

	//【第16週-M2】見下ろし角度の目標（度）：平行を求められていれば0、そうでなければ通常時の角度
	//★目標は数値で覚えず、毎回これで求める★（平行の要求と、毎フレーム渡ってくる調整値から、その都度決まる）
	float GetTargetPitchDegree(void) const { return m_isFlatRequested ? 0.0f : m_tuning.defaultPitchDegree; }

	//【第16週-M2】見下ろし角度を目標へ1回寄せる（演出の時計＝sceneMainGame::FrameUpdate() から、描画1フレームに1回）
	//寄せる割合は角度の半減期から求める。残りが CAMERA_SNAP_EPSILON_DEGREE 未満なら目標ちょうどに揃える
	void AdvancePitch(void);

	//【第16週-M2】見下ろし角度を目標ちょうどにする（一時停止中・詳細ガイド表示中、プレイヤーへ即座に合わせる時）
	void SnapPitchToTarget(void) { m_pitchDegree = GetTargetPitchDegree(); }

	//【第16週-M2】今の見下ろし角度（度）
	float GetPitchDegree(void) const { return m_pitchDegree; }

	//【第16週-M2】2D板をカメラへ起こす角度（度）。cls_Object::DrawWithTexture() が、Bを希望する板に使う
	//板の見せ方B（useBillboardForStanding が true）なら今の見下ろし角度、A なら0（＝回転を入れないのと同じ）
	float GetBillboardPitchDegree(void) const { return m_tuning.useBillboardForStanding ? m_pitchDegree : 0.0f; }

	//【第16週-M2】指定したレイヤーで、今のカメラに映るワールド座標の範囲を返す（隕石の発生高さ・消滅ラインの算出用）
	//画面の4隅から出る視線と、そのレイヤーの中央スロットの面との交点で求める（見下ろし角度も入る）
	//戻り値の形・margin の意味は GetViewableWorldRange() と同じ（ピクセル単位、ステージ範囲でクランプ済み）
	//★投影モード（Renderer）には頼らない★。旧 GetViewableWorldRange() は残してある（中身も変えていない）
	void GetViewableWorldRangeForLayer(LayerID layerID,
		float& worldLeftX, float& worldRightX,
		float& worldTopY, float& worldBottomY,
		int margin = 2) const;

	void SetScroll(bool set) { m_Scroll = set; }
	void SetDragScroll(bool set) { m_DragScroll = set; }

	//エッジスクロールの有効・無効を切り替える
	//（sceneEditor側で、範囲ドラッグの開始時にtrue／終了時にfalseを渡す）
	//SetScroll()・SetDragScroll()と同じ、「シーン側はフラグを渡すだけ」の設計パターン
	void SetEdgeScroll(bool set) { m_EdgeScroll = set; }

	//【第13週-M2】カメラのZ座標を設定する
	//プレイヤーが所属するレイヤーに応じて、カメラを奥行き方向へ移動させるために使う。
	//★m_pos.z だけでなく m_targetPos.z も設定すること★
	//ClampPos() の末尾で「m_pos = m_targetPos」が実行されるため、
	//m_pos.z だけを書き換えても、次に SnapTo() が呼ばれた時点で
	//m_targetPos.z の値（＝古い値）で上書きされて消えてしまう。
	//SnapTo() は毎フレーム呼ばれるので、1フレームで消える。
	void SetLayerZ(float z) {
		m_targetPos.z = z;
		m_pos.z = z;
	}

	//現在のカメラZを取得する
	float GetLayerZ(void) const { return m_pos.z; }

	//プレイヤー座標へ即座に追従させる関数（インゲーム用）
	//【第16週-M2】復活・やり直し・インゲーム開始で使う（StageData::SnapCameraToPlayer() から呼ぶ）。毎フレームの追従は FollowTo()
	void SnapTo(const Vector3& targetPos);

	//【第16週-M2】XYを目標へ1回寄せる（遅れて付いてくる追従。Zには触らない）
	//targetPos：目標（ピクセル。ステージ範囲のクランプはこの中で行う）
	//寄せる割合は m_tuning の半減期（横・縦）から求め、離れすぎたら最大の遅れまで引き寄せる（図16-21）
	//sceneMainGame::FixedUpdate() が、ステージが進んで全体ストップで止まらなかった時だけ呼ぶ
	//★中で ClampPos() を呼ばない★（ClampPos() は最後に m_pos = m_targetPos をするので、即座追従に戻ってしまう）
	void FollowTo(const Vector3& targetPos);

	//【第16週-M2】FollowTo() が今呼ばれたら、XYがどこになるかを計算して返すだけ（カメラは動かさない。Zは今の m_pos.z）
	//必殺技の画面判定で「このステップの最後にカメラが来る位置」を予測するのに使う
	Vector3 CalcFollowedPos(const Vector3& targetPos) const;

	//【AL-6 13A2】target（ピクセル）のXYを、ステージ範囲（＋クランプの余裕）に収めた位置を「計算して返すだけ」（カメラは動かさない）
	//Zは target のまま。ステージサイズが未設定なら target をそのまま返す
	//SnapTo()・Update() の ClampPos() もこれを使う。必殺技の画面判定で「今フレームのカメラXY」を求めるのに使う
	//C++の補足：末尾の const は「このオブジェクトの中身を書き換えない」約束（中で m_targetPos = ... と書くとコンパイルエラー）
	Vector3 CalcClampedPos(Vector3 target) const;

	//カメラが映しているワールド座標の範囲を返す（隕石の発生高さ・消滅ラインの算出用）
	//戻り値はピクセル単位（GridToWorldと同じ中央原点方式）。抽象単位で使う場合は呼び出し側でGRID_CELL_SIZEで割ること
	//worldTopY・worldBottomYは「画面上の位置」を表す名前にしている（Min/Maxだと符号の向きが混乱するため）
	void GetViewableWorldRange(float& worldLeftX, float& worldRightX,
		float& worldTopY, float& worldBottomY,
		int margin = 2) const;


private:
	//スクロール可能フラグ
	bool m_Scroll = false;
	bool m_DragScroll = false; //中ドラッグをしてもいいときとダメな時があるから

	//エッジスクロール有効フラグ（範囲ドラッグ中だけtrueになる）
	bool m_EdgeScroll = false;

	Vector3 m_pos = {}; // カメラ現在位置（Z軸は将来のレイヤー演出用・現状未使用）
	Vector3 m_targetPos = {}; // 追従目標地点（WASDで動かす）

	int   m_stageWidthInBlocks = 0; // ステージ横幅（ブロック数）クランプ計算用
	int   m_stageHeightInBlocks = 0; // ステージ縦幅（ブロック数）クランプ計算用

	bool  m_bMiddleDragging = false; // 中クリックドラッグ中フラグ

	//【第13週-M3】クランプ範囲の余裕（ピクセル）
	//正射影のシーン（エディタ等）では 0 のまま使う
	float m_clampMarginX = 0.0f;
	float m_clampMarginY = 0.0f;

	//【第16週-M2】今の見下ろし角度（度。X軸まわり、正で下を向く。0で今までと同じ真正面）
	//AdvancePitch()・SnapPitchToTarget() で目標（GetTargetPitchDegree()）へ寄せる
	float m_pitchDegree = 0.0f;

	//【第16週-M2】平行（角度0）を求められているか（必殺技の演出中など。StageData が SetFlatRequested() で渡す）
	bool m_isFlatRequested = false;

	//【第16週-M2】シーン側から渡された調整値（補正済み・最大の遅れはピクセル単位）
	//Step2の時点では受け取るだけで、まだどこでも使わない（追従はStep3、角度はStep4、板はStep6で使う）
	CameraTuningValues m_tuning;

	//【第16週-M3】上限・倍率を掛けた後の画面の揺れのずれ（ピクセル。カメラが動く向き）。BuildRenderViewMatrix() の透視投影の分岐だけが使う
	Vector2 m_shakeOffsetPixels = { 0.0f, 0.0f };

	void ClampPos(); // posとtargetPosをステージ範囲内に収める

	//【第16週-M2】XYを1回寄せた結果（FollowTo() と CalcFollowedPos() で共通の計算の戻り値）
	struct FollowStepResult
	{
		Vector3 followedPos;   //寄せた後の位置（XYだけ寄せる。Zは今の m_pos.z）
		Vector3 clampedTarget; //ステージ範囲でクランプした後の目標
	};

	//【第16週-M2】XYを1回寄せた結果を計算する（メンバは書き換えない）。計算の順番は図16-21で固定
	//① 寄せる → ② 最大の遅れまで引き寄せる → ③ 十分近ければ目標ちょうどに揃える
	FollowStepResult CalcFollowStep(const Vector3& targetPos) const;

	//【第16週-M2】半減期（フレーム）を、1フレームで寄せる割合に直す。0以下なら1（即座）
	//割合 ＝ 1 − 0.5^(1 ÷ 半減期)　（半減期のフレーム数だけ寄せると、残りがちょうど半分になる）
	static float HalfLifeToRate(float halfLifeFrames);

	//【第16週-M2】基準位置と見下ろし角度から、目の位置を求める（CalcViewMatrix() と映る範囲の計算で共通）
	//目の位置 ＝ 注視点 ＋ (0, D×sinθ, −D×cosθ) を、基準位置からのずれとして計算する（角度0で basePos ちょうどになる）
	static Vector3 CalcEyePos(const Vector3& basePos, float pitchDegree);

	//【第16週-M2】画面の4隅から出る視線と、Zが planeZ の面との交点を求め、その外接する範囲（ピクセル）を返す
	//目の位置・角度は今のカメラ（m_pos・m_pitchDegree）。面と交わらない視線が1本でもあれば false（範囲は書き換えない）
	bool CalcVisibleWorldRectOnPlane(float planeZ,
		float& worldLeftX, float& worldRightX,
		float& worldTopY, float& worldBottomY) const;

	//【第16週-M2】ワールド座標の範囲（ピクセル）を margin マス広げて、グリッド番号に直し、ステージ範囲でクランプする
	//GetViewableGridRangeForLayer() と GetViewableWorldRangeForLayer() で共通
	void WorldRectToGridRange(float worldLeftX, float worldRightX, float worldTopY, float worldBottomY, int margin,
		int& xMin, int& xMax, int& yMin, int& yMax) const;

	//エッジスクロールの本体（Update()から毎フレーム呼ばれる）
	//privateにしているのは、外部から直接呼ばれると更新タイミングがずれて速度が不安定になるため
	void UpdateEdgeScroll(float dt, cls_Input& input);
};
