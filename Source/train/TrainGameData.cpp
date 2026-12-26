#include "TrainGameData.h"
#include "TrainDataAssets.h"
#include "TrainAbilities.h"
#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace
{
	struct FTableSpec
	{
		const TCHAR* Name;
		UScriptStruct* RowStruct;
		TArray<FString> RequiredColumns;
		TArray<FString> FloatColumns;
		TArray<FString> IntColumns;
		TArray<FString> RequiredRows;
		TArray<FString> AllowEmptyColumns; // 这些列必须存在于表头，但允许单元格为空（按 0 处理）
		bool bRequiredTable = true;
	};

	void ParseRawTable(const FString& Name, const FString& Text, TArray<TArray<FString>>& OutRows, TArray<FString>& OutRawLines);

	TArray<FString> SplitCsvLine(const FString& Line)
	{
		TArray<FString> Cells;
		FString Current;
		bool bInQuotes = false;
		for (int32 i = 0; i < Line.Len(); ++i)
		{
			const TCHAR Ch = Line[i];
			if (bInQuotes)
			{
				if (Ch == '"')
				{
					if (i + 1 < Line.Len() && Line[i + 1] == '"')
					{
						Current.AppendChar('"');
						++i;
					}
					else
					{
						bInQuotes = false;
					}
				}
				else
				{
					Current.AppendChar(Ch);
				}
			}
			else if (Ch == '"')
			{
				bInQuotes = true;
			}
			else if (Ch == ',')
			{
				Cells.Add(Current);
				Current.Reset();
			}
			else
			{
				Current.AppendChar(Ch);
			}
		}
		Cells.Add(Current);
		return Cells;
	}

	void ParseRawTable(const FString& Name, const FString& Text, TArray<TArray<FString>>& OutRows, TArray<FString>& OutRawLines)
	{
		OutRows.Reset();
		OutRawLines.Reset();
		FString Normalized = Text;
		if (Normalized.Len() > 0 && Normalized[0] == 0xFEFF)
		{
			Normalized.RemoveAt(0);
		}
		Normalized = Normalized.Replace(TEXT("\r\n"), TEXT("\n")).Replace(TEXT("\r"), TEXT("\n"));
		TArray<FString> Lines;
		Normalized.ParseIntoArray(Lines, TEXT("\n"), false);
		for (const FString& Line : Lines)
		{
			if (!Line.TrimStartAndEnd().IsEmpty())
			{
				OutRawLines.Add(Line);
			}
		}
		for (const FString& Line : OutRawLines)
		{
			OutRows.Add(SplitCsvLine(Line));
		}
	}

	bool IsValidId(const FString& In)
	{
		if (In.IsEmpty() || In.Len() > 64)
		{
			return false;
		}
		for (const TCHAR Ch : In)
		{
			if (!FChar::IsAlnum(Ch) && Ch != TEXT('_') && Ch != TEXT('-'))
			{
				return false;
			}
		}
		return true;
	}

	bool IsStrictNumberText(const FString& S, bool& bOutIsInteger)
	{
		if (S.IsEmpty())
		{
			return false;
		}
		int32 i = 0;
		if (S[i] == TEXT('-')) { ++i; }
		const int32 Start = i;
		int32 Digits = 0;
		while (i < S.Len() && FChar::IsDigit(S[i])) { ++i; ++Digits; }
		bOutIsInteger = true;
		if (i < S.Len() && S[i] == TEXT('.'))
		{
			bOutIsInteger = false;
			++i;
			while (i < S.Len() && FChar::IsDigit(S[i])) { ++i; ++Digits; }
		}
		return Start != i && Digits > 0 && i == S.Len();
	}

	bool TryParseNumber(const FString& In, double& Out)
	{
		const FString Trimmed = In.TrimStartAndEnd();
		bool bIsInteger = false;
		if (!IsStrictNumberText(Trimmed, bIsInteger))
		{
			return false;
		}
		Out = FCString::Atof(*Trimmed);
		return FMath::IsFinite(Out);
	}

	bool TryParseInteger(const FString& In, int64& Out)
	{
		const FString Trimmed = In.TrimStartAndEnd();
		bool bIsInteger = false;
		if (!IsStrictNumberText(Trimmed, bIsInteger) || !bIsInteger)
		{
			return false;
		}
		Out = FCString::Atoi64(*Trimmed);
		return true;
	}

	TArray<FString> SplitAbilityIds(const FString& In)
	{
		TArray<FString> Out;
		FString Current;
		for (const TCHAR Ch : In)
		{
			if (Ch == TEXT('、') || Ch == TEXT('，') || Ch == TEXT(',') || Ch == TEXT(';') || Ch == TEXT('；') || Ch == TEXT(' ') || Ch == TEXT('\t'))
			{
				if (!Current.IsEmpty())
				{
					Out.Add(Current);
					Current.Reset();
				}
			}
			else
			{
				Current.AppendChar(Ch);
			}
		}
		if (!Current.IsEmpty())
		{
			Out.Add(Current);
		}
		return Out;
	}

	UClass* AbilityClassForTag(const FString& Tag)
	{
		if (Tag == TEXT("Ability.BasicAttack")) { return UTrainBasicAttackAbility::StaticClass(); }
		if (Tag == TEXT("Ability.QSkill")) { return UTrainQSkillAbility::StaticClass(); }
		if (Tag == TEXT("Ability.Dodge")) { return UTrainDodgeAbility::StaticClass(); }
		return nullptr;
	}

	FString JoinErrors(const TArray<FString>& Items)
	{
		return FString::Join(Items, TEXT("；"));
	}
}

UTrainGameData* UTrainGameData::Get(const UObject* WorldContextObject)
{
	UGameInstance* GI = nullptr;
	if (WorldContextObject)
	{
		if (UWorld* World = WorldContextObject->GetWorld())
		{
			GI = World->GetGameInstance();
		}
	}
	return GI ? GI->GetSubsystem<UTrainGameData>() : nullptr;
}

FString UTrainGameData::GetTablesDirectory()
{
	return FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectContentDir(), TEXT("Data"), TEXT("Tables")));
}

void UTrainGameData::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
}

void UTrainGameData::ResetState()
{
	Tables.Reset();
	HeroDefinitions.Reset();
	EnemyDefinitions.Reset();
	LoadErrors.Reset();
	LoadWarnings.Reset();
}

void UTrainGameData::EnsureLoaded()
{
	if (bLoadAttempted)
	{
		return;
	}
	LoadAllFromDirectory(GetTablesDirectory());
}

bool UTrainGameData::Reload()
{
	return LoadAllFromDirectory(GetTablesDirectory());
}

bool UTrainGameData::ReloadFromDirectory(const FString& InDirectory)
{
	return LoadAllFromDirectory(InDirectory);
}

