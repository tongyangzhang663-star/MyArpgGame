#include "TrainGrowth.h"

#include "TrainGameData.h"
#include "Engine/World.h"
#include "Misc/DateTime.h"
#include "Misc/App.h"

namespace
{
	UTrainGameData* GetValidData(UTrainProfileSubsystem* Profile)
	{
		if (!Profile)
		{
			return nullptr;
		}
		UTrainGameData* Data = UTrainGameData::Get(Profile);
		if (!Data)
		{
			return nullptr;
		}
		Data->EnsureLoaded();
		return Data->IsDataValid() ? Data : nullptr;
	}

	int32 FindBagIndex(const TArray<FTrainProfileItem>& Bag, const FString& InstanceId)
	{
		for (int32 i = 0; i < Bag.Num(); ++i)
		{
			if (Bag[i].InstanceId.Equals(InstanceId))
			{
				return i;
			}
		}
		return INDEX_NONE;
	}

	void AddStat(TMap<FString, float>& Map, const FString& Key, float Value)
	{
		Map.FindOrAdd(Key) += Value;
	}

	bool ParseStats(const FString& Text, TMap<FString, float>& Out)
	{
		return TrainGrowth::ParseStatText(Text, Out);
	}

	void AddStatsTo(const FString& Text, TMap<FString, float>& Out)
	{
		TMap<FString, float> Parsed;
		if (ParseStats(Text, Parsed))
		{
			for (const TPair<FString, float>& Pair : Parsed)
			{
				AddStat(Out, Pair.Key, Pair.Value);
			}
		}
	}

	TMap<FString, int32> ComputeSetCounts(const FTrainProfileData& Data, const UTrainGameData* GameData)
	{
		TMap<FString, int32> Counts;
		if (!GameData)
		{
			return Counts;
		}
		for (int32 i = 0; i < Data.Equipment.Num() && i < TrainEquipmentSlotCount; ++i)
		{
			const FTrainProfileItem& Item = Data.Equipment[i];
			if (Item.IsEmpty() || !Item.IsKind(TEXT("Equipment")) || Item.DefinitionId.Equals(TEXT("LegacyEquip")))
			{
				continue;
			}
			const FTrainEquipmentRow* Row = GameData->FindEquipment(FName(*Item.DefinitionId));
			if (!Row)
			{
				continue;
			}
			Counts.FindOrAdd(Row->SetId) += 1;
			if (!Item.Gem.IsEmpty())
			{
				// 镶嵌的宝石计入所在装备的套装词条 +1（3.8.4）
				Counts.FindOrAdd(Row->SetId) += 1;
			}
		}
		return Counts;
	}

	FString UnlockedSetNotices(const FTrainProfileData& Before, const FTrainProfileData& After, const UTrainGameData* GameData)
	{
		if (!GameData)
		{
			return FString();
		}
		const TMap<FString, int32> CountsBefore = ComputeSetCounts(Before, GameData);
		const TMap<FString, int32> CountsAfter = ComputeSetCounts(After, GameData);
		FString Result;
		TArray<FName> SetIds = GameData->GetRowNamesOf(TEXT("Sets"));
		for (const FName& SetId : SetIds)
		{
			const FTrainSetRow* SetRow = GameData->FindSet(SetId);
			if (!SetRow)
			{
				continue;
			}
			const int32 BeforeCount = CountsBefore.FindRef(SetId.ToString());
			const int32 AfterCount = CountsAfter.FindRef(SetId.ToString());
			if (BeforeCount < SetRow->Threshold2 && AfterCount >= SetRow->Threshold2)
			{
				Result += FString::Printf(TEXT("；%s %d 件效果已解锁"), *SetRow->DisplayName.ToString(), SetRow->Threshold2);
			}
			if (BeforeCount < SetRow->Threshold4 && AfterCount >= SetRow->Threshold4)
			{
				Result += FString::Printf(TEXT("；%s %d 件效果已解锁"), *SetRow->DisplayName.ToString(), SetRow->Threshold4);
			}
		}
		return Result;
	}

	bool CommitOrRollback(UTrainProfileSubsystem* Profile, const FTrainProfileData& Backup, FString& OutMessage)
	{
		FString Err;
		if (!Profile->Save(Err))
		{
			Profile->GetMutableData() = Backup;
			OutMessage = FString::Printf(TEXT("存档失败：%s"), Err.IsEmpty() ? TEXT("无法写入档案") : *Err);
			UE_LOG(LogTemp, Warning, TEXT("[TrainGrowth] 保存失败，已回滚：%s"), *OutMessage);
			return false;
		}
		return true;
	}

	FString LogAttrValue(const FString& AttributeId, float Value)
	{
		if (TrainGrowth::IsIntegerAttribute(FName(*AttributeId)))
		{
			return FString::Printf(TEXT("%d"), FMath::RoundToInt(Value));
		}
		// 小数末尾去零，最多 4 位
		FString S = FString::Printf(TEXT("%.4f"), Value);
		while (S.EndsWith(TEXT("0")))
		{
			S.LeftChopInline(1);
		}
		if (S.EndsWith(TEXT(".")))
		{
			S.AppendChar(TEXT('0'));
		}
		return S;
	}

	void LogSnapshot(const FString& ProfileId, const FTrainAttributeSnapshot& Snap)
	{
		auto Rounded = [&Snap](const FString& Id) { return LogAttrValue(Id, Snap.GetFinal(FName(*Id))); };
		const float RoleBP = Snap.GetRole(FName(TEXT("BreakPower")));
		const float RoleHP = Snap.GetRole(FName(TEXT("HealingPower")));
		UE_LOG(LogTemp, Display, TEXT("[TrainGrowth] 属性重算：Profile=%s 生命=%s 攻击=%s 防御=%s 暴击率=%s 暴击伤害=%s 火增伤=%s 追击率=%s 英勇=%s 技能增伤=%s 破势强度=%s(+%s) 冷却缩减=%s 治疗强度=%s(+%s)"),
			*ProfileId,
			*Rounded(TEXT("MaxHealth")), *Rounded(TEXT("Attack")), *Rounded(TEXT("Defense")),
			*LogAttrValue(TEXT("CritRate"), Snap.GetFinal(FName(TEXT("CritRate")))),
			*LogAttrValue(TEXT("CritDamage"), Snap.GetFinal(FName(TEXT("CritDamage")))),
			*LogAttrValue(TEXT("FireBonus"), Snap.GetFinal(FName(TEXT("FireBonus")))),
			*LogAttrValue(TEXT("FollowUpRate"), Snap.GetFinal(FName(TEXT("FollowUpRate")))),
			*LogAttrValue(TEXT("Valor"), Snap.GetFinal(FName(TEXT("Valor")))),
			*LogAttrValue(TEXT("SkillDamageBonus"), Snap.GetFinal(FName(TEXT("SkillDamageBonus")))),
			*LogAttrValue(TEXT("BreakPower"), Snap.GetFinal(FName(TEXT("BreakPower")))),
			*LogAttrValue(TEXT("BreakPower"), RoleBP),
			*LogAttrValue(TEXT("CooldownReduction"), Snap.GetFinal(FName(TEXT("CooldownReduction")))),
			*LogAttrValue(TEXT("HealingPower"), Snap.GetFinal(FName(TEXT("HealingPower")))),
			*LogAttrValue(TEXT("HealingPower"), RoleHP));
	}

	bool FindEquipmentSlotForDefinition(const UTrainGameData* GameData, const FString& DefinitionId, int32& OutSlot)
	{
		OutSlot = INDEX_NONE;
		if (!GameData)
		{
			return false;
		}
		const FTrainEquipmentRow* Row = GameData->FindEquipment(FName(*DefinitionId));
		if (!Row)
		{
			return false;
		}
		OutSlot = TrainEquipmentSlotIndexFromKey(Row->Slot);
		return OutSlot >= 0 && OutSlot < TrainEquipmentSlotCount;
	}

	// ---- S6 合成辅助 ----
	bool IsSynthesisMaterial(const FString& Id)
	{
		return Id == TEXT("SynthesisShard") || Id == TEXT("TrainingShard") || Id == TEXT("EssenceShard");
	}

	FString GetRecipeInputDisplayName(const UTrainGameData* Data, const FString& InputId)
	{
		if (IsSynthesisMaterial(InputId))
		{
			return TrainGrowth::GetMaterialDisplayName(InputId);
		}
		return TrainGrowth::GetGemDisplayName(Data, InputId);
	}

	bool IsRecipeInputValid(const UTrainGameData* Data, const FString& InputId)
	{
		if (IsSynthesisMaterial(InputId))
		{
			return true;
		}
		return Data && Data->FindGem(FName(*InputId)) != nullptr;
	}

	int32 CountRecipeInputHeld(const UTrainGameData* Data, const FTrainProfileData& D, const FString& InputId)
	{
		if (IsSynthesisMaterial(InputId))
		{
			return D.Materials.FindRef(InputId);
		}
		int32 Count = 0;
		for (const FTrainProfileItem& Item : D.Bag)
		{
			if (Item.IsKind(TEXT("Gem")) && Item.DefinitionId.Equals(InputId, ESearchCase::IgnoreCase))
			{
				++Count;
			}
		}
		return Count;
	}

