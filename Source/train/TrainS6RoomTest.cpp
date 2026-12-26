#include "TrainS6RoomTest.h"

#include "TrainGameInstance.h"
#include "TrainGameMode.h"
#include "TrainGameState.h"
#include "TrainPlayerController.h"
#include "TrainPlayerState.h"
#include "TrainBaseHero.h"
#include "TrainBaseEnemy.h"
#include "TrainDummy.h"
#include "TrainSession.h"
#include "TrainGrowth.h"
#include "TrainGameData.h"
#include "TrainDrop.h"
#include "TrainCombatLibrary.h"
#include "TrainGameplayTags.h"
#include "TrainAbilitySystemComponent.h"
#include "TrainAttributeSet.h"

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
	const TCHAR* const HostProfileId = TEXT("Test_S6RH");
	const TCHAR* const ClientProfileId = TEXT("Test_S6RC1");
	const TCHAR* const ObserverProfileId = TEXT("Test_S6RO");

	bool NearF(float Actual, float Expected, float Tolerance = 0.02f)
	{
		return FMath::IsNearlyEqual(Actual, Expected, Tolerance);
	}

	/** 房主/客户端初始属性：3 枚初始铭文（攻击+10 / 防御+15 / 暴击率+0.03），无装备。 */
	TMap<FString, float> BareExpectedAttrs()
	{
		TMap<FString, float> M;
		M.Add(TEXT("MaxHealth"), 1000.f);
		M.Add(TEXT("Attack"), 110.f);
		M.Add(TEXT("Defense"), 15.f);
		M.Add(TEXT("CritRate"), 0.03f);
		M.Add(TEXT("CritDamage"), 0.f);
		M.Add(TEXT("PhysicalBonus"), 0.f);
		M.Add(TEXT("FireBonus"), 0.f);
		M.Add(TEXT("IceBonus"), 0.f);
		M.Add(TEXT("LightningBonus"), 0.f);
		M.Add(TEXT("FollowUpRate"), 0.f);
		M.Add(TEXT("Valor"), 0.f);
		M.Add(TEXT("BasicAttackBonus"), 0.f);
		M.Add(TEXT("SkillDamageBonus"), 0.f);
		M.Add(TEXT("UltimateDamageBonus"), 0.f);
		M.Add(TEXT("AllDamageBonus"), 0.f);
		M.Add(TEXT("BreakEfficiency"), 0.f);
		M.Add(TEXT("BreakPower"), 0.f);
		M.Add(TEXT("CooldownReduction"), 0.f);
		M.Add(TEXT("HealingPower"), 0.f);
		return M;
	}

	/** 客户端装备 1 件合成 Ember_Head（荣耀 10 / 词条 2 级 FireBonus）后的期望属性。 */
	TMap<FString, float> ClientEmberHeadExpectedAttrs(float FireBonus)
	{
		TMap<FString, float> M = BareExpectedAttrs();
		M.Add(TEXT("MaxHealth"), 1060.f);
		M.Add(TEXT("Attack"), 118.f);
		M.Add(TEXT("FireBonus"), FireBonus);
		return M;
	}

	TMap<FString, float> BuildPSActuals(ATrainPlayerState* PS)
	{
		TMap<FString, float> M;
		if (!PS)
		{
			return M;
		}
		for (const FString& Attr : TrainGrowth::GetAttributeOrder())
		{
			M.Add(Attr, PS->GetGrowthAttribute(FName(*Attr), 0.f));
		}
		return M;
	}

	FString DescribeAttrDiff(const TMap<FString, float>& Actuals, const TMap<FString, float>& Expected, float Tolerance)
	{
		FString Out;
		for (const FString& Attr : TrainGrowth::GetAttributeOrder())
		{
			const float Exp = Expected.FindRef(Attr);
			const float* ActPtr = Actuals.Find(Attr);
			const float Act = ActPtr ? *ActPtr : -999.f;
			if (!FMath::IsNearlyEqual(Act, Exp, Tolerance))
			{
				if (!Out.IsEmpty())
				{
					Out += TEXT("; ");
				}
				Out += FString::Printf(TEXT("%s=%.4f(预期%.4f)"), *Attr, Act, Exp);
			}
		}
		return Out;
	}

	int32 FindBagIndexIn(const TArray<FTrainProfileItem>& Bag, const TCHAR* Kind, const TCHAR* DefinitionId)
	{
		for (int32 i = 0; i < Bag.Num(); ++i)
		{
			if (Bag[i].Kind.Equals(Kind, ESearchCase::IgnoreCase) && Bag[i].DefinitionId.Equals(DefinitionId, ESearchCase::IgnoreCase))
			{
				return i;
			}
		}
		return INDEX_NONE;
	}

	int32 CountBagKind(const TArray<FTrainProfileItem>& Bag, const TCHAR* Kind, const TCHAR* DefinitionId)
	{
		int32 Count = 0;
		for (const FTrainProfileItem& Item : Bag)
		{
			if (Item.Kind.Equals(Kind, ESearchCase::IgnoreCase) && Item.DefinitionId.Equals(DefinitionId, ESearchCase::IgnoreCase))
			{
				++Count;
			}
		}
		return Count;
	}

	int32 CountWorldKillEvents(const FTrainProfileData& D, const FString& ProfileId)
	{
		const FString Prefix = FString::Printf(TEXT("WorldKill:%s:"), *ProfileId);
		int32 Count = 0;
		for (const FString& Id : D.ProcessedRewardIds)
		{
			if (Id.StartsWith(Prefix))
			{
				++Count;
			}
		}
		return Count;
	}

	ATrainDummy* FindDummyActor(UWorld* World)
	{
		if (!World)
		{
			return nullptr;
		}
		for (TActorIterator<ATrainDummy> It(World); It; ++It)
		{
			if (IsValid(*It) && !(*It)->IsDead())
			{
				return *It;
			}
		}
		return nullptr;
	}

	ATrainBaseEnemy* FindWorldMob(UWorld* World, const TCHAR* EnemyId)
	{
		if (!World)
		{
			return nullptr;
		}
		for (TActorIterator<ATrainBaseEnemy> It(World); It; ++It)
		{
			if (IsValid(*It) && !(*It)->IsDead() && (*It)->GetEnemyDefinitionId().ToString().Equals(EnemyId, ESearchCase::IgnoreCase))
			{
				return *It;
			}
		}
		return nullptr;
	}

	ATrainBaseEnemy* FindAnyWorldMob(UWorld* World, const TCHAR* EnemyId)
	{
		if (!World)
		{
			return nullptr;
		}
		for (TActorIterator<ATrainBaseEnemy> It(World); It; ++It)
		{
			if (IsValid(*It) && (*It)->GetEnemyDefinitionId().ToString().Equals(EnemyId, ESearchCase::IgnoreCase))
			{
				return *It;
			}
		}
		return nullptr;
	}
}

void UTrainS6RoomTestSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	FString RoleStr;
	FParse::Value(FCommandLine::Get(), TEXT("TrainS6RoomRole="), RoleStr);
	if (RoleStr.Equals(TEXT("Host"), ESearchCase::IgnoreCase))
	{
		Role = ERole::Host;
	}
	else if (RoleStr.Equals(TEXT("Client"), ESearchCase::IgnoreCase))
	{
		Role = ERole::Client;
	}
	else if (RoleStr.Equals(TEXT("Observer"), ESearchCase::IgnoreCase))
	{
		Role = ERole::Observer;
	}
	else
	{
		Role = ERole::None;
	}

	Address = TEXT("127.0.0.1:7777");
	FParse::Value(FCommandLine::Get(), TEXT("TrainS6RoomAddress="), Address);

	bActive = Role != ERole::None;
	bFinished = false;
	Stage = EStage::Start;
	ActiveStart = FPlatformTime::Seconds();
	StageStart = ActiveStart;
	if (bActive)
	{
		UE_LOG(LogTemp, Display, TEXT("[S6RoomTest] 启动：角色=%s 地址=%s"), *RoleTag(), *Address);
	}
}

void UTrainS6RoomTestSubsystem::Deinitialize()
{
	bActive = false;
	Super::Deinitialize();
}

TStatId UTrainS6RoomTestSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UTrainS6RoomTestSubsystem, STATGROUP_Tickables);
}

FString UTrainS6RoomTestSubsystem::RoleTag() const
{
	switch (Role)
	{
	case ERole::Host: return TEXT("HOST");
	case ERole::Client: return TEXT("CLIENT");
	case ERole::Observer: return TEXT("OBSERVER");
	default: return TEXT("NONE");
	}
}

void UTrainS6RoomTestSubsystem::Enter(EStage NewStage, float TimeoutSeconds)
{
	Stage = NewStage;
	StageStart = FPlatformTime::Seconds();
	StageTimeout = TimeoutSeconds;
}

void UTrainS6RoomTestSubsystem::Check(bool bCondition, const FString& What)
{
	if (bCondition)
	{
		++PassCount;
		UE_LOG(LogTemp, Display, TEXT("[S6RoomTest] %s OK: %s"), *RoleTag(), *What);
	}
	else
	{
		++FailCount;
		UE_LOG(LogTemp, Error, TEXT("[S6RoomTest] %s FAIL: %s"), *RoleTag(), *What);
	}
}

