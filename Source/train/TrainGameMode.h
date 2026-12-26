#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "TrainGameMode.generated.h"

class APlayerController;
class APawn;
class ATrainPlayerState;
class ATrainPlayerController;
class ATrainAICompanion;
class ATrainBaseHero;
class ATrainBaseEnemy;

/**
 * 游戏 GameMode（仅服务器）：指定默认 Pawn / PlayerController / GameState，
 * 登录时分配 PlayerSlot / TeamId / ProfileId 到 PlayerState，并按槽位选择出生点。
 *
 * S3：
 *  - 非房主连接先以虚影代理（ATrainShadowProxy）进入，登记为入队申请；房主接受后转实体 ATrainBaseHero。
 *  - 房主世界（Listen Server）托管 AI 队友：补充/移除/自动补满与真人加入时自动替换。
 *  - 房主档案的 worldProgress 通过 GameState 共享并写回房主档案（只在服务器权威端）。
 */
UCLASS()
class TRAIN_API ATrainGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ATrainGameMode();

	virtual void BeginPlay() override;
	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage) override;
	virtual void PostLogin(APlayerController* NewPlayer) override;
	virtual void Logout(AController* Exiting) override;
	virtual AActor* ChoosePlayerStart_Implementation(AController* Player) override;
	virtual APawn* SpawnDefaultPawnFor_Implementation(AController* NewPlayer, AActor* StartSpot) override;

	// ---- S3 虚影代理 / 入队申请 ----
	/** 房主接受指定槽位的虚影代理申请：1 帧内转为实体队员。 */
	bool AcceptApplicantBySlot(int32 PlayerSlot);
	/** 房主拒绝（或超时）指定槽位的申请：通知客户端返回个人世界。 */
	bool RejectApplicantBySlot(int32 PlayerSlot, bool bTimedOut = false);
	bool RejectApplicantByProfileId(const FString& ProfileId, bool bTimedOut = false);
	/** 客户端上报档案/英雄/定位：更新 PlayerState 与申请信息。 */
	void NotifyPlayerIdentity(ATrainPlayerState* PS, const FString& ProfileId, const FString& HeroId, const FString& RoleId);

	// ---- S3 AI 队友（房主 Listen Server 权威端） ----
	/** 补充 1 名 AI 队友（human + AI 上限 4，AI 上限 3）。CompanionId 为空时按 Companions.csv 顺序取未使用者。 */
	ATrainAICompanion* AddAICompanion(const FString& CompanionId = FString());
	void RemoveAICompanion(ATrainAICompanion* Companion, const FString& Message = FString());
	/** 移除最后补充的一名 AI（真人入队满员时自动替换）；返回是否移除。 */
	bool RemoveOneAICompanion(const FString& Message = FString());
	int32 GetAcceptedHumanCount() const;
	int32 GetAICount() const;

	// ---- S4：定位 / 准备 / 副本编排（全部服务器权威） ----
	bool IsDungeonWorld() const { return bDungeonWorld; }
	/** 定位：大世界随时可切；副本内倒地/阵亡不可切；副本内检查 对抗<=1 / 辅助<=1。 */
	void RequestSetRole(ATrainPlayerController* PC, FName RoleId);
	void RequestSetReady(ATrainPlayerController* PC, bool bReady);
	/** 开始副本：bSingle=true 为单人（G 键，仅非 PIE 大世界、入口附近、非 Listen Server 房主）；否则房主组队开始（全部真人已准备 + 房主在入口 300cm 内 + 定位合法）。 */
	bool RequestStartDungeon(ATrainPlayerController* RequestingPC, bool bSingle);
	bool CanStartDungeon(ATrainPlayerController* HostPC, bool bSingle, FString* OutReason) const;
	/** F 交互：大世界死亡复活 / 副本内自救或救援 / 通关后宝箱与出口 / 大世界入口。 */
	void HandleInteract(ATrainPlayerController* PC);
	/** F 松开：中断按住式救援（副本内救援需按住 1.5s）。 */
	void HandleInteractReleased(ATrainPlayerController* PC);
	/** G 交互：大世界入口附近开始单人副本。 */
	void HandleSecondaryInteract(ATrainPlayerController* PC);
	bool RequestOpenChest(ATrainPlayerController* PC);
	/** 通关后房主确认退出副本（读条/弹窗确认后调用）。 */
	bool ConfirmExitDungeon(ATrainPlayerController* HostPC);
	/** 远程客户端开箱回报：服务器登记已开并广播结果（客户端档案由客户端本地生成与保存）。 */
	void ConfirmChestOpenServer(ATrainPlayerController* PC, bool bSuccess, const FString& Message);

	// ---- S6：大世界击杀掉落（全员各自独立结算） ----
	/** 大世界三类小怪被真人玩家击杀：服务器为世界内每个真人玩家独立掷点，本机直接入档，客机经 RPC 本地入档。 */
	void HandleWorldMobKilled(ATrainBaseEnemy* Mob, const FString& KillerProfileId);
	/** 远程客户端回报本地掉落入档结果（服务器记录日志，便于诊断与联机测试）。 */
	void ConfirmWorldKillRewardServer(ATrainPlayerController* PC, const FString& EventId, bool bSuccess, const FString& Message);
	/** 测试/诊断：最近一次大世界击杀掉落的目标数量、本机结算数与发包数。 */
	int32 GetLastWorldKillTargetCount() const { return LastWorldKillTargetCount; }
	int32 GetLastWorldKillLocalApplied() const { return LastWorldKillLocalApplied; }
	int32 GetLastWorldKillRemoteSent() const { return LastWorldKillRemoteSent; }
	/** 副本内（含中途）发起退出/放弃：房主或单人立即确认弹出；成员发起退出请求提示房主。 */
	void RequestExitOrAbandon(ATrainPlayerController* PC);
	bool RequestAbandonDungeon(ATrainPlayerController* HostPC);
	FString GetDungeonHostStartHint(ATrainPlayerController* HostPC) const;

