#pragma once

#include "CoreMinimal.h"
#include "AttributeSet.h"
#include "AbilitySystemComponent.h"
#include "TrainAttributeSet.generated.h"

#define TRAIN_ATTRIBUTE_ACCESSORS(ClassName, PropertyName) \
	GAMEPLAYATTRIBUTE_PROPERTY_GETTER(ClassName, PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_GETTER(PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_SETTER(PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_INITTER(PropertyName)

/** 通用生命属性：英雄（挂在 PlayerState）与敌人（挂在自身）共用。 */
UCLASS()
class TRAIN_API UTrainVitalAttributeSet : public UAttributeSet
{
	GENERATED_BODY()

public:
	UTrainVitalAttributeSet();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue) override;
	virtual void PreAttributeBaseChange(const FGameplayAttribute& Attribute, float& NewValue) const override;
	virtual void PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data) override;

	UPROPERTY(BlueprintReadOnly, Category = "Train|Attributes", ReplicatedUsing = OnRep_Health)
	FGameplayAttributeData Health;
	ATTRIBUTE_ACCESSORS_BASIC(UTrainVitalAttributeSet, Health)

	UPROPERTY(BlueprintReadOnly, Category = "Train|Attributes", ReplicatedUsing = OnRep_MaxHealth)
	FGameplayAttributeData MaxHealth;
	ATTRIBUTE_ACCESSORS_BASIC(UTrainVitalAttributeSet, MaxHealth)

protected:
	UFUNCTION()
	void OnRep_Health(const FGameplayAttributeData& OldValue);

	UFUNCTION()
	void OnRep_MaxHealth(const FGameplayAttributeData& OldValue);
};

/** 英雄属性：耐力 + S5 面板 18 项面板属性（MaxHealth 位于 Vital 集），挂在玩家 PlayerState。 */
UCLASS()
class TRAIN_API UTrainHeroAttributeSet : public UAttributeSet
{
	GENERATED_BODY()

public:
	UTrainHeroAttributeSet();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue) override;
	virtual void PreAttributeBaseChange(const FGameplayAttribute& Attribute, float& NewValue) const override;
	virtual void PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data) override;

	UPROPERTY(BlueprintReadOnly, Category = "Train|Attributes", ReplicatedUsing = OnRep_Stamina)
	FGameplayAttributeData Stamina;
	ATTRIBUTE_ACCESSORS_BASIC(UTrainHeroAttributeSet, Stamina)

	UPROPERTY(BlueprintReadOnly, Category = "Train|Attributes", ReplicatedUsing = OnRep_MaxStamina)
	FGameplayAttributeData MaxStamina;
	ATTRIBUTE_ACCESSORS_BASIC(UTrainHeroAttributeSet, MaxStamina)

	/** S5：面板治疗强度（不含定位增益；定位在战斗结算叠加）。 */
	UPROPERTY(BlueprintReadOnly, Category = "Train|Attributes", ReplicatedUsing = OnRep_HealingPower)
	FGameplayAttributeData HealingPower;
	ATTRIBUTE_ACCESSORS_BASIC(UTrainHeroAttributeSet, HealingPower)

	UPROPERTY(BlueprintReadOnly, Category = "Train|Attributes", ReplicatedUsing = OnRep_Attack)
	FGameplayAttributeData Attack;
	ATTRIBUTE_ACCESSORS_BASIC(UTrainHeroAttributeSet, Attack)

	UPROPERTY(BlueprintReadOnly, Category = "Train|Attributes", ReplicatedUsing = OnRep_Defense)
	FGameplayAttributeData Defense;
	ATTRIBUTE_ACCESSORS_BASIC(UTrainHeroAttributeSet, Defense)

	UPROPERTY(BlueprintReadOnly, Category = "Train|Attributes", ReplicatedUsing = OnRep_CritRate)
	FGameplayAttributeData CritRate;
	ATTRIBUTE_ACCESSORS_BASIC(UTrainHeroAttributeSet, CritRate)

	UPROPERTY(BlueprintReadOnly, Category = "Train|Attributes", ReplicatedUsing = OnRep_CritDamage)
	FGameplayAttributeData CritDamage;
	ATTRIBUTE_ACCESSORS_BASIC(UTrainHeroAttributeSet, CritDamage)

	UPROPERTY(BlueprintReadOnly, Category = "Train|Attributes", ReplicatedUsing = OnRep_PhysicalBonus)
	FGameplayAttributeData PhysicalBonus;
	ATTRIBUTE_ACCESSORS_BASIC(UTrainHeroAttributeSet, PhysicalBonus)

	UPROPERTY(BlueprintReadOnly, Category = "Train|Attributes", ReplicatedUsing = OnRep_FireBonus)
	FGameplayAttributeData FireBonus;
	ATTRIBUTE_ACCESSORS_BASIC(UTrainHeroAttributeSet, FireBonus)

	UPROPERTY(BlueprintReadOnly, Category = "Train|Attributes", ReplicatedUsing = OnRep_IceBonus)
	FGameplayAttributeData IceBonus;
	ATTRIBUTE_ACCESSORS_BASIC(UTrainHeroAttributeSet, IceBonus)

	UPROPERTY(BlueprintReadOnly, Category = "Train|Attributes", ReplicatedUsing = OnRep_LightningBonus)
	FGameplayAttributeData LightningBonus;
	ATTRIBUTE_ACCESSORS_BASIC(UTrainHeroAttributeSet, LightningBonus)

	UPROPERTY(BlueprintReadOnly, Category = "Train|Attributes", ReplicatedUsing = OnRep_FollowUpRate)
	FGameplayAttributeData FollowUpRate;
	ATTRIBUTE_ACCESSORS_BASIC(UTrainHeroAttributeSet, FollowUpRate)

	UPROPERTY(BlueprintReadOnly, Category = "Train|Attributes", ReplicatedUsing = OnRep_Valor)
	FGameplayAttributeData Valor;
	ATTRIBUTE_ACCESSORS_BASIC(UTrainHeroAttributeSet, Valor)

	UPROPERTY(BlueprintReadOnly, Category = "Train|Attributes", ReplicatedUsing = OnRep_BasicAttackBonus)
	FGameplayAttributeData BasicAttackBonus;
	ATTRIBUTE_ACCESSORS_BASIC(UTrainHeroAttributeSet, BasicAttackBonus)

	UPROPERTY(BlueprintReadOnly, Category = "Train|Attributes", ReplicatedUsing = OnRep_SkillDamageBonus)
	FGameplayAttributeData SkillDamageBonus;
	ATTRIBUTE_ACCESSORS_BASIC(UTrainHeroAttributeSet, SkillDamageBonus)

	UPROPERTY(BlueprintReadOnly, Category = "Train|Attributes", ReplicatedUsing = OnRep_UltimateDamageBonus)
	FGameplayAttributeData UltimateDamageBonus;
	ATTRIBUTE_ACCESSORS_BASIC(UTrainHeroAttributeSet, UltimateDamageBonus)

	UPROPERTY(BlueprintReadOnly, Category = "Train|Attributes", ReplicatedUsing = OnRep_AllDamageBonus)
	FGameplayAttributeData AllDamageBonus;
	ATTRIBUTE_ACCESSORS_BASIC(UTrainHeroAttributeSet, AllDamageBonus)

	UPROPERTY(BlueprintReadOnly, Category = "Train|Attributes", ReplicatedUsing = OnRep_BreakEfficiency)
	FGameplayAttributeData BreakEfficiency;
	ATTRIBUTE_ACCESSORS_BASIC(UTrainHeroAttributeSet, BreakEfficiency)

	UPROPERTY(BlueprintReadOnly, Category = "Train|Attributes", ReplicatedUsing = OnRep_BreakPower)
	FGameplayAttributeData BreakPower;
	ATTRIBUTE_ACCESSORS_BASIC(UTrainHeroAttributeSet, BreakPower)

	UPROPERTY(BlueprintReadOnly, Category = "Train|Attributes", ReplicatedUsing = OnRep_CooldownReduction)
	FGameplayAttributeData CooldownReduction;
	ATTRIBUTE_ACCESSORS_BASIC(UTrainHeroAttributeSet, CooldownReduction)