	bool IsRecipeDataValid(const UTrainGameData* Data, const FTrainRecipeRow& Row)
	{
		if (!Data || Row.DisplayName.IsEmpty() || Row.OutputCount != 1)
		{
			return false;
		}
		if (Row.OutputKind == TEXT("Equipment"))
		{
			if (!Data->FindEquipment(FName(*Row.OutputId)) || Row.GloryLevel <= 0 || Row.AffixLevel < 1 || Row.AffixLevel > 3)
			{
				return false;
			}
		}
		else if (Row.OutputKind == TEXT("Gem"))
		{
			if (!Data->FindGem(FName(*Row.OutputId)) || Row.GloryLevel != 0 || Row.AffixLevel != 0)
			{
				return false;
			}
		}
		else
		{
			return false;
		}
		if (Row.GoldCost < 0 || Row.EssenceCost < 0)
		{
			return false;
		}
		if (Row.Input1Id.IsEmpty() || !IsRecipeInputValid(Data, Row.Input1Id) || Row.Input1Count <= 0)
		{
			return false;
		}
		if (Row.Input2Id.IsEmpty())
		{
			if (Row.Input2Count != 0)
			{
				return false;
			}
		}
		else if (!IsRecipeInputValid(Data, Row.Input2Id) || Row.Input2Count <= 0)
		{
			return false;
		}
		return true;
	}

	/** 合并 Input1/Input2（含同 ID 合并）后的需求列表。 */
	void GatherRecipeInputs(const FTrainRecipeRow& Row, TArray<TPair<FString, int32>>& OutInputs)
	{
		OutInputs.Reset();
		if (!Row.Input1Id.IsEmpty() && Row.Input1Count > 0)
		{
			OutInputs.Add(TPair<FString, int32>(Row.Input1Id, Row.Input1Count));
		}
		if (!Row.Input2Id.IsEmpty() && Row.Input2Count > 0)
		{
			for (TPair<FString, int32>& Pair : OutInputs)
			{
				if (Pair.Key.Equals(Row.Input2Id, ESearchCase::IgnoreCase))
				{
					Pair.Value += Row.Input2Count;
					return;
				}
			}
			OutInputs.Add(TPair<FString, int32>(Row.Input2Id, Row.Input2Count));
		}
	}

}

namespace TrainGrowth
{
	const TArray<FString>& GetAttributeOrder()
	{
		static const TArray<FString> Order = {
			TEXT("MaxHealth"), TEXT("Attack"), TEXT("Defense"), TEXT("CritRate"), TEXT("CritDamage"),
			TEXT("PhysicalBonus"), TEXT("FireBonus"), TEXT("IceBonus"), TEXT("LightningBonus"), TEXT("FollowUpRate"),
			TEXT("Valor"), TEXT("BasicAttackBonus"), TEXT("SkillDamageBonus"), TEXT("UltimateDamageBonus"), TEXT("AllDamageBonus"),
			TEXT("BreakEfficiency"), TEXT("BreakPower"), TEXT("CooldownReduction"), TEXT("HealingPower")
		};
		return Order;
	}

	int32 GetAttributeIndex(FName AttributeId)
	{
		return GetAttributeOrder().IndexOfByKey(AttributeId.ToString());
	}

	FString GetAttributeIdByIndex(int32 Index)
	{
		const TArray<FString>& Order = GetAttributeOrder();
		return Order.IsValidIndex(Index) ? Order[Index] : FString();
	}

	int32 GetProfileSkillLevel(const FTrainProfileData& Data, const FString& SkillId)
	{
		for (const FTrainProfileSkillEntry& Entry : Data.Skills)
		{
			if (Entry.SkillId.Equals(SkillId, ESearchCase::IgnoreCase))
			{
				return FMath::Max(1, Entry.Level);
			}
		}
		return 1;
	}

	bool ParseStatText(const FString& Text, TMap<FString, float>& Out)
	{
		Out.Reset();
		if (Text.IsEmpty())
		{
			return true;
		}
		TArray<FString> Pairs;
		Text.ParseIntoArray(Pairs, TEXT(";"), true);
		for (const FString& Pair : Pairs)
		{
			FString Key;
			FString ValueStr;
			if (!Pair.Split(TEXT(":"), &Key, &ValueStr))
			{
				return false;
			}
			Key = Key.TrimStartAndEnd();
			ValueStr = ValueStr.TrimStartAndEnd();
			if (Key.IsEmpty() || ValueStr.IsEmpty())
			{
				return false;
			}
			if (!ValueStr.IsNumeric())
			{
				return false;
			}
			Out.FindOrAdd(Key) += FCString::Atof(*ValueStr);
		}
		return true;
	}

	bool IsIntegerAttribute(FName AttributeId)
	{
		return AttributeId == FName(TEXT("MaxHealth")) || AttributeId == FName(TEXT("Attack")) || AttributeId == FName(TEXT("Defense"));
	}

	bool IsPercentAttribute(FName AttributeId)
	{
		return !IsIntegerAttribute(AttributeId);
	}

	FString FormatStat(const FString& AttributeId, float Value)
	{
		if (IsIntegerAttribute(FName(*AttributeId)))
		{
			return FString::Printf(TEXT("%d"), FMath::RoundToInt(Value));
		}
		return FString::Printf(TEXT("%.1f%%"), Value * 100.f);
	}

	FString GetAttributeDisplayName(const UTrainGameData* Data, FName AttributeId)
	{
		if (Data)
		{
			if (const FTrainAttributeRow* Row = Data->FindAttribute(AttributeId))
			{
				if (!Row->DisplayName.IsEmpty())
				{
					return Row->DisplayName.ToString();
				}
			}
		}
		return AttributeId.ToString();
	}

	float ComputeAffixValue(const UTrainGameData* Data, const FString& EquipmentId, int32 AffixLevel)
	{
		if (!Data)
		{
			return 0.f;
		}
		const FTrainEquipmentRow* Row = Data->FindEquipment(FName(*EquipmentId));
		if (!Row)
		{
			return 0.f;
		}
		const int32 RangeMin = Row->AffixLevelMin;
		const int32 RangeMax = Row->AffixLevelMax;
		float Value = Row->AffixValueMin;
		if (RangeMax > RangeMin)
		{
			const int32 Lv = FMath::Clamp(AffixLevel, RangeMin, RangeMax);
			Value = Row->AffixValueMin + (Row->AffixValueMax - Row->AffixValueMin) * static_cast<float>(Lv - RangeMin) / static_cast<float>(RangeMax - RangeMin);
		}
		if (IsIntegerAttribute(FName(*Row->AffixType)))
		{
			return static_cast<float>(FMath::RoundToInt(Value));
		}
		return FMath::RoundToFloat(Value * 10000.f) / 10000.f;
	}

	int32 ComputeCurrentGlory(const FTrainProfileData& Data)
	{
		int32 Sum = 0;
		for (int32 i = 0; i < Data.Equipment.Num() && i < TrainEquipmentSlotCount; ++i)
		{
			const FTrainProfileItem& Item = Data.Equipment[i];
			if (!Item.IsEmpty() && Item.IsKind(TEXT("Equipment")))
			{
				Sum += FMath::Max(0, Item.GloryLevel);
			}
		}
		return (Sum + TrainEquipmentSlotCount - 1) / TrainEquipmentSlotCount;
	}

	void RecomputeGlory(FTrainProfileData& Data)
	{
		Data.Glory.Current = ComputeCurrentGlory(Data);
		Data.Glory.Highest = FMath::Max(FMath::Max(0, Data.Glory.Highest), Data.Glory.Current);
	}

