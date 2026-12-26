#pragma once

#include "CoreMinimal.h"
#include "TrainGameMode.h"
#include "TrainS2Test.generated.h"

class UTrainGameData;
class UTrainProfileSubsystem;
class UTrainSessionSubsystem;

/**
 * S2 无头自动化测试 GameMode（仅由命令行显式选用，不参与正常运行）：
 *   UnrealEditor-Cmd.exe train.uproject "/Game/Dev/L_CombatGym?game=/Script/train.TrainS2TestGameMode" -game -nullrhi -TrainAutoEnterPersonalWorld
 * 覆盖：12 张数据表加载与 S1 数值、数据表错误注入、档案保存/损坏恢复/损坏重建/v0 迁移/高版本拒绝/多档隔离、
 * 画质档 CVar、地址校验、会话状态与入口交互提示、HUD/游戏内数据驱动数值。
 * 会话多进程流程由 TrainS2SessionTest 驱动子系统与 Tools/ue/run_s2_session_test.ps1 验证。
 */
UCLASS()
class TRAIN_API ATrainS2TestGameMode : public ATrainGameMode
{
	GENERATED_BODY()

public:
	ATrainS2TestGameMode();

	virtual void StartPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	void RunAll();
	void Check(bool bCondition, const FString& What);
	void TestDataTables();
	void TestDataValidation();
	void TestProfiles();
	void TestQuality();
	void TestAddressAndSession();
	void TestWorldData();
	void Finish();

	bool RestoreTempTables();
	bool InjectAndExpect(const FString& TableName, const FString& NewContent, const FString& ExpectedFragment, const FString& CaseName);
	void CleanupTestProfiles();

	FString SourceTablesDir;
	FString TempTablesDir;
	bool bRan = false;
	bool bFinished = false;
	float StartTime = 0.f;
	int32 PassCount = 0;
	int32 FailCount = 0;
};
