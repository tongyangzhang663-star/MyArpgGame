#include "TrainS3RoomTest.h"

#include "TrainSession.h"
#include "TrainProfile.h"
#include "TrainPlayerState.h"
#include "TrainPlayerController.h"
#include "TrainBaseHero.h"
#include "TrainBaseEnemy.h"
#include "TrainShadowProxy.h"
#include "TrainGameState.h"
#include "TrainCombatLibrary.h"
#include "TrainAbilitySystemComponent.h"
#include "TrainAICompanion.h"

#include "Misc/Paths.h"

#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "InputKeyEventArgs.h"
#include "HAL/PlatformMisc.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/FileHelper.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

void UTrainS3RoomTestSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	FString RoleStr;
	FParse::Value(FCommandLine::Get(), TEXT("TrainS3RoomRole="), RoleStr);
	if (RoleStr.Equals(TEXT("Host"), ESearchCase::IgnoreCase))
	{
		Role = ERole::Host;
	}
	else if (RoleStr.Equals(TEXT("Accepted"), ESearchCase::IgnoreCase))
	{
		Role = ERole::Accepted;
	}
	else if (RoleStr.Equals(TEXT("Rejected"), ESearchCase::IgnoreCase))
	{
		Role = ERole::Rejected;
	}
	else if (RoleStr.Equals(TEXT("TimedOut"), ESearchCase::IgnoreCase))
	{
		Role = ERole::TimedOut;
	}
	else
	{
		Role = ERole::None;
	}

	Address = TEXT("127.0.0.1:7777");
	FParse::Value(FCommandLine::Get(), TEXT("TrainS3RoomAddress="), Address);

	bActive = Role != ERole::None;
	bFinished = false;
	Stage = EStage::Start;
	ActiveStart = FPlatformTime::Seconds();
	StageStart = ActiveStart;
	if (bActive)
	{
		UE_LOG(LogTemp, Display, TEXT("[S3RoomTest] 启动：角色=%s 地址=%s"), *RoleTag(), *Address);
	}
}

void UTrainS3RoomTestSubsystem::Deinitialize()
{
	bActive = false;
	Super::Deinitialize();
}

TStatId UTrainS3RoomTestSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UTrainS3RoomTestSubsystem, STATGROUP_Tickables);
}

FString UTrainS3RoomTestSubsystem::RoleTag() const
{
	switch (Role)
	{
	case ERole::Host: return TEXT("HOST");
	case ERole::Accepted: return TEXT("ACCEPTED");
	case ERole::Rejected: return TEXT("REJECTED");
	case ERole::TimedOut: return TEXT("TIMEDOUT");
	default: return TEXT("NONE");
	}
}

void UTrainS3RoomTestSubsystem::Enter(EStage NewStage, float TimeoutSeconds)
{
	Stage = NewStage;
	StageStart = FPlatformTime::Seconds();
	StageTimeout = TimeoutSeconds;
}

void UTrainS3RoomTestSubsystem::Check(bool bCondition, const FString& What)
{
	if (bCondition)
	{
		++PassCount;
		UE_LOG(LogTemp, Display, TEXT("[S3RoomTest] %s OK: %s"), *RoleTag(), *What);
	}
	else
	{
		++FailCount;
		UE_LOG(LogTemp, Error, TEXT("[S3RoomTest] %s FAIL: %s"), *RoleTag(), *What);
	}
}

void UTrainS3RoomTestSubsystem::Finish()
{
	if (bFinished)
	{
		return;
	}
	bFinished = true;
	const bool bOk = FailCount == 0 && PassCount > 0;
	UE_LOG(LogTemp, Display, TEXT("[S3RoomTest] ===== %s RESULT: %s (pass=%d fail=%d) ====="), *RoleTag(), bOk ? TEXT("PASS") : TEXT("FAIL"), PassCount, FailCount);
	FPlatformMisc::RequestExitWithStatus(false, bOk ? 0 : 1);
}

FString UTrainS3RoomTestSubsystem::GetOwnProfile() const
{
	if (const UGameInstance* GI = GetGameInstance())
	{
		if (const UTrainProfileSubsystem* Profile = GI->GetSubsystem<UTrainProfileSubsystem>())
		{
			return Profile->GetProfileId();
		}
	}
	return FString();
}

