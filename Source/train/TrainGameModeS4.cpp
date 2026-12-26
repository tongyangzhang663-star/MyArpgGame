// S4：副本与 Boss 验证切片 —— GameMode 运行时实现
// 包含：副本开始/进入/三波流程/检查点/团灭/超时/中途放弃/宝箱/出口/跨图队伍恢复/世界小怪与障碍/定位校验。
// 说明：本文件是 ATrainGameMode 的成员实现拆分文件；声明见 TrainGameMode.h。

#include "TrainGameMode.h"
#include "TrainGameState.h"
#include "TrainPlayerState.h"
#include "TrainPlayerController.h"
#include "TrainBaseHero.h"
#include "TrainHeroes.h"
#include "TrainBaseEnemy.h"
#include "TrainEnemies.h"
#include "TrainDungeonActors.h"
#include "TrainDungeonEntrance.h"
#include "TrainAICompanion.h"
#include "TrainShadowProxy.h"
#include "TrainGameData.h"
#include "TrainDataAssets.h"
#include "TrainProfile.h"
#include "TrainGrowth.h"
#include "TrainDrop.h"
#include "TrainGameInstance.h"
#include "TrainSession.h"
#include "TrainAttributeSet.h"

#include "Engine/World.h"
#include "Engine/Engine.h"
#include "Engine/NetDriver.h"
#include "Engine/NetConnection.h"
#include "Sockets.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/App.h"

// =====================================================================
// 本地档案：荣耀装等快照 / 开箱奖励（房主、单人与客户端通用）
// =====================================================================

namespace
{
	UTrainProfileSubsystem* GetLocalProfile(const UObject* Context)
	{
		if (const UWorld* World = Context ? Context->GetWorld() : nullptr)
		{
			if (UGameInstance* GI = World->GetGameInstance())
			{
				return GI->GetSubsystem<UTrainProfileSubsystem>();
			}
		}
		return nullptr;
	}

	FLinearColor DungeonLogColor()
	{
		return FLinearColor(1.f, 0.85f, 0.35f);
	}

	FLinearColor DungeonWarnColor()
	{
		return FLinearColor(1.f, 0.45f, 0.3f);
	}

	FLinearColor DungeonGoodColor()
	{
		return FLinearColor(0.4f, 0.9f, 0.5f);
	}
}

/** S5：开箱奖励（在本地档案上执行）：消耗 1 把钥匙、按 Drops 7 行生成真实物品（装备/宝石/货币/材料），溢出走系统邮件，全满回滚。 */
TRAIN_API bool TrainApplyChestRewardToLocalProfile(UWorld* World, const FString& DungeonId, FString& OutMessage)
{
	OutMessage.Reset();
	UTrainProfileSubsystem* Profile = GetLocalProfile(World);
	if (!Profile || !Profile->HasProfile())
	{
		OutMessage = TEXT("存档失败：没有可用的本地档案");
		return false;
	}
	UTrainGameData* Data = UTrainGameData::Get(World);
	if (!Data)
	{
		OutMessage = TEXT("存档失败：数据表未加载");
		return false;
	}
	Data->EnsureLoaded();
	if (!Data->IsDataValid())
	{
		OutMessage = TEXT("存档失败：数据表校验失败");
		return false;
	}

	FTrainProfileData& D = Profile->GetMutableData();
	const FString ProfileId = D.ProfileId;
	const FString RewardId = FString::Printf(TEXT("%s:Chest:%s:Chest1"), *DungeonId, *ProfileId);
	if (D.ProcessedRewardIds.Contains(RewardId))
	{
		OutMessage = TEXT("本次宝箱已开启");
		return false;
	}
	if (D.DungeonKeys <= 0)
	{
		OutMessage = TEXT("没有副本钥匙，无法开启宝箱");
		return false;
	}

	const UDataTable* DropsTable = Data->FindTable(TEXT("Drops"));
	const TArray<FName> EquipmentIds = Data->GetEquipmentIds();
	const TArray<FName> GemIds = Data->GetGemIds();
	if (!DropsTable || EquipmentIds.Num() == 0 || GemIds.Num() == 0)
	{
		OutMessage = TEXT("存档失败：宝箱数据表缺失");
		return false;
	}

	// 备份：保存失败/邮箱满时整体回滚（不扣钥匙、不写已开启、不发任何奖励）。
	const FTrainProfileData Backup = D;
	const int32 BaseGlory = D.Glory.Highest;

	TArray<FString> UsedIds;
	for (const FTrainProfileItem& Eq : D.Equipment) { if (!Eq.InstanceId.IsEmpty()) UsedIds.Add(Eq.InstanceId); }
	for (const FTrainProfileItem& B : D.Bag) { if (!B.InstanceId.IsEmpty()) UsedIds.Add(B.InstanceId); }
	for (const FTrainProfileMail& M : D.Mailbox) { for (const FTrainProfileItem& A : M.Attachments) { if (!A.InstanceId.IsEmpty()) UsedIds.Add(A.InstanceId); } }

	TArray<FString> ItemLines;
	TArray<FString> CurrencyLines;
	TArray<TPair<FString, int32>> MaterialOrder;
	TArray<FTrainProfileItem> Overflow;
	const int32 Capacity = TrainGrowth::GetMailboxCapacity(Data);

	const TArray<FName> RowNames = DropsTable->GetRowNames();
	for (const FName& RowName : RowNames)
	{
		const FTrainDropRow* Row = Data->FindDrop(RowName);
		if (!Row || !Row->SourceType.Equals(TEXT("Chest"), ESearchCase::IgnoreCase) || !Row->SourceId.Equals(DungeonId, ESearchCase::IgnoreCase))
		{
			continue;
		}
		if (FMath::FRand() > Row->DropChance)
		{
			continue;
		}
		const int32 Count = FMath::RandRange(Row->MinCount, FMath::Max(Row->MinCount, Row->MaxCount));
		// 货币/材料是批量数值，一次发放 Count；装备/宝石/铭文逐件掷出 Count 件。
		const bool bStackable = Row->ItemType.Equals(TEXT("Currency"), ESearchCase::IgnoreCase)
			|| Row->ItemType.Equals(TEXT("Material"), ESearchCase::IgnoreCase);
		const int32 Iterations = bStackable ? 1 : Count;
		for (int32 i = 0; i < Iterations; ++i)
		{
			if (Row->ItemType.Equals(TEXT("Equipment"), ESearchCase::IgnoreCase))
			{
				FString DefId = Row->ItemId;
				if (DefId.Equals(TEXT("SetEquip"), ESearchCase::IgnoreCase))
				{
					DefId = EquipmentIds[FMath::RandRange(0, EquipmentIds.Num() - 1)].ToString();
				}
				const int32 GloryVal = BaseGlory + ((FMath::RandRange(0, 1) == 0) ? 2 : 4);
				FTrainProfileItem Item = TrainGrowth::MakeEquipmentInstance(Data, DefId, GloryVal, UsedIds);
				if (D.Bag.Num() < UTrainProfileSubsystem::MaxBagEntries)
				{
					D.Bag.Add(Item);
				}
				else
				{
					Overflow.Add(Item);
				}
				ItemLines.Add(FString::Printf(TEXT("获得 %s"), *TrainGrowth::GetItemDisplayName(Data, Item)));
				UE_LOG(LogTemp, Display, TEXT("[TrainLoot] 开箱装备：Profile=%s %s → %s 荣耀装等=%d 词条等级=%d 词条值=%.4f"),
					*ProfileId, *DefId, *Item.InstanceId, Item.GloryLevel, Item.AffixLevel, Item.AffixValue);
			}
			else if (Row->ItemType.Equals(TEXT("Gem"), ESearchCase::IgnoreCase))
			{
				FString GemId = Row->ItemId;
				if (GemId.Equals(TEXT("SetGem"), ESearchCase::IgnoreCase))
				{
					GemId = GemIds[FMath::RandRange(0, GemIds.Num() - 1)].ToString();
				}
				FTrainProfileItem Item = TrainGrowth::MakeGemInstance(Data, GemId, UsedIds);
				if (D.Bag.Num() < UTrainProfileSubsystem::MaxBagEntries)
				{
					D.Bag.Add(Item);
				}
				else
				{
					Overflow.Add(Item);
				}
				ItemLines.Add(FString::Printf(TEXT("获得 %s ×1"), *TrainGrowth::GetGemDisplayName(Data, GemId)));
				UE_LOG(LogTemp, Display, TEXT("[TrainLoot] 开箱宝石：Profile=%s %s → %s"), *ProfileId, *GemId, *Item.InstanceId);
			}
			else if (Row->ItemType.Equals(TEXT("Rune"), ESearchCase::IgnoreCase))
			{
				FTrainProfileItem Item = TrainGrowth::MakeRuneInstance(Data, Row->ItemId, UsedIds);
				if (D.Bag.Num() < UTrainProfileSubsystem::MaxBagEntries)
				{
					D.Bag.Add(Item);
				}
				else
				{
					Overflow.Add(Item);
				}
				ItemLines.Add(FString::Printf(TEXT("获得 %s ×1"), *TrainGrowth::GetRuneDisplayName(Data, Row->ItemId)));
				UE_LOG(LogTemp, Display, TEXT("[TrainLoot] 开箱铭文：Profile=%s %s → %s"), *ProfileId, *Row->ItemId, *Item.InstanceId);
			}
			else if (Row->ItemType.Equals(TEXT("Currency"), ESearchCase::IgnoreCase))
			{
				if (Row->ItemId.Equals(TEXT("Gold"), ESearchCase::IgnoreCase))
				{
					D.Currencies.Gold += Count;
					CurrencyLines.Add(FString::Printf(TEXT("获得 金币 ×%d"), Count));
				}
				else
				{
					D.Currencies.Essence += Count;
					CurrencyLines.Add(FString::Printf(TEXT("获得 精华 ×%d"), Count));
				}
			}
			else if (Row->ItemType.Equals(TEXT("Material"), ESearchCase::IgnoreCase))
			{
				D.Materials.FindOrAdd(Row->ItemId) += Count;
				bool bFound = false;
				for (TPair<FString, int32>& Pair : MaterialOrder)
				{
					if (Pair.Key == Row->ItemId)
					{
						Pair.Value += Count;
						bFound = true;
						break;
					}
				}
				if (!bFound)
				{
					MaterialOrder.Add(TPair<FString, int32>(Row->ItemId, Count));
				}
			}
		}
	}

	if (Overflow.Num() > 0)
	{
		if (D.Mailbox.Num() >= Capacity)
		{
			D = Backup;
			OutMessage = TEXT("背包与邮件均已满，无法领取宝箱奖励");
			UE_LOG(LogTemp, Warning, TEXT("[TrainLoot] 开箱失败：Profile=%s 背包与邮件均已满（容量 %d）"), *ProfileId, Capacity);
			return false;
		}
		int32 ExpireDays = 0;
		if (const FTrainGameRuleRow* Rule = Data->FindGameRule(FName(TEXT("MailExpireDays"))))
		{
			ExpireDays = FMath::Max(0, FMath::RoundToInt(Rule->Value));
		}
		const int64 Now = FDateTime::UtcNow().ToUnixTimestamp();
		FTrainProfileMail Mail;
		Mail.MailId = UTrainProfileSubsystem::MakeMailId(D);
		Mail.Subject = TEXT("宝箱奖励（背包已满）");
		Mail.Body = TEXT("背包已满，以下物品由系统邮件补发。");
		Mail.Attachments = Overflow;
		Mail.CreatedAt = Now;
		Mail.ExpiresAt = ExpireDays > 0 ? Now + static_cast<int64>(ExpireDays) * 86400 : 0;
		D.Mailbox.Add(Mail);
		UE_LOG(LogTemp, Display, TEXT("[TrainLoot] 溢出邮件：Profile=%s %s 附件=%d 邮件=%d/%d"), *ProfileId, *Mail.MailId, Overflow.Num(), D.Mailbox.Num(), Capacity);
	}

	TArray<FString> Lines = ItemLines;
	for (const TPair<FString, int32>& Pair : MaterialOrder)
	{
		CurrencyLines.Add(FString::Printf(TEXT("获得 %s ×%d"), *TrainGrowth::GetMaterialDisplayName(Pair.Key), Pair.Value));
	}
	Lines.Append(CurrencyLines);
	if (Overflow.Num() > 0)
	{
		Lines.Add(FString::Printf(TEXT("背包已满，%d 件物品已发送到邮件"), Overflow.Num()));
	}

	D.DungeonKeys = FMath::Max(0, D.DungeonKeys - 1);
	D.ProcessedRewardIds.Add(RewardId);

	FString SaveErr;
	if (!Profile->Save(SaveErr))
	{
		D = Backup;
		OutMessage = FString::Printf(TEXT("存档失败：%s"), SaveErr.IsEmpty() ? TEXT("无法写入档案") : *SaveErr);
		UE_LOG(LogTemp, Warning, TEXT("[TrainLoot] 开箱保存失败，已回滚：%s %s"), *ProfileId, *OutMessage);
		return false;
	}
	OutMessage = FString::Join(Lines, TEXT("\n"));
	UE_LOG(LogTemp, Display, TEXT("[TrainLoot] 开箱：Profile=%s 金币=%d 精华=%d 训练碎片=%d 精华碎片=%d 背包=%d/%d 邮件=%d/%d 剩余钥匙=%d"),
		*ProfileId, D.Currencies.Gold, D.Currencies.Essence,
		D.Materials.FindRef(TEXT("TrainingShard")), D.Materials.FindRef(TEXT("EssenceShard")),
		D.Bag.Num(), UTrainProfileSubsystem::MaxBagEntries, D.Mailbox.Num(), Capacity, D.DungeonKeys);
	return true;
}

