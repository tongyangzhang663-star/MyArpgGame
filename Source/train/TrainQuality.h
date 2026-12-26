#pragma once

#include "CoreMinimal.h"
#include "TrainProfile.h"

/** 画质档应用（Cvar 切换 + 日志证据）。 */
namespace TrainQuality
{
	/** 应用画质档：设置相关 CVar 并输出 [TrainQuality] 前后值日志；返回可读摘要。 */
	void Apply(ETrainQualityTier Tier, FString& OutSummary);

	/** 当前画质相关 CVar 的日志快照。 */
	void LogCurrent(const TCHAR* Reason);

	/** 当前各 CVar 是否可即时生效（用于日志/验收）。 */
	FString DescribeTier(ETrainQualityTier Tier);
}
