#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tickable.h"
#include "Net/Core/Connection/NetEnums.h"
#include "TrainGameState.h"
#include "TrainSession.generated.h"

class ATrainPlayerController;
class ATrainPlayerState;
class APawn;
class UTrainGameData;
class UTrainProfileSubsystem;
class ATrainAICompanion;

/** 会话状态（每个客户端进程独立判断）。 */
UENUM()
enum class ETrainSessionState : uint8
{
	/** 冷启动的启动界面。 */
	StartupMenu,
	/** 本地单人个人世界（不监听）。 */
	PersonalWorld,
	/** 房主：Listen Server（端口 7777），最多 4 人。 */
	Hosting,
	/** 已加入房主世界的客户端。 */
	ConnectedClient
};

/** 面板/HUD 展示用的成员信息（从复制的 PlayerState 读取）。 */
struct FTrainSessionMember
{
	FString ProfileId;
	int32 PlayerSlot = 0;
	FString HeroName;
	FString RoleName;
	FString HeroId;
	FString RoleId;
	bool bIsHost = false;
	bool bIsSelf = false;
	bool bAlive = true;
	float Health = 0.f;
	float MaxHealth = 0.f;
	// S4：定位/准备/倒地
	bool bReady = false;
	bool bDowned = false;
	float DownedElapsed = 0.f;
};

/** S3 组队平台条目（本地模拟招募 + 本机真实队伍）。 */
struct FTrainPlatformTeamInfo
{
	FString EntryId;
	FString Title;
	FString HostName;
	FString HostProfileId;
	FString TargetName;
	FString RoleId;
	FString RoleName;
	int32 MemberCount = 1;
	int32 MaxMembers = 4;
	FString Address;
	bool bSimulated = false;
	bool bOwnTeam = false;
	FString ButtonLabel;
};

/** S3 AI 队友展示信息（供 HUD/队伍面板读取，来自复制的 AI 列表与 Companions 表）。 */
struct FTrainAICompanionInfo
{
	FString CompanionId;
	FString DisplayName;
	FString HeroId;
	FString StateText;
	bool bAlive = true;
	float Health = 0.f;
	float MaxHealth = 1.f;
	float ReviveRemaining = 0.f;
	float ReviveTotal = 0.f;
	int32 ReviveTargetSlot = -1;
	float RespawnRemaining = 0.f;
};

/**
 * 最小会话闭环：启动界面 / 个人世界 / 房主 Listen Server / 客户端加入、离开、移出、房主离开返回。
 * S3 增补：组队平台（本地模拟招募 + 本机真实队伍注册 + 快速匹配 2s）、AI 队友、虚影入队申请。
 * 状态仅保存于内存，不随档案落盘；世界重载（OpenLevel / ClientTravel）后按 NetMode 重建。
 */
UCLASS()
class TRAIN_API UTrainSessionSubsystem : public UGameInstanceSubsystem, public FTickableGameObject
{
	GENERATED_BODY()

public:
	static constexpr int32 MaxPlayers = 4;
	static constexpr int32 DefaultPort = 7777;
	static constexpr float EntranceInteractRadius = 300.f;
	static constexpr float ReturnToPersonalDelaySeconds = 1.5f;
	static constexpr const TCHAR* PersonalWorldURL = TEXT("/Game/Dev/L_CombatGym");

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// FTickableGameObject
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	/** 每个本地世界就绪后由本地 PlayerController 调用一次（客户端/房主/单人）。 */
	void WorldReady(UWorld* InWorld, ATrainPlayerController* LocalPC);

	ETrainSessionState GetState() const { return State; }
	bool ShouldShowStartupMenu() const { return State == ETrainSessionState::StartupMenu; }
	bool IsHosting() const { return State == ETrainSessionState::Hosting; }
	bool IsConnectedClient() const { return State == ETrainSessionState::ConnectedClient; }
	bool IsInTeam() const { return State == ETrainSessionState::Hosting || State == ETrainSessionState::ConnectedClient; }
	bool IsPanelOpen() const { return bPanelOpen; }
	bool IsReturningToPersonal() const { return bPendingPersonalReturn; }
	bool IsAutoEnterPersonalWorld() const { return bSkipStartupMenu; }

	/** 状态提示（启动界面/面板底部显示的可读中文）。 */
	const FString& GetStatusMessage() const { return StatusMessage; }
	void SetStatusMessage(const FString& InMessage) { StatusMessage = InMessage; }

	/** HUD 一次性横幅；Seconds<=0 表示用默认 3.5 秒。 */
	void ShowBanner(const FString& InText, float Seconds = 3.5f);
	void ClearBanner() { BannerText.Reset(); }
	FString GetBannerText() const;

