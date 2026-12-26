#include "TrainGameMode.h"
#include "TrainBaseHero.h"
#include "TrainHeroes.h"
#include "TrainShadowProxy.h"
#include "TrainAICompanion.h"
#include "TrainPlayerController.h"
#include "TrainPlayerState.h"
#include "TrainGameState.h"
#include "TrainSession.h"
#include "TrainProfile.h"
#include "TrainGameData.h"
#include "TrainTableRows.h"
#include "TrainDungeonEntrance.h"
#include "TrainDungeonActors.h"
#include "TrainEnemies.h"
#include "TrainGameInstance.h"
#include "GameFramework/PlayerStart.h"
#include "GameFramework/GameStateBase.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

ATrainGameMode::ATrainGameMode()
{
	PrimaryActorTick.bCanEverTick = true;

	DefaultPawnClass = ATrainHero01::StaticClass();
	PlayerControllerClass = ATrainPlayerController::StaticClass();
	GameStateClass = ATrainGameState::StaticClass();
	PlayerStateClass = ATrainPlayerState::StaticClass();
	HUDClass = nullptr;
}

namespace
{
	/** S2 既有自动化（Session/Room 驱动）使用“加入即成员”的旧口径；S3 默认改为虚影申请→房主接受。 */
	bool IsS2CompatJoinMode()
	{
		const TCHAR* Cmd = FCommandLine::Get();
		FString Value;
		return FParse::Value(Cmd, TEXT("TrainS2SessionRole="), Value)
			|| FParse::Value(Cmd, TEXT("TrainS2RoomRole="), Value)
			// S1 联机冒烟（run_net_smoke.ps1）走“直接 ClientTravel 加入即成实体”的旧流程，不经过虚影申请。
			|| FParse::Param(Cmd, TEXT("TrainS1NetSmoke"));
	}
}

void ATrainGameMode::BeginPlay()
{
	Super::BeginPlay();

	UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_Client)
	{
		return;
	}

	bS2CompatAutoAccept = IsS2CompatJoinMode();

	// S4：按地图判定副本世界（PIE 地图名带 UEDPIE_<id>_ 前缀，使用 Contains 判定）。
	const FString MapName = World->GetMapName();
	bDungeonWorld = MapName.Contains(TEXT("L_CombatDungeon"));

	// S4：跨图队伍恢复（从大世界进入副本、或从副本返回大世界后由服务器进程重建队伍）。
	UTrainGameInstance* TrainGI = Cast<UTrainGameInstance>(GetGameInstance());
	if (TrainGI && TrainGI->bPendingPartyRestore && TrainGI->PendingPartySlots.Num() > 0)
	{
		bRestoringParty = true;
		RestoreSlots = TrainGI->PendingPartySlots;
		RestoreHostProfile = TrainGI->PendingHostProfileId;
		PendingRestoreCompanions = TrainGI->PendingCompanionIds;
		RestoredProfiles.Reset();
		RestoredPlayers = 0;
		TrainGI->bPendingPartyRestore = false;
		TrainGI->PendingPartySlots.Reset();
		TrainGI->PendingHostProfileId.Reset();
		TrainGI->PendingCompanionIds.Reset();
	}
	if (TrainGI)
	{
		TrainGI->bWorldIsDungeon = bDungeonWorld;
	}

	// 服务器侧世界已就绪：PIE 下在此解析本地档案（房主 PIE-<id>），早于 PostLogin 读取档案 ID。
	UTrainProfileSubsystem* HostProfile = nullptr;
	if (UGameInstance* GI = GetGameInstance())
	{
		if (UTrainProfileSubsystem* Profile = GI->GetSubsystem<UTrainProfileSubsystem>())
		{
			Profile->ResolveStartupProfile(World);
			HostProfile = Profile;
		}
	}

	// S3：共享世界进度来自房主档案（只在服务器权威端初始化，复制给客户端）。
	if (ATrainGameState* GS = World->GetGameState<ATrainGameState>())
	{
		if (!bDungeonWorld)
		{
			const FTrainWorldProgress Seed = (HostProfile && HostProfile->HasProfile()) ? HostProfile->GetData().WorldProgress : FTrainWorldProgress();
			GS->InitSharedWorldProgress(Seed);
			// 房主 Listen Server 世界开启 AI/真人相互复活窗口；个人世界沿用 S1 的 2s 原地重置。
			if (World->GetNetMode() == NM_ListenServer)
			{
				GS->SetRescueWindowEnabled(true);
			}
		}
	}

	if (bDungeonWorld)
	{
		// S4 副本：初始化副本状态与三波流程（不生成大世界入口/小怪）。
		InitDungeonWorld();
	}
	else
	{
		// 在个人世界/房主世界（服务器侧）生成副本入口灰盒占位（地图本身不修改）。
		bool bHasEntrance = false;
		for (TActorIterator<ATrainDungeonEntrance> It(World); It; ++It)
		{
			bHasEntrance = true;
			break;
		}
		if (!bHasEntrance)
		{
			const FVector EntranceLocation(-350.f, 500.f, 0.f);
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			World->SpawnActor<ATrainDungeonEntrance>(ATrainDungeonEntrance::StaticClass(), EntranceLocation, FRotator::ZeroRotator, Params);
			UE_LOG(LogTemp, Display, TEXT("[TrainSession] GameMode 生成副本入口：%s"), *EntranceLocation.ToString());
		}
		// S4：大世界复活点/固定障碍/3 类小怪（-TrainNoWorldMobs 关闭小怪用于 S1–S3 回归）。
		InitWorldExtra();
	}
}

void ATrainGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (HasAuthority())
	{
		TickAutoFillAI();
		if (bDungeonWorld)
		{
			TickDungeon(DeltaSeconds);
		}
	}
}

void ATrainGameMode::PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage)
{
	UWorld* World = GetWorld();
	const AGameStateBase* GS = World ? World->GetGameState() : nullptr;
	const int32 CurrentPlayers = GS ? GS->PlayerArray.Num() : 0;
	const bool bIsListenServer = World && World->GetNetMode() == NM_ListenServer;
	// S4：副本开始后拒绝新连接（跨图恢复期允许名单内人数进入，恢复完成即关闭）。
	if (bDungeonWorld)
	{
		// 跨图恢复期只放行“恢复名单内的人数”（按非空档案计数，槽位空位不计）；恢复完成后一律拒绝新连接。
		const int32 ExpectedRestorePlayers = GetRestoreExpectedPlayerCount();
		const bool bAllowRestoreConnect = bRestoringParty && CurrentPlayers < ExpectedRestorePlayers;
		if (!bAllowRestoreConnect)
		{
			ErrorMessage = TEXT("副本已开始，无法加入");
			UE_LOG(LogTemp, Display, TEXT("[TrainSession] 拒绝连接 %s：副本已开始，无法加入"), *Address);
			return;
		}
		UE_LOG(LogTemp, Display, TEXT("[TrainSession] 跨图恢复放行连接 %s：当前人数=%d 待恢复=%d"), *Address, CurrentPlayers, ExpectedRestorePlayers);
	}
	if (bIsListenServer && CurrentPlayers >= UTrainSessionSubsystem::MaxPlayers)
	{
		ErrorMessage = FString::Printf(TEXT("队伍已满（%d/%d）"), UTrainSessionSubsystem::MaxPlayers, UTrainSessionSubsystem::MaxPlayers);
		UE_LOG(LogTemp, Display, TEXT("[TrainSession] 拒绝连接 %s：队伍已满（%d/%d）"), *Address, UTrainSessionSubsystem::MaxPlayers, UTrainSessionSubsystem::MaxPlayers);
		return;
	}
	Super::PreLogin(Options, Address, UniqueId, ErrorMessage);
}

APawn* ATrainGameMode::SpawnDefaultPawnFor_Implementation(AController* NewPlayer, AActor* StartSpot)
{
	UWorld* World = GetWorld();
	APlayerController* PC = Cast<APlayerController>(NewPlayer);
	// S3：Listen Server 的非房主连接先以虚影代理进入（无碰撞/无伤害/无 ASC 能力），等待房主接受。
	if (World && PC && !PC->IsLocalController() && World->GetNetMode() == NM_ListenServer)
	{
		const FTransform T = StartSpot ? StartSpot->GetActorTransform() : FTransform::Identity;
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Params.Owner = PC;
		APawn* Proxy = World->SpawnActor<ATrainShadowProxy>(ATrainShadowProxy::StaticClass(), T.GetLocation(), T.Rotator(), Params);
		if (Proxy)
		{
			Proxy->SetReplicates(true);
			return Proxy;
		}
	}
	return Super::SpawnDefaultPawnFor_Implementation(NewPlayer, StartSpot);
}

