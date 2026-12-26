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
class ATrainAICompanion;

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
	virtual void OnDamaged(float Amount) override;

	// ---- S3：复活（AI 队友复活玩家 / 玩家按 F 读条复活阵亡 AI） ----
	/** 服务器：被复活，按最大生命比例恢复（并回满耐力）。 */
	void ReviveWithHealthFraction(float Fraction);
	/** 服务器：玩家开始对指定阵亡 AI 读条（2s，需在 ReviveRange 内且目标可救）。 */
	bool TryStartReviveAI(ATrainAICompanion* Target);
	void CancelReviveAI();
	bool IsPlayerRevivingAI() const { return bRevivingAI; }
	float GetReviveAIProgress() const;
	/** 复活 AI 读条剩余秒数（HUD 显示）。 */
	float GetReviveAIRemaining() const;
	ATrainAICompanion* GetReviveAITarget() const { return AIReviveTarget; }
	/** 客户端输入 F：若附近有可救的阵亡 AI 则请求服务器开始读条。 */
	UFUNCTION(Server, Reliable)
	void ServerTryReviveAI();

	// ---- S4：倒地 / 自救 / 救援 / 大世界按 F 复活 ----
	bool IsDowned() const { return bDowned; }
	float GetDownedElapsed() const { return DownedElapsed; }
	float GetDownedRemaining() const;
	bool TrySelfRevive();
	UFUNCTION(Server, Reliable)
	void ServerTrySelfRevive();
	bool TryWorldRevive();
	UFUNCTION(Server, Reliable)
	void ServerTryWorldRevive();
	/** 服务器：副本内复活（100% 生命、不重置冷却/耐力/持续增益、无无敌）。 */
	void ReviveInDungeon();
	/** 服务器：检查点/团灭恢复（满血、清倒地、重置冷却/耐力、传送到检查点）。 */
	void RestoreAtCheckpoint(const FVector& Location);
	/** 服务器：按住 F 救援倒地队友（1.5s 读条，受击/离开范围/倒地中断）。 */
	bool TryStartRescueHero(ATrainBaseHero* Target);
	void CancelRescueHero();
	UFUNCTION(Server, Reliable)
	void ServerTryStartRescueHero();
	UFUNCTION(Server, Reliable)
	void ServerCancelRescueHero();
	bool IsRescuingHero() const { return bRescuingHero; }
	float GetRescueProgress() const { return RescueProgress; }
	float GetRescueRemaining() const;
	ATrainBaseHero* GetRescueTarget() const { return RescueTarget.Get(); }
	/** S4：定位增益查询（BreakPower/BreakEfficiency/HealingPower）与治疗强度属性。 */
	float GetRoleBonus(FName Stat) const;
	void RefreshRoleBonusServer();
	float GetHealingPower() const;

	// 查询（HUD / 测试）
	ATrainBaseEnemy* GetCurrentTarget() const { return CurrentTarget; }
	float GetDodgeAttackRemaining() const;
	float GetQCooldownRemaining() const;
	float GetInvincibleRemaining() const;
	bool HasDodgeAttackState() const;
	float GetStamina() const;

	// S2：数值统一来自数据表（Skills/Heroes 行）
	float GetBasicAttackDamage() const;
	float GetDodgeAttackDamage() const;
	float GetQSkillDamage() const;
	/** S5：技能冷却时长 = 基础冷却 × (1 − min(冷却缩减, MaxCooldownReduction))。 */
	float GetQSkillCooldownSeconds() const;
	float GetDodgeStaminaCost() const;
	float GetLockRange() const;

protected:
	void BindAbilitySystem();
	void UpdateTargetServer(double Now);
	void TickServer(float DeltaSeconds);
	void SyncSessionVitalsServer();
	void TickStaminaRegen(double Now, float DeltaSeconds);
	void TickDodgeAttackState();
	void TickReviveAIServer(double Now);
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

	// S3：玩家读条复活 AI
	UPROPERTY(Transient)
	TObjectPtr<ATrainAICompanion> AIReviveTarget;

	bool bRevivingAI = false;
	double AIReviveEndTime = -1.0;
	float AIReviveTotal = 0.f;
	FVector AIReviveStartLocation = FVector::ZeroVector;

	// S4：倒地 / 救援队友
	UPROPERTY(Replicated)
	bool bDowned = false;

	UPROPERTY(Replicated)
	float DownedElapsed = 0.f;

	UPROPERTY(Replicated)
	bool bRescuingHero = false;

	UPROPERTY(Replicated)
	float RescueProgress = 0.f;

	UPROPERTY(Replicated)
	int32 RescueTargetSlot = -1;

	double DownedStartTime = -1.0;
	TWeakObjectPtr<ATrainBaseHero> RescueTarget;
	double RescueElapsed = 0.0;
	float RescueDuration = 1.5f;
	double SpeedMultiplierBeforeDown = 1.0;

	void TickRescueServer(float DeltaSeconds);
	void ClearRescueState();
};