bool UTrainGameData::LoadAllFromDirectory(const FString& InDirectory)
{
	ResetState();
	bLoadAttempted = true;
	bLoadSucceeded = false;
	SourceDirectory = InDirectory;

	TArray<FTableSpec> Specs;
	{
		FTableSpec S;
		S.Name = TEXT("Heroes"); S.RowStruct = FTrainHeroRow::StaticStruct(); S.bRequiredTable = true;
		S.RequiredColumns = { TEXT("DisplayName"), TEXT("MaxHealth"), TEXT("MaxStamina"), TEXT("MoveSpeed"), TEXT("CameraFOV"), TEXT("TeamId"), TEXT("DefaultAbilities"), TEXT("LockRange"), TEXT("HeroResetDelay"), TEXT("StartingWeaponId"), TEXT("FlowId"), TEXT("Description") };
		S.FloatColumns = { TEXT("MaxHealth"), TEXT("MaxStamina"), TEXT("MoveSpeed"), TEXT("CameraFOV"), TEXT("LockRange"), TEXT("HeroResetDelay") };
		S.IntColumns = { TEXT("TeamId") };
		S.RequiredRows = { TEXT("Hero01"), TEXT("Hero02") };
		Specs.Add(S);
	}
	{
		FTableSpec S;
		S.Name = TEXT("Skills"); S.RowStruct = FTrainSkillRow::StaticStruct(); S.bRequiredTable = true;
		S.RequiredColumns = { TEXT("DisplayName"), TEXT("AbilityTag"), TEXT("CooldownSeconds"), TEXT("StaminaCost"), TEXT("Damage"), TEXT("AttackInterval"), TEXT("Range"), TEXT("DurationSeconds"), TEXT("InvincibleSeconds"), TEXT("StaminaRegenDelay"), TEXT("StaminaRegenPerSecond"), TEXT("ToughnessDamage"), TEXT("Description"), TEXT("Element"), TEXT("MaxLevel"), TEXT("LevelDamageBonus"), TEXT("UpgradeGoldCost"), TEXT("UpgradeEssenceCost"), TEXT("UpgradeMaterialId"), TEXT("UpgradeMaterialCount") };
		S.FloatColumns = { TEXT("CooldownSeconds"), TEXT("StaminaCost"), TEXT("Damage"), TEXT("AttackInterval"), TEXT("Range"), TEXT("DurationSeconds"), TEXT("InvincibleSeconds"), TEXT("StaminaRegenDelay"), TEXT("StaminaRegenPerSecond"), TEXT("ToughnessDamage"), TEXT("LevelDamageBonus") };
		S.IntColumns = { TEXT("MaxLevel"), TEXT("UpgradeGoldCost"), TEXT("UpgradeEssenceCost"), TEXT("UpgradeMaterialCount") };
		S.RequiredRows = { TEXT("BasicAttack"), TEXT("QSkill"), TEXT("Dodge"), TEXT("DodgeAttack") };
		Specs.Add(S);
	}
	{
		FTableSpec S;
		S.Name = TEXT("Attributes"); S.RowStruct = FTrainAttributeRow::StaticStruct(); S.bRequiredTable = true;
		S.RequiredColumns = { TEXT("DisplayName"), TEXT("DefaultValue"), TEXT("Min"), TEXT("Max"), TEXT("Description") };
		S.FloatColumns = { TEXT("DefaultValue"), TEXT("Min"), TEXT("Max") };
		Specs.Add(S);
	}
	{
		FTableSpec S;
		S.Name = TEXT("Roles"); S.RowStruct = FTrainRoleRow::StaticStruct(); S.bRequiredTable = true;
		S.RequiredColumns = { TEXT("DisplayName"), TEXT("Description"), TEXT("EffectStat"), TEXT("EffectMode"), TEXT("EffectValue"), TEXT("DungeonLimit") };
		S.FloatColumns = { TEXT("EffectValue") };
		S.IntColumns = { TEXT("DungeonLimit") };
		Specs.Add(S);
	}
	{
		FTableSpec S;
		S.Name = TEXT("Enemies"); S.RowStruct = FTrainEnemyRow::StaticStruct(); S.bRequiredTable = true;
		S.RequiredColumns = { TEXT("DisplayName"), TEXT("MaxHealth"), TEXT("TeamId"), TEXT("AttackRange"), TEXT("AttackInterval"), TEXT("AttackWindup"), TEXT("AttackDamage"), TEXT("ResetDelay"), TEXT("Behavior"), TEXT("MoveSpeed"), TEXT("AggroRange"), TEXT("RespawnDelay"), TEXT("ProjectileSpeed"), TEXT("ChargeDistance"), TEXT("ChargeSpeed"), TEXT("Description") };
		S.FloatColumns = { TEXT("MaxHealth"), TEXT("AttackRange"), TEXT("AttackInterval"), TEXT("AttackWindup"), TEXT("AttackDamage"), TEXT("ResetDelay"), TEXT("MoveSpeed"), TEXT("AggroRange"), TEXT("RespawnDelay"), TEXT("ProjectileSpeed"), TEXT("ChargeDistance"), TEXT("ChargeSpeed") };
		S.IntColumns = { TEXT("TeamId") };
		S.RequiredRows = { TEXT("TrainingDummy"), TEXT("Mob_Melee"), TEXT("Mob_Ranged"), TEXT("Mob_Charge") };
		S.AllowEmptyColumns = { TEXT("MoveSpeed"), TEXT("AggroRange"), TEXT("RespawnDelay"), TEXT("ProjectileSpeed"), TEXT("ChargeDistance"), TEXT("ChargeSpeed") };
		Specs.Add(S);
	}
	{
		FTableSpec S;
		S.Name = TEXT("Bosses"); S.RowStruct = FTrainBossRow::StaticStruct(); S.bRequiredTable = true;
		S.RequiredColumns = { TEXT("EnemyId"), TEXT("DisplayName"), TEXT("MaxHealth"), TEXT("Toughness"), TEXT("BreakDuration"), TEXT("BreakDamageBonus"), TEXT("PhaseCount"), TEXT("TimeLimitSeconds"), TEXT("Description") };
		S.FloatColumns = { TEXT("MaxHealth"), TEXT("Toughness"), TEXT("BreakDuration"), TEXT("BreakDamageBonus"), TEXT("TimeLimitSeconds") };
		S.IntColumns = { TEXT("PhaseCount") };
		S.RequiredRows = { TEXT("Boss_1"), TEXT("Boss_2") };
		Specs.Add(S);
	}
	{
		FTableSpec S;
		S.Name = TEXT("Equipment"); S.RowStruct = FTrainEquipmentRow::StaticStruct(); S.bRequiredTable = true;
		S.RequiredColumns = { TEXT("SetId"), TEXT("Slot"), TEXT("GloryLevel"), TEXT("BaseStats"), TEXT("AffixType"), TEXT("AffixLevelMin"), TEXT("AffixLevelMax"), TEXT("AffixValueMin"), TEXT("AffixValueMax"), TEXT("GemSockets") };
		S.FloatColumns = { TEXT("AffixValueMin"), TEXT("AffixValueMax") };
		S.IntColumns = { TEXT("GloryLevel"), TEXT("AffixLevelMin"), TEXT("AffixLevelMax"), TEXT("GemSockets") };
		S.RequiredRows = { TEXT("Ember_Head"), TEXT("Ember_Chest"), TEXT("Ember_Legs"), TEXT("Ember_Boots"), TEXT("Ember_Accessory"), TEXT("Frost_Head"), TEXT("Frost_Chest"), TEXT("Frost_Legs"), TEXT("Frost_Boots"), TEXT("Frost_Accessory") };
		Specs.Add(S);
	}
	{
		FTableSpec S;
		S.Name = TEXT("Sets"); S.RowStruct = FTrainSetRow::StaticStruct(); S.bRequiredTable = true;
		S.RequiredColumns = { TEXT("DisplayName"), TEXT("PieceCount"), TEXT("Threshold2"), TEXT("Effect2"), TEXT("Threshold4"), TEXT("Effect4"), TEXT("Description") };
		S.IntColumns = { TEXT("PieceCount"), TEXT("Threshold2"), TEXT("Threshold4") };
		S.RequiredRows = { TEXT("Set_Flame"), TEXT("Set_Frost") };
		Specs.Add(S);
	}
	{
		FTableSpec S;
		S.Name = TEXT("Gems"); S.RowStruct = FTrainGemRow::StaticStruct(); S.bRequiredTable = true;
		S.RequiredColumns = { TEXT("DisplayName"), TEXT("AffixType"), TEXT("AffixValue"), TEXT("Source"), TEXT("Description") };
		S.FloatColumns = { TEXT("AffixValue") };
		S.RequiredRows = { TEXT("Gem_Flame"), TEXT("Gem_Frost") };
		Specs.Add(S);
	}
	{
		FTableSpec S;
		S.Name = TEXT("Runes"); S.RowStruct = FTrainRuneRow::StaticStruct(); S.bRequiredTable = true;
		S.RequiredColumns = { TEXT("DisplayName"), TEXT("Stat"), TEXT("Value"), TEXT("SlotType"), TEXT("Description") };
		S.FloatColumns = { TEXT("Value") };
		S.RequiredRows = { TEXT("Rune_Attack"), TEXT("Rune_Guard"), TEXT("Rune_Insight") };
		Specs.Add(S);
	}
	{
		FTableSpec S;
		S.Name = TEXT("Drops"); S.RowStruct = FTrainDropRow::StaticStruct(); S.bRequiredTable = true;
		S.RequiredColumns = { TEXT("SourceType"), TEXT("SourceId"), TEXT("ItemType"), TEXT("ItemId"), TEXT("MinCount"), TEXT("MaxCount"), TEXT("Weight"), TEXT("DropChance"), TEXT("Description") };
		S.FloatColumns = { TEXT("Weight"), TEXT("DropChance") };
		S.IntColumns = { TEXT("MinCount"), TEXT("MaxCount") };
		S.RequiredRows = { TEXT("Chest_S4_Equip1"), TEXT("Chest_S4_Equip2"), TEXT("Chest_S4_Gem"), TEXT("Chest_S4_Gold"), TEXT("Chest_S4_Essence"), TEXT("Chest_S4_MatA"), TEXT("Chest_S4_MatB"),
			TEXT("WorldKill_Melee_Gold"), TEXT("WorldKill_Melee_TrainingShard"), TEXT("WorldKill_Ranged_Gold"), TEXT("WorldKill_Ranged_EssenceShard"), TEXT("WorldKill_Ranged_Gem"), TEXT("WorldKill_Charge_Gold"), TEXT("WorldKill_Charge_TrainingShard"), TEXT("WorldKill_Charge_EssenceShard") };
		Specs.Add(S);
	}
	{
		FTableSpec S;
		S.Name = TEXT("Flows"); S.RowStruct = FTrainFlowRow::StaticStruct(); S.bRequiredTable = true;
		S.RequiredColumns = { TEXT("FlowId"), TEXT("HeroId"), TEXT("Level"), TEXT("GoldCost"), TEXT("EssenceCost"), TEXT("MaterialId"), TEXT("MaterialCount"), TEXT("UnlockNodeId"), TEXT("StatBonus"), TEXT("Description") };
		S.IntColumns = { TEXT("Level"), TEXT("GoldCost"), TEXT("EssenceCost"), TEXT("MaterialCount") };
		S.RequiredRows = { TEXT("Flow_Hero01_Lv1"), TEXT("Flow_Hero01_Lv2"), TEXT("Flow_Hero02_Lv1"), TEXT("Flow_Hero02_Lv2") };
		Specs.Add(S);
	}
	{
		// S3 新增第 13 张表：AI 队友参数。
		FTableSpec S;
		S.Name = TEXT("Companions"); S.RowStruct = FTrainCompanionRow::StaticStruct(); S.bRequiredTable = true;
		S.RequiredColumns = { TEXT("DisplayName"), TEXT("HeroDefinitionId"), TEXT("FollowDistance"), TEXT("AttackRange"), TEXT("AttackInterval"), TEXT("BasicAttackSkillId"), TEXT("SkillSkillId"), TEXT("ReviveChannelSeconds"), TEXT("ReviveRange"), TEXT("ReviveHealthPercent"), TEXT("RespawnDelay") };
		S.FloatColumns = { TEXT("FollowDistance"), TEXT("AttackRange"), TEXT("AttackInterval"), TEXT("ReviveChannelSeconds"), TEXT("ReviveRange"), TEXT("ReviveHealthPercent"), TEXT("RespawnDelay") };
		S.RequiredRows = { TEXT("Companion_Mu"), TEXT("Companion_Man"), TEXT("Companion_He") };
		Specs.Add(S);
	}
	{
		// S4 新增第 14 张表：Boss 招式参数。
		FTableSpec S;
		S.Name = TEXT("BossSkills"); S.RowStruct = FTrainBossSkillRow::StaticStruct(); S.bRequiredTable = true;
		S.RequiredColumns = { TEXT("OwnerEnemyId"), TEXT("DisplayName"), TEXT("Pattern"), TEXT("CooldownSeconds"), TEXT("TelegraphSeconds"), TEXT("Damage"), TEXT("Range"), TEXT("Radius"), TEXT("ConeAngleDegrees"), TEXT("ProjectileSpeed"), TEXT("Description") };
		S.FloatColumns = { TEXT("CooldownSeconds"), TEXT("TelegraphSeconds"), TEXT("Damage"), TEXT("Range"), TEXT("Radius"), TEXT("ConeAngleDegrees"), TEXT("ProjectileSpeed") };
		Specs.Add(S);
	}
	{
		// S4 新增第 15 张表：副本参数。
		FTableSpec S;
		S.Name = TEXT("Dungeons"); S.RowStruct = FTrainDungeonRow::StaticStruct(); S.bRequiredTable = true;
		S.RequiredColumns = { TEXT("DisplayName"), TEXT("RequiredGlory"), TEXT("TimeLimitSeconds"), TEXT("ReviveCount"), TEXT("ReviveDelaySeconds"), TEXT("RescueHoldSeconds"), TEXT("AggroWindowSeconds"), TEXT("Wave1Enemies"), TEXT("Wave2Boss"), TEXT("Wave3Boss"), TEXT("Description") };
		S.FloatColumns = { TEXT("RequiredGlory"), TEXT("TimeLimitSeconds"), TEXT("ReviveDelaySeconds"), TEXT("RescueHoldSeconds"), TEXT("AggroWindowSeconds") };
		S.IntColumns = { TEXT("ReviveCount") };
		S.RequiredRows = { TEXT("Dungeon_S4") };
		Specs.Add(S);
	}
	{
		// S5 新增第 16 张表：英雄武器。
		FTableSpec S;
		S.Name = TEXT("Weapons"); S.RowStruct = FTrainWeaponRow::StaticStruct(); S.bRequiredTable = true;
		S.RequiredColumns = { TEXT("HeroId"), TEXT("DisplayName"), TEXT("MaxLevel"), TEXT("AttackBonusPerLevel"), TEXT("UpgradeGoldCost"), TEXT("UpgradeEssenceCost"), TEXT("Description") };
		S.FloatColumns = { TEXT("AttackBonusPerLevel") };
		S.IntColumns = { TEXT("MaxLevel"), TEXT("UpgradeGoldCost"), TEXT("UpgradeEssenceCost") };
		S.RequiredRows = { TEXT("Weapon_Hero01"), TEXT("Weapon_Hero02") };
		Specs.Add(S);
	}
	{
		// S5 新增第 17 张表：流脉天赋。
		FTableSpec S;
		S.Name = TEXT("Talents"); S.RowStruct = FTrainTalentRow::StaticStruct(); S.bRequiredTable = true;
		S.RequiredColumns = { TEXT("HeroId"), TEXT("FlowId"), TEXT("UnlockLevel"), TEXT("ChoiceGroup"), TEXT("DisplayName"), TEXT("Stat"), TEXT("Value"), TEXT("Description") };
		S.FloatColumns = { TEXT("Value") };
		S.IntColumns = { TEXT("UnlockLevel") };
		S.RequiredRows = { TEXT("Talent_Hero01_Fixed"), TEXT("Talent_Hero01_ChoiceA"), TEXT("Talent_Hero01_ChoiceB"), TEXT("Talent_Hero02_Fixed"), TEXT("Talent_Hero02_ChoiceA"), TEXT("Talent_Hero02_ChoiceB") };
		Specs.Add(S);
	}
	{
		// S5 新增第 18 张表：全局规则常量。
		FTableSpec S;
		S.Name = TEXT("GameRules"); S.RowStruct = FTrainGameRuleRow::StaticStruct(); S.bRequiredTable = true;
		S.RequiredColumns = { TEXT("Value"), TEXT("Description") };
		S.FloatColumns = { TEXT("Value") };
		S.RequiredRows = { TEXT("DefenseCurveK"), TEXT("MaxCritRate"), TEXT("MaxCooldownReduction"), TEXT("MailboxCapacity"), TEXT("MailExpireDays") };
		Specs.Add(S);
	}
	{
		// S6 新增第 19 张表：合成配方。
		FTableSpec S;
		S.Name = TEXT("Recipes"); S.RowStruct = FTrainRecipeRow::StaticStruct(); S.bRequiredTable = true;
		S.RequiredColumns = { TEXT("DisplayName"), TEXT("OutputKind"), TEXT("OutputId"), TEXT("OutputCount"), TEXT("GloryLevel"), TEXT("AffixLevel"), TEXT("Input1Id"), TEXT("Input1Count"), TEXT("Input2Id"), TEXT("Input2Count"), TEXT("GoldCost"), TEXT("EssenceCost"), TEXT("Description") };
		S.IntColumns = { TEXT("OutputCount"), TEXT("GloryLevel"), TEXT("AffixLevel"), TEXT("Input1Count"), TEXT("Input2Count"), TEXT("GoldCost"), TEXT("EssenceCost") };
		S.RequiredRows = { TEXT("Recipe_Equip_EmberHead"), TEXT("Recipe_Equip_FrostBoots"), TEXT("Recipe_Gem_Frost"), TEXT("Recipe_Gem_Flame") };
		Specs.Add(S);
	}

	struct FLoadedRaw
	{
		FString Name;
		FString Text;
		TArray<TArray<FString>> Rows;
		TArray<FString> RawLines;
		TMap<FString, int32> ColIndex;
	};

	TMap<FString, FLoadedRaw> RawTables;
	TMap<FString, TArray<FString>> LoadedErrors;

	for (const FTableSpec& Spec : Specs)
	{
		FLoadedRaw Raw;
		Raw.Name = Spec.Name;
		const FString Path = FPaths::Combine(InDirectory, FString(Spec.Name) + TEXT(".csv"));
		if (!FFileHelper::LoadFileToString(Raw.Text, *Path))
		{
			if (Spec.bRequiredTable)
			{
				LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：%s 缺少文件 %s.csv"), Spec.Name, Spec.Name));
			}
			else
			{
				LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：%s 缺少文件 %s.csv"), Spec.Name, Spec.Name));
			}
			continue;
		}

		TArray<TArray<FString>> LinesCells;
		ParseRawTable(Spec.Name, Raw.Text, LinesCells, Raw.RawLines);
		if (LinesCells.Num() == 0)
		{
			LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：%s 文件为空"), Spec.Name));
			continue;
		}

		TArray<FString> Headers = LinesCells[0];
		for (int32 c = 0; c < Headers.Num(); ++c)
		{
			Headers[c] = Headers[c].TrimStartAndEnd();
		}
		for (int32 c = 0; c < Headers.Num(); ++c)
		{
			Raw.ColIndex.Add(Headers[c], c);
		}

		// 必需列
		for (const FString& Col : Spec.RequiredColumns)
		{
			if (!Raw.ColIndex.Contains(Col))
			{
				LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：%s 缺少必需列 %s"), Spec.Name, *Col));
			}
		}

		// 行校验
		TSet<FString> SeenIds;
		TArray<int32> SkippedRowIndices;
		for (int32 r = 1; r < LinesCells.Num(); ++r)
		{
			const TArray<FString>& Cells = LinesCells[r];
			const int32 LineNo = r + 1;
			if (Cells.Num() != Headers.Num())
			{
				LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：%s 第 %d 行列数与表头不一致"), Spec.Name, LineNo));
				continue;
			}
			FString Id = Cells[0].TrimStartAndEnd();
			if (!IsValidId(Id))
			{
				LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：%s 第 %d 行 ID 为空或含非法字符"), Spec.Name, LineNo));
			}
			else if (SeenIds.Contains(Id))
			{
				LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：%s 存在重复 ID：%s"), Spec.Name, *Id));
			}
			SeenIds.Add(Id);

			for (const FString& Col : Spec.FloatColumns)
			{
				const int32* Index = Raw.ColIndex.Find(Col);
				if (!Index || !Spec.RequiredColumns.Contains(Col)) { continue; }
				if (Spec.AllowEmptyColumns.Contains(Col) && Cells[*Index].TrimStartAndEnd().IsEmpty()) { continue; }
				double V = 0.0;
				if (!TryParseNumber(Cells[*Index], V))
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：%s 行 %s 的 %s 不是有效数字"), Spec.Name, *Id, *Col));
				}
				else if (V < 0.0)
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：%s 行 %s 的 %s 不能为负"), Spec.Name, *Id, *Col));
				}
			}
			for (const FString& Col : Spec.IntColumns)
			{
				const int32* Index = Raw.ColIndex.Find(Col);
				if (!Index || !Spec.RequiredColumns.Contains(Col)) { continue; }
				if (Spec.AllowEmptyColumns.Contains(Col) && Cells[*Index].TrimStartAndEnd().IsEmpty()) { continue; }
				int64 V = 0;
				if (!TryParseInteger(Cells[*Index], V))
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：%s 行 %s 的 %s 不是有效整数"), Spec.Name, *Id, *Col));
				}
				else if (V < 0 && Col != TEXT("DungeonLimit"))
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：%s 行 %s 的 %s 不能为负"), Spec.Name, *Id, *Col));
				}
			}
		}
	}

	// 跨表引用与 S1 必需行（仅在前面的基本校验通过或仍可判断时执行）
	auto FindRawValue = [&RawTables](const FString& Table, const FString& Id, const FString& Col) -> FString
	{
		const FLoadedRaw* T = RawTables.Find(Table);
		if (!T) { return FString(); }
		const int32* ColIdx = T->ColIndex.Find(Col);
		if (!ColIdx) { return FString(); }
		for (const TArray<FString>& Cells : T->Rows)
		{
			if (Cells.Num() > 0 && Cells[0].TrimStartAndEnd() == Id && Cells.IsValidIndex(*ColIdx))
			{
				return Cells[*ColIdx];
			}
		}
		return FString();
	};

	// 注意：RawTables 尚未填充（上面循环里仅校验未保存？）——在下面统一填入。
	// 这里重新读取所有表文件构建 RawTables 以避免结构混乱。
	for (const FTableSpec& Spec : Specs)
	{
		FLoadedRaw Raw;
		Raw.Name = Spec.Name;
		const FString Path = FPaths::Combine(InDirectory, FString(Spec.Name) + TEXT(".csv"));
		if (!FFileHelper::LoadFileToString(Raw.Text, *Path))
		{
			continue;
		}
		TArray<TArray<FString>> Cells;
		ParseRawTable(Spec.Name, Raw.Text, Cells, Raw.RawLines);
		if (Cells.Num() > 0)
		{
			TArray<FString> Headers = Cells[0];
			for (int32 c = 0; c < Headers.Num(); ++c)
			{
				Headers[c] = Headers[c].TrimStartAndEnd();
				Raw.ColIndex.Add(Headers[c], c);
			}
			for (int32 r = 1; r < Cells.Num(); ++r)
			{
				Raw.Rows.Add(Cells[r]);
			}
		}
		RawTables.Add(Spec.Name, MoveTemp(Raw));
	}

	// S1 必需行
	{
		FLoadedRaw* Heroes = RawTables.Find(TEXT("Heroes"));
		FLoadedRaw* Skills = RawTables.Find(TEXT("Skills"));
		FLoadedRaw* Enemies = RawTables.Find(TEXT("Enemies"));
		for (const TCHAR* Req : { TEXT("Hero01"), TEXT("Hero02") })
		{
			bool bFound = false;
			if (Heroes)
			{
				for (const TArray<FString>& Cells : Heroes->Rows)
				{
					if (Cells.Num() > 0 && Cells[0].TrimStartAndEnd() == Req) { bFound = true; break; }
				}
			}
			if (!bFound) { LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Heroes 缺少必需行 %s"), Req)); }
		}
		for (const TCHAR* Req : { TEXT("BasicAttack"), TEXT("QSkill"), TEXT("Dodge"), TEXT("DodgeAttack") })
		{
			bool bFound = false;
			if (Skills)
			{
				for (const TArray<FString>& Cells : Skills->Rows)
				{
					if (Cells.Num() > 0 && Cells[0].TrimStartAndEnd() == Req) { bFound = true; break; }
				}
			}
			if (!bFound) { LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Skills 缺少必需行 %s"), Req)); }
		}
		if (Enemies)
		{
			bool bFound = false;
			for (const TArray<FString>& Cells : Enemies->Rows)
			{
				if (Cells.Num() > 0 && Cells[0].TrimStartAndEnd() == TEXT("TrainingDummy")) { bFound = true; break; }
			}
			if (!bFound) { LoadErrors.Add(TEXT("数据表校验失败：Enemies 缺少必需行 TrainingDummy")); }
		}
	}

	// S3 Companions 必需行、引用与语义
	{
		auto RowExists = [&RawTables](const TCHAR* TableName, const FString& Id) -> bool
		{
			const FLoadedRaw* T = RawTables.Find(TableName);
			if (!T || Id.IsEmpty()) { return false; }
			for (const TArray<FString>& Cells : T->Rows)
			{
				if (Cells.Num() > 0 && Cells[0].TrimStartAndEnd() == Id) { return true; }
			}
			return false;
		};
		if (FLoadedRaw* Companions = RawTables.Find(TEXT("Companions")))
		{
			for (const TCHAR* Req : { TEXT("Companion_Mu"), TEXT("Companion_Man"), TEXT("Companion_He") })
			{
				if (!RowExists(TEXT("Companions"), Req))
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Companions 缺少必需行 %s"), Req));
				}
			}
			auto GetCell = [Companions](const TArray<FString>& Cells, const TCHAR* Col) -> FString
			{
				const int32* Idx = Companions->ColIndex.Find(Col);
				return (Idx && Cells.IsValidIndex(*Idx)) ? Cells[*Idx].TrimStartAndEnd() : FString();
			};
			auto GetNum = [Companions](const TArray<FString>& Cells, const TCHAR* Col) -> double
			{
				const int32* Idx = Companions->ColIndex.Find(Col);
				double V = 0.0;
				if (Idx && Cells.IsValidIndex(*Idx)) { TryParseNumber(Cells[*Idx], V); }
				return V;
			};
			for (const TArray<FString>& Cells : Companions->Rows)
			{
				if (Cells.Num() == 0) { continue; }
				const FString Id = Cells[0].TrimStartAndEnd();
				const FString HeroId = GetCell(Cells, TEXT("HeroDefinitionId"));
				if (!RowExists(TEXT("Heroes"), HeroId))
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Companions 行 %s 引用了不存在的英雄 %s"), *Id, *HeroId));
				}
				const FString BasicSkill = GetCell(Cells, TEXT("BasicAttackSkillId"));
				if (!RowExists(TEXT("Skills"), BasicSkill))
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Companions 行 %s 引用了不存在的技能 %s"), *Id, *BasicSkill));
				}
				const FString Skill = GetCell(Cells, TEXT("SkillSkillId"));
				if (!RowExists(TEXT("Skills"), Skill))
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Companions 行 %s 引用了不存在的技能 %s"), *Id, *Skill));
				}
				if (GetCell(Cells, TEXT("DisplayName")).IsEmpty())
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Companions 行 %s 的 DisplayName 为空"), *Id));
				}
				if (GetNum(Cells, TEXT("AttackRange")) <= 0.0 || GetNum(Cells, TEXT("AttackInterval")) <= 0.0 ||
					GetNum(Cells, TEXT("ReviveChannelSeconds")) <= 0.0 || GetNum(Cells, TEXT("ReviveRange")) <= 0.0 ||
					GetNum(Cells, TEXT("RespawnDelay")) <= 0.0)
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Companions 行 %s 的攻击范围/间隔/复活读条/范围/重生延迟必须大于 0"), *Id));
				}
			}
		}
	}

	// 技能标签合法性与 S1 语义
	if (FLoadedRaw* Skills = RawTables.Find(TEXT("Skills")))
	{
		const int32* TagCol = Skills->ColIndex.Find(TEXT("AbilityTag"));
		const int32* IdCol = nullptr;
		for (const TArray<FString>& Cells : Skills->Rows)
		{
			if (Cells.Num() == 0) { continue; }
			const FString Id = Cells[0].TrimStartAndEnd();
			FString Tag;
			if (TagCol && Cells.IsValidIndex(*TagCol))
			{
				Tag = Cells[*TagCol].TrimStartAndEnd();
			}
			if (!Tag.IsEmpty() && AbilityClassForTag(Tag) == nullptr)
			{
				LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Skills 行 %s 的 AbilityTag 非法：%s"), *Id, *Tag));
			}
			// DodgeAttack 是被动状态（无 AbilityTag），其余 S1 主动技能必须有可用标签。
			if (Id == TEXT("BasicAttack") || Id == TEXT("QSkill") || Id == TEXT("Dodge"))
			{
				if (Tag.IsEmpty())
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Skills 行 %s 的 AbilityTag 为空"), *Id));
				}
			}
		}
	}
	if (FLoadedRaw* Heroes = RawTables.Find(TEXT("Heroes")))
	{
		const int32* AbilCol = Heroes->ColIndex.Find(TEXT("DefaultAbilities"));
		if (AbilCol)
		{
			for (const TArray<FString>& Cells : Heroes->Rows)
			{
				if (Cells.Num() == 0) { continue; }
				const FString HeroId = Cells[0].TrimStartAndEnd();
				if (!Cells.IsValidIndex(*AbilCol)) { continue; }
				for (const FString& SkillId : SplitAbilityIds(Cells[*AbilCol]))
				{
					const FString Tag = FindRawValue(TEXT("Skills"), SkillId, TEXT("AbilityTag")).TrimStartAndEnd();
					if (Tag.IsEmpty())
					{
						LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Heroes 行 %s 引用了不存在的技能 %s"), *HeroId, *SkillId));
					}
					else if (AbilityClassForTag(Tag) == nullptr)
					{
						LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Heroes 行 %s 引用的技能 %s 无法映射能力类"), *HeroId, *SkillId));
					}
				}
			}
		}
	}
	if (FLoadedRaw* Enemies = RawTables.Find(TEXT("Enemies")))
	{
		const int32* MaxHealthCol = Enemies->ColIndex.Find(TEXT("MaxHealth"));
		for (const TArray<FString>& Cells : Enemies->Rows)
		{
			if (Cells.Num() == 0 || Cells[0].TrimStartAndEnd() != TEXT("TrainingDummy")) { continue; }
			double V = 0.0;
			if (MaxHealthCol && Cells.IsValidIndex(*MaxHealthCol) && TryParseNumber(Cells[*MaxHealthCol], V) && V <= 0.0)
			{
				LoadErrors.Add(TEXT("数据表校验失败：Enemies 行 TrainingDummy 的 MaxHealth 必须大于 0"));
			}
		}
	}

	// 语义：冷却/间隔/持续 > 0
	if (FLoadedRaw* Skills = RawTables.Find(TEXT("Skills")))
	{
		auto GetNum = [&Skills](const TArray<FString>& Cells, const TCHAR* Col) -> double
		{
			const int32* Idx = Skills->ColIndex.Find(Col);
			double V = 0.0;
			if (Idx && Cells.IsValidIndex(*Idx)) { TryParseNumber(Cells[*Idx], V); }
			return V;
		};
		for (const TArray<FString>& Cells : Skills->Rows)
		{
			if (Cells.Num() == 0) { continue; }
			const FString Id = Cells[0].TrimStartAndEnd();
			if (Id == TEXT("BasicAttack") && GetNum(Cells, TEXT("AttackInterval")) <= 0.0)
			{
				LoadErrors.Add(TEXT("数据表校验失败：Skills 行 BasicAttack 的 AttackInterval 必须大于 0"));
			}
			if (Id == TEXT("QSkill") && GetNum(Cells, TEXT("CooldownSeconds")) <= 0.0)
			{
				LoadErrors.Add(TEXT("数据表校验失败：Skills 行 QSkill 的 CooldownSeconds 必须大于 0"));
			}
			if (Id == TEXT("Dodge") && GetNum(Cells, TEXT("InvincibleSeconds")) <= 0.0)
			{
				LoadErrors.Add(TEXT("数据表校验失败：Skills 行 Dodge 的 InvincibleSeconds 必须大于 0"));
			}
			if (Id == TEXT("DodgeAttack") && GetNum(Cells, TEXT("DurationSeconds")) <= 0.0)
			{
				LoadErrors.Add(TEXT("数据表校验失败：Skills 行 DodgeAttack 的 DurationSeconds 必须大于 0"));
			}
		}
	}
	if (FLoadedRaw* Enemies = RawTables.Find(TEXT("Enemies")))
	{
		auto GetNum = [&Enemies](const TArray<FString>& Cells, const TCHAR* Col) -> double
		{
			const int32* Idx = Enemies->ColIndex.Find(Col);
			double V = 0.0;
			if (Idx && Cells.IsValidIndex(*Idx)) { TryParseNumber(Cells[*Idx], V); }
			return V;
		};
		for (const TArray<FString>& Cells : Enemies->Rows)
		{
			if (Cells.Num() == 0 || Cells[0].TrimStartAndEnd() != TEXT("TrainingDummy")) { continue; }
			if (GetNum(Cells, TEXT("AttackInterval")) <= 0.0 || GetNum(Cells, TEXT("AttackWindup")) <= 0.0 || GetNum(Cells, TEXT("AttackRange")) <= 0.0)
			{
				LoadErrors.Add(TEXT("数据表校验失败：Enemies 行 TrainingDummy 的攻击间隔/前摇/范围必须大于 0"));
			}
		}
	}

	// ===== S4 数据表校验：Enemies 新列、Bosses、BossSkills、Dungeons、Roles、Skills、Drops =====
	{
		auto RowExistsIn = [&RawTables](const TCHAR* TableName, const FString& Id) -> bool
		{
			const FLoadedRaw* T = RawTables.Find(TableName);
			if (!T || Id.IsEmpty()) { return false; }
			for (const TArray<FString>& Cells : T->Rows)
			{
				if (Cells.Num() > 0 && Cells[0].TrimStartAndEnd() == Id) { return true; }
			}
			return false;
		};
		auto GetCellIn = [&RawTables](const FLoadedRaw* T, const TArray<FString>& Cells, const TCHAR* Col) -> FString
		{
			if (!T) { return FString(); }
			const int32* Idx = T->ColIndex.Find(Col);
			return (Idx && Cells.IsValidIndex(*Idx)) ? Cells[*Idx].TrimStartAndEnd() : FString();
		};
		auto GetNumIn = [&GetCellIn](const FLoadedRaw* T, const TArray<FString>& Cells, const TCHAR* Col) -> double
		{
			double V = 0.0;
			TryParseNumber(GetCellIn(T, Cells, Col), V);
			return V;
		};

		// Enemies：必需行、行为取值与语义
		TSet<FString> EnemyIds;
		TSet<FString> SmallMobIds;
		if (FLoadedRaw* Enemies = RawTables.Find(TEXT("Enemies")))
		{
			for (const TCHAR* Req : { TEXT("TrainingDummy"), TEXT("Mob_Melee"), TEXT("Mob_Ranged"), TEXT("Mob_Charge") })
			{
				if (!RowExistsIn(TEXT("Enemies"), Req))
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Enemies 缺少必需行 %s"), Req));
				}
			}
			for (const TArray<FString>& Cells : Enemies->Rows)
			{
				if (Cells.Num() == 0) { continue; }
				const FString Id = Cells[0].TrimStartAndEnd();
				EnemyIds.Add(Id);
				const FString Behavior = GetCellIn(Enemies, Cells, TEXT("Behavior"));
				if (!Behavior.IsEmpty() && Behavior != TEXT("Dummy") && Behavior != TEXT("Melee") && Behavior != TEXT("Ranged") && Behavior != TEXT("Charge"))
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Enemies 行 %s 的 Behavior 非法：%s"), *Id, *Behavior));
				}
				const bool bSmallMob = (Id == TEXT("Mob_Melee") || Id == TEXT("Mob_Ranged") || Id == TEXT("Mob_Charge"));
				if (bSmallMob)
				{
					SmallMobIds.Add(Id);
					if (Behavior != TEXT("Melee") && Behavior != TEXT("Ranged") && Behavior != TEXT("Charge"))
					{
						LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Enemies 行 %s 的 Behavior 必须为 Melee/Ranged/Charge"), *Id));
					}
					const double MaxHealth = GetNumIn(Enemies, Cells, TEXT("MaxHealth"));
					const double AttackDamage = GetNumIn(Enemies, Cells, TEXT("AttackDamage"));
					const double AttackWindup = GetNumIn(Enemies, Cells, TEXT("AttackWindup"));
					const double AttackInterval = GetNumIn(Enemies, Cells, TEXT("AttackInterval"));
					if (MaxHealth <= 0.0 || AttackDamage < 0.0 || AttackWindup <= 0.0 || AttackInterval <= 0.0)
					{
						LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Enemies 行 %s 的生命/前摇/间隔必须大于 0 且伤害不能为负"), *Id));
					}
					if (Behavior == TEXT("Melee") && GetNumIn(Enemies, Cells, TEXT("AggroRange")) <= 0.0)
					{
						LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Enemies 行 %s 的 AggroRange 必须大于 0"), *Id));
					}
					if (Behavior == TEXT("Ranged") && (GetNumIn(Enemies, Cells, TEXT("ProjectileSpeed")) <= 0.0 || GetNumIn(Enemies, Cells, TEXT("AttackRange")) <= 0.0 || GetNumIn(Enemies, Cells, TEXT("AggroRange")) <= 0.0))
					{
						LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Enemies 行 %s 的 ProjectileSpeed/AttackRange/AggroRange 必须大于 0"), *Id));
					}
					if (Behavior == TEXT("Charge") && (GetNumIn(Enemies, Cells, TEXT("ChargeDistance")) <= 0.0 || GetNumIn(Enemies, Cells, TEXT("ChargeSpeed")) <= 0.0 || GetNumIn(Enemies, Cells, TEXT("AggroRange")) <= 0.0))
					{
						LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Enemies 行 %s 的 ChargeDistance/ChargeSpeed/AggroRange 必须大于 0"), *Id));
					}
					if (GetNumIn(Enemies, Cells, TEXT("RespawnDelay")) <= 0.0)
					{
						LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Enemies 行 %s 的 RespawnDelay 必须大于 0"), *Id));
					}
				}
			}
		}

		// Bosses：必需行与语义
		TSet<FString> BossIds;
		TSet<FString> BossSkillOwners;
		if (FLoadedRaw* Bosses = RawTables.Find(TEXT("Bosses")))
		{
			for (const TCHAR* Req : { TEXT("Boss_1"), TEXT("Boss_2") })
			{
				if (!RowExistsIn(TEXT("Bosses"), Req))
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Bosses 缺少必需行 %s"), Req));
				}
			}
			for (const TArray<FString>& Cells : Bosses->Rows)
			{
				if (Cells.Num() == 0) { continue; }
				const FString Id = Cells[0].TrimStartAndEnd();
				BossIds.Add(Id);
				if (GetNumIn(Bosses, Cells, TEXT("MaxHealth")) <= 0.0 || GetNumIn(Bosses, Cells, TEXT("Toughness")) <= 0.0 ||
					GetNumIn(Bosses, Cells, TEXT("BreakDuration")) <= 0.0 || GetNumIn(Bosses, Cells, TEXT("TimeLimitSeconds")) <= 0.0)
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Bosses 行 %s 的生命/韧性/虚弱时长/时限必须大于 0"), *Id));
				}
				const double Bonus = GetNumIn(Bosses, Cells, TEXT("BreakDamageBonus"));
				if (Bonus < 0.0 || Bonus > 1.0)
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Bosses 行 %s 的 BreakDamageBonus 必须在 [0,1]"), *Id));
				}
				int64 Phase = 0;
				if (!TryParseInteger(GetCellIn(Bosses, Cells, TEXT("PhaseCount")), Phase) || Phase < 1)
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Bosses 行 %s 的 PhaseCount 必须大于等于 1"), *Id));
				}
			}
		}

		// BossSkills：Pattern、尺寸字段、Owner 引用与每 Boss 至少 3 招
		TMap<FString, int32> BossSkillCounts;
		if (FLoadedRaw* BossSkills = RawTables.Find(TEXT("BossSkills")))
		{
			for (const TArray<FString>& Cells : BossSkills->Rows)
			{
				if (Cells.Num() == 0) { continue; }
				const FString Id = Cells[0].TrimStartAndEnd();
				const FString Owner = GetCellIn(BossSkills, Cells, TEXT("OwnerEnemyId"));
				if (!BossIds.Contains(Owner))
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：BossSkills 行 %s 引用了不存在的 Boss %s"), *Id, *Owner));
				}
				BossSkillCounts.FindOrAdd(Owner)++;
				const FString Pattern = GetCellIn(BossSkills, Cells, TEXT("Pattern"));
				const bool bPatternOk = (Pattern == TEXT("Circle") || Pattern == TEXT("Line") || Pattern == TEXT("Cone") || Pattern == TEXT("Projectile"));
				if (!bPatternOk)
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：BossSkills 行 %s 的 Pattern 非法：%s"), *Id, *Pattern));
				}
				if (GetNumIn(BossSkills, Cells, TEXT("CooldownSeconds")) <= 0.0 || GetNumIn(BossSkills, Cells, TEXT("TelegraphSeconds")) <= 0.0)
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：BossSkills 行 %s 的 CooldownSeconds/TelegraphSeconds 必须大于 0"), *Id));
				}
				if (bPatternOk)
				{
					const double Range = GetNumIn(BossSkills, Cells, TEXT("Range"));
					const double Radius = GetNumIn(BossSkills, Cells, TEXT("Radius"));
					const double Cone = GetNumIn(BossSkills, Cells, TEXT("ConeAngleDegrees"));
					const double Speed = GetNumIn(BossSkills, Cells, TEXT("ProjectileSpeed"));
					if (Pattern == TEXT("Circle") && Radius <= 0.0)
					{
						LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：BossSkills 行 %s（Circle）的 Radius 必须大于 0"), *Id));
					}
					else if (Pattern == TEXT("Line") && (Range <= 0.0 || Radius <= 0.0))
					{
						LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：BossSkills 行 %s（Line）的 Range/Radius 必须大于 0"), *Id));
					}
					else if (Pattern == TEXT("Cone") && (Range <= 0.0 || Cone <= 0.0))
					{
						LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：BossSkills 行 %s（Cone）的 Range/ConeAngleDegrees 必须大于 0"), *Id));
					}
					else if (Pattern == TEXT("Projectile") && (Range <= 0.0 || Speed <= 0.0))
					{
						LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：BossSkills 行 %s（Projectile）的 Range/ProjectileSpeed 必须大于 0"), *Id));
					}
				}
				BossSkillOwners.Add(Owner);
			}
			for (const FString& BossId : BossIds)
			{
				const int32 Count = BossSkillCounts.FindRef(BossId);
				if (Count < 3)
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：BossSkills 中 Boss %s 的招式少于 3 个（实际 %d）"), *BossId, Count));
				}
			}
		}

		// Dungeons：必需行、语义与波次引用
		TSet<FString> DungeonIds;
		if (FLoadedRaw* Dungeons = RawTables.Find(TEXT("Dungeons")))
		{
			if (!RowExistsIn(TEXT("Dungeons"), TEXT("Dungeon_S4")))
			{
				LoadErrors.Add(TEXT("数据表校验失败：Dungeons 缺少必需行 Dungeon_S4"));
			}
			for (const TArray<FString>& Cells : Dungeons->Rows)
			{
				if (Cells.Num() == 0) { continue; }
				const FString Id = Cells[0].TrimStartAndEnd();
				DungeonIds.Add(Id);
				int64 ReviveCount = 0;
				if (!TryParseInteger(GetCellIn(Dungeons, Cells, TEXT("ReviveCount")), ReviveCount) || ReviveCount <= 0)
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Dungeons 行 %s 的 ReviveCount 必须大于 0"), *Id));
				}
				if (GetNumIn(Dungeons, Cells, TEXT("TimeLimitSeconds")) <= 0.0)
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Dungeons 行 %s 的 TimeLimitSeconds 必须大于 0"), *Id));
				}
				if (GetNumIn(Dungeons, Cells, TEXT("ReviveDelaySeconds")) <= 0.0 || GetNumIn(Dungeons, Cells, TEXT("RescueHoldSeconds")) <= 0.0)
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Dungeons 行 %s 的 ReviveDelaySeconds/RescueHoldSeconds 必须大于 0"), *Id));
				}
				for (const FString& EnemyId : SplitAbilityIds(GetCellIn(Dungeons, Cells, TEXT("Wave1Enemies"))))
				{
					if (!EnemyIds.Contains(EnemyId) || !SmallMobIds.Contains(EnemyId))
					{
						LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Dungeons 行 %s 的 Wave1Enemies 引用了不存在或非法的小怪 %s"), *Id, *EnemyId));
					}
				}
				const FString Wave2 = GetCellIn(Dungeons, Cells, TEXT("Wave2Boss"));
				const FString Wave3 = GetCellIn(Dungeons, Cells, TEXT("Wave3Boss"));
				if (!BossIds.Contains(Wave2))
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Dungeons 行 %s 的 Wave2Boss 引用了不存在的 Boss %s"), *Id, *Wave2));
				}
				if (!BossIds.Contains(Wave3))
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Dungeons 行 %s 的 Wave3Boss 引用了不存在的 Boss %s"), *Id, *Wave3));
				}
			}
		}

		// Roles：EffectMode ∈ {Self, Team}
		if (FLoadedRaw* Roles = RawTables.Find(TEXT("Roles")))
		{
			for (const TArray<FString>& Cells : Roles->Rows)
			{
				if (Cells.Num() == 0) { continue; }
				const FString Id = Cells[0].TrimStartAndEnd();
				const FString Mode = GetCellIn(Roles, Cells, TEXT("EffectMode"));
				if (Mode != TEXT("Self") && Mode != TEXT("Team"))
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Roles 行 %s 的 EffectMode 必须为 Self 或 Team（实际 %s）"), *Id, *Mode));
				}
			}
		}

		// Drops：概率/数量/权重与宝箱 SourceId 引用
		if (FLoadedRaw* Drops = RawTables.Find(TEXT("Drops")))
		{
			TMap<FString, int32> ChestEquipCounts;
			for (const TArray<FString>& Cells : Drops->Rows)
			{
				if (Cells.Num() == 0) { continue; }
				const FString Id = Cells[0].TrimStartAndEnd();
				const double DropChance = GetNumIn(Drops, Cells, TEXT("DropChance"));
				const double Weight = GetNumIn(Drops, Cells, TEXT("Weight"));
				if (DropChance < 0.0 || DropChance > 1.0)
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Drops 行 %s 的 DropChance 必须在 [0,1]"), *Id));
				}
				if (Weight <= 0.0)
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Drops 行 %s 的 Weight 必须大于 0"), *Id));
				}
				int64 MinCount = 0, MaxCount = 0;
				const bool bMinParsed = TryParseInteger(GetCellIn(Drops, Cells, TEXT("MinCount")), MinCount);
				const bool bMaxParsed = TryParseInteger(GetCellIn(Drops, Cells, TEXT("MaxCount")), MaxCount);
				if (!bMinParsed || !bMaxParsed || MinCount < 1 || MinCount > MaxCount)
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Drops 行 %s 的 MinCount/MaxCount 非法（MinCount 必须 >= 1 且不能大于 MaxCount）"), *Id));
				}
				const FString SourceType = GetCellIn(Drops, Cells, TEXT("SourceType"));
				const FString SourceId = GetCellIn(Drops, Cells, TEXT("SourceId"));
				if (SourceType == TEXT("Chest"))
				{
					if (!DungeonIds.Contains(SourceId))
					{
						LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Drops 行 %s 的宝箱 SourceId 引用了不存在的副本 %s"), *Id, *SourceId));
					}
					if (GetCellIn(Drops, Cells, TEXT("ItemType")) == TEXT("Equipment") && DropChance > 0.0)
					{
						ChestEquipCounts.FindOrAdd(SourceId)++;
					}
				}
			}
			for (const FString& DungeonId : DungeonIds)
			{
				if (ChestEquipCounts.FindRef(DungeonId) < 1)
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Dungeons 行 %s 缺少 Equipment 且 DropChance>0 的宝箱掉落行"), *DungeonId));
				}
			}
		}
	}

	// ===== S5 数据表校验 =====
	{
		auto RowExistsIn = [&RawTables](const TCHAR* TableName, const FString& Id) -> bool
		{
			const FLoadedRaw* T = RawTables.Find(TableName);
			if (!T || Id.IsEmpty()) { return false; }
			for (const TArray<FString>& Cells : T->Rows)
			{
				if (Cells.Num() > 0 && Cells[0].TrimStartAndEnd() == Id) { return true; }
			}
			return false;
		};
		auto GetCellIn = [&RawTables](const FLoadedRaw* T, const TArray<FString>& Cells, const TCHAR* Col) -> FString
		{
			if (!T) { return FString(); }
			const int32* Idx = T->ColIndex.Find(Col);
			return (Idx && Cells.IsValidIndex(*Idx)) ? Cells[*Idx].TrimStartAndEnd() : FString();
		};
		auto GetNumIn = [&GetCellIn](const FLoadedRaw* T, const TArray<FString>& Cells, const TCHAR* Col) -> double
		{
			double V = 0.0;
			TryParseNumber(GetCellIn(T, Cells, Col), V);
			return V;
		};
		auto RequireRows = [&](const TCHAR* TableName, const TArray<FString>& Req)
		{
			for (const FString& Id : Req)
			{
				if (!RowExistsIn(TableName, Id))
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：%s 缺少必需行 %s"), TableName, *Id));
				}
			}
		};

		struct FAttrRange { double Default = 0.0; double Min = 0.0; double Max = 0.0; };
		TMap<FString, FAttrRange> AttrRanges;
		if (FLoadedRaw* Attributes = RawTables.Find(TEXT("Attributes")))
		{
			for (const TArray<FString>& Cells : Attributes->Rows)
			{
				if (Cells.Num() == 0) { continue; }
				const FString Id = Cells[0].TrimStartAndEnd();
				const double Default = GetNumIn(Attributes, Cells, TEXT("DefaultValue"));
				const double Min = GetNumIn(Attributes, Cells, TEXT("Min"));
				const double Max = GetNumIn(Attributes, Cells, TEXT("Max"));
				AttrRanges.Add(Id, FAttrRange{Default, Min, Max});
				if (Min > Default || Default > Max)
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Attributes 行 %s 必须满足 Min ≤ DefaultValue ≤ Max"), *Id));
				}
				if (Id == TEXT("ElementBonus"))
				{
					LoadErrors.Add(TEXT("数据表校验失败：Attributes 不应包含已删除的 ElementBonus 行"));
				}
			}
			RequireRows(TEXT("Attributes"), { TEXT("MaxHealth"), TEXT("Attack"), TEXT("Defense"), TEXT("CritRate"), TEXT("CritDamage"), TEXT("PhysicalBonus"), TEXT("FireBonus"), TEXT("IceBonus"), TEXT("LightningBonus"), TEXT("FollowUpRate"), TEXT("Valor"), TEXT("BasicAttackBonus"), TEXT("SkillDamageBonus"), TEXT("UltimateDamageBonus"), TEXT("AllDamageBonus"), TEXT("BreakEfficiency"), TEXT("BreakPower"), TEXT("CooldownReduction"), TEXT("HealingPower") });
		}

		auto ParseStatText = [&](const FString& Text, const TCHAR* TableName, const FString& RowId, const TCHAR* Col) -> bool
		{
			if (Text.IsEmpty())
			{
				LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：%s 行 %s 的 %s 不能为空"), TableName, *RowId, Col));
				return false;
			}
			TArray<FString> Parts;
			Text.ParseIntoArray(Parts, TEXT(";"), false);
			if (Parts.Num() == 0)
			{
				LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：%s 行 %s 的 %s 无法解析：%s"), TableName, *RowId, Col, *Text));
				return false;
			}
			bool bOk = true;
			for (const FString& Part : Parts)
			{
				FString Key, ValueText;
				if (!Part.TrimStartAndEnd().Split(TEXT(":"), &Key, &ValueText))
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：%s 行 %s 的 %s 无法解析：%s"), TableName, *RowId, Col, *Part));
					bOk = false;
					continue;
				}
				Key = Key.TrimStartAndEnd();
				ValueText = ValueText.TrimStartAndEnd();
				const FAttrRange* Range = AttrRanges.Find(Key);
				if (!Range)
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：%s 行 %s 的 %s 引用了不存在的属性 %s"), TableName, *RowId, Col, *Key));
					bOk = false;
					continue;
				}
				double Value = 0.0;
				if (!TryParseNumber(ValueText, Value))
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：%s 行 %s 的 %s 中属性 %s 的数值非法：%s"), TableName, *RowId, Col, *Key, *ValueText));
					bOk = false;
					continue;
				}
				if (Value < Range->Min || Value > Range->Max)
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：%s 行 %s 的 %s 中属性 %s 的数值超出范围 [%g, %g]：%g"), TableName, *RowId, Col, *Key, Range->Min, Range->Max, Value));
					bOk = false;
				}
			}
			return bOk;
		};

		auto HeroFlowMatches = [&](const FString& HeroId, const FString& FlowId) -> bool
		{
			const FLoadedRaw* Heroes = RawTables.Find(TEXT("Heroes"));
			if (!Heroes) { return false; }
			for (const TArray<FString>& Cells : Heroes->Rows)
			{
				if (Cells.Num() > 0 && Cells[0].TrimStartAndEnd() == HeroId)
				{
					return GetCellIn(Heroes, Cells, TEXT("FlowId")) == FlowId;
				}
			}
			return false;
		};
		auto FlowExists = [&](const FString& FlowId, const FString& HeroId) -> bool
		{
			const FLoadedRaw* Flows = RawTables.Find(TEXT("Flows"));
			if (!Flows) { return false; }
			for (const TArray<FString>& Cells : Flows->Rows)
			{
				if (Cells.Num() == 0) { continue; }
				if (GetCellIn(Flows, Cells, TEXT("FlowId")) == FlowId && GetCellIn(Flows, Cells, TEXT("HeroId")) == HeroId)
				{
					return true;
				}
			}
			return false;
		};

		// Sets
		TMap<FString, TSet<FString>> SetSlots;
		TMap<FString, int32> SetEquipCounts;
		if (FLoadedRaw* Sets = RawTables.Find(TEXT("Sets")))
		{
			RequireRows(TEXT("Sets"), { TEXT("Set_Flame"), TEXT("Set_Frost") });
			for (const TArray<FString>& Cells : Sets->Rows)
			{
				if (Cells.Num() == 0) { continue; }
				const FString Id = Cells[0].TrimStartAndEnd();
				if (GetCellIn(Sets, Cells, TEXT("DisplayName")).IsEmpty())
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Sets 行 %s 的 DisplayName 为空"), *Id));
				}
				if (GetCellIn(Sets, Cells, TEXT("Description")).IsEmpty())
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Sets 行 %s 的 Description 为空"), *Id));
				}
				const double PieceCount = GetNumIn(Sets, Cells, TEXT("PieceCount"));
				const double Threshold2 = GetNumIn(Sets, Cells, TEXT("Threshold2"));
				const double Threshold4 = GetNumIn(Sets, Cells, TEXT("Threshold4"));
				if (PieceCount < 2.0)
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Sets 行 %s 的 PieceCount 必须 ≥ 2"), *Id));
				}
				if (Threshold2 < 1.0 || Threshold4 < Threshold2 || Threshold4 > PieceCount || Threshold2 == Threshold4)
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Sets 行 %s 的阈值必须满足 1 ≤ Threshold2 < Threshold4 ≤ PieceCount"), *Id));
				}
				ParseStatText(GetCellIn(Sets, Cells, TEXT("Effect2")), TEXT("Sets"), Id, TEXT("Effect2"));
				ParseStatText(GetCellIn(Sets, Cells, TEXT("Effect4")), TEXT("Sets"), Id, TEXT("Effect4"));
			}
		}

		// Equipment
		if (FLoadedRaw* Equipment = RawTables.Find(TEXT("Equipment")))
		{
			RequireRows(TEXT("Equipment"), { TEXT("Ember_Head"), TEXT("Ember_Chest"), TEXT("Ember_Legs"), TEXT("Ember_Boots"), TEXT("Ember_Accessory"), TEXT("Frost_Head"), TEXT("Frost_Chest"), TEXT("Frost_Legs"), TEXT("Frost_Boots"), TEXT("Frost_Accessory") });
			TSet<FString> SeenSetSlot;
			for (const TArray<FString>& Cells : Equipment->Rows)
			{
				if (Cells.Num() == 0) { continue; }
				const FString Id = Cells[0].TrimStartAndEnd();
				const FString SetId = GetCellIn(Equipment, Cells, TEXT("SetId"));
				if (!RowExistsIn(TEXT("Sets"), SetId))
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Equipment 行 %s 的 SetId 引用了不存在的套装 %s"), *Id, *SetId));
				}
				const FString Slot = GetCellIn(Equipment, Cells, TEXT("Slot"));
				const bool bValidSlot = Slot == TEXT("Head") || Slot == TEXT("Chest") || Slot == TEXT("Legs") || Slot == TEXT("Feet") || Slot == TEXT("Accessory");
				if (!bValidSlot)
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Equipment 行 %s 的 Slot 非法：%s"), *Id, *Slot));
				}
				else
				{
					const FString Key = SetId + TEXT("|") + Slot;
					if (SeenSetSlot.Contains(Key))
					{
						LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Equipment 的 (SetId, Slot) 重复：%s/%s"), *SetId, *Slot));
					}
					SeenSetSlot.Add(Key);
					SetSlots.FindOrAdd(SetId).Add(Slot);
					SetEquipCounts.FindOrAdd(SetId)++;
				}
				if (GetNumIn(Equipment, Cells, TEXT("GloryLevel")) <= 0.0)
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Equipment 行 %s 的 GloryLevel 必须大于 0"), *Id));
				}
				ParseStatText(GetCellIn(Equipment, Cells, TEXT("BaseStats")), TEXT("Equipment"), Id, TEXT("BaseStats"));
				const FString AffixType = GetCellIn(Equipment, Cells, TEXT("AffixType"));
				if (AffixType.IsEmpty() || !AttrRanges.Contains(AffixType))
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Equipment 行 %s 的 AffixType 引用了不存在的属性 %s"), *Id, *AffixType));
				}
				const double AffixLevelMin = GetNumIn(Equipment, Cells, TEXT("AffixLevelMin"));
				const double AffixLevelMax = GetNumIn(Equipment, Cells, TEXT("AffixLevelMax"));
				const double AffixValueMin = GetNumIn(Equipment, Cells, TEXT("AffixValueMin"));
				const double AffixValueMax = GetNumIn(Equipment, Cells, TEXT("AffixValueMax"));
				if (AffixLevelMin < 1.0 || AffixLevelMax < AffixLevelMin)
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Equipment 行 %s 的 AffixLevel 区间非法"), *Id));
				}
				if (AffixValueMin < 0.0 || AffixValueMin > AffixValueMax)
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Equipment 行 %s 的 AffixValue 区间非法"), *Id));
				}
				const double GemSockets = GetNumIn(Equipment, Cells, TEXT("GemSockets"));
				if (GemSockets != 0.0 && GemSockets != 1.0)
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Equipment 行 %s 的 GemSockets 必须为 0 或 1"), *Id));
				}
			}
		}
		if (FLoadedRaw* Sets = RawTables.Find(TEXT("Sets")))
		{
			for (const TArray<FString>& Cells : Sets->Rows)
			{
				if (Cells.Num() == 0) { continue; }
				const FString Id = Cells[0].TrimStartAndEnd();
				const int32 PieceCount = static_cast<int32>(GetNumIn(Sets, Cells, TEXT("PieceCount")));
				const int32 EquipCount = SetEquipCounts.FindRef(Id);
				if (PieceCount != EquipCount)
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Sets 行 %s 的 PieceCount(%d) 与 Equipment 行数(%d) 不一致"), *Id, PieceCount, EquipCount));
				}
				const TSet<FString>* Slots = SetSlots.Find(Id);
				if (!Slots || Slots->Num() != 5)
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Sets 行 %s 必须覆盖 5 个部位各 1 件"), *Id));
				}
			}
		}

		// Gems
		if (FLoadedRaw* Gems = RawTables.Find(TEXT("Gems")))
		{
			RequireRows(TEXT("Gems"), { TEXT("Gem_Flame"), TEXT("Gem_Frost") });
			for (const TArray<FString>& Cells : Gems->Rows)
			{
				if (Cells.Num() == 0) { continue; }
				const FString Id = Cells[0].TrimStartAndEnd();
				const FString AffixType = GetCellIn(Gems, Cells, TEXT("AffixType"));
				if (!AttrRanges.Contains(AffixType))
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Gems 行 %s 的 AffixType 引用了不存在的属性 %s"), *Id, *AffixType));
				}
				if (GetNumIn(Gems, Cells, TEXT("AffixValue")) == 0.0)
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Gems 行 %s 的 AffixValue 不能为 0"), *Id));
				}
				if (GetCellIn(Gems, Cells, TEXT("Source")).IsEmpty())
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Gems 行 %s 的 Source 为空"), *Id));
				}
			}
		}

		// Runes
		if (FLoadedRaw* Runes = RawTables.Find(TEXT("Runes")))
		{
			RequireRows(TEXT("Runes"), { TEXT("Rune_Attack"), TEXT("Rune_Guard"), TEXT("Rune_Insight") });
			for (const TArray<FString>& Cells : Runes->Rows)
			{
				if (Cells.Num() == 0) { continue; }
				const FString Id = Cells[0].TrimStartAndEnd();
				const FString Stat = GetCellIn(Runes, Cells, TEXT("Stat"));
				if (!AttrRanges.Contains(Stat))
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Runes 行 %s 的 Stat 引用了不存在的属性 %s"), *Id, *Stat));
				}
				if (GetNumIn(Runes, Cells, TEXT("Value")) == 0.0)
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Runes 行 %s 的 Value 不能为 0"), *Id));
				}
				const FString SlotType = GetCellIn(Runes, Cells, TEXT("SlotType"));
				if (SlotType != TEXT("Any") && SlotType != TEXT("Slot1") && SlotType != TEXT("Slot2") && SlotType != TEXT("Slot3"))
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Runes 行 %s 的 SlotType 非法：%s"), *Id, *SlotType));
				}
			}
		}

		// Skills（S5 扩列）
		if (FLoadedRaw* Skills = RawTables.Find(TEXT("Skills")))
		{
			for (const TArray<FString>& Cells : Skills->Rows)
			{
				if (Cells.Num() == 0) { continue; }
				const FString Id = Cells[0].TrimStartAndEnd();
				const FString Element = GetCellIn(Skills, Cells, TEXT("Element"));
				const bool bValidElement = Element == TEXT("Physical") || Element == TEXT("Fire") || Element == TEXT("Ice") || Element == TEXT("Lightning");
				if (!Element.IsEmpty() && !bValidElement)
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Skills 行 %s 的 Element 非法：%s"), *Id, *Element));
				}
				if (Element.IsEmpty() && GetNumIn(Skills, Cells, TEXT("Damage")) > 0.0)
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Skills 行 %s 为伤害技能，Element 不能为空"), *Id));
				}
				if (GetNumIn(Skills, Cells, TEXT("MaxLevel")) < 1.0)
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Skills 行 %s 的 MaxLevel 必须 ≥ 1"), *Id));
				}
				if (GetNumIn(Skills, Cells, TEXT("UpgradeMaterialCount")) > 0.0 && GetCellIn(Skills, Cells, TEXT("UpgradeMaterialId")).IsEmpty())
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Skills 行 %s 的 UpgradeMaterialCount>0 时 UpgradeMaterialId 必须非空"), *Id));
				}
			}
		}

		// Weapons
		if (FLoadedRaw* Weapons = RawTables.Find(TEXT("Weapons")))
		{
			RequireRows(TEXT("Weapons"), { TEXT("Weapon_Hero01"), TEXT("Weapon_Hero02") });
			TMap<FString, int32> WeaponsPerHero;
			for (const TArray<FString>& Cells : Weapons->Rows)
			{
				if (Cells.Num() == 0) { continue; }
				const FString Id = Cells[0].TrimStartAndEnd();
				const FString HeroId = GetCellIn(Weapons, Cells, TEXT("HeroId"));
				if (!RowExistsIn(TEXT("Heroes"), HeroId))
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Weapons 行 %s 的 HeroId 引用了不存在的英雄 %s"), *Id, *HeroId));
				}
				WeaponsPerHero.FindOrAdd(HeroId)++;
				if (GetNumIn(Weapons, Cells, TEXT("MaxLevel")) < 1.0)
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Weapons 行 %s 的 MaxLevel 必须 ≥ 1"), *Id));
				}
				if (GetCellIn(Weapons, Cells, TEXT("DisplayName")).IsEmpty())
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Weapons 行 %s 的 DisplayName 为空"), *Id));
				}
				if (FindRawValue(TEXT("Heroes"), HeroId, TEXT("StartingWeaponId")).TrimStartAndEnd() != Id)
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Weapons 行 %s 与 Heroes 行 %s 的 StartingWeaponId 不对应"), *Id, *HeroId));
				}
			}
			if (FLoadedRaw* Heroes = RawTables.Find(TEXT("Heroes")))
			{
				for (const TArray<FString>& Cells : Heroes->Rows)
				{
					if (Cells.Num() == 0) { continue; }
					const FString HeroId = Cells[0].TrimStartAndEnd();
					if (WeaponsPerHero.FindRef(HeroId) != 1)
					{
						LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Heroes 行 %s 必须恰好对应 1 行 Weapons"), *HeroId));
					}
				}
			}
		}

		// Heroes 的 StartingWeaponId / FlowId
		if (FLoadedRaw* Heroes = RawTables.Find(TEXT("Heroes")))
		{
			for (const TArray<FString>& Cells : Heroes->Rows)
			{
				if (Cells.Num() == 0) { continue; }
				const FString Id = Cells[0].TrimStartAndEnd();
				const FString WeaponId = GetCellIn(Heroes, Cells, TEXT("StartingWeaponId"));
				if (WeaponId.IsEmpty() || !RowExistsIn(TEXT("Weapons"), WeaponId))
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Heroes 行 %s 的 StartingWeaponId 未指向存在的武器 %s"), *Id, *WeaponId));
				}
				else if (FindRawValue(TEXT("Weapons"), WeaponId, TEXT("HeroId")).TrimStartAndEnd() != Id)
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Heroes 行 %s 的 StartingWeaponId 指向了其他英雄的武器 %s"), *Id, *WeaponId));
				}
				const FString FlowId = GetCellIn(Heroes, Cells, TEXT("FlowId"));
				if (FlowId.IsEmpty() || !FlowExists(FlowId, Id))
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Heroes 行 %s 的 FlowId 未指向存在的流脉 %s"), *Id, *FlowId));
				}
			}
		}

		// Talents
		if (FLoadedRaw* Talents = RawTables.Find(TEXT("Talents")))
		{
			RequireRows(TEXT("Talents"), { TEXT("Talent_Hero01_Fixed"), TEXT("Talent_Hero01_ChoiceA"), TEXT("Talent_Hero01_ChoiceB"), TEXT("Talent_Hero02_Fixed"), TEXT("Talent_Hero02_ChoiceA"), TEXT("Talent_Hero02_ChoiceB") });
			TMap<FString, TArray<FString>> Groups;
			TMap<FString, int32> MaxFlowLevel;
			if (FLoadedRaw* Flows = RawTables.Find(TEXT("Flows")))
			{
				for (const TArray<FString>& FCells : Flows->Rows)
				{
					if (FCells.Num() == 0) { continue; }
					const FString FId = GetCellIn(Flows, FCells, TEXT("FlowId"));
					const int32 Lv = static_cast<int32>(GetNumIn(Flows, FCells, TEXT("Level")));
					int32& MaxLv = MaxFlowLevel.FindOrAdd(FId);
					MaxLv = FMath::Max(MaxLv, Lv);
				}
			}
			for (const TArray<FString>& Cells : Talents->Rows)
			{
				if (Cells.Num() == 0) { continue; }
				const FString Id = Cells[0].TrimStartAndEnd();
				const FString HeroId = GetCellIn(Talents, Cells, TEXT("HeroId"));
				const FString FlowId = GetCellIn(Talents, Cells, TEXT("FlowId"));
				if (!RowExistsIn(TEXT("Heroes"), HeroId))
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Talents 行 %s 的 HeroId 引用了不存在的英雄 %s"), *Id, *HeroId));
				}
				else if (FindRawValue(TEXT("Heroes"), HeroId, TEXT("FlowId")).TrimStartAndEnd() != FlowId)
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Talents 行 %s 的 FlowId 与英雄 %s 的流脉不匹配"), *Id, *HeroId));
				}
				if (!FlowExists(FlowId, HeroId))
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Talents 行 %s 的 FlowId 不存在于 Flows：%s"), *Id, *FlowId));
				}
				const int32 UnlockLevel = static_cast<int32>(GetNumIn(Talents, Cells, TEXT("UnlockLevel")));
				if (UnlockLevel < 1)
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Talents 行 %s 的 UnlockLevel 必须 ≥ 1"), *Id));
				}
				const FString Stat = GetCellIn(Talents, Cells, TEXT("Stat"));
				const FAttrRange* Range = AttrRanges.Find(Stat);
				if (!Range)
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Talents 行 %s 的 Stat 引用了不存在的属性 %s"), *Id, *Stat));
				}
				else
				{
					const double Value = GetNumIn(Talents, Cells, TEXT("Value"));
					if (Value == 0.0)
					{
						LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Talents 行 %s 的 Value 不能为 0"), *Id));
					}
					else if (Value < Range->Min || Value > Range->Max)
					{
						LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Talents 行 %s 的 Value 超出属性 %s 范围"), *Id, *Stat));
					}
				}
				const FString Group = GetCellIn(Talents, Cells, TEXT("ChoiceGroup"));
				if (Group.IsEmpty())
				{
					const int32 MaxLv = MaxFlowLevel.FindRef(FlowId);
					if (MaxLv > 0 && UnlockLevel > MaxLv)
					{
						LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Talents 行 %s 的 UnlockLevel 超过流脉最大等级"), *Id));
					}
				}
				else
				{
					const FString Key = HeroId + TEXT("|") + FlowId + TEXT("|") + FString::FromInt(UnlockLevel) + TEXT("|") + Group;
					Groups.FindOrAdd(Key).Add(Id);
				}
			}
			for (const TPair<FString, TArray<FString>>& Pair : Groups)
			{
				bool bA = false;
				bool bB = false;
				for (const FString& Tid : Pair.Value)
				{
					if (Tid.EndsWith(TEXT("A"))) { bA = true; }
					if (Tid.EndsWith(TEXT("B"))) { bB = true; }
				}
				if (Pair.Value.Num() != 2 || !bA || !bB)
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Talents 二选一组 %s 必须恰好 2 行且 A/B 各 1"), *Pair.Key));
				}
			}
		}

		// Flows
		if (FLoadedRaw* Flows = RawTables.Find(TEXT("Flows")))
		{
			RequireRows(TEXT("Flows"), { TEXT("Flow_Hero01_Lv1"), TEXT("Flow_Hero01_Lv2"), TEXT("Flow_Hero02_Lv1"), TEXT("Flow_Hero02_Lv2") });
			TSet<FString> SeenFlowKeys;
			TMap<FString, TArray<int32>> FlowLevels;
			for (const TArray<FString>& Cells : Flows->Rows)
			{
				if (Cells.Num() == 0) { continue; }
				const FString RowId = Cells[0].TrimStartAndEnd();
				const FString FlowId = GetCellIn(Flows, Cells, TEXT("FlowId"));
				const FString HeroId = GetCellIn(Flows, Cells, TEXT("HeroId"));
				const int32 Level = static_cast<int32>(GetNumIn(Flows, Cells, TEXT("Level")));
				if (FlowId.IsEmpty() || HeroId.IsEmpty())
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Flows 行 %s 的 FlowId/HeroId 不能为空"), *RowId));
				}
				const FString Key = FlowId + TEXT("|") + HeroId + TEXT("|") + FString::FromInt(Level);
				if (SeenFlowKeys.Contains(Key))
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Flows 的 FlowId+HeroId+Level 重复：%s"), *Key));
				}
				SeenFlowKeys.Add(Key);
				if (!RowExistsIn(TEXT("Heroes"), HeroId))
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Flows 行 %s 的 HeroId 引用了不存在的英雄 %s"), *RowId, *HeroId));
				}
				else if (!HeroFlowMatches(HeroId, FlowId))
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Flows 行 %s 的 FlowId 与 Heroes.FlowId 不对应"), *RowId));
				}
				if (Level < 1)
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Flows 行 %s 的 Level 必须 ≥ 1"), *RowId));
				}
				FlowLevels.FindOrAdd(FlowId).Add(Level);
				const FString MaterialId = GetCellIn(Flows, Cells, TEXT("MaterialId"));
				const int32 MaterialCount = static_cast<int32>(GetNumIn(Flows, Cells, TEXT("MaterialCount")));
				if (MaterialCount > 0 && MaterialId.IsEmpty())
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Flows 行 %s 的 MaterialCount>0 时 MaterialId 不能为空"), *RowId));
				}
				ParseStatText(GetCellIn(Flows, Cells, TEXT("StatBonus")), TEXT("Flows"), RowId, TEXT("StatBonus"));
				const FString UnlockNodeId = GetCellIn(Flows, Cells, TEXT("UnlockNodeId"));
				if (!RowExistsIn(TEXT("Talents"), UnlockNodeId))
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Flows 行 %s 的 UnlockNodeId 引用了不存在的天赋 %s"), *RowId, *UnlockNodeId));
				}
				else
				{
					double NodeLevel = 0.0;
					const FString NodeHero = FindRawValue(TEXT("Talents"), UnlockNodeId, TEXT("HeroId")).TrimStartAndEnd();
					const FString NodeFlow = FindRawValue(TEXT("Talents"), UnlockNodeId, TEXT("FlowId")).TrimStartAndEnd();
					TryParseNumber(FindRawValue(TEXT("Talents"), UnlockNodeId, TEXT("UnlockLevel")), NodeLevel);
					if (NodeHero != HeroId || NodeFlow != FlowId || static_cast<int32>(NodeLevel) != Level)
					{
						LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Flows 行 %s 的 UnlockNodeId 与天赋的行/流脉/等级不一致"), *RowId));
					}
				}
			}
			for (const TPair<FString, TArray<int32>>& Pair : FlowLevels)
			{
				TArray<int32> Levels = Pair.Value;
				Levels.Sort();
				bool bContinuous = true;
				for (int32 i = 0; i < Levels.Num(); ++i)
				{
					if (Levels[i] != i + 1) { bContinuous = false; break; }
				}
				if (!bContinuous)
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Flows 的 %s 等级必须从 1 连续递增"), *Pair.Key));
				}
			}
		}

		// GameRules
		if (FLoadedRaw* GameRules = RawTables.Find(TEXT("GameRules")))
		{
			RequireRows(TEXT("GameRules"), { TEXT("DefenseCurveK"), TEXT("MaxCritRate"), TEXT("MaxCooldownReduction"), TEXT("MailboxCapacity"), TEXT("MailExpireDays") });
			for (const TArray<FString>& Cells : GameRules->Rows)
			{
				if (Cells.Num() == 0) { continue; }
				const FString Id = Cells[0].TrimStartAndEnd();
				const double V = GetNumIn(GameRules, Cells, TEXT("Value"));
				if (Id == TEXT("DefenseCurveK") && V <= 0.0)
				{
					LoadErrors.Add(TEXT("数据表校验失败：GameRules 行 DefenseCurveK 必须大于 0"));
				}
				else if (Id == TEXT("MaxCritRate") && (V <= 0.0 || V > 1.0))
				{
					LoadErrors.Add(TEXT("数据表校验失败：GameRules 行 MaxCritRate 必须在 (0,1]"));
				}
				else if (Id == TEXT("MaxCooldownReduction") && (V < 0.0 || V >= 1.0))
				{
					LoadErrors.Add(TEXT("数据表校验失败：GameRules 行 MaxCooldownReduction 必须在 [0,1)"));
				}
				else if (Id == TEXT("MailboxCapacity") && V < 1.0)
				{
					LoadErrors.Add(TEXT("数据表校验失败：GameRules 行 MailboxCapacity 必须 ≥ 1"));
				}
				else if (Id == TEXT("MailExpireDays") && V < 0.0)
				{
					LoadErrors.Add(TEXT("数据表校验失败：GameRules 行 MailExpireDays 不能为负"));
				}
			}
		}

		// Drops（S5 物品类型与 ItemId 校验）
		if (FLoadedRaw* Drops = RawTables.Find(TEXT("Drops")))
		{
			for (const TArray<FString>& Cells : Drops->Rows)
			{
				if (Cells.Num() == 0) { continue; }
				const FString Id = Cells[0].TrimStartAndEnd();
				const FString ItemType = GetCellIn(Drops, Cells, TEXT("ItemType"));
				const FString ItemId = GetCellIn(Drops, Cells, TEXT("ItemId"));
				if (ItemType != TEXT("Equipment") && ItemType != TEXT("Gem") && ItemType != TEXT("Rune") && ItemType != TEXT("Material") && ItemType != TEXT("Currency"))
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Drops 行 %s 的 ItemType 非法：%s"), *Id, *ItemType));
				}
				else
				{
					bool bItemOk = true;
					if (ItemType == TEXT("Equipment")) { bItemOk = (ItemId == TEXT("SetEquip")) || RowExistsIn(TEXT("Equipment"), ItemId); }
					else if (ItemType == TEXT("Gem")) { bItemOk = (ItemId == TEXT("SetGem")) || RowExistsIn(TEXT("Gems"), ItemId); }
					else if (ItemType == TEXT("Rune")) { bItemOk = RowExistsIn(TEXT("Runes"), ItemId); }
					else if (ItemType == TEXT("Material")) { bItemOk = !ItemId.IsEmpty(); }
					else if (ItemType == TEXT("Currency")) { bItemOk = (ItemId == TEXT("Gold") || ItemId == TEXT("Essence")); }
					if (!bItemOk)
					{
						LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Drops 行 %s 的 ItemId 非法或引用不存在：%s"), *Id, *ItemId));
					}
				}
				const double MinCount = GetNumIn(Drops, Cells, TEXT("MinCount"));
				const double MaxCount = GetNumIn(Drops, Cells, TEXT("MaxCount"));
				if (MinCount < 1.0 || MaxCount < MinCount)
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Drops 行 %s 的 MinCount 必须 ≥ 1 且 ≤ MaxCount"), *Id));
				}
			}
		}
	}

	// ===== S6 数据表校验 =====
	{
		auto RowExistsIn = [&RawTables](const TCHAR* TableName, const FString& Id) -> bool
		{
			const FLoadedRaw* T = RawTables.Find(TableName);
			if (!T || Id.IsEmpty()) { return false; }
			for (const TArray<FString>& Cells : T->Rows)
			{
				if (Cells.Num() > 0 && Cells[0].TrimStartAndEnd() == Id) { return true; }
			}
			return false;
		};
		auto GetCellIn = [&RawTables](const FLoadedRaw* T, const TArray<FString>& Cells, const TCHAR* Col) -> FString
		{
			if (!T) { return FString(); }
			const int32* Idx = T->ColIndex.Find(Col);
			return (Idx && Cells.IsValidIndex(*Idx)) ? Cells[*Idx].TrimStartAndEnd() : FString();
		};
		auto GetNumIn = [&GetCellIn](const FLoadedRaw* T, const TArray<FString>& Cells, const TCHAR* Col) -> double
		{
			double V = 0.0;
			TryParseNumber(GetCellIn(T, Cells, Col), V);
			return V;
		};
		auto FindCellIn = [&RawTables](const TCHAR* TableName, const FString& Id, const TCHAR* Col) -> FString
		{
			const FLoadedRaw* T = RawTables.Find(TableName);
			if (!T || Id.IsEmpty()) { return FString(); }
			const int32* Idx = T->ColIndex.Find(Col);
			for (const TArray<FString>& Cells : T->Rows)
			{
				if (Cells.Num() > 0 && Cells[0].TrimStartAndEnd() == Id)
				{
					return (Idx && Cells.IsValidIndex(*Idx)) ? Cells[*Idx].TrimStartAndEnd() : FString();
				}
			}
			return FString();
		};

		// Drops WorldKill 校验（SourceId 行为、ItemType/ItemId 合法性、来源类型）
		if (FLoadedRaw* Drops = RawTables.Find(TEXT("Drops")))
		{
			for (const TArray<FString>& Cells : Drops->Rows)
			{
				if (Cells.Num() == 0) { continue; }
				const FString Id = Cells[0].TrimStartAndEnd();
				const FString SourceType = GetCellIn(Drops, Cells, TEXT("SourceType"));
				const FString SourceId = GetCellIn(Drops, Cells, TEXT("SourceId"));
				const FString ItemType = GetCellIn(Drops, Cells, TEXT("ItemType"));
				const FString ItemId = GetCellIn(Drops, Cells, TEXT("ItemId"));
				if (SourceType != TEXT("Chest") && SourceType != TEXT("WorldKill"))
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Drops 行 %s 的 SourceType 不受支持：%s"), *Id, *SourceType));
					continue;
				}
				if (SourceType != TEXT("WorldKill")) { continue; }
				const FString Behavior = FindCellIn(TEXT("Enemies"), SourceId, TEXT("Behavior"));
				if (!RowExistsIn(TEXT("Enemies"), SourceId) || (Behavior != TEXT("Melee") && Behavior != TEXT("Ranged") && Behavior != TEXT("Charge")))
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Drops 行 %s 的 WorldKill SourceId 不存在或不支持掉落：%s"), *Id, *SourceId));
				}
				bool bItemOk = true;
				if (ItemType == TEXT("Currency")) { bItemOk = (ItemId == TEXT("Gold") || ItemId == TEXT("Essence")); }
				else if (ItemType == TEXT("Material")) { bItemOk = (ItemId == TEXT("SynthesisShard") || ItemId == TEXT("TrainingShard") || ItemId == TEXT("EssenceShard")); }
				else if (ItemType == TEXT("Gem")) { bItemOk = (ItemId == TEXT("SetGem")) || RowExistsIn(TEXT("Gems"), ItemId); }
				else if (ItemType == TEXT("Equipment")) { bItemOk = (ItemId == TEXT("SetEquip")) || RowExistsIn(TEXT("Equipment"), ItemId); }
				else { bItemOk = false; }
				if (!bItemOk)
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Drops 行 %s 的 WorldKill ItemType/ItemId 非法：%s/%s"), *Id, *ItemType, *ItemId));
				}
			}
		}

		// Recipes 校验
		if (FLoadedRaw* Recipes = RawTables.Find(TEXT("Recipes")))
		{
			for (const TCHAR* Req : { TEXT("Recipe_Equip_EmberHead"), TEXT("Recipe_Equip_FrostBoots"), TEXT("Recipe_Gem_Frost"), TEXT("Recipe_Gem_Flame") })
			{
				const FString ReqId(Req);
				if (!RowExistsIn(TEXT("Recipes"), ReqId))
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Recipes 缺少必需行 %s"), *ReqId));
				}
			}
			for (const TArray<FString>& Cells : Recipes->Rows)
			{
				if (Cells.Num() == 0) { continue; }
				const FString Id = Cells[0].TrimStartAndEnd();
				const FString DisplayName = GetCellIn(Recipes, Cells, TEXT("DisplayName"));
				const FString OutputKind = GetCellIn(Recipes, Cells, TEXT("OutputKind"));
				const FString OutputId = GetCellIn(Recipes, Cells, TEXT("OutputId"));
				const double OutputCount = GetNumIn(Recipes, Cells, TEXT("OutputCount"));
				const double GloryLevel = GetNumIn(Recipes, Cells, TEXT("GloryLevel"));
				const double AffixLevel = GetNumIn(Recipes, Cells, TEXT("AffixLevel"));
				const FString Input1Id = GetCellIn(Recipes, Cells, TEXT("Input1Id"));
				const double Input1Count = GetNumIn(Recipes, Cells, TEXT("Input1Count"));
				const FString Input2Id = GetCellIn(Recipes, Cells, TEXT("Input2Id"));
				const double Input2Count = GetNumIn(Recipes, Cells, TEXT("Input2Count"));
				const double GoldCost = GetNumIn(Recipes, Cells, TEXT("GoldCost"));
				const double EssenceCost = GetNumIn(Recipes, Cells, TEXT("EssenceCost"));
				if (DisplayName.IsEmpty())
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Recipes 行 %s 的 DisplayName 不能为空"), *Id));
				}
				if (OutputKind != TEXT("Equipment") && OutputKind != TEXT("Gem"))
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Recipes 行 %s 的 OutputKind 必须为 Equipment 或 Gem（实际 %s）"), *Id, *OutputKind));
				}
				else if (OutputKind == TEXT("Equipment"))
				{
					if (!RowExistsIn(TEXT("Equipment"), OutputId))
					{
						LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Recipes 行 %s 的 OutputId 引用了不存在的装备 %s"), *Id, *OutputId));
					}
					if (GloryLevel <= 0.0 || AffixLevel < 1.0 || AffixLevel > 3.0)
					{
						LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Recipes 行 %s 的装备配方 GloryLevel 必须 > 0 且 AffixLevel 必须为 1..3"), *Id));
					}
				}
				else if (OutputKind == TEXT("Gem"))
				{
					if (!RowExistsIn(TEXT("Gems"), OutputId))
					{
						LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Recipes 行 %s 的 OutputId 引用了不存在的宝石 %s"), *Id, *OutputId));
					}
					if (GloryLevel != 0.0 || AffixLevel != 0.0)
					{
						LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Recipes 行 %s 的宝石配方 GloryLevel 必须为 0 且 AffixLevel 必须为 0"), *Id));
					}
				}
				if (OutputCount != 1.0)
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Recipes 行 %s 的 OutputCount 必须为 1"), *Id));
				}
				auto IsValidInputId = [&](const FString& InputId) -> bool
				{
					return InputId == TEXT("SynthesisShard") || InputId == TEXT("TrainingShard") || InputId == TEXT("EssenceShard") || RowExistsIn(TEXT("Gems"), InputId);
				};
				if (!IsValidInputId(Input1Id))
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Recipes 行 %s 的 Input1Id 必须为材料或宝石（实际 %s）"), *Id, *Input1Id));
				}
				if (Input1Count <= 0.0)
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Recipes 行 %s 的 Input1Count 必须大于 0"), *Id));
				}
				if (!Input2Id.IsEmpty())
				{
					if (!IsValidInputId(Input2Id))
					{
						LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Recipes 行 %s 的 Input2Id 必须为材料或宝石（实际 %s）"), *Id, *Input2Id));
					}
					if (Input2Count <= 0.0)
					{
						LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Recipes 行 %s 的 Input2Count 必须大于 0"), *Id));
					}
				}
				else if (Input2Count != 0.0)
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Recipes 行 %s 的 Input2Id 为空时 Input2Count 必须为 0"), *Id));
				}
				if (GoldCost < 0.0 || EssenceCost < 0.0)
				{
					LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：Recipes 行 %s 的 GoldCost/EssenceCost 不能为负"), *Id));
				}
			}
		}
	}

	if (LoadErrors.Num() > 0)
	{
		for (const FString& Err : LoadErrors)
		{
			UE_LOG(LogTemp, Error, TEXT("[TrainData] %s"), *Err);
		}
		Tables.Reset();
		return false;
	}

	// 导入到 UDataTable
	int32 TotalRows = 0;
	for (const FTableSpec& Spec : Specs)
	{
		const FLoadedRaw* Raw = RawTables.Find(Spec.Name);
		if (!Raw)
		{
			continue;
		}
		UDataTable* Table = NewObject<UDataTable>(this, FName(*FString::Printf(TEXT("TrainDataTable_%s"), Spec.Name)));
		Table->RowStruct = Spec.RowStruct;
		const TArray<FString> Problems = Table->CreateTableFromCSVString(Raw->Text);
		if (Problems.Num() > 0)
		{
			LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：%s 导入失败：%s"), Spec.Name, *JoinErrors(Problems)));
		}
		Tables.Add(Spec.Name, Table);
		TotalRows += Table->GetRowMap().Num();
	}
	if (LoadErrors.Num() > 0)
	{
		Tables.Reset();
		for (const FString& Err : LoadErrors)
		{
			UE_LOG(LogTemp, Error, TEXT("[TrainData] %s"), *Err);
		}
		return false;
	}

	// 行数一致性检查
	for (const FTableSpec& Spec : Specs)
	{
		const FLoadedRaw* Raw = RawTables.Find(Spec.Name);
		const UDataTable* Table = FindTable(Spec.Name);
		const int32 Expected = Raw ? Raw->Rows.Num() : 0;
		const int32 Actual = Table ? Table->GetRowMap().Num() : 0;
		if (Expected != Actual)
		{
			LoadErrors.Add(FString::Printf(TEXT("数据表校验失败：%s 导入后行数 %d 与源文件 %d 不一致"), Spec.Name, Actual, Expected));
		}
	}
	if (LoadErrors.Num() > 0)
	{
		Tables.Reset();
		for (const FString& Err : LoadErrors)
		{
			UE_LOG(LogTemp, Error, TEXT("[TrainData] %s"), *Err);
		}
		return false;
	}

	BuildRuntimeDefinitions();
	bLoadSucceeded = true;
	const int32 TableCount = Specs.Num();
	UE_LOG(LogTemp, Display, TEXT("[TrainData] 已加载 %d 张表、%d 行"), TableCount, TotalRows);
	return true;
}

