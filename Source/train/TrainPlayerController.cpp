#include "TrainPlayerController.h"
#include "TrainHUDWidget.h"
#include "TrainInputConfig.h"
#include "TrainSession.h"
#include "TrainPlayerState.h"
#include "TrainProfile.h"
#include "TrainGrowth.h"
#include "TrainDrop.h"
#include "TrainGameData.h"
#include "TrainGameMode.h"
#include "TrainBaseHero.h"
#include "TrainGameState.h"
#include "Engine/LocalPlayer.h"
#include "Engine/GameViewportClient.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Components/InputComponent.h"
#include "Framework/Application/SlateApplication.h"
#include "EnhancedInputSubsystems.h"

ATrainPlayerController::ATrainPlayerController()
{
	bShowMouseCursor = false;
}

void ATrainPlayerController::BeginPlay()
{
	Super::BeginPlay();

	// 无头/命令行模式下 Slate 可能未初始化，此时不创建视口 HUD。
	if (IsLocalController() && GetLocalPlayer() && FSlateApplication::IsInitialized())
	{
		if (UGameViewportClient* ViewportClient = GetLocalPlayer()->ViewportClient)
		{
			HUDWidget = SNew(STrainHUDWidget).OwnerController(this);
			ViewportClient->AddViewportWidgetContent(HUDWidget.ToSharedRef(), 10);
		}
	}

	if (IsLocalController() && GetGameInstance())
	{
		if (UTrainSessionSubsystem* Session = GetGameInstance()->GetSubsystem<UTrainSessionSubsystem>())
		{
			Session->WorldReady(GetWorld(), this);
		}
		// 本地档案 ID 上报给服务器（单人/房主本地执行，客户端走 RPC；复制的 PlayerState 仅用于会话界面显示）。
		if (GetWorld())
		{
			if (UTrainProfileSubsystem* Profile = GetGameInstance()->GetSubsystem<UTrainProfileSubsystem>())
			{
				Profile->ResolveStartupProfile(GetWorld());
				if (Profile->HasProfile() && UTrainProfileSubsystem::IsValidProfileId(Profile->GetProfileId()))
				{
					const FTrainProfileData& D = Profile->GetData();
					ServerReportIdentity(D.ProfileId, D.Hero.SelectedHeroId, D.Hero.RoleId);
					// S5：身份上报后同步养成摘要（房主本机刷新 PS 快照；客机上报给房主）。
					ReportGrowthSnapshot();
				}
			}
		}
	}
}

void ATrainPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);
	if (!HasAuthority() && IsLocalController())
	{
		// S5：房主世界客机——本地档案修订变化（或房主尚未回显最新摘要）时向房主上报养成摘要。
		ReportGrowthSnapshot();
		return;
	}
	// S5：档案修订号变化后自动重算并应用养成快照（仅服务器本机玩家）。
	if (ATrainPlayerState* PS = GetPlayerState<ATrainPlayerState>())
	{
		PS->RefreshGrowthFromLocalProfile();
	}
}

void ATrainPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (HUDWidget.IsValid() && GetLocalPlayer() && FSlateApplication::IsInitialized())
	{
		if (UGameViewportClient* ViewportClient = GetLocalPlayer()->ViewportClient)
		{
			ViewportClient->RemoveViewportWidgetContent(HUDWidget.ToSharedRef());
		}
	}
	HUDWidget.Reset();

	Super::EndPlay(EndPlayReason);
}

void ATrainPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	if (InputComponent)
	{
		InputComponent->BindKey(EKeys::F, IE_Pressed, this, &ATrainPlayerController::OnInteractPressed);
		InputComponent->BindKey(EKeys::F, IE_Released, this, &ATrainPlayerController::OnInteractReleased);
		InputComponent->BindKey(EKeys::G, IE_Pressed, this, &ATrainPlayerController::OnSecondaryInteractPressed);
		InputComponent->BindKey(EKeys::T, IE_Pressed, this, &ATrainPlayerController::OnOpenSessionPressed);
		InputComponent->BindKey(EKeys::P, IE_Pressed, this, &ATrainPlayerController::OnOpenPlatformPressed);
		InputComponent->BindKey(EKeys::F4, IE_Pressed, this, &ATrainPlayerController::OnClosePanelsPressed);
		InputComponent->BindKey(EKeys::B, IE_Pressed, this, &ATrainPlayerController::OnOpenCharacterPressed);
	}
}

