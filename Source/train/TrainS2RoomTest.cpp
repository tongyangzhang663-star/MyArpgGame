#include "TrainS2RoomTest.h"

#include "TrainSession.h"
#include "TrainProfile.h"
#include "TrainPlayerState.h"
#include "TrainPlayerController.h"
#include "TrainBaseHero.h"
#include "TrainDungeonEntrance.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "GameFramework/GameStateBase.h"
#include "GenericPlatform/GenericPlatformMisc.h"
#include "InputKeyEventArgs.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

void UTrainS2RoomTestSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	FString RoleStr;
	FParse::Value(FCommandLine::Get(), TEXT("TrainS2RoomRole="), RoleStr);
	if (RoleStr.Equals(TEXT("Host"), ESearchCase::IgnoreCase))
	{
		Role = ERole::Host;
	}
	else if (RoleStr.Equals(TEXT("Client"), ESearchCase::IgnoreCase))
	{
		Role = ERole::Client;
	}
	else if (RoleStr.Equals(TEXT("Rejected"), ESearchCase::IgnoreCase))
	{
		Role = ERole::Rejected;
	}
	else if (RoleStr.Equals(TEXT("HostKill"), ESearchCase::IgnoreCase))
	{
		Role = ERole::HostKill;
	}
	else if (RoleStr.Equals(TEXT("ClientKill"), ESearchCase::IgnoreCase))
	{
		Role = ERole::ClientKill;
	}
	else if (RoleStr.Equals(TEXT("HostBusy"), ESearchCase::IgnoreCase))
	{
		Role = ERole::HostBusy;
	}
	else
	{
		Role = ERole::None;
	}

	Address = TEXT("127.0.0.1:7777");
	FParse::Value(FCommandLine::Get(), TEXT("TrainS2RoomAddress="), Address);

	bActive = Role != ERole::None;
	bFinished = false;
	Stage = EStage::Start;
	ActiveStart = FPlatformTime::Seconds();
	StageStart = ActiveStart;
	if (bActive)
	{
		UE_LOG(LogTemp, Display, TEXT("[S2RoomTest] 启动：角色=%s 地址=%s"), *RoleTag(), *Address);
	}
}

void UTrainS2RoomTestSubsystem::Deinitialize()
{
	bActive = false;
	Super::Deinitialize();
}

TStatId UTrainS2RoomTestSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UTrainS2RoomTestSubsystem, STATGROUP_Tickables);
}

FString UTrainS2RoomTestSubsystem::RoleTag() const
{
	switch (Role)
	{
	case ERole::Host: return TEXT("HOST");
	case ERole::Client: return TEXT("CLIENT");
	case ERole::Rejected: return TEXT("REJECTED");
	case ERole::HostKill: return TEXT("HOSTKILL");
	case ERole::ClientKill: return TEXT("CLIENTKILL");
	case ERole::HostBusy: return TEXT("HOSTBUSY");
	default: return TEXT("NONE");
	}
}

FString UTrainS2RoomTestSubsystem::GetOwnProfile() const
{
	const UGameInstance* GI = GetGameInstance();
	const UTrainProfileSubsystem* Profile = GI ? GI->GetSubsystem<UTrainProfileSubsystem>() : nullptr;
	return Profile ? Profile->GetProfileId() : FString();
}

void UTrainS2RoomTestSubsystem::Enter(EStage NewStage, float TimeoutSeconds)
{
	Stage = NewStage;
	StageStart = FPlatformTime::Seconds();
	StageTimeout = TimeoutSeconds;
}

void UTrainS2RoomTestSubsystem::Check(bool bCondition, const FString& What)
{
	if (bCondition)
	{
		++PassCount;
		UE_LOG(LogTemp, Display, TEXT("[S2RoomTest] %s OK: %s"), *RoleTag(), *What);
	}
	else
	{
		++FailCount;
		UE_LOG(LogTemp, Error, TEXT("[S2RoomTest] %s FAIL: %s"), *RoleTag(), *What);
	}
}