void UTrainGameData::BuildRuntimeDefinitions()
{
	HeroDefinitions.Reset();
	EnemyDefinitions.Reset();

	auto SplitIds = [](const FString& In)
	{
		return SplitAbilityIds(In);
	};

	if (const UDataTable* HeroesTable = FindTable(TEXT("Heroes")))
	{
		for (const FName RowName : HeroesTable->GetRowNames())
		{
			const FTrainHeroRow* Row = HeroesTable->FindRow<FTrainHeroRow>(RowName, TEXT("TrainGameData"));
			if (!Row) { continue; }
			UClass* DefClass = UTrainHeroDefinition::StaticClass();
			if (RowName == TEXT("Hero01")) { DefClass = UTrainHero01Definition::StaticClass(); }
			else if (RowName == TEXT("Hero02")) { DefClass = UTrainHero02Definition::StaticClass(); }
			UTrainHeroDefinition* Def = NewObject<UTrainHeroDefinition>(this, DefClass);
			Def->HeroId = RowName;
			Def->DisplayName = Row->DisplayName;
			Def->MaxHealth = Row->MaxHealth;
			Def->MaxStamina = Row->MaxStamina;
			Def->MoveSpeed = Row->MoveSpeed;
			Def->CameraFOV = Row->CameraFOV;
			Def->TeamId = Row->TeamId;
			Def->HeroResetDelay = Row->HeroResetDelay;
			Def->DefaultAbilities.Reset();
			for (const FString& SkillId : SplitIds(Row->DefaultAbilities))
			{
				const FTrainSkillRow* Skill = FindSkill(FName(*SkillId));
				if (!Skill) { continue; }
				if (UClass* AbilityClass = AbilityClassForTag(Skill->AbilityTag.TrimStartAndEnd()))
				{
					Def->DefaultAbilities.Add(AbilityClass);
				}
			}
			// 其余字段暂存于定义对象（S2 仅 S1 用到的字段被玩法读取）
			HeroDefinitions.Add(Def);
		}
	}

	if (const UDataTable* EnemiesTable = FindTable(TEXT("Enemies")))
	{
		for (const FName RowName : EnemiesTable->GetRowNames())
		{
			const FTrainEnemyRow* Row = EnemiesTable->FindRow<FTrainEnemyRow>(RowName, TEXT("TrainGameData"));
			if (!Row) { continue; }
			UClass* DefClass = UTrainEnemyDefinition::StaticClass();
			if (RowName == TEXT("TrainingDummy")) { DefClass = UTrainDummyDefinition::StaticClass(); }
			else if (RowName == TEXT("Mob")) { DefClass = UTrainMobDefinition::StaticClass(); }
			else if (RowName == TEXT("Boss")) { DefClass = UTrainBossDefinition::StaticClass(); }
			else if (RowName.ToString().StartsWith(TEXT("Mob"))) { DefClass = UTrainMobDefinition::StaticClass(); }
			UTrainEnemyDefinition* Def = NewObject<UTrainEnemyDefinition>(this, DefClass);
			Def->EnemyId = RowName;
			Def->DisplayName = Row->DisplayName;
			Def->MaxHealth = Row->MaxHealth;
			Def->TeamId = Row->TeamId;
			Def->AttackRange = Row->AttackRange;
			Def->AttackInterval = Row->AttackInterval;
			Def->AttackWindup = Row->AttackWindup;
			Def->AttackDamage = Row->AttackDamage;
			Def->ResetDelay = Row->ResetDelay;
			Def->Behavior = Row->Behavior;
			Def->MoveSpeed = Row->MoveSpeed;
			Def->AggroRange = Row->AggroRange;
			Def->RespawnDelay = Row->RespawnDelay;
			Def->ProjectileSpeed = Row->ProjectileSpeed;
			Def->ChargeDistance = Row->ChargeDistance;
			Def->ChargeSpeed = Row->ChargeSpeed;
			EnemyDefinitions.Add(Def);
		}
	}

	// S4：Bosses.csv 单独构建 Boss 定义（Boss 不从 Enemies.csv 读取）。
	if (const UDataTable* BossesTable = FindTable(TEXT("Bosses")))
	{
		for (const FName RowName : BossesTable->GetRowNames())
		{
			const FTrainBossRow* Row = BossesTable->FindRow<FTrainBossRow>(RowName, TEXT("TrainGameData"));
			if (!Row) { continue; }
			UTrainBossDefinition* Def = NewObject<UTrainBossDefinition>(this, UTrainBossDefinition::StaticClass());
			Def->EnemyId = RowName;
			Def->DisplayName = Row->DisplayName;
			Def->MaxHealth = Row->MaxHealth;
			Def->TeamId = 1;
			Def->Toughness = Row->Toughness;
			Def->BreakDuration = Row->BreakDuration;
			Def->BreakDamageBonus = Row->BreakDamageBonus;
			Def->PhaseCount = Row->PhaseCount;
			Def->TimeLimitSeconds = Row->TimeLimitSeconds;
			for (const FName SkillRow : GetBossSkillIdsForBoss(RowName))
			{
				Def->SkillIds.Add(SkillRow);
			}
			EnemyDefinitions.Add(Def);
		}
	}
}

