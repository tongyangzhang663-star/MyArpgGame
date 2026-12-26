#pragma once

#include "CoreMinimal.h"
#include "TrainDrop.generated.h"

class UWorld;

/** S6：单条掉落结果（服务器权威掷点后随 RPC 发送给客户端，客户端按此入档）。 */
USTRUCT()
struct TRAIN_API FTrainDropEntry
{
	GENERATED_BODY()

	/** Currency / Material / Equipment / Gem / Rune。 */
	UPROPERTY()
	FString ItemType;

	/** 金币为 Gold / 精华为 Essence；材料为材料 ID；装备/宝石为定义 ID（已解析 SetEquip/SetGem）。 */
	UPROPERTY()
	FString ItemId;

	UPROPERTY()
	int32 Count = 0;

	/** 装备专用：实例荣耀装等。 */
	UPROPERTY()
	int32 GloryLevel = 0;

	/** 装备专用：词条等级 1–3。 */
	UPROPERTY()
	int32 AffixLevel = 0;

	/** 装备专用：词条最终数值。 */
	UPROPERTY()
	float AffixValue = 0.f;
};

/** S6：单个玩家的一次大世界击杀掉落奖励（世界内每个真人玩家各一份独立掷点）。 */
USTRUCT()
struct TRAIN_API FTrainWorldKillReward
{
	GENERATED_BODY()

	UPROPERTY()
	FString ProfileId;

	UPROPERTY()
	FString EnemyId;

	UPROPERTY()
	FString EventId;

	UPROPERTY()
	TArray<FTrainDropEntry> Entries;
};

/**
 * S6 大世界击杀掉落：全服无地面掉落物，击杀后由服务器为世界内每个真人玩家独立掷点，
 * 各客户端将属于自己档案的一份奖励入包/入邮件并保存。日志前缀 [TrainDrop]。
 */
namespace TrainDrop
{
	/** 仅 Melee / Ranged / Charge 三类大世界小怪可触发掉落。 */
	TRAIN_API bool IsWorldKillBehavior(const FString& Behavior);

	/** 事件 ID 格式：WorldKill:<ProfileId>:<EnemySpawnId>:<KillSeq>。 */
	TRAIN_API FString MakeWorldKillEventId(const FString& ProfileId, const FString& EnemySpawnId, int32 KillSeq);

	/** 本次进程内是否已结算（内存幂等；跨存档以 ProcessedRewardIds 为准备份）。 */
	TRAIN_API bool IsWorldKillEventProcessed(const FString& ProfileId, const FString& EventId);
	/** 测试用：清空进程内已结算事件集合。 */
	TRAIN_API void ResetProcessedEventsForTests();

	/**
	 * 服务器权威掷点：针对指定敌人（Behavior ∈ Melee/Ranged/Charge）按 Drops 表 SourceType=WorldKill 行逐行独立判定，
	 * GloryHighest 为该玩家档案的历史最高荣耀装等。不读写任何档案。
	 */
	TRAIN_API bool RollWorldKillReward(UWorld* World, const FString& ProfileId, int32 GloryHighest, const FString& EnemyId,
		const FString& EventId, FTrainWorldKillReward& OutReward, FString& OutError);

	/**
	 * 本地应用：把一份奖励结算到本机档案（货币/材料直入、装备/宝石先入包、溢出合并 1 封邮件、
	 * 满邮箱/存档失败整体回滚、ProcessedRewardIds 幂等）。成功返回 true 且 OutMessage 为多行获得提示。
	 */
	TRAIN_API bool ApplyWorldKillRewardToLocalProfile(UWorld* World, const FTrainWorldKillReward& Reward, FString& OutMessage);
}