// =====================================================================
// ATrainGameMode：S4 副本编排
// =====================================================================

bool ATrainGameMode::IsHostOrSingle(const ATrainPlayerController* PC) const
{
	const UWorld* World = GetWorld();
	if (!World || !PC)
	{
		return false;
	}
	if (World->GetNetMode() != NM_ListenServer)
	{
		return PC->IsLocalController();
	}
	return PC->IsLocalController();
}

ATrainBaseHero* ATrainGameMode::GetHeroForPC(ATrainPlayerController* PC) const
{
	return PC ? Cast<ATrainBaseHero>(PC->GetPawn()) : nullptr;
}

ATrainPlayerController* ATrainGameMode::FindHostPC() const
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		ATrainPlayerController* PC = Cast<ATrainPlayerController>(It->Get());
		if (PC && PC->IsLocalController())
		{
			return PC;
		}
	}
	return nullptr;
}

ATrainPlayerController* ATrainGameMode::FindPCByProfile(const FString& ProfileId) const
{
	UWorld* World = GetWorld();
	if (!World || ProfileId.IsEmpty())
	{
		return nullptr;
	}
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		ATrainPlayerController* PC = Cast<ATrainPlayerController>(It->Get());
		if (!PC)
		{
			continue;
		}
		const ATrainPlayerState* PS = PC->GetPlayerState<ATrainPlayerState>();
		if (PS && PS->GetProfileId().Equals(ProfileId))
		{
			return PC;
		}
	}
	return nullptr;
}

void ATrainGameMode::BroadcastBanner(const FString& Message, float Seconds)
{
	if (Message.IsEmpty())
	{
		return;
	}
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	UTrainSessionSubsystem* Session = nullptr;
	if (UGameInstance* GI = GetGameInstance())
	{
		Session = GI->GetSubsystem<UTrainSessionSubsystem>();
	}
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		ATrainPlayerController* PC = Cast<ATrainPlayerController>(It->Get());
		if (!PC)
		{
			continue;
		}
		if (PC->IsLocalController())
		{
			if (Session)
			{
				Session->ShowBanner(Message, FMath::Max(1.5f, Seconds));
			}
		}
		else
		{
			PC->ClientShowBannerMessage(Message);
		}
	}
}

bool ATrainGameMode::SaveHostProfileSafe(const FString& Reason)
{
	UGameInstance* GI = GetGameInstance();
	if (!GI)
	{
		return true;
	}
	UTrainProfileSubsystem* Profile = GI->GetSubsystem<UTrainProfileSubsystem>();
	if (!Profile || !Profile->HasProfile())
	{
		UE_LOG(LogTemp, Warning, TEXT("[TrainDungeon] %s：没有可保存的房主档案"), *Reason);
		return false;
	}
	if (ATrainGameState* GS = GetWorld() ? GetWorld()->GetGameState<ATrainGameState>() : nullptr)
	{
		GS->SyncSharedWorldProgressToProfile();
	}
	FString Err;
	if (!Profile->Save(Err))
	{
		const FString Msg = FString::Printf(TEXT("存档失败：%s"), Err.IsEmpty() ? TEXT("无法写入房主档案") : *Err);
		BroadcastBanner(Msg);
		UE_LOG(LogTemp, Warning, TEXT("[TrainDungeon] %s 存档失败：%s"), *Reason, *Err);
		return false;
	}
	return true;
}

void ATrainGameMode::BuildRestoreRoster(TArray<FString>& OutSlots, FString& OutHostProfile) const
{
	OutSlots.Reset();
	OutHostProfile.Reset();
	const UWorld* World = GetWorld();
	const ATrainGameState* GS = (World && HasAuthority()) ? World->GetGameState<ATrainGameState>() : nullptr;
	if (!World || !GS)
	{
		return;
	}
	int32 MaxSlot = -1;
	for (APlayerState* PSBase : GS->PlayerArray)
	{
		const ATrainPlayerState* PS = Cast<ATrainPlayerState>(PSBase);
		if (!PS || PS->GetProfileId().IsEmpty())
		{
			continue;
		}
		if (GS->FindApplicantBySlot(PS->GetPlayerSlot()))
		{
			continue;
		}
		MaxSlot = FMath::Max(MaxSlot, PS->GetPlayerSlot());
	}
	OutSlots.Init(FString(), FMath::Max(1, MaxSlot + 1));
	for (APlayerState* PSBase : GS->PlayerArray)
	{
		const ATrainPlayerState* PS = Cast<ATrainPlayerState>(PSBase);
		if (!PS || PS->GetProfileId().IsEmpty())
		{
			continue;
		}
		if (GS->FindApplicantBySlot(PS->GetPlayerSlot()))
		{
			continue;
		}
		const int32 Slot = FMath::Clamp(PS->GetPlayerSlot(), 0, OutSlots.Num() - 1);
		OutSlots[Slot] = PS->GetProfileId();
		if (PS->IsHostPlayer())
		{
			OutHostProfile = PS->GetProfileId();
		}
	}
	if (OutHostProfile.IsEmpty())
	{
		// 兜底：单机/房主进程的本地档案。
		if (UGameInstance* GI = GetGameInstance())
		{
			if (const UTrainProfileSubsystem* Profile = GI->GetSubsystem<UTrainProfileSubsystem>())
			{
				if (Profile->HasProfile())
				{
					OutHostProfile = Profile->GetProfileId();
				}
			}
		}
	}
	if (OutHostProfile.IsEmpty() && OutSlots.Num() > 0)
	{
		for (const FString& SlotProfile : OutSlots)
		{
			if (!SlotProfile.IsEmpty())
			{
				OutHostProfile = SlotProfile;
				break;
			}
		}
	}
}

int32 ATrainGameMode::GetRestoreExpectedPlayerCount() const
{
	int32 Count = 0;
	for (const FString& SlotProfile : RestoreSlots)
	{
		if (!SlotProfile.IsEmpty())
		{
			++Count;
		}
	}
	return Count;
}

void ATrainGameMode::CollectHostCompanionIds(TArray<FString>& OutIds) const
{
	OutIds.Reset();
	const UWorld* World = GetWorld();
	const ATrainGameState* GS = (World && HasAuthority()) ? World->GetGameState<ATrainGameState>() : nullptr;
	if (!GS)
	{
		return;
	}
	for (const ATrainAICompanion* C : GS->GetAICompanions())
	{
		if (IsValid(C))
		{
			OutIds.Add(C->GetCompanionKey());
		}
	}
}

void ATrainGameMode::RefreshRoleBonuses(const FString& ChangedProfileId)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		ATrainPlayerController* PC = Cast<ATrainPlayerController>(It->Get());
		ATrainBaseHero* Hero = GetHeroForPC(PC);
		if (!Hero)
		{
			continue;
		}
		const ATrainPlayerState* PS = PC->GetPlayerState<ATrainPlayerState>();
		if (!ChangedProfileId.IsEmpty() && PS && !PS->GetProfileId().Equals(ChangedProfileId))
		{
			continue;
		}
		Hero->RefreshRoleBonusServer();
	}
}

bool ATrainGameMode::IsRoleAllowedForDungeon(const UWorld* World, const FString& RoleId, const FString& IgnoreProfileId, FString* OutReason) const
{
	const ATrainGameState* GS = World ? World->GetGameState<ATrainGameState>() : nullptr;
	if (!GS)
	{
		return true;
	}
	const bool bConfront = RoleId.Equals(TEXT("Confront"));
	const bool bSupport = RoleId.Equals(TEXT("Support"));
	if (!bConfront && !bSupport)
	{
		return true;
	}
	int32 ConfrontCount = 0;
	int32 SupportCount = 0;
	for (APlayerState* PSBase : GS->PlayerArray)
	{
		const ATrainPlayerState* PS = Cast<ATrainPlayerState>(PSBase);
		if (!PS || PS->GetProfileId().IsEmpty() || PS->GetProfileId().Equals(IgnoreProfileId))
		{
			continue;
		}
		if (GS->FindApplicantBySlot(PS->GetPlayerSlot()))
		{
			continue;
		}
		if (PS->GetRoleId().Equals(TEXT("Confront")))
		{
			++ConfrontCount;
		}
		else if (PS->GetRoleId().Equals(TEXT("Support")))
		{
			++SupportCount;
		}
	}
	if (bConfront && ConfrontCount >= 1)
	{
		if (OutReason)
		{
			*OutReason = FString::Printf(TEXT("无法切换定位：对抗已满（%d/1）"), ConfrontCount);
		}
		return false;
	}
	if (bSupport && SupportCount >= 1)
	{
		if (OutReason)
		{
			*OutReason = FString::Printf(TEXT("无法切换定位：辅助已满（%d/1）"), SupportCount);
		}
		return false;
	}
	return true;
}

bool ATrainGameMode::IsPartyPreparedForDungeon(ATrainPlayerController* HostPC, bool bSingle, FString* OutReason) const
{
	const UWorld* World = GetWorld();
	const ATrainGameState* GS = World ? World->GetGameState<ATrainGameState>() : nullptr;
	if (!World || !GS)
	{
		return false;
	}
	if (bSingle)
	{
		return true;
	}
	const int32 Humans = GetAcceptedHumanCount();
	if (Humans < 1)
	{
		if (OutReason)
		{
			*OutReason = TEXT("无法开始副本：队伍中没有可出战的真人玩家");
		}
		return false;
	}
	for (const APlayerState* PSBase : GS->PlayerArray)
	{
		const ATrainPlayerState* PS = Cast<ATrainPlayerState>(PSBase);
		if (!PS || GS->FindApplicantBySlot(PS->GetPlayerSlot()))
		{
			continue;
		}
		if (!PS->IsReady())
		{
			if (OutReason)
			{
				*OutReason = FString::Printf(TEXT("无法开始副本：%s 尚未准备"), *PS->GetProfileId());
			}
			return false;
		}
	}
	return true;
}

