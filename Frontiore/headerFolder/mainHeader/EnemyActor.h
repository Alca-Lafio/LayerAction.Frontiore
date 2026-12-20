
#pragma once
#include "../System/Vector.h"    //Vector3を使うために必要
#include "../System/Collision.h" //LayerID・DepthID・TerrainAABBを使うために必要
#include <cstdint>                //uint32_tを使うために必要
#include <vector>                 //【AL-2 敵基盤1】std::vector（地形一覧・被弾判定の矩形の一覧）を使うために必要
#include <array>                  //【AL-2 敵基盤1】std::array（攻撃の4点四角形）を使うために必要
#include <optional>               //【AL-3 10A1】std::optional（吹っ飛ばしの要求が「あるか無いか」）を使うために必要
#include "EnemyTypeDefinition.h"  //【AL-1 Act0】EnemyTypeIDをメンバに使うために必要（中身が素の列挙型・構造体だけなので、Windows.hを巻き込まない）
#include "HitInfo.h"              //【AL-2 敵基盤1】HitInfo・AttackSourceを使うために必要（同上）
#include "LaunchData.h"           //【AL-3 10A3】LaunchRequest（吹っ飛ばしの要求）を使うために必要（同上）
#include "LayerTransition.h"      //【AL-3 10A3】吹っ飛び移動の共通部品・SlotPointを持つために必要

//ProjectileManagerを前方宣言する
//（ProjectileManager.h側がEnemyActor.hをincludeしているため、
//　こちらから直接includeすると循環参照になってしまう。
//　参照渡しで受け取るだけなら前方宣言で十分なので、実体の定義はEnemyActor.cpp側でincludeする）
class ProjectileManager;

//【AL-2 敵基盤1】敵の状態
//敵は今の状態を「必ず1つだけ」持つ（boolを複数持つと「ノックバック中かつ撃破」のような、ありえない組み合わせが作れてしまうため）
//※Act17には登録しない（列挙型は登録しない共通ルール）。番号も保存しないので明示しない
enum class EnemyState : uint8_t
{
	Normal,     //通常行動：被弾可・攻撃可（攻撃できるのはこの状態だけ）・物理で動く
	Knockback,  //ノックバック中：被弾可・攻撃不可・物理で動く
	Launched,   //吹っ飛び移動中：チェイスだけ被弾可・攻撃不可・時間で補間（入る処理は10A3で作る。値だけ先に作る）
	Recovering, //復帰中：被弾可・攻撃不可・物理で動く。着地してから少しの間だけ
	Defeated,   //撃破：被弾不可・攻撃不可・撃破吹っ飛び
	Exited,     //退場：被弾不可・攻撃不可・動かない・描かない（今はステージの下へ落ちた時だけ）
};

//【AL-2 敵基盤1】被弾判定の矩形1つ分
//今は体の矩形1つだけだが、将来ボス等で「弱点の矩形（追加の重みあり）」を足せるよう一覧の形にしておく
struct Hurtbox
{
	Vector2 center = { 0.0f, 0.0f }; //中心座標（マス）
	Vector2 size = { 0.0f, 0.0f };   //大きさ（マス）
	int extraWeight = 0;             //この矩形に当たった時に、攻撃の重みへ足す追加の重み
};

//5A2の動作確認用に作った仮敵クラス
//【AL-2 敵基盤1】状態・カウンタ（耐久）・物理・ノックバックを持つ形に広げた
class EnemyActor
{
public:
	//初期化処理。座標・所属レイヤー・奥行きレイヤーをまとめて受け取る
	//【AL-2 敵基盤2】サイズの引数を外した（サイズは種類の定義表の collisionSize を使う瞬間に読む）
	//【AL-2 敵基盤3b】敵の種類（typeID）を受け取る形にした（エディタで置いた敵の種類で動かすため）
	void Init(Vector3 pos, LayerID layerID, DepthID depthID, EnemyTypeID typeID);

