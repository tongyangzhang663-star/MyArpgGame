#pragma once

#include "CoreMinimal.h"
#include "TrainProfile.h"

class UWorld;
class UTrainGameData;
struct FTrainTalentRow;

/**
 * S5 养成系统（数据层）：属性汇总、荣耀装等、物品实例生成与全部养成操作。
 * 所有写操作：备份档案 → 校验 → 修改 → 重算荣耀装等 → 原子保存；保存失败回滚内存并提示「存档失败：…」。
 * 阶段/摘要日志前缀 [TrainGrowth]。
 */
struct TRAIN_API FTrainAttributeSnapshot
{
	/** 基础值（Attributes.DefaultValue；MaxHealth 取英雄表 1000）。 */
	TMap<FString, float> Base;
	/** 装备与养成贡献（含装备基础/词条/宝石/套装/铭文/流脉/天赋/武器等级）。 */
	TMap<FString, float> Growth;
	/** 定位增益（强攻=BreakPower+0.15、对抗=BreakEfficiency+0.20、辅助=HealingPower+0.20）。 */
	TMap<FString, float> Role;
	/** 面板最终值 = Base + Growth（不含定位；定位在战斗结算叠加）。 */
	TMap<FString, float> Final;
	int32 GloryCurrent = 0;
	int32 GloryHighest = 0;
	bool bHasData = false;

	float GetFinal(FName AttributeId) const { return Final.FindRef(AttributeId.ToString()); }
	float GetBase(FName AttributeId) const { return Base.FindRef(AttributeId.ToString()); }
	float GetGrowth(FName AttributeId) const { return Growth.FindRef(AttributeId.ToString()); }
	float GetRole(FName AttributeId) const { return Role.FindRef(AttributeId.ToString()); }
};

namespace TrainGrowth
{
	/** 解析 "属性:数值;属性:数值" 文本（空文本成功且无条目）。 */
	TRAIN_API bool ParseStatText(const FString& Text, TMap<FString, float>& Out);
	/** 整数属性（取整）集合：MaxHealth/Attack/Defense。 */
	TRAIN_API bool IsIntegerAttribute(FName AttributeId);
	/** 百分比属性（显示为 x.x%）。 */
	TRAIN_API bool IsPercentAttribute(FName AttributeId);
	TRAIN_API FString FormatStat(const FString& AttributeId, float Value);
	TRAIN_API FString GetAttributeDisplayName(const UTrainGameData* Data, FName AttributeId);

	/** 由装备固定行 + 词条等级计算词条值（线性插值，4 位小数；整数属性取整）。 */
	TRAIN_API float ComputeAffixValue(const UTrainGameData* Data, const FString& EquipmentId, int32 AffixLevel);

	/** 当前荣耀装等 = ceil(Σ 5 槽 gloryLevel / 5)。 */
	TRAIN_API int32 ComputeCurrentGlory(const FTrainProfileData& Data);
	/** 重算当前/历史最高荣耀装等（highest 只增不减）。 */
	TRAIN_API void RecomputeGlory(FTrainProfileData& Data);

	/** 汇总属性快照（不读写档案，可随时调用供 UI/战斗使用）。 */
	TRAIN_API FTrainAttributeSnapshot BuildSnapshot(const FTrainProfileData& Data, const UTrainGameData* GameData);

	/** S5：19 项面板属性固定顺序（联机快照与聚合 GE 使用）。 */
	TRAIN_API const TArray<FString>& GetAttributeOrder();
	TRAIN_API int32 GetAttributeIndex(FName AttributeId);
	TRAIN_API FString GetAttributeIdByIndex(int32 Index);
	/** S5：档案中的技能等级（未配置返回 1）。 */
	TRAIN_API int32 GetProfileSkillLevel(const FTrainProfileData& Data, const FString& SkillId);

	/** 某英雄当前流脉等级下已解锁的固定天赋与二选一天赋行（用于界面展示）。 */
	TRAIN_API void GetTalentRowForChoice(const UTrainGameData* GameData, const FString& FlowId, FName HeroId, int32 UnlockLevel,
		const FString& Choice, const FTrainTalentRow*& OutFixed, const FTrainTalentRow*& OutChoiceA, const FTrainTalentRow*& OutChoiceB);

	// ---- 名称与描述 ----
	TRAIN_API FString GetItemDisplayName(const UTrainGameData* Data, const FTrainProfileItem& Item);
	TRAIN_API FString GetItemShortName(const UTrainGameData* Data, const FTrainProfileItem& Item);
	TRAIN_API FString GetGemDisplayName(const UTrainGameData* Data, const FString& GemId);
	TRAIN_API FString GetRuneDisplayName(const UTrainGameData* Data, const FString& RuneId);
	TRAIN_API FString GetMaterialDisplayName(const FString& MaterialId);