bool ATrainGameMode::CanStartDungeon(ATrainPlayerController* HostPC, bool bSingle, FString* OutReason) const
{
	UWorld* World = GetWorld();
	const ATrainGameState* GS = World ? World->GetGameState<ATrainGameState>() : nullptr;
	if (!World || !HasAuthority() || !GS || !HostPC)
	{
		return false;
	}
	if (bDungeonWorld)
	{
		if (OutReason)
		{
			*OutReason = TEXT("无法开始副本：已经在副本中");
		}
		return false;
	}
	if (bDungeonStarted)
	{
		if (OutReason)
		{
			*OutReason = TEXT("无法开始副本：正在进入副本");
		}
		return false;
	}
	if (bRestoringParty)
	{
		if (OutReason)
		{
			*OutReason = TEXT("无法开始副本：队伍正在恢复");
		}
		return false;
	}
	if (HostPC->GetWorld() != World || !World->GetPlayerControllerIterator())
	{
		return false;
	}
	const ENetMode NetMode = World->GetNetMode();
	if (bSingle)
	{
		if (NetMode == NM_ListenServer)
		{
			if (OutReason)
			{
				*OutReason = TEXT("房主 Listen Server 中请使用队伍面板开始副本；单人副本请在个人世界使用");
			}
			return false;
		}
	}
	else
	{
		if (NetMode != NM_ListenServer)
		{
			if (OutReason)
			{
				*OutReason = TEXT("当前不是 Listen Server 房主世界，无法开始组队副本");
			}
			return false;
		}
		if (FindHostPC() != HostPC)
		{
			if (OutReason)
			{
				*OutReason = TEXT("只有房主可以开始副本");
			}
			return false;
		}
	}
	const int32 TotalMembers = GetAcceptedHumanCount() + GetAICount();
	if (TotalMembers < 1 || TotalMembers > UTrainSessionSubsystem::MaxPlayers)
	{
		if (OutReason)
		{
			*OutReason = TEXT("无法开始副本：队伍人数超出上限");
		}
		return false;
	}
	ATrainBaseHero* Hero = GetHeroForPC(HostPC);
	if (!Hero || Hero->IsDead())
	{
		if (OutReason)
		{
			*OutReason = TEXT("无法开始副本：房主英雄已阵亡");
		}
		return false;
	}
	const FVector EntranceLocation(-350.f, 500.f, 0.f);
	if (FVector::Dist2D(Hero->GetActorLocation(), EntranceLocation) > UTrainSessionSubsystem::EntranceInteractRadius)
	{
		if (OutReason)
		{
			*OutReason = TEXT("无法开始副本：请靠近副本入口");
		}
		return false;
	}
	{
		UTrainGameData* Data = UTrainGameData::Get(this);
		if (!Data)
		{
			if (OutReason)
			{
				*OutReason = TEXT("无法开始副本：数据表尚未加载");
			}
			return false;
		}
		Data->EnsureLoaded();
		if (!Data->IsValidLowLevel())
		{
			return false;
		}
	}
	if (!IsPartyPreparedForDungeon(HostPC, bSingle, OutReason))
	{
		return false;
	}
	if (!bSingle)
	{
		int32 ConfrontCount = 0;
		int32 SupportCount = 0;
		for (const APlayerState* PSBase : GS->PlayerArray)
		{
			const ATrainPlayerState* PS = Cast<ATrainPlayerState>(PSBase);
			if (!PS || GS->FindApplicantBySlot(PS->GetPlayerSlot()))
			{
				continue;
			}
			if (PS->GetRoleId().Equals(TEXT("Confront")))
			{
				++ConfrontCount;
			}
			else if (PS->GetRoleId().Equals(TEXT("Support")))
			{
				++SupportCount;
			}
		}
		if (ConfrontCount > 1 || SupportCount > 1)
		{
			if (OutReason)
			{
				*OutReason = FString::Printf(TEXT("无法开始副本：副本最多 1 个对抗、1 个辅助（对抗 %d/1，辅助 %d/1）"), ConfrontCount, SupportCount);
			}
			return false;
		}
	}
	return true;
}

FString ATrainGameMode::GetDungeonHostStartHint(ATrainPlayerController* HostPC) const
{
	FString Reason;
	if (CanStartDungeon(HostPC, false, &Reason))
	{
		return TEXT("已全员准备且房主在入口，可以开始副本");
	}
	return Reason;
}

void ATrainGameMode::RequestSetRole(ATrainPlayerController* PC, FName RoleId)
{
	if (!HasAuthority() || !PC)
	{
		return;
	}
	UWorld* World = GetWorld();
	ATrainGameState* GS = World ? World->GetGameState<ATrainGameState>() : nullptr;
	ATrainPlayerState* PS = PC->GetPlayerState<ATrainPlayerState>();
	if (!World || !GS || !PS)
	{
		return;
	}
	const FString RoleStr = RoleId.ToString();
	if (UTrainGameData* Data = UTrainGameData::Get(this))
	{
		Data->EnsureLoaded();
		if (Data->IsDataValid() && !Data->FindRole(RoleId))
		{
			BroadcastBanner(TEXT("无法切换定位：未知定位"));
			return;
		}
	}
	ATrainBaseHero* Hero = GetHeroForPC(PC);
	if (bDungeonWorld)
	{
		if (Hero && (Hero->IsDead() || Hero->IsDowned()))
		{
			const FString Reason = TEXT("倒地状态无法切换定位");
			BroadcastBanner(Reason);
			GS->AddLog(Reason, DungeonWarnColor());
			return;
		}
		FString Reason;
		if (!IsRoleAllowedForDungeon(World, RoleStr, PS->GetProfileId(), &Reason))
		{
			BroadcastBanner(Reason);
			GS->AddLog(Reason, DungeonWarnColor());
			UE_LOG(LogTemp, Display, TEXT("[TrainDungeon] 切换定位被拒绝：%s -> %s（%s）"), *PS->GetProfileId(), *RoleStr, *Reason);
			return;
		}
	}
	PS->SetRoleId(RoleStr);
	if (Hero)
	{
		Hero->RefreshRoleBonusServer();
	}
	// 副本内切换定位不改变已准备状态；大世界保持原准备状态。
	GS->AddLog(FString::Printf(TEXT("%s 切换定位：%s"), *PS->GetProfileId(), *RoleStr), FLinearColor(0.55f, 0.75f, 1.f));
	UE_LOG(LogTemp, Display, TEXT("[TrainDungeon] 定位切换：%s -> %s（副本内=%d）"), *PS->GetProfileId(), *RoleStr, bDungeonWorld ? 1 : 0);
	RefreshRoleBonuses(FString());
}

void ATrainGameMode::RequestSetReady(ATrainPlayerController* PC, bool bReady)
{
	if (!HasAuthority() || !PC)
	{
		return;
	}
	UWorld* World = GetWorld();
	ATrainGameState* GS = World ? World->GetGameState<ATrainGameState>() : nullptr;
	ATrainPlayerState* PS = PC->GetPlayerState<ATrainPlayerState>();
	if (!World || !GS || !PS)
	{
		return;
	}
	if (bDungeonWorld)
	{
		GS->AddLog(TEXT("副本内无需准备"), FLinearColor(0.7f, 0.7f, 0.7f));
		return;
	}
	PS->SetReady(bReady);
	GS->AddLog(FString::Printf(TEXT("%s %s"), *PS->GetProfileId(), bReady ? TEXT("已准备") : TEXT("取消准备")), FLinearColor(0.55f, 0.75f, 1.f));
	UE_LOG(LogTemp, Display, TEXT("[TrainDungeon] 准备状态：%s -> %d"), *PS->GetProfileId(), bReady ? 1 : 0);
}

bool ATrainGameMode::RequestStartDungeon(ATrainPlayerController* RequestingPC, bool bSingle)
{
	if (!HasAuthority() || !RequestingPC)
	{
		return false;
	}
	UWorld* World = GetWorld();
	ATrainGameState* GS = World ? World->GetGameState<ATrainGameState>() : nullptr;
	if (!World || !GS)
	{
		return false;
	}
	FString Reason;
	if (!CanStartDungeon(RequestingPC, bSingle, &Reason))
	{
		BroadcastBanner(Reason);
		GS->AddLog(Reason, DungeonWarnColor());
		UE_LOG(LogTemp, Display, TEXT("[TrainDungeon] 开始副本被拒绝：%s"), *Reason);
		return false;
	}

	UTrainGameData* Data = UTrainGameData::Get(this);
	Data->EnsureLoaded();
	const FTrainDungeonRow* Row = Data->FindDungeon(TEXT("Dungeon_S4"));
	const FString DungeonId = Row ? FString(TEXT("Dungeon_S4")) : FString(TEXT("Dungeon_S4"));

	// 荣耀装等快照：进入副本时记录每名真人的档案当前荣耀装等（副本内不可变）。
	UTrainGameInstance* TrainGI = Cast<UTrainGameInstance>(GetGameInstance());
	if (TrainGI)
	{
		TrainGI->PendingPartyGlory.Reset();
	}
	for (APlayerState* PSBase : GS->PlayerArray)
	{
		ATrainPlayerState* PS = Cast<ATrainPlayerState>(PSBase);
		if (!PS || PS->GetProfileId().IsEmpty() || GS->FindApplicantBySlot(PS->GetPlayerSlot()))
		{
			continue;
		}
		int32 Snapshot = PS->GetGlorySnapshot();
		if (UGameInstance* GI = GetGameInstance())
		{
			if (UTrainProfileSubsystem* LocalProfile = GI->GetSubsystem<UTrainProfileSubsystem>())
			{
				if (LocalProfile->HasProfile() && LocalProfile->GetProfileId().Equals(PS->GetProfileId()))
				{
					Snapshot = LocalProfile->GetData().Glory.Current;
					PS->SetGlorySnapshot(Snapshot);
				}
				else
				{
					FTrainProfileData Loaded;
					FString LoadErr;
					if (LocalProfile->LoadProfileById(PS->GetProfileId(), Loaded, LoadErr))
					{
						Snapshot = Loaded.Glory.Current;
						PS->SetGlorySnapshot(Snapshot);
					}
				}
			}
		}
		if (TrainGI)
		{
			TrainGI->PendingPartyGlory.Add(PS->GetProfileId(), Snapshot);
		}
		UE_LOG(LogTemp, Display, TEXT("[TrainDungeon] 荣耀快照：%s 当前=%d 最高=%d"), *PS->GetProfileId(), Snapshot, PS->GetGlorySnapshot());
	}

	// 开始前保存房主档案（失败则中止）。
	if (!SaveHostProfileSafe(TEXT("开始副本")))
	{
		return false;
	}

	// 记录跨图恢复信息（队伍顺序、房主档案、AI 队友）。
	TArray<FString> Slots;
	FString HostProfile;
	BuildRestoreRoster(Slots, HostProfile);
	TArray<FString> CompanionIds;
	CollectHostCompanionIds(CompanionIds);
	if (TrainGI)
	{
		TrainGI->PendingPartySlots = Slots;
		TrainGI->PendingHostProfileId = HostProfile;
		TrainGI->PendingCompanionIds = CompanionIds;
		TrainGI->bPendingPartyRestore = true;
		TrainGI->bPendingRestoreFromDungeon = false;
		TrainGI->bWorldIsDungeon = true;
		TrainGI->bDungeonSingle = bSingle;
	}
	bDungeonStarted = true;
	UE_LOG(LogTemp, Display, TEXT("[TrainDungeon] 开始副本：%s 单人=%d 队伍槽位=%d 房主=%s 荣耀要求=%.0f 时限=%.0fs"), *DungeonId, bSingle ? 1 : 0, Slots.Num(), *HostProfile, Row ? Row->RequiredGlory : 10.f, Row ? Row->TimeLimitSeconds : 900.f);
	GS->AddLog(TEXT("开始副本：L_CombatDungeon"), DungeonLogColor());
	BroadcastBanner(TEXT("开始副本：正在进入 L_CombatDungeon"));

	// S5：进入副本前请客机立即上报最新养成摘要（进副本后养成只读）。
	for (APlayerState* PSBase : GS->PlayerArray)
	{
		if (ATrainPlayerController* OwnerPC = Cast<ATrainPlayerController>(PSBase ? PSBase->GetOwner() : nullptr))
		{
			if (!OwnerPC->IsLocalController())
			{
				OwnerPC->ClientRequestGrowthSync();
			}
		}
	}

	TravelToMap(TEXT("L_CombatDungeon"), World->GetNetMode() == NM_ListenServer, true);
	return true;
}

void ATrainGameMode::HandleSecondaryInteract(ATrainPlayerController* PC)
{
	if (!HasAuthority() || !PC)
	{
		return;
	}
	if (!RequestStartDungeon(PC, true))
	{
		// 失败原因已由 RequestStartDungeon 横幅输出。
	}
}