bool ATrainPlayerController::IsInDungeonWorld() const
{
	return GetWorld() && GetWorld()->GetMapName().Contains(TEXT("L_CombatDungeon"));
}

void ATrainPlayerController::OnInteractPressed()
{
	if (!IsLocalController() || !GetGameInstance())
	{
		return;
	}
	UTrainSessionSubsystem* Session = GetGameInstance()->GetSubsystem<UTrainSessionSubsystem>();
	if (!Session)
	{
		return;
	}
	if (Session->ShouldShowStartupMenu() || Session->IsPanelOpen() || Session->IsPlatformOpen() || Session->IsCharacterPanelOpen())
	{
		return;
	}
	// S4 副本内所有 F 交互走服务器权威（自救/救援/开箱/出口）。
	if (IsInDungeonWorld())
	{
		ServerInteractPressed();
		return;
	}
	// S4 大世界：死亡后按 F 立即复活（服务器权威）。
	if (const ATrainBaseHero* Hero = Cast<ATrainBaseHero>(GetPawn()))
	{
		if (Hero->IsDead())
		{
			ServerInteractPressed();
			return;
		}
	}
	// 大世界其余交互（入口 F 建队/开面板、AI 复活读条）沿用 S3 本地会话流程。
	Session->HandleInteract(GetPawn());
}

void ATrainPlayerController::OnInteractReleased()
{
	if (!IsLocalController() || !GetGameInstance() || !IsInDungeonWorld())
	{
		return;
	}
	if (UTrainSessionSubsystem* Session = GetGameInstance()->GetSubsystem<UTrainSessionSubsystem>())
	{
		if (Session->ShouldShowStartupMenu() || Session->IsPanelOpen() || Session->IsPlatformOpen() || Session->IsCharacterPanelOpen())
		{
			return;
		}
	}
	ServerInteractReleased();
}

void ATrainPlayerController::OnSecondaryInteractPressed()
{
	if (!IsLocalController() || !GetGameInstance() || IsInDungeonWorld())
	{
		return;
	}
	if (UTrainSessionSubsystem* Session = GetGameInstance()->GetSubsystem<UTrainSessionSubsystem>())
	{
		if (Session->ShouldShowStartupMenu() || Session->IsPanelOpen() || Session->IsPlatformOpen() || Session->IsCharacterPanelOpen())
		{
			return;
		}
	}
	ServerSecondaryInteract();
}

void ATrainPlayerController::OnOpenSessionPressed()
{
	if (!IsLocalController() || !GetGameInstance())
	{
		return;
	}
	if (UTrainSessionSubsystem* Session = GetGameInstance()->GetSubsystem<UTrainSessionSubsystem>())
	{
		if (Session->ShouldShowStartupMenu())
		{
			return;
		}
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
	}
}

void ATrainPlayerController::OnOpenPlatformPressed()
{
	if (!IsLocalController() || !GetGameInstance())
	{
		return;
	}
	if (UTrainSessionSubsystem* Session = GetGameInstance()->GetSubsystem<UTrainSessionSubsystem>())
	{
		if (Session->IsPlatformOpen())
		{
			Session->ClosePlatform();
		}
		else
		{
			// 与 T 面板互斥：打开组队平台前先关闭队伍面板。
			if (Session->IsPanelOpen())
			{
				Session->ClosePanel();
			}
			Session->OpenPlatform();
		}
	}
}

void ATrainPlayerController::OnClosePanelsPressed()
{
	if (!IsLocalController() || !GetGameInstance())
	{
		return;
	}
	if (UTrainSessionSubsystem* Session = GetGameInstance()->GetSubsystem<UTrainSessionSubsystem>())
	{
		// F4 只负责关闭：关闭组队平台或队伍面板，两者都未打开时什么也不做（不再兼作打开）。
		const bool bClosed = Session->TryCloseOpenPanelsFromInput();
		UE_LOG(LogTemp, Display, TEXT("[TrainSession] F4 OnClosePanelsPressed：关闭=%d 队伍面板=%d 组队平台=%d"),
			bClosed ? 1 : 0, Session->IsPanelOpen() ? 1 : 0, Session->IsPlatformOpen() ? 1 : 0);
	}
}

