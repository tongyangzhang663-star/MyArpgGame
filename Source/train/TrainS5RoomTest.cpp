#include "TrainS5RoomTest.h"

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
	bool NearF(float Actual, float Expected, float Tolerance = 0.02f)
	{
		return FMath::IsNearlyEqual(Actual, Expected, Tolerance);
	}

	/** 房主最终态：霜誓 5 件 + 炎晶镶槽 0 + 卸悟纹 + 升武器 Lv2 + 分解 1 件 Ember_Head。 */
	TMap<FString, float> HostExpectedAttrs()
	{
		TMap<FString, float> M;
		M.Add(TEXT("MaxHealth"), 1570.f);
		M.Add(TEXT("Attack"), 124.f);
		M.Add(TEXT("Defense"), 78.f);
		M.Add(TEXT("CritRate"), 0.f);
		M.Add(TEXT("CritDamage"), 0.f);
		M.Add(TEXT("PhysicalBonus"), 0.f);
		M.Add(TEXT("FireBonus"), 0.05f);
		M.Add(TEXT("IceBonus"), 0.06f);
		M.Add(TEXT("LightningBonus"), 0.f);
		M.Add(TEXT("FollowUpRate"), 0.f);
		M.Add(TEXT("Valor"), 0.f);
		M.Add(TEXT("BasicAttackBonus"), 0.05f);
		M.Add(TEXT("SkillDamageBonus"), 0.f);
		M.Add(TEXT("UltimateDamageBonus"), 0.f);
		M.Add(TEXT("AllDamageBonus"), 0.f);
		M.Add(TEXT("BreakEfficiency"), 0.14f);
		M.Add(TEXT("BreakPower"), 0.f);
		M.Add(TEXT("CooldownReduction"), 0.04f);
		M.Add(TEXT("HealingPower"), 0.f);
		return M;
	}

	/** 客户端最终态：霜誓 5 件 + 霜晶镶槽 0 + 卸悟纹 + 武器 Lv2 + 流脉 Lv1 + 分解 1 件 Ember_Head。 */
	TMap<FString, float> ClientExpectedAttrs()
	{
		TMap<FString, float> M;
		M.Add(TEXT("MaxHealth"), 1570.f);
		M.Add(TEXT("Attack"), 129.f);
		M.Add(TEXT("Defense"), 78.f);
		M.Add(TEXT("CritRate"), 0.f);
		M.Add(TEXT("CritDamage"), 0.f);
		M.Add(TEXT("PhysicalBonus"), 0.f);
		M.Add(TEXT("FireBonus"), 0.f);
		M.Add(TEXT("IceBonus"), 0.11f);
		M.Add(TEXT("LightningBonus"), 0.f);
		M.Add(TEXT("FollowUpRate"), 0.f);
		M.Add(TEXT("Valor"), 0.03f);
		M.Add(TEXT("BasicAttackBonus"), 0.05f);
		M.Add(TEXT("SkillDamageBonus"), 0.f);
		M.Add(TEXT("UltimateDamageBonus"), 0.f);
		M.Add(TEXT("AllDamageBonus"), 0.f);
		M.Add(TEXT("BreakEfficiency"), 0.14f);
		M.Add(TEXT("BreakPower"), 0.f);
		M.Add(TEXT("CooldownReduction"), 0.04f);
		M.Add(TEXT("HealingPower"), 0.f);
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
}

void UTrainS5RoomTestSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	FString RoleStr;
	FParse::Value(FCommandLine::Get(), TEXT("TrainS5RoomRole="), RoleStr);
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
	FParse::Value(FCommandLine::Get(), TEXT("TrainS5RoomAddress="), Address);

	bActive = Role != ERole::None;
	bFinished = false;
	Stage = EStage::Start;
	ActiveStart = FPlatformTime::Seconds();
	StageStart = ActiveStart;
	if (bActive)
	{
		UE_LOG(LogTemp, Display, TEXT("[S5RoomTest] 启动：角色=%s 地址=%s"), *RoleTag(), *Address);
	}
}

void UTrainS5RoomTestSubsystem::Deinitialize()
{
	bActive = false;
	Super::Deinitialize();
}

TStatId UTrainS5RoomTestSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UTrainS5RoomTestSubsystem, STATGROUP_Tickables);
}

FString UTrainS5RoomTestSubsystem::RoleTag() const
{
	switch (Role)
	{
	case ERole::Host: return TEXT("HOST");
	case ERole::Client: return TEXT("CLIENT");
	case ERole::Rejected: return TEXT("REJECTED");
	default: return TEXT("NONE");
	}
}

void UTrainS5RoomTestSubsystem::Enter(EStage NewStage, float TimeoutSeconds)
{
	Stage = NewStage;
	StageStart = FPlatformTime::Seconds();
	StageTimeout = TimeoutSeconds;
}

void UTrainS5RoomTestSubsystem::Check(bool bCondition, const FString& What)
{
	if (bCondition)
	{
		++PassCount;
		UE_LOG(LogTemp, Display, TEXT("[S5RoomTest] %s OK: %s"), *RoleTag(), *What);
	}
	else
	{
		++FailCount;
		UE_LOG(LogTemp, Error, TEXT("[S5RoomTest] %s FAIL: %s"), *RoleTag(), *What);
	}
}

void UTrainS5RoomTestSubsystem::Finish()
{
	if (bFinished)
	{
		return;
	}
	bFinished = true;
	const bool bOk = FailCount == 0 && PassCount > 0;
	UE_LOG(LogTemp, Display, TEXT("[S5RoomTest] ===== %s RESULT: %s (pass=%d fail=%d) ====="), *RoleTag(), bOk ? TEXT("PASS") : TEXT("FAIL"), PassCount, FailCount);
	FPlatformMisc::RequestExitWithStatus(false, bOk ? 0 : 1);
}

FString UTrainS5RoomTestSubsystem::GetOwnProfile() const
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

ATrainPlayerController* UTrainS5RoomTestSubsystem::GetLocalPC() const
{
	const UWorld* World = GetWorld();
	return World ? Cast<ATrainPlayerController>(World->GetFirstPlayerController()) : nullptr;
}

APlayerController* UTrainS5RoomTestSubsystem::FindPlayerControllerByProfile(const FString& ProfileId) const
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

