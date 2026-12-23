#pragma once

#include "CoreMinimal.h"
#include "TrainBaseCharacter.h"
#include "TrainBaseEnemy.generated.h"

class UTrainAbilitySystemComponent;
class UTrainVitalAttributeSet;
class UTrainAbilityComponent;
class UTrainEnemyDefinition;
class UAbilitySystemComponent;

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
	FText GetEnemyDisplayName() const;
	bool IsWindingUp() const { return bWindingUp; }
	float GetWindupRemaining() const { return WindupRemaining; }
	float GetResetRemaining() const { return ResetRemaining; }
	float GetHealthValue() const;
	float GetMaxHealthValue() const;

	// 统一战斗管线回调
	virtual void HandleDeath() override;

protected:
	void BuildAbilitySystem();
	void TickServer(float DeltaSeconds);
	virtual void TickBehavior(float DeltaSeconds) {}
	virtual void OnEnemyReset() {}
	void ResetEnemy();
	void SetWindingUp(bool bInWindingUp, float InRemaining);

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