UDataTable* UTrainGameData::FindTable(const FString& TableName) const
{
	const TObjectPtr<UDataTable>* Found = Tables.Find(TableName);
	return Found ? Found->Get() : nullptr;
}

UTrainHeroDefinition* UTrainGameData::GetHeroDefinition(FName HeroId) const
{
	for (UTrainHeroDefinition* Def : HeroDefinitions)
	{
		if (Def && Def->HeroId == HeroId)
		{
			return Def;
		}
	}
	return nullptr;
}

UTrainEnemyDefinition* UTrainGameData::GetEnemyDefinition(FName EnemyId) const
{
	for (UTrainEnemyDefinition* Def : EnemyDefinitions)
	{
		if (Def && Def->EnemyId == EnemyId)
		{
			return Def;
		}
	}
	return nullptr;
}

TArray<FName> UTrainGameData::GetHeroIds() const
{
	TArray<FName> Out;
	if (const UDataTable* Table = FindTable(TEXT("Heroes")))
	{
		Out = Table->GetRowNames();
	}
	return Out;
}

TArray<FName> UTrainGameData::GetSkillIds() const
{
	TArray<FName> Out;
	if (const UDataTable* Table = FindTable(TEXT("Skills")))
	{
		Out = Table->GetRowNames();
	}
	return Out;
}

