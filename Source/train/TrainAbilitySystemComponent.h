#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemComponent.h"
#include "TrainAbilitySystemComponent.generated.h"

/** 项目统一的 ASC 子类：玩家（PlayerState）与敌人共用。 */
UCLASS()
class TRAIN_API UTrainAbilitySystemComponent : public UAbilitySystemComponent
{
	GENERATED_BODY()

public:
	UTrainAbilitySystemComponent();
};