void UTrainS6RoomTestSubsystem::Finish()
{
	if (bFinished)
	{
		return;
	}
	bFinished = true;
	const bool bOk = FailCount == 0 && PassCount > 0;
	UE_LOG(LogTemp, Display, TEXT("[S6RoomTest] ===== %s RESULT: %s (pass=%d fail=%d) ====="), *RoleTag(), bOk ? TEXT("PASS") : TEXT("FAIL"), PassCount, FailCount);
	FPlatformMisc::RequestExitWithStatus(false, bOk ? 0 : 1);
}

FString UTrainS6RoomTestSubsystem::GetOwnProfile() const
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

ATrainPlayerController* UTrainS6RoomTestSubsystem::GetLocalPC() const
{
	const UWorld* World = GetWorld();
	return World ? Cast<ATrainPlayerController>(World->GetFirstPlayerController()) : nullptr;
}

APlayerController* UTrainS6RoomTestSubsystem::FindPlayerControllerByProfile(const FString& ProfileId) const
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

bool UTrainS6RoomTestSubsystem::HasMemberWithProfile(const FString& ProfileId, bool* bOutIsHost) const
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

ATrainBaseHero* UTrainS6RoomTestSubsystem::GetHeroForPC(APlayerController* PC) const
{
	return PC ? Cast<ATrainBaseHero>(PC->GetPawn()) : nullptr;
}

int32 UTrainS6RoomTestSubsystem::FindApplicantSlot(const FString& ProfileId) const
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

void UTrainS6RoomTestSubsystem::SendKey(const FKey Key, bool bPressed)
{
	ATrainPlayerController* PC = GetLocalPC();
	if (!PC)
	{
		return;
	}
	PC->InputKey(FInputKeyEventArgs::CreateSimulated(Key, bPressed ? IE_Pressed : IE_Released, bPressed ? 1.f : 0.f));
}

void UTrainS6RoomTestSubsystem::Tick(float DeltaTime)
{
	if (!bActive || bFinished)
	{
		return;
	}
	const double Now = FPlatformTime::Seconds();
	if (Now - ActiveStart > 480.0)
	{
		Check(false, TEXT("S6 联机测试总超时 480 s"));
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
	case ERole::Observer: TickObserver(); break;
	default: break;
	}
}

