#include "TrainGameplayEffects.h"
#include "TrainAttributeSet.h"

// S2：GE 自身不再硬编码数值；伤害/消耗/持续时长均由应用方通过 SetByCaller 传入（数据来自 Content/Data/Tables）。

UTrainDamageGameplayEffect::UTrainDamageGameplayEffect()
{
	DurationPolicy = EGameplayEffectDurationType::Instant;

	FGameplayModifierInfo Modifier;
	Modifier.Attribute = UTrainVitalAttributeSet::GetHealthAttribute();
	Modifier.ModifierOp = EGameplayModOp::Additive;
	FSetByCallerFloat SetByCaller;
	SetByCaller.DataName = TEXT("Damage");
	Modifier.ModifierMagnitude = FGameplayEffectModifierMagnitude(SetByCaller);
	Modifiers.Add(Modifier);
}

UTrainDodgeCostEffect::UTrainDodgeCostEffect()
{
	DurationPolicy = EGameplayEffectDurationType::Instant;

	FGameplayModifierInfo Modifier;
	Modifier.Attribute = UTrainHeroAttributeSet::GetStaminaAttribute();
	Modifier.ModifierOp = EGameplayModOp::Additive;
	FSetByCallerFloat SetByCaller;
	SetByCaller.DataName = TEXT("StaminaCost");
	Modifier.ModifierMagnitude = FGameplayEffectModifierMagnitude(SetByCaller);
	Modifiers.Add(Modifier);
}

UTrainQCooldownEffect::UTrainQCooldownEffect()
{
	DurationPolicy = EGameplayEffectDurationType::HasDuration;
	FSetByCallerFloat SetByCaller;
	SetByCaller.DataName = TEXT("Duration");
	DurationMagnitude = FGameplayEffectModifierMagnitude(SetByCaller);
}

UTrainDodgeAttackStateEffect::UTrainDodgeAttackStateEffect()
{
	DurationPolicy = EGameplayEffectDurationType::HasDuration;
	FSetByCallerFloat SetByCaller;
	SetByCaller.DataName = TEXT("Duration");
	DurationMagnitude = FGameplayEffectModifierMagnitude(SetByCaller);
}

UTrainInvincibleEffect::UTrainInvincibleEffect()
{
	DurationPolicy = EGameplayEffectDurationType::HasDuration;
	FSetByCallerFloat SetByCaller;
	SetByCaller.DataName = TEXT("Duration");
	DurationMagnitude = FGameplayEffectModifierMagnitude(SetByCaller);
}

UTrainGrowthStatsEffect::UTrainGrowthStatsEffect()
{
	// S5：19 项面板属性聚合 GE；DataName 与 Attributes.csv 的 AttributeId 一致。
	DurationPolicy = EGameplayEffectDurationType::Infinite;

	auto AddOverride = [this](const FGameplayAttribute& Attribute, const TCHAR* DataName)
	{
		FGameplayModifierInfo Modifier;
		Modifier.Attribute = Attribute;
		Modifier.ModifierOp = EGameplayModOp::Override;
		FSetByCallerFloat SetByCaller;
		SetByCaller.DataName = FName(DataName);
		Modifier.ModifierMagnitude = FGameplayEffectModifierMagnitude(SetByCaller);
		Modifiers.Add(Modifier);
	};

	AddOverride(UTrainVitalAttributeSet::GetMaxHealthAttribute(), TEXT("MaxHealth"));
	AddOverride(UTrainHeroAttributeSet::GetAttackAttribute(), TEXT("Attack"));
	AddOverride(UTrainHeroAttributeSet::GetDefenseAttribute(), TEXT("Defense"));
	AddOverride(UTrainHeroAttributeSet::GetCritRateAttribute(), TEXT("CritRate"));
	AddOverride(UTrainHeroAttributeSet::GetCritDamageAttribute(), TEXT("CritDamage"));
	AddOverride(UTrainHeroAttributeSet::GetPhysicalBonusAttribute(), TEXT("PhysicalBonus"));
	AddOverride(UTrainHeroAttributeSet::GetFireBonusAttribute(), TEXT("FireBonus"));
	AddOverride(UTrainHeroAttributeSet::GetIceBonusAttribute(), TEXT("IceBonus"));
	AddOverride(UTrainHeroAttributeSet::GetLightningBonusAttribute(), TEXT("LightningBonus"));
	AddOverride(UTrainHeroAttributeSet::GetFollowUpRateAttribute(), TEXT("FollowUpRate"));
	AddOverride(UTrainHeroAttributeSet::GetValorAttribute(), TEXT("Valor"));
	AddOverride(UTrainHeroAttributeSet::GetBasicAttackBonusAttribute(), TEXT("BasicAttackBonus"));
	AddOverride(UTrainHeroAttributeSet::GetSkillDamageBonusAttribute(), TEXT("SkillDamageBonus"));
	AddOverride(UTrainHeroAttributeSet::GetUltimateDamageBonusAttribute(), TEXT("UltimateDamageBonus"));
	AddOverride(UTrainHeroAttributeSet::GetAllDamageBonusAttribute(), TEXT("AllDamageBonus"));
	AddOverride(UTrainHeroAttributeSet::GetBreakEfficiencyAttribute(), TEXT("BreakEfficiency"));
	AddOverride(UTrainHeroAttributeSet::GetBreakPowerAttribute(), TEXT("BreakPower"));
	AddOverride(UTrainHeroAttributeSet::GetCooldownReductionAttribute(), TEXT("CooldownReduction"));
	AddOverride(UTrainHeroAttributeSet::GetHealingPowerAttribute(), TEXT("HealingPower"));
}
