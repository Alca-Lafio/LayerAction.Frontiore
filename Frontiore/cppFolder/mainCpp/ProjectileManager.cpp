#include "../../headerFolder/mainHeader/ProjectileManager.h"
#include "../../headerFolder/mainHeader/AssetColliderCalculator.h" //CalculateInitialColliderを使うために必要
#include "../../headerFolder/System/ConsoleLogger.h"               //コンソール出力のために必要

#include <algorithm>                                        //std::remove_if・std::findを使うために必要
#include "../../headerFolder/mainHeader/TerrainCollider.h"   //TerrainCollider::IsOverlappingAnyを使うために必要
#include "../../headerFolder/System/HitboxCollision.h"   //HitboxCollisionを使うために必要

#include "../../headerFolder/System/constantFile.h" //GRID_CELL_SIZEを使うために必要

#include "../../headerFolder/mainHeader/PlayerActor.h" //PlayerActor::TakeDamage等を使うために必要
#include "../../headerFolder/mainHeader/BlockData.h" //SlotToWorldZ()・【depth の凍結】ActiveDepthOf() を使うために必要
#include "../../headerFolder/System/Collision.h"     //【depth の凍結】CanInteractInDepthRange()（弾→敵の当たりを共通の関数に）

#include "../../headerFolder/mainHeader/RootGameData.h" //RootGameData::cameraを使うために必要

void ProjectileManager::Spawn(const ProjectileSpawnParams& params) {
	//弾1体分のデータを、まずは全部デフォルト値の状態で用意する
	Projectile newProjectile;

	//paramsで受け取った値を、そのまま各メンバへ反映する
	newProjectile.pos = params.origin;
	newProjectile.direction = params.direction; //isFacingRightからdirectionへ置き換え
	newProjectile.moveType = params.moveType;   //移動タイプをコピー
	newProjectile.speed = params.speed;
	newProjectile.range = params.range;
	newProjectile.pierce = params.pierce;
	newProjectile.damage = params.damage;
	newProjectile.layerID = params.layerID;
	newProjectile.depthID = ActiveDepthOf(params.depthID); //【depth の凍結】使わない depth で生まれた弾は、同じレイヤーの Middle に寄せる（凍結していなければそのまま）
	newProjectile.depthRangeFront = params.depthRangeFront;
	newProjectile.depthRangeBack = params.depthRangeBack;
	newProjectile.visualID = params.visualID; //見た目ID（第7週-Act3にて新規追加）
	newProjectile.isEnemyOwned = params.isEnemyOwned;
	newProjectile.hitTemplate = params.hitTemplate; //【AL-2 敵基盤1】攻撃の情報の写し（発射した瞬間の値）

	//弾画像は48×24px固定のため、その数値をそのままコライダー計算に渡す
	constexpr int BULLET_IMAGE_WIDTH_PX = 48;
	constexpr int BULLET_IMAGE_HEIGHT_PX = 24;
	InitialColliderResult colliderResult = CalculateInitialCollider(BULLET_IMAGE_WIDTH_PX, BULLET_IMAGE_HEIGHT_PX);

	//計算結果（抽象単位）を、当たり判定サイズとして反映する
	newProjectile.hitboxSize = MakeFloat2(colliderResult.sizeX, colliderResult.sizeY);

	//traveledDistance・hitEnemyIDList・isAliveは、
	//Projectile構造体のデフォルト値（0.0f／空リスト／true）のままで問題ないため、ここでは何もしない

	//生成した弾を、管理リストの末尾へ追加する
	m_projectiles.push_back(newProjectile);

	//デバッグ用に、生成内容をコンソールへ出力しておく
	ConsoleLogger::LogF("[ProjectileManager] 弾を生成しました（pos=({:.2f},{:.2f}), speed={:.2f}, range={:.2f}, pierce={}）",
		newProjectile.pos.x, newProjectile.pos.y, newProjectile.speed, newProjectile.range, newProjectile.pierce);
}

