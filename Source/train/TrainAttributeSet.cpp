#include "TrainAttributeSet.h"
#include "Net/UnrealNetwork.h"
#include "GameplayEffectExtension.h"

// S2：属性集构造不再引用 TrainCombatConfig；服务器在初始化时按 CSV 数据设置具体数值。

// ================= UTrainVitalAttributeSet =================

UTrainVitalAttributeSet::UTrainVitalAttributeSet()
{
	InitHealth(1.f);
	InitMaxHealth(1.f);
}

void UTrainVitalAttributeSet::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME_CONDITION_NOTIFY(UTrainVitalAttributeSet, Health, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UTrainVitalAttributeSet, MaxHealth, COND_None, REPNOTIFY_Always);
}

void UTrainVitalAttributeSet::PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue)
{
	Super::PreAttributeChange(Attribute, NewValue);

	if (Attribute == GetHealthAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.f, GetMaxHealth());
	}
}

void UTrainVitalAttributeSet::PreAttributeBaseChange(const FGameplayAttribute& Attribute, float& NewValue) const
{
	Super::PreAttributeBaseChange(Attribute, NewValue);

	if (Attribute == GetHealthAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.f, GetMaxHealth());
	}
}

void UTrainVitalAttributeSet::PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data)
{
	Super::PostGameplayEffectExecute(Data);

	if (Data.EvaluatedData.Attribute == GetHealthAttribute())
	{
		SetHealth(FMath::Clamp(GetHealth(), 0.f, GetMaxHealth()));
	}
}

void UTrainVitalAttributeSet::OnRep_Health(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UTrainVitalAttributeSet, Health, OldValue);
}

void UTrainVitalAttributeSet::OnRep_MaxHealth(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UTrainVitalAttributeSet, MaxHealth, OldValue);
}

// ================= UTrainHeroAttributeSet =================

UTrainHeroAttributeSet::UTrainHeroAttributeSet()
{
	InitStamina(0.f);
	InitMaxStamina(0.f);
	// S5 面板属性默认值：未养成时与 S4 一致（Attack 100，其余 0）。
	InitHealingPower(0.f);
	InitAttack(100.f);
	InitDefense(0.f);
	InitCritRate(0.f);
	InitCritDamage(0.f);
	InitPhysicalBonus(0.f);
	InitFireBonus(0.f);
	InitIceBonus(0.f);
	InitLightningBonus(0.f);
	InitFollowUpRate(0.f);
	InitValor(0.f);
	InitBasicAttackBonus(0.f);
	InitSkillDamageBonus(0.f);
	InitUltimateDamageBonus(0.f);
	InitAllDamageBonus(0.f);
	InitBreakEfficiency(0.f);
	InitBreakPower(0.f);
	InitCooldownReduction(0.f);
}

void UTrainHeroAttributeSet::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME_CONDITION_NOTIFY(UTrainHeroAttributeSet, Stamina, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UTrainHeroAttributeSet, MaxStamina, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UTrainHeroAttributeSet, HealingPower, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UTrainHeroAttributeSet, Attack, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UTrainHeroAttributeSet, Defense, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UTrainHeroAttributeSet, CritRate, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UTrainHeroAttributeSet, CritDamage, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UTrainHeroAttributeSet, PhysicalBonus, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UTrainHeroAttributeSet, FireBonus, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UTrainHeroAttributeSet, IceBonus, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UTrainHeroAttributeSet, LightningBonus, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UTrainHeroAttributeSet, FollowUpRate, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UTrainHeroAttributeSet, Valor, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UTrainHeroAttributeSet, BasicAttackBonus, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UTrainHeroAttributeSet, SkillDamageBonus, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UTrainHeroAttributeSet, UltimateDamageBonus, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UTrainHeroAttributeSet, AllDamageBonus, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UTrainHeroAttributeSet, BreakEfficiency, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UTrainHeroAttributeSet, BreakPower, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UTrainHeroAttributeSet, CooldownReduction, COND_None, REPNOTIFY_Always);
}

void UTrainHeroAttributeSet::PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue)
{
	Super::PreAttributeChange(Attribute, NewValue);

	if (Attribute == GetStaminaAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.f, GetMaxStamina());
	}
}

void UTrainHeroAttributeSet::PreAttributeBaseChange(const FGameplayAttribute& Attribute, float& NewValue) const
{
	Super::PreAttributeBaseChange(Attribute, NewValue);

	if (Attribute == GetStaminaAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.f, GetMaxStamina());
	}
}

void UTrainHeroAttributeSet::PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data)
{
	Super::PostGameplayEffectExecute(Data);

	if (Data.EvaluatedData.Attribute == GetStaminaAttribute())
	{
		SetStamina(FMath::Clamp(GetStamina(), 0.f, GetMaxStamina()));
	}
}

void UTrainHeroAttributeSet::OnRep_Stamina(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UTrainHeroAttributeSet, Stamina, OldValue);
}

void UTrainHeroAttributeSet::OnRep_MaxStamina(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UTrainHeroAttributeSet, MaxStamina, OldValue);
}

void UTrainHeroAttributeSet::OnRep_HealingPower(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UTrainHeroAttributeSet, HealingPower, OldValue);
}

#define TRAIN_DEFINE_HERO_REPNOTIFY(AttrName) \
	void UTrainHeroAttributeSet::OnRep_##AttrName(const FGameplayAttributeData& OldValue) \
	{ \
		GAMEPLAYATTRIBUTE_REPNOTIFY(UTrainHeroAttributeSet, AttrName, OldValue); \
	}

TRAIN_DEFINE_HERO_REPNOTIFY(Attack)
TRAIN_DEFINE_HERO_REPNOTIFY(Defense)
TRAIN_DEFINE_HERO_REPNOTIFY(CritRate)
TRAIN_DEFINE_HERO_REPNOTIFY(CritDamage)
TRAIN_DEFINE_HERO_REPNOTIFY(PhysicalBonus)
TRAIN_DEFINE_HERO_REPNOTIFY(FireBonus)
TRAIN_DEFINE_HERO_REPNOTIFY(IceBonus)
TRAIN_DEFINE_HERO_REPNOTIFY(LightningBonus)
TRAIN_DEFINE_HERO_REPNOTIFY(FollowUpRate)
TRAIN_DEFINE_HERO_REPNOTIFY(Valor)
TRAIN_DEFINE_HERO_REPNOTIFY(BasicAttackBonus)
TRAIN_DEFINE_HERO_REPNOTIFY(SkillDamageBonus)
TRAIN_DEFINE_HERO_REPNOTIFY(UltimateDamageBonus)
TRAIN_DEFINE_HERO_REPNOTIFY(AllDamageBonus)
TRAIN_DEFINE_HERO_REPNOTIFY(BreakEfficiency)
TRAIN_DEFINE_HERO_REPNOTIFY(BreakPower)
TRAIN_DEFINE_HERO_REPNOTIFY(CooldownReduction)

#undef TRAIN_DEFINE_HERO_REPNOTIFY
