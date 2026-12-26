#include "TrainS2SessionTest.h"

#include "TrainSession.h"
#include "TrainProfile.h"
#include "TrainPlayerState.h"
#include "TrainGameState.h"
#include "TrainPlayerController.h"
#include "TrainBaseHero.h"
#include "TrainAttributeSet.h"
#include "TrainDungeonEntrance.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "GameFramework/GameStateBase.h"
#include "GenericPlatform/GenericPlatformMisc.h"
#include "InputKeyEventArgs.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Framework/Application/SlateApplication.h"
#include "Input/Events.h"

namespace
{
	void SendSlateKey(const FKey Key, const bool bPressed)
	{
		if (!FSlateApplication::IsInitialized())
		{
			return;
		}
		const FKeyEvent Event(Key, FModifierKeysState(), 0, false, 0, 0);
		if (bPressed)
		{
			FSlateApplication::Get().ProcessKeyDownEvent(Event);
		}
		else
		{
			FSlateApplication::Get().ProcessKeyUpEvent(Event);
		}
	}
}

void UTrainS2SessionTestSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	FString RoleStr;
	FParse::Value(FCommandLine::Get(), TEXT("TrainS2SessionRole="), RoleStr);
	if (RoleStr.Equals(TEXT("Host"), ESearchCase::IgnoreCase))
	{
		Role = ERole::Host;
	}
	else if (RoleStr.Equals(TEXT("Client"), ESearchCase::IgnoreCase))
	{
		Role = ERole::Client;
	}
	else
	{
		Role = ERole::None;
	}

	Address = TEXT("127.0.0.1:7777");
	FParse::Value(FCommandLine::Get(), TEXT("TrainS2SessionAddress="), Address);

	bActive = Role != ERole::None;
	bFinished = false;
	Stage = EStage::Start;
	ActiveStart = FPlatformTime::Seconds();
	StageStart = ActiveStart;
	if (bActive)
	{
		UE_LOG(LogTemp, Display, TEXT("[S2SessionTest] 启动：角色=%s 地址=%s"), *RoleTag(), *Address);
	}
}

void UTrainS2SessionTestSubsystem::Deinitialize()
{
	bActive = false;
	Super::Deinitialize();
}

TStatId UTrainS2SessionTestSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UTrainS2SessionTestSubsystem, STATGROUP_Tickables);
}

FString UTrainS2SessionTestSubsystem::RoleTag() const
{
	switch (Role)
	{
	case ERole::Host: return TEXT("HOST");
	case ERole::Client: return TEXT("CLIENT");
	default: return TEXT("NONE");
	}
}

void UTrainS2SessionTestSubsystem::Enter(EStage NewStage, float TimeoutSeconds)
{
	Stage = NewStage;
	StageStart = FPlatformTime::Seconds();
	StageTimeout = TimeoutSeconds;
}

void UTrainS2SessionTestSubsystem::Check(bool bCondition, const FString& What)
{
	if (bCondition)
	{
		++PassCount;
		UE_LOG(LogTemp, Display, TEXT("[S2SessionTest] %s OK: %s"), *RoleTag(), *What);
	}
	else
	{
		++FailCount;
		UE_LOG(LogTemp, Error, TEXT("[S2SessionTest] %s FAIL: %s"), *RoleTag(), *What);
	}
}

void UTrainS2SessionTestSubsystem::Finish()
{
	if (bFinished)
	{
		return;
	}
	bFinished = true;
	const bool bOk = FailCount == 0 && PassCount > 0;
	UE_LOG(LogTemp, Display, TEXT("[S2SessionTest] ===== %s RESULT: %s (pass=%d fail=%d) ====="), *RoleTag(), bOk ? TEXT("PASS") : TEXT("FAIL"), PassCount, FailCount);
	FPlatformMisc::RequestExitWithStatus(false, bOk ? 0 : 1);
}