void ATrainGameMode::PostLogin(APlayerController* NewPlayer)
{
	ATrainPlayerController* PC = Cast<ATrainPlayerController>(NewPlayer);
	if (!PC)
	{
		Super::PostLogin(NewPlayer);
		return;
	}

	// 先分配槽位，Super::PostLogin 内的 RestartPlayer -> ChoosePlayerStart 会用到。
	const int32 Slot = NextPlayerSlot++;
	PendingSlots.Add(PC, Slot);

	const bool bIsHost = PC->IsLocalController();
	FString ProfileId = FString::Printf(TEXT("Player%d"), Slot);
	if (bIsHost)
	{
		if (UGameInstance* GI = GetGameInstance())
		{
			if (UTrainProfileSubsystem* Profile = GI->GetSubsystem<UTrainProfileSubsystem>())
			{
				Profile->ResolveStartupProfile(GetWorld());
				if (Profile->HasProfile() && UTrainProfileSubsystem::IsValidProfileId(Profile->GetProfileId()))
				{
					ProfileId = Profile->GetProfileId();
				}
			}
		}
	}

	// 若 PlayerState 已存在，先写入槽位/队伍/档案/显示字段（英雄 PossessedBy 时才看得到）。
	auto ApplyIdentity = [Slot, bIsHost, ProfileId](ATrainPlayerState* PS)
	{
		if (PS)
		{
			PS->SetPlayerSlot(Slot);
			PS->SetTeamId(0);
			PS->SetProfileId(ProfileId);
			PS->SetHeroId(TEXT("Hero01"));
			PS->SetRoleId(TEXT("Assault"));
			PS->SetHostPlayer(bIsHost);
		}
	};
	ApplyIdentity(PC->GetPlayerState<ATrainPlayerState>());

	Super::PostLogin(NewPlayer);

	PendingSlots.Remove(PC);
	// Super::PostLogin 过程中 PlayerState 可能才创建完成，这里再写一次（幂等）。
	ATrainPlayerState* PS = PC->GetPlayerState<ATrainPlayerState>();
	ApplyIdentity(PS);

	if (!bIsHost && GetWorld() && GetWorld()->GetNetMode() == NM_ListenServer)
	{
		if (bRestoringParty)
		{
			// S4 跨图恢复：保持虚影占位，待客户端上报身份后由 HandleIdentityInRestore 转为实体。
			UE_LOG(LogTemp, Display, TEXT("[TrainDungeon] 恢复阶段连接：槽位=%d 档案=%s（等待身份匹配）"), Slot, *ProfileId);
		}
		else if (ATrainGameState* GS = GetWorld()->GetGameState<ATrainGameState>())
		{
			GS->RegisterApplicant(ProfileId, Slot, TEXT("Hero01"), TEXT("Assault"), 10.f);
			GS->AddLog(FString::Printf(TEXT("虚影代理进入：%s（等待房主接受）"), *ProfileId), FLinearColor(0.55f, 0.75f, 1.f));
			UE_LOG(LogTemp, Display, TEXT("[TrainSession] 虚影代理进入：槽位=%d 档案=%s；等待房主在面板接受"), Slot, *ProfileId);
			if (bS2CompatAutoAccept)
			{
				// S2 自动化回归兼容：S2 会话/满员测试沿用“加入即成员”的旧流程。
				AcceptApplicantBySlot(Slot);
			}
		}
	}

	UE_LOG(LogTemp, Display, TEXT("[TrainSession] 玩家登录：槽位=%d 档案=%s 房主=%s"), Slot, *ProfileId, bIsHost ? TEXT("是") : TEXT("否"));
}

void ATrainGameMode::Logout(AController* Exiting)
{
	APlayerController* PC = Cast<APlayerController>(Exiting);
	PendingSlots.Remove(PC);
	if (ATrainGameState* GS = GetWorld() ? GetWorld()->GetGameState<ATrainGameState>() : nullptr)
	{
		if (const ATrainPlayerState* PS = PC ? PC->GetPlayerState<ATrainPlayerState>() : nullptr)
		{
			GS->RemoveApplicantBySlot(PS->GetPlayerSlot());
		}
	}
	Super::Logout(Exiting);
}

