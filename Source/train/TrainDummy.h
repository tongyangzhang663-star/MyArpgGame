#pragma once

#include "CoreMinimal.h"
#include "TrainBaseEnemy.h"
#include "TrainDummy.generated.h"

/**
 * S1 训练假人（ATrainBaseEnemy 的测试子类）：
 * 原地不动，范围 3 m 内存在存活英雄时每 5 s 发起一次 1 s 前摇横扫；
 * 命中前若英雄处于无敌帧则视为闪避成功（不扣血），否则造成 50 伤害。
 * 血量归零 2 s 后原地重置。逻辑完全在服务器执行，状态复制给客户端。
 */
UCLASS()
class TRAIN_API ATrainDummy : public ATrainBaseEnemy
{
	GENERATED_BODY()

public:
	ATrainDummy();

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void TickBehavior(float DeltaSeconds) override;
	virtual void OnEnemyReset() override;

private:
	void DrawWindupCircle() const;
	void ResolveSweep();
	void ApplyDamageToHero(class ATrainBaseHero* Hero);

	float NextSweepTime = -1.f;
	float WindupEndTime = -1.f;
};