ATrainPlayerController* UTrainS3RoomTestSubsystem::GetLocalPC() const
{
	const UWorld* World = GetWorld();
	return World ? Cast<ATrainPlayerController>(World->GetFirstPlayerController()) : nullptr;
}

APlayerController* UTrainS3RoomTestSubsystem::FindPlayerControllerByProfile(const FString& ProfileId) const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		if (const ATrainPlayerState* PS = PC ? Cast<ATrainPlayerState>(PC->PlayerState) : nullptr)
		{
			if (PS->GetProfileId() == ProfileId)
			{
				return PC;
			}
		}
	}
	return nullptr;
}

bool UTrainS3RoomTestSubsystem::HasMemberWithProfile(const FString& ProfileId, bool* bOutIsHost) const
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

bool UTrainS3RoomTestSubsystem::HasShadowPawn(const FString& ProfileId) const
{
	const APlayerController* PC = FindPlayerControllerByProfile(ProfileId);
	return PC && Cast<ATrainShadowProxy>(PC->GetPawn()) != nullptr;
}

bool UTrainS3RoomTestSubsystem::ReadProfileWorldProgress(const FString& ProfileId, int32& OutLevel, int32& OutKills, int32& OutDamage) const
{
	FString Content;
	const FString FilePath = FPaths::Combine(UTrainProfileSubsystem::GetProfilesDirectory(), ProfileId + TEXT(".json"));
	if (!FFileHelper::LoadFileToString(Content, *FilePath))
	{
		return false;
	}
	TSharedPtr<FJsonObject> Root;
	const TSharedRef<TJsonReader<TCHAR>> Reader = TJsonReaderFactory<TCHAR>::Create(Content);
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
	{
		return false;
	}
	const TSharedPtr<FJsonObject>* ProgressPtr = nullptr;
	if (!Root->TryGetObjectField(TEXT("worldProgress"), ProgressPtr) || !ProgressPtr || !ProgressPtr->IsValid())
	{
		return false;
	}
	double Num = 0.0;
	OutLevel = 1;
	OutKills = 0;
	OutDamage = 0;
	if ((*ProgressPtr)->TryGetNumberField(TEXT("level"), Num)) { OutLevel = static_cast<int32>(Num); }
	if ((*ProgressPtr)->TryGetNumberField(TEXT("dummyKills"), Num)) { OutKills = static_cast<int32>(Num); }
	if ((*ProgressPtr)->TryGetNumberField(TEXT("totalDamage"), Num)) { OutDamage = static_cast<int32>(Num); }
	return true;
}

void UTrainS3RoomTestSubsystem::Tick(float DeltaTime)
{
	if (!bActive || bFinished)
	{
		return;
	}
	const double Now = FPlatformTime::Seconds();
	if (Now - ActiveStart > 300.0)
	{
		Check(false, TEXT("S3 联机测试总超时 300 s"));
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
	case ERole::Accepted: TickAccepted(); break;
	case ERole::Rejected: TickRejected(); break;
	case ERole::TimedOut: TickTimedOut(); break;
	default: break;
	}
}