void UTrainS2SessionTestSubsystem::Tick(float DeltaTime)
{
	if (!bActive || bFinished)
	{
		return;
	}
	const double Now = FPlatformTime::Seconds();
	if (Now - ActiveStart > 200.0)
	{
		Check(false, TEXT("会话测试总超时 200 s"));
		Finish();
		return;
	}
	if (Stage != EStage::Start && Now - StageStart > StageTimeout)
	{
		Check(false, FString::Printf(TEXT("阶段 %d 超时（%.0f s）"), static_cast<int32>(Stage), StageTimeout));
		Finish();
		return;
	}
	switch (Role)
	{
	case ERole::Host: TickHost(); break;
	case ERole::Client: TickClient(); break;
	default: break;
	}
}

bool UTrainS2SessionTestSubsystem::HasMemberWithProfile(const FString& ProfileId, bool* bOutIsHost) const
{
	const UTrainSessionSubsystem* Session = GetGameInstance() ? GetGameInstance()->GetSubsystem<UTrainSessionSubsystem>() : nullptr;
	if (!Session)
	{
		return false;
	}
	TArray<FTrainSessionMember> Members;
	Session->GetMembers(Members);
	for (const FTrainSessionMember& M : Members)
	{
		if (M.ProfileId == ProfileId)
		{
			if (bOutIsHost)
			{
				*bOutIsHost = M.bIsHost;
			}
			return true;
		}
	}
	return false;
}

