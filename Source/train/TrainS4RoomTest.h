#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tickable.h"
#include "TrainS4RoomTest.generated.h"

class APlayerController;
class ATrainPlayerController;
class ATrainBaseHero;
class ATrainBoss;
class ATrainGameState;
class UWorld;

/**
 * S4 联机测试驱动（仅命令行显式启用，跨图存活）：
 *   -TrainS4RoomRole=Host|Client|Rejected
 *   -TrainS4RoomAddress=127.0.0.1:7777
 *
 * Host：个人世界 → F 建房 Listen Server → 接受 Client 申请 → 定位冲突校验 → 准备校验 → 开始副本 →
 *       击倒 Client（15s 后房主按住救援，共享复活 5→4）→ 再次击倒 Client 让其 15s 后按 F 自救（4→3）→
 *       清第 1 波 → Boss_1 → Boss_2 → 通关 → 房主开箱 → 等 Client 开箱 → 出口确认退出 → 回大世界队伍保留 →
 *       二次进本 → 等待 Rejected 进程连接被拒窗口 → 放弃确认 → 回大世界档案不变。
 * Client：加入 → 虚影申请 → 被接受 → 定位/准备同步 → 进本 → 倒地/被救援/倒地/自救 →
 *         通关 → 本地开箱（档案钥匙 5→4、背包 +1、已处理 +1）→ 房主退出回大世界 → 二次进本 → 放弃回大世界，档案保持。
 * Rejected：Host 在副本中时尝试连接 → 被拒“副本已开始，无法加入” → 留在个人世界并看到可读提示。
 */
UCLASS()
class TRAIN_API UTrainS4RoomTestSubsystem : public UGameInstanceSubsystem, public FTickableGameObject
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
		HostRoleReadyChecks,
		HostWaitDungeon,
		HostDownClientA,
		HostWaitClientDownedA,
		HostRescueClient,
		HostWaitRescueDone,
		HostDownClientB,
		HostWaitSelfRevive,
		HostKillWave1,
		HostWaitCheckpoint1,
		HostBoss1Checks,
		HostWaitBoss2,
		HostBoss2Checks,
		HostWaitCleared,
		HostChest,
		HostWaitClientChest,
		HostExitConfirm,
		HostWaitWorldBack,
		HostSecondRun,
		HostWaitSecondDungeon,
		HostAIAttackTest,
		HostDownAIsForWipe,
		HostWaitAllDownedRestore,
		HostAIReviveTest,
		HostWaitRejectedWindow,
		HostAbandonConfirm,
		HostWaitAbandonWorld,
		HostKeepAlive,
		// Client
		ClientWaitPersonal,
		ClientJoinLoop,
		ClientWaitApplicant,
		ClientWaitAccepted,
		ClientWaitRoleReady,
		ClientWaitDungeon,
		ClientWaitDownedA,
		ClientWaitReviveA,
		ClientWaitDownedB,
		ClientWaitSelfRevive,
		ClientWaitCleared,
		ClientWaitChest,
		ClientWaitExitWorld,
		ClientWaitSecondDungeon,
		ClientWaitAISync,
		ClientWaitAbandonWorld,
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
	int32 CountAliveMobs(UWorld* World) const;
	ATrainBoss* FindBoss(UWorld* World, const FString& EnemyId) const;
	ATrainBaseHero* GetHeroForPC(APlayerController* PC) const;
	int32 FindApplicantSlot(const FString& ProfileId) const;
	bool InitLocalProfileForTest(const FString& ExpectedId, int32 Keys, int32 Glory);
	void SendKey(const FKey Key, bool bPressed);

	ERole Role = ERole::None;
	EStage Stage = EStage::Start;
	double StageStart = 0.0;
	double StageTimeout = 30.0;
	double ActiveStart = 0.0;
	double ApplicantSeenAt = 0.0;
	double LastRetryAt = -10.0;
	double SubStart = 0.0;
	int32 PassCount = 0;
	int32 FailCount = 0;
	bool bActive = false;
	bool bFinished = false;
	FString Address;

	// 跨阶段数据（Host）
	int32 KeysBeforeChest = 0;
	int32 BagBeforeChest = 0;
	int32 ProcBeforeChest = 0;
	int32 MailBeforeChest = 0;
	int32 KeysAfterChest = 0;
	int32 BagAfterChest = 0;
	int32 ProcAfterChest = 0;
	int32 MailAfterChest = 0;
	float FrozenTime = -1.f;
	bool bHostChestRejected = false;
	int32 RejectedWait = 0;
	// 二次进本（含 2 名 AI 队友）AI 行为验证用
	float AITestMobHealthBefore = 0.f;
	bool bAIAttackObserved = false;
	int32 AIWipePhase = 0;
	double AIWaitStart = 0.0;
	FVector AITestStartLoc0 = FVector::ZeroVector;
	FVector AITestStartLoc1 = FVector::ZeroVector;
	bool bAIControllerChecked = false;

	// 跨阶段数据（Client）
	int32 ClientKeysBefore = 0;
	int32 ClientBagBefore = 0;
	int32 ClientProcBefore = 0;
	int32 ClientMailBefore = 0;
};