// =====================================================================
// Host
// =====================================================================
void UTrainS6RoomTestSubsystem::TickHost()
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
	const FString HostProfile = HostProfileId;
	const FString ClientProfile = ClientProfileId;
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
		if (Session->GetState() != ETrainSessionState::PersonalWorld || Session->GetMemberCount() < 1 || !PC || !PC->GetPawn() || !GS || !Prof || !Prof->HasProfile())
		{
			return;
		}
		Check(GetOwnProfile() == HostProfile, FString::Printf(TEXT("房主档案为 %s（实际：%s）"), *HostProfile, *GetOwnProfile()));
		UTrainGameData* Data = UTrainGameData::Get(World);
		if (!Data)
		{
			Check(false, TEXT("数据表不可用"));
			Finish();
			return;
		}
		Data->EnsureLoaded();
		const FTrainProfileData& D0 = Prof->GetData();
		Check(D0.SchemaVersion == 3 && D0.Equipment.Num() == 5 && D0.Runes.Num() == 3
			&& D0.DungeonKeys == 5 && D0.Bag.Num() == 0 && D0.Currencies.Gold == 0
			&& D0.ProcessedRewardIds.Contains(TEXT("InitRunes:S5")) && !D0.ProcessedRewardIds.Contains(TEXT("S5Kit:1")),
			TEXT("房主新档为 S5 默认档案（v3 / 5 空槽 / 3 初始铭文 / 未发测试包）"));

		FString Msg;
		Check(TrainGrowth::GrantS5Kit(Prof, Msg) && Msg.Contains(TEXT("已发放 S5 测试包")), FString::Printf(TEXT("房主个人世界发放 S5 测试包：%s"), *Msg));
		FTrainProfileData& D = Prof->GetMutableData();
		Check(D.Bag.Num() == 14 && D.Currencies.Gold == 500 && D.Currencies.Essence == 100
			&& D.Materials.FindRef(TEXT("TrainingShard")) == 10 && D.Materials.FindRef(TEXT("EssenceShard")) == 3 && D.DungeonKeys == 10,
			FString::Printf(TEXT("房主测试包入档：背包 %d 件 / 金币 %d / 精华 %d / 训练碎片 %d / 精华碎片 %d"),
				D.Bag.Num(), D.Currencies.Gold, D.Currencies.Essence, D.Materials.FindRef(TEXT("TrainingShard")), D.Materials.FindRef(TEXT("EssenceShard"))));

		// 分解 2 件 Ember（头甲/胸甲），保留其余 8 件装备与 4 颗宝石。
		const TCHAR* DisassembleDefs[2] = { TEXT("Ember_Head"), TEXT("Ember_Chest") };
		for (const TCHAR* Def : DisassembleDefs)
		{
			const int32 Idx = FindBagIndexIn(D.Bag, TEXT("Equipment"), Def);
			Check(Idx != INDEX_NONE, FString::Printf(TEXT("房主包内存在 %s"), Def));
			if (Idx == INDEX_NONE)
			{
				Finish();
				return;
			}
			const FString InstanceId = D.Bag[Idx].InstanceId;
			const bool bOk = Session->RequestGrowthOp(TEXT("DisassembleItem"), 0, InstanceId, Msg);
			Check(bOk && Msg.Contains(TEXT("已分解")), FString::Printf(TEXT("房主分解 %s：%s"), Def, *Msg));
			if (!bOk)
			{
				Finish();
				return;
			}
		}
		Check(D.Bag.Num() == 12 && D.Materials.FindRef(TEXT("SynthesisShard")) == 2, FString::Printf(TEXT("房主分解后：背包 %d 件 / 合成材料 %d"), D.Bag.Num(), D.Materials.FindRef(TEXT("SynthesisShard"))));
		Check(D.Currencies.Gold == 500 && D.Currencies.Essence == 100 && D.Materials.FindRef(TEXT("TrainingShard")) == 10 && D.Materials.FindRef(TEXT("EssenceShard")) == 3, TEXT("房主分解不改货币/其他材料"));
		bool bAllEmpty = true;
		for (const FTrainProfileItem& Eq : D.Equipment) { if (!Eq.IsEmpty()) { bAllEmpty = false; } }
		Check(bAllEmpty && D.Glory.Current == 0 && D.Glory.Highest == 0, TEXT("房主装备槽全空 / 荣耀 0/0"));
		Check(HostPS && HostPS->HasGrowthSnapshot(), TEXT("房主 PS 存在养成快照"));
		if (HostPS)
		{
			const FString Diff = DescribeAttrDiff(BuildPSActuals(HostPS), BareExpectedAttrs(), 0.01f);
			Check(Diff.IsEmpty(), Diff.IsEmpty() ? TEXT("房主初始属性 19 项符合预期（Attack 110 / MaxHealth 1000 / Defense 15 / CritRate 0.03）") : FString::Printf(TEXT("房主初始属性不符：%s"), *Diff));
		}
		UE_LOG(LogTemp, Display, TEXT("[S6RoomTest] HOST_PERSONAL_PREP_OK"));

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
			UE_LOG(LogTemp, Display, TEXT("[S6RoomTest] HOST_LISTENING"));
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
		UE_LOG(LogTemp, Display, TEXT("[S6RoomTest] HOST_APPLICANT_SEEN"));
		Enter(EStage::HostWaitJoined, 30.f);
		break;
	}

	case EStage::HostWaitJoined:
	{
		if (!ClientPC || !ClientHero || !GS || Session->GetMemberCount() != 2 || !HasMemberWithProfile(ClientProfile) || Now - StageStart < 0.8)
		{
			return;
		}
		Check(Session->GetMemberCount() == 2 && HasMemberWithProfile(ClientProfile), TEXT("房主看到客户端成为队员（成员 2）"));
		Check(!GS->IsInDungeon(), TEXT("加入后仍在个人世界/大世界（未进副本）"));
		UE_LOG(LogTemp, Display, TEXT("[S6RoomTest] HOST_CLIENT_JOINED_OK"));
		// 给客户端留出记录掉落基线的稳定窗口。
		Enter(EStage::HostWaitBeforeKill, 30.f);
		break;
	}

	case EStage::HostWaitBeforeKill:
	{
		if (!HostPS || !ClientPS || !HostHero || !ClientHero)
		{
			return;
		}
		if (!HostPS->HasGrowthSnapshot() || !ClientPS->HasGrowthSnapshot())
		{
			return;
		}
		if (Now - StageStart < 3.0)
		{
			return;
		}
		Check(ClientPS->GetGrowthNetSnapshot().ProfileId == ClientProfile, FString::Printf(TEXT("房主端客户端 PS 养成摘要 ProfileId=%s"), *ClientPS->GetGrowthNetSnapshot().ProfileId));
		const FString ClientBaseDiff = DescribeAttrDiff(BuildPSActuals(ClientPS), BareExpectedAttrs(), 0.01f);
		Check(ClientBaseDiff.IsEmpty(), ClientBaseDiff.IsEmpty() ? TEXT("房主端客户端初始 PS 属性 19 项符合预期（个人世界合成宝石不改属性）") : FString::Printf(TEXT("房主端客户端初始 PS 属性不符：%s"), *ClientBaseDiff));

		ATrainBaseEnemy* Melee = FindWorldMob(World, TEXT("Mob_Melee"));
		ATrainBaseEnemy* Ranged = FindWorldMob(World, TEXT("Mob_Ranged"));
		ATrainBaseEnemy* Charge = FindWorldMob(World, TEXT("Mob_Charge"));
		Check(Melee && Ranged && Charge, TEXT("房主大世界存在 3 类小怪（Mob_Melee / Mob_Ranged / Mob_Charge）"));
		if (!Melee || !Ranged || !Charge)
		{
			Finish();
			return;
		}
		HostMeleeClientEventId = TrainDrop::MakeWorldKillEventId(ClientProfile, Melee->GetName(), 1);
		FTrainProfileData& D = Prof->GetMutableData();
		HostGoldBeforeMelee = D.Currencies.Gold;
		HostTrainShardBeforeMelee = D.Materials.FindRef(TEXT("TrainingShard"));
		Check(CountWorldKillEvents(D, HostProfile) == 0 && CountWorldKillEvents(D, ClientProfile) == 0, TEXT("击杀前双方档案无 WorldKill 事件标记"));
		UE_LOG(LogTemp, Display, TEXT("[S6RoomTest] HOST_KILL_MELEE_BEGIN"));
		UTrainCombatLibrary::ApplyDamage(HostHero->GetTrainASC(), Melee->GetAbilitySystemComponent(), 1000.f, TrainGameplayTags::Damage_Hero_Basic);
		Enter(EStage::HostKillMelee, 10.f);
		break;
	}

	case EStage::HostKillMelee:
	{
		if (Now - StageStart < 0.3)
		{
			return;
		}
		ATrainBaseEnemy* Melee = FindAnyWorldMob(World, TEXT("Mob_Melee"));
		Check(Melee && Melee->IsDead(), TEXT("大世界小怪 Mob_Melee 被房主英雄击杀"));
		Check(GM && GM->GetLastWorldKillTargetCount() == 2 && GM->GetLastWorldKillLocalApplied() == 1 && GM->GetLastWorldKillRemoteSent() == 1,
			FString::Printf(TEXT("Melee 击杀触发全员结算：目标 %d / 本机 %d / 发包 %d（预期 2/1/1）"),
				GM ? GM->GetLastWorldKillTargetCount() : -1, GM ? GM->GetLastWorldKillLocalApplied() : -1, GM ? GM->GetLastWorldKillRemoteSent() : -1));
		FTrainProfileData& D = Prof->GetMutableData();
		HostGoldAfterMelee = D.Currencies.Gold;
		HostTrainShardAfterMelee = D.Materials.FindRef(TEXT("TrainingShard"));
		const int32 GoldDelta = HostGoldAfterMelee - HostGoldBeforeMelee;
		const int32 TrainDelta = HostTrainShardAfterMelee - HostTrainShardBeforeMelee;
		Check(GoldDelta >= 8 && GoldDelta <= 14, FString::Printf(TEXT("房主 Melee 掉落金币 +%d（预期 8..14）"), GoldDelta));
		Check(TrainDelta >= 0 && TrainDelta <= 1, FString::Printf(TEXT("房主 Melee 掉落训练碎片 +%d（预期 0..1）"), TrainDelta));
		Check(D.Materials.FindRef(TEXT("EssenceShard")) == 3, TEXT("房主 Melee 不掉精华碎片"));
		Check(D.Bag.Num() == 12, FString::Printf(TEXT("房主 Melee 不掉装备/宝石（背包仍 %d 件）"), D.Bag.Num()));
		Check(CountWorldKillEvents(D, HostProfile) == 1 && CountWorldKillEvents(D, ClientProfile) == 0,
			FString::Printf(TEXT("房主档案仅写入自身 1 条 WorldKill 事件标记（房主 %d / 客户端 %d）"), CountWorldKillEvents(D, HostProfile), CountWorldKillEvents(D, ClientProfile)));
		Check(Session->GetLastGrowthOpMessage().Contains(TEXT("获得 金币 ×")), FString::Printf(TEXT("房主 Melee 掉落提示：%s"), *Session->GetLastGrowthOpMessage()));
		Check(HostPS && NearF(HostPS->GetGrowthAttribute(TEXT("Attack"), 0.f), 110.f, 0.01f) && NearF(HostPS->GetGrowthAttribute(TEXT("MaxHealth"), 0.f), 1000.f, 0.01f),
			TEXT("掉落不改房主属性快照（Attack 110 / MaxHealth 1000）"));
		UE_LOG(LogTemp, Display, TEXT("[S6RoomTest] HOST_MELEE_KILL_OK"));

		HostGoldBeforeRanged = D.Currencies.Gold;
		HostEssenceShardBeforeRanged = D.Materials.FindRef(TEXT("EssenceShard"));
		HostTrainShardBeforeRanged = D.Materials.FindRef(TEXT("TrainingShard"));
		HostBagBeforeRanged = D.Bag.Num();
		HostMailboxBeforeRanged = D.Mailbox.Num();
		Enter(EStage::HostWaitBeforeRanged, 20.f);
		break;
	}

	case EStage::HostWaitBeforeRanged:
	{
		if (Now - StageStart < 2.0)
		{
			return;
		}
		ATrainBaseEnemy* Ranged = FindWorldMob(World, TEXT("Mob_Ranged"));
		Check(Ranged != nullptr && ClientHero != nullptr, TEXT("大世界小怪 Mob_Ranged 存活且客户端英雄在场"));
		if (!Ranged || !ClientHero)
		{
			Finish();
			return;
		}
		UE_LOG(LogTemp, Display, TEXT("[S6RoomTest] HOST_KILL_RANGED_BEGIN"));
		// 由客户端英雄击杀 Ranged：验证不是击杀者专属，房主与客户端都各自获得一份独立掉落。
		UTrainCombatLibrary::ApplyDamage(ClientHero->GetTrainASC(), Ranged->GetAbilitySystemComponent(), 1000.f, TrainGameplayTags::Damage_Hero_Basic);
		Enter(EStage::HostKillRanged, 10.f);
		break;
	}

	case EStage::HostKillRanged:
	{
		if (Now - StageStart < 0.3)
		{
			return;
		}
		ATrainBaseEnemy* Ranged = FindAnyWorldMob(World, TEXT("Mob_Ranged"));
		Check(Ranged && Ranged->IsDead(), TEXT("大世界小怪 Mob_Ranged 被客户端英雄击杀"));
		Check(GM && GM->GetLastWorldKillTargetCount() == 2 && GM->GetLastWorldKillLocalApplied() == 1 && GM->GetLastWorldKillRemoteSent() == 1,
			FString::Printf(TEXT("Ranged 击杀触发全员结算：目标 %d / 本机 %d / 发包 %d（预期 2/1/1）"),
				GM ? GM->GetLastWorldKillTargetCount() : -1, GM ? GM->GetLastWorldKillLocalApplied() : -1, GM ? GM->GetLastWorldKillRemoteSent() : -1));
		FTrainProfileData& D = Prof->GetMutableData();
		HostGoldAfterRanged = D.Currencies.Gold;
		HostEssenceShardAfterRanged = D.Materials.FindRef(TEXT("EssenceShard"));
		HostTrainShardAfterRanged = D.Materials.FindRef(TEXT("TrainingShard"));
		HostBagAfterRanged = D.Bag.Num();
		HostMailboxAfterRanged = D.Mailbox.Num();
		const int32 GoldDelta = HostGoldAfterRanged - HostGoldBeforeRanged;
		const int32 EssDelta = HostEssenceShardAfterRanged - HostEssenceShardBeforeRanged;
		const int32 BagDelta = HostBagAfterRanged - HostBagBeforeRanged;
		Check(GoldDelta >= 6 && GoldDelta <= 10, FString::Printf(TEXT("房主 Ranged 掉落金币 +%d（预期 6..10）"), GoldDelta));
		Check(EssDelta >= 0 && EssDelta <= 1, FString::Printf(TEXT("房主 Ranged 掉落精华碎片 +%d（预期 0..1）"), EssDelta));
		Check(HostTrainShardAfterRanged == HostTrainShardBeforeRanged, TEXT("房主 Ranged 不掉训练碎片"));
		Check(BagDelta >= 0 && BagDelta <= 1, FString::Printf(TEXT("房主 Ranged 宝石掉落 +%d 件（预期 0..1）"), BagDelta));
		Check(HostMailboxAfterRanged == HostMailboxBeforeRanged, TEXT("房主 Ranged 未触发溢出邮件"));
		Check(CountWorldKillEvents(D, HostProfile) == 2 && CountWorldKillEvents(D, ClientProfile) == 0,
			FString::Printf(TEXT("房主档案累计 2 条自身 WorldKill 事件标记（实际 %d）"), CountWorldKillEvents(D, HostProfile)));
		Check(Session->GetLastGrowthOpMessage().Contains(TEXT("获得 金币 ×")), FString::Printf(TEXT("房主 Ranged 掉落提示：%s"), *Session->GetLastGrowthOpMessage()));
		UE_LOG(LogTemp, Display, TEXT("[S6RoomTest] HOST_RANGED_KILL_OK"));
		Enter(EStage::HostWaitBeforeDup, 20.f);
		break;
	}

	case EStage::HostWaitBeforeDup:
	{
		if (Now - StageStart < 2.0)
		{
			return;
		}
		if (!ClientPC)
		{
			Check(false, TEXT("客户端控制器不可用，无法发送重复事件 RPC"));
			Finish();
			return;
		}
		FTrainWorldKillReward Dup;
		Dup.ProfileId = ClientProfile;
		Dup.EnemyId = TEXT("Mob_Melee");
		Dup.EventId = HostMeleeClientEventId;
		FTrainDropEntry Entry;
		Entry.ItemType = TEXT("Currency");
		Entry.ItemId = TEXT("Gold");
		Entry.Count = 1;
		Dup.Entries.Add(Entry);
		ClientPC->ClientApplyWorldKillReward(Dup);
		UE_LOG(LogTemp, Display, TEXT("[S6RoomTest] HOST_DUP_SENT 事件=%s"), *HostMeleeClientEventId);
		Enter(EStage::HostSendDuplicate, 10.f);
		break;
	}

	case EStage::HostSendDuplicate:
	{
		if (Now - StageStart < 1.0)
		{
			return;
		}
		// 重复 RPC 只发给客户端，不应改动房主档案。
		FTrainProfileData& D = Prof->GetMutableData();
		Check(D.Currencies.Gold == HostGoldAfterRanged && D.Bag.Num() == HostBagAfterRanged && D.Mailbox.Num() == HostMailboxAfterRanged
			&& D.Materials.FindRef(TEXT("EssenceShard")) == HostEssenceShardAfterRanged && D.Materials.FindRef(TEXT("TrainingShard")) == HostTrainShardAfterRanged,
			TEXT("向客户端重发重复事件 RPC 未改动房主档案"));
		Check(CountWorldKillEvents(D, HostProfile) == 2 && CountWorldKillEvents(D, ClientProfile) == 0, TEXT("房主档案事件标记保持 2 条自身事件"));
		UE_LOG(LogTemp, Display, TEXT("[S6RoomTest] HOST_DUP_CHECKED"));
		Enter(EStage::HostLocalSynthesize, 10.f);
		break;
	}

	case EStage::HostLocalSynthesize:
	{
		UTrainGameData* Data = UTrainGameData::Get(World);
		if (!Data)
		{
			Check(false, TEXT("数据表不可用"));
			Finish();
			return;
		}
		Data->EnsureLoaded();
		FTrainProfileData& D = Prof->GetMutableData();
		HostGoldBeforeSynth = D.Currencies.Gold;
		HostSynthShardBeforeSynth = D.Materials.FindRef(TEXT("SynthesisShard"));
		HostGemFlameBeforeSynth = CountBagKind(D.Bag, TEXT("Gem"), TEXT("Gem_Flame"));
		HostGemFrostBeforeSynth = CountBagKind(D.Bag, TEXT("Gem"), TEXT("Gem_Frost"));
		HostBagBeforeSynth = D.Bag.Num();
		Check(HostSynthShardBeforeSynth == 2 && HostGemFlameBeforeSynth == 2 && HostGemFrostBeforeSynth == 2,
			FString::Printf(TEXT("房主合成前材料：合成材料 %d / 炎晶 %d / 霜晶 %d（预期 2/2/2）"), HostSynthShardBeforeSynth, HostGemFlameBeforeSynth, HostGemFrostBeforeSynth));

		FString Msg;
		const bool bOk = Session->RequestGrowthOp(TEXT("Synthesize"), 0, TEXT("Recipe_Gem_Frost"), Msg);
		Check(bOk && Msg.Contains(TEXT("已合成")) && Msg.Contains(TEXT("霜晶")), FString::Printf(TEXT("房主本地合成 Recipe_Gem_Frost：%s"), *Msg));
		if (!bOk)
		{
			Finish();
			return;
		}
		HostGoldAfterSynth = D.Currencies.Gold;
		HostEssenceShardAfterSynth = D.Materials.FindRef(TEXT("EssenceShard"));
		HostTrainShardAfterSynth = D.Materials.FindRef(TEXT("TrainingShard"));
		HostSynthShardAfterSynth = D.Materials.FindRef(TEXT("SynthesisShard"));
		HostGemFlameAfterSynth = CountBagKind(D.Bag, TEXT("Gem"), TEXT("Gem_Flame"));
		HostGemFrostAfterSynth = CountBagKind(D.Bag, TEXT("Gem"), TEXT("Gem_Frost"));
		HostBagAfterSynth = D.Bag.Num();
		HostMailboxAfterSynth = D.Mailbox.Num();
		Check(HostSynthShardAfterSynth == 0 && HostGemFlameAfterSynth == 0 && HostGemFrostAfterSynth == 3,
			FString::Printf(TEXT("房主合成后材料：合成材料 %d / 炎晶 %d / 霜晶 %d（预期 0/0/3）"), HostSynthShardAfterSynth, HostGemFlameAfterSynth, HostGemFrostAfterSynth));
		Check(HostGoldAfterSynth == HostGoldBeforeSynth - 100, FString::Printf(TEXT("房主合成扣金币 100：%d → %d"), HostGoldBeforeSynth, HostGoldAfterSynth));
		Check(HostBagAfterSynth == HostBagBeforeSynth - 2 + 1, FString::Printf(TEXT("房主合成背包：%d → %d（-2 炎晶 +1 霜晶）"), HostBagBeforeSynth, HostBagAfterSynth));
		Check(HostEssenceShardAfterSynth == HostEssenceShardAfterRanged && HostTrainShardAfterSynth == HostTrainShardAfterRanged && HostMailboxAfterSynth == HostMailboxAfterRanged,
			TEXT("房主合成不改精华碎片/训练碎片/邮箱"));
		Check(CountWorldKillEvents(D, HostProfile) == 2 && CountWorldKillEvents(D, ClientProfile) == 0, TEXT("房主合成不改变 WorldKill 事件标记"));
		Check(D.Glory.Current == 0 && D.Glory.Highest == 0, TEXT("房主合成不变更荣耀装等（未穿戴）"));
		Check(HostPS && NearF(HostPS->GetGrowthAttribute(TEXT("Attack"), 0.f), 110.f, 0.01f) && NearF(HostPS->GetGrowthAttribute(TEXT("MaxHealth"), 0.f), 1000.f, 0.01f),
			TEXT("房主合成后属性快照不变（Attack 110 / MaxHealth 1000）"));
		HostRevisionAfterSynth = Prof->GetRevision();
		UE_LOG(LogTemp, Display, TEXT("[S6RoomTest] HOST_SYNTH_OK"));
		Enter(EStage::HostWaitClientSynced, 45.f);
		break;
	}

	case EStage::HostWaitClientSynced:
	{
		if (!ClientPS || !HostPS || !ClientHero || !HostHero)
		{
			return;
		}
		UTrainGameData* Data = UTrainGameData::Get(World);
		if (!Data)
		{
			Check(false, TEXT("数据表不可用"));
			Finish();
			return;
		}
		Data->EnsureLoaded();
		const float Affix = TrainGrowth::ComputeAffixValue(Data, TEXT("Ember_Head"), 2);
		if (!ClientPS->HasGrowthSnapshot()
			|| !NearF(ClientPS->GetGrowthAttribute(TEXT("Attack"), 0.f), 118.f, 0.01f)
			|| !NearF(ClientPS->GetGrowthAttribute(TEXT("MaxHealth"), 0.f), 1060.f, 0.01f)
			|| !NearF(ClientPS->GetGrowthAttribute(TEXT("FireBonus"), 0.f), Affix, 0.001f)
			|| ClientPS->GetGlorySnapshot() != 2)
		{
			return;
		}
		Check(ClientPS->GetGrowthNetSnapshot().ProfileId == ClientProfile, FString::Printf(TEXT("客户端上报新摘要 ProfileId=%s"), *ClientPS->GetGrowthNetSnapshot().ProfileId));
		const FString Diff = DescribeAttrDiff(BuildPSActuals(ClientPS), ClientEmberHeadExpectedAttrs(Affix), 0.01f);
		Check(Diff.IsEmpty(), Diff.IsEmpty() ? TEXT("房主端客户端 PS 19 项属性符合预期（合成 Ember_Head 装备后 Attack 118 / MaxHealth 1060 / FireBonus 词条）") : FString::Printf(TEXT("房主端客户端 PS 属性不符：%s"), *Diff));
		Check(ClientPS->GetBasicAttackLevel() == 1 && ClientPS->GetQSkillLevel() == 1, FString::Printf(TEXT("房主端客户端技能等级保持 1/1（普攻 %d / 技能一 %d）"), ClientPS->GetBasicAttackLevel(), ClientPS->GetQSkillLevel()));
		Check(ClientPS->GetGlorySnapshot() == 2, FString::Printf(TEXT("房主端客户端荣耀快照 = 2（单件装等 10，实际 %d）"), ClientPS->GetGlorySnapshot()));
		if (UTrainVitalAttributeSet* ClientVital = ClientPS->GetVitalAttributeSet())
		{
			Check(NearF(ClientVital->GetMaxHealth(), 1060.f, 0.5f), FString::Printf(TEXT("房主端客户端属性集 MaxHealth=1060（实际 %.1f）"), ClientVital->GetMaxHealth()));
		}
		else
		{
			Check(false, TEXT("房主端客户端属性集不可用"));
		}

		// 房主端按客户端新属性结算：基础 Attack 118、无额外伤害加成 → 普攻 100 造成 118。
		ATrainDummy* Dummy = FindDummyActor(World);
		Check(Dummy != nullptr, TEXT("房主世界存在存活的训练假人"));
		if (Dummy)
		{
			UAbilitySystemComponent* DummyASC = Dummy->GetAbilitySystemComponent();
			const float H0 = Dummy->GetHealthValue();
			UTrainCombatLibrary::ApplyDamage(ClientHero->GetTrainASC(), DummyASC, 100.f, TrainGameplayTags::Damage_Hero_Basic);
			const float H1 = Dummy->GetHealthValue();
			Check(NearF(H0 - H1, 118.f, 0.05f), FString::Printf(TEXT("房主端按客户端新属性结算普攻 100 → -%.4f（预期 118）"), H0 - H1));
		}

		// 房主自身档案/快照不受客户端合成与装备影响。
		FTrainProfileData& D = Prof->GetMutableData();
		Check(Prof->GetRevision() == HostRevisionAfterSynth, FString::Printf(TEXT("客户端合成/装备后房主档案修订号不变（%lld）"), Prof->GetRevision()));
		Check(D.Currencies.Gold == HostGoldAfterSynth && D.Bag.Num() == HostBagAfterSynth && D.Mailbox.Num() == HostMailboxAfterSynth
			&& D.Materials.FindRef(TEXT("SynthesisShard")) == HostSynthShardAfterSynth
			&& D.Materials.FindRef(TEXT("TrainingShard")) == HostTrainShardAfterSynth
			&& D.Materials.FindRef(TEXT("EssenceShard")) == HostEssenceShardAfterSynth
			&& CountBagKind(D.Bag, TEXT("Gem"), TEXT("Gem_Frost")) == HostGemFrostAfterSynth
			&& CountWorldKillEvents(D, HostProfile) == 2 && CountWorldKillEvents(D, ClientProfile) == 0,
			TEXT("房主档案（金币/材料/背包/宝石/事件标记）未被客户端操作改动"));
		Check(D.Equipment[0].IsEmpty() && D.Glory.Current == 0 && D.Glory.Highest == 0, TEXT("房主仍为空装备 / 荣耀 0/0"));
		const FString HostPSDiff = DescribeAttrDiff(BuildPSActuals(HostPS), BareExpectedAttrs(), 0.01f);
		Check(HostPSDiff.IsEmpty(), HostPSDiff.IsEmpty() ? TEXT("房主自身 PS 属性保持 19 项初始值") : FString::Printf(TEXT("房主自身 PS 属性被改动：%s"), *HostPSDiff));
		Check(Session->GetMemberCount() == 2, TEXT("房主与客户端仍同属一队（成员 2）"));
		UE_LOG(LogTemp, Display, TEXT("[S6RoomTest] HOST_SYNC_OK"));
		Enter(EStage::HostKeepAlive, 30.f);
		break;
	}

	case EStage::HostKeepAlive:
	{
		if (Now - StageStart < 20.0)
		{
			return;
		}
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
void UTrainS6RoomTestSubsystem::TickClient()
{
	UGameInstance* GI = GetGameInstance();
	UWorld* World = GetWorld();
	UTrainSessionSubsystem* Session = GI ? GI->GetSubsystem<UTrainSessionSubsystem>() : nullptr;
	UTrainProfileSubsystem* Prof = GI ? GI->GetSubsystem<UTrainProfileSubsystem>() : nullptr;
	ATrainPlayerController* PC = GetLocalPC();
	ATrainGameState* GS = World ? World->GetGameState<ATrainGameState>() : nullptr;
	if (!Session || !World)
	{
		return;
	}
	const double Now = FPlatformTime::Seconds();
	const FString HostProfile = HostProfileId;
	const FString OwnProfile = ClientProfileId;
	ATrainBaseHero* Hero = GetHeroForPC(PC);
	ATrainPlayerState* LocalPS = PC ? PC->GetPlayerState<ATrainPlayerState>() : nullptr;

	switch (Stage)
	{
	case EStage::Start:
		Enter(EStage::ClientWaitPersonal, 40.f);
		break;

	case EStage::ClientWaitPersonal:
	{
		if (Session->GetState() != ETrainSessionState::PersonalWorld || Session->GetMemberCount() < 1 || !PC || !PC->GetPawn() || !GS || !Prof || !Prof->HasProfile())
		{
			return;
		}
		Check(GetOwnProfile() == OwnProfile, FString::Printf(TEXT("客户端档案为 %s（实际：%s）"), *OwnProfile, *GetOwnProfile()));
		UTrainGameData* Data = UTrainGameData::Get(World);
		if (!Data)
		{
			Check(false, TEXT("数据表不可用"));
			Finish();
			return;
		}
		Data->EnsureLoaded();
		FTrainProfileData& D = Prof->GetMutableData();
		Check(D.SchemaVersion == 3 && D.Equipment.Num() == 5 && D.Runes.Num() == 3 && D.DungeonKeys == 5 && D.Bag.Num() == 0 && D.Currencies.Gold == 0
			&& D.ProcessedRewardIds.Contains(TEXT("InitRunes:S5")) && !D.ProcessedRewardIds.Contains(TEXT("S5Kit:1")),
			TEXT("客户端新档为 S5 默认档案"));

		FString Msg;
		Check(TrainGrowth::GrantS5Kit(Prof, Msg) && Msg.Contains(TEXT("已发放 S5 测试包")), FString::Printf(TEXT("客户端个人世界发放 S5 测试包：%s"), *Msg));
		Check(D.Bag.Num() == 14 && D.Currencies.Gold == 500 && D.Currencies.Essence == 100 && D.Materials.FindRef(TEXT("TrainingShard")) == 10 && D.Materials.FindRef(TEXT("EssenceShard")) == 3,
			FString::Printf(TEXT("客户端测试包入档：背包 %d / 金币 %d / 精华 %d / 训练碎片 %d / 精华碎片 %d"),
				D.Bag.Num(), D.Currencies.Gold, D.Currencies.Essence, D.Materials.FindRef(TEXT("TrainingShard")), D.Materials.FindRef(TEXT("EssenceShard"))));

		// 个人世界分解 5 件 Ember，得合成材料 5。
		static const TCHAR* EmberDefs[5] = { TEXT("Ember_Head"), TEXT("Ember_Chest"), TEXT("Ember_Legs"), TEXT("Ember_Boots"), TEXT("Ember_Accessory") };
		for (const TCHAR* Def : EmberDefs)
		{
			const int32 Idx = FindBagIndexIn(D.Bag, TEXT("Equipment"), Def);
			Check(Idx != INDEX_NONE, FString::Printf(TEXT("客户端包内存在 %s"), Def));
			if (Idx == INDEX_NONE)
			{
				Finish();
				return;
			}
			const FString InstanceId = D.Bag[Idx].InstanceId;
			const bool bOk = Session->RequestGrowthOp(TEXT("DisassembleItem"), 0, InstanceId, Msg);
			Check(bOk && Msg.Contains(TEXT("已分解")), FString::Printf(TEXT("客户端个人世界分解 %s：%s"), Def, *Msg));
			if (!bOk)
			{
				Finish();
				return;
			}
		}
		Check(D.Bag.Num() == 9 && D.Materials.FindRef(TEXT("SynthesisShard")) == 5 && D.Currencies.Gold == 500,
			FString::Printf(TEXT("客户端分解后：背包 %d / 合成材料 %d / 金币 %d（预期 9/5/500）"), D.Bag.Num(), D.Materials.FindRef(TEXT("SynthesisShard")), D.Currencies.Gold));

		// 个人世界本地合成 Recipe_Gem_Frost（直接生效）。
		Check(TrainGrowth::IsKnownGrowthOp(TEXT("Synthesize")), TEXT("IsKnownGrowthOp(\"Synthesize\") == true"));
		Check(Session->RequestGrowthOp(TEXT("Synthesize"), 0, TEXT("Recipe_Gem_Frost"), Msg) && Msg.Contains(TEXT("已合成")) && Msg.Contains(TEXT("霜晶")),
			FString::Printf(TEXT("客户端个人世界合成 Recipe_Gem_Frost：%s"), *Msg));
		Check(D.Materials.FindRef(TEXT("SynthesisShard")) == 3 && CountBagKind(D.Bag, TEXT("Gem"), TEXT("Gem_Flame")) == 0 && CountBagKind(D.Bag, TEXT("Gem"), TEXT("Gem_Frost")) == 3,
			FString::Printf(TEXT("客户端个人合成后材料：合成材料 %d / 炎晶 %d / 霜晶 %d（预期 3/0/3）"),
				D.Materials.FindRef(TEXT("SynthesisShard")), CountBagKind(D.Bag, TEXT("Gem"), TEXT("Gem_Flame")), CountBagKind(D.Bag, TEXT("Gem"), TEXT("Gem_Frost"))));
		Check(D.Currencies.Gold == 400 && D.Bag.Num() == 8 && D.Materials.FindRef(TEXT("TrainingShard")) == 10 && D.Materials.FindRef(TEXT("EssenceShard")) == 3,
			FString::Printf(TEXT("客户端个人合成后：金币 %d / 背包 %d / 训练碎片 %d / 精华碎片 %d（预期 400/8/10/3）"),
				D.Currencies.Gold, D.Bag.Num(), D.Materials.FindRef(TEXT("TrainingShard")), D.Materials.FindRef(TEXT("EssenceShard"))));
		bool bAllEmpty = true;
		for (const FTrainProfileItem& Eq : D.Equipment) { if (!Eq.IsEmpty()) { bAllEmpty = false; } }
		Check(bAllEmpty && D.Glory.Current == 0 && D.Glory.Highest == 0 && CountWorldKillEvents(D, OwnProfile) == 0,
			TEXT("客户端个人世界合成不自动装备 / 荣耀 0/0 / 无 WorldKill 标记"));
		Check(NearF(TrainGrowth::ComputeAffixValue(Data, TEXT("Ember_Head"), 2), TrainGrowth::ComputeAffixValue(Data, TEXT("Ember_Head"), 2), 0.0001f) && TrainGrowth::ComputeAffixValue(Data, TEXT("Ember_Head"), 2) > 0.f,
			FString::Printf(TEXT("合成 Ember_Head 词条值可计算（AffixLevel 2 = %.4f）"), TrainGrowth::ComputeAffixValue(Data, TEXT("Ember_Head"), 2)));
		UE_LOG(LogTemp, Display, TEXT("[S6RoomTest] CLIENT_PERSONAL_SYNTH_OK"));

		if (Session->JoinByAddress(Address))
		{
			UE_LOG(LogTemp, Display, TEXT("[S6RoomTest] CLIENT_REQUEST_JOIN %s"), *OwnProfile);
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
		UE_LOG(LogTemp, Display, TEXT("[S6RoomTest] CLIENT_APPLICANT_SEEN"));
		Enter(EStage::ClientWaitAccepted, 60.f);
		break;
	}

	case EStage::ClientWaitAccepted:
	{
		if (Session->IsLocalApplicant() || Session->GetMemberCount() < 2 || !HasMemberWithProfile(OwnProfile) || !HasMemberWithProfile(HostProfile))
		{
			return;
		}
		if (Now - StageStart < 0.8)
		{
			return;
		}
		Check(Session->IsConnectedClient() && HasMemberWithProfile(OwnProfile), TEXT("被接受后客户端成为队伍成员"));
		bool bHostFlag = false;
		Check(HasMemberWithProfile(HostProfile, &bHostFlag) && bHostFlag, TEXT("成员列表含房主标记"));
		UE_LOG(LogTemp, Display, TEXT("[S6RoomTest] CLIENT_JOINED_OK"));

		UTrainGameData* Data = UTrainGameData::Get(World);
		if (!Data || !Prof || !Prof->HasProfile())
		{
			Check(false, TEXT("数据表或档案不可用"));
			Finish();
			return;
		}
		Data->EnsureLoaded();
		const FTrainProfileData& D = Prof->GetData();
		ClientBaseGold = D.Currencies.Gold;
		ClientBaseTrainingShard = D.Materials.FindRef(TEXT("TrainingShard"));
		ClientBaseEssenceShard = D.Materials.FindRef(TEXT("EssenceShard"));
		ClientBaseBag = D.Bag.Num();
		ClientBaseMailbox = D.Mailbox.Num();
		ClientBaseEvents = CountWorldKillEvents(D, OwnProfile);
		Check(ClientBaseGold == 400 && ClientBaseTrainingShard == 10 && ClientBaseEssenceShard == 3 && ClientBaseBag == 8 && ClientBaseMailbox == 0 && ClientBaseEvents == 0,
			FString::Printf(TEXT("客户端入房主世界基线：金币 %d / 训练碎片 %d / 精华碎片 %d / 背包 %d / 邮件 %d / 事件 %d"),
				ClientBaseGold, ClientBaseTrainingShard, ClientBaseEssenceShard, ClientBaseBag, ClientBaseMailbox, ClientBaseEvents));
		Enter(EStage::ClientWaitMeleeDrop, 40.f);
		break;
	}

	case EStage::ClientWaitMeleeDrop:
	{
		if (!Prof || !Prof->HasProfile())
		{
			return;
		}
		UTrainGameData* Data = UTrainGameData::Get(World);
		if (!Data)
		{
			Check(false, TEXT("数据表不可用"));
			Finish();
			return;
		}
		Data->EnsureLoaded();
		const FTrainProfileData& D = Prof->GetData();
		const int32 EvCount = CountWorldKillEvents(D, OwnProfile);
		if (EvCount <= ClientBaseEvents)
		{
			return;
		}
		const int32 GoldDelta = D.Currencies.Gold - ClientBaseGold;
		const int32 TrainDelta = D.Materials.FindRef(TEXT("TrainingShard")) - ClientBaseTrainingShard;
		const int32 EssDelta = D.Materials.FindRef(TEXT("EssenceShard")) - ClientBaseEssenceShard;
		const int32 BagDelta = D.Bag.Num() - ClientBaseBag;
		const int32 MailDelta = D.Mailbox.Num() - ClientBaseMailbox;
		Check(EvCount == ClientBaseEvents + 1, FString::Printf(TEXT("客户端收到 Melee 击杀 1 条 WorldKill 事件（当前 %d）"), EvCount));
		Check(GoldDelta >= 8 && GoldDelta <= 14, FString::Printf(TEXT("客户端 Melee 掉落金币 +%d（预期 8..14）"), GoldDelta));
		Check(TrainDelta >= 0 && TrainDelta <= 1, FString::Printf(TEXT("客户端 Melee 掉落训练碎片 +%d（预期 0..1）"), TrainDelta));
		Check(EssDelta == 0 && BagDelta == 0 && MailDelta == 0, TEXT("客户端 Melee 不掉精华碎片/装备/宝石且无溢出邮件"));
		Check(Session->GetLastGrowthOpMessage().Contains(TEXT("获得 金币 ×")), FString::Printf(TEXT("客户端 Melee 掉落提示：%s"), *Session->GetLastGrowthOpMessage()));

		ClientMeleeGold = D.Currencies.Gold;
		ClientMeleeTrainingShard = D.Materials.FindRef(TEXT("TrainingShard"));
		ClientMeleeEssenceShard = D.Materials.FindRef(TEXT("EssenceShard"));
		ClientMeleeBag = D.Bag.Num();
		ClientMeleeMailbox = D.Mailbox.Num();
		ClientMeleeEvents = EvCount;
		ClientMeleeRevision = Prof->GetRevision();
		ClientMeleeLastMsg = Session->GetLastGrowthOpMessage();
		UE_LOG(LogTemp, Display, TEXT("[S6RoomTest] CLIENT_DROP_MELEE_OK"));
		Enter(EStage::ClientWaitRangedDrop, 30.f);
		break;
	}

	case EStage::ClientWaitRangedDrop:
	{
		if (!Prof || !Prof->HasProfile())
		{
			return;
		}
		UTrainGameData* Data = UTrainGameData::Get(World);
		if (!Data)
		{
			Check(false, TEXT("数据表不可用"));
			Finish();
			return;
		}
		Data->EnsureLoaded();
		const FTrainProfileData& D = Prof->GetData();
		const int32 EvCount = CountWorldKillEvents(D, OwnProfile);
		if (EvCount < ClientMeleeEvents + 1)
		{
			return;
		}
		const int32 GoldDelta = D.Currencies.Gold - ClientMeleeGold;
		const int32 TrainDelta = D.Materials.FindRef(TEXT("TrainingShard")) - ClientMeleeTrainingShard;
		const int32 EssDelta = D.Materials.FindRef(TEXT("EssenceShard")) - ClientMeleeEssenceShard;
		const int32 BagDelta = D.Bag.Num() - ClientMeleeBag;
		const int32 MailDelta = D.Mailbox.Num() - ClientMeleeMailbox;
		Check(EvCount == ClientMeleeEvents + 1, FString::Printf(TEXT("客户端收到 Ranged 击杀 1 条 WorldKill 事件（累计 %d）"), EvCount));
		Check(GoldDelta >= 6 && GoldDelta <= 10, FString::Printf(TEXT("客户端 Ranged 掉落金币 +%d（预期 6..10）"), GoldDelta));
		Check(EssDelta >= 0 && EssDelta <= 1, FString::Printf(TEXT("客户端 Ranged 掉落精华碎片 +%d（预期 0..1）"), EssDelta));
		Check(TrainDelta == 0, TEXT("客户端 Ranged 不掉训练碎片"));
		Check(BagDelta >= 0 && BagDelta <= 1, FString::Printf(TEXT("客户端 Ranged 宝石掉落 +%d 件（预期 0..1）"), BagDelta));
		Check(MailDelta == 0, TEXT("客户端 Ranged 未触发溢出邮件"));
		Check(Session->GetLastGrowthOpMessage().Contains(TEXT("获得 金币 ×")), FString::Printf(TEXT("客户端 Ranged 掉落提示：%s"), *Session->GetLastGrowthOpMessage()));

		ClientRangedGold = D.Currencies.Gold;
		ClientRangedTrainingShard = D.Materials.FindRef(TEXT("TrainingShard"));
		ClientRangedEssenceShard = D.Materials.FindRef(TEXT("EssenceShard"));
		ClientRangedBag = D.Bag.Num();
		ClientRangedMailbox = D.Mailbox.Num();
		ClientRangedEvents = EvCount;
		ClientRangedRevision = Prof->GetRevision();
		ClientRangedLastMsg = Session->GetLastGrowthOpMessage();
		UE_LOG(LogTemp, Display, TEXT("[S6RoomTest] CLIENT_DROP_RANGED_OK"));
		DupWindowStart = Now;
		Enter(EStage::ClientWaitDupWindow, 30.f);
		break;
	}

	case EStage::ClientWaitDupWindow:
	{
		if (Now - DupWindowStart < 4.0)
		{
			return;
		}
		if (!Prof || !Prof->HasProfile())
		{
			return;
		}
		UTrainGameData* Data = UTrainGameData::Get(World);
		if (!Data)
		{
			Check(false, TEXT("数据表不可用"));
			Finish();
			return;
		}
		Data->EnsureLoaded();
		const FTrainProfileData& D = Prof->GetData();
		const int32 EvCount = CountWorldKillEvents(D, OwnProfile);
		Check(D.Currencies.Gold == ClientRangedGold, FString::Printf(TEXT("重复事件 RPC 未重复发放金币（当前 %d，预期 %d）"), D.Currencies.Gold, ClientRangedGold));
		Check(Prof->GetRevision() == ClientRangedRevision, FString::Printf(TEXT("重复事件 RPC 未触发重新保存（修订号 %lld 保持 %lld）"), Prof->GetRevision(), ClientRangedRevision));
		Check(EvCount == ClientRangedEvents, FString::Printf(TEXT("重复事件 RPC 未新增 WorldKill 事件（%d 条）"), EvCount));
		Check(D.Bag.Num() == ClientRangedBag && D.Mailbox.Num() == ClientRangedMailbox
			&& D.Materials.FindRef(TEXT("TrainingShard")) == ClientRangedTrainingShard
			&& D.Materials.FindRef(TEXT("EssenceShard")) == ClientRangedEssenceShard,
			TEXT("重复事件 RPC 未改变背包/邮件/材料"));
		Check(Session->GetLastGrowthOpMessage() == ClientRangedLastMsg && !ClientRangedLastMsg.IsEmpty(), TEXT("重复事件 RPC 不覆盖最近成长消息"));
		UE_LOG(LogTemp, Display, TEXT("[S6RoomTest] CLIENT_DUP_OK"));

		ClientSynthGoldBefore = D.Currencies.Gold;
		ClientSynthTrainingShardBefore = D.Materials.FindRef(TEXT("TrainingShard"));
		ClientSynthSynthShardBefore = D.Materials.FindRef(TEXT("SynthesisShard"));
		ClientSynthBagBefore = D.Bag.Num();
		Check(FindBagIndexIn(D.Bag, TEXT("Equipment"), TEXT("Ember_Head")) == INDEX_NONE, TEXT("房主世界合成前背包无 Ember_Head"));
		Enter(EStage::ClientSubmitHostSynth, 10.f);
		break;
	}

	case EStage::ClientSubmitHostSynth:
	{
		if (Now - StageStart < 0.1)
		{
			return;
		}
		FString Msg;
		const bool bSubmitted = Session->RequestGrowthOp(TEXT("Synthesize"), 0, TEXT("Recipe_Equip_EmberHead"), Msg);
		if (!bSubmitted || !Msg.Contains(TEXT("已提交")))
		{
			Check(false, FString::Printf(TEXT("客户端在房主世界提交合成被拒：%s"), *Msg));
			Finish();
			return;
		}
		Check(ClientSynthSynthShardBefore == 3 && ClientSynthGoldBefore >= 414 && ClientSynthGoldBefore <= 424, FString::Printf(TEXT("客户端合成前状态：合成材料 %d / 金币 %d（预期 3 / 414..424）"), ClientSynthSynthShardBefore, ClientSynthGoldBefore));
		UE_LOG(LogTemp, Display, TEXT("[S6RoomTest] CLIENT_HOST_SYNTH_SUBMITTED"));
		Enter(EStage::ClientWaitHostSynth, 20.f);
		break;
	}

	case EStage::ClientWaitHostSynth:
	{
		if (!Prof || !Prof->HasProfile())
		{
			return;
		}
		UTrainGameData* Data = UTrainGameData::Get(World);
		if (!Data)
		{
			Check(false, TEXT("数据表不可用"));
			Finish();
			return;
		}
		Data->EnsureLoaded();
		const FTrainProfileData& D = Prof->GetData();
		const int32 HeadIdx = FindBagIndexIn(D.Bag, TEXT("Equipment"), TEXT("Ember_Head"));
		if (HeadIdx == INDEX_NONE)
		{
			return;
		}
		ClientAffixValue = TrainGrowth::ComputeAffixValue(Data, TEXT("Ember_Head"), 2);
		Check(D.Currencies.Gold == ClientSynthGoldBefore - 150, FString::Printf(TEXT("房主批准合成扣金币 150：%d → %d"), ClientSynthGoldBefore, D.Currencies.Gold));
		Check(D.Materials.FindRef(TEXT("SynthesisShard")) == 0, FString::Printf(TEXT("合成后合成材料 = 0（实际 %d）"), D.Materials.FindRef(TEXT("SynthesisShard"))));
		Check(D.Materials.FindRef(TEXT("TrainingShard")) == ClientSynthTrainingShardBefore - 2, FString::Printf(TEXT("合成后训练碎片：%d → %d（-2）"), ClientSynthTrainingShardBefore, D.Materials.FindRef(TEXT("TrainingShard"))));
		Check(D.Bag.Num() == ClientSynthBagBefore + 1, FString::Printf(TEXT("合成后背包 %d → %d（+1 产物）"), ClientSynthBagBefore, D.Bag.Num()));
		const FTrainProfileItem& NewHead = D.Bag[HeadIdx];
		Check(NewHead.Kind == TEXT("Equipment") && NewHead.GloryLevel == 10 && NewHead.AffixLevel == 2 && NearF(NewHead.AffixValue, ClientAffixValue, 0.001f) && NewHead.Gem.IsEmpty(),
			FString::Printf(TEXT("合成产物：Ember_Head 荣耀 10 / 词条 2 级 / FireBonus %.4f / 无宝石（实际 %d/%d/%.4f/%s）"),
				ClientAffixValue, NewHead.GloryLevel, NewHead.AffixLevel, NewHead.AffixValue, *NewHead.Gem));
		Check(D.Equipment[0].IsEmpty(), TEXT("房主世界合成产物不自动装备"));
		Check(D.Glory.Current == 0 && D.Glory.Highest == 0, TEXT("合成产物未穿戴 → 荣耀保持 0/0"));
		Check(Session->GetLastGrowthOpMessage().Contains(TEXT("已合成")) && Session->GetLastGrowthOpMessage().Contains(TEXT("炽焰·头甲")),
			FString::Printf(TEXT("房主批准合成结果消息：%s"), *Session->GetLastGrowthOpMessage()));
		ClientSynthHeadInstanceId = NewHead.InstanceId;
		UE_LOG(LogTemp, Display, TEXT("[S6RoomTest] CLIENT_HOST_SYNTH_OK"));
		Enter(EStage::ClientSubmitHostEquip, 10.f);
		break;
	}

	case EStage::ClientSubmitHostEquip:
	{
		if (Now - StageStart < 0.1)
		{
			return;
		}
		FString Msg;
		const bool bSubmitted = Session->RequestGrowthOp(TEXT("EquipItem"), 0, ClientSynthHeadInstanceId, Msg);
		if (!bSubmitted || !Msg.Contains(TEXT("已提交")))
		{
			Check(false, FString::Printf(TEXT("客户端在房主世界提交装备合成头甲被拒：%s"), *Msg));
			Finish();
			return;
		}
		UE_LOG(LogTemp, Display, TEXT("[S6RoomTest] CLIENT_HOST_EQUIP_SUBMITTED"));
		Enter(EStage::ClientWaitHostEquip, 20.f);
		break;
	}

	case EStage::ClientWaitHostEquip:
	{
		if (!Prof || !Prof->HasProfile())
		{
			return;
		}
		UTrainGameData* Data = UTrainGameData::Get(World);
		if (!Data)
		{
			Check(false, TEXT("数据表不可用"));
			Finish();
			return;
		}
		Data->EnsureLoaded();
		const FTrainProfileData& D = Prof->GetData();
		if (!D.Equipment.IsValidIndex(0) || D.Equipment[0].DefinitionId != TEXT("Ember_Head") || D.Equipment[0].InstanceId != ClientSynthHeadInstanceId)
		{
			return;
		}
		const FTrainProfileItem& Worn = D.Equipment[0];
		Check(Worn.GloryLevel == 10 && Worn.AffixLevel == 2 && NearF(Worn.AffixValue, ClientAffixValue, 0.001f) && Worn.Gem.IsEmpty(),
			FString::Printf(TEXT("客户端已装备合成 Ember_Head：荣耀 10 / 词条 2 级 / FireBonus %.4f / 无宝石"), ClientAffixValue));
		Check(D.Glory.Current == 2 && D.Glory.Highest == 2, FString::Printf(TEXT("客户端荣耀装等：单件装等 10 → 当前/最高 2/2（实际 %d/%d）"), D.Glory.Current, D.Glory.Highest));
		const FTrainAttributeSnapshot Snap = TrainGrowth::BuildSnapshot(D, Data);
		const FString Diff = DescribeAttrDiff(Snap.Final, ClientEmberHeadExpectedAttrs(ClientAffixValue), 0.01f);
		Check(Diff.IsEmpty(), Diff.IsEmpty() ? TEXT("客户端档案属性快照 19 项符合预期（Ember_Head 单件 + 3 初始铭文）") : FString::Printf(TEXT("客户端档案属性快照不符：%s"), *Diff));
		Check(Snap.GloryCurrent == 2 && Snap.GloryHighest == 2, FString::Printf(TEXT("客户端档案快照荣耀 2/2（实际 %d/%d）"), Snap.GloryCurrent, Snap.GloryHighest));
		Check(D.Bag.Num() == ClientSynthBagBefore && D.Currencies.Gold == ClientSynthGoldBefore - 150, FString::Printf(TEXT("客户端装备后背包 %d / 金币 %d"), D.Bag.Num(), D.Currencies.Gold));
		Check(CountWorldKillEvents(D, OwnProfile) == ClientRangedEvents, TEXT("客户端 WorldKill 事件标记保持 2 条"));
		Check(Session->GetLastGrowthOpMessage().Contains(TEXT("已装备")) && Session->GetLastGrowthOpMessage().Contains(TEXT("炽焰·头甲")),
			FString::Printf(TEXT("客户端装备结果消息：%s"), *Session->GetLastGrowthOpMessage()));
		UE_LOG(LogTemp, Display, TEXT("[S6RoomTest] CLIENT_HOST_SYNTH_EQUIP_OK"));
		Enter(EStage::ClientWaitSnapshot, 20.f);
		break;
	}

	case EStage::ClientWaitSnapshot:
	{
		if (!LocalPS || !Hero || !Prof)
		{
			return;
		}
		if (!LocalPS->HasGrowthSnapshot()
			|| !NearF(LocalPS->GetGrowthAttribute(TEXT("Attack"), 0.f), 118.f, 0.01f)
			|| !NearF(LocalPS->GetGrowthAttribute(TEXT("MaxHealth"), 0.f), 1060.f, 0.01f)
			|| !NearF(LocalPS->GetGrowthAttribute(TEXT("FireBonus"), 0.f), ClientAffixValue, 0.001f)
			|| LocalPS->GetGlorySnapshot() != 2)
		{
			return;
		}
		Check(LocalPS->GetGrowthNetSnapshot().ProfileId == OwnProfile, FString::Printf(TEXT("客户端 PS 复制快照 ProfileId=%s"), *LocalPS->GetGrowthNetSnapshot().ProfileId));
		const FString PSDiff = DescribeAttrDiff(BuildPSActuals(LocalPS), ClientEmberHeadExpectedAttrs(ClientAffixValue), 0.01f);
		Check(PSDiff.IsEmpty(), PSDiff.IsEmpty() ? TEXT("客户端 PS 复制 19 项属性符合预期") : FString::Printf(TEXT("客户端 PS 复制属性不符：%s"), *PSDiff));
		Check(LocalPS->GetBasicAttackLevel() == 1 && LocalPS->GetQSkillLevel() == 1, FString::Printf(TEXT("客户端 PS 技能等级：普攻 %d / 技能一 %d"), LocalPS->GetBasicAttackLevel(), LocalPS->GetQSkillLevel()));
		Check(LocalPS->GetGlorySnapshot() == 2, FString::Printf(TEXT("客户端 PS 荣耀快照 = 2（实际 %d）"), LocalPS->GetGlorySnapshot()));
		if (UTrainVitalAttributeSet* Vital = LocalPS->GetVitalAttributeSet())
		{
			Check(NearF(Vital->GetMaxHealth(), 1060.f, 0.5f), FString::Printf(TEXT("客户端属性集 MaxHealth=1060（实际 %.1f）"), Vital->GetMaxHealth()));
		}
		else
		{
			Check(false, TEXT("客户端属性集不可用"));
		}
		Check(!Hero->IsDead(), TEXT("客户端英雄存活"));
		Check(Session->GetMemberCount() == 2, TEXT("客户端仍为房主世界成员（成员 2）"));
		UE_LOG(LogTemp, Display, TEXT("[S6RoomTest] CLIENT_SYNC_OK"));
		Enter(EStage::ClientKeepAlive, 10.f);
		break;
	}

	case EStage::ClientKeepAlive:
	{
		if (Now - StageStart < 2.0)
		{
			return;
		}
		Finish();
		break;
	}

	default:
		break;
	}
}

// =====================================================================
// Observer（未加入房主世界的旁观者：档案保持默认、全程无掉落补发）
// =====================================================================
void UTrainS6RoomTestSubsystem::TickObserver()
{
	UGameInstance* GI = GetGameInstance();
	UWorld* World = GetWorld();
	UTrainSessionSubsystem* Session = GI ? GI->GetSubsystem<UTrainSessionSubsystem>() : nullptr;
	UTrainProfileSubsystem* Prof = GI ? GI->GetSubsystem<UTrainProfileSubsystem>() : nullptr;
	ATrainPlayerController* PC = GetLocalPC();
	ATrainGameState* GS = World ? World->GetGameState<ATrainGameState>() : nullptr;
	if (!Session || !World)
	{
		return;
	}
	const double Now = FPlatformTime::Seconds();
	const FString OwnProfile = ObserverProfileId;

	switch (Stage)
	{
	case EStage::Start:
		Enter(EStage::ObsWaitPersonal, 40.f);
		break;

	case EStage::ObsWaitPersonal:
	{
		if (Session->GetState() != ETrainSessionState::PersonalWorld || Session->GetMemberCount() < 1 || !PC || !PC->GetPawn() || !GS || !Prof || !Prof->HasProfile())
		{
			return;
		}
		Check(GetOwnProfile() == OwnProfile, FString::Printf(TEXT("旁观者档案为 %s（实际：%s）"), *OwnProfile, *GetOwnProfile()));
		Check(Session->GetMemberCount() == 1, FString::Printf(TEXT("旁观者未加入房主世界队伍（成员 %d）"), Session->GetMemberCount()));
		const FTrainProfileData& D = Prof->GetData();
		bool bAllEmpty = true;
		for (const FTrainProfileItem& Eq : D.Equipment) { if (!Eq.IsEmpty()) { bAllEmpty = false; } }
		Check(D.Currencies.Gold == 0 && D.Currencies.Essence == 0 && D.Bag.Num() == 0 && D.Mailbox.Num() == 0
			&& D.Materials.FindRef(TEXT("TrainingShard")) == 0 && D.Materials.FindRef(TEXT("EssenceShard")) == 0 && D.Materials.FindRef(TEXT("SynthesisShard")) == 0
			&& bAllEmpty && D.ProcessedRewardIds.Contains(TEXT("InitRunes:S5")) && !D.ProcessedRewardIds.Contains(TEXT("S5Kit:1"))
			&& CountWorldKillEvents(D, OwnProfile) == 0,
			TEXT("旁观者个人世界档案为默认态（无金币/材料/装备/邮件/测试包/WorldKill 事件）"));
		ObsStartRevision = Prof->GetRevision();
		UE_LOG(LogTemp, Display, TEXT("[S6RoomTest] OBSERVER_PERSONAL_OK"));
		Enter(EStage::ObsWait, 40.f);
		break;
	}

	case EStage::ObsWait:
	{
		if (Now - StageStart < 25.0)
		{
			return;
		}
		Enter(EStage::ObsCheck, 5.f);
		break;
	}

	case EStage::ObsCheck:
	{
		if (!Prof || !Prof->HasProfile())
		{
			return;
		}
		const FTrainProfileData& D = Prof->GetData();
		Check(Prof->GetRevision() == ObsStartRevision, FString::Printf(TEXT("旁观者档案修订号保持不变（%lld）"), Prof->GetRevision()));
		Check(D.Currencies.Gold == 0 && D.Currencies.Essence == 0 && D.Bag.Num() == 0 && D.Mailbox.Num() == 0,
			TEXT("旁观者未获得金币/精华/装备/宝石/邮件（未加入房主世界不补发掉落）"));
		Check(CountWorldKillEvents(D, OwnProfile) == 0, TEXT("旁观者档案无 WorldKill 事件标记"));
		Check(!D.ProcessedRewardIds.Contains(TEXT("S5Kit:1")), TEXT("旁观者未收到任何测试包"));
		bool bAllEmpty = true;
		for (const FTrainProfileItem& Eq : D.Equipment) { if (!Eq.IsEmpty()) { bAllEmpty = false; } }
		Check(bAllEmpty, TEXT("旁观者装备槽保持全空"));
		UE_LOG(LogTemp, Display, TEXT("[S6RoomTest] OBSERVER_UNTOUCHED_OK"));
		Finish();
		break;
	}

	default:
		break;
	}
}