void UTrainS3RoomTestSubsystem::TickHost()
{
	UGameInstance* GI = GetGameInstance();
	UWorld* World = GetWorld();
	UTrainSessionSubsystem* Session = GI ? GI->GetSubsystem<UTrainSessionSubsystem>() : nullptr;
	ATrainPlayerController* PC = GetLocalPC();
	ATrainGameState* GS = World ? World->GetGameState<ATrainGameState>() : nullptr;
	if (!Session || !World)
	{
		return;
	}
	const double Now = FPlatformTime::Seconds();
	const FString HostProfile = TEXT("Test_S3RH");
	const FString AcceptedProfile = TEXT("Test_S3RC1");

	auto FindApplicantSlot = [Session](const FString& ProfileId) -> int32
	{
		TArray<FTrainApplicantInfo> Infos;
		Session->GetApplicantInfos(Infos);
		for (const FTrainApplicantInfo& Info : Infos)
		{
			if (Info.ProfileId == ProfileId)
			{
				return Info.PlayerSlot;
			}
		}
		return -1;
	};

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
		FString FillErr;
		Check(Session->SetAIFillEnabled(true, FillErr), FString::Printf(TEXT("房主开启 AI 自动补位（%s）"), *FillErr));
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
			UE_LOG(LogTemp, Display, TEXT("[S3RoomTest] HOST_LISTENING"));
			Enter(EStage::HostWaitAI, 30.f);
		}
		break;
	}

	case EStage::HostWaitAI:
	{
		TArray<FTrainAICompanionInfo> AIs;
		Session->GetAICompanionInfos(AIs);
		if (AIs.Num() != 3)
		{
			return;
		}
		Check(AIs.Num() == 3, FString::Printf(TEXT("开启 AI 自动补位后建房自动补满 3 名 AI（实际 %d）"), AIs.Num()));
		Check(Session->GetMemberCount() == 1 && GS && GS->GetAICompanions().Num() == 3, TEXT("AI 不计入真人成员数（成员 1 + AI 3）"));
		UE_LOG(LogTemp, Display, TEXT("[S3RoomTest] HOST_AI_FILLED_OK"));
		Enter(EStage::HostWaitApplicant1, 120.f);
		break;
	}

	case EStage::HostWaitApplicant1:
	{
		const int32 Slot = FindApplicantSlot(AcceptedProfile);
		if (Slot < 0)
		{
			ApplicantSeenAt = 0.0;
			return;
		}
		// 等人申请人的客户端完成进入世界并收到初始复制（模拟真实玩家看到申请后操作），再接受。
		if (ApplicantSeenAt <= 0.0)
		{
			ApplicantSeenAt = Now;
			return;
		}
		if (Now - ApplicantSeenAt < 0.8)
		{
			return;
		}
		ApplicantSeenAt = 0.0;
		Check(HasShadowPawn(AcceptedProfile), TEXT("申请人先以虚影代理进入房主世界"));
		Check(Session->GetMemberCount() == 1, FString::Printf(TEXT("虚影申请不计入队伍成员（实际 %d）"), Session->GetMemberCount()));
		UE_LOG(LogTemp, Display, TEXT("[S3RoomTest] HOST_APPLICANT_SEEN %s"), *AcceptedProfile);
		Check(Session->AcceptApplicant(Slot), TEXT("房主接受入队申请"));
		Enter(EStage::HostWaitAcceptedDone, 15.f);
		break;
	}

	case EStage::HostWaitAcceptedDone:
	{
		if (Now - StageStart < 0.4)
		{
			return;
		}
		TArray<FTrainApplicantInfo> Infos;
		Session->GetApplicantInfos(Infos);
		if (Infos.Num() != 0 || Session->GetMemberCount() != 2)
		{
			return;
		}
		Check(HasMemberWithProfile(AcceptedProfile), TEXT("接受后申请人成为实体队员"));
		Check(!HasShadowPawn(AcceptedProfile) && Cast<ATrainBaseHero>(FindPlayerControllerByProfile(AcceptedProfile) ? FindPlayerControllerByProfile(AcceptedProfile)->GetPawn() : nullptr) != nullptr, TEXT("接受后虚影替换为 ATrainBaseHero 实体"));
		Check(GS && GS->GetAICompanions().Num() == 2, FString::Printf(TEXT("真人入队后自动移除 1 名 AI（剩余 AI %d）"), GS ? GS->GetAICompanions().Num() : -1));
		const FString Banner = Session->GetBannerText() + TEXT("|") + Session->GetStatusMessage();
		Check(Banner.Contains(TEXT("AI")) || Banner.Contains(TEXT("移除")), FString::Printf(TEXT("自动移除 AI 后有可读提示（%s）"), *Banner));
		UE_LOG(LogTemp, Display, TEXT("[S3RoomTest] HOST_ACCEPTED_OK"));
		Enter(EStage::HostWaitDamage, 60.f);
		break;
	}

	case EStage::HostWaitDamage:
	{
		if (!GS)
		{
			return;
		}
		// 客户端不能通过 SetActorLocation 让服务器采纳位置；由服务器把已接受的客户端英雄放到假人旁，
		// 保证客户端 Server RPC 普攻时目标在锁敌与攻击范围内。
		ATrainPlayerController* AcceptedPC = Cast<ATrainPlayerController>(FindPlayerControllerByProfile(AcceptedProfile));
		ATrainBaseHero* AcceptedHero = AcceptedPC ? Cast<ATrainBaseHero>(AcceptedPC->GetPawn()) : nullptr;
		if (!bAcceptedHeroPlaced && AcceptedHero)
		{
			ATrainBaseEnemy* Dummy = nullptr;
			for (ATrainBaseEnemy* Enemy : GS->GetEnemies())
			{
				if (IsValid(Enemy) && Enemy->IsAlive())
				{
					Dummy = Enemy;
					break;
				}
			}
			if (Dummy)
			{
				AcceptedHero->SetActorLocation(Dummy->GetActorLocation() + FVector(-150.f, 0.f, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
				bAcceptedHeroPlaced = true;
			}
		}
		if (GS->GetSharedWorldProgress().TotalDamage < 100)
		{
			return;
		}
		Check(GS->GetSharedWorldProgress().TotalDamage >= 100, FString::Printf(TEXT("客户端普攻伤害计入房主共享进度（totalDamage=%d）"), GS->GetSharedWorldProgress().TotalDamage));
		// 房主击败假人（验证 dummyKills 计入与跨客户端复制）
		ATrainBaseHero* HostHero = PC ? Cast<ATrainBaseHero>(PC->GetPawn()) : nullptr;
		ATrainBaseEnemy* Dummy = nullptr;
		for (ATrainBaseEnemy* Enemy : GS->GetEnemies())
		{
			if (IsValid(Enemy) && Enemy->IsAlive())
			{
				Dummy = Enemy;
				break;
			}
		}
		if (HostHero && Dummy)
		{
			UTrainCombatLibrary::ApplyDamage(HostHero->GetTrainASC(), Dummy->GetTrainASC(), 20000.f, FGameplayTag());
		}
		Enter(EStage::HostWaitDummyKill, 15.f);
		break;
	}

	case EStage::HostWaitDummyKill:
	{
		if (!GS || GS->GetSharedWorldProgress().DummyKills < 1)
		{
			return;
		}
		Check(GS->GetSharedWorldProgress().DummyKills >= 1, FString::Printf(TEXT("假人被击败计入 dummyKills（%d）"), GS->GetSharedWorldProgress().DummyKills));
		UE_LOG(LogTemp, Display, TEXT("[S3RoomTest] HOST_PROGRESS_OK"));
		Enter(EStage::HostWaitApplicant2, 90.f);
		break;
	}

	case EStage::HostWaitApplicant2:
	{
		const int32 Slot = FindApplicantSlot(TEXT("Test_S3RC2"));
		if (Slot < 0)
		{
			ApplicantSeenAt = 0.0;
			return;
		}
		if (ApplicantSeenAt <= 0.0)
		{
			ApplicantSeenAt = Now;
		}
		// 等客户端先看到“虚影申请等待接受”状态，再执行拒绝（客户端 PlayerState 复制可能晚于入场约 0.6s）。
		if (Now - ApplicantSeenAt < 1.5)
		{
			return;
		}
		ApplicantSeenAt = 0.0;
		Check(Session->RejectApplicant(Slot), TEXT("房主拒绝入队申请"));
		Enter(EStage::HostWaitRejectedDone, 15.f);
		break;
	}

	case EStage::HostWaitRejectedDone:
	{
		if (Now - StageStart < 0.5)
		{
			return;
		}
		TArray<FTrainApplicantInfo> Infos;
		Session->GetApplicantInfos(Infos);
		if (Infos.Num() != 0)
		{
			return;
		}
		Check(Session->GetMemberCount() == 2 && HasMemberWithProfile(HostProfile) && HasMemberWithProfile(AcceptedProfile), TEXT("拒绝申请后原队伍不受影响"));
		UE_LOG(LogTemp, Display, TEXT("[S3RoomTest] HOST_REJECTED_OK"));
		Enter(EStage::HostWaitApplicant3, 90.f);
		break;
	}

	case EStage::HostWaitApplicant3:
	{
		const int32 Slot = FindApplicantSlot(TEXT("Test_S3RC3"));
		if (Slot < 0)
		{
			return;
		}
		ApplicantSeenAt = Now;
		UE_LOG(LogTemp, Display, TEXT("[S3RoomTest] HOST_APPLICANT3_SEEN"));
		Enter(EStage::HostWaitTimeoutDone, 20.f);
		break;
	}

	case EStage::HostWaitTimeoutDone:
	{
		TArray<FTrainApplicantInfo> Infos;
		Session->GetApplicantInfos(Infos);
		bool bTimedOutApplicant = false;
		for (const FTrainApplicantInfo& Info : Infos)
		{
			if (Info.ProfileId == TEXT("Test_S3RC3"))
			{
				bTimedOutApplicant = true;
			}
		}
		if (bTimedOutApplicant)
		{
			return;
		}
		const double Waited = Now - ApplicantSeenAt;
		Check(Waited >= 8.0 && Waited <= 16.0, FString::Printf(TEXT("入队申请 10 秒超时自动拒绝（等待 %.1f s）"), Waited));
		Check(Session->GetMemberCount() == 2, TEXT("超时申请不影响原队伍"));
		UE_LOG(LogTemp, Display, TEXT("[S3RoomTest] HOST_TIMEOUT_OK"));
		Enter(EStage::HostWaitBeforeEnd, 5.f);
		break;
	}

	case EStage::HostWaitBeforeEnd:
	{
		// 让超时客户端先收到“入队申请超时”通知并回个人世界，再结束队伍，避免两条返回提示互相覆盖。
		if (Now - StageStart < 1.8)
		{
			return;
		}
		Check(Session->EndTeam(), TEXT("房主结束队伍"));
		Enter(EStage::HostWaitEndDone, 30.f);
		break;
	}

	case EStage::HostWaitEndDone:
	{
		if (Session->GetState() != ETrainSessionState::PersonalWorld || Session->GetMemberCount() != 1)
		{
			return;
		}
		Check(Session->GetBannerText().Contains(TEXT("结束队伍")) || Session->GetStatusMessage().Contains(TEXT("结束队伍")), TEXT("房主结束队伍后回到个人世界并提示"));
		int32 Lv = 0, Kills = 0, Damage = 0;
		Check(ReadProfileWorldProgress(HostProfile, Lv, Kills, Damage), TEXT("房主档案 worldProgress 可读"));
		Check(Lv >= 1 && Kills >= 1 && Damage >= 100, FString::Printf(TEXT("房主档案落盘共享进度（Lv.%d 击败 %d 伤害 %d）"), Lv, Kills, Damage));
		int32 CLv = 0, CKills = 0, CDamage = 0;
		const bool bClientRead = ReadProfileWorldProgress(AcceptedProfile, CLv, CKills, CDamage);
		Check(bClientRead && CLv == 1 && CKills == 0 && CDamage == 0, FString::Printf(TEXT("客户端档案进度未被房主世界改写（Lv.%d 击败 %d 伤害 %d）"), CLv, CKills, CDamage));
		UE_LOG(LogTemp, Display, TEXT("[S3RoomTest] HOST_END_OK"));
		Finish();
		break;
	}

	default:
		break;
	}
}