bool UTrainS5RoomTestSubsystem::HasMemberWithProfile(const FString& ProfileId, bool* bOutIsHost) const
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

ATrainBaseHero* UTrainS5RoomTestSubsystem::GetHeroForPC(APlayerController* PC) const
{
	return PC ? Cast<ATrainBaseHero>(PC->GetPawn()) : nullptr;
}

int32 UTrainS5RoomTestSubsystem::FindApplicantSlot(const FString& ProfileId) const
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

void UTrainS5RoomTestSubsystem::SendKey(const FKey Key, bool bPressed)
{
	ATrainPlayerController* PC = GetLocalPC();
	if (!PC)
	{
		return;
	}
	PC->InputKey(FInputKeyEventArgs::CreateSimulated(Key, bPressed ? IE_Pressed : IE_Released, bPressed ? 1.f : 0.f));
}

void UTrainS5RoomTestSubsystem::Tick(float DeltaTime)
{
	if (!bActive || bFinished)
	{
		return;
	}
	const double Now = FPlatformTime::Seconds();
	if (Now - ActiveStart > 420.0)
	{
		Check(false, TEXT("S5 联机测试总超时 420 s"));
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
void UTrainS5RoomTestSubsystem::TickHost()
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
	const FString HostProfile = TEXT("Test_S5RH");
	const FString ClientProfile = TEXT("Test_S5RC1");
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
			&& D0.Runes[0] == TEXT("Rune_Attack") && D0.Runes[1] == TEXT("Rune_Guard") && D0.Runes[2] == TEXT("Rune_Insight")
			&& D0.DungeonKeys == 5 && D0.Bag.Num() == 0 && D0.Currencies.Gold == 0
			&& D0.ProcessedRewardIds.Contains(TEXT("InitRunes:S5")) && !D0.ProcessedRewardIds.Contains(TEXT("S5Kit:1")),
			TEXT("房主新档为 S5 默认档案（v3 / 5 空槽 / 3 初始铭文 / 钥匙 5 / 未发测试包）"));

		FString Msg;
		Check(TrainGrowth::GrantS5Kit(Prof, Msg) && Msg.Contains(TEXT("已发放 S5 测试包")), FString::Printf(TEXT("房主个人世界发放 S5 测试包：%s"), *Msg));
		const bool bChest = TrainApplyChestRewardToLocalProfile(World, TEXT("Dungeon_S4"), Msg);
		Check(bChest && Msg.Contains(TEXT("获得 金币 ×")) && Msg.Contains(TEXT("获得 精华 ×")), TEXT("房主个人世界开宝箱成功（金币/精华入账）"));

		FTrainProfileData& D = Prof->GetMutableData();
		Check(D.DungeonKeys == 9 && D.ProcessedRewardIds.Contains(TEXT("Dungeon_S4:Chest:Test_S5RH:Chest1")), FString::Printf(TEXT("房主宝箱：钥匙 5→%d，已处理标记写入"), D.DungeonKeys));

		// 穿霜誓 5 件
		static const TCHAR* HostFrostDefs[TrainEquipmentSlotCount] = { TEXT("Frost_Head"), TEXT("Frost_Chest"), TEXT("Frost_Legs"), TEXT("Frost_Boots"), TEXT("Frost_Accessory") };
		bool bEquipOk = true;
		for (int32 SlotIndex = 0; SlotIndex < TrainEquipmentSlotCount; ++SlotIndex)
		{
			const int32 BagIdx = FindBagIndexIn(D.Bag, TEXT("Equipment"), HostFrostDefs[SlotIndex]);
			Check(BagIdx != INDEX_NONE, FString::Printf(TEXT("房主包内存在 %s"), HostFrostDefs[SlotIndex]));
			if (BagIdx == INDEX_NONE)
			{
				bEquipOk = false;
				break;
			}
			const FString InstanceId = D.Bag[BagIdx].InstanceId;
			const bool bOk = Session->RequestGrowthOp(TEXT("EquipItem"), 0, InstanceId, Msg);
			Check(bOk && Msg.Contains(TEXT("已装备")), FString::Printf(TEXT("房主装备 %s：%s"), HostFrostDefs[SlotIndex], *Msg));
			if (!bOk)
			{
				bEquipOk = false;
				break;
			}
		}
		if (!bEquipOk)
		{
			Finish();
			return;
		}
		for (int32 SlotIndex = 0; SlotIndex < TrainEquipmentSlotCount; ++SlotIndex)
		{
			Check(D.Equipment.IsValidIndex(SlotIndex) && D.Equipment[SlotIndex].DefinitionId == HostFrostDefs[SlotIndex], FString::Printf(TEXT("房主槽 %d 已穿戴 %s"), SlotIndex + 1, HostFrostDefs[SlotIndex]));
		}

		// 卸悟纹（槽 3）
		Check(Session->RequestGrowthOp(TEXT("UnequipRune"), 2, FString(), Msg) && Msg.Contains(TEXT("已卸下")), FString::Printf(TEXT("房主卸下悟纹：%s"), *Msg));
		Check(D.Runes.IsValidIndex(2) && D.Runes[2].IsEmpty(), TEXT("房主铭文槽 3 为空"));

		// 镶炎晶到槽 0
		{
			const int32 GemIdx = FindBagIndexIn(D.Bag, TEXT("Gem"), TEXT("Gem_Flame"));
			Check(GemIdx != INDEX_NONE, TEXT("房主包内存在炎晶"));
			if (GemIdx == INDEX_NONE)
			{
				Finish();
				return;
			}
			const FString GemInstance = D.Bag[GemIdx].InstanceId;
			Check(Session->RequestGrowthOp(TEXT("SocketGem"), 0, GemInstance, Msg) && Msg.Contains(TEXT("已镶嵌")), FString::Printf(TEXT("房主镶嵌炎晶到槽 1：%s"), *Msg));
			Check(D.Equipment[0].Gem == TEXT("Gem_Flame"), FString::Printf(TEXT("房主槽 1 宝石为 Gem_Flame（实际 %s）"), *D.Equipment[0].Gem));
		}

		// 分解 1 件 Ember_Head
		{
			const int32 EmberIdx = FindBagIndexIn(D.Bag, TEXT("Equipment"), TEXT("Ember_Head"));
			Check(EmberIdx != INDEX_NONE, TEXT("房主包内存在 Ember_Head"));
			if (EmberIdx != INDEX_NONE)
			{
				const FString EmberInstance = D.Bag[EmberIdx].InstanceId;
				const int32 BagBefore = D.Bag.Num();
				Check(Session->RequestGrowthOp(TEXT("DisassembleItem"), 0, EmberInstance, Msg) && Msg.Contains(TEXT("已分解")), FString::Printf(TEXT("房主分解 Ember_Head：%s"), *Msg));
				Check(D.Bag.Num() == BagBefore - 1 && D.Materials.FindRef(TEXT("SynthesisShard")) == 1, TEXT("房主分解：背包 -1 / 合成材料 1"));
			}
		}

		// 升武器 Lv2
		Check(Session->RequestGrowthOp(TEXT("UpgradeWeapon"), 0, FString(), Msg) && Msg.Contains(TEXT("升级至 Lv.2")), FString::Printf(TEXT("房主升级武器 Lv2：%s"), *Msg));
		Check(D.Weapon.WeaponId == TEXT("Weapon_Hero01") && D.Weapon.Level == 2, TEXT("房主档案武器 Weapon_Hero01 Lv2"));
		Session->SyncGrowthSnapshot();

		const FTrainAttributeSnapshot Snap = TrainGrowth::BuildSnapshot(D, Data);
		const FString SnapDiff = DescribeAttrDiff(Snap.Final, HostExpectedAttrs(), 0.01f);
		Check(SnapDiff.IsEmpty(), SnapDiff.IsEmpty() ? TEXT("房主最终属性快照 19 项符合预期（霜誓 5 件+炎晶+2 铭文+武器 Lv2）") : FString::Printf(TEXT("房主最终属性快照不符：%s"), *SnapDiff));
		Check(Snap.GloryCurrent == 10 && Snap.GloryHighest == 10, FString::Printf(TEXT("房主荣耀当前/最高 = 10/10（实际 %d/%d）"), Snap.GloryCurrent, Snap.GloryHighest));

		Check(HostPS != nullptr, TEXT("房主 PlayerState 可用"));
		if (HostPS)
		{
			Check(HostPS->HasGrowthSnapshot(), TEXT("房主 PS 养成快照已同步"));
			const FString PSDiff = DescribeAttrDiff(BuildPSActuals(HostPS), HostExpectedAttrs(), 0.01f);
			Check(PSDiff.IsEmpty(), PSDiff.IsEmpty() ? TEXT("房主 PS 19 项属性符合预期") : FString::Printf(TEXT("房主 PS 属性不符：%s"), *PSDiff));
			Check(HostPS->GetBasicAttackLevel() == 1 && HostPS->GetQSkillLevel() == 1, FString::Printf(TEXT("房主 PS 技能等级：普攻 %d / 技能一 %d"), HostPS->GetBasicAttackLevel(), HostPS->GetQSkillLevel()));
			UTrainVitalAttributeSet* Vital = HostPS->GetVitalAttributeSet();
			UTrainHeroAttributeSet* HeroAttrs = HostPS->GetHeroAttributeSet();
			Check(Vital && NearF(Vital->GetMaxHealth(), 1570.f, 0.5f) && NearF(Vital->GetHealth(), 1570.f, 1.0f), FString::Printf(TEXT("房主属性集：MaxHealth=1570 / Health=1570（实际 %.1f/%.1f）"), Vital ? Vital->GetMaxHealth() : -1.f, Vital ? Vital->GetHealth() : -1.f));
			Check(HeroAttrs && NearF(HeroAttrs->GetAttack(), 124.f) && NearF(HeroAttrs->GetDefense(), 78.f) && NearF(HeroAttrs->GetCritRate(), 0.f), TEXT("房主属性集：Attack=124 / Defense=78 / CritRate=0"));
		}
		Check(HostHero != nullptr, TEXT("房主英雄可用"));
		if (HostHero)
		{
			Check(NearF(HostHero->GetQSkillCooldownSeconds(), 5.76f, 0.002f), FString::Printf(TEXT("房主 Q 冷却缩减 6*(1-0.04)=5.76（实际 %.4f）"), HostHero->GetQSkillCooldownSeconds()));
			ATrainDummy* Dummy = FindDummyActor(World);
			Check(Dummy != nullptr, TEXT("房主个人世界存在存活的训练假人"));
			if (Dummy)
			{
				UAbilitySystemComponent* HeroASC = HostHero->GetTrainASC();
				UAbilitySystemComponent* DummyASC = Dummy->GetAbilitySystemComponent();
				const float H0 = Dummy->GetHealthValue();
				UTrainCombatLibrary::ApplyDamage(HeroASC, DummyASC, 100.f, TrainGameplayTags::Damage_Hero_Basic);
				const float H1 = Dummy->GetHealthValue();
				Check(NearF(H0 - H1, 130.2f, 0.05f), FString::Printf(TEXT("房主伤害：普攻 100 → -%.4f（预期 130.2）"), H0 - H1));
				UTrainCombatLibrary::ApplyDamage(HeroASC, DummyASC, 250.f, TrainGameplayTags::Damage_Hero_Q);
				const float H2 = Dummy->GetHealthValue();
				Check(NearF(H1 - H2, 325.5f, 0.05f), FString::Printf(TEXT("房主伤害：技能一 250 → -%.4f（预期 325.5）"), H1 - H2));
				UTrainCombatLibrary::ApplyDamage(HeroASC, DummyASC, 130.f, TrainGameplayTags::Damage_Hero_DodgeAttack);
				const float H3 = Dummy->GetHealthValue();
				Check(NearF(H2 - H3, 179.4156f, 0.05f), FString::Printf(TEXT("房主伤害：闪避攻击 130 → -%.4f（预期 179.4156）"), H2 - H3));
			}
		}
		UE_LOG(LogTemp, Display, TEXT("[S5RoomTest] HOST_PERSONAL_GROWTH_OK"));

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
			UE_LOG(LogTemp, Display, TEXT("[S5RoomTest] HOST_LISTENING"));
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
		UE_LOG(LogTemp, Display, TEXT("[S5RoomTest] HOST_APPLICANT_SEEN"));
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
		UE_LOG(LogTemp, Display, TEXT("[S5RoomTest] HOST_CLIENT_JOINED_OK"));
		Enter(EStage::HostWaitClientGrowth, 60.f);
		break;
	}

	case EStage::HostWaitClientGrowth:
	{
		if (!HostPS || !ClientPS || !ClientHero || !HostHero)
		{
			return;
		}
		if (!HostPS->HasGrowthSnapshot())
		{
			return;
		}
		if (!ClientPS->HasGrowthSnapshot() || !NearF(ClientPS->GetGrowthAttribute(TEXT("Attack"), 0.f), 129.f, 0.01f) || ClientPS->GetQSkillLevel() != 2 || ClientPS->GetGlorySnapshot() != 10)
		{
			return;
		}
		Check(ClientPS->GetGrowthNetSnapshot().ProfileId == ClientProfile, FString::Printf(TEXT("房主端客户端 PS 养成摘要 ProfileId=%s"), *ClientPS->GetGrowthNetSnapshot().ProfileId));
		const FString HostPSDiff = DescribeAttrDiff(BuildPSActuals(HostPS), HostExpectedAttrs(), 0.01f);
		Check(HostPSDiff.IsEmpty(), HostPSDiff.IsEmpty() ? TEXT("建房重载后房主 PS 属性保持符合预期") : FString::Printf(TEXT("建房重载后房主 PS 属性不符：%s"), *HostPSDiff));
		const FString ClientPSDiff = DescribeAttrDiff(BuildPSActuals(ClientPS), ClientExpectedAttrs(), 0.01f);
		Check(ClientPSDiff.IsEmpty(), ClientPSDiff.IsEmpty() ? TEXT("房主端客户端 PS 19 项属性符合预期") : FString::Printf(TEXT("房主端客户端 PS 属性不符：%s"), *ClientPSDiff));
		Check(ClientPS->GetBasicAttackLevel() == 1 && ClientPS->GetQSkillLevel() == 2, FString::Printf(TEXT("客户端技能等级：普攻 %d / 技能一 %d"), ClientPS->GetBasicAttackLevel(), ClientPS->GetQSkillLevel()));
		Check(ClientPS->GetGlorySnapshot() == 10, FString::Printf(TEXT("客户端荣耀快照 = 10（实际 %d）"), ClientPS->GetGlorySnapshot()));
		Check(NearF(ClientHero->GetQSkillCooldownSeconds(), 5.76f, 0.002f), FString::Printf(TEXT("客户端 Q 冷却 5.76（实际 %.4f）"), ClientHero->GetQSkillCooldownSeconds()));
		UE_LOG(LogTemp, Display, TEXT("[S5RoomTest] HOST_CLIENT_GROWTH_SYNCED"));
		Enter(EStage::HostDamageChecks, 10.f);
		break;
	}

	case EStage::HostDamageChecks:
	{
		if (Now - StageStart < 0.3)
		{
			return;
		}
		ATrainDummy* Dummy = FindDummyActor(World);
		Check(Dummy != nullptr, TEXT("房主世界存在存活的训练假人"));
		if (!Dummy || !ClientHero || !HostHero)
		{
			Finish();
			return;
		}
		UAbilitySystemComponent* DummyASC = Dummy->GetAbilitySystemComponent();
		// 房主世界内按客户端上报的养成摘要结算客户端英雄伤害
		UAbilitySystemComponent* ClientASC = ClientHero->GetTrainASC();
		const float C0 = Dummy->GetHealthValue();
		UTrainCombatLibrary::ApplyDamage(ClientASC, DummyASC, 100.f, TrainGameplayTags::Damage_Hero_Basic);
		const float C1 = Dummy->GetHealthValue();
		Check(NearF(C0 - C1, 139.32f, 0.05f), FString::Printf(TEXT("房主端结算客户端普攻 100 → -%.4f（预期 139.32）"), C0 - C1));
		UTrainCombatLibrary::ApplyDamage(ClientASC, DummyASC, 250.f, TrainGameplayTags::Damage_Hero_Q);
		const float C2 = Dummy->GetHealthValue();
		Check(NearF(C1 - C2, 365.3925f, 0.05f), FString::Printf(TEXT("房主端结算客户端技能一 250（Lv2）→ -%.4f（预期 365.3925）"), C1 - C2));
		UTrainCombatLibrary::ApplyDamage(ClientASC, DummyASC, 130.f, TrainGameplayTags::Damage_Hero_DodgeAttack);
		const float C3 = Dummy->GetHealthValue();
		Check(NearF(C2 - C3, 201.03876f, 0.05f), FString::Printf(TEXT("房主端结算客户端闪避攻击 130 → -%.4f（预期 201.03876）"), C2 - C3));
		// 房主自身英雄（Attack 124 / 无破招/元素技能加成，仅 FireBonus 5% 对 Q、IceBonus 6% 对闪避攻击）
		UAbilitySystemComponent* HostASC = HostHero->GetTrainASC();
		const float H0 = Dummy->GetHealthValue();
		UTrainCombatLibrary::ApplyDamage(HostASC, DummyASC, 100.f, TrainGameplayTags::Damage_Hero_Basic);
		const float H1 = Dummy->GetHealthValue();
		Check(NearF(H0 - H1, 130.2f, 0.05f), FString::Printf(TEXT("房主端结算房主普攻 100 → -%.4f（预期 130.2）"), H0 - H1));
		UTrainCombatLibrary::ApplyDamage(HostASC, DummyASC, 250.f, TrainGameplayTags::Damage_Hero_Q);
		const float H2 = Dummy->GetHealthValue();
		Check(NearF(H1 - H2, 325.5f, 0.05f), FString::Printf(TEXT("房主端结算房主技能一 250（Lv1）→ -%.4f（预期 325.5）"), H1 - H2));
		UTrainCombatLibrary::ApplyDamage(HostASC, DummyASC, 130.f, TrainGameplayTags::Damage_Hero_DodgeAttack);
		const float H3 = Dummy->GetHealthValue();
		Check(NearF(H2 - H3, 179.4156f, 0.05f), FString::Printf(TEXT("房主端结算房主闪避攻击 130 → -%.4f（预期 179.4156）"), H2 - H3));
		UE_LOG(LogTemp, Display, TEXT("[S5RoomTest] HOST_DAMAGE_OK"));
		Enter(EStage::HostRoleReadyChecks, 60.f);
		break;
	}

	case EStage::HostRoleReadyChecks:
	{
		if (Now - StageStart < 0.4)
		{
			return;
		}
		if (!HostPS || !ClientPS || !HostHero || !ClientHero || !GM || !GS || !PC || !PC->GetPawn())
		{
			return;
		}
		PC->GetPawn()->SetActorLocation(Session->GetEntranceLocation() + FVector(0.f, 0.f, 100.f), false, nullptr, ETeleportType::TeleportPhysics);
		if (SubStart > 0.0)
		{
			if (Now - SubStart < 1.2)
			{
				return;
			}
			SubStart = 0.0;
			FString Reason;
			const bool bCan = GM->CanStartDungeon(PC, false, &Reason);
			Check(bCan, FString::Printf(TEXT("房主开始联机副本条件满足（%s）"), *Reason));
			Check(GM->RequestStartDungeon(PC, false), TEXT("房主开始联机副本"));
			Enter(EStage::HostWaitDungeon, 60.f);
			return;
		}
		if (!HostPS->IsReady())
		{
			GM->RequestSetReady(PC, true);
		}
		if (!HostPS->IsReady() || !ClientPS->IsReady())
		{
			return;
		}
		Check(HostPS->GetRoleId() == TEXT("Assault") && ClientPS->GetRoleId() == TEXT("Assault"), FString::Printf(TEXT("进本前定位：房主 %s / 客户端 %s"), *HostPS->GetRoleId(), *ClientPS->GetRoleId()));
		Check(Session->GetMemberCount() == 2, TEXT("进本前成员数为 2"));
		SubStart = Now;
		break;
	}

	case EStage::HostWaitDungeon:
	{
		if (!World->GetMapName().Contains(TEXT("L_CombatDungeon")) || !Session->IsDungeonWorld() || !GS || !GS->IsInDungeon()
			|| GS->GetDungeonWave() != 1 || !HostHero || !ClientHero || Session->GetMemberCount() != 2
			|| !HostPS || !ClientPS || !HostPS->HasGrowthSnapshot() || !ClientPS->HasGrowthSnapshot()
			|| !NearF(ClientPS->GetGrowthAttribute(TEXT("Attack"), 0.f), 129.f, 0.01f) || Now - StageStart < 2.0)
		{
			return;
		}
		Check(HostHero && ClientHero && !HostHero->IsDead() && !ClientHero->IsDead(), TEXT("进本：房主/客户端英雄存活"));
		const bool bHostOk = NearF(HostPS->GetGrowthAttribute(TEXT("Attack"), 0.f), 124.f, 0.01f) && NearF(HostPS->GetGrowthAttribute(TEXT("MaxHealth"), 0.f), 1570.f, 0.01f);
		Check(bHostOk, FString::Printf(TEXT("进本：房主属性快照保持（Attack %.2f / MaxHealth %.2f）"), HostPS->GetGrowthAttribute(TEXT("Attack"), 0.f), HostPS->GetGrowthAttribute(TEXT("MaxHealth"), 0.f)));
		const bool bClientOk = NearF(ClientPS->GetGrowthAttribute(TEXT("Attack"), 0.f), 129.f, 0.01f) && ClientPS->GetQSkillLevel() == 2;
		Check(bClientOk, FString::Printf(TEXT("进本：房主端客户端属性快照保持（Attack %.2f / Q 等级 %d）"), ClientPS->GetGrowthAttribute(TEXT("Attack"), 0.f), ClientPS->GetQSkillLevel()));
		UE_LOG(LogTemp, Display, TEXT("[S5RoomTest] HOST_DUNGEON_ENTERED"));
		Enter(EStage::HostDungeonReadOnly, 10.f);
		break;
	}

	case EStage::HostDungeonReadOnly:
	{
		if (!Prof || !HostPS)
		{
			return;
		}
		const int64 RevBefore = Prof->GetRevision();
		const float AttackBefore = HostPS->GetGrowthAttribute(TEXT("Attack"), 0.f);
		const int32 BagBefore = Prof->GetMutableData().Bag.Num();
		const int32 GoldBefore = Prof->GetMutableData().Currencies.Gold;
		const int32 FlowBefore = Prof->GetMutableData().Flow.Level;
		FString Msg;
		const bool bDeny1 = !Session->RequestGrowthOp(TEXT("UpgradeWeapon"), 0, FString(), Msg) && Msg.Contains(TEXT("只读"));
		Check(bDeny1, FString::Printf(TEXT("副本内房主养成请求被拒（只读）：%s"), *Msg));
		const bool bDeny2 = !Session->RequestGrowthOp(TEXT("UnequipRune"), 0, FString(), Msg) && Msg.Contains(TEXT("只读"));
		Check(bDeny2, FString::Printf(TEXT("副本内房主铭文请求被拒（只读）：%s"), *Msg));
		const FTrainProfileData& After = Prof->GetMutableData();
		Check(Prof->GetRevision() == RevBefore, TEXT("副本内房主请求不改档（版本不变）"));
		Check(After.Bag.Num() == BagBefore && After.Currencies.Gold == GoldBefore && After.Flow.Level == FlowBefore && After.Equipment[0].Gem == TEXT("Gem_Flame"), TEXT("副本内房主请求不改档（背包/金币/流脉/宝石不变）"));
		Check(HostPS->HasGrowthSnapshot() && NearF(HostPS->GetGrowthAttribute(TEXT("Attack"), 0.f), AttackBefore, 0.01f), FString::Printf(TEXT("副本内房主属性快照不变（Attack %.2f）"), HostPS->GetGrowthAttribute(TEXT("Attack"), 0.f)));
		UE_LOG(LogTemp, Display, TEXT("[S5RoomTest] HOST_DUNGEON_READONLY_OK"));
		Enter(EStage::HostKeepAlive, 30.f);
		break;
	}

	case EStage::HostKeepAlive:
	{
		if (Now - StageStart < 25.0)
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
void UTrainS5RoomTestSubsystem::TickClient()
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
	const FString HostProfile = TEXT("Test_S5RH");
	const FString OwnProfile = TEXT("Test_S5RC1");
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
		Check(D.SchemaVersion == 3 && D.Equipment.Num() == 5 && D.Runes.Num() == 3 && D.DungeonKeys == 5 && D.Bag.Num() == 0 && D.Currencies.Gold == 0 && D.ProcessedRewardIds.Contains(TEXT("InitRunes:S5")), TEXT("客户端新档为 S5 默认档案"));

		FString Msg;
		Check(TrainGrowth::GrantS5Kit(Prof, Msg) && Msg.Contains(TEXT("已发放 S5 测试包")), FString::Printf(TEXT("客户端个人世界发放 S5 测试包：%s"), *Msg));
		Check(TrainApplyChestRewardToLocalProfile(World, TEXT("Dungeon_S4"), Msg) && Msg.Contains(TEXT("获得 金币 ×")) && Msg.Contains(TEXT("获得 精华 ×")), TEXT("客户端个人世界开宝箱成功（只影响本机档案）"));
		Check(D.DungeonKeys == 9 && D.ProcessedRewardIds.Contains(TEXT("Dungeon_S4:Chest:Test_S5RC1:Chest1")), FString::Printf(TEXT("客户端宝箱：钥匙 5→%d，已处理标记写入"), D.DungeonKeys));

		// 个人世界本地操作：装霜誓头甲 / 升武器 / 升 Q 技能
		const int32 HeadIdx = FindBagIndexIn(D.Bag, TEXT("Equipment"), TEXT("Frost_Head"));
		Check(HeadIdx != INDEX_NONE, TEXT("客户端包内存在 Frost_Head"));
		if (HeadIdx == INDEX_NONE)
		{
			Finish();
			return;
		}
		Check(Session->RequestGrowthOp(TEXT("EquipItem"), 0, D.Bag[HeadIdx].InstanceId, Msg) && Msg.Contains(TEXT("已装备")), FString::Printf(TEXT("客户端个人世界装备霜誓头甲：%s"), *Msg));
		Check(Session->RequestGrowthOp(TEXT("UpgradeWeapon"), 0, FString(), Msg) && Msg.Contains(TEXT("升级至 Lv.2")), FString::Printf(TEXT("客户端个人世界升级武器 Lv2：%s"), *Msg));
		Check(Session->RequestGrowthOp(TEXT("UpgradeSkill"), 0, TEXT("QSkill"), Msg) && Msg.Contains(TEXT("升级至 Lv.2")), FString::Printf(TEXT("客户端个人世界升级技能一 Lv2：%s"), *Msg));
		Check(D.Equipment[0].DefinitionId == TEXT("Frost_Head") && D.Weapon.Level == 2 && D.Flow.Level == 0 && D.Runes[2] == TEXT("Rune_Insight"), TEXT("客户端个人世界养成：霜誓头甲 / 武器 Lv2 / 流脉 Lv0 / 3 铭文"));
		Check(D.Currencies.Gold >= 380 && D.Currencies.Gold <= 420, FString::Printf(TEXT("客户端个人世界金币 = 500 + 宝箱 - 200（实际 %d）"), D.Currencies.Gold));
		Check(D.Runes[2] == TEXT("Rune_Insight") && D.Glory.Current == 2 && D.Glory.Highest == 2, FString::Printf(TEXT("客户端个人世界荣耀：单件装等 10 → 当前/最高 2（实际 %d/%d）"), D.Glory.Current, D.Glory.Highest));

		if (Session->JoinByAddress(Address))
		{
			UE_LOG(LogTemp, Display, TEXT("[S5RoomTest] CLIENT_REQUEST_JOIN %s"), *OwnProfile);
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
		UE_LOG(LogTemp, Display, TEXT("[S5RoomTest] CLIENT_APPLICANT_SEEN"));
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
		UE_LOG(LogTemp, Display, TEXT("[S5RoomTest] CLIENT_JOINED_OK"));
		Enter(EStage::ClientHostWorldOps, 60.f);
		ClientOpIndex = 0;
		ClientOpIssuedAt = 0.0;
		break;
	}

	case EStage::ClientHostWorldOps:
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
		FTrainProfileData& D = Prof->GetMutableData();
		if (!D.Equipment.IsValidIndex(4) || D.Runes.Num() < 3)
		{
			Finish();
			return;
		}

		// 上一笔房主世界请求是否完成
		if (ClientOpIssuedAt > 0.0)
		{
			bool bDone = false;
			switch (ClientOpIndex)
			{
			case 0: bDone = D.Equipment[1].DefinitionId == TEXT("Frost_Chest"); break;
			case 1: bDone = D.Equipment[2].DefinitionId == TEXT("Frost_Legs"); break;
			case 2: bDone = D.Equipment[3].DefinitionId == TEXT("Frost_Boots"); break;
			case 3: bDone = D.Equipment[4].DefinitionId == TEXT("Frost_Accessory"); break;
			case 4: bDone = D.Runes[2].IsEmpty(); break;
			case 5: bDone = D.Equipment[0].Gem == TEXT("Gem_Frost"); break;
			case 6: bDone = D.Materials.FindRef(TEXT("SynthesisShard")) >= 1; break;
			case 7: bDone = D.Flow.Level == 1; break;
			default: break;
			}
			if (!bDone)
			{
				if (Now - ClientOpIssuedAt > 8.0)
				{
					Check(false, FString::Printf(TEXT("客机房主世界养成请求 %d 超时未完成（最近消息：%s）"), ClientOpIndex, *Session->GetLastGrowthOpMessage()));
					Finish();
				}
				return;
			}
			Check(true, FString::Printf(TEXT("客机房主世界养成请求 %d 已由房主批准并执行：%s"), ClientOpIndex, *Session->GetLastGrowthOpMessage()));
			++ClientOpIndex;
			ClientOpIssuedAt = 0.0;
		}

		if (ClientOpIndex >= 8)
		{
			const FTrainAttributeSnapshot Snap = TrainGrowth::BuildSnapshot(D, Data);
			const FString Diff = DescribeAttrDiff(Snap.Final, ClientExpectedAttrs(), 0.01f);
			Check(Diff.IsEmpty(), Diff.IsEmpty() ? TEXT("客户端最终属性快照 19 项符合预期（霜誓 5 件+霜晶+2 铭文+武器 Lv2+流脉 Lv1）") : FString::Printf(TEXT("客户端最终属性快照不符：%s"), *Diff));
			Check(Snap.GloryCurrent == 10 && Snap.GloryHighest == 10, FString::Printf(TEXT("客户端荣耀当前/最高 = 10/10（实际 %d/%d）"), Snap.GloryCurrent, Snap.GloryHighest));
			Check(D.Weapon.Level == 2 && D.Flow.Level == 1 && D.Flow.TalentChoice == TEXT("A"), TEXT("客户端档案：武器 Lv2 / 流脉 Lv1 / 天赋 A"));
			Check(D.Equipment[0].DefinitionId == TEXT("Frost_Head") && D.Equipment[0].Gem == TEXT("Gem_Frost")
				&& D.Equipment[1].DefinitionId == TEXT("Frost_Chest") && D.Equipment[2].DefinitionId == TEXT("Frost_Legs")
				&& D.Equipment[3].DefinitionId == TEXT("Frost_Boots") && D.Equipment[4].DefinitionId == TEXT("Frost_Accessory"),
				TEXT("客户端档案：霜誓 5 件穿戴 + 槽 1 霜晶"));
			Check(D.Runes[0] == TEXT("Rune_Attack") && D.Runes[1] == TEXT("Rune_Guard") && D.Runes[2].IsEmpty(), TEXT("客户端档案：2 铭文（战纹/守纹），悟纹已卸"));
			Check(D.Materials.FindRef(TEXT("SynthesisShard")) == 1, TEXT("客户端档案：合成材料 1"));
			Check(D.Currencies.Gold >= 280 && D.Currencies.Gold <= 320 && D.Currencies.Essence >= 80 && D.Currencies.Essence <= 90,
				FString::Printf(TEXT("客户端档案经济：金币 %d（280..320）/ 精华 %d（80..90）"), D.Currencies.Gold, D.Currencies.Essence));
			Check(D.ProcessedRewardIds.Contains(TEXT("S5Kit:1")) && D.ProcessedRewardIds.Contains(TEXT("Dungeon_S4:Chest:Test_S5RC1:Chest1")) && D.ProcessedRewardIds.Contains(TEXT("InitRunes:S5")),
				TEXT("客户端档案：Processed 标记含测试包/本位面宝箱/初始铭文"));
			UE_LOG(LogTemp, Display, TEXT("[S5RoomTest] CLIENT_GROWTH_OK"));
			Enter(EStage::ClientWaitSelfGrowthSynced, 25.f);
			return;
		}

		const TCHAR* Op = nullptr;
		int32 SlotIndex = 0;
		FString Arg;
		switch (ClientOpIndex)
		{
		case 0:
		{
			const int32 Idx = FindBagIndexIn(D.Bag, TEXT("Equipment"), TEXT("Frost_Chest"));
			if (Idx != INDEX_NONE) { Op = TEXT("EquipItem"); Arg = D.Bag[Idx].InstanceId; }
			break;
		}
		case 1:
		{
			const int32 Idx = FindBagIndexIn(D.Bag, TEXT("Equipment"), TEXT("Frost_Legs"));
			if (Idx != INDEX_NONE) { Op = TEXT("EquipItem"); Arg = D.Bag[Idx].InstanceId; }
			break;
		}
		case 2:
		{
			const int32 Idx = FindBagIndexIn(D.Bag, TEXT("Equipment"), TEXT("Frost_Boots"));
			if (Idx != INDEX_NONE) { Op = TEXT("EquipItem"); Arg = D.Bag[Idx].InstanceId; }
			break;
		}
		case 3:
		{
			const int32 Idx = FindBagIndexIn(D.Bag, TEXT("Equipment"), TEXT("Frost_Accessory"));
			if (Idx != INDEX_NONE) { Op = TEXT("EquipItem"); Arg = D.Bag[Idx].InstanceId; }
			break;
		}
		case 4:
			Op = TEXT("UnequipRune");
			SlotIndex = 2;
			break;
		case 5:
		{
			const int32 Idx = FindBagIndexIn(D.Bag, TEXT("Gem"), TEXT("Gem_Frost"));
			if (Idx != INDEX_NONE) { Op = TEXT("SocketGem"); SlotIndex = 0; Arg = D.Bag[Idx].InstanceId; }
			break;
		}
		case 6:
		{
			const int32 Idx = FindBagIndexIn(D.Bag, TEXT("Equipment"), TEXT("Ember_Head"));
			if (Idx != INDEX_NONE) { Op = TEXT("DisassembleItem"); Arg = D.Bag[Idx].InstanceId; }
			break;
		}
		case 7:
			Op = TEXT("UpgradeFlow");
			break;
		default:
			break;
		}
		if (!Op)
		{
			Check(false, FString::Printf(TEXT("客户端房主世界操作 %d：所需背包物品不存在"), ClientOpIndex));
			Finish();
			return;
		}
		FString Msg;
		const bool bSubmitted = Session->RequestGrowthOp(Op, SlotIndex, Arg, Msg);
		if (!bSubmitted || !Msg.Contains(TEXT("已提交")))
		{
			Check(false, FString::Printf(TEXT("客户端房主世界提交请求 %d（%s）被拒：%s"), ClientOpIndex, Op, *Msg));
			Finish();
			return;
		}
		ClientOpIssuedAt = Now;
		break;
	}

	case EStage::ClientWaitSelfGrowthSynced:
	{
		if (!LocalPS || !Hero)
		{
			return;
		}
		if (!LocalPS->HasGrowthSnapshot() || !NearF(LocalPS->GetGrowthAttribute(TEXT("Attack"), 0.f), 129.f, 0.01f) || LocalPS->GetQSkillLevel() != 2 || LocalPS->GetGlorySnapshot() != 10)
		{
			return;
		}
		Check(LocalPS->GetGrowthNetSnapshot().ProfileId == OwnProfile, FString::Printf(TEXT("客户端 PS 复制快照 ProfileId=%s"), *LocalPS->GetGrowthNetSnapshot().ProfileId));
		const FString PSDiff = DescribeAttrDiff(BuildPSActuals(LocalPS), ClientExpectedAttrs(), 0.01f);
		Check(PSDiff.IsEmpty(), PSDiff.IsEmpty() ? TEXT("客户端 PS 复制 19 项属性符合预期") : FString::Printf(TEXT("客户端 PS 复制属性不符：%s"), *PSDiff));
		Check(LocalPS->GetBasicAttackLevel() == 1 && LocalPS->GetQSkillLevel() == 2, FString::Printf(TEXT("客户端 PS 技能等级：普攻 %d / 技能一 %d"), LocalPS->GetBasicAttackLevel(), LocalPS->GetQSkillLevel()));
		Check(LocalPS->GetGlorySnapshot() == 10, FString::Printf(TEXT("客户端 PS 荣耀快照 = 10（实际 %d）"), LocalPS->GetGlorySnapshot()));
		Check(NearF(Hero->GetQSkillCooldownSeconds(), 5.76f, 0.002f), FString::Printf(TEXT("客户端 Q 冷却 5.76（实际 %.4f）"), Hero->GetQSkillCooldownSeconds()));
		if (PC)
		{
			PC->ServerSetReady(true);
		}
		Enter(EStage::ClientWaitDungeon, 60.f);
		break;
	}

	case EStage::ClientWaitDungeon:
	{
		if (!World->GetMapName().Contains(TEXT("L_CombatDungeon")) || !Session->IsDungeonWorld() || !GS || !GS->IsInDungeon()
			|| GS->GetDungeonWave() != 1 || !Hero || Session->GetMemberCount() != 2 || Now - StageStart < 1.0
			|| !LocalPS || !LocalPS->HasGrowthSnapshot() || !NearF(LocalPS->GetGrowthAttribute(TEXT("Attack"), 0.f), 129.f, 0.01f))
		{
			return;
		}
		Check(Hero && !Hero->IsDead() && !Hero->IsDowned(), TEXT("客户端进本：英雄存活"));
		Check(Session->GetMemberCount() == 2 && GS->GetDungeonId() == TEXT("Dungeon_S4"), FString::Printf(TEXT("客户端进本：副本 %s 成员 2"), *GS->GetDungeonId()));
		Check(LocalPS && LocalPS->GetQSkillLevel() == 2 && LocalPS->GetGlorySnapshot() == 10, TEXT("客户端进本：复制的养成快照保持（Q Lv2 / 荣耀 10）"));
		UE_LOG(LogTemp, Display, TEXT("[S5RoomTest] CLIENT_DUNGEON_ENTERED"));
		Enter(EStage::ClientDungeonReadOnly, 12.f);
		SubStart = 0.0;
		break;
	}

	case EStage::ClientDungeonReadOnly:
	{
		if (!Prof || !LocalPS)
		{
			return;
		}
		if (SubStart <= 0.0)
		{
			ClientBeforeData = Prof->GetData();
			ClientBeforeRevision = Prof->GetRevision();
			FString Msg;
			const bool bDeny1 = !Session->RequestGrowthOp(TEXT("UpgradeWeapon"), 0, FString(), Msg) && Msg.Contains(TEXT("只读"));
			Check(bDeny1, FString::Printf(TEXT("副本内客户端养成请求被拒（Session 只读）：%s"), *Msg));
			const bool bDeny2 = !Session->RequestGrowthOp(TEXT("EquipItem"), 0, FString(), Msg) && Msg.Contains(TEXT("只读"));
			Check(bDeny2, FString::Printf(TEXT("副本内客户端装备请求被拒（Session 只读）：%s"), *Msg));
			// 绕过 Session 本地拦截，直接向房主服务器发 RPC，验证服务端“副本只读”拒绝并回传可读消息
			if (ATrainPlayerController* LocalPC = GetLocalPC())
			{
				LocalPC->ServerRequestGrowthOp(TEXT("UnequipRune"), 0, FString(), 9001);
			}
			SubStart = Now;
			return;
		}
		if (!Session->GetLastGrowthOpMessage().Contains(TEXT("只读")))
		{
			if (Now - SubStart > 4.0)
			{
				Check(false, FString::Printf(TEXT("房主端未回传只读拒绝消息（最近消息：%s）"), *Session->GetLastGrowthOpMessage()));
				Finish();
			}
			return;
		}
		if (Now - SubStart < 0.8)
		{
			return;
		}
		Check(NearF(LocalPS->GetGrowthAttribute(TEXT("Attack"), 0.f), 129.f, 0.01f) && LocalPS->GetQSkillLevel() == 2, FString::Printf(TEXT("副本内房主拒绝后客户端 PS 快照不变（Attack %.2f / Q %d）"), LocalPS->GetGrowthAttribute(TEXT("Attack"), 0.f), LocalPS->GetQSkillLevel()));
		Check(Prof->GetRevision() == ClientBeforeRevision, TEXT("副本内房主拒绝后客户端档案版本不变"));
		const FTrainProfileData& D = Prof->GetData();
		Check(D.Equipment[0].Gem == ClientBeforeData.Equipment[0].Gem && D.Flow.Level == ClientBeforeData.Flow.Level
			&& D.Runes[2].IsEmpty() == ClientBeforeData.Runes[2].IsEmpty() && D.Currencies.Gold == ClientBeforeData.Currencies.Gold
			&& D.Bag.Num() == ClientBeforeData.Bag.Num(), TEXT("副本内房主拒绝后客户端档案数据不变"));
		UE_LOG(LogTemp, Display, TEXT("[S5RoomTest] CLIENT_DUNGEON_READONLY_OK"));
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
// Rejected
// =====================================================================
void UTrainS5RoomTestSubsystem::TickRejected()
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
		Check(GetOwnProfile() == TEXT("Test_S5RO"), FString::Printf(TEXT("Rejected 客户端档案为 Test_S5RO（实际：%s）"), *GetOwnProfile()));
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
			UE_LOG(LogTemp, Display, TEXT("[S5RoomTest] REJECT_CLIENT_REQUEST_JOIN Test_S5RO"));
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
			UE_LOG(LogTemp, Display, TEXT("[S5RoomTest] REJECT_CLIENT_SEEN status=%s banner=%s"), *Status, *Banner);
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
		UE_LOG(LogTemp, Display, TEXT("[S5RoomTest] REJECT_CLIENT_OK"));
		Finish();
		break;
	}

	default:
		break;
	}
}