	FTrainAttributeSnapshot BuildSnapshot(const FTrainProfileData& Data, const UTrainGameData* GameData)
	{
		FTrainAttributeSnapshot Snap;
		Snap.bHasData = GameData != nullptr;
		if (GameData)
		{
			for (const FName& AttrId : GameData->GetRowNamesOf(TEXT("Attributes")))
			{
				const FTrainAttributeRow* Row = GameData->FindAttribute(AttrId);
				if (Row)
				{
					Snap.Base.Add(AttrId.ToString(), Row->DefaultValue);
					Snap.Growth.Add(AttrId.ToString(), 0.f);
					Snap.Final.Add(AttrId.ToString(), 0.f);
				}
			}
		}
		if (Snap.Base.Num() == 0)
		{
			Snap.Base.Add(TEXT("MaxHealth"), 1000.f);
			Snap.Base.Add(TEXT("Attack"), 100.f);
			Snap.Base.Add(TEXT("Defense"), 0.f);
			Snap.Growth.Add(TEXT("MaxHealth"), 0.f);
			Snap.Growth.Add(TEXT("Attack"), 0.f);
			Snap.Growth.Add(TEXT("Defense"), 0.f);
			Snap.Final.Add(TEXT("MaxHealth"), 1000.f);
			Snap.Final.Add(TEXT("Attack"), 100.f);
			Snap.Final.Add(TEXT("Defense"), 0.f);
		}

		// 装备基础 + 固定词条 + 宝石 + 套装词条计数
		TMap<FString, int32> SetCounts;
		for (int32 i = 0; i < Data.Equipment.Num() && i < TrainEquipmentSlotCount; ++i)
		{
			const FTrainProfileItem& Item = Data.Equipment[i];
			if (Item.IsEmpty() || !Item.IsKind(TEXT("Equipment")))
			{
				continue;
			}
			if (Item.DefinitionId.Equals(TEXT("LegacyEquip")))
			{
				continue;
			}
			const FTrainEquipmentRow* Row = GameData ? GameData->FindEquipment(FName(*Item.DefinitionId)) : nullptr;
			if (!Row)
			{
				continue;
			}
			AddStatsTo(Row->BaseStats, Snap.Growth);
			AddStat(Snap.Growth, Row->AffixType, Item.AffixValue);
			SetCounts.FindOrAdd(Row->SetId) += 1;
			if (!Item.Gem.IsEmpty())
			{
				if (const FTrainGemRow* GemRow = GameData->FindGem(FName(*Item.Gem)))
				{
					AddStat(Snap.Growth, GemRow->AffixType, GemRow->AffixValue);
					// 镶嵌的宝石计入所在装备的套装词条 +1（3.8.4）
					SetCounts.FindOrAdd(Row->SetId) += 1;
				}
			}
		}
		for (const TPair<FString, int32>& Pair : SetCounts)
		{
			const FTrainSetRow* SetRow = GameData ? GameData->FindSet(FName(*Pair.Key)) : nullptr;
			if (!SetRow)
			{
				continue;
			}
			if (Pair.Value >= SetRow->Threshold2)
			{
				AddStatsTo(SetRow->Effect2, Snap.Growth);
			}
			if (Pair.Value >= SetRow->Threshold4)
			{
				AddStatsTo(SetRow->Effect4, Snap.Growth);
			}
		}

		// 铭文
		for (int32 i = 0; i < Data.Runes.Num(); ++i)
		{
			if (Data.Runes[i].IsEmpty())
			{
				continue;
			}
			const FTrainRuneRow* RuneRow = GameData ? GameData->FindRune(FName(*Data.Runes[i])) : nullptr;
			if (RuneRow)
			{
				AddStat(Snap.Growth, RuneRow->Stat, RuneRow->Value);
			}
		}

		// 流脉与天赋
		const int32 FlowLevel = FMath::Clamp(Data.Flow.Level, 0, 99);
		for (int32 Lv = 1; Lv <= FlowLevel; ++Lv)
		{
			const FTrainFlowRow* FlowRow = GameData ? GameData->FindFlowLevel(FName(*Data.Flow.FlowId), Lv) : nullptr;
			if (!FlowRow)
			{
				continue;
			}
			AddStatsTo(FlowRow->StatBonus, Snap.Growth);
			const FString NodeId = FlowRow->UnlockNodeId;
			if (NodeId.IsEmpty() || !GameData)
			{
				continue;
			}
			const FTrainTalentRow* NodeTalent = GameData->FindTalent(FName(*NodeId));
			if (!NodeTalent)
			{
				continue;
			}
			if (NodeTalent->ChoiceGroup.IsEmpty())
			{
				AddStat(Snap.Growth, NodeTalent->Stat, NodeTalent->Value);
			}
			else
			{
				const TArray<const FTrainTalentRow*> GroupRows = GameData->FindTalentGroup(NodeTalent->ChoiceGroup,
					FName(*Data.Hero.SelectedHeroId), FName(*Data.Flow.FlowId), NodeTalent->UnlockLevel);
				const int32 Pick = (Data.Flow.TalentChoice == TEXT("B")) ? 1 : 0;
				if (GroupRows.IsValidIndex(Pick) && GroupRows[Pick])
				{
					AddStat(Snap.Growth, GroupRows[Pick]->Stat, GroupRows[Pick]->Value);
				}
				else if (GroupRows.Num() > 0 && GroupRows[0])
				{
					AddStat(Snap.Growth, GroupRows[0]->Stat, GroupRows[0]->Value);
				}
			}
		}

		// 武器等级
		if (GameData)
		{
			if (const FTrainWeaponRow* WeaponRow = GameData->FindWeapon(FName(*Data.Weapon.WeaponId)))
			{
				const float WeaponBonus = FMath::Max(0, Data.Weapon.Level - 1) * WeaponRow->AttackBonusPerLevel;
				AddStat(Snap.Growth, TEXT("Attack"), WeaponBonus);
			}
		}

		// 取整：整数属性
		for (TPair<FString, float>& Pair : Snap.Growth)
		{
			if (IsIntegerAttribute(FName(*Pair.Key)))
			{
				Pair.Value = static_cast<float>(FMath::RoundToInt(Pair.Value));
			}
		}
		for (const TPair<FString, float>& Pair : Snap.Base)
		{
			Snap.Final.Add(Pair.Key, Pair.Value + Snap.Growth.FindRef(Pair.Key));
		}
		for (TPair<FString, float>& Pair : Snap.Final)
		{
			if (IsIntegerAttribute(FName(*Pair.Key)))
			{
				Pair.Value = static_cast<float>(FMath::RoundToInt(Pair.Value));
			}
		}

		// 定位增益（不并入面板，仅供战斗结算与界面展示）
		if (GameData)
		{
			if (const FTrainRoleRow* RoleRow = GameData->FindRole(FName(*Data.Hero.RoleId)))
			{
				if (!RoleRow->EffectStat.IsEmpty())
				{
					Snap.Role.Add(RoleRow->EffectStat, RoleRow->EffectValue);
				}
			}
		}

		Snap.GloryCurrent = ComputeCurrentGlory(Data);
		Snap.GloryHighest = FMath::Max(Data.Glory.Highest, Snap.GloryCurrent);
		return Snap;
	}

	void GetTalentRowForChoice(const UTrainGameData* GameData, const FString& FlowId, FName HeroId, int32 UnlockLevel,
		const FString& Choice, const FTrainTalentRow*& OutFixed, const FTrainTalentRow*& OutChoiceA, const FTrainTalentRow*& OutChoiceB)
	{
		OutFixed = nullptr;
		OutChoiceA = nullptr;
		OutChoiceB = nullptr;
		if (!GameData)
		{
			return;
		}
		for (const FName& TalentId : GameData->GetTalentIds())
		{
			const FTrainTalentRow* Row = GameData->FindTalent(TalentId);
			if (!Row || Row->FlowId != FlowId || Row->HeroId != HeroId.ToString() || Row->UnlockLevel != UnlockLevel)
			{
				continue;
			}
			if (Row->ChoiceGroup.IsEmpty())
			{
				OutFixed = Row;
				return;
			}
			TArray<const FTrainTalentRow*> Group = GameData->FindTalentGroup(Row->ChoiceGroup, HeroId, FName(*FlowId), UnlockLevel);
			if (Group.Num() >= 1)
			{
				OutChoiceA = Group[0];
			}
			if (Group.Num() >= 2)
			{
				OutChoiceB = Group[1];
			}
			return;
		}
	}

	FString GetGemDisplayName(const UTrainGameData* Data, const FString& GemId)
	{
		if (Data)
		{
			if (const FTrainGemRow* Row = Data->FindGem(FName(*GemId)))
			{
				if (!Row->DisplayName.IsEmpty())
				{
					return Row->DisplayName.ToString();
				}
			}
		}
		return GemId;
	}

	FString GetRuneDisplayName(const UTrainGameData* Data, const FString& RuneId)
	{
		if (Data)
		{
			if (const FTrainRuneRow* Row = Data->FindRune(FName(*RuneId)))
			{
				if (!Row->DisplayName.IsEmpty())
				{
					return Row->DisplayName.ToString();
				}
			}
		}
		return RuneId;
	}

	FString GetMaterialDisplayName(const FString& MaterialId)
	{
		if (MaterialId == TEXT("TrainingShard"))
		{
			return TEXT("训练碎片");
		}
		if (MaterialId == TEXT("EssenceShard"))
		{
			return TEXT("精华碎片");
		}
		if (MaterialId == TEXT("SynthesisShard"))
		{
			return TEXT("合成材料");
		}
		return MaterialId;
	}

	FString GetItemShortName(const UTrainGameData* Data, const FTrainProfileItem& Item)
	{
		if (Item.IsKind(TEXT("Gem")))
		{
			return GetGemDisplayName(Data, Item.DefinitionId);
		}
		if (Item.IsKind(TEXT("Rune")))
		{
			return GetRuneDisplayName(Data, Item.DefinitionId);
		}
		if (Item.DefinitionId.Equals(TEXT("LegacyEquip")))
		{
			return FString::Printf(TEXT("旧版宝箱装备（荣耀装等 %d）"), Item.GloryLevel);
		}
		if (Data)
		{
			if (const FTrainEquipmentRow* Row = Data->FindEquipment(FName(*Item.DefinitionId)))
			{
				FString SetName;
				if (const FTrainSetRow* SetRow = Data->FindSet(FName(*Row->SetId)))
				{
					SetName = SetRow->DisplayName.ToString();
				}
				const int32 SlotIdx = TrainEquipmentSlotIndexFromKey(Row->Slot);
				const FString SlotName = (SlotIdx >= 0) ? FString(TrainEquipmentSlotDisplayName(SlotIdx)) : Row->Slot;
				return FString::Printf(TEXT("%s·%s"), *SetName, *SlotName);
			}
		}
		return Item.DefinitionId;
	}

	FString GetItemDisplayName(const UTrainGameData* Data, const FTrainProfileItem& Item)
	{
		if (Item.IsKind(TEXT("Equipment")))
		{
			return FString::Printf(TEXT("%s（荣耀装等 %d）"), *GetItemShortName(Data, Item), Item.GloryLevel);
		}
		return GetItemShortName(Data, Item);
	}

	FTrainProfileItem MakeEquipmentInstance(const UTrainGameData* Data, const FString& EquipmentId, int32 GloryLevel, TArray<FString>& InOutAllIds)
	{
		FTrainProfileItem Item;
		Item.Kind = TEXT("Equipment");
		Item.DefinitionId = EquipmentId;
		Item.GloryLevel = FMath::Max(1, GloryLevel);
		Item.Gem.Reset();
		if (Data)
		{
			if (const FTrainEquipmentRow* Row = Data->FindEquipment(FName(*EquipmentId)))
			{
				const int32 MinLv = FMath::Max(1, Row->AffixLevelMin);
				const int32 MaxLv = FMath::Max(MinLv, Row->AffixLevelMax);
				Item.AffixLevel = FMath::RandRange(MinLv, MaxLv);
				Item.AffixValue = ComputeAffixValue(Data, EquipmentId, Item.AffixLevel);
			}
		}
		// 唯一 ID
		const FString Prefix = TEXT("Eq-");
		FString Id = Prefix + FString::Printf(TEXT("%08x"), FMath::Rand());
		int32 Attempt = 0;
		while (InOutAllIds.Contains(Id) && Attempt++ < 10000)
		{
			Id = Prefix + FString::Printf(TEXT("%08x"), FMath::Rand());
		}
		InOutAllIds.Add(Id);
		Item.InstanceId = Id;
		return Item;
	}

