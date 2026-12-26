#include "TrainDrop.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "TrainGameData.h"
#include "TrainGrowth.h"
#include "TrainProfile.h"
#include "TrainTableRows.h"

namespace
{
	/** 进程内已结算事件（键：ProfileId 小写 + "|" + EventId）；跨存档以 ProcessedRewardIds 为准备份。 */
	TSet<FString> GProcessedWorldKillEvents;

	FString MakeProcessedKey(const FString& ProfileId, const FString& EventId)
	{
		return ProfileId.ToLower() + TEXT("|") + EventId;
	}

	UTrainProfileSubsystem* GetLocalProfile(const UWorld* World)
	{
		if (!World)
		{
			return nullptr;
		}
		UGameInstance* GI = World->GetGameInstance();
		return GI ? GI->GetSubsystem<UTrainProfileSubsystem>() : nullptr;
	}

	bool IsWorldKillItemType(const FString& ItemType)
	{
		return ItemType.Equals(TEXT("Currency"), ESearchCase::IgnoreCase)
			|| ItemType.Equals(TEXT("Material"), ESearchCase::IgnoreCase)
			|| ItemType.Equals(TEXT("Equipment"), ESearchCase::IgnoreCase)
			|| ItemType.Equals(TEXT("Gem"), ESearchCase::IgnoreCase)
			|| ItemType.Equals(TEXT("Rune"), ESearchCase::IgnoreCase);
	}
}

namespace TrainDrop
{
	bool IsWorldKillBehavior(const FString& Behavior)
	{
		return Behavior.Equals(TEXT("Melee"), ESearchCase::IgnoreCase)
			|| Behavior.Equals(TEXT("Ranged"), ESearchCase::IgnoreCase)
			|| Behavior.Equals(TEXT("Charge"), ESearchCase::IgnoreCase);
	}

	FString MakeWorldKillEventId(const FString& ProfileId, const FString& EnemySpawnId, int32 KillSeq)
	{
		return FString::Printf(TEXT("WorldKill:%s:%s:%d"), *ProfileId, *EnemySpawnId, KillSeq);
	}

	bool IsWorldKillEventProcessed(const FString& ProfileId, const FString& EventId)
	{
		return GProcessedWorldKillEvents.Contains(MakeProcessedKey(ProfileId, EventId));
	}

	void ResetProcessedEventsForTests()
	{
		GProcessedWorldKillEvents.Reset();
	}