void UTrainS3RoomTestSubsystem::TickAccepted()
{
	UGameInstance* GI = GetGameInstance();
	UWorld* World = GetWorld();
	UTrainSessionSubsystem* Session = GI ? GI->GetSubsystem<UTrainSessionSubsystem>() : nullptr;
	ATrainPlayerController* PC = GetLocalPC();
	if (!Session || !World)
	{
		return;
	}
	const double Now = FPlatformTime::Seconds();
	const FString OwnProfile = GetOwnProfile();

	switch (Stage)
	{
	case EStage::Start:
		Enter(EStage::WaitPersonal, 30.f);
		break;

	case EStage::WaitPersonal:
	case EStage::WaitPersonalAfterAccept:
	{
		if (Session->GetState() != ETrainSessionState::PersonalWorld || Session->GetMemberCount() < 1 || !PC || !PC->GetPawn())
		{
			return;
		}
		if (Stage == EStage::WaitPersonal)
		{
			Check(OwnProfile == TEXT("Test_S3RC1"), FString::Printf(TEXT("客户端档案为 Test_S3RC1（实际：%s）"), *OwnProfile));
			Enter(EStage::JoinLoop, 30.f);
		}
		else
		{
			if (Now - StageStart < 0.3)
			{
				return;
			}
			Check(Session->GetState() == ETrainSessionState::PersonalWorld && Session->GetMemberCount() == 1, TEXT("房主结束队伍后客户端回到个人世界"));
			const FString Banner = Session->GetBannerText() + TEXT("|") + Session->GetStatusMessage();
			Check(Banner.Contains(TEXT("房主")), FString::Printf(TEXT("客户端回个人世界提示含“房主”（%s）"), *Banner));
			int32 Lv = 0, Kills = 0, Damage = 0;
			const bool bRead = ReadProfileWorldProgress(OwnProfile, Lv, Kills, Damage);
			Check(bRead && Lv == 1 && Kills == 0 && Damage == 0, FString::Printf(TEXT("客户端自己的档案进度未变（Lv.%d 击败 %d 伤害 %d）"), Lv, Kills, Damage));
			UE_LOG(LogTemp, Display, TEXT("[S3RoomTest] ACCEPTED_END_OK"));
			Finish();
		}
		break;
	}

	case EStage::JoinLoop:
	{
		if (Session->JoinByAddress(Address))
		{
			UE_LOG(LogTemp, Display, TEXT("[S3RoomTest] ACCEPT_CLIENT_REQUEST_JOIN %s"), *OwnProfile);
			Enter(EStage::WaitApplicantSeen, 60.f);
		}
		else if (Now - StageStart > 25.0)
		{
			Check(false, FString::Printf(TEXT("JoinByAddress(%s) 返回 false（%s）"), *Address, *Session->GetStatusMessage()));
			Finish();
		}
		break;
	}

	case EStage::WaitApplicantSeen:
	{
		if (Session->GetState() != ETrainSessionState::ConnectedClient)
		{
			return;
		}
		if (!Session->IsLocalApplicant())
		{
			return;
		}
		// 等房主 PlayerState 复制到本客户端再断言成员列表只有房主。
		if (!HasMemberWithProfile(TEXT("Test_S3RH")))
		{
			return;
		}
		Check(Session->GetLocalApplicantRemaining() > 0.f && Session->GetLocalApplicantRemaining() <= 10.f, FString::Printf(TEXT("客户端看到自己是虚影申请且倒计时 10s 内（%.1f s）"), Session->GetLocalApplicantRemaining()));
		Check(Session->GetMemberCount() == 1 && !HasMemberWithProfile(OwnProfile), TEXT("虚影申请期间不计入成员列表"));
		UE_LOG(LogTemp, Display, TEXT("[S3RoomTest] ACCEPT_CLIENT_APPLICANT_SEEN"));
		Enter(EStage::WaitAccepted, 60.f);
		break;
	}

	case EStage::WaitAccepted:
	{
		if (Session->IsLocalApplicant() || Session->GetMemberCount() < 2 || !HasMemberWithProfile(OwnProfile))
		{
			return;
		}
		Check(Session->IsConnectedClient() && HasMemberWithProfile(OwnProfile), TEXT("被接受后客户端成为队伍成员"));
		TArray<FTrainSessionMember> Members;
		Session->GetMembers(Members);
		bool bHostFlag = false;
		Check(HasMemberWithProfile(TEXT("Test_S3RH"), &bHostFlag) && bHostFlag, TEXT("成员列表含房主标记"));
		TArray<FTrainAICompanionInfo> AIs;
		Session->GetAICompanionInfos(AIs);
		Check(AIs.Num() == 2, FString::Printf(TEXT("客户端看到剩余 AI 数量为 2（实际 %d）"), AIs.Num()));
		UE_LOG(LogTemp, Display, TEXT("[S3RoomTest] ACCEPT_CLIENT_JOINED_OK"));
		Enter(EStage::WaitAttackReady, 5.f);
		break;
	}

	case EStage::WaitAttackReady:
	{
		if (Now - StageStart < 0.5)
		{
			return;
		}
		SendBasicAttackAsClient();
		Enter(EStage::WaitProgress, 30.f);
		break;
	}

	case EStage::WaitProgress:
	{
		const ATrainGameState* GS = World->GetGameState<ATrainGameState>();
		if (GS && GS->GetSharedWorldProgress().TotalDamage >= 100)
		{
			Check(true, FString::Printf(TEXT("客户端普攻伤害计入共享进度并可查询（totalDamage=%d）"), GS->GetSharedWorldProgress().TotalDamage));
			UE_LOG(LogTemp, Display, TEXT("[S3RoomTest] ACCEPT_CLIENT_PROGRESS_OK"));
			Enter(EStage::WaitHostEnd, 120.f);
			return;
		}
		// 每 0.8s 重试一次普攻（首次可能因目标/冷却未就绪）
		if (Now - LastAttackSentAt >= 0.8)
		{
			SendBasicAttackAsClient();
		}
		break;
	}

	case EStage::WaitHostEnd:
	{
		if (Session->GetState() == ETrainSessionState::PersonalWorld && !Session->IsInTeam())
		{
			Enter(EStage::WaitPersonalAfterAccept, 5.f);
		}
		break;
	}

	default:
		break;
	}
}

