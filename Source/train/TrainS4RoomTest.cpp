#include "TrainS4RoomTest.h"

#include "TrainGameInstance.h"
#include "TrainGameMode.h"
#include "TrainGameState.h"
#include "TrainPlayerController.h"
#include "TrainPlayerState.h"
#include "TrainBaseHero.h"
#include "TrainBaseEnemy.h"
#include "TrainEnemies.h"
#include "TrainCombatLibrary.h"
#include "TrainGameplayTags.h"
#include "TrainAbilitySystemComponent.h"
#include "TrainAttributeSet.h"
#include "TrainAICompanion.h"
#include "TrainProfile.h"
#include "TrainSession.h"

#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "HAL/PlatformMisc.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace
{
	ATrainMob* FindRoomTestAliveMob(UWorld* World)
	{
		if (!World)
		{
			return nullptr;
		}
		for (TActorIterator<ATrainMob> It(World); It; ++It)
		{
			if (*It && !It->IsDead())
			{
				return *It;
			}
		}
		return nullptr;
	}

	float SumAliveMobHealth(UWorld* World)
	{
		float Sum = 0.f;
		if (!World)
		{
			return Sum;
		}
		for (TActorIterator<ATrainMob> It(World); It; ++It)
		{
			if (*It && !It->IsDead())
			{
				Sum += It->GetHealthValue();
			}
		}
		return Sum;
	}

	/** 用存活小怪作为伤害来源击倒目标（玩家/ AI），使伤害标签与真实受击一致。 */
	bool KnockDownWithMobDamage(UWorld* World, ATrainBaseCharacter* Target)
	{
		ATrainMob* Mob = FindRoomTestAliveMob(World);
		if (!Mob || !Target || Target->IsDead())
		{
			return false;
		}
		UTrainCombatLibrary::ApplyDamage(Mob->GetTrainASC(), Target->GetTrainASC(), 100000.f, TrainGameplayTags::Damage_Enemy_Basic);
		return Target->IsDead();
	}
}

void UTrainS4RoomTestSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	FString RoleStr;
	FParse::Value(FCommandLine::Get(), TEXT("TrainS4RoomRole="), RoleStr);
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
	else
	{
		Role = ERole::None;
	}

	Address = TEXT("127.0.0.1:7777");
	FParse::Value(FCommandLine::Get(), TEXT("TrainS4RoomAddress="), Address);

	bActive = Role != ERole::None;
	bFinished = false;
	Stage = EStage::Start;
	ActiveStart = FPlatformTime::Seconds();
	StageStart = ActiveStart;
	if (bActive)
	{
		UE_LOG(LogTemp, Display, TEXT("[S4RoomTest] 启动：角色=%s 地址=%s"), *RoleTag(), *Address);
	}
}

void UTrainS4RoomTestSubsystem::Deinitialize()
{
	bActive = false;
	Super::Deinitialize();
}

TStatId UTrainS4RoomTestSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UTrainS4RoomTestSubsystem, STATGROUP_Tickables);
}

FString UTrainS4RoomTestSubsystem::RoleTag() const
{
	switch (Role)
	{
	case ERole::Host: return TEXT("HOST");
	case ERole::Client: return TEXT("CLIENT");
	case ERole::Rejected: return TEXT("REJECTED");
	default: return TEXT("NONE");
	}
}

void UTrainS4RoomTestSubsystem::Enter(EStage NewStage, float TimeoutSeconds)
{
	Stage = NewStage;
	StageStart = FPlatformTime::Seconds();
	StageTimeout = TimeoutSeconds;
}

void UTrainS4RoomTestSubsystem::Check(bool bCondition, const FString& What)
{
	if (bCondition)
	{
		++PassCount;
		UE_LOG(LogTemp, Display, TEXT("[S4RoomTest] %s OK: %s"), *RoleTag(), *What);
	}
	else
	{
		++FailCount;
		UE_LOG(LogTemp, Error, TEXT("[S4RoomTest] %s FAIL: %s"), *RoleTag(), *What);
	}
}

void UTrainS4RoomTestSubsystem::Finish()
{
	if (bFinished)
	{
		return;
	}
	bFinished = true;
	const bool bOk = FailCount == 0 && PassCount > 0;
	UE_LOG(LogTemp, Display, TEXT("[S4RoomTest] ===== %s RESULT: %s (pass=%d fail=%d) ====="), *RoleTag(), bOk ? TEXT("PASS") : TEXT("FAIL"), PassCount, FailCount);
	FPlatformMisc::RequestExitWithStatus(false, bOk ? 0 : 1);
}

FString UTrainS4RoomTestSubsystem::GetOwnProfile() const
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

ATrainPlayerController* UTrainS4RoomTestSubsystem::GetLocalPC() const
{
	const UWorld* World = GetWorld();
	return World ? Cast<ATrainPlayerController>(World->GetFirstPlayerController()) : nullptr;
}

APlayerController* UTrainS4RoomTestSubsystem::FindPlayerControllerByProfile(const FString& ProfileId) const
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

bool UTrainS4RoomTestSubsystem::HasMemberWithProfile(const FString& ProfileId, bool* bOutIsHost) const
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

int32 UTrainS4RoomTestSubsystem::CountAliveMobs(UWorld* World) const
{
	int32 Count = 0;
	if (!World)
	{
		return 0;
	}
	for (TActorIterator<ATrainMob> It(World); It; ++It)
	{
		if (*It && !It->IsDead())
		{
			++Count;
		}
	}
	return Count;
}

ATrainBoss* UTrainS4RoomTestSubsystem::FindBoss(UWorld* World, const FString& EnemyId) const
{
	if (!World)
	{
		return nullptr;
	}
	for (TActorIterator<ATrainBoss> It(World); It; ++It)
	{
		ATrainBoss* Boss = *It;
		if (Boss && Boss->GetEnemyDefinitionId().ToString() == EnemyId)
		{
			return Boss;
		}
	}
	return nullptr;
}

ATrainBaseHero* UTrainS4RoomTestSubsystem::GetHeroForPC(APlayerController* PC) const
{
	return PC ? Cast<ATrainBaseHero>(PC->GetPawn()) : nullptr;
}

int32 UTrainS4RoomTestSubsystem::FindApplicantSlot(const FString& ProfileId) const
{
	const UGameInstance* GI = GetGameInstance();
	const UTrainSessionSubsystem* Session = GI ? GI->GetSubsystem<UTrainSessionSubsystem>() : nullptr;
	if (!Session)
	{
		return -1;
	}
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
}

bool UTrainS4RoomTestSubsystem::InitLocalProfileForTest(const FString& ExpectedId, int32 Keys, int32 Glory)
{
	UGameInstance* GI = GetGameInstance();
	UTrainProfileSubsystem* Prof = GI ? GI->GetSubsystem<UTrainProfileSubsystem>() : nullptr;
	if (!Prof || Prof->GetProfileId() != ExpectedId)
	{
		return false;
	}
	FTrainProfileData& D = Prof->GetMutableData();
	D.DungeonKeys = Keys;
	// S5 3.7 回归适配：荣耀装等夹具改为 5 件旧版宝箱装备（贡献 0 属性，数值断言不变）。
	D.Equipment.Init(FTrainProfileItem(), TrainEquipmentSlotCount);
	for (int32 SlotIndex = 0; SlotIndex < TrainEquipmentSlotCount; ++SlotIndex)
	{
		FTrainProfileItem LegacyItem;
		LegacyItem.Kind = TEXT("Equipment");
		LegacyItem.InstanceId = FString::Printf(TEXT("S4RoomLegacy_%d"), SlotIndex + 1);
		LegacyItem.DefinitionId = TEXT("LegacyEquip");
		LegacyItem.GloryLevel = Glory;
		D.Equipment[SlotIndex] = LegacyItem;
	}
	D.Glory.Current = Glory;
	D.Glory.Highest = Glory;
	D.Bag.Reset();
	D.Mailbox.Reset();
	D.Materials.Reset();
	D.ProcessedRewardIds.Reset();
	D.ProcessedRewardIds.Add(TEXT("InitRunes:S5"));
	FString Err;
	const bool bOk = Prof->Save(Err);
	if (!bOk)
	{
		UE_LOG(LogTemp, Error, TEXT("[S4RoomTest] %s 档案初始化保存失败：%s"), *RoleTag(), *Err);
	}
	return bOk;
}

void UTrainS4RoomTestSubsystem::SendKey(const FKey Key, bool bPressed)
{
	ATrainPlayerController* PC = GetLocalPC();
	if (!PC)
	{
		return;
	}
	PC->InputKey(FInputKeyEventArgs::CreateSimulated(Key, bPressed ? IE_Pressed : IE_Released, bPressed ? 1.f : 0.f));
}

void UTrainS4RoomTestSubsystem::Tick(float DeltaTime)
{
	if (!bActive || bFinished)
	{
		return;
	}
	const double Now = FPlatformTime::Seconds();
	if (Now - ActiveStart > 420.0)
	{
		Check(false, TEXT("S4 联机测试总超时 420 s"));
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
	case ERole::Rejected: TickRejected(); break;
	default: break;
	}
}