void ProjectileManager::Update(float deltaTime, std::vector<EnemyActor>& enemies, const std::vector<TerrainAABB>& terrainList, PlayerActor& player,
	std::vector<StageGimmickData>& gimmicks) {
	//現在管理中の弾を、1体ずつ順番に処理していく
	for (Projectile& projectile : m_projectiles) {
		//既に消滅確定済みの弾は、これ以上処理しない
		if (!projectile.isAlive) {
			continue;
		}

		//①移動処理：directionベクトルの向きへ進み、進んだ距離を累積する
		float moveAmount = projectile.speed * deltaTime;
		projectile.pos.x += projectile.direction.x * moveAmount; //X方向へ移動
		projectile.pos.y += projectile.direction.y * moveAmount; //Y方向へ移動（隕石の落下はここが効く）
		projectile.traveledDistance += moveAmount;

		//②消滅判定：移動タイプによって、判定方法を出し分ける
		if (projectile.moveType == ProjectileMoveType::Straight) {
			//既存の水平直進：射程判定で消滅
			if (projectile.traveledDistance >= projectile.range) {
				projectile.isAlive = false;
				continue;
			}
		}
		else {
			//隕石：画面下端＋マージンを下回ったら消滅（射程判定は行わない）
			float worldLeftX, worldRightX, worldTopY, worldBottomY;
			//【第16週-M2】その弾のレイヤーで実際に映っている範囲（見下ろし角度も入る）を使う
			RootGameData::camera.GetViewableWorldRangeForLayer(projectile.layerID, worldLeftX, worldRightX, worldTopY, worldBottomY);
			float despawnLineY_abstract = worldBottomY / GRID_CELL_SIZE; //ピクセル単位→抽象単位へ変換

			if (projectile.pos.y < despawnLineY_abstract) {
				projectile.isAlive = false;
				continue;
			}
		}

		//③地形判定：地形と重なっていたら、この弾は消滅確定にして次の弾へ
		Vector3 hitboxSize3D = MakeFloat3(projectile.hitboxSize.x, projectile.hitboxSize.y, 0.0f);
		//【第13週-M3】depthID の引数を追加した
		if (TerrainCollider::IsOverlappingAny(projectile.pos, hitboxSize3D,
			projectile.layerID, projectile.depthID, terrainList)) {
			projectile.isAlive = false;
			continue;
		}

		//④敵への当たり判定の準備：弾自身の4点四角形を先に求めておく
		//（【depth の凍結】奥行きレンジは、敵ごとに共通の関数 CanInteractInDepthRange() で調べるようにした）

		Vector2 projectileCenter = MakeFloat2(projectile.pos.x, projectile.pos.y);
		std::array<Vector2, 4> projectileQuad = HitboxCollision::MakeQuadFromAABB(projectileCenter, projectile.hitboxSize);

		//【弾で破壊可能型を壊す修正】③-2 破壊可能型ギミックへの当たり判定（敵より先に見る＝手前の壁が弾を止める）
		//・当たるのは破壊可能型（まだ壊れていない物）だけ。他の種別のギミックは今まで通りすり抜ける
		//・プレイヤーの弾：耐久値を減らす（近接と同じ ApplyDamageToDestructible()。-1の時は弾の威力を使う）
		//・敵の弾：当たるだけで耐久値は減らさない（壊せるのはプレイヤーだけ）
		//・貫通しない弾は当たった時点で消える。貫通する弾は消えずに進み、同じギミックには1回だけ当たる
		for (StageGimmickData& gimmick : gimmicks) {
			//この弾が、直前のループ内で既に消滅確定していたら、これ以上調べる必要はない
			if (!projectile.isAlive) {
				break;
			}

			//破壊可能型以外・既に壊れている物は対象外
			if (gimmick.gimmickType != Gimmick_Destructible || gimmick.isDestroyed) {
				continue;
			}

			//レイヤー・奥行きのゲート（敵への当たり判定と同じく、弾の奥行きの範囲で見る）
			if (!CanInteractInDepthRange(
				projectile.layerID, projectile.depthID,
				gimmick.layerID, gimmick.depthID,
				projectile.depthRangeFront, projectile.depthRangeBack)) {
				continue;
			}

			//貫通済みチェック：既にこの弾が当てたギミックは、重複して当てない
			const ProjectileGimmickHitKey key{ .gridX = gimmick.gridX, .gridY = gimmick.gridY, .layerID = gimmick.layerID, .depthID = gimmick.depthID };
			if (std::find(projectile.hitGimmickList.begin(), projectile.hitGimmickList.end(), key) != projectile.hitGimmickList.end()) {
				continue;
			}

			//幾何判定：ギミックのAABBを4点四角形に変換し、SATで重なりを判定する（近接の当たり判定と同じ）
			const TerrainAABB gimmickAABB = BuildGimmickAABB(gimmick);
			const std::array<Vector2, 4> gimmickQuad = HitboxCollision::MakeQuadFromAABB(
				MakeFloat2(gimmickAABB.pos.x, gimmickAABB.pos.y), MakeFloat2(gimmickAABB.size.x, gimmickAABB.size.y));
			if (!HitboxCollision::IsOverlapping_QuadVsQuad(projectileQuad, gimmickQuad)) {
				continue;
			}

			//命中：プレイヤーの弾なら耐久値を減らす（敵の弾は減らさない）
			if (!projectile.isEnemyOwned) {
				ApplyDamageToDestructible(gimmick, projectile.damage);
			}
			projectile.hitGimmickList.push_back(key);

			//貫通なしの弾は、当たった時点で即座に消滅確定にする
			if (!projectile.pierce) {
				projectile.isAlive = false;
			}
		}

		//破壊可能型に当たって消えた弾は、敵・プレイヤーへの当たり判定をしない
		if (!projectile.isAlive) {
			continue;
		}

		//敵所属の弾は、この時点では敵への当たり判定を行わない
	//（プレイヤーへの当たり判定はStep4で別途追加する）
		if (!projectile.isEnemyOwned) {

			//敵リストを全走査し、条件を満たす敵に対して命中処理を行う
			for (EnemyActor& enemy : enemies) {
				//この弾が、直前のループ内で既に消滅確定していたら、これ以上調べる必要はない
				if (!projectile.isAlive) {
					break;
				}

				//レイヤーゲート：LayerIDが完全一致していない敵は対象外
				if (enemy.GetLayerID() != projectile.layerID) {
					continue;
				}

				//奥行きレンジゲート：敵の奥行きが範囲外なら対象外
				//【depth の凍結・呼び出しをそろえる】自前の min/max の比較をやめ、共通の関数を通す
				//（凍結していない時の結果は今までと同じ。凍結中は、使わない depth の弾・敵が当たらない）
				if (!CanInteractInDepthRange(projectile.layerID, projectile.depthID, enemy.GetLayerID(), enemy.GetDepthID(),
					projectile.depthRangeFront, projectile.depthRangeBack)) {
					continue;
				}

				//貫通済みチェック：既にこの弾が命中済みの敵は、重複ヒットさせないためスキップする
				bool alreadyHit = std::find(projectile.hitEnemyIDList.begin(), projectile.hitEnemyIDList.end(), enemy.GetEnemyID())
					!= projectile.hitEnemyIDList.end();
				if (alreadyHit) {
					continue;
				}

				//【AL-2 敵基盤1】被弾できるかのゲート：被弾できない状態（撃破・退場など）の敵は「すり抜け」
				//（弾は消えず、当てた記録も付けない。消えかけの敵に貫通しない弾が吸われなくなる）
				if (!enemy.CanBeHitBy(projectile.hitTemplate.source)) {
					continue;
				}

				//幾何判定：敵の被弾判定の矩形の一覧と、弾の4点四角形をSATで重ねる
				//【AL-2 敵基盤1】敵の位置・サイズを直接見ず、被弾判定の矩形の一覧（GetHurtboxes）を見る形にした
				int extraWeight = 0;
				if (enemy.FindHurtboxOverlap(projectileQuad, extraWeight)) {
					//【AL-2 敵基盤1】発射した瞬間に作った攻撃の情報の写しに、向きと追加の重みだけを入れて渡す
					HitInfo info = projectile.hitTemplate;
					//向き：水平に進む弾は進む向き、横に進まない弾（隕石など）は弾の位置から見て敵がいる側
					//（隕石は {0, -1} を代入しているので、ちょうど0との比較でよい）
					if (projectile.direction.x > 0.0f) {
						info.directionX = 1.0f;
					}
					else if (projectile.direction.x < 0.0f) {
						info.directionX = -1.0f;
					}
					else {
						info.directionX = (enemy.GetPos().x >= projectile.pos.x) ? 1.0f : -1.0f;
					}
					//重み＝攻撃の重み＋重なった矩形の追加の重み
					info.weight += extraWeight;

					//命中確定：敵に通知し（光る → 重み → 撃破 or ノックバック）、ヒット済みIDリストに記録する
					enemy.NotifyHit(info);
					projectile.hitEnemyIDList.push_back(enemy.GetEnemyID());

					ConsoleLogger::LogF("[ProjectileManager] 命中（対象ID={}, 対象座標=({:.2f},{:.2f})）",
						enemy.GetEnemyID(), enemy.GetPos().x, enemy.GetPos().y);

					//貫通なしの弾は、命中した時点で即座に消滅確定にする
					if (!projectile.pierce) {
						projectile.isAlive = false;
					}
				}
			}
		}
		else {
			//敵所属の弾は、プレイヤーへの当たり判定だけを行う

			//プレイヤーが無敵時間中なら、そもそも判定する必要がない
			if (!player.IsInvincible()) {
				//レイヤー・奥行きが届かない場合は対象外
				//【AL-2 敵基盤1】第13週-M3の漏れの修正：「レイヤーが同じなら当たる」だと、W/Sでdepthを移っても当たってしまっていた
				//プレイヤーの弾→敵と同じく、弾のレイヤー・depth・奥行きの範囲で判定する（敵の弾は範囲0＝同じスロットだけ）
				if (CanInteractInDepthRange(
					projectile.layerID, projectile.depthID,
					player.GetLayerID(), player.GetDepthID(),
					projectile.depthRangeFront, projectile.depthRangeBack)) {
					Vector2 playerCenter = MakeFloat2(player.GetPos().x, player.GetPos().y);
					Vector2 playerSize = MakeFloat2(player.GetSize().x, player.GetSize().y);
					std::array<Vector2, 4> playerQuad = HitboxCollision::MakeQuadFromAABB(playerCenter, playerSize);

					if (HitboxCollision::IsOverlapping_QuadVsQuad(projectileQuad, playerQuad)) {
						//命中確定：プレイヤーにダメージを与える
						player.TakeDamage(projectile.damage);

						ConsoleLogger::LogF("[ProjectileManager] プレイヤーに命中（残りHP={}）", player.GetHP());

						//貫通なしの弾は、命中した時点で即座に消滅確定にする
						if (!projectile.pierce) {
							projectile.isAlive = false;
						}
					}
				}
			}
		}
	}

	//消滅確定（isAlive == false）になった弾を、リストから一括で取り除く
	//remove_ifは「条件に合う要素を末尾へ寄せて、その先頭位置を返す」関数なので、
	//戻ってきた位置から先をeraseすることで、実際にリストから削除する
	m_projectiles.erase(
		std::remove_if(m_projectiles.begin(), m_projectiles.end(),
			[](const Projectile& p) { return !p.isAlive; }),
		m_projectiles.end()
	);
}

