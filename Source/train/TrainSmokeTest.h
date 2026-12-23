#pragma once

#include "CoreMinimal.h"
#include "TrainGameMode.h"
#include "TrainSmokeTest.generated.h"

class ATrainBaseHero;
class ATrainDummy;

/**
 * 无头冒烟测试 GameMode（仅由命令行显式选用，不参与正常运行）：
 *   UnrealEditor-Cmd.exe train.uproject "/Game/Dev/L_CombatGym?game=/Script/train.TrainSmokeTestGameMode" -game -nullrhi
 * 覆盖 S1 核心规则：普攻/间隔/超距落空、Q 6 s 冷却、闪避耐力/无敌帧/闪避攻击状态、
 * 闪避攻击（仅第一次左键普攻 130，命中后状态立即结束）与 3 s 自动到期、
 * 耐力恢复、耐力不足、假人横扫受击、英雄 2 s 重置、假人 2 s 重置与自动锁敌。
 */
UCLASS()
class TRAIN_API ATrainSmokeTestGameMode : public ATrainGameMode
{
	GENERATED_BODY()

public:
	ATrainSmokeTestGameMode();

	virtual void StartPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	enum class EStep : int32
	{
		Start,
		InputPress, InputCheck, InputRelease,
		MissPress, MissCheck,
		TargetLoseCheck,
		BackToRangeCheck,
		Basic1Press, Basic1Check,
		BasicIntervalPress, BasicIntervalCheck,
		Basic2Wait, Basic2Press, Basic2Check,
		QPress, QCheck,
		QCooldownPress, QCooldownCheck,
		QWaitReady, Q2Press, Q2Check,
		MeleeTeleport, MeleeWait,
		DodgeWaitWindup, DodgeWaitSuccess, DodgeCheck,
		StaminaRegenWait, StaminaRegenCheck,
		StaminaInsuffPress, StaminaInsuffCheck,
		EnhancedExpireWait, EnhancedExpireCheck,
		DodgeAttackWaitWindup, DodgeAttackWaitSuccess,
		DodgeAttackPress, DodgeAttackCheck,
		BasicAfterDodgeAttackWait, BasicAfterDodgeAttackPress, BasicAfterDodgeAttackCheck,
		HitWait, HitCheck,
		HeroDeathWait, HeroDeathCheck,
		HeroResetWait, HeroResetCheck,
		DummyKillTeleport, DummyKillWait, DummyKillPress, DummyKillCheck,
		TargetClearedCheck, DummyResetWait, DummyResetCheck,
		Done,
	};

	void Enter(EStep NewStep, float TimeoutSeconds);
	void TickStep();
	bool HasLog(const FString& Needle) const;
	void Check(bool bCondition, const FString& What);
	void Finish();

	float Now() const;
	void TeleportHero(const FVector& Location);

	UPROPERTY(Transient)
	TObjectPtr<ATrainBaseHero> Hero;

	UPROPERTY(Transient)
	TObjectPtr<ATrainDummy> Dummy;

	EStep Step = EStep::Start;
	float StepStartTime = 0.f;
	float StepTimeout = 15.f;
	float TestStartTime = 0.f;
	float FirstBasicTime = 0.f;
	float QPressTime = 0.f;
	float DodgeCallTime = 0.f;
	float EnhancedExpectedEndTime = 0.f;
	float DodgeAttackTime = 0.f;
	float DummyDeathTime = 0.f;
	FVector InitialHeroLocation = FVector::ZeroVector;
	FVector InputStartLocation = FVector::ZeroVector;
	int32 InputTestIndex = 0;
	int32 PassCount = 0;
	int32 FailCount = 0;
	bool bTestFinished = false;
};