private:
	int32 NextPlayerSlot = 0;
	double LastAICheckTime = -10.0;
	bool bS2CompatAutoAccept = false;

	/** 登录过程中临时保存槽位：Super::PostLogin 内 RestartPlayer -> ChoosePlayerStart 会用到。 */
	TMap<TWeakObjectPtr<APlayerController>, int32> PendingSlots;

	void TickAutoFillAI();
	bool IsHostProfileAIFillEnabled() const;
	void ClearApplicantPawn(ATrainPlayerController* PC);

	// ---- S4 副本运行时 ----
	bool bDungeonWorld = false;
	bool bDungeonStarted = false;
	bool bRestoringParty = false;
	bool bDungeonSingle = false;

	/** 跨图恢复：槽位顺序档案（索引=槽位）与房主档案。 */
	TArray<FString> RestoreSlots;
	FString RestoreHostProfile;
	TArray<FString> PendingRestoreCompanions;
	TSet<FString> RestoredProfiles;
	int32 RestoredPlayers = 0;

	/** S6：每个小怪出生点的击杀序号（事件 ID 唯一性）与最近一次击杀掉落诊断计数。 */
	TMap<FString, int32> WorldKillSeqBySpawn;
	int32 LastWorldKillTargetCount = 0;
	int32 LastWorldKillLocalApplied = 0;
	int32 LastWorldKillRemoteSent = 0;

	/** 副本波次状态：DungeonWaveIndex=当前波次(1..3)；WaitingSpawn 时 WaveToSpawn 倒计时 SpawnDelayRemaining 后刷新。 */
	int32 DungeonWaveIndex = 0;
	int32 WaveToSpawn = 0;
	bool bWaitingWaveSpawn = false;
	float WaveSpawnDelayRemaining = 0.f;
	bool bWaveActive = false;
	float SpawnWarningRemaining = 0.f;
	TWeakObjectPtr<class ATrainBaseEnemy> ActiveBossActor;
	TWeakObjectPtr<class ATrainDungeonChest> DungeonChestActor;
	TWeakObjectPtr<class ATrainDungeonExit> DungeonExitActor;
	TArray<TWeakObjectPtr<class ATrainBaseEnemy>> WaveEnemies;
	TArray<FString> Wave1Ids;
	FString Wave2BossId;
	FString Wave3BossId;
	float ReviveDelaySeconds = 15.f;
	float RescueHoldSeconds = 1.5f;
	float AggroWindowSeconds = 10.f;
	int32 ReviveCountDefault = 5;
	float TimeLimitSeconds = 900.f;
	int32 RequiredGloryDefault = 10;

	void InitDungeonWorld();
	void InitWorldExtra();
	/** 跨图后把新世界 Listen Server 的监听端口重绑回旧世界端口（PIE 下 LoadMap 不接受 URL 的 Port 选项）。 */
	void EnsureListenPortForTravel();
	void TickDungeon(float DeltaSeconds);
	void SpawnWorldMobsAndMarkers();
	class ATrainBaseEnemy* SpawnDungeonEnemy(FName EnemyId, const FVector& Loc, float SpawnDelay, bool bBoss);
	void ScheduleWave(int32 InWave, float Delay);
	void SpawnWave(int32 InWave);
	void ActivateCheckpoint(int32 InCheckpoint);
	void HandleDungeonCleared();
	void HandleDungeonWipe(const FString& Reason);
	void ClearDungeonEnemiesAndProjectiles();
	void RestoreAllHumansAndAI(const FVector& Loc);
	void TickDungeonWaves(float DeltaSeconds);
	ATrainBaseHero* GetHeroForPC(ATrainPlayerController* PC) const;
	ATrainPlayerController* FindHostPC() const;
	ATrainPlayerController* FindPCByProfile(const FString& ProfileId) const;
	void BuildRestoreRoster(TArray<FString>& OutSlots, FString& OutHostProfile) const;
	/** 跨图恢复应等待的真人数量（只统计 RestoreSlots 中的非空档案；槽位空洞不算玩家）。 */
	int32 GetRestoreExpectedPlayerCount() const;
	void CollectHostCompanionIds(TArray<FString>& OutIds) const;
	void TravelToMap(const FString& MapName, bool bAsListenServer, bool bRestoreParty);
	void RestoreCompanionSpawn();
	bool SaveHostProfileSafe(const FString& Reason);
	bool IsHostOrSingle(const ATrainPlayerController* PC) const;
	void BroadcastBanner(const FString& Message, float Seconds = 3.f);
	bool IsRoleAllowedForDungeon(const UWorld* World, const FString& RoleId, const FString& IgnoreProfileId, FString* OutReason) const;
	bool IsPartyPreparedForDungeon(ATrainPlayerController* HostPC, bool bSingle, FString* OutReason) const;
	void RefreshRoleBonuses(const FString& ChangedProfileId);
	void HandleIdentityInRestore(ATrainPlayerController* PC);
};

/** S4：在本地玩家档案上执行开箱奖励（消耗 1 把钥匙、按历史最高 +2/+4 生成装备/材料并保存档案；客户端/房主/单人通用）。 */
TRAIN_API bool TrainApplyChestRewardToLocalProfile(UWorld* World, const FString& DungeonId, FString& OutMessage);

/** S4：构造 Listen Server 的 ServerTravel 绝对 URL；ListenPort>0 时显式带上 ?Port=，保证 PIE/多实例跨图后监听端口不变（客户端才能重连进新地图）。 */
TRAIN_API FString TrainBuildListenTravelURL(const FString& MapName, int32 ListenPort);

/** S4：把 Listen Server 的监听端口重建为 DesiredPort（PIE 下跨图后新世界会回落默认端口，需要重绑回旧端口）。返回是否成功监听在目标端口。 */
TRAIN_API bool TrainRebindListenPort(UWorld* World, int32 DesiredPort);

/** S4：读取当前世界 Listen Server 的监听端口；非 Listen Server 或无 NetDriver 返回 0。 */
TRAIN_API int32 TrainGetCurrentListenPort(const UWorld* World);
