#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tickable.h"
#include "TrainS6Test.generated.h"

class ATrainBaseEnemy;
class ATrainBaseHero;
class ATrainPlayerController;
class ATrainPlayerState;
class UTrainGameData;
class UTrainProfileSubsystem;
class UTrainSessionSubsystem;
class UWorld;

/**
 * S6 无头单进程自动化测试驱动（仅命令行显式启用）：
 *   UnrealEditor-Cmd.exe train.uproject /Game/Dev/L_CombatGym -game -nullrhi -unattended -nosplash
 *     -log -stdout -FullStdOutLogOutput -TrainAutoEnterPersonalWorld -ProfileId=Test_S6Unit -TrainS6Unit
 *
 * 覆盖 S6 验收：19 表/98 行与 Recipes/Drops 数据、负向注入校验、合成 4 配方与错误路径/回滚、
 * 大世界击杀掉落掷点/应用/溢出邮件/满邮箱与存档失败回滚/幂等、小怪击杀触发/排除假人与副本与无来源、
 * 重生后再次结算、E 合成页签与确认弹窗/F4 层级/页签记忆/互斥。
 * 联机掉落与合成留给 TrainS6RoomTest + Tools/ue/run_s6_room_test.ps1。
 */
UCLASS()
class TRAIN_API UTrainS6TestSubsystem : public UGameInstanceSubsystem, public FTickableGameObject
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
		CoreChecks,
		WaitRespawn,
		RespawnChecks,
		WaitPanel,
		PanelChecks,
		Done,
	};

	void Enter(EStage NewStage, float TimeoutSeconds);
	void Check(bool bCondition, const FString& What);
	void Finish();
	void SendKey(const FKey Key, bool bPressed);
	void SendSlateKey(const FKey Key, bool bPressed);
	ATrainPlayerController* GetPC(UWorld* World) const;
	ATrainBaseHero* GetHero(UWorld* World) const;
	ATrainPlayerState* GetPS(UWorld* World) const;
	UTrainSessionSubsystem* GetSession() const;
	UTrainProfileSubsystem* GetProfile() const;
	UTrainGameData* GetData(UWorld* World) const;

	int32 CountBagKind(const TArray<struct FTrainProfileItem>& Bag, const TCHAR* Kind, const TCHAR* DefinitionId) const;
	ATrainBaseEnemy* FindMob(UWorld* World, const TCHAR* DefinitionId) const;
	bool DoOp(const FString& Op, int32 SlotIndex, const FString& Arg, FString& OutMessage);

	bool RestoreTempTables(const FString& SourceDir, const FString& TempDir);
	bool InjectExpectFail(UTrainGameData* Data, const FString& TempDir, const FString& TableName, const FString& NewContent, const FString& ExpectedFragment, const FString& CaseName);
	bool ReplaceExpectFail(UTrainGameData* Data, const FString& SourceDir, const FString& TempDir, const FString& TableName, const FString& OldText, const FString& NewText, const FString& ExpectedFragment, const FString& CaseName);
	bool AppendExpectFail(UTrainGameData* Data, const FString& SourceDir, const FString& TempDir, const FString& TableName, const FString& AppendedLine, const FString& ExpectedFragment, const FString& CaseName);

	void RunDataChecks(UWorld* World, UTrainGameData* Data);
	void RunSynthesizeChecks(UWorld* World, ATrainPlayerController* PC, ATrainPlayerState* PS);
	void RunDropChecks(UWorld* World, ATrainPlayerController* PC, ATrainPlayerState* PS);
	void RunKillTriggerChecks(UWorld* World, ATrainPlayerController* PC, ATrainPlayerState* PS);
	void RunRespawnChecks(UWorld* World, ATrainPlayerController* PC, ATrainPlayerState* PS);
	void RunPanelChecks(UWorld* World, ATrainPlayerController* PC);
	void PreparePanelFixture();

	// 状态
	bool bActive = false;
	bool bFinished = false;
	bool bNoMobMode = false;
	EStage Stage = EStage::Boot;
	double StageStart = 0.0;
	double StageTimeout = 40.0;
	double ActiveStart = 0.0;
	double PersonalWorldStart = 0.0;
	double KillWorldTime = 0.0;
	int32 PanelStep = 0;
	int32 PassCount = 0;
	int32 FailCount = 0;
	TWeakObjectPtr<ATrainBaseEnemy> MeleeMob;
	TWeakObjectPtr<ATrainBaseEnemy> RangedMob;
	TWeakObjectPtr<ATrainBaseEnemy> ChargeMob;
};
