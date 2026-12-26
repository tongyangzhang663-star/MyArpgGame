#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "TrainPlayerState.h"
#include "TrainDrop.h"
#include "TrainPlayerController.generated.h"

class STrainHUDWidget;
class UTrainInputConfig;

UCLASS()
class TRAIN_API ATrainPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	ATrainPlayerController();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void SetupInputComponent() override;
	virtual void PlayerTick(float DeltaTime) override;

	void ToggleLog() { bShowLog = !bShowLog; }
	void ToggleDamageNumbers() { bShowDamageNumbers = !bShowDamageNumbers; }
	void ToggleInvincibleMarker() { bShowInvincibleMarker = !bShowInvincibleMarker; }

	bool IsLogVisible() const { return bShowLog; }
	bool IsDamageNumbersVisible() const { return bShowDamageNumbers; }
	bool IsInvincibleMarkerVisible() const { return bShowInvincibleMarker; }

	/** 输入配置（延迟构建运行时 IMC/IA；由本地英雄绑定输入时使用）。 */
	UTrainInputConfig* GetInputConfig();

	/** 本地 PlayerController：向 Enhanced Input 子系统注册映射上下文。 */
	void AddInputMappingContext();

	/** 当前世界是否为副本地图（L_CombatDungeon；服务器与客户端通用）。 */
	bool IsInDungeonWorld() const;

	/** 客户端把本地档案 ID 上报给服务器（写入复制的 PlayerState，仅显示用）。 */
	UFUNCTION(Server, Reliable)
	void ServerReportProfileId(const FString& InProfileId);

	/** S3：客户端把本地档案/英雄/定位上报给服务器（进房主世界后作为入队申请显示信息）。 */
	UFUNCTION(Server, Reliable)
	void ServerReportIdentity(const FString& InProfileId, const FString& InHeroId, const FString& InRoleId);

	/** 房主通知客户端返回个人世界并显示可读原因。 */
	UFUNCTION(Client, Reliable)
	void ClientReturnToPersonalWithMessage(const FString& Message);

	/** 房主/服务器通知客户端显示可读横幅（如被接受入队、AI 替换）。 */
	UFUNCTION(Client, Reliable)
	void ClientShowBannerMessage(const FString& Message);

	// ---- S4：客户端 → 服务器（全部在服务器权威端校验执行） ----
	/** F 按下（副本内：自救/开始救援/开箱/出口请求；大世界：死亡复活）。 */
	UFUNCTION(Server, Reliable)
	void ServerInteractPressed();

	/** F 松开（副本内中断按住式救援）。 */
	UFUNCTION(Server, Reliable)
	void ServerInteractReleased();

	/** G 按下（大世界入口：开始单人副本）。 */
	UFUNCTION(Server, Reliable)
	void ServerSecondaryInteract();

	UFUNCTION(Server, Reliable)
	void ServerSetRole(const FString& RoleId);

	UFUNCTION(Server, Reliable)
	void ServerSetReady(bool bReady);

	/** 房主开始组队副本。 */
	UFUNCTION(Server, Reliable)
	void ServerStartDungeon();

	/** 面板/弹窗：发起退出请求或中途放弃（服务器决定弹窗/请求）。 */
	UFUNCTION(Server, Reliable)
	void ServerRequestExitOrAbandon();

	/** 弹窗确认：确认中途放弃副本。 */
	UFUNCTION(Server, Reliable)
	void ServerConfirmAbandonDungeon();

	/** 弹窗确认：确认通关后退出副本。 */
	UFUNCTION(Server, Reliable)
	void ServerConfirmExitDungeon();

	/** 本地上报开箱结果（客户端在本地档案应用奖励后回报服务器登记已开）。 */
	UFUNCTION(Server, Reliable)
	void ServerReportChestResult(bool bSuccess, const FString& Message);

	/** S6：客户端上报本地大世界击杀掉落入档结果。 */
	UFUNCTION(Server, Reliable)
	void ServerReportWorldKillRewardResult(const FString& EventId, bool bSuccess, const FString& Message);

	// ---- S4：服务器 → 客户端 ----
	/** 请客户端在本地档案上应用开箱奖励并上报结果。 */
	UFUNCTION(Client, Reliable)
	void ClientApplyChestReward();

	/** S6：服务器把该玩家独立掷点的大世界击杀掉落奖励发到客户端本地入档。 */
	UFUNCTION(Client, Reliable)
	void ClientApplyWorldKillReward(const FTrainWorldKillReward& Reward);

	/** 显示确认弹窗（Action："Abandon"=放弃副本，"Exit"=退出副本）。 */
	UFUNCTION(Client, Reliable)
	void ClientShowConfirmModal(const FString& Title, const FString& Message, const FString& Action);

	/** 关闭确认弹窗。 */
	UFUNCTION(Client, Reliable)
	void ClientHideConfirmModal();

	/** 当前本地 HUD 是否已创建（测试/调试用）。 */
	bool HasHUDWidget() const { return HUDWidget.IsValid(); }

	// ---- S5：联机养成同步 ----
	/** 客户端：上报本地养成摘要（房主校验档案一致后写入 PS 复制字段与内部缓存）。 */
	UFUNCTION(Server, Reliable)
	void ServerReportGrowthSnapshot(const FTrainGrowthNetSnapshot& Snapshot);

	/** 客户端：请求养成写操作（房主校验：大世界允许、副本内拒绝、会话/档案一致、操作白名单）。 */
	UFUNCTION(Server, Reliable)
	void ServerRequestGrowthOp(const FString& Op, int32 SlotIndex, const FString& Arg, int32 RequestId);

	/** 房主：养成操作批准/拒绝结果（客户端批准后在本机执行并保存，成功则重新上报快照）。 */
	UFUNCTION(Client, Reliable)
	void ClientGrowthOpResult(int32 RequestId, bool bApproved, const FString& Message);

	/** 房主：开始副本前请客户端立即上报最新养成摘要。 */
	UFUNCTION(Client, Reliable)
	void ClientRequestGrowthSync();

	/** 本机发起养成写操作：房主/个人世界直接执行；房主世界客机提交房主批准后执行。 */
	bool RequestGrowthOp(const FString& Op, int32 SlotIndex, const FString& Arg, FString& OutMessage);

	/** 上报当前本地养成摘要（客机走 RPC；房主本机刷新自身 PS 快照）。 */
	void ReportGrowthSnapshot();

private:
	struct FPendingGrowthOp
	{
		FString Op;
		int32 SlotIndex = 0;
		FString Arg;
	};
	TMap<int32, FPendingGrowthOp> PendingGrowthOps;
	int32 NextGrowthRequestId = 1;
	int64 LastSentGrowthRevision = -1;
	FString LastSentGrowthProfileId;
	double LastGrowthReportTime = -1.0;

	void OnInteractPressed();
	void OnInteractReleased();
	void OnSecondaryInteractPressed();
	void OnOpenSessionPressed();
	void OnOpenPlatformPressed();
	void OnClosePanelsPressed();
	void OnOpenCharacterPressed();

	TSharedPtr<STrainHUDWidget> HUDWidget;

	UPROPERTY()
	TObjectPtr<UTrainInputConfig> InputConfig;

	// 调试开关：F1 默认开、F2 默认开、F3 默认关
	bool bShowLog = true;
	bool bShowDamageNumbers = true;
	bool bShowInvincibleMarker = false;
};
