#pragma once

#include "CoreMinimal.h"
#include "TrainBaseEnemy.h"
#include "TrainEnemies.generated.h"

class UTrainBossDefinition;
class ATrainTelegraph;
class ATrainProjectile;

/** S4：大世界 / 副本小怪（行为来自 Enemies.csv：Melee / Ranged / Charge）。 */
UCLASS()
class TRAIN_API ATrainMob : public ATrainBaseEnemy
{
	GENERATED_BODY()
public:
	ATrainMob();

	virtual void BeginPlay() override;
	virtual void HandleDeath() override;

protected:
	virtual void TickBehavior(float DeltaSeconds) override;
	virtual void OnEnemyReset() override;
	virtual float GetRespawnDelaySeconds() const override;

private:
	void TickMelee(float DeltaSeconds, float Now);
	void TickRanged(float DeltaSeconds, float Now);
	void TickCharge(float DeltaSeconds, float Now);
	void FaceDirection(const FVector& Dir);
	void StopMove();
	void MoveToward(const FVector& Destination, float Speed);

	FVector HomeLocation = FVector::ZeroVector;
	FRotator HomeRotation = FRotator::ZeroRotator;
	float AttackCooldown = 0.f;
	float WindupRemainingLocal = 0.f;
	bool bChargeDashing = false;
	bool bChargeHitDone = false;
	FVector ChargeDirection = FVector::ForwardVector;
	float ChargeRemaining = 0.f;
	FVector LockedAimDirection = FVector::ForwardVector;
	TWeakObjectPtr<ATrainBaseHero> DashTarget;
};

/** S4：副本 Boss（招式来自 BossSkills.csv，独立生命/韧性/仇恨记录/招式表）。 */
UCLASS()
class TRAIN_API ATrainBoss : public ATrainBaseEnemy
{
	GENERATED_BODY()
public:
	ATrainBoss();

	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void HandleDeath() override;

	const UTrainBossDefinition* GetBossDefinition() const;
	float GetToughnessValue() const { return Toughness; }
	float GetMaxToughnessValue() const { return MaxToughness; }
	float GetBreakDamageBonus() const;
	float GetWeakRemaining() const { return WeakRemaining; }
	bool IsBroken() const { return bBroken; }
	float GetTelegraphRemaining() const { return TelegraphRemaining; }
	float GetTelegraphTotal() const { return TelegraphTotal; }
	const FString& GetTelegraphText() const { return TelegraphText; }
	const FString& GetTelegraphSkillIdString() const { return TelegraphSkillId; }
	bool IsCastingSkill() const { return bCasting; }

	/** 服务器：削韧（BaseToughnessDamage 为基础，EffectiveToughnessDamage 已乘破势效率）。 */
	void ApplyToughnessDamage(float BaseToughnessDamage, float EffectiveToughnessDamage, const FString& AttackerName);
	/** 服务器：记录对 Boss 造成有效伤害的真人英雄（仇恨窗口用；AI 不计入）。 */
	void RecordAggroDamage(ATrainBaseHero* Hero, float EffectiveDamage);
	/** 服务器：按规则重算当前仇恨目标。 */
	ATrainBaseHero* PickAggroTarget();
	/** 服务器：完整重置（满血/满韧/清仇恨/清冷却/清前摇）。 */
	void ResetBossForWave();
	void SyncStateToGameState();
	FString GetCurrentAggroProfileId() const { return AggroProfileId; }

	UPROPERTY(Replicated)
	float Toughness = 0.f;

	UPROPERTY(Replicated)
	float MaxToughness = 0.f;

	UPROPERTY(Replicated)
	bool bBroken = false;

	UPROPERTY(Replicated)
	float WeakRemaining = 0.f;

	UPROPERTY(Replicated)
	FString TelegraphSkillId;

	UPROPERTY(Replicated)
	FString TelegraphText;

	UPROPERTY(Replicated)
	float TelegraphRemaining = 0.f;

	UPROPERTY(Replicated)
	float TelegraphTotal = 0.f;

protected:
	virtual void TickBehavior(float DeltaSeconds) override;
	virtual void OnEnemyReset() override;
	virtual float GetRespawnDelaySeconds() const override { return 0.f; }

private:
	struct FAggroHit
	{
		TWeakObjectPtr<ATrainBaseHero> Hero;
		double Time = 0.0;
		float Damage = 0.f;
	};

	void StartSkill(FName SkillId, const struct FTrainBossSkillRow& Row, ATrainBaseHero* Target);
	void ResolveSkill();
	void CancelCast(bool bDestroyProjectiles);
	void EnterBreak(const FString& AttackerName);
	void EndBreak();
	float GetAggroWindowSeconds() const;
	void ApplyAreaHit(ATrainBaseCharacter* Target) const;

	TArray<FAggroHit> AggroHits;
	TMap<FName, float> SkillCooldowns;
	int32 NextSkillIndex = 0;
	FName CurrentSkillId;
	bool bCasting = false;
	FVector CastOrigin = FVector::ZeroVector;
	FVector CastDirection = FVector::ForwardVector;
	FVector CastTargetLocation = FVector::ZeroVector;
	TWeakObjectPtr<ATrainTelegraph> TelegraphActor;
	TArray<TWeakObjectPtr<ATrainProjectile>> CastProjectiles;
	double NextAggroRecalcTime = 0.0;
	FString AggroProfileId;
	TWeakObjectPtr<ATrainBaseHero> AggroTarget;
};