void UTrainS2RoomTestSubsystem::Finish()
{
	if (bFinished)
	{
		return;
	}
	bFinished = true;
	const bool bOk = FailCount == 0 && PassCount > 0;
	UE_LOG(LogTemp, Display, TEXT("[S2RoomTest] ===== %s RESULT: %s (pass=%d fail=%d) ====="), *RoleTag(), bOk ? TEXT("PASS") : TEXT("FAIL"), PassCount, FailCount);
	FPlatformMisc::RequestExitWithStatus(false, bOk ? 0 : 1);
}

bool UTrainS2RoomTestSubsystem::HasMemberWithProfile(const FString& ProfileId, bool* bOutIsHost) const
{
	const UGameInstance* GI = GetGameInstance();
	const UTrainSessionSubsystem* Session = GI ? GI->GetSubsystem<UTrainSessionSubsystem>() : nullptr;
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

void UTrainS2RoomTestSubsystem::SimulatePressReleasePcKey(const FKey Key)
{
	UWorld* World = GetWorld();
	if (ATrainPlayerController* PC = World ? Cast<ATrainPlayerController>(World->GetFirstPlayerController()) : nullptr)
	{
		PC->InputKey(FInputKeyEventArgs::CreateSimulated(Key, IE_Pressed, 1.f));
		PC->InputKey(FInputKeyEventArgs::CreateSimulated(Key, IE_Released, 0.f));
	}
}

void UTrainS2RoomTestSubsystem::Tick(float DeltaTime)
{
	if (!bActive || bFinished)
	{
		return;
	}
	const double Now = FPlatformTime::Seconds();
	if (Now - ActiveStart > 240.0)
	{
		Check(false, TEXT("满员/断线测试总超时 240 s"));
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
	case ERole::Client: TickClient(GetOwnProfile()); break;
	case ERole::Rejected: TickRejected(); break;
	case ERole::HostKill: TickHostKill(); break;
	case ERole::ClientKill: TickClientKill(); break;
	case ERole::HostBusy: TickHostBusy(); break;
	default: break;
	}
}

void UTrainS2RoomTestSubsystem::TickHost()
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
	const FString HostProfile = TEXT("Test_S2RH");
	const TCHAR* ClientProfiles[3] = { TEXT("Test_S2RC1"), TEXT("Test_S2RC2"), TEXT("Test_S2RC3") };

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
		Check(GetOwnProfile() == HostProfile, FString::Printf(TEXT("房主档案为 %s（实际：%s）"), *HostProfile, *GetOwnProfile()));
		const FVector EntranceLoc = Session->GetEntranceLocation();
		PC->GetPawn()->SetActorLocation(EntranceLoc + FVector(0.f, 0.f, 100.f), false, nullptr, ETeleportType::TeleportPhysics);
		Check(Session->IsPlayerNearEntrance(PC->GetPawn()), TEXT("房主在入口交互范围内"));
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
		if (Session->GetState() == ETrainSessionState::Hosting)
		{
			UE_LOG(LogTemp, Display, TEXT("[S2RoomTest] HOST_LISTENING"));
			Enter(EStage::HostWaitClients, 90.f);
		}
		break;
	}

	case EStage::HostWaitClients:
	{
		if (Session->GetMemberCount() != 4)
		{
			return;
		}
		Enter(EStage::HostVerifyFour, 10.f);
		break;
	}

	case EStage::HostVerifyFour:
	{
		if (Now - StageStart < 0.5)
		{
			return;
		}
		Check(Session->GetMemberCount() == 4, FString::Printf(TEXT("3 个客户端加入后成员数为 4（实际 %d）"), Session->GetMemberCount()));
		bool bHostFlag = false;
		Check(HasMemberWithProfile(HostProfile, &bHostFlag) && bHostFlag, TEXT("4 人列表含房主 Test_S2RH 且标记房主"));
		bool bAllClientOk = true;
		for (const TCHAR* CP : ClientProfiles)
		{
			bool bFlag = true;
			if (!HasMemberWithProfile(CP, &bFlag) || bFlag)
			{
				bAllClientOk = false;
			}
		}
		Check(bAllClientOk, TEXT("4 人列表含 Test_S2RC1/2/3 且均非房主"));
		Check(!HasMemberWithProfile(TEXT("Test_S2RC5")), TEXT("4 人列表尚无第 5 人 Test_S2RC5"));
		UE_LOG(LogTemp, Display, TEXT("[S2RoomTest] HOST_FULL_FOUR_OK"));
		Enter(EStage::HostWaitFifth, 60.f);
		break;
	}

	case EStage::HostWaitFifth:
	{
		// 第 5 个无头客户端从启动到发起连接约需 13s；给足 40s 窗口后再结束队伍
		if (Now - StageStart < 40.0)
		{
			return;
		}
		Check(Session->GetMemberCount() == 4, FString::Printf(TEXT("第 5 人尝试加入后原 4 人会话仍为 4 人（实际 %d）"), Session->GetMemberCount()));
		Check(!HasMemberWithProfile(TEXT("Test_S2RC5")), TEXT("第 5 人未进入成员列表（无残留 PlayerState）"));
		UE_LOG(LogTemp, Display, TEXT("[S2RoomTest] HOST_FULL_VALID_4_OK"));
		Check(Session->EndTeam(), TEXT("房主在 4 人满员后结束队伍"));
		UE_LOG(LogTemp, Display, TEXT("[S2RoomTest] HOST_FULL_END_ISSUED"));
		Enter(EStage::HostWaitEndDone, 30.f);
		break;
	}

	case EStage::HostWaitEndDone:
	{
		if (Session->GetState() != ETrainSessionState::PersonalWorld || Session->GetMemberCount() != 1)
		{
			return;
		}
		Check(Session->GetBannerText().Contains(TEXT("结束队伍")) || Session->GetStatusMessage().Contains(TEXT("结束队伍")), TEXT("房主结束满员队伍后回到个人世界并提示"));
		UE_LOG(LogTemp, Display, TEXT("[S2RoomTest] HOST_FULL_END_OK"));
		Finish();
		break;
	}

	default:
		break;
	}
}

