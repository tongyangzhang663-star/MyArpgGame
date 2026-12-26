#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "TrainProfile.h"
#include "TrainGameState.generated.h"

class ATrainBaseEnemy;
class ATrainAICompanion;

USTRUCT(BlueprintType)
struct FTrainLogEntry
{
	GENERATED_BODY()

	UPROPERTY()
	FString Text;

	UPROPERTY()
	FLinearColor Color = FLinearColor::White;

	UPROPERTY()
	float TimeSeconds = 0.f;
};

USTRUCT(BlueprintType)
struct FTrainDamageNumberEntry
{
	GENERATED_BODY()

	FVector WorldLocation = FVector::ZeroVector;
	int32 Amount = 0;
	int32 Kind = 0; // 0 普通，1 闪避攻击，2 技能一
	float SpawnTime = 0.f;
	float Lifetime = 0.9f;
};

/** S3 入队申请 / 虚影申请信息（复制给客户端用于队伍面板 C 区）。 */
USTRUCT(BlueprintType)
struct FTrainApplicantInfo
{
	GENERATED_BODY()

	UPROPERTY()
	FString ProfileId;

	UPROPERTY()
	int32 PlayerSlot = -1;

	UPROPERTY()
	FString HeroId = TEXT("Hero01");

	UPROPERTY()
	FString RoleId = TEXT("Assault");

	UPROPERTY()
	float TimeRemaining = 10.f;

	UPROPERTY()
	float TotalSeconds = 10.f;
};

UCLASS()
class TRAIN_API ATrainGameState : public AGameStateBase
{
	GENERATED_BODY()

public:
	ATrainGameState();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** 服务器调用：广播一条事件日志（同时更新服务器本地与所有客户端）。 */
	void AddLog(const FString& Text, const FLinearColor& Color);

	/** 服务器调用：广播一个伤害数字。 */
	void AddDamageNumber(const FVector& WorldLocation, int32 Amount, int32 Kind);

	UFUNCTION(NetMulticast, Reliable)
	void MulticastDamageNumber(const FVector& WorldLocation, int32 Amount, int32 Kind);

	/** 服务器：注册/注销敌人（可在任意时刻由敌人 BeginPlay/EndPlay 调用，去重）。 */
	void RegisterEnemy(ATrainBaseEnemy* Enemy);
	void UnregisterEnemy(ATrainBaseEnemy* Enemy);

	/** 场景内已注册的敌人列表（复制到客户端，供 HUD/测试查询）。 */
	const TArray<TObjectPtr<ATrainBaseEnemy>>& GetEnemies() const { return Enemies; }

	// ---- S3 进度（房主世界共享进度，只写房主档案） ----
	const FTrainWorldProgress& GetSharedWorldProgress() const { return SharedWorldProgress; }
	/** 服务器：由房主档案初始化/覆盖共享进度（进入世界时调用）。 */
	void InitSharedWorldProgress(const FTrainWorldProgress& InProgress);
	/** 服务器：对训练假人造成有效伤害后调用（累积 totalDamage）。 */
	void RecordDummyDamage(float ActualDamage);
	/** 服务器：训练假人被击败时调用（dummyKills+1，每 5 次升 1 级，上限 99）。 */
	void RecordDummyKill();
	/** 服务器/测试：直接设置共享进度（会修正 level 并通知保存）。 */
	void SetSharedWorldProgress(const FTrainWorldProgress& InProgress);
	/** 服务器：把当前共享进度同步到房主档案内存（不落盘；随后由档案保存统一落盘）。 */
	void SyncSharedWorldProgressToProfile();
	/** 服务器：把当前共享进度写回房主档案并保存。 */
	void SaveSharedWorldProgressToProfile();

	// ---- S3 AI 队友注册表 ----
	void RegisterAICompanion(ATrainAICompanion* Companion);
	void UnregisterAICompanion(ATrainAICompanion* Companion);
	const TArray<TObjectPtr<ATrainAICompanion>>& GetAICompanions() const { return AICompanions; }
	int32 GetAliveAICompanionCount() const;

	// ---- S3 虚影访客 / 入队申请 ----
	void RegisterApplicant(const FString& ProfileId, int32 PlayerSlot, const FString& HeroId, const FString& RoleId, float Seconds = 10.f);
	void UpdateApplicantProfile(int32 PlayerSlot, const FString& ProfileId, const FString& HeroId, const FString& RoleId);
	void RemoveApplicantBySlot(int32 PlayerSlot);
	void RemoveApplicantByProfileId(const FString& ProfileId);
	const FTrainApplicantInfo* FindApplicantByProfileId(const FString& ProfileId) const;
	const FTrainApplicantInfo* FindApplicantBySlot(int32 PlayerSlot) const;
	const TArray<FTrainApplicantInfo>& GetApplicants() const { return Applicants; }

	void SetRescueWindowEnabled(bool bEnabled) { bRescueWindowEnabled = bEnabled; }
	bool IsRescueWindowEnabled() const { return bRescueWindowEnabled; }

	UPROPERTY(Replicated)
	TArray<FTrainLogEntry> LogEntries;

	/** 本客户端本地维护的飘字列表（由 Multicast 填充，按本地时间淡出）。 */
	TArray<FTrainDamageNumberEntry> DamageNumbers;

	/** 场景内敌人注册表（服务器注册，复制到客户端）。 */
	UPROPERTY(Replicated)
	TArray<TObjectPtr<ATrainBaseEnemy>> Enemies;

	/** 场景内 AI 队友注册表（服务器注册，复制到客户端）。 */
	UPROPERTY(Replicated)
	TArray<TObjectPtr<ATrainAICompanion>> AICompanions;

	/** S3 共享世界进度（服务器写入，复制给客户端/HUD）。 */
	UPROPERTY(Replicated)
	FTrainWorldProgress SharedWorldProgress;

