#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tickable.h"
#include "TrainProfile.h"
#include "TrainS5RoomTest.generated.h"

class APlayerController;
class ATrainPlayerController;
class ATrainBaseHero;
class ATrainGameState;
class ATrainPlayerState;
class UWorld;

/**
 * S5 联机养成同步测试驱动（仅命令行显式启用，跨图存活）：
 *   -TrainS5RoomRole=Host|Client|Rejected
 *   -TrainS5RoomAddress=127.0.0.1:7777
 *
 * Host：个人世界发测试包/开箱/穿霜誓 5 件/镶炎晶/卸悟纹/分解/升武器 → 校验快照与伤害 →
 *       F 建房 → 接受 Client → 等待 Client 上报养成摘要并校验房主端属性与伤害 → 双方准备 → 开始副本 →
 *       副本内养成请求被拒（只读）且不改档 → 保活等待 Client/Rejected 完成后退出。
 * Client：个人世界发测试包/开箱/装霜誓头甲/升武器/Q 技能 → 加入房主世界 → 房主批准链式操作
 *         （穿其余 4 件/卸悟纹/镶霜晶/分解 Ember_Head/升流脉 Lv1）→ 校验本机档案与复制回来的 PS 快照 →
 *         准备 → 进本 → 副本内养成请求被拒（本地与房主服务器双重拒绝）且不改档 → 退出。
 * Rejected：Host 在副本中时尝试连接 → 被拒“副本已开始，无法加入” → 留在个人世界。
 */
UCLASS()
class TRAIN_API UTrainS5RoomTestSubsystem : public UGameInstanceSubsystem, public FTickableGameObject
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
	};

	enum class EStage : uint8
	{
		Start,
		// Host
		HostWaitPersonal,
		HostReleaseF,
		HostWaitHosting,
		HostWaitApplicant,
		HostWaitJoined,
		HostWaitClientGrowth,
		HostDamageChecks,
		HostRoleReadyChecks,
		HostWaitDungeon,
		HostDungeonReadOnly,
		HostKeepAlive,
		// Client
		ClientWaitPersonal,
		ClientWaitApplicant,
		ClientWaitAccepted,
		ClientHostWorldOps,
		ClientWaitSelfGrowthSynced,
		ClientWaitDungeon,
		ClientDungeonReadOnly,
		ClientKeepAlive,
		// Rejected
		RejWaitPersonal,
		RejJoin,
		RejWaitReject,
		RejCheck,
	};

	void Enter(EStage NewStage, float TimeoutSeconds);
	void TickHost();
	void TickClient();
	void TickRejected();

	void Check(bool bCondition, const FString& What);
	void Finish();
	FString RoleTag() const;
	FString GetOwnProfile() const;
	ATrainPlayerController* GetLocalPC() const;
	APlayerController* FindPlayerControllerByProfile(const FString& ProfileId) const;
	bool HasMemberWithProfile(const FString& ProfileId, bool* bOutIsHost = nullptr) const;
	ATrainBaseHero* GetHeroForPC(APlayerController* PC) const;
	int32 FindApplicantSlot(const FString& ProfileId) const;
	void SendKey(const FKey Key, bool bPressed);

	ERole Role = ERole::None;
	EStage Stage = EStage::Start;
	double StageStart = 0.0;
	double StageTimeout = 30.0;
	double ActiveStart = 0.0;
	double ApplicantSeenAt = 0.0;
	double SubStart = 0.0;
	int32 PassCount = 0;
	int32 FailCount = 0;
	bool bActive = false;
	bool bFinished = false;
	FString Address;

	// Client 房主世界链式操作状态
	int32 ClientOpIndex = 0;
	double ClientOpIssuedAt = 0.0;
	bool bClientOpChecksDone = false;

	// Client 副本只读检查前的档案快照
	FTrainProfileData ClientBeforeData;
	int64 ClientBeforeRevision = 0;
};