void ATrainGameMode::HandleInteract(ATrainPlayerController* PC)
{
	if (!HasAuthority() || !PC)
	{
		return;
	}
	UWorld* World = GetWorld();
	ATrainGameState* GS = World ? World->GetGameState<ATrainGameState>() : nullptr;
	if (!World || !GS)
	{
		return;
	}
	ATrainPlayerState* PS = PC->GetPlayerState<ATrainPlayerState>();
	ATrainBaseHero* Hero = GetHeroForPC(PC);
	if (!PS || !Hero)
	{
		return;
	}

	if (!bDungeonWorld)
	{
		// 大世界：死亡后按 F 立即在初始出生点复活；其余交互（入口 F 建队/面板、AI 复活读条）沿用 S3 会话。
		if (Hero->IsDead())
		{
			Hero->TryWorldRevive();
			if (Hero->IsDead())
			{
				BroadcastBanner(TEXT("当前无法复活"));
			}
			return;
		}
		if (UGameInstance* GI = GetGameInstance())
		{
			if (UTrainSessionSubsystem* Session = GI->GetSubsystem<UTrainSessionSubsystem>())
			{
				Session->HandleInteract(Hero);
			}
		}
		return;
	}

	// 副本内：
	if (Hero->IsDead())
	{
		if (Hero->IsDowned())
		{
			if (!Hero->TrySelfRevive())
			{
				// 失败原因由 Hero 内部日志给出；补充横幅提示。
				if (GS->GetDungeonRevivesRemaining() <= 0)
				{
					BroadcastBanner(TEXT("队伍复活次数已用完，无法复活"));
				}
				else if (Hero->GetDownedRemaining() > 0.f)
				{
					BroadcastBanner(FString::Printf(TEXT("倒地保护中，还需 %.1fs"), Hero->GetDownedRemaining()));
				}
			}
		}
		return;
	}

	if (GS->IsDungeonCleared())
	{
		const FVector HL = Hero->GetActorLocation();
		if (GS->IsChestAvailable() && FVector::Dist2D(HL, GS->DungeonChestLocation) <= 300.f)
		{
			RequestOpenChest(PC);
			return;
		}
		if (GS->IsExitAvailable() && FVector::Dist2D(HL, GS->DungeonExitLocation) <= 300.f)
		{
			RequestExitOrAbandon(PC);
			return;
		}
		BroadcastBanner(TEXT("请靠近通关宝箱或副本出口再按 F"));
		return;
	}

	// 倒地队友救援（按住 F 开始读条，松开/受击/离开中断）。
	ATrainBaseHero* Best = nullptr;
	float BestDist = TNumericLimits<float>::Max();
	for (APlayerState* PSBase : GS->PlayerArray)
	{
		ATrainPlayerState* TPS = Cast<ATrainPlayerState>(PSBase);
		if (!TPS || TPS == PS || TPS->GetProfileId().IsEmpty())
		{
			continue;
		}
		if (GS->FindApplicantBySlot(TPS->GetPlayerSlot()))
		{
			continue;
		}
		ATrainBaseHero* TH = Cast<ATrainBaseHero>(TPS->GetPawn());
		if (!TH || !TH->IsDead() || !TH->IsDowned())
		{
			continue;
		}
		const float D = FVector::Dist2D(Hero->GetActorLocation(), TH->GetActorLocation());
		if (D <= 350.f && D < BestDist)
		{
			BestDist = D;
			Best = TH;
		}
	}
	if (Best)
	{
		if (!Hero->TryStartRescueHero(Best))
		{
			if (GS->GetDungeonRevivesRemaining() <= 0)
			{
				BroadcastBanner(TEXT("队伍复活次数已用完，无法救援"));
			}
		}
		// 按住式救援：松开 F 时由 HandleInteractReleased 中断。
		return;
	}

	// S4 统一倒地规则：AI 队友与玩家一样倒地，保护期过后队友按住 F 读条（RescueHoldSeconds）救起，消耗 1 次共享复活。
	if (UTrainGameData* Data = UTrainGameData::Get(this))
	{
		Data->EnsureLoaded();
		ATrainAICompanion* BestAI = nullptr;
		ATrainAICompanion* BestProtectedAI = nullptr;
		float BestAIDist = TNumericLimits<float>::Max();
		float BestProtectedDist = TNumericLimits<float>::Max();
		for (ATrainAICompanion* C : GS->GetAICompanions())
		{
			if (!IsValid(C) || !C->IsDowned())
			{
				continue;
			}
			const FTrainCompanionRow* Row = Data->FindCompanion(FName(*C->GetCompanionKey()));
			const float Range = Row ? Row->ReviveRange : 350.f;
			const float D = FVector::Dist2D(Hero->GetActorLocation(), C->GetActorLocation());
			if (D > Range)
			{
				continue;
			}
			if (C->IsPlayerReviveAvailable())
			{
				if (D < BestAIDist)
				{
					BestAIDist = D;
					BestAI = C;
				}
			}
			else if (D < BestProtectedDist)
			{
				BestProtectedDist = D;
				BestProtectedAI = C;
			}
		}
		if (BestAI)
		{
			if (!Hero->TryStartReviveAI(BestAI))
			{
				if (GS->GetDungeonRevivesRemaining() <= 0)
				{
					BroadcastBanner(TEXT("队伍复活次数已用完，无法救援"));
				}
			}
			return;
		}
		if (BestProtectedAI)
		{
			BroadcastBanner(FString::Printf(TEXT("AI 队友倒地保护中，还需 %.1fs"), BestProtectedAI->GetDownedRemaining()));
			return;
		}
	}
	BroadcastBanner(TEXT("没有可交互的目标"));
}

void ATrainGameMode::HandleInteractReleased(ATrainPlayerController* PC)
{
	if (!HasAuthority() || !PC || !bDungeonWorld)
	{
		return;
	}
	if (ATrainBaseHero* Hero = GetHeroForPC(PC))
	{
		if (Hero->IsRescuingHero())
		{
			Hero->CancelRescueHero();
		}
		if (Hero->IsPlayerRevivingAI())
		{
			Hero->CancelReviveAI();
		}
	}
}

bool ATrainGameMode::RequestOpenChest(ATrainPlayerController* PC)
{
	if (!HasAuthority() || !PC)
	{
		return false;
	}
	UWorld* World = GetWorld();
	ATrainGameState* GS = World ? World->GetGameState<ATrainGameState>() : nullptr;
	ATrainPlayerState* PS = PC->GetPlayerState<ATrainPlayerState>();
	ATrainBaseHero* Hero = GetHeroForPC(PC);
	if (!World || !GS || !PS || !Hero)
	{
		return false;
	}
	const FString ProfileId = PS->GetProfileId();
	if (!GS->IsDungeonCleared() || !GS->IsChestAvailable())
	{
		BroadcastBanner(TEXT("当前没有可开启的通关宝箱"));
		return false;
	}
	if (Hero->IsDowned() || Hero->IsDead())
	{
		BroadcastBanner(TEXT("倒地状态无法开启宝箱"));
		return false;
	}
	if (FVector::Dist2D(Hero->GetActorLocation(), GS->DungeonChestLocation) > 300.f)
	{
		BroadcastBanner(TEXT("请靠近宝箱后再按 F 开启"));
		return false;
	}
	if (GS->IsChestOpenedBy(ProfileId))
	{
		BroadcastBanner(TEXT("本次宝箱已开启"));
		return false;
	}
	if (PC->IsLocalController() || World->GetNetMode() != NM_ListenServer)
	{
		// 房主 / 单人：直接在服务端本地档案应用奖励。
		FString Message;
		if (!TrainApplyChestRewardToLocalProfile(World, GS->GetDungeonId(), Message))
		{
			BroadcastBanner(Message);
			GS->AddLog(Message, DungeonWarnColor());
			return false;
		}
		GS->MarkChestOpened(ProfileId);
		GS->AddLog(FString::Printf(TEXT("%s %s"), *ProfileId, *Message), DungeonGoodColor());
		BroadcastBanner(Message);
		return true;
	}
	// 远程客户端：由客户端在本地档案上生成奖励并保存，回报服务端登记已开。
	PC->ClientApplyChestReward();
	return true;
}

void ATrainGameMode::ConfirmChestOpenServer(ATrainPlayerController* PC, bool bSuccess, const FString& Message)
{
	if (!HasAuthority() || !PC)
	{
		return;
	}
	UWorld* World = GetWorld();
	ATrainGameState* GS = World ? World->GetGameState<ATrainGameState>() : nullptr;
	ATrainPlayerState* PS = PC->GetPlayerState<ATrainPlayerState>();
	if (!World || !GS || !PS)
	{
		return;
	}
	if (bSuccess)
	{
		GS->MarkChestOpened(PS->GetProfileId());
		const FString Msg = Message.IsEmpty() ? TEXT("开箱成功") : Message;
		BroadcastBanner(Msg);
		GS->AddLog(FString::Printf(TEXT("%s %s"), *PS->GetProfileId(), *Msg), DungeonGoodColor());
	}
	else
	{
		const FString Msg = Message.IsEmpty() ? TEXT("当前无法开启宝箱") : Message;
		BroadcastBanner(Msg);
		GS->AddLog(Msg, DungeonWarnColor());
	}
	UE_LOG(LogTemp, Display, TEXT("[TrainLoot] 开箱回报：%s 成功=%d 消息=%s"), *PS->GetProfileId(), bSuccess ? 1 : 0, *Message);
}

// =====================================================================
// S6：大世界击杀掉落（全员各自独立结算）
// =====================================================================

void ATrainGameMode::HandleWorldMobKilled(ATrainBaseEnemy* Mob, const FString& KillerProfileId)
{
	UWorld* World = GetWorld();
	if (!HasAuthority() || !World || bDungeonWorld || !Mob || Mob->IsDungeonEnemy() || KillerProfileId.IsEmpty())
	{
		return;
	}
	ATrainGameState* GS = World->GetGameState<ATrainGameState>();
	UTrainGameData* Data = UTrainGameData::Get(World);
	if (!GS || !Data)
	{
		return;
	}
	Data->EnsureLoaded();
	if (!Data->IsDataValid())
	{
		UE_LOG(LogTemp, Warning, TEXT("[TrainDrop] 掉落失败：Profile=%s Enemy=%s 事件=%s 原因=数据表校验失败"),
			*KillerProfileId, *Mob->GetEnemyDefinitionId().ToString(), TEXT("N/A"));
		return;
	}
	const FString EnemyId = Mob->GetEnemyDefinitionId().ToString();
	const FTrainEnemyRow* EnemyRow = Data->FindEnemy(FName(*EnemyId));
	if (!EnemyRow || !TrainDrop::IsWorldKillBehavior(EnemyRow->Behavior))
	{
		return;
	}

	const FString SpawnId = Mob->GetName();
	int32& KillSeq = WorldKillSeqBySpawn.FindOrAdd(SpawnId);
	++KillSeq;

	// 世界内所有真人玩家（含击杀者、房主、在场客户端；不含 AI 队友/离线玩家）。
	struct FTarget
	{
		ATrainPlayerController* PC = nullptr;
		FString ProfileId;
		int32 GloryHighest = 0;
	};
	TArray<FTarget> Targets;
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		ATrainPlayerController* PC = Cast<ATrainPlayerController>(It->Get());
		if (!PC)
		{
			continue;
		}
		ATrainPlayerState* PS = PC->GetPlayerState<ATrainPlayerState>();
		if (!PS || PS->GetProfileId().IsEmpty())
		{
			continue;
		}
		FTarget& Target = Targets.AddDefaulted_GetRef();
		Target.PC = PC;
		Target.ProfileId = PS->GetProfileId();
		Target.GloryHighest = PS->HasGrowthSnapshot() ? PS->GetGrowthNetSnapshot().GloryHighest : 0;
	}

	int32 LocalApplied = 0;
	int32 RemoteSent = 0;
	for (const FTarget& Target : Targets)
	{
		const FString EventId = TrainDrop::MakeWorldKillEventId(Target.ProfileId, SpawnId, KillSeq);
		FTrainWorldKillReward Reward;
		FString RollError;
		if (!TrainDrop::RollWorldKillReward(World, Target.ProfileId, Target.GloryHighest, EnemyId, EventId, Reward, RollError))
		{
			UE_LOG(LogTemp, Warning, TEXT("[TrainDrop] 掉落失败：Profile=%s Enemy=%s 事件=%s 原因=%s"),
				*Target.ProfileId, *EnemyId, *EventId, *RollError);
			continue;
		}

		ATrainPlayerController* PC = Target.PC;
		if (PC->IsLocalController() || World->GetNetMode() != NM_ListenServer)
		{
			FString Message;
			const bool bOk = TrainDrop::ApplyWorldKillRewardToLocalProfile(World, Reward, Message);
			if (bOk)
			{
				++LocalApplied;
				PC->ReportGrowthSnapshot();
				if (!Message.IsEmpty())
				{
					if (UTrainSessionSubsystem* Session = GetGameInstance() ? GetGameInstance()->GetSubsystem<UTrainSessionSubsystem>() : nullptr)
					{
						Session->SetLastGrowthOpMessage(Message);
						Session->ShowBanner(Message, 4.5f);
					}
				}
				UE_LOG(LogTemp, Display, TEXT("[TrainDrop] 房主本地结算：Profile=%s Enemy=%s 事件=%s"), *Target.ProfileId, *EnemyId, *EventId);
			}
			else if (!Message.IsEmpty())
			{
				if (UTrainSessionSubsystem* Session = GetGameInstance() ? GetGameInstance()->GetSubsystem<UTrainSessionSubsystem>() : nullptr)
				{
					Session->ShowBanner(Message, 4.0f);
				}
				UE_LOG(LogTemp, Warning, TEXT("[TrainDrop] 掉落失败：Profile=%s Enemy=%s 事件=%s 原因=%s"), *Target.ProfileId, *EnemyId, *EventId, *Message);
			}
		}
		else
		{
			PC->ClientApplyWorldKillReward(Reward);
			++RemoteSent;
		}
	}

	LastWorldKillTargetCount = Targets.Num();
	LastWorldKillLocalApplied = LocalApplied;
	LastWorldKillRemoteSent = RemoteSent;
	UE_LOG(LogTemp, Display, TEXT("[TrainDrop] 击杀触发：Enemy=%s 击杀者=%s 事件序号=%d 目标=%d 本机结算=%d 发包=%d"),
		*EnemyId, *KillerProfileId, KillSeq, Targets.Num(), LocalApplied, RemoteSent);
}