// =====================================================================
// Host
// =====================================================================
void UTrainS4RoomTestSubsystem::TickHost()
{
	UGameInstance* GI = GetGameInstance();
	UWorld* World = GetWorld();
	UTrainSessionSubsystem* Session = GI ? GI->GetSubsystem<UTrainSessionSubsystem>() : nullptr;
	UTrainProfileSubsystem* Prof = GI ? GI->GetSubsystem<UTrainProfileSubsystem>() : nullptr;
	ATrainPlayerController* PC = GetLocalPC();
	ATrainGameState* GS = World ? World->GetGameState<ATrainGameState>() : nullptr;
	ATrainGameMode* GM = World ? Cast<ATrainGameMode>(World->GetAuthGameMode()) : nullptr;
	if (!Session || !World)
	{
		return;
	}
	const double Now = FPlatformTime::Seconds();
	const FString HostProfile = TEXT("Test_S4RH");
	const FString ClientProfile = TEXT("Test_S4RC1");
	ATrainBaseHero* HostHero = GetHeroForPC(PC);
	APlayerController* ClientBasePC = FindPlayerControllerByProfile(ClientProfile);
	ATrainPlayerController* ClientPC = Cast<ATrainPlayerController>(ClientBasePC);
	ATrainBaseHero* ClientHero = GetHeroForPC(ClientBasePC);
	ATrainPlayerState* HostPS = PC ? PC->GetPlayerState<ATrainPlayerState>() : nullptr;
	ATrainPlayerState* ClientPS = ClientBasePC ? ClientBasePC->GetPlayerState<ATrainPlayerState>() : nullptr;

	switch (Stage)
	{
	case EStage::Start:
		Enter(EStage::HostWaitPersonal, 40.f);
		break;

	case EStage::HostWaitPersonal:
	{
		if (Session->GetState() != ETrainSessionState::PersonalWorld || Session->GetMemberCount() < 1 || !PC || !PC->GetPawn() || !GS)
		{
			return;
		}
		Check(GetOwnProfile() == HostProfile, FString::Printf(TEXT("房主档案为 %s（实际：%s）"), *HostProfile, *GetOwnProfile()));
		Check(InitLocalProfileForTest(HostProfile, 5, 20), TEXT("房主测试档案初始化（钥匙 5 / 荣耀 20）"));
		const FVector EntranceLoc = Session->GetEntranceLocation();
		PC->GetPawn()->SetActorLocation(EntranceLoc + FVector(0.f, 0.f, 100.f), false, nullptr, ETeleportType::TeleportPhysics);
		Check(Session->IsPlayerNearEntrance(PC->GetPawn()), TEXT("房主在入口交互范围内"));
		SendKey(EKeys::F, true);
		Enter(EStage::HostReleaseF, 5.f);
		break;
	}

	case EStage::HostReleaseF:
	{
		if (Now - StageStart < 0.1)
		{
			return;
		}
		SendKey(EKeys::F, false);
		Enter(EStage::HostWaitHosting, 25.f);
		break;
	}

	case EStage::HostWaitHosting:
	{
		if (Session->GetState() == ETrainSessionState::Hosting)
		{
			// PIE 跨图后新世界会回落到默认端口，必须重绑回旧端口客户端才能重连：此处直接覆盖重绑/恢复分支。
			const int32 BasePort = TrainGetCurrentListenPort(World);
			Check(BasePort > 0, FString::Printf(TEXT("监听服务器当前监听端口有效（%d）"), BasePort));
			if (BasePort > 0)
			{
				const int32 AltPort = BasePort == 17777 ? 17778 : 17777;
				const bool bToAlt = TrainRebindListenPort(World, AltPort);
				const int32 AltActual = TrainGetCurrentListenPort(World);
				Check(bToAlt && AltActual == AltPort, FString::Printf(TEXT("跨图监听端口重绑：%d → %d（实际 %d）"), BasePort, AltPort, AltActual));
				const bool bBack = TrainRebindListenPort(World, BasePort);
				const int32 BackActual = TrainGetCurrentListenPort(World);
				Check(bBack && BackActual == BasePort, FString::Printf(TEXT("跨图监听端口重绑恢复：%d → %d（实际 %d）"), AltPort, BasePort, BackActual));
				if (bToAlt && bBack && AltActual == AltPort && BackActual == BasePort)
				{
					UE_LOG(LogTemp, Display, TEXT("[S4RoomTest] HOST_PORT_REBIND_OK"));
				}
			}
			UE_LOG(LogTemp, Display, TEXT("[S4RoomTest] HOST_LISTENING"));
			Enter(EStage::HostWaitApplicant, 120.f);
		}
		break;
	}

	case EStage::HostWaitApplicant:
	{
		const int32 Slot = FindApplicantSlot(ClientProfile);
		if (Slot < 0)
		{
			ApplicantSeenAt = 0.0;
			return;
		}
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
		Check(Session->GetMemberCount() == 1, FString::Printf(TEXT("客户端以虚影申请时不计入成员（成员数 %d）"), Session->GetMemberCount()));
		Check(Session->AcceptApplicant(Slot), TEXT("房主接受客户端入队申请"));
		UE_LOG(LogTemp, Display, TEXT("[S4RoomTest] HOST_APPLICANT_SEEN"));
		Enter(EStage::HostWaitJoined, 30.f);
		break;
	}

	case EStage::HostWaitJoined:
	{
		if (!ClientPC || !ClientHero || !GS || Session->GetMemberCount() != 2 || !HasMemberWithProfile(ClientProfile) || Now - StageStart < 0.8)
		{
			return;
		}
		bool bHostFlag = false;
		Check(Session->GetMemberCount() == 2 && HasMemberWithProfile(ClientProfile), TEXT("房主看到客户端成为队员（成员 2）"));
		Check(HasMemberWithProfile(ClientProfile, &bHostFlag) && !bHostFlag, TEXT("客户端成员非房主标记"));
		Check(!GS->IsInDungeon(), TEXT("加入后仍在个人世界/大世界（未进副本）"));
		UE_LOG(LogTemp, Display, TEXT("[S4RoomTest] HOST_CLIENT_JOINED_OK"));
		Enter(EStage::HostRoleReadyChecks, 10.f);
		break;
	}

	case EStage::HostRoleReadyChecks:
	{
		if (Now - StageStart < 0.4)
		{
			return;
		}
		if (!HostPS || !ClientPS || !HostHero || !ClientHero || !GM || !GS)
		{
			return;
		}
		// 定位/准备全部设置完后等一会再开始副本，让客户端在切图前同步到“对抗 + 已准备”。
		if (SubStart > 0.0)
		{
			if (Now - SubStart < 1.2)
			{
				return;
			}
			SubStart = 0.0;
			Check(GM->RequestStartDungeon(PC, false), TEXT("房主开始副本"));
			Enter(EStage::HostWaitDungeon, 60.f);
			return;
		}
		// 建立 Listen Server 后世界重载，房主 Pawn 回到出生点；先走回副本入口再做开始条件校验。
		PC->GetPawn()->SetActorLocation(Session->GetEntranceLocation() + FVector(0.f, 0.f, 100.f), false, nullptr, ETeleportType::TeleportPhysics);
		int32 NumAssault = 0, NumConfront = 0, NumSupport = 0;
		Session->GetRoleCounts(NumAssault, NumConfront, NumSupport);
		Check(HostPS->GetRoleId() == TEXT("Assault") && ClientPS->GetRoleId() == TEXT("Assault"), FString::Printf(TEXT("定位初始：房主 %s / 客户端 %s"), *HostPS->GetRoleId(), *ClientPS->GetRoleId()));
		Check(NumAssault == 2 && NumConfront == 0 && NumSupport == 0, FString::Printf(TEXT("定位计数初始 强攻 %d / 对抗 %d / 辅助 %d"), NumAssault, NumConfront, NumSupport));

		FString Reason;
		const bool bCanBeforeReady = GM->CanStartDungeon(PC, false, &Reason);
		Check(!bCanBeforeReady && Reason.Contains(TEXT("尚未准备")), FString::Printf(TEXT("未准备时拒绝开始：%s"), *Reason));

		GM->RequestSetRole(PC, FName(TEXT("Confront")));
		Check(HostPS->GetRoleId() == TEXT("Confront"), TEXT("房主切对抗成功"));
		ClientPC->ServerSetRole(TEXT("Confront"));
		Check(ClientPS->GetRoleId() == TEXT("Confront"), TEXT("客户端大世界切对抗成功（大世界不限数量）"));
		Session->GetRoleCounts(NumAssault, NumConfront, NumSupport);
		Check(NumAssault == 0 && NumConfront == 2 && NumSupport == 0, FString::Printf(TEXT("定位计数 对抗 2/1（强攻 %d / 对抗 %d / 辅助 %d）"), NumAssault, NumConfront, NumSupport));
		GM->RequestSetReady(PC, true);
		ClientPC->ServerSetReady(true);
		Check(HostPS->IsReady() && ClientPS->IsReady(), TEXT("双方已准备（定位冲突）"));
		Reason.Reset();
		const bool bCanDualConfront = GM->CanStartDungeon(PC, false, &Reason);
		Check(!bCanDualConfront && Reason.Contains(TEXT("副本最多 1 个对抗、1 个辅助")), FString::Printf(TEXT("对抗 2/1 时拒绝开始：%s"), *Reason));
		Check(!GM->GetDungeonHostStartHint(PC).Contains(TEXT("可以开始")), FString::Printf(TEXT("定位冲突时提示不可开始：%s"), *GM->GetDungeonHostStartHint(PC)));

		GM->RequestSetRole(PC, FName(TEXT("Support")));
		Check(HostPS->GetRoleId() == TEXT("Support"), TEXT("房主切辅助成功"));
		ClientPC->ServerSetRole(TEXT("Support"));
		Check(ClientPS->GetRoleId() == TEXT("Support"), TEXT("客户端切辅助成功"));
		Session->GetRoleCounts(NumAssault, NumConfront, NumSupport);
		Check(NumAssault == 0 && NumConfront == 0 && NumSupport == 2, FString::Printf(TEXT("定位计数 辅助 2/1（强攻 %d / 对抗 %d / 辅助 %d）"), NumAssault, NumConfront, NumSupport));
		Reason.Reset();
		const bool bCanDualSupport = GM->CanStartDungeon(PC, false, &Reason);
		Check(!bCanDualSupport && Reason.Contains(TEXT("副本最多 1 个对抗、1 个辅助")), FString::Printf(TEXT("辅助 2/1 时拒绝开始：%s"), *Reason));

		ClientPC->ServerSetRole(TEXT("Confront"));
		Check(ClientPS->GetRoleId() == TEXT("Confront"), TEXT("客户端切对抗成功"));
		Session->GetRoleCounts(NumAssault, NumConfront, NumSupport);
		Check(NumAssault == 0 && NumConfront == 1 && NumSupport == 1, FString::Printf(TEXT("定位计数 强攻 %d / 对抗 %d / 辅助 %d"), NumAssault, NumConfront, NumSupport));
		Reason.Reset();
		const bool bCanLegal = GM->CanStartDungeon(PC, false, &Reason);
		Check(bCanLegal, FString::Printf(TEXT("全员已准备且定位 1 对抗 1 辅助可开始（%s）"), *Reason));

		GM->RequestSetRole(PC, FName(TEXT("Assault")));
		Check(HostPS->GetRoleId() == TEXT("Assault"), TEXT("房主回强攻成功"));
		Session->GetRoleCounts(NumAssault, NumConfront, NumSupport);
		Check(NumAssault == 1 && NumConfront == 1 && NumSupport == 0, FString::Printf(TEXT("定位计数 强攻 %d / 对抗 %d / 辅助 %d"), NumAssault, NumConfront, NumSupport));
		Check(FMath::IsNearlyEqual(HostHero->GetRoleBonus(FName(TEXT("BreakPower"))), 0.15f, 0.001f)
			&& FMath::IsNearlyEqual(UTrainCombatLibrary::GetTeamBreakEfficiency(World, HostHero), 0.20f, 0.001f),
			TEXT("定位增益：房主强攻 0.15 + 全队削韧 +0.20"));
		Check(FMath::IsNearlyEqual(ClientHero->GetRoleBonus(FName(TEXT("BreakEfficiency"))), 0.20f, 0.001f)
			&& FMath::IsNearlyEqual(UTrainCombatLibrary::GetTeamBreakEfficiency(World, ClientHero), 0.20f, 0.001f),
			TEXT("定位增益：客户端对抗 0.20 + 全队削韧 +0.20"));
		Reason.Reset();
		const bool bCanReady = GM->CanStartDungeon(PC, false, &Reason);
		Check(bCanReady && GM->GetDungeonHostStartHint(PC).Contains(TEXT("可以开始")), FString::Printf(TEXT("全员准备+定位合法后可以开始（%s / %s）"), *Reason, *GM->GetDungeonHostStartHint(PC)));
		UE_LOG(LogTemp, Display, TEXT("[S4RoomTest] HOST_ROLE_READY_OK"));
		SubStart = Now;
		break;
	}

	case EStage::HostWaitDungeon:
	{
		if (!World->GetMapName().Contains(TEXT("L_CombatDungeon")) || !Session->IsDungeonWorld() || !GS || !GS->IsInDungeon()
			|| GS->GetDungeonWave() != 1 || CountAliveMobs(World) != 4 || Session->GetMemberCount() != 2 || !HostHero || !ClientHero || Now - StageStart < 2.0)
		{
			return;
		}
		Check(GS->GetDungeonId() == TEXT("Dungeon_S4") && FMath::IsNearlyEqual(GS->GetDungeonRequiredGlory(), 10.f, 0.01f), FString::Printf(TEXT("进本：副本 %s 要求荣耀 %g"), *GS->GetDungeonId(), GS->GetDungeonRequiredGlory()));
		Check(FMath::IsNearlyEqual(GS->GetDungeonTimeLimit(), 900.f, 1.f) && GS->GetDungeonRevivesRemaining() == 5 && GS->GetDungeonCheckpoint() == 0,
			FString::Printf(TEXT("进本：时限 900s / 复活 5 / 检查点 0（%.0f / %d / %d）"), GS->GetDungeonTimeLimit(), GS->GetDungeonRevivesRemaining(), GS->GetDungeonCheckpoint()));
		{
			TMap<FString, int32> Ids;
			for (TActorIterator<ATrainMob> It(World); It; ++It)
			{
				if (*It && !It->IsDead())
				{
					Ids.FindOrAdd(It->GetEnemyDefinitionId().ToString()) += 1;
				}
			}
			Check(CountAliveMobs(World) == 4 && Ids.FindRef(TEXT("Mob_Melee")) == 2 && Ids.FindRef(TEXT("Mob_Ranged")) == 1 && Ids.FindRef(TEXT("Mob_Charge")) == 1,
				FString::Printf(TEXT("第 1 波：4 只固定混合小怪（近战 %d / 远程 %d / 突进 %d）"), Ids.FindRef(TEXT("Mob_Melee")), Ids.FindRef(TEXT("Mob_Ranged")), Ids.FindRef(TEXT("Mob_Charge"))));
		}
		Check(HostHero && !HostHero->IsDowned() && !HostHero->IsDead() && ClientHero && !ClientHero->IsDowned() && !ClientHero->IsDead(), TEXT("进本：房主与客户端英雄存活"));
		Check(FVector::Dist2D(HostHero->GetActorLocation(), GS->GetDungeonCheckpointLocation()) < 260.f && FVector::Dist2D(ClientHero->GetActorLocation(), GS->GetDungeonCheckpointLocation()) < 260.f,
			FString::Printf(TEXT("进本：两人在检查点 0 附近（房主 %s / 客户端 %s / 检查点 %s）"), *HostHero->GetActorLocation().ToString(), *ClientHero->GetActorLocation().ToString(), *GS->GetDungeonCheckpointLocation().ToString()));
		Check(HostPS && HostPS->GetGlorySnapshot() == 20 && ClientPS && ClientPS->GetGlorySnapshot() == 20,
			FString::Printf(TEXT("进本：荣耀快照 房主 %d / 客户端 %d"), HostPS ? HostPS->GetGlorySnapshot() : -1, ClientPS ? ClientPS->GetGlorySnapshot() : -1));

		// 远距离小怪不会仇恨，安全进行倒地/救援测试。
		HostHero->SetActorLocation(FVector(-1200.f, -1200.f, 100.f), false, nullptr, ETeleportType::TeleportPhysics);
		ClientHero->SetActorLocation(FVector(-1050.f, -1200.f, 100.f), false, nullptr, ETeleportType::TeleportPhysics);
		UE_LOG(LogTemp, Display, TEXT("[S4RoomTest] HOST_DUNGEON_ENTERED"));
		Enter(EStage::HostDownClientA, 10.f);
		break;
	}

	case EStage::HostDownClientA:
	{
		if (Now - StageStart < 0.6 || !ClientHero || !GS || !HostHero)
		{
			return;
		}
		ATrainMob* WaveMob = nullptr;
		for (TActorIterator<ATrainMob> It(World); It; ++It)
		{
			if (*It && !It->IsDead())
			{
				WaveMob = *It;
				break;
			}
		}
		Check(WaveMob != nullptr && ClientHero->IsAlive() && !ClientHero->IsDowned(), TEXT("倒地测试：存活小怪与客户端满状态英雄就绪"));
		if (!WaveMob)
		{
			Finish();
			return;
		}
		UTrainCombatLibrary::ApplyDamage(WaveMob->GetTrainASC(), ClientHero->GetTrainASC(), 100000.f, TrainGameplayTags::Damage_Enemy_Basic);
		Check(ClientHero->IsDowned(), TEXT("击倒客户端英雄（进入倒地状态：bDead+bDowned）"));
		Check(GS->GetDungeonRevivesRemaining() == 5, FString::Printf(TEXT("第一次倒地不消耗共享复活（%d）"), GS->GetDungeonRevivesRemaining()));
		Check(ClientHero->GetDownedRemaining() > 14.f && ClientHero->GetDownedRemaining() <= 15.5f, FString::Printf(TEXT("倒地保护 15s（剩余 %.1f）"), ClientHero->GetDownedRemaining()));
		UE_LOG(LogTemp, Display, TEXT("[S4RoomTest] HOST_CLIENT_DOWNED_A"));
		Enter(EStage::HostWaitClientDownedA, 20.f);
		break;
	}

	case EStage::HostWaitClientDownedA:
	{
		if (!ClientHero)
		{
			return;
		}
		if (!ClientHero->IsDowned() || ClientHero->GetDownedRemaining() > 0.05f)
		{
			return;
		}
		Enter(EStage::HostRescueClient, 5.f);
		break;
	}

	case EStage::HostRescueClient:
	{
		if (Now - StageStart < 0.1 || !HostHero || !ClientHero || !GM || !GS)
		{
			return;
		}
		const float Dist = FVector::Dist2D(HostHero->GetActorLocation(), ClientHero->GetActorLocation());
		GM->HandleInteract(PC);
		Check(Dist <= 350.f && HostHero->IsRescuingHero() && HostHero->GetRescueTarget() == ClientHero,
			FString::Printf(TEXT("倒地 15s 后房主按住 F 开始救援客户端（距离 %.0f，救援中=%d）"), Dist, HostHero->IsRescuingHero() ? 1 : 0));
		UE_LOG(LogTemp, Display, TEXT("[S4RoomTest] HOST_RESCUE_STARTED"));
		Enter(EStage::HostWaitRescueDone, 10.f);
		break;
	}

	case EStage::HostWaitRescueDone:
	{
		if (!ClientHero || !GS)
		{
			return;
		}
		if (ClientHero->IsDowned())
		{
			return;
		}
		Check(!ClientHero->IsDead() && FMath::IsNearlyEqual(ClientHero->GetVitalAttributeSet()->GetHealth(), 1000.f, 1.5f),
			FString::Printf(TEXT("被救援后客户端 100%% 满血复活（%.1f）"), ClientHero->GetVitalAttributeSet()->GetHealth()));
		Check(GS->GetDungeonRevivesRemaining() == 4, FString::Printf(TEXT("被救援消耗 1 次共享复活（5→%d）"), GS->GetDungeonRevivesRemaining()));
		UE_LOG(LogTemp, Display, TEXT("[S4RoomTest] HOST_RESCUE_OK"));
		Enter(EStage::HostDownClientB, 5.f);
		break;
	}

	case EStage::HostDownClientB:
	{
		if (Now - StageStart < 0.5 || !ClientHero || !GS || !HostHero)
		{
			return;
		}
		ATrainMob* WaveMob = nullptr;
		for (TActorIterator<ATrainMob> It(World); It; ++It)
		{
			if (*It && !It->IsDead())
			{
				WaveMob = *It;
				break;
			}
		}
		if (!WaveMob)
		{
			Check(false, TEXT("第二次倒地测试缺少存活小怪"));
			Finish();
			return;
		}
		UTrainCombatLibrary::ApplyDamage(WaveMob->GetTrainASC(), ClientHero->GetTrainASC(), 100000.f, TrainGameplayTags::Damage_Enemy_Basic);
		Check(ClientHero->IsDowned(), TEXT("客户端英雄再次倒地"));
		Check(GS->GetDungeonRevivesRemaining() == 4, FString::Printf(TEXT("再次倒地复活次数仍为 4（%d）"), GS->GetDungeonRevivesRemaining()));
		UE_LOG(LogTemp, Display, TEXT("[S4RoomTest] HOST_CLIENT_DOWNED_B"));
		Enter(EStage::HostWaitSelfRevive, 30.f);
		break;
	}

	case EStage::HostWaitSelfRevive:
	{
		if (!ClientHero || !GS)
		{
			return;
		}
		if (ClientHero->IsDowned())
		{
			return;
		}
		Check(!ClientHero->IsDead() && FMath::IsNearlyEqual(ClientHero->GetVitalAttributeSet()->GetHealth(), 1000.f, 1.5f),
			FString::Printf(TEXT("客户端 15s 后 F 自救 100%% 满血（%.1f）"), ClientHero->GetVitalAttributeSet()->GetHealth()));
		Check(GS->GetDungeonRevivesRemaining() == 3, FString::Printf(TEXT("自救消耗 1 次共享复活（4→%d）"), GS->GetDungeonRevivesRemaining()));
		UE_LOG(LogTemp, Display, TEXT("[S4RoomTest] HOST_SELF_REVIVE_OK"));
		Enter(EStage::HostKillWave1, 5.f);
		break;
	}

	case EStage::HostKillWave1:
	{
		if (Now - StageStart < 0.2 || !HostHero)
		{
			return;
		}
		for (TActorIterator<ATrainMob> It(World); It; ++It)
		{
			ATrainMob* Mob = *It;
			if (Mob && !Mob->IsDead())
			{
				UTrainCombatLibrary::ApplyDamage(HostHero->GetTrainASC(), Mob->GetTrainASC(), 10000.f, TrainGameplayTags::Damage_Hero_Q);
			}
		}
		Check(CountAliveMobs(World) == 0, FString::Printf(TEXT("第 1 波清空，无存活小怪（实际 %d）"), CountAliveMobs(World)));
		UE_LOG(LogTemp, Display, TEXT("[S4RoomTest] HOST_WAVE1_CLEARED"));
		Enter(EStage::HostWaitCheckpoint1, 20.f);
		break;
	}

	case EStage::HostWaitCheckpoint1:
	{
		if (!GS || !HostHero || !ClientHero)
		{
			return;
		}
		if (GS->GetDungeonCheckpoint() != 1 || GS->GetDungeonWave() != 2 || !GS->IsBossActive() || GS->GetBossId() != TEXT("Boss_1") || !FindBoss(World, TEXT("Boss_1")) || Now - StageStart < 0.5)
		{
			return;
		}
		Check(GS->GetDungeonCheckpoint() == 1, TEXT("检查点 1 已激活"));
		Check(GS->GetDungeonWave() == 2 && GS->GetDungeonRevivesRemaining() == 5, FString::Printf(TEXT("检查点 1：进入第 2 波且复活次数恢复 5（wave=%d 复活=%d）"), GS->GetDungeonWave(), GS->GetDungeonRevivesRemaining()));
		Check(!HostHero->IsDowned() && !HostHero->IsDead() && FMath::IsNearlyEqual(HostHero->GetVitalAttributeSet()->GetHealth(), 1000.f, 1.5f)
			&& !ClientHero->IsDowned() && !ClientHero->IsDead() && FMath::IsNearlyEqual(ClientHero->GetVitalAttributeSet()->GetHealth(), 1000.f, 1.5f),
			TEXT("检查点 1：全队（两人）满血满状态"));
		Check(FVector::Dist2D(HostHero->GetActorLocation(), GS->GetDungeonCheckpointLocation()) < 260.f && FVector::Dist2D(ClientHero->GetActorLocation(), GS->GetDungeonCheckpointLocation()) < 260.f,
			FString::Printf(TEXT("检查点 1：两人被传送回检查点附近（房主 %s / 客户端 %s）"), *HostHero->GetActorLocation().ToString(), *ClientHero->GetActorLocation().ToString()));
		UE_LOG(LogTemp, Display, TEXT("[S4RoomTest] HOST_CHECKPOINT1_OK"));
		Enter(EStage::HostBoss1Checks, 5.f);
		break;
	}

	case EStage::HostBoss1Checks:
	{
		if (Now - StageStart < 0.3 || !HostHero || !ClientHero || !HostPS || !ClientPS || !GS)
		{
			return;
		}
		ATrainBoss* Boss = FindBoss(World, TEXT("Boss_1"));
		if (!Boss)
		{
			return;
		}
		Check(GS->GetBossId() == TEXT("Boss_1") && FMath::IsNearlyEqual(Boss->GetHealthValue(), 6000.f, 1.f) && FMath::IsNearlyEqual(Boss->GetToughnessValue(), 600.f, 1.f),
			FString::Printf(TEXT("Boss_1：生命 %.0f / 韧性 %.0f"), Boss->GetHealthValue(), Boss->GetToughnessValue()));
		Check(HostPS->GetGlorySnapshot() == 20 && ClientPS->GetGlorySnapshot() == 20, TEXT("Boss 战：荣耀快照保持 20/20"));
		Check(FMath::IsNearlyEqual(UTrainCombatLibrary::GetGloryDamageMultiplier(HostHero, true), 1.10f, 0.001f)
			&& FMath::IsNearlyEqual(UTrainCombatLibrary::GetGloryDamageMultiplier(ClientHero, true), 1.10f, 0.001f)
			&& FMath::IsNearlyEqual(UTrainCombatLibrary::GetGloryDamageMultiplier(HostHero, false), 0.90f, 0.001f),
			TEXT("Boss 战：荣耀快照 20 → 伤害 1.10 / 承伤 0.90"));
		UTrainCombatLibrary::ApplyDamage(HostHero->GetTrainASC(), Boss->GetTrainASC(), 100000.f, TrainGameplayTags::Damage_Hero_Q);
		Check(Boss->IsDead(), TEXT("Boss_1 被击败"));
		UE_LOG(LogTemp, Display, TEXT("[S4RoomTest] HOST_BOSS1_KILLED"));
		Enter(EStage::HostWaitBoss2, 20.f);
		break;
	}

	case EStage::HostWaitBoss2:
	{
		if (!GS || !HostHero || !ClientHero
			|| GS->GetBossId() != TEXT("Boss_2") || !GS->IsBossActive() || !FindBoss(World, TEXT("Boss_2"))
			|| GS->GetDungeonCheckpoint() != 2 || GS->GetDungeonWave() != 3 || Now - StageStart < 0.5)
		{
			return;
		}
		Check(GS->GetDungeonWave() == 3 && GS->GetDungeonCheckpoint() == 2 && GS->GetDungeonRevivesRemaining() == 5,
			FString::Printf(TEXT("检查点 2：进入第 3 波 Boss_2 且复活恢复 5（wave=%d 检查点=%d 复活=%d）"), GS->GetDungeonWave(), GS->GetDungeonCheckpoint(), GS->GetDungeonRevivesRemaining()));
		Check(!HostHero->IsDowned() && !HostHero->IsDead() && FMath::IsNearlyEqual(HostHero->GetVitalAttributeSet()->GetHealth(), 1000.f, 1.5f)
			&& !ClientHero->IsDowned() && !ClientHero->IsDead() && FMath::IsNearlyEqual(ClientHero->GetVitalAttributeSet()->GetHealth(), 1000.f, 1.5f),
			TEXT("检查点 2：全队（两人）满血满状态"));
		Check(FVector::Dist2D(HostHero->GetActorLocation(), GS->GetDungeonCheckpointLocation()) < 260.f && FVector::Dist2D(ClientHero->GetActorLocation(), GS->GetDungeonCheckpointLocation()) < 260.f,
			FString::Printf(TEXT("检查点 2：两人被传送回检查点附近（房主 %s / 客户端 %s）"), *HostHero->GetActorLocation().ToString(), *ClientHero->GetActorLocation().ToString()));
		UE_LOG(LogTemp, Display, TEXT("[S4RoomTest] HOST_CHECKPOINT2_OK"));
		Enter(EStage::HostBoss2Checks, 5.f);
		break;
	}

	case EStage::HostBoss2Checks:
	{
		if (Now - StageStart < 0.3 || !HostHero || !GS)
		{
			return;
		}
		ATrainBoss* Boss = FindBoss(World, TEXT("Boss_2"));
		if (!Boss)
		{
			return;
		}
		Check(GS->GetBossId() == TEXT("Boss_2") && FMath::IsNearlyEqual(Boss->GetHealthValue(), 5500.f, 1.f) && FMath::IsNearlyEqual(Boss->GetToughnessValue(), 700.f, 1.f),
			FString::Printf(TEXT("Boss_2：生命 %.0f / 韧性 %.0f"), Boss->GetHealthValue(), Boss->GetToughnessValue()));
		UTrainCombatLibrary::ApplyDamage(HostHero->GetTrainASC(), Boss->GetTrainASC(), 100000.f, TrainGameplayTags::Damage_Hero_Q);
		Check(Boss->IsDead(), TEXT("Boss_2 被击败"));
		UE_LOG(LogTemp, Display, TEXT("[S4RoomTest] HOST_BOSS2_KILLED"));
		Enter(EStage::HostWaitCleared, 20.f);
		break;
	}

	case EStage::HostWaitCleared:
	{
		if (!GS)
		{
			return;
		}
		if (!GS->IsDungeonCleared())
		{
			return;
		}
		if (SubStart <= 0.0)
		{
			SubStart = Now;
			FrozenTime = GS->GetDungeonTimeRemaining();
			return;
		}
		if (Now - SubStart < 0.6)
		{
			return;
		}
		SubStart = 0.0;
		Check(FMath::IsNearlyEqual(GS->GetDungeonTimeRemaining(), FrozenTime, 0.05f), FString::Printf(TEXT("通关：倒计时冻结（%.2f → %.2f）"), FrozenTime, GS->GetDungeonTimeRemaining()));
		Check(GS->IsChestAvailable() && GS->IsExitAvailable(), TEXT("通关：生成全队共享宝箱与副本出口"));
		Check(GS->GetDungeonCheckpoint() == 2, TEXT("通关：仍停在检查点 2"));
		UE_LOG(LogTemp, Display, TEXT("[S4RoomTest] HOST_CLEARED"));
		Enter(EStage::HostChest, 10.f);
		break;
	}

	case EStage::HostChest:
	{
		if (Now - StageStart < 0.3 || !Prof || !HostHero || !ClientHero || !GS || !GM)
		{
			return;
		}
		KeysBeforeChest = Prof->GetData().DungeonKeys;
		BagBeforeChest = Prof->GetData().Bag.Num();
		ProcBeforeChest = Prof->GetData().ProcessedRewardIds.Num();
		MailBeforeChest = Prof->GetData().Mailbox.Num();
		Check(KeysBeforeChest == 5 && BagBeforeChest == 0 && ProcBeforeChest == 1, FString::Printf(TEXT("开箱前房主档案（钥匙 %d / 背包 %d / 已处理 %d）"), KeysBeforeChest, BagBeforeChest, ProcBeforeChest));
		const bool bFarReject = !GM->RequestOpenChest(PC);
		Check(bFarReject, TEXT("宝箱：远离（>300）开箱被拒绝"));

		const FVector ChestLoc = GS->GetDungeonChestLocation();
		HostHero->SetActorLocation(FVector(ChestLoc.X, ChestLoc.Y, 100.f), false, nullptr, ETeleportType::TeleportPhysics);
		ClientHero->SetActorLocation(FVector(ChestLoc.X + 100.f, ChestLoc.Y, 100.f), false, nullptr, ETeleportType::TeleportPhysics);

		Check(GM->RequestOpenChest(PC), TEXT("宝箱：房主靠近后开箱成功"));
		KeysAfterChest = Prof->GetData().DungeonKeys;
		BagAfterChest = Prof->GetData().Bag.Num();
		ProcAfterChest = Prof->GetData().ProcessedRewardIds.Num();
		MailAfterChest = Prof->GetData().Mailbox.Num();
		Check(KeysAfterChest == KeysBeforeChest - 1, FString::Printf(TEXT("宝箱：消耗 1 把钥匙（%d → %d）"), KeysBeforeChest, KeysAfterChest));
		Check(BagAfterChest == BagBeforeChest + 3, FString::Printf(TEXT("宝箱：背包新增 2 件装备 + 1 颗宝石（%d → %d）"), BagBeforeChest, BagAfterChest));
		Check(ProcAfterChest == ProcBeforeChest + 1, FString::Printf(TEXT("宝箱：已处理奖励 +1（%d → %d）"), ProcBeforeChest, ProcAfterChest));
		Check(MailAfterChest == MailBeforeChest, FString::Printf(TEXT("宝箱：背包未满不生成邮件（%d → %d）"), MailBeforeChest, MailAfterChest));
		{
			int32 NewEquip = 0;
			int32 NewGem = 0;
			int32 NewGlory = 0;
			for (int32 i = BagBeforeChest; i < Prof->GetData().Bag.Num(); ++i)
			{
				const FTrainProfileItem& It = Prof->GetData().Bag[i];
				if (It.IsKind(TEXT("Equipment"))) { ++NewEquip; NewGlory = It.GloryLevel; }
				else if (It.IsKind(TEXT("Gem"))) { ++NewGem; }
			}
			Check(NewEquip == 2 && NewGem == 1 && (NewGlory == 22 || NewGlory == 24), FString::Printf(TEXT("宝箱：2 件装备按最高荣耀 20 +2/+4 生成、1 颗宝石（装备=%d 宝石=%d 装等=%d）"), NewEquip, NewGem, NewGlory));
		}
		Check(GS->IsChestOpenedBy(HostProfile) && !GS->IsChestOpenedBy(ClientProfile), TEXT("宝箱：仅房主记为已开启（客户端尚未开启）"));
		{
			const FString Banner = Session->GetBannerText() + TEXT("|") + Session->GetStatusMessage();
			Check(Banner.Contains(TEXT("荣耀装等")) || Banner.Contains(TEXT("宝箱")), FString::Printf(TEXT("宝箱：结果横幅可读（%s）"), *Banner));
		}
		Check(!GM->RequestOpenChest(PC), TEXT("宝箱：重复开启被拒绝"));
		Check(Prof->GetData().DungeonKeys == KeysAfterChest && Prof->GetData().Bag.Num() == BagAfterChest && Prof->GetData().ProcessedRewardIds.Num() == ProcAfterChest,
			TEXT("宝箱：重复开启不扣钥匙/不重复奖励"));
		UE_LOG(LogTemp, Display, TEXT("[S4RoomTest] HOST_CHEST_OK"));
		Enter(EStage::HostWaitClientChest, 30.f);
		break;
	}

	case EStage::HostWaitClientChest:
	{
		if (!GS || !Prof)
		{
			return;
		}
		if (!GS->IsChestOpenedBy(ClientProfile))
		{
			return;
		}
		Check(GS->GetChestOpenedProfiles().Num() == 2, FString::Printf(TEXT("宝箱：客户端独立开启后已开启人数 2（实际 %d）"), GS->GetChestOpenedProfiles().Num()));
		Check(Prof->GetData().DungeonKeys == KeysAfterChest && Prof->GetData().Bag.Num() == BagAfterChest && Prof->GetData().ProcessedRewardIds.Num() == ProcAfterChest,
			TEXT("宝箱：客户端开箱不改房主档案"));
		UE_LOG(LogTemp, Display, TEXT("[S4RoomTest] HOST_CLIENT_CHEST_OK"));
		Enter(EStage::HostExitConfirm, 5.f);
		break;
	}

	case EStage::HostExitConfirm:
	{
		if (Now - StageStart < 0.3 || !HostHero || !ClientHero || !GS || !GM)
		{
			return;
		}
		Check(!Session->IsConfirmModalOpen(), TEXT("出口：确认前无弹窗"));
		const FVector ExitLoc = GS->GetDungeonExitLocation();
		HostHero->SetActorLocation(FVector(ExitLoc.X, ExitLoc.Y, 100.f), false, nullptr, ETeleportType::TeleportPhysics);
		ClientHero->SetActorLocation(FVector(ExitLoc.X - 100.f, ExitLoc.Y, 100.f), false, nullptr, ETeleportType::TeleportPhysics);
		GM->RequestExitOrAbandon(PC);
		Check(Session->IsConfirmModalOpen(), TEXT("出口：房主在出口处请求退出弹出确认框"));
		Check(Session->GetConfirmModalTitle().Contains(TEXT("退出")) && !Session->GetConfirmModalMessage().IsEmpty(),
			FString::Printf(TEXT("出口：确认框文案（%s / %s）"), *Session->GetConfirmModalTitle(), *Session->GetConfirmModalMessage()));
		UE_LOG(LogTemp, Display, TEXT("[S4RoomTest] HOST_EXIT_CONFIRM"));
		Session->ConfirmModalAccept();
		Enter(EStage::HostWaitWorldBack, 60.f);
		break;
	}

	case EStage::HostWaitWorldBack:
	{
		if (!World->GetMapName().Contains(TEXT("L_CombatGym")) || !GS || GS->IsInDungeon() || !Session->IsHosting()
			|| Session->GetMemberCount() != 2 || !HostHero || !ClientHero || Now - StageStart < 1.5)
		{
			return;
		}
		Check(World->GetMapName().Contains(TEXT("L_CombatGym")) && !GS->IsInDungeon() && !Session->IsDungeonWorld(), TEXT("退出：全队返回大世界 L_CombatGym"));
		Check(!GS->IsDungeonCleared() && !GS->IsChestAvailable() && !GS->IsExitAvailable(), TEXT("退出：副本状态清空"));
		Check(FVector::Dist2D(HostHero->GetActorLocation(), FVector(-350.f, 500.f, 100.f)) < 400.f
			&& FVector::Dist2D(ClientHero->GetActorLocation(), FVector(-350.f, 500.f, 100.f)) < 400.f,
			FString::Printf(TEXT("退出：两人回到大世界副本入口附近（房主 %s / 客户端 %s）"), *HostHero->GetActorLocation().ToString(), *ClientHero->GetActorLocation().ToString()));
		Check(!HostHero->IsDead() && !HostHero->IsDowned() && !ClientHero->IsDead() && !ClientHero->IsDowned(), TEXT("退出：两人存活非倒地"));
		Check(Session->GetState() == ETrainSessionState::Hosting && Session->GetMemberCount() == 2 && HasMemberWithProfile(ClientProfile), TEXT("退出：队伍保留（房主+客户端 2 人）"));
		Check(Prof && Prof->GetData().DungeonKeys == KeysAfterChest && Prof->GetData().Bag.Num() == BagAfterChest && Prof->GetData().ProcessedRewardIds.Num() == ProcAfterChest,
			FString::Printf(TEXT("退出：房主档案保持通关后状态（钥匙 %d / 背包 %d / 已处理 %d）"), Prof ? Prof->GetData().DungeonKeys : -1, Prof ? Prof->GetData().Bag.Num() : -1, Prof ? Prof->GetData().ProcessedRewardIds.Num() : -1));
		Check(!Session->IsConfirmModalOpen(), TEXT("退出：确认框已关闭"));
		UE_LOG(LogTemp, Display, TEXT("[S4RoomTest] HOST_EXIT_WORLD_OK"));
		Enter(EStage::HostSecondRun, 5.f);
		break;
	}

	case EStage::HostSecondRun:
	{
		if (Now - StageStart < 0.6 || !Prof || !GS || !GM || !HostPS || !ClientPS || !ClientHero || !HostHero)
		{
			return;
		}
		Check(!GS->IsInDungeon() && !GM->IsDungeonWorld() && Prof->GetData().DungeonKeys == KeysAfterChest,
			FString::Printf(TEXT("二次进本前：大世界状态且钥匙保持 %d"), Prof->GetData().DungeonKeys));
		GM->RequestSetRole(PC, FName(TEXT("Assault")));
		ClientPC->ServerSetRole(TEXT("Confront"));
		Check(HostPS->GetRoleId() == TEXT("Assault") && ClientPS->GetRoleId() == TEXT("Confront"), TEXT("二次进本前定位：房主强攻 / 客户端对抗"));
		// 真实组队流程补 2 名 AI 队友（房主 + 客户端 + 2 AI = 4 人）：验证带 AI 时客户端也能随队进本。
		while (GS->GetAICompanions().Num() < 2)
		{
			if (!GM->AddAICompanion(GS->GetAICompanions().Num() == 0 ? TEXT("Companion_Mu") : TEXT("Companion_Man")))
			{
				break;
			}
		}
		Check(GS->GetAICompanions().Num() == 2, FString::Printf(TEXT("二次进本前：房主补 2 名 AI 队友（实际 %d）"), GS->GetAICompanions().Num()));
		HostHero->SetActorLocation(Session->GetEntranceLocation() + FVector(0.f, 0.f, 100.f), false, nullptr, ETeleportType::TeleportPhysics);
		GM->RequestSetReady(PC, true);
		ClientPC->ServerSetReady(true);
		Check(HostPS->IsReady() && ClientPS->IsReady(), TEXT("二次进本前：双方已准备"));
		FString Reason;
		const bool bCan = GM->CanStartDungeon(PC, false, &Reason);
		Check(bCan, FString::Printf(TEXT("二次进本前：CanStartDungeon（房主+客户端+2AI=4 人，%s）"), *Reason));
		Check(GM->RequestStartDungeon(PC, false), TEXT("房主二次开始副本（含 2 名 AI 队友）"));
		Enter(EStage::HostWaitSecondDungeon, 60.f);
		break;
	}

	case EStage::HostWaitSecondDungeon:
	{
		if (!World->GetMapName().Contains(TEXT("L_CombatDungeon")) || !Session->IsDungeonWorld() || !GS || !GS->IsInDungeon()
			|| GS->GetDungeonWave() != 1 || CountAliveMobs(World) != 4 || Session->GetMemberCount() != 2 || !HostHero || !ClientHero
			|| GS->GetAICompanions().Num() != 2 || Now - StageStart < 2.0)
		{
			return;
		}
		Check(!GS->IsDungeonCleared() && !GS->IsChestAvailable() && !GS->IsExitAvailable(), TEXT("二次进本：未通关/无宝箱/无出口"));
		Check(GS->GetDungeonRevivesRemaining() == 5 && GS->GetDungeonCheckpoint() == 0, TEXT("二次进本：复活 5 / 检查点 0"));
		Check(Prof && Prof->GetData().DungeonKeys == KeysAfterChest && Prof->GetData().Bag.Num() == BagAfterChest && Prof->GetData().ProcessedRewardIds.Num() == ProcAfterChest,
			FString::Printf(TEXT("二次进本：不扣钥匙/不改背包（钥匙 %d / 背包 %d / 已处理 %d）"), Prof ? Prof->GetData().DungeonKeys : -1, Prof ? Prof->GetData().Bag.Num() : -1, Prof ? Prof->GetData().ProcessedRewardIds.Num() : -1));
		Check(!HostHero->IsDowned() && !HostHero->IsDead() && !ClientHero->IsDowned() && !ClientHero->IsDead(), TEXT("二次进本：两人存活"));
		{
			// 断线/恢复后 AI 队友仍在副本内（不丢失、不重复）。
			int32 ValidAICount = 0;
			bool bAINearCheckpoint = true;
			for (const ATrainAICompanion* C : GS->GetAICompanions())
			{
				if (IsValid(C) && !C->IsDead())
				{
					++ValidAICount;
					if (FVector::Dist2D(C->GetActorLocation(), GS->GetDungeonCheckpointLocation()) > 700.f)
					{
						bAINearCheckpoint = false;
					}
				}
			}
			Check(ValidAICount == 2 && bAINearCheckpoint, FString::Printf(TEXT("带 AI 进本：房主+客户端+2 AI 都在 L_CombatDungeon（存活 AI=%d 靠近检查点=%d）"), ValidAICount, bAINearCheckpoint ? 1 : 0));
		}
		UE_LOG(LogTemp, Display, TEXT("[S4RoomTest] HOST_SECOND_DUNGEON_OK"));
		Enter(EStage::HostAIAttackTest, 10.f);
		break;
	}

	case EStage::HostAIAttackTest:
	{
		if (!GS || !HostHero || !ClientHero || GS->GetAICompanions().Num() != 2)
		{
			return;
		}
		if (Now - StageStart < 0.3)
		{
			return;
		}
		if (AIWipePhase == 0)
		{
			AIWipePhase = 1;
			AITestMobHealthBefore = SumAliveMobHealth(World);
			// 把房主与两名 AI 放到战斗房间入口外（客户端留在检查点安全区），AI 距最近小怪约 700cm
			// （大于攻击停止距离 350+20，小于参战距离 1100），观察 AI 主动接近并接敌。
			HostHero->SetActorLocation(FVector(0.f, 1000.f, 100.f), false, nullptr, ETeleportType::TeleportPhysics);
			ClientHero->SetActorLocation(FVector(0.f, -300.f, 100.f), false, nullptr, ETeleportType::TeleportPhysics);
			if (ATrainAICompanion* A0 = Cast<ATrainAICompanion>(GS->GetAICompanions()[0]))
			{
				A0->SetActorLocation(FVector(0.f, 1050.f, 100.f), false, nullptr, ETeleportType::TeleportPhysics);
				AITestStartLoc0 = A0->GetActorLocation();
			}
			if (ATrainAICompanion* A1 = Cast<ATrainAICompanion>(GS->GetAICompanions()[1]))
			{
				A1->SetActorLocation(FVector(90.f, 1030.f, 100.f), false, nullptr, ETeleportType::TeleportPhysics);
				AITestStartLoc1 = A1->GetActorLocation();
			}
			if (!bAIControllerChecked)
			{
				bAIControllerChecked = true;
				bool bAllHaveController = true;
				for (const ATrainAICompanion* C : GS->GetAICompanions())
				{
					if (!C || C->GetController() == nullptr)
					{
						bAllHaveController = false;
					}
				}
				Check(bAllHaveController, TEXT("AI 移动：副本内每名 AI 队友都被控制器占有（移动组件才执行移动输入）"));
			}
			return;
		}
		const float NowHealth = SumAliveMobHealth(World);
		if (NowHealth < AITestMobHealthBefore - 1.f)
		{
			Check(true, FString::Printf(TEXT("AI 打怪：副本内 AI 主动攻击小怪（小怪总生命 %.0f→%.0f）"), AITestMobHealthBefore, NowHealth));
			bAIAttackObserved = true;
			// 副本内 AI 不能只原地开火：从战斗房间入口接近小怪必须产生实际位移。
			{
				ATrainAICompanion* A0 = GS->GetAICompanions().Num() > 0 ? Cast<ATrainAICompanion>(GS->GetAICompanions()[0]) : nullptr;
				ATrainAICompanion* A1 = GS->GetAICompanions().Num() > 1 ? Cast<ATrainAICompanion>(GS->GetAICompanions()[1]) : nullptr;
				const float Moved0 = A0 ? FVector::Dist2D(A0->GetActorLocation(), AITestStartLoc0) : 0.f;
				const float Moved1 = A1 ? FVector::Dist2D(A1->GetActorLocation(), AITestStartLoc1) : 0.f;
				Check(Moved0 > 50.f || Moved1 > 50.f, FString::Printf(TEXT("AI 移动：副本内 AI 主动接近小怪并产生位移（AI0 %.0fcm，AI1 %.0fcm）"), Moved0, Moved1));
			}
			// 立刻撤回检查点安全区，避免 AI 继续清波影响后续倒地/团灭用例。
			HostHero->SetActorLocation(FVector(0.f, -300.f, 100.f), false, nullptr, ETeleportType::TeleportPhysics);
			ClientHero->SetActorLocation(FVector(-130.f, -300.f, 100.f), false, nullptr, ETeleportType::TeleportPhysics);
			if (ATrainAICompanion* A0 = Cast<ATrainAICompanion>(GS->GetAICompanions()[0]))
			{
				A0->SetActorLocation(FVector(-160.f, -180.f, 100.f), false, nullptr, ETeleportType::TeleportPhysics);
			}
			if (ATrainAICompanion* A1 = Cast<ATrainAICompanion>(GS->GetAICompanions()[1]))
			{
				A1->SetActorLocation(FVector(160.f, -180.f, 100.f), false, nullptr, ETeleportType::TeleportPhysics);
			}
			AIWipePhase = 0;
			UE_LOG(LogTemp, Display, TEXT("[S4RoomTest] HOST_AI_ATTACK_OK"));
			Enter(EStage::HostDownAIsForWipe, 10.f);
		}
		else if (Now - StageStart > 5.0)
		{
			Check(false, TEXT("AI 打怪：副本内 AI 5s 内未对小怪造成伤害"));
			Finish();
		}
		break;
	}

	case EStage::HostDownAIsForWipe:
	{
		if (!GS || !HostHero || !ClientHero || GS->GetAICompanions().Num() != 2 || Now - StageStart < 0.4)
		{
			return;
		}
		ATrainAICompanion* AI0 = Cast<ATrainAICompanion>(GS->GetAICompanions()[0]);
		ATrainAICompanion* AI1 = Cast<ATrainAICompanion>(GS->GetAICompanions()[1]);
		if (!AI0 || !AI1 || AI1->IsDead())
		{
			Check(false, TEXT("AI 团灭用例：第二名 AI 存活就绪"));
			Finish();
			return;
		}
		if (AIWipePhase == 0)
		{
			AIWipePhase = 1;
			// 1) AI 倒地：不消耗复活次数、不立即团灭（玩家都还站着）。
			// 前一步 AI 已在小怪战斗中倒地时直接沿用（同样证明 AI 与玩家一样会倒地）。
			if (!AI0->IsDead())
			{
				KnockDownWithMobDamage(World, AI0);
			}
			Check(AI0->IsDead() && AI0->IsDowned(), TEXT("AI 队友与玩家一样会倒地（副本内不自动重生）"));
			Check(AI0->GetDownedRemaining() > 14.f && AI0->GetDownedRemaining() <= 15.5f, FString::Printf(TEXT("AI 倒地保护 15s（剩余 %.1f）"), AI0->GetDownedRemaining()));
			Check(GS->GetDungeonRevivesRemaining() == 5, FString::Printf(TEXT("AI 倒地不消耗共享复活（%d）"), GS->GetDungeonRevivesRemaining()));
			Check(GS->IsInDungeon() && GS->GetDungeonCheckpoint() == 0 && !HostHero->IsDowned(), TEXT("AI 倒地但玩家/另一名 AI 站立：不触发团灭"));
			// 2) 房主倒地（客户端 + AI1 仍站立）：不团灭。
			KnockDownWithMobDamage(World, HostHero);
			Check(HostHero->IsDead() && HostHero->IsDowned(), TEXT("房主倒地（进入倒地状态）"));
			AIWaitStart = Now;
			return;
		}
		if (AIWipePhase == 1)
		{
			// 等待几帧确认未团灭（房主倒地但客户端/AI1 站立）。
			if (Now - AIWaitStart < 0.4)
			{
				return;
			}
			Check(GS->IsInDungeon() && GS->GetDungeonCheckpoint() == 0 && HostHero->IsDowned() && !ClientHero->IsDead() && !AI1->IsDead(),
				TEXT("仅房主倒地（客户端与 AI 站立）：不团灭回检查点"));
			// 3) 客户端倒地（真人全倒，但 AI1 仍站立）：仍不团灭。
			KnockDownWithMobDamage(World, ClientHero);
			Check(ClientHero->IsDead() && ClientHero->IsDowned(), TEXT("客户端倒地（进入倒地状态）"));
			AIWaitStart = Now;
			AIWipePhase = 2;
			return;
		}
		if (AIWipePhase == 2)
		{
			if (Now - AIWaitStart < 0.4)
			{
				return;
			}
			Check(GS->IsInDungeon() && GS->GetDungeonCheckpoint() == 0 && HostHero->IsDowned() && ClientHero->IsDowned() && !AI1->IsDowned(),
				TEXT("所有玩家倒地但仍有 AI 站立：不触发团灭"));
			Check(GS->GetDungeonRevivesRemaining() == 5, FString::Printf(TEXT("未团灭：共享复活次数保持 5（%d）"), GS->GetDungeonRevivesRemaining()));
			UE_LOG(LogTemp, Display, TEXT("[S4RoomTest] HOST_ALL_HUMANS_DOWNED_NO_WIPE"));
			// 4) AI1 也倒地 → 所有玩家与 AI 都倒地 → 团灭回检查点。
			KnockDownWithMobDamage(World, AI1);
			Check(AI1->IsDead() && AI1->IsDowned(), TEXT("最后一名 AI 倒地（全员倒地）"));
			AIWipePhase = 0;
			Enter(EStage::HostWaitAllDownedRestore, 20.f);
		}
		break;
	}

	case EStage::HostWaitAllDownedRestore:
	{
		if (!GS || !HostHero || !ClientHero || GS->GetAICompanions().Num() != 2)
		{
			return;
		}
		ATrainAICompanion* AI0 = Cast<ATrainAICompanion>(GS->GetAICompanions()[0]);
		ATrainAICompanion* AI1 = Cast<ATrainAICompanion>(GS->GetAICompanions()[1]);
		if (!AI0 || !AI1 || !AI0->IsAlive() || !AI1->IsAlive() || HostHero->IsDead() || ClientHero->IsDead())
		{
			return;
		}
		if (CountAliveMobs(World) != 4 || GS->GetDungeonWave() != 1 || Now - StageStart < 0.5)
		{
			return;
		}
		const FVector CP = GS->GetDungeonCheckpointLocation();
		Check(GS->IsInDungeon() && !GS->IsDungeonCleared() && GS->GetDungeonCheckpoint() == 0, TEXT("全员（玩家+AI）倒地：触发团灭并回到检查点 0"));
		Check(!HostHero->IsDowned() && !HostHero->IsDead() && FMath::IsNearlyEqual(HostHero->GetVitalAttributeSet()->GetHealth(), 1000.f, 1.5f),
			FString::Printf(TEXT("团灭恢复：房主满血存活（%.1f）"), HostHero->GetVitalAttributeSet()->GetHealth()));
		Check(!ClientHero->IsDowned() && !ClientHero->IsDead() && FMath::IsNearlyEqual(ClientHero->GetVitalAttributeSet()->GetHealth(), 1000.f, 1.5f),
			FString::Printf(TEXT("团灭恢复：客户端满血存活（%.1f）"), ClientHero->GetVitalAttributeSet()->GetHealth()));
		Check(GS->GetDungeonRevivesRemaining() == 5, FString::Printf(TEXT("团灭恢复：共享复活次数重置 5（%d）"), GS->GetDungeonRevivesRemaining()));
		Check(FVector::Dist2D(HostHero->GetActorLocation(), CP) < 260.f && FVector::Dist2D(ClientHero->GetActorLocation(), CP) < 260.f,
			TEXT("团灭恢复：玩家回到最近检查点附近"));
		// AI 不得消失：数量不变、仍存活满血、一起回到检查点。
		Check(IsValid(AI0) && IsValid(AI1) && !AI0->IsDead() && !AI1->IsDead() && !AI0->IsDowned() && !AI1->IsDowned(),
			TEXT("团灭恢复后 AI 队友不消失（2 名 AI 均存活且非倒地）"));
		Check(FMath::IsNearlyEqual(AI0->GetVitalAttributeSet()->GetHealth(), AI0->GetVitalAttributeSet()->GetMaxHealth(), 1.5f)
			&& FMath::IsNearlyEqual(AI1->GetVitalAttributeSet()->GetHealth(), AI1->GetVitalAttributeSet()->GetMaxHealth(), 1.5f),
			TEXT("团灭恢复：AI 队友满血"));
		Check(FVector::Dist2D(AI0->GetActorLocation(), CP) < 400.f && FVector::Dist2D(AI1->GetActorLocation(), CP) < 400.f,
			FString::Printf(TEXT("团灭恢复：AI 回到检查点附近（%s / %s）"), *AI0->GetActorLocation().ToString(), *AI1->GetActorLocation().ToString()));
		Check(CountAliveMobs(World) == 4, FString::Printf(TEXT("团灭恢复：第 1 波重打并重新刷出 4 只小怪（实际 %d）"), CountAliveMobs(World)));
		UE_LOG(LogTemp, Display, TEXT("[S4RoomTest] HOST_WIPE_RESTORE_AI_OK"));
		Enter(EStage::HostAIReviveTest, 28.f);
		break;
	}

	case EStage::HostAIReviveTest:
	{
		if (!GS || !HostHero || !ClientHero || GS->GetAICompanions().Num() != 2)
		{
			return;
		}
		ATrainAICompanion* AI0 = Cast<ATrainAICompanion>(GS->GetAICompanions()[0]);
		ATrainAICompanion* AI1 = Cast<ATrainAICompanion>(GS->GetAICompanions()[1]);
		if (!AI0 || !AI1)
		{
			return;
		}
		if (AIWipePhase == 0)
		{
			if (Now - StageStart < 0.3)
			{
				return;
			}
			AIWipePhase = 1;
			KnockDownWithMobDamage(World, AI0);
			Check(AI0->IsDead() && AI0->IsDowned(), TEXT("AI 复活用例：再次击倒 AI0（倒地）"));
			Check(GS->GetDungeonRevivesRemaining() == 5, FString::Printf(TEXT("AI 倒地不立即扣除共享复活（%d）"), GS->GetDungeonRevivesRemaining()));
			// 保护期内按 F 无效。
			GM->HandleInteract(PC);
			Check(!HostHero->IsPlayerRevivingAI(), TEXT("AI 倒地保护期内队友按住 F 无法开始救援"));
			AIWaitStart = Now;
			return;
		}
		if (AIWipePhase == 1)
		{
			if (AI0->GetDownedRemaining() > 0.f)
			{
				return;
			}
			// 15s 保护结束：房主靠近倒地 AI0 按住 F（等效 GM->HandleInteract，与玩家救援同一入口）。
			if (FVector::Dist2D(HostHero->GetActorLocation(), AI0->GetActorLocation()) > 300.f)
			{
				HostHero->SetActorLocation(AI0->GetActorLocation() + FVector(60.f, 0.f, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
			}
			const float Dist = FVector::Dist2D(HostHero->GetActorLocation(), AI0->GetActorLocation());
			GM->HandleInteract(PC);
			Check(HostHero->IsPlayerRevivingAI() && HostHero->GetReviveAITarget() == AI0,
				FString::Printf(TEXT("AI 倒地 15s 保护结束后房主按住 F 开始复活 AI（距离 %.0f，读条中=%d）"), Dist, HostHero->IsPlayerRevivingAI() ? 1 : 0));
			AIWaitStart = Now;
			AIWipePhase = 2;
			return;
		}
		if (AIWipePhase == 2)
		{
			if (AI0->IsDead())
			{
				if (Now - AIWaitStart > 8.0)
				{
					Check(false, TEXT("AI 复活用例：读条超时未完成"));
					Finish();
				}
				return;
			}
			GM->HandleInteractReleased(PC);
			Check(!HostHero->IsPlayerRevivingAI(), TEXT("AI 救起后读条状态清理"));
			Check(AI0->IsAlive() && !AI0->IsDowned() && FMath::IsNearlyEqual(AI0->GetVitalAttributeSet()->GetHealth(), AI0->GetVitalAttributeSet()->GetMaxHealth(), 1.5f),
				FString::Printf(TEXT("AI 被队友按住 F 救起：满血存活（%.1f/%.1f）"), AI0->GetVitalAttributeSet()->GetHealth(), AI0->GetVitalAttributeSet()->GetMaxHealth()));
			Check(GS->GetDungeonRevivesRemaining() == 4, FString::Printf(TEXT("救起 AI 消耗 1 次共享复活（5→%d）"), GS->GetDungeonRevivesRemaining()));
			AIWipePhase = 0;
			UE_LOG(LogTemp, Display, TEXT("[S4RoomTest] HOST_AI_REVIVED_OK"));
			Enter(EStage::HostWaitRejectedWindow, 8.f);
		}
		break;
	}

	case EStage::HostWaitRejectedWindow:
	{
		if (!GS || !GM)
		{
			return;
		}
		if (Now - StageStart < 6.0)
		{
			return;
		}
		Check(GS->IsInDungeon() && GM->IsDungeonWorld() && CountAliveMobs(World) == 4, TEXT("Rejected 窗口：房主仍在副本中（等待连接被拒进程完成）"));
		Enter(EStage::HostAbandonConfirm, 5.f);
		break;
	}

	case EStage::HostAbandonConfirm:
	{
		if (Now - StageStart < 0.2 || !GS || !GM)
		{
			return;
		}
		Check(!GS->IsDungeonCleared(), TEXT("放弃：副本尚未通关"));
		GM->RequestExitOrAbandon(PC);
		Check(Session->IsConfirmModalOpen() && Session->GetConfirmModalTitle().Contains(TEXT("放弃")),
			FString::Printf(TEXT("放弃：弹出中途放弃确认框（%s）"), *Session->GetConfirmModalTitle()));
		UE_LOG(LogTemp, Display, TEXT("[S4RoomTest] HOST_ABANDON_CONFIRM"));
		Session->ConfirmModalAccept();
		Enter(EStage::HostWaitAbandonWorld, 60.f);
		break;
	}

	case EStage::HostWaitAbandonWorld:
	{
		if (!World->GetMapName().Contains(TEXT("L_CombatGym")) || !GS || GS->IsInDungeon() || !Session->IsHosting()
			|| Session->GetMemberCount() != 2 || !HostHero || !ClientHero || Now - StageStart < 1.5)
		{
			return;
		}
		Check(World->GetMapName().Contains(TEXT("L_CombatGym")) && !GS->IsInDungeon() && !GM->IsDungeonWorld(), TEXT("放弃：全队返回大世界 L_CombatGym"));
		Check(!GS->IsDungeonCleared() && !GS->IsChestAvailable() && !GS->IsExitAvailable(), TEXT("放弃：副本状态清空"));
		Check(Prof && Prof->GetData().DungeonKeys == KeysAfterChest && Prof->GetData().Bag.Num() == BagAfterChest
			&& Prof->GetData().ProcessedRewardIds.Num() == ProcAfterChest && Prof->GetData().Mailbox.Num() == MailAfterChest,
			FString::Printf(TEXT("放弃：不改档案（钥匙 %d / 背包 %d / 已处理 %d / 邮件 %d）"), Prof ? Prof->GetData().DungeonKeys : -1, Prof ? Prof->GetData().Bag.Num() : -1, Prof ? Prof->GetData().ProcessedRewardIds.Num() : -1, Prof ? Prof->GetData().Mailbox.Num() : -1));
		Check(!HostHero->IsDead() && !HostHero->IsDowned() && !ClientHero->IsDead() && !ClientHero->IsDowned(), TEXT("放弃：两人存活"));
		Check(GS->GetAICompanions().Num() == 2 && IsValid(GS->GetAICompanions()[0]) && IsValid(GS->GetAICompanions()[1]),
			FString::Printf(TEXT("放弃：AI 队友保留（%d 名）"), GS->GetAICompanions().Num()));
		Check(!Session->IsConfirmModalOpen(), TEXT("放弃：确认框已关闭"));
		Check(Session->GetMemberCount() == 2 && HasMemberWithProfile(ClientProfile), TEXT("放弃：队伍保留（2 人）"));
		UE_LOG(LogTemp, Display, TEXT("[S4RoomTest] HOST_ABANDON_WORLD_OK"));
		// 房主先保持连接存活，等客户端完成返回大世界后的身份/档案断言再退出进程；
		// 否则房主进程退出会触发客户端 "Host closed the connection" 误判为房主离开。
		Enter(EStage::HostKeepAlive, 40.f);
		break;
	}

	case EStage::HostKeepAlive:
	{
		// 保活窗口：让客户端完成返回大世界后的断言并自行退出；客户端退出后成员数会减少，这里不检查成员数。
		if (Now - StageStart < 15.0)
		{
			return;
		}
		UE_LOG(LogTemp, Display, TEXT("[S4RoomTest] HOST_KEEPALIVE_DONE"));
		Finish();
		break;
	}

	default:
		break;
	}
}

// =====================================================================
// Client
// =====================================================================
void UTrainS4RoomTestSubsystem::TickClient()
{
	UGameInstance* GI = GetGameInstance();
	UWorld* World = GetWorld();
	UTrainSessionSubsystem* Session = GI ? GI->GetSubsystem<UTrainSessionSubsystem>() : nullptr;
	UTrainProfileSubsystem* Prof = GI ? GI->GetSubsystem<UTrainProfileSubsystem>() : nullptr;
	ATrainPlayerController* PC = GetLocalPC();
	ATrainGameState* GS = World ? World->GetGameState<ATrainGameState>() : nullptr;
	ATrainBaseHero* Hero = GetHeroForPC(PC);
	if (!Session || !World)
	{
		return;
	}
	const double Now = FPlatformTime::Seconds();
	const FString OwnProfile = GetOwnProfile();
	const FString HostProfile = TEXT("Test_S4RH");

	switch (Stage)
	{
	case EStage::Start:
		Enter(EStage::ClientWaitPersonal, 40.f);
		break;

	case EStage::ClientWaitPersonal:
	{
		if (Session->GetState() != ETrainSessionState::PersonalWorld || Session->GetMemberCount() < 1 || !PC || !PC->GetPawn() || !GS)
		{
			return;
		}
		Check(OwnProfile == TEXT("Test_S4RC1"), FString::Printf(TEXT("客户端档案为 Test_S4RC1（实际：%s）"), *OwnProfile));
		Check(InitLocalProfileForTest(TEXT("Test_S4RC1"), 5, 20), TEXT("客户端测试档案初始化（钥匙 5 / 荣耀 20）"));
		Enter(EStage::ClientJoinLoop, 30.f);
		break;
	}

	case EStage::ClientJoinLoop:
	{
		if (Session->JoinByAddress(Address))
		{
			UE_LOG(LogTemp, Display, TEXT("[S4RoomTest] CLIENT_REQUEST_JOIN %s"), *OwnProfile);
			Enter(EStage::ClientWaitApplicant, 60.f);
		}
		else if (Now - StageStart > 25.0)
		{
			Check(false, FString::Printf(TEXT("JoinByAddress(%s) 返回 false（%s）"), *Address, *Session->GetStatusMessage()));
			Finish();
		}
		break;
	}

	case EStage::ClientWaitApplicant:
	{
		if (Session->GetState() != ETrainSessionState::ConnectedClient || !Session->IsLocalApplicant() || !HasMemberWithProfile(HostProfile))
		{
			return;
		}
		Check(Session->GetMemberCount() == 1 && !HasMemberWithProfile(OwnProfile), TEXT("虚影申请期间客户端不计入成员"));
		UE_LOG(LogTemp, Display, TEXT("[S4RoomTest] CLIENT_APPLICANT_SEEN"));
		Enter(EStage::ClientWaitAccepted, 60.f);
		break;
	}

	case EStage::ClientWaitAccepted:
	{
		if (Session->IsLocalApplicant() || Session->GetMemberCount() < 2 || !HasMemberWithProfile(OwnProfile) || !HasMemberWithProfile(HostProfile))
		{
			return;
		}
		Check(Session->IsConnectedClient() && HasMemberWithProfile(OwnProfile), TEXT("被接受后客户端成为队伍成员"));
		bool bHostFlag = false;
		Check(HasMemberWithProfile(HostProfile, &bHostFlag) && bHostFlag, TEXT("成员列表含房主标记"));
		TArray<FTrainSessionMember> Members;
		Session->GetMembers(Members);
		bool bRoleOk = false;
		for (const FTrainSessionMember& M : Members)
		{
			if (M.ProfileId == OwnProfile && M.RoleId == TEXT("Assault") && !M.bReady)
			{
				bRoleOk = true;
			}
		}
		Check(bRoleOk, TEXT("成员数据：客户端初始定位=强攻 未准备"));
		UE_LOG(LogTemp, Display, TEXT("[S4RoomTest] CLIENT_JOINED_OK"));
		Enter(EStage::ClientWaitRoleReady, 30.f);
		break;
	}

	case EStage::ClientWaitRoleReady:
	{
		if (!Session->IsLocalReady() || Session->GetLocalRoleId() != TEXT("Confront") || Now - StageStart < 0.5)
		{
			return;
		}
		Check(Session->GetLocalRoleId() == TEXT("Confront") && Session->IsLocalReady(), TEXT("客户端同步到定位=对抗且已准备"));
		TArray<FTrainSessionMember> Members;
		Session->GetMembers(Members);
		bool bReadyOk = false;
		for (const FTrainSessionMember& M : Members)
		{
			if (M.ProfileId == OwnProfile && M.RoleId == TEXT("Confront") && M.bReady)
			{
				bReadyOk = true;
			}
		}
		Check(bReadyOk, TEXT("成员数据：客户端定位=对抗 准备=1"));
		UE_LOG(LogTemp, Display, TEXT("[S4RoomTest] CLIENT_ROLE_READY_OK"));
		Enter(EStage::ClientWaitDungeon, 90.f);
		break;
	}

	case EStage::ClientWaitDungeon:
	{
		if (!World->GetMapName().Contains(TEXT("L_CombatDungeon")) || !GS || !GS->IsInDungeon()
			|| GS->GetDungeonWave() != 1 || CountAliveMobs(World) != 4 || !Hero || Now - StageStart < 1.0)
		{
			return;
		}
		Check(GS->GetDungeonId() == TEXT("Dungeon_S4") && FMath::IsNearlyEqual(GS->GetDungeonRequiredGlory(), 10.f, 0.01f) && GS->GetDungeonRevivesRemaining() == 5,
			FString::Printf(TEXT("客户端进本：副本 %s 要求荣耀 %g 复活 %d"), *GS->GetDungeonId(), GS->GetDungeonRequiredGlory(), GS->GetDungeonRevivesRemaining()));
		Check(Hero && !Hero->IsDowned() && !Hero->IsDead(), TEXT("客户端英雄在副本中存活"));
		Check(Session->IsDungeonWorld() && Session->GetMemberCount() == 2, TEXT("客户端进本：成员 2 与副本状态同步"));
		UE_LOG(LogTemp, Display, TEXT("[S4RoomTest] CLIENT_DUNGEON_ENTERED"));
		Enter(EStage::ClientWaitDownedA, 30.f);
		break;
	}

	case EStage::ClientWaitDownedA:
	{
		if (!Hero || !GS)
		{
			return;
		}
		if (!Hero->IsDowned())
		{
			return;
		}
		Check(Hero->IsDowned(), TEXT("客户端英雄进入倒地状态"));
		Check(GS->GetDungeonRevivesRemaining() == 5, FString::Printf(TEXT("客户端看到第一次倒地不消耗共享复活（%d）"), GS->GetDungeonRevivesRemaining()));
		UE_LOG(LogTemp, Display, TEXT("[S4RoomTest] CLIENT_DOWNED_A"));
		SubStart = 0.0;
		Enter(EStage::ClientWaitReviveA, 45.f);
		break;
	}

	case EStage::ClientWaitReviveA:
	{
		if (!Hero || !GS)
		{
			return;
		}
		if (Hero->IsDowned() || Hero->IsDead())
		{
			return;
		}
		if (SubStart <= 0.0)
		{
			SubStart = Now;
			return;
		}
		if (Now - SubStart < 0.4)
		{
			return;
		}
		SubStart = 0.0;
		{
			// 客户端 ASC 属性不复制，生命读数走服务器写入并复制的 PlayerState 字段。
			ATrainPlayerState* PS = PC ? PC->GetPlayerState<ATrainPlayerState>() : nullptr;
			const float ClientHealth = PS ? PS->GetReplicatedHealth() : -1.f;
			UE_LOG(LogTemp, Display, TEXT("[S4RoomTest] CLIENT_PS_HEALTH=%s PS健康=%.1f PS最大=%.1f 英雄PS=%s 本地ASC健康=%.1f"),
				PS ? TEXT("非空") : TEXT("空"), ClientHealth, PS ? PS->GetReplicatedMaxHealth() : -1.f,
				(Hero && Hero->GetPlayerState<ATrainPlayerState>() == PS) ? TEXT("同一") : TEXT("不同"),
				Hero->GetVitalAttributeSet() ? Hero->GetVitalAttributeSet()->GetHealth() : -1.f);
			Check(!Hero->IsDowned() && !Hero->IsDead() && FMath::IsNearlyEqual(ClientHealth, 1000.f, 1.5f),
				FString::Printf(TEXT("客户端被房主救援后满血复活（%.1f）"), ClientHealth));
		}
		Check(GS->GetDungeonRevivesRemaining() == 4, FString::Printf(TEXT("客户端看到被救援消耗 1 次共享复活（5→%d）"), GS->GetDungeonRevivesRemaining()));
		UE_LOG(LogTemp, Display, TEXT("[S4RoomTest] CLIENT_REVIVED_A"));
		Enter(EStage::ClientWaitDownedB, 30.f);
		break;
	}

	case EStage::ClientWaitDownedB:
	{
		if (!Hero || !GS)
		{
			return;
		}
		if (!Hero->IsDowned())
		{
			return;
		}
		Check(Hero->IsDowned() && GS->GetDungeonRevivesRemaining() == 4, TEXT("客户端再次倒地（复活次数仍 4）"));
		UE_LOG(LogTemp, Display, TEXT("[S4RoomTest] CLIENT_DOWNED_B"));
		LastRetryAt = -10.0;
		SubStart = 0.0;
		Enter(EStage::ClientWaitSelfRevive, 45.f);
		break;
	}

	case EStage::ClientWaitSelfRevive:
	{
		if (!Hero || !GS)
		{
			return;
		}
		if (Hero->IsDowned())
		{
			if (Hero->GetDownedRemaining() <= 0.05f && Now - LastRetryAt >= 0.5)
			{
				LastRetryAt = Now;
				SendKey(EKeys::F, true);
				SendKey(EKeys::F, false);
			}
			return;
		}
		if (SubStart <= 0.0)
		{
			SubStart = Now;
			return;
		}
		if (Now - SubStart < 0.4)
		{
			return;
		}
		SubStart = 0.0;
		{
			ATrainPlayerState* PS = PC ? PC->GetPlayerState<ATrainPlayerState>() : nullptr;
			const float ClientHealth = PS ? PS->GetReplicatedHealth() : -1.f;
			Check(!Hero->IsDowned() && !Hero->IsDead() && FMath::IsNearlyEqual(ClientHealth, 1000.f, 1.5f),
				FString::Printf(TEXT("客户端 15s 后按 F 自救满血（%.1f）"), ClientHealth));
		}
		// 房主在客户端自救后可能已清完第 1 波并激活检查点 1（全队复活次数复位为 5），
		// 所以 4→3 与检查点复位后的 5 都可接受；服务端精确值由房主侧断言（4→3）。
		Check(GS->GetDungeonRevivesRemaining() == 3 || GS->GetDungeonRevivesRemaining() == 5,
			FString::Printf(TEXT("客户端看到自救消耗 1 次共享复活（4→%d，检查点复位则 5）"), GS->GetDungeonRevivesRemaining()));
		UE_LOG(LogTemp, Display, TEXT("[S4RoomTest] CLIENT_SELF_REVIVED"));
		Enter(EStage::ClientWaitCleared, 60.f);
		break;
	}

	case EStage::ClientWaitCleared:
	{
		if (!GS || !Prof)
		{
			return;
		}
		if (!GS->IsDungeonCleared() || !GS->IsChestAvailable() || !GS->IsExitAvailable() || Now - StageStart < 0.5)
		{
			return;
		}
		Check(GS->IsDungeonCleared() && GS->IsChestAvailable() && GS->IsExitAvailable(), TEXT("客户端看到通关：宝箱与出口可用"));
		ClientKeysBefore = Prof->GetData().DungeonKeys;
		ClientBagBefore = Prof->GetData().Bag.Num();
		ClientProcBefore = Prof->GetData().ProcessedRewardIds.Num();
		ClientMailBefore = Prof->GetData().Mailbox.Num();
		Check(ClientKeysBefore == 5 && ClientBagBefore == 0 && ClientProcBefore == 1, FString::Printf(TEXT("客户端开箱前本地档案（钥匙 %d / 背包 %d / 已处理 %d）"), ClientKeysBefore, ClientBagBefore, ClientProcBefore));
		LastRetryAt = -10.0;
		UE_LOG(LogTemp, Display, TEXT("[S4RoomTest] CLIENT_CLEARED"));
		Enter(EStage::ClientWaitChest, 40.f);
		break;
	}

	case EStage::ClientWaitChest:
	{
		if (!GS || !Hero || !Prof)
		{
			return;
		}
		if (GS->IsChestOpenedBy(OwnProfile))
		{
			const FTrainProfileData& D = Prof->GetData();
			Check(D.DungeonKeys == ClientKeysBefore - 1, FString::Printf(TEXT("客户端开箱：本地钥匙 %d→%d"), ClientKeysBefore, D.DungeonKeys));
			Check(D.Bag.Num() == ClientBagBefore + 3, FString::Printf(TEXT("客户端开箱：本地背包装备 %d→%d"), ClientBagBefore, D.Bag.Num()));
			Check(D.ProcessedRewardIds.Num() == ClientProcBefore + 1, FString::Printf(TEXT("客户端开箱：已处理奖励 %d→%d"), ClientProcBefore, D.ProcessedRewardIds.Num()));
			Check(D.Mailbox.Num() == ClientMailBefore, FString::Printf(TEXT("客户端开箱：背包未满不生成邮件（%d→%d）"), ClientMailBefore, D.Mailbox.Num()));
			{
				int32 NewEquip = 0;
				int32 NewGem = 0;
				int32 NewGlory = 0;
				for (int32 i = ClientBagBefore; i < D.Bag.Num(); ++i)
				{
					const FTrainProfileItem& It = D.Bag[i];
					if (It.IsKind(TEXT("Equipment"))) { ++NewEquip; NewGlory = It.GloryLevel; }
					else if (It.IsKind(TEXT("Gem"))) { ++NewGem; }
				}
				Check(NewEquip == 2 && NewGem == 1 && (NewGlory == 22 || NewGlory == 24), FString::Printf(TEXT("客户端开箱：2 件装备按最高荣耀 20 +2/+4 生成、1 颗宝石（装备=%d 宝石=%d 装等=%d）"), NewEquip, NewGem, NewGlory));
			}
			{
				const FString Banner = Session->GetBannerText() + TEXT("|") + Session->GetStatusMessage();
				Check(Banner.Contains(TEXT("荣耀装等")) || Banner.Contains(TEXT("宝箱")), FString::Printf(TEXT("客户端开箱：结果横幅可读（%s）"), *Banner));
			}
			UE_LOG(LogTemp, Display, TEXT("[S4RoomTest] CLIENT_CHEST_OK"));
			Enter(EStage::ClientWaitExitWorld, 60.f);
			return;
		}
		if (Hero->IsDowned() || Hero->IsDead())
		{
			return;
		}
		const FVector ChestLoc = GS->GetDungeonChestLocation();
		if (ChestLoc.IsNearlyZero() || FVector::Dist2D(Hero->GetActorLocation(), ChestLoc) > 250.f)
		{
			return;
		}
		if (Now - LastRetryAt >= 0.8)
		{
			LastRetryAt = Now;
			SendKey(EKeys::F, true);
			SendKey(EKeys::F, false);
		}
		break;
	}

	case EStage::ClientWaitExitWorld:
	{
		if (!GS || !World || Session->IsDungeonWorld() || World->GetMapName().Contains(TEXT("L_CombatDungeon")) || GS->IsInDungeon())
		{
			return;
		}
		if (Session->GetState() != ETrainSessionState::ConnectedClient || Session->GetMemberCount() != 2 || !HasMemberWithProfile(OwnProfile) || Now - StageStart < 1.5)
		{
			return;
		}
		Hero = GetHeroForPC(PC);
		if (!Hero || !Prof)
		{
			return;
		}
		Check(World->GetMapName().Contains(TEXT("L_CombatGym")), FString::Printf(TEXT("退出：客户端返回大世界 %s"), *World->GetMapName()));
		Check(Session->GetState() == ETrainSessionState::ConnectedClient && Session->GetMemberCount() == 2 && HasMemberWithProfile(HostProfile), TEXT("退出：客户端仍与房主组队（2 人）"));
		Check(!Hero->IsDowned() && !Hero->IsDead(), TEXT("退出：客户端英雄存活"));
		Check(Prof->GetData().DungeonKeys == ClientKeysBefore - 1 && Prof->GetData().Bag.Num() == ClientBagBefore + 3 && Prof->GetData().ProcessedRewardIds.Num() == ClientProcBefore + 1,
			FString::Printf(TEXT("退出：客户端本地档案保持通关后状态（钥匙 %d / 背包 %d / 已处理 %d）"), Prof->GetData().DungeonKeys, Prof->GetData().Bag.Num(), Prof->GetData().ProcessedRewardIds.Num()));
		UE_LOG(LogTemp, Display, TEXT("[S4RoomTest] CLIENT_EXIT_WORLD_OK"));
		Enter(EStage::ClientWaitSecondDungeon, 60.f);
		break;
	}

	case EStage::ClientWaitSecondDungeon:
	{
		if (!GS || !Session->IsDungeonWorld() || !GS->IsInDungeon() || !World->GetMapName().Contains(TEXT("L_CombatDungeon"))
			|| GS->GetDungeonWave() != 1 || CountAliveMobs(World) != 4 || GS->IsDungeonCleared())
		{
			return;
		}
		Check(Session->GetState() == ETrainSessionState::ConnectedClient && Session->GetMemberCount() == 2, TEXT("二次进本：客户端随队进入副本"));
		Check(GS->GetDungeonRevivesRemaining() == 5 && !GS->IsDungeonCleared(), TEXT("二次进本：客户端看到复活 5 且未通关"));
		UE_LOG(LogTemp, Display, TEXT("[S4RoomTest] CLIENT_SECOND_DUNGEON"));
		Enter(EStage::ClientWaitAISync, 20.f);
		break;
	}

	case EStage::ClientWaitAISync:
	{
		if (!GS || !Session->IsDungeonWorld() || !GS->IsInDungeon())
		{
			return;
		}
		TArray<FTrainAICompanionInfo> AIs;
		Session->GetAICompanionInfos(AIs);
		if (AIs.Num() != 2 || !AIs[0].bAlive || !AIs[1].bAlive)
		{
			return;
		}
		Check(Session->GetMemberCount() == 2 && AIs.Num() == 2, FString::Printf(TEXT("带 AI 进本：客户端同步到 2 名真人 + 2 名 AI 队友（AI=%d）"), AIs.Num()));
		Check(AIs[0].MaxHealth > 0.f && AIs[1].MaxHealth > 0.f && !AIs[0].CompanionId.IsEmpty() && !AIs[1].CompanionId.IsEmpty(),
			FString::Printf(TEXT("带 AI 进本：客户端看到 AI 队伍信息（%s / %s）"), *AIs[0].DisplayName, *AIs[1].DisplayName));
		UE_LOG(LogTemp, Display, TEXT("[S4RoomTest] CLIENT_AI_SYNC_OK"));
		Enter(EStage::ClientWaitAbandonWorld, 220.f);
		break;
	}

	case EStage::ClientWaitAbandonWorld:
	{
		if (!GS || !World || Session->IsDungeonWorld() || World->GetMapName().Contains(TEXT("L_CombatDungeon")) || GS->IsInDungeon())
		{
			return;
		}
		if (Session->GetState() != ETrainSessionState::ConnectedClient || Session->GetMemberCount() != 2 || !HasMemberWithProfile(OwnProfile) || Now - StageStart < 1.2)
		{
			return;
		}
		Hero = GetHeroForPC(PC);
		if (!Hero || !Prof)
		{
			return;
		}
		Check(World->GetMapName().Contains(TEXT("L_CombatGym")), FString::Printf(TEXT("放弃：客户端返回大世界 %s"), *World->GetMapName()));
		Check(Session->GetState() == ETrainSessionState::ConnectedClient && Session->GetMemberCount() == 2 && HasMemberWithProfile(HostProfile), TEXT("放弃：客户端仍与房主组队（2 人）"));
		Check(!Hero->IsDowned() && !Hero->IsDead(), TEXT("放弃：客户端英雄存活"));
		Check(Prof->GetData().DungeonKeys == ClientKeysBefore - 1 && Prof->GetData().Bag.Num() == ClientBagBefore + 3
			&& Prof->GetData().ProcessedRewardIds.Num() == ClientProcBefore + 1 && Prof->GetData().Mailbox.Num() == ClientMailBefore,
			FString::Printf(TEXT("放弃：客户端本地档案不变（钥匙 %d / 背包 %d / 已处理 %d / 邮件 %d）"), Prof->GetData().DungeonKeys, Prof->GetData().Bag.Num(), Prof->GetData().ProcessedRewardIds.Num(), Prof->GetData().Mailbox.Num()));
		UE_LOG(LogTemp, Display, TEXT("[S4RoomTest] CLIENT_ABANDON_WORLD_OK"));
		Finish();
		break;
	}

	default:
		break;
	}
}

// =====================================================================
// Rejected
// =====================================================================
void UTrainS4RoomTestSubsystem::TickRejected()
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

	switch (Stage)
	{
	case EStage::Start:
		Enter(EStage::RejWaitPersonal, 40.f);
		break;

	case EStage::RejWaitPersonal:
	{
		if (Session->GetState() != ETrainSessionState::PersonalWorld || Session->GetMemberCount() < 1 || !PC || !PC->GetPawn() || !GS)
		{
			return;
		}
		Check(GetOwnProfile() == TEXT("Test_S4RC2"), FString::Printf(TEXT("Rejected 客户端档案为 Test_S4RC2（实际：%s）"), *GetOwnProfile()));
		Enter(EStage::RejJoin, 20.f);
		break;
	}

	case EStage::RejJoin:
	{
		if (Now - StageStart < 2.0)
		{
			return;
		}
		if (Session->JoinByAddress(Address))
		{
			UE_LOG(LogTemp, Display, TEXT("[S4RoomTest] REJECT_CLIENT_REQUEST_JOIN Test_S4RC2"));
			Enter(EStage::RejWaitReject, 25.f);
		}
		else if (Now - StageStart > 15.0)
		{
			Check(false, FString::Printf(TEXT("Rejected JoinByAddress 返回 false（%s）"), *Session->GetStatusMessage()));
			Finish();
		}
		break;
	}

	case EStage::RejWaitReject:
	{
		const FString Status = Session->GetStatusMessage();
		const FString Banner = Session->GetBannerText();
		if (Status.Contains(TEXT("副本已开始")) || Banner.Contains(TEXT("副本已开始")))
		{
			UE_LOG(LogTemp, Display, TEXT("[S4RoomTest] REJECT_CLIENT_SEEN status=%s banner=%s"), *Status, *Banner);
			Enter(EStage::RejCheck, 5.f);
		}
		else if (Session->GetState() == ETrainSessionState::PersonalWorld && !Session->IsInTeam() && Now - StageStart > 6.0)
		{
			Check(false, FString::Printf(TEXT("Rejected 返回个人世界但未看到可读拒绝提示（状态：%s）"), *Status));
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
		Check(Session->GetState() == ETrainSessionState::PersonalWorld && !Session->IsInTeam(), TEXT("被拒后留在/回到个人世界"));
		Check(Session->GetMemberCount() == 1, FString::Printf(TEXT("被拒后本地无残留成员（成员数 %d）"), Session->GetMemberCount()));
		Check(Session->GetStatusMessage().Contains(TEXT("副本已开始")) || Session->GetBannerText().Contains(TEXT("副本已开始")),
			FString::Printf(TEXT("被拒后看到可读提示“副本已开始，无法加入”（状态：%s；横幅：%s）"), *Session->GetStatusMessage(), *Session->GetBannerText()));
		UE_LOG(LogTemp, Display, TEXT("[S4RoomTest] REJECT_CLIENT_OK"));
		Finish();
		break;
	}

	default:
		break;
	}
}