void ATrainPlayerController::OnOpenCharacterPressed()
{
	if (!IsLocalController() || !GetGameInstance())
	{
		return;
	}
	if (UTrainSessionSubsystem* Session = GetGameInstance()->GetSubsystem<UTrainSessionSubsystem>())
	{
		if (Session->ShouldShowStartupMenu())
		{
			return;
		}
		// S5 3.8.1：游戏进行中（无面板/弹窗打开）按 B 打开角色界面（项目禁将 Esc 作为输入）；
		// 面板打开期间 B 不做关闭或新建（此时由全局输入预处理器消费，不会走到这里）。
		if (Session->IsPanelOpen() || Session->IsPlatformOpen() || Session->IsCharacterPanelOpen())
		{
			return;
		}
		Session->OpenCharacterPanel();
	}
}

void ATrainPlayerController::ServerReportProfileId_Implementation(const FString& InProfileId)
{
	ATrainPlayerState* PS = GetPlayerState<ATrainPlayerState>();
	if (!PS || !UTrainProfileSubsystem::IsValidProfileId(InProfileId))
	{
		return;
	}
	if (ATrainGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<ATrainGameMode>() : nullptr)
	{
		GM->NotifyPlayerIdentity(PS, InProfileId, PS->GetHeroId(), PS->GetRoleId());
	}
	else
	{
		PS->SetProfileId(InProfileId);
	}
	UE_LOG(LogTemp, Display, TEXT("[TrainSession] 本地/客户端上报档案：槽位=%d 档案=%s"), PS->GetPlayerSlot(), *InProfileId);
}

void ATrainPlayerController::ServerReportIdentity_Implementation(const FString& InProfileId, const FString& InHeroId, const FString& InRoleId)
{
	ATrainPlayerState* PS = GetPlayerState<ATrainPlayerState>();
	if (!PS || !UTrainProfileSubsystem::IsValidProfileId(InProfileId))
	{
		return;
	}
	if (ATrainGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<ATrainGameMode>() : nullptr)
	{
		GM->NotifyPlayerIdentity(PS, InProfileId, InHeroId, InRoleId);
	}
	else
	{
		PS->SetProfileId(InProfileId);
		if (!InHeroId.IsEmpty())
		{
			PS->SetHeroId(InHeroId);
		}
		if (!InRoleId.IsEmpty())
		{
			PS->SetRoleId(InRoleId);
		}
	}
	UE_LOG(LogTemp, Display, TEXT("[TrainSession] 本地/客户端上报身份：槽位=%d 档案=%s 英雄=%s 定位=%s"), PS->GetPlayerSlot(), *InProfileId, *InHeroId, *InRoleId);
}

void ATrainPlayerController::ClientShowBannerMessage_Implementation(const FString& Message)
{
	if (IsLocalController() && GetGameInstance())
	{
		if (UTrainSessionSubsystem* Session = GetGameInstance()->GetSubsystem<UTrainSessionSubsystem>())
		{
			Session->ShowBanner(Message, 4.0f);
		}
	}
}

void ATrainPlayerController::ClientReturnToPersonalWithMessage_Implementation(const FString& Message)
{
	if (!IsLocalController() || !GetGameInstance())
	{
		return;
	}
	if (UTrainSessionSubsystem* Session = GetGameInstance()->GetSubsystem<UTrainSessionSubsystem>())
	{
		Session->ReturnToPersonalFromServer(Message);
	}
}

// ---- S4：RPC 实现 ----

void ATrainPlayerController::ServerInteractPressed_Implementation()
{
	if (ATrainGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<ATrainGameMode>() : nullptr)
	{
		GM->HandleInteract(this);
	}
}

void ATrainPlayerController::ServerInteractReleased_Implementation()
{
	if (ATrainGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<ATrainGameMode>() : nullptr)
	{
		GM->HandleInteractReleased(this);
	}
}

void ATrainPlayerController::ServerSecondaryInteract_Implementation()
{
	if (ATrainGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<ATrainGameMode>() : nullptr)
	{
		GM->HandleSecondaryInteract(this);
	}
}

