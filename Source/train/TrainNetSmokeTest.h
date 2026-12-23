#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TrainGameMode.h"
#include "TrainNetSmokeTest.generated.h"

class ATrainBaseHero;
class ATrainDummy;
class ATrainGameState;
class APlayerController;

/**
 * 无头联机冒烟测试（仅由命令行显式选用，不参与正常运行）：
 *   服务器：UnrealEditor-Cmd.exe train.uproject "/Game/Dev/L_CombatGym?game=/Script/train.TrainNetSmokeTestGameMode?listen" -game -nullrhi -abslog=<file>
 *   客户端：UnrealEditor-Cmd.exe train.uproject "/Game/Dev/L_CombatGym?game=/Script/train.TrainNetSmokeTestClientGameMode" -game -nullrhi -abslog=<file>
 * 流程：服务器把远端英雄传送到假人 X-350 处（普攻 4m 内、假人横扫 3m 外）→ 客户端断言复制到本地的
 * 假人 10000、英雄 1000/100、锁敌目标 → 客户端调用 ServerTryBasicAttack（真实输入 RPC 路径）→
 * 两端断言假人 9900、日志“普攻 命中 -100”、英雄生命/耐力未变。
 */
UCLASS()
class TRAIN_API ATrainNetSmokeTestGameMode : public ATrainGameMode
{
	GENERATED_BODY()

public:
	ATrainNetSmokeTestGameMode();

	virtual void StartPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	void NotifyClientFinished(bool bOk);

private:
	enum class EStage : int32
	{
		WaitForRemoteHero,
		TeleportAndSettle,
		WaitServerHit,
		WaitQSkill,
		WaitDummyHit,
		WaitDodgeSuccess,
		WaitEnhancedHit,
		WaitClientFinished,
		Done,
	};

	float Now() const;
	void Enter(EStage NewStage, float TimeoutSeconds);
	void Check(bool bCondition, const FString& What);
	void Finish(bool bPass, const FString& Reason);
	void RequestExit();
	bool HasLog(const FString& Needle) const;
	APlayerController* FindRemotePC() const;

	UPROPERTY(Transient)
	TObjectPtr<ATrainBaseHero> RemoteHero;

	UPROPERTY(Transient)
	TObjectPtr<ATrainDummy> Dummy;

	EStage Stage = EStage::WaitForRemoteHero;
	float StageStartTime = 0.f;
	float StageTimeout = 60.f;
	float TestStartTime = 0.f;
	float TeleportTime = 0.f;
	float ExitAtTime = 0.f;
	bool bInitialChecksDone = false;
	bool bClientFinished = false;
	bool bClientOk = false;
	bool bFinished = false;
	bool bExitRequested = false;
	bool bPassed = false;
	int32 PassCount = 0;
	int32 FailCount = 0;
};

/** 服务器生成、归属远端客户端的复制监控者：客户端在自己的世界断言复制结果，并通过 ServerFinish 回报。 */
UCLASS()
class TRAIN_API ATrainNetSmokeTestMonitor : public AActor
{
	GENERATED_BODY()

public:
	ATrainNetSmokeTestMonitor();

	virtual void Tick(float DeltaSeconds) override;

	UFUNCTION(Server, Reliable)
	void ServerFinish(bool bOk);

private:
	enum class EClientStage : int32
	{
		WaitReplicated,
		WaitTargetLock,
		WaitHitReplicated,
		WaitQSkillReplicated,
		WaitInRangeDummyHit,
		WaitDodgeWindup,
		WaitDodgeSuccess,
		WaitEnhancedHitReplicated,
		Finishing,
		Done,
	};

	float Now() const;
	void Enter(EClientStage NewStage, float TimeoutSeconds);
	void Check(bool bCondition, const FString& What);
	void FinishClient(bool bPass, const FString& Reason);
	bool HasLog(const FString& Needle) const;
	void FindLocalHeroAndDummy();

	UPROPERTY(Transient)
	TObjectPtr<ATrainBaseHero> Hero;

	UPROPERTY(Transient)
	TObjectPtr<ATrainDummy> Dummy;

	EClientStage Stage = EClientStage::WaitReplicated;
	float StageStartTime = 0.f;
	float StageTimeout = 60.f;
	float ExitAtTime = 0.f;
	int32 PassCount = 0;
	int32 FailCount = 0;
	bool bFinished = false;
};

/** 客户端启动用的本地 GameMode：先加载本地地图，2 秒后把本机连接到监听服务器（默认端口 7777）。 */
UCLASS()
class TRAIN_API ATrainNetSmokeTestClientGameMode : public ATrainGameMode
{
	GENERATED_BODY()

public:
	ATrainNetSmokeTestClientGameMode();

	virtual void StartPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	float StartTime = 0.f;
	bool bTravelRequested = false;
};
