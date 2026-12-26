#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tickable.h"
#include "TrainS3RoomTest.generated.h"

class APlayerController;
class ATrainPlayerController;
class ATrainPlayerState;

/**
 * S3 联机冒烟驱动（仅命令行显式启用）：
 *   -TrainS3RoomRole=Host|Accepted|Rejected|TimedOut
 *   -TrainS3RoomAddress=127.0.0.1:7777
 *
 * Host：个人世界 → 开启 AI 自动补位 → F 建房 → 自动补满 3 AI → 接受 Accepted 申请（虚影→实体、自动移除 1 AI、
 *       客户端伤害计入房主进度、房主击败假人）→ 拒绝 Rejected → 忽略 TimedOut 并等 10s 超时 → 结束队伍并检查房主档案落盘。
 * Accepted：加入 → 等虚影/等待接受 → 被接受成为成员 → 普攻命中假人并看到共享进度 → 房主结束后回个人世界且自己的档案进度未变。
 * Rejected：加入等待接受 → 被拒绝 → 回个人世界并提示“拒绝”。
 * TimedOut：加入等待接受 → 10s 超时 → 回个人世界并提示“超时”。
 */
UCLASS()
class TRAIN_API UTrainS3RoomTestSubsystem : public UGameInstanceSubsystem, public FTickableGameObject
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
		Accepted,
		Rejected,
		TimedOut,
	};

	enum class EStage : uint8
	{
		Start,
		// Host
		HostWaitPersonal,
		HostReleaseF,
		HostWaitHosting,
		HostWaitAI,
		HostWaitApplicant1,
		HostWaitAcceptedDone,
		HostWaitDamage,
		HostWaitDummyKill,
		HostWaitApplicant2,
		HostWaitRejectedDone,
		HostWaitApplicant3,
		HostWaitTimeoutDone,
		HostWaitBeforeEnd,
		HostWaitEndDone,
		// 客户端共用
		WaitPersonal,
		JoinLoop,
		WaitApplicantSeen,
		// Accepted
		WaitAccepted,
		WaitAttackReady,
		WaitProgress,
		WaitHostEnd,
		WaitPersonalAfterAccept,
		// Rejected / TimedOut
		WaitReturned,
		WaitPersonalAfterReturn,
	};

	void Enter(EStage NewStage, float TimeoutSeconds);
	void TickHost();
	void TickAccepted();
	void TickRejected();
	void TickTimedOut();

	void Check(bool bCondition, const FString& What);
	void Finish();
	FString RoleTag() const;
	FString GetOwnProfile() const;
	ATrainPlayerController* GetLocalPC() const;
	APlayerController* FindPlayerControllerByProfile(const FString& ProfileId) const;
	bool HasMemberWithProfile(const FString& ProfileId, bool* bOutIsHost = nullptr) const;
	bool HasShadowPawn(const FString& ProfileId) const;
	bool ReadProfileWorldProgress(const FString& ProfileId, int32& OutLevel, int32& OutKills, int32& OutDamage) const;
	void SendBasicAttackAsClient();

	ERole Role = ERole::None;
	EStage Stage = EStage::Start;
	double StageStart = 0.0;
	double StageTimeout = 30.0;
	double ActiveStart = 0.0;
	double ApplicantSeenAt = 0.0;
	double LastAttackSentAt = -10.0;
	int32 PassCount = 0;
	int32 FailCount = 0;
	bool bActive = false;
	bool bFinished = false;
	bool bAttackLogged = false;
	bool bAcceptedHeroPlaced = false;
	FString Address;
};
