#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "GameplayTagContainer.h"
#include "GameplayEffectTypes.h"
#include "TrainCombatLibrary.generated.h"

class UAbilitySystemComponent;
class UGameplayEffect;
class ATrainBaseCharacter;
class ATrainBaseEnemy;
class ATrainBaseHero;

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

	/** 对自身施加一个即时/持续 GE（如冷却、状态、无敌帧）。SetByCaller 参数由调用方从数据表取值传入。 */
	static FActiveGameplayEffectHandle ApplyEffectToSelf(UAbilitySystemComponent* ASC, TSubclassOf<UGameplayEffect> EffectClass, UObject* SourceObject = nullptr, FName SetByCallerName = NAME_None, float SetByCallerValue = 0.f);

	static float GetEffectTimeRemaining(UAbilitySystemComponent* ASC, TSubclassOf<UGameplayEffect> EffectClass);
	static bool HasActiveEffect(UAbilitySystemComponent* ASC, TSubclassOf<UGameplayEffect> EffectClass);

	// ---- S4：定位增益 / 装等修正 / 敌人攻击（含无敌帧闪避判定） ----
	/** 攻击者到目标的敌人攻击：目标处于无敌帧时判定闪避成功（NotifyDodgeSuccess）且不造成伤害。 */
	static bool ApplyEnemyAttackToCharacter(ATrainBaseCharacter* SourceChar, ATrainBaseCharacter* TargetChar, float Amount, FGameplayTag DamageType);
	static bool ApplyEnemyAttack(ATrainBaseEnemy* SourceEnemy, ATrainBaseCharacter* TargetChar, float Amount, FGameplayTag DamageType);

	/** 按 Roles.csv 查询某定位的 EffectStat 数值（如 BreakPower/BreakEfficiency/HealingPower）。 */
	static float GetRoleBonus(const UObject* Context, const FString& RoleId, FName EffectStat);
	/** 英雄当前定位的某项增益（来自其 PlayerState.RoleId）。 */
	static float GetHeroRoleBonus(const ATrainBaseHero* Hero, FName EffectStat);

	/** S4：玩家与 Boss 之间的荣耀装等修正（bPlayerToBoss=true 为玩家打 Boss 的乘区）。 */
	static float GetGloryDamageMultiplier(const ATrainBaseHero* Hero, bool bPlayerToBoss);

	/** S4：伤害类型对应的技能基础削韧（Skills.csv ToughnessDamage，0 表示不削韧）。 */
	static float GetSkillToughnessDamage(const UObject* Context, FGameplayTag DamageType);

	/** S4：队伍中是否存在存活真人对抗定位（+0.20 削韧效率）。 */
	static float GetTeamBreakEfficiency(const UObject* WorldContextObject, const ATrainBaseHero* SourceHero);
};
