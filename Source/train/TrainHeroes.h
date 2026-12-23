#pragma once

#include "CoreMinimal.h"
#include "TrainBaseHero.h"
#include "TrainHeroes.generated.h"

/** 具体英雄（薄子类）：只指定定义资产，数值/资源/能力列表从定义读取。 */
UCLASS()
class TRAIN_API ATrainHero01 : public ATrainBaseHero
{
	GENERATED_BODY()
public:
	ATrainHero01();
};

UCLASS()
class TRAIN_API ATrainHero02 : public ATrainBaseHero
{
	GENERATED_BODY()
public:
	ATrainHero02();
};