void ATrainPlayerController::ServerSetRole_Implementation(const FString& RoleId)
{
	if (ATrainGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<ATrainGameMode>() : nullptr)
	{
		GM->RequestSetRole(this, FName(*RoleId));
	}
}

void ATrainPlayerController::ServerSetReady_Implementation(bool bReady)
{
	if (ATrainGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<ATrainGameMode>() : nullptr)
	{
		GM->RequestSetReady(this, bReady);
	}
}

void ATrainPlayerController::ServerStartDungeon_Implementation()
{
	if (ATrainGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<ATrainGameMode>() : nullptr)
	{
		GM->RequestStartDungeon(this, false);
	}
}

void ATrainPlayerController::ServerRequestExitOrAbandon_Implementation()
{
	if (ATrainGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<ATrainGameMode>() : nullptr)
	{
		GM->RequestExitOrAbandon(this);
	}
}

void ATrainPlayerController::ServerConfirmAbandonDungeon_Implementation()
{
	if (ATrainGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<ATrainGameMode>() : nullptr)
	{
		GM->RequestAbandonDungeon(this);
	}
}

void ATrainPlayerController::ServerConfirmExitDungeon_Implementation()
{
	if (ATrainGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<ATrainGameMode>() : nullptr)
	{
		GM->ConfirmExitDungeon(this);
	}
}

void ATrainPlayerController::ServerReportChestResult_Implementation(bool bSuccess, const FString& Message)
{
	if (ATrainGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<ATrainGameMode>() : nullptr)
	{
		GM->ConfirmChestOpenServer(this, bSuccess, Message);
	}
}

void ATrainPlayerController::ClientApplyChestReward_Implementation()
{
	// 客户端在本地档案上生成开箱奖励并保存，随后回报服务器登记已开（服务器不读取客户端档案）。
	FString DungeonId(TEXT("Dungeon_S4"));
	if (const ATrainGameState* GS = GetWorld() ? GetWorld()->GetGameState<ATrainGameState>() : nullptr)
	{
		if (!GS->GetDungeonId().IsEmpty())
		{
			DungeonId = GS->GetDungeonId();
		}
	}
	FString Message;
	const bool bSuccess = TrainApplyChestRewardToLocalProfile(GetWorld(), DungeonId, Message);
	ServerReportChestResult(bSuccess, Message);
	UE_LOG(LogTemp, Display, TEXT("[TrainLoot] 客户端本地开箱：成功=%d 消息=%s"), bSuccess ? 1 : 0, *Message);
}

void ATrainPlayerController::ClientApplyWorldKillReward_Implementation(const FTrainWorldKillReward& Reward)
{
	if (!IsLocalController())
	{
		return;
	}
	UTrainSessionSubsystem* Session = GetGameInstance() ? GetGameInstance()->GetSubsystem<UTrainSessionSubsystem>() : nullptr;
	FString Message;
	const bool bSuccess = TrainDrop::ApplyWorldKillRewardToLocalProfile(GetWorld(), Reward, Message);
	if (bSuccess)
	{
		ReportGrowthSnapshot();
		if (!Message.IsEmpty() && Session)
		{
			Session->SetLastGrowthOpMessage(Message);
			Session->ShowBanner(Message, 4.5f);
		}
	}
	else if (Session)
	{
		Session->ShowBanner(Message.IsEmpty() ? FString(TEXT("掉落结算失败")) : Message, 4.0f);
	}
	UE_LOG(LogTemp, Display, TEXT("[TrainDrop] 客户端应用：Profile=%s Enemy=%s 事件=%s 成功=%d 消息=%s"),
		*Reward.ProfileId, *Reward.EnemyId, *Reward.EventId, bSuccess ? 1 : 0, *Message);
	ServerReportWorldKillRewardResult(Reward.EventId, bSuccess, Message);
}

void ATrainPlayerController::ServerReportWorldKillRewardResult_Implementation(const FString& EventId, bool bSuccess, const FString& Message)
{
	if (ATrainGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<ATrainGameMode>() : nullptr)
	{
		GM->ConfirmWorldKillRewardServer(this, EventId, bSuccess, Message);
	}
}