void UTrainS2RoomTestSubsystem::TickClient(const FString& OwnProfile)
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
	const FString HostProfile = TEXT("Test_S2RH");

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
		Check(OwnProfile.StartsWith(TEXT("Test_S2RC")) && OwnProfile != TEXT("Test_S2RC5"), FString::Printf(TEXT("客户端档案为 Test_S2RC1/2/3（实际：%s）"), *OwnProfile));
		Enter(EStage::ClientJoinLoop, 20.f);
		break;
	}

	case EStage::ClientJoinLoop:
	{
		if (Session->JoinByAddress(Address))
		{
			UE_LOG(LogTemp, Display, TEXT("[S2RoomTest] CLIENT (%s) 请求加入 %s"), *OwnProfile, *Address);
			Enter(EStage::ClientWaitConnected, 60.f);
		}
		else if (Now - StageStart > 15.0)
		{
			Check(false, FString::Printf(TEXT("JoinByAddress(%s) 返回 false（%s）"), *Address, *Session->GetStatusMessage()));
			Finish();
		}
		break;
	}

	case EStage::ClientWaitConnected:
	{
		if (Session->GetState() != ETrainSessionState::ConnectedClient || Session->GetMemberCount() != 4 || !HasMemberWithProfile(OwnProfile))
		{
			return;
		}
		Enter(EStage::ClientCheckFull, 10.f);
		break;
	}

	case EStage::ClientCheckFull:
	{
		if (Now - StageStart < 0.5)
		{
			return;
		}
		Check(Session->IsConnectedClient(), TEXT("满员客户端状态为 ConnectedClient"));
		Check(Session->GetMemberCount() == 4, FString::Printf(TEXT("满员客户端看到成员数 4/4（实际 %d）"), Session->GetMemberCount()));
		bool bHostFlag = false;
		bool bSelfFlag = true;
		Check(HasMemberWithProfile(HostProfile, &bHostFlag) && bHostFlag, TEXT("满员客户端看到房主带标记"));
		Check(HasMemberWithProfile(OwnProfile, &bSelfFlag) && !bSelfFlag, TEXT("满员客户端看到自己且非房主"));
		UE_LOG(LogTemp, Display, TEXT("[S2RoomTest] CLIENT_FULL_JOINED_OK %s"), *OwnProfile);
		Enter(EStage::ClientWaitHostEnd, 90.f);
		break;
	}

	case EStage::ClientWaitHostEnd:
	{
		if (Session->GetState() == ETrainSessionState::PersonalWorld && !Session->IsInTeam())
		{
			Enter(EStage::ClientCheckHostEnd, 5.f);
		}
		break;
	}

	case EStage::ClientCheckHostEnd:
	{
		if (Now - StageStart < 0.2)
		{
			return;
		}
		Check(Session->GetState() == ETrainSessionState::PersonalWorld && Session->GetMemberCount() == 1, TEXT("房主结束队伍后满员客户端回到个人世界"));
		Check(Session->GetBannerText().Contains(TEXT("房主")) || Session->GetStatusMessage().Contains(TEXT("房主")), FString::Printf(TEXT("满员客户端回个人世界提示含“房主”（横幅：%s）"), *Session->GetBannerText()));
		UE_LOG(LogTemp, Display, TEXT("[S2RoomTest] CLIENT_FULL_END_OK %s"), *OwnProfile);
		Finish();
		break;
	}

	default:
		break;
	}
}

