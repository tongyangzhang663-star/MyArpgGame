#include "TrainS5Test.h"

#include "TrainGameInstance.h"
#include "TrainGameMode.h"
#include "TrainPlayerController.h"
#include "TrainPlayerState.h"
#include "TrainBaseHero.h"
#include "TrainDummy.h"
#include "TrainSession.h"
#include "TrainProfile.h"
#include "TrainGrowth.h"
#include "TrainGameData.h"
#include "TrainTableRows.h"
#include "TrainCharacterUI.h"
#include "TrainCombatLibrary.h"
#include "TrainGameplayTags.h"
#include "TrainAbilitySystemComponent.h"
#include "TrainAttributeSet.h"

#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "InputKeyEventArgs.h"
#include "Input/Events.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/PlatformMisc.h"
#include "HAL/FileManager.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/FileHelper.h"

#include <initializer_list>

namespace
{
	bool NearF(float Actual, float Expected, float Tolerance = 0.02f)
	{
		return FMath::IsNearlyEqual(Actual, Expected, Tolerance);
	}

	TMap<FString, float> Attrs(std::initializer_list<TPair<const TCHAR*, float>> Items)
	{
		TMap<FString, float> Map;
		for (const TPair<const TCHAR*, float>& Item : Items)
		{
			Map.Add(FString(Item.Key), Item.Value);
		}
		return Map;
	}
}

void UTrainS5TestSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	if (!FParse::Param(FCommandLine::Get(), TEXT("TrainS5Unit")))
	{
		bActive = false;
		return;
	}
	bActive = true;
	bFinished = false;
	PassCount = 0;
	FailCount = 0;
	PanelStep = 0;
	ActiveStart = FPlatformTime::Seconds();
	PersonalWorldStart = 0.0;
	Stage = EStage::Boot;
	StageStart = ActiveStart;
	StageTimeout = 60.0;
	UE_LOG(LogTemp, Display, TEXT("[S5Unit] 启动：单进程 S5 自动化测试（-TrainS5Unit）"));
}

void UTrainS5TestSubsystem::Deinitialize()
{
	bActive = false;
	Super::Deinitialize();
}

TStatId UTrainS5TestSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UTrainS5TestSubsystem, STATGROUP_Tickables);
}

void UTrainS5TestSubsystem::Enter(EStage NewStage, float TimeoutSeconds)
{
	Stage = NewStage;
	StageStart = FPlatformTime::Seconds();
	StageTimeout = TimeoutSeconds;
}

void UTrainS5TestSubsystem::Check(bool bCondition, const FString& What)
{
	if (bCondition)
	{
		++PassCount;
		UE_LOG(LogTemp, Display, TEXT("[S5Unit] OK: %s"), *What);
	}
	else
	{
		++FailCount;
		UE_LOG(LogTemp, Error, TEXT("[S5Unit] FAIL: %s"), *What);
	}
}

void UTrainS5TestSubsystem::Finish()
{
	if (bFinished)
	{
		return;
	}
	bFinished = true;
	const bool bOk = (FailCount == 0) && (PassCount > 0);
	UE_LOG(LogTemp, Display, TEXT("===== [S5Unit] RESULT: %s (pass=%d fail=%d) ====="), bOk ? TEXT("PASS") : TEXT("FAIL"), PassCount, FailCount);
	FPlatformMisc::RequestExitWithStatus(false, bOk ? 0 : 1);
}

void UTrainS5TestSubsystem::SendKey(const FKey Key, bool bPressed)
{
	UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
	ATrainPlayerController* PC = GetPC(World);
	if (!PC)
	{
		return;
	}
	PC->InputKey(FInputKeyEventArgs::CreateSimulated(Key, bPressed ? IE_Pressed : IE_Released, bPressed ? 1.f : 0.f));
}

void UTrainS5TestSubsystem::SendSlateKey(const FKey Key, bool bPressed)
{
	if (!FSlateApplication::IsInitialized())
	{
		return;
	}
	FKeyEvent Event(Key, FModifierKeysState(), 0, false, 0, 0);
	if (bPressed)
	{
		FSlateApplication::Get().ProcessKeyDownEvent(Event);
	}
	else
	{
		FSlateApplication::Get().ProcessKeyUpEvent(Event);
	}
}

ATrainPlayerController* UTrainS5TestSubsystem::GetPC(UWorld* World) const
{
	return World ? Cast<ATrainPlayerController>(World->GetFirstPlayerController()) : nullptr;
}

ATrainBaseHero* UTrainS5TestSubsystem::GetHero(UWorld* World) const
{
	APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	return PC ? Cast<ATrainBaseHero>(PC->GetPawn()) : nullptr;
}

ATrainPlayerState* UTrainS5TestSubsystem::GetPS(UWorld* World) const
{
	APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	return PC ? Cast<ATrainPlayerState>(PC->PlayerState) : nullptr;
}

UTrainSessionSubsystem* UTrainS5TestSubsystem::GetSession() const
{
	return GetGameInstance() ? GetGameInstance()->GetSubsystem<UTrainSessionSubsystem>() : nullptr;
}

UTrainProfileSubsystem* UTrainS5TestSubsystem::GetProfile() const
{
	return GetGameInstance() ? GetGameInstance()->GetSubsystem<UTrainProfileSubsystem>() : nullptr;
}

UTrainGameData* UTrainS5TestSubsystem::GetData(UWorld* World) const
{
	return UTrainGameData::Get(World);
}

int32 UTrainS5TestSubsystem::FindBagIndex(const TArray<FTrainProfileItem>& Bag, const TCHAR* Kind, const TCHAR* DefinitionId) const
{
	for (int32 Index = 0; Index < Bag.Num(); ++Index)
	{
		if (Kind && Kind[0] != 0 && !Bag[Index].Kind.Equals(Kind, ESearchCase::IgnoreCase))
		{
			continue;
		}
		if (DefinitionId && DefinitionId[0] != 0 && !Bag[Index].DefinitionId.Equals(DefinitionId, ESearchCase::IgnoreCase))
		{
			continue;
		}
		return Index;
	}
	return INDEX_NONE;
}

int32 UTrainS5TestSubsystem::FindBagIndexById(const TArray<FTrainProfileItem>& Bag, const FString& InstanceId) const
{
	for (int32 Index = 0; Index < Bag.Num(); ++Index)
	{
		if (Bag[Index].InstanceId == InstanceId)
		{
			return Index;
		}
	}
	return INDEX_NONE;
}

bool UTrainS5TestSubsystem::DoOp(const FString& Op, int32 SlotIndex, const FString& Arg, FString& OutMessage)
{
	OutMessage.Reset();
	UTrainSessionSubsystem* Session = GetSession();
	if (!Session)
	{
		return false;
	}
	return Session->RequestGrowthOp(Op, SlotIndex, Arg, OutMessage);
}

bool UTrainS5TestSubsystem::RefreshAfterMutation(FString& OutMessage)
{
	UTrainSessionSubsystem* Session = GetSession();
	UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
	ATrainPlayerState* PS = GetPS(World);
	if (!Session || !PS)
	{
		return false;
	}
	Session->SyncGrowthSnapshot();
	return PS->HasGrowthSnapshot();
}