void UTrainS3RoomTestSubsystem::SendBasicAttackAsClient()
{
	UWorld* World = GetWorld();
	ATrainPlayerController* PC = GetLocalPC();
	ATrainBaseHero* Hero = PC ? Cast<ATrainBaseHero>(PC->GetPawn()) : nullptr;
	const ATrainGameState* GS = World ? World->GetGameState<ATrainGameState>() : nullptr;
	if (!Hero || Hero->IsDead() || !GS)
	{
		return;
	}
	ATrainBaseEnemy* Dummy = nullptr;
	for (ATrainBaseEnemy* Enemy : GS->GetEnemies())
	{
		if (IsValid(Enemy) && Enemy->IsAlive())
		{
			Dummy = Enemy;
			break;
		}
	}
	if (!Dummy)
	{
		return;
	}
	// 位置由服务器在 HostWaitDamage 中把本客户端英雄摆到假人旁（服务器权威），这里只发 Server RPC 普攻。
	Hero->ServerTryBasicAttack();
	LastAttackSentAt = FPlatformTime::Seconds();
	if (!bAttackLogged)
	{
		bAttackLogged = true;
		UE_LOG(LogTemp, Display, TEXT("[S3RoomTest] ACCEPT_CLIENT_ATTACK_SENT"));
	}
}

