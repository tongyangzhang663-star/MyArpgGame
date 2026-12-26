#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "TrainProfile.generated.h"

class UWorld;

/** 当前档案 schema 版本。 */
inline constexpr int32 TrainProfileCurrentSchemaVersion = 3;

/** S5：装备槽固定顺序 Head/Chest/Legs/Feet/Accessory 与铭文槽数量。 */
inline constexpr int32 TrainEquipmentSlotCount = 5;
inline constexpr int32 TrainRuneSlotCount = 3;

TRAIN_API const TCHAR* TrainEquipmentSlotKey(int32 Index);
TRAIN_API const TCHAR* TrainEquipmentSlotDisplayName(int32 Index);
TRAIN_API int32 TrainEquipmentSlotIndexFromKey(const FString& Key);

/** 房主世界进度（S3）：字段语义见 S3 规格 3.1。 */
inline constexpr int32 TrainWorldProgressMinLevel = 1;
inline constexpr int32 TrainWorldProgressMaxLevel = 99;
inline constexpr int32 TrainWorldProgressKillsPerLevel = 5;

inline int32 TrainWorldProgressLevelForKills(int32 DummyKills)
{
	return FMath::Clamp(TrainWorldProgressMinLevel + FMath::Max(0, DummyKills) / TrainWorldProgressKillsPerLevel,
		TrainWorldProgressMinLevel, TrainWorldProgressMaxLevel);
}

/** 画质档（与 JSON settings.qualityTier 及 TrainQuality 共用）。 */
UENUM(BlueprintType)
enum class ETrainQualityTier : uint8
{
	Low,
	Medium,
	High
};

USTRUCT()
struct FTrainProfileHero
{
	GENERATED_BODY()

	UPROPERTY()
	FString SelectedHeroId = TEXT("Hero01");

	UPROPERTY()
	FString RoleId = TEXT("Assault");
};

USTRUCT()
struct FTrainProfileWeapon
{
	GENERATED_BODY()

	UPROPERTY()
	FString WeaponId;

	UPROPERTY()
	int32 Level = 1;
};

USTRUCT()
struct FTrainProfileSkillEntry
{
	GENERATED_BODY()

	UPROPERTY()
	FString SkillId;

	UPROPERTY()
	int32 Level = 1;
};

USTRUCT()
struct FTrainProfileFlow
{
	GENERATED_BODY()

	UPROPERTY()
	FString FlowId;

	UPROPERTY()
	int32 Level = 0;

	/** S5：二选一天赋选择 "A"/"B"。 */
	UPROPERTY()
	FString TalentChoice = TEXT("A");
};

/** S5 物品对象：装备槽位 / 背包 / 邮件附件共用。Kind 为空或 InstanceId 为空表示空槽。 */
USTRUCT()
struct FTrainProfileItem
{
	GENERATED_BODY()

	/** "Equipment" / "Gem" / "Rune"。 */
	UPROPERTY()
	FString Kind;

	UPROPERTY()
	FString InstanceId;

	UPROPERTY()
	FString DefinitionId;

	/** 仅装备使用：实例荣耀装等（旧版宝箱装备按自身值计入）。 */
	UPROPERTY()
	int32 GloryLevel = 0;

	/** 仅装备使用：词条等级 1–3（旧版为 0）。 */
	UPROPERTY()
	int32 AffixLevel = 0;

	/** 仅装备使用：已算好的词条最终数值（百分比为小数）。 */
	UPROPERTY()
	float AffixValue = 0.f;

	/** 仅装备使用：已镶嵌宝石 GemId；空字符串表示未镶嵌。 */
	UPROPERTY()
	FString Gem;

	bool IsEmpty() const { return InstanceId.IsEmpty(); }
	bool IsKind(const TCHAR* InKind) const { return Kind.Equals(InKind, ESearchCase::IgnoreCase); }
};

/** S5 系统邮件。 */
USTRUCT()
struct FTrainProfileMail
{
	GENERATED_BODY()

	UPROPERTY()
	FString MailId;

	UPROPERTY()
	FString Subject;

	UPROPERTY()
	FString Body;

	UPROPERTY()
	TArray<FTrainProfileItem> Attachments;

	UPROPERTY()
	int64 CreatedAt = 0;

	UPROPERTY()
	int64 ExpiresAt = 0;
};