void ATrainPlayerController::ClientShowConfirmModal_Implementation(const FString& Title, const FString& Message, const FString& Action)
{
	if (IsLocalController() && GetGameInstance())
	{
		if (UTrainSessionSubsystem* Session = GetGameInstance()->GetSubsystem<UTrainSessionSubsystem>())
		{
			Session->ShowConfirmModal(Title, Message, Action);
		}
	}
}

void ATrainPlayerController::ClientHideConfirmModal_Implementation()
{
	if (IsLocalController() && GetGameInstance())
	{
		if (UTrainSessionSubsystem* Session = GetGameInstance()->GetSubsystem<UTrainSessionSubsystem>())
		{
			Session->HideConfirmModal();
		}
	}
}

UTrainInputConfig* ATrainPlayerController::GetInputConfig()
{
	if (!InputConfig)
	{
		InputConfig = NewObject<UTrainInputConfig>(this, TEXT("InputConfig"));
		InputConfig->BuildRuntimeDefaults();
	}
	return InputConfig;
}

void ATrainPlayerController::AddInputMappingContext()
{
	if (!IsLocalController() || !GetLocalPlayer())
	{
		return;
	}
	if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
	{
		if (UTrainInputConfig* Config = GetInputConfig())
		{
			if (Config->IMC)
			{
				Subsystem->AddMappingContext(Config->IMC, 0);
			}
		}
	}
}

// ---- S5：联机养成同步实现 ----

void ATrainPlayerController::ServerReportGrowthSnapshot_Implementation(const FTrainGrowthNetSnapshot& Snapshot)
{
	if (!HasAuthority())
	{
		return;
	}
	ATrainPlayerState* PS = GetPlayerState<ATrainPlayerState>();
	if (!PS)
	{
		return;
	}
	if (!PS->ApplyReportedGrowthSnapshotServer(Snapshot))
	{
		UE_LOG(LogTemp, Warning, TEXT("[TrainGrowth] 房主拒绝养成摘要上报：PS档案=%s 槽位=%d 上报档案=%s 有效=%d 项数=%d"),
			*PS->GetProfileId(), PS->GetPlayerSlot(), *Snapshot.ProfileId, Snapshot.bValid ? 1 : 0, Snapshot.Final.Num());
		return;
	}
	UE_LOG(LogTemp, Display, TEXT("[TrainGrowth] 房主写入上报摘要：Profile=%s 槽位=%d 荣耀=%d/%d 普攻=%d Q=%d"),
		*Snapshot.ProfileId, PS->GetPlayerSlot(), Snapshot.GloryCurrent, Snapshot.GloryHighest, Snapshot.BasicAttackLevel, Snapshot.QSkillLevel);
}

