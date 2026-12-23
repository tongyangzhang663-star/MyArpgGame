#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Templates/SubclassOf.h"
#include "Abilities/GameplayAbility.h"
#include "TrainCombatConfig.h"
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
	float MaxHealth = TrainCombatConfig::HeroMaxHealth;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Train|Hero")
	float MaxStamina = TrainCombatConfig::HeroMaxStamina;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Train|Hero")
	float MoveSpeed = TrainCombatConfig::MoveSpeed;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Train|Hero")
	float CameraFOV = TrainCombatConfig::CameraFOV;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Train|Hero")
	int32 TeamId = 0;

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
	float MaxHealth = 1000.f;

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
	float ResetDelay = TrainCombatConfig::DummyResetDelay;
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
};