USTRUCT()
struct FTrainProfileGlory
{
	GENERATED_BODY()

	UPROPERTY()
	int32 Current = 0;

	UPROPERTY()
	int32 Highest = 0;
};

USTRUCT()
struct FTrainProfileCurrencies
{
	GENERATED_BODY()

	UPROPERTY()
	int32 Gold = 0;

	UPROPERTY()
	int32 Essence = 0;
};

USTRUCT()
struct FTrainProfileSettings
{
	GENERATED_BODY()

	UPROPERTY()
	ETrainQualityTier QualityTier = ETrainQualityTier::Low;

	UPROPERTY()
	float MouseSensitivity = 1.0f;
};

/** 房主世界进度（S3 v2）。只写房主档案，客户端档案只读不入内。 */
USTRUCT()
struct FTrainWorldProgress
{
	GENERATED_BODY()

	UPROPERTY()
	int32 Level = TrainWorldProgressMinLevel;

	UPROPERTY()
	int32 DummyKills = 0;

	UPROPERTY()
	int32 TotalDamage = 0;
};

/** 组队偏好（S3 v2）。 */
USTRUCT()
struct FTrainProfileParty
{
	GENERATED_BODY()

	UPROPERTY()
	bool bAiFillEnabled = false;

	UPROPERTY()
	FString PreferredRoleId = TEXT("Assault");
};

USTRUCT()
struct FTrainProfileData
{
	GENERATED_BODY()

	int32 SchemaVersion = TrainProfileCurrentSchemaVersion;

	FString ProfileId;

	UPROPERTY()
	FTrainProfileHero Hero;

	/** 5 个装备槽；空物品序列化为 null。 */
	UPROPERTY()
	TArray<FTrainProfileItem> Equipment;

	UPROPERTY()
	FTrainProfileWeapon Weapon;

	UPROPERTY()
	TArray<FTrainProfileSkillEntry> Skills;

	UPROPERTY()
	FTrainProfileFlow Flow;

	/** 3 个铭文槽；空字符串序列化为 null。 */
	UPROPERTY()
	TArray<FString> Runes;

	UPROPERTY()
	TArray<FTrainProfileItem> Bag;

	UPROPERTY()
	int32 DungeonKeys = 5;

	UPROPERTY()
	FTrainProfileGlory Glory;

	UPROPERTY()
	FTrainProfileCurrencies Currencies;

	UPROPERTY()
	TMap<FString, int32> Materials;

	UPROPERTY()
	TArray<FTrainProfileMail> Mailbox;

	UPROPERTY()
	TArray<FString> ProcessedRewardIds;

	UPROPERTY()
	FTrainProfileSettings Settings;

	/** S3 新增：房主世界进度与组队偏好。 */
	UPROPERTY()
	FTrainWorldProgress WorldProgress;

	UPROPERTY()
	FTrainProfileParty Party;
};

/**
 * 每客户端独立的本地档案子系统（GameInstance 子系统）。
 * 文件位于 Saved/SaveGames/Profiles/<id>.json（+ .bak / .tmp / .corrupt.<UTC>）。
 */