protected:
	UFUNCTION()
	void OnRep_Stamina(const FGameplayAttributeData& OldValue);

	UFUNCTION()
	void OnRep_MaxStamina(const FGameplayAttributeData& OldValue);

	UFUNCTION()
	void OnRep_HealingPower(const FGameplayAttributeData& OldValue);

	UFUNCTION()
	void OnRep_Attack(const FGameplayAttributeData& OldValue);

	UFUNCTION()
	void OnRep_Defense(const FGameplayAttributeData& OldValue);

	UFUNCTION()
	void OnRep_CritRate(const FGameplayAttributeData& OldValue);

	UFUNCTION()
	void OnRep_CritDamage(const FGameplayAttributeData& OldValue);

	UFUNCTION()
	void OnRep_PhysicalBonus(const FGameplayAttributeData& OldValue);

	UFUNCTION()
	void OnRep_FireBonus(const FGameplayAttributeData& OldValue);

	UFUNCTION()
	void OnRep_IceBonus(const FGameplayAttributeData& OldValue);

	UFUNCTION()
	void OnRep_LightningBonus(const FGameplayAttributeData& OldValue);

	UFUNCTION()
	void OnRep_FollowUpRate(const FGameplayAttributeData& OldValue);

	UFUNCTION()
	void OnRep_Valor(const FGameplayAttributeData& OldValue);

	UFUNCTION()
	void OnRep_BasicAttackBonus(const FGameplayAttributeData& OldValue);

	UFUNCTION()
	void OnRep_SkillDamageBonus(const FGameplayAttributeData& OldValue);

	UFUNCTION()
	void OnRep_UltimateDamageBonus(const FGameplayAttributeData& OldValue);

	UFUNCTION()
	void OnRep_AllDamageBonus(const FGameplayAttributeData& OldValue);

	UFUNCTION()
	void OnRep_BreakEfficiency(const FGameplayAttributeData& OldValue);

	UFUNCTION()
	void OnRep_BreakPower(const FGameplayAttributeData& OldValue);

	UFUNCTION()
	void OnRep_CooldownReduction(const FGameplayAttributeData& OldValue);
};