void UTrainS2SessionTestSubsystem::TickHost()
{
	UGameInstance* GI = GetGameInstance();
	UWorld* World = GetWorld();
	UTrainSessionSubsystem* Session = GI ? GI->GetSubsystem<UTrainSessionSubsystem>() : nullptr;
	ATrainPlayerController* PC = World ? Cast<ATrainPlayerController>(World->GetFirstPlayerController()) : nullptr;
	if (!Session)
	{
		return;
	}
	const double Now = FPlatformTime::Seconds();

	UTrainProfileSubsystem* Profile = GI ? GI->GetSubsystem<UTrainProfileSubsystem>() : nullptr;
	const FString HostProfile = (Profile && Profile->HasProfile()) ? Profile->GetProfileId() : FString();
	const FString ClientProfile = TEXT("Test_S2Client");

	switch (Stage)
	{
	case EStage::Start:
		Enter(EStage::HostWaitPersonal, 30.f);
		break;

	case EStage::HostWaitPersonal:
	{
		if (Session->GetState() != ETrainSessionState::PersonalWorld || Session->GetMemberCount() < 1 || !PC || !PC->GetPawn())
		{
			return;
		}
		Check(HostProfile == TEXT("Test_S2Host"), FString::Printf(TEXT("房主档案为 Test_S2Host（实际：%s）"), *HostProfile));
		Check(Session->IsAutoEnterPersonalWorld(), TEXT("房主以 -TrainAutoEnterPersonalWorld 进入个人世界"));
		Check(Session->GetMemberCount() == 1, TEXT("进入个人世界时成员数为 1"));
		const FVector EntranceLoc = Session->GetEntranceLocation();
		APawn* Pawn = PC->GetPawn();
		Pawn->SetActorLocation(EntranceLoc + FVector(0.f, 0.f, 100.f), false, nullptr, ETeleportType::TeleportPhysics);
		Check(Session->IsPlayerNearEntrance(Pawn), TEXT("房主传送到入口旁后 IsPlayerNearEntrance=true"));
		const FString Hint = Session->GetInteractionHint(Pawn);
		Check(Hint.Contains(TEXT("创建队伍")), FString::Printf(TEXT("入口交互提示含“创建队伍”（实际：%s）"), *Hint));
		PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::F, IE_Pressed, 1.f));
		Enter(EStage::HostReleaseF, 5.f);
		break;
	}

	case EStage::HostReleaseF:
	{
		if (Now - StageStart < 0.1)
		{
			return;
		}
		if (PC)
		{
			PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::F, IE_Released, 0.f));
		}
		Enter(EStage::HostWaitHosting, 25.f);
		break;
	}

	case EStage::HostWaitHosting:
	{
		if (Session->GetState() != ETrainSessionState::Hosting)
		{
			return;
		}
		Enter(EStage::HostCheckHosting, 5.f);
		break;
	}

	case EStage::HostCheckHosting:
	{
		if (Now - StageStart < 0.5)
		{
			return;
		}
		Check(Session->IsHosting() && Session->GetState() == ETrainSessionState::Hosting, TEXT("按 F 后世界重载为 Listen Server（Hosting）"));
		Check(Session->GetMemberCount() == 1, FString::Printf(TEXT("Listen Server 初始成员数为 1（实际 %d）"), Session->GetMemberCount()));
		bool bIsHost = false;
		Check(HasMemberWithProfile(HostProfile, &bIsHost) && bIsHost, TEXT("成员列表含房主档案且带房主标记"));
		if (PC)
		{
			PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::T, IE_Pressed, 1.f));
			PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::T, IE_Released, 0.f));
		}
		Enter(EStage::HostWaitPanelOpen, 5.f);
		break;
	}

	case EStage::HostWaitPanelOpen:
	{
		if (Now - StageStart < 0.3)
		{
			return;
		}
		Check(Session->IsPanelOpen(), TEXT("按 T 打开会话/队伍面板"));
		// 项目规则禁止把 Esc 作为输入；B 在队伍面板打开期间不应关闭面板或切换到角色界面。
		SendSlateKey(EKeys::B, true);
		SendSlateKey(EKeys::B, false);
		Check(Session->IsPanelOpen() && !Session->IsPlatformOpen() && !Session->IsCharacterPanelOpen(), TEXT("按 B 不关闭会话/队伍面板，也不切换到角色界面"));
		// F4 关闭面板（Slate 面板路径）。
		SendSlateKey(EKeys::F4, true);
		SendSlateKey(EKeys::F4, false);
		Enter(EStage::HostWaitPanelClosed, 5.f);
		break;
	}

	case EStage::HostWaitPanelClosed:
	{
		if (Now - StageStart < 0.3)
		{
			return;
		}
		Check(!Session->IsPanelOpen() && !Session->IsPlatformOpen(), TEXT("按 F4 关闭会话/队伍面板且不新建其他面板"));
		UE_LOG(LogTemp, Display, TEXT("[S2SessionTest] HOST_LISTEN_OK"));
		Enter(EStage::HostWaitClientJoin, 90.f);
		break;
	}

	case EStage::HostWaitClientJoin:
	{
		if (Session->GetMemberCount() != 2 || !HasMemberWithProfile(ClientProfile))
		{
			return;
		}
		bool bClientIsHost = true;
		Check(HasMemberWithProfile(ClientProfile, &bClientIsHost) && !bClientIsHost, TEXT("客户端加入后成员列表含 Test_S2Client 且非房主"));
		bool bHostIsHost = false;
		Check(HasMemberWithProfile(HostProfile, &bHostIsHost) && bHostIsHost, TEXT("客户端加入后成员列表仍含房主"));
		Check(Session->GetMemberCount() == 2, TEXT("客户端加入后成员数为 2"));
		bool bAllAlive = true;
		TArray<FTrainSessionMember> Members;
		Session->GetMembers(Members);
		for (const FTrainSessionMember& M : Members)
		{
			if (!M.bAlive || !FMath::IsNearlyEqual(M.Health, 1000.f, 0.5f) || !FMath::IsNearlyEqual(M.MaxHealth, 1000.f, 0.5f))
			{
				bAllAlive = false;
			}
		}
		Check(bAllAlive, TEXT("成员 UI 数据（生命 1000/1000、存活）来自复制的 PlayerState"));
		UE_LOG(LogTemp, Display, TEXT("[S2SessionTest] HOST_JOIN_OK"));
		Enter(EStage::HostWaitBeforeKick, 10.f);
		break;
	}

	case EStage::HostWaitBeforeKick:
	{
		if (Now - StageStart < 4.0)
		{
			return;
		}
		Enter(EStage::HostKick, 5.f);
		break;
	}

	case EStage::HostKick:
	{
		ATrainPlayerState* Target = nullptr;
		if (const AGameStateBase* GS = World ? World->GetGameState() : nullptr)
		{
			for (APlayerState* PS : GS->PlayerArray)
			{
				if (const ATrainPlayerState* TPS = Cast<ATrainPlayerState>(PS))
				{
					if (TPS->GetProfileId() == ClientProfile)
					{
						Target = const_cast<ATrainPlayerState*>(TPS);
						break;
					}
				}
			}
		}
		Check(Target != nullptr, TEXT("房主找到客户端 PlayerState"));
		Check(Target && Session->KickMember(Target), TEXT("房主成功移出客户端（KickMember）"));
		UE_LOG(LogTemp, Display, TEXT("[S2SessionTest] HOST_KICK_ISSUED"));
		Enter(EStage::HostWaitKickDone, 30.f);
		break;
	}

	case EStage::HostWaitKickDone:
	{
		if (Session->GetMemberCount() != 1)
		{
			return;
		}
		Check(Session->GetMemberCount() == 1, TEXT("移出后房主成员数回到 1"));
		UE_LOG(LogTemp, Display, TEXT("[S2SessionTest] HOST_KICK_OK"));
		Enter(EStage::HostWaitRejoin, 60.f);
		break;
	}

	case EStage::HostWaitRejoin:
	{
		if (Session->GetMemberCount() != 2 || !HasMemberWithProfile(ClientProfile))
		{
			return;
		}
		bool bClientIsHost = true;
		Check(HasMemberWithProfile(ClientProfile, &bClientIsHost) && !bClientIsHost, TEXT("客户端重新加入后成员数为 2 且非房主"));
		UE_LOG(LogTemp, Display, TEXT("[S2SessionTest] HOST_REJOIN_OK"));
		Enter(EStage::HostWaitBeforeEnd, 10.f);
		break;
	}

	case EStage::HostWaitBeforeEnd:
	{
		if (Now - StageStart < 4.0)
		{
			return;
		}
		Enter(EStage::HostEndTeam, 5.f);
		break;
	}

	case EStage::HostEndTeam:
	{
		Check(Session->EndTeam(), TEXT("房主结束队伍（EndTeam）"));
		UE_LOG(LogTemp, Display, TEXT("[S2SessionTest] HOST_END_ISSUED"));
		Enter(EStage::HostWaitEndDone, 30.f);
		break;
	}

	case EStage::HostWaitEndDone:
	{
		if (Session->GetState() != ETrainSessionState::PersonalWorld || Session->GetMemberCount() != 1)
		{
			return;
		}
		Check(Session->GetState() == ETrainSessionState::PersonalWorld, TEXT("房主结束后回到个人世界（PersonalWorld）"));
		Check(Session->GetBannerText().Contains(TEXT("结束队伍")) || Session->GetStatusMessage().Contains(TEXT("结束队伍")), TEXT("房主返回个人世界后提示“已结束队伍”"));
		UE_LOG(LogTemp, Display, TEXT("[S2SessionTest] HOST_END_OK"));
		Finish();
		break;
	}

	default:
		break;
	}
}

