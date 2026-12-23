#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "GameplayTagContainer.h"
#include "GameplayEffectTypes.h"
#include "TrainCombatLibrary.generated.h"

class UAbilitySystemComponent;
class UGameplayEffect;

/**
 * 统一战斗管线：伤害/治疗通过 GAS GE 结算，日志与飘字由 GameState 统一广播，
 * 角色之间不直接互调（英雄/敌人只与 ASC 与目标 ASC 交互）。
 */
UCLASS()
class TRAIN_API UTrainCombatLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** 对目标 ASC 施加即时伤害 GE（SetByCaller "Damage" = -Amount），并广播日志/飘字与死亡判定。 */
	static bool ApplyDamage(UAbilitySystemComponent* SourceASC, UAbilitySystemComponent* TargetASC, float Amount, FGameplayTag DamageType);

	/** 对自身施加一个即时/持续 GE（如冷却、状态、无敌帧）。 */
	static FActiveGameplayEffectHandle ApplyEffectToSelf(UAbilitySystemComponent* ASC, TSubclassOf<UGameplayEffect> EffectClass, UObject* SourceObject = nullptr);

	static float GetEffectTimeRemaining(UAbilitySystemComponent* ASC, TSubclassOf<UGameplayEffect> EffectClass);
	static bool HasActiveEffect(UAbilitySystemComponent* ASC, TSubclassOf<UGameplayEffect> EffectClass);
};