AActor* ATrainGameMode::ChoosePlayerStart_Implementation(AController* Player)
{
	int32 Slot = 0;
	if (const APlayerController* PC = Cast<APlayerController>(Player))
	{
		if (const int32* Pending = PendingSlots.Find(TWeakObjectPtr<APlayerController>(const_cast<APlayerController*>(PC))))
		{
			Slot = *Pending;
		}
		else if (const ATrainPlayerState* PS = PC->GetPlayerState<ATrainPlayerState>())
		{
			Slot = PS->GetPlayerSlot();
		}
	}

	TArray<APlayerStart*> Starts;
	for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It)
	{
		Starts.Add(*It);
	}
	if (Starts.Num() > 0)
	{
		// 按 Y 再 X 排序，保证不同客户端拿到相同顺序（不依赖 Actor 名）。
		Starts.Sort([](const APlayerStart& A, const APlayerStart& B)
		{
			const FVector LA = A.GetActorLocation();
			const FVector LB = B.GetActorLocation();
			if (!FMath::IsNearlyEqual(LA.Y, LB.Y))
			{
				return LA.Y < LB.Y;
			}
			return LA.X < LB.X;
		});
		return Starts[FMath::Abs(Slot) % Starts.Num()];
	}

	return Super::ChoosePlayerStart_Implementation(Player);
}

int32 ATrainGameMode::GetAcceptedHumanCount() const
{
	const UWorld* World = GetWorld();
	const ATrainGameState* GS = (World && HasAuthority()) ? World->GetGameState<ATrainGameState>() : nullptr;
	if (!GS)
	{
		return 0;
	}
	int32 Count = 0;
	for (const APlayerState* PS : GS->PlayerArray)
	{
		const ATrainPlayerState* TrainPS = Cast<ATrainPlayerState>(PS);
		if (!TrainPS)
		{
			continue;
		}
		// 虚影代理不计入队伍成员数（仍占用连接名额）。
		if (GS->FindApplicantBySlot(TrainPS->GetPlayerSlot()))
		{
			continue;
		}
		++Count;
	}
	return Count;
}

int32 ATrainGameMode::GetAICount() const
{
	const UWorld* World = GetWorld();
	const ATrainGameState* GS = (World && HasAuthority()) ? World->GetGameState<ATrainGameState>() : nullptr;
	return GS ? GS->GetAICompanions().Num() : 0;
}

void ATrainGameMode::NotifyPlayerIdentity(ATrainPlayerState* PS, const FString& ProfileId, const FString& HeroId, const FString& RoleId)
{
	if (!HasAuthority() || !PS)
	{
		return;
	}
	if (UTrainProfileSubsystem::IsValidProfileId(ProfileId))
	{
		PS->SetProfileId(ProfileId);
	}
	if (!HeroId.IsEmpty())
	{
		PS->SetHeroId(HeroId);
	}
	if (!RoleId.IsEmpty())
	{
		PS->SetRoleId(RoleId);
	}
	if (ATrainGameState* GS = GetWorld() ? GetWorld()->GetGameState<ATrainGameState>() : nullptr)
	{
		if (GS->FindApplicantBySlot(PS->GetPlayerSlot()))
		{
			GS->UpdateApplicantProfile(PS->GetPlayerSlot(), PS->GetProfileId(), PS->GetHeroId(), PS->GetRoleId());
		}
	}
	// S4 跨图恢复：客户端上报身份后匹配恢复名单（槽位/房主/实体生成/荣耀快照/队伍 AI）。
	if (bRestoringParty)
	{
		if (ATrainPlayerController* RestorePC = Cast<ATrainPlayerController>(PS->GetOwner()))
		{
			HandleIdentityInRestore(RestorePC);
		}
	}
	UE_LOG(LogTemp, Display, TEXT("[TrainSession] 玩家上报身份：槽位=%d 档案=%s 英雄=%s 定位=%s"), PS->GetPlayerSlot(), *PS->GetProfileId(), *PS->GetHeroId(), *PS->GetRoleId());
}