void ATrainPlayerController::ServerRequestGrowthOp_Implementation(const FString& Op, int32 SlotIndex, const FString& Arg, int32 RequestId)
{
	if (!HasAuthority())
	{
		return;
	}
	// 1) 世界规则：大世界允许，副本内拒绝（只读）。
	ATrainGameState* GS = GetWorld() ? GetWorld()->GetGameState<ATrainGameState>() : nullptr;
	if (IsInDungeonWorld() || (GS && GS->IsInDungeon()))
	{
		const FString Msg = TEXT("只读：副本内不可更换装备、武器、铭文或升级技能/流脉");
		UE_LOG(LogTemp, Display, TEXT("[TrainGrowth] 房主拒绝养成请求（副本只读）：Op=%s 请求=%d"), *Op, RequestId);
		ClientGrowthOpResult(RequestId, false, Msg);
		return;
	}
	if (!TrainGrowth::IsKnownGrowthOp(Op))
	{
		const FString Msg = TEXT("请求被拒绝：未知养成操作");
		UE_LOG(LogTemp, Display, TEXT("[TrainGrowth] 房主拒绝养成请求（未知操作）：Op=%s 请求=%d"), *Op, RequestId);
		ClientGrowthOpResult(RequestId, false, Msg);
		return;
	}
	// 2) 会话/档案一致：请求玩家 PS 已绑定档案，且已上报的养成摘要属于同一档案。
	ATrainPlayerState* PS = GetPlayerState<ATrainPlayerState>();
	if (!PS || PS->GetProfileId().IsEmpty())
	{
		const FString Msg = TEXT("请求被拒绝：会话/档案不一致");
		UE_LOG(LogTemp, Warning, TEXT("[TrainGrowth] 房主拒绝养成请求（PS 未绑定档案）：Op=%s 请求=%d"), *Op, RequestId);
		ClientGrowthOpResult(RequestId, false, Msg);
		return;
	}
	const FTrainGrowthNetSnapshot& Synced = PS->GetGrowthNetSnapshot();
	if (!Synced.bValid || !Synced.ProfileId.Equals(PS->GetProfileId(), ESearchCase::IgnoreCase))
	{
		const FString Msg = TEXT("请求被拒绝：会话/档案不一致（养成摘要未同步）");
		UE_LOG(LogTemp, Warning, TEXT("[TrainGrowth] 房主拒绝养成请求（摘要未同步）：PS档案=%s 快照档案=%s 有效=%d 请求=%d"),
			*PS->GetProfileId(), *Synced.ProfileId, Synced.bValid ? 1 : 0, RequestId);
		ClientGrowthOpResult(RequestId, false, Msg);
		return;
	}
	// 3) 批准：客户端在本机档案上执行并保存，成功后重新上报摘要。
	UE_LOG(LogTemp, Display, TEXT("[TrainGrowth] 房主批准养成请求：Profile=%s 槽位=%d Op=%s SlotIndex=%d Arg=%s 请求=%d"),
		*PS->GetProfileId(), PS->GetPlayerSlot(), *Op, SlotIndex, *Arg, RequestId);
	ClientGrowthOpResult(RequestId, true, FString());
}

void ATrainPlayerController::ClientGrowthOpResult_Implementation(int32 RequestId, bool bApproved, const FString& Message)
{
	if (!IsLocalController())
	{
		return;
	}
	UTrainSessionSubsystem* Session = GetGameInstance() ? GetGameInstance()->GetSubsystem<UTrainSessionSubsystem>() : nullptr;
	FPendingGrowthOp Pending;
	const bool bFound = PendingGrowthOps.RemoveAndCopyValue(RequestId, Pending);
	FString OutMessage = Message;
	if (!bApproved)
	{
		if (OutMessage.IsEmpty())
		{
			OutMessage = TEXT("房主拒绝：只读");
		}
		if (Session)
		{
			Session->SetLastGrowthOpMessage(OutMessage);
			Session->ShowBanner(OutMessage, 3.5f);
		}
		UE_LOG(LogTemp, Display, TEXT("[TrainGrowth] 客户端收到房主拒绝：请求=%d 消息=%s"), RequestId, *OutMessage);
		return;
	}
	if (!bFound)
	{
		UE_LOG(LogTemp, Warning, TEXT("[TrainGrowth] 客户端收到批准但无待处理请求：请求=%d"), RequestId);
		return;
	}
	UTrainProfileSubsystem* Profile = GetGameInstance() ? GetGameInstance()->GetSubsystem<UTrainProfileSubsystem>() : nullptr;
	bool bOk = false;
	if (Profile && Profile->HasProfile())
	{
		bOk = TrainGrowth::ExecuteGrowthOp(Profile, Pending.Op, Pending.SlotIndex, Pending.Arg, OutMessage);
	}
	else
	{
		OutMessage = TEXT("档案不可用");
	}
	if (OutMessage.IsEmpty())
	{
		OutMessage = bOk ? TEXT("已完成") : TEXT("操作失败");
	}
	if (bOk)
	{
		// 执行并保存成功后重新上报摘要（失败时 ExecuteGrowthOp 已回滚，不改已上报快照）。
		ReportGrowthSnapshot();
	}
	if (Session)
	{
		Session->SetLastGrowthOpMessage(OutMessage);
		Session->ShowBanner(OutMessage, 4.0f);
	}
	UE_LOG(LogTemp, Display, TEXT("[TrainGrowth] 客户端执行已批准养成操作：请求=%d Op=%s 成功=%d 消息=%s"), RequestId, *Pending.Op, bOk ? 1 : 0, *OutMessage);
}

void ATrainPlayerController::ClientRequestGrowthSync_Implementation()
{
	if (IsLocalController())
	{
		ReportGrowthSnapshot();
	}
}