void ATrainGameMode::ConfirmWorldKillRewardServer(ATrainPlayerController* PC, const FString& EventId, bool bSuccess, const FString& Message)
{
	if (!HasAuthority())
	{
		return;
	}
	ATrainPlayerState* PS = PC ? PC->GetPlayerState<ATrainPlayerState>() : nullptr;
	UE_LOG(LogTemp, Display, TEXT("[TrainDrop] 房主收到客户端应用回报：Profile=%s 事件=%s 成功=%d 消息=%s"),
		PS ? *PS->GetProfileId() : TEXT(""), *EventId, bSuccess ? 1 : 0, *Message);
}

bool ATrainGameMode::ConfirmExitDungeon(ATrainPlayerController* HostPC)
{
	if (!HasAuthority() || !HostPC || !bDungeonWorld)
	{
		return false;
	}
	UWorld* World = GetWorld();
	ATrainGameState* GS = World ? World->GetGameState<ATrainGameState>() : nullptr;
	if (!World || !GS)
	{
		return false;
	}
	if (!GS->IsDungeonCleared() || !GS->IsExitAvailable())
	{
		BroadcastBanner(TEXT("副本尚未通关，无法通过出口退出"));
		return false;
	}
	if (!IsHostOrSingle(HostPC))
	{
		BroadcastBanner(TEXT("只有房主可以确认退出副本"));
		return false;
	}
	ATrainBaseHero* Hero = GetHeroForPC(HostPC);
	if (!Hero || Hero->IsDead() || Hero->IsDowned())
	{
		BroadcastBanner(TEXT("当前无法确认退出"));
		return false;
	}
	if (FVector::Dist2D(Hero->GetActorLocation(), GS->DungeonExitLocation) > 300.f)
	{
		BroadcastBanner(TEXT("请在副本出口按 F 确认退出"));
		return false;
	}
	GS->ExitRequestProfileId.Reset();
	SaveHostProfileSafe(TEXT("退出副本"));
	GS->AddLog(TEXT("全队正在返回房主大世界副本入口"), DungeonLogColor());
	TravelToMap(TEXT("L_CombatGym"), World->GetNetMode() == NM_ListenServer, true);
	return true;
}

void ATrainGameMode::RequestExitOrAbandon(ATrainPlayerController* PC)
{
	if (!HasAuthority() || !PC || !bDungeonWorld)
	{
		return;
	}
	UWorld* World = GetWorld();
	ATrainGameState* GS = World ? World->GetGameState<ATrainGameState>() : nullptr;
	ATrainPlayerState* PS = PC->GetPlayerState<ATrainPlayerState>();
	ATrainBaseHero* Hero = GetHeroForPC(PC);
	if (!World || !GS || !PS || !Hero)
	{
		return;
	}

	if (!GS->IsDungeonCleared())
	{
		// 中途放弃：仅房主/单人（面板「退出副本（放弃）」确认后调用 RequestAbandonDungeon）。
		if (IsHostOrSingle(PC))
		{
			PC->ClientShowConfirmModal(TEXT("退出副本（放弃）"), TEXT("确认放弃副本？全队将返回大世界入口，本次不获得任何奖励"), TEXT("Abandon"));
		}
		else
		{
			BroadcastBanner(TEXT("只有房主可以放弃副本，成员可通过队伍面板离开队伍"));
		}
		return;
	}

	if (!GS->IsExitAvailable())
	{
		return;
	}
	if (Hero->IsDead() || Hero->IsDowned())
	{
		BroadcastBanner(TEXT("倒地状态无法使用出口"));
		return;
	}
	if (FVector::Dist2D(Hero->GetActorLocation(), GS->DungeonExitLocation) > 300.f)
	{
		BroadcastBanner(TEXT("请靠近副本出口再按 F"));
		return;
	}
	if (IsHostOrSingle(PC))
	{
		PC->ClientShowConfirmModal(TEXT("退出副本"), TEXT("全队将返回房主大世界副本入口，未开启的宝箱不会补发"), TEXT("Exit"));
	}
	else
	{
		GS->ExitRequestProfileId = PS->GetProfileId();
		const FString Msg = FString::Printf(TEXT("%s 请求退出副本，请在出口按 F 确认"), *PS->GetProfileId());
		GS->AddLog(Msg, DungeonLogColor());
		BroadcastBanner(Msg);
		if (ATrainPlayerController* HostPC = FindHostPC())
		{
			HostPC->ClientShowBannerMessage(Msg);
		}
		UE_LOG(LogTemp, Display, TEXT("[TrainDungeon] 退出请求：%s"), *PS->GetProfileId());
	}
}

bool ATrainGameMode::RequestAbandonDungeon(ATrainPlayerController* HostPC)
{
	if (!HasAuthority() || !HostPC || !bDungeonWorld)
	{
		return false;
	}
	UWorld* World = GetWorld();
	ATrainGameState* GS = World ? World->GetGameState<ATrainGameState>() : nullptr;
	if (!World || !GS)
	{
		return false;
	}
	if (!IsHostOrSingle(HostPC))
	{
		BroadcastBanner(TEXT("只有房主可以放弃副本"));
		return false;
	}
	if (GS->IsDungeonCleared())
	{
		BroadcastBanner(TEXT("副本已通关，请在出口按 F 确认退出"));
		return false;
	}
	// 停止计时并清空副本动态状态；不改档案（不耗钥匙/不发奖励）。
	GS->DungeonTimeRemaining = 0.f;
	GS->AddLog(TEXT("已确认放弃副本：全队返回大世界入口，本次不获得任何奖励"), DungeonWarnColor());
	ClearDungeonEnemiesAndProjectiles();
	GS->bBossActive = false;
	GS->BossId.Reset();
	GS->BossDisplayName.Reset();
	GS->BossHealth = 0.f;
	GS->BossMaxHealth = 0.f;
	GS->BossToughness = 0.f;
	GS->BossMaxToughness = 0.f;
	GS->BossWeakRemaining = 0.f;
	GS->BossTelegraphText.Reset();
	GS->BossTelegraphSkillId.Reset();
	GS->BossTelegraphRemaining = 0.f;
	GS->bInDungeon = false;
	GS->bDungeonCleared = false;
	GS->bChestAvailable = false;
	GS->bExitAvailable = false;
	GS->DungeonWave = 0;
	GS->DungeonWaveEnemiesRemaining = 0;
	GS->DungeonNextWaveDelay = 0.f;
	GS->bDungeonSpawnWarning = false;
	GS->ExitRequestProfileId.Reset();
	GS->ChestOpenedProfiles.Reset();

	// 仅当本进程为当前地图的服务器时执行；客户端由 HTTP 迁移/OpenLevel 回宿主世界。
	if (UGameInstance* GI = GetGameInstance())
	{
		if (UTrainSessionSubsystem* Session = GI->GetSubsystem<UTrainSessionSubsystem>())
		{
			Session->ShowBanner(TEXT("已放弃副本，正在返回大世界入口"), 3.f);
		}
	}
	UE_LOG(LogTemp, Display, TEXT("[TrainDungeon] 放弃副本：返回 %s"), TEXT("L_CombatGym"));
	TravelToMap(TEXT("L_CombatGym"), World->GetNetMode() == NM_ListenServer, true);
	return true;
}

// =====================================================================
// 副本/世界初始化与波次流程
// =====================================================================

void ATrainGameMode::InitDungeonWorld()
{
	UWorld* World = GetWorld();
	ATrainGameState* GS = World ? World->GetGameState<ATrainGameState>() : nullptr;
	if (!World || !GS)
	{
		return;
	}
	UTrainGameData* Data = UTrainGameData::Get(this);
	if (Data)
	{
		Data->EnsureLoaded();
	}
	const FTrainDungeonRow* Row = Data ? Data->FindDungeon(TEXT("Dungeon_S4")) : nullptr;

	GS->DungeonId = TEXT("Dungeon_S4");
	GS->DungeonRequiredGlory = Row ? Row->RequiredGlory : 10.f;
	GS->DungeonTimeLimit = Row ? Row->TimeLimitSeconds : 900.f;
	GS->DungeonTimeRemaining = GS->DungeonTimeLimit;
	GS->DungeonRevivesMax = Row ? Row->ReviveCount : 5;
	GS->DungeonRevivesRemaining = GS->DungeonRevivesMax;
	GS->DungeonCheckpoint = 0;
	GS->DungeonWave = 0;
	GS->bInDungeon = true;
	GS->bDungeonCleared = false;
	GS->bBossActive = false;
	GS->bChestAvailable = false;
	GS->bExitAvailable = false;
	GS->ChestOpenedProfiles.Reset();
	GS->ExitRequestProfileId.Reset();
	GS->DungeonWaveEnemiesRemaining = 0;
	GS->DungeonNextWaveDelay = 1.5f;
	GS->bDungeonSpawnWarning = false;
	GS->BossId.Reset();
	GS->BossDisplayName.Reset();
	GS->BossHealth = 0.f;
	GS->BossMaxHealth = 0.f;
	GS->BossToughness = 0.f;
	GS->BossMaxToughness = 0.f;
	GS->BossWeakRemaining = 0.f;
	GS->BossTelegraphText.Reset();
	GS->BossTelegraphSkillId.Reset();
	GS->BossTelegraphRemaining = 0.f;

	// 副本地图几何（与 make_combat_dungeon.py 一致）：
	// 初始房间 X∈[-1000,1000] Y∈[-1000,600]；战斗房间 X∈[-1200,1200] Y∈[1000,3200]（中间门洞在 X∈[-200,200]）。
	GS->DungeonCheckpointLocation = FVector(0.f, -300.f, 100.f);
	GS->DungeonChestLocation = FVector(0.f, 2100.f, 100.f);
	GS->DungeonExitLocation = FVector(550.f, 2100.f, 100.f);

	Wave1Ids.Reset();
	const FString Wave1Str = Row ? Row->Wave1Enemies : FString(TEXT("Mob_Melee,Mob_Melee,Mob_Ranged,Mob_Charge"));
	TArray<FString> Parts;
	Wave1Str.ParseIntoArray(Parts, TEXT(","), true);
	for (FString& P : Parts)
	{
		P = P.TrimStartAndEnd();
		if (!P.IsEmpty())
		{
			Wave1Ids.Add(P);
		}
	}
	if (Wave1Ids.Num() == 0)
	{
		Wave1Ids.Add(TEXT("Mob_Melee"));
	}
	Wave2BossId = Row ? Row->Wave2Boss : FString(TEXT("Boss_1"));
	Wave3BossId = Row ? Row->Wave3Boss : FString(TEXT("Boss_2"));
	ReviveDelaySeconds = Row ? Row->ReviveDelaySeconds : 15.f;
	RescueHoldSeconds = Row ? Row->RescueHoldSeconds : 1.5f;
	AggroWindowSeconds = Row ? Row->AggroWindowSeconds : 10.f;
	ReviveCountDefault = Row ? Row->ReviveCount : 5;
	TimeLimitSeconds = Row ? Row->TimeLimitSeconds : 900.f;
	RequiredGloryDefault = Row ? Row->RequiredGlory : 10;

	DungeonWaveIndex = 0;
	WaveToSpawn = 0;
	bWaitingWaveSpawn = false;
	WaveSpawnDelayRemaining = 0.f;
	bWaveActive = false;
	SpawnWarningRemaining = 0.f;
	ActiveBossActor = nullptr;
	DungeonChestActor = nullptr;
	DungeonExitActor = nullptr;
	WaveEnemies.Reset();

	if (bRestoringParty)
	{
		RestoredProfiles.Reset();
		RestoredPlayers = 0;
	}
	bDungeonStarted = true;

	// 进入副本：玩家/队员在初始房间出生，检查点 0 激活；1.5s 后第 1 波刷新。
	ScheduleWave(1, 1.5f);
	UE_LOG(LogTemp, Display, TEXT("[TrainDungeon] 初始化副本：Dungeon_S4 时限=%.0fs 复活=%d 要求荣耀=%.0f 波次1=%s 波次2=%s 波次3=%s 恢复队伍=%d"),
		GS->DungeonTimeLimit, GS->DungeonRevivesMax, GS->DungeonRequiredGlory, *Wave1Str, *Wave2BossId, *Wave3BossId, bRestoringParty ? 1 : 0);
	if (GS->DungeonRevivesRemaining > 0)
	{
		GS->AddLog(TEXT("进入副本：初始房间（检查点 0）"), DungeonLogColor());
	}
}