	// ---- 实例生成（宝箱 / 测试包共用） ----
	/** 按 3.2 生成装备实例（gloryLevel 由调用方给定，词条等级在区间内等概率）。 */
	TRAIN_API FTrainProfileItem MakeEquipmentInstance(const UTrainGameData* Data, const FString& EquipmentId, int32 GloryLevel, TArray<FString>& InOutAllIds);
	/** 生成宝石实例。 */
	TRAIN_API FTrainProfileItem MakeGemInstance(const UTrainGameData* Data, const FString& GemId, TArray<FString>& InOutAllIds);
	/** 生成铭文实例。 */
	TRAIN_API FTrainProfileItem MakeRuneInstance(const UTrainGameData* Data, const FString& RuneId, TArray<FString>& InOutAllIds);

	// ---- 养成操作（均：校验 → 备份 → 改档 → 重算荣耀 → 保存 → 失败回滚） ----
	TRAIN_API bool EquipItem(UTrainProfileSubsystem* Profile, const FString& InstanceId, FString& OutMessage);
	TRAIN_API bool UnequipItem(UTrainProfileSubsystem* Profile, int32 SlotIndex, FString& OutMessage);
	TRAIN_API bool SocketGem(UTrainProfileSubsystem* Profile, int32 SlotIndex, const FString& GemInstanceId, FString& OutMessage);
	TRAIN_API bool UnsocketGem(UTrainProfileSubsystem* Profile, int32 SlotIndex, FString& OutMessage);
	TRAIN_API bool EquipRune(UTrainProfileSubsystem* Profile, int32 SlotIndex, const FString& RuneInstanceId, FString& OutMessage);
	TRAIN_API bool UnequipRune(UTrainProfileSubsystem* Profile, int32 SlotIndex, FString& OutMessage);
	TRAIN_API bool DisassembleItem(UTrainProfileSubsystem* Profile, const FString& InstanceId, FString& OutMessage);
	TRAIN_API bool ClaimMail(UTrainProfileSubsystem* Profile, const FString& MailId, FString& OutMessage);
	TRAIN_API bool UpgradeWeapon(UTrainProfileSubsystem* Profile, FString& OutMessage);
	TRAIN_API bool UpgradeSkill(UTrainProfileSubsystem* Profile, const FString& SkillId, FString& OutMessage);
	TRAIN_API bool UpgradeFlow(UTrainProfileSubsystem* Profile, FString& OutMessage);
	TRAIN_API bool SelectTalent(UTrainProfileSubsystem* Profile, const FString& Choice, FString& OutMessage);
	TRAIN_API bool GrantS5Kit(UTrainProfileSubsystem* Profile, FString& OutMessage);
	/** S6：合成（消耗输入/金币/精华，产出装备或宝石实例入背包；失败不改档）。 */
	TRAIN_API bool Synthesize(UTrainProfileSubsystem* Profile, const FString& RecipeId, FString& OutMessage);
	/** S6：合成可用性与首要禁用原因（界面用；不读写档案）。 */
	TRAIN_API bool CanSynthesize(const FTrainProfileData& Data, const UTrainGameData* GameData, const FString& RecipeId, FString& OutReason);

	/** S5 联机：养成操作名白名单（供房主端校验客户端请求）。 */
	TRAIN_API bool IsKnownGrowthOp(const FString& Op);
	/** S5 联机：将写操作描述（Op/SlotIndex/Arg）统一分发到对应养成操作（个人世界/房主本机/房主批准后客户端共用）。 */
	TRAIN_API bool ExecuteGrowthOp(UTrainProfileSubsystem* Profile, const FString& Op, int32 SlotIndex, const FString& Arg, FString& OutMessage);

	/** 清理过期邮件（返回移除数量；调用方负责随后保存）。 */
	TRAIN_API int32 RemoveExpiredMails(FTrainProfileData& Data, const FString& ProfileId, int64 NowUtcSeconds);

	// ---- 资源/升级可用性（界面禁用原因用） ----
	TRAIN_API bool CanUpgradeWeapon(const FTrainProfileData& Data, const UTrainGameData* GameData, FString& OutReason);
	TRAIN_API bool CanUpgradeSkill(const FTrainProfileData& Data, const UTrainGameData* GameData, const FString& SkillId, FString& OutReason);
	TRAIN_API bool CanUpgradeFlow(const FTrainProfileData& Data, const UTrainGameData* GameData, FString& OutReason);
	TRAIN_API float GetSkillMultiplier(const UTrainGameData* GameData, const FString& SkillId, int32 Level);

	/** 邮件容量（GameRules.MailboxCapacity，默认 50）。 */
	TRAIN_API int32 GetMailboxCapacity(const UTrainGameData* GameData);
	/** 当前 UTC 秒。 */
	TRAIN_API int64 NowUtcSeconds();
}
