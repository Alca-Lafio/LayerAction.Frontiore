#pragma once
#include <memory>          //std::unique_ptr（CreateClearCondition() の戻り値）を使うために必要
#include <vector>          //std::vector（敵の一覧の参照）を使うために必要
#include "StageSettings.h" //ClearConditionType を使うために必要

class EnemyActor; //前方宣言（敵の一覧を参照で受け取るだけなので、EnemyActor.h を巻き込まない）

//【第15週-M0】クリア条件の判定に渡す情報
//★派生クラスが StageData の中身を直接触らないよう、判定に必要な物だけをここに詰めて渡す★
//将来「一定時間生存」を足す時は、ここに「生存エリアにいるか」「経過時間」を足すだけで済む
struct ClearConditionContext {
	const std::vector<EnemyActor>& enemies; //敵の一覧（StageData::vecEnemy_TestList）
	bool isTouchingGoal = false;            //今フレーム、ゴールに触れたか（StageData::FixedUpdate() で計算する）
};

//【第15週-M0】クリア条件（基底クラス）
//種類ごとの中身は派生クラスが書く。StageData は種類を知らず、「満たされたか」を聞くだけ（演出コマンド EffectCommand と同じ形）
//★一度満たしたら、Reset()（やり直し）まで満たされたままにする★
//新しい種類を足す時に触るのは、ClearConditionType（StageSettings.h）・派生クラス・CreateClearCondition() の3か所だけ
class ClearCondition
{
public:
	//★デストラクタは virtual にする★（基底クラスのポインタで消した時に、派生クラスの後片付けも呼ばれるように）
	virtual ~ClearCondition() = default;

	//毎フレーム呼ぶ（敵・プレイヤーの更新が終わった後）。満たしたかを覚える
	virtual void Update(const ClearConditionContext& context) = 0;

	//満たされたか
	virtual bool IsSatisfied(void) const = 0;

	//やり直しの時に、覚えたことを消す
	virtual void Reset(void) = 0;

	//この条件の種類（ログ・確認用）
	virtual ClearConditionType GetType(void) const = 0;
};

//【第15週-M0】ゴール到達：一度ゴールに触れたら満たされたまま
//C++の補足：final は「このクラスをさらに継承させない」印
class GoalReachCondition final : public ClearCondition
{
public:
	void Update(const ClearConditionContext& context) override;
	bool IsSatisfied(void) const override { return m_hasReachedGoal; }
	void Reset(void) override { m_hasReachedGoal = false; }
	ClearConditionType GetType(void) const override { return ClearConditionType::GoalReach; }

private:
	bool m_hasReachedGoal = false; //一度でもゴールに触れたか
};

//【第15週-M0】敵全滅：今までの StageData::IsCleared() の中身そのもの
//（敵が0体なら満たさない。1体でも IsGone() でない敵がいれば満たさない）。一度満たしたら満たされたまま
class DefeatAllEnemiesCondition final : public ClearCondition
{
public:
	void Update(const ClearConditionContext& context) override;
	bool IsSatisfied(void) const override { return m_isSatisfied; }
	void Reset(void) override { m_isSatisfied = false; }
	ClearConditionType GetType(void) const override { return ClearConditionType::DefeatAllEnemies; }

	//今の敵の一覧で、全滅しているか（今までの IsCleared() と同じ判定。覚えた値は使わない）
	static bool AreAllEnemiesGone(const std::vector<EnemyActor>& enemies);

private:
	bool m_isSatisfied = false; //一度でも全滅したか
};

//【第15週-M0】種類から実体を作る（知らない値なら敵全滅を作ってログを出す）
//★新しい種類を足したら、ここ（ClearCondition.cpp）に1行足す★
std::unique_ptr<ClearCondition> CreateClearCondition(ClearConditionType type);
