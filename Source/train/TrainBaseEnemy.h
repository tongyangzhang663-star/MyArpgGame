#pragma once

#include "CoreMinimal.h"
#include "TrainBaseCharacter.h"
#include "TrainBaseEnemy.generated.h"

class UTrainAbilitySystemComponent;
class UTrainVitalAttributeSet;
class UTrainAbilityComponent;
class UTrainEnemyDefinition;
class UAbilitySystemComponent;
class ATrainBaseHero;

/**
 * 所有敌人的基类（小怪 / Boss / 训练假人）。
 * 自身持有 ASC（Minimal）、Vital 属性集与能力组件；不依赖 PlayerState。
 * 负责生命/死亡/重置的通用流程，具体行为（前摇横扫、AI 等）由子类覆写 TickBehavior。
 */
UCLASS(Abstract)
class TRAIN_API ATrainBaseEnemy : public ATrainBaseCharacter
{
	GENERATED_BODY()

public:
	ATrainBaseEnemy();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// IAbilitySystemInterface（ASC 在自身）
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
	virtual UTrainAbilityComponent* GetAbilityComponent() const override;

	const UTrainEnemyDefinition* GetEnemyDefinition() const;
	FName GetEnemyDefinitionId() const;
	/** S4：运行时指定该实例使用的敌人定义行（Mob_Melee / Boss_1 等）；需在 BeginPlay 之前调用（SpawnActorDeferred 场景）。 */
	void SetEnemyDefinitionId(FName InEnemyId) { EnemyIdOverride = InEnemyId; }
	FText GetEnemyDisplayName() const;
	bool IsWindingUp() const { return bWindingUp; }
	float GetWindupRemaining() const { return WindupRemaining; }
	float GetResetRemaining() const { return ResetRemaining; }
	float GetHealthValue() const;
	float GetMaxHealthValue() const;

	/** S4：副本内敌人死亡后不自动重生（由副本波次管理清理/重刷）。 */
	void SetDungeonEnemy(bool bInDungeonEnemy) { bDungeonEnemy = bInDungeonEnemy; }
	bool IsDungeonEnemy() const { return bDungeonEnemy; }
	/** 出生后的短暂休眠（不行动、不造成伤害）。 */
	void SetSpawnDelay(float InSeconds) { SpawnDelayRemaining = FMath::Max(0.f, InSeconds); }
	float GetSpawnDelayRemaining() const { return SpawnDelayRemaining; }

	/** S6：最后一次对本次存活造成伤害的玩家英雄档案（非玩家来源为空；死亡/重置后清空）。 */
	void SetPendingKillProfileId(const FString& InProfileId) { PendingKillProfileId = InProfileId; }
	const FString& GetPendingKillProfileId() const { return PendingKillProfileId; }

	// 统一战斗管线回调
	virtual void HandleDeath() override;

protected:
	void BuildAbilitySystem();
	void TickServer(float DeltaSeconds);
	virtual void TickBehavior(float DeltaSeconds) {}
	virtual void OnEnemyReset() {}
	virtual float GetRespawnDelaySeconds() const;
	void ResetEnemy();
	void SetWindingUp(bool bInWindingUp, float InRemaining);

	/** 服务器：选一个存活真人英雄（小怪/Boss 默认只选真人）。CanAttackFlying 为 true 时要求可移动（非倒地）。 */
	class ATrainBaseHero* FindNearestAliveHero(float MaxRange, bool bChooseChargingTarget = false) const;
	bool bDungeonEnemy = false;
	float SpawnDelayRemaining = 0.f;
	FName EnemyIdOverride = NAME_None;
	/** S6：最近一次来自玩家英雄的伤害来源档案（大世界小怪被击杀时用于判定有效击杀）。 */
	FString PendingKillProfileId;

	UPROPERTY(VisibleAnywhere, Category = "Train|Enemy")
	TObjectPtr<UTrainAbilitySystemComponent> AbilitySystemComponent;

	UPROPERTY(VisibleAnywhere, Category = "Train|Enemy")
	TObjectPtr<UTrainVitalAttributeSet> AttributeSet;

	UPROPERTY(VisibleAnywhere, Category = "Train|Enemy")
	TObjectPtr<UTrainAbilityComponent> AbilityComponent;

	UPROPERTY(EditDefaultsOnly, Category = "Train|Enemy")
	TSubclassOf<UTrainEnemyDefinition> EnemyDefinitionClass;

	UPROPERTY(Replicated)
	bool bWindingUp = false;

	UPROPERTY(Replicated)
	float WindupRemaining = 0.f;

	UPROPERTY(Replicated)
	float ResetRemaining = 0.f;
};