	FTrainProfileItem MakeGemInstance(const UTrainGameData* Data, const FString& GemId, TArray<FString>& InOutAllIds)
	{
		FTrainProfileItem Item;
		Item.Kind = TEXT("Gem");
		Item.DefinitionId = GemId;
		const FString Prefix = TEXT("Gem-");
		FString Id = Prefix + FString::Printf(TEXT("%08x"), FMath::Rand());
		int32 Attempt = 0;
		while (InOutAllIds.Contains(Id) && Attempt++ < 10000)
		{
			Id = Prefix + FString::Printf(TEXT("%08x"), FMath::Rand());
		}
		InOutAllIds.Add(Id);
		Item.InstanceId = Id;
		return Item;
	}

	FTrainProfileItem MakeRuneInstance(const UTrainGameData* Data, const FString& RuneId, TArray<FString>& InOutAllIds)
	{
		FTrainProfileItem Item;
		Item.Kind = TEXT("Rune");
		Item.DefinitionId = RuneId;
		const FString Prefix = TEXT("Rune-");
		FString Id = Prefix + FString::Printf(TEXT("%08x"), FMath::Rand());
		int32 Attempt = 0;
		while (InOutAllIds.Contains(Id) && Attempt++ < 10000)
		{
			Id = Prefix + FString::Printf(TEXT("%08x"), FMath::Rand());
		}
		InOutAllIds.Add(Id);
		Item.InstanceId = Id;
		return Item;
	}

	int32 RemoveExpiredMails(FTrainProfileData& Data, const FString& ProfileId, int64 NowUtcSeconds)
	{
		int32 Removed = 0;
		for (int32 i = Data.Mailbox.Num() - 1; i >= 0; --i)
		{
			const FTrainProfileMail& Mail = Data.Mailbox[i];
			if (Mail.ExpiresAt > 0 && Mail.ExpiresAt <= NowUtcSeconds)
			{
				UE_LOG(LogTemp, Display, TEXT("[TrainGrowth] 邮件过期：Profile=%s %s（%s）"), *ProfileId, *Mail.MailId, *Mail.Subject);
				Data.Mailbox.RemoveAt(i);
				++Removed;
			}
		}
		return Removed;
	}

	int64 NowUtcSeconds()
	{
		return FDateTime::UtcNow().ToUnixTimestamp();
	}

	int32 GetMailboxCapacity(const UTrainGameData* GameData)
	{
		int32 Capacity = 50;
		if (GameData)
		{
			if (const FTrainGameRuleRow* Rule = GameData->FindGameRule(FName(TEXT("MailboxCapacity"))))
			{
				Capacity = FMath::Max(1, FMath::RoundToInt(Rule->Value));
			}
		}
		return Capacity;
	}

	float GetSkillMultiplier(const UTrainGameData* GameData, const FString& SkillId, int32 Level)
	{
		if (!GameData)
		{
			return 1.f;
		}
		const FTrainSkillRow* Row = GameData->FindSkill(FName(*SkillId));
		if (!Row)
		{
			return 1.f;
		}
		const float Base = Row->Damage / 100.f;
		return Base * (1.f + FMath::Max(0, Level - 1) * Row->LevelDamageBonus);
	}

	bool EquipItem(UTrainProfileSubsystem* Profile, const FString& InstanceId, FString& OutMessage)
	{
		OutMessage.Reset();
		UTrainGameData* Data = GetValidData(Profile);
		if (!Profile || !Profile->HasProfile() || !Data)
		{
			OutMessage = TEXT("存档失败：数据表未加载或档案不可用");
			return false;
		}
		FTrainProfileData& D = Profile->GetMutableData();
		const int32 BagIndex = FindBagIndex(D.Bag, InstanceId);
		if (BagIndex == INDEX_NONE)
		{
			OutMessage = TEXT("装备不存在或已穿戴");
			return false;
		}
		const FTrainProfileItem Item = D.Bag[BagIndex];
		if (!Item.IsKind(TEXT("Equipment")))
		{
			OutMessage = TEXT("该物品不是装备，无法穿戴");
			return false;
		}
		int32 Slot = INDEX_NONE;
		if (Item.DefinitionId.Equals(TEXT("LegacyEquip")))
		{
			// 旧版宝箱装备无部位信息：装入第一个空装备槽（3.1/3.6 允许装备）
			for (int32 i = 0; i < TrainEquipmentSlotCount; ++i)
			{
				const bool bOccupied = D.Equipment.IsValidIndex(i) && !D.Equipment[i].IsEmpty();
				if (!bOccupied)
				{
					Slot = i;
					break;
				}
			}
			if (Slot == INDEX_NONE)
			{
				OutMessage = TEXT("装备槽已满，无法装备旧版宝箱装备");
				return false;
			}
		}
		else if (!FindEquipmentSlotForDefinition(Data, Item.DefinitionId, Slot))
		{
			OutMessage = TEXT("装备数据无效，无法穿戴");
			return false;
		}
		const FTrainProfileData Backup = D;
		const FTrainAttributeSnapshot BeforeSnap = BuildSnapshot(D, Data);
		D.Bag.RemoveAt(BagIndex);
		FTrainProfileItem Old = D.Equipment.IsValidIndex(Slot) ? D.Equipment[Slot] : FTrainProfileItem();
		if (D.Equipment.Num() < TrainEquipmentSlotCount)
		{
			D.Equipment.SetNum(TrainEquipmentSlotCount);
		}
		D.Equipment[Slot] = Item;
		if (!Old.IsEmpty())
		{
			D.Bag.Add(Old);
		}
		RecomputeGlory(D);
		OutMessage = FString::Printf(TEXT("已装备「%s」"), *GetItemDisplayName(Data, Item));
		OutMessage += UnlockedSetNotices(Backup, D, Data);
		if (!CommitOrRollback(Profile, Backup, OutMessage))
		{
			return false;
		}
		UE_LOG(LogTemp, Display, TEXT("[TrainGrowth] 装备：Profile=%s %s %s（荣耀装等 %d）→ %s；当前荣耀装等 %d→%d"),
			*D.ProfileId, *Item.InstanceId, *Item.DefinitionId, Item.GloryLevel, TrainEquipmentSlotKey(Slot),
			BeforeSnap.GloryCurrent, D.Glory.Current);
		LogSnapshot(D.ProfileId, BuildSnapshot(D, Data));
		return true;
	}

	bool UnequipItem(UTrainProfileSubsystem* Profile, int32 SlotIndex, FString& OutMessage)
	{
		OutMessage.Reset();
		UTrainGameData* Data = GetValidData(Profile);
		if (!Profile || !Profile->HasProfile() || !Data)
		{
			OutMessage = TEXT("存档失败：数据表未加载或档案不可用");
			return false;
		}
		FTrainProfileData& D = Profile->GetMutableData();
		if (!D.Equipment.IsValidIndex(SlotIndex) || D.Equipment[SlotIndex].IsEmpty())
		{
			OutMessage = TEXT("该槽位没有已穿戴装备");
			return false;
		}
		if (D.Bag.Num() >= UTrainProfileSubsystem::MaxBagEntries)
		{
			OutMessage = TEXT("背包已满，无法卸下装备");
			return false;
		}
		const FTrainProfileData Backup = D;
		const FTrainAttributeSnapshot BeforeSnap = BuildSnapshot(D, Data);
		FTrainProfileItem Item = D.Equipment[SlotIndex];
		D.Equipment[SlotIndex] = FTrainProfileItem();
		D.Bag.Add(Item);
		RecomputeGlory(D);
		OutMessage = FString::Printf(TEXT("已卸下「%s」"), *GetItemDisplayName(Data, Item));
		if (!CommitOrRollback(Profile, Backup, OutMessage))
		{
			return false;
		}
		UE_LOG(LogTemp, Display, TEXT("[TrainGrowth] 卸下：Profile=%s %s %s（荣耀装等 %d）%s→背包；当前荣耀装等 %d→%d"),
			*D.ProfileId, *Item.InstanceId, *Item.DefinitionId, Item.GloryLevel, TrainEquipmentSlotKey(SlotIndex),
			BeforeSnap.GloryCurrent, D.Glory.Current);
		LogSnapshot(D.ProfileId, BuildSnapshot(D, Data));
		return true;
	}