TArray<FName> UTrainGameData::GetEnemyIds() const
{
	TArray<FName> Out;
	if (const UDataTable* Table = FindTable(TEXT("Enemies")))
	{
		Out = Table->GetRowNames();
	}
	return Out;
}

TArray<FName> UTrainGameData::GetCompanionIds() const
{
	TArray<FName> Out;
	if (const UDataTable* Table = FindTable(TEXT("Companions")))
	{
		Out = Table->GetRowNames();
	}
	return Out;
}

TArray<FName> UTrainGameData::GetBossIds() const
{
	TArray<FName> Out;
	if (const UDataTable* Table = FindTable(TEXT("Bosses")))
	{
		Out = Table->GetRowNames();
	}
	return Out;
}

TArray<FName> UTrainGameData::GetBossSkillIds() const
{
	TArray<FName> Out;
	if (const UDataTable* Table = FindTable(TEXT("BossSkills")))
	{
		Out = Table->GetRowNames();
	}
	return Out;
}

TArray<FName> UTrainGameData::GetBossSkillIdsForBoss(FName BossId) const
{
	TArray<FName> Out;
	if (const UDataTable* Table = FindTable(TEXT("BossSkills")))
	{
		for (const FName RowName : Table->GetRowNames())
		{
			const FTrainBossSkillRow* Row = Table->FindRow<FTrainBossSkillRow>(RowName, TEXT("TrainGameData"));
			if (Row && Row->OwnerEnemyId == BossId.ToString())
			{
				Out.Add(RowName);
			}
		}
	}
	return Out;
}