void UTrainS3RoomTestSubsystem::TickRejected()
{
	UGameInstance* GI = GetGameInstance();
	UWorld* World = GetWorld();
	UTrainSessionSubsystem* Session = GI ? GI->GetSubsystem<UTrainSessionSubsystem>() : nullptr;
	ATrainPlayerController* PC = GetLocalPC();
	if (!Session || !World)
	{
		return;
	}
	const double Now = FPlatformTime::Seconds();
	const FString OwnProfile = GetOwnProfile();

	switch (Stage)
	{
	case EStage::Start:
		Enter(EStage::WaitPersonal, 30.f);
		break;
	case EStage::WaitPersonal:
		if (Session->GetState() != ETrainSessionState::PersonalWorld || Session->GetMemberCount() < 1 || !PC || !PC->GetPawn())
		{
			return;
		}
		Check(OwnProfile == TEXT("Test_S3RC2"), FString::Printf(TEXT("被拒客户端档案为 Test_S3RC2（实际：%s）"), *OwnProfile));
		Enter(EStage::JoinLoop, 30.f);
		break;
	case EStage::JoinLoop:
		if (Session->JoinByAddress(Address))
		{
			UE_LOG(LogTemp, Display, TEXT("[S3RoomTest] REJECT_CLIENT_REQUEST_JOIN"));
			Enter(EStage::WaitApplicantSeen, 60.f);
		}
		else if (Now - StageStart > 25.0)
		{
			Check(false, FString::Printf(TEXT("JoinByAddress(%s) 返回 false（%s）"), *Address, *Session->GetStatusMessage()));
			Finish();
		}
		break;
	case EStage::WaitApplicantSeen:
		if (Session->GetState() == ETrainSessionState::ConnectedClient && Session->IsLocalApplicant())
		{
			UE_LOG(LogTemp, Display, TEXT("[S3RoomTest] REJECT_CLIENT_APPLICANT_SEEN"));
			Enter(EStage::WaitReturned, 60.f);
		}
		break;
	case EStage::WaitReturned:
		if (Session->GetState() == ETrainSessionState::PersonalWorld && !Session->IsLocalApplicant() && !Session->IsInTeam())
		{
			Enter(EStage::WaitPersonalAfterReturn, 5.f);
		}
		break;
	case EStage::WaitPersonalAfterReturn:
		if (Now - StageStart < 0.2)
		{
			return;
		}
		Check(Session->GetState() == ETrainSessionState::PersonalWorld && Session->GetMemberCount() == 1, TEXT("被拒后客户端回到个人世界"));
		{
			const FString Banner = Session->GetBannerText() + TEXT("|") + Session->GetStatusMessage();
			Check(Banner.Contains(TEXT("拒绝")), FString::Printf(TEXT("被拒客户端看到可读提示（%s）"), *Banner));
		}
		UE_LOG(LogTemp, Display, TEXT("[S3RoomTest] REJECT_CLIENT_OK"));
		Finish();
		break;
	default:
		break;
	}
}