	bool RollWorldKillReward(UWorld* World, const FString& ProfileId, int32 GloryHighest, const FString& EnemyId,
		const FString& EventId, FTrainWorldKillReward& OutReward, FString& OutError)
	{
		OutError.Reset();
		OutReward = FTrainWorldKillReward();
		OutReward.ProfileId = ProfileId;
		OutReward.EnemyId = EnemyId;
		OutReward.EventId = EventId;

		UTrainGameData* Data = UTrainGameData::Get(World);
		if (Data)
		{
			Data->EnsureLoaded();
		}
		if (!Data)
		{
			OutError = TEXT("掉落失败：数据表未加载");
			return false;
		}
		if (!Data->IsDataValid())
		{
			OutError = TEXT("掉落失败：数据表校验失败");
			return false;
		}
		const FTrainEnemyRow* EnemyRow = Data->FindEnemy(FName(*EnemyId));
		if (!EnemyRow || !IsWorldKillBehavior(EnemyRow->Behavior))
		{
			OutError = FString::Printf(TEXT("掉落失败：该敌人不掉落（%s）"), *EnemyId);
			return false;
		}

		UDataTable* DropsTable = Data->FindTable(TEXT("Drops"));
		if (!DropsTable)
		{
			OutError = TEXT("掉落失败：掉落表未加载");
			return false;
		}

		bool bMatchedAny = false;
		const int32 SafeGlory = FMath::Max(0, GloryHighest);
		for (const FName& RowName : DropsTable->GetRowNames())
		{
			const FTrainDropRow* Row = Data->FindDrop(RowName);
			if (!Row)
			{
				continue;
			}
			if (!Row->SourceType.Equals(TEXT("WorldKill"), ESearchCase::IgnoreCase)
				|| !Row->SourceId.Equals(EnemyId, ESearchCase::IgnoreCase))
			{
				continue;
			}
			bMatchedAny = true;
			if (Row->DropChance <= 0.f)
			{
				continue;
			}
			if (Row->DropChance < 1.f && FMath::FRand() > Row->DropChance)
			{
				continue;
			}
			if (!IsWorldKillItemType(Row->ItemType))
			{
				OutError = FString::Printf(TEXT("掉落失败：未知物品类型（%s）"), *Row->ItemType);
				return false;
			}

			const int32 MinCount = FMath::Max(1, Row->MinCount);
			const int32 MaxCount = FMath::Max(MinCount, Row->MaxCount);
			const int32 RolledCount = FMath::RandRange(MinCount, MaxCount);

			FTrainDropEntry Entry;
			Entry.ItemType = Row->ItemType;

			if (Row->ItemType.Equals(TEXT("Currency"), ESearchCase::IgnoreCase))
			{
				if (!Row->ItemId.Equals(TEXT("Gold"), ESearchCase::IgnoreCase) && !Row->ItemId.Equals(TEXT("Essence"), ESearchCase::IgnoreCase))
				{
					OutError = FString::Printf(TEXT("掉落失败：未知货币类型（%s）"), *Row->ItemId);
					return false;
				}
				Entry.ItemId = Row->ItemId.Equals(TEXT("Gold"), ESearchCase::IgnoreCase) ? TEXT("Gold") : TEXT("Essence");
				Entry.Count = RolledCount;
			}
			else if (Row->ItemType.Equals(TEXT("Material"), ESearchCase::IgnoreCase))
			{
				Entry.ItemId = Row->ItemId;
				Entry.Count = RolledCount;
			}
			else if (Row->ItemType.Equals(TEXT("Equipment"), ESearchCase::IgnoreCase))
			{
				FString DefId = Row->ItemId;
				if (DefId.Equals(TEXT("SetEquip"), ESearchCase::IgnoreCase))
				{
					const TArray<FName> Ids = Data->GetEquipmentIds();
					if (Ids.Num() == 0)
					{
						continue;
					}
					DefId = Ids[FMath::RandRange(0, Ids.Num() - 1)].ToString();
				}
				if (!Data->FindEquipment(FName(*DefId)))
				{
					OutError = FString::Printf(TEXT("掉落失败：装备定义不存在（%s）"), *DefId);
					return false;
				}
				const int32 GloryBonus = (FMath::RandRange(0, 1) == 0) ? 2 : 4;
				const int32 AffixLv = FMath::RandRange(1, 3);
				Entry.ItemId = DefId;
				Entry.Count = 1;
				Entry.GloryLevel = SafeGlory + GloryBonus;
				Entry.AffixLevel = AffixLv;
				Entry.AffixValue = TrainGrowth::ComputeAffixValue(Data, DefId, AffixLv);
			}
			else if (Row->ItemType.Equals(TEXT("Gem"), ESearchCase::IgnoreCase))
			{
				FString DefId = Row->ItemId;
				if (DefId.Equals(TEXT("SetGem"), ESearchCase::IgnoreCase))
				{
					const TArray<FName> Ids = Data->GetGemIds();
					if (Ids.Num() == 0)
					{
						continue;
					}
					DefId = Ids[FMath::RandRange(0, Ids.Num() - 1)].ToString();
				}
				if (!Data->FindGem(FName(*DefId)))
				{
					OutError = FString::Printf(TEXT("掉落失败：宝石定义不存在（%s）"), *DefId);
					return false;
				}
				Entry.ItemId = DefId;
				Entry.Count = RolledCount;
			}
			else // Rune
			{
				if (!Data->FindRune(FName(*Row->ItemId)))
				{
					OutError = FString::Printf(TEXT("掉落失败：铭文定义不存在（%s）"), *Row->ItemId);
					return false;
				}
				Entry.ItemId = Row->ItemId;
				Entry.Count = RolledCount;
			}
			OutReward.Entries.Add(Entry);
		}

		if (!bMatchedAny)
		{
			OutError = FString::Printf(TEXT("掉落失败：未配置该敌人的掉落（%s）"), *EnemyId);
			return false;
		}
		return true;
	}

