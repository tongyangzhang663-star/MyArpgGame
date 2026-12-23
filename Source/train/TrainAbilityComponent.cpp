#include "TrainAbilityComponent.h"
#include "Abilities/GameplayAbility.h"
#include "AbilitySystemComponent.h"
#include "TrainBaseCharacter.h"
#include "TrainPlayerState.h"

UTrainAbilityComponent::UTrainAbilityComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

ATrainBaseCharacter* UTrainAbilityComponent::GetOwnerCharacter() const
{
	return Cast<ATrainBaseCharacter>(GetOwner());
}

UAbilitySystemComponent* UTrainAbilityComponent::GetASC() const
{
	if (const ATrainBaseCharacter* Character = GetOwnerCharacter())
	{
		return Character->GetAbilitySystemComponent();
	}
	return nullptr;
}

void UTrainAbilityComponent::GrantAbilities(const TArray<TSubclassOf<UGameplayAbility>>& AbilityClasses, ATrainPlayerState* InPlayerState)
{
	ATrainBaseCharacter* OwnerCharacter = GetOwnerCharacter();
	UAbilitySystemComponent* ASC = GetASC();
	if (!OwnerCharacter || !OwnerCharacter->HasAuthority() || !ASC)
	{
		return;
	}

	if (InPlayerState)
	{
		PlayerState = InPlayerState;
	}

	for (const TSubclassOf<UGameplayAbility>& AbilityClass : AbilityClasses)
	{
		if (!AbilityClass)
		{
			continue;
		}

		const UGameplayAbility* CDO = AbilityClass->GetDefaultObject<UGameplayAbility>();
		FGameplayTag AbilityTag;
		if (CDO)
		{
			const FGameplayTagContainer& Tags = CDO->GetAssetTags();
			for (const FGameplayTag& Tag : Tags)
			{
				AbilityTag = Tag;
				break;
			}
		}

		if (AbilityTag.IsValid())
		{
			AbilityClassesByTag.Add(AbilityTag, AbilityClass);
		}

		if (!ASC->FindAbilitySpecFromClass(AbilityClass))
		{
			const int32 Level = PlayerState && AbilityTag.IsValid() ? PlayerState->GetSkillLevel(AbilityTag) : 1;
			FGameplayAbilitySpec Spec(AbilityClass, Level, INDEX_NONE, OwnerCharacter);
			ASC->GiveAbility(Spec);
		}
	}
}

TSubclassOf<UGameplayAbility> UTrainAbilityComponent::FindAbilityClass(FGameplayTag AbilityTag) const
{
	if (const TSubclassOf<UGameplayAbility>* Found = AbilityClassesByTag.Find(AbilityTag))
	{
		return *Found;
	}
	return nullptr;
}

bool UTrainAbilityComponent::ActivateAbilityByTag(FGameplayTag AbilityTag) const
{
	UAbilitySystemComponent* ASC = GetASC();
	const TSubclassOf<UGameplayAbility> AbilityClass = FindAbilityClass(AbilityTag);
	if (!ASC || !AbilityClass)
	{
		return false;
	}
	return ASC->TryActivateAbilityByClass(AbilityClass);
}

bool UTrainAbilityComponent::UpgradeAbility(FGameplayTag AbilityTag)
{
	ATrainBaseCharacter* OwnerCharacter = GetOwnerCharacter();
	UAbilitySystemComponent* ASC = GetASC();
	if (!OwnerCharacter || !OwnerCharacter->HasAuthority() || !ASC)
	{
		return false;
	}

	const TSubclassOf<UGameplayAbility> AbilityClass = FindAbilityClass(AbilityTag);
	if (!AbilityClass)
	{
		return false;
	}

	const int32 NewLevel = (PlayerState ? PlayerState->GetSkillLevel(AbilityTag) : 1) + 1;
	if (PlayerState)
	{
		PlayerState->SetSkillLevel(AbilityTag, NewLevel);
	}
	if (FGameplayAbilitySpec* Spec = ASC->FindAbilitySpecFromClass(AbilityClass))
	{
		Spec->Level = NewLevel;
	}
	return true;
}

int32 UTrainAbilityComponent::GetAbilityLevel(FGameplayTag AbilityTag) const
{
	if (PlayerState)
	{
		return PlayerState->GetSkillLevel(AbilityTag);
	}
	return 1;
}