void UTrainS2RoomTestSubsystem::TickRejected()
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

	switch (Stage)
	{
	case EStage::Start:
		Enter(EStage::RejWaitPersonal, 30.f);
		break;

	case EStage::RejWaitPersonal:
	{
		if (Session->GetState() != ETrainSessionState::PersonalWorld || Session->GetMemberCount() < 1 || !PC || !PC->GetPawn())
		{
			return;
		}
		Check(GetOwnProfile() == TEXT("Test_S2RC5"), FString::Printf(TEXT("第 5 人档案为 Test_S2RC5（实际：%s）"), *GetOwnProfile()));
		Enter(EStage::RejJoin, 20.f);
		break;
	}

	case EStage::RejJoin:
	{
		if (Now - StageStart < 1.0)
		{
			return;
		}
		if (Session->JoinByAddress(Address))
		{
			UE_LOG(LogTemp, Display, TEXT("[S2RoomTest] CLIENT_FULL_JOIN_REQUESTED Test_S2RC5"));
			Enter(EStage::RejWaitReject, 25.f);
		}
		else if (Now - StageStart > 15.0)
		{
			Check(false, FString::Printf(TEXT("第 5 人 JoinByAddress 返回 false（%s）"), *Session->GetStatusMessage()));
			Finish();
		}
		break;
	}

	case EStage::RejWaitReject:
	{
		const FString Status = Session->GetStatusMessage();
		const FString Banner = Session->GetBannerText();
		if (Status.Contains(TEXT("队伍已满")) || Banner.Contains(TEXT("队伍已满")))
		{
			UE_LOG(LogTemp, Display, TEXT("[S2RoomTest] CLIENT_FULL_REJECT_SEEN status=%s banner=%s"), *Status, *Banner);
			Enter(EStage::RejCheck, 5.f);
		}
		else if (Session->GetState() == ETrainSessionState::PersonalWorld && !Session->IsInTeam() && Now - StageStart > 5.0)
		{
			Check(false, FString::Printf(TEXT("第 5 人返回个人世界但未看到队伍已满提示（状态：%s）"), *Status));
			Finish();
		}
		break;
	}

	case EStage::RejCheck:
	{
		if (Now - StageStart < 0.5)
		{
			return;
		}
		Check(Session->GetState() == ETrainSessionState::PersonalWorld && !Session->IsInTeam(), TEXT("第 5 人被拒绝后留在/回到个人世界"));
		Check(Session->GetMemberCount() == 1, FString::Printf(TEXT("第 5 人本地无残留成员（成员数 %d）"), Session->GetMemberCount()));
		const bool bMsgOk = Session->GetStatusMessage().Contains(TEXT("队伍已满")) || Session->GetBannerText().Contains(TEXT("队伍已满"));
		Check(bMsgOk, FString::Printf(TEXT("第 5 人看到可读提示“队伍已满（4/4）”（状态：%s；横幅：%s）"), *Session->GetStatusMessage(), *Session->GetBannerText()));
		UE_LOG(LogTemp, Display, TEXT("[S2RoomTest] CLIENT_FULL_REJECTED_OK"));
		Finish();
		break;
	}

	default:
		break;
	}
}

