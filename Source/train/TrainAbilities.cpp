#include "TrainAbilities.h"
#include "TrainBaseHero.h"
#include "TrainGameplayEffects.h"
#include "TrainGameplayTags.h"

namespace
{
	ATrainBaseHero* GetTrainHero(const UGameplayAbility* Ability, const FGameplayAbilityActorInfo* ActorInfo)
	{
		if (!ActorInfo)
		{
			return nullptr;
		}
		return Cast<ATrainBaseHero>(ActorInfo->AvatarActor.Get());
	}
}

UTrainBasicAttackAbility::UTrainBasicAttackAbility()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;
	CooldownGameplayEffectClass = nullptr;
	FGameplayTagContainer Tags;
	Tags.AddTag(TrainGameplayTags::Ability_BasicAttack);
	SetAssetTags(Tags);
}

void UTrainBasicAttackAbility::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	if (ATrainBaseHero* Hero = GetTrainHero(this, ActorInfo))
	{
		Hero->ExecuteBasicAttack();
	}

	EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
}

UTrainQSkillAbility::UTrainQSkillAbility()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;
	// 冷却由服务器在命中后手动施加 UTrainQCooldownEffect；空按/超距/落空不进入冷却。
	FGameplayTagContainer Tags;
	Tags.AddTag(TrainGameplayTags::Ability_QSkill);
	SetAssetTags(Tags);
}

void UTrainQSkillAbility::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	if (ATrainBaseHero* Hero = GetTrainHero(this, ActorInfo))
	{
		Hero->ExecuteQSkill();
	}

	EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
}

UTrainDodgeAbility::UTrainDodgeAbility()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;
	// 耐力消耗由 ExecuteDodge 以 SetByCaller 施加（数值来自数据表），不通过 CostGameplayEffectClass 自动施加。
	FGameplayTagContainer Tags;
	Tags.AddTag(TrainGameplayTags::Ability_Dodge);
	SetAssetTags(Tags);
}

void UTrainDodgeAbility::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	if (ATrainBaseHero* Hero = GetTrainHero(this, ActorInfo))
	{
		Hero->ExecuteDodge();
	}

	EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
}