void UTrainS2SessionTestSubsystem::TickClient()
{
	UGameInstance* GI = GetGameInstance();
	UWorld* World = GetWorld();
	UTrainSessionSubsystem* Session = GI ? GI->GetSubsystem<UTrainSessionSubsystem>() : nullptr;
	ATrainPlayerController* PC = World ? Cast<ATrainPlayerController>(World->GetFirstPlayerController()) : nullptr;
	if (!Session)
	{
		return;
	}
	const double Now = FPlatformTime::Seconds();
	const FString HostProfile = TEXT("Test_S2Host");
	const FString ClientProfile = TEXT("Test_S2Client");

	switch (Stage)
	{
	case EStage::Start:
		Enter(EStage::ClientWaitPersonal, 30.f);
		break;

	case EStage::ClientWaitPersonal:
	{
		if (Session->GetState() != ETrainSessionState::PersonalWorld || Session->GetMemberCount() < 1 || !PC || !PC->GetPawn())
		{
			return;
		}
		UTrainProfileSubsystem* Profile = GI ? GI->GetSubsystem<UTrainProfileSubsystem>() : nullptr;
		const FString FoundProfile = Profile ? Profile->GetProfileId() : FString(TEXT("无"));
		Check(Profile && Profile->GetProfileId() == ClientProfile, FString::Printf(TEXT("客户端档案为 Test_S2Client（实际：%s）"), *FoundProfile));
		Enter(EStage::ClientJoinLoop, 20.f);
		break;
	}

	case EStage::ClientJoinLoop:
	{
		if (Session->JoinByAddress(Address))
		{
			UE_LOG(LogTemp, Display, TEXT("[S2SessionTest] CLIENT_JOIN_REQUESTED %s"), *Address);
			Enter(EStage::ClientWaitConnected, 60.f);
		}
		else if (Now - StageStart > 15.0)
		{
			Check(false, FString::Printf(TEXT("JoinByAddress(%s) 返回 false（提示：%s）"), *Address, *Session->GetStatusMessage()));
			Finish();
		}
		break;
	}

	case EStage::ClientWaitConnected:
	{
		if (Session->GetState() != ETrainSessionState::ConnectedClient || Session->GetMemberCount() != 2 || !HasMemberWithProfile(ClientProfile))
		{
			return;
		}
		Enter(EStage::ClientCheckConnected, 5.f);
		break;
	}

	case EStage::ClientCheckConnected:
	{
		if (Now - StageStart < 0.4)
		{
			return;
		}
		Check(Session->IsConnectedClient() && Session->GetState() == ETrainSessionState::ConnectedClient, TEXT("客户端加入后状态为 ConnectedClient"));
		Check(Session->GetMemberCount() == 2, FString::Printf(TEXT("客户端看到成员数为 2（实际 %d）"), Session->GetMemberCount()));
		bool bHostIsHost = false;
		bool bSelfIsHost = true;
		Check(HasMemberWithProfile(HostProfile, &bHostIsHost) && bHostIsHost, TEXT("客户端成员列表含 Test_S2Host 且带房主标记"));
		Check(HasMemberWithProfile(ClientProfile, &bSelfIsHost) && !bSelfIsHost, TEXT("客户端成员列表含自己 Test_S2Client 且非房主"));
		TArray<FTrainSessionMember> Members;
		Session->GetMembers(Members);
		bool bSelfFlag = false;
		for (const FTrainSessionMember& M : Members)
		{
			if (M.ProfileId == ClientProfile && M.bIsSelf)
			{
				bSelfFlag = true;
			}
		}
		Check(bSelfFlag, TEXT("客户端成员列表将自己标记 bIsSelf"));
		ATrainBaseHero* Hero = PC ? Cast<ATrainBaseHero>(PC->GetPawn()) : nullptr;
		const UTrainVitalAttributeSet* Vital = Hero ? Hero->GetVitalAttributeSet() : nullptr;
		Check(Vital && FMath::IsNearlyEqual(Vital->GetHealth(), 1000.f, 0.5f), TEXT("客户端英雄在房主世界生命 1000/1000"));
		if (PC)
		{
			PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::T, IE_Pressed, 1.f));
			PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::T, IE_Released, 0.f));
		}
		Enter(EStage::ClientOpenPanel, 5.f);
		break;
	}

	case EStage::ClientOpenPanel:
	{
		if (Now - StageStart < 0.3)
		{
			return;
		}
		Check(Session->IsPanelOpen(), TEXT("客户端按 T 打开会话面板"));
		SendSlateKey(EKeys::B, true);
		SendSlateKey(EKeys::B, false);
		Check(Session->IsPanelOpen() && !Session->IsPlatformOpen() && !Session->IsCharacterPanelOpen(), TEXT("客户端按 B 不关闭会话面板，也不切换到角色界面"));
		SendSlateKey(EKeys::F4, true);
		SendSlateKey(EKeys::F4, false);
		Enter(EStage::ClientWaitPanelOpen, 5.f);
		break;
	}

	case EStage::ClientWaitPanelOpen:
	{
		if (Now - StageStart < 0.3)
		{
			return;
		}
		Check(!Session->IsPanelOpen() && !Session->IsPlatformOpen(), TEXT("客户端按 F4 关闭会话面板且不新建其他面板"));
		UE_LOG(LogTemp, Display, TEXT("[S2SessionTest] CLIENT_JOIN_OK"));
		Enter(EStage::ClientWaitKicked, 60.f);
		break;
	}

	case EStage::ClientWaitKicked:
	{
		if (Session->GetState() != ETrainSessionState::PersonalWorld || Session->GetMemberCount() != 1)
		{
			return;
		}
		Enter(EStage::ClientCheckKicked, 5.f);
		break;
	}

	case EStage::ClientCheckKicked:
	{
		if (Now - StageStart < 0.2)
		{
			return;
		}
		Check(Session->GetState() == ETrainSessionState::PersonalWorld && !Session->IsInTeam(), TEXT("被移出后客户端回到个人世界"));
		Check(Session->GetBannerText().Contains(TEXT("移出")) || Session->GetStatusMessage().Contains(TEXT("移出")), FString::Printf(TEXT("被移出返回后提示含“移出”（横幅：%s；状态：%s）"), *Session->GetBannerText(), *Session->GetStatusMessage()));
		UE_LOG(LogTemp, Display, TEXT("[S2SessionTest] CLIENT_KICK_OK"));
		Enter(EStage::ClientWaitBeforeRejoin, 10.f);
		break;
	}

	case EStage::ClientWaitBeforeRejoin:
	{
		if (Now - StageStart < 1.5)
		{
			return;
		}
		Enter(EStage::ClientRejoinLoop, 20.f);
		break;
	}

	case EStage::ClientRejoinLoop:
	{
		if (Session->JoinByAddress(Address))
		{
			UE_LOG(LogTemp, Display, TEXT("[S2SessionTest] CLIENT_REJOIN_REQUESTED %s"), *Address);
			Enter(EStage::ClientWaitRejoined, 60.f);
		}
		else if (Now - StageStart > 15.0)
		{
			Check(false, FString::Printf(TEXT("重新 JoinByAddress 返回 false（提示：%s）"), *Session->GetStatusMessage()));
			Finish();
		}
		break;
	}

	case EStage::ClientWaitRejoined:
	{
		if (Session->GetState() != ETrainSessionState::ConnectedClient || Session->GetMemberCount() != 2 || !HasMemberWithProfile(ClientProfile))
		{
			return;
		}
		Check(true, TEXT("客户端被移出后可重新加入房主世界"));
		UE_LOG(LogTemp, Display, TEXT("[S2SessionTest] CLIENT_REJOIN_OK"));
		Enter(EStage::ClientWaitHostEnd, 90.f);
		break;
	}

	case EStage::ClientWaitHostEnd:
	{
		if (Session->GetState() != ETrainSessionState::PersonalWorld || Session->GetMemberCount() != 1)
		{
			return;
		}
		Check(Session->GetState() == ETrainSessionState::PersonalWorld && !Session->IsInTeam(), TEXT("房主结束队伍后客户端回到个人世界"));
		Check(Session->GetBannerText().Contains(TEXT("房主")) || Session->GetStatusMessage().Contains(TEXT("房主")), FString::Printf(TEXT("返回个人世界提示含“房主”（横幅：%s；状态：%s）"), *Session->GetBannerText(), *Session->GetStatusMessage()));
		UE_LOG(LogTemp, Display, TEXT("[S2SessionTest] CLIENT_END_OK"));
		Finish();
		break;
	}

	default:
		break;
	}
}