void UTrainS2RoomTestSubsystem::TickHostKill()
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

	switch (Stage)
	{
	case EStage::Start:
		Enter(EStage::HKWaitPersonal, 30.f);
		break;

	case EStage::HKWaitPersonal:
	{
		if (Session->GetState() != ETrainSessionState::PersonalWorld || Session->GetMemberCount() < 1 || !PC || !PC->GetPawn())
		{
			return;
		}
		Check(GetOwnProfile() == TEXT("Test_S2KH"), FString::Printf(TEXT("强杀测试房主档案为 Test_S2KH（实际：%s）"), *GetOwnProfile()));
		const FVector EntranceLoc = Session->GetEntranceLocation();
		PC->GetPawn()->SetActorLocation(EntranceLoc + FVector(0.f, 0.f, 100.f), false, nullptr, ETeleportType::TeleportPhysics);
		PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::F, IE_Pressed, 1.f));
		Enter(EStage::HKReleaseF, 5.f);
		break;
	}

	case EStage::HKReleaseF:
	{
		if (Now - StageStart < 0.1)
		{
			return;
		}
		if (PC)
		{
			PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::F, IE_Released, 0.f));
		}
		Enter(EStage::HKWaitHosting, 25.f);
		break;
	}

	case EStage::HKWaitHosting:
	{
		if (Session->GetState() == ETrainSessionState::Hosting)
		{
			UE_LOG(LogTemp, Display, TEXT("[S2RoomTest] HOST_LISTENING"));
			Enter(EStage::HKWaitClient, 90.f);
		}
		break;
	}

	case EStage::HKWaitClient:
	{
		if (Session->GetMemberCount() == 2 && HasMemberWithProfile(TEXT("Test_S2KC1")))
		{
			UE_LOG(LogTemp, Display, TEXT("[S2RoomTest] HOST_KILL_READY"));
			Enter(EStage::HKReady, 120.f);
		}
		break;
	}

	case EStage::HKReady:
	{
		// 等待脚本强杀进程；若超时则失败。
		break;
	}

	default:
		break;
	}
}

void UTrainS2RoomTestSubsystem::TickClientKill()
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

	switch (Stage)
	{
	case EStage::Start:
		Enter(EStage::CKWaitPersonal, 30.f);
		break;

	case EStage::CKWaitPersonal:
	{
		if (Session->GetState() != ETrainSessionState::PersonalWorld || Session->GetMemberCount() < 1 || !PC || !PC->GetPawn())
		{
			return;
		}
		Check(GetOwnProfile() == TEXT("Test_S2KC1"), FString::Printf(TEXT("强杀测试客户端档案为 Test_S2KC1（实际：%s）"), *GetOwnProfile()));
		Enter(EStage::CKJoinLoop, 20.f);
		break;
	}

	case EStage::CKJoinLoop:
	{
		if (Session->JoinByAddress(Address))
		{
			UE_LOG(LogTemp, Display, TEXT("[S2RoomTest] CLIENT_KILL_JOIN_REQUESTED %s"), *Address);
			Enter(EStage::CKWaitConnected, 60.f);
		}
		else if (Now - StageStart > 15.0)
		{
			Check(false, FString::Printf(TEXT("强杀测试客户端 JoinByAddress 返回 false（%s）"), *Session->GetStatusMessage()));
			Finish();
		}
		break;
	}

	case EStage::CKWaitConnected:
	{
		if (Session->GetState() == ETrainSessionState::ConnectedClient && Session->GetMemberCount() == 2 && HasMemberWithProfile(TEXT("Test_S2KH")))
		{
			UE_LOG(LogTemp, Display, TEXT("[S2RoomTest] CLIENT_KILL_JOINED"));
			Enter(EStage::CKWaitFailure, 120.f);
		}
		break;
	}

	case EStage::CKWaitFailure:
	{
		const FString Status = Session->GetStatusMessage();
		const FString Banner = Session->GetBannerText();
		if (Status.Contains(TEXT("房主已离开")) || Banner.Contains(TEXT("房主已离开")) || Session->GetState() == ETrainSessionState::PersonalWorld)
		{
			FailureSeenAt = Now;
			UE_LOG(LogTemp, Display, TEXT("[S2RoomTest] CLIENT_KILL_FAILURE_SEEN status=%s banner=%s"), *Status, *Banner);
			Enter(EStage::CKWaitBack, 10.f);
		}
		break;
	}

	case EStage::CKWaitBack:
	{
		if (Session->GetState() == ETrainSessionState::PersonalWorld && !Session->IsInTeam())
		{
			const double Elapsed = Now - FailureSeenAt;
			UE_LOG(LogTemp, Display, TEXT("[S2RoomTest] CLIENT_KILL_BACK elapsed=%.2f"), Elapsed);
			Check(Elapsed <= 2.0, FString::Printf(TEXT("房主进程被强杀后客户端在 2s 内回个人世界（实际 %.2f s）"), Elapsed));
			Check(Session->GetMemberCount() == 1, TEXT("返回个人世界后无残留成员"));
			const bool bBannerOk = Session->GetBannerText().Contains(TEXT("房主")) || Session->GetStatusMessage().Contains(TEXT("房主"));
			Check(bBannerOk, FString::Printf(TEXT("强杀房主后客户端提示含“房主”（横幅：%s；状态：%s）"), *Session->GetBannerText(), *Session->GetStatusMessage()));
			UE_LOG(LogTemp, Display, TEXT("[S2RoomTest] CLIENT_KILL_END_OK"));
			Finish();
		}
		break;
	}

	default:
		break;
	}
}

