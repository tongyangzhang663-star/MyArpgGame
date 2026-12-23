#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "TrainAbilities.generated.h"

/** 普攻：服务器执行，0.6 s 冷却。 */
UCLASS()
class TRAIN_API UTrainBasicAttackAbility : public UGameplayAbility
{
	GENERATED_BODY()
public:
	UTrainBasicAttackAbility();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
};

/** Q 技能：服务器执行，6 s 冷却。 */
UCLASS()
class TRAIN_API UTrainQSkillAbility : public UGameplayAbility
{
	GENERATED_BODY()
public:
	UTrainQSkillAbility();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
};

/** 闪避：服务器执行，消耗 25 耐力，触发 0.3 s 无敌帧。 */
UCLASS()
class TRAIN_API UTrainDodgeAbility : public UGameplayAbility
{
	GENERATED_BODY()
public:
	UTrainDodgeAbility();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
};
