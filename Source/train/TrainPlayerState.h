#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerState.h"
#include "GameplayTagContainer.h"
#include "TrainGrowth.h"
#include "TrainPlayerState.generated.h"

class UTrainAbilitySystemComponent;
class UTrainVitalAttributeSet;
class UTrainHeroAttributeSet;
class UTrainHeroDefinition;
class UTrainProfileSubsystem;
class UTrainGameData;

/** S5 联机养成摘要（服务器写入、复制给客户端）。 */
USTRUCT()
struct FTrainGrowthNetSnapshot
{
	GENERATED_BODY()

	/** 档案 ID（房主校验上报来源与会话一致）。 */
	UPROPERTY()
	FString ProfileId;

	/** 快照对应的档案修订号（客机据此判断房主是否已回显本地最新摘要）。 */
	UPROPERTY()
	int64 Revision = 0;

	/** 19 项面板最终值，顺序同 TrainGrowth::GetAttributeOrder()。 */
	UPROPERTY()
	TArray<float> Final;

	UPROPERTY()
	int32 BasicAttackLevel = 1;

	UPROPERTY()
	int32 QSkillLevel = 1;

	UPROPERTY()
	int32 GloryCurrent = 0;

	UPROPERTY()
	int32 GloryHighest = 0;

	UPROPERTY()
	bool bValid = false;
};

/**
 * 玩家会话状态（随 PlayerState 生命周期存在，跨 Pawn 死亡/重生与换英雄保留）。
 * 持有玩家的 AbilitySystemComponent 与属性集（Vital + Hero）。
 */
UCLASS()
class TRAIN_API ATrainPlayerState : public APlayerState
{
	GENERATED_BODY()

public:
	ATrainPlayerState();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UTrainAbilitySystemComponent* GetTrainASC() const { return AbilitySystemComponent; }
	UTrainVitalAttributeSet* GetVitalAttributeSet() const { return VitalAttributeSet; }
	UTrainHeroAttributeSet* GetHeroAttributeSet() const { return HeroAttributeSet; }

	/** 服务器：仅首次初始化英雄属性（Pawn 重生/换英雄不会重置或叠加上限）。 */
	void EnsureHeroAttributesInitialized(const UTrainHeroDefinition* Definition);

	int32 GetPlayerSlot() const { return PlayerSlot; }
	void SetPlayerSlot(int32 InSlot) { PlayerSlot = InSlot; }

	int32 GetTeamId() const { return TeamId; }
	void SetTeamId(int32 InTeamId) { TeamId = InTeamId; }

	const FString& GetProfileId() const { return ProfileId; }
	void SetProfileId(const FString& InProfileId);

	// S2 会话显示信息（全部为服务器写入、复制的字段，客户端只读）
	const FString& GetHeroId() const { return HeroId; }
	void SetHeroId(const FString& InHeroId) { HeroId = InHeroId; }
	const FString& GetRoleId() const { return RoleId; }
	void SetRoleId(const FString& InRoleId) { RoleId = InRoleId; }
	bool IsHostPlayer() const { return bHostPlayer; }
	void SetHostPlayer(bool bInHost) { bHostPlayer = bInHost; }
	float GetReplicatedHealth() const { return ReplicatedHealth; }
	float GetReplicatedMaxHealth() const { return ReplicatedMaxHealth; }
	bool IsReplicatedAlive() const { return bReplicatedAlive; }
	/** 服务器：更新会话显示用生命（仅在变化时写入，避免每帧触发复制）。 */
	void UpdateSessionVitals(float InHealth, float InMaxHealth, bool bInAlive);

	int32 GetSkillLevel(FGameplayTag AbilityTag) const;
	void SetSkillLevel(FGameplayTag AbilityTag, int32 NewLevel);

