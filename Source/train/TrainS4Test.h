#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tickable.h"
#include "TrainS4Test.generated.h"

class ATrainBaseHero;
class ATrainBoss;
class ATrainDungeonChest;
class ATrainDungeonExit;
class ATrainGameMode;
class ATrainGameState;
class ATrainMob;
class ATrainPlayerController;
class ATrainPlayerState;
class UTrainGameData;
class UTrainProfileSubsystem;
class UTrainSessionSubsystem;
class UWorld;

/**
 * S4 无头单进程自动化测试驱动（仅命令行显式启用）：
 *   UnrealEditor-Cmd.exe train.uproject /Game/Dev/L_CombatGym -game -nullrhi -unattended -nosplash
 *     -log -stdout -FullStdOutLogOutput -TrainAutoEnterPersonalWorld -ProfileId=Test_S4Unit -TrainS4Unit
 *
 * 用 GameInstanceSubsystem 而不是 GameMode：进出副本会 OpenLevel 切换地图，GameMode 会被替换，
 * GameInstance 子系统跨图存活，能继续驱动 大世界 → 单人副本 → 通关 → 退出回大世界 → 再进 → 放弃 全流程。
 *
 * 覆盖：15 表加载/S4 数值、大世界 3 小怪/复活点/障碍/-TrainNoWorldMobs 走默认生成、小怪击杀与 8s 重生、
 * 大世界死亡 F 原地复活、定位增益（强攻/对抗/辅助）、G 单人进本、入口/已在副本拒绝理由、克隆 15/20/10 装等乘区、
 * 三波流程/检查点/复活次数重置、Boss 招式中断→破韧→虚弱 5s→无动作→韧性回满、虚弱伤害乘区核对、
 * 通关清敌/计时停止/宝箱与出口生成、开箱奖励（钥匙/背包/最高+2/+4/已开防重复/落盘）、出口 F 确认退出回大世界、
 * 再进副本中途放弃（不改档案）回大世界。
 * 单人无法覆盖的多人规则（倒地 15s 自救/队友按住 F 1.5s 救援/全队真人同时倒地才团灭/门限拒绝/房主强杀）留给
 * TrainS4RoomTest + Tools/ue/run_s4_room_test.ps1。
 */
UCLASS()
class TRAIN_API UTrainS4TestSubsystem : public UGameInstanceSubsystem, public FTickableGameObject
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// FTickableGameObject
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool IsTickable() const override { return bActive && !bFinished; }

private:
	enum class EStage : uint8
	{
		Boot = 0,
		WorldChecks,
		HitMob,
		WaitMobRespawn,
		WorldDeath,
		WaitWorldDeadHold,
		WaitWorldRevive,
		StartSingle,
		WaitDungeonEnter,
		WaitWave1,
		KillWave1,
		WaitCheckpoint1,
		WaitBoss1,
		Boss1Cast,
		WaitBoss1WeakEnd,
		KillBoss1,
		WaitBoss2,
		Boss2Cast,
		KillBoss2,
		WaitCleared,
		ChestTests,
		WaitChestResult,
		ExitTests,
		WaitExitModal,
		WaitWorldBack,
		AbandonEnter,
		WaitAbandonDungeon,
		WaitAbandonConfirm,
		WaitAbandonWorld,
		WipeReenter,
		WaitWipeDungeon,
		WaitWipeRestore,
		WaitWipeRespawn,
		WipeTimeout,
		WaitWipeTimeoutRestore,
		WaitWipeTimeoutRespawn,
		Done,
	};

	// 基础
	void Enter(EStage NewStage, float TimeoutSeconds);
	void Check(bool bCondition, const FString& What);
	void Finish();
	void SendKey(const FKey Key, bool bPressed);
	ATrainPlayerController* GetPC(UWorld* World) const;
	ATrainBaseHero* GetHero(UWorld* World) const;
	ATrainGameState* GetGS(UWorld* World) const;
	ATrainGameMode* GetGM(UWorld* World) const;
	UTrainSessionSubsystem* GetSession() const;
	UTrainProfileSubsystem* GetProfile() const;
	int32 CountAliveMobs(UWorld* World, TMap<FString, int32>* OutIds = nullptr) const;
	int32 CountAliveEnemies(UWorld* World) const;
	ATrainBoss* FindBoss(UWorld* World, const FString& EnemyId) const;

	// 测试块
	void RunDataAndWorldChecks(UWorld* World, ATrainPlayerController* PC, ATrainBaseHero* Hero, ATrainGameState* GS, ATrainGameMode* GM);
	void RunRoleChecks(UWorld* World, ATrainPlayerController* PC, ATrainBaseHero* Hero);

	// 状态
	bool bActive = false;
	bool bFinished = false;
	EStage Stage = EStage::Boot;
	double StageStart = 0.0;
	double StageTimeout = 40.0;
	double ActiveStart = 0.0;
	int32 PassCount = 0;
	int32 FailCount = 0;

	// 跨阶段数据
	FString ProfileId;
	FVector WorldSpawn = FVector::ZeroVector;
	FVector DeathLocation = FVector::ZeroVector;
	TWeakObjectPtr<ATrainMob> MeleeMob;
	float MobKillWorldTime = 0.f;
	TWeakObjectPtr<ATrainBoss> Boss1Actor;
	TWeakObjectPtr<ATrainBoss> Boss2Actor;
	int32 KeysBeforeChest = 0;
	int32 BagBeforeChest = 0;
	int32 ProcBeforeChest = 0;
	int32 MailBeforeChest = 0;
	int32 KeysAfterChest = 0;
	int32 BagAfterChest = 0;
	int32 ProcAfterChest = 0;
	int32 MailAfterChest = 0;
	int32 AbandonKeysBefore = 0;
	int32 AbandonBagBefore = 0;
	int32 AbandonProcBefore = 0;
	int32 AbandonMailBefore = 0;
	float ClearedTimeRemaining = 0.f;
	float WipeTimeBefore = 0.f;
	float Boss1HpBeforeWeakHit = 0.f;
	FVector Boss1BreakLoc = FVector::ZeroVector;
	FVector Boss2BreakLoc = FVector::ZeroVector;
	bool bBreakCastDetected = false;
	bool bBreakMovedDetected = false;
};