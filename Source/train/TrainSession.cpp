#include "TrainSession.h"
#include "TrainPlayerController.h"
#include "TrainPlayerState.h"
#include "TrainAttributeSet.h"
#include "TrainBaseHero.h"
#include "TrainGameData.h"
#include "TrainTableRows.h"
#include "TrainProfile.h"
#include "TrainGrowth.h"
#include "TrainSessionUI.h"
#include "TrainCharacterUI.h"
#include "TrainDungeonEntrance.h"
#include "TrainGameMode.h"
#include "TrainGameState.h"
#include "TrainAICompanion.h"
#include "TrainShadowProxy.h"
#include "Serialization/JsonSerializer.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/NetConnection.h"
#include "Engine/NetDriver.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PawnMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "CoreGlobals.h"
#include "HAL/PlatformTime.h"
#include "HAL/PlatformMisc.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Application/IInputProcessor.h"
#include "InputCoreTypes.h"
#include "Sockets.h"
#include "SocketSubsystem.h"
#include "IPAddress.h"

// 只把“已有监听中的 socket”视为端口占用：尝试 Connect(127.0.0.1:Port)，连得上说明有监听者；
// 刚关闭服务器留下的 TIME_WAIT 连接不会接受新连接，因此不会被误判为占用。
// 在 PIE 下，GameInstance 子系统 Initialize 时 UE::GetPlayInEditorID() 可能尚不可用（实测为 -1），
// 世界就绪后再按 WorldContext 的 PIEInstance 或包名前缀（UEDPIE_<id>_）解析一次。
static int32 TrainDetectPIEIdInWorld(UWorld* InWorld)
{
	if (!InWorld)
	{
		return INDEX_NONE;
	}
	if (InWorld->WorldType == EWorldType::PIE)
	{
		if (GEngine)
		{
			if (const FWorldContext* Ctx = GEngine->GetWorldContextFromWorld(InWorld))
			{
				if (Ctx->PIEInstance >= 0)
				{
					return Ctx->PIEInstance;
				}
			}
		}
		int32 ParsedId = INDEX_NONE;
		const FString PackageName = InWorld->GetOutermost() ? InWorld->GetOutermost()->GetName() : FString();
		UWorld::RemovePIEPrefix(PackageName, &ParsedId);
		if (ParsedId >= 0)
		{
			return ParsedId;
		}
		return 0;
	}
	return INDEX_NONE;
}

// 编辑器 PIE 的 Listen Server 默认监听 17777（EditorPerProjectUserSettings.ini 的 ServerPort），
// 与独立进程的 7777 不同；同进程 PIE 时从正在监听的 PIE 世界读取实际端口。
static constexpr int32 TrainPIEFallbackListenPort = 17777;

static bool TrainIsPIEWorld(const UWorld* InWorld)
{
	return TrainDetectPIEIdInWorld(const_cast<UWorld*>(InWorld)) >= 0;
}

static int32 TrainFindPIEListenPort()
{
	if (!GEngine)
	{
		return 0;
	}
	for (const FWorldContext& Ctx : GEngine->GetWorldContexts())
	{
		UWorld* W = Ctx.World();
		if (!W || W->WorldType != EWorldType::PIE || W->GetNetMode() != NM_ListenServer)
		{
			continue;
		}
		if (UNetDriver* Driver = W->GetNetDriver())
		{
			const TSharedPtr<const FInternetAddr> Addr = Driver->GetLocalAddr();
			if (Addr.IsValid() && Addr->GetPort() > 0)
			{
				return Addr->GetPort();
			}
		}
	}
	return 0;
}

static int32 TrainFindCurrentListenPort(const UWorld* InWorld)
{
	if (InWorld)
	{
		if (UNetDriver* Driver = InWorld->GetNetDriver())
		{
			const TSharedPtr<const FInternetAddr> Addr = Driver->GetLocalAddr();
			if (Addr.IsValid() && Addr->GetPort() > 0)
			{
				return Addr->GetPort();
			}
		}
	}
	const int32 PIEPort = TrainFindPIEListenPort();
	if (PIEPort > 0)
	{
		return PIEPort;
	}
	if (TrainIsPIEWorld(InWorld))
	{
		return TrainPIEFallbackListenPort;
	}
	return UTrainSessionSubsystem::DefaultPort;
}

static bool TrainIsListenPortBusy(int32 Port)
{
	ISocketSubsystem* SocketSS = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
	if (!SocketSS)
	{
		return false;
	}
	FSocket* Probe = SocketSS->CreateSocket(NAME_Stream, TEXT("TrainPortProbe"), false);
	if (!Probe)
	{
		return false;
	}
	TSharedRef<FInternetAddr> Addr = SocketSS->CreateInternetAddr();
	bool bValid = false;
	Addr->SetIp(TEXT("127.0.0.1"), bValid);
	Addr->SetPort(Port);
	const bool bBusy = Probe->Connect(*Addr);
	Probe->Close();
	SocketSS->DestroySocket(Probe);
	return bBusy;
}

// 面板关闭/切换键兜底：UIOnly 输入模式下，键盘输入只送 Slate，PlayerController 收不到
// 游戏输入绑定（B/T/P/F4 的游戏键绑定失效），焦点丢失时 Slate 也不会把 F4 送到面板控件。
// 这里用 Slate 全局输入预处理器在 UI 路由之前统一拦截（项目规则：不得把 Esc 作为输入）：
//   - F4：关闭当前最上层（角色弹窗 → 角色界面 → 组队平台 → 队伍面板）；
//   - T/P：任意面板打开期间执行与 PlayerController 相同的互斥打开/切换/关闭语义
//     （弹窗打开时只消费，不切换底层界面）；
//   - B：任意面板/弹窗打开期间只消费、不切换到角色界面（与 PlayerController 守卫一致）。
class FTrainPanelCloseInputProcessor : public IInputProcessor
{
public:
	explicit FTrainPanelCloseInputProcessor(UTrainSessionSubsystem* InSession) : WeakSession(InSession) {}

	virtual void Tick(const float DeltaTime, FSlateApplication& SlateApp, TSharedRef<ICursor> Cursor) override {}

	virtual bool HandleKeyDownEvent(FSlateApplication& SlateApp, const FKeyEvent& InKeyEvent) override
	{
		const FKey Key = InKeyEvent.GetKey();
		const bool bCloseKey = Key == EKeys::F4;
		const bool bSwitchKey = Key == EKeys::T || Key == EKeys::P || Key == EKeys::B;
		if (!bCloseKey && !bSwitchKey)
		{
			return false;
		}
		UTrainSessionSubsystem* Session = WeakSession.Get();
		if (!Session)
		{
			return false;
		}
		// 同进程多 PIE 实例时每个会话都有一个预处理器，按键会依次送到它们；
		// 只让焦点所在窗口对应的会话处理，避免客户端会话先“吃掉”房主窗口的按键。
		if (!Session->ShouldHandlePanelCloseKey())
		{
			return false;
		}
		if (Key == EKeys::F4)
		{
			return Session->TryCloseOpenPanelsFromInput();
		}
		// B/T/P：仅在已有面板/弹窗打开时接管（无面板时交还 PlayerInput 的游戏键绑定）。
		const bool bAnyPanel = Session->IsPanelOpen() || Session->IsPlatformOpen() || Session->IsCharacterPanelOpen();
		if (!bAnyPanel && !Session->IsConfirmModalOpen())
		{
			return false;
		}
		// 弹窗为最上层：只消费 B/T/P，不替换底层界面（F4 关闭弹窗）。
		if (Session->IsConfirmModalOpen() || Session->HasCharacterModalOpen())
		{
			return true;
		}
		// B：任意面板打开期间不切换到角色界面（与 PC::OnOpenCharacterPressed 守卫一致），只消费。
		if (Key == EKeys::B)
		{
			return true;
		}
		if (Key == EKeys::T)
		{
			if (Session->IsPlatformOpen())
			{
				Session->ClosePlatform();
			}
			if (Session->IsPanelOpen())
			{
				Session->ClosePanel();
			}
			else
			{
				Session->OpenPanel();
			}
			return true;
		}
		// P：与 PC::OnOpenPlatformPressed 相同的互斥规则。
		if (Session->IsPlatformOpen())
		{
			Session->ClosePlatform();
		}
		else
		{
			if (Session->IsPanelOpen())
			{
				Session->ClosePanel();
			}
			Session->OpenPlatform();
		}
		return true;
	}

	virtual const TCHAR* GetDebugName() const override { return TEXT("TrainPanelCloseInputProcessor"); }

private:
	TWeakObjectPtr<UTrainSessionSubsystem> WeakSession;
};

void UTrainSessionSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	bSkipStartupMenu = FParse::Param(FCommandLine::Get(), TEXT("TrainAutoEnterPersonalWorld")) || (UE::GetPlayInEditorID() >= 0);
	bStartupPhase = !bSkipStartupMenu;
	State = bStartupPhase ? ETrainSessionState::StartupMenu : ETrainSessionState::PersonalWorld;
	AddressInput = GetLocalAddressString();

	if (UTrainGameData* Data = GetGameData())
	{
		Data->EnsureLoaded();
		if (!Data->IsDataValid())
		{
			FString Msg;
			AreDataTablesValidForEntry(Data, Msg);
			DataLoadError = Msg;
			StatusMessage = DataLoadError;
		}
	}

	UE_LOG(LogTemp, Display, TEXT("[TrainSession] 初始化完成：跳过启动界面=%s 数据表校验=%s"),
		bSkipStartupMenu ? TEXT("是") : TEXT("否"), DataLoadError.IsEmpty() ? TEXT("通过") : *DataLoadError);

	EnsurePanelCloseInputProcessor();
}

void UTrainSessionSubsystem::Deinitialize()
{
	ReleasePanelCloseInputProcessor();
	HideStartupUI();
	if (bPlatformOpen)
	{
		ClosePlatform();
	}
	if (bPanelOpen)
	{
		ClosePanel();
	}
	if (bCharacterPanelOpen || CharacterWidget.IsValid())
	{
		CloseCharacterPanel();
	}
	CleanupRecruitFile();
	Super::Deinitialize();
}

UTrainGameData* UTrainSessionSubsystem::GetGameData() const
{
	UGameInstance* GI = GetGameInstance();
	return GI ? GI->GetSubsystem<UTrainGameData>() : nullptr;
}

UTrainProfileSubsystem* UTrainSessionSubsystem::GetProfile() const
{
	UGameInstance* GI = GetGameInstance();
	return GI ? GI->GetSubsystem<UTrainProfileSubsystem>() : nullptr;
}

UWorld* UTrainSessionSubsystem::GetSessionWorld() const
{
	UGameInstance* GI = GetGameInstance();
	return GI ? GI->GetWorld() : nullptr;
}

ATrainPlayerController* UTrainSessionSubsystem::GetLocalPC() const
{
	UWorld* World = GetSessionWorld();
	if (!World)
	{
		return nullptr;
	}
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		if (ATrainPlayerController* PC = Cast<ATrainPlayerController>(It->Get()))
		{
			if (PC->IsLocalController())
			{
				return PC;
			}
		}
	}
	return nullptr;
}

TStatId UTrainSessionSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UTrainSessionSubsystem, STATGROUP_Tickables);
}

FString UTrainSessionSubsystem::GetLocalAddressString() const
{
	return FString::Printf(TEXT("127.0.0.1:%d"), TrainFindCurrentListenPort(GetSessionWorld()));
}

int32 UTrainSessionSubsystem::GetListenPort() const
{
	return TrainFindCurrentListenPort(GetSessionWorld());
}

bool UTrainSessionSubsystem::AreDataTablesValidForEntry(const UTrainGameData* Data, FString& OutError)
{
	if (!Data)
	{
		OutError = TEXT("数据表未加载");
		return false;
	}
	if (Data->IsDataValid())
	{
		OutError.Reset();
		return true;
	}
	FString First;
	if (Data->GetLoadErrors().Num() > 0)
	{
		First = Data->GetLoadErrors()[0];
		First.RemoveFromStart(TEXT("[TrainData] "));
		First.RemoveFromStart(TEXT("数据表校验失败："));
	}
	OutError = First.IsEmpty() ? TEXT("数据表校验失败，详见日志") : FString::Printf(TEXT("数据表校验失败：%s"), *First);
	return false;
}

void UTrainSessionSubsystem::WorldReady(UWorld* InWorld, ATrainPlayerController* LocalPC)
{
	if (!InWorld || !LocalPC)
	{
		return;
	}

	// PIE 每次世界就绪时再解析一次本地档案（Initialize 时 PIE 实例号可能还拿不到）。
	const int32 PIEId = TrainDetectPIEIdInWorld(InWorld);
	if (PIEId >= 0)
	{
		bSkipStartupMenu = true;
		bStartupPhase = false;
	}
	if (UTrainProfileSubsystem* Profile = GetProfile())
	{
		Profile->ResolveStartupProfile(InWorld);
	}
	if (PIEId >= 0)
	{
		const UTrainProfileSubsystem* Profile = GetProfile();
		UE_LOG(LogTemp, Display, TEXT("[TrainSession] 进入 PIE：PIEInstance=%d 档案=%s"), PIEId,
			(Profile && Profile->HasProfile()) ? *Profile->GetProfileId() : TEXT("（无）"));
	}

	const ENetMode NetMode = InWorld->GetNetMode();
	if (NetMode == NM_Client)
	{
		State = ETrainSessionState::ConnectedClient;
		bJoinAttemptPending = false;
		bPendingPersonalReturn = false;
	}
	else if (NetMode == NM_ListenServer)
	{
		State = ETrainSessionState::Hosting;
		bPendingPersonalReturn = false;
		bJoinAttemptPending = false;
	}
	else
	{
		State = bStartupPhase ? ETrainSessionState::StartupMenu : ETrainSessionState::PersonalWorld;
	}

	UE_LOG(LogTemp, Display, TEXT("[TrainSession] 世界就绪：NetMode=%d 状态=%d"), (int32)NetMode, (int32)State);

	// 个人世界/启动界面重新就绪时把加入地址刷新为本机默认（PIE 下跟随编辑器实际监听端口）。
	if (State == ETrainSessionState::StartupMenu || State == ETrainSessionState::PersonalWorld)
	{
		AddressInput = GetLocalAddressString();
	}

	// S5 阶段6：-TrainGrantS5Kit 在本机档案加载完成、进入世界后一次性发放（不传不生效、每档仅一次）。
	if (FParse::Param(FCommandLine::Get(), TEXT("TrainGrantS5Kit")))
	{
		UTrainProfileSubsystem* KitProfile = GetProfile();
		UTrainGameData* KitData = GetGameData();
		if (KitProfile && KitProfile->HasProfile() && KitData)
		{
			KitData->EnsureLoaded();
			if (KitData->IsDataValid())
			{
				FString KitMessage;
				const bool bGranted = TrainGrowth::GrantS5Kit(KitProfile, KitMessage);
				UE_LOG(LogTemp, Display, TEXT("[TrainSession] -TrainGrantS5Kit：%s（结果=%s 档案=%s）"),
					*KitMessage, bGranted ? TEXT("成功") : TEXT("失败"), *KitProfile->GetProfileId());
				if (!bGranted)
				{
					ShowBanner(KitMessage, 5.f);
				}
			}
			else
			{
				UE_LOG(LogTemp, Warning, TEXT("[TrainSession] -TrainGrantS5Kit：数据表校验失败，跳过测试包发放"));
			}
		}
	}

	if (State == ETrainSessionState::StartupMenu)
	{
		if (DataLoadError.IsEmpty())
		{
			if (UTrainGameData* Data = GetGameData())
			{
				Data->EnsureLoaded();
				if (!Data->IsDataValid())
				{
					FString Msg;
					AreDataTablesValidForEntry(Data, Msg);
					DataLoadError = Msg;
				}
			}
		}
		if (StatusMessage.IsEmpty())
		{
			if (UTrainProfileSubsystem* Profile = GetProfile())
			{
				if (!Profile->GetStatusMessage().IsEmpty())
				{
					StatusMessage = Profile->GetStatusMessage();
				}
			}
		}
		ShowStartupUI();
		RebuildUIInputMode();
		return;
	}

	HideStartupUI();
	if (bPlatformOpen)
	{
		ClosePlatform();
	}
	if (bPanelOpen)
	{
		ClosePanel();
	}
	if (bCharacterPanelOpen || CharacterWidget.IsValid())
	{
		CloseCharacterPanel();
	}
	// S4：世界重载/切换时关闭确认弹窗（旧世界的副本确认不再有效）。
	if (bConfirmModalOpen || ConfirmModalWidget.IsValid())
	{
		HideConfirmModal();
	}
	// 世界重载时清理上一次世界的组队平台/招募/匹配状态。
	CleanupRecruitFile();
	bQuickMatching = false;
	bHasQuickMatchResult = false;
	bPlatformOpen = false;
	PlatformWidget.Reset();
	PlatformEntries.Reset();
	PlatformStatus.Reset();
	LastPlatformRefreshRealTime = 0.0;

	if (State == ETrainSessionState::Hosting)
	{
		if (!PendingPersonalBanner.IsEmpty())
		{
			ShowBanner(PendingPersonalBanner, 4.f);
			PendingPersonalBanner.Reset();
		}
		else if (bPendingHostingBanner)
		{
			ShowBanner(FString::Printf(TEXT("已开启队伍，其他玩家可通过 %s 加入"), *GetLocalAddressString()), 5.f);
		}
		bPendingHostingBanner = false;
		StatusMessage = FString::Printf(TEXT("Listen Server 已在端口 %d 监听"), GetListenPort());
	}
	else if (State == ETrainSessionState::ConnectedClient)
	{
		if (!PendingPersonalBanner.IsEmpty())
		{
			ShowBanner(PendingPersonalBanner, 4.f);
			PendingPersonalBanner.Reset();
		}
		else
		{
			ShowBanner(TEXT("已加入房主世界"), 3.5f);
		}
		StatusMessage.Reset();
	}
	else
	{
		if (!PendingPersonalBanner.IsEmpty())
		{
			ShowBanner(PendingPersonalBanner, 4.f);
			PendingPersonalBanner.Reset();
		}
		else if (!DataLoadError.IsEmpty())
		{
			ShowBanner(DataLoadError, 5.f);
		}
		StatusMessage.Reset();
	}

	RebuildUIInputMode();
}

UGameViewportClient* UTrainSessionSubsystem::GetSessionViewportClient() const
{
	// 本地玩家自己的 GameViewportClient：PIE 多实例同进程时每个实例各有视口，GEngine->GameViewport 只指向其中一个。
	if (const ATrainPlayerController* PC = GetLocalPC())
	{
		if (ULocalPlayer* LP = PC->GetLocalPlayer())
		{
			if (LP->ViewportClient)
			{
				return LP->ViewportClient;
			}
		}
	}
	if (GEngine)
	{
		if (UWorld* World = GetSessionWorld())
		{
			if (UGameViewportClient* VC = GEngine->GameViewportForWorld(World))
			{
				return VC;
			}
		}
		return GEngine->GameViewport;
	}
	return nullptr;
}

void UTrainSessionSubsystem::AddSessionWidget(const TSharedRef<SWidget>& Widget, int32 ZOrder, TWeakObjectPtr<UGameViewportClient>& OutViewport)
{
	UGameViewportClient* VC = GetSessionViewportClient();
	if (!VC)
	{
		return;
	}
	OutViewport = VC;
	VC->AddViewportWidgetContent(Widget, ZOrder);
}

void UTrainSessionSubsystem::RemoveSessionWidget(const TSharedRef<SWidget>& Widget, TWeakObjectPtr<UGameViewportClient>& InOutViewport)
{
	// 必须从“加入时的同一个视口”移除：面板打开期间世界可能切换/焦点可能变化，当前视口不一定还是当初那个。
	UGameViewportClient* VC = InOutViewport.Get();
	InOutViewport.Reset();
	if (!VC)
	{
		VC = GetSessionViewportClient();
	}
	if (VC)
	{
		VC->RemoveViewportWidgetContent(Widget);
	}
}

void UTrainSessionSubsystem::ShowStartupUI()
{
	if (StartupWidget.IsValid() || !GetSessionViewportClient() || !FSlateApplication::IsInitialized())
	{
		return;
	}
	StartupWidget = SNew(STrainStartupWidget).Session(this);
	AddSessionWidget(StartupWidget.ToSharedRef(), 100, StartupViewportClient);
}

void UTrainSessionSubsystem::HideStartupUI()
{
	if (StartupWidget.IsValid())
	{
		RemoveSessionWidget(StartupWidget.ToSharedRef(), StartupViewportClient);
	}
	StartupViewportClient.Reset();
	StartupWidget.Reset();
}

void UTrainSessionSubsystem::RebuildUIInputMode()
{
	ApplyInputMode(State == ETrainSessionState::StartupMenu || bPanelOpen || bPlatformOpen || bConfirmModalOpen || bCharacterPanelOpen);
}

void UTrainSessionSubsystem::ApplyInputMode(bool bUIMode)
{
	ATrainPlayerController* PC = GetLocalPC();
	if (!PC)
	{
		return;
	}
	if (bUIMode)
	{
		PC->SetIgnoreMoveInput(true);
		PC->SetIgnoreLookInput(true);
		if (APawn* Pawn = PC->GetPawn())
		{
			if (UPawnMovementComponent* Move = Pawn->GetMovementComponent())
			{
				Move->StopMovementImmediately();
			}
		}
		PC->bShowMouseCursor = true;
		FInputModeUIOnly UiMode;
		UiMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		TSharedPtr<SWidget> FocusWidget;
		if (bConfirmModalOpen && ConfirmModalWidget.IsValid())
		{
			FocusWidget = ConfirmModalWidget;
		}
		else if (bCharacterPanelOpen && CharacterWidget.IsValid())
		{
			FocusWidget = CharacterWidget;
		}
		else if (bPlatformOpen && PlatformWidget.IsValid())
		{
			FocusWidget = PlatformWidget;
		}
		else if (bPanelOpen && SessionPanel.IsValid())
		{
			FocusWidget = SessionPanel;
		}
		else if (State == ETrainSessionState::StartupMenu && StartupWidget.IsValid())
		{
			FocusWidget = StartupWidget;
		}
		if (FocusWidget.IsValid())
		{
			UiMode.SetWidgetToFocus(FocusWidget);
		}
		PC->SetInputMode(UiMode);
		if (FocusWidget.IsValid() && FSlateApplication::IsInitialized())
		{
			FSlateApplication::Get().SetAllUserFocus(FocusWidget, EFocusCause::SetDirectly);
		}
	}
	else
	{
		PC->SetIgnoreMoveInput(false);
		PC->SetIgnoreLookInput(false);
		PC->bShowMouseCursor = false;
		FInputModeGameOnly GameMode;
		PC->SetInputMode(GameMode);
	}
}

void UTrainSessionSubsystem::OpenPanel()
{
	if (State == ETrainSessionState::StartupMenu || bPanelOpen)
	{
		return;
	}
	if (bPlatformOpen)
	{
		ClosePlatform();
	}
	if (bCharacterPanelOpen || CharacterWidget.IsValid())
	{
		CloseCharacterPanel();
	}
	if (!GetSessionViewportClient() || !FSlateApplication::IsInitialized())
	{
		return;
	}
	// 防御：若上次关闭后仍残留控件引用，先从视口移除再新建，保证同一时刻只注册一个面板。
	if (SessionPanel.IsValid())
	{
		RemoveSessionWidget(SessionPanel.ToSharedRef(), PanelViewportClient);
		SessionPanel.Reset();
	}
	SessionPanel = SNew(STrainSessionPanel).Session(this);
	AddSessionWidget(SessionPanel.ToSharedRef(), 200, PanelViewportClient);
	bPanelOpen = true;
	EnsurePanelCloseInputProcessor();
	RebuildUIInputMode();
}

void UTrainSessionSubsystem::ClosePanel()
{
	const bool bWasOpen = bPanelOpen || SessionPanel.IsValid();
	if (SessionPanel.IsValid())
	{
		RemoveSessionWidget(SessionPanel.ToSharedRef(), PanelViewportClient);
	}
	PanelViewportClient.Reset();
	SessionPanel.Reset();
	bPanelOpen = false;
	if (bWasOpen)
	{
		RebuildUIInputMode();
	}
}

void UTrainSessionSubsystem::TogglePanel()
{
	if (State == ETrainSessionState::StartupMenu)
	{
		return;
	}
	if (bPanelOpen)
	{
		ClosePanel();
	}
	else
	{
		OpenPanel();
	}
}

void UTrainSessionSubsystem::OpenPlatform()
{
	if (State == ETrainSessionState::StartupMenu || bPlatformOpen)
	{
		return;
	}
	if (!GEngine || !GEngine->GameViewport || !FSlateApplication::IsInitialized())
	{
		return;
	}
	if (bPanelOpen)
	{
		ClosePanel();
	}
	if (bCharacterPanelOpen || CharacterWidget.IsValid())
	{
		CloseCharacterPanel();
	}
	if (!GetSessionViewportClient() || !FSlateApplication::IsInitialized())
	{
		return;
	}
	// 防御：若上次关闭后仍残留控件引用，先从视口移除再新建，保证同一时刻只注册一个平台。
	if (PlatformWidget.IsValid())
	{
		RemoveSessionWidget(PlatformWidget.ToSharedRef(), PlatformViewportClient);
		PlatformWidget.Reset();
	}
	PlatformWidget = SNew(STrainPlatformWidget).Session(this);
	AddSessionWidget(PlatformWidget.ToSharedRef(), 200, PlatformViewportClient);
	bPlatformOpen = true;
	LastPlatformRefreshRealTime = FPlatformTime::Seconds();
	RefreshPlatformEntries();
	UE_LOG(LogTemp, Display, TEXT("[TrainParty] 打开组队平台：条目=%d"), PlatformEntries.Num());
	EnsurePanelCloseInputProcessor();
	RebuildUIInputMode();
}

void UTrainSessionSubsystem::ClosePlatform()
{
	const bool bWasOpen = bPlatformOpen || PlatformWidget.IsValid();
	if (PlatformWidget.IsValid())
	{
		RemoveSessionWidget(PlatformWidget.ToSharedRef(), PlatformViewportClient);
	}
	PlatformViewportClient.Reset();
	PlatformWidget.Reset();
	bPlatformOpen = false;
	if (bWasOpen)
	{
		RebuildUIInputMode();
	}
}

void UTrainSessionSubsystem::OpenCharacterPanel()
{
	if (State == ETrainSessionState::StartupMenu || bCharacterPanelOpen || bConfirmModalOpen)
	{
		return;
	}
	if (bPlatformOpen)
	{
		ClosePlatform();
	}
	if (bPanelOpen)
	{
		ClosePanel();
	}
	if (!GetSessionViewportClient() || !FSlateApplication::IsInitialized())
	{
		return;
	}
	if (CharacterWidget.IsValid())
	{
		RemoveSessionWidget(CharacterWidget.ToSharedRef(), CharacterViewportClient);
		CharacterWidget.Reset();
	}
	TSharedRef<STrainCharacterWidget> Widget = SNew(STrainCharacterWidget).Session(this).InitialTab(CharacterActiveTab);
	CharacterWidget = Widget;
	AddSessionWidget(CharacterWidget.ToSharedRef(), 200, CharacterViewportClient);
	bCharacterPanelOpen = true;
	EnsurePanelCloseInputProcessor();
	RebuildUIInputMode();
	UE_LOG(LogTemp, Display, TEXT("[TrainSession] 打开角色界面：页签=%d"), CharacterActiveTab);
}

void UTrainSessionSubsystem::CloseCharacterPanel()
{
	const bool bWasOpen = bCharacterPanelOpen || CharacterWidget.IsValid();
	if (TSharedPtr<STrainCharacterWidget> Widget = StaticCastSharedPtr<STrainCharacterWidget>(CharacterWidget))
	{
		CharacterActiveTab = FMath::Clamp(Widget->GetActiveTab(), 0, 4);
	}
	if (CharacterWidget.IsValid())
	{
		RemoveSessionWidget(CharacterWidget.ToSharedRef(), CharacterViewportClient);
	}
	CharacterViewportClient.Reset();
	CharacterWidget.Reset();
	bCharacterPanelOpen = false;
	if (bWasOpen)
	{
		RebuildUIInputMode();
	}
}

void UTrainSessionSubsystem::SetCharacterTab(int32 Tab)
{
	CharacterActiveTab = FMath::Clamp(Tab, 0, 4);
	if (TSharedPtr<STrainCharacterWidget> Widget = StaticCastSharedPtr<STrainCharacterWidget>(CharacterWidget))
	{
		Widget->SetActiveTab(CharacterActiveTab);
	}
}

bool UTrainSessionSubsystem::HasCharacterModalOpen() const
{
	if (TSharedPtr<STrainCharacterWidget> Widget = StaticCastSharedPtr<STrainCharacterWidget>(CharacterWidget))
	{
		return Widget->HasModalOpen();
	}
	return false;
}

bool UTrainSessionSubsystem::DismissCharacterModal()
{
	if (TSharedPtr<STrainCharacterWidget> Widget = StaticCastSharedPtr<STrainCharacterWidget>(CharacterWidget))
	{
		if (Widget->HasModalOpen())
		{
			return Widget->DismissTopModal();
		}
	}
	return false;
}

STrainCharacterWidget* UTrainSessionSubsystem::GetCharacterWidget() const
{
	if (TSharedPtr<STrainCharacterWidget> Widget = StaticCastSharedPtr<STrainCharacterWidget>(CharacterWidget))
	{
		return Widget.Get();
	}
	return nullptr;
}

bool UTrainSessionSubsystem::TryCloseOpenPanelsFromInput()
{
	if (bCharacterPanelOpen || CharacterWidget.IsValid())
	{
		// 弹窗为最上层：F4 先关闭弹窗（不执行动作）。
		if (HasCharacterModalOpen())
		{
			DismissCharacterModal();
			return true;
		}
		CloseCharacterPanel();
		return true;
	}
	if (bPlatformOpen || PlatformWidget.IsValid())
	{
		ClosePlatform();
		return true;
	}
	if (bPanelOpen || SessionPanel.IsValid())
	{
		ClosePanel();
		return true;
	}
	return false;
}

bool UTrainSessionSubsystem::ShouldHandlePanelCloseKey() const
{
	if (!FSlateApplication::IsInitialized())
	{
		return true;
	}
	TSharedPtr<SWidget> OwnWidget;
	if (bConfirmModalOpen && ConfirmModalWidget.IsValid())
	{
		OwnWidget = ConfirmModalWidget;
	}
	else if (bCharacterPanelOpen && CharacterWidget.IsValid())
	{
		OwnWidget = CharacterWidget;
	}
	else if (bPlatformOpen && PlatformWidget.IsValid())
	{
		OwnWidget = PlatformWidget;
	}
	else if (bPanelOpen && SessionPanel.IsValid())
	{
		OwnWidget = SessionPanel;
	}
	if (!OwnWidget.IsValid())
	{
		return false;
	}
	const FSlateApplication& App = FSlateApplication::Get();
	TSharedPtr<SWindow> OwnWindow = App.FindWidgetWindow(OwnWidget.ToSharedRef());
	if (!OwnWindow.IsValid())
	{
		// 无头/控件尚未挂到窗口：无法判定窗口归属，沿用原行为（由关闭入口处理）。
		return true;
	}
	TSharedPtr<SWidget> Focused = App.GetUserFocusedWidget(0);
	if (!Focused.IsValid())
	{
		Focused = App.GetKeyboardFocusedWidget();
	}
	if (!Focused.IsValid())
	{
		return true;
	}
	TSharedPtr<SWindow> FocusWindow = App.FindWidgetWindow(Focused.ToSharedRef());
	if (!FocusWindow.IsValid())
	{
		return true;
	}
	// 仅当焦点所在顶层窗口就是本会话面板所在窗口时处理（PIE 多窗口下各会话互不抢 F4）。
	return OwnWindow == FocusWindow;
}

void UTrainSessionSubsystem::EnsurePanelCloseInputProcessor()
{
	if (PanelCloseInputProcessor.IsValid() || !FSlateApplication::IsInitialized())
	{
		return;
	}
	PanelCloseInputProcessor = MakeShared<FTrainPanelCloseInputProcessor>(this);
	FSlateApplication::Get().RegisterInputPreProcessor(PanelCloseInputProcessor);
}

void UTrainSessionSubsystem::ReleasePanelCloseInputProcessor()
{
	if (PanelCloseInputProcessor.IsValid() && FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().UnregisterInputPreProcessor(PanelCloseInputProcessor);
	}
	PanelCloseInputProcessor.Reset();
}

void UTrainSessionSubsystem::ShowBanner(const FString& InText, float Seconds)
{
	BannerText = InText;
	BannerDuration = Seconds > 0.f ? Seconds : 3.5f;
	BannerStartRealTime = FPlatformTime::Seconds();
	UE_LOG(LogTemp, Display, TEXT("[TrainSession] %s"), *InText);
}

FString UTrainSessionSubsystem::GetBannerText() const
{
	if (BannerText.IsEmpty())
	{
		return FString();
	}
	if (FPlatformTime::Seconds() - BannerStartRealTime > (double)BannerDuration)
	{
		return FString();
	}
	return BannerText;
}

void UTrainSessionSubsystem::GetMembers(TArray<FTrainSessionMember>& OutMembers) const
{
	OutMembers.Reset();
	UWorld* World = GetSessionWorld();
	if (!World)
	{
		return;
	}
	const AGameStateBase* GS = World->GetGameState();
	if (!GS)
	{
		return;
	}
	const ATrainPlayerController* LocalPC = GetLocalPC();
	const UTrainGameData* Data = GetGameData();
	const ATrainGameState* TrainGS = Cast<ATrainGameState>(GS);
	for (APlayerState* PSBase : GS->PlayerArray)
	{
		const ATrainPlayerState* PS = Cast<ATrainPlayerState>(PSBase);
		if (!PS)
		{
			continue;
		}
		// 虚影访客/待接受申请人不是队伍成员（申请超时被移除后、Pawn 仍是虚影代理的几帧也不计入）。
		if (TrainGS && TrainGS->FindApplicantBySlot(PS->GetPlayerSlot()))
		{
			continue;
		}
		if (Cast<ATrainShadowProxy>(PS->GetPawn()))
		{
			continue;
		}
		FTrainSessionMember M;
		M.ProfileId = PS->GetProfileId().IsEmpty() ? TEXT("Unknown") : PS->GetProfileId();
		M.PlayerSlot = PS->GetPlayerSlot();
		M.HeroId = PS->GetHeroId();
		M.RoleId = PS->GetRoleId();
		if (Data)
		{
			if (const FTrainHeroRow* Hero = Data->FindHero(FName(*M.HeroId)))
			{
				M.HeroName = Hero->DisplayName.ToString();
			}
			if (const FTrainRoleRow* Role = Data->FindRole(FName(*M.RoleId)))
			{
				M.RoleName = Role->DisplayName.ToString();
			}
		}
		if (M.HeroName.IsEmpty())
		{
			M.HeroName = M.HeroId.IsEmpty() ? TEXT("Hero01") : M.HeroId;
		}
		if (M.RoleName.IsEmpty())
		{
			M.RoleName = M.RoleId.IsEmpty() ? TEXT("强攻") : M.RoleId;
		}
		M.bIsHost = PS->IsHostPlayer();
		M.bIsSelf = LocalPC && LocalPC->PlayerState == PS;
		M.bAlive = PS->IsReplicatedAlive();
		M.Health = PS->GetReplicatedHealth();
		M.MaxHealth = PS->GetReplicatedMaxHealth();
		M.bReady = PS->IsReady();
		M.bDowned = PS->IsDowned();
		M.DownedElapsed = PS->GetDownedElapsed();
		OutMembers.Add(M);
	}
	OutMembers.Sort([](const FTrainSessionMember& A, const FTrainSessionMember& B)
	{
		return A.PlayerSlot < B.PlayerSlot;
	});
}

int32 UTrainSessionSubsystem::GetMemberCount() const
{
	TArray<FTrainSessionMember> Members;
	GetMembers(Members);
	return Members.Num();
}

void UTrainSessionSubsystem::SetEntranceLocation(const FVector& InLocation, UWorld* InWorld)
{
	if (InWorld && InWorld == GetSessionWorld())
	{
		EntranceLocation = InLocation;
		bHasEntranceLocation = true;
	}
}

bool UTrainSessionSubsystem::IsPlayerNearEntrance(const APawn* LocalPawn) const
{
	if (!LocalPawn || !bHasEntranceLocation)
	{
		return false;
	}
	return FVector::Dist2D(LocalPawn->GetActorLocation(), EntranceLocation) <= EntranceInteractRadius;
}

FString UTrainSessionSubsystem::GetInteractionHint(const APawn* LocalPawn) const
{
	if (State == ETrainSessionState::StartupMenu || bPanelOpen || bPlatformOpen || bConfirmModalOpen || bCharacterPanelOpen)
	{
		return FString();
	}
	// S4：副本世界内的交互提示（开箱/退出/放弃）。
	if (IsDungeonWorld())
	{
		UWorld* World = GetSessionWorld();
		const ATrainGameState* GS = World ? World->GetGameState<ATrainGameState>() : nullptr;
		const ATrainBaseHero* Hero = Cast<ATrainBaseHero>(LocalPawn);
		if (!GS || !Hero || Hero->IsDowned())
		{
			return FString();
		}
		const FVector Loc = Hero->GetActorLocation();
		const ATrainPlayerState* PS = Hero->GetPlayerState<ATrainPlayerState>();
		const bool bNearChest = GS->IsChestAvailable() && FVector::Dist2D(Loc, GS->GetDungeonChestLocation()) <= EntranceInteractRadius && !(PS && GS->IsChestOpenedBy(PS->GetProfileId()));
		const bool bNearExit = GS->IsDungeonCleared() && FVector::Dist2D(Loc, GS->GetDungeonExitLocation()) <= EntranceInteractRadius;
		const bool bHost = PS && PS->IsHostPlayer();
		if (bNearChest)
		{
			return TEXT("F 开启通关宝箱（消耗 1 把副本钥匙）");
		}
		if (bNearExit)
		{
			return bHost ? TEXT("F 退出副本（确认后全队返回入口）") : TEXT("F 请求房主退出副本");
		}
		if (!GS->IsDungeonCleared())
		{
			// S4 统一倒地规则：靠近倒地的 AI 队友时提示按住 F 救援（与救玩家一样消耗 1 次共享复活）。
			for (const ATrainAICompanion* C : GS->GetAICompanions())
			{
				if (!IsValid(C) || !C->IsDowned())
				{
					continue;
				}
				if (FVector::Dist2D(Loc, C->GetActorLocation()) > 350.f)
				{
					continue;
				}
				if (C->GetDownedRemaining() > 0.f)
				{
					return FString::Printf(TEXT("AI 队友 %s 倒地保护中，还需 %.1fs"), *C->GetCompanionDisplayName(), C->GetDownedRemaining());
				}
				return FString::Printf(TEXT("按住 F 救援倒地的 AI 队友 %s（消耗 1 次队伍复活）"), *C->GetCompanionDisplayName());
			}
			return bHost ? TEXT("T 队伍面板：退出副本（放弃） · F4 关闭面板") : TEXT("T 队伍面板（F4 关闭）");
		}
		return FString();
	}
	if (IsLocalApplicant())
	{
		return TEXT("等待房主接受入队申请");
	}
	if (const ATrainBaseHero* Hero = Cast<ATrainBaseHero>(LocalPawn))
	{
		if (Hero->IsPlayerRevivingAI())
		{
			return TEXT("正在复活 AI 队友…");
		}
	}
	float AIDist = 0.f;
	if (GetNearestRevivableAI(LocalPawn, AIDist) != nullptr)
	{
		return TEXT("F 复活 AI 队友（读条 2.0s）");
	}
	if (!IsPlayerNearEntrance(LocalPawn))
	{
		return FString();
	}
	switch (State)
	{
	case ETrainSessionState::PersonalWorld:
		if (TrainIsPIEWorld(GetSessionWorld()))
		{
			return TEXT("PIE 模式：请用编辑器 Listen Server 模式启动房主");
		}
		return FString::Printf(TEXT("F 创建队伍并开启 Listen Server（端口 %d） · P 组队平台"), DefaultPort);
	case ETrainSessionState::Hosting:
		return TEXT("F 打开队伍面板 · P 组队平台");
	case ETrainSessionState::ConnectedClient:
		return TEXT("只有房主可以创建队伍（请房主在 Server 窗口按 G 开始副本） · P 组队平台");
	default:
		return FString();
	}
}

void UTrainSessionSubsystem::HandleInteract(APawn* InteractingPawn)
{
	if (State == ETrainSessionState::StartupMenu || bPanelOpen || bPlatformOpen || bCharacterPanelOpen)
	{
		return;
	}
	if (IsLocalApplicant())
	{
		ShowBanner(TEXT("等待房主接受入队申请（可在队伍面板取消申请）"), 3.f);
		return;
	}
	// S3：靠近阵亡 AI 队友按 F 读条复活。
	if (ATrainBaseHero* Hero = Cast<ATrainBaseHero>(InteractingPawn))
	{
		float AIDist = 0.f;
		if (ATrainAICompanion* AI = GetNearestRevivableAI(InteractingPawn, AIDist))
		{
			if (!Hero->IsPlayerRevivingAI())
			{
				Hero->ServerTryReviveAI();
				UE_LOG(LogTemp, Display, TEXT("[TrainCompanion] 玩家发起复活 AI 队友 %s（距离 %.0f）"), *AI->GetCompanionDisplayName(), AIDist);
			}
			return;
		}
	}
	if (!IsPlayerNearEntrance(InteractingPawn))
	{
		return;
	}
	UE_LOG(LogTemp, Display, TEXT("[TrainSession] 交互键 F：状态=%d"), (int32)State);
	switch (State)
	{
	case ETrainSessionState::PersonalWorld:
		CreateTeam();
		break;
	case ETrainSessionState::Hosting:
		OpenPanel();
		break;
	case ETrainSessionState::ConnectedClient:
		ShowBanner(TEXT("只有房主可以创建队伍（请房主在 Server 窗口按 G 开始副本）"), 3.f);
		break;
	default:
		break;
	}
}

// ---- S4：定位/准备/副本/确认弹窗 ----

bool UTrainSessionSubsystem::IsDungeonWorld() const
{
	UWorld* World = GetSessionWorld();
	return World && World->GetMapName().Contains(TEXT("L_CombatDungeon"));
}

bool UTrainSessionSubsystem::IsRaidInProgress() const
{
	UWorld* World = GetSessionWorld();
	return World && World->GetMapName().Contains(TEXT("L_CombatDungeon"));
}

FString UTrainSessionSubsystem::GetLocalRoleId() const
{
	if (const ATrainPlayerController* PC = GetLocalPC())
	{
		if (const ATrainPlayerState* PS = PC->GetPlayerState<ATrainPlayerState>())
		{
			return PS->GetRoleId();
		}
	}
	return FString();
}

bool UTrainSessionSubsystem::IsLocalReady() const
{
	if (const ATrainPlayerController* PC = GetLocalPC())
	{
		if (const ATrainPlayerState* PS = PC->GetPlayerState<ATrainPlayerState>())
		{
			return PS->IsReady();
		}
	}
	return false;
}

void UTrainSessionSubsystem::SetLocalRole(const FString& RoleId)
{
	if (ATrainPlayerController* PC = GetLocalPC())
	{
		PC->ServerSetRole(RoleId);
	}
}

void UTrainSessionSubsystem::ToggleLocalReady()
{
	if (ATrainPlayerController* PC = GetLocalPC())
	{
		const ATrainPlayerState* PS = PC->GetPlayerState<ATrainPlayerState>();
		PC->ServerSetReady(!(PS && PS->IsReady()));
	}
}

void UTrainSessionSubsystem::RequestStartDungeon()
{
	if (ATrainPlayerController* PC = GetLocalPC())
	{
		PC->ServerStartDungeon();
	}
}

// ---- S5：联机养成同步 ----

bool UTrainSessionSubsystem::IsGuestClientInHostWorld() const
{
	return State == ETrainSessionState::ConnectedClient;
}

bool UTrainSessionSubsystem::RequestGrowthOp(const FString& Op, int32 SlotIndex, const FString& Arg, FString& OutMessage)
{
	OutMessage.Reset();
	if (IsDungeonWorld())
	{
		OutMessage = TEXT("只读：副本内不可更换装备、武器、铭文或升级技能/流脉");
		return false;
	}
	ATrainPlayerController* PC = GetLocalPC();
	if (!PC)
	{
		OutMessage = TEXT("本地控制器不可用");
		return false;
	}
	return PC->RequestGrowthOp(Op, SlotIndex, Arg, OutMessage);
}

void UTrainSessionSubsystem::SyncGrowthSnapshot()
{
	if (ATrainPlayerController* PC = GetLocalPC())
	{
		PC->ReportGrowthSnapshot();
	}
}

void UTrainSessionSubsystem::RequestExitOrAbandon()
{
	if (ATrainPlayerController* PC = GetLocalPC())
	{
		PC->ServerRequestExitOrAbandon();
	}
}

void UTrainSessionSubsystem::GetRoleCounts(int32& OutAssault, int32& OutConfront, int32& OutSupport) const
{
	OutAssault = OutConfront = OutSupport = 0;
	UWorld* World = GetSessionWorld();
	if (!World)
	{
		return;
	}
	const ATrainGameState* GS = World->GetGameState<ATrainGameState>();
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		const ATrainPlayerController* PC = Cast<ATrainPlayerController>(It->Get());
		const ATrainPlayerState* PS = PC ? PC->GetPlayerState<ATrainPlayerState>() : nullptr;
		if (!PS || (GS && GS->FindApplicantBySlot(PS->GetPlayerSlot())))
		{
			continue;
		}
		const FString& Role = PS->GetRoleId();
		if (Role == TEXT("Confront"))
		{
			++OutConfront;
		}
		else if (Role == TEXT("Support"))
		{
			++OutSupport;
		}
		else
		{
			++OutAssault;
		}
	}
}

void UTrainSessionSubsystem::ShowConfirmModal(const FString& Title, const FString& Message, const FString& Action)
{
	ConfirmModalTitle = Title;
	ConfirmModalMessage = Message;
	ConfirmModalAction = Action;
	bConfirmModalOpen = true;
	EnsureConfirmModalWidget();
	RebuildUIInputMode();
}

void UTrainSessionSubsystem::HideConfirmModal()
{
	bConfirmModalOpen = false;
	if (ConfirmModalWidget.IsValid())
	{
		RemoveSessionWidget(ConfirmModalWidget.ToSharedRef(), ConfirmModalViewportClient);
	}
	ConfirmModalViewportClient.Reset();
	ConfirmModalWidget.Reset();
	RebuildUIInputMode();
}

void UTrainSessionSubsystem::ConfirmModalAccept()
{
	const FString Action = ConfirmModalAction;
	HideConfirmModal();
	if (ATrainPlayerController* PC = GetLocalPC())
	{
		if (Action == TEXT("Abandon"))
		{
			PC->ServerConfirmAbandonDungeon();
		}
		else if (Action == TEXT("Exit"))
		{
			PC->ServerConfirmExitDungeon();
		}
	}
}

void UTrainSessionSubsystem::ConfirmModalCancel()
{
	HideConfirmModal();
}

// S4：确认弹窗的最小 Slate 实现（标题 + 说明 + 确认/取消）。
class STrainConfirmModalWidget : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(STrainConfirmModalWidget) {}
		SLATE_ARGUMENT(TWeakObjectPtr<UTrainSessionSubsystem>, Session)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs)
	{
		SessionWeak = InArgs._Session;
		ChildSlot
		[
			SNew(SBorder)
			.BorderBackgroundColor(FLinearColor(0.f, 0.f, 0.f, 0.55f))
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Center)
			[
				SNew(SBorder)
				.BorderBackgroundColor(FLinearColor(0.06f, 0.11f, 0.19f, 1.f))
				.Padding(FMargin(28.f, 22.f))
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 10)
					[
						SNew(STextBlock)
						.Text(this, &STrainConfirmModalWidget::GetTitle)
						.ColorAndOpacity(FSlateColor(FLinearColor::White))
						.Font(FCoreStyle::GetDefaultFontStyle("Bold", 20))
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 18)
					[
						SNew(STextBlock)
						.Text(this, &STrainConfirmModalWidget::GetMessage)
						.ColorAndOpacity(FSlateColor(FLinearColor(0.82f, 0.86f, 0.92f, 1.f)))
						.Font(FCoreStyle::GetDefaultFontStyle("Regular", 13))
						.AutoWrapText(true)
					]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 10, 0)
						[
							SNew(SButton)
							.Text(FText::FromString(TEXT("确认")))
							.ForegroundColor(FSlateColor(FLinearColor::White))
							.OnClicked(this, &STrainConfirmModalWidget::OnConfirm)
						]
						+ SHorizontalBox::Slot().AutoWidth()
						[
							SNew(SButton)
							.Text(FText::FromString(TEXT("取消")))
							.ForegroundColor(FSlateColor(FLinearColor::White))
							.OnClicked(this, &STrainConfirmModalWidget::OnCancel)
						]
					]
				]
			]
		];
	}

private:
	TWeakObjectPtr<UTrainSessionSubsystem> SessionWeak;

	FText GetTitle() const
	{
		const UTrainSessionSubsystem* S = SessionWeak.Get();
		return FText::FromString(S ? S->GetConfirmModalTitle() : FString());
	}

	FText GetMessage() const
	{
		const UTrainSessionSubsystem* S = SessionWeak.Get();
		return FText::FromString(S ? S->GetConfirmModalMessage() : FString());
	}

	FReply OnConfirm()
	{
		if (UTrainSessionSubsystem* S = SessionWeak.Get())
		{
			S->ConfirmModalAccept();
		}
		return FReply::Handled();
	}

	FReply OnCancel()
	{
		if (UTrainSessionSubsystem* S = SessionWeak.Get())
		{
			S->ConfirmModalCancel();
		}
		return FReply::Handled();
	}
};

void UTrainSessionSubsystem::EnsureConfirmModalWidget()
{
	if (ConfirmModalWidget.IsValid() || !GetSessionViewportClient())
	{
		return;
	}
	ConfirmModalWidget = SNew(STrainConfirmModalWidget).Session(this);
	AddSessionWidget(ConfirmModalWidget.ToSharedRef(), 300, ConfirmModalViewportClient);
}

bool UTrainSessionSubsystem::IsValidJoinAddress(const FString& InAddress, FString& OutNormalized)
{
	const FString Trimmed = InAddress.TrimStartAndEnd();
	FString Host;
	FString PortPart;
	if (Trimmed.IsEmpty() || !Trimmed.Split(TEXT(":"), &Host, &PortPart))
	{
		return false;
	}
	Host.TrimStartAndEndInline();
	PortPart.TrimStartAndEndInline();
	// 只接受 IPv4 或 localhost，避免 DNS 名称与多冒号输入。
	if (Host.Equals(TEXT("localhost"), ESearchCase::IgnoreCase))
	{
		Host = TEXT("localhost");
	}
	else
	{
		TArray<FString> Octets;
		Host.ParseIntoArray(Octets, TEXT("."), false);
		if (Octets.Num() != 4)
		{
			return false;
		}
		for (const FString& Oct : Octets)
		{
			if (Oct.IsEmpty() || Oct.Len() > 3)
			{
				return false;
			}
			for (const TCHAR C : Oct)
			{
				if (!FChar::IsDigit(C))
				{
					return false;
				}
			}
			const int32 V = FCString::Atoi(*Oct);
			if (V < 0 || V > 255)
			{
				return false;
			}
		}
	}
	if (PortPart.IsEmpty() || PortPart.Len() > 5)
	{
		return false;
	}
	for (const TCHAR C : PortPart)
	{
		if (!FChar::IsDigit(C))
		{
			return false;
		}
	}
	const int32 Port = FCString::Atoi(*PortPart);
	if (Port < 1 || Port > 65535)
	{
		return false;
	}
	OutNormalized = FString::Printf(TEXT("%s:%d"), *Host, Port);
	return true;
}

bool UTrainSessionSubsystem::SaveProfileWithMessage()
{
	UTrainProfileSubsystem* Profile = GetProfile();
	if (!Profile || !Profile->HasProfile() || !UTrainProfileSubsystem::IsValidProfileId(Profile->GetProfileId()))
	{
		StatusMessage = TEXT("请选择或新建档案");
		ShowBanner(StatusMessage, 3.5f);
		return false;
	}
	// 房主世界：先把 GameState 共享进度同步进房主档案内存，再统一保存（离开/退出/结束队伍/改设置不丢累计伤害）。
	if (UWorld* World = GetSessionWorld())
	{
		if (World->GetNetMode() != NM_Client)
		{
			if (ATrainGameState* GS = World->GetGameState<ATrainGameState>())
			{
				if (GS->HasAuthority() && World->GetNetMode() == NM_ListenServer)
				{
					GS->SyncSharedWorldProgressToProfile();
				}
			}
		}
	}
	FString Err;
	if (!Profile->Save(Err))
	{
		StatusMessage = FString::Printf(TEXT("存档失败：%s"), *Err);
		ShowBanner(StatusMessage, 5.f);
		UE_LOG(LogTemp, Warning, TEXT("[TrainSession] 存档失败：%s"), *Err);
		return false;
	}
	StatusMessage = Profile->GetPersistenceMessage();
	return true;
}

bool UTrainSessionSubsystem::EnterPersonalWorld()
{
	if (State != ETrainSessionState::StartupMenu)
	{
		return true;
	}
	UTrainGameData* Data = GetGameData();
	FString DataErr;
	if (!AreDataTablesValidForEntry(Data, DataErr))
	{
		StatusMessage = DataErr;
		DataLoadError = DataErr;
		ShowBanner(DataErr, 5.f);
		UE_LOG(LogTemp, Warning, TEXT("[TrainSession] 拒绝进入个人世界：%s"), *DataErr);
		return false;
	}
	UTrainProfileSubsystem* Profile = GetProfile();
	if (!Profile || !Profile->HasProfile())
	{
		StatusMessage = TEXT("请选择或新建档案");
		return false;
	}
	if (!SaveProfileWithMessage())
	{
		return false;
	}

	StatusMessage = FString::Printf(TEXT("正在进入个人世界：档案 %s"), *Profile->GetProfileId());
	bStartupPhase = false;
	PendingPersonalBanner.Reset();
	HideStartupUI();
	if (bPlatformOpen)
	{
		ClosePlatform();
	}
	if (bCharacterPanelOpen || CharacterWidget.IsValid())
	{
		CloseCharacterPanel();
	}
	CleanupRecruitFile();

	UWorld* World = GetSessionWorld();
	UE_LOG(LogTemp, Display, TEXT("[TrainSession] 进入个人世界（档案 %s）"), *Profile->GetProfileId());
	if (World)
	{
		UGameplayStatics::OpenLevel(World, FName(PersonalWorldURL), true);
	}
	return true;
}

bool UTrainSessionSubsystem::CreateTeam()
{
	if (State == ETrainSessionState::Hosting)
	{
		OpenPanel();
		return true;
	}
	if (State == ETrainSessionState::ConnectedClient)
	{
		ShowBanner(TEXT("只有房主可以创建队伍（请房主在 Server 窗口按 G 开始副本）"), 3.f);
		return false;
	}
	if (State != ETrainSessionState::PersonalWorld)
	{
		return false;
	}
	if (TrainIsPIEWorld(GetSessionWorld()))
	{
		// PIE 下对 PIE 世界调用 OpenLevel(...?listen) 会触发引擎断言崩溃（Exception 0x80000003）；
		// PIE 房主请在编辑器“开始游戏”中选择 Listen Server（端口 17777）。
		const FString Msg = TEXT("PIE 模式不能在游戏内创建 Listen Server；请用编辑器的“开始游戏”选择 Listen Server 作为房主，或用独立进程运行游戏");
		StatusMessage = Msg;
		ShowBanner(Msg, 6.f);
		UE_LOG(LogTemp, Display, TEXT("[TrainSession] 拒绝在 PIE 中创建队伍：%s"), *Msg);
		return false;
	}
	UTrainGameData* Data = GetGameData();
	FString DataErr;
	if (!AreDataTablesValidForEntry(Data, DataErr))
	{
		StatusMessage = DataErr;
		ShowBanner(DataErr, 5.f);
		return false;
	}
	if (TrainIsListenPortBusy(DefaultPort))
	{
		const FString Msg = FString::Printf(TEXT("开启队伍失败：端口 %d 已被占用，请关闭占用该端口的程序后重试"), DefaultPort);
		StatusMessage = Msg;
		PendingPersonalBanner = Msg;
		ShowBanner(Msg, 5.f);
		UE_LOG(LogTemp, Display, TEXT("[TrainSession] %s"), *Msg);
		return false;
	}
	if (!SaveProfileWithMessage())
	{
		return false;
	}

	UWorld* World = GetSessionWorld();
	if (!World)
	{
		StatusMessage = TEXT("队伍开启失败：当前世界无效");
		return false;
	}
	bPendingHostingBanner = true;
	PendingPersonalBanner.Reset();
	if (bPlatformOpen)
	{
		ClosePlatform();
	}
	if (bPanelOpen)
	{
		ClosePanel();
	}
	if (bCharacterPanelOpen || CharacterWidget.IsValid())
	{
		CloseCharacterPanel();
	}
	CleanupRecruitFile();
	StatusMessage = FString::Printf(TEXT("正在开启队伍：Listen Server 端口 %d…"), DefaultPort);
	UE_LOG(LogTemp, Display, TEXT("[TrainSession] 创建队伍：OpenLevel %s?listen"), PersonalWorldURL);
	UGameplayStatics::OpenLevel(World, FName(PersonalWorldURL), true, TEXT("listen"));
	return true;
}

bool UTrainSessionSubsystem::JoinByAddress(const FString& InAddress)
{
	if (State == ETrainSessionState::Hosting)
	{
		StatusMessage = TEXT("当前已作为房主开启队伍");
		return false;
	}
	if (State == ETrainSessionState::ConnectedClient)
	{
		StatusMessage = TEXT("已在队伍中，请先离开队伍");
		return false;
	}
	FString Normalized;
	if (!IsValidJoinAddress(InAddress, Normalized))
	{
		StatusMessage = TEXT("地址格式不正确：请输入 IP:端口");
		ShowBanner(StatusMessage, 3.f);
		return false;
	}
	if (!SaveProfileWithMessage())
	{
		return false;
	}
	ATrainPlayerController* PC = GetLocalPC();
	if (!PC)
	{
		StatusMessage = TEXT("连接失败：本地玩家控制器不可用");
		ShowBanner(StatusMessage, 4.f);
		return false;
	}

	JoinAddress = Normalized;
	AddressInput = Normalized;
	PendingJoinTarget = Normalized;
	bJoinAttemptPending = true;
	JoinAttemptStart = FPlatformTime::Seconds();
	StatusMessage = FString::Printf(TEXT("正在连接 %s…"), *Normalized);
	UE_LOG(LogTemp, Display, TEXT("[TrainSession] 正在连接 %s"), *Normalized);
	PC->ClientTravel(Normalized, TRAVEL_Absolute);
	return true;
}

bool UTrainSessionSubsystem::LeaveTeam()
{
	if (State == ETrainSessionState::Hosting)
	{
		return EndTeam();
	}
	if (State != ETrainSessionState::ConnectedClient)
	{
		return false;
	}
	if (!SaveProfileWithMessage())
	{
		return false;
	}
	if (bPlatformOpen)
	{
		ClosePlatform();
	}
	if (bPanelOpen)
	{
		ClosePanel();
	}
	if (bCharacterPanelOpen || CharacterWidget.IsValid())
	{
		CloseCharacterPanel();
	}
	PendingPersonalBanner = TEXT("已离开队伍，返回个人世界");
	ShowBanner(PendingPersonalBanner, 4.f);
	bPendingPersonalReturn = false;
	UE_LOG(LogTemp, Display, TEXT("[TrainSession] 成员离开队伍，返回个人世界"));
	TravelToPersonalWorld();
	return true;
}

bool UTrainSessionSubsystem::EndTeam()
{
	if (State != ETrainSessionState::Hosting)
	{
		return false;
	}
	if (TrainIsPIEWorld(GetSessionWorld()))
	{
		const FString Msg = TEXT("PIE 模式请点击编辑器的“停止”结束整个 PIE 会话；独立进程运行时可结束队伍并关闭 Listen Server");
		StatusMessage = Msg;
		ShowBanner(Msg, 6.f);
		UE_LOG(LogTemp, Display, TEXT("[TrainSession] 拒绝在 PIE 中通过 OpenLevel 结束队伍：%s"), *Msg);
		return false;
	}
	if (!SaveProfileWithMessage())
	{
		return false;
	}
	UWorld* World = GetSessionWorld();
	ATrainPlayerController* LocalPC = GetLocalPC();
	if (World)
	{
		for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
		{
			APlayerController* OPC = It->Get();
			if (!OPC || OPC == LocalPC || OPC->IsLocalController())
			{
				continue;
			}
			if (ATrainPlayerController* TPC = Cast<ATrainPlayerController>(OPC))
			{
				TPC->ClientReturnToPersonalWithMessage(TEXT("房主已离开，正在返回个人世界…"));
				const APawn* Pawn = TPC->GetPawn();
				UE_LOG(LogTemp, Display, TEXT("[TrainSession] 通知客户端返回个人世界：%s"), *GetNameSafe(Pawn));
			}
		}
	}

	CleanupRecruitFile();
	if (bPlatformOpen)
	{
		ClosePlatform();
	}
	if (bPanelOpen)
	{
		ClosePanel();
	}
	if (bCharacterPanelOpen || CharacterWidget.IsValid())
	{
		CloseCharacterPanel();
	}
	PendingPersonalBanner = TEXT("已结束队伍，返回个人世界");
	ShowBanner(PendingPersonalBanner, 4.f);
	StatusMessage = TEXT("已结束队伍，Listen Server 正在关闭");
	UE_LOG(LogTemp, Display, TEXT("[TrainSession] 房主结束队伍并关闭 Listen Server"));
	SchedulePersonalReturn(PendingPersonalBanner, 0.5f);
	return true;
}

bool UTrainSessionSubsystem::KickMember(const ATrainPlayerState* TargetPlayerState)
{
	if (State != ETrainSessionState::Hosting || !TargetPlayerState)
	{
		return false;
	}
	ATrainPlayerController* LocalPC = GetLocalPC();
	ATrainPlayerController* TargetPC = Cast<ATrainPlayerController>(TargetPlayerState->GetPlayerController());
	if (!TargetPC || TargetPC == LocalPC || TargetPC->IsLocalController())
	{
		return false;
	}
	UE_LOG(LogTemp, Display, TEXT("[TrainSession] 房主移出成员：%s"), *TargetPlayerState->GetProfileId());
	TargetPC->ClientReturnToPersonalWithMessage(TEXT("你已被房主移出队伍，正在返回个人世界…"));
	return true;
}

void UTrainSessionSubsystem::RequestExitGame()
{
	UWorld* World = GetSessionWorld();
	if (TrainIsPIEWorld(World))
	{
		// PIE 下不能 RequestExit（会关闭整个编辑器进程）；用控制台 quit 停止本次 PIE 运行。
		UE_LOG(LogTemp, Display, TEXT("[TrainSession] PIE 退出游戏：停止当前 PIE 会话（不退出编辑器）"));
		ATrainPlayerController* PC = GetLocalPC();
		if (PC)
		{
			PC->ConsoleCommand(TEXT("quit"), true);
		}
		else if (GEngine && World)
		{
			GEngine->Exec(World, TEXT("quit"));
		}
		return;
	}
	UTrainProfileSubsystem* Profile = GetProfile();
	if (Profile && Profile->HasProfile())
	{
		if (!SaveProfileWithMessage())
		{
			return;
		}
	}
	UE_LOG(LogTemp, Display, TEXT("[TrainSession] 退出游戏，档案已保存"));
	FPlatformMisc::RequestExit(false);
}

void UTrainSessionSubsystem::ReturnToPersonalFromServer(const FString& Message)
{
	UTrainProfileSubsystem* Profile = GetProfile();
	if (Profile && Profile->HasProfile())
	{
		FString Err;
		Profile->Save(Err);
	}
	if (bPlatformOpen)
	{
		ClosePlatform();
	}
	if (bPanelOpen)
	{
		ClosePanel();
	}
	if (bCharacterPanelOpen || CharacterWidget.IsValid())
	{
		CloseCharacterPanel();
	}
	PendingPersonalBanner = Message.IsEmpty() ? FString(TEXT("正在返回个人世界…")) : Message;
	StatusMessage = PendingPersonalBanner;
	ShowBanner(PendingPersonalBanner, 5.f);
	bPendingPersonalReturn = false;
	UE_LOG(LogTemp, Display, TEXT("[TrainSession] 收到房主通知，返回个人世界：%s"), *PendingPersonalBanner);
	TravelToPersonalWorld();
}

void UTrainSessionSubsystem::TravelToPersonalWorld()
{
	bStartupPhase = false;
	UWorld* World = GetSessionWorld();
	if (!World)
	{
		return;
	}
	const ENetMode Mode = World->GetNetMode();
	ATrainPlayerController* PC = GetLocalPC();
	UE_LOG(LogTemp, Display, TEXT("[TrainSession] 返回个人世界（NetMode=%d）"), (int32)Mode);
	if (Mode == NM_Client && PC)
	{
		PC->ClientTravel(PersonalWorldURL, TRAVEL_Absolute);
		return;
	}
	if (TrainIsPIEWorld(World))
	{
		// PIE 下非客户端（房主/单人 PIE 世界）不能通过 OpenLevel 重启个人世界，否则触发引擎断言。
		const FString Msg = TEXT("PIE 模式请使用编辑器“停止”按钮结束当前会话");
		StatusMessage = Msg;
		ShowBanner(Msg, 6.f);
		UE_LOG(LogTemp, Display, TEXT("[TrainSession] PIE 中跳过 OpenLevel 返回个人世界：%s"), PersonalWorldURL);
		return;
	}
	UGameplayStatics::OpenLevel(World, FName(PersonalWorldURL), true);
}

void UTrainSessionSubsystem::SchedulePersonalReturn(const FString& Banner, float DelaySeconds)
{
	bPendingPersonalReturn = true;
	ReturnToPersonalAt = FPlatformTime::Seconds() + (double)FMath::Max(DelaySeconds, 0.1f);
	if (!Banner.IsEmpty())
	{
		PendingPersonalBanner = Banner;
	}
}

void UTrainSessionSubsystem::Tick(float DeltaTime)
{
	// S3 组队平台快速匹配（模拟 2 秒）。
	if (bQuickMatching)
	{
		if (FPlatformTime::Seconds() >= QuickMatchEndRealTime)
		{
			bQuickMatching = false;
			bHasQuickMatchResult = true;
			QuickMatchResult = FTrainPlatformTeamInfo();
			QuickMatchResult.EntryId = TEXT("quick_match_result");
			QuickMatchResult.Title = TEXT("快速匹配 · 模拟队伍");
			QuickMatchResult.HostName = TEXT("AI 队伍");
			QuickMatchResult.HostProfileId = TEXT("AI_QuickMatch");
			QuickMatchResult.TargetName = QuickMatchTargetName;
			QuickMatchResult.RoleId = QuickMatchRoleId;
			QuickMatchResult.RoleName = (QuickMatchRoleId == TEXT("Confront")) ? TEXT("对抗") : (QuickMatchRoleId == TEXT("Support") ? TEXT("辅助") : TEXT("强攻"));
			QuickMatchResult.MemberCount = 4;
			QuickMatchResult.MaxMembers = 4;
			QuickMatchResult.Address = TEXT("127.0.0.1:7777");
			QuickMatchResult.bSimulated = true;
			QuickMatchResult.ButtonLabel = TEXT("加入");
			PlatformStatus = TEXT("快速匹配完成：已生成模拟队伍（AI 补满）");
			UE_LOG(LogTemp, Display, TEXT("[TrainParty] 快速匹配完成：目标=%s 定位=%s"), *QuickMatchTargetName, *QuickMatchRoleId);
			RefreshPlatformEntries();
		}
	}
	if (bPlatformOpen && FPlatformTime::Seconds() - LastPlatformRefreshRealTime > 1.0)
	{
		LastPlatformRefreshRealTime = FPlatformTime::Seconds();
		RefreshPlatformEntries();
	}
	if (bJoinAttemptPending && FPlatformTime::Seconds() - JoinAttemptStart > 15.0)
	{
		bJoinAttemptPending = false;
		const FString Msg = FString::Printf(TEXT("连接失败：无法连接 %s，请确认房主已创建队伍"), *PendingJoinTarget);
		StatusMessage = Msg;
		PendingPersonalBanner = Msg;
		ShowBanner(Msg, 5.f);
		UE_LOG(LogTemp, Display, TEXT("[TrainSession] 连接超时：%s"), *PendingJoinTarget);
	}

	if (bPendingPersonalReturn && FPlatformTime::Seconds() >= ReturnToPersonalAt)
	{
		bPendingPersonalReturn = false;
		if (State == ETrainSessionState::ConnectedClient || State == ETrainSessionState::Hosting)
		{
			TravelToPersonalWorld();
		}
	}

	// 房主进程被强杀时客户端 TCP 连接不一定立刻产生网络失败事件；用“无数据超时”兜底：
	// 已入队客户端 0.8 秒收不到房主任何数据，视为房主已离开并回到个人世界。
	if (!bJoinAttemptPending && !bPendingPersonalReturn && State == ETrainSessionState::ConnectedClient)
	{
		UWorld* World = GetSessionWorld();
		ATrainPlayerController* PC = GetLocalPC();
		UNetConnection* Conn = (World && PC) ? PC->GetNetConnection() : nullptr;
		if (World && World->GetNetMode() == NM_Client && Conn && Conn->GetConnectionState() == USOCK_Open)
		{
			// S4：跨图（ServerTravel）后世界对象更换，加载期间连接可能短暂无数据；
			// 旧连接关闭（State=Closed，客户端正在被引擎拉去重连）时不做“房主离开”判定。
			if (LastIdleCheckWorld.Get() != World)
			{
				LastIdleCheckWorld = World;
				IdleGraceUntilRealTime = FPlatformTime::Seconds() + 6.0;
			}
			if (FPlatformTime::Seconds() >= IdleGraceUntilRealTime)
			{
				const double Idle = FPlatformTime::Seconds() - Conn->LastReceiveRealtime;
				if (Idle > 0.8)
				{
					const FString Msg = TEXT("房主已离开，正在返回个人世界…");
					PendingPersonalBanner = Msg;
					StatusMessage = Msg;
					ShowBanner(Msg, 6.f);
					SchedulePersonalReturn(Msg, 0.05f);
					UE_LOG(LogTemp, Display, TEXT("[TrainSession] 检测到与房主连接中断（%.2f 秒无数据），返回个人世界"), Idle);
				}
			}
		}
	}
}

FString UTrainSessionSubsystem::BuildJoinFailureMessage(const FString& ErrorString) const
{
	if (ErrorString.Contains(TEXT("副本已开始")))
	{
		return TEXT("副本已开始，无法加入");
	}
	if (ErrorString.Contains(TEXT("队伍已满")) || ErrorString.Contains(TEXT("full"), ESearchCase::IgnoreCase))
	{
		return FString::Printf(TEXT("队伍已满（%d/%d）"), MaxPlayers, MaxPlayers);
	}
	if (ErrorString.Contains(TEXT("Version"), ESearchCase::IgnoreCase) || ErrorString.Contains(TEXT("mismatch"), ESearchCase::IgnoreCase))
	{
		return TEXT("连接失败：客户端与房主版本不一致");
	}
	return FString::Printf(TEXT("连接失败：无法连接 %s，请确认房主已创建队伍"), *PendingJoinTarget);
}

bool UTrainSessionSubsystem::HandleEngineNetworkFailure(ENetworkFailure::Type FailureType, const FString& ErrorString, FString& OutMessage)
{
	if (bPendingHostingBanner && State == ETrainSessionState::PersonalWorld)
	{
		bPendingHostingBanner = false;
		const FString Msg = FString::Printf(TEXT("开启队伍失败：端口 %d 已被占用或无法监听"), DefaultPort);
		StatusMessage = Msg;
		PendingPersonalBanner = Msg;
		ShowBanner(Msg, 5.f);
		OutMessage = Msg;
		UE_LOG(LogTemp, Display, TEXT("[TrainSession] 开启队伍失败：引擎信息=\"%s\"，界面提示=\"%s\""), *ErrorString, *Msg);
		return true;
	}
	if (bJoinAttemptPending)
	{
		bJoinAttemptPending = false;
		const FString Msg = BuildJoinFailureMessage(ErrorString);
		StatusMessage = Msg;
		PendingPersonalBanner = Msg;
		ShowBanner(Msg, 5.f);
		OutMessage = Msg;
		UE_LOG(LogTemp, Display, TEXT("[TrainSession] 连接失败：引擎信息=\"%s\"，界面提示=\"%s\""), *ErrorString, *Msg);
		return true;
	}
	if (State == ETrainSessionState::ConnectedClient)
	{
		const FString Msg = TEXT("房主已离开，正在返回个人世界…");
		PendingPersonalBanner = Msg;
		ShowBanner(Msg, 6.f);
		StatusMessage = Msg;
		OutMessage = Msg;
		SchedulePersonalReturn(Msg, 1.0f);
		UE_LOG(LogTemp, Display, TEXT("[TrainSession] 与房主连接断开（%s），1 秒后返回个人世界"), *ErrorString);
		return true;
	}
	return false;
}

bool UTrainSessionSubsystem::HandleEngineTravelFailure(ETravelFailure::Type FailureType, const FString& ErrorString, FString& OutMessage)
{
	if (bPendingHostingBanner && State == ETrainSessionState::PersonalWorld)
	{
		bPendingHostingBanner = false;
		const FString Msg = FString::Printf(TEXT("开启队伍失败：端口 %d 已被占用或无法监听"), DefaultPort);
		StatusMessage = Msg;
		PendingPersonalBanner = Msg;
		ShowBanner(Msg, 5.f);
		OutMessage = Msg;
		UE_LOG(LogTemp, Display, TEXT("[TrainSession] 开启队伍失败：引擎信息=\"%s\"，界面提示=\"%s\""), *ErrorString, *Msg);
		return true;
	}
	if (bJoinAttemptPending)
	{
		bJoinAttemptPending = false;
		const FString Msg = BuildJoinFailureMessage(ErrorString);
		StatusMessage = Msg;
		PendingPersonalBanner = Msg;
		ShowBanner(Msg, 5.f);
		OutMessage = Msg;
		UE_LOG(LogTemp, Display, TEXT("[TrainSession] 旅行失败：引擎信息=\"%s\"，界面提示=\"%s\""), *ErrorString, *Msg);
		return true;
	}
	if (State == ETrainSessionState::ConnectedClient)
	{
		const FString Msg = TEXT("房主已离开，正在返回个人世界…");
		PendingPersonalBanner = Msg;
		ShowBanner(Msg, 6.f);
		StatusMessage = Msg;
		OutMessage = Msg;
		SchedulePersonalReturn(Msg, 1.0f);
		UE_LOG(LogTemp, Display, TEXT("[TrainSession] 旅行失败（%s），1 秒后返回个人世界"), *ErrorString);
		return true;
	}
	return false;
}

// ============================================================================
// S3 组队平台（本地模拟招募 + 本机真实队伍注册）
// ============================================================================

FString UTrainSessionSubsystem::GetLocalTeamsDirectory()
{
	return FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("SaveGames/Party/local_teams"));
}

FString UTrainSessionSubsystem::BuildLocalTeamFilePath(const FString& HostProfileId) const
{
	const FString Safe = HostProfileId.IsEmpty() ? FString(TEXT("unknown")) : HostProfileId;
	return GetLocalTeamsDirectory() / (Safe + TEXT(".json"));
}

bool UTrainSessionSubsystem::WriteLocalTeamFile(const FString& HostProfileId, const FString& Title, const FString& TargetName, const FString& RoleId) const
{
	const FString Dir = GetLocalTeamsDirectory();
	IFileManager::Get().MakeDirectory(*Dir, true);
	const FString Path = BuildLocalTeamFilePath(HostProfileId);
	TSharedRef<FJsonObject> Obj = MakeShared<FJsonObject>();
	Obj->SetStringField(TEXT("teamId"), HostProfileId);
	Obj->SetStringField(TEXT("title"), Title);
	Obj->SetStringField(TEXT("hostProfileId"), HostProfileId);
	Obj->SetStringField(TEXT("hostName"), TEXT("Host"));
	Obj->SetStringField(TEXT("address"), GetLocalAddressString());
	Obj->SetStringField(TEXT("targetName"), TargetName);
	Obj->SetStringField(TEXT("roleId"), RoleId.IsEmpty() ? FString(TEXT("Assault")) : RoleId);
	Obj->SetStringField(TEXT("roleName"), RoleId == TEXT("Confront") ? TEXT("对抗") : (RoleId == TEXT("Support") ? TEXT("辅助") : TEXT("强攻")));
	Obj->SetNumberField(TEXT("memberCount"), FMath::Max(1, GetMemberCount()));
	Obj->SetNumberField(TEXT("maxMembers"), MaxPlayers);
	FString Out;
	TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Out);
	if (!FJsonSerializer::Serialize(Obj, Writer))
	{
		return false;
	}
	const bool bSaved = FFileHelper::SaveStringToFile(Out, *Path, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
	UE_LOG(LogTemp, Display, TEXT("[TrainParty] 本机队伍注册：%s title=%s 保存=%s"), *Path, *Title, bSaved ? TEXT("成功") : TEXT("失败"));
	return bSaved;
}

bool UTrainSessionSubsystem::ReadLocalTeams(TArray<FTrainPlatformTeamInfo>& OutEntries) const
{
	OutEntries.Reset();
	const FString Dir = GetLocalTeamsDirectory();
	TArray<FString> Files;
	IFileManager::Get().FindFiles(Files, *(Dir / TEXT("*.json")), true, false);
	const FString LocalProfileId = GetProfile() ? GetProfile()->GetProfileId() : FString();
	for (const FString& File : Files)
	{
		const FString Path = Dir / File;
		FString Raw;
		if (!FFileHelper::LoadFileToString(Raw, *Path))
		{
			continue;
		}
		TSharedPtr<FJsonObject> Obj;
		TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Raw);
		if (!FJsonSerializer::Deserialize(Reader, Obj) || !Obj.IsValid())
		{
			continue;
		}
		FTrainPlatformTeamInfo Info;
		Info.HostProfileId = Obj->GetStringField(TEXT("hostProfileId"));
		Info.EntryId = FString::Printf(TEXT("local_%s"), *Info.HostProfileId);
		Info.Title = Obj->GetStringField(TEXT("title"));
		Info.HostName = Obj->GetStringField(TEXT("hostName"));
		Info.Address = Obj->GetStringField(TEXT("address"));
		Info.TargetName = Obj->GetStringField(TEXT("targetName"));
		Info.RoleId = Obj->GetStringField(TEXT("roleId"));
		Info.RoleName = Obj->GetStringField(TEXT("roleName"));
		Info.MemberCount = Obj->GetIntegerField(TEXT("memberCount"));
		Info.MaxMembers = Obj->GetIntegerField(TEXT("maxMembers"));
		Info.bSimulated = false;
		Info.bOwnTeam = !LocalProfileId.IsEmpty() && Info.HostProfileId == LocalProfileId;
		if (Info.bOwnTeam && State == ETrainSessionState::Hosting)
		{
			Info.MemberCount = FMath::Max(1, GetMemberCount());
		}
		Info.ButtonLabel = Info.bOwnTeam ? FString(TEXT("管理招募")) : FString(TEXT("申请加入"));
		OutEntries.Add(Info);
	}
	return OutEntries.Num() > 0;
}

void UTrainSessionSubsystem::RefreshPlatformEntries()
{
	PlatformEntries.Reset();

	// 三条本地模拟招募（不访问网络）。
	{
		FTrainPlatformTeamInfo A;
		A.EntryId = TEXT("sim_hosta");
		A.Title = TEXT("木桩试炼 · HostA 的队伍");
		A.HostName = TEXT("HostA");
		A.TargetName = TEXT("训练假人");
		A.RoleId = TEXT("Assault");
		A.RoleName = TEXT("强攻 / 需求：辅助");
		A.MemberCount = 2;
		A.MaxMembers = MaxPlayers;
		A.Address = TEXT("127.0.0.1:7777");
		A.bSimulated = true;
		A.ButtonLabel = TEXT("申请加入");
		PlatformEntries.Add(A);
	}
	{
		FTrainPlatformTeamInfo B;
		B.EntryId = TEXT("sim_alice");
		B.Title = TEXT("三人速刷 · Alice 的队伍");
		B.HostName = TEXT("Alice");
		B.TargetName = TEXT("三波副本（占位）");
		B.RoleId = TEXT("Confront");
		B.RoleName = TEXT("AI 补位：开启 · 需求：辅助");
		B.MemberCount = 3;
		B.MaxMembers = MaxPlayers;
		B.Address = TEXT("127.0.0.1:7777");
		B.bSimulated = true;
		B.ButtonLabel = TEXT("加入");
		PlatformEntries.Add(B);
	}
	{
		FTrainPlatformTeamInfo C;
		C.EntryId = TEXT("sim_tutorial");
		C.Title = TEXT("新人教学 · 模拟队伍");
		C.HostName = TEXT("AI 队伍");
		C.TargetName = TEXT("训练假人");
		C.RoleId = TEXT("Support");
		C.RoleName = TEXT("可带萌新");
		C.MemberCount = 2;
		C.MaxMembers = MaxPlayers;
		C.Address = TEXT("127.0.0.1:7777");
		C.bSimulated = true;
		C.ButtonLabel = TEXT("加入");
		PlatformEntries.Add(C);
	}

	// 本机真实队伍（Room 目录注册文件）。
	TArray<FTrainPlatformTeamInfo> LocalTeams;
	ReadLocalTeams(LocalTeams);
	PlatformEntries.Append(LocalTeams);

	// 本机刚发布的招募（若注册文件写失败时仍显示）。
	if (bRecruitPublished && GetProfile() && GetProfile()->HasProfile())
	{
		const FString ProfileId = GetProfile()->GetProfileId();
		const bool bAlready = PlatformEntries.ContainsByPredicate([&ProfileId](const FTrainPlatformTeamInfo& E) { return E.HostProfileId == ProfileId; });
		if (!bAlready)
		{
			FTrainPlatformTeamInfo Own;
			Own.EntryId = FString::Printf(TEXT("local_%s"), *ProfileId);
			Own.Title = RecruitTitleInput;
			Own.HostName = TEXT("Host");
			Own.HostProfileId = ProfileId;
			Own.Address = GetLocalAddressString();
			Own.TargetName = TEXT("训练假人");
			Own.RoleId = GetProfile()->GetData().Party.PreferredRoleId;
			Own.RoleName = Own.RoleId == TEXT("Confront") ? TEXT("对抗") : (Own.RoleId == TEXT("Support") ? TEXT("辅助") : TEXT("强攻"));
			Own.MemberCount = FMath::Max(1, GetMemberCount());
			Own.MaxMembers = MaxPlayers;
			Own.bOwnTeam = true;
			Own.ButtonLabel = TEXT("管理招募");
			PlatformEntries.Add(Own);
		}
	}

	// 快速匹配结果条目。
	if (bHasQuickMatchResult)
	{
		PlatformEntries.Add(QuickMatchResult);
	}
}

bool UTrainSessionSubsystem::StartQuickMatch()
{
	if (State == ETrainSessionState::StartupMenu)
	{
		PlatformStatus = TEXT("请先进入个人世界或房间世界");
		return false;
	}
	if (bQuickMatching)
	{
		return true;
	}
	bQuickMatching = true;
	bHasQuickMatchResult = false;
	QuickMatchEndRealTime = FPlatformTime::Seconds() + 2.0;
	PlatformStatus = TEXT("匹配中…（模拟 2 秒）");
	UE_LOG(LogTemp, Display, TEXT("[TrainParty] 开始快速匹配：目标=%s 定位=%s"), *QuickMatchTargetName, *QuickMatchRoleId);
	return true;
}

void UTrainSessionSubsystem::CancelQuickMatch()
{
	if (bQuickMatching)
	{
		bQuickMatching = false;
		PlatformStatus = TEXT("已取消匹配");
		UE_LOG(LogTemp, Display, TEXT("[TrainParty] 取消快速匹配"));
	}
}

float UTrainSessionSubsystem::GetQuickMatchRemaining() const
{
	if (!bQuickMatching)
	{
		return 0.f;
	}
	return FMath::Max(0.f, (float)(QuickMatchEndRealTime - FPlatformTime::Seconds()));
}

bool UTrainSessionSubsystem::PublishRecruit(const FString& Title, FString& OutError)
{
	OutError.Reset();
	if (State == ETrainSessionState::ConnectedClient)
	{
		OutError = TEXT("只有房主可以发布招募");
		PlatformStatus = OutError;
		return false;
	}
	UTrainProfileSubsystem* Profile = GetProfile();
	if (!Profile || !Profile->HasProfile())
	{
		OutError = TEXT("请先选择或新建档案");
		PlatformStatus = OutError;
		return false;
	}
	if (Title.TrimStartAndEnd().IsEmpty())
	{
		OutError = TEXT("招募标题不能为空");
		PlatformStatus = OutError;
		return false;
	}
	RecruitTitleInput = Title.TrimStartAndEnd();
	const FString ProfileId = Profile->GetProfileId();
	CleanupRecruitFile();
	RecruitFilePath = BuildLocalTeamFilePath(ProfileId);
	const bool bWritten = WriteLocalTeamFile(ProfileId, RecruitTitleInput, TEXT("训练假人"), Profile->GetData().Party.PreferredRoleId);
	bRecruitPublished = true;
	PlatformStatus = bWritten
		? (State == ETrainSessionState::Hosting
			? FString::Printf(TEXT("已发布招募：%s（端口 %d）"), *RecruitTitleInput, GetListenPort())
			: FString::Printf(TEXT("已发布招募：%s（按 F 开启 Listen Server 后其他玩家可加入）"), *RecruitTitleInput))
		: FString(TEXT("已发布招募（本机注册文件写入失败，仅本会话可见）"));
	UE_LOG(LogTemp, Display, TEXT("[TrainParty] 发布招募：标题=%s 档案=%s 写入=%s"), *RecruitTitleInput, *ProfileId, bWritten ? TEXT("成功") : TEXT("失败"));
	RefreshPlatformEntries();
	return true;
}

void UTrainSessionSubsystem::CloseRecruit()
{
	CleanupRecruitFile();
	PlatformStatus = TEXT("已关闭招募（不关闭已有 Listen Server）");
	UE_LOG(LogTemp, Display, TEXT("[TrainParty] 关闭招募"));
	RefreshPlatformEntries();
}

void UTrainSessionSubsystem::CleanupRecruitFile()
{
	bRecruitPublished = false;
	const FString Path = RecruitFilePath.IsEmpty()
		? (GetProfile() && GetProfile()->HasProfile() ? BuildLocalTeamFilePath(GetProfile()->GetProfileId()) : FString())
		: RecruitFilePath;
	if (!Path.IsEmpty() && IFileManager::Get().FileExists(*Path))
	{
		IFileManager::Get().Delete(*Path, false, true, true);
	}
	RecruitFilePath.Reset();
}

bool UTrainSessionSubsystem::ApplyToPlatformEntry(const FString& EntryId)
{
	const FTrainPlatformTeamInfo* Entry = PlatformEntries.FindByPredicate([&EntryId](const FTrainPlatformTeamInfo& E) { return E.EntryId == EntryId; });
	if (!Entry)
	{
		PlatformStatus = TEXT("招募条目已失效，请刷新后重试");
		return false;
	}
	const FTrainPlatformTeamInfo Copy = *Entry;
	if (Copy.bOwnTeam)
	{
		ClosePlatform();
		OpenPanel();
		return true;
	}
	if (Copy.bSimulated)
	{
		const bool bIsQuick = IsPlatformQuickMatchResult(Copy);
		return JoinSimulatedTeam(bIsQuick ? FString(TEXT("快速匹配 · 模拟队伍")) : Copy.Title);
	}
	// 真实本机队伍：申请加入 = 连接房主世界（进房后由房主在面板 C 区接受）。
	if (State == ETrainSessionState::Hosting)
	{
		PlatformStatus = TEXT("当前已作为房主开启队伍，请先结束队伍");
		return false;
	}
	if (State == ETrainSessionState::ConnectedClient)
	{
		PlatformStatus = TEXT("已在队伍中，请先离开队伍");
		return false;
	}
	ClosePlatform();
	PlatformStatus = FString::Printf(TEXT("已发送申请：等待房主接受…（%s）"), *Copy.Address);
	UE_LOG(LogTemp, Display, TEXT("[TrainParty] 申请加入真实队伍：%s 地址=%s"), *Copy.Title, *Copy.Address);
	return JoinByAddress(Copy.Address);
}

bool UTrainSessionSubsystem::JoinSimulatedTeam(const FString& Title)
{
	if (State == ETrainSessionState::Hosting || State == ETrainSessionState::ConnectedClient)
	{
		PlatformStatus = TEXT("当前已在队伍中，无法加入模拟队伍");
		return false;
	}
	if (State != ETrainSessionState::PersonalWorld)
	{
		PlatformStatus = TEXT("请先进入个人世界");
		return false;
	}
	UTrainProfileSubsystem* Profile = GetProfile();
	if (!Profile || !Profile->HasProfile())
	{
		PlatformStatus = TEXT("请先选择或新建档案");
		return false;
	}
	const bool bOldAIFill = Profile->GetData().Party.bAiFillEnabled;
	Profile->GetMutableData().Party.bAiFillEnabled = true;
	ClosePlatform();
	PlatformStatus = FString::Printf(TEXT("入队成功：正在进入房主存档（%s，AI 自动补满）…"), *Title);
	UE_LOG(LogTemp, Display, TEXT("[TrainParty] 加入模拟队伍：%s（开启 AI 自动补满并创建 Listen Server）"), *Title);
	const bool bCreated = CreateTeam();
	if (!bCreated)
	{
		Profile->GetMutableData().Party.bAiFillEnabled = bOldAIFill;
	}
	return bCreated;
}

// ============================================================================
// S3 AI 队友（房主 Listen Server）
// ============================================================================

bool UTrainSessionSubsystem::IsLocalProfileAIFillEnabled() const
{
	const UTrainProfileSubsystem* Profile = GetProfile();
	return Profile && Profile->HasProfile() && Profile->GetData().Party.bAiFillEnabled;
}

bool UTrainSessionSubsystem::SetAIFillEnabled(bool bEnabled, FString& OutError)
{
	OutError.Reset();
	UTrainProfileSubsystem* Profile = GetProfile();
	if (!Profile || !Profile->HasProfile())
	{
		OutError = TEXT("请先选择或新建档案");
		return false;
	}
	Profile->GetMutableData().Party.bAiFillEnabled = bEnabled;
	FString Err;
	if (!Profile->Save(Err))
	{
		OutError = Err;
		return false;
	}
	StatusMessage = bEnabled ? TEXT("AI 自动补位：已开启") : TEXT("AI 自动补位：已关闭");
	UE_LOG(LogTemp, Display, TEXT("[TrainCompanion] AI 自动补位：%s"), bEnabled ? TEXT("开启") : TEXT("关闭"));
	return true;
}

void UTrainSessionSubsystem::GetAICompanionInfos(TArray<FTrainAICompanionInfo>& OutInfos) const
{
	OutInfos.Reset();
	UWorld* World = GetSessionWorld();
	const ATrainGameState* GS = World ? World->GetGameState<ATrainGameState>() : nullptr;
	if (!GS)
	{
		return;
	}
	for (const ATrainAICompanion* AI : GS->GetAICompanions())
	{
		if (!IsValid(AI))
		{
			continue;
		}
		FTrainAICompanionInfo Info;
		Info.CompanionId = AI->GetCompanionKey();
		Info.DisplayName = AI->GetCompanionDisplayName();
		Info.HeroId = AI->GetCompanionHeroId();
		Info.StateText = AI->GetStateText();
		Info.bAlive = AI->IsAlive();
		if (const UTrainVitalAttributeSet* Vital = AI->GetVitalAttributeSet())
		{
			Info.Health = Vital->GetHealth();
			Info.MaxHealth = FMath::Max(1.f, Vital->GetMaxHealth());
		}
		Info.ReviveRemaining = AI->GetReviveChannelRemaining();
		Info.ReviveTotal = AI->GetReviveChannelTotal();
		Info.ReviveTargetSlot = AI->GetReviveTargetSlot();
		Info.RespawnRemaining = AI->GetRespawnRemaining();
		OutInfos.Add(Info);
	}
}

bool UTrainSessionSubsystem::AddAICompanionLocal(const FString& CompanionId)
{
	ATrainGameMode* GM = GetSessionWorld() ? Cast<ATrainGameMode>(GetSessionWorld()->GetAuthGameMode()) : nullptr;
	if (!GM)
	{
		ShowBanner(TEXT("仅房主可以补充 AI 队友"), 3.f);
		return false;
	}
	if (State != ETrainSessionState::Hosting)
	{
		ShowBanner(TEXT("仅房主世界可以补充 AI 队友"), 3.f);
		return false;
	}
	if (GM->AddAICompanion(CompanionId) == nullptr)
	{
		ShowBanner(TEXT("无法补充 AI 队友：队伍已满（4/4）或已达 AI 上限 3 名"), 3.5f);
		return false;
	}
	return true;
}

bool UTrainSessionSubsystem::RemoveAICompanionByIndex(int32 Index)
{
	ATrainGameMode* GM = GetSessionWorld() ? Cast<ATrainGameMode>(GetSessionWorld()->GetAuthGameMode()) : nullptr;
	ATrainGameState* GS = GetSessionWorld() ? GetSessionWorld()->GetGameState<ATrainGameState>() : nullptr;
	if (!GM || !GS || State != ETrainSessionState::Hosting)
	{
		ShowBanner(TEXT("仅房主可以移除 AI 队友"), 3.f);
		return false;
	}
	if (!GS->GetAICompanions().IsValidIndex(Index))
	{
		return false;
	}
	ATrainAICompanion* AI = GS->GetAICompanions()[Index];
	if (!AI)
	{
		return false;
	}
	GM->RemoveAICompanion(AI, TEXT("已移除 AI 队友"));
	return true;
}

// ============================================================================
// S3 虚影入队申请（房主/访客交互）
// ============================================================================

const FTrainApplicantInfo* UTrainSessionSubsystem::GetLocalApplicant() const
{
	UWorld* World = GetSessionWorld();
	const ATrainGameState* GS = World ? World->GetGameState<ATrainGameState>() : nullptr;
	if (!GS)
	{
		return nullptr;
	}
	const ATrainPlayerController* PC = GetLocalPC();
	const ATrainPlayerState* PS = PC ? Cast<ATrainPlayerState>(PC->PlayerState) : nullptr;
	if (PS)
	{
		if (const FTrainApplicantInfo* Info = GS->FindApplicantBySlot(PS->GetPlayerSlot()))
		{
			return Info;
		}
	}
	// 客户端刚进入房主世界时 PlayerState/槽位可能尚未复制到位：按本地档案 ID 匹配虚影申请。
	if (const UTrainProfileSubsystem* Profile = GetProfile())
	{
		if (Profile->HasProfile())
		{
			return GS->FindApplicantByProfileId(Profile->GetProfileId());
		}
	}
	return nullptr;
}

bool UTrainSessionSubsystem::IsLocalApplicant() const
{
	return GetLocalApplicant() != nullptr;
}

void UTrainSessionSubsystem::GetApplicantInfos(TArray<FTrainApplicantInfo>& OutInfos) const
{
	OutInfos.Reset();
	UWorld* World = GetSessionWorld();
	const ATrainGameState* GS = World ? World->GetGameState<ATrainGameState>() : nullptr;
	if (GS)
	{
		OutInfos = GS->GetApplicants();
	}
}

float UTrainSessionSubsystem::GetLocalApplicantRemaining() const
{
	const FTrainApplicantInfo* Info = GetLocalApplicant();
	return Info ? Info->TimeRemaining : 0.f;
}

bool UTrainSessionSubsystem::CancelOwnApplication()
{
	if (!IsLocalApplicant())
	{
		return false;
	}
	if (bPlatformOpen)
	{
		ClosePlatform();
	}
	if (bPanelOpen)
	{
		ClosePanel();
	}
	if (bCharacterPanelOpen || CharacterWidget.IsValid())
	{
		CloseCharacterPanel();
	}
	PendingPersonalBanner = TEXT("已取消入队申请，正在返回个人世界…");
	StatusMessage = PendingPersonalBanner;
	ShowBanner(PendingPersonalBanner, 4.f);
	bPendingPersonalReturn = false;
	TravelToPersonalWorld();
	return true;
}

bool UTrainSessionSubsystem::AcceptApplicant(int32 PlayerSlot)
{
	ATrainGameMode* GM = GetSessionWorld() ? Cast<ATrainGameMode>(GetSessionWorld()->GetAuthGameMode()) : nullptr;
	if (!GM || State != ETrainSessionState::Hosting)
	{
		return false;
	}
	const bool bOk = GM->AcceptApplicantBySlot(PlayerSlot);
	UE_LOG(LogTemp, Display, TEXT("[TrainParty] 房主接受申请：槽位=%d 结果=%s"), PlayerSlot, bOk ? TEXT("成功") : TEXT("失败"));
	return bOk;
}

bool UTrainSessionSubsystem::RejectApplicant(int32 PlayerSlot)
{
	ATrainGameMode* GM = GetSessionWorld() ? Cast<ATrainGameMode>(GetSessionWorld()->GetAuthGameMode()) : nullptr;
	if (!GM || State != ETrainSessionState::Hosting)
	{
		return false;
	}
	const bool bOk = GM->RejectApplicantBySlot(PlayerSlot, false);
	UE_LOG(LogTemp, Display, TEXT("[TrainParty] 房主拒绝申请：槽位=%d 结果=%s"), PlayerSlot, bOk ? TEXT("成功") : TEXT("失败"));
	return bOk;
}

ATrainAICompanion* UTrainSessionSubsystem::GetNearestRevivableAI(const APawn* LocalPawn, float& OutDistance) const
{
	OutDistance = 0.f;
	if (!LocalPawn)
	{
		return nullptr;
	}
	UWorld* World = GetSessionWorld();
	const ATrainGameState* GS = World ? World->GetGameState<ATrainGameState>() : nullptr;
	const UTrainGameData* Data = GetGameData();
	if (!GS)
	{
		return nullptr;
	}
	ATrainAICompanion* Best = nullptr;
	float BestDist = TNumericLimits<float>::Max();
	for (ATrainAICompanion* AI : GS->GetAICompanions())
	{
		if (!IsValid(AI) || !AI->IsPlayerReviveAvailable())
		{
			continue;
		}
		float Range = 350.f;
		if (Data)
		{
			if (const FTrainCompanionRow* Row = Data->FindCompanion(FName(*AI->GetCompanionKey())))
			{
				Range = Row->ReviveRange;
			}
		}
		const float Dist = FVector::Dist2D(AI->GetActorLocation(), LocalPawn->GetActorLocation());
		if (Dist <= Range && Dist < BestDist)
		{
			BestDist = Dist;
			Best = AI;
		}
	}
	if (Best)
	{
		OutDistance = BestDist;
	}
	return Best;
}