void UTrainS2RoomTestSubsystem::TickHostBusy()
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

	switch (Stage)
	{
	case EStage::Start:
		Enter(EStage::HBWaitPersonal, 30.f);
		break;

	case EStage::HBWaitPersonal:
	{
		if (Session->GetState() != ETrainSessionState::PersonalWorld || Session->GetMemberCount() < 1 || !PC || !PC->GetPawn())
		{
			return;
		}
		Check(GetOwnProfile() == TEXT("Test_S2HB"), FString::Printf(TEXT("端口占用测试档案为 Test_S2HB（实际：%s）"), *GetOwnProfile()));
		const FVector EntranceLoc = Session->GetEntranceLocation();
		PC->GetPawn()->SetActorLocation(EntranceLoc + FVector(0.f, 0.f, 100.f), false, nullptr, ETeleportType::TeleportPhysics);
		Check(Session->IsPlayerNearEntrance(PC->GetPawn()), TEXT("房主在入口交互范围内（端口占用测试）"));
		PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::F, IE_Pressed, 1.f));
		Enter(EStage::HBReleaseF, 5.f);
		break;
	}

	case EStage::HBReleaseF:
	{
		if (Now - StageStart < 0.1)
		{
			return;
		}
		if (PC)
		{
			PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::F, IE_Released, 0.f));
		}
		UE_LOG(LogTemp, Display, TEXT("[S2RoomTest] HOSTBUSY_F_PRESSED"));
		Enter(EStage::HBWaitFailure, 25.f);
		break;
	}

	case EStage::HBWaitFailure:
	{
		const FString Status = Session->GetStatusMessage();
		const FString Banner = Session->GetBannerText();
		if (Session->GetState() == ETrainSessionState::Hosting)
		{
			Check(false, TEXT("端口被占用时不应进入 Hosting"));
			Finish();
			break;
		}
		if (Status.Contains(TEXT("开启队伍失败")) || Banner.Contains(TEXT("开启队伍失败")))
		{
			UE_LOG(LogTemp, Display, TEXT("[S2RoomTest] HOSTBUSY_FAILURE_SEEN status=%s banner=%s"), *Status, *Banner);
			Check(Session->GetState() == ETrainSessionState::PersonalWorld, TEXT("端口占用失败后留在个人世界"));
			Check(Status.Contains(TEXT("端口")) || Banner.Contains(TEXT("端口")) || Status.Contains(TEXT("监听")) || Banner.Contains(TEXT("监听")), TEXT("端口占用提示可读并提到端口/监听"));
			UE_LOG(LogTemp, Display, TEXT("[S2RoomTest] HOSTBUSY_OK"));
			Finish();
		}
		break;
	}

	default:
		break;
	}
}
