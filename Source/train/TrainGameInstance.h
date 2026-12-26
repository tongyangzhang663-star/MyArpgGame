#pragma once

#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "Net/Core/Connection/NetEnums.h"
#include "TrainGameInstance.generated.h"

class UTrainSessionSubsystem;

/**
 * S2 游戏实例：监听引擎网络/地图切换失败事件，转发给会话子系统做可读提示与回个人世界处理。
 */
UCLASS()
class TRAIN_API UTrainGameInstance : public UGameInstance
{
	GENERATED_BODY()

public:
	virtual void Init() override;
	virtual void Shutdown() override;

	UTrainSessionSubsystem* GetTrainSession() const;

	/** S4：跨地图保留的 AI 队友 CompanionId 列表（仅房主进程内存，不持久化）。 */
	TArray<FString> PendingCompanionIds;

	/** S4：当前世界是否是副本（由 GameMode BeginPlay 按地图设置，供 Session/UI 查询）。 */
	bool bWorldIsDungeon = false;

	/** S4：本进程是单人副本（非 Listen Server）。 */
	bool bDungeonSingle = false;

	/** S4：跨图 Listen Server 期望保留的监听端口（TravelToMap 写入，新世界 InitGame 消费；0 表示不限定）。 */
	int32 PendingListenPort = 0;

	/** S4：跨地图（副本进出/返回大世界）队伍恢复：槽位顺序的档案 ID（索引=槽位，空串表示空位）。 */
	TArray<FString> PendingPartySlots;

	/** S4：跨地图恢复的房主档案 ID。 */
	FString PendingHostProfileId;

	/** S4：下一次进入地图后是否需要按 PendingPartySlots 恢复队伍/位置。 */
	bool bPendingPartyRestore = false;

	/** S4：本次恢复是否来自副本（进入/返回）；仅日志区分用。 */
	bool bPendingRestoreFromDungeon = false;

	/** S4：进入副本时每名真人的荣耀装等快照（档案 ID → 快照；跨图恢复时写入 PlayerState）。 */
	TMap<FString, int32> PendingPartyGlory;

	/** S4：跨图恢复时每名真人的定位（档案 ID → 定位；进本/返回大世界时保留所选定位）。 */
	TMap<FString, FString> PendingPartyRoles;

private:
	void HandleNetworkFailureInternal(UWorld* World, class UNetDriver* NetDriver, ENetworkFailure::Type FailureType, const FString& ErrorString);
	void HandleTravelFailureInternal(UWorld* World, ETravelFailure::Type FailureType, const FString& ErrorString);

	FDelegateHandle NetworkFailureHandle;
	FDelegateHandle TravelFailureHandle;
};
