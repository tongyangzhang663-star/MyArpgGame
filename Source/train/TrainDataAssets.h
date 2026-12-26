#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Templates/SubclassOf.h"
#include "Abilities/GameplayAbility.h"
#include "TrainDataAssets.generated.h"

/**
 * 英雄定义（数据资产，C++ 默认子类即默认数据）。
 * 英雄子类为薄子类：只指定 HeroDefinitionClass；数值、资源、能力列表从定义读取。
 */
UCLASS()
class TRAIN_API UTrainHeroDefinition : public UDataAsset
{
	GENERATED_BODY()

public:
	UTrainHeroDefinition();

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Train|Hero")
	FName HeroId = TEXT("Hero01");

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Train|Hero")
	FText DisplayName;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Train|Hero")
	float MaxHealth = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Train|Hero")
	float MaxStamina = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Train|Hero")
	float MoveSpeed = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Train|Hero")
	float CameraFOV = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Train|Hero")
	int32 TeamId = 0;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Train|Hero")
	float HeroResetDelay = 2.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Train|Hero")
	TArray<TSubclassOf<UGameplayAbility>> DefaultAbilities;
};

UCLASS()
class TRAIN_API UTrainHero01Definition : public UTrainHeroDefinition
{
	GENERATED_BODY()
public:
	UTrainHero01Definition();
};

UCLASS()
class TRAIN_API UTrainHero02Definition : public UTrainHeroDefinition
{
	GENERATED_BODY()
public:
	UTrainHero02Definition();
};

/**
 * 敌人定义（数据资产）。S1 训练假人使用其中的基础攻击参数；
 * 小怪 / Boss 后续在此基础上扩展 AI 与技能配置。
 */
UCLASS()
class TRAIN_API UTrainEnemyDefinition : public UDataAsset
{
	GENERATED_BODY()

public:
	UTrainEnemyDefinition();

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Train|Enemy")
	FName EnemyId = TEXT("Mob");

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Train|Enemy")
	FText DisplayName;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Train|Enemy")
	float MaxHealth = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Train|Enemy")
	int32 TeamId = 1;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Train|Enemy")
	float AttackRange = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Train|Enemy")
	float AttackInterval = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Train|Enemy")
	float AttackWindup = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Train|Enemy")
	float AttackDamage = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Train|Enemy")
	float ResetDelay = 0.f;

	// ---- S4：大世界小怪行为列（Enemies.csv） ----
	/** Behavior：空/Dummy/Melee/Ranged/Charge。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Train|Enemy|S4")
	FString Behavior;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Train|Enemy|S4")
	float MoveSpeed = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Train|Enemy|S4")
	float AggroRange = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Train|Enemy|S4")
	float RespawnDelay = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Train|Enemy|S4")
	float ProjectileSpeed = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Train|Enemy|S4")
	float ChargeDistance = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Train|Enemy|S4")
	float ChargeSpeed = 0.f;
};

UCLASS()
class TRAIN_API UTrainDummyDefinition : public UTrainEnemyDefinition
{
	GENERATED_BODY()
public:
	UTrainDummyDefinition();
};

UCLASS()
class TRAIN_API UTrainMobDefinition : public UTrainEnemyDefinition
{
	GENERATED_BODY()
public:
	UTrainMobDefinition();
};

UCLASS()
class TRAIN_API UTrainBossDefinition : public UTrainEnemyDefinition
{
	GENERATED_BODY()
public:
	UTrainBossDefinition();

	// ---- S4：Boss 定义（Bosses.csv） ----
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Train|Boss")
	float Toughness = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Train|Boss")
	float BreakDuration = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Train|Boss")
	float BreakDamageBonus = 0.2f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Train|Boss")
	int32 PhaseCount = 1;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Train|Boss")
	float TimeLimitSeconds = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Train|Boss")
	TArray<FName> SkillIds;
};