	bool SocketGem(UTrainProfileSubsystem* Profile, int32 SlotIndex, const FString& GemInstanceId, FString& OutMessage)
	{
		OutMessage.Reset();
		UTrainGameData* Data = GetValidData(Profile);
		if (!Profile || !Profile->HasProfile() || !Data)
		{
			OutMessage = TEXT("存档失败：数据表未加载或档案不可用");
			return false;
		}
		FTrainProfileData& D = Profile->GetMutableData();
		if (!D.Equipment.IsValidIndex(SlotIndex) || D.Equipment[SlotIndex].IsEmpty())
		{
			OutMessage = TEXT("该槽位没有已穿戴装备");
			return false;
		}
		FTrainProfileItem& Equipped = D.Equipment[SlotIndex];
		if (!Equipped.IsKind(TEXT("Equipment")) || Equipped.DefinitionId.Equals(TEXT("LegacyEquip")))
		{
			OutMessage = TEXT("该装备没有宝石孔，无法镶嵌");
			return false;
		}
		const FTrainEquipmentRow* EqRow = Data->FindEquipment(FName(*Equipped.DefinitionId));
		if (!EqRow)
		{
			OutMessage = TEXT("装备数据无效，无法镶嵌");
			return false;
		}
		const bool bHasSocket = EqRow->GemSockets == TEXT("1");
		if (!bHasSocket)
		{
			OutMessage = TEXT("该装备没有宝石孔，无法镶嵌");
			return false;
		}
		if (!Equipped.Gem.IsEmpty())
		{
			OutMessage = TEXT("该装备已镶嵌宝石，请先卸下");
			return false;
		}
		const int32 GemIndex = FindBagIndex(D.Bag, GemInstanceId);
		if (GemIndex == INDEX_NONE || !D.Bag[GemIndex].IsKind(TEXT("Gem")))
		{
			OutMessage = TEXT("宝石不存在");
			return false;
		}
		const FString GemId = D.Bag[GemIndex].DefinitionId;
		const FTrainGemRow* GemRow = Data->FindGem(FName(*GemId));
		if (!GemRow)
		{
			OutMessage = TEXT("宝石数据无效");
			return false;
		}
		const FTrainProfileData Backup = D;
		const TMap<FString, int32> CountsBefore = ComputeSetCounts(D, Data);
		D.Bag.RemoveAt(GemIndex);
		Equipped.Gem = GemId;
		const TMap<FString, int32> CountsAfter = ComputeSetCounts(D, Data);
		OutMessage = FString::Printf(TEXT("已镶嵌「%s」到「%s」"), *GetGemDisplayName(Data, GemId), *GetItemShortName(Data, Equipped));
		if (!CommitOrRollback(Profile, Backup, OutMessage))
		{
			return false;
		}
		const int32 B = CountsBefore.FindRef(EqRow->SetId);
		const int32 A = CountsAfter.FindRef(EqRow->SetId);
		UE_LOG(LogTemp, Display, TEXT("[TrainGrowth] 镶嵌：Profile=%s %s ← %s（%s +%s）；%s套装词条 %d→%d"),
			*D.ProfileId, *Equipped.InstanceId, *GemId, *GemRow->AffixType,
			*FormatStat(GemRow->AffixType, GemRow->AffixValue), *EqRow->SetId, B, A);
		LogSnapshot(D.ProfileId, BuildSnapshot(D, Data));
		return true;
	}

	bool UnsocketGem(UTrainProfileSubsystem* Profile, int32 SlotIndex, FString& OutMessage)
	{
		OutMessage.Reset();
		UTrainGameData* Data = GetValidData(Profile);
		if (!Profile || !Profile->HasProfile() || !Data)
		{
			OutMessage = TEXT("存档失败：数据表未加载或档案不可用");
			return false;
		}
		FTrainProfileData& D = Profile->GetMutableData();
		if (!D.Equipment.IsValidIndex(SlotIndex) || D.Equipment[SlotIndex].IsEmpty())
		{
			OutMessage = TEXT("该槽位没有已穿戴装备");
			return false;
		}
		FTrainProfileItem& Equipped = D.Equipment[SlotIndex];
		if (Equipped.Gem.IsEmpty())
		{
			OutMessage = TEXT("该装备没有镶嵌宝石");
			return false;
		}
		if (D.Bag.Num() >= UTrainProfileSubsystem::MaxBagEntries)
		{
			OutMessage = TEXT("背包已满，无法卸下宝石");
			return false;
		}
		const FTrainProfileData Backup = D;
		const FString GemId = Equipped.Gem;
		const FString DisplayName = GetGemDisplayName(Data, GemId);
		TArray<FString> UsedIds;
		FTrainProfileItem GemItem = MakeGemInstance(Data, GemId, UsedIds);
		Equipped.Gem.Reset();
		D.Bag.Add(GemItem);
		OutMessage = FString::Printf(TEXT("已卸下「%s」"), *DisplayName);
		if (!CommitOrRollback(Profile, Backup, OutMessage))
		{
			return false;
		}
		UE_LOG(LogTemp, Display, TEXT("[TrainGrowth] 卸下宝石：Profile=%s %s → %s（%s）"), *D.ProfileId, *Equipped.InstanceId, *GemId, *DisplayName);
		LogSnapshot(D.ProfileId, BuildSnapshot(D, Data));
		return true;
	}

	bool EquipRune(UTrainProfileSubsystem* Profile, int32 SlotIndex, const FString& RuneInstanceId, FString& OutMessage)
	{
		OutMessage.Reset();
		UTrainGameData* Data = GetValidData(Profile);
		if (!Profile || !Profile->HasProfile() || !Data)
		{
			OutMessage = TEXT("存档失败：数据表未加载或档案不可用");
			return false;
		}
		FTrainProfileData& D = Profile->GetMutableData();
		if (SlotIndex < 0 || SlotIndex >= TrainRuneSlotCount || !D.Runes.IsValidIndex(SlotIndex))
		{
			OutMessage = TEXT("铭文槽位无效");
			return false;
		}
		if (!D.Runes[SlotIndex].IsEmpty())
		{
			OutMessage = TEXT("铭文槽已满，请先卸下");
			return false;
		}
		const int32 BagIndex = FindBagIndex(D.Bag, RuneInstanceId);
		if (BagIndex == INDEX_NONE || !D.Bag[BagIndex].IsKind(TEXT("Rune")))
		{
			OutMessage = TEXT("铭文不存在");
			return false;
		}
		const FString RuneId = D.Bag[BagIndex].DefinitionId;
		if (D.Runes.Contains(RuneId))
		{
			OutMessage = TEXT("同名铭文已装备");
			return false;
		}
		const FTrainRuneRow* RuneRow = Data->FindRune(FName(*RuneId));
		if (!RuneRow)
		{
			OutMessage = TEXT("铭文数据无效");
			return false;
		}
		const FTrainProfileData Backup = D;
		const float BeforeValue = BuildSnapshot(D, Data).GetFinal(FName(*RuneRow->Stat));
		D.Bag.RemoveAt(BagIndex);
		D.Runes[SlotIndex] = RuneId;
		const float AfterValue = BuildSnapshot(D, Data).GetFinal(FName(*RuneRow->Stat));
		OutMessage = FString::Printf(TEXT("已装备「%s」到槽位 %d；%s %s → %s"), *GetRuneDisplayName(Data, RuneId), SlotIndex + 1,
			*GetAttributeDisplayName(Data, FName(*RuneRow->Stat)), *FormatStat(RuneRow->Stat, BeforeValue), *FormatStat(RuneRow->Stat, AfterValue));
		if (!CommitOrRollback(Profile, Backup, OutMessage))
		{
			return false;
		}
		UE_LOG(LogTemp, Display, TEXT("[TrainGrowth] 铭文装备：Profile=%s %s → 槽位 %d；%s %s→%s"), *D.ProfileId, *RuneId, SlotIndex + 1,
			*RuneRow->Stat, *FormatStat(RuneRow->Stat, BeforeValue), *FormatStat(RuneRow->Stat, AfterValue));
		LogSnapshot(D.ProfileId, BuildSnapshot(D, Data));
		return true;
	}

	bool UnequipRune(UTrainProfileSubsystem* Profile, int32 SlotIndex, FString& OutMessage)
	{
		OutMessage.Reset();
		UTrainGameData* Data = GetValidData(Profile);
		if (!Profile || !Profile->HasProfile() || !Data)
		{
			OutMessage = TEXT("存档失败：数据表未加载或档案不可用");
			return false;
		}
		FTrainProfileData& D = Profile->GetMutableData();
		if (SlotIndex < 0 || SlotIndex >= TrainRuneSlotCount || !D.Runes.IsValidIndex(SlotIndex) || D.Runes[SlotIndex].IsEmpty())
		{
			OutMessage = TEXT("该铭文槽为空");
			return false;
		}
		if (D.Bag.Num() >= UTrainProfileSubsystem::MaxBagEntries)
		{
			OutMessage = TEXT("背包已满，无法卸下铭文");
			return false;
		}
		const FTrainProfileData Backup = D;
		const FString RuneId = D.Runes[SlotIndex];
		const FTrainRuneRow* RuneRow = Data->FindRune(FName(*RuneId));
		const FString DisplayName = GetRuneDisplayName(Data, RuneId);
		TArray<FString> UsedIds;
		FTrainProfileItem RuneItem = MakeRuneInstance(Data, RuneId, UsedIds);
		D.Runes[SlotIndex].Reset();
		D.Bag.Add(RuneItem);
		OutMessage = FString::Printf(TEXT("已卸下「%s」"), *DisplayName);
		if (!CommitOrRollback(Profile, Backup, OutMessage))
		{
			return false;
		}
		UE_LOG(LogTemp, Display, TEXT("[TrainGrowth] 铭文卸下：Profile=%s %s（槽位 %d）→ 背包"), *D.ProfileId, *RuneId, SlotIndex + 1);
		LogSnapshot(D.ProfileId, BuildSnapshot(D, Data));
		return true;
	}

