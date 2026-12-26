#include "TrainS6Test.h"

#include "TrainGameInstance.h"
#include "TrainGameMode.h"
#include "TrainPlayerController.h"
#include "TrainPlayerState.h"
#include "TrainBaseHero.h"
#include "TrainBaseEnemy.h"
#include "TrainEnemies.h"
#include "TrainDummy.h"
#include "TrainSession.h"
#include "TrainProfile.h"
#include "TrainGrowth.h"
#include "TrainDrop.h"
#include "TrainGameData.h"
#include "TrainTableRows.h"
#include "TrainCharacterUI.h"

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
#include "Misc/Paths.h"

#include <initializer_list>

namespace
{
	bool NearF(float Actual, float Expected, float Tolerance = 0.02f)
	{
		return FMath::IsNearlyEqual(Actual, Expected, Tolerance);
	}

	void CollectUsedIds(const FTrainProfileData& D, TArray<FString>& Out)
	{
		for (const FTrainProfileItem& Eq : D.Equipment)
		{
			if (!Eq.InstanceId.IsEmpty()) { Out.Add(Eq.InstanceId); }
		}
		for (const FTrainProfileItem& Item : D.Bag)
		{
			if (!Item.InstanceId.IsEmpty()) { Out.Add(Item.InstanceId); }
		}
		for (const FTrainProfileMail& Mail : D.Mailbox)
		{
			for (const FTrainProfileItem& Attach : Mail.Attachments)
			{
				if (!Attach.InstanceId.IsEmpty()) { Out.Add(Attach.InstanceId); }
			}
		}
	}

	bool SameProfileData(const FTrainProfileData& A, const FTrainProfileData& B)
	{
		if (A.Currencies.Gold != B.Currencies.Gold || A.Currencies.Essence != B.Currencies.Essence)
		{
			return false;
		}
		if (!A.Materials.OrderIndependentCompareEqual(B.Materials))
		{
			return false;
		}
		if (A.Bag.Num() != B.Bag.Num() || A.Mailbox.Num() != B.Mailbox.Num())
		{
			return false;
		}
		for (int32 i = 0; i < A.Bag.Num(); ++i)
		{
			if (A.Bag[i].InstanceId != B.Bag[i].InstanceId || A.Bag[i].DefinitionId != B.Bag[i].DefinitionId || A.Bag[i].Kind != B.Bag[i].Kind)
			{
				return false;
			}
		}
		if (A.ProcessedRewardIds != B.ProcessedRewardIds)
		{
			return false;
		}
		if (A.Equipment.Num() != B.Equipment.Num())
		{
			return false;
		}
		for (int32 i = 0; i < A.Equipment.Num(); ++i)
		{
			if (A.Equipment[i].InstanceId != B.Equipment[i].InstanceId)
			{
				return false;
			}
		}
		return true;
	}

	const FTrainDropEntry* FindEntry(const FTrainWorldKillReward& Reward, const TCHAR* ItemType, const TCHAR* ItemId)
	{
		for (const FTrainDropEntry& Entry : Reward.Entries)
		{
			if (Entry.ItemType.Equals(ItemType, ESearchCase::IgnoreCase) && Entry.ItemId.Equals(ItemId, ESearchCase::IgnoreCase))
			{
				return &Entry;
			}
		}
		return nullptr;
	}
}

void UTrainS6TestSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	if (!FParse::Param(FCommandLine::Get(), TEXT("TrainS6Unit")))
	{
		bActive = false;
		return;
	}
	bActive = true;
	bFinished = false;
	bNoMobMode = FParse::Param(FCommandLine::Get(), TEXT("TrainNoWorldMobs")) || FParse::Param(FCommandLine::Get(), TEXT("TrainS6NoMobs"));
	PassCount = 0;
	FailCount = 0;
	PanelStep = 0;
	ActiveStart = FPlatformTime::Seconds();
	PersonalWorldStart = 0.0;
	KillWorldTime = 0.0;
	Stage = EStage::Boot;
	StageStart = ActiveStart;
	StageTimeout = 90.0;
	UE_LOG(LogTemp, Display, TEXT("[S6Unit] 启动：单进程 S6 自动化测试（-TrainS6Unit）"));
}

void UTrainS6TestSubsystem::Deinitialize()
{
	bActive = false;
	Super::Deinitialize();
}

TStatId UTrainS6TestSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UTrainS6TestSubsystem, STATGROUP_Tickables);
}

void UTrainS6TestSubsystem::Enter(EStage NewStage, float TimeoutSeconds)
{
	Stage = NewStage;
	StageStart = FPlatformTime::Seconds();
	StageTimeout = TimeoutSeconds;
}

void UTrainS6TestSubsystem::Check(bool bCondition, const FString& What)
{
	if (bCondition)
	{
		++PassCount;
		UE_LOG(LogTemp, Display, TEXT("[S6Unit] OK: %s"), *What);
	}
	else
	{
		++FailCount;
		UE_LOG(LogTemp, Error, TEXT("[S6Unit] FAIL: %s"), *What);
	}
}

void UTrainS6TestSubsystem::Finish()
{
	if (bFinished)
	{
		return;
	}
	bFinished = true;
	const bool bOk = (FailCount == 0) && (PassCount > 0);
	UE_LOG(LogTemp, Display, TEXT("===== [S6Unit] RESULT: %s (pass=%d fail=%d) ====="), bOk ? TEXT("PASS") : TEXT("FAIL"), PassCount, FailCount);
	FPlatformMisc::RequestExitWithStatus(false, bOk ? 0 : 1);
}

void UTrainS6TestSubsystem::SendKey(const FKey Key, bool bPressed)
{
	UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
	ATrainPlayerController* PC = GetPC(World);
	if (!PC)
	{
		return;
	}
	PC->InputKey(FInputKeyEventArgs::CreateSimulated(Key, bPressed ? IE_Pressed : IE_Released, bPressed ? 1.f : 0.f));
}

void UTrainS6TestSubsystem::SendSlateKey(const FKey Key, bool bPressed)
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

ATrainPlayerController* UTrainS6TestSubsystem::GetPC(UWorld* World) const
{
	return World ? Cast<ATrainPlayerController>(World->GetFirstPlayerController()) : nullptr;
}

ATrainBaseHero* UTrainS6TestSubsystem::GetHero(UWorld* World) const
{
	APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	return PC ? Cast<ATrainBaseHero>(PC->GetPawn()) : nullptr;
}

ATrainPlayerState* UTrainS6TestSubsystem::GetPS(UWorld* World) const
{
	APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	return PC ? Cast<ATrainPlayerState>(PC->PlayerState) : nullptr;
}

UTrainSessionSubsystem* UTrainS6TestSubsystem::GetSession() const
{
	return GetGameInstance() ? GetGameInstance()->GetSubsystem<UTrainSessionSubsystem>() : nullptr;
}

UTrainProfileSubsystem* UTrainS6TestSubsystem::GetProfile() const
{
	return GetGameInstance() ? GetGameInstance()->GetSubsystem<UTrainProfileSubsystem>() : nullptr;
}

UTrainGameData* UTrainS6TestSubsystem::GetData(UWorld* World) const
{
	return UTrainGameData::Get(World);
}

int32 UTrainS6TestSubsystem::CountBagKind(const TArray<FTrainProfileItem>& Bag, const TCHAR* Kind, const TCHAR* DefinitionId) const
{
	int32 Count = 0;
	for (const FTrainProfileItem& Item : Bag)
	{
		if (Kind && Kind[0] != 0 && !Item.IsKind(Kind))
		{
			continue;
		}
		if (DefinitionId && DefinitionId[0] != 0 && !Item.DefinitionId.Equals(DefinitionId, ESearchCase::IgnoreCase))
		{
			continue;
		}
		++Count;
	}
	return Count;
}

ATrainBaseEnemy* UTrainS6TestSubsystem::FindMob(UWorld* World, const TCHAR* DefinitionId) const
{
	if (!World)
	{
		return nullptr;
	}
	for (TActorIterator<ATrainMob> It(World); It; ++It)
	{
		if (It->GetEnemyDefinitionId() == FName(DefinitionId))
		{
			return *It;
		}
	}
	return nullptr;
}

bool UTrainS6TestSubsystem::DoOp(const FString& Op, int32 SlotIndex, const FString& Arg, FString& OutMessage)
{
	OutMessage.Reset();
	UTrainSessionSubsystem* Session = GetSession();
	if (!Session)
	{
		return false;
	}
	return Session->RequestGrowthOp(Op, SlotIndex, Arg, OutMessage);
}