bool ATrainGameMode::AcceptApplicantBySlot(int32 PlayerSlot)
{
	UWorld* World = GetWorld();
	ATrainGameState* GS = (World && HasAuthority()) ? World->GetGameState<ATrainGameState>() : nullptr;
	if (!GS)
	{
		return false;
	}
	const FTrainApplicantInfo* Found = GS->FindApplicantBySlot(PlayerSlot);
	if (!Found)
	{
		return false;
	}
	FTrainApplicantInfo Info = *Found;

	ATrainPlayerState* PS = nullptr;
	ATrainPlayerController* PC = nullptr;
	for (APlayerState* PSBase : GS->PlayerArray)
	{
		if (ATrainPlayerState* TrainPS = Cast<ATrainPlayerState>(PSBase))
		{
			if (TrainPS->GetPlayerSlot() == PlayerSlot)
			{
				PS = TrainPS;
				PC = Cast<ATrainPlayerController>(TrainPS->GetPlayerController());
				break;
			}
		}
	}
	if (!PS)
	{
		GS->RemoveApplicantBySlot(PlayerSlot);
		return false;
	}

	// 校验通过：移除申请，转为正式队员（1 帧内 Posesion 切换）。先移除再计数，成员数包含新队员。
	GS->RemoveApplicantBySlot(PlayerSlot);
	PS->SetProfileId(Info.ProfileId);
	PS->SetHeroId(Info.HeroId.IsEmpty() ? FString(TEXT("Hero01")) : Info.HeroId);
	PS->SetRoleId(Info.RoleId.IsEmpty() ? FString(TEXT("Assault")) : Info.RoleId);
	PS->SetHostPlayer(false);
	PS->SetTeamId(0);

	if (PC && World && World->GetNetMode() == NM_ListenServer)
	{
		if (!PC->IsLocalController())
		{
			APawn* OldPawn = PC->GetPawn();
			const FTransform OldTransform = OldPawn ? OldPawn->GetActorTransform() : FTransform::Identity;
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			Params.Owner = PC;
			ATrainHero01* Hero = World->SpawnActor<ATrainHero01>(ATrainHero01::StaticClass(), OldTransform.GetLocation(), OldTransform.Rotator(), Params);
			if (!Hero)
			{
				UE_LOG(LogTemp, Warning, TEXT("[TrainSession] 接受申请失败：无法生成队员实体 槽位=%d"), PlayerSlot);
				return false;
			}
			PC->Possess(Hero);
			if (OldPawn && OldPawn != Hero)
			{
				OldPawn->Destroy();
			}
			if (ATrainGameState* GS2 = World->GetGameState<ATrainGameState>())
			{
				GS2->AddLog(FString::Printf(TEXT("%s 已被房主接受加入队伍"), *PS->GetProfileId()), FLinearColor(0.4f, 0.85f, 0.5f));
			}
			PC->ClientShowBannerMessage(TEXT("你已被房主接受加入队伍"));
		}
	}

	// 真人与 AI 合计上限 4：超出则自动移除最后补充的 AI 并提示。
	while (GetAcceptedHumanCount() + GetAICount() > UTrainSessionSubsystem::MaxPlayers && GetAICount() > 0)
	{
		if (!RemoveOneAICompanion(TEXT("已自动移除 1 名 AI 队友以腾出位置")))
		{
			break;
		}
	}

	UE_LOG(LogTemp, Display, TEXT("[TrainSession] 接受入队申请：槽位=%d 档案=%s（真人=%d AI=%d）"), PlayerSlot, *PS->GetProfileId(), GetAcceptedHumanCount(), GetAICount());
	return true;
}