	bool DisassembleItem(UTrainProfileSubsystem* Profile, const FString& InstanceId, FString& OutMessage)
	{
		OutMessage.Reset();
		UTrainGameData* Data = GetValidData(Profile);
		if (!Profile || !Profile->HasProfile() || !Data)
		{
			OutMessage = TEXT("存档失败：数据表未加载或档案不可用");
			return false;
		}
		FTrainProfileData& D = Profile->GetMutableData();
		const int32 BagIndex = FindBagIndex(D.Bag, InstanceId);
		if (BagIndex == INDEX_NONE)
		{
			// 已穿戴装备给出更明确提示
			for (const FTrainProfileItem& Eq : D.Equipment)
			{
				if (Eq.InstanceId.Equals(InstanceId))
				{
					OutMessage = TEXT("已装备物品需先卸下");
					return false;
				}
			}
			OutMessage = TEXT("装备不存在或已分解");
			return false;
		}
		const FTrainProfileItem Item = D.Bag[BagIndex];
		if (!Item.IsKind(TEXT("Equipment")))
		{
			OutMessage = TEXT("仅装备可分解");
			return false;
		}
		const FTrainProfileData Backup = D;
		D.Bag.RemoveAt(BagIndex);
		D.Materials.FindOrAdd(TEXT("SynthesisShard")) += 1;
		OutMessage = FString::Printf(TEXT("已分解「%s」，获得 %s ×1"), *GetItemDisplayName(Data, Item), *GetMaterialDisplayName(TEXT("SynthesisShard")));
		if (!CommitOrRollback(Profile, Backup, OutMessage))
		{
			return false;
		}
		UE_LOG(LogTemp, Display, TEXT("[TrainGrowth] 分解：Profile=%s %s %s → SynthesisShard ×1"), *D.ProfileId, *Item.InstanceId, *Item.DefinitionId);
		return true;
	}

	bool ClaimMail(UTrainProfileSubsystem* Profile, const FString& MailId, FString& OutMessage)
	{
		OutMessage.Reset();
		UTrainGameData* Data = GetValidData(Profile);
		if (!Profile || !Profile->HasProfile() || !Data)
		{
			OutMessage = TEXT("存档失败：数据表未加载或档案不可用");
			return false;
		}
		FTrainProfileData& D = Profile->GetMutableData();
		RemoveExpiredMails(D, D.ProfileId, NowUtcSeconds());
		int32 MailIndex = INDEX_NONE;
		for (int32 i = 0; i < D.Mailbox.Num(); ++i)
		{
			if (D.Mailbox[i].MailId.Equals(MailId))
			{
				MailIndex = i;
				break;
			}
		}
		if (MailIndex == INDEX_NONE)
		{
			OutMessage = TEXT("邮件已领取或不存在");
			return false;
		}
		const FTrainProfileMail Mail = D.Mailbox[MailIndex];
		if (D.Bag.Num() + Mail.Attachments.Num() > UTrainProfileSubsystem::MaxBagEntries)
		{
			OutMessage = TEXT("背包已满，无法领取，请先清理背包");
			return false;
		}
		const FTrainProfileData Backup = D;
		for (const FTrainProfileItem& Attachment : Mail.Attachments)
		{
			D.Bag.Add(Attachment);
		}
		const int32 Count = Mail.Attachments.Num();
		D.Mailbox.RemoveAt(MailIndex);
		OutMessage = FString::Printf(TEXT("已领取 %d 件物品"), Count);
		if (!CommitOrRollback(Profile, Backup, OutMessage))
		{
			return false;
		}
		UE_LOG(LogTemp, Display, TEXT("[TrainGrowth] 邮件领取：Profile=%s %s → 背包 %d 件；邮件数 %d→%d"),
			*D.ProfileId, *MailId, Count, Backup.Mailbox.Num(), D.Mailbox.Num());
		return true;
	}

	bool CanUpgradeWeapon(const FTrainProfileData& Data, const UTrainGameData* GameData, FString& OutReason)
	{
		OutReason.Reset();
		const FTrainWeaponRow* Row = GameData ? GameData->FindWeapon(FName(*Data.Weapon.WeaponId)) : nullptr;
		if (!Row)
		{
			OutReason = TEXT("武器数据无效");
			return false;
		}
		if (Data.Weapon.Level >= Row->MaxLevel)
		{
			OutReason = TEXT("已达最高等级");
			return false;
		}
		if (Data.Currencies.Gold < Row->UpgradeGoldCost)
		{
			OutReason = FString::Printf(TEXT("金币不足（需要 %d，当前 %d）"), Row->UpgradeGoldCost, Data.Currencies.Gold);
			return false;
		}
		if (Data.Currencies.Essence < Row->UpgradeEssenceCost)
		{
			OutReason = FString::Printf(TEXT("精华不足（需要 %d，当前 %d）"), Row->UpgradeEssenceCost, Data.Currencies.Essence);
			return false;
		}
		return true;
	}

	bool UpgradeWeapon(UTrainProfileSubsystem* Profile, FString& OutMessage)
	{
		OutMessage.Reset();
		UTrainGameData* Data = GetValidData(Profile);
		if (!Profile || !Profile->HasProfile() || !Data)
		{
			OutMessage = TEXT("存档失败：数据表未加载或档案不可用");
			return false;
		}
		FTrainProfileData& D = Profile->GetMutableData();
		if (!CanUpgradeWeapon(D, Data, OutMessage))
		{
			return false;
		}
		const FTrainWeaponRow* Row = Data->FindWeapon(FName(*D.Weapon.WeaponId));
		const FTrainProfileData Backup = D;
		D.Currencies.Gold -= Row->UpgradeGoldCost;
		D.Currencies.Essence -= Row->UpgradeEssenceCost;
		const int32 OldLevel = D.Weapon.Level;
		D.Weapon.Level += 1;
		OutMessage = FString::Printf(TEXT("武器「%s」升级至 Lv.%d"), *Row->DisplayName.ToString(), D.Weapon.Level);
		if (!CommitOrRollback(Profile, Backup, OutMessage))
		{
			return false;
		}
		UE_LOG(LogTemp, Display, TEXT("[TrainGrowth] 武器升级：Profile=%s %s Lv.%d→%d"), *D.ProfileId, *D.Weapon.WeaponId, OldLevel, D.Weapon.Level);
		LogSnapshot(D.ProfileId, BuildSnapshot(D, Data));
		return true;
	}

	bool CanUpgradeSkill(const FTrainProfileData& Data, const UTrainGameData* GameData, const FString& SkillId, FString& OutReason)
	{
		OutReason.Reset();
		const FTrainSkillRow* Row = GameData ? GameData->FindSkill(FName(*SkillId)) : nullptr;
		if (!Row)
		{
			OutReason = TEXT("技能数据无效");
			return false;
		}
		int32 Level = 1;
		for (const FTrainProfileSkillEntry& Entry : Data.Skills)
		{
			if (Entry.SkillId.Equals(SkillId))
			{
				Level = Entry.Level;
				break;
			}
		}
		if (Level >= Row->MaxLevel)
		{
			OutReason = TEXT("已达最高等级");
			return false;
		}
		if (Data.Currencies.Gold < Row->UpgradeGoldCost)
		{
			OutReason = FString::Printf(TEXT("金币不足（需要 %d，当前 %d）"), Row->UpgradeGoldCost, Data.Currencies.Gold);
			return false;
		}
		if (Data.Currencies.Essence < Row->UpgradeEssenceCost)
		{
			OutReason = FString::Printf(TEXT("精华不足（需要 %d，当前 %d）"), Row->UpgradeEssenceCost, Data.Currencies.Essence);
			return false;
		}
		if (Row->UpgradeMaterialCount > 0)
		{
			const int32 Have = Data.Materials.FindRef(Row->UpgradeMaterialId);
			if (Have < Row->UpgradeMaterialCount)
			{
				OutReason = FString::Printf(TEXT("材料不足：%s %d/%d"), *GetMaterialDisplayName(Row->UpgradeMaterialId), Have, Row->UpgradeMaterialCount);
				return false;
			}
		}
		return true;
	}

	bool UpgradeSkill(UTrainProfileSubsystem* Profile, const FString& SkillId, FString& OutMessage)
	{
		OutMessage.Reset();
		UTrainGameData* Data = GetValidData(Profile);
		if (!Profile || !Profile->HasProfile() || !Data)
		{
			OutMessage = TEXT("存档失败：数据表未加载或档案不可用");
			return false;
		}
		FTrainProfileData& D = Profile->GetMutableData();
		if (!CanUpgradeSkill(D, Data, SkillId, OutMessage))
		{
			return false;
		}
		const FTrainSkillRow* Row = Data->FindSkill(FName(*SkillId));
		FTrainProfileSkillEntry* Entry = D.Skills.FindByPredicate([&SkillId](const FTrainProfileSkillEntry& E) { return E.SkillId.Equals(SkillId); });
		if (!Entry)
		{
			OutMessage = TEXT("技能数据无效");
			return false;
		}
		const FTrainProfileData Backup = D;
		D.Currencies.Gold -= Row->UpgradeGoldCost;
		D.Currencies.Essence -= Row->UpgradeEssenceCost;
		if (Row->UpgradeMaterialCount > 0)
		{
			D.Materials.FindOrAdd(Row->UpgradeMaterialId) -= Row->UpgradeMaterialCount;
		}
		const int32 OldLevel = Entry->Level;
		Entry->Level += 1;
		OutMessage = FString::Printf(TEXT("技能「%s」升级至 Lv.%d"), *Row->DisplayName.ToString(), Entry->Level);
		if (!CommitOrRollback(Profile, Backup, OutMessage))
		{
			return false;
		}
		UE_LOG(LogTemp, Display, TEXT("[TrainGrowth] 技能升级：Profile=%s %s Lv.%d→%d"), *D.ProfileId, *SkillId, OldLevel, Entry->Level);
		return true;
	}