	/** 成员列表（当前世界 PlayerArray，读复制的 PlayerState）。 */
	void GetMembers(TArray<FTrainSessionMember>& OutMembers) const;
	int32 GetMemberCount() const;

	const FString& GetAddressInput() const { return AddressInput; }
	void SetAddressInput(const FString& InAddress) { AddressInput = InAddress; }
	const FString& GetJoinAddress() const { return JoinAddress; }

	/** 本机列表地址：同进程 PIE 跟随房主实际监听端口（编辑器默认 17777），非 PIE 为 127.0.0.1:7777。 */
	FString GetLocalAddressString() const;

	/** 当前/本机 Listen Server 端口：PIE 跟随编辑器实际端口，非 PIE 为 7777。 */
	int32 GetListenPort() const;

	/** 副本入口位置（由 ATrainDungeonEntrance::BeginPlay 注册）。 */
	void SetEntranceLocation(const FVector& InLocation, UWorld* InWorld);
	const FVector& GetEntranceLocation() const { return EntranceLocation; }
	bool HasEntranceLocation() const { return bHasEntranceLocation; }

	/** 给 HUD 的交互提示（按状态/距离/面板返回空表示不显示）。 */
	FString GetInteractionHint(const APawn* LocalPawn) const;
	bool IsPlayerNearEntrance(const APawn* LocalPawn) const;

	/** 交互键（F）：靠近入口时按状态处理。 */
	void HandleInteract(APawn* InteractingPawn);

	// 会话操作
	bool EnterPersonalWorld();
	bool CreateTeam();
	bool JoinByAddress(const FString& InAddress);
	bool LeaveTeam();
	bool EndTeam();
	bool KickMember(const ATrainPlayerState* TargetPlayerState);
	void RequestExitGame();

	/** 由房主通知（ClientReturnToPersonalWithMessage）：保存档案并立即返回个人世界。 */
	void ReturnToPersonalFromServer(const FString& Message);

	// 面板
	void TogglePanel();
	void OpenPanel();
	void ClosePanel();

	/** 关闭当前打开的队伍面板/组队平台（F4 统一入口）；返回 true 表示有面板被关闭。
	 *  由 Slate 全局输入预处理器调用，不依赖键盘焦点是否仍在面板内。 */
	bool TryCloseOpenPanelsFromInput();

	/** F4 是否属于本会话的窗口（多 PIE 实例同进程时，只让焦点所在窗口对应的会话响应 F4）。 */
	bool ShouldHandlePanelCloseKey() const;

	// ---- S5 角色界面（A 属性 / B 技能 / C 装备 / D 铭文 + 邮件视图） ----
	bool IsCharacterPanelOpen() const { return bCharacterPanelOpen; }
	/** B 键打开角色界面（先关闭 T/P 面板；与 T/P 互斥；项目规则禁止使用 Esc 作为输入）。 */
	void OpenCharacterPanel();
	void CloseCharacterPanel();
	int32 GetCharacterTab() const { return CharacterActiveTab; }
	void SetCharacterTab(int32 Tab);
	/** 角色界面是否有模态弹窗（宝石选择/分解确认）。 */
	bool HasCharacterModalOpen() const;
	/** 关闭角色界面最上层模态；无模态返回 false。 */
	bool DismissCharacterModal();
	/** 当前角色界面控件（未打开返回 nullptr）。 */
	class STrainCharacterWidget* GetCharacterWidget() const;

	// ---- S5 联机养成同步 ----
	/** 发起一次养成写操作（个人世界/房主本机直接执行；房主世界客机提交房主校验批准后在本机执行）。 */
	bool RequestGrowthOp(const FString& Op, int32 SlotIndex, const FString& Arg, FString& OutMessage);
	/** 房主世界客机（非权威，养成写操作需房主批准）。 */
	bool IsGuestClientInHostWorld() const;
	/** 最近一次异步返回的养成结果消息（客机批准/拒绝/执行结果），供角色界面回显。 */
	const FString& GetLastGrowthOpMessage() const { return LastGrowthOpMessage; }
	void SetLastGrowthOpMessage(const FString& InMessage) { LastGrowthOpMessage = InMessage; }
	/** 上报当前本地养成摘要（客机走 RPC；房主本机刷新自身 PS 快照）。 */
	void SyncGrowthSnapshot();