void UTrainS5TestSubsystem::RunCoreAndGrowthChecks(UWorld* World, ATrainPlayerController* PC, ATrainBaseHero* Hero, ATrainPlayerState* PS)
{
	UTrainProfileSubsystem* Prof = GetProfile();
	UTrainSessionSubsystem* Session = GetSession();
	UTrainGameData* Data = GetData(World);
	if (!Prof || !Session || !Data || !PS || !Hero || !PC)
	{
		Check(false, TEXT("核心检查：必要对象不可用"));
		Finish();
		return;
	}

	FTrainProfileData& D = Prof->GetMutableData();
	FString Err;
	FString Msg;

	auto Do = [this, Session](const FString& Op, int32 SlotIndex, const FString& Arg, FString& Out) -> bool
	{
		Out.Reset();
		return Session->RequestGrowthOp(Op, SlotIndex, Arg, Out);
	};

	auto SnapOf = [Prof, Data]() -> FTrainAttributeSnapshot
	{
		return TrainGrowth::BuildSnapshot(Prof->GetData(), Data);
	};

	auto Expect = [this](const TCHAR* Label, const FTrainAttributeSnapshot& Snap, const TMap<FString, float>& Expected)
	{
		FString FirstMismatch;
		int32 MismatchCount = 0;
		for (const FString& Id : TrainGrowth::GetAttributeOrder())
		{
			const float ExpVal = Expected.FindRef(Id);
			const float ActVal = Snap.GetFinal(FName(*Id));
			if (!NearF(ActVal, ExpVal))
			{
				++MismatchCount;
				if (FirstMismatch.IsEmpty())
				{
					FirstMismatch = FString::Printf(TEXT("%s=%.4f（预期 %.4f）"), *Id, ActVal, ExpVal);
				}
			}
		}
		if (MismatchCount == 0)
		{
			Check(true, FString::Printf(TEXT("%s：19 项属性全部符合预期"), Label));
		}
		else
		{
			Check(false, FString::Printf(TEXT("%s：%d 项属性不符，首个：%s"), Label, MismatchCount, *FirstMismatch));
		}
	};

	auto CheckPS = [this, PS](const TCHAR* Label, const FString& Attr, float Expected)
	{
		const float Actual = PS->GetGrowthAttribute(FName(*Attr), -99999.f);
		Check(NearF(Actual, Expected), FString::Printf(TEXT("%s：PS[%s]=%.4f（预期 %.4f）"), Label, *Attr, Actual, Expected));
	};

	auto ExpectOk = [this](const FString& Label, bool bResult, const FString& InMsg, const TCHAR* MustContain)
	{
		Check(bResult && InMsg.Contains(MustContain), FString::Printf(TEXT("%s：成功且提示含「%s」（结果=%s，消息=%s）"), *Label, MustContain, bResult ? TEXT("true") : TEXT("false"), *InMsg));
	};

	auto ExpectFail = [this](const FString& Label, bool bResult, const FString& InMsg, const TCHAR* MustContain)
	{
		Check(!bResult && InMsg.Contains(MustContain), FString::Printf(TEXT("%s：拒绝且提示含「%s」（结果=%s，消息=%s）"), *Label, MustContain, bResult ? TEXT("true") : TEXT("false"), *InMsg));
	};

	// =====================================================================
	// A. 数据表 19 表 / 98 行 与 S5 表关键数据
	// =====================================================================
	Check(Data->IsDataValid(), TEXT("数据表：IsDataValid"));
	Check(Data->GetLoadErrors().Num() == 0, FString::Printf(TEXT("数据表：0 条加载错误（实际 %d）"), Data->GetLoadErrors().Num()));
	Check(Data->GetLoadWarnings().Num() == 0, FString::Printf(TEXT("数据表：0 条加载警告（实际 %d）"), Data->GetLoadWarnings().Num()));
	Check(Data->GetTotalRowCount() == 98, FString::Printf(TEXT("数据表：总行数 98（实际 %d）"), Data->GetTotalRowCount()));

	{
		struct FTableExpect
		{
			const TCHAR* Table;
			int32 Rows;
		};
		const FTableExpect TableExpects[] = {
			{TEXT("Attributes"), 19}, {TEXT("BossSkills"), 6}, {TEXT("Bosses"), 2}, {TEXT("Companions"), 3},
			{TEXT("Drops"), 15}, {TEXT("Dungeons"), 1}, {TEXT("Enemies"), 5}, {TEXT("Equipment"), 10},
			{TEXT("Flows"), 4}, {TEXT("GameRules"), 5}, {TEXT("Gems"), 2}, {TEXT("Heroes"), 2},
			{TEXT("Recipes"), 4},
			{TEXT("Roles"), 3}, {TEXT("Runes"), 3}, {TEXT("Sets"), 2}, {TEXT("Skills"), 4},
			{TEXT("Talents"), 6}, {TEXT("Weapons"), 2},
		};
		bool bAllCountsOk = true;
		FString FirstBad;
		for (const FTableExpect& E : TableExpects)
		{
			const int32 ActualRows = Data->GetRowNamesOf(FString(E.Table)).Num();
			if (ActualRows != E.Rows)
			{
				bAllCountsOk = false;
				if (FirstBad.IsEmpty())
				{
					FirstBad = FString::Printf(TEXT("%s=%d（预期 %d）"), E.Table, ActualRows, E.Rows);
				}
			}
		}
		if (bAllCountsOk)
		{
			Check(true, TEXT("数据表：19 张表行数全部符合（Attributes 19 ... Recipes 4 ... Weapons 2）"));
		}
		else
		{
			Check(false, FString::Printf(TEXT("数据表：表行数不符，首个：%s"), *FirstBad));
		}
	}

	const FTrainAttributeRow* AttrMaxHealth = Data->FindAttribute(TEXT("MaxHealth"));
	const FTrainAttributeRow* AttrAttack = Data->FindAttribute(TEXT("Attack"));
	Check(AttrMaxHealth && NearF(AttrMaxHealth->DefaultValue, 1000.f) && AttrAttack && NearF(AttrAttack->DefaultValue, 100.f), TEXT("Attributes：MaxHealth 默认 1000 / Attack 默认 100"));

	const FTrainSkillRow* QRow = Data->FindSkill(TEXT("QSkill"));
	const FTrainSkillRow* BasicRow = Data->FindSkill(TEXT("BasicAttack"));
	const FTrainSkillRow* DodgeRow = Data->FindSkill(TEXT("Dodge"));
	Check(QRow && NearF(QRow->CooldownSeconds, 6.f) && NearF(QRow->Damage, 250.f) && QRow->MaxLevel == 2 && QRow->UpgradeGoldCost == 100 && QRow->UpgradeEssenceCost == 10 && NearF(QRow->LevelDamageBonus, 0.10f), TEXT("Skills：QSkill 冷却6/伤害250/上限2/金币100/精华10/成长0.10"));
	Check(BasicRow && NearF(BasicRow->Damage, 100.f) && BasicRow->MaxLevel == 2 && BasicRow->UpgradeGoldCost == 60 && NearF(BasicRow->LevelDamageBonus, 0.10f), TEXT("Skills：BasicAttack 伤害100/上限2/金币60/成长0.10"));
	Check(DodgeRow && NearF(DodgeRow->StaminaCost, 25.f) && DodgeRow->MaxLevel == 1, TEXT("Skills：Dodge 体力25/上限1"));

	const FTrainWeaponRow* WeaponRow = Data->FindWeapon(TEXT("Weapon_Hero01"));
	Check(WeaponRow && WeaponRow->MaxLevel == 2 && NearF(WeaponRow->AttackBonusPerLevel, 10.f) && WeaponRow->UpgradeGoldCost == 100 && WeaponRow->UpgradeEssenceCost == 10, TEXT("Weapons：Weapon_Hero01 上限2/每级攻击10/金币100/精华10"));

	const FTrainEquipmentRow* EmberHead = Data->FindEquipment(TEXT("Ember_Head"));
	const FTrainEquipmentRow* FrostBoots = Data->FindEquipment(TEXT("Frost_Boots"));
	Check(EmberHead && EmberHead->SetId == TEXT("Set_Flame") && EmberHead->GloryLevel == 10 && EmberHead->GemSockets == TEXT("1"), TEXT("Equipment：Ember_Head 套装 Set_Flame/荣耀10/有宝石孔"));
	Check(FrostBoots && FrostBoots->GemSockets != TEXT("1"), TEXT("Equipment：Frost_Boots 无宝石孔"));

	const FTrainSetRow* FlameSet = Data->FindSet(TEXT("Set_Flame"));
	Check(FlameSet && FlameSet->PieceCount == 5 && FlameSet->Threshold2 == 2 && FlameSet->Threshold4 == 4, TEXT("Sets：Set_Flame 5 件，阈值 2/4"));

	const FTrainGemRow* FlameGemRow = Data->FindGem(TEXT("Gem_Flame"));
	Check(FlameGemRow && FlameGemRow->AffixType == TEXT("FireBonus") && NearF(FlameGemRow->AffixValue, 0.05f), TEXT("Gems：Gem_Flame FireBonus 0.05"));

	const FTrainRuneRow* AttackRune = Data->FindRune(TEXT("Rune_Attack"));
	Check(AttackRune && AttackRune->Stat == TEXT("Attack") && NearF(AttackRune->Value, 10.f), TEXT("Runes：Rune_Attack Attack 10"));

	const FTrainFlowRow* Flow1 = Data->FindFlowLevel(TEXT("Flow_Hero01"), 1);
	const FTrainFlowRow* Flow2 = Data->FindFlowLevel(TEXT("Flow_Hero01"), 2);
	Check(Flow1 && Flow1->GoldCost == 100 && Flow1->EssenceCost == 10 && Flow1->MaterialId == TEXT("TrainingShard") && Flow1->MaterialCount == 2, TEXT("Flows：Flow_Hero01 Lv1 100金/10精/训练碎片2"));
	Check(Flow2 && Flow2->GoldCost == 150 && Flow2->EssenceCost == 20 && Flow2->MaterialId == TEXT("TrainingShard") && Flow2->MaterialCount == 3, TEXT("Flows：Flow_Hero01 Lv2 150金/20精/训练碎片3"));

	const FTrainTalentRow* FixedTalent = Data->FindTalent(TEXT("Talent_Hero01_Fixed"));
	const FTrainTalentRow* ChoiceA = Data->FindTalent(TEXT("Talent_Hero01_ChoiceA"));
	const FTrainTalentRow* ChoiceB = Data->FindTalent(TEXT("Talent_Hero01_ChoiceB"));
	Check(FixedTalent && FixedTalent->ChoiceGroup.IsEmpty() && FixedTalent->Stat == TEXT("Valor") && NearF(FixedTalent->Value, 0.03f), TEXT("Talents：固定天赋 Valor 0.03"));
	Check(ChoiceA && ChoiceA->ChoiceGroup == TEXT("Choice1") && ChoiceA->Stat == TEXT("CritRate") && NearF(ChoiceA->Value, 0.05f), TEXT("Talents：ChoiceA CritRate 0.05"));
	Check(ChoiceB && ChoiceB->ChoiceGroup == TEXT("Choice1") && ChoiceB->Stat == TEXT("BreakPower") && NearF(ChoiceB->Value, 0.05f), TEXT("Talents：ChoiceB BreakPower 0.05"));

	const FTrainRoleRow* AssaultRole = Data->FindRole(TEXT("Assault"));
	Check(AssaultRole && AssaultRole->EffectStat == TEXT("BreakPower") && NearF(AssaultRole->EffectValue, 0.15f), TEXT("Roles：Assault BreakPower 0.15"));

	const FTrainGameRuleRow* DefenseK = Data->FindGameRule(TEXT("DefenseCurveK"));
	const FTrainGameRuleRow* MaxCrit = Data->FindGameRule(TEXT("MaxCritRate"));
	const FTrainGameRuleRow* MaxCdr = Data->FindGameRule(TEXT("MaxCooldownReduction"));
	const FTrainGameRuleRow* MailCap = Data->FindGameRule(TEXT("MailboxCapacity"));
	const FTrainGameRuleRow* MailDays = Data->FindGameRule(TEXT("MailExpireDays"));
	Check(DefenseK && NearF(DefenseK->Value, 500.f) && MaxCrit && NearF(MaxCrit->Value, 1.0f) && MaxCdr && NearF(MaxCdr->Value, 0.5f), TEXT("GameRules：DefenseCurveK 500 / MaxCritRate 1.0 / MaxCooldownReduction 0.5"));
	Check(MailCap && NearF(MailCap->Value, 50.f) && MailDays && NearF(MailDays->Value, 0.f), TEXT("GameRules：MailboxCapacity 50 / MailExpireDays 0"));

	// 属性顺序 19 项
	{
		const TArray<FString>& Order = TrainGrowth::GetAttributeOrder();
		const TCHAR* ExpectedOrder[19] = {
			TEXT("MaxHealth"), TEXT("Attack"), TEXT("Defense"), TEXT("CritRate"), TEXT("CritDamage"),
			TEXT("PhysicalBonus"), TEXT("FireBonus"), TEXT("IceBonus"), TEXT("LightningBonus"), TEXT("FollowUpRate"),
			TEXT("Valor"), TEXT("BasicAttackBonus"), TEXT("SkillDamageBonus"), TEXT("UltimateDamageBonus"), TEXT("AllDamageBonus"),
			TEXT("BreakEfficiency"), TEXT("BreakPower"), TEXT("CooldownReduction"), TEXT("HealingPower")};
		bool bOrderOk = (Order.Num() == 19);
		if (bOrderOk)
		{
			for (int32 i = 0; i < 19; ++i)
			{
				if (Order[i] != FString(ExpectedOrder[i]) || TrainGrowth::GetAttributeIndex(FName(ExpectedOrder[i])) != i || TrainGrowth::GetAttributeIdByIndex(i) != FString(ExpectedOrder[i]))
				{
					bOrderOk = false;
					break;
				}
			}
		}
		Check(bOrderOk, FString::Printf(TEXT("属性顺序：19 项顺序与索引往返一致（实际 %d 项）"), Order.Num()));
	}

	// =====================================================================
	// B. 新档默认态、初始快照与 PS/英雄数值
	// =====================================================================
	Check(D.SchemaVersion == 3, FString::Printf(TEXT("新档：SchemaVersion=3（实际 %d）"), D.SchemaVersion));
	Check(D.Hero.SelectedHeroId == TEXT("Hero01") && D.Hero.RoleId == TEXT("Assault"), TEXT("新档：Hero01 / Assault"));
	Check(D.Equipment.Num() == 5, FString::Printf(TEXT("新档：5 个装备槽（实际 %d）"), D.Equipment.Num()));
	{
		bool bAllEmpty = (D.Equipment.Num() == 5);
		for (const FTrainProfileItem& Item : D.Equipment)
		{
			if (!Item.IsEmpty())
			{
				bAllEmpty = false;
			}
		}
		Check(bAllEmpty, TEXT("新档：5 个装备槽全为空"));
	}
	Check(D.Weapon.WeaponId == TEXT("Weapon_Hero01") && D.Weapon.Level == 1, TEXT("新档：武器 Weapon_Hero01 Lv1"));
	{
		bool bSkillsOk = (D.Skills.Num() == 3);
		const TCHAR* SkillIds[3] = {TEXT("BasicAttack"), TEXT("QSkill"), TEXT("Dodge")};
		if (bSkillsOk)
		{
			for (int32 i = 0; i < 3; ++i)
			{
				if (D.Skills[i].SkillId != FString(SkillIds[i]) || D.Skills[i].Level != 1)
				{
					bSkillsOk = false;
				}
			}
		}
		Check(bSkillsOk, TEXT("新档：3 项技能 Lv1（BasicAttack/QSkill/Dodge）"));
	}
	Check(D.Flow.FlowId == TEXT("Flow_Hero01") && D.Flow.Level == 0 && D.Flow.TalentChoice == TEXT("A"), TEXT("新档：流脉 Flow_Hero01 Lv0、天赋选择 A"));
	Check(D.Runes.Num() == 3 && D.Runes[0] == TEXT("Rune_Attack") && D.Runes[1] == TEXT("Rune_Guard") && D.Runes[2] == TEXT("Rune_Insight"), TEXT("新档：3 枚初始铭文（Attack/Guard/Insight）"));
	Check(D.Bag.Num() == 0 && D.DungeonKeys == 5 && D.Glory.Current == 0 && D.Glory.Highest == 0 && D.Currencies.Gold == 0 && D.Currencies.Essence == 0 && D.Materials.Num() == 0 && D.Mailbox.Num() == 0, TEXT("新档：背包空、钥匙 5、荣耀 0/0、金币 0、精华 0、材料空、邮箱空"));
	Check(D.ProcessedRewardIds.Contains(TEXT("InitRunes:S5")) && !D.ProcessedRewardIds.Contains(TEXT("S5Kit:1")), TEXT("新档：已标记 InitRunes:S5、未标记 S5Kit:1"));

	{
		const FTrainAttributeSnapshot InitSnap = SnapOf();
		Expect(TEXT("初始快照"), InitSnap, Attrs({
			{TEXT("Attack"), 110.f}, {TEXT("MaxHealth"), 1000.f}, {TEXT("Defense"), 15.f}, {TEXT("CritRate"), 0.03f}}));
		Check(NearF(InitSnap.GetRole(FName("BreakPower")), 0.15f), FString::Printf(TEXT("初始快照：Role[BreakPower]=0.15（实际 %.4f）"), InitSnap.GetRole(FName("BreakPower"))));
		Check(InitSnap.GloryCurrent == 0 && InitSnap.GloryHighest == 0, TEXT("初始快照：荣耀 0/0"));
	}
	CheckPS(TEXT("初始"), "Attack", 110.f);
	CheckPS(TEXT("初始"), "MaxHealth", 1000.f);
	CheckPS(TEXT("初始"), "Defense", 15.f);
	CheckPS(TEXT("初始"), "CritRate", 0.03f);
	Check(PS->GetBasicAttackLevel() == 1 && PS->GetQSkillLevel() == 1, TEXT("初始：PS 技能等级 Basic=1 / Q=1"));
	UTrainVitalAttributeSet* Vital = PS->GetVitalAttributeSet();
	UTrainHeroAttributeSet* HeroAttrs = PS->GetHeroAttributeSet();
	Check(Vital && NearF(Vital->GetMaxHealth(), 1000.f) && NearF(Vital->GetHealth(), 1000.f), TEXT("初始属性集：MaxHealth=1000 / Health=1000"));
	Check(HeroAttrs && NearF(HeroAttrs->GetAttack(), 110.f) && NearF(HeroAttrs->GetDefense(), 15.f) && NearF(HeroAttrs->GetCritRate(), 0.03f), TEXT("初始属性集：Attack=110 / Defense=15 / CritRate=0.03"));
	Check(NearF(Hero->GetBasicAttackDamage(), 100.f) && NearF(Hero->GetQSkillDamage(), 250.f) && NearF(Hero->GetDodgeAttackDamage(), 130.f), TEXT("英雄技能数据：Basic 100 / Q 250 / DodgeAttack 130"));
	Check(NearF(Hero->GetDodgeStaminaCost(), 25.f), TEXT("英雄闪避体力消耗 25"));
	Check(NearF(Hero->GetQSkillCooldownSeconds(), 6.f, 0.002f), FString::Printf(TEXT("初始 Q 冷却 6.0（实际 %.4f）"), Hero->GetQSkillCooldownSeconds()));

	// =====================================================================
	// C. 初始资源不足错误提示 + 保存失败注入（等价回滚）
	// =====================================================================
	{
		bool bOk = Do(TEXT("UpgradeWeapon"), 0, TEXT(""), Msg);
		ExpectFail(TEXT("初始 UpgradeWeapon"), bOk, Msg, TEXT("金币不足（需要 100，当前 0）"));
		bOk = Do(TEXT("UpgradeSkill"), 0, TEXT("QSkill"), Msg);
		ExpectFail(TEXT("初始 UpgradeSkill(QSkill)"), bOk, Msg, TEXT("金币不足（需要 100，当前 0）"));
		bOk = Do(TEXT("UpgradeFlow"), 0, TEXT(""), Msg);
		ExpectFail(TEXT("初始 UpgradeFlow"), bOk, Msg, TEXT("金币不足（需要 100，当前 0）"));
		bOk = Do(TEXT("SelectTalent"), 0, TEXT("B"), Msg);
		ExpectFail(TEXT("初始 SelectTalent(B)"), bOk, Msg, TEXT("未解锁（流脉 Lv2）"));
		bOk = Do(TEXT("UpgradeSkill"), 0, TEXT("Dodge"), Msg);
		ExpectFail(TEXT("UpgradeSkill(Dodge)"), bOk, Msg, TEXT("已达最高等级"));
		bOk = Do(TEXT("UpgradeSkill"), 0, TEXT("NoSuchSkill"), Msg);
		ExpectFail(TEXT("UpgradeSkill(NoSuchSkill)"), bOk, Msg, TEXT("技能数据无效"));
		bOk = Do(TEXT("NoSuchOp"), 0, TEXT(""), Msg);
		ExpectFail(TEXT("未知养成操作"), bOk, Msg, TEXT("未知养成操作"));
		Check(!TrainGrowth::IsKnownGrowthOp(TEXT("GrantS5Kit")), TEXT("GrantS5Kit 不在可执行 op 白名单"));
	}

	{
		const FString TmpDir = UTrainProfileSubsystem::GetProfileFilePath(TEXT("Test_S5Unit"), TEXT("tmp"));
		const int64 RevBefore = Prof->GetRevision();
		const FTrainProfileData Backup = D;
		IFileManager::Get().MakeDirectory(*TmpDir, true);
		const bool bOk = Do(TEXT("UnequipRune"), 2, TEXT(""), Msg);
		Check(!bOk && Msg.Contains(TEXT("存档失败")) && Msg.Contains(TEXT("无法写入临时文件")), FString::Printf(TEXT("保存失败注入：UnequipRune 失败且提示存档失败（消息：%s）"), *Msg));
		Check(D.Runes.IsValidIndex(2) && D.Runes[2] == TEXT("Rune_Insight"), TEXT("保存失败回滚：铭文槽 3 仍为 Rune_Insight"));
		Check(Prof->GetRevision() == RevBefore, TEXT("保存失败回滚：Revision 不变"));
		Check(D.Currencies.Gold == Backup.Currencies.Gold && D.Bag.Num() == Backup.Bag.Num() && D.Equipment.Num() == Backup.Equipment.Num() && D.DungeonKeys == Backup.DungeonKeys, TEXT("保存失败回滚：档案数据与备份一致"));
		Check(Prof->GetData().Runes.IsValidIndex(2) && Prof->GetData().Runes[2] == TEXT("Rune_Insight"), TEXT("保存失败回滚：GetData 视角一致"));
		CheckPS(TEXT("保存失败后"), "CritRate", 0.03f);
		IFileManager::Get().DeleteDirectory(*TmpDir, false, true);
		Check(!IFileManager::Get().DirectoryExists(*TmpDir), TEXT("保存失败注入目录已清理"));
	}

	// =====================================================================
	// D. 测试包（直接调用 GrantS5Kit；不进 op 白名单）
	// =====================================================================
	{
		Msg.Reset();
		const bool bKit = TrainGrowth::GrantS5Kit(Prof, Msg);
		Check(bKit, TEXT("GrantS5Kit：首次调用成功"));
		Check(Msg.Contains(TEXT("已发放 S5 测试包")), FString::Printf(TEXT("GrantS5Kit：提示已发放（%s）"), *Msg));
		Check(D.Bag.Num() == 14, FString::Printf(TEXT("GrantS5Kit：背包 14 件（实际 %d）"), D.Bag.Num()));
		Check(D.Currencies.Gold == 500 && D.Currencies.Essence == 100, FString::Printf(TEXT("GrantS5Kit：金币 500 / 精华 100（实际 %d/%d）"), D.Currencies.Gold, D.Currencies.Essence));
		Check(D.Materials.FindRef(TEXT("TrainingShard")) == 10 && D.Materials.FindRef(TEXT("EssenceShard")) == 3, FString::Printf(TEXT("GrantS5Kit：训练碎片 10 / 精华碎片 3（实际 %d/%d）"), D.Materials.FindRef(TEXT("TrainingShard")), D.Materials.FindRef(TEXT("EssenceShard"))));
		Check(D.DungeonKeys == 10, FString::Printf(TEXT("GrantS5Kit：副本钥匙 10（实际 %d）"), D.DungeonKeys));
		Check(D.ProcessedRewardIds.Contains(TEXT("S5Kit:1")), TEXT("GrantS5Kit：Processed 含 S5Kit:1"));

		int32 KitEquip = 0;
		int32 KitFlame = 0;
		int32 KitFrost = 0;
		bool bKitItemsOk = true;
		for (const FTrainProfileItem& Item : D.Bag)
		{
			if (Item.IsKind(TEXT("Equipment")))
			{
				++KitEquip;
				const float ExpAffix = TrainGrowth::ComputeAffixValue(Data, Item.DefinitionId, 2);
				if (Item.GloryLevel != 10 || Item.AffixLevel != 2 || !NearF(Item.AffixValue, ExpAffix, 0.0001f) || !Item.Gem.IsEmpty())
				{
					bKitItemsOk = false;
				}
			}
			else if (Item.IsKind(TEXT("Gem")))
			{
				if (Item.DefinitionId == TEXT("Gem_Flame"))
				{
					++KitFlame;
				}
				else if (Item.DefinitionId == TEXT("Gem_Frost"))
				{
					++KitFrost;
				}
				else
				{
					bKitItemsOk = false;
				}
			}
			else
			{
				bKitItemsOk = false;
			}
		}
		Check(bKitItemsOk && KitEquip == 10 && KitFlame == 2 && KitFrost == 2, FString::Printf(TEXT("GrantS5Kit：10 件套装装备（荣耀10/词条2/数值=插值）+ 2 炎晶 + 2 霜晶（实际装备 %d/炎晶 %d/霜晶 %d）"), KitEquip, KitFlame, KitFrost));

		const FTrainProfileData AfterKit = D;
		Msg.Reset();
		const bool bKit2 = TrainGrowth::GrantS5Kit(Prof, Msg);
		Check(bKit2 && Msg.IsEmpty() && D.Bag.Num() == AfterKit.Bag.Num() && D.Currencies.Gold == AfterKit.Currencies.Gold && D.DungeonKeys == AfterKit.DungeonKeys, TEXT("GrantS5Kit：二次调用幂等（返回 true、空消息、不重复发放）"));
		Session->SyncGrowthSnapshot();
		CheckPS(TEXT("测试包后"), "Attack", 110.f);
	}

	// =====================================================================
	// E. 主档开宝箱（正常路径：货币/材料/2 装备 + 1 宝石/防重复）
	// =====================================================================
	{
		const int32 GoldBefore = D.Currencies.Gold;
		const int32 EssBefore = D.Currencies.Essence;
		const int32 TsBefore = D.Materials.FindRef(TEXT("TrainingShard"));
		const int32 EsBefore = D.Materials.FindRef(TEXT("EssenceShard"));
		const int32 BagBefore = D.Bag.Num();
		Msg.Reset();
		const bool bChest = TrainApplyChestRewardToLocalProfile(World, TEXT("Dungeon_S4"), Msg);
		Check(bChest, FString::Printf(TEXT("主档宝箱：开启成功（消息：%s）"), *Msg));
		Check(D.DungeonKeys == 9, FString::Printf(TEXT("主档宝箱：钥匙 10 → 9（实际 %d）"), D.DungeonKeys));
		Check(D.ProcessedRewardIds.Contains(TEXT("Dungeon_S4:Chest:Test_S5Unit:Chest1")), TEXT("主档宝箱：Processed 含 Dungeon_S4:Chest:Test_S5Unit:Chest1"));
		Check(D.Bag.Num() == BagBefore + 3, FString::Printf(TEXT("主档宝箱：背包 +3（实际 %d → %d）"), BagBefore, D.Bag.Num()));
		const int32 GoldGain = D.Currencies.Gold - GoldBefore;
		const int32 EssGain = D.Currencies.Essence - EssBefore;
		const int32 TsGain = D.Materials.FindRef(TEXT("TrainingShard")) - TsBefore;
		const int32 EsGain = D.Materials.FindRef(TEXT("EssenceShard")) - EsBefore;
		Check(GoldGain >= 80 && GoldGain <= 120, FString::Printf(TEXT("主档宝箱：金币 +80..120（实际 +%d）"), GoldGain));
		Check(EssGain >= 10 && EssGain <= 20, FString::Printf(TEXT("主档宝箱：精华 +10..20（实际 +%d）"), EssGain));
		Check(TsGain >= 1 && TsGain <= 2, FString::Printf(TEXT("主档宝箱：训练碎片 +1..2（实际 +%d）"), TsGain));
		Check(EsGain >= 0 && EsGain <= 1, FString::Printf(TEXT("主档宝箱：精华碎片 +0..1（实际 +%d）"), EsGain));
		Check(Msg.Contains(TEXT("获得 金币 ×")) && Msg.Contains(TEXT("获得 精华 ×")), FString::Printf(TEXT("主档宝箱：消息含获得货币行（%s）"), *Msg));

		int32 ChestEquip = 0;
		int32 ChestGem = 0;
		bool bChestItemsOk = true;
		for (int32 i = BagBefore; i < D.Bag.Num(); ++i)
		{
			const FTrainProfileItem& Item = D.Bag[i];
			if (Item.IsKind(TEXT("Equipment")))
			{
				++ChestEquip;
				const float ExpAffix = TrainGrowth::ComputeAffixValue(Data, Item.DefinitionId, Item.AffixLevel);
				if (Item.GloryLevel != 2 && Item.GloryLevel != 4)
				{
					bChestItemsOk = false;
				}
				if (Item.AffixLevel < 1 || Item.AffixLevel > 3)
				{
					bChestItemsOk = false;
				}
				if (!NearF(Item.AffixValue, ExpAffix, 0.0001f) || !Item.Gem.IsEmpty())
				{
					bChestItemsOk = false;
				}
			}
			else if (Item.IsKind(TEXT("Gem")))
			{
				++ChestGem;
				if (Item.DefinitionId != TEXT("Gem_Flame") && Item.DefinitionId != TEXT("Gem_Frost"))
				{
					bChestItemsOk = false;
				}
			}
			else
			{
				bChestItemsOk = false;
			}
		}
		Check(bChestItemsOk && ChestEquip == 2 && ChestGem == 1, FString::Printf(TEXT("主档宝箱：新增 2 装备（荣耀2或4/词条1..3/数值插值）+ 1 宝石（实际 %d/%d）"), ChestEquip, ChestGem));

		const FTrainProfileData BeforeAgain = D;
		Msg.Reset();
		const bool bAgain = TrainApplyChestRewardToLocalProfile(World, TEXT("Dungeon_S4"), Msg);
		ExpectFail(TEXT("主档宝箱重复开启"), bAgain, Msg, TEXT("本次宝箱已开启"));
		Check(D.DungeonKeys == BeforeAgain.DungeonKeys && D.Bag.Num() == BeforeAgain.Bag.Num() && D.Currencies.Gold == BeforeAgain.Currencies.Gold && D.Currencies.Essence == BeforeAgain.Currencies.Essence, TEXT("主档宝箱重复开启：数据不变"));
	}

	// =====================================================================
	// F. 穿戴炽焰 5 件套
	// =====================================================================
	{
		const TCHAR* EmberIds[5] = {TEXT("Ember_Head"), TEXT("Ember_Chest"), TEXT("Ember_Legs"), TEXT("Ember_Boots"), TEXT("Ember_Accessory")};
		const int32 BagBefore = D.Bag.Num();
		for (int32 Slot = 0; Slot < 5; ++Slot)
		{
			const int32 Idx = FindBagIndex(D.Bag, TEXT("Equipment"), EmberIds[Slot]);
			Check(Idx != INDEX_NONE, FString::Printf(TEXT("Ember 装备在包内：%s"), EmberIds[Slot]));
			if (Idx == INDEX_NONE)
			{
				continue;
			}
			const FString InstanceId = D.Bag[Idx].InstanceId;
			const bool bEq = Do(TEXT("EquipItem"), Slot, InstanceId, Msg);
			ExpectOk(FString::Printf(TEXT("EquipItem %s（槽 %d）"), EmberIds[Slot], Slot), bEq, Msg, TEXT("已装备「"));
			if (Slot == 1)
			{
				Check(Msg.Contains(TEXT("2 件效果已解锁")), FString::Printf(TEXT("Ember 第 2 件：提示 2 件效果已解锁（%s）"), *Msg));
			}
			else if (Slot == 3)
			{
				Check(Msg.Contains(TEXT("4 件效果已解锁")), FString::Printf(TEXT("Ember 第 4 件：提示 4 件效果已解锁（%s）"), *Msg));
			}
			else
			{
				Check(!Msg.Contains(TEXT("件效果已解锁")), FString::Printf(TEXT("Ember 第 %d 件：无套装效果解锁提示"), Slot + 1));
			}
		}
		Check(D.Bag.Num() == BagBefore - 5, FString::Printf(TEXT("Ember 5 件：背包 -5（实际 %d → %d）"), BagBefore, D.Bag.Num()));
		Expect(TEXT("Ember5 快照"), SnapOf(), Attrs({
			{TEXT("Attack"), 160.f}, {TEXT("MaxHealth"), 1190.f}, {TEXT("Defense"), 29.f},
			{TEXT("CritRate"), 0.07f}, {TEXT("CritDamage"), 0.25f}, {TEXT("FireBonus"), 0.16f},
			{TEXT("SkillDamageBonus"), 0.05f}, {TEXT("FollowUpRate"), 0.04f}, {TEXT("Valor"), 0.04f}}));
		Check(D.Glory.Current == 10 && D.Glory.Highest == 10, FString::Printf(TEXT("Ember5 荣耀装等 10/10（实际 %d/%d）"), D.Glory.Current, D.Glory.Highest));
		CheckPS(TEXT("Ember5"), "Attack", 160.f);
		CheckPS(TEXT("Ember5"), "MaxHealth", 1190.f);
		CheckPS(TEXT("Ember5"), "Defense", 29.f);
		CheckPS(TEXT("Ember5"), "CritRate", 0.07f);
		CheckPS(TEXT("Ember5"), "CritDamage", 0.25f);
		CheckPS(TEXT("Ember5"), "FireBonus", 0.16f);
		CheckPS(TEXT("Ember5"), "Valor", 0.04f);
		Check(Vital && NearF(Vital->GetMaxHealth(), 1190.f) && NearF(Vital->GetHealth(), 1190.f), FString::Printf(TEXT("Ember5 属性集：MaxHealth=1190 / Health=1190（实际 %.1f/%.1f）"), Vital ? Vital->GetMaxHealth() : -1.f, Vital ? Vital->GetHealth() : -1.f));
		Check(HeroAttrs && NearF(HeroAttrs->GetAttack(), 160.f) && NearF(HeroAttrs->GetDefense(), 29.f), TEXT("Ember5 属性集：Attack=160 / Defense=29"));
	}

	// =====================================================================
	// G. 换穿霜誓 5 件套
	// =====================================================================
	{
		const TCHAR* FrostIds[5] = {TEXT("Frost_Head"), TEXT("Frost_Chest"), TEXT("Frost_Legs"), TEXT("Frost_Boots"), TEXT("Frost_Accessory")};
		const int32 BagBefore = D.Bag.Num();
		for (int32 Slot = 0; Slot < 5; ++Slot)
		{
			const int32 Idx = FindBagIndex(D.Bag, TEXT("Equipment"), FrostIds[Slot]);
			Check(Idx != INDEX_NONE, FString::Printf(TEXT("Frost 装备在包内：%s"), FrostIds[Slot]));
			if (Idx == INDEX_NONE)
			{
				continue;
			}
			const FString InstanceId = D.Bag[Idx].InstanceId;
			const bool bEq = Do(TEXT("EquipItem"), Slot, InstanceId, Msg);
			ExpectOk(FString::Printf(TEXT("EquipItem %s（槽 %d）"), FrostIds[Slot], Slot), bEq, Msg, TEXT("已装备「"));
			if (Slot == 1)
			{
				Check(Msg.Contains(TEXT("2 件效果已解锁")), FString::Printf(TEXT("Frost 第 2 件：提示 2 件效果已解锁（%s）"), *Msg));
			}
			else if (Slot == 3)
			{
				Check(Msg.Contains(TEXT("4 件效果已解锁")), FString::Printf(TEXT("Frost 第 4 件：提示 4 件效果已解锁（%s）"), *Msg));
			}
			else
			{
				Check(!Msg.Contains(TEXT("件效果已解锁")), FString::Printf(TEXT("Frost 第 %d 件：无套装效果解锁提示"), Slot + 1));
			}
		}
		Check(D.Bag.Num() == BagBefore, FString::Printf(TEXT("换装净变化：旧 Ember 回包、背包数不变（%d → %d）"), BagBefore, D.Bag.Num()));
		Check(D.Equipment[0].DefinitionId == TEXT("Frost_Head") && D.Equipment[1].DefinitionId == TEXT("Frost_Chest") && D.Equipment[2].DefinitionId == TEXT("Frost_Legs") && D.Equipment[3].DefinitionId == TEXT("Frost_Boots") && D.Equipment[4].DefinitionId == TEXT("Frost_Accessory"), TEXT("换装后 5 槽全为霜誓装备"));
		Expect(TEXT("Frost5 快照（未升级、3 铭文）"), SnapOf(), Attrs({
			{TEXT("Attack"), 114.f}, {TEXT("MaxHealth"), 1570.f}, {TEXT("Defense"), 78.f},
			{TEXT("CritRate"), 0.03f}, {TEXT("IceBonus"), 0.06f}, {TEXT("BasicAttackBonus"), 0.05f},
			{TEXT("BreakEfficiency"), 0.14f}, {TEXT("CooldownReduction"), 0.04f}}));
		Check(D.Glory.Current == 10 && D.Glory.Highest == 10, TEXT("Frost5 荣耀装等 10/10"));
		CheckPS(TEXT("Frost5"), "Attack", 114.f);
		CheckPS(TEXT("Frost5"), "MaxHealth", 1570.f);
		CheckPS(TEXT("Frost5"), "Defense", 78.f);
		CheckPS(TEXT("Frost5"), "CritRate", 0.03f);
		CheckPS(TEXT("Frost5"), "IceBonus", 0.06f);
		CheckPS(TEXT("Frost5"), "BasicAttackBonus", 0.05f);
		CheckPS(TEXT("Frost5"), "BreakEfficiency", 0.14f);
		CheckPS(TEXT("Frost5"), "CooldownReduction", 0.04f);
		Check(Vital && NearF(Vital->GetMaxHealth(), 1570.f) && NearF(Vital->GetHealth(), 1570.f), FString::Printf(TEXT("Frost5 属性集：MaxHealth=1570 / Health=1570（实际 %.1f/%.1f）"), Vital ? Vital->GetMaxHealth() : -1.f, Vital ? Vital->GetHealth() : -1.f));
		Check(HeroAttrs && NearF(HeroAttrs->GetAttack(), 114.f) && NearF(HeroAttrs->GetDefense(), 78.f), TEXT("Frost5 属性集：Attack=114 / Defense=78"));
	}

	// =====================================================================
	// H. 铭文错误与装/卸（卸下悟纹后 CritRate 0；再回装）
	// =====================================================================
	{
		const int32 BagBefore = D.Bag.Num();
		bool bOk = Do(TEXT("UnequipRune"), 2, TEXT(""), Msg);
		ExpectOk(TEXT("UnequipRune(2) 卸下悟纹"), bOk, Msg, TEXT("已卸下「悟纹」"));
		Check(D.Runes.IsValidIndex(2) && D.Runes[2].IsEmpty(), TEXT("卸下悟纹：铭文槽 3 为空"));
		Check(D.Bag.Num() == BagBefore + 1, FString::Printf(TEXT("卸下悟纹：背包 +1（%d → %d）"), BagBefore, D.Bag.Num()));
		Check(NearF(SnapOf().GetFinal(FName("CritRate")), 0.f), TEXT("卸下悟纹：CritRate 归零"));

		const int32 InsightIdx = FindBagIndex(D.Bag, TEXT("Rune"), TEXT("Rune_Insight"));
		Check(InsightIdx != INDEX_NONE, TEXT("背包存在卸下的 Rune_Insight"));
		const FString InsightId = InsightIdx != INDEX_NONE ? D.Bag[InsightIdx].InstanceId : FString();

		bOk = Do(TEXT("UnequipRune"), 2, TEXT(""), Msg);
		ExpectFail(TEXT("UnequipRune(2) 空槽"), bOk, Msg, TEXT("该铭文槽为空"));
		bOk = Do(TEXT("EquipRune"), 0, InsightId, Msg);
		ExpectFail(TEXT("EquipRune(0) 槽已满"), bOk, Msg, TEXT("铭文槽已满，请先卸下"));
		bOk = Do(TEXT("EquipRune"), 2, TEXT("NoSuchRuneId"), Msg);
		ExpectFail(TEXT("EquipRune(2) 不存在"), bOk, Msg, TEXT("铭文不存在"));
		bOk = Do(TEXT("EquipRune"), 99, InsightId, Msg);
		ExpectFail(TEXT("EquipRune(99) 通道越界"), bOk, Msg, TEXT("铭文槽位无效"));

		// 同名铭文已装备（手工夹具）
		FTrainProfileItem DupRune;
		DupRune.Kind = TEXT("Rune");
		DupRune.DefinitionId = TEXT("Rune_Attack");
		DupRune.InstanceId = TEXT("TestDupRune1");
		D.Bag.Add(DupRune);
		const bool bSavedDup = Prof->Save(Err);
		Check(bSavedDup, FString::Printf(TEXT("同名铭文夹具保存（%s）"), *Err));
		bOk = Do(TEXT("EquipRune"), 2, TEXT("TestDupRune1"), Msg);
		ExpectFail(TEXT("EquipRune 同名已装备"), bOk, Msg, TEXT("同名铭文已装备"));
		const int32 DupIdx = FindBagIndexById(D.Bag, TEXT("TestDupRune1"));
		if (DupIdx != INDEX_NONE)
		{
			D.Bag.RemoveAt(DupIdx);
		}
		const bool bSavedClean = Prof->Save(Err);
		Check(bSavedClean, FString::Printf(TEXT("移除同名铭文夹具保存（%s）"), *Err));

		bOk = Do(TEXT("EquipRune"), 2, InsightId, Msg);
		ExpectOk(TEXT("EquipRune(2) 回装悟纹"), bOk, Msg, TEXT("到槽位 3"));
		Check(D.Runes.IsValidIndex(2) && D.Runes[2] == TEXT("Rune_Insight"), TEXT("回装悟纹：槽 3=Rune_Insight"));
		Check(NearF(SnapOf().GetFinal(FName("CritRate")), 0.03f), TEXT("回装悟纹：CritRate=0.03"));
	}

	// =====================================================================
	// I. 宝石镶嵌/卸下
	// =====================================================================
	{
		const int32 FlameIdx = FindBagIndex(D.Bag, TEXT("Gem"), TEXT("Gem_Flame"));
		const FString FlameGemId = FlameIdx != INDEX_NONE ? D.Bag[FlameIdx].InstanceId : FString();
		const int32 AnyGemIdx = FindBagIndex(D.Bag, TEXT("Gem"), nullptr);
		const FString AnyGemId = AnyGemIdx != INDEX_NONE ? D.Bag[AnyGemIdx].InstanceId : FString();
		Check(!FlameGemId.IsEmpty() && !AnyGemId.IsEmpty(), TEXT("宝石测试样本：包内存在 Gem_Flame 及任意宝石"));
		bool bOk = Do(TEXT("SocketGem"), 99, FlameGemId, Msg);
		ExpectFail(TEXT("SocketGem(99) 无装备"), bOk, Msg, TEXT("该槽位没有已穿戴装备"));
		bOk = Do(TEXT("SocketGem"), 3, FlameGemId, Msg);
		ExpectFail(TEXT("SocketGem(3) 无孔"), bOk, Msg, TEXT("该装备没有宝石孔，无法镶嵌"));
		bOk = Do(TEXT("SocketGem"), 0, TEXT("NoSuchGem"), Msg);
		ExpectFail(TEXT("SocketGem(0) 宝石不存在"), bOk, Msg, TEXT("宝石不存在"));
		const int32 BagBefore = D.Bag.Num();
		bOk = Do(TEXT("SocketGem"), 0, FlameGemId, Msg);
		ExpectOk(TEXT("SocketGem(0) 镶嵌炎晶"), bOk, Msg, TEXT("已镶嵌「炎晶」"));
		Check(D.Equipment.IsValidIndex(0) && D.Equipment[0].Gem == TEXT("Gem_Flame"), TEXT("镶嵌后槽 0 Gem=Gem_Flame"));
		Check(D.Bag.Num() == BagBefore - 1, TEXT("镶嵌炎晶：背包 -1"));
		Check(NearF(SnapOf().GetFinal(FName("FireBonus")), 0.05f), TEXT("镶嵌炎晶：FireBonus=0.05"));
		bOk = Do(TEXT("SocketGem"), 0, AnyGemId, Msg);
		ExpectFail(TEXT("SocketGem(0) 重复镶嵌"), bOk, Msg, TEXT("该装备已镶嵌宝石，请先卸下"));
		bOk = Do(TEXT("UnsocketGem"), 0, TEXT(""), Msg);
		ExpectOk(TEXT("UnsocketGem(0) 卸下炎晶"), bOk, Msg, TEXT("已卸下「炎晶」"));
		Check(D.Equipment[0].Gem.IsEmpty() && D.Bag.Num() == BagBefore, TEXT("卸下炎晶：槽 0 Gem 为空、背包恢复"));
		Check(NearF(SnapOf().GetFinal(FName("FireBonus")), 0.f), TEXT("卸下炎晶：FireBonus 归零"));
		bOk = Do(TEXT("UnsocketGem"), 0, TEXT(""), Msg);
		ExpectFail(TEXT("UnsocketGem(0) 无宝石"), bOk, Msg, TEXT("该装备没有镶嵌宝石"));
	}

	// =====================================================================
	// J. 卸下/回装 1 件（荣耀重算与回装恢复；仍 4 件在身，4 件套效果保留）
	// =====================================================================
	{
		bool bOk = Do(TEXT("UnequipItem"), 99, TEXT(""), Msg);
		ExpectFail(TEXT("UnequipItem(99) 空槽"), bOk, Msg, TEXT("该槽位没有已穿戴装备"));
		const FString AccessoryId = D.Equipment.IsValidIndex(4) ? D.Equipment[4].InstanceId : FString();
		const int32 BagBefore = D.Bag.Num();
		bOk = Do(TEXT("UnequipItem"), 4, TEXT(""), Msg);
		ExpectOk(TEXT("UnequipItem(4) 卸下霜誓饰品"), bOk, Msg, TEXT("已卸下「"));
		Check(D.Equipment[4].IsEmpty() && D.Bag.Num() == BagBefore + 1, TEXT("卸下槽 5：槽位清空、背包 +1"));
		Check(D.Glory.Current == 8 && D.Glory.Highest == 10, FString::Printf(TEXT("卸下 1 件：荣耀 8/10（实际 %d/%d）"), D.Glory.Current, D.Glory.Highest));
		{
			const FTrainAttributeSnapshot Partial = SnapOf();
			// 卸下饰品后仍穿戴 4 件霜誓，4 件套效果（生命 +150 / 破势效率 +10%）保留；
			// 失去的是饰品基础属性（生命 +100）与词条 BasicAttackBonus 0.05。
			Check(NearF(Partial.GetFinal(FName("MaxHealth")), 1470.f) && NearF(Partial.GetFinal(FName("BreakEfficiency")), 0.14f) && NearF(Partial.GetFinal(FName("BasicAttackBonus")), 0.f),
				FString::Printf(TEXT("卸下槽 5：MaxHealth=%.1f/1470、BreakEfficiency=%.3f/0.14、BasicAttackBonus=%.3f/0"), Partial.GetFinal(FName("MaxHealth")), Partial.GetFinal(FName("BreakEfficiency")), Partial.GetFinal(FName("BasicAttackBonus"))));
		}
		bOk = Do(TEXT("EquipItem"), 4, AccessoryId, Msg);
		ExpectOk(TEXT("EquipItem 回装霜誓饰品"), bOk, Msg, TEXT("已装备「"));
		Check(D.Equipment[4].DefinitionId == TEXT("Frost_Accessory") && D.Bag.Num() == BagBefore, TEXT("回装槽 5：霜誓饰品归位、背包恢复"));
		Check(D.Glory.Current == 10 && D.Glory.Highest == 10, TEXT("回装后荣耀 10/10"));
		{
			const FTrainAttributeSnapshot Restored = SnapOf();
			Check(NearF(Restored.GetFinal(FName("MaxHealth")), 1570.f) && NearF(Restored.GetFinal(FName("BreakEfficiency")), 0.14f) && NearF(Restored.GetFinal(FName("BasicAttackBonus")), 0.05f),
				FString::Printf(TEXT("回装后快照恢复：MaxHealth=%.1f/1570、BreakEfficiency=%.3f/0.14、BasicAttackBonus=%.3f/0.05"), Restored.GetFinal(FName("MaxHealth")), Restored.GetFinal(FName("BreakEfficiency")), Restored.GetFinal(FName("BasicAttackBonus"))));
		}
	}

	// =====================================================================
	// K. 分解
	// =====================================================================
	{
		bool bOk = Do(TEXT("DisassembleItem"), 0, D.Equipment.IsValidIndex(0) ? D.Equipment[0].InstanceId : FString(), Msg);
		ExpectFail(TEXT("DisassembleItem 已装备"), bOk, Msg, TEXT("已装备物品需先卸下"));
		bOk = Do(TEXT("DisassembleItem"), 0, TEXT("NoSuchInstance"), Msg);
		ExpectFail(TEXT("DisassembleItem 不存在"), bOk, Msg, TEXT("装备不存在或已分解"));
		const int32 GemIdx = FindBagIndex(D.Bag, TEXT("Gem"), nullptr);
		const FString GemId = GemIdx != INDEX_NONE ? D.Bag[GemIdx].InstanceId : FString();
		bOk = Do(TEXT("DisassembleItem"), 0, GemId, Msg);
		ExpectFail(TEXT("DisassembleItem 宝石"), bOk, Msg, TEXT("仅装备可分解"));
		const int32 EmberIdx = FindBagIndex(D.Bag, TEXT("Equipment"), TEXT("Ember_Head"));
		Check(EmberIdx != INDEX_NONE, TEXT("包内存在 Ember_Head 用于分解"));
		if (EmberIdx != INDEX_NONE)
		{
			const FString EmberId = D.Bag[EmberIdx].InstanceId;
			const int32 BagBefore = D.Bag.Num();
			int32 EmberCountBefore = 0;
			for (const FTrainProfileItem& Item : D.Bag)
			{
				if (Item.DefinitionId == TEXT("Ember_Head"))
				{
					++EmberCountBefore;
				}
			}
			bOk = Do(TEXT("DisassembleItem"), 0, EmberId, Msg);
			ExpectOk(TEXT("DisassembleItem Ember_Head"), bOk, Msg, TEXT("合成材料 ×1"));
			Check(D.Bag.Num() == BagBefore - 1, TEXT("分解：背包 -1"));
			Check(D.Materials.FindRef(TEXT("SynthesisShard")) == 1, FString::Printf(TEXT("分解：合成材料 +1（实际 %d）"), D.Materials.FindRef(TEXT("SynthesisShard"))));
			int32 EmberCountAfter = 0;
			for (const FTrainProfileItem& Item : D.Bag)
			{
				if (Item.DefinitionId == TEXT("Ember_Head"))
				{
					++EmberCountAfter;
				}
			}
			Check(FindBagIndexById(D.Bag, EmberId) == INDEX_NONE && EmberCountAfter == EmberCountBefore - 1, TEXT("分解：指定 Ember_Head 实例已从背包移除"));
		}
	}

	// =====================================================================
	// L. 升级（武器/技能/流脉/天赋）
	// =====================================================================
	{
		const int32 GoldBefore = D.Currencies.Gold;
		const int32 EssBefore = D.Currencies.Essence;
		const int32 TsBefore = D.Materials.FindRef(TEXT("TrainingShard"));
		Check(GoldBefore >= 510 && EssBefore >= 50 && TsBefore >= 5, FString::Printf(TEXT("升级前资源充足：金币 %d≥510、精华 %d≥50、训练碎片 %d≥5"), GoldBefore, EssBefore, TsBefore));

		bool bOk = Do(TEXT("UpgradeWeapon"), 0, TEXT(""), Msg);
		ExpectOk(TEXT("UpgradeWeapon"), bOk, Msg, TEXT("武器「试炼短剑」升级至 Lv.2"));
		Check(D.Weapon.Level == 2 && D.Currencies.Gold == GoldBefore - 100 && D.Currencies.Essence == EssBefore - 10, FString::Printf(TEXT("UpgradeWeapon：武器 Lv2、金币 -100、精华 -10（金币 %d、精华 %d）"), D.Currencies.Gold, D.Currencies.Essence));
		Check(NearF(SnapOf().GetFinal(FName("Attack")), 124.f), FString::Printf(TEXT("武器 Lv2：Attack=%.1f（预期 124）"), SnapOf().GetFinal(FName("Attack"))));

		bOk = Do(TEXT("UpgradeSkill"), 0, TEXT("QSkill"), Msg);
		ExpectOk(TEXT("UpgradeSkill(QSkill)"), bOk, Msg, TEXT("技能「技能一」升级至 Lv.2"));
		Check(D.Currencies.Gold == GoldBefore - 200 && D.Currencies.Essence == EssBefore - 20 && PS->GetQSkillLevel() == 2, FString::Printf(TEXT("QSkill 升级：金币 %d、精华 %d、PS Q 等级 %d"), D.Currencies.Gold, D.Currencies.Essence, PS->GetQSkillLevel()));

		bOk = Do(TEXT("UpgradeSkill"), 0, TEXT("BasicAttack"), Msg);
		ExpectOk(TEXT("UpgradeSkill(BasicAttack)"), bOk, Msg, TEXT("技能「普攻」升级至 Lv.2"));
		Check(D.Currencies.Gold == GoldBefore - 260 && D.Currencies.Essence == EssBefore - 20 && PS->GetBasicAttackLevel() == 2, FString::Printf(TEXT("BasicAttack 升级：金币 %d、精华 %d、PS Basic 等级 %d"), D.Currencies.Gold, D.Currencies.Essence, PS->GetBasicAttackLevel()));

		bOk = Do(TEXT("UpgradeWeapon"), 0, TEXT(""), Msg);
		ExpectFail(TEXT("UpgradeWeapon 已达最高等级"), bOk, Msg, TEXT("已达最高等级"));
		bOk = Do(TEXT("UpgradeSkill"), 0, TEXT("BasicAttack"), Msg);
		ExpectFail(TEXT("UpgradeSkill 已达最高等级"), bOk, Msg, TEXT("已达最高等级"));

		bOk = Do(TEXT("UpgradeFlow"), 0, TEXT(""), Msg);
		ExpectOk(TEXT("UpgradeFlow Lv1"), bOk, Msg, TEXT("流脉升级至 Lv.1"));
		Check(D.Flow.Level == 1 && NearF(SnapOf().GetFinal(FName("Attack")), 129.f) && NearF(SnapOf().GetFinal(FName("Valor")), 0.03f), FString::Printf(TEXT("流脉 Lv1：Level=%d、Attack=%.1f/129、Valor=%.3f/0.03"), D.Flow.Level, SnapOf().GetFinal(FName("Attack")), SnapOf().GetFinal(FName("Valor"))));

		bOk = Do(TEXT("UpgradeFlow"), 0, TEXT(""), Msg);
		ExpectOk(TEXT("UpgradeFlow Lv2"), bOk, Msg, TEXT("流脉升级至 Lv.2"));
		Check(D.Flow.Level == 2 && NearF(SnapOf().GetFinal(FName("MaxHealth")), 1670.f) && NearF(SnapOf().GetFinal(FName("CritRate")), 0.08f), FString::Printf(TEXT("流脉 Lv2（天赋 A）：MaxHealth=%.1f/1670、CritRate=%.3f/0.08"), SnapOf().GetFinal(FName("MaxHealth")), SnapOf().GetFinal(FName("CritRate"))));
		Check(D.Currencies.Gold == GoldBefore - 510 && D.Currencies.Essence == EssBefore - 50 && D.Materials.FindRef(TEXT("TrainingShard")) == TsBefore - 5, FString::Printf(TEXT("全部升级扣费：金币 %d=前%d-510、精华 %d=前%d-50、训练碎片 %d=前%d-5"), D.Currencies.Gold, GoldBefore, D.Currencies.Essence, EssBefore, D.Materials.FindRef(TEXT("TrainingShard")), TsBefore));

		bOk = Do(TEXT("UpgradeFlow"), 0, TEXT(""), Msg);
		ExpectFail(TEXT("UpgradeFlow 已达最高等级"), bOk, Msg, TEXT("已达最高等级"));
		bOk = Do(TEXT("SelectTalent"), 0, TEXT("C"), Msg);
		ExpectFail(TEXT("SelectTalent(C) 非法"), bOk, Msg, TEXT("天赋选项无效"));
		bOk = Do(TEXT("SelectTalent"), 0, TEXT("B"), Msg);
		ExpectOk(TEXT("SelectTalent(B)"), bOk, Msg, TEXT("已切换二选一天赋：B"));
		Check(D.Flow.TalentChoice == TEXT("B") && NearF(SnapOf().GetFinal(FName("CritRate")), 0.03f) && NearF(SnapOf().GetFinal(FName("BreakPower")), 0.05f), FString::Printf(TEXT("天赋 B：CritRate=%.3f/0.03、BreakPower=%.3f/0.05"), SnapOf().GetFinal(FName("CritRate")), SnapOf().GetFinal(FName("BreakPower"))));
		bOk = Do(TEXT("SelectTalent"), 0, TEXT("A"), Msg);
		ExpectOk(TEXT("SelectTalent(A)"), bOk, Msg, TEXT("已切换二选一天赋：A"));
		Check(NearF(SnapOf().GetFinal(FName("CritRate")), 0.08f) && NearF(SnapOf().GetFinal(FName("BreakPower")), 0.f), TEXT("天赋 A：CritRate=0.08、BreakPower=0"));
		bOk = Do(TEXT("SelectTalent"), 0, TEXT("B"), Msg);
		ExpectOk(TEXT("SelectTalent(B) 切回"), bOk, Msg, TEXT("已切换二选一天赋：B"));
	}

	// =====================================================================
	// M. 最终态：属性/Z/PS/属性集
	// =====================================================================
	Expect(TEXT("最终快照"), SnapOf(), Attrs({
		{TEXT("Attack"), 129.f}, {TEXT("MaxHealth"), 1670.f}, {TEXT("Defense"), 78.f},
		{TEXT("CritRate"), 0.03f}, {TEXT("IceBonus"), 0.06f}, {TEXT("Valor"), 0.03f},
		{TEXT("BasicAttackBonus"), 0.05f}, {TEXT("BreakEfficiency"), 0.14f},
		{TEXT("BreakPower"), 0.05f}, {TEXT("CooldownReduction"), 0.04f}}));
	Check(D.Glory.Current == 10 && D.Glory.Highest == 10, TEXT("最终荣耀装等 10/10"));
	CheckPS(TEXT("最终"), "Attack", 129.f);
	CheckPS(TEXT("最终"), "MaxHealth", 1670.f);
	CheckPS(TEXT("最终"), "Defense", 78.f);
	CheckPS(TEXT("最终"), "CritRate", 0.03f);
	CheckPS(TEXT("最终"), "IceBonus", 0.06f);
	CheckPS(TEXT("最终"), "Valor", 0.03f);
	CheckPS(TEXT("最终"), "BasicAttackBonus", 0.05f);
	CheckPS(TEXT("最终"), "BreakEfficiency", 0.14f);
	CheckPS(TEXT("最终"), "BreakPower", 0.05f);
	CheckPS(TEXT("最终"), "CooldownReduction", 0.04f);
	Check(PS->GetBasicAttackLevel() == 2 && PS->GetQSkillLevel() == 2, TEXT("最终：PS 技能等级 Basic=2 / Q=2"));
	Check(Vital && NearF(Vital->GetMaxHealth(), 1670.f) && NearF(Vital->GetHealth(), 1670.f), FString::Printf(TEXT("最终属性集：MaxHealth=1670 / Health=1670（实际 %.1f/%.1f）"), Vital ? Vital->GetMaxHealth() : -1.f, Vital ? Vital->GetHealth() : -1.f));
	Check(HeroAttrs && NearF(HeroAttrs->GetAttack(), 129.f) && NearF(HeroAttrs->GetDefense(), 78.f) && NearF(HeroAttrs->GetCritRate(), 0.03f), TEXT("最终属性集：Attack=129 / Defense=78 / CritRate=0.03"));

	// =====================================================================
	// N. 伤害与冷却
	// =====================================================================
	{
		ATrainDummy* Dummy = nullptr;
		for (TActorIterator<ATrainDummy> It(World); It; ++It)
		{
			if (IsValid(*It) && !(*It)->IsDead())
			{
				Dummy = *It;
				break;
			}
		}
		Check(Dummy != nullptr, TEXT("伤害测试：存在存活的训练假人"));
		if (Dummy)
		{
			UAbilitySystemComponent* HeroASC = Hero->GetTrainASC();
			UAbilitySystemComponent* DummyASC = Dummy->GetAbilitySystemComponent();
			const float H0 = Dummy->GetHealthValue();
			UTrainCombatLibrary::ApplyDamage(HeroASC, DummyASC, 100.f, TrainGameplayTags::Damage_Hero_Basic);
			const float H1 = Dummy->GetHealthValue();
			Check(NearF(H0 - H1, 153.252f, 0.02f), FString::Printf(TEXT("伤害公式：普攻 100 → 实际 -%.4f（预期 153.252）"), H0 - H1));
			UTrainCombatLibrary::ApplyDamage(HeroASC, DummyASC, 250.f, TrainGameplayTags::Damage_Hero_Q);
			const float H2 = Dummy->GetHealthValue();
			Check(NearF(H1 - H2, 365.3925f, 0.02f), FString::Printf(TEXT("伤害公式：技能一 250 → 实际 -%.4f（预期 365.3925）"), H1 - H2));
			UTrainCombatLibrary::ApplyDamage(HeroASC, DummyASC, 130.f, TrainGameplayTags::Damage_Hero_DodgeAttack);
			const float H3 = Dummy->GetHealthValue();
			Check(NearF(H2 - H3, 191.98296f, 0.02f), FString::Printf(TEXT("伤害公式：闪避攻击 130 → 实际 -%.4f（预期 191.98296）"), H2 - H3));
		}
		Check(NearF(Hero->GetBasicAttackDamage(), 100.f) && NearF(Hero->GetQSkillDamage(), 250.f) && NearF(Hero->GetDodgeAttackDamage(), 130.f), TEXT("英雄技能伤害数据：Basic 100 / Q 250 / DodgeAttack 130"));
		Check(NearF(Hero->GetDodgeStaminaCost(), 25.f), TEXT("英雄闪避体力消耗 25"));
		Check(NearF(Hero->GetQSkillCooldownSeconds(), 5.76f, 0.002f), FString::Printf(TEXT("Q 冷却缩减：6*(1-0.04)=5.76（实际 %.4f）"), Hero->GetQSkillCooldownSeconds()));
	}

	// =====================================================================
	// O. 持久化与重新读档
	// =====================================================================
	const FTrainProfileData Expected = Prof->GetData();
	{
		FTrainProfileData Loaded;
		FString LoadErr;
		const bool bLoaded = Prof->LoadProfileById(TEXT("Test_S5Unit"), Loaded, LoadErr);
		Check(bLoaded, FString::Printf(TEXT("持久化：LoadProfileById(Test_S5Unit) 成功（%s）"), *LoadErr));
		Check(Loaded.SchemaVersion == 3, FString::Printf(TEXT("持久化：SchemaVersion=3（实际 %d）"), Loaded.SchemaVersion));
		Check(Loaded.Weapon.WeaponId == TEXT("Weapon_Hero01") && Loaded.Weapon.Level == 2, TEXT("持久化：武器 Weapon_Hero01 Lv2"));
		Check(Loaded.Flow.FlowId == TEXT("Flow_Hero01") && Loaded.Flow.Level == 2 && Loaded.Flow.TalentChoice == TEXT("B"), TEXT("持久化：流脉 Lv2、天赋 B"));
		Check(Loaded.Equipment.Num() == 5 && Loaded.Equipment[0].DefinitionId == TEXT("Frost_Head") && Loaded.Equipment[0].Gem.IsEmpty(), TEXT("持久化：槽 1 霜誓头甲（未镶宝石）"));
		Check(Loaded.Runes.Num() == 3 && Loaded.Runes[0] == TEXT("Rune_Attack") && Loaded.Runes[1] == TEXT("Rune_Guard") && Loaded.Runes[2] == TEXT("Rune_Insight"), TEXT("持久化：3 枚铭文（含悟纹）"));
		Check(Loaded.Bag.Num() == Expected.Bag.Num(), FString::Printf(TEXT("持久化：背包数量一致（%d/%d）"), Loaded.Bag.Num(), Expected.Bag.Num()));
		Check(Loaded.Currencies.Gold == Expected.Currencies.Gold && Loaded.Currencies.Essence == Expected.Currencies.Essence, TEXT("持久化：金币/精华一致"));
		Check(Loaded.Materials.FindRef(TEXT("SynthesisShard")) == 1, TEXT("持久化：合成材料 1"));
		Check(Loaded.ProcessedRewardIds.Contains(TEXT("S5Kit:1")) && Loaded.ProcessedRewardIds.Contains(TEXT("Dungeon_S4:Chest:Test_S5Unit:Chest1")), TEXT("持久化：Processed 标记（S5Kit:1 与宝箱）"));
		Check(Loaded.Glory.Current == 10 && Loaded.Glory.Highest == 10, TEXT("持久化：荣耀 10/10"));
	}
	{
		const FString MainPath = UTrainProfileSubsystem::GetProfileFilePath(TEXT("Test_S5Unit"));
		const FString BakPath = UTrainProfileSubsystem::GetProfileFilePath(TEXT("Test_S5Unit"), TEXT("bak"));
		const FString TmpPath = UTrainProfileSubsystem::GetProfileFilePath(TEXT("Test_S5Unit"), TEXT("tmp"));
		Check(IFileManager::Get().FileExists(*MainPath), TEXT("持久化：主档文件存在"));
		Check(IFileManager::Get().FileExists(*BakPath), TEXT("持久化：备份 .bak 存在"));
		Check(!IFileManager::Get().FileExists(*TmpPath), TEXT("持久化：无残留 .tmp"));
	}

	// =====================================================================
	// P. v2 迁移（缺 runes 字段 → 补默认 3 铭文并标记 InitRunes:S5）
	// =====================================================================
	{
		const FString ProfilesDir = UTrainProfileSubsystem::GetProfilesDirectory();
		IFileManager::Get().MakeDirectory(*ProfilesDir, true);
		const FString MigPath = UTrainProfileSubsystem::GetProfileFilePath(TEXT("Test_S5Mig"));
		const FString MigJson = TEXT("{\n")
			TEXT("  \"schemaVersion\": 2,\n")
			TEXT("  \"profileId\": \"Test_S5Mig\",\n")
			TEXT("  \"hero\": { \"selectedHeroId\": \"Hero01\", \"roleId\": \"Assault\" },\n")
			TEXT("  \"equipment\": [],\n")
			TEXT("  \"weapon\": { \"weaponId\": \"Weapon_Hero01\", \"level\": 1 },\n")
			TEXT("  \"skills\": [ { \"skillId\": \"BasicAttack\", \"level\": 1 }, { \"skillId\": \"QSkill\", \"level\": 1 }, { \"skillId\": \"Dodge\", \"level\": 1 } ],\n")
			TEXT("  \"flow\": { \"flowId\": \"Flow_Hero01\", \"level\": 0, \"talentChoice\": \"A\" },\n")
			TEXT("  \"bag\": [],\n")
			TEXT("  \"dungeonKeys\": 5,\n")
			TEXT("  \"glory\": { \"current\": 0, \"highest\": 0 },\n")
			TEXT("  \"currencies\": { \"gold\": 77, \"essence\": 33 }\n")
			TEXT("}");
		Check(FFileHelper::SaveStringToFile(MigJson, *MigPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM), TEXT("v2 迁移：写入 Test_S5Mig.json 夹具"));
		FTrainProfileData Mig;
		FString MigErr;
		const bool bMigLoaded = Prof->LoadProfileById(TEXT("Test_S5Mig"), Mig, MigErr);
		Check(bMigLoaded, FString::Printf(TEXT("v2 迁移：LoadProfileById 成功（%s）"), *MigErr));
		Check(Mig.SchemaVersion == 3, FString::Printf(TEXT("v2 迁移：SchemaVersion 升级为 3（实际 %d）"), Mig.SchemaVersion));
		Check(Mig.Runes.Num() == 3 && Mig.Runes[0] == TEXT("Rune_Attack") && Mig.Runes[1] == TEXT("Rune_Guard") && Mig.Runes[2] == TEXT("Rune_Insight"), TEXT("v2 迁移：补齐默认 3 铭文"));
		Check(Mig.ProcessedRewardIds.Contains(TEXT("InitRunes:S5")), TEXT("v2 迁移：标记 InitRunes:S5"));
		Check(Mig.Currencies.Gold == 77 && Mig.Currencies.Essence == 33, FString::Printf(TEXT("v2 迁移：金币 77 / 精华 33（实际 %d/%d）"), Mig.Currencies.Gold, Mig.Currencies.Essence));
		Check(Mig.Equipment.Num() == 5, FString::Printf(TEXT("v2 迁移：装备槽补齐为 5（实际 %d）"), Mig.Equipment.Num()));
		Check(Mig.Weapon.WeaponId == TEXT("Weapon_Hero01") && Mig.Weapon.Level == 1, TEXT("v2 迁移：武器保持 Weapon_Hero01 Lv1"));
		Prof->DeleteTestProfile(TEXT("Test_S5Mig"));
		Check(!IFileManager::Get().FileExists(*MigPath), TEXT("v2 迁移夹具已清理"));
	}

	// =====================================================================
	// Q. 切档 Test_S5Chest：无钥匙 / 保存失败 / 正常开启 / 防重复
	// =====================================================================
	Prof->DeleteTestProfile(TEXT("Test_S5Chest"));
	{
		const bool bSwitched = Prof->SelectOrCreateProfile(TEXT("Test_S5Chest"), Err);
		Check(bSwitched, FString::Printf(TEXT("切档 Test_S5Chest（%s）"), *Err));
		Check(Prof->GetProfileId() == TEXT("Test_S5Chest"), TEXT("切档后 ProfileId=Test_S5Chest"));
		Check(D.DungeonKeys == 5 && D.Bag.Num() == 0 && D.Currencies.Gold == 0 && D.Currencies.Essence == 0 && D.Mailbox.Num() == 0 && D.Runes.Num() == 3 && D.ProcessedRewardIds.Contains(TEXT("InitRunes:S5")), TEXT("Test_S5Chest 新档默认值正确"));

		D.DungeonKeys = 0;
		const bool bSavedZero = Prof->Save(Err);
		Check(bSavedZero, FString::Printf(TEXT("Test_S5Chest 保存钥匙 0（%s）"), *Err));
		Msg.Reset();
		const bool bNoKey = TrainApplyChestRewardToLocalProfile(World, TEXT("Dungeon_S4"), Msg);
		ExpectFail(TEXT("宝箱：无钥匙"), bNoKey, Msg, TEXT("没有副本钥匙，无法开启宝箱"));
		Check(D.DungeonKeys == 0 && D.Bag.Num() == 0 && D.Currencies.Gold == 0 && !D.ProcessedRewardIds.Contains(TEXT("Dungeon_S4:Chest:Test_S5Chest:Chest1")), TEXT("无钥匙开箱：数据不变"));

		D.DungeonKeys = 5;
		const bool bSavedFive = Prof->Save(Err);
		Check(bSavedFive, FString::Printf(TEXT("Test_S5Chest 恢复钥匙 5（%s）"), *Err));

		// 保存失败注入
		const FString TmpDir = UTrainProfileSubsystem::GetProfileFilePath(TEXT("Test_S5Chest"), TEXT("tmp"));
		IFileManager::Get().MakeDirectory(*TmpDir, true);
		Msg.Reset();
		const bool bSaveFail = TrainApplyChestRewardToLocalProfile(World, TEXT("Dungeon_S4"), Msg);
		Check(!bSaveFail && Msg.Contains(TEXT("存档失败")) && Msg.Contains(TEXT("无法写入临时文件")), FString::Printf(TEXT("宝箱保存失败：返回 false 且提示存档失败（消息：%s）"), *Msg));
		Check(D.DungeonKeys == 5 && D.Bag.Num() == 0 && D.Currencies.Gold == 0 && D.Currencies.Essence == 0 && D.Mailbox.Num() == 0 && !D.ProcessedRewardIds.Contains(TEXT("Dungeon_S4:Chest:Test_S5Chest:Chest1")), TEXT("宝箱保存失败：钥匙/背包/货币/材料/邮件/标记全部回滚"));
		IFileManager::Get().DeleteDirectory(*TmpDir, false, true);

		// 正常开箱
		Msg.Reset();
		const bool bChest = TrainApplyChestRewardToLocalProfile(World, TEXT("Dungeon_S4"), Msg);
		Check(bChest, FString::Printf(TEXT("Test_S5Chest 开箱成功（%s）"), *Msg));
		Check(D.DungeonKeys == 4, FString::Printf(TEXT("Test_S5Chest：钥匙 5 → 4（实际 %d）"), D.DungeonKeys));
		Check(D.ProcessedRewardIds.Contains(TEXT("Dungeon_S4:Chest:Test_S5Chest:Chest1")), TEXT("Test_S5Chest：Processed 含 Dungeon_S4:Chest:Test_S5Chest:Chest1"));
		Check(D.Bag.Num() == 3, FString::Printf(TEXT("Test_S5Chest：背包 3 件（实际 %d）"), D.Bag.Num()));
		Check(Msg.Contains(TEXT("获得 金币 ×")) && Msg.Contains(TEXT("获得 精华 ×")) && Msg.Contains(TEXT("获得 训练碎片 ×")), TEXT("Test_S5Chest：消息含金币/精华/训练碎片获得行"));
		int32 Eq = 0;
		int32 Gm = 0;
		bool bItemsOk = true;
		for (const FTrainProfileItem& Item : D.Bag)
		{
			if (Item.IsKind(TEXT("Equipment")))
			{
				++Eq;
				const float ExpAffix = TrainGrowth::ComputeAffixValue(Data, Item.DefinitionId, Item.AffixLevel);
				if ((Item.GloryLevel != 2 && Item.GloryLevel != 4) || Item.AffixLevel < 1 || Item.AffixLevel > 3 || !NearF(Item.AffixValue, ExpAffix, 0.0001f) || !Item.Gem.IsEmpty())
				{
					bItemsOk = false;
				}
			}
			else if (Item.IsKind(TEXT("Gem")))
			{
				++Gm;
				if (Item.DefinitionId != TEXT("Gem_Flame") && Item.DefinitionId != TEXT("Gem_Frost"))
				{
					bItemsOk = false;
				}
			}
			else
			{
				bItemsOk = false;
			}
		}
		Check(bItemsOk && Eq == 2 && Gm == 1, FString::Printf(TEXT("Test_S5Chest：2 装备 + 1 宝石且属性校验通过（实际 %d/%d）"), Eq, Gm));
		Check(D.Currencies.Gold >= 80 && D.Currencies.Gold <= 120 && D.Currencies.Essence >= 10 && D.Currencies.Essence <= 20, FString::Printf(TEXT("Test_S5Chest：金币 %d（80..120）、精华 %d（10..20）"), D.Currencies.Gold, D.Currencies.Essence));
		Check(D.Materials.FindRef(TEXT("TrainingShard")) >= 1 && D.Materials.FindRef(TEXT("TrainingShard")) <= 2 && D.Materials.FindRef(TEXT("EssenceShard")) >= 0 && D.Materials.FindRef(TEXT("EssenceShard")) <= 1, TEXT("Test_S5Chest：训练碎片 1..2、精华碎片 0..1"));

		const FTrainProfileData BeforeAgain = D;
		Msg.Reset();
		const bool bAgain = TrainApplyChestRewardToLocalProfile(World, TEXT("Dungeon_S4"), Msg);
		ExpectFail(TEXT("Test_S5Chest 重复开启"), bAgain, Msg, TEXT("本次宝箱已开启"));
		Check(D.DungeonKeys == BeforeAgain.DungeonKeys && D.Bag.Num() == BeforeAgain.Bag.Num() && D.Currencies.Gold == BeforeAgain.Currencies.Gold, TEXT("Test_S5Chest 重复开启：数据不变"));
	}

	// =====================================================================
	// R. 切档 Test_S5Mail：背包满溢出邮件 / 邮箱满回滚 / 领取 / 过期
	// =====================================================================
	Prof->DeleteTestProfile(TEXT("Test_S5Mail"));
	{
		const bool bSwitched = Prof->SelectOrCreateProfile(TEXT("Test_S5Mail"), Err);
		Check(bSwitched, FString::Printf(TEXT("切档 Test_S5Mail（%s）"), *Err));
		Check(Prof->GetProfileId() == TEXT("Test_S5Mail"), TEXT("切档后 ProfileId=Test_S5Mail"));

		TArray<FString> UsedIds;
		const FTrainProfileItem HeadItem = TrainGrowth::MakeEquipmentInstance(Data, TEXT("Ember_Head"), 10, UsedIds);
		Check(HeadItem.IsKind(TEXT("Equipment")) && HeadItem.DefinitionId == TEXT("Ember_Head") && !HeadItem.IsEmpty(), TEXT("Test_S5Mail：装备样本生成（Ember_Head）"));
		D.Equipment.Init(FTrainProfileItem(), TrainEquipmentSlotCount);
		D.Equipment[0] = HeadItem;
		for (int32 i = 0; i < UTrainProfileSubsystem::MaxBagEntries; ++i)
		{
			FTrainProfileItem Filler;
			Filler.Kind = TEXT("Gem");
			Filler.DefinitionId = TEXT("Gem_Flame");
			Filler.InstanceId = FString::Printf(TEXT("FillGem_%04d"), i);
			D.Bag.Add(Filler);
		}
		Check(D.Bag.Num() == UTrainProfileSubsystem::MaxBagEntries && !D.Equipment[0].IsEmpty(), TEXT("Test_S5Mail：满背包夹具（1000）与槽 1 装备就绪"));
		const bool bSavedBag = Prof->Save(Err);
		Check(bSavedBag, FString::Printf(TEXT("Test_S5Mail 满背包夹具保存（%s）"), *Err));

		bool bOk = Do(TEXT("UnequipItem"), 0, TEXT(""), Msg);
		ExpectFail(TEXT("UnequipItem 背包已满"), bOk, Msg, TEXT("背包已满，无法卸下装备"));
		Check(!D.Equipment[0].IsEmpty() && D.Bag.Num() == UTrainProfileSubsystem::MaxBagEntries, TEXT("满背包卸下失败：装备仍在槽 1、背包仍 1000"));

		D.Mailbox.Reset();
		for (int32 i = 0; i < 50; ++i)
		{
			FTrainProfileMail FillMail;
			FillMail.MailId = FString::Printf(TEXT("FillMail_%02d"), i);
			FillMail.Subject = TEXT("占位");
			FillMail.Body = TEXT("");
			FillMail.CreatedAt = TrainGrowth::NowUtcSeconds();
			FillMail.ExpiresAt = 0;
			D.Mailbox.Add(FillMail);
		}
		const bool bSavedMail = Prof->Save(Err);
		Check(bSavedMail && D.Mailbox.Num() == 50, FString::Printf(TEXT("Test_S5Mail 满邮箱夹具保存（%d 封）"), D.Mailbox.Num()));

		// 背包与邮箱均满 → 整体回滚
		Msg.Reset();
		const bool bFullRollback = TrainApplyChestRewardToLocalProfile(World, TEXT("Dungeon_S4"), Msg);
		ExpectFail(TEXT("宝箱：背包与邮件均满"), bFullRollback, Msg, TEXT("背包与邮件均已满，无法领取宝箱奖励"));
		Check(D.DungeonKeys == 5 && D.Bag.Num() == UTrainProfileSubsystem::MaxBagEntries && D.Mailbox.Num() == 50 && D.Currencies.Gold == 0 && D.Currencies.Essence == 0 && !D.ProcessedRewardIds.Contains(TEXT("Dungeon_S4:Chest:Test_S5Mail:Chest1")), TEXT("背包与邮件均满：钥匙/背包/邮件/货币/标记整体回滚"));

		// 释放 1 封邮件 → 开箱成功，装备与宝石经邮件补发
		D.Mailbox.RemoveAt(0);
		const bool bSavedRelease = Prof->Save(Err);
		Check(bSavedRelease, FString::Printf(TEXT("Test_S5Mail 释放 1 封邮件保存（%s）"), *Err));
		Msg.Reset();
		const bool bOverflow = TrainApplyChestRewardToLocalProfile(World, TEXT("Dungeon_S4"), Msg);
		Check(bOverflow, FString::Printf(TEXT("Test_S5Mail 背包满但邮箱有空位：开箱成功（%s）"), *Msg));
		Check(Msg.Contains(TEXT("背包已满，3 件物品已发送到邮件")) && Msg.Contains(TEXT("获得 金币 ×")) && Msg.Contains(TEXT("获得 精华 ×")), TEXT("溢出开箱：消息含补发提示与货币获得行"));
		Check(D.DungeonKeys == 4 && D.ProcessedRewardIds.Contains(TEXT("Dungeon_S4:Chest:Test_S5Mail:Chest1")), TEXT("溢出开箱：钥匙 5 → 4、标记写入"));
		Check(D.Bag.Num() == UTrainProfileSubsystem::MaxBagEntries && D.Mailbox.Num() == 50, FString::Printf(TEXT("溢出开箱：背包仍 1000、邮箱 50（实际 %d/%d）"), D.Bag.Num(), D.Mailbox.Num()));
		Check(D.Currencies.Gold >= 80 && D.Currencies.Gold <= 120 && D.Currencies.Essence >= 10 && D.Currencies.Essence <= 20, FString::Printf(TEXT("溢出开箱：货币直接入账（金币 %d、精华 %d）"), D.Currencies.Gold, D.Currencies.Essence));

		const FString OverflowMailId = (D.Mailbox.Num() > 0) ? D.Mailbox.Last().MailId : FString();
		Check(!OverflowMailId.IsEmpty(), TEXT("溢出邮件：存在 MailId"));
		if (D.Mailbox.Num() > 0)
		{
			const FTrainProfileMail& M = D.Mailbox.Last();
			Check(M.Subject == TEXT("宝箱奖励（背包已满）") && M.Body == TEXT("背包已满，以下物品由系统邮件补发。") && M.ExpiresAt == 0, TEXT("溢出邮件：标题/正文/过期时间 0 正确"));
			Check(M.Attachments.Num() == 3, FString::Printf(TEXT("溢出邮件：附件 3 件（实际 %d）"), M.Attachments.Num()));
			int32 Eq = 0;
			int32 Gm = 0;
			bool bAttOk = true;
			for (const FTrainProfileItem& Item : M.Attachments)
			{
				if (Item.IsKind(TEXT("Equipment")))
				{
					++Eq;
					const float ExpAffix = TrainGrowth::ComputeAffixValue(Data, Item.DefinitionId, Item.AffixLevel);
					if ((Item.GloryLevel != 2 && Item.GloryLevel != 4) || Item.AffixLevel < 1 || Item.AffixLevel > 3 || !NearF(Item.AffixValue, ExpAffix, 0.0001f) || !Item.Gem.IsEmpty())
					{
						bAttOk = false;
					}
				}
				else if (Item.IsKind(TEXT("Gem")))
				{
					++Gm;
					if (Item.DefinitionId != TEXT("Gem_Flame") && Item.DefinitionId != TEXT("Gem_Frost"))
					{
						bAttOk = false;
					}
				}
				else
				{
					bAttOk = false;
				}
			}
			Check(bAttOk && Eq == 2 && Gm == 1, FString::Printf(TEXT("溢出邮件：2 装备（荣耀2或4/词条1..3/数值插值）+ 1 宝石（实际 %d/%d）"), Eq, Gm));
		}

		// 满包领取失败
		bOk = Do(TEXT("ClaimMail"), 0, OverflowMailId, Msg);
		ExpectFail(TEXT("ClaimMail 满包"), bOk, Msg, TEXT("背包已满，无法领取，请先清理背包"));
		Check(D.Mailbox.Num() == 50 && D.Bag.Num() == UTrainProfileSubsystem::MaxBagEntries, TEXT("满包领取失败：邮件保留、背包不变"));

		// 清 3 个占位后领取成功
		D.Bag.SetNum(D.Bag.Num() - 3);
		const bool bSavedClear = Prof->Save(Err);
		Check(bSavedClear, FString::Printf(TEXT("Test_S5Mail 清理 3 个占位保存（%s）"), *Err));
		bOk = Do(TEXT("ClaimMail"), 0, OverflowMailId, Msg);
		ExpectOk(TEXT("ClaimMail 领取溢出邮件"), bOk, Msg, TEXT("已领取 3 件物品"));
		Check(D.Bag.Num() == UTrainProfileSubsystem::MaxBagEntries && D.Mailbox.Num() == 49, FString::Printf(TEXT("领取后：背包 %d/1000、邮箱 %d/49"), D.Bag.Num(), D.Mailbox.Num()));
		{
			bool bMailStillExists = false;
			for (const FTrainProfileMail& M : D.Mailbox)
			{
				if (M.MailId == OverflowMailId)
				{
					bMailStillExists = true;
				}
			}
			Check(!bMailStillExists, TEXT("领取后溢出邮件已移除"));
		}
		bOk = Do(TEXT("ClaimMail"), 0, OverflowMailId, Msg);
		ExpectFail(TEXT("ClaimMail 重复领取"), bOk, Msg, TEXT("邮件已领取或不存在"));

		// 过期邮件：ClaimMail 前先清理
		{
			FTrainProfileMail Expired;
			Expired.MailId = TEXT("ExpiredMail_1");
			Expired.Subject = TEXT("过期测试");
			Expired.Body = TEXT("");
			Expired.CreatedAt = TrainGrowth::NowUtcSeconds() - 7200;
			Expired.ExpiresAt = 1;
			FTrainProfileItem GemAtt;
			GemAtt.Kind = TEXT("Gem");
			GemAtt.DefinitionId = TEXT("Gem_Frost");
			GemAtt.InstanceId = TEXT("ExpiredGem_1");
			Expired.Attachments.Add(GemAtt);
			D.Mailbox.Add(Expired);
			const bool bSavedExpired = Prof->Save(Err);
			Check(bSavedExpired, FString::Printf(TEXT("Test_S5Mail 过期邮件夹具保存（%s）"), *Err));
			bOk = Do(TEXT("ClaimMail"), 0, TEXT("ExpiredMail_1"), Msg);
			ExpectFail(TEXT("ClaimMail 过期邮件"), bOk, Msg, TEXT("邮件已领取或不存在"));
			bool bExpiredExists = false;
			for (const FTrainProfileMail& M : D.Mailbox)
			{
				if (M.MailId == TEXT("ExpiredMail_1"))
				{
					bExpiredExists = true;
				}
			}
			Check(!bExpiredExists, TEXT("过期邮件在领取前被清理移除"));
		}
		{
			FTrainProfileMail Expired2;
			Expired2.MailId = TEXT("ExpiredMail_2");
			Expired2.Subject = TEXT("过期测试2");
			Expired2.Body = TEXT("");
			Expired2.CreatedAt = TrainGrowth::NowUtcSeconds() - 7200;
			Expired2.ExpiresAt = 1;
			D.Mailbox.Add(Expired2);
			const FString MailProfileId = Prof->GetProfileId();
			const int32 Removed = TrainGrowth::RemoveExpiredMails(D, MailProfileId, TrainGrowth::NowUtcSeconds());
			Check(Removed == 1, FString::Printf(TEXT("RemoveExpiredMails：移除 1 封过期邮件（实际 %d）"), Removed));
			const bool bSavedExp2 = Prof->Save(Err);
			Check(bSavedExp2, FString::Printf(TEXT("Test_S5Mail 清理过期邮件保存（%s）"), *Err));
		}
	}

	// =====================================================================
	// S. 切回主档 Test_S5Unit 并恢复 PS 快照
	// =====================================================================
	{
		const bool bSwitched = Prof->SelectOrCreateProfile(TEXT("Test_S5Unit"), Err);
		Check(bSwitched, FString::Printf(TEXT("切回 Test_S5Unit（%s）"), *Err));
		Check(Prof->GetProfileId() == TEXT("Test_S5Unit"), TEXT("切回后 ProfileId=Test_S5Unit"));
		Check(D.Weapon.Level == 2 && D.Flow.Level == 2 && D.Flow.TalentChoice == TEXT("B"), TEXT("切回后主档数据保持：武器 Lv2 / 流脉 Lv2 / 天赋 B"));
		Check(D.Equipment.Num() == 5 && D.Equipment[0].DefinitionId == TEXT("Frost_Head") && D.Runes.IsValidIndex(2) && D.Runes[2] == TEXT("Rune_Insight"), TEXT("切回后主档：槽 1 霜誓头甲、铭文槽 3 悟纹"));
		Check(D.Currencies.Gold == Expected.Currencies.Gold && D.Currencies.Essence == Expected.Currencies.Essence && D.Bag.Num() == Expected.Bag.Num(), FString::Printf(TEXT("切回后主档经济/背包一致（金币 %d/%d、精华 %d/%d、背包 %d/%d）"), D.Currencies.Gold, Expected.Currencies.Gold, D.Currencies.Essence, Expected.Currencies.Essence, D.Bag.Num(), Expected.Bag.Num()));
		Session->SyncGrowthSnapshot();
		Check(PS->HasGrowthSnapshot(), TEXT("切回后 PS 持有养成快照"));
		CheckPS(TEXT("切回后"), "Attack", 129.f);
		CheckPS(TEXT("切回后"), "MaxHealth", 1670.f);
		CheckPS(TEXT("切回后"), "Defense", 78.f);
		CheckPS(TEXT("切回后"), "CritRate", 0.03f);
	}
}

