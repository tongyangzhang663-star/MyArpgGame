#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tickable.h"
#include "TrainS2RoomTest.generated.h"

/**
 * S2 满员/断线多进程冒烟驱动（仅命令行显式启用）：
 *   -TrainS2RoomRole=Host|Client|Rejected|HostKill|ClientKill
 * Room 子场景：Host + 3 Client 占满 4/4，Rejected 第 5 人尝试加入应被拒绝并看到“队伍已满（4/4）”，随后 Host 结束队伍。
 * Kill 子场景：HostKill + ClientKill，脚本在 CLIENT_KILL_JOINED 后强杀房主进程，客户端应在 2s 内回个人世界并提示“房主已离开”。
 */
UCLASS()
class TRAIN_API UTrainS2RoomTestSubsystem : public UGameInstanceSubsystem, public FTickableGameObject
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
		Rejected,
		HostKill,
		ClientKill,
		HostBusy,
	};

	enum class EStage : uint8
	{
		Start,
		// 4 人房主
		HostWaitPersonal,
		HostReleaseF,
		HostWaitHosting,
		HostWaitClients,
		HostVerifyFour,
		HostWaitFifth,
		HostEnd,
		HostWaitEndDone,
		// 满员客户端
		ClientWaitPersonal,
		ClientJoinLoop,
		ClientWaitConnected,
		ClientCheckFull,
		ClientWaitHostEnd,
		ClientCheckHostEnd,
		// 第 5 人
		RejWaitPersonal,
		RejJoin,
		RejWaitReject,
		RejCheck,
		// 强杀房主
		HKWaitPersonal,
		HKReleaseF,
		HKWaitHosting,
		HKWaitClient,
		HKReady,
		// 房主强杀后的客户端
		CKWaitPersonal,
		CKJoinLoop,
		CKWaitConnected,
		CKWaitFailure,
		CKWaitBack,
		CKCheckBack,
		// 端口被占用时的房主
		HBWaitPersonal,
		HBReleaseF,
		HBWaitFailure,
	};

	void Enter(EStage NewStage, float TimeoutSeconds);
	void TickHost();
	void TickClient(const FString& OwnProfile);
	void TickRejected();
	void TickHostKill();
	void TickClientKill();
	void TickHostBusy();
	void Check(bool bCondition, const FString& What);
	void Finish();
	bool HasMemberWithProfile(const FString& ProfileId, bool* bOutIsHost = nullptr) const;
	FString GetOwnProfile() const;
	FString RoleTag() const;
	void SimulatePressReleasePcKey(const FKey Key);

	ERole Role = ERole::None;
	EStage Stage = EStage::Start;
	double StageStart = 0.0;
	double StageTimeout = 30.0;
	double ActiveStart = 0.0;
	double FailureSeenAt = 0.0;
	int32 PassCount = 0;
	int32 FailCount = 0;
	bool bActive = false;
	bool bFinished = false;
	FString Address;
};
