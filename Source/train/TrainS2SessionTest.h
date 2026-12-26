#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tickable.h"
#include "TrainS2SessionTest.generated.h"

/**
 * S2 会话多进程冒烟驱动（仅由命令行显式启用，不参与正常运行）：
 *   -TrainS2SessionRole=Host|Client -TrainS2SessionAddress=127.0.0.1:7777
 * Host：个人世界入口按 F -> Listen Server -> 成员面板 T（打开）/F4（关闭） -> 客户端加入 -> 移出 -> 重新加入 -> 结束队伍回个人世界。
 * Client：个人世界加入房主 -> 成员数据 -> 被移出回个人世界 -> 重新加入 -> 房主结束后回个人世界。
 * 由 Tools/ue/run_s2_session_test.ps1 启动 1 房主 + 1 客户端并校验双方日志与退出码。
 */
UCLASS()
class TRAIN_API UTrainS2SessionTestSubsystem : public UGameInstanceSubsystem, public FTickableGameObject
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
	enum class ERole : uint8
	{
		None,
		Host,
		Client,
	};

	enum class EStage : uint8
	{
		Start,
		// Host
		HostWaitPersonal,
		HostReleaseF,
		HostWaitHosting,
		HostCheckHosting,
		HostOpenPanel,
		HostWaitPanelOpen,
		HostWaitPanelClosed,
		HostWaitClientJoin,
		HostWaitBeforeKick,
		HostKick,
		HostWaitKickDone,
		HostWaitRejoin,
		HostWaitBeforeEnd,
		HostEndTeam,
		HostWaitEndDone,
		// Client
		ClientWaitPersonal,
		ClientJoinLoop,
		ClientWaitConnected,
		ClientCheckConnected,
		ClientOpenPanel,
		ClientWaitPanelOpen,
		ClientWaitPanelClosed,
		ClientWaitKicked,
		ClientCheckKicked,
		ClientWaitBeforeRejoin,
		ClientRejoinLoop,
		ClientWaitRejoined,
		ClientWaitHostEnd,
		ClientCheckHostEnd,
	};

	void Enter(EStage NewStage, float TimeoutSeconds);
	void TickHost();
	void TickClient();
	void Check(bool bCondition, const FString& What);
	void Finish();
	bool HasMemberWithProfile(const FString& ProfileId, bool* bOutIsHost = nullptr) const;
	FString RoleTag() const;

	ERole Role = ERole::None;
	EStage Stage = EStage::Start;
	double StageStart = 0.0;
	double StageTimeout = 30.0;
	double ActiveStart = 0.0;
	int32 PassCount = 0;
	int32 FailCount = 0;
	bool bActive = false;
	bool bFinished = false;
	FString Address;
	FString LastAttemptLog;
	int32 RetryCount = 0;
};