	//毎フレーム呼び出す更新処理（光る時間・物理・状態の移り変わり・撃破吹っ飛び）
	//【AL-2 敵基盤1】引数を追加した
	//dt               : 前フレームからの経過秒数
	//terrainList      : 押し戻しに使う地形一覧（ブロック＋当たるギミック）
	//fallOutOfBoundsY : ステージの落下の下限（マス）。これより下へ落ちたら退場
	//【AL-2 敵基盤2】追跡型が追う相手として、プレイヤーの位置・レイヤーを追加した
	//playerPos        : プレイヤーの現在座標
	//playerLayerID    : プレイヤーの所属レイヤー（「同じレイヤーのみ追う」の判定に使う）
	void Update(float dt, const std::vector<TerrainAABB>& terrainList, float fallOutOfBoundsY,
		Vector3 playerPos, LayerID playerLayerID);

	//現在座標を取得（抽象単位）
	Vector3 GetPos(void) const;

	//現在座標を設定する
	void SetPos(Vector3 pos);

	//当たり判定サイズを取得（抽象単位）
	//【AL-2 敵基盤2】敵ごとのサイズ（m_size）を消し、種類の定義表の collisionSize を使う瞬間に読む形にした（Zは0）
	//Act17でサイズを変えると、全ての敵の判定がその場で変わる（床にめり込んだ分は物理の押し戻しで戻る）
	//※サイズを敵ごとに書き換える SetSize() は削除した
	Vector3 GetSize(void) const;

	//所属レイヤーIDを取得
	LayerID GetLayerID(void) const;

	//所属レイヤーIDを設定する
	void SetLayerID(LayerID layerID);

	//現在の奥行きレイヤーを取得
	DepthID GetDepthID(void) const;

	//奥行きレイヤーを設定する
	void SetDepthID(DepthID depthID);

	//【AL-2 敵基盤1】この敵の種類の番号を取得する（描画の色など、定義表を読みたい場面で使う）
	EnemyTypeID GetTypeID(void) const;

	//【AL-2 敵基盤1】今の状態を取得する（デバッグ表示・ログ用）
	EnemyState GetState(void) const;

	//===== 【AL-2 敵基盤1】被弾の流れ（被弾してよいか → 被弾した → 重みを足す → カウンタ到達） =====
	//この出どころの攻撃で被弾してよいか
	//通常行動・ノックバック中・復帰中→可、吹っ飛び移動中→チェイスのみ、撃破・退場→不可
	//【AL-5 11A1】吹っ飛び移動中は「出どころがチェイス、かつ自分がチェイスの対象」の時だけ可（範囲型のチェイスが他の飛んでいる敵に当たらない）
	//★呼ぶ側は、これが不可なら「すり抜け」にする（弾は消えず、当てた記録も付けない）★
	bool CanBeHitBy(AttackSource source) const;

	//攻撃がヒットした瞬間に、攻撃側から呼ばれる（呼ぶ側は CanBeHitBy() が可の時だけ呼ぶ）
	//光る時間をコピーしてから、ApplyWeight() を呼ぶ
	//【AL-2 敵基盤1】引数なしの版を、HitInfo を受け取る形に置き換えた
	void NotifyHit(const HitInfo& info);

	//重みをカウンタに足す。足した後に必要カウント「以上」なら毎回 OnCounterReached() へ、届かなければノックバックの判断へ
	//被弾ではない重み（10A2の壁ドン）も、ここを直接呼ぶ
	void ApplyWeight(const HitInfo& info);

	//攻撃の4点四角形と、被弾判定の矩形の一覧を重ねる
	//重なった矩形があればtrueを返し、outExtraWeight に「重なった矩形の追加の重みのうち最大の1つ」を入れる
	//（1回の攻撃で同じ敵の複数の矩形に重なっても、数えるのは1つだけにするため）
	bool FindHurtboxOverlap(const std::array<Vector2, 4>& attackQuad, int& outExtraWeight) const;

	//被弾判定の矩形の一覧を返す（今は体の矩形1つ・追加の重み0）
	//当たり判定の各場所（近接・弾）は、敵の位置・サイズを直接見ずに、この一覧を見る
	std::vector<Hurtbox> GetHurtboxes(void) const;