bool ATrainGameMode::RejectApplicantBySlot(int32 PlayerSlot, bool bTimedOut)
{
	UWorld* World = GetWorld();
	ATrainGameState* GS = (World && HasAuthority()) ? World->GetGameState<ATrainGameState>() : nullptr;
	if (!GS)
	{
		return false;
	}
	const FTrainApplicantInfo* Found = GS->FindApplicantBySlot(PlayerSlot);
	const FString ProfileId = Found ? Found->ProfileId : FString::Printf(TEXT("Player%d"), PlayerSlot);
	GS->RemoveApplicantBySlot(PlayerSlot);

	ATrainPlayerController* PC = nullptr;
	for (APlayerState* PSBase : GS->PlayerArray)
	{
		if (ATrainPlayerState* TrainPS = Cast<ATrainPlayerState>(PSBase))
		{
			if (TrainPS->GetPlayerSlot() == PlayerSlot)
			{
				PC = Cast<ATrainPlayerController>(TrainPS->GetPlayerController());
				break;
			}
		}
	}
	const FString Message = bTimedOut ? FString(TEXT("入队申请超时（10 秒），正在返回个人世界…")) : FString(TEXT("房主拒绝了你的入队申请，正在返回个人世界…"));
	if (PC && !PC->IsLocalController())
	{
		PC->ClientReturnToPersonalWithMessage(Message);
	}
	GS->AddLog(FString::Printf(TEXT("%s 的入队申请已%s"), *ProfileId, bTimedOut ? TEXT("超时") : TEXT("被拒绝")), FLinearColor(0.95f, 0.45f, 0.25f));
	UE_LOG(LogTemp, Display, TEXT("[TrainSession] 拒绝入队申请：槽位=%d 档案=%s 超时=%s"), PlayerSlot, *ProfileId, bTimedOut ? TEXT("是") : TEXT("否"));
	return true;
}

bool ATrainGameMode::RejectApplicantByProfileId(const FString& ProfileId, bool bTimedOut)
{
	ATrainGameState* GS = GetWorld() ? GetWorld()->GetGameState<ATrainGameState>() : nullptr;
	if (!GS)
	{
		return false;
	}
	if (const FTrainApplicantInfo* Info = GS->FindApplicantByProfileId(ProfileId))
	{
		return RejectApplicantBySlot(Info->PlayerSlot, bTimedOut);
	}
	return false;
}