//弾の見た目用画像パスの一覧（固定リソースのため、外部走査には頼らず直接指定する）
//並び順は必ず ProjectileVisualID の並び順（Default, Alt, ...）と一致させること
constexpr const char* BULLET_IMAGE_PATHS[] = {
	"asset/image/Characters_Folder/ActionImage_Folder/Bullet/test_Bullet.png",     //Default
	"asset/image/Characters_Folder/ActionImage_Folder/Bullet/test_Bullet_Alt.png", //Alt（仮ファイル名。動作確認用に新規作成予定）
};

//BULLET_IMAGE_PATHSの要素数（見た目IDの種類数と一致するはず）
constexpr size_t BULLET_IMAGE_COUNT = sizeof(BULLET_IMAGE_PATHS) / sizeof(BULLET_IMAGE_PATHS[0]);

void ProjectileManager::Init(void) {
	//見た目の種類数分だけ、あらかじめ要素を確保しておく
	m_bulletObjects.resize(BULLET_IMAGE_COUNT);

	//見た目IDの並び順どおりに、1枚ずつ画像を読み込んでいく
	for (size_t i = 0; i < BULLET_IMAGE_COUNT; ++i)
	{
		//戻り値のHRESULTは、既存のObj_XXX.Init(PANEL_PATH)呼び出しと同様、ここでは受け取らない
		m_bulletObjects[i].Init(BULLET_IMAGE_PATHS[i]);
	}
}

