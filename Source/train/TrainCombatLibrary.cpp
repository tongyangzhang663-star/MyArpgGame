#include "TrainCombatLibrary.h"
#include "AbilitySystemComponent.h"
#include "GameplayEffect.h"
#include "TrainAttributeSet.h"
#include "TrainGameplayEffects.h"
#include "TrainGameplayTags.h"
#include "TrainBaseCharacter.h"
#include "TrainBaseHero.h"
#include "TrainGameState.h"

bool UTrainCombatLibrary::ApplyDamage(UAbilitySystemComponent* SourceASC, UAbilitySystemComponent* TargetASC, float Amount, FGameplayTag DamageType)
{
	if (!SourceASC || !TargetASC || Amount <= 0.f)
	{
		return false;
	}

	AActor* SourceAvatar = SourceASC->GetAvatarActor();
	AActor* TargetAvatar = TargetASC->GetAvatarActor();
	if (!TargetAvatar)
	{
		return false;
	}

	FGameplayEffectContextHandle Context = SourceASC->MakeEffectContext();
	if (SourceAvatar)
	{
		Context.AddSourceObject(SourceAvatar);
	}

	FGameplayEffectSpecHandle SpecHandle = SourceASC->MakeOutgoingSpec(UTrainDamageGameplayEffect::StaticClass(), 1.f, Context);
	if (!SpecHandle.IsValid() || !SpecHandle.Data.IsValid())
	{
		return false;
	}

	FGameplayEffectSpec* Spec = SpecHandle.Data.Get();
	Spec->SetSetByCallerMagnitude(FName(TEXT("Damage")), -Amount);
	if (DamageType.IsValid())
	{
		Spec->AddDynamicAssetTag(DamageType);
	}

	SourceASC->ApplyGameplayEffectSpecToTarget(*Spec, TargetASC);

	// 统一广播：事件日志 + 伤害数字
	if (UWorld* World = TargetAvatar->GetWorld())
	{
		if (ATrainGameState* GS = World->GetGameState<ATrainGameState>())
		{
			const int32 RoundedAmount = FMath::RoundToInt(Amount);
			FString LogText;
			FLinearColor Color = FLinearColor::White;
			int32 Kind = 0;

			if (DamageType == TrainGameplayTags::Damage_Hero_Basic)
			{
				LogText = FString::Printf(TEXT("普攻 命中 -%d"), RoundedAmount);
			}
			else if (DamageType == TrainGameplayTags::Damage_Hero_DodgeAttack)
			{
				LogText = FString::Printf(TEXT("闪避攻击 命中 -%d"), RoundedAmount);
				Kind = 1;
			}
			else if (DamageType == TrainGameplayTags::Damage_Hero_Q)
			{
				LogText = FString::Printf(TEXT("技能一 命中 -%d"), RoundedAmount);
				Kind = 2;
			}
			else if (DamageType == TrainGameplayTags::Damage_Enemy_Basic)
			{
				LogText = FString::Printf(TEXT("受击 -%d"), RoundedAmount);
				Color = FLinearColor(0.95f, 0.45f, 0.25f, 1.f);
			}
			else
			{
				LogText = FString::Printf(TEXT("命中 -%d"), RoundedAmount);
			}

			GS->AddLog(LogText, Color);

			const float HeightOffset = Cast<ATrainBaseHero>(TargetAvatar) ? 100.f : 70.f;
			GS->AddDamageNumber(TargetAvatar->GetActorLocation() + FVector(0.f, 0.f, HeightOffset), RoundedAmount, Kind);
		}
	}

	// 死亡判定（即时 GE 同步结算后生命已更新）
	if (ATrainBaseCharacter* TargetChar = Cast<ATrainBaseCharacter>(TargetAvatar))
	{
		const UTrainVitalAttributeSet* Vital = TargetChar->GetVitalAttributeSet();
		if (Vital && Vital->GetHealth() <= 0.f)
		{
			TargetChar->HandleDeath();
		}
	}

	return true;
}

FActiveGameplayEffectHandle UTrainCombatLibrary::ApplyEffectToSelf(UAbilitySystemComponent* ASC, TSubclassOf<UGameplayEffect> EffectClass, UObject* SourceObject)
{
	if (!ASC || !EffectClass)
	{
		return FActiveGameplayEffectHandle();
	}

	FGameplayEffectContextHandle Context = ASC->MakeEffectContext();
	if (SourceObject)
	{
		Context.AddSourceObject(SourceObject);
	}
	return ASC->BP_ApplyGameplayEffectToSelf(EffectClass, 1.f, Context);
}

float UTrainCombatLibrary::GetEffectTimeRemaining(UAbilitySystemComponent* ASC, TSubclassOf<UGameplayEffect> EffectClass)
{
	if (!ASC || !EffectClass)
	{
		return 0.f;
	}

	FGameplayEffectQuery Query;
	Query.EffectDefinition = EffectClass;
	const TArray<float> Remaining = ASC->GetActiveEffectsTimeRemaining(Query);
	float MaxRemaining = 0.f;
	for (float Value : Remaining)
	{
		MaxRemaining = FMath::Max(MaxRemaining, Value);
	}
	return MaxRemaining;
}

bool UTrainCombatLibrary::HasActiveEffect(UAbilitySystemComponent* ASC, TSubclassOf<UGameplayEffect> EffectClass)
{
	return GetEffectTimeRemaining(ASC, EffectClass) > 0.f;
}