	//===== 【AL-3 10A3】吹っ飛び移動（隣のレイヤーへ飛ぶ） =====
	//吹っ飛び移動を始める。到着地点（arrival）は StageData が地形を見て決めて渡す（敵は地形を知らないため）
	//・部品（LayerTransition）を開始する。失敗したら（レイヤー差が不正など）何もせずfalse
	//・★判定上の位置・レイヤー・depthを、この瞬間に到着地点へ切り替える★（見た目は GetVisualPos() で補間）
	//・速度を0にし、状態を吹っ飛び移動中にする。要求（撃破吹っ飛びの速さ等）はコピーして持つ（10A2で使う）
	//撃破・退場した敵は始めない（false）
	//★開始したフレームには進めない★（次のフレームの敵の更新から進む）
	bool StartLaunch(const LaunchRequest& request, const SlotPoint& arrival);

	//===== 【AL-4 10A2】壁ドン（行き先が塞がっていた時） =====
	//壁ドンを始める（段階1：壁へ向かう）。段取り（plan）は StageData が当たった瞬間に全て決めて渡す
	//・部品を「出発地点 → 段階1の行き先」、長さは wallArrivalFrames、弧の高さ0で開始する。失敗したら何もせずfalse（呼んだ側がノックバックにする）
	//・★判定上の位置・レイヤー・depthは変えない（出発側のまま）★
	//・速度を0にし、吹っ飛び移動中（段階は WallApproach）へ。要求・段取りはコピーして持つ
	//撃破・退場した敵は始めない（false）。★開始したフレームには進めない★（StartLaunch() と同じ）
	bool StartWallSlam(const LaunchRequest& request, const WallSlamPlan& plan);

	//「壁に着いた」知らせを取り出す（取り出したら消す）。段階1の部品が終わったフレームに立つ
	//StageData が敵の更新のループの直後に呼び、着いていれば演出・全体ストップ・重み・段階2を行う
	bool TakeWallArrival(void);

	//壁ドンの段階2（跳ね返る）を始める。StageData が「壁に着いた」フレームに呼ぶ
	//・部品を「段階1の行き先 → 段階2の行き先」、長さは launchDurationFrames、弧の高さは段取りの値で開始する
	//・★判定上の位置を段階2の行き先へ移す★（レイヤー・depthは出発側のまま）
	//・部品の開始に失敗したら、その場で復帰中へ（ログ）
	//★全体ストップは次のフレームから効くので、部品が進み始めるのはストップが明けた最初のフレームから★
	void StartWallBounce(void);

	//壁で撃破された時に、判定上の位置・レイヤー・depthを段階1の行き先へ移す（撃破吹っ飛びは壁の所から始まる）
	void SnapToWallPoint(void);

	//吹っ飛び移動中の今の段階を返す（11A1でチェイスの受付を段階2だけにするのに使う）
	LaunchPhase GetLaunchPhase(void) const { return m_launchPhase; }

	//壁ドンの段取りを読む（StageData が「壁に着いた」時に使う）
	const WallSlamPlan& GetWallSlamPlan(void) const { return m_wallSlamPlan; }

	//===== 【AL-4 巻き込み】巻き込めるかの印と、この飛行で巻き込んだ敵の一覧 =====
	//巻き込めるか（スマッシュで飛ばされた・スマッシュ／壁ドンで撃破された時に立つ。見えなくなった・着いた時に消える）
	bool CanInvolve(void) const { return m_canInvolve; }

	//この飛行で、その敵を既に巻き込んだか
	bool HasInvolved(uint32_t enemyID) const;

	//巻き込んだ敵のIDを一覧に足す（同じ飛行で同じ敵を2回巻き込まないため）
	void AddInvolved(uint32_t enemyID);

	//印を消す（巻き込んだ敵の一覧も一緒に消す）。11A1でチェイスが当たって打ち切られた時にも使う
	void ClearInvolveMark(void);

