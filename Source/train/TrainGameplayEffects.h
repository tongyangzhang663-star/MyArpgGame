#pragma once

#include "CoreMinimal.h"
#include "GameplayEffect.h"
#include "TrainGameplayEffects.generated.h"

/** 即时伤害：SetByCaller 名字为 "Damage"，传入负值；作用于通用生命属性。 */
UCLASS()
class TRAIN_API UTrainDamageGameplayEffect : public UGameplayEffect
{
	GENERATED_BODY()
public:
	UTrainDamageGameplayEffect();
};

/** 闪避耐力消耗：Instant，Stamina -25。 */
UCLASS()
class TRAIN_API UTrainDodgeCostEffect : public UGameplayEffect
{
	GENERATED_BODY()
public:
	UTrainDodgeCostEffect();
};

/** Q 技能冷却：6 s。 */
UCLASS()
class TRAIN_API UTrainQCooldownEffect : public UGameplayEffect
{
	GENERATED_BODY()
public:
	UTrainQCooldownEffect();
};

/** 闪避攻击状态：最多 3 s；期间第一次左键普攻转为闪避攻击并立即结束该状态。 */
UCLASS()
class TRAIN_API UTrainDodgeAttackStateEffect : public UGameplayEffect
{
	GENERATED_BODY()
public:
	UTrainDodgeAttackStateEffect();
};

/** 闪避无敌帧：0.3 s。 */
UCLASS()
class TRAIN_API UTrainInvincibleEffect : public UGameplayEffect
{
	GENERATED_BODY()
public:
	UTrainInvincibleEffect();
};

/**
 * S5 养成属性聚合 GE：Infinite，19 项面板属性全部以 Override + SetByCaller 应用（DataName = 属性 id）。
 * 由 ATrainPlayerState::SetGrowthSnapshotServer 统一施加/刷新；不直接散写属性。
 */
UCLASS()
class TRAIN_API UTrainGrowthStatsEffect : public UGameplayEffect
{
	GENERATED_BODY()
public:
	UTrainGrowthStatsEffect();
};