void ATrainGameMode::InitWorldExtra()
{
	UWorld* World = GetWorld();
	if (!World || bDungeonWorld)
	{
		return;
	}
	// 复活点标记（副本入口附近）与固定障碍（3 个）——灰盒占位，不修改地图资产。
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	// 已有则不重复生成（防止测试/重入）。
	int32 MarkerCount = 0;
	for (TActorIterator<ATrainWorldMarker> It(World); It; ++It)
	{
		++MarkerCount;
	}
	if (MarkerCount == 0)
	{
		if (ATrainWorldMarker* ReviveMarker = World->SpawnActor<ATrainWorldMarker>(ATrainWorldMarker::StaticClass(), FVector(-350.f, 880.f, 0.f), FRotator::ZeroRotator, Params))
		{
			ReviveMarker->ConfigureMarker(0, FVector(1.f, 1.f, 1.f));
		}
		const FVector ObstacleLocations[3] = { FVector(-1050.f, 700.f, 0.f), FVector(1050.f, 700.f, 0.f), FVector(1050.f, -900.f, 0.f) };
		for (int32 i = 0; i < 3; ++i)
		{
			if (ATrainWorldMarker* Obstacle = World->SpawnActor<ATrainWorldMarker>(ATrainWorldMarker::StaticClass(), ObstacleLocations[i], FRotator::ZeroRotator, Params))
			{
				Obstacle->ConfigureMarker(1, FVector(3.f, 3.f, 2.f));
			}
		}
	}
	SpawnWorldMobsAndMarkers();
}

void ATrainGameMode::SpawnWorldMobsAndMarkers()
{
	UWorld* World = GetWorld();
	if (!World || bDungeonWorld)
	{
		return;
	}
	// 兼容 S1–S3 回归：-TrainNoWorldMobs 时不生成大世界小怪（复活点/障碍照常生成）。
	if (FParse::Param(FCommandLine::Get(), TEXT("TrainNoWorldMobs")))
	{
		UE_LOG(LogTemp, Display, TEXT("[TrainDungeon] -TrainNoWorldMobs：跳过生成大世界小怪"));
		return;
	}
	int32 ExistingMobs = 0;
	for (TActorIterator<ATrainMob> It(World); It; ++It)
	{
		if (IsValid(*It))
		{
			++ExistingMobs;
		}
	}
	if (ExistingMobs > 0)
	{
		return;
	}
	const FVector SpawnPoints[3] = { FVector(-1100.f, 600.f, 100.f), FVector(1100.f, 600.f, 100.f), FVector(0.f, -1100.f, 100.f) };
	const TCHAR* Ids[3] = { TEXT("Mob_Melee"), TEXT("Mob_Ranged"), TEXT("Mob_Charge") };
	for (int32 i = 0; i < 3; ++i)
	{
		ATrainBaseEnemy* E = SpawnDungeonEnemy(FName(Ids[i]), SpawnPoints[i], 0.f, false);
		if (E)
		{
			UE_LOG(LogTemp, Display, TEXT("[TrainDungeon] 大世界小怪生成：%s @ %s"), Ids[i], *SpawnPoints[i].ToString());
		}
	}
}

ATrainBaseEnemy* ATrainGameMode::SpawnDungeonEnemy(FName EnemyId, const FVector& Loc, float SpawnDelay, bool bBoss)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}
	UTrainGameData* Data = UTrainGameData::Get(this);
	if (Data)
	{
		Data->EnsureLoaded();
	}
	const FTransform SpawnTransform(FRotator::ZeroRotator, Loc);
	TSubclassOf<ATrainBaseEnemy> Cls = bBoss ? TSubclassOf<ATrainBaseEnemy>(ATrainBoss::StaticClass()) : TSubclassOf<ATrainBaseEnemy>(ATrainMob::StaticClass());
	ATrainBaseEnemy* Enemy = World->SpawnActorDeferred<ATrainBaseEnemy>(Cls, SpawnTransform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Enemy)
	{
		return nullptr;
	}
	Enemy->SetEnemyDefinitionId(EnemyId);
	Enemy->SetDungeonEnemy(bDungeonWorld);
	Enemy->SetSpawnDelay(SpawnDelay);
	Enemy->FinishSpawning(SpawnTransform);
	if (bBoss)
	{
		if (ATrainGameState* GS = World->GetGameState<ATrainGameState>())
		{
			const FTrainBossRow* BR = Data ? Data->FindBoss(EnemyId) : nullptr;
			GS->bBossActive = true;
			GS->BossId = EnemyId.ToString();
			GS->BossDisplayName = BR ? BR->DisplayName.ToString() : EnemyId.ToString();
			GS->BossMaxHealth = BR ? BR->MaxHealth : 6000.f;
			GS->BossHealth = GS->BossMaxHealth;
			GS->BossMaxToughness = BR ? BR->Toughness : 600.f;
			GS->BossToughness = GS->BossMaxToughness;
			GS->BossWeakRemaining = 0.f;
			GS->BossTelegraphText.Reset();
			GS->BossTelegraphSkillId.Reset();
			GS->BossTelegraphRemaining = 0.f;
		}
	}
	return Enemy;
}

void ATrainGameMode::ScheduleWave(int32 InWave, float Delay)
{
	WaveToSpawn = InWave;
	bWaitingWaveSpawn = true;
	bWaveActive = false;
	WaveSpawnDelayRemaining = FMath::Max(0.f, Delay);
	if (ATrainGameState* GS = GetWorld() ? GetWorld()->GetGameState<ATrainGameState>() : nullptr)
	{
		GS->DungeonNextWaveDelay = WaveSpawnDelayRemaining;
	}
}

void ATrainGameMode::SpawnWave(int32 InWave)
{
	UWorld* World = GetWorld();
	ATrainGameState* GS = World ? World->GetGameState<ATrainGameState>() : nullptr;
	if (!World || !GS)
	{
		return;
	}
	bWaitingWaveSpawn = false;
	WaveSpawnDelayRemaining = 0.f;
	GS->DungeonNextWaveDelay = 0.f;
	DungeonWaveIndex = InWave;
	GS->DungeonWave = InWave;
	bWaveActive = true;
	WaveEnemies.Reset();

	const FVector SpawnPoints[4] = { FVector(0.f, 1750.f, 100.f), FVector(-500.f, 2400.f, 100.f), FVector(500.f, 2400.f, 100.f), FVector(0.f, 2800.f, 100.f) };
	if (InWave == 1)
	{
		for (int32 i = 0; i < Wave1Ids.Num(); ++i)
		{
			const FVector Loc = SpawnPoints[i % 4] + FVector((i / 4) * 150.f, 0.f, 0.f);
			if (ATrainBaseEnemy* E = SpawnDungeonEnemy(FName(*Wave1Ids[i]), Loc, 1.0f, false))
			{
				WaveEnemies.Add(E);
			}
		}
	}
	else if (InWave == 2)
	{
		if (ATrainBaseEnemy* E = SpawnDungeonEnemy(FName(*Wave2BossId), FVector(0.f, 2300.f, 100.f), 1.0f, true))
		{
			ActiveBossActor = E;
			WaveEnemies.Add(E);
		}
	}
	else if (InWave == 3)
	{
		if (ATrainBaseEnemy* E = SpawnDungeonEnemy(FName(*Wave3BossId), FVector(0.f, 2300.f, 100.f), 1.0f, true))
		{
			ActiveBossActor = E;
			WaveEnemies.Add(E);
		}
	}
	SpawnWarningRemaining = 1.0f;
	GS->bDungeonSpawnWarning = true;
	GS->DungeonWaveEnemiesRemaining = WaveEnemies.Num();
	GS->AddLog(FString::Printf(TEXT("第 %d 波刷新（敌人数 %d）"), InWave, WaveEnemies.Num()), DungeonLogColor());
	UE_LOG(LogTemp, Display, TEXT("[TrainDungeon] 第 %d 波刷新：敌人数=%d"), InWave, WaveEnemies.Num());
}

void ATrainGameMode::ActivateCheckpoint(int32 InCheckpoint)
{
	UWorld* World = GetWorld();
	ATrainGameState* GS = World ? World->GetGameState<ATrainGameState>() : nullptr;
	if (!World || !GS)
	{
		return;
	}
	FVector Loc = FVector(0.f, -300.f, 100.f);
	if (InCheckpoint >= 1)
	{
		Loc = FVector(0.f, 1700.f, 100.f);
	}
	GS->DungeonCheckpoint = InCheckpoint;
	GS->DungeonCheckpointLocation = Loc;
	// 取消当前所有敌人前摇与投射物（不伤玩家）。
	{
		TArray<ATrainTelegraph*> Telegraphs;
		for (TActorIterator<ATrainTelegraph> It(World); It; ++It)
		{
			Telegraphs.Add(*It);
		}
		for (ATrainTelegraph* T : Telegraphs)
		{
			if (IsValid(T))
			{
				T->Destroy();
			}
		}
		TArray<ATrainProjectile*> Projectiles;
		for (TActorIterator<ATrainProjectile> It(World); It; ++It)
		{
			Projectiles.Add(*It);
		}
		for (ATrainProjectile* P : Projectiles)
		{
			if (IsValid(P))
			{
				P->Destroy();
			}
		}
	}
	RestoreAllHumansAndAI(Loc);
	GS->DungeonRevivesRemaining = GS->DungeonRevivesMax;
	GS->AddLog(FString::Printf(TEXT("检查点 %d 已激活：全队恢复"), InCheckpoint), DungeonGoodColor());
	UE_LOG(LogTemp, Display, TEXT("[TrainDungeon] 激活检查点 %d：%s 复活次数=%d"), InCheckpoint, *Loc.ToString(), GS->DungeonRevivesRemaining);
}

void ATrainGameMode::RestoreAllHumansAndAI(const FVector& Loc)
{
	UWorld* World = GetWorld();
	ATrainGameState* GS = World ? World->GetGameState<ATrainGameState>() : nullptr;
	if (!World || !GS)
	{
		return;
	}
	int32 Index = 0;
	for (APlayerState* PSBase : GS->PlayerArray)
	{
		ATrainPlayerState* PS = Cast<ATrainPlayerState>(PSBase);
		if (!PS || PS->GetProfileId().IsEmpty() || GS->FindApplicantBySlot(PS->GetPlayerSlot()))
		{
			continue;
		}
		ATrainBaseHero* Hero = Cast<ATrainBaseHero>(PS->GetPawn());
		if (!Hero)
		{
			continue;
		}
		const FVector Offset(0.f, (Index - 1.f) * 130.f, 0.f);
		Hero->RestoreAtCheckpoint(Loc + Offset);
		++Index;
	}
	// 检查点/团灭恢复：AI 队友与玩家一起回到检查点并满血复活（倒地/阵亡状态清空，AI 不销毁、不丢失）。
	TArray<ATrainAICompanion*> AIs;
	for (ATrainAICompanion* C : GS->GetAICompanions())
	{
		if (IsValid(C))
		{
			AIs.Add(C);
		}
	}
	int32 AIIndex = 0;
	for (ATrainAICompanion* C : AIs)
	{
		if (!IsValid(C))
		{
			continue;
		}
		const float MaxHP = C->GetVitalAttributeSet() ? C->GetVitalAttributeSet()->GetMaxHealth() : 1000.f;
		C->ReviveWithHealth(MaxHP);
		const FVector AIOffset(-160.f, 120.f + 90.f * AIIndex, 0.f);
		C->SetActorLocation(Loc + AIOffset, false, nullptr, ETeleportType::TeleportPhysics);
		++AIIndex;
	}
	if (AIs.Num() > 0)
	{
		FString AIPosText;
		for (const ATrainAICompanion* C : AIs)
		{
			if (IsValid(C))
			{
				AIPosText += FString::Printf(TEXT("%s%s"), AIPosText.IsEmpty() ? TEXT("") : TEXT(" / "), *C->GetActorLocation().ToString());
			}
		}
		UE_LOG(LogTemp, Display, TEXT("[TrainDungeon] 检查点恢复：AI 队友 %d 名已满血回到检查点 %s 附近（%s）"), AIs.Num(), *Loc.ToString(), *AIPosText);
	}
}

