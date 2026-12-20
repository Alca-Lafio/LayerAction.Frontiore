#pragma once
#include <vector>              //std::vectorを使うために必要
#include <functional>          //【AL-6 13A2】std::function（敵の弾を消す条件）を使うために必要
#include "Projectile.h"        //Projectile構造体を使うために必要
#include "EnemyActor.h"        //EnemyActorを使うために必要（当たり判定の対象）
#include "GimmickData.h"       //【弾で破壊可能型を壊す修正】StageGimmickDataを使うために必要（当たり判定の対象）
#include "../System/Collision.h" //TerrainAABBを使うために必要（地形判定の対象）
#include "../System/cls_Object.h"        //cls_Objectを使うために必要（描画用）

//PlayerActorは参照(&)としてしか使わないため、フルインクルードせず前方宣言のみ行う
//（PlayerActor.h側と同じ考え方。実体はProjectileManager.cppでinclude する）
class PlayerActor;

//複数のProjectile（弾）をまとめて管理するクラス
//生成（Spawn）・更新（Update）・描画（Draw）・全消去（Clear）を担当する
class ProjectileManager
{
public:
	//弾の見た目用画像を1回だけ読み込む
	//sceneMainGameのInit()から、他のObj_XXX.Init(...)と同じタイミングで呼び出す想定
	void Init(void);

	//読み込んだ画像リソースの後始末を行う
	//sceneMainGame::Uninit()から、他のObj_XXX.Uninit()と同じタイミングで呼び出す想定
	void Uninit(void);

	//ProjectileManager::Spawn()へ渡す、弾1体分の生成パラメータをまとめた構造体（第7週-Act3にて新規追加）
	//従来は11個の個別引数だったが、見た目ID(visualID)を追加するにあたり引数が増えすぎるため構造体化した
	//ComboStepDataが持つProjectileSpawnData（技側の"設定"）とは別物で、こちらは「Spawnを呼ぶ瞬間に渡す実際の値」
	struct ProjectileSpawnParams {
		Vector3 origin = {};                                       //発射位置（抽象単位）
		Vector2 direction = { 1.0f, 0.0f };                        //発射方向（正規化済み単位ベクトル）
		ProjectileMoveType moveType = ProjectileMoveType::Straight; //移動タイプ
		float speed = 0.0f;                                        //移動速度（抽象単位／秒）
		float range = 0.0f;                                        //射程（抽象単位）
		bool pierce = false;                                       //貫通有無
		float damage = 0.0f;                                       //仮威力値
		LayerID layerID = LayerID::Layer_Default;                  //所属レイヤー
		DepthID depthID = DepthID::Depth_Middle;                   //所属する奥行きレイヤー
		int depthRangeFront = 0;                                   //奥行き前方向への判定拡張範囲
		int depthRangeBack = 0;                                    //奥行き後方向への判定拡張範囲
		ProjectileVisualID visualID = ProjectileVisualID::Default; //見た目ID（第7週-Act3にて新規追加）
		bool isEnemyOwned = false; //所属フラグ（true＝敵が発射した弾として生成する）
		HitInfo hitTemplate;       //【AL-2 敵基盤1】攻撃の情報の写し（向き以外）。Spawn()で弾へそのままコピーする
	};

	//弾を1体生成し、内部のリストに追加する
	//params: 生成する弾1体分のパラメータ一式（ProjectileSpawnParams参照）
	void Spawn(const ProjectileSpawnParams& params);

	//毎フレーム呼び出す更新処理
	//deltaTime  : 前フレームからの経過秒数
	//enemies    : 当たり判定の対象となる敵リスト（sceneMainGameのvecEnemy_TestListを参照渡し）
	//terrainList: 地形判定の対象となる地形リスト（sceneMainGameのvecTerrain_StageAABBを参照渡し）
	//player: 敵所属の弾がプレイヤーに当たったかどうかを判定するために必要
	//gimmicks: 【弾で破壊可能型を壊す修正】弾が当たる破壊可能型ギミックを探すために必要
	//　（プレイヤーの弾は耐久値を減らす、敵の弾は当たって消えるだけ。他の種別のギミックはすり抜ける）
	void Update(float deltaTime, std::vector<EnemyActor>& enemies, const std::vector<TerrainAABB>& terrainList, PlayerActor& player,
		std::vector<StageGimmickData>& gimmicks);

	//生存中の弾をすべて描画する
	void Draw(void);

	//全弾を消去する（プレイ中断時のメモリ完全リセット処理から呼び出す想定）
	void Clear(void);

	//【AL-6 13A2】生きている敵の弾のうち、条件に合う物を非アクティブにする（一覧から取り除かず、生存フラグを下ろすだけ）
	//消した弾の写しの一覧を返す（呼ぶ側が、消えた位置に印を出すのに使う）
	//★ProjectileManager は画面もレイヤーも知らないので、「この弾を消すか」の判断は呼ぶ側（StageData）がラムダで渡す★
	//C++の補足：std::function<bool(const Projectile&)> は「Projectile を受け取って bool を返す関数なら何でも入る入れ物」。ラムダもそのまま渡せる
	std::vector<Projectile> DeactivateEnemyProjectilesIf(const std::function<bool(const Projectile&)>& shouldDeactivate);

private:
	//現在管理中の弾のリスト
	std::vector<Projectile> m_projectiles;

	//弾の見た目描画に使い回す描画オブジェクト（第7週-Act3にて複数見た目対応のためvector化）
	//添字は ProjectileVisualID の値をそのまま使う（値が連番であることが前提）
	std::vector<cls_Object> m_bulletObjects;
};