	//===== 【AL-5 11A1】チェイスの対象 =====
	//チェイスの対象になる（StageData がチェイスを始めた瞬間に呼ぶ。仕様書4-5の4・5）
	//吹っ飛び移動を、プレイヤーの移動フレーム数で張り直し（軌道は同じ、速さだけ変わる）、対象の印を立てる
	//壁ドン中は段階2を張り直す（段階1の間はチェイスの候補にならないので、ここには来ない）
	void BeginChased(int travelFrames);

	//チェイスの対象か（対象の印。吹っ飛び移動中から別の状態へ移る時に消える）
	bool IsChaseTarget(void) const { return m_isChaseTarget; }

	//到着地点でチェイスの一撃を待っているか（専用の状態は持たない：吹っ飛び移動中・対象・部品が止まっている・壁ドンの段階1でない）
	bool IsWaitingForChase(void) const;

	//【AL-6 13A2】撃破の予約中か（吹っ飛び移動中に必殺技で届いた。吹っ飛び移動を出る時に倒れる）。予約の印の描画に使う
	bool IsDefeatReserved(void) const { return m_isDefeatReserved; }

	//【AL-3 10A1】覚えている吹っ飛ばしの要求を取り出す（取り出したら空にする）。無ければ「値が無い」（std::nullopt）
	//StageData が弾の更新の後で呼び、行き先を決める（敵は地形を知らないため、敵の中では決めない）
	std::optional<LaunchRequest> TakePendingLaunch(void);

	//【AL-3 10A1】覚えている当たりの演出IDを全部取り出す（取り出したら空にする）
	//StageData が弾の更新の後で呼び、この敵の被弾矩形の中心で再生する（同じフレームに複数当たれば複数）
	std::vector<int> TakePendingHitEffects(void);

	//【AL-6 13A1】このフレームに入った重み（出どころ別）を取り出す（取り出したら空にする）
	//StageData::CollectOugiGauge() が弾の更新の直後に全ての敵から集め、倍率を掛けてゲージへ足す（敵はプレイヤーを知らなくてよい）
	std::array<int, ATTACK_SOURCE_COUNT> TakeWeightThisFrame(void);

	//【AL-3 10A1】ノックバックを始める（ApplyWeight() の中にあった処理を切り出したもの）
	//velocity：向きを掛けた後の速度（マス/秒）。ノックバックしない種類なら何もしない
	//★位置は動かさない★（速度を入れるだけで、次のフレームの敵の更新から動き出す）
	//被弾の重みが届かなかった時と、スマッシュの行き先が塞がっていた時（AL-3。10A2で壁ドンへ）の両方から使う
	void StartKnockback(Vector2 velocity);

	//【AL-3 10A3】描く位置を返す
	//X・Y（マス）：吹っ飛び移動中は部品の見た目上の位置、それ以外は判定上の位置
	//Z（★ピクセル。SlotToWorldZ() と同じ単位★）：吹っ飛び移動中は部品が補間したZ、それ以外は SlotToWorldZ(レイヤー, depth)
	Vector3 GetVisualPos(void) const;

	//【AL-3】局所ストップの残りがあれば1減らしてtrue（このフレームは止まる）、無ければfalseを返す
	//★StageData::FixedUpdate() の敵のループで、1体につき1フレーム1回だけ呼ぶこと★
	//trueの間は Update()・UpdateAttack() を呼ばない（物理・状態のタイマー・撃破吹っ飛び・攻撃が止まる）
	//被弾（重み・カウンタ）は止めない（NotifyHit() は今まで通り呼ばれる）
	bool ConsumeLocalHitStopFrame(void);

	//ヒットフラッシュ中かどうか（残りフレーム数＞0）を取得（デバッグ描画用）
	bool IsHitFlashing(void) const;

	//この敵に割り振られた固有IDを取得する
	//（Projectileの貫通多重ヒット防止等、敵を一意に区別したい場面で使用する）
	uint32_t GetEnemyID(void) const;

	//撃破状態かどうかを取得する
	//【AL-2 敵基盤1】「今の状態が撃破か」を返す形にした（呼び出し側は無変更）
	bool IsDefeated(void) const;