void ATrainGameMode::HandleDungeonCleared()
{
	UWorld* World = GetWorld();
	ATrainGameState* GS = World ? World->GetGameState<ATrainGameState>() : nullptr;
	if (!World || !GS || GS->IsDungeonCleared())
	{
		return;
	}
	GS->bDungeonCleared = true;
	DungeonWaveIndex = 3;
	bWaveActive = false;
	bWaitingWaveSpawn = false;
	WaveSpawnDelayRemaining = 0.f;
	SpawnWarningRemaining = 0.f;
	GS->DungeonWave = 3;
	GS->DungeonNextWaveDelay = 0.f;
	GS->DungeonWaveEnemiesRemaining = 0;
	GS->bDungeonSpawnWarning = false;
	GS->bBossActive = false;
	GS->BossId.Reset();
	GS->BossDisplayName.Reset();
	GS->BossHealth = 0.f;
	GS->BossMaxHealth = 0.f;
	GS->BossToughness = 0.f;
	GS->BossMaxToughness = 0.f;
	GS->BossWeakRemaining = 0.f;
	GS->BossTelegraphText.Reset();
	GS->BossTelegraphSkillId.Reset();
	GS->BossTelegraphRemaining = 0.f;
	GS->ExitRequestProfileId.Reset();
	GS->ChestOpenedProfiles.Reset();

	// 清理 boss 尸体/残留敌人/投射物/预警。
	TArray<ATrainBaseEnemy*> Enemies;
	for (TActorIterator<ATrainBaseEnemy> It(World); It; ++It)
	{
		Enemies.Add(*It);
	}
	for (ATrainBaseEnemy* E : Enemies)
	{
		if (IsValid(E))
		{
			E->Destroy();
		}
	}
	WaveEnemies.Reset();
	ActiveBossActor = nullptr;
	{
		TArray<ATrainProjectile*> Projectiles;
		for (TActorIterator<ATrainProjectile> It(World); It; ++It)
		{
			Projectiles.Add(*It);
		}
		for (ATrainProjectile* P : Projectiles)
		{
			if (IsValid(P))
			{
				P->Destroy();
			}
		}
		TArray<ATrainTelegraph*> Telegraphs;
		for (TActorIterator<ATrainTelegraph> It(World); It; ++It)
		{
			Telegraphs.Add(*It);
		}
		for (ATrainTelegraph* T : Telegraphs)
		{
			if (IsValid(T))
			{
				T->Destroy();
			}
		}
	}

	// 生成共享宝箱与副本出口。
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (!DungeonChestActor.IsValid())
	{
		DungeonChestActor = World->SpawnActor<ATrainDungeonChest>(ATrainDungeonChest::StaticClass(), GS->DungeonChestLocation, FRotator::ZeroRotator, Params);
	}
	if (!DungeonExitActor.IsValid())
	{
		DungeonExitActor = World->SpawnActor<ATrainDungeonExit>(ATrainDungeonExit::StaticClass(), GS->DungeonExitLocation, FRotator::ZeroRotator, Params);
	}
	GS->bChestAvailable = true;
	GS->bExitAvailable = true;
	GS->AddLog(TEXT("副本通关：Boss 2 被击败，通关宝箱与副本出口已出现"), DungeonGoodColor());
	UE_LOG(LogTemp, Display, TEXT("[TrainDungeon] 副本通关：剩余时间=%.1f 秒，宝箱=%s 出口=%s"), GS->DungeonTimeRemaining, *GS->DungeonChestLocation.ToString(), *GS->DungeonExitLocation.ToString());
}

void ATrainGameMode::HandleDungeonWipe(const FString& Reason)
{
	UWorld* World = GetWorld();
	ATrainGameState* GS = World ? World->GetGameState<ATrainGameState>() : nullptr;
	if (!World || !GS || GS->IsDungeonCleared())
	{
		return;
	}
	UE_LOG(LogTemp, Display, TEXT("[TrainDungeon] 团灭：%s"), *Reason);
	GS->AddLog(FString::Printf(TEXT("团灭：%s，回到最近检查点"), *Reason), DungeonWarnColor());
	// 记录重打波次：等待刷新时重打即将刷新的波次；波次进行中重打当前波次。
	int32 ReplayWave = bWaitingWaveSpawn ? WaveToSpawn : (DungeonWaveIndex > 0 ? DungeonWaveIndex : 1);
	ReplayWave = FMath::Clamp(ReplayWave, 1, 3);

	ClearDungeonEnemiesAndProjectiles();
	GS->bBossActive = false;
	GS->BossId.Reset();
	GS->BossDisplayName.Reset();
	GS->BossHealth = 0.f;
	GS->BossMaxHealth = 0.f;
	GS->BossToughness = 0.f;
	GS->BossMaxToughness = 0.f;
	GS->BossWeakRemaining = 0.f;
	GS->BossTelegraphText.Reset();
	GS->BossTelegraphSkillId.Reset();
	GS->BossTelegraphRemaining = 0.f;
	bWaveActive = false;

	FVector Loc = GS->DungeonCheckpointLocation;
	if (Loc.IsNearlyZero())
	{
		Loc = FVector(0.f, -300.f, 100.f);
	}
	RestoreAllHumansAndAI(Loc);
	GS->DungeonRevivesRemaining = GS->DungeonRevivesMax;
	GS->DungeonTimeRemaining = GS->DungeonTimeLimit;
	ScheduleWave(ReplayWave, 2.0f);
}

void ATrainGameMode::ClearDungeonEnemiesAndProjectiles()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	TArray<ATrainBaseEnemy*> Enemies;
	for (TActorIterator<ATrainBaseEnemy> It(World); It; ++It)
	{
		if (bDungeonWorld || It->IsDungeonEnemy())
		{
			Enemies.Add(*It);
		}
	}
	for (ATrainBaseEnemy* E : Enemies)
	{
		if (IsValid(E))
		{
			E->Destroy();
		}
	}
	TArray<ATrainProjectile*> Projectiles;
	for (TActorIterator<ATrainProjectile> It(World); It; ++It)
	{
		Projectiles.Add(*It);
	}
	for (ATrainProjectile* P : Projectiles)
	{
		if (IsValid(P))
		{
			P->Destroy();
		}
	}
	TArray<ATrainTelegraph*> Telegraphs;
	for (TActorIterator<ATrainTelegraph> It(World); It; ++It)
	{
		Telegraphs.Add(*It);
	}
	for (ATrainTelegraph* T : Telegraphs)
	{
		if (IsValid(T))
		{
			T->Destroy();
		}
	}
	WaveEnemies.Reset();
	ActiveBossActor = nullptr;
}

void ATrainGameMode::TickDungeonWaves(float DeltaSeconds)
{
	UWorld* World = GetWorld();
	ATrainGameState* GS = World ? World->GetGameState<ATrainGameState>() : nullptr;
	if (!World || !GS || GS->IsDungeonCleared())
	{
		return;
	}
	if (SpawnWarningRemaining > 0.f)
	{
		SpawnWarningRemaining = FMath::Max(0.f, SpawnWarningRemaining - DeltaSeconds);
		GS->bDungeonSpawnWarning = SpawnWarningRemaining > 0.f;
	}
	if (bWaitingWaveSpawn)
	{
		WaveSpawnDelayRemaining -= DeltaSeconds;
		GS->DungeonNextWaveDelay = FMath::Max(0.f, WaveSpawnDelayRemaining);
		if (WaveSpawnDelayRemaining <= 0.f)
		{
			SpawnWave(WaveToSpawn);
		}
	}
	if (bWaveActive && !GS->IsDungeonCleared())
	{
		int32 Alive = 0;
		for (int32 i = WaveEnemies.Num() - 1; i >= 0; --i)
		{
			ATrainBaseEnemy* E = WaveEnemies[i].Get();
			if (!IsValid(E) || E->IsDead())
			{
				WaveEnemies.RemoveAt(i);
			}
			else
			{
				++Alive;
			}
		}
		GS->DungeonWaveEnemiesRemaining = Alive;
		if (Alive == 0)
		{
			bWaveActive = false;
			const int32 Cur = FMath::Clamp(GS->GetDungeonWave(), 1, 3);
			if (Cur == 1)
			{
				ActivateCheckpoint(1);
				ScheduleWave(2, 2.0f);
			}
			else if (Cur == 2)
			{
				ActivateCheckpoint(2);
				ScheduleWave(3, 2.0f);
			}
			else
			{
				HandleDungeonCleared();
			}
			return;
		}
	}
	if (!GS->IsDungeonCleared())
	{
		// 团灭条件①：所有真人玩家与所有 AI 队友同时处于倒地状态才团灭；
		// 任一人或 AI 仍站立时不会团灭（倒地者可在保护期后自救/被队友按住 F 救起）。
		int32 Humans = 0;
		bool bAllDowned = true;
		for (APlayerState* PSBase : GS->PlayerArray)
		{
			const ATrainPlayerState* PS = Cast<ATrainPlayerState>(PSBase);
			if (!PS || PS->GetProfileId().IsEmpty() || GS->FindApplicantBySlot(PS->GetPlayerSlot()))
			{
				continue;
			}
			++Humans;
			if (!PS->IsDowned())
			{
				bAllDowned = false;
			}
		}
		int32 AIs = 0;
		for (const ATrainAICompanion* C : GS->GetAICompanions())
		{
			if (!IsValid(C))
			{
				continue;
			}
			++AIs;
			if (!C->IsDowned())
			{
				bAllDowned = false;
			}
		}
		if (Humans > 0 && bAllDowned)
		{
			HandleDungeonWipe(AIs > 0 ? TEXT("全队玩家与 AI 同时倒地") : TEXT("全队真人同时倒地"));
		}
	}
}

void ATrainGameMode::TickDungeon(float DeltaSeconds)
{
	UWorld* World = GetWorld();
	ATrainGameState* GS = World ? World->GetGameState<ATrainGameState>() : nullptr;
	if (!World || !GS || !GS->IsInDungeon())
	{
		return;
	}
	// 通关判定优先后于同帧超时：先检查 Boss2 是否已死亡。
	if (!GS->IsDungeonCleared() && bWaveActive && DungeonWaveIndex >= 3 && ActiveBossActor.IsValid() && ActiveBossActor->IsDead())
	{
		HandleDungeonCleared();
	}
	if (GS->IsDungeonCleared())
	{
		return;
	}
	// 计时：到 0 触发团灭（回到最近检查点并重置计时）。
	GS->DungeonTimeRemaining = FMath::Max(0.f, GS->DungeonTimeRemaining - DeltaSeconds);
	if (GS->DungeonTimeRemaining <= 0.f)
	{
		HandleDungeonWipe(TEXT("副本计时超时"));
		return;
	}
	TickDungeonWaves(DeltaSeconds);
}

// =====================================================================
// 跨图恢复与身份
// =====================================================================

FString TrainBuildListenTravelURL(const FString& MapName, int32 ListenPort)
{
	if (ListenPort > 0)
	{
		return FString::Printf(TEXT("%s?listen?Port=%d"), *MapName, ListenPort);
	}
	return FString::Printf(TEXT("%s?listen"), *MapName);
}

void ATrainGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);
	EnsureListenPortForTravel();
}

int32 TrainGetCurrentListenPort(const UWorld* World)
{
	UNetDriver* NetDriver = World ? World->GetNetDriver() : nullptr;
	if (!NetDriver)
	{
		return 0;
	}
	if (const TSharedPtr<const FInternetAddr> LocalAddr = NetDriver->GetLocalAddr())
	{
		return LocalAddr->GetPort();
	}
	return 0;
}

bool TrainRebindListenPort(UWorld* World, int32 DesiredPort)
{
	if (!World || DesiredPort <= 0 || World->GetNetMode() != NM_ListenServer)
	{
		return false;
	}
	const int32 CurrentPort = TrainGetCurrentListenPort(World);
	if (CurrentPort == DesiredPort)
	{
		return true;
	}
	UE_LOG(LogTemp, Display, TEXT("[TrainDungeon] 跨图保留监听端口：当前=%d 目标=%d，重建 Listen 监听"), CurrentPort, DesiredPort);
	if (UNetDriver* OldDriver = World->GetNetDriver())
	{
		// 新世界此刻尚未接受任何连接：销毁默认端口监听，再按旧世界端口重建，客户端按原地址重试即可连入。
		GEngine->DestroyNamedNetDriver(World, OldDriver->NetDriverName);
	}
	FURL ListenURL;
	ListenURL.Port = DesiredPort;
	ListenURL.Op.Add(TEXT("listen"));
	if (!World->Listen(ListenURL))
	{
		UE_LOG(LogTemp, Warning, TEXT("[TrainDungeon] 跨图监听端口重建失败：目标=%d"), DesiredPort);
		return false;
	}
	const int32 NewPort = TrainGetCurrentListenPort(World);
	UE_LOG(LogTemp, Display, TEXT("[TrainDungeon] 跨图监听端口重建完成：端口=%d"), NewPort);
	return NewPort == DesiredPort;
}