void UTrainS3RoomTestSubsystem::TickTimedOut()
{
	UGameInstance* GI = GetGameInstance();
	UWorld* World = GetWorld();
	UTrainSessionSubsystem* Session = GI ? GI->GetSubsystem<UTrainSessionSubsystem>() : nullptr;
	ATrainPlayerController* PC = GetLocalPC();
	if (!Session || !World)
	{
		return;
	}
	const double Now = FPlatformTime::Seconds();
	const FString OwnProfile = GetOwnProfile();

	switch (Stage)
	{
	case EStage::Start:
		Enter(EStage::WaitPersonal, 30.f);
		break;
	case EStage::WaitPersonal:
		if (Session->GetState() != ETrainSessionState::PersonalWorld || Session->GetMemberCount() < 1 || !PC || !PC->GetPawn())
		{
			return;
		}
		Check(OwnProfile == TEXT("Test_S3RC3"), FString::Printf(TEXT("超时客户端档案为 Test_S3RC3（实际：%s）"), *OwnProfile));
		Enter(EStage::JoinLoop, 30.f);
		break;
	case EStage::JoinLoop:
		if (Session->JoinByAddress(Address))
		{
			UE_LOG(LogTemp, Display, TEXT("[S3RoomTest] TIMEOUT_CLIENT_REQUEST_JOIN"));
			Enter(EStage::WaitApplicantSeen, 60.f);
		}
		else if (Now - StageStart > 25.0)
		{
			Check(false, FString::Printf(TEXT("JoinByAddress(%s) 返回 false（%s）"), *Address, *Session->GetStatusMessage()));
			Finish();
		}
		break;
	case EStage::WaitApplicantSeen:
		if (Session->GetState() == ETrainSessionState::ConnectedClient && Session->IsLocalApplicant())
		{
			ApplicantSeenAt = Now;
			UE_LOG(LogTemp, Display, TEXT("[S3RoomTest] TIMEOUT_CLIENT_APPLICANT_SEEN"));
			Enter(EStage::WaitReturned, 30.f);
		}
		break;
	case EStage::WaitReturned:
		if (Session->GetState() == ETrainSessionState::PersonalWorld && !Session->IsLocalApplicant() && !Session->IsInTeam())
		{
			Enter(EStage::WaitPersonalAfterReturn, 5.f);
		}
		break;
	case EStage::WaitPersonalAfterReturn:
		if (Now - StageStart < 0.2)
		{
			return;
		}
		Check(Session->GetState() == ETrainSessionState::PersonalWorld && Session->GetMemberCount() == 1, TEXT("超时后客户端回到个人世界"));
		{
			// 服务器侧精确时长由房主断言（9.7s ∈ [8,16]）；客户端按自己看到“虚影等待”状态的时刻起算，
			// 该状态复制到客户端可能晚于服务器登记（本次实测约 2.9s），所以这里放宽下限到 3s。
			const double Waited = Now - ApplicantSeenAt;
			Check(Waited >= 3.0 && Waited <= 18.0, FString::Printf(TEXT("超时客户端看到等待状态后在约 10 秒超时窗口内返回（%.1f s）"), Waited));
			const FString Banner = Session->GetBannerText() + TEXT("|") + Session->GetStatusMessage();
			Check(Banner.Contains(TEXT("超时")), FString::Printf(TEXT("超时客户端看到可读提示（%s）"), *Banner));
		}
		UE_LOG(LogTemp, Display, TEXT("[S3RoomTest] TIMEOUT_CLIENT_OK"));
		Finish();
		break;
	default:
		break;
	}
}