	//【AL-2 敵基盤1】退場したか（今はステージの下へ落ちた時だけ）
	bool IsExited(void) const;

	//【AL-2 敵基盤1】撃破または退場したか（クリア判定・残り数で使う）
	bool IsGone(void) const;

	//現在のアルファ値（0.0〜1.0）を取得する。描画側（Draw処理）で色に反映する用
	float GetAlpha(void) const;

	//毎フレーム呼び出す、敵の攻撃判定・発射処理
	//deltaTime     : 前フレームからの経過秒数
	//playerPos     : プレイヤーの現在座標（射程判定に使用）
	//projectileManager : 弾を発射するために使う（既存のSpawnをそのまま呼ぶ）
	//playerLayerID : プレイヤーの所属レイヤー（奥行きゲートに使用）
	//playerDepthID : プレイヤーの所属ミニレイヤー（奥行きゲートに使用）
	//【第13週-M3】playerDepthID の引数を追加した
	//従来はレイヤー完全一致しか見ていなかったが、depth の判定も加わるため
	//【AL-2 敵基盤1】通常行動の時だけ動く（ノックバック中・復帰中はクールダウンも進めない）
	//【AL-5 11A2】isPlayerTargetable：プレイヤーを狙えるか（レイヤー間移動中はfalse）
	//falseの間は「撃つ判断」だけ飛ばし、攻撃のクールダウンはいつも通り進める（到着直後に撃てる状態なら撃つ）
	void UpdateAttack(float deltaTime, Vector3 playerPos,
		LayerID playerLayerID, DepthID playerDepthID, bool isPlayerTargetable,
		ProjectileManager& projectileManager);

private: //関数
	//【AL-2 敵基盤1】状態を変える時は必ずこの関数を通す（中で状態ごとの初期化を行う）
	void ChangeState(EnemyState next);

	//【AL-2 敵基盤1】カウンタが必要カウントに届いた時の処理（撃破へ移り、撃破吹っ飛びを始める）
	//既に撃破・退場なら何もしない（二重に撃破されないため）
	void OnCounterReached(const HitInfo& info);

	//撃破時の吹っ飛び処理を開始する（OnCounterReached() の中から呼ばれる）
	//【AL-1 Act0】中身が撃破時の吹っ飛びなので、StartKnockback から名前を改めた
	//【AL-2 敵基盤1】引数を攻撃側の座標から HitInfo に変えた（向き・速さは攻撃側で決めて渡す）
	void StartDefeatFly(const HitInfo& info);

	//【AL-2 敵基盤1】物理：重力 → 1フレームの移動量の上限 → 位置を進める → 地形で押し戻す
	void UpdatePhysics(float dt, const std::vector<TerrainAABB>& terrainList);

	//【AL-2 敵基盤1】物理で動く状態（通常行動・ノックバック中・復帰中）の1フレーム分
	//【AL-2 敵基盤2】追跡型のために、プレイヤーの位置・レイヤーを受け取る形にした
	void UpdateActive(float dt, const std::vector<TerrainAABB>& terrainList, float fallOutOfBoundsY,
		Vector3 playerPos, LayerID playerLayerID);

	//【AL-2 敵基盤2】通常行動の時の横の速さ（マス/秒）を決める
	//据え置き型→0。追跡型→追う条件を満たし、止まる距離より離れていれば、プレイヤーの方へ移動速度
	float DecideWalkVelocityX(Vector3 playerPos, LayerID playerLayerID) const;

	//【AL-2 敵基盤1】撃破中の1フレーム分（撃破吹っ飛び＋フェード）
	void UpdateDefeated(float dt);

	//【AL-5 11A1】吹っ飛び移動を終えて、速度0で復帰中へ移る（普通に飛び終えた時・待機の上限・チェイスが当たった時の共通）
	//段階を Normal に戻し、巻き込みの印を消す。対象の印は ChangeState() が消す
	//【AL-6 13A2】中身は「速度0 → ExitLaunch(Recovering)」（撃破の予約があれば撃破になる）
	void FinishLaunchToRecovering(void);

