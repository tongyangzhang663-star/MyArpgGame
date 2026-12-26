#pragma once

#include "CoreMinimal.h"
#include "TrainGameMode.h"
#include "TrainS3Test.generated.h"

class ATrainAICompanion;
class ATrainBaseHero;
class ATrainDummy;

/**
 * S3 无头自动化测试 GameMode（仅命令行显式选用，不参与正常运行）：
 *   UnrealEditor-Cmd.exe train.uproject "/Game/Dev/L_CombatGym?game=/Script/train.TrainS3TestGameMode" -game -nullrhi -TrainAutoEnterPersonalWorld
 * 覆盖：Companions.csv 第 13 表校验、档案 v2 worldProgress/party 默认值、共享进度累计/升级/保存、
 * 假人战斗进度钩子、虚影代理轻量属性、入队申请超时、组队平台注册/发布/关闭/快速匹配、AI 队友补充/攻击/被复活/复活玩家。
 */
UCLASS()
class TRAIN_API ATrainS3TestGameMode : public ATrainGameMode
{
	GENERATED_BODY()

public:
	ATrainS3TestGameMode();

	virtual void StartPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	void Check(bool bCondition, const FString& What);
	void Finish();
	void Cleanup();

	void Stage0_Sync();
	void Stage1_Check();
	void Stage2_Check();
	void PrepareStage3();
	void Stage3_Check();
	void Stage4_Check();

	TWeakObjectPtr<ATrainDummy> Dummy;
	TWeakObjectPtr<ATrainBaseHero> Hero;
	TWeakObjectPtr<ATrainAICompanion> TestAI;

	FString SourceTablesDir;
	FString TempTablesDir;
	int32 Stage = 0;
	float StartTime = 0.f;
	float StageTime = 0.f;
	int32 PassCount = 0;
	int32 FailCount = 0;
	float BaselineDamage = 0.f;
	bool bFinished = false;
};
