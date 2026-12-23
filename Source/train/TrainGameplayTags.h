#pragma once

#include "CoreMinimal.h"
#include "NativeGameplayTags.h"

namespace TrainGameplayTags
{
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Dead);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_DodgeAttack);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Invincible);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_BasicAttack);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_QSkill);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Dodge);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Damage_Hero_Basic);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Damage_Hero_DodgeAttack);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Damage_Hero_Q);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Damage_Enemy_Basic);
}