	//【AL-6 13A2】吹っ飛び移動を出る（★吹っ飛び移動中から出る全ての道がここを通る★。仕様書3-7・不備C）
	//① 予約を見て行き先を決める（予約があり next が撃破でなければ、覚えた速さと向きで撃破。無ければ next）
	//② 部品・段階・壁の知らせ・対象の印・予約を消す（巻き込みの印は、撃破で出る時だけ呼ぶ側が決める）
	//③ 状態を変える
	//ノックバック中へ出る時は、呼ぶ側が先に速度を入れておく
	void ExitLaunch(EnemyState next);

private: //変数
	//現在座標（抽象単位）
	Vector3 m_pos = { 0.0f, 0.0f, 0.0f };

	//【AL-2 敵基盤2】当たり判定サイズ（m_size）は削除し、種類の定義表の collisionSize を使う瞬間に読む形にした

	//所属レイヤーID
	LayerID m_layerID = LayerID::Layer_Default;

	//現在の奥行きレイヤー
	DepthID m_depthID = DepthID::Depth_Middle;

	//ヒットフラッシュの残りフレーム数（0＝非フラッシュ状態）
	int m_hitFlashFrameCount = 0;

	//【AL-1 Act0】ヒットフラッシュの持続フレーム数は RootGameData::actionTuning.hitFlashDurationFrames へ移した

	//【AL-1 Act0】この敵の種類の番号。攻撃の判定・発射のたびに、この番号で定義表を読む
	//【AL-2 敵基盤3b】Init() で、エディタで置いた敵の種類を受け取る
	EnemyTypeID m_typeID = EnemyTypeID::Default;

	//この敵インスタンス自身が持つ固有ID（Init()実行時に払い出される）
	uint32_t m_enemyID = 0;

	//次に払い出すべきID番号（全EnemyActorインスタンスで共有されるカウンタ）
	//1から開始し、0は「未割り当て」を表す予約値として扱う
	static inline uint32_t s_nextEnemyID = 1;

	//【AL-2 敵基盤1】今の状態（撃破の印 m_isDefeated は、この状態に置き換えた）
	EnemyState m_state = EnemyState::Normal;

	//【AL-2 敵基盤1】カウンタ（これまでに受けた重みの合計）。生成時に0
	int m_hitCount = 0;

	//【AL-2 敵基盤1】物理で動く時の速度（マス/秒）。通常行動・ノックバック中・復帰中で使う
	Vector3 m_velocity = { 0.0f, 0.0f, 0.0f };

	//【AL-2 敵基盤1】接地しているか（ResolveBody() の結果を毎フレーム書き戻す）
	bool m_isGrounded = false;

	//【AL-2 敵基盤1】前のフレームで1フレームの移動量の上限にかかっていたか
	//「かかっていない→かかった」になった瞬間だけログを出すために覚えておく
	bool m_wasMoveClamped = false;

	//【AL-2 敵基盤1】復帰中に入ってから数えたフレーム数（knockbackRecoveryFrames「以上」で通常行動へ）
	int m_recoveringFrameCount = 0;

	//【AL-2 敵基盤1】必要カウントの不正値（0以下）のログを、この敵で既に出したか
	bool m_hasLoggedInvalidRequiredCount = false;

	//撃破吹っ飛びの移動速度（マス/秒。X成分のみ使用。左右どちらに飛ぶかは符号で表現）
	//【AL-2 敵基盤1】物理の速度（m_velocity）と区別するため、m_knockbackVelocity から名前を改めた
	Vector3 m_defeatFlyVelocity = { 0.0f, 0.0f, 0.0f };

	//【AL-1 Act0】減衰率・初速は RootGameData::actionTuning（defeatFlyDecayRate・defeatFlyInitialSpeed）へ移した

	//現在のアルファ値（1.0＝不透明、0.0＝完全に透明）
	float m_alpha = 1.0f;

	//【AL-1 Act0】1フレームごとに減らす不透明度は RootGameData::actionTuning.defeatFadePerFrame へ移した

	//攻撃クールダウンの残り秒数（0以下になったら次の攻撃が可能）
	float m_attackCooldownRemaining = 0.0f;