	// ---- S3 组队平台（本地模拟 + 本机真实队伍） ----
	bool IsPlatformOpen() const { return bPlatformOpen; }
	void OpenPlatform();
	void ClosePlatform();
	const TArray<FTrainPlatformTeamInfo>& GetPlatformEntries() const { return PlatformEntries; }
	void RefreshPlatformEntries();
	bool StartQuickMatch();
	void CancelQuickMatch();
	bool IsQuickMatching() const { return bQuickMatching; }
	float GetQuickMatchRemaining() const;
	const FString& GetQuickMatchTarget() const { return QuickMatchTargetName; }
	void SetQuickMatchTarget(const FString& InTarget) { QuickMatchTargetName = InTarget; }
	const FString& GetQuickMatchRole() const { return QuickMatchRoleId; }
	void SetQuickMatchRole(const FString& InRole) { QuickMatchRoleId = InRole; }
	const FString& GetPlatformStatus() const { return PlatformStatus; }
	void SetPlatformStatus(const FString& InStatus) { PlatformStatus = InStatus; }
	const FString& GetRecruitTitleInput() const { return RecruitTitleInput; }
	void SetRecruitTitleInput(const FString& InTitle) { RecruitTitleInput = InTitle; }
	bool IsPlatformQuickMatchResult(const FTrainPlatformTeamInfo& Entry) const { return (bHasQuickMatchResult && Entry.EntryId == QuickMatchResult.EntryId) || Entry.EntryId == TEXT("quick_match_result"); }
	/** 平台条目按钮：模拟条目→JoinSimulatedTeam；自己发布的真实队伍→打开面板（管理招募）；他人真实队伍→发送加入申请。 */
	bool ApplyToPlatformEntry(const FString& EntryId);
	bool JoinSimulatedTeam(const FString& Title);
	bool PublishRecruit(const FString& Title, FString& OutError);
	void CloseRecruit();
	bool IsRecruitPublished() const { return bRecruitPublished; }
	static FString GetLocalTeamsDirectory();

	// ---- S3 AI 队友（房主 Listen Server） ----
	bool IsLocalProfileAIFillEnabled() const;
	bool SetAIFillEnabled(bool bEnabled, FString& OutError);
	void GetAICompanionInfos(TArray<FTrainAICompanionInfo>& OutInfos) const;
	bool AddAICompanionLocal(const FString& CompanionId = FString());
	bool RemoveAICompanionByIndex(int32 Index);

	// ---- S3 虚影入队申请 ----
	bool IsLocalApplicant() const;
	void GetApplicantInfos(TArray<FTrainApplicantInfo>& OutInfos) const;
	const FTrainApplicantInfo* GetLocalApplicant() const;
	float GetLocalApplicantRemaining() const;
	bool CancelOwnApplication();
	bool AcceptApplicant(int32 PlayerSlot);
	bool RejectApplicant(int32 PlayerSlot);
	ATrainAICompanion* GetNearestRevivableAI(const APawn* LocalPawn, float& OutDistance) const;

	// ---- S4：定位/准备/副本/确认弹窗 ----
	bool IsDungeonWorld() const;
	bool IsRaidInProgress() const;
	FString GetLocalRoleId() const;
	bool IsLocalReady() const;
	/** 本地玩家切换定位（Assault/Confront/Support），走服务器权威 RPC。 */
	void SetLocalRole(const FString& RoleId);
	/** 本地房主/成员切换准备状态。 */
	void ToggleLocalReady();
	void RequestStartDungeon();
	/** 房主/单人在面板点击「退出副本」：通关后弹退出确认，未通关弹放弃确认。 */
	void RequestExitOrAbandon();
	void GetRoleCounts(int32& OutAssault, int32& OutConfront, int32& OutSupport) const;
	/** 确认弹窗（由服务器经 ClientShowConfirmModal 触发，或本地 UI 触发）。Action: Exit / Abandon。 */
	void ShowConfirmModal(const FString& Title, const FString& Message, const FString& Action);
	void HideConfirmModal();
	bool IsConfirmModalOpen() const { return bConfirmModalOpen; }
	const FString& GetConfirmModalTitle() const { return ConfirmModalTitle; }
	const FString& GetConfirmModalMessage() const { return ConfirmModalMessage; }
	void ConfirmModalAccept();
	void ConfirmModalCancel();

	// 输入模式（UI 模式释放鼠标并暂停本地角色输入）
	void ApplyInputMode(bool bUIMode);

	/** 引擎网络失败/旅行失败事件（由 UTrainGameInstance 转发）。返回是否处理。 */
	bool HandleEngineNetworkFailure(ENetworkFailure::Type FailureType, const FString& ErrorString, FString& OutMessage);
	bool HandleEngineTravelFailure(ETravelFailure::Type FailureType, const FString& ErrorString, FString& OutMessage);

	/** 数据表首次加载失败时的可读错误（启动界面用）；成功时为空。 */
	const FString& GetDataLoadError() const { return DataLoadError; }