void UTrainS5TestSubsystem::RunPanelChecks()
{
	UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
	ATrainPlayerController* PC = GetPC(World);
	UTrainSessionSubsystem* Session = GetSession();
	UTrainProfileSubsystem* Prof = GetProfile();
	if (!PC || !Session || !Prof)
	{
		Check(false, TEXT("面板检查：PC/Session/Profile 可用"));
		Finish();
		return;
	}

	const double Now = FPlatformTime::Seconds();
	auto StepDue = [this, Now]()
	{
		return (Now - StageStart) >= 0.2;
	};
	auto NextStep = [this]()
	{
		++PanelStep;
		StageStart = FPlatformTime::Seconds();
	};

	switch (PanelStep)
	{
	case 0:
	{
		Check(!Session->IsPanelOpen() && !Session->IsPlatformOpen() && !Session->IsCharacterPanelOpen() && Session->GetCharacterWidget() == nullptr, TEXT("面板初始：所有面板关闭"));
		Check(!PC->bShowMouseCursor, TEXT("面板初始：鼠标光标隐藏"));
		SendKey(EKeys::B, true);
		SendKey(EKeys::B, false);
		NextStep();
		return;
	}
	case 1:
	{
		if (!StepDue())
		{
			return;
		}
		Check(Session->IsCharacterPanelOpen() && Session->GetCharacterWidget() != nullptr, TEXT("B（PC 模拟键）打开角色界面"));
		STrainCharacterWidget* Widget = Session->GetCharacterWidget();
		if (Widget)
		{
			Check(Session->GetCharacterTab() == 0 && Widget->GetActiveTab() == 0, TEXT("角色界面默认页签 0（属性）"));
		}
		Check(PC->bShowMouseCursor, TEXT("角色界面打开：显示鼠标光标"));
		SendSlateKey(EKeys::B, true);
		SendSlateKey(EKeys::B, false);
		NextStep();
		return;
	}
	case 2:
	{
		if (!StepDue())
		{
			return;
		}
		Check(Session->IsCharacterPanelOpen() && Session->GetCharacterWidget() != nullptr, TEXT("角色界面内 B（Slate）不关闭面板"));
		STrainCharacterWidget* Widget = Session->GetCharacterWidget();
		if (!Widget)
		{
			Check(false, TEXT("面板步骤 2：角色控件有效"));
			NextStep();
			return;
		}
		Session->SetCharacterTab(2);
		Check(Session->GetCharacterTab() == 2 && Widget->GetActiveTab() == 2, TEXT("SetCharacterTab(2)：切到装备页签"));

		Check(Widget->OpenGemPicker(0), TEXT("OpenGemPicker(0)：霜誓头甲有孔且为空、包内有宝石 → 打开"));
		Check(Widget->HasModalOpen() && Session->HasCharacterModalOpen(), TEXT("宝石选择器模态状态同步"));
		Check(!Widget->OpenGemPicker(3), TEXT("OpenGemPicker(3)：霜誓战靴无孔 → 拒绝"));
		Check(Widget->HasModalOpen(), TEXT("拒绝无孔槽后宝石选择器仍打开"));

		const FTrainProfileData& DNow = Prof->GetData();
		const int32 EquipIdx = FindBagIndex(DNow.Bag, TEXT("Equipment"), nullptr);
		const FString EquipId = EquipIdx != INDEX_NONE ? DNow.Bag[EquipIdx].InstanceId : FString();
		const int32 GemIdx = FindBagIndex(DNow.Bag, TEXT("Gem"), nullptr);
		const FString GemId = GemIdx != INDEX_NONE ? DNow.Bag[GemIdx].InstanceId : FString();
		Check(!EquipId.IsEmpty() && !GemId.IsEmpty(), TEXT("面板弹窗样本：包内存在装备与宝石实例"));
		Check(Widget->OpenDisassembleConfirm(EquipId), TEXT("OpenDisassembleConfirm：包内装备 → 打开确认"));
		Check(Widget->HasModalOpen() && Session->HasCharacterModalOpen(), TEXT("分解确认模态状态同步"));
		Check(!Widget->OpenDisassembleConfirm(GemId), TEXT("OpenDisassembleConfirm：宝石不可分解 → 拒绝"));
		Check(Widget->HasModalOpen(), TEXT("拒绝宝石后分解确认仍打开"));
		Check(!Widget->OpenDisassembleConfirm(TEXT("NoSuchInstance")), TEXT("OpenDisassembleConfirm：不存在实例 → 拒绝"));
		Check(Session->DismissCharacterModal(), TEXT("DismissCharacterModal：关闭弹窗返回 true"));
		Check(!Widget->HasModalOpen() && !Session->HasCharacterModalOpen(), TEXT("DismissCharacterModal：弹窗已关闭"));

		Check(Widget->OpenGemPicker(0), TEXT("再次 OpenGemPicker(0)：为 F4 关模态做准备"));
		// UIOnly 输入模式下键盘事件只送 Slate：面板打开期间用 Slate 键事件走全局输入预处理器（真实按键路径）。
		SendSlateKey(EKeys::F4, true);
		SendSlateKey(EKeys::F4, false);
		NextStep();
		return;
	}
	case 3:
	{
		if (!StepDue())
		{
			return;
		}
		STrainCharacterWidget* Widget = Session->GetCharacterWidget();
		Check(Session->IsCharacterPanelOpen() && Widget != nullptr, TEXT("F4 第一次：角色界面保持打开"));
		Check(Widget != nullptr && !Widget->HasModalOpen() && !Session->HasCharacterModalOpen(), TEXT("F4 第一次：弹窗已关闭"));
		SendSlateKey(EKeys::F4, true);
		SendSlateKey(EKeys::F4, false);
		NextStep();
		return;
	}
	case 4:
	{
		if (!StepDue())
		{
			return;
		}
		Check(!Session->IsCharacterPanelOpen() && Session->GetCharacterWidget() == nullptr, TEXT("F4 第二次：角色界面关闭"));
		Check(!Session->IsPanelOpen() && !Session->IsPlatformOpen(), TEXT("角色界面关闭后无其他面板"));
		Check(!PC->bShowMouseCursor, TEXT("面板全部关闭：鼠标光标隐藏"));
		Check(Session->GetCharacterTab() == 2, TEXT("角色界面记忆上次页签 2"));
		SendKey(EKeys::T, true);
		SendKey(EKeys::T, false);
		NextStep();
		return;
	}
	case 5:
	{
		if (!StepDue())
		{
			return;
		}
		Check(Session->IsPanelOpen() && !Session->IsCharacterPanelOpen(), TEXT("T 打开会话面板"));
		SendSlateKey(EKeys::B, true);
		SendSlateKey(EKeys::B, false);
		NextStep();
		return;
	}
	case 6:
	{
		if (!StepDue())
		{
			return;
		}
		Check(Session->IsPanelOpen() && !Session->IsCharacterPanelOpen(), TEXT("会话面板内 B（Slate）不切换到角色界面"));
		// 面板打开后处于 UIOnly 输入模式：B/T/P/F4 由 Slate 全局输入预处理器处理，用 Slate 键模拟真实按键路径。
		SendSlateKey(EKeys::P, true);
		SendSlateKey(EKeys::P, false);
		NextStep();
		return;
	}
	case 7:
	{
		if (!StepDue())
		{
			return;
		}
		Check(Session->IsPlatformOpen() && !Session->IsPanelOpen() && !Session->IsCharacterPanelOpen(), TEXT("P（Slate）：打开平台面板并关闭会话面板"));
		SendSlateKey(EKeys::B, true);
		SendSlateKey(EKeys::B, false);
		NextStep();
		return;
	}
	case 8:
	{
		if (!StepDue())
		{
			return;
		}
		Check(Session->IsPlatformOpen() && !Session->IsCharacterPanelOpen(), TEXT("平台面板内 B（Slate）切换到角色界面被拒"));
		SendSlateKey(EKeys::P, true);
		SendSlateKey(EKeys::P, false);
		NextStep();
		return;
	}
	case 9:
	{
		if (!StepDue())
		{
			return;
		}
		Check(!Session->IsPanelOpen() && !Session->IsPlatformOpen() && !Session->IsCharacterPanelOpen() && !PC->bShowMouseCursor, TEXT("关闭平台后回到全关且光标隐藏"));
		SendKey(EKeys::B, true);
		SendKey(EKeys::B, false);
		NextStep();
		return;
	}
	case 10:
	{
		if (!StepDue())
		{
			return;
		}
		STrainCharacterWidget* Widget = Session->GetCharacterWidget();
		Check(Session->IsCharacterPanelOpen() && Widget != nullptr, TEXT("再次 B 打开角色界面"));
		if (Widget)
		{
			Check(Session->GetCharacterTab() == 2 && Widget->GetActiveTab() == 2, TEXT("重新打开后记忆页签 2"));
		}
		SendSlateKey(EKeys::T, true);
		SendSlateKey(EKeys::T, false);
		NextStep();
		return;
	}
	case 11:
	{
		if (!StepDue())
		{
			return;
		}
		Check(Session->IsPanelOpen() && !Session->IsCharacterPanelOpen() && Session->GetCharacterWidget() == nullptr, TEXT("互斥：T（Slate）打开会话面板时角色界面自动关闭"));
		SendSlateKey(EKeys::T, true);
		SendSlateKey(EKeys::T, false);
		NextStep();
		return;
	}
	case 12:
	{
		if (!StepDue())
		{
			return;
		}
		Check(!Session->IsPanelOpen() && !Session->IsPlatformOpen() && !Session->IsCharacterPanelOpen() && !PC->bShowMouseCursor, TEXT("关闭会话面板后全关"));
		SendKey(EKeys::B, true);
		SendKey(EKeys::B, false);
		NextStep();
		return;
	}
	case 13:
	{
		if (!StepDue())
		{
			return;
		}
		STrainCharacterWidget* Widget = Session->GetCharacterWidget();
		Check(Session->IsCharacterPanelOpen() && Widget != nullptr, TEXT("B 打开角色界面（记忆页签验证）"));
		if (Widget)
		{
			Check(Session->GetCharacterTab() == 2 && Widget->GetActiveTab() == 2, TEXT("角色界面记忆页签 2（第二次）"));
		}
		SendSlateKey(EKeys::P, true);
		SendSlateKey(EKeys::P, false);
		NextStep();
		return;
	}
	case 14:
	{
		if (!StepDue())
		{
			return;
		}
		Check(Session->IsPlatformOpen() && !Session->IsPanelOpen() && !Session->IsCharacterPanelOpen() && Session->GetCharacterWidget() == nullptr, TEXT("互斥：P（Slate）打开组队平台并关闭角色界面"));
		SendSlateKey(EKeys::F4, true);
		SendSlateKey(EKeys::F4, false);
		NextStep();
		return;
	}
	case 15:
	{
		if (!StepDue())
		{
			return;
		}
		Check(!Session->IsPanelOpen() && !Session->IsPlatformOpen() && !Session->IsCharacterPanelOpen() && !PC->bShowMouseCursor, TEXT("F4（Slate）关闭平台后全关且光标隐藏"));
		SendKey(EKeys::P, true);
		SendKey(EKeys::P, false);
		NextStep();
		return;
	}
	case 16:
	{
		if (!StepDue())
		{
			return;
		}
		Check(Session->IsPlatformOpen() && !Session->IsPanelOpen() && !Session->IsCharacterPanelOpen(), TEXT("P 打开平台面板"));
		SendSlateKey(EKeys::T, true);
		SendSlateKey(EKeys::T, false);
		NextStep();
		return;
	}
	case 17:
	{
		if (!StepDue())
		{
			return;
		}
		Check(Session->IsPanelOpen() && !Session->IsPlatformOpen() && !Session->IsCharacterPanelOpen(), TEXT("互斥：T（Slate）打开会话面板并关闭平台"));
		SendSlateKey(EKeys::F4, true);
		SendSlateKey(EKeys::F4, false);
		NextStep();
		return;
	}
	case 18:
	{
		if (!StepDue())
		{
			return;
		}
		Check(!Session->IsPanelOpen() && !Session->IsPlatformOpen() && !Session->IsCharacterPanelOpen() && !PC->bShowMouseCursor, TEXT("F4（Slate）关闭会话面板后全关且光标隐藏"));
		SendSlateKey(EKeys::F4, true);
		SendSlateKey(EKeys::F4, false);
		NextStep();
		return;
	}
	case 19:
	{
		if (!StepDue())
		{
			return;
		}
		Check(!Session->IsPanelOpen() && !Session->IsPlatformOpen() && !Session->IsCharacterPanelOpen() && !PC->bShowMouseCursor, TEXT("无面板时 F4（Slate）不新建面板"));
		Finish();
		return;
	}
	default:
		Finish();
		return;
	}
}

