#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tickable.h"
#include "TrainS5Test.generated.h"

class ATrainBaseHero;
class ATrainPlayerController;
class ATrainPlayerState;
class UTrainGameData;
class UTrainProfileSubsystem;
class UTrainSessionSubsystem;
class UWorld;

/**
 * S5 无头单进程自动化测试驱动（仅命令行显式启用）：
 *   UnrealEditor-Cmd.exe train.uproject /Game/Dev/L_CombatGym -game -nullrhi -unattended -nosplash
 *     -log -stdout -FullStdOutLogOutput -TrainAutoEnterPersonalWorld -ProfileId=Test_S5Unit -TrainS5Unit
 *
 * 覆盖 S5 验收：18 表/86 行与 S5 表数据、新档案 v3 默认态与初始铭文、属性快照/19 项顺序、
 * 测试包 -TrainGrantS5Kit、装备 5 件套（炽焰/霜誓）、宝石镶嵌/卸下、铭文装备/卸下、分解、
 * 宝箱（钥匙/掉落/防重复/背包满溢出邮件/邮箱满整体回滚/邮件领取）、升级（武器/技能/流脉/天赋）、
 * 保存失败回滚等价性与重新读档持久化、PS/英雄属性同步、伤害公式（普攻/Q）、冷却缩减、荣耀装等、
 * 角色界面（打开/切页/宝石与分解弹窗/B+F4/互斥）。
 * 联机房主-客户端养成同步留给 TrainS5RoomTest + Tools/ue/run_s5_room_test.ps1。
 */
UCLASS()
class TRAIN_API UTrainS5TestSubsystem : public UGameInstanceSubsystem, public FTickableGameObject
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
		CoreAndGrowthChecks,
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

	int32 FindBagIndex(const TArray<struct FTrainProfileItem>& Bag, const TCHAR* Kind, const TCHAR* DefinitionId) const;
	int32 FindBagIndexById(const TArray<struct FTrainProfileItem>& Bag, const FString& InstanceId) const;
	bool DoOp(const FString& Op, int32 SlotIndex, const FString& Arg, FString& OutMessage);
	bool RefreshAfterMutation(FString& OutMessage);

	void RunCoreAndGrowthChecks(UWorld* World, ATrainPlayerController* PC, ATrainBaseHero* Hero, ATrainPlayerState* PS);
	void RunPanelChecks();

	// 状态
	bool bActive = false;
	bool bFinished = false;
	EStage Stage = EStage::Boot;
	double StageStart = 0.0;
	double StageTimeout = 40.0;
	double ActiveStart = 0.0;
	double PersonalWorldStart = 0.0;
	int32 PanelStep = 0;
	int32 PassCount = 0;
	int32 FailCount = 0;
};