	// ---- S5：养成快照（服务器权威，复制给客户端） ----
	/** 服务器：写入养成快照，经聚合 GE 应用到 ASC（不散写属性），返回是否变化。 */
	bool SetGrowthSnapshotServer(const FTrainAttributeSnapshot& Snapshot, int32 InBasicAttackLevel, int32 InQSkillLevel);
	/** 服务器：从本机档案重算并应用养成快照（仅本机玩家；远端玩家由客户端上报写入）。 */
	bool RefreshGrowthFromLocalProfile();
	/** S5：从本地档案构造供上报给房主的养成摘要（客户端在进世界/养成变化/进副本前调用）。 */
	static bool BuildGrowthNetSnapshotFromProfile(const UTrainProfileSubsystem* Profile, const UTrainGameData* GameData, FTrainGrowthNetSnapshot& Out);
	/** S5：房主端应用客户端上报的养成摘要（校验档案一致/19 项完整/数值有效后写入复制字段与内部缓存）。 */
	bool ApplyReportedGrowthSnapshotServer(const FTrainGrowthNetSnapshot& Reported);
	/** 服务器侧完整快照（含 Base/Growth/Role，不复制）。 */
	const FTrainAttributeSnapshot& GetGrowthSnapshotServer() const { return GrowthSnapshot; }
	const FTrainGrowthNetSnapshot& GetGrowthNetSnapshot() const { return GrowthNetSnapshot; }
	bool HasGrowthSnapshot() const { return GrowthNetSnapshot.bValid; }
	/** 读取面板最终属性（客户端可用复制快照；无快照时返回 DefaultValue）。 */
	float GetGrowthAttribute(FName AttributeId, float DefaultValue) const;
	int32 GetBasicAttackLevel() const { return GrowthNetSnapshot.BasicAttackLevel; }
	int32 GetQSkillLevel() const { return GrowthNetSnapshot.QSkillLevel; }
	UFUNCTION()
	void OnRep_GrowthSnapshot();

	// ---- S4：定位 / 准备 / 倒地 / 荣耀快照（服务器写入，复制给客户端） ----
	bool IsReady() const { return bReady; }
	void SetReady(bool bInReady) { bReady = bInReady; }
	bool IsDowned() const { return bDowned; }
	float GetDownedElapsed() const { return DownedElapsed; }
	void UpdateDowned(bool bInDowned, float InElapsed)
	{
		if (HasAuthority())
		{
			bDowned = bInDowned;
			DownedElapsed = FMath::Max(0.f, InElapsed);
		}
	}
	int32 GetGlorySnapshot() const { return GlorySnapshot; }
	void SetGlorySnapshot(int32 InGlory) { GlorySnapshot = InGlory; }

private:
	UPROPERTY(VisibleAnywhere, Category = "Train|GAS")
	TObjectPtr<UTrainAbilitySystemComponent> AbilitySystemComponent;

	UPROPERTY(VisibleAnywhere, Category = "Train|GAS")
	TObjectPtr<UTrainVitalAttributeSet> VitalAttributeSet;

	UPROPERTY(VisibleAnywhere, Category = "Train|GAS")
	TObjectPtr<UTrainHeroAttributeSet> HeroAttributeSet;

	UPROPERTY(Replicated)
	int32 PlayerSlot = 0;

	UPROPERTY(Replicated)
	int32 TeamId = 0;

	UPROPERTY(Replicated)
	FString ProfileId;

	UPROPERTY(Replicated)
	FString HeroId = TEXT("Hero01");

	UPROPERTY(Replicated)
	FString RoleId = TEXT("Assault");

	UPROPERTY(Replicated)
	bool bHostPlayer = false;

	UPROPERTY(Replicated)
	float ReplicatedHealth = 1000.f;

	UPROPERTY(Replicated)
	float ReplicatedMaxHealth = 1000.f;

	UPROPERTY(Replicated)
	bool bReplicatedAlive = true;

	/** S4：准备状态 / 副本倒地 / 荣耀装等快照。 */
	UPROPERTY(Replicated)
	bool bReady = false;

	UPROPERTY(Replicated)
	bool bDowned = false;

	UPROPERTY(Replicated)
	float DownedElapsed = 0.f;

	UPROPERTY(Replicated)
	int32 GlorySnapshot = 0;

	/** S5：复制给客户端的养成摘要。 */
	UPROPERTY(ReplicatedUsing = OnRep_GrowthSnapshot)
	FTrainGrowthNetSnapshot GrowthNetSnapshot;

	/** 服务器内部：完整养成快照。 */
	FTrainAttributeSnapshot GrowthSnapshot;

	/** 服务器内部：最近一次由档案刷新时对应的档案修订号。 */
	int64 LastGrowthProfileRevision = -1;
	FString LastGrowthProfileId;

	/** 服务器内部：英雄属性只初始化一次。 */
	bool bHeroAttributesInitialized = false;

	/** 服务器内部：技能等级（后续可改由资料/存档承载）。 */
	TMap<FGameplayTag, int32> SkillLevels;
};