	//【AL-3】局所ストップの残りフレーム数（0＝止まっていない）
	//被弾した時に「今の残りと要求の大きい方」にする（足さない）。敵は毎回作り直されるので、生成時に0
	int m_localHitStopFrames = 0;

	//【AL-3 10A3】吹っ飛び移動の部品（進めるのは Update() の吹っ飛び移動中の分岐）。敵は毎回作り直されるので、生成時に空
	LayerTransition m_layerTransition;

	//【AL-3 10A3】吹っ飛び移動を始めた時にコピーした要求（方向・向き・撃破吹っ飛びの速さ。10A2の壁ドンで使う）
	LaunchRequest m_launchRequest;

	//【AL-4 10A2】吹っ飛び移動中の段階（普通の吹っ飛び移動は Normal）。敵は毎回作り直されるので、生成時に Normal
	LaunchPhase m_launchPhase = LaunchPhase::Normal;

	//【AL-4 10A2】壁ドンの段取り（StartWallSlam() でコピーして持つ）。生成時は既定値
	WallSlamPlan m_wallSlamPlan;

	//【AL-4 10A2】「壁に着いた」知らせ（段階1の部品が終わったフレームに立てる。TakeWallArrival() で取り出して消す）。生成時にfalse
	bool m_hasWallArrival = false;

	//【AL-4 巻き込み】巻き込めるかの印。敵は毎回作り直されるので、生成時にfalse
	bool m_canInvolve = false;

	//【AL-4 巻き込み】この飛行で巻き込んだ敵のIDの一覧（1回の飛行で巻き込むのは数体なので、std::vector で十分）。生成時に空
	std::vector<uint32_t> m_involvedEnemyIDs;

	//【AL-5 11A1】チェイスの対象の印。生成時にfalse。吹っ飛び移動中から別の状態へ移る時（ChangeState()）に消す
	//★張り直しでは消さない★（巻き込みの印と同じく、飛び終わる・打ち切られる時に消える）
	bool m_isChaseTarget = false;

	//【AL-5 11A1】到着地点でチェイスの一撃を待ったフレーム数（chaseArrivalWaitMaxFrames 以上で復帰中へ）。生成時に0
	int m_chaseWaitFrames = 0;

	//【AL-3 10A1】スマッシュで吹っ飛ばすことになった時の要求（行き先はまだ決まっていない）
	//同じフレームに2回要求されたら最初の要求を使う。撃破されたら捨てる。TakePendingLaunch() で取り出す
	//C++17の補足：std::optional は「値があるか無いか」を持てる入れ物。if (m_pendingLaunch) で「あるか」を調べる
	std::optional<LaunchRequest> m_pendingLaunch;

	//【AL-3 10A1】このフレームに当たった攻撃の、当たりの演出ID（0以外だけ）。TakePendingHitEffects() で取り出す
	std::vector<int> m_pendingHitEffects;

	//【AL-6 13A1】このフレームに入った重み（出どころ別。添字は AttackSource を数にしたもの）。TakeWeightThisFrame() で取り出す
	//ApplyWeight() の中で、カウンタに足すのと同じ所で足す（撃破・退場した敵は IsGone() で戻るので足さない）。敵は毎回作り直されるので、生成時に0
	//C++の補足：{} を付けると、全ての要素が0で始まる
	std::array<int, ATTACK_SOURCE_COUNT> m_weightThisFrame{};

	//【AL-6 13A2】撃破の予約（吹っ飛び移動中に必殺技で届いた）と、その時の撃破吹っ飛びの速さ・向き（HitInfo の写し）
	//吹っ飛び移動を出る時（ExitLaunch()）に見て、消す。敵は毎回作り直されるので、生成時にfalse
	bool m_isDefeatReserved = false;
	HitInfo m_reservedDefeatInfo;

	//【AL-1 Act0】攻撃の定数5つ（射程・間隔・弾の速さ・射程・威力）は、
	//敵の種類の定義表（EnemyTypeDefinition）へ移した。UpdateAttack()のたびに m_typeID で読む
};