void UTrainS5TestSubsystem::Tick(float DeltaTime)
{
	if (!bActive || bFinished)
	{
		return;
	}
	UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
	const double Now = FPlatformTime::Seconds();
	if (!World)
	{
		if (Stage != EStage::Done && Now - StageStart > StageTimeout)
		{
			Check(false, TEXT("阶段超时（无可用世界）"));
			Finish();
		}
		return;
	}
	const double StageElapsed = Now - StageStart;
	if (Stage != EStage::Done && StageElapsed > StageTimeout)
	{
		Check(false, FString::Printf(TEXT("阶段超时（Stage=%d，%.0fs）"), static_cast<int32>(Stage), StageTimeout));
		Finish();
		return;
	}
	if (Now - ActiveStart > 360.0)
	{
		Check(false, TEXT("S5 单进程测试总超时 360s"));
		Finish();
		return;
	}

	switch (Stage)
	{
	case EStage::Boot:
	{
		ATrainPlayerController* PC = GetPC(World);
		ATrainBaseHero* Hero = GetHero(World);
		ATrainPlayerState* PS = GetPS(World);
		UTrainSessionSubsystem* Session = GetSession();
		UTrainProfileSubsystem* Prof = GetProfile();
		UTrainGameData* Data = GetData(World);
		if (!PC || !Hero || !PS || !Session || !Prof || !Data)
		{
			return;
		}
		if (Session->ShouldShowStartupMenu())
		{
			if (StageElapsed > 2.0)
			{
				Session->EnterPersonalWorld();
			}
			return;
		}
		if (Session->GetState() != ETrainSessionState::PersonalWorld)
		{
			return;
		}
		if (PersonalWorldStart <= 0.0)
		{
			PersonalWorldStart = Now;
		}
		if (Now - PersonalWorldStart < 0.8)
		{
			return;
		}
		Session->SyncGrowthSnapshot();
		if (!PS->HasGrowthSnapshot())
		{
			return;
		}
		Check(true, TEXT("Boot：已进入个人世界并取得养成快照"));
		Check(Prof->HasProfile() && Prof->GetProfileId() == TEXT("Test_S5Unit"), FString::Printf(TEXT("Boot：当前档案为 Test_S5Unit（%s）"), *Prof->GetProfileId()));
		Enter(EStage::CoreAndGrowthChecks, 120.f);
		break;
	}
	case EStage::CoreAndGrowthChecks:
	{
		if (StageElapsed < 0.2)
		{
			return;
		}
		ATrainPlayerController* PC = GetPC(World);
		ATrainBaseHero* Hero = GetHero(World);
		ATrainPlayerState* PS = GetPS(World);
		if (!PC || !Hero || !PS)
		{
			Check(false, TEXT("核心检查：PC/Hero/PS 可用"));
			Finish();
			return;
		}
		RunCoreAndGrowthChecks(World, PC, Hero, PS);
		if (bFinished)
		{
			return;
		}
		Enter(EStage::WaitPanel, 30.f);
		break;
	}
	case EStage::WaitPanel:
	{
		if (StageElapsed < 0.6)
		{
			return;
		}
		UTrainSessionSubsystem* Session = GetSession();
		if (!Session || Session->GetState() != ETrainSessionState::PersonalWorld)
		{
			return;
		}
		PanelStep = 0;
		Enter(EStage::PanelChecks, 120.f);
		break;
	}
	case EStage::PanelChecks:
	{
		RunPanelChecks();
		break;
	}
	case EStage::Done:
	default:
		Finish();
		break;
	}
}