TArray<FName> UTrainGameData::GetDungeonIds() const
{
	TArray<FName> Out;
	if (const UDataTable* Table = FindTable(TEXT("Dungeons")))
	{
		Out = Table->GetRowNames();
	}
	return Out;
}

int32 UTrainGameData::GetTotalRowCount() const
{
	int32 Total = 0;
	for (const TPair<FString, TObjectPtr<UDataTable>>& Pair : Tables)
	{
		if (Pair.Value)
		{
			Total += Pair.Value->GetRowMap().Num();
		}
	}
	return Total;
}

const FTrainFlowRow* UTrainGameData::FindFlowLevel(FName FlowId, int32 Level) const
{
	if (const UDataTable* Table = FindTable(TEXT("Flows")))
	{
		for (const FName RowName : Table->GetRowNames())
		{
			const FTrainFlowRow* Row = Table->FindRow<FTrainFlowRow>(RowName, TEXT("TrainGameData"));
			if (Row && Row->FlowId == FlowId.ToString() && Row->Level == Level)
			{
				return Row;
			}
		}
	}
	return nullptr;
}

int32 UTrainGameData::GetMaxFlowLevel(FName FlowId) const
{
	int32 MaxLevel = 0;
	if (const UDataTable* Table = FindTable(TEXT("Flows")))
	{
		for (const FName RowName : Table->GetRowNames())
		{
			const FTrainFlowRow* Row = Table->FindRow<FTrainFlowRow>(RowName, TEXT("TrainGameData"));
			if (Row && Row->FlowId == FlowId.ToString())
			{
				MaxLevel = FMath::Max(MaxLevel, Row->Level);
			}
		}
	}
	return MaxLevel;
}