	/** S3 入队申请列表（服务器写入，复制给客户端，10s 倒计时由服务器 Tick 推进）。 */
	UPROPERTY(Replicated)
	TArray<FTrainApplicantInfo> Applicants;

	UPROPERTY(Replicated)
	bool bRescueWindowEnabled = false;

	// ============================================================
	// S4：副本 / Boss 状态（全部由服务器写入、复制给客户端；HUD 只读）
	// ============================================================
	bool IsInDungeon() const { return bInDungeon; }
	bool IsDungeonCleared() const { return bDungeonCleared; }
	int32 GetDungeonWave() const { return DungeonWave; }
	int32 GetDungeonCheckpoint() const { return DungeonCheckpoint; }
	int32 GetDungeonRevivesRemaining() const { return DungeonRevivesMax > 0 ? FMath::Max(0, DungeonRevivesRemaining) : 0; }
	int32 GetDungeonRevivesMax() const { return DungeonRevivesMax; }
	float GetDungeonTimeRemaining() const { return DungeonTimeRemaining; }
	float GetDungeonTimeLimit() const { return DungeonTimeLimit; }
	int32 GetDungeonWaveEnemiesRemaining() const { return DungeonWaveEnemiesRemaining; }
	float GetDungeonRequiredGlory() const { return DungeonRequiredGlory; }
	const FString& GetDungeonId() const { return DungeonId; }
	const FString& GetBossId() const { return BossId; }
	const FString& GetBossDisplayName() const { return BossDisplayName; }
	bool IsBossActive() const { return bBossActive; }
	float GetBossHealth() const { return BossHealth; }
	float GetBossMaxHealth() const { return BossMaxHealth; }
	float GetBossToughness() const { return BossToughness; }
	float GetBossMaxToughness() const { return BossMaxToughness; }
	float GetBossWeakRemaining() const { return BossWeakRemaining; }
	const FString& GetBossTelegraphText() const { return BossTelegraphText; }
	float GetBossTelegraphRemaining() const { return BossTelegraphRemaining; }
	bool IsChestAvailable() const { return bChestAvailable; }
	bool IsExitAvailable() const { return bExitAvailable; }
	bool IsChestOpenedBy(const FString& ProfileId) const { return ChestOpenedProfiles.Contains(ProfileId); }
	void MarkChestOpened(const FString& ProfileId);
	const TArray<FString>& GetChestOpenedProfiles() const { return ChestOpenedProfiles; }
	const FString& GetExitRequestProfileId() const { return ExitRequestProfileId; }
	const FVector& GetDungeonCheckpointLocation() const { return DungeonCheckpointLocation; }
	const FVector& GetDungeonChestLocation() const { return DungeonChestLocation; }
	const FVector& GetDungeonExitLocation() const { return DungeonExitLocation; }

	/** 服务器：消耗 1 次团队复活次数；次数不足返回 false。 */
	bool ConsumeDungeonRevive();

	UPROPERTY(Replicated)
	bool bInDungeon = false;

	UPROPERTY(Replicated)
	bool bDungeonCleared = false;

	UPROPERTY(Replicated)
	float DungeonTimeRemaining = 0.f;

	UPROPERTY(Replicated)
	float DungeonTimeLimit = 0.f;

	/** 0 = 初始房间；1..3 = 当前波次。 */
	UPROPERTY(Replicated)
	int32 DungeonWave = 0;

	UPROPERTY(Replicated)
	int32 DungeonCheckpoint = 0;

	UPROPERTY(Replicated)
	int32 DungeonRevivesRemaining = 0;

	UPROPERTY(Replicated)
	int32 DungeonRevivesMax = 0;

	UPROPERTY(Replicated)
	int32 DungeonWaveEnemiesRemaining = 0;

	/** 下一波刷新倒计时（>0 时 HUD 显示“敌人即将出现”）。 */
	UPROPERTY(Replicated)
	float DungeonNextWaveDelay = 0.f;

	UPROPERTY(Replicated)
	bool bDungeonSpawnWarning = false;

	UPROPERTY(Replicated)
	bool bBossActive = false;

	UPROPERTY(Replicated)
	FString BossId;

	UPROPERTY(Replicated)
	FString BossDisplayName;

	UPROPERTY(Replicated)
	float BossHealth = 0.f;

	UPROPERTY(Replicated)
	float BossMaxHealth = 0.f;

	UPROPERTY(Replicated)
	float BossToughness = 0.f;

	UPROPERTY(Replicated)
	float BossMaxToughness = 0.f;

	UPROPERTY(Replicated)
	float BossWeakRemaining = 0.f;

	UPROPERTY(Replicated)
	FString BossTelegraphText;

	UPROPERTY(Replicated)
	FString BossTelegraphSkillId;

	UPROPERTY(Replicated)
	float BossTelegraphRemaining = 0.f;

	UPROPERTY(Replicated)
	float DungeonRequiredGlory = 10.f;

	UPROPERTY(Replicated)
	FString DungeonId = TEXT("Dungeon_S4");

	UPROPERTY(Replicated)
	bool bChestAvailable = false;

	UPROPERTY(Replicated)
	bool bExitAvailable = false;

	UPROPERTY(Replicated)
	TArray<FString> ChestOpenedProfiles;

	UPROPERTY(Replicated)
	FString ExitRequestProfileId;

	UPROPERTY(Replicated)
	FVector DungeonCheckpointLocation = FVector::ZeroVector;

	UPROPERTY(Replicated)
	FVector DungeonChestLocation = FVector::ZeroVector;

	UPROPERTY(Replicated)
	FVector DungeonExitLocation = FVector::ZeroVector;

private:
	void TrimDamageNumbers();
};