bool UTrainS6TestSubsystem::RestoreTempTables(const FString& SourceDir, const FString& TempDir)
{
	IFileManager::Get().DeleteDirectory(*TempDir, false, true);
	if (!IFileManager::Get().MakeDirectory(*TempDir, true))
	{
		return false;
	}
	static const TCHAR* Tables[] = {
		TEXT("Attributes"), TEXT("BossSkills"), TEXT("Bosses"), TEXT("Companions"), TEXT("Drops"),
		TEXT("Dungeons"), TEXT("Enemies"), TEXT("Equipment"), TEXT("Flows"), TEXT("GameRules"),
		TEXT("Gems"), TEXT("Heroes"), TEXT("Recipes"), TEXT("Roles"), TEXT("Runes"),
		TEXT("Sets"), TEXT("Skills"), TEXT("Talents"), TEXT("Weapons")
	};
	bool bAll = true;
	for (const TCHAR* Table : Tables)
	{
		const FString FileName = FString(Table) + TEXT(".csv");
		const FString Src = FPaths::Combine(SourceDir, FileName);
		const FString Dst = FPaths::Combine(TempDir, FileName);
		FString Text;
		if (!FFileHelper::LoadFileToString(Text, *Src) || !FFileHelper::SaveStringToFile(Text, *Dst, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
		{
			bAll = false;
		}
	}
	return bAll;
}

bool UTrainS6TestSubsystem::InjectExpectFail(UTrainGameData* Data, const FString& TempDir, const FString& TableName, const FString& NewContent, const FString& ExpectedFragment, const FString& CaseName)
{
	const FString Path = FPaths::Combine(TempDir, TableName + TEXT(".csv"));
	if (!FFileHelper::SaveStringToFile(NewContent, *Path, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
	{
		Check(false, CaseName + TEXT("：写入临时 CSV 失败"));
		return false;
	}
	const bool bLoaded = Data->ReloadFromDirectory(TempDir);
	FString Found;
	if (!bLoaded && !Data->IsDataValid())
	{
		for (const FString& E : Data->GetLoadErrors())
		{
			if (E.Contains(ExpectedFragment))
			{
				Found = E;
				break;
			}
		}
	}
	const bool bOk = !bLoaded && !Data->IsDataValid() && !Found.IsEmpty();
	const FString Detail = Found.IsEmpty() ? FString(TEXT("（未命中错误）")) : FString::Printf(TEXT("（%s）"), *Found);
	Check(bOk, FString::Printf(TEXT("%s：校验失败并含「%s」%s"), *CaseName, *ExpectedFragment, *Detail));
	return bOk;
}

bool UTrainS6TestSubsystem::ReplaceExpectFail(UTrainGameData* Data, const FString& SourceDir, const FString& TempDir, const FString& TableName, const FString& OldText, const FString& NewText, const FString& ExpectedFragment, const FString& CaseName)
{
	FString Text;
	if (!FFileHelper::LoadFileToString(Text, *FPaths::Combine(SourceDir, TableName + TEXT(".csv"))))
	{
		Check(false, CaseName + TEXT("：读取源 CSV 失败"));
		return false;
	}
	if (!Text.Contains(OldText))
	{
		Check(false, CaseName + TEXT("：源 CSV 未找到待替换文本"));
		return false;
	}
	Text.ReplaceInline(*OldText, *NewText);
	return InjectExpectFail(Data, TempDir, TableName, Text, ExpectedFragment, CaseName);
}

bool UTrainS6TestSubsystem::AppendExpectFail(UTrainGameData* Data, const FString& SourceDir, const FString& TempDir, const FString& TableName, const FString& AppendedLine, const FString& ExpectedFragment, const FString& CaseName)
{
	FString Text;
	if (!FFileHelper::LoadFileToString(Text, *FPaths::Combine(SourceDir, TableName + TEXT(".csv"))))
	{
		Check(false, CaseName + TEXT("：读取源 CSV 失败"));
		return false;
	}
	if (!Text.EndsWith(TEXT("\n")))
	{
		Text += TEXT("\n");
	}
	Text += AppendedLine + TEXT("\n");
	return InjectExpectFail(Data, TempDir, TableName, Text, ExpectedFragment, CaseName);
}

void UTrainS6TestSubsystem::RunDataChecks(UWorld* World, UTrainGameData* Data)
{
	Check(Data->IsDataValid(), TEXT("数据表：19 表加载校验通过"));
	Check(Data->GetLoadErrors().Num() == 0, FString::Printf(TEXT("数据表：0 条加载错误（实际 %d）"), Data->GetLoadErrors().Num()));
	Check(Data->GetLoadWarnings().Num() == 0, FString::Printf(TEXT("数据表：0 条加载警告（实际 %d）"), Data->GetLoadWarnings().Num()));
	Check(Data->GetTotalRowCount() == 98, FString::Printf(TEXT("数据表：总行数 98（实际 %d）"), Data->GetTotalRowCount()));

	{
		struct FTableExpect { const TCHAR* Name; int32 Rows; };
		const FTableExpect Expected[] = {
			{TEXT("Attributes"), 19}, {TEXT("BossSkills"), 6}, {TEXT("Bosses"), 2}, {TEXT("Companions"), 3},
			{TEXT("Drops"), 15}, {TEXT("Dungeons"), 1}, {TEXT("Enemies"), 5}, {TEXT("Equipment"), 10},
			{TEXT("Flows"), 4}, {TEXT("GameRules"), 5}, {TEXT("Gems"), 2}, {TEXT("Heroes"), 2},
			{TEXT("Recipes"), 4}, {TEXT("Roles"), 3}, {TEXT("Runes"), 3}, {TEXT("Sets"), 2},
			{TEXT("Skills"), 4}, {TEXT("Talents"), 6}, {TEXT("Weapons"), 2},
		};
		bool bAllRows = true;
		FString FirstBad;
		for (const FTableExpect& E : Expected)
		{
			const int32 Actual = Data->GetRowNamesOf(E.Name).Num();
			if (Actual != E.Rows)
			{
				bAllRows = false;
				if (FirstBad.IsEmpty())
				{
					FirstBad = FString::Printf(TEXT("%s=%d（预期 %d）"), E.Name, Actual, E.Rows);
				}
			}
		}
		Check(bAllRows, FString::Printf(TEXT("数据表：19 张表行数全部符合（%s）"), bAllRows ? TEXT("Attributes 19 ... Recipes 4 ... Weapons 2") : *FirstBad));
	}

	Check(Data->GetRecipeIds().Num() == 4, FString::Printf(TEXT("Recipes：GetRecipeIds 返回 4 条（实际 %d）"), Data->GetRecipeIds().Num()));
	auto CheckRecipe = [this, Data](const TCHAR* Id, const TCHAR* DisplayName, const TCHAR* Kind, const TCHAR* OutId, int32 Glory, int32 Affix, const TCHAR* In1, int32 C1, const TCHAR* In2, int32 C2, int32 Gold, int32 Essence)
	{
		const FTrainRecipeRow* Row = Data->FindRecipe(FName(Id));
		const bool bOk = Row
			&& Row->DisplayName == DisplayName
			&& Row->OutputKind == Kind
			&& Row->OutputId == OutId
			&& Row->OutputCount == 1
			&& Row->GloryLevel == Glory
			&& Row->AffixLevel == Affix
			&& Row->Input1Id == In1 && Row->Input1Count == C1
			&& Row->Input2Id == In2 && Row->Input2Count == C2
			&& Row->GoldCost == Gold && Row->EssenceCost == Essence;
		Check(bOk, FString::Printf(TEXT("Recipes：%s 字段与初值正确"), Id));
	};
	CheckRecipe(TEXT("Recipe_Equip_EmberHead"), TEXT("合成炽焰·头甲"), TEXT("Equipment"), TEXT("Ember_Head"), 10, 2, TEXT("SynthesisShard"), 3, TEXT("TrainingShard"), 2, 150, 0);
	CheckRecipe(TEXT("Recipe_Equip_FrostBoots"), TEXT("合成霜誓·鞋子"), TEXT("Equipment"), TEXT("Frost_Boots"), 12, 2, TEXT("SynthesisShard"), 4, TEXT("TrainingShard"), 3, 180, 10);
	CheckRecipe(TEXT("Recipe_Gem_Frost"), TEXT("合成霜晶"), TEXT("Gem"), TEXT("Gem_Frost"), 0, 0, TEXT("SynthesisShard"), 2, TEXT("Gem_Flame"), 2, 100, 0);
	CheckRecipe(TEXT("Recipe_Gem_Flame"), TEXT("合成炎晶"), TEXT("Gem"), TEXT("Gem_Flame"), 0, 0, TEXT("SynthesisShard"), 2, TEXT("Gem_Frost"), 2, 100, 0);

	{
		int32 ChestRows = 0;
		int32 WorldKillRows = 0;
		const TArray<FName> DropIds = Data->GetRowNamesOf(TEXT("Drops"));
		for (const FName& Id : DropIds)
		{
			if (const FTrainDropRow* Row = Data->FindDrop(Id))
			{
				if (Row->SourceType == TEXT("Chest")) { ++ChestRows; }
				else if (Row->SourceType == TEXT("WorldKill")) { ++WorldKillRows; }
			}
		}
		Check(DropIds.Num() == 15 && ChestRows == 7 && WorldKillRows == 8, FString::Printf(TEXT("Drops：15 行（宝箱 7 + WorldKill 8，实际 %d/%d/%d）"), DropIds.Num(), ChestRows, WorldKillRows));
		const FTrainDropRow* ChestGold = Data->FindDrop(FName(TEXT("Chest_S4_Gold")));
		Check(ChestGold && ChestGold->SourceType == TEXT("Chest") && ChestGold->ItemId == TEXT("Gold") && ChestGold->MinCount == 80 && ChestGold->MaxCount == 120, TEXT("Drops：宝箱既有行 Chest_S4_Gold 不变"));
	}
	auto CheckDrop = [this, Data](const TCHAR* DropId, const TCHAR* SourceId, const TCHAR* ItemType, const TCHAR* ItemId, int32 MinCount, int32 MaxCount, float DropChance)
	{
		const FTrainDropRow* Row = Data->FindDrop(FName(DropId));
		const bool bOk = Row
			&& Row->SourceType == TEXT("WorldKill")
			&& Row->SourceId == SourceId
			&& Row->ItemType == ItemType
			&& Row->ItemId == ItemId
			&& Row->MinCount == MinCount && Row->MaxCount == MaxCount
			&& NearF(Row->DropChance, DropChance, 0.001f)
			&& Row->Weight > 0.f;
		Check(bOk, FString::Printf(TEXT("Drops：%s 字段正确"), DropId));
	};
	CheckDrop(TEXT("WorldKill_Melee_Gold"), TEXT("Mob_Melee"), TEXT("Currency"), TEXT("Gold"), 8, 14, 1.0f);
	CheckDrop(TEXT("WorldKill_Melee_TrainingShard"), TEXT("Mob_Melee"), TEXT("Material"), TEXT("TrainingShard"), 1, 1, 0.6f);
	CheckDrop(TEXT("WorldKill_Ranged_Gold"), TEXT("Mob_Ranged"), TEXT("Currency"), TEXT("Gold"), 6, 10, 1.0f);
	CheckDrop(TEXT("WorldKill_Ranged_EssenceShard"), TEXT("Mob_Ranged"), TEXT("Material"), TEXT("EssenceShard"), 1, 1, 0.25f);
	CheckDrop(TEXT("WorldKill_Ranged_Gem"), TEXT("Mob_Ranged"), TEXT("Gem"), TEXT("SetGem"), 1, 1, 0.08f);
	CheckDrop(TEXT("WorldKill_Charge_Gold"), TEXT("Mob_Charge"), TEXT("Currency"), TEXT("Gold"), 12, 18, 1.0f);
	CheckDrop(TEXT("WorldKill_Charge_TrainingShard"), TEXT("Mob_Charge"), TEXT("Material"), TEXT("TrainingShard"), 1, 2, 0.8f);
	CheckDrop(TEXT("WorldKill_Charge_EssenceShard"), TEXT("Mob_Charge"), TEXT("Material"), TEXT("EssenceShard"), 1, 1, 0.10f);

	// ===== 负向注入校验 =====
	const FString SourceDir = UTrainGameData::GetTablesDirectory();
	const FString TempDir = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Tools/S6TestData"));
	Check(RestoreTempTables(SourceDir, TempDir), TEXT("负向校验：19 表复制到临时目录"));
	if (Data->IsDataValid())
	{
		// Recipes
		AppendExpectFail(Data, SourceDir, TempDir, TEXT("Recipes"), TEXT("Recipe_Gem_Frost,合成霜晶,Gem,Gem_Frost,1,0,0,SynthesisShard,2,Gem_Flame,2,100,0,炎晶与合成材料合成霜晶"), TEXT("存在重复 ID"), TEXT("Recipes 重复 RecipeId"));
		ReplaceExpectFail(Data, SourceDir, TempDir, TEXT("Recipes"), TEXT("Recipe_Gem_Flame,"), TEXT("Recipe_Gem_Flame_X,"), TEXT("Recipes 缺少必需行 Recipe_Gem_Flame"), TEXT("Recipes 缺少必需行"));
		ReplaceExpectFail(Data, SourceDir, TempDir, TEXT("Recipes"), TEXT("Recipe_Gem_Frost,合成霜晶,Gem,Gem_Frost,"), TEXT("Recipe_Gem_Frost,,Gem,Gem_Frost,"), TEXT("DisplayName 不能为空"), TEXT("Recipes 空 DisplayName"));
		ReplaceExpectFail(Data, SourceDir, TempDir, TEXT("Recipes"), TEXT("Recipe_Gem_Frost,合成霜晶,Gem,Gem_Frost,"), TEXT("Recipe_Gem_Frost,合成霜晶,BadKind,Gem_Frost,"), TEXT("OutputKind 必须为 Equipment 或 Gem"), TEXT("Recipes 未知 OutputKind"));
		ReplaceExpectFail(Data, SourceDir, TempDir, TEXT("Recipes"), TEXT("Recipe_Equip_EmberHead,合成炽焰·头甲,Equipment,Ember_Head,"), TEXT("Recipe_Equip_EmberHead,合成炽焰·头甲,Equipment,Ember_NoSuch,"), TEXT("OutputId 引用了不存在的装备"), TEXT("Recipes 未知装备 OutputId"));
		ReplaceExpectFail(Data, SourceDir, TempDir, TEXT("Recipes"), TEXT("Recipe_Gem_Frost,合成霜晶,Gem,Gem_Frost,"), TEXT("Recipe_Gem_Frost,合成霜晶,Gem,Gem_NoSuch,"), TEXT("OutputId 引用了不存在的宝石"), TEXT("Recipes 未知宝石 OutputId"));
		ReplaceExpectFail(Data, SourceDir, TempDir, TEXT("Recipes"), TEXT("Recipe_Equip_EmberHead,合成炽焰·头甲,Equipment,Ember_Head,1,10,2,"), TEXT("Recipe_Equip_EmberHead,合成炽焰·头甲,Equipment,Ember_Head,1,0,2,"), TEXT("装备配方 GloryLevel 必须 > 0 且 AffixLevel 必须为 1..3"), TEXT("Recipes 装备配方 GloryLevel 非法"));
		ReplaceExpectFail(Data, SourceDir, TempDir, TEXT("Recipes"), TEXT("Recipe_Equip_EmberHead,合成炽焰·头甲,Equipment,Ember_Head,1,10,2,"), TEXT("Recipe_Equip_EmberHead,合成炽焰·头甲,Equipment,Ember_Head,1,10,4,"), TEXT("装备配方 GloryLevel 必须 > 0 且 AffixLevel 必须为 1..3"), TEXT("Recipes 装备配方 AffixLevel 非法"));
		ReplaceExpectFail(Data, SourceDir, TempDir, TEXT("Recipes"), TEXT("Recipe_Gem_Frost,合成霜晶,Gem,Gem_Frost,1,0,0,"), TEXT("Recipe_Gem_Frost,合成霜晶,Gem,Gem_Frost,1,1,0,"), TEXT("宝石配方 GloryLevel 必须为 0 且 AffixLevel 必须为 0"), TEXT("Recipes 宝石配方 GloryLevel 非法"));
		ReplaceExpectFail(Data, SourceDir, TempDir, TEXT("Recipes"), TEXT("Recipe_Gem_Frost,合成霜晶,Gem,Gem_Frost,1,0,0,"), TEXT("Recipe_Gem_Frost,合成霜晶,Gem,Gem_Frost,2,0,0,"), TEXT("OutputCount 必须为 1"), TEXT("Recipes OutputCount 非法"));
		ReplaceExpectFail(Data, SourceDir, TempDir, TEXT("Recipes"), TEXT("Recipe_Gem_Frost,合成霜晶,Gem,Gem_Frost,1,0,0,SynthesisShard,2,Gem_Flame,2,"), TEXT("Recipe_Gem_Frost,合成霜晶,Gem,Gem_Frost,1,0,0,Ember_Head,2,Gem_Flame,2,"), TEXT("Input1Id 必须为材料或宝石"), TEXT("Recipes 输入为未知材料/装备"));
		ReplaceExpectFail(Data, SourceDir, TempDir, TEXT("Recipes"), TEXT("SynthesisShard,2,Gem_Flame,2,"), TEXT("SynthesisShard,0,Gem_Flame,2,"), TEXT("Input1Count 必须大于 0"), TEXT("Recipes Input1Count<=0"));
		ReplaceExpectFail(Data, SourceDir, TempDir, TEXT("Recipes"), TEXT("SynthesisShard,2,Gem_Flame,2,"), TEXT("SynthesisShard,2,Gem_Flame,0,"), TEXT("Input2Count 必须大于 0"), TEXT("Recipes Input2Count<=0"));
		ReplaceExpectFail(Data, SourceDir, TempDir, TEXT("Recipes"), TEXT("SynthesisShard,2,Gem_Flame,2,"), TEXT("SynthesisShard,2,,2,"), TEXT("Input2Id 为空时 Input2Count 必须为 0"), TEXT("Recipes 空 Input2Id 有数量"));
		ReplaceExpectFail(Data, SourceDir, TempDir, TEXT("Recipes"), TEXT("SynthesisShard,2,Gem_Flame,2,100,0,"), TEXT("SynthesisShard,2,Gem_Flame,2,-1,0,"), TEXT("GoldCost/EssenceCost 不能为负"), TEXT("Recipes 负费用"));
		// Drops
		ReplaceExpectFail(Data, SourceDir, TempDir, TEXT("Drops"), TEXT("WorldKill_Melee_Gold,WorldKill,Mob_Melee,"), TEXT("WorldKill_Melee_Gold,Mystery,Mob_Melee,"), TEXT("SourceType 不受支持"), TEXT("Drops 未知 SourceType"));
		ReplaceExpectFail(Data, SourceDir, TempDir, TEXT("Drops"), TEXT("WorldKill_Melee_Gold,WorldKill,Mob_Melee,"), TEXT("WorldKill_Melee_Gold,WorldKill,TrainingDummy,"), TEXT("WorldKill SourceId 不存在或不支持掉落"), TEXT("Drops WorldKill 来源为 TrainingDummy"));
		ReplaceExpectFail(Data, SourceDir, TempDir, TEXT("Drops"), TEXT("WorldKill_Ranged_Gold,WorldKill,Mob_Ranged,"), TEXT("WorldKill_Ranged_Gold,WorldKill,Mob,"), TEXT("WorldKill SourceId 不存在或不支持掉落"), TEXT("Drops WorldKill 来源为 Mob 占位行"));
		ReplaceExpectFail(Data, SourceDir, TempDir, TEXT("Drops"), TEXT("WorldKill_Ranged_Gold,WorldKill,Mob_Ranged,"), TEXT("WorldKill_Ranged_Gold,WorldKill,NoSuchEnemy,"), TEXT("WorldKill SourceId 不存在或不支持掉落"), TEXT("Drops WorldKill 来源不存在"));
		ReplaceExpectFail(Data, SourceDir, TempDir, TEXT("Drops"), TEXT("WorldKill_Ranged_Gold,WorldKill,Mob_Ranged,Currency,Gold,"), TEXT("WorldKill_Ranged_Gold,WorldKill,Mob_Ranged,Currency,Silver,"), TEXT("WorldKill ItemType/ItemId 非法"), TEXT("Drops WorldKill 未知货币"));
		ReplaceExpectFail(Data, SourceDir, TempDir, TEXT("Drops"), TEXT("WorldKill_Ranged_Gold,WorldKill,Mob_Ranged,Currency,Gold,"), TEXT("WorldKill_Ranged_Gold,WorldKill,Mob_Ranged,Treasure,Gold,"), TEXT("WorldKill ItemType/ItemId 非法"), TEXT("Drops WorldKill 未知物品类型"));
		ReplaceExpectFail(Data, SourceDir, TempDir, TEXT("Drops"), TEXT("WorldKill_Charge_Gold,WorldKill,Mob_Charge,Currency,Gold,12,18,1,1.0,"), TEXT("WorldKill_Charge_Gold,WorldKill,Mob_Charge,Currency,Gold,12,18,1,1.5,"), TEXT("DropChance 必须在 [0,1]"), TEXT("Drops DropChance 越界"));
		ReplaceExpectFail(Data, SourceDir, TempDir, TEXT("Drops"), TEXT("WorldKill_Melee_Gold,WorldKill,Mob_Melee,Currency,Gold,8,14,"), TEXT("WorldKill_Melee_Gold,WorldKill,Mob_Melee,Currency,Gold,0,14,"), TEXT("MinCount/MaxCount 非法"), TEXT("Drops MinCount=0"));
		ReplaceExpectFail(Data, SourceDir, TempDir, TEXT("Drops"), TEXT("WorldKill_Melee_Gold,WorldKill,Mob_Melee,Currency,Gold,8,14,"), TEXT("WorldKill_Melee_Gold,WorldKill,Mob_Melee,Currency,Gold,14,8,"), TEXT("MinCount/MaxCount 非法"), TEXT("Drops MinCount>MaxCount"));
		ReplaceExpectFail(Data, SourceDir, TempDir, TEXT("Drops"), TEXT("WorldKill_Melee_Gold,WorldKill,Mob_Melee,Currency,Gold,8,14,1,1.0,"), TEXT("WorldKill_Melee_Gold,WorldKill,Mob_Melee,Currency,Gold,8,14,0,1.0,"), TEXT("Weight 必须大于 0"), TEXT("Drops Weight<=0"));
		ReplaceExpectFail(Data, SourceDir, TempDir, TEXT("Drops"), TEXT("Chest_S4_Equip1,Chest,Dungeon_S4,"), TEXT("Chest_S4_Equip1,Chest,NoSuchDungeon,"), TEXT("宝箱 SourceId 引用了不存在的副本"), TEXT("Drops 宝箱既有规则不回归"));
	}
	const bool bReloaded = Data->Reload();
	Check(bReloaded && Data->IsDataValid() && Data->GetLoadErrors().Num() == 0 && Data->GetTotalRowCount() == 98, FString::Printf(TEXT("负向校验后恢复默认表：加载通过 98 行 0 错误（实际行 %d 错 %d）"), Data->GetTotalRowCount(), Data->GetLoadErrors().Num()));
	IFileManager::Get().DeleteDirectory(*TempDir, false, true);
}

void UTrainS6TestSubsystem::RunSynthesizeChecks(UWorld* World, ATrainPlayerController* PC, ATrainPlayerState* PS)
{
	UTrainProfileSubsystem* Prof = GetProfile();
	UTrainGameData* Data = GetData(World);
	if (!Prof || !Data)
	{
		Check(false, TEXT("合成检查：档案或数据表不可用"));
		Finish();
		return;
	}
	FTrainProfileData& D = Prof->GetMutableData();
	FString Msg;
	FString Reason;

	auto SetRes = [&D](int32 Shard, int32 TrainShard, int32 EssShard, int32 Gold, int32 Essence)
	{
		D.Bag.Reset();
		D.Materials.Reset();
		D.Currencies.Gold = Gold;
		D.Currencies.Essence = Essence;
		if (Shard > 0) { D.Materials.Add(TEXT("SynthesisShard"), Shard); }
		if (TrainShard > 0) { D.Materials.Add(TEXT("TrainingShard"), TrainShard); }
		if (EssShard > 0) { D.Materials.Add(TEXT("EssenceShard"), EssShard); }
	};
	auto AddGem = [&D, Data](const TCHAR* GemId, int32 Count)
	{
		TArray<FString> UsedIds;
		CollectUsedIds(D, UsedIds);
		for (int32 i = 0; i < Count; ++i)
		{
			D.Bag.Add(TrainGrowth::MakeGemInstance(Data, GemId, UsedIds));
		}
	};
	auto ExpectFail = [this](const FString& Label, bool bResult, const FString& InMsg, const TCHAR* MustContain)
	{
		Check(!bResult && InMsg.Contains(MustContain), FString::Printf(TEXT("%s：拒绝且提示含「%s」（结果=%s，消息=%s）"), *Label, MustContain, bResult ? TEXT("true") : TEXT("false"), *InMsg));
	};
	auto ExpectOk = [this](const FString& Label, bool bResult, const FString& InMsg, const TCHAR* MustContain)
	{
		Check(bResult && InMsg.Contains(MustContain), FString::Printf(TEXT("%s：成功且提示含「%s」（结果=%s，消息=%s）"), *Label, MustContain, bResult ? TEXT("true") : TEXT("false"), *InMsg));
	};

	Check(TrainGrowth::IsKnownGrowthOp(TEXT("Synthesize")), TEXT("合成：IsKnownGrowthOp(Synthesize)==true"));

	// 未知配方
	SetRes(0, 0, 0, 300, 300);
	{
		const FTrainProfileData Backup = D;
		Check(!DoOp(TEXT("Synthesize"), 0, TEXT("NoSuchRecipe"), Msg), TEXT("合成：未知配方被拒绝"));
		Check(Msg.Contains(TEXT("配方不存在")), FString::Printf(TEXT("合成：未知配方提示「配方不存在」（%s）"), *Msg));
		Check(SameProfileData(D, Backup), TEXT("合成：未知配方不改数据"));
	}
	// 错误路径：材料不足 / 金币不足 / 精华不足 且不改数据
	SetRes(0, 0, 0, 300, 250);
	{
		const FTrainProfileData Backup = D;
		const bool bOk = DoOp(TEXT("Synthesize"), 0, TEXT("Recipe_Equip_EmberHead"), Msg);
		ExpectFail(TEXT("合成 EmberHead 材料不足（合成材料 0/3）"), bOk, Msg, TEXT("材料不足：合成材料 0/3"));
		Check(SameProfileData(D, Backup), TEXT("合成 EmberHead 材料不足：不扣除任何资源"));
	}
	SetRes(3, 1, 0, 200, 100);
	{
		const FTrainProfileData Backup = D;
		const bool bOk = DoOp(TEXT("Synthesize"), 0, TEXT("Recipe_Equip_EmberHead"), Msg);
		ExpectFail(TEXT("合成 EmberHead 材料不足（训练碎片 1/2）"), bOk, Msg, TEXT("材料不足：训练碎片 1/2"));
		Check(SameProfileData(D, Backup), TEXT("合成 EmberHead 训练碎片不足：不扣除任何资源"));
	}
	SetRes(3, 2, 0, 149, 100);
	{
		const FTrainProfileData Backup = D;
		const bool bOk = DoOp(TEXT("Synthesize"), 0, TEXT("Recipe_Equip_EmberHead"), Msg);
		ExpectFail(TEXT("合成 EmberHead 金币不足（需要 150，当前 149）"), bOk, Msg, TEXT("金币不足（需要 150，当前 149）"));
		Check(SameProfileData(D, Backup), TEXT("合成 EmberHead 金币不足：不扣除任何资源"));
	}
	SetRes(4, 3, 0, 180, 9);
	{
		const FTrainProfileData Backup = D;
		const bool bOk = DoOp(TEXT("Synthesize"), 0, TEXT("Recipe_Equip_FrostBoots"), Msg);
		ExpectFail(TEXT("合成 FrostBoots 精华不足（需要 10，当前 9）"), bOk, Msg, TEXT("精华不足（需要 10，当前 9）"));
		Check(SameProfileData(D, Backup), TEXT("合成 FrostBoots 精华不足：不扣除任何资源"));
	}
	SetRes(2, 0, 0, 100, 0);
	{
		const FTrainProfileData Backup = D;
		const bool bOk = DoOp(TEXT("Synthesize"), 0, TEXT("Recipe_Gem_Frost"), Msg);
		ExpectFail(TEXT("合成 Gem_Frost 宝石输入不足（炎晶 0/2）"), bOk, Msg, TEXT("材料不足：炎晶 0/2"));
		Check(SameProfileData(D, Backup), TEXT("合成 Gem_Frost 炎晶不足：不扣除任何资源"));
	}
	SetRes(2, 0, 0, 100, 0);
	AddGem(TEXT("Gem_Flame"), 1);
	{
		const FTrainProfileData Backup = D;
		const bool bOk = DoOp(TEXT("Synthesize"), 0, TEXT("Recipe_Gem_Frost"), Msg);
		ExpectFail(TEXT("合成 Gem_Frost 宝石输入不足（炎晶 1/2）"), bOk, Msg, TEXT("材料不足：炎晶 1/2"));
		Check(SameProfileData(D, Backup), TEXT("合成 Gem_Frost 炎晶 1/2：不扣除任何资源"));
	}
	SetRes(2, 0, 0, 99, 0);
	AddGem(TEXT("Gem_Flame"), 2);
	{
		const FTrainProfileData Backup = D;
		const bool bOk = DoOp(TEXT("Synthesize"), 0, TEXT("Recipe_Gem_Frost"), Msg);
		ExpectFail(TEXT("合成 Gem_Frost 金币不足（需要 100，当前 99）"), bOk, Msg, TEXT("金币不足（需要 100，当前 99）"));
		Check(SameProfileData(D, Backup), TEXT("合成 Gem_Frost 金币不足：不扣除任何资源"));
	}
	// CanSynthesize 与 Execute 判定一致
	SetRes(0, 0, 0, 0, 0);
	Check(!TrainGrowth::CanSynthesize(D, Data, TEXT("Recipe_Gem_Frost"), Reason) && Reason.Contains(TEXT("材料不足：合成材料 0/2")), FString::Printf(TEXT("CanSynthesize：材料不足原因一致（%s）"), *Reason));
	Check(!TrainGrowth::CanSynthesize(D, Data, TEXT("NoSuchRecipe"), Reason) && Reason.Contains(TEXT("配方不存在")), FString::Printf(TEXT("CanSynthesize：未知配方原因一致（%s）"), *Reason));

	// 成功：宝石配方 Recipe_Gem_Frost
	SetRes(5, 1, 0, 250, 10);
	AddGem(TEXT("Gem_Flame"), 3);
	{
		const FTrainProfileData Backup = D;
		const int32 GloryBefore = D.Glory.Current;
		const int32 HighestBefore = D.Glory.Highest;
		Reason.Reset();
		Check(TrainGrowth::CanSynthesize(D, Data, TEXT("Recipe_Gem_Frost"), Reason) && Reason.IsEmpty(), FString::Printf(TEXT("CanSynthesize：材料/货币充足时返回 true（%s）"), *Reason));
		const bool bOk = DoOp(TEXT("Synthesize"), 0, TEXT("Recipe_Gem_Frost"), Msg);
		ExpectOk(TEXT("合成 Recipe_Gem_Frost"), bOk, Msg, TEXT("已合成「霜晶」"));
		Check(D.Materials.FindRef(TEXT("SynthesisShard")) == 3, FString::Printf(TEXT("合成 Gem_Frost：合成材料 5→3（实际 %d）"), D.Materials.FindRef(TEXT("SynthesisShard"))));
		Check(CountBagKind(D.Bag, TEXT("Gem"), TEXT("Gem_Flame")) == 1, FString::Printf(TEXT("合成 Gem_Frost：炎晶 3→1（实际 %d）"), CountBagKind(D.Bag, TEXT("Gem"), TEXT("Gem_Flame"))));
		Check(CountBagKind(D.Bag, TEXT("Gem"), TEXT("Gem_Frost")) == 1 && D.Bag.Num() == Backup.Bag.Num() - 1, FString::Printf(TEXT("合成 Gem_Frost：新增霜晶 1 颗入包（背包 %d→%d）"), Backup.Bag.Num(), D.Bag.Num()));
		Check(D.Currencies.Gold == 150 && D.Currencies.Essence == 10, FString::Printf(TEXT("合成 Gem_Frost：扣金币 100、精华 0（实际 金币 %d、精华 %d）"), D.Currencies.Gold, D.Currencies.Essence));
		Check(D.Bag.Last().IsKind(TEXT("Gem")) && D.Bag.Last().DefinitionId == TEXT("Gem_Frost") && !D.Bag.Last().InstanceId.IsEmpty() && D.Glory.Current == GloryBefore && D.Glory.Highest == HighestBefore, TEXT("合成 Gem_Frost：产物为宝石实例且不改变荣耀装等"));
		Check(D.Mailbox.Num() == Backup.Mailbox.Num() && D.ProcessedRewardIds == Backup.ProcessedRewardIds, TEXT("合成 Gem_Frost：不写 ProcessedRewardIds、不产生邮件"));
	}
	// 成功：装备配方 Recipe_Equip_EmberHead + 持久化校验
	SetRes(3, 2, 0, 200, 10);
	{
		const FTrainProfileData Backup = D;
		const int32 GloryBefore = D.Glory.Current;
		const int32 HighestBefore = D.Glory.Highest;
		const bool bOk = DoOp(TEXT("Synthesize"), 0, TEXT("Recipe_Equip_EmberHead"), Msg);
		ExpectOk(TEXT("合成 Recipe_Equip_EmberHead"), bOk, Msg, TEXT("已合成「炽焰·头甲（荣耀装等 10）」"));
		const FTrainProfileItem& Product = D.Bag.Last();
		Check(D.Bag.Num() == Backup.Bag.Num() + 1, FString::Printf(TEXT("合成 EmberHead：产物入背包（%d→%d）"), Backup.Bag.Num(), D.Bag.Num()));
		Check(Product.IsKind(TEXT("Equipment")) && Product.DefinitionId == TEXT("Ember_Head") && Product.GloryLevel == 10 && Product.AffixLevel == 2 && NearF(Product.AffixValue, TrainGrowth::ComputeAffixValue(Data, TEXT("Ember_Head"), 2)) && Product.Gem.IsEmpty() && !Product.InstanceId.IsEmpty(), TEXT("合成 EmberHead：装备字段完整（定义/荣耀10/词条2/插值/Gem 空/实例 ID）"));
		Check(D.Materials.FindRef(TEXT("SynthesisShard")) == 0 && D.Materials.FindRef(TEXT("TrainingShard")) == 0 && D.Currencies.Gold == 50 && D.Currencies.Essence == 10, FString::Printf(TEXT("合成 EmberHead：扣除合成材料 3、训练碎片 2、金币 150（剩余 金币 %d、精华 %d）"), D.Currencies.Gold, D.Currencies.Essence));
		Check(D.Glory.Current == GloryBefore && D.Glory.Highest == HighestBefore, TEXT("合成 EmberHead：不自动装备、不改变当前/历史荣耀装等"));
		const FTrainProfileItem SavedProduct = Product;
		FString ReloadErr;
		Check(Prof->ReloadCurrentFromDisk(ReloadErr), FString::Printf(TEXT("合成 EmberHead：重新读档成功（%s）"), *ReloadErr));
		const int32 FoundIdx = [&D, &SavedProduct]() -> int32
		{
			for (int32 i = 0; i < D.Bag.Num(); ++i)
			{
				if (D.Bag[i].InstanceId == SavedProduct.InstanceId)
				{
					return i;
				}
			}
			return INDEX_NONE;
		}();
		Check(FoundIdx != INDEX_NONE && D.Bag[FoundIdx].DefinitionId == TEXT("Ember_Head") && D.Bag[FoundIdx].GloryLevel == 10 && D.Bag[FoundIdx].AffixLevel == 2 && D.Bag[FoundIdx].Gem.IsEmpty(), TEXT("合成 EmberHead：读档后产物仍在背包且字段一致"));
	}
	// 成功：装备配方 Recipe_Equip_FrostBoots
	SetRes(4, 3, 0, 180, 10);
	{
		const FTrainProfileData Backup = D;
		const bool bOk = DoOp(TEXT("Synthesize"), 0, TEXT("Recipe_Equip_FrostBoots"), Msg);
		ExpectOk(TEXT("合成 Recipe_Equip_FrostBoots"), bOk, Msg, TEXT("已合成「霜誓·鞋子（荣耀装等 12）」"));
		const FTrainProfileItem& Product = D.Bag.Last();
		Check(D.Bag.Num() == Backup.Bag.Num() + 1 && Product.IsKind(TEXT("Equipment")) && Product.DefinitionId == TEXT("Frost_Boots") && Product.GloryLevel == 12 && Product.AffixLevel == 2 && NearF(Product.AffixValue, TrainGrowth::ComputeAffixValue(Data, TEXT("Frost_Boots"), 2)) && Product.Gem.IsEmpty(), TEXT("合成 FrostBoots：产物字段完整（荣耀12/词条2/插值/Gem 空）"));
		Check(D.Currencies.Gold == 0 && D.Currencies.Essence == 0 && D.Materials.FindRef(TEXT("SynthesisShard")) == 0 && D.Materials.FindRef(TEXT("TrainingShard")) == 0, FString::Printf(TEXT("合成 FrostBoots：扣除 合成材料 4、训练碎片 3、金币 180、精华 10（剩余 %d/%d）"), D.Currencies.Gold, D.Currencies.Essence));
	}
	// 背包满（材料输入）：扣输入后仍满 → 拒绝且不改数据
	SetRes(3, 2, 0, 150, 0);
	{
		TArray<FString> UsedIds;
		CollectUsedIds(D, UsedIds);
		for (int32 i = 0; i < UTrainProfileSubsystem::MaxBagEntries; ++i)
		{
			FTrainProfileItem Filler;
			Filler.Kind = TEXT("Gem");
			Filler.DefinitionId = TEXT("Gem_Flame");
			Filler.InstanceId = FString::Printf(TEXT("S6SynthFill_%04d"), i);
			D.Bag.Add(Filler);
		}
		Check(D.Bag.Num() == 1000, TEXT("合成背包满夹具：背包 1000"));
		const FTrainProfileData Backup = D;
		const bool bOk = DoOp(TEXT("Synthesize"), 0, TEXT("Recipe_Equip_EmberHead"), Msg);
		ExpectFail(TEXT("合成 EmberHead 背包已满（材料输入不空出格位）"), bOk, Msg, TEXT("背包已满，无法合成"));
		Check(SameProfileData(D, Backup), TEXT("合成背包满：整次失败并回滚"));
	}
	// 背包满但含宝石输入：扣除宝石输入后有空位 → 可成功
	SetRes(2, 0, 0, 100, 0);
	{
		TArray<FString> UsedIds;
		CollectUsedIds(D, UsedIds);
		for (int32 i = 0; i < 1000; ++i)
		{
			FTrainProfileItem Filler;
			Filler.Kind = TEXT("Gem");
			Filler.DefinitionId = (i >= 998) ? TEXT("Gem_Flame") : TEXT("Gem_Frost");
			Filler.InstanceId = FString::Printf(TEXT("S6SynthGemFill_%04d"), i);
			D.Bag.Add(Filler);
		}
		const bool bOk = DoOp(TEXT("Synthesize"), 0, TEXT("Recipe_Gem_Frost"), Msg);
		ExpectOk(TEXT("合成 Gem_Frost 背包 1000 含宝石输入（扣除后有空位）"), bOk, Msg, TEXT("已合成「霜晶」"));
		Check(D.Bag.Num() == 999 && D.Bag.Last().IsKind(TEXT("Gem")) && D.Bag.Last().DefinitionId == TEXT("Gem_Frost"), FString::Printf(TEXT("合成 Gem_Frost 满包：扣 2 炎晶加 1 霜晶 → 背包 999 且末项为霜晶（实际 %d）"), D.Bag.Num()));
	}
	// 保存失败回滚（使目标档案路径无法写入：创建同名 tmp 目录）
	SetRes(3, 2, 0, 200, 10);
	{
		const FTrainProfileData Backup = D;
		const FString TmpDir = UTrainProfileSubsystem::GetProfileFilePath(Prof->GetProfileId(), TEXT("tmp"));
		IFileManager::Get().DeleteDirectory(*TmpDir, false, true);
		const bool bDir = IFileManager::Get().MakeDirectory(*TmpDir, true);
		Check(bDir, TEXT("合成保存失败注入：创建 tmp 目录"));
		const bool bOk = DoOp(TEXT("Synthesize"), 0, TEXT("Recipe_Equip_EmberHead"), Msg);
		ExpectFail(TEXT("合成 EmberHead 保存失败回滚"), bOk, Msg, TEXT("存档失败："));
		Check(SameProfileData(D, Backup), TEXT("合成保存失败：数据整体回滚等价于 Backup"));
		IFileManager::Get().DeleteDirectory(*TmpDir, false, true);
	}
	// 结束前恢复一个干净状态并保存
	SetRes(0, 0, 0, 0, 0);
	FString Err;
	Check(Prof->Save(Err), FString::Printf(TEXT("合成检查结束：保存档案（%s）"), *Err));
}

void UTrainS6TestSubsystem::RunDropChecks(UWorld* World, ATrainPlayerController* PC, ATrainPlayerState* PS)
{
	UTrainProfileSubsystem* Prof = GetProfile();
	UTrainGameData* Data = GetData(World);
	if (!Prof || !Data)
	{
		Check(false, TEXT("掉落检查：档案或数据表不可用"));
		Finish();
		return;
	}
	FTrainProfileData& D = Prof->GetMutableData();
	const FString ProfileId = Prof->GetProfileId();
	const FTrainProfileData BaseData = D;
	FString Error;

	auto ResetState = [&D](int32 Gold, int32 Essence, int32 TrainShard, int32 EssShard)
	{
		D.Bag.Reset();
		D.Mailbox.Reset();
		D.Materials.Reset();
		D.Currencies.Gold = Gold;
		D.Currencies.Essence = Essence;
		if (TrainShard > 0) { D.Materials.Add(TEXT("TrainingShard"), TrainShard); }
		if (EssShard > 0) { D.Materials.Add(TEXT("EssenceShard"), EssShard); }
	};
	auto FillBag = [&D](int32 Count)
	{
		D.Bag.Reset();
		for (int32 i = 0; i < Count; ++i)
		{
			FTrainProfileItem Filler;
			Filler.Kind = TEXT("Gem");
			Filler.DefinitionId = TEXT("Gem_Flame");
			Filler.InstanceId = FString::Printf(TEXT("S6Fill_%04d"), i);
			D.Bag.Add(Filler);
		}
	};

	// ===== 掷点：三类小怪分布合法 =====
	{
		FTrainWorldKillReward Reward;
		const bool bRolled = TrainDrop::RollWorldKillReward(World, ProfileId, 10, TEXT("Mob_Melee"), TEXT("S6Test:Roll:Melee:1"), Reward, Error);
		const FTrainDropEntry* Gold = FindEntry(Reward, TEXT("Currency"), TEXT("Gold"));
		const FTrainDropEntry* Shard = FindEntry(Reward, TEXT("Material"), TEXT("TrainingShard"));
		Check(bRolled && Error.IsEmpty() && Reward.ProfileId == ProfileId && Reward.EnemyId == TEXT("Mob_Melee") && Reward.EventId == TEXT("S6Test:Roll:Melee:1"), FString::Printf(TEXT("掷点 Mob_Melee：成功并回填身份字段（%s）"), *Error));
		Check(Gold && Gold->Count >= 8 && Gold->Count <= 14, FString::Printf(TEXT("掷点 Mob_Melee：金币必出且 8..14（实际 %d）"), Gold ? Gold->Count : -1));
		Check(Reward.Entries.Num() == 1 || Reward.Entries.Num() == 2, FString::Printf(TEXT("掷点 Mob_Melee：条目数为 1 或 2（实际 %d）"), Reward.Entries.Num()));
		Check(!Shard || (Shard->Count == 1), TEXT("掷点 Mob_Melee：训练碎片数量=1（若出现）"));
	}
	{
		FTrainWorldKillReward Reward;
		const bool bRolled = TrainDrop::RollWorldKillReward(World, ProfileId, 10, TEXT("Mob_Ranged"), TEXT("S6Test:Roll:Ranged:1"), Reward, Error);
		const FTrainDropEntry* Gold = FindEntry(Reward, TEXT("Currency"), TEXT("Gold"));
		const FTrainDropEntry* EssShard = FindEntry(Reward, TEXT("Material"), TEXT("EssenceShard"));
		const FTrainDropEntry* Gem = FindEntry(Reward, TEXT("Gem"), TEXT("Gem_Frost"));
		const FTrainDropEntry* Gem2 = FindEntry(Reward, TEXT("Gem"), TEXT("Gem_Flame"));
		Check(bRolled && Error.IsEmpty(), FString::Printf(TEXT("掷点 Mob_Ranged：成功（%s）"), *Error));
		Check(Gold && Gold->Count >= 6 && Gold->Count <= 10, FString::Printf(TEXT("掷点 Mob_Ranged：金币必出且 6..10（实际 %d）"), Gold ? Gold->Count : -1));
		Check(!EssShard || EssShard->Count == 1, TEXT("掷点 Mob_Ranged：精华碎片数量=1（若出现）"));
		Check((!Gem && !Gem2) || ((Gem || Gem2) && (Gem ? Gem->Count : Gem2->Count) == 1), TEXT("掷点 Mob_Ranged：宝石数量=1 且为合法宝石定义（若出现）"));
		Check(Reward.Entries.Num() >= 1 && Reward.Entries.Num() <= 3, FString::Printf(TEXT("掷点 Mob_Ranged：条目数 1..3（实际 %d）"), Reward.Entries.Num()));
	}
	{
		FTrainWorldKillReward Reward;
		const bool bRolled = TrainDrop::RollWorldKillReward(World, ProfileId, 10, TEXT("Mob_Charge"), TEXT("S6Test:Roll:Charge:1"), Reward, Error);
		const FTrainDropEntry* Gold = FindEntry(Reward, TEXT("Currency"), TEXT("Gold"));
		const FTrainDropEntry* TrainShard = FindEntry(Reward, TEXT("Material"), TEXT("TrainingShard"));
		const FTrainDropEntry* EssShard = FindEntry(Reward, TEXT("Material"), TEXT("EssenceShard"));
		Check(bRolled && Error.IsEmpty(), FString::Printf(TEXT("掷点 Mob_Charge：成功（%s）"), *Error));
		Check(Gold && Gold->Count >= 12 && Gold->Count <= 18, FString::Printf(TEXT("掷点 Mob_Charge：金币必出且 12..18（实际 %d）"), Gold ? Gold->Count : -1));
		Check(!TrainShard || (TrainShard->Count >= 1 && TrainShard->Count <= 2), TEXT("掷点 Mob_Charge：训练碎片数量 1..2（若出现）"));
		Check(!EssShard || EssShard->Count == 1, TEXT("掷点 Mob_Charge：精华碎片数量=1（若出现）"));
		Check(Reward.Entries.Num() >= 1 && Reward.Entries.Num() <= 3, FString::Printf(TEXT("掷点 Mob_Charge：条目数 1..3（实际 %d）"), Reward.Entries.Num()));
	}
	// 中间概率边界采样（0.08 宝石、0.25 精华碎片）
	{
		int32 GemHits = 0;
		int32 EssHits = 0;
		const int32 Samples = 200;
		for (int32 i = 0; i < Samples; ++i)
		{
			FTrainWorldKillReward Reward;
			if (TrainDrop::RollWorldKillReward(World, ProfileId, 10, TEXT("Mob_Ranged"), FString::Printf(TEXT("S6Test:Roll:Sample:%d"), i), Reward, Error))
			{
				if (FindEntry(Reward, TEXT("Gem"), TEXT("Gem_Frost")) || FindEntry(Reward, TEXT("Gem"), TEXT("Gem_Flame"))) { ++GemHits; }
				if (FindEntry(Reward, TEXT("Material"), TEXT("EssenceShard"))) { ++EssHits; }
			}
		}
		Check(GemHits > 0 && GemHits < Samples, FString::Printf(TEXT("掷点采样 %d 次：0.08 宝石既有命中也有未命中（命中 %d）"), Samples, GemHits));
		Check(EssHits > 0 && EssHits < Samples, FString::Printf(TEXT("掷点采样 %d 次：0.25 精华碎片既有命中也有未命中（命中 %d）"), Samples, EssHits));
	}
	// 不产出目标：训练假人、Mob 占位行、不存在敌人
	{
		FTrainWorldKillReward Reward;
		const bool bDummy = TrainDrop::RollWorldKillReward(World, ProfileId, 10, TEXT("TrainingDummy"), TEXT("S6Test:Roll:Bad:1"), Reward, Error);
		Check(!bDummy && Error.Contains(TEXT("该敌人不掉落")), FString::Printf(TEXT("掷点 TrainingDummy：拒绝「该敌人不掉落」（%s）"), *Error));
		Error.Reset();
		const bool bMob = TrainDrop::RollWorldKillReward(World, ProfileId, 10, TEXT("Mob"), TEXT("S6Test:Roll:Bad:2"), Reward, Error);
		Check(!bMob && Error.Contains(TEXT("该敌人不掉落")), FString::Printf(TEXT("掷点 Mob 占位行：拒绝「该敌人不掉落」（%s）"), *Error));
		Error.Reset();
		const bool bNo = TrainDrop::RollWorldKillReward(World, ProfileId, 10, TEXT("NoSuchEnemy"), TEXT("S6Test:Roll:Bad:3"), Reward, Error);
		Check(!bNo && Error.Contains(TEXT("该敌人不掉落")), FString::Printf(TEXT("掷点不存在敌人：拒绝「该敌人不掉落」（%s）"), *Error));
	}

	// ===== 应用：正常入档 =====
	ResetState(10, 5, 2, 0);
	{
		const FTrainProfileData Backup = D;
		FTrainWorldKillReward Reward;
		Reward.ProfileId = ProfileId;
		Reward.EnemyId = TEXT("Mob_Ranged");
		Reward.EventId = TEXT("S6Test:Apply:Basic:1");
		auto AddE = [&Reward](const TCHAR* Type, const TCHAR* Id, int32 Count, int32 Glory, int32 Affix, float AffixValue)
		{
			FTrainDropEntry E;
			E.ItemType = Type;
			E.ItemId = Id;
			E.Count = Count;
			E.GloryLevel = Glory;
			E.AffixLevel = Affix;
			E.AffixValue = AffixValue;
			Reward.Entries.Add(E);
		};
		AddE(TEXT("Currency"), TEXT("Gold"), 10, 0, 0, 0.f);
		AddE(TEXT("Currency"), TEXT("Essence"), 3, 0, 0, 0.f);
		AddE(TEXT("Material"), TEXT("TrainingShard"), 1, 0, 0, 0.f);
		AddE(TEXT("Gem"), TEXT("Gem_Frost"), 1, 0, 0, 0.f);
		AddE(TEXT("Equipment"), TEXT("Ember_Head"), 1, 10, 2, 0.f);
		FString Msg;
		const bool bOk = TrainDrop::ApplyWorldKillRewardToLocalProfile(World, Reward, Msg);
		Check(bOk, FString::Printf(TEXT("应用 Drop 基本：成功（%s）"), *Msg));
		Check(D.Currencies.Gold == 20 && D.Currencies.Essence == 8 && D.Materials.FindRef(TEXT("TrainingShard")) == 3, FString::Printf(TEXT("应用 Drop 基本：货币/材料入账正确（金币 %d、精华 %d、训练碎片 %d）"), D.Currencies.Gold, D.Currencies.Essence, D.Materials.FindRef(TEXT("TrainingShard"))));
		Check(D.Bag.Num() == Backup.Bag.Num() + 2, FString::Printf(TEXT("应用 Drop 基本：装备与宝石入包（+2）")));
		Check(Msg.Contains(TEXT("获得 金币 ×10")) && Msg.Contains(TEXT("获得 精华 ×3")) && Msg.Contains(TEXT("获得 训练碎片 ×1")) && Msg.Contains(TEXT("获得 霜晶 ×1")) && Msg.Contains(TEXT("获得 炽焰·头甲（荣耀装等 10）")), FString::Printf(TEXT("应用 Drop 基本：逐条获得提示正确（%s）"), *Msg));
		Check(D.ProcessedRewardIds.Contains(TEXT("S6Test:Apply:Basic:1")), TEXT("应用 Drop 基本：事件 ID 写入 ProcessedRewardIds"));
		bool bEquipOk = false;
		bool bGemOk = false;
		for (int32 i = Backup.Bag.Num(); i < D.Bag.Num(); ++i)
		{
			const FTrainProfileItem& Item = D.Bag[i];
			if (Item.IsKind(TEXT("Equipment")) && Item.DefinitionId == TEXT("Ember_Head") && Item.GloryLevel == 10 && Item.AffixLevel == 2 && NearF(Item.AffixValue, TrainGrowth::ComputeAffixValue(Data, TEXT("Ember_Head"), 2)) && Item.Gem.IsEmpty() && !Item.InstanceId.IsEmpty())
			{
				bEquipOk = true;
			}
			if (Item.IsKind(TEXT("Gem")) && Item.DefinitionId == TEXT("Gem_Frost") && !Item.InstanceId.IsEmpty())
			{
				bGemOk = true;
			}
		}
		Check(bEquipOk && bGemOk, TEXT("应用 Drop 基本：装备/宝石实例字段完整（插值回退、Gem 空、实例 ID 非空）"));

		// 幂等：同一奖励重复应用
		const FTrainProfileData AfterFirst = D;
		FString RepeatMsg;
		const bool bRepeat = TrainDrop::ApplyWorldKillRewardToLocalProfile(World, Reward, RepeatMsg);
		Check(bRepeat && SameProfileData(D, AfterFirst) && RepeatMsg.IsEmpty(), TEXT("应用 Drop：重复事件 ID 不重复发放且不改数据"));
	}
	// 应用：错误路径
	ResetState(10, 5, 2, 0);
	{
		auto MakeBase = [ProfileId]()
		{
			FTrainWorldKillReward R;
			R.ProfileId = ProfileId;
			R.EnemyId = TEXT("Mob_Melee");
			return R;
		};
		auto AddGold = [](FTrainWorldKillReward& R, int32 Count)
		{
			FTrainDropEntry E;
			E.ItemType = TEXT("Currency");
			E.ItemId = TEXT("Gold");
			E.Count = Count;
			R.Entries.Add(E);
		};
		FString Msg;
		const FTrainProfileData Backup = D;
		{
			FTrainWorldKillReward R = MakeBase();
			R.EventId = TEXT("");
			AddGold(R, 5);
			const bool bOk = TrainDrop::ApplyWorldKillRewardToLocalProfile(World, R, Msg);
			Check(!bOk && Msg.Contains(TEXT("掉落失败：事件 ID 为空")) && SameProfileData(D, Backup), FString::Printf(TEXT("应用 Drop 空事件 ID：拒绝且不改数据（%s）"), *Msg));
		}
		{
			FTrainWorldKillReward R = MakeBase();
			R.ProfileId = TEXT("OtherProfile");
			R.EventId = TEXT("S6Test:Apply:Wrong:1");
			AddGold(R, 5);
			const bool bOk = TrainDrop::ApplyWorldKillRewardToLocalProfile(World, R, Msg);
			Check(!bOk && Msg.Contains(TEXT("奖励归属与本地档案不一致")) && SameProfileData(D, Backup), FString::Printf(TEXT("应用 Drop 归属不一致：拒绝且不改数据（%s）"), *Msg));
		}
		{
			FTrainWorldKillReward R = MakeBase();
			R.EventId = TEXT("S6Test:Apply:BadCur:1");
			FTrainDropEntry E;
			E.ItemType = TEXT("Currency");
			E.ItemId = TEXT("Silver");
			E.Count = 1;
			R.Entries.Add(E);
			const bool bOk = TrainDrop::ApplyWorldKillRewardToLocalProfile(World, R, Msg);
			Check(!bOk && Msg.Contains(TEXT("未知货币类型")) && SameProfileData(D, Backup), FString::Printf(TEXT("应用 Drop 未知货币：拒绝且不改数据（%s）"), *Msg));
		}
		{
			FTrainWorldKillReward R = MakeBase();
			R.EventId = TEXT("S6Test:Apply:BadQty:1");
			AddGold(R, 0);
			const bool bOk = TrainDrop::ApplyWorldKillRewardToLocalProfile(World, R, Msg);
			Check(!bOk && Msg.Contains(TEXT("掉落数量无效")) && SameProfileData(D, Backup), FString::Printf(TEXT("应用 Drop 无效数量：拒绝且不改数据（%s）"), *Msg));
		}
		{
			FTrainWorldKillReward R = MakeBase();
			R.EventId = TEXT("S6Test:Apply:BadEquip:1");
			FTrainDropEntry E;
			E.ItemType = TEXT("Equipment");
			E.ItemId = TEXT("NoSuchEquipment");
			E.Count = 1;
			E.GloryLevel = 10;
			E.AffixLevel = 2;
			R.Entries.Add(E);
			const bool bOk = TrainDrop::ApplyWorldKillRewardToLocalProfile(World, R, Msg);
			Check(!bOk && Msg.Contains(TEXT("装备定义不存在")) && SameProfileData(D, Backup), FString::Printf(TEXT("应用 Drop 未知装备：拒绝且不改数据（%s）"), *Msg));
		}
	}
	// 应用：铭文条目
	ResetState(0, 0, 0, 0);
	{
		FTrainWorldKillReward R;
		R.ProfileId = ProfileId;
		R.EnemyId = TEXT("Mob_Ranged");
		R.EventId = TEXT("S6Test:Apply:Rune:1");
		FTrainDropEntry E;
		E.ItemType = TEXT("Rune");
		E.ItemId = TEXT("Rune_Attack");
		E.Count = 2;
		R.Entries.Add(E);
		FString Msg;
		const bool bOk = TrainDrop::ApplyWorldKillRewardToLocalProfile(World, R, Msg);
		Check(bOk && CountBagKind(D.Bag, TEXT("Rune"), TEXT("Rune_Attack")) == 2, FString::Printf(TEXT("应用 Drop 铭文条目：入包 2 件（%s）"), *Msg));
		Check(Msg.Contains(TrainGrowth::GetRuneDisplayName(Data, TEXT("Rune_Attack"))) && Msg.Contains(TEXT("×2")), FString::Printf(TEXT("应用 Drop 铭文条目：提示含铭文显示名 ×2（%s）"), *Msg));
	}

	// ===== 应用：背包满溢出邮件 =====
	ResetState(0, 0, 0, 0);
	{
		FillBag(1000);
		FTrainWorldKillReward R;
		R.ProfileId = ProfileId;
		R.EnemyId = TEXT("Mob_Melee");
		R.EventId = TEXT("S6Test:Apply:Overflow:1");
		auto AddE = [&R](const TCHAR* Type, const TCHAR* Id, int32 Count, int32 Glory, int32 Affix)
		{
			FTrainDropEntry E;
			E.ItemType = Type;
			E.ItemId = Id;
			E.Count = Count;
			E.GloryLevel = Glory;
			E.AffixLevel = Affix;
			R.Entries.Add(E);
		};
		AddE(TEXT("Currency"), TEXT("Gold"), 10, 0, 0);
		AddE(TEXT("Currency"), TEXT("Essence"), 5, 0, 0);
		AddE(TEXT("Material"), TEXT("EssenceShard"), 2, 0, 0);
		AddE(TEXT("Equipment"), TEXT("Ember_Head"), 1, 10, 2);
		AddE(TEXT("Gem"), TEXT("Gem_Frost"), 1, 0, 0);
		FString Msg;
		const bool bOk = TrainDrop::ApplyWorldKillRewardToLocalProfile(World, R, Msg);
		Check(bOk, FString::Printf(TEXT("应用 Drop 溢出：成功（%s）"), *Msg));
		Check(D.Bag.Num() == 1000 && D.Mailbox.Num() == 1, FString::Printf(TEXT("应用 Drop 溢出：背包仍 1000、邮件 1 封（实际 %d/%d）"), D.Bag.Num(), D.Mailbox.Num()));
		Check(D.Currencies.Gold == 10 && D.Currencies.Essence == 5 && D.Materials.FindRef(TEXT("EssenceShard")) == 2, FString::Printf(TEXT("应用 Drop 溢出：货币/材料直接入账（金币 %d、精华 %d、精华碎片 %d）"), D.Currencies.Gold, D.Currencies.Essence, D.Materials.FindRef(TEXT("EssenceShard"))));
		Check(Msg.Contains(TEXT("获得 金币 ×10")) && Msg.Contains(TEXT("获得 精华 ×5")) && Msg.Contains(TEXT("获得 精华碎片 ×2")) && Msg.Contains(TEXT("获得 炽焰·头甲（荣耀装等 10）")) && Msg.Contains(TEXT("获得 霜晶 ×1")) && Msg.Contains(TEXT("背包已满，2 件物品已发送到邮件")), FString::Printf(TEXT("应用 Drop 溢出：提示含逐条获得与补发提示（%s）"), *Msg));
		if (D.Mailbox.Num() == 1)
		{
			const FTrainProfileMail& Mail = D.Mailbox[0];
			Check(Mail.Subject == TEXT("掉落奖励（背包已满）") && Mail.Body == TEXT("背包已满，以下物品由系统邮件补发。"), FString::Printf(TEXT("溢出邮件：主题/正文正确（%s / %s）"), *Mail.Subject, *Mail.Body));
			Check(Mail.Attachments.Num() == 2 && Mail.CreatedAt > 0 && Mail.ExpiresAt == 0 && !Mail.MailId.IsEmpty(), FString::Printf(TEXT("溢出邮件：附件 2 件、CreatedAt>0、ExpiresAt=0（附件 %d）"), Mail.Attachments.Num()));
			bool bAttEquip = false;
			bool bAttGem = false;
			for (const FTrainProfileItem& Att : Mail.Attachments)
			{
				if (Att.IsKind(TEXT("Equipment")) && Att.DefinitionId == TEXT("Ember_Head") && Att.GloryLevel == 10 && Att.AffixLevel == 2 && Att.Gem.IsEmpty() && !Att.InstanceId.IsEmpty()) { bAttEquip = true; }
				if (Att.IsKind(TEXT("Gem")) && Att.DefinitionId == TEXT("Gem_Frost") && !Att.InstanceId.IsEmpty()) { bAttGem = true; }
			}
			Check(bAttEquip && bAttGem, TEXT("溢出邮件：附件为 1 件 Ember_Head 装备 + 1 颗 Gem_Frost 宝石"));
		}
		Check(D.ProcessedRewardIds.Contains(TEXT("S6Test:Apply:Overflow:1")), TEXT("应用 Drop 溢出：事件 ID 写入 ProcessedRewardIds"));
	}
	// ===== 应用：背包与邮件均满 → 整次回滚 =====
	ResetState(0, 0, 0, 0);
	{
		FillBag(1000);
		for (int32 i = 0; i < 50; ++i)
		{
			FTrainProfileMail Mail;
			Mail.MailId = FString::Printf(TEXT("S6FillMail_%02d"), i);
			Mail.Subject = TEXT("占位");
			Mail.Body = TEXT("");
			Mail.CreatedAt = TrainGrowth::NowUtcSeconds();
			Mail.ExpiresAt = 0;
			D.Mailbox.Add(Mail);
		}
		const FTrainProfileData Backup = D;
		FTrainWorldKillReward R;
		R.ProfileId = ProfileId;
		R.EnemyId = TEXT("Mob_Melee");
		R.EventId = TEXT("S6Test:Apply:MailFull:1");
		FTrainDropEntry E1;
		E1.ItemType = TEXT("Currency");
		E1.ItemId = TEXT("Gold");
		E1.Count = 10;
		R.Entries.Add(E1);
		FTrainDropEntry E2;
		E2.ItemType = TEXT("Equipment");
		E2.ItemId = TEXT("Ember_Head");
		E2.Count = 1;
		E2.GloryLevel = 10;
		E2.AffixLevel = 2;
		R.Entries.Add(E2);
		FString Msg;
		const bool bOk = TrainDrop::ApplyWorldKillRewardToLocalProfile(World, R, Msg);
		Check(!bOk && Msg.Contains(TEXT("背包与邮件均已满，无法拾取掉落")), FString::Printf(TEXT("应用 Drop 背包与邮件均满：拒绝并提示（%s）"), *Msg));
		Check(SameProfileData(D, Backup) && D.Mailbox.Num() == 50 && !D.ProcessedRewardIds.Contains(TEXT("S6Test:Apply:MailFull:1")), TEXT("应用 Drop 背包与邮件均满：货币/材料/背包/邮件/事件标记整体回滚"));
	}
	// ===== 应用：保存失败 → 整次回滚 =====
	ResetState(5, 0, 0, 0);
	{
		const FTrainProfileData Backup = D;
		const FString TmpDir = UTrainProfileSubsystem::GetProfileFilePath(ProfileId, TEXT("tmp"));
		IFileManager::Get().DeleteDirectory(*TmpDir, false, true);
		const bool bDir = IFileManager::Get().MakeDirectory(*TmpDir, true);
		Check(bDir, TEXT("应用 Drop 保存失败注入：创建 tmp 目录"));
		FTrainWorldKillReward R;
		R.ProfileId = ProfileId;
		R.EnemyId = TEXT("Mob_Melee");
		R.EventId = TEXT("S6Test:Apply:SaveFail:1");
		FTrainDropEntry E;
		E.ItemType = TEXT("Currency");
		E.ItemId = TEXT("Gold");
		E.Count = 10;
		R.Entries.Add(E);
		FString Msg;
		const bool bOk = TrainDrop::ApplyWorldKillRewardToLocalProfile(World, R, Msg);
		Check(!bOk && Msg.Contains(TEXT("存档失败：")), FString::Printf(TEXT("应用 Drop 保存失败：拒绝并提示存档失败（%s）"), *Msg));
		Check(SameProfileData(D, Backup) && !D.ProcessedRewardIds.Contains(TEXT("S6Test:Apply:SaveFail:1")), TEXT("应用 Drop 保存失败：数据整体回滚且未写事件标记"));
		IFileManager::Get().DeleteDirectory(*TmpDir, false, false);
		IFileManager::Get().DeleteDirectory(*TmpDir, true, true);
	}

	// ===== 掷点：装备掉落（SetEquip）与 0 概率边界（临时表注入额外 Drops 行）=====
	{
		const FString SourceDir = UTrainGameData::GetTablesDirectory();
		const FString RollDir = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Tools/S6RollData"));
		const bool bCopied = RestoreTempTables(SourceDir, RollDir);
		Check(bCopied, TEXT("装备掉落掷点：19 表复制到临时目录"));
		FString DropsText;
		const bool bLoadedText = FFileHelper::LoadFileToString(DropsText, *FPaths::Combine(SourceDir, TEXT("Drops.csv")));
		if (!DropsText.EndsWith(TEXT("\n"))) { DropsText += TEXT("\n"); }
		DropsText += TEXT("WorldKill_Test_Equip,WorldKill,Mob_Melee,Equipment,SetEquip,1,1,1,1.0,测试装备掉落\n");
		DropsText += TEXT("WorldKill_Test_Zero,WorldKill,Mob_Melee,Currency,Gold,50,50,1,0.0,测试 0 概率\n");
		const bool bWrote = bLoadedText && FFileHelper::SaveStringToFile(DropsText, *FPaths::Combine(RollDir, TEXT("Drops.csv")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
		const bool bTempLoaded = bWrote && Data->ReloadFromDirectory(RollDir) && Data->IsDataValid();
		Check(bTempLoaded, FString::Printf(TEXT("装备掉落掷点：临时 Drops 表（17 行）加载通过")));
		if (bTempLoaded)
		{
			bool bSawPlus2 = false;
			bool bSawPlus4 = false;
			bool bAllEquipOk = true;
			bool bZeroNever = true;
			bool bGoldOk = true;
			TArray<FString> EquipDefs;
			FTrainWorldKillReward EquipReward;
			bool bHaveEquipReward = false;
			const int32 Samples = 60;
			for (int32 i = 0; i < Samples; ++i)
			{
				FTrainWorldKillReward Reward;
				FString RollErr;
				if (!TrainDrop::RollWorldKillReward(World, ProfileId, 10, TEXT("Mob_Melee"), FString::Printf(TEXT("S6Test:Roll:Equip:%d"), i), Reward, RollErr))
				{
					bAllEquipOk = false;
					continue;
				}
				bool bGoldThis = false;
				int32 EquipCount = 0;
				for (const FTrainDropEntry& Entry : Reward.Entries)
				{
					if (Entry.ItemType == TEXT("Currency") && Entry.ItemId == TEXT("Gold"))
					{
						bGoldThis = (Entry.Count >= 8 && Entry.Count <= 14);
						if (Entry.Count == 50) { bZeroNever = false; }
					}
					else if (Entry.ItemType == TEXT("Equipment"))
					{
						++EquipCount;
						const float ExpectedAffix = TrainGrowth::ComputeAffixValue(Data, Entry.ItemId, Entry.AffixLevel);
						const bool bOk = Entry.Count == 1
							&& Data->FindEquipment(FName(*Entry.ItemId)) != nullptr
							&& (Entry.GloryLevel == 12 || Entry.GloryLevel == 14)
							&& Entry.AffixLevel >= 1 && Entry.AffixLevel <= 3
							&& NearF(Entry.AffixValue, ExpectedAffix, 0.01f);
						if (!bOk) { bAllEquipOk = false; }
						if (Entry.GloryLevel == 12) { bSawPlus2 = true; }
						if (Entry.GloryLevel == 14) { bSawPlus4 = true; }
						EquipDefs.AddUnique(Entry.ItemId);
						if (!bHaveEquipReward) { EquipReward = Reward; bHaveEquipReward = true; }
					}
					else if (Entry.ItemType == TEXT("Material") && Entry.ItemId == TEXT("TrainingShard"))
					{
						if (Entry.Count != 1) { bAllEquipOk = false; }
					}
					else
					{
						bAllEquipOk = false;
					}
				}
				if (!bGoldThis || EquipCount != 1) { bAllEquipOk = false; }
			}
			Check(bAllEquipOk && bGoldOk, FString::Printf(TEXT("装备掉落掷点 %d 次：装备字段完整（定义合法/Count=1/词条1..3/插值一致）且金币 8..14"), Samples));
			Check(bSawPlus2 && bSawPlus4, FString::Printf(TEXT("装备掉落掷点：荣耀装等 = 击杀时 Highest 10 +2 与 +4 均出现（+2=%d，+4=%d）"), bSawPlus2 ? 1 : 0, bSawPlus4 ? 1 : 0));
			Check(EquipDefs.Num() >= 2, FString::Printf(TEXT("装备掉落掷点：SetEquip 随机到多种装备定义（%d 种）"), EquipDefs.Num()));
			Check(bZeroNever, TEXT("掉落掷点：DropChance=0 行在 60 次采样中从未出现"));
			if (bHaveEquipReward)
			{
				ResetState(0, 0, 0, 0);
				FString Msg;
				const bool bApplied = TrainDrop::ApplyWorldKillRewardToLocalProfile(World, EquipReward, Msg);
				const FTrainDropEntry* EquipEntry = nullptr;
				for (const FTrainDropEntry& Entry : EquipReward.Entries)
				{
					if (Entry.ItemType == TEXT("Equipment"))
					{
						EquipEntry = &Entry;
						break;
					}
				}
				bool bFoundEquip = false;
				if (bApplied && EquipEntry)
				{
					for (const FTrainProfileItem& Item : D.Bag)
					{
						if (Item.IsKind(TEXT("Equipment")) && Item.DefinitionId == EquipEntry->ItemId && Item.GloryLevel == EquipEntry->GloryLevel && Item.AffixLevel == EquipEntry->AffixLevel && NearF(Item.AffixValue, EquipEntry->AffixValue, 0.01f) && Item.Gem.IsEmpty() && !Item.InstanceId.IsEmpty())
						{
							bFoundEquip = true;
						}
					}
				}
				Check(bApplied && bFoundEquip, FString::Printf(TEXT("装备掉落应用：入包且字段与掷点一致、Gem 空、实例 ID 非空（%s）"), *Msg));
			}
		}
		const bool bRestored = Data->Reload();
		Check(bRestored && Data->IsDataValid() && Data->GetTotalRowCount() == 98, TEXT("装备掉落掷点后恢复默认表：98 行加载通过"));
		IFileManager::Get().DeleteDirectory(*RollDir, false, true);
	}

	// 恢复进入掉落检查前的档案状态
	D = BaseData;
	FString SaveErr;
	Check(Prof->Save(SaveErr), FString::Printf(TEXT("掉落检查结束：保存档案并恢复状态（%s）"), *SaveErr));
}

void UTrainS6TestSubsystem::RunKillTriggerChecks(UWorld* World, ATrainPlayerController* PC, ATrainPlayerState* PS)
{
	UTrainProfileSubsystem* Prof = GetProfile();
	UTrainGameData* Data = GetData(World);
	UTrainSessionSubsystem* Session = GetSession();
	ATrainGameMode* GM = World ? World->GetAuthGameMode<ATrainGameMode>() : nullptr;
	if (!Prof || !Data || !Session || !GM)
	{
		Check(false, TEXT("击杀触发：必要对象不可用"));
		Finish();
		return;
	}

	MeleeMob = FindMob(World, TEXT("Mob_Melee"));
	RangedMob = FindMob(World, TEXT("Mob_Ranged"));
	ChargeMob = FindMob(World, TEXT("Mob_Charge"));
	if (bNoMobMode)
	{
		Check(!MeleeMob.IsValid() && !RangedMob.IsValid() && !ChargeMob.IsValid(), TEXT("-TrainNoWorldMobs：世界中无三类小怪"));
		int32 WorldKillProcessed = 0;
		for (const FString& S : Prof->GetData().ProcessedRewardIds)
		{
			if (S.StartsWith(TEXT("WorldKill:"))) { ++WorldKillProcessed; }
		}
		Check(WorldKillProcessed == 0, TEXT("-TrainNoWorldMobs：无 WorldKill 掉落结算记录"));
		return;
	}
	Check(MeleeMob.IsValid() && RangedMob.IsValid() && ChargeMob.IsValid(), TEXT("击杀触发：大世界三类小怪就位"));
	if (!MeleeMob.IsValid() || !RangedMob.IsValid() || !ChargeMob.IsValid())
	{
		Finish();
		return;
	}
	Check(!MeleeMob->IsDead() && !RangedMob->IsDead() && !ChargeMob->IsDead(), TEXT("击杀触发：三类小怪初始存活"));

	FTrainProfileData& D = Prof->GetMutableData();
	const FString ProfileId = Prof->GetProfileId();
	Check(ProfileId == TEXT("Test_S6Unit"), FString::Printf(TEXT("击杀触发：当前档案为 Test_S6Unit（%s）"), *ProfileId));
	D.Currencies.Gold = 0;
	D.Currencies.Essence = 0;
	D.Materials.Reset();
	D.Bag.Reset();
	D.Mailbox.Reset();
	D.ProcessedRewardIds.RemoveAll([](const FString& S) { return S.StartsWith(TEXT("WorldKill:")); });
	const int32 ProcessedBaseline = D.ProcessedRewardIds.Num();

	// 训练假人（带待结算 ID 也不产出；不是 ATrainMob）
	ATrainDummy* Dummy = nullptr;
	for (TActorIterator<ATrainDummy> It(World); It; ++It)
	{
		Dummy = *It;
		break;
	}
	Check(Dummy != nullptr, TEXT("击杀触发：场景存在训练假人"));
	if (Dummy)
	{
		Dummy->SetPendingKillProfileId(ProfileId);
		Dummy->HandleDeath();
		Check(Dummy->IsDead(), TEXT("击杀触发：训练假人被击杀"));
		Check(D.Currencies.Gold == 0 && D.Currencies.Essence == 0 && D.Bag.Num() == 0 && D.Mailbox.Num() == 0 && D.ProcessedRewardIds.Num() == ProcessedBaseline, TEXT("击杀触发：训练假人被击杀不产出、不提示"));
		Check(GM->GetLastWorldKillTargetCount() == 0 && GM->GetLastWorldKillLocalApplied() == 0, TEXT("击杀触发：训练假人击杀不触发结算"));
	}

	// 无玩家来源击杀（AI/环境）
	RangedMob->SetPendingKillProfileId(FString());
	RangedMob->HandleDeath();
	Check(RangedMob->IsDead(), TEXT("击杀触发：远程小怪被击杀"));
	Check(D.Currencies.Gold == 0 && D.Currencies.Essence == 0 && D.Materials.Num() == 0 && D.Bag.Num() == 0 && D.Mailbox.Num() == 0 && D.ProcessedRewardIds.Num() == ProcessedBaseline, TEXT("击杀触发：无玩家来源击杀不产出、不提示"));
	Check(GM->GetLastWorldKillTargetCount() == 0 && GM->GetLastWorldKillLocalApplied() == 0 && GM->GetLastWorldKillRemoteSent() == 0, TEXT("击杀触发：无玩家来源击杀不触发结算"));

	// 副本标记小怪（突进）：不触发
	ChargeMob->SetDungeonEnemy(true);
	ChargeMob->SetPendingKillProfileId(ProfileId);
	ChargeMob->HandleDeath();
	Check(ChargeMob->IsDead(), TEXT("击杀触发：副本标记小怪被击杀"));
	Check(D.Currencies.Gold == 0 && D.Bag.Num() == 0 && D.ProcessedRewardIds.Num() == ProcessedBaseline, TEXT("击杀触发：副本标记小怪不产出"));
	ChargeMob->SetDungeonEnemy(false);

	// 近战小怪被真人玩家击杀：本地唯一真人独立结算
	MeleeMob->SetPendingKillProfileId(ProfileId);
	MeleeMob->HandleDeath();
	Check(MeleeMob->IsDead(), TEXT("击杀触发：近战小怪被真人击杀"));
	Check(D.Currencies.Gold >= 8 && D.Currencies.Gold <= 14, FString::Printf(TEXT("击杀触发：击杀者获得金币 8..14（实际 %d）"), D.Currencies.Gold));
	Check(D.Materials.FindRef(TEXT("TrainingShard")) >= 0 && D.Materials.FindRef(TEXT("TrainingShard")) <= 1, FString::Printf(TEXT("击杀触发：训练碎片 0..1（实际 %d）"), D.Materials.FindRef(TEXT("TrainingShard"))));
	Check(D.ProcessedRewardIds.Num() == ProcessedBaseline + 1 && D.ProcessedRewardIds.Last().StartsWith(TEXT("WorldKill:Test_S6Unit:")), FString::Printf(TEXT("击杀触发：新增 1 条事件 ID 且形如 WorldKill:<ProfileId>:<SpawnId>:<KillSeq>（%s）"), D.ProcessedRewardIds.Num() > 0 ? *D.ProcessedRewardIds.Last() : TEXT("")));
	Check(GM->GetLastWorldKillTargetCount() == 1 && GM->GetLastWorldKillLocalApplied() == 1 && GM->GetLastWorldKillRemoteSent() == 0, FString::Printf(TEXT("击杀触发：单进程目标 1、本机结算 1、发包 0（实际 %d/%d/%d）"), GM->GetLastWorldKillTargetCount(), GM->GetLastWorldKillLocalApplied(), GM->GetLastWorldKillRemoteSent()));
	Check(Session->GetLastGrowthOpMessage().Contains(TEXT("获得 金币 ×")), FString::Printf(TEXT("击杀触发：提示写入成长消息（%s）"), *Session->GetLastGrowthOpMessage()));

	// 同一死亡只结算一次
	const int32 GoldAfterKill = D.Currencies.Gold;
	const int32 ProcessedAfterKill = D.ProcessedRewardIds.Num();
	MeleeMob->HandleDeath();
	Check(D.Currencies.Gold == GoldAfterKill && D.ProcessedRewardIds.Num() == ProcessedAfterKill, TEXT("击杀触发：同一死亡再次 HandleDeath 不重复结算"));
	KillWorldTime = World->GetTimeSeconds();
}

void UTrainS6TestSubsystem::RunRespawnChecks(UWorld* World, ATrainPlayerController* PC, ATrainPlayerState* PS)
{
	UTrainProfileSubsystem* Prof = GetProfile();
	UTrainSessionSubsystem* Session = GetSession();
	ATrainGameMode* GM = World ? World->GetAuthGameMode<ATrainGameMode>() : nullptr;
	if (!Prof || !Session || !GM || !MeleeMob.IsValid() || !RangedMob.IsValid() || !ChargeMob.IsValid())
	{
		Check(false, TEXT("重生后检查：必要对象或小怪不可用"));
		Finish();
		return;
	}
	Check(!MeleeMob->IsDead() && !RangedMob->IsDead() && !ChargeMob->IsDead(), TEXT("重生：三类小怪均已重生且存活"));
	Check(!MeleeMob->IsHidden() && !RangedMob->IsHidden() && !ChargeMob->IsHidden(), TEXT("重生：小怪重新显示"));
	const float RespawnWorldElapsed = World->GetTimeSeconds() - KillWorldTime;
	Check(RespawnWorldElapsed >= 7.0f && RespawnWorldElapsed <= 10.5f, FString::Printf(TEXT("重生：8s 左右重生（世界时间 %.2fs）"), RespawnWorldElapsed));

	FTrainProfileData& D = Prof->GetMutableData();
	const FString ProfileId = Prof->GetProfileId();
	auto KillAndCheck = [this, GM, Session, &D, ProfileId](ATrainBaseEnemy* Mob, const TCHAR* Label, int32 MinGold, int32 MaxGold, bool bExpectSeq2)
	{
		const int32 GoldBefore = D.Currencies.Gold;
		const int32 ProcessedBefore = D.ProcessedRewardIds.Num();
		Mob->SetPendingKillProfileId(ProfileId);
		Mob->HandleDeath();
		Check(Mob->IsDead(), FString::Printf(TEXT("%s：被击杀"), Label));
		const int32 Gain = D.Currencies.Gold - GoldBefore;
		Check(Gain >= MinGold && Gain <= MaxGold, FString::Printf(TEXT("%s：获得金币 %d..%d（实际 +%d）"), Label, MinGold, MaxGold, Gain));
		Check(D.ProcessedRewardIds.Num() == ProcessedBefore + 1, FString::Printf(TEXT("%s：新增 1 条掉落事件（%d→%d）"), Label, ProcessedBefore, D.ProcessedRewardIds.Num()));
		const FString EventId = D.ProcessedRewardIds.Num() > 0 ? D.ProcessedRewardIds.Last() : FString();
		Check(EventId.StartsWith(TEXT("WorldKill:Test_S6Unit:")), FString::Printf(TEXT("%s：事件 ID 前缀正确（%s）"), Label, *EventId));
		if (bExpectSeq2)
		{
			Check(EventId.EndsWith(TEXT(":2")), FString::Printf(TEXT("%s：同一刷新点重生后击杀序号递增为 2（%s）"), Label, *EventId));
		}
		Check(GM->GetLastWorldKillTargetCount() == 1 && GM->GetLastWorldKillLocalApplied() == 1, FString::Printf(TEXT("%s：目标 1、本机结算 1"), Label));
		Check(Session->GetLastGrowthOpMessage().Contains(TEXT("获得 金币 ×")), FString::Printf(TEXT("%s：提示更新（%s）"), Label, *Session->GetLastGrowthOpMessage()));
	};

	KillAndCheck(ChargeMob.Get(), TEXT("重生后击杀 Mob_Charge"), 12, 18, false);
	KillAndCheck(RangedMob.Get(), TEXT("重生后击杀 Mob_Ranged"), 6, 10, false);
	KillAndCheck(MeleeMob.Get(), TEXT("重生后击杀 Mob_Melee"), 8, 14, true);
}

void UTrainS6TestSubsystem::PreparePanelFixture()
{
	UTrainProfileSubsystem* Prof = GetProfile();
	UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
	UTrainGameData* Data = GetData(World);
	if (!Prof || !Data)
	{
		Check(false, TEXT("面板夹具：档案或数据表不可用"));
		return;
	}
	FTrainProfileData& D = Prof->GetMutableData();
	D.Equipment.Init(FTrainProfileItem(), TrainEquipmentSlotCount);
	D.Bag.Reset();
	D.Mailbox.Reset();
	D.Materials.Reset();
	D.Currencies.Gold = 400;
	D.Currencies.Essence = 100;
	D.Materials.Add(TEXT("SynthesisShard"), 8);
	TArray<FString> UsedIds;
	CollectUsedIds(D, UsedIds);
	for (int32 i = 0; i < 4; ++i)
	{
		D.Bag.Add(TrainGrowth::MakeGemInstance(Data, TEXT("Gem_Flame"), UsedIds));
	}
	FString Err;
	Check(Prof->Save(Err), FString::Printf(TEXT("面板夹具：装备清空、背包 4 炎晶、合成材料 8、金币 400、精华 100 已保存（%s）"), *Err));
}

void UTrainS6TestSubsystem::RunPanelChecks(UWorld* World, ATrainPlayerController* PC)
{
	UTrainSessionSubsystem* Session = GetSession();
	UTrainProfileSubsystem* Prof = GetProfile();
	if (!PC || !Session || !Prof)
	{
		Check(false, TEXT("面板检查：PC/Session/Profile 可用"));
		Finish();
		return;
	}
	FTrainProfileData& D = Prof->GetMutableData();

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
		if (!Widget)
		{
			Check(false, TEXT("面板步骤 1：角色控件有效"));
			NextStep();
			return;
		}
		Check(Session->GetCharacterTab() == 0 && Widget->GetActiveTab() == 0, TEXT("角色界面默认页签 0（属性）"));
		Check(PC->bShowMouseCursor, TEXT("角色界面打开：显示鼠标光标"));
		Session->SetCharacterTab(4);
		Check(Session->GetCharacterTab() == 4 && Widget->GetActiveTab() == 4, TEXT("SetCharacterTab(4)：切换到 E 合成页签"));
		Check(!Widget->OpenSynthesizeConfirm(TEXT("NoSuchRecipe")), TEXT("OpenSynthesizeConfirm(NoSuchRecipe)：未知配方拒绝"));
		Check(!Widget->HasModalOpen() && Widget->GetMessage().Contains(TEXT("配方不存在")), FString::Printf(TEXT("未知配方提示「配方不存在」（%s）"), *Widget->GetMessage()));
		Check(!Widget->OpenSynthesizeConfirm(TEXT("Recipe_Equip_EmberHead")), TEXT("OpenSynthesizeConfirm(EmberHead)：训练碎片不足拒绝"));
		Check(!Widget->HasModalOpen() && Widget->GetMessage().Contains(TEXT("材料不足：训练碎片 0/2")), FString::Printf(TEXT("材料不足提示正确（%s）"), *Widget->GetMessage()));
		const FTrainProfileData BeforeOpen = D;
		Check(Widget->OpenSynthesizeConfirm(TEXT("Recipe_Gem_Frost")), TEXT("OpenSynthesizeConfirm(Recipe_Gem_Frost)：可合成 → 打开确认弹窗"));
		Check(Widget->HasModalOpen() && Session->HasCharacterModalOpen() && Widget->GetPendingSynthesizeRecipeId() == TEXT("Recipe_Gem_Frost"), TEXT("确认合成弹窗打开且待合成配方正确"));
		Check(Widget->DismissTopModal() && !Widget->HasModalOpen() && !Session->HasCharacterModalOpen(), TEXT("取消（DismissTopModal）：关闭确认弹窗"));
		Check(SameProfileData(D, BeforeOpen), TEXT("取消确认弹窗：不改数据"));
		Check(Widget->OpenSynthesizeConfirm(TEXT("Recipe_Gem_Frost")) && Widget->HasModalOpen(), TEXT("再次打开确认弹窗为 F4 层级测试做准备"));
		SendSlateKey(EKeys::F4, true);
		SendSlateKey(EKeys::F4, false);
		NextStep();
		return;
	}
	case 2:
	{
		if (!StepDue())
		{
			return;
		}
		STrainCharacterWidget* Widget = Session->GetCharacterWidget();
		Check(Session->IsCharacterPanelOpen() && Widget != nullptr, TEXT("F4 第一次：角色界面保持打开"));
		Check(Widget != nullptr && !Widget->HasModalOpen() && !Session->HasCharacterModalOpen(), TEXT("F4 第一次：确认弹窗已关闭"));
		Check(D.Materials.FindRef(TEXT("SynthesisShard")) == 8 && CountBagKind(D.Bag, TEXT("Gem"), TEXT("Gem_Flame")) == 4 && D.Currencies.Gold == 400 && D.Bag.Num() == 4, TEXT("F4 关闭弹窗未执行合成（数据不变）"));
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
		Check(!Session->IsCharacterPanelOpen() && Session->GetCharacterWidget() == nullptr, TEXT("F4 第二次：角色界面关闭"));
		Check(!Session->IsPanelOpen() && !Session->IsPlatformOpen(), TEXT("角色界面关闭后无其他面板"));
		Check(!PC->bShowMouseCursor, TEXT("面板全部关闭：鼠标光标隐藏"));
		Check(Session->GetCharacterTab() == 4, TEXT("角色界面记忆上次页签 4（合成）"));
		SendKey(EKeys::B, true);
		SendKey(EKeys::B, false);
		NextStep();
		return;
	}
	case 4:
	{
		if (!StepDue())
		{
			return;
		}
		STrainCharacterWidget* Widget = Session->GetCharacterWidget();
		Check(Session->IsCharacterPanelOpen() && Widget != nullptr, TEXT("再次 B 打开角色界面"));
		if (!Widget)
		{
			Check(false, TEXT("面板步骤 4：角色控件有效"));
			NextStep();
			return;
		}
		Check(Session->GetCharacterTab() == 4 && Widget->GetActiveTab() == 4, TEXT("重新打开后记忆页签 4（合成）"));
		const int32 ProcessedBefore = D.ProcessedRewardIds.Num();
		const bool bOpened = Widget->OpenSynthesizeConfirm(TEXT("Recipe_Gem_Frost"));
		Check(bOpened && Widget->HasModalOpen(), TEXT("合成前再次打开确认弹窗"));
		const bool bConfirmed = Widget->ConfirmSynthesizeModal();
		Check(bConfirmed && !Widget->HasModalOpen() && !Session->HasCharacterModalOpen(), TEXT("确认合成：弹窗关闭并执行一次"));
		Check(D.Materials.FindRef(TEXT("SynthesisShard")) == 6 && CountBagKind(D.Bag, TEXT("Gem"), TEXT("Gem_Flame")) == 2 && CountBagKind(D.Bag, TEXT("Gem"), TEXT("Gem_Frost")) == 1 && D.Bag.Num() == 3, FString::Printf(TEXT("确认合成 Recipe_Gem_Frost：合成材料 8→6、炎晶 4→2、霜晶 +1、背包 4→3（实际 包 %d）"), D.Bag.Num()));
		Check(D.Currencies.Gold == 300 && D.Currencies.Essence == 100, FString::Printf(TEXT("确认合成：扣金币 100，精华不变（实际 金币 %d、精华 %d）"), D.Currencies.Gold, D.Currencies.Essence));
		Check(D.ProcessedRewardIds.Num() == ProcessedBefore, TEXT("确认合成：不写 ProcessedRewardIds"));
		Check(Widget->GetMessage().Contains(TEXT("已合成「霜晶」")), FString::Printf(TEXT("确认合成：控件提示正确（%s）"), *Widget->GetMessage()));
		Check(Prof->GetData().Currencies.Gold == 300 && Prof->GetData().Bag.Num() == 3, TEXT("确认合成：档案层同步落盘（金币 300、背包 3）"));
		SendSlateKey(EKeys::F4, true);
		SendSlateKey(EKeys::F4, false);
		NextStep();
		return;
	}
	case 5:
	{
		if (!StepDue())
		{
			return;
		}
		Check(!Session->IsCharacterPanelOpen() && Session->GetCharacterWidget() == nullptr, TEXT("F4 关闭角色界面"));
		Check(!Session->IsPanelOpen() && !Session->IsPlatformOpen() && !PC->bShowMouseCursor, TEXT("关闭角色界面后无其他面板且光标隐藏"));
		Check(Session->GetCharacterTab() == 4, TEXT("关闭后仍记忆页签 4"));
		Finish();
		return;
	}
	default:
		Finish();
		return;
	}
}

void UTrainS6TestSubsystem::Tick(float DeltaTime)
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
		Check(false, TEXT("S6 单进程测试总超时 360s"));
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
		Check(Prof->HasProfile() && Prof->GetProfileId() == TEXT("Test_S6Unit"), FString::Printf(TEXT("Boot：当前档案为 Test_S6Unit（%s）"), *Prof->GetProfileId()));
		Enter(EStage::CoreChecks, 180.f);
		break;
	}
	case EStage::CoreChecks:
	{
		if (StageElapsed < 0.2)
		{
			return;
		}
		ATrainPlayerController* PC = GetPC(World);
		ATrainBaseHero* Hero = GetHero(World);
		ATrainPlayerState* PS = GetPS(World);
		UTrainGameData* Data = GetData(World);
		if (!PC || !Hero || !PS || !Data)
		{
			Check(false, TEXT("核心检查：PC/Hero/PS/Data 可用"));
			Finish();
			return;
		}
		RunDataChecks(World, Data);
		if (bFinished) { return; }
		RunSynthesizeChecks(World, PC, PS);
		if (bFinished) { return; }
		RunDropChecks(World, PC, PS);
		if (bFinished) { return; }
		RunKillTriggerChecks(World, PC, PS);
		if (bFinished) { return; }
		PreparePanelFixture();
		Enter(bNoMobMode ? EStage::WaitPanel : EStage::WaitRespawn, bNoMobMode ? 30.f : 45.f);
		break;
	}
	case EStage::WaitRespawn:
	{
		if (!MeleeMob.IsValid() || !RangedMob.IsValid() || !ChargeMob.IsValid())
		{
			return;
		}
		if (MeleeMob->IsDead() || RangedMob->IsDead() || ChargeMob->IsDead())
		{
			return;
		}
		Enter(EStage::RespawnChecks, 30.f);
		break;
	}
	case EStage::RespawnChecks:
	{
		if (StageElapsed < 0.2)
		{
			return;
		}
		ATrainPlayerController* PC = GetPC(World);
		ATrainPlayerState* PS = GetPS(World);
		if (!PC || !PS)
		{
			Check(false, TEXT("重生后检查：PC/PS 可用"));
			Finish();
			return;
		}
		RunRespawnChecks(World, PC, PS);
		if (bFinished) { return; }
		PreparePanelFixture();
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
		Enter(EStage::PanelChecks, 60.f);
		break;
	}
	case EStage::PanelChecks:
	{
		RunPanelChecks(World, GetPC(World));
		break;
	}
	case EStage::Done:
	default:
		Finish();
		break;
	}
}