TArray<const FTrainTalentRow*> UTrainGameData::FindTalentGroup(const FString& Group, FName HeroId, FName FlowId, int32 UnlockLevel) const
{
	TArray<TPair<FString, const FTrainTalentRow*>> Found;
	if (const UDataTable* Table = FindTable(TEXT("Talents")))
	{
		for (const FName RowName : Table->GetRowNames())
		{
			const FTrainTalentRow* Row = Table->FindRow<FTrainTalentRow>(RowName, TEXT("TrainGameData"));
			if (Row && Row->ChoiceGroup == Group && Row->HeroId == HeroId.ToString() && Row->FlowId == FlowId.ToString() && Row->UnlockLevel == UnlockLevel)
			{
				Found.Add(TPair<FString, const FTrainTalentRow*>(RowName.ToString(), Row));
			}
		}
	}
	Found.Sort([](const TPair<FString, const FTrainTalentRow*>& A, const TPair<FString, const FTrainTalentRow*>& B)
	{
		const bool bAA = A.Key.EndsWith(TEXT("A"));
		const bool bBA = B.Key.EndsWith(TEXT("A"));
		if (bAA != bBA) { return bAA; }
		return A.Key < B.Key;
	});
	TArray<const FTrainTalentRow*> Out;
	for (const TPair<FString, const FTrainTalentRow*>& Pair : Found)
	{
		Out.Add(Pair.Value);
	}
	return Out;
}

TArray<FName> UTrainGameData::GetRowNamesOf(const FString& TableName) const
{
	TArray<FName> Out;
	if (const UDataTable* Table = FindTable(TableName))
	{
		Out = Table->GetRowNames();
	}
	return Out;
}

TArray<FName> UTrainGameData::GetRecipeIds() const { return GetRowNamesOf(TEXT("Recipes")); }
TArray<FName> UTrainGameData::GetEquipmentIds() const { return GetRowNamesOf(TEXT("Equipment")); }
TArray<FName> UTrainGameData::GetGemIds() const { return GetRowNamesOf(TEXT("Gems")); }
TArray<FName> UTrainGameData::GetRuneIds() const { return GetRowNamesOf(TEXT("Runes")); }
TArray<FName> UTrainGameData::GetWeaponIds() const { return GetRowNamesOf(TEXT("Weapons")); }
TArray<FName> UTrainGameData::GetTalentIds() const { return GetRowNamesOf(TEXT("Talents")); }
