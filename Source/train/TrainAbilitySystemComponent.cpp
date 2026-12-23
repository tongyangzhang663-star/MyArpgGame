#include "TrainAbilitySystemComponent.h"

UTrainAbilitySystemComponent::UTrainAbilitySystemComponent()
{
	SetReplicationMode(EGameplayEffectReplicationMode::Mixed);
	SetIsReplicatedByDefault(true);
}