	bool CanUpgradeFlow(const FTrainProfileData& Data, const UTrainGameData* GameData, FString& OutReason)
	{
		OutReason.Reset();
		if (!GameData)
		{
			OutReason = TEXT("数据表未加载");
			return false;
		}
		const FTrainFlowRow* Next = GameData->FindFlowLevel(FName(*Data.Flow.FlowId), Data.Flow.Level + 1);
		if (!Next)
		{
			OutReason = TEXT("已达最高等级");
			return false;
		}
		if (Data.Currencies.Gold < Next->GoldCost)
		{
			OutReason = FString::Printf(TEXT("金币不足（需要 %d，当前 %d）"), Next->GoldCost, Data.Currencies.Gold);
			return false;
		}
		if (Data.Currencies.Essence < Next->EssenceCost)
		{
			OutReason = FString::Printf(TEXT("精华不足（需要 %d，当前 %d）"), Next->EssenceCost, Data.Currencies.Essence);
			return false;
		}
		if (Next->MaterialCount > 0)
		{
			const int32 Have = Data.Materials.FindRef(Next->MaterialId);
			if (Have < Next->MaterialCount)
			{
				OutReason = FString::Printf(TEXT("材料不足：%s %d/%d"), *GetMaterialDisplayName(Next->MaterialId), Have, Next->MaterialCount);
				return false;
			}
		}
		return true;
	}

	bool UpgradeFlow(UTrainProfileSubsystem* Profile, FString& OutMessage)
	{
		OutMessage.Reset();
		UTrainGameData* Data = GetValidData(Profile);
		if (!Profile || !Profile->HasProfile() || !Data)
		{
			OutMessage = TEXT("存档失败：数据表未加载或档案不可用");
			return false;
		}
		FTrainProfileData& D = Profile->GetMutableData();
		if (!CanUpgradeFlow(D, Data, OutMessage))
		{
			return false;
		}
		const FTrainFlowRow* Next = Data->FindFlowLevel(FName(*D.Flow.FlowId), D.Flow.Level + 1);
		const FTrainProfileData Backup = D;
		D.Currencies.Gold -= Next->GoldCost;
		D.Currencies.Essence -= Next->EssenceCost;
		if (Next->MaterialCount > 0)
		{
			D.Materials.FindOrAdd(Next->MaterialId) -= Next->MaterialCount;
		}
		const int32 OldLevel = D.Flow.Level;
		D.Flow.Level += 1;
		OutMessage = FString::Printf(TEXT("流脉升级至 Lv.%d"), D.Flow.Level);
		if (!CommitOrRollback(Profile, Backup, OutMessage))
		{
			return false;
		}
		UE_LOG(LogTemp, Display, TEXT("[TrainGrowth] 流脉升级：Profile=%s %s Lv.%d→%d"), *D.ProfileId, *D.Flow.FlowId, OldLevel, D.Flow.Level);
		LogSnapshot(D.ProfileId, BuildSnapshot(D, Data));
		return true;
	}

	bool SelectTalent(UTrainProfileSubsystem* Profile, const FString& Choice, FString& OutMessage)
	{
		OutMessage.Reset();
		UTrainGameData* Data = GetValidData(Profile);
		if (!Profile || !Profile->HasProfile() || !Data)
		{
			OutMessage = TEXT("存档失败：数据表未加载或档案不可用");
			return false;
		}
		FTrainProfileData& D = Profile->GetMutableData();
		const FString Upper = Choice.ToUpper();
		if (Upper != TEXT("A") && Upper != TEXT("B"))
		{
			OutMessage = TEXT("天赋选项无效");
			return false;
		}
		// 需要流脉达到二选一天赋所在等级（Lv2 及对应解锁节点）
		if (D.Flow.Level < 2)
		{
			OutMessage = TEXT("未解锁（流脉 Lv2）");
			return false;
		}
		const FTrainTalentRow* Chosen = nullptr;
		for (const FName& TalentId : Data->GetTalentIds())
		{
			const FTrainTalentRow* Row = Data->FindTalent(TalentId);
			if (!Row || Row->FlowId != D.Flow.FlowId || Row->HeroId != D.Hero.SelectedHeroId || Row->ChoiceGroup.IsEmpty())
			{
				continue;
			}
			if (Row->UnlockLevel <= D.Flow.Level)
			{
				const FTrainFlowRow* FlowRow = Data->FindFlowLevel(FName(*D.Flow.FlowId), Row->UnlockLevel);
				if (FlowRow && FlowRow->UnlockNodeId == TalentId.ToString())
				{
					Chosen = Row;
					break;
				}
			}
		}
		if (!Chosen)
		{
			OutMessage = TEXT("未解锁（流脉 Lv2）");
			return false;
		}
		// 校验 ChoiceGroup 组存在
		const TArray<const FTrainTalentRow*> Group = Data->FindTalentGroup(Chosen->ChoiceGroup, FName(*D.Hero.SelectedHeroId), FName(*D.Flow.FlowId), Chosen->UnlockLevel);
		if (Group.Num() < 2)
		{
			OutMessage = TEXT("天赋数据无效");
			return false;
		}
		const FTrainProfileData Backup = D;
		D.Flow.TalentChoice = Upper;
		OutMessage = FString::Printf(TEXT("已切换二选一天赋：%s"), Upper == TEXT("A") ? TEXT("A") : TEXT("B"));
		if (!CommitOrRollback(Profile, Backup, OutMessage))
		{
			return false;
		}
		UE_LOG(LogTemp, Display, TEXT("[TrainGrowth] 天赋选择：Profile=%s %s %s"), *D.ProfileId, *D.Flow.FlowId, *Upper);
		LogSnapshot(D.ProfileId, BuildSnapshot(D, Data));
		return true;
	}

	bool GrantS5Kit(UTrainProfileSubsystem* Profile, FString& OutMessage)
	{
		OutMessage.Reset();
		UTrainGameData* Data = GetValidData(Profile);
		if (!Profile || !Profile->HasProfile() || !Data)
		{
			OutMessage = TEXT("存档失败：数据表未加载或档案不可用");
			return false;
		}
		FTrainProfileData& D = Profile->GetMutableData();
		if (D.ProcessedRewardIds.Contains(TEXT("S5Kit:1")))
		{
			return true;
		}
		const FTrainProfileData Backup = D;
		TArray<FString> UsedIds;
		for (const FTrainProfileItem& Eq : D.Equipment) { if (!Eq.InstanceId.IsEmpty()) UsedIds.Add(Eq.InstanceId); }
		for (const FTrainProfileItem& B : D.Bag) { if (!B.InstanceId.IsEmpty()) UsedIds.Add(B.InstanceId); }
		for (const FTrainProfileMail& M : D.Mailbox) { for (const FTrainProfileItem& A : M.Attachments) { if (!A.InstanceId.IsEmpty()) UsedIds.Add(A.InstanceId); } }

		const TArray<FString> KitDefs = {
			TEXT("Ember_Head"), TEXT("Ember_Chest"), TEXT("Ember_Legs"), TEXT("Ember_Boots"), TEXT("Ember_Accessory"),
			TEXT("Frost_Head"), TEXT("Frost_Chest"), TEXT("Frost_Legs"), TEXT("Frost_Boots"), TEXT("Frost_Accessory")
		};
		TArray<FTrainProfileItem> NewItems;
		for (const FString& Def : KitDefs)
		{
			const FTrainEquipmentRow* Row = Data->FindEquipment(FName(*Def));
			if (!Row)
			{
				OutMessage = TEXT("存档失败：测试包数据缺失");
				return false;
			}
			FTrainProfileItem Item = MakeEquipmentInstance(Data, Def, 10, UsedIds);
			Item.AffixLevel = 2;
			Item.AffixValue = ComputeAffixValue(Data, Def, 2);
			NewItems.Add(Item);
		}
		for (int32 i = 0; i < 2; ++i)
		{
			NewItems.Add(MakeGemInstance(Data, TEXT("Gem_Flame"), UsedIds));
			NewItems.Add(MakeGemInstance(Data, TEXT("Gem_Frost"), UsedIds));
		}
		TArray<FTrainProfileItem> Overflow;
		for (const FTrainProfileItem& Item : NewItems)
		{
			if (D.Bag.Num() < UTrainProfileSubsystem::MaxBagEntries)
			{
				D.Bag.Add(Item);
			}
			else
			{
				Overflow.Add(Item);
			}
		}
		if (Overflow.Num() > 0)
		{
			const int32 Capacity = GetMailboxCapacity(Data);
			if (D.Mailbox.Num() >= Capacity)
			{
				D = Backup;
				OutMessage = TEXT("存档失败：背包与邮件均已满，无法领取测试包");
				UE_LOG(LogTemp, Warning, TEXT("[TrainGrowth] 测试包发放失败：邮箱已满，跳过"));
				return false;
			}
			FTrainProfileMail Mail;
			Mail.MailId = UTrainProfileSubsystem::MakeMailId(D);
			Mail.Subject = TEXT("测试包奖励（背包已满）");
			Mail.Body = TEXT("背包已满，以下物品由系统邮件补发。");
			Mail.Attachments = Overflow;
			Mail.CreatedAt = NowUtcSeconds();
			Mail.ExpiresAt = 0;
			D.Mailbox.Add(Mail);
		}
		D.Currencies.Gold += 500;
		D.Currencies.Essence += 100;
		D.Materials.FindOrAdd(TEXT("TrainingShard")) += 10;
		D.Materials.FindOrAdd(TEXT("EssenceShard")) += 3;
		D.DungeonKeys += 5;
		D.ProcessedRewardIds.Add(TEXT("S5Kit:1"));
		OutMessage = TEXT("已发放 S5 测试包");
		if (!CommitOrRollback(Profile, Backup, OutMessage))
		{
			return false;
		}
		UE_LOG(LogTemp, Display, TEXT("[TrainGrowth] 测试包发放：Profile=%s 装备 10 件、宝石 4 颗、金币+500、精华+100、训练碎片+10、精华碎片+3、钥匙+5（溢出邮件 %d 件）"),
			*D.ProfileId, Overflow.Num());
		return true;
	}

