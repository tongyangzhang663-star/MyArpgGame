#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "Templates/SubclassOf.h"
#include "TrainAbilityComponent.generated.h"

class UGameplayAbility;
class ATrainBaseCharacter;
class ATrainPlayerState;

/**
 * 英雄与敌人共用的战斗能力驱动组件（图中 abilitycomponent）。
 * 职责：按定义授予能力、把输入/AI 意图按标签激活为 GAS 能力、管理技能等级（英雄通过它升级技能）。
 * 边界：不存属性/战斗状态（唯一真相在 ASC），不复制自身战斗数据，不替代 GA/GE。
 */
UCLASS(ClassGroup = (Train), meta = (BlueprintSpawnableComponent))
class TRAIN_API UTrainAbilityComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UTrainAbilityComponent();

	/** 服务器：按定义授予能力（已授予的会跳过，可重复调用）。 */
	void GrantAbilities(const TArray<TSubclassOf<UGameplayAbility>>& AbilityClasses, ATrainPlayerState* InPlayerState = nullptr);

	/** 按能力标签激活对应 GAS 能力。 */
	bool ActivateAbilityByTag(FGameplayTag AbilityTag) const;

	/** 按能力标签查找对应的能力类。 */
	TSubclassOf<UGameplayAbility> FindAbilityClass(FGameplayTag AbilityTag) const;

	/** 服务器：英雄通过组件升级技能（更新 PlayerState 等级并同步 GAS Spec 等级）。 */
	bool UpgradeAbility(FGameplayTag AbilityTag);

	int32 GetAbilityLevel(FGameplayTag AbilityTag) const;

private:
	ATrainBaseCharacter* GetOwnerCharacter() const;
	class UAbilitySystemComponent* GetASC() const;

	UPROPERTY()
	TMap<FGameplayTag, TSubclassOf<UGameplayAbility>> AbilityClassesByTag;

	UPROPERTY()
	TObjectPtr<ATrainPlayerState> PlayerState;
};