void ProjectileManager::Uninit(void) {
	//読み込んだ弾画像リソースを、1枚ずつ解放する
	for (cls_Object& bulletObject : m_bulletObjects)
	{
		bulletObject.Uninit();
	}
}

void ProjectileManager::Draw(void) {
	//【第13週-M2】ローカル定数 BULLET_DRAW_Z を廃止し、SlotToWorldZ() ベースへ置き換えた
	//（定数はループの中で弾ごとに算出するため、ここでの宣言は不要）

	//生存中の弾を1体ずつ、それぞれのvisualIDに対応するcls_Objectを使って描画する
	for (const Projectile& projectile : m_projectiles) {

		if (!projectile.isAlive) continue;

		//抽象単位の座標・サイズを、ピクセル単位へ変換する（EnemyHitboxDebugDraw等と同じ換算方式）
		//【第13週-M2】弾の描画Zを SlotToWorldZ() ベースへ置き換えた
		//★毎フレーム算出すること（キャッシュしない）★
		//Projectile も layerID / depthID を持ち、実行中に変化しうるため
		const float bulletDrawZ =
			SlotToWorldZ(projectile.layerID, projectile.depthID) + DRAW_OFFSET_Z_BULLET;
		Vector3 pixelPos = MakeFloat3(
			projectile.pos.x * GRID_CELL_SIZE,
			projectile.pos.y * GRID_CELL_SIZE,
			bulletDrawZ
		);
		Vector3 pixelSize = MakeFloat3(projectile.hitboxSize.x * GRID_CELL_SIZE, projectile.hitboxSize.y * GRID_CELL_SIZE, 0.0f);

		//visualIDをそのまま添字として使い、対応する描画オブジェクトを取得する
		size_t visualIndex = static_cast<size_t>(projectile.visualID);
		cls_Object& bulletObject = m_bulletObjects[visualIndex];

		bulletObject.SetPos(pixelPos);
		bulletObject.SetSize(pixelSize);
		bulletObject.Draw();
	}
}

void ProjectileManager::Clear(void) {
	//現在管理中の弾を、無条件ですべて消去する
	m_projectiles.clear();
}

std::vector<Projectile> ProjectileManager::DeactivateEnemyProjectilesIf(const std::function<bool(const Projectile&)>& shouldDeactivate) {
	//【AL-6 13A2】消した弾の写しを集める
	std::vector<Projectile> deactivated;

	for (Projectile& projectile : m_projectiles) {
		//生きている敵の弾だけが対象（プレイヤーの弾・もう消えた弾は触らない）
		if (!projectile.isAlive || !projectile.isEnemyOwned) {
			continue;
		}

		//消すかどうかは呼ぶ側の条件で決める
		if (!shouldDeactivate(projectile)) {
			continue;
		}

		//一覧から取り除かず、生存フラグを下ろす（他の弾の住所を変えないため）
		projectile.isAlive = false;
		deactivated.push_back(projectile);
	}

	return deactivated;
}