	bool CanSynthesize(const FTrainProfileData& InData, const UTrainGameData* GameData, const FString& RecipeId, FString& OutReason)
	{
		OutReason.Reset();
		const FTrainRecipeRow* Row = GameData ? GameData->FindRecipe(FName(*RecipeId)) : nullptr;
		if (!Row)
		{
			OutReason = TEXT("配方不存在");
			return false;
		}
		if (!IsRecipeDataValid(GameData, *Row))
		{
			OutReason = TEXT("配方数据无效");
			return false;
		}
		TArray<TPair<FString, int32>> Inputs;
		GatherRecipeInputs(*Row, Inputs);
		for (const TPair<FString, int32>& Input : Inputs)
		{
			const int32 Held = CountRecipeInputHeld(GameData, InData, Input.Key);
			if (Held < Input.Value)
			{
				OutReason = FString::Printf(TEXT("材料不足：%s %d/%d"), *GetRecipeInputDisplayName(GameData, Input.Key), Held, Input.Value);
				return false;
			}
		}
		if (InData.Currencies.Gold < Row->GoldCost)
		{
			OutReason = FString::Printf(TEXT("金币不足（需要 %d，当前 %d）"), Row->GoldCost, InData.Currencies.Gold);
			return false;
		}
		if (InData.Currencies.Essence < Row->EssenceCost)
		{
			OutReason = FString::Printf(TEXT("精华不足（需要 %d，当前 %d）"), Row->EssenceCost, InData.Currencies.Essence);
			return false;
		}
		// 扣除宝石输入后仍需留有至少 1 个背包空位（产物入包后不超过 1000）
		int32 RemainingBag = InData.Bag.Num();
		for (const TPair<FString, int32>& Input : Inputs)
		{
			if (!IsSynthesisMaterial(Input.Key))
			{
				RemainingBag -= Input.Value;
			}
		}
		if (RemainingBag >= UTrainProfileSubsystem::MaxBagEntries)
		{
			OutReason = TEXT("背包已满，无法合成");
			return false;
		}
		return true;
	}

	bool Synthesize(UTrainProfileSubsystem* Profile, const FString& RecipeId, FString& OutMessage)
	{
		OutMessage.Reset();
		UTrainGameData* Data = GetValidData(Profile);
		if (!Profile || !Profile->HasProfile() || !Data)
		{
			OutMessage = TEXT("存档失败：数据表未加载或档案不可用");
			return false;
		}
		FTrainProfileData& D = Profile->GetMutableData();
		auto Fail = [&D, &OutMessage, &RecipeId](const FString& Msg)
		{
			OutMessage = Msg;
			UE_LOG(LogTemp, Warning, TEXT("[TrainGrowth] 合成失败：Profile=%s Recipe=%s 原因=%s"), *D.ProfileId, *RecipeId, *OutMessage);
			return false;
		};
		const FTrainRecipeRow* Row = Data->FindRecipe(FName(*RecipeId));
		if (!Row)
		{
			return Fail(TEXT("配方不存在"));
		}
		if (!IsRecipeDataValid(Data, *Row))
		{
			return Fail(TEXT("配方数据无效"));
		}
		TArray<TPair<FString, int32>> Inputs;
		GatherRecipeInputs(*Row, Inputs);
		for (const TPair<FString, int32>& Input : Inputs)
		{
			const int32 Held = CountRecipeInputHeld(Data, D, Input.Key);
			if (Held < Input.Value)
			{
				return Fail(FString::Printf(TEXT("材料不足：%s %d/%d"), *GetRecipeInputDisplayName(Data, Input.Key), Held, Input.Value));
			}
		}
		if (D.Currencies.Gold < Row->GoldCost)
		{
			return Fail(FString::Printf(TEXT("金币不足（需要 %d，当前 %d）"), Row->GoldCost, D.Currencies.Gold));
		}
		if (D.Currencies.Essence < Row->EssenceCost)
		{
			return Fail(FString::Printf(TEXT("精华不足（需要 %d，当前 %d）"), Row->EssenceCost, D.Currencies.Essence));
		}

		const FTrainProfileData Backup = D;
		// ⑤ 扣除输入（材料从 Materials 扣；宝石按背包实例顺序消耗）
		for (const TPair<FString, int32>& Input : Inputs)
		{
			if (IsSynthesisMaterial(Input.Key))
			{
				D.Materials.FindOrAdd(Input.Key) -= Input.Value;
			}
			else
			{
				int32 ToRemove = Input.Value;
				for (int32 i = 0; i < D.Bag.Num() && ToRemove > 0;)
				{
					if (D.Bag[i].IsKind(TEXT("Gem")) && D.Bag[i].DefinitionId.Equals(Input.Key, ESearchCase::IgnoreCase))
					{
						D.Bag.RemoveAt(i);
						--ToRemove;
					}
					else
					{
						++i;
					}
				}
			}
		}
		D.Currencies.Gold -= Row->GoldCost;
		D.Currencies.Essence -= Row->EssenceCost;

		// ⑥ 背包容量检查（扣除输入后）
		if (D.Bag.Num() >= UTrainProfileSubsystem::MaxBagEntries)
		{
			D = Backup;
			return Fail(TEXT("背包已满，无法合成"));
		}

		// ⑦ 生成输出
		TArray<FString> UsedIds;
		for (const FTrainProfileItem& Eq : D.Equipment) { if (!Eq.InstanceId.IsEmpty()) UsedIds.Add(Eq.InstanceId); }
		for (const FTrainProfileItem& B : D.Bag) { if (!B.InstanceId.IsEmpty()) UsedIds.Add(B.InstanceId); }
		for (const FTrainProfileMail& M : D.Mailbox) { for (const FTrainProfileItem& A : M.Attachments) { if (!A.InstanceId.IsEmpty()) UsedIds.Add(A.InstanceId); } }

		FTrainProfileItem Product;
		if (Row->OutputKind == TEXT("Equipment"))
		{
			Product = MakeEquipmentInstance(Data, Row->OutputId, Row->GloryLevel, UsedIds);
			Product.AffixLevel = Row->AffixLevel;
			Product.AffixValue = ComputeAffixValue(Data, Row->OutputId, Product.AffixLevel);
			Product.Gem.Reset();
		}
		else
		{
			Product = MakeGemInstance(Data, Row->OutputId, UsedIds);
		}
		D.Bag.Add(Product);

		// ⑧ 重算荣耀装等（背包物品不影响当前/历史）
		RecomputeGlory(D);

		// ⑨ 保存（失败自动回滚）
		const FString ProductName = GetItemDisplayName(Data, Product);
		OutMessage = FString::Printf(TEXT("已合成「%s」"), *ProductName);
		if (!CommitOrRollback(Profile, Backup, OutMessage))
		{
			return false;
		}
		UE_LOG(LogTemp, Display, TEXT("[TrainGrowth] 合成：Profile=%s Recipe=%s → %s；背包 %d/%d"),
			*D.ProfileId, *RecipeId, *ProductName, D.Bag.Num(), UTrainProfileSubsystem::MaxBagEntries);
		LogSnapshot(D.ProfileId, BuildSnapshot(D, Data));
		return true;
	}

	bool IsKnownGrowthOp(const FString& Op)
	{
		static const TSet<FString> Known = {
			TEXT("UpgradeWeapon"), TEXT("UpgradeSkill"), TEXT("UpgradeFlow"), TEXT("SelectTalent"),
			TEXT("UnequipItem"), TEXT("UnsocketGem"), TEXT("EquipItem"), TEXT("SocketGem"),
			TEXT("DisassembleItem"), TEXT("UnequipRune"), TEXT("EquipRune"), TEXT("ClaimMail"),
			TEXT("Synthesize")
		};
		return Known.Contains(Op);
	}

	bool ExecuteGrowthOp(UTrainProfileSubsystem* Profile, const FString& Op, int32 SlotIndex, const FString& Arg, FString& OutMessage)
	{
		OutMessage.Reset();
		if (!Profile || !Profile->HasProfile())
		{
			OutMessage = TEXT("档案不可用");
			return false;
		}
		if (Op == TEXT("UpgradeWeapon")) { return UpgradeWeapon(Profile, OutMessage); }
		if (Op == TEXT("UpgradeSkill")) { return UpgradeSkill(Profile, Arg, OutMessage); }
		if (Op == TEXT("UpgradeFlow")) { return UpgradeFlow(Profile, OutMessage); }
		if (Op == TEXT("SelectTalent")) { return SelectTalent(Profile, Arg, OutMessage); }
		if (Op == TEXT("UnequipItem")) { return UnequipItem(Profile, SlotIndex, OutMessage); }
		if (Op == TEXT("UnsocketGem")) { return UnsocketGem(Profile, SlotIndex, OutMessage); }
		if (Op == TEXT("EquipItem")) { return EquipItem(Profile, Arg, OutMessage); }
		if (Op == TEXT("SocketGem")) { return SocketGem(Profile, SlotIndex, Arg, OutMessage); }
		if (Op == TEXT("DisassembleItem")) { return DisassembleItem(Profile, Arg, OutMessage); }
		if (Op == TEXT("UnequipRune")) { return UnequipRune(Profile, SlotIndex, OutMessage); }
		if (Op == TEXT("EquipRune")) { return EquipRune(Profile, SlotIndex, Arg, OutMessage); }
		if (Op == TEXT("ClaimMail")) { return ClaimMail(Profile, Arg, OutMessage); }
		if (Op == TEXT("Synthesize")) { return Synthesize(Profile, Arg, OutMessage); }
		OutMessage = TEXT("未知养成操作");
		return false;
	}
}