void ATrainGameMode::EnsureListenPortForTravel()
{
	UWorld* World = GetWorld();
	if (!World || World->GetNetMode() != NM_ListenServer)
	{
		UTrainGameInstance* IdleGI = Cast<UTrainGameInstance>(GetGameInstance());
		if (IdleGI)
		{
			IdleGI->PendingListenPort = 0;
		}
		return;
	}
	UTrainGameInstance* TrainGI = Cast<UTrainGameInstance>(GetGameInstance());
	const int32 DesiredPort = TrainGI ? TrainGI->PendingListenPort : 0;
	if (TrainGI)
	{
		TrainGI->PendingListenPort = 0;
	}
	if (DesiredPort > 0)
	{
		TrainRebindListenPort(World, DesiredPort);
	}
}

void ATrainGameMode::TravelToMap(const FString& MapName, bool bAsListenServer, bool bRestoreParty)
{
	UWorld* World = GetWorld();
	if (!World || !HasAuthority())
	{
		return;
	}
	UTrainGameInstance* TrainGI = Cast<UTrainGameInstance>(GetGameInstance());
	if (TrainGI && bRestoreParty)
	{
		// 调用方已填充恢复信息（RequestStartDungeon / ConfirmExitDungeon / RequestAbandonDungeon 前已设置）时，
		// 此处再兜底确保队伍序列完整。
		if (TrainGI->PendingPartySlots.Num() == 0)
		{
			TArray<FString> Slots;
			FString HostProfile;
			BuildRestoreRoster(Slots, HostProfile);
			TrainGI->PendingPartySlots = Slots;
			TrainGI->PendingHostProfileId = HostProfile;
			TArray<FString> CompanionIds;
			CollectHostCompanionIds(CompanionIds);
			TrainGI->PendingCompanionIds = CompanionIds;
		}
		// 定位随队伍跨图：ServerTravel 后 PlayerState 重建，需要把当前定位带到新世界。
		if (ATrainGameState* GS = World->GetGameState<ATrainGameState>())
		{
			TMap<FString, FString> Roles;
			for (APlayerState* PSBase : GS->PlayerArray)
			{
				if (const ATrainPlayerState* RolePS = Cast<ATrainPlayerState>(PSBase))
				{
					if (!RolePS->GetProfileId().IsEmpty() && !RolePS->GetRoleId().IsEmpty())
					{
						Roles.Add(RolePS->GetProfileId(), RolePS->GetRoleId());
					}
				}
			}
			TrainGI->PendingPartyRoles = MoveTemp(Roles);
		}
		TrainGI->bPendingPartyRestore = true;
		TrainGI->bPendingRestoreFromDungeon = bDungeonWorld;
		if (bDungeonWorld)
		{
			// 离开副本前清理动态状态（宝箱/出口/敌人在新图重新生成或清空）。
			if (ATrainGameState* GS = World->GetGameState<ATrainGameState>())
			{
				GS->bInDungeon = false;
				GS->bDungeonCleared = false;
				GS->bBossActive = false;
				GS->bChestAvailable = false;
				GS->bExitAvailable = false;
				GS->DungeonWave = 0;
				GS->DungeonWaveEnemiesRemaining = 0;
				GS->DungeonNextWaveDelay = 0.f;
				GS->bDungeonSpawnWarning = false;
				GS->ExitRequestProfileId.Reset();
			}
			ClearDungeonEnemiesAndProjectiles();
		}
	}
	bDungeonStarted = false;
	bWaitingWaveSpawn = false;
	bWaveActive = false;
	DungeonWaveIndex = 0;
	WaveSpawnDelayRemaining = 0.f;
	bRestoringParty = false;
	NextPlayerSlot = 0;
	PendingSlots.Reset();

	// PIE/多实例 Listen Server 的监听端口（如 17777）不是默认 7777；ServerTravel 使用绝对 URL 时
	// 必须显式带上当前端口，否则新世界回落到 7777，客户端按旧地址重连会被拒绝/超时，无法进入新地图。
	int32 ListenPort = 0;
	if (bAsListenServer)
	{
		if (UNetDriver* NetDriver = World->GetNetDriver())
		{
			if (TSharedPtr<const FInternetAddr> LocalAddr = NetDriver->GetLocalAddr())
			{
				ListenPort = LocalAddr->GetPort();
			}
		}
	}
	if (bAsListenServer && TrainGI)
	{
		// PIE 下 LoadMap 不采用 URL 里的 Port 选项，新世界会回落默认 7777；把旧端口记入 GameInstance，
		// 由新世界 InitGame 的 EnsureListenPortForTravel 把监听端口重绑回旧端口，客户端按原地址即可重连。
		TrainGI->PendingListenPort = ListenPort;
	}
	const FString Options = bAsListenServer ? FString(TEXT("listen")) : FString();
	const FString TravelURL = bAsListenServer ? TrainBuildListenTravelURL(MapName, ListenPort) : MapName;
	UE_LOG(LogTemp, Display, TEXT("[TrainDungeon] 加载地图：%s（Listen=%d 恢复队伍=%d 端口=%d URL=%s）"), *MapName, bAsListenServer ? 1 : 0, bRestoreParty ? 1 : 0, ListenPort, *TravelURL);
	if (bAsListenServer)
	{
		// Listen Server 沿用连接：ServerTravel 让已连接客户端随服务器一起切图（OpenLevel 会断开客户端）。
		if (!World->ServerTravel(TravelURL, true))
		{
			UE_LOG(LogTemp, Warning, TEXT("[TrainDungeon] ServerTravel 失败，回退 OpenLevel：%s"), *TravelURL);
			UGameplayStatics::OpenLevel(World, FName(*MapName), true, Options);
		}
	}
	else
	{
		UGameplayStatics::OpenLevel(World, FName(*MapName), true, Options);
	}
}

void ATrainGameMode::RestoreCompanionSpawn()
{
	if (PendingRestoreCompanions.Num() == 0)
	{
		return;
	}
	TArray<FString> Ids = PendingRestoreCompanions;
	PendingRestoreCompanions.Reset();
	for (const FString& Id : Ids)
	{
		if (ATrainAICompanion* C = AddAICompanion(Id))
		{
			UE_LOG(LogTemp, Display, TEXT("[TrainCompanion] 跨图恢复 AI 队友：%s"), *Id);
		}
	}
}

void ATrainGameMode::HandleIdentityInRestore(ATrainPlayerController* PC)
{
	if (!PC || !bRestoringParty)
	{
		return;
	}
	UWorld* World = GetWorld();
	ATrainGameState* GS = World ? World->GetGameState<ATrainGameState>() : nullptr;
	ATrainPlayerState* PS = PC->GetPlayerState<ATrainPlayerState>();
	if (!World || !GS || !PS)
	{
		return;
	}
	const FString ProfileId = PS->GetProfileId();
	const int32 DesiredSlot = RestoreSlots.IndexOfByKey(ProfileId);
	if (DesiredSlot == INDEX_NONE)
	{
		if (!PC->IsLocalController())
		{
			PC->ClientReturnToPersonalWithMessage(TEXT("副本已开始，无法加入"));
		}
		UE_LOG(LogTemp, Display, TEXT("[TrainSession] 恢复阶段拒绝名单外连接：槽位=%d 档案=%s"), PS->GetPlayerSlot(), *ProfileId);
		return;
	}
	if (PS->GetPlayerSlot() != DesiredSlot)
	{
		ATrainPlayerState* Other = nullptr;
		for (APlayerState* PSBase : GS->PlayerArray)
		{
			ATrainPlayerState* OtherPS = Cast<ATrainPlayerState>(PSBase);
			if (OtherPS && OtherPS != PS && OtherPS->GetPlayerSlot() == DesiredSlot)
			{
				Other = OtherPS;
				break;
			}
		}
		const int32 OldSlot = PS->GetPlayerSlot();
		PS->SetPlayerSlot(DesiredSlot);
		if (Other)
		{
			Other->SetPlayerSlot(OldSlot);
		}
	}
	PS->SetHostPlayer(ProfileId == RestoreHostProfile);
	PS->SetTeamId(0);
	PS->SetReady(false);

	// 定位：恢复跨图前所选定位（客户端上报的档案默认定位不得覆盖）。
	if (UTrainGameInstance* RoleGI = Cast<UTrainGameInstance>(GetGameInstance()))
	{
		if (const FString* SavedRole = RoleGI->PendingPartyRoles.Find(ProfileId))
		{
			if (!SavedRole->IsEmpty())
			{
				PS->SetRoleId(*SavedRole);
			}
		}
	}

	// 荣耀快照恢复（来自进入副本时的跨图快照表；世界返回时也写回）。
	if (UTrainGameInstance* TrainGI = Cast<UTrainGameInstance>(GetGameInstance()))
	{
		if (const int32* Snap = TrainGI->PendingPartyGlory.Find(ProfileId))
		{
			PS->SetGlorySnapshot(*Snap);
		}
	}

	RestoredProfiles.Add(ProfileId);
	++RestoredPlayers;

	// 定位/生成英雄并传送到恢复位置。
	APawn* Pawn = PC->GetPawn();
	FVector Target = FVector(0.f, -300.f, 100.f);
	if (bDungeonWorld)
	{
		Target = GS->DungeonCheckpointLocation.IsNearlyZero() ? FVector(0.f, -300.f, 100.f) : GS->DungeonCheckpointLocation;
	}
	else
	{
		Target = FVector(-350.f, 500.f, 100.f);
	}
	Target += FVector(0.f, (DesiredSlot - 1.f) * 130.f, 0.f);
	if (ATrainShadowProxy* Proxy = Cast<ATrainShadowProxy>(Pawn))
	{
		ATrainHero01* Hero = World->SpawnActor<ATrainHero01>(ATrainHero01::StaticClass(), Target, FRotator::ZeroRotator, FActorSpawnParameters());
		if (Hero)
		{
			PC->Possess(Hero);
			Proxy->Destroy();
			Pawn = Hero;
		}
	}
	if (Pawn)
	{
		Pawn->SetActorLocation(Target, false, nullptr, ETeleportType::TeleportPhysics);
	}
	if (bDungeonWorld)
	{
		// 检查点 0 已激活：确保玩家满状态（新生成英雄默认满血满耐力）。
		if (ATrainBaseHero* Hero = Cast<ATrainBaseHero>(PC->GetPawn()))
		{
			Hero->RestoreAtCheckpoint(Pawn ? Pawn->GetActorLocation() : Target);
		}
		// 若进入时未刷荣耀快照（兜底）：读取本地档案当前值。
		if (PS->GetGlorySnapshot() == 0)
		{
			if (UTrainProfileSubsystem* LocalProfile = GetLocalProfile(this))
			{
				FTrainProfileData Loaded;
				FString Err;
				if (LocalProfile->HasProfile() && LocalProfile->GetProfileId().Equals(ProfileId))
				{
					PS->SetGlorySnapshot(LocalProfile->GetData().Glory.Current);
				}
				else if (LocalProfile->LoadProfileById(ProfileId, Loaded, Err))
				{
					PS->SetGlorySnapshot(Loaded.Glory.Current);
				}
			}
		}
	}
	UE_LOG(LogTemp, Display, TEXT("[TrainDungeon] 跨图恢复身份：档案=%s 槽位=%d 房主=%d 已恢复=%d/%d"), *ProfileId, DesiredSlot, (ProfileId == RestoreHostProfile) ? 1 : 0, RestoredPlayers, RestoreSlots.Num());

	if (ProfileId == RestoreHostProfile)
	{
		RestoreCompanionSpawn();
	}
	const int32 ExpectedPlayers = GetRestoreExpectedPlayerCount();
	if (ExpectedPlayers > 0 && RestoredPlayers >= ExpectedPlayers)
	{
		bRestoringParty = false;
		UE_LOG(LogTemp, Display, TEXT("[TrainDungeon] 跨图队伍恢复完成：%d 人（期望 %d）"), RestoredPlayers, ExpectedPlayers);
	}
	if (PC->IsLocalController() || !bDungeonWorld)
	{
		// 客户端恢复后刷新 UI/提示（WorldReady 已在客户端开始阶段调用，这里补一次状态同步）。
	}
}
