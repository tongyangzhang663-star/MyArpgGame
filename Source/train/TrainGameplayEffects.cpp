#include "TrainGameplayEffects.h"
#include "TrainAttributeSet.h"
#include "TrainCombatConfig.h"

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
	Modifier.ModifierMagnitude = FGameplayEffectModifierMagnitude(FScalableFloat(-TrainCombatConfig::DodgeStaminaCost));
	Modifiers.Add(Modifier);
}

UTrainQCooldownEffect::UTrainQCooldownEffect()
{
	DurationPolicy = EGameplayEffectDurationType::HasDuration;
	DurationMagnitude = FGameplayEffectModifierMagnitude(FScalableFloat(TrainCombatConfig::QCooldown));
}

UTrainDodgeAttackStateEffect::UTrainDodgeAttackStateEffect()
{
	DurationPolicy = EGameplayEffectDurationType::HasDuration;
	DurationMagnitude = FGameplayEffectModifierMagnitude(FScalableFloat(TrainCombatConfig::EnhancedDuration));
}

UTrainInvincibleEffect::UTrainInvincibleEffect()
{
	DurationPolicy = EGameplayEffectDurationType::HasDuration;
	DurationMagnitude = FGameplayEffectModifierMagnitude(FScalableFloat(TrainCombatConfig::InvincibilityDuration));
}
