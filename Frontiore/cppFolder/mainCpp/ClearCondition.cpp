#include "../../headerFolder/mainHeader/ClearCondition.h"

#include "../../headerFolder/mainHeader/EnemyActor.h" //EnemyActor::IsGone() を使うために必要
#include "../../headerFolder/System/ConsoleLogger.h"   //ログ出力に使う

//========================================
//【第15週-M0】ゴール到達
//========================================

void GoalReachCondition::Update(const ClearConditionContext& context) {
	//今フレーム触れていれば、以後はずっと満たされたまま（離れても戻さない）
	if (context.isTouchingGoal) {
		m_hasReachedGoal = true;
	}
}

//========================================
//【第15週-M0】敵全滅
//========================================

bool DefeatAllEnemiesCondition::AreAllEnemiesGone(const std::vector<EnemyActor>& enemies) {
	//★中身は今までの StageData::IsCleared() と同じ★（結果を変えないこと。ピラー④）

	//敵が1体もいないステージは、クリア判定の対象外として扱う（本来は起きない想定だが、安全のためfalseにしておく）
	if (enemies.empty()) {
		return false;
	}

	//1体でも「撃破も退場もしていない敵」がいたら、クリアではない
	//【AL-2 敵基盤1】撃破だけでなく、落下による退場も「いなくなった」として数える
	for (const EnemyActor& enemy : enemies) {
		if (!enemy.IsGone()) {
			return false;
		}
	}

	//ここまで来た＝全員撃破または退場済み
	return true;
}

void DefeatAllEnemiesCondition::Update(const ClearConditionContext& context) {
	//一度満たしたら、やり直しまで満たされたまま
	if (m_isSatisfied) {
		return;
	}
	m_isSatisfied = AreAllEnemiesGone(context.enemies);
}

//========================================
//【第15週-M0】種類から実体を作る
//========================================

std::unique_ptr<ClearCondition> CreateClearCondition(ClearConditionType type) {
	//C++の補足：std::make_unique<T>() は「T を new して、持ち主が1人だけのポインタに包む」関数
	//★種類を足したら、ここに case を1つ足す★
	switch (type) {
	case ClearConditionType::GoalReach:
		return std::make_unique<GoalReachCondition>();
	case ClearConditionType::DefeatAllEnemies:
		return std::make_unique<DefeatAllEnemiesCondition>();
	default:
		break;
	}

	//知らない値（壊れたファイル等）：敵全滅として扱う（v5以下と同じ遊び方になる）
	ConsoleLogger::LogF("[ClearCondition] 知らないクリア条件の種類です（番号={}）。敵全滅として扱います", static_cast<int>(type));
	return std::make_unique<DefeatAllEnemiesCondition>();
}
