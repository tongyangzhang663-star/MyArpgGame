#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerState.h"
#include "GameplayTagContainer.h"
#include "TrainPlayerState.generated.h"

class UTrainAbilitySystemComponent;
class UTrainVitalAttributeSet;
class UTrainHeroAttributeSet;
class UTrainHeroDefinition;

/**
 * 玩家会话状态（随 PlayerState 生命周期存在，跨 Pawn 死亡/重生与换英雄保留）。
 * 持有玩家的 AbilitySystemComponent 与属性集（Vital + Hero）。
 */
UCLASS()
class TRAIN_API ATrainPlayerState : public APlayerState
{
	GENERATED_BODY()

public:
	ATrainPlayerState();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UTrainAbilitySystemComponent* GetTrainASC() const { return AbilitySystemComponent; }
	UTrainVitalAttributeSet* GetVitalAttributeSet() const { return VitalAttributeSet; }
	UTrainHeroAttributeSet* GetHeroAttributeSet() const { return HeroAttributeSet; }

	/** 服务器：仅首次初始化英雄属性（Pawn 重生/换英雄不会重置或叠加上限）。 */
	void EnsureHeroAttributesInitialized(const UTrainHeroDefinition* Definition);

	int32 GetPlayerSlot() const { return PlayerSlot; }
	void SetPlayerSlot(int32 InSlot) { PlayerSlot = InSlot; }

	int32 GetTeamId() const { return TeamId; }
	void SetTeamId(int32 InTeamId) { TeamId = InTeamId; }

	const FString& GetProfileId() const { return ProfileId; }
	void SetProfileId(const FString& InProfileId) { ProfileId = InProfileId; }

	int32 GetSkillLevel(FGameplayTag AbilityTag) const;
	void SetSkillLevel(FGameplayTag AbilityTag, int32 NewLevel);

private:
	UPROPERTY(VisibleAnywhere, Category = "Train|GAS")
	TObjectPtr<UTrainAbilitySystemComponent> AbilitySystemComponent;

	UPROPERTY(VisibleAnywhere, Category = "Train|GAS")
	TObjectPtr<UTrainVitalAttributeSet> VitalAttributeSet;

	UPROPERTY(VisibleAnywhere, Category = "Train|GAS")
	TObjectPtr<UTrainHeroAttributeSet> HeroAttributeSet;

	UPROPERTY(Replicated)
	int32 PlayerSlot = 0;

	UPROPERTY(Replicated)
	int32 TeamId = 0;

	UPROPERTY(Replicated)
	FString ProfileId;

	/** 服务器内部：英雄属性只初始化一次。 */
	bool bHeroAttributesInitialized = false;

	/** 服务器内部：技能等级（后续可改由资料/存档承载）。 */
	TMap<FGameplayTag, int32> SkillLevels;
};
