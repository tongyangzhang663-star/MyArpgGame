#pragma once

#include "CoreMinimal.h"
#include "TrainBaseEnemy.h"
#include "TrainEnemies.generated.h"

/** 小怪（薄子类）：默认定义 UTrainMobDefinition，行为后续通过 AI/技能扩展。 */
UCLASS()
class TRAIN_API ATrainMob : public ATrainBaseEnemy
{
	GENERATED_BODY()
public:
	ATrainMob();
};

/** Boss（薄子类）：默认定义 UTrainBossDefinition，行为后续通过 AI/技能扩展。 */
UCLASS()
class TRAIN_API ATrainBoss : public ATrainBaseEnemy
{
	GENERATED_BODY()
public:
	ATrainBoss();
};
