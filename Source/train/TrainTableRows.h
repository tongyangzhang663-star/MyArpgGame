#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "TrainTableRows.generated.h"

/** 数据表行结构（S2）。CSV 位于 Content/Data/Tables/，首列为行名（ID），行结构不重复声明该列。 */

USTRUCT()
struct FTrainHeroRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	float MaxHealth = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	float MaxStamina = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	float MoveSpeed = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	float CameraFOV = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	int32 TeamId = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	FString DefaultAbilities;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	float LockRange = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	float HeroResetDelay = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	FString StartingWeaponId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	FString FlowId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	FString Description;
};

USTRUCT()
struct FTrainSkillRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	FString AbilityTag;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	float CooldownSeconds = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	float StaminaCost = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	float Damage = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	float AttackInterval = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	float Range = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	float DurationSeconds = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	float InvincibleSeconds = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	float StaminaRegenDelay = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	float StaminaRegenPerSecond = 0.f;

	/** S4：技能基础削韧（0 表示不削韧）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	float ToughnessDamage = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	FString Description;

	/** S5：技能元素类型（Damage 乘区与元素增伤映射）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	FString Element;

	/** S5：技能等级上限。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	int32 MaxLevel = 1;

	/** S5：每级技能倍率增量（Damage/100 上的加成系数）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	float LevelDamageBonus = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	int32 UpgradeGoldCost = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	int32 UpgradeEssenceCost = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	FString UpgradeMaterialId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	int32 UpgradeMaterialCount = 0;
};

USTRUCT()
struct FTrainAttributeRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	float DefaultValue = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	float Min = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	float Max = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	FString Description;
};

USTRUCT()
struct FTrainRoleRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	FString Description;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	FString EffectStat;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	FString EffectMode;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	float EffectValue = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	int32 DungeonLimit = 0;
};

USTRUCT()
struct FTrainEnemyRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	float MaxHealth = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	int32 TeamId = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	float AttackRange = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	float AttackInterval = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	float AttackWindup = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	float AttackDamage = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	float ResetDelay = 0.f;

	/** S4 大世界小怪行为：空/Dummy/Melee/Ranged/Charge。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	FString Behavior;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	float MoveSpeed = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	float AggroRange = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	float RespawnDelay = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	float ProjectileSpeed = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	float ChargeDistance = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	float ChargeSpeed = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	FString Description;
};

USTRUCT()
struct FTrainBossRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	FString EnemyId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	float MaxHealth = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	float Toughness = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	float BreakDuration = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	float BreakDamageBonus = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	int32 PhaseCount = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	float TimeLimitSeconds = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	FString Description;
};

USTRUCT()
struct FTrainEquipmentRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	FString SetId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	FString Slot;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	int32 GloryLevel = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	FString BaseStats;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	FString AffixType;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	int32 AffixLevelMin = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	int32 AffixLevelMax = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	float AffixValueMin = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	float AffixValueMax = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	FString GemSockets;
};

USTRUCT()
struct FTrainSetRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	int32 PieceCount = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	int32 Threshold2 = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	FString Effect2;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	int32 Threshold4 = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	FString Effect4;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	FString Description;
};

USTRUCT()
struct FTrainGemRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	FString AffixType;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	float AffixValue = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	FString Source;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	FString Description;
};

USTRUCT()
struct FTrainRuneRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	FString Stat;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	float Value = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	FString SlotType;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	FString Description;
};

USTRUCT()
struct FTrainDropRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	FString SourceType;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	FString SourceId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	FString ItemType;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	FString ItemId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	int32 MinCount = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	int32 MaxCount = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	float Weight = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	float DropChance = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	FString Description;
};

/** S4 新增第 14 张表 BossSkills：Boss 招式参数。 */
USTRUCT()
struct FTrainBossSkillRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	FString OwnerEnemyId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	FString Pattern;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	float CooldownSeconds = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	float TelegraphSeconds = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	float Damage = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	float Range = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	float Radius = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	float ConeAngleDegrees = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	float ProjectileSpeed = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	FString Description;
};

/** S4 新增第 15 张表 Dungeons：副本参数。 */
USTRUCT()
struct FTrainDungeonRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	float RequiredGlory = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	float TimeLimitSeconds = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	int32 ReviveCount = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	float ReviveDelaySeconds = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	float RescueHoldSeconds = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	float AggroWindowSeconds = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	FString Wave1Enemies;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	FString Wave2Boss;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	FString Wave3Boss;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	FString Description;
};

/** S3 新增第 13 张表 Companions：AI 队友参数。 */
USTRUCT()
struct FTrainCompanionRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	FString HeroDefinitionId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	float FollowDistance = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	float AttackRange = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	float AttackInterval = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	FString BasicAttackSkillId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	FString SkillSkillId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	float ReviveChannelSeconds = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	float ReviveRange = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	float ReviveHealthPercent = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	float RespawnDelay = 0.f;
};

USTRUCT()
struct FTrainFlowRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	FString FlowId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	FString HeroId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	int32 Level = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	int32 GoldCost = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	int32 EssenceCost = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	FString MaterialId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	int32 MaterialCount = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	FString UnlockNodeId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	FString StatBonus;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	FString Description;
};

/** S5 新增第 16 张表 Weapons：角色武器。 */
USTRUCT()
struct FTrainWeaponRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	FString HeroId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	int32 MaxLevel = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	float AttackBonusPerLevel = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	int32 UpgradeGoldCost = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	int32 UpgradeEssenceCost = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	FString Description;
};

/** S5 新增第 17 张表 Talents：流脉天赋。 */
USTRUCT()
struct FTrainTalentRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	FString HeroId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	FString FlowId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	int32 UnlockLevel = 0;

	/** 为空表示固定天赋（流脉升级自动解锁）；非空表示二选一组名。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	FString ChoiceGroup;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	FString Stat;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	float Value = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	FString Description;
};

/** S5 新增第 18 张表 GameRules：全局规则常量。 */
USTRUCT()
struct FTrainGameRuleRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	float Value = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	FString Description;
};

/** S6 新增第 19 张表 Recipes：装备/宝石合成配方。 */
USTRUCT()
struct FTrainRecipeRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	FString DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	FString OutputKind;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	FString OutputId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	int32 OutputCount = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	int32 GloryLevel = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	int32 AffixLevel = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	FString Input1Id;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	int32 Input1Count = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	FString Input2Id;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	int32 Input2Count = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	int32 GoldCost = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	int32 EssenceCost = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Train")
	FString Description;
};
