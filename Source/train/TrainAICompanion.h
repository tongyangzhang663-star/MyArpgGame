#pragma once

#include "CoreMinimal.h"
#include "TrainBaseCharacter.h"
#include "TrainAICompanion.generated.h"

class UTrainAbilitySystemComponent;
class UTrainVitalAttributeSet;
class ATrainBaseHero;
class ATrainBaseEnemy;
class ATrainDummy;

UENUM()
enum class ETrainAICompanionState : uint8
{
	Following,
	Attacking,
	RevivingPlayer,
	Dead,
	/** S4 副本倒地：与玩家同一套倒地/保护/按住 F 救援规则（不自动重生）。 */
	Downed,
};

/**
 * S3 AI 队友：服务器托管，不创建 PlayerState / 不读写档案、不计真人数与奖励。
 * 自身持有 ASC 与 Vital 属性（Team 0），行为：跟随主人（房主/最近存活真人）→ 训练假人范围内普攻 + Q 技能 → 复活阵亡真人（读条 2s，50% 生命）→ 阵亡后 8s 救援窗口、5s 后房主附近重生。
 * 参数全部来自 Companions.csv 行（由 GameMode 在 Spawn 时写入 CompanionId）。
 */
UCLASS()
class TRAIN_API ATrainAICompanion : public ATrainBaseCharacter
{
	GENERATED_BODY()

public:
	ATrainAICompanion();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
	virtual void HandleDeath() override;

	/** Spawn 前设置：CompanionId（Companions.csv 行名）。 */
	void InitCompanion(FName InCompanionId);

	const FString& GetCompanionKey() const { return CompanionId; }
	FString GetCompanionDisplayName() const;
	FString GetCompanionHeroId() const;
	FString GetStateText() const;
	/** S4：副本内倒地（与玩家同一套倒地规则），大世界沿用阵亡窗口。 */
	bool IsDowned() const { return CompanionState == ETrainAICompanionState::Downed && IsDead(); }
	float GetDownedElapsed() const { return DownedElapsed; }
	/** 副本倒地保护剩余秒数（ReviveDelaySeconds - 已倒地时间）；大世界返回 0。 */
	float GetDownedRemaining() const;
	/** 当前是否可被玩家按 F 复活：大世界为阵亡救援窗口内；副本内为倒地且保护期已过。 */
	bool IsPlayerReviveAvailable() const;
	float GetReviveWindowRemaining() const { return ReviveWindowRemaining; }
	float GetRespawnRemaining() const { return RespawnCountdown; }
	/** 玩家对 AI 读条完成（大世界 2s 读条，按比例生命复活）。 */
	void CompleteReviveFromPlayer();
	/** S4：副本内与玩家一致——100% 生命复活、清理倒地状态（不重置技能冷却/被动增益）。 */
	void ReviveInDungeon();
	/** 服务器复活（检查点/团灭恢复/重建/测试用）：满血并清理倒地/阵亡状态。 */
	void ReviveWithHealth(float HealthAmount);

	/** 复活读条状态（HUD/面板显示）。 */
	float GetReviveChannelRemaining() const { return ReviveChannelRemaining; }
	float GetReviveChannelTotal() const { return ReviveChannelTotal; }
	int32 GetReviveTargetSlot() const { return ReviveTargetSlot; }

	UPROPERTY(Replicated)
	ETrainAICompanionState CompanionState = ETrainAICompanionState::Following;

	UPROPERTY(Replicated)
	FString CompanionId;

	UPROPERTY(Replicated)
	float ReviveChannelRemaining = 0.f;

	UPROPERTY(Replicated)
	float ReviveChannelTotal = 0.f;

	UPROPERTY(Replicated)
	int32 ReviveTargetSlot = -1;

protected:
	void BuildAbilitySystem();
	void TickServer(float DeltaSeconds);
	const struct FTrainCompanionRow* GetCompanionRow() const;
	ATrainBaseHero* FindMasterHero() const;
	ATrainDummy* FindNearestDummy() const;
	ATrainBaseEnemy* FindNearestDungeonEnemy() const;
	ATrainBaseHero* FindDeadHeroInRange() const;
	void StartReviveChannel(ATrainBaseHero* Target);
	void TickReviveChannel(float DeltaSeconds);
	void RespawnNearMaster();

	UPROPERTY(VisibleAnywhere, Category = "Train|Companion")
	TObjectPtr<UTrainAbilitySystemComponent> AbilitySystemComponent;

	UPROPERTY(VisibleAnywhere, Category = "Train|Companion")
	TObjectPtr<UTrainVitalAttributeSet> AttributeSet;

	UPROPERTY(Replicated)
	float ReviveWindowRemaining = 0.f;

	UPROPERTY(Replicated)
	float RespawnCountdown = 0.f;

	/** S4 副本倒地已过秒数（服务器推进、复制给 HUD/面板）。 */
	UPROPERTY(Replicated)
	float DownedElapsed = 0.f;

private:
	float BasicAttackCooldown = 0.f;
	float QCooldown = 0.f;
	double ReviveChannelElapsed = 0.0;
	double DownedStartTime = -1.0;
	FVector InitialSpawnLocation = FVector::ZeroVector;
};