ATrainAICompanion* ATrainGameMode::AddAICompanion(const FString& CompanionId)
{
	UWorld* World = GetWorld();
	if (!World || !HasAuthority() || World->GetNetMode() != NM_ListenServer)
	{
		return nullptr;
	}
	ATrainGameState* GS = World->GetGameState<ATrainGameState>();
	if (!GS)
	{
		return nullptr;
	}
	const int32 AICount = GS->GetAICompanions().Num();
	if (AICount >= 3 || GetAcceptedHumanCount() + AICount >= UTrainSessionSubsystem::MaxPlayers)
	{
		return nullptr;
	}

	UTrainGameData* Data = UTrainGameData::Get(this);
	if (!Data)
	{
		return nullptr;
	}
	Data->EnsureLoaded();
	if (!Data->IsDataValid())
	{
		return nullptr;
	}

	// 选择 CompanionId：显式指定则校验存在；否则按 Companions.csv 顺序取第一个未使用的。
	FString Chosen = CompanionId;
	const TArray<FName> AllIds = Data->GetCompanionIds();
	if (Chosen.IsEmpty())
	{
		TSet<FString> Used;
		for (const ATrainAICompanion* C : GS->GetAICompanions())
		{
			if (IsValid(C))
			{
				Used.Add(C->GetCompanionKey());
			}
		}
		for (const FName& Id : AllIds)
		{
			if (!Used.Contains(Id.ToString()))
			{
				Chosen = Id.ToString();
				break;
			}
		}
	}
	if (Chosen.IsEmpty() || !Data->FindCompanion(FName(*Chosen)))
	{
		return nullptr;
	}

	// 生成在房主附近（若找不到房主则用入口位置）。
	FVector SpawnLoc(-350.f, 500.f, 100.f);
	if (ATrainPlayerController* HostPC = Cast<ATrainPlayerController>(World->GetFirstPlayerController()))
	{
		if (APawn* HostPawn = HostPC->GetPawn())
		{
			const FVector Base = HostPawn->GetActorLocation();
			const float Side = 110.f + 70.f * AICount;
			SpawnLoc = Base + FVector(-120.f, Side, 20.f);
		}
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FTransform SpawnTransform(FRotator::ZeroRotator, SpawnLoc);
	ATrainAICompanion* NewAI = World->SpawnActorDeferred<ATrainAICompanion>(ATrainAICompanion::StaticClass(), SpawnTransform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!NewAI)
	{
		return nullptr;
	}
	NewAI->InitCompanion(FName(*Chosen));
	NewAI->FinishSpawning(SpawnTransform);
	if (!NewAI->GetController())
	{
		// 延迟生成时兜底：确保 AI 队友被控制器占有（服务器视为本地控制，移动组件才会执行移动输入）。
		NewAI->SpawnDefaultController();
	}
	GS->RegisterAICompanion(NewAI);

	const FString Display = NewAI->GetCompanionDisplayName();
	const FString Msg = FString::Printf(TEXT("已补充 AI 队友：%s"), *Display);
	GS->AddLog(Msg, FLinearColor(0.55f, 0.75f, 1.f));
	if (UGameInstance* GI = GetGameInstance())
	{
		if (UTrainSessionSubsystem* Session = GI->GetSubsystem<UTrainSessionSubsystem>())
		{
			Session->ShowBanner(Msg);
		}
	}
	UE_LOG(LogTemp, Display, TEXT("[TrainCompanion] 已补充 AI 队友：%s（%s），当前 AI=%d 真人=%d"), *Display, *Chosen, GetAICount(), GetAcceptedHumanCount());
	return NewAI;
}

void ATrainGameMode::RemoveAICompanion(ATrainAICompanion* Companion, const FString& Message)
{
	if (!Companion || !HasAuthority())
	{
		return;
	}
	ATrainGameState* GS = GetWorld() ? GetWorld()->GetGameState<ATrainGameState>() : nullptr;
	const FString Display = Companion->GetCompanionDisplayName();
	if (GS)
	{
		GS->UnregisterAICompanion(Companion);
	}
	Companion->Destroy();
	if (GS)
	{
		GS->AddLog(FString::Printf(TEXT("AI 队友 %s 已移除"), *Display), FLinearColor(0.7f, 0.7f, 0.7f));
	}
	if (!Message.IsEmpty())
	{
		if (GS)
		{
			GS->AddLog(Message, FLinearColor(0.95f, 0.55f, 0.25f));
		}
		if (UGameInstance* GI = GetGameInstance())
		{
			if (UTrainSessionSubsystem* Session = GI->GetSubsystem<UTrainSessionSubsystem>())
			{
				Session->ShowBanner(Message);
			}
		}
	}
	UE_LOG(LogTemp, Display, TEXT("[TrainCompanion] 移除 AI 队友：%s%s%s"), *Display, Message.IsEmpty() ? TEXT("") : TEXT("；"), *Message);
}

bool ATrainGameMode::RemoveOneAICompanion(const FString& Message)
{
	ATrainGameState* GS = GetWorld() ? GetWorld()->GetGameState<ATrainGameState>() : nullptr;
	if (!GS || !HasAuthority())
	{
		return false;
	}
	// 移除“最后补充”的 AI（数组末尾）。
	for (int32 i = GS->GetAICompanions().Num() - 1; i >= 0; --i)
	{
		ATrainAICompanion* C = GS->GetAICompanions()[i];
		if (IsValid(C))
		{
			RemoveAICompanion(C, Message);
			return true;
		}
	}
	return false;
}

bool ATrainGameMode::IsHostProfileAIFillEnabled() const
{
	if (UGameInstance* GI = GetGameInstance())
	{
		if (const UTrainProfileSubsystem* Profile = GI->GetSubsystem<UTrainProfileSubsystem>())
		{
			if (Profile->HasProfile())
			{
				return Profile->GetData().Party.bAiFillEnabled;
			}
		}
	}
	return false;
}

void ATrainGameMode::TickAutoFillAI()
{
	UWorld* World = GetWorld();
	if (!World || World->GetNetMode() != NM_ListenServer)
	{
		return;
	}
	ATrainGameState* GS = World->GetGameState<ATrainGameState>();
	if (!GS || !GS->IsRescueWindowEnabled())
	{
		return;
	}
	// S4：副本内与跨图恢复阶段不自动补 AI（副本内 AI 只随队进入并按 S3 规则重生）。
	if (bDungeonWorld || bRestoringParty)
	{
		return;
	}
	const double Now = World->GetTimeSeconds();
	if (Now - LastAICheckTime < 0.25)
	{
		return;
	}
	LastAICheckTime = Now;

	// party.aiFillEnabled=true：房主 Listen Server 自动补满至 4 人（真人与 AI 合计）。
	if (!IsHostProfileAIFillEnabled())
	{
		return;
	}
	while (GS->GetAICompanions().Num() < 3 && GetAcceptedHumanCount() + GS->GetAICompanions().Num() < UTrainSessionSubsystem::MaxPlayers)
	{
		if (!AddAICompanion())
		{
			break;
		}
	}
}
