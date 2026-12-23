#include "TrainPlayerState.h"
#include "TrainAbilitySystemComponent.h"
#include "TrainAttributeSet.h"
#include "TrainDataAssets.h"
#include "Net/UnrealNetwork.h"

ATrainPlayerState::ATrainPlayerState()
{
	AbilitySystemComponent = CreateDefaultSubobject<UTrainAbilitySystemComponent>(TEXT("AbilitySystemComponent"));
	AbilitySystemComponent->SetReplicationMode(EGameplayEffectReplicationMode::Mixed);

	VitalAttributeSet = CreateDefaultSubobject<UTrainVitalAttributeSet>(TEXT("VitalAttributeSet"));
	HeroAttributeSet = CreateDefaultSubobject<UTrainHeroAttributeSet>(TEXT("HeroAttributeSet"));
	AbilitySystemComponent->AddAttributeSetSubobject(VitalAttributeSet.Get());
	AbilitySystemComponent->AddAttributeSetSubobject(HeroAttributeSet.Get());
}

void ATrainPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(ATrainPlayerState, PlayerSlot);
	DOREPLIFETIME(ATrainPlayerState, TeamId);
	DOREPLIFETIME(ATrainPlayerState, ProfileId);
}

void ATrainPlayerState::EnsureHeroAttributesInitialized(const UTrainHeroDefinition* Definition)
{
	if (!HasAuthority() || bHeroAttributesInitialized || !Definition || !AbilitySystemComponent)
	{
		return;
	}
	bHeroAttributesInitialized = true;

	AbilitySystemComponent->SetNumericAttributeBase(UTrainVitalAttributeSet::GetMaxHealthAttribute(), Definition->MaxHealth);
	AbilitySystemComponent->SetNumericAttributeBase(UTrainVitalAttributeSet::GetHealthAttribute(), Definition->MaxHealth);
	AbilitySystemComponent->SetNumericAttributeBase(UTrainHeroAttributeSet::GetMaxStaminaAttribute(), Definition->MaxStamina);
	AbilitySystemComponent->SetNumericAttributeBase(UTrainHeroAttributeSet::GetStaminaAttribute(), Definition->MaxStamina);
}

int32 ATrainPlayerState::GetSkillLevel(FGameplayTag AbilityTag) const
{
	if (const int32* Found = SkillLevels.Find(AbilityTag))
	{
		return FMath::Max(1, *Found);
	}
	return 1;
}

void ATrainPlayerState::SetSkillLevel(FGameplayTag AbilityTag, int32 NewLevel)
{
	if (HasAuthority())
	{
		SkillLevels.Add(AbilityTag, FMath::Max(1, NewLevel));
	}
}