	static bool IsValidJoinAddress(const FString& InAddress, FString& OutNormalized);
	static bool AreDataTablesValidForEntry(const UTrainGameData* Data, FString& OutError);

private:
	UTrainGameData* GetGameData() const;
	ATrainPlayerController* GetLocalPC() const;
	UWorld* GetSessionWorld() const;
	UTrainProfileSubsystem* GetProfile() const;
	void TravelToPersonalWorld();
	void SchedulePersonalReturn(const FString& Banner, float DelaySeconds);
	bool SaveProfileWithMessage();
	void ShowStartupUI();
	void HideStartupUI();
	void RebuildUIInputMode();
	FString BuildJoinFailureMessage(const FString& ErrorString) const;

	/** 本会话所在世界的视口客户端（PIE 多实例同进程时 GEngine->GameViewport 可能指向另一个实例的视口，
	 *  不能用来添加/移除本会话的面板；优先取本地玩家自己的 ViewportClient）。 */
	class UGameViewportClient* GetSessionViewportClient() const;
	/** 把本会话控件加入其所属视口，并记录加入时使用的视口，关闭时从同一视口移除。 */
	void AddSessionWidget(const TSharedRef<class SWidget>& Widget, int32 ZOrder, TWeakObjectPtr<class UGameViewportClient>& OutViewport);
	void RemoveSessionWidget(const TSharedRef<class SWidget>& Widget, TWeakObjectPtr<class UGameViewportClient>& InOutViewport);

	TWeakObjectPtr<class UGameViewportClient> StartupViewportClient;
	TWeakObjectPtr<class UGameViewportClient> PanelViewportClient;
	TWeakObjectPtr<class UGameViewportClient> PlatformViewportClient;
	TWeakObjectPtr<class UGameViewportClient> ConfirmModalViewportClient;
	TWeakObjectPtr<class UGameViewportClient> CharacterViewportClient;

	// S5 角色界面
	bool bCharacterPanelOpen = false;
	int32 CharacterActiveTab = 0;
	TSharedPtr<class SWidget> CharacterWidget;

	ETrainSessionState State = ETrainSessionState::StartupMenu;
	bool bSkipStartupMenu = false;
	bool bStartupPhase = true;
	bool bPanelOpen = false;
	bool bPendingPersonalReturn = false;
	bool bJoinAttemptPending = false;
	bool bPendingHostingBanner = false;
	bool bHasEntranceLocation = false;

	double ReturnToPersonalAt = 0.0;
	double JoinAttemptStart = 0.0;
	// S4：跨图旅行（ServerTravel）后世界对象更换；给客户端连接一个恢复窗口，避免加载期间误判房主离开。
	TWeakObjectPtr<UWorld> LastIdleCheckWorld;
	double IdleGraceUntilRealTime = 0.0;
	double BannerStartRealTime = 0.0;
	float BannerDuration = 3.5f;
	FString BannerText;
	FString StatusMessage;
	FString DataLoadError;
	FString JoinAddress;
	FString AddressInput;
	FString PendingPersonalBanner;
	FString PendingJoinTarget;

	FVector EntranceLocation = FVector::ZeroVector;

	TSharedPtr<SWidget> StartupWidget;
	TSharedPtr<SWidget> SessionPanel;

	// F4 全局输入预处理器：UIOnly 模式下键盘焦点丢失/落到非面板控件时仍能关闭面板。
	void EnsurePanelCloseInputProcessor();
	void ReleasePanelCloseInputProcessor();
	TSharedPtr<class IInputProcessor> PanelCloseInputProcessor;

	// S3 组队平台
	void CleanupRecruitFile();
	FString BuildLocalTeamFilePath(const FString& HostProfileId) const;
	bool WriteLocalTeamFile(const FString& HostProfileId, const FString& Title, const FString& TargetName, const FString& RoleId) const;
	bool ReadLocalTeams(TArray<FTrainPlatformTeamInfo>& OutEntries) const;

	bool bPlatformOpen = false;
	bool bQuickMatching = false;
	bool bHasQuickMatchResult = false;
	bool bRecruitPublished = false;
	bool bS3CompatAutoAccept = false;
	double QuickMatchEndRealTime = 0.0;
	double LastPlatformRefreshRealTime = 0.0;
	double LastPlatformStatusRealTime = 0.0;
	FString QuickMatchTargetName = TEXT("训练假人");
	FString QuickMatchRoleId = TEXT("Assault");
	FString PlatformStatus;
	FString RecruitTitleInput = TEXT("木桩试炼·随便来");
	FString RecruitFilePath;
	FTrainPlatformTeamInfo QuickMatchResult;
	TArray<FTrainPlatformTeamInfo> PlatformEntries;
	TSharedPtr<SWidget> PlatformWidget;

	// S5 联机养成
	FString LastGrowthOpMessage;

	// S4 确认弹窗
	void EnsureConfirmModalWidget();
	TSharedPtr<SWidget> ConfirmModalWidget;
	bool bConfirmModalOpen = false;
	FString ConfirmModalTitle;
	FString ConfirmModalMessage;
	FString ConfirmModalAction;
};
