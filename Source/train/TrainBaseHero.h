#pragma once

#include "CoreMinimal.h"
#include "TrainBaseCharacter.h"
#include "TrainBaseHero.generated.h"

class USpringArmComponent;
class UCameraComponent;
class UTrainAbilityComponent;
class UTrainEquipmentComponent;
class UTrainRuneComponent;
class UTrainHeroDefinition;
class UTrainInputConfig;
class UInputComponent;
struct FInputActionValue;
class ATrainBaseEnemy;

/**
 * 玩家英雄基类。
 * 持有相机、自动锁敌与三个英雄组件；属性/ASC 在 PlayerState（通过 PlayerState 访问）。
 * 输入由 PlayerController 的映射资产提供，本类绑定并转发为能力激活。
 */
UCLASS(Abstract)
class TRAIN_API ATrainBaseHero : public ATrainBaseCharacter
{
	GENERATED_BODY()

public:
	ATrainBaseHero();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void PossessedBy(AController* NewController) override;
	virtual void OnRep_PlayerState() override;
	virtual void PawnClientRestart() override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// IAbilitySystemInterface（ASC 在 PlayerState）
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
	virtual UTrainAbilityComponent* GetAbilityComponent() const override;

	const UTrainHeroDefinition* GetHeroDefinition() const;
	FText GetHeroDisplayName() const;

	// 输入处理（由 Enhanced Input 绑定调用）
	void OnMove(const FInputActionValue& Value);
	void OnLook(const FInputActionValue& Value);
	void OnAttackPressed();
	void OnQPressed();
	void OnDodgePressed();
	void OnToggleLogPressed();
	void OnToggleDamageNumbersPressed();
	void OnToggleInvincibleMarkerPressed();

	// 服务器输入入口（本地/测试直接调用）
	void TryBasicAttack();
	void TryQSkill();
	void TryDodge();

	UFUNCTION(Server, Reliable)
	void ServerTryBasicAttack();
	UFUNCTION(Server, Reliable)
	void ServerTryQSkill();
	UFUNCTION(Server, Reliable)
	void ServerTryDodge();

	// 由 GAS 能力回调（服务器）
	void ExecuteBasicAttack();
	void ExecuteQSkill();
	void ExecuteDodge();

	// 统一战斗管线回调（服务器）
	virtual bool IsInvincibleAt(double ServerTime) const override;
	virtual void NotifyDodgeSuccess() override;
	virtual void HandleDeath() override;

	// 查询（HUD / 测试）
	ATrainBaseEnemy* GetCurrentTarget() const { return CurrentTarget; }
	float GetDodgeAttackRemaining() const;
	float GetQCooldownRemaining() const;
	float GetInvincibleRemaining() const;
	bool HasDodgeAttackState() const;
	float GetStamina() const;

protected:
	void BindAbilitySystem();
	void UpdateTargetServer(double Now);
	void TickServer(float DeltaSeconds);
	void TickStaminaRegen(double Now, float DeltaSeconds);
	void TickDodgeAttackState();
	void ResetAfterDeath();
	void EndDodgeAttackState();
	void UpdateInputMappingContext();
	void AddGameLog(const FString& Text, const FLinearColor& Color) const;
	void FaceTarget(ATrainBaseEnemy* Target);

	UPROPERTY(VisibleAnywhere, Category = "Train|Camera")
	TObjectPtr<USpringArmComponent> CameraBoom;

	UPROPERTY(VisibleAnywhere, Category = "Train|Camera")
	TObjectPtr<UCameraComponent> FollowCamera;

	UPROPERTY(VisibleAnywhere, Category = "Train|Hero")
	TObjectPtr<UTrainAbilityComponent> AbilityComponent;

	UPROPERTY(VisibleAnywhere, Category = "Train|Hero")
	TObjectPtr<UTrainEquipmentComponent> EquipmentComponent;

	UPROPERTY(VisibleAnywhere, Category = "Train|Hero")
	TObjectPtr<UTrainRuneComponent> RuneComponent;

	UPROPERTY(EditDefaultsOnly, Category = "Train|Hero")
	TSubclassOf<UTrainHeroDefinition> HeroDefinitionClass;

	UPROPERTY(Transient, Replicated)
	TObjectPtr<ATrainBaseEnemy> CurrentTarget;

private:
	FVector SpawnLocation = FVector::ZeroVector;
	FRotator SpawnRotation = FRotator::ZeroRotator;
	double LastBasicAttackTime = -1.0;
	double StaminaRegenStartTime = -1.0;
	double DeadEndTime = -1.0;
	bool bDodgeAttackActive = false;
};