	bool ApplyWorldKillRewardToLocalProfile(UWorld* World, const FTrainWorldKillReward& Reward, FString& OutMessage)
	{
		OutMessage.Reset();
		UTrainProfileSubsystem* Profile = GetLocalProfile(World);
		UTrainGameData* Data = UTrainGameData::Get(World);
		if (Data)
		{
			Data->EnsureLoaded();
		}
		if (!Profile || !Profile->HasProfile())
		{
			OutMessage = TEXT("存档失败：没有可用的本地档案");
			UE_LOG(LogTemp, Warning, TEXT("[TrainDrop] 掉落失败：Enemy=%s 事件=%s 原因=%s"), *Reward.EnemyId, *Reward.EventId, *OutMessage);
			return false;
		}
		if (!Data)
		{
			OutMessage = TEXT("存档失败：数据表未加载");
			UE_LOG(LogTemp, Warning, TEXT("[TrainDrop] 掉落失败：Profile=%s Enemy=%s 事件=%s 原因=%s"), *Profile->GetProfileId(), *Reward.EnemyId, *Reward.EventId, *OutMessage);
			return false;
		}
		if (!Data->IsDataValid())
		{
			OutMessage = TEXT("存档失败：数据表校验失败");
			UE_LOG(LogTemp, Warning, TEXT("[TrainDrop] 掉落失败：Profile=%s Enemy=%s 事件=%s 原因=%s"), *Profile->GetProfileId(), *Reward.EnemyId, *Reward.EventId, *OutMessage);
			return false;
		}
		if (Reward.EventId.IsEmpty())
		{
			OutMessage = TEXT("掉落失败：事件 ID 为空");
			UE_LOG(LogTemp, Warning, TEXT("[TrainDrop] 掉落失败：Profile=%s Enemy=%s 事件=空 原因=%s"), *Profile->GetProfileId(), *Reward.EnemyId, *OutMessage);
			return false;
		}
		if (!Reward.ProfileId.IsEmpty() && !Profile->GetProfileId().Equals(Reward.ProfileId, ESearchCase::IgnoreCase))
		{
			OutMessage = TEXT("掉落失败：奖励归属与本地档案不一致");
			UE_LOG(LogTemp, Warning, TEXT("[TrainDrop] 掉落失败：Profile=%s Enemy=%s 事件=%s 原因=%s（奖励归属=%s）"),
				*Profile->GetProfileId(), *Reward.EnemyId, *Reward.EventId, *OutMessage, *Reward.ProfileId);
			return false;
		}

		FTrainProfileData& D = Profile->GetMutableData();
		const FString EventKey = MakeProcessedKey(D.ProfileId, Reward.EventId);
		if (GProcessedWorldKillEvents.Contains(EventKey) || D.ProcessedRewardIds.Contains(Reward.EventId))
		{
			UE_LOG(LogTemp, Display, TEXT("[TrainDrop] 客户端应用：Profile=%s Enemy=%s 事件=%s 重复事件已忽略"), *D.ProfileId, *Reward.EnemyId, *Reward.EventId);
			return true;
		}

		const FTrainProfileData Backup = D;
		const int32 Capacity = TrainGrowth::GetMailboxCapacity(Data);
		auto Fail = [&D, &Backup, &OutMessage, &Reward](const FString& Reason)
		{
			D = Backup;
			OutMessage = Reason;
			UE_LOG(LogTemp, Warning, TEXT("[TrainDrop] 掉落失败：Profile=%s Enemy=%s 事件=%s 原因=%s"), *D.ProfileId, *Reward.EnemyId, *Reward.EventId, *OutMessage);
			return false;
		};

		TArray<FTrainProfileItem> Overflow;
		TArray<FString> Lines;
		TArray<FString> ItemLogParts;
		int32 GoldGain = 0;
		int32 EssenceGain = 0;
		int32 TrainingShardGain = 0;
		int32 EssenceShardGain = 0;

		for (const FTrainDropEntry& Entry : Reward.Entries)
		{
			const int32 Count = Entry.Count;
			if (Count <= 0)
			{
				return Fail(FString::Printf(TEXT("掉落失败：掉落数量无效（%s）"), *Entry.ItemId));
			}
			if (Entry.ItemType.Equals(TEXT("Currency"), ESearchCase::IgnoreCase))
			{
				if (Entry.ItemId.Equals(TEXT("Gold"), ESearchCase::IgnoreCase))
				{
					D.Currencies.Gold += Count;
					GoldGain += Count;
					Lines.Add(FString::Printf(TEXT("获得 金币 ×%d"), Count));
				}
				else if (Entry.ItemId.Equals(TEXT("Essence"), ESearchCase::IgnoreCase))
				{
					D.Currencies.Essence += Count;
					EssenceGain += Count;
					Lines.Add(FString::Printf(TEXT("获得 精华 ×%d"), Count));
				}
				else
				{
					return Fail(FString::Printf(TEXT("掉落失败：未知货币类型（%s）"), *Entry.ItemId));
				}
			}
			else if (Entry.ItemType.Equals(TEXT("Material"), ESearchCase::IgnoreCase))
			{
				D.Materials.FindOrAdd(Entry.ItemId) += Count;
				if (Entry.ItemId == TEXT("TrainingShard"))
				{
					TrainingShardGain += Count;
				}
				if (Entry.ItemId == TEXT("EssenceShard"))
				{
					EssenceShardGain += Count;
				}
				const FString MatName = TrainGrowth::GetMaterialDisplayName(Entry.ItemId);
				Lines.Add(FString::Printf(TEXT("获得 %s ×%d"), *MatName, Count));
				ItemLogParts.Add(FString::Printf(TEXT("%s×%d"), *MatName, Count));
			}
			else if (Entry.ItemType.Equals(TEXT("Equipment"), ESearchCase::IgnoreCase))
			{
				if (!Data->FindEquipment(FName(*Entry.ItemId)))
				{
					return Fail(FString::Printf(TEXT("掉落失败：装备定义不存在（%s）"), *Entry.ItemId));
				}
				FTrainProfileItem Item;
				Item.Kind = TEXT("Equipment");
				Item.DefinitionId = Entry.ItemId;
				Item.InstanceId = UTrainProfileSubsystem::MakeInstanceId(D, TEXT("Equipment"));
				Item.GloryLevel = FMath::Max(1, Entry.GloryLevel);
				Item.AffixLevel = FMath::Clamp(Entry.AffixLevel, 1, 3);
				Item.AffixValue = (Entry.AffixValue > 0.f)
					? Entry.AffixValue
					: TrainGrowth::ComputeAffixValue(Data, Entry.ItemId, Item.AffixLevel);
				Item.Gem.Reset();
				if (D.Bag.Num() < UTrainProfileSubsystem::MaxBagEntries)
				{
					D.Bag.Add(Item);
				}
				else
				{
					Overflow.Add(Item);
				}
				const FString ItemName = TrainGrowth::GetItemDisplayName(Data, Item);
				Lines.Add(FString::Printf(TEXT("获得 %s"), *ItemName));
				ItemLogParts.Add(FString::Printf(TEXT("%s×1"), *ItemName));
			}
			else if (Entry.ItemType.Equals(TEXT("Gem"), ESearchCase::IgnoreCase))
			{
				if (!Data->FindGem(FName(*Entry.ItemId)))
				{
					return Fail(FString::Printf(TEXT("掉落失败：宝石定义不存在（%s）"), *Entry.ItemId));
				}
				for (int32 i = 0; i < Count; ++i)
				{
					FTrainProfileItem Item;
					Item.Kind = TEXT("Gem");
					Item.DefinitionId = Entry.ItemId;
					Item.InstanceId = UTrainProfileSubsystem::MakeInstanceId(D, TEXT("Gem"));
					if (Overflow.Num() == 0 && D.Bag.Num() < UTrainProfileSubsystem::MaxBagEntries)
					{
						D.Bag.Add(Item);
					}
					else
					{
						Overflow.Add(Item);
					}
				}
				const FString GemName = TrainGrowth::GetGemDisplayName(Data, Entry.ItemId);
				Lines.Add(FString::Printf(TEXT("获得 %s ×%d"), *GemName, Count));
				ItemLogParts.Add(FString::Printf(TEXT("%s×%d"), *GemName, Count));
			}
			else if (Entry.ItemType.Equals(TEXT("Rune"), ESearchCase::IgnoreCase))
			{
				if (!Data->FindRune(FName(*Entry.ItemId)))
				{
					return Fail(FString::Printf(TEXT("掉落失败：铭文定义不存在（%s）"), *Entry.ItemId));
				}
				for (int32 i = 0; i < Count; ++i)
				{
					FTrainProfileItem Item;
					Item.Kind = TEXT("Rune");
					Item.DefinitionId = Entry.ItemId;
					Item.InstanceId = UTrainProfileSubsystem::MakeInstanceId(D, TEXT("Rune"));
					if (Overflow.Num() == 0 && D.Bag.Num() < UTrainProfileSubsystem::MaxBagEntries)
					{
						D.Bag.Add(Item);
					}
					else
					{
						Overflow.Add(Item);
					}
				}
				const FString RuneName = TrainGrowth::GetRuneDisplayName(Data, Entry.ItemId);
				Lines.Add(FString::Printf(TEXT("获得 %s ×%d"), *RuneName, Count));
				ItemLogParts.Add(FString::Printf(TEXT("%s×%d"), *RuneName, Count));
			}
			else
			{
				return Fail(FString::Printf(TEXT("掉落失败：未知物品类型（%s）"), *Entry.ItemType));
			}
		}

		if (Overflow.Num() > 0)
		{
			if (D.Mailbox.Num() >= Capacity)
			{
				return Fail(TEXT("背包与邮件均已满，无法拾取掉落"));
			}
			int32 ExpireDays = 0;
			if (const FTrainGameRuleRow* Rule = Data->FindGameRule(FName(TEXT("MailExpireDays"))))
			{
				ExpireDays = FMath::Max(0, FMath::RoundToInt(Rule->Value));
			}
			const int64 Now = TrainGrowth::NowUtcSeconds();
			FTrainProfileMail Mail;
			Mail.MailId = UTrainProfileSubsystem::MakeMailId(D);
			Mail.Subject = TEXT("掉落奖励（背包已满）");
			Mail.Body = TEXT("背包已满，以下物品由系统邮件补发。");
			Mail.Attachments = Overflow;
			Mail.CreatedAt = Now;
			Mail.ExpiresAt = ExpireDays > 0 ? Now + static_cast<int64>(ExpireDays) * 86400 : 0;
			D.Mailbox.Add(Mail);
			UE_LOG(LogTemp, Display, TEXT("[TrainDrop] 溢出邮件：Profile=%s %s 附件=%d 邮件=%d/%d"),
				*D.ProfileId, *Mail.MailId, Overflow.Num(), D.Mailbox.Num(), Capacity);
			Lines.Add(FString::Printf(TEXT("背包已满，%d 件物品已发送到邮件"), Overflow.Num()));
		}

		D.ProcessedRewardIds.Add(Reward.EventId);
		FString SaveErr;
		if (!Profile->Save(SaveErr))
		{
			D = Backup;
			OutMessage = FString::Printf(TEXT("存档失败：%s"), SaveErr.IsEmpty() ? TEXT("无法写入档案") : *SaveErr);
			UE_LOG(LogTemp, Warning, TEXT("[TrainDrop] 掉落失败：Profile=%s Enemy=%s 事件=%s 原因=%s"), *D.ProfileId, *Reward.EnemyId, *Reward.EventId, *OutMessage);
			return false;
		}
		GProcessedWorldKillEvents.Add(EventKey);

		const FString ItemList = ItemLogParts.Num() > 0 ? FString::Join(ItemLogParts, TEXT(",")) : FString(TEXT("无"));
		UE_LOG(LogTemp, Display, TEXT("[TrainDrop] 击杀掉落：Profile=%s Enemy=%s 事件=%s 金币=+%d 精华=+%d 训练碎片=+%d 精华碎片=+%d 物品=%s 邮件=%d"),
			*D.ProfileId, *Reward.EnemyId, *Reward.EventId, GoldGain, EssenceGain, TrainingShardGain, EssenceShardGain, *ItemList, Overflow.Num() > 0 ? 1 : 0);
		OutMessage = FString::Join(Lines, TEXT("\n"));
		return true;
	}
}