UCLASS()
class TRAIN_API UTrainProfileSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	static constexpr int32 CurrentSchemaVersion = TrainProfileCurrentSchemaVersion;
	static constexpr int32 MaxBagEntries = 1000;
	static constexpr float MinMouseSensitivity = 0.2f;
	static constexpr float MaxMouseSensitivity = 3.0f;

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	/** 档案 ID 合法性：[A-Za-z0-9_-]{1,32}。 */
	static bool IsValidProfileId(const FString& InId);
	static FString GetProfilesDirectory();
	static FString GetProfileFilePath(const FString& InId, const FString& Suffix = TEXT(""));
	static FString QualityTierToString(ETrainQualityTier Tier);
	static bool TryParseQualityTier(const FString& In, ETrainQualityTier& OutTier);

	bool HasProfile() const { return bHasProfile; }
	const FString& GetProfileId() const { return Data.ProfileId; }
	const FTrainProfileData& GetData() const { return Data; }
	FTrainProfileData& GetMutableData() { return Data; }
	/** S5：档案变更计数（保存成功/加载后自增），供战斗侧检测养成变化刷新快照。 */
	int64 GetRevision() const { return Revision; }

	/** 启动时得到的可读状态/错误（如非法档案名、存档版本过新）。 */
	const FString& GetStatusMessage() const { return StatusMessage; }
	const FString& GetLastError() const { return LastError; }

	/** 选择/新建一个档案（测试与 UI 用）。失败不改动当前状态。 */
	bool SelectOrCreateProfile(const FString& InId, FString& OutError);

	/** 列出目录内有效主档的档案 ID（按名称排序）。 */
	void ListExistingProfiles(TArray<FString>& OutIds) const;

	/** 原子保存当前档案；失败时保持内存档案与旧文件不变。 */
	bool Save(FString& OutError);
	bool Save();

	/** 设置变更（立即应用画质并保存）。 */
	bool SetQualityTier(ETrainQualityTier Tier, FString& OutError);
	bool SetMouseSensitivity(float Sensitivity, FString& OutError);

	/** 清理测试档案（仅允许 Test_ 前缀）；不触碰用户档案。 */
	void DeleteTestProfile(const FString& InId);

	/** 根据启动参数/PIE 槽位初始化（Initialize 内调用；世界就绪后可用 World 再解析一次）。 */
	void ResolveStartupProfile(UWorld* World = nullptr);

	/** PIE 槽位自动选择/新建档案 PIE-<id>（幂等）。 */
	bool EnsureProfileForPIE(int32 PIEInstanceId, FString& OutError);

	/** 已知的最后一次保存/加载提示（界面用）。 */
	const FString& GetPersistenceMessage() const { return PersistenceMessage; }

	/** S4：按档案 ID 只读加载（不改变当前档案；主档损坏时读备份；不写盘）。 */
	bool LoadProfileById(const FString& InId, FTrainProfileData& OutData, FString& OutError) const;

	/** S4：按档案 ID 原子写回（不改变当前档案；与 Save 相同的 .json/.bak/.tmp 流程）。 */
	bool SaveProfileById(const FString& InId, const FTrainProfileData& InData, FString& OutError) const;

	/** S4：从磁盘重载当前档案（房主替本机客户端写回奖励后调用）。 */
	bool ReloadCurrentFromDisk(FString& OutError);

	/** S5：生成档案内唯一的物品实例 ID（前缀 Eq-/Gem-/Rune- + 8 位十六进制）。 */
	static FString MakeInstanceId(const FTrainProfileData& InData, const TCHAR* Kind);
	static FString MakeMailId(const FTrainProfileData& InData);
	static bool IsInstanceIdInUse(const FTrainProfileData& InData, const FString& InId);
	/** S5：校验物品结构（不含 GameData 定义检查）。 */
	static bool IsItemStructValid(const FTrainProfileItem& Item);

private:
	bool LoadProfileFromDisk(const FString& InId, FString& OutError);
	bool LoadFileAsProfile(const FString& FilePath, const FString& ExpectedId, FTrainProfileData& OutData,
		int32& OutVersion, TArray<FString>& OutWarnings, FString& OutError, bool& bOutVersionTooNew) const;
	bool LoadValidatedProfileFile(const FString& FilePath, const FString& ExpectedId, FTrainProfileData& OutData,
		int32& OutVersion, TArray<FString>& OutWarnings, FString& OutError, bool& bOutVersionTooNew) const;
	void ResetToDefaults(const FString& InId);
	static void BuildDefaults(const FString& InId, FTrainProfileData& OutData);
	void FillDefaultsAndValidate(FTrainProfileData& InOut, int32 Version, TArray<FString>& Warnings) const;
	bool SerializeProfile(const FTrainProfileData& InData, FString& OutJson) const;
	FString MakeCorruptPath(const FString& InId) const;
	static FString NowUtcStamp();
	bool LoadAndValidateRaw(const FString& InJson, const FString& ExpectedId, FTrainProfileData& OutData,
		int32& OutVersion, TArray<FString>& OutWarnings, FString& OutError, bool& bOutVersionTooNew) const;
	bool MigrateToCurrent(FTrainProfileData& InOut, int32 FromVersion, TArray<FString>& OutWarnings) const;

	FTrainProfileData Data;
	bool bHasProfile = false;
	FString StatusMessage;
	FString LastError;
	FString PersistenceMessage;
	int64 Revision = 0;
};