bool ATrainPlayerController::RequestGrowthOp(const FString& Op, int32 SlotIndex, const FString& Arg, FString& OutMessage)
{
	OutMessage.Reset();
	if (!IsLocalController())
	{
		OutMessage = TEXT("仅本地玩家可操作");
		return false;
	}
	if (IsInDungeonWorld())
	{
		OutMessage = TEXT("只读：副本内不可更换装备、武器、铭文或升级技能/流脉");
		return false;
	}
	if (!TrainGrowth::IsKnownGrowthOp(Op))
	{
		OutMessage = TEXT("未知养成操作");
		return false;
	}
	if (!HasAuthority())
	{
		// 房主世界客机：提交房主校验批准，批准后在本机执行并保存。
		const int32 RequestId = NextGrowthRequestId++;
		FPendingGrowthOp& Entry = PendingGrowthOps.Add(RequestId);
		Entry.Op = Op;
		Entry.SlotIndex = SlotIndex;
		Entry.Arg = Arg;
		ServerRequestGrowthOp(Op, SlotIndex, Arg, RequestId);
		OutMessage = TEXT("已提交养成请求，等待房主批准…");
		UE_LOG(LogTemp, Display, TEXT("[TrainGrowth] 客户端提交养成请求：请求=%d Op=%s SlotIndex=%d"), RequestId, *Op, SlotIndex);
		return true;
	}
	UTrainProfileSubsystem* Profile = GetGameInstance() ? GetGameInstance()->GetSubsystem<UTrainProfileSubsystem>() : nullptr;
	if (!Profile || !Profile->HasProfile())
	{
		OutMessage = TEXT("档案不可用");
		return false;
	}
	const bool bOk = TrainGrowth::ExecuteGrowthOp(Profile, Op, SlotIndex, Arg, OutMessage);
	if (bOk)
	{
		ReportGrowthSnapshot();
	}
	return bOk;
}

void ATrainPlayerController::ReportGrowthSnapshot()
{
	if (!IsLocalController() || !GetGameInstance())
	{
		return;
	}
	UTrainProfileSubsystem* Profile = GetGameInstance()->GetSubsystem<UTrainProfileSubsystem>();
	if (!Profile || !Profile->HasProfile())
	{
		return;
	}
	ATrainPlayerState* PS = GetPlayerState<ATrainPlayerState>();
	if (!PS)
	{
		return;
	}
	if (HasAuthority())
	{
		PS->RefreshGrowthFromLocalProfile();
		return;
	}
	const FTrainGrowthNetSnapshot& Replicated = PS->GetGrowthNetSnapshot();
	const FString ProfileId = Profile->GetProfileId();
	const int64 Rev = Profile->GetRevision();
	const bool bServerSynced = Replicated.bValid
		&& Replicated.ProfileId.Equals(ProfileId, ESearchCase::IgnoreCase)
		&& Replicated.Revision == Rev;
	if (bServerSynced)
	{
		return;
	}
	// 房主尚未回显本档案最新摘要：按档案修订号去重（失败时每 0.5s 重试，直到房主写入并复制回来）。
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	if (Rev == LastSentGrowthRevision && LastSentGrowthProfileId.Equals(ProfileId, ESearchCase::IgnoreCase) && Now - LastGrowthReportTime < 0.5)
	{
		return;
	}
	UTrainGameData* GameData = UTrainGameData::Get(this);
	if (!GameData)
	{
		return;
	}
	GameData->EnsureLoaded();
	FTrainGrowthNetSnapshot Snapshot;
	if (!ATrainPlayerState::BuildGrowthNetSnapshotFromProfile(Profile, GameData, Snapshot))
	{
		return;
	}
	LastSentGrowthRevision = Rev;
	LastSentGrowthProfileId = ProfileId;
	LastGrowthReportTime = Now;
	ServerReportGrowthSnapshot(Snapshot);
	UE_LOG(LogTemp, Display, TEXT("[TrainGrowth] 客户端上报养成摘要：Profile=%s 荣耀=%d/%d 版本=%lld"), *Snapshot.ProfileId, Snapshot.GloryCurrent, Snapshot.GloryHighest, Rev);
}
