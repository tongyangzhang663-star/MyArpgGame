#include "TrainGameState.h"
#include "TrainAICompanion.h"
#include "TrainBaseEnemy.h"
#include "TrainGameMode.h"
#include "TrainProfile.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "Net/UnrealNetwork.h"

ATrainGameState::ATrainGameState()
{
	PrimaryActorTick.bCanEverTick = true;
}

void ATrainGameState::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (DamageNumbers.Num() > 0)
	{
		TrimDamageNumbers();
	}

	// S3 申请倒计时（服务器权威推进，复制给客户端）。
	if (HasAuthority() && Applicants.Num() > 0)
	{
		for (int32 i = Applicants.Num() - 1; i >= 0; --i)
		{
			FTrainApplicantInfo& Info = Applicants[i];
			Info.TimeRemaining = FMath::Max(0.f, Info.TimeRemaining - DeltaSeconds);
			if (Info.TimeRemaining <= 0.f)
			{
				const int32 Slot = Info.PlayerSlot;
				Applicants.RemoveAt(i);
				if (UWorld* World = GetWorld())
				{
					if (ATrainGameMode* GM = Cast<ATrainGameMode>(World->GetAuthGameMode()))
					{
						GM->RejectApplicantBySlot(Slot, true);
					}
				}
			}
		}
	}
}

void ATrainGameState::BeginPlay()
{
	Super::BeginPlay();

	if (HasAuthority())
	{
		for (TActorIterator<ATrainBaseEnemy> It(GetWorld()); It; ++It)
		{
			RegisterEnemy(*It);
		}
	}
}

void ATrainGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(ATrainGameState, LogEntries);
	DOREPLIFETIME(ATrainGameState, Enemies);
	DOREPLIFETIME(ATrainGameState, AICompanions);
	DOREPLIFETIME(ATrainGameState, SharedWorldProgress);
	DOREPLIFETIME(ATrainGameState, Applicants);
	DOREPLIFETIME(ATrainGameState, bRescueWindowEnabled);

	DOREPLIFETIME(ATrainGameState, bInDungeon);
	DOREPLIFETIME(ATrainGameState, bDungeonCleared);
	DOREPLIFETIME(ATrainGameState, DungeonTimeRemaining);
	DOREPLIFETIME(ATrainGameState, DungeonTimeLimit);
	DOREPLIFETIME(ATrainGameState, DungeonWave);
	DOREPLIFETIME(ATrainGameState, DungeonCheckpoint);
	DOREPLIFETIME(ATrainGameState, DungeonRevivesRemaining);
	DOREPLIFETIME(ATrainGameState, DungeonRevivesMax);
	DOREPLIFETIME(ATrainGameState, DungeonWaveEnemiesRemaining);
	DOREPLIFETIME(ATrainGameState, DungeonNextWaveDelay);
	DOREPLIFETIME(ATrainGameState, bDungeonSpawnWarning);
	DOREPLIFETIME(ATrainGameState, bBossActive);
	DOREPLIFETIME(ATrainGameState, BossId);
	DOREPLIFETIME(ATrainGameState, BossDisplayName);
	DOREPLIFETIME(ATrainGameState, BossHealth);
	DOREPLIFETIME(ATrainGameState, BossMaxHealth);
	DOREPLIFETIME(ATrainGameState, BossToughness);
	DOREPLIFETIME(ATrainGameState, BossMaxToughness);
	DOREPLIFETIME(ATrainGameState, BossWeakRemaining);
	DOREPLIFETIME(ATrainGameState, BossTelegraphText);
	DOREPLIFETIME(ATrainGameState, BossTelegraphSkillId);
	DOREPLIFETIME(ATrainGameState, BossTelegraphRemaining);
	DOREPLIFETIME(ATrainGameState, DungeonRequiredGlory);
	DOREPLIFETIME(ATrainGameState, DungeonId);
	DOREPLIFETIME(ATrainGameState, bChestAvailable);
	DOREPLIFETIME(ATrainGameState, bExitAvailable);
	DOREPLIFETIME(ATrainGameState, ChestOpenedProfiles);
	DOREPLIFETIME(ATrainGameState, ExitRequestProfileId);
	DOREPLIFETIME(ATrainGameState, DungeonCheckpointLocation);
	DOREPLIFETIME(ATrainGameState, DungeonChestLocation);
	DOREPLIFETIME(ATrainGameState, DungeonExitLocation);
}

void ATrainGameState::MarkChestOpened(const FString& ProfileId)
{
	if (HasAuthority() && !ProfileId.IsEmpty() && !ChestOpenedProfiles.Contains(ProfileId))
	{
		ChestOpenedProfiles.Add(ProfileId);
	}
}

bool ATrainGameState::ConsumeDungeonRevive()
{
	if (!HasAuthority() || DungeonRevivesRemaining <= 0)
	{
		return false;
	}
	--DungeonRevivesRemaining;
	UE_LOG(LogTemp, Display, TEXT("[TrainDungeon] 队伍复活次数 -1：%d/%d"), DungeonRevivesRemaining, DungeonRevivesMax);
	return true;
}

void ATrainGameState::RegisterEnemy(ATrainBaseEnemy* Enemy)
{
	if (HasAuthority() && Enemy && !Enemies.Contains(Enemy))
	{
		Enemies.Add(Enemy);
	}
}

void ATrainGameState::UnregisterEnemy(ATrainBaseEnemy* Enemy)
{
	if (HasAuthority() && Enemy)
	{
		Enemies.Remove(Enemy);
	}
}

void ATrainGameState::RegisterAICompanion(ATrainAICompanion* Companion)
{
	if (HasAuthority() && Companion && !AICompanions.Contains(Companion))
	{
		AICompanions.Add(Companion);
	}
}

void ATrainGameState::UnregisterAICompanion(ATrainAICompanion* Companion)
{
	if (HasAuthority() && Companion)
	{
		AICompanions.Remove(Companion);
	}
}

int32 ATrainGameState::GetAliveAICompanionCount() const
{
	int32 Count = 0;
	for (const ATrainAICompanion* Companion : AICompanions)
	{
		if (IsValid(Companion) && Companion->IsAlive())
		{
			++Count;
		}
	}
	return Count;
}

void ATrainGameState::InitSharedWorldProgress(const FTrainWorldProgress& InProgress)
{
	if (!HasAuthority())
	{
		return;
	}
	SharedWorldProgress = InProgress;
	SharedWorldProgress.DummyKills = FMath::Max(0, SharedWorldProgress.DummyKills);
	SharedWorldProgress.TotalDamage = FMath::Max(0, SharedWorldProgress.TotalDamage);
	SharedWorldProgress.Level = TrainWorldProgressLevelForKills(SharedWorldProgress.DummyKills);
}

void ATrainGameState::SetSharedWorldProgress(const FTrainWorldProgress& InProgress)
{
	InitSharedWorldProgress(InProgress);
	SaveSharedWorldProgressToProfile();
}

void ATrainGameState::RecordDummyDamage(float ActualDamage)
{
	if (!HasAuthority() || ActualDamage <= 0.f)
	{
		return;
	}
	// 有效伤害以整数累积（HUD 展示 · 伤害 D）。
	const int32 Add = FMath::Max(1, FMath::RoundToInt(ActualDamage));
	SharedWorldProgress.TotalDamage = FMath::Max(0, SharedWorldProgress.TotalDamage + Add);
	// 同步到房主档案内存：房主改设置/离开/退出时由档案保存统一落盘，不丢累计伤害。
	SyncSharedWorldProgressToProfile();
}

void ATrainGameState::RecordDummyKill()
{
	if (!HasAuthority())
	{
		return;
	}
	SharedWorldProgress.DummyKills = FMath::Max(0, SharedWorldProgress.DummyKills + 1);
	SharedWorldProgress.Level = TrainWorldProgressLevelForKills(SharedWorldProgress.DummyKills);
	SaveSharedWorldProgressToProfile();
}

void ATrainGameState::SyncSharedWorldProgressToProfile()
{
	if (!HasAuthority())
	{
		return;
	}
	UWorld* World = GetWorld();
	UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	UTrainProfileSubsystem* Profile = GI ? GI->GetSubsystem<UTrainProfileSubsystem>() : nullptr;
	if (!Profile || !Profile->HasProfile())
	{
		return;
	}
	// 只写房主/本地进程自己的档案；客户端进程不会执行到这里（无权）。
	Profile->GetMutableData().WorldProgress = SharedWorldProgress;
}

void ATrainGameState::SaveSharedWorldProgressToProfile()
{
	if (!HasAuthority())
	{
		return;
	}
	UWorld* World = GetWorld();
	UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	UTrainProfileSubsystem* Profile = GI ? GI->GetSubsystem<UTrainProfileSubsystem>() : nullptr;
	if (!Profile || !Profile->HasProfile())
	{
		return;
	}
	SyncSharedWorldProgressToProfile();
	FString Err;
	if (!Profile->Save(Err))
	{
		UE_LOG(LogTemp, Warning, TEXT("[TrainSession] 进度保存失败：%s"), *Err);
	}
}

void ATrainGameState::RegisterApplicant(const FString& ProfileId, int32 PlayerSlot, const FString& HeroId, const FString& RoleId, float Seconds)
{
	if (!HasAuthority())
	{
		return;
	}
	if (FTrainApplicantInfo* Existing = const_cast<FTrainApplicantInfo*>(FindApplicantBySlot(PlayerSlot)))
	{
		Existing->ProfileId = ProfileId;
		Existing->HeroId = HeroId;
		Existing->RoleId = RoleId;
		return;
	}
	FTrainApplicantInfo& Info = Applicants.AddDefaulted_GetRef();
	Info.ProfileId = ProfileId;
	Info.PlayerSlot = PlayerSlot;
	Info.HeroId = HeroId;
	Info.RoleId = RoleId;
	Info.TimeRemaining = Seconds;
	Info.TotalSeconds = Seconds;
}

void ATrainGameState::UpdateApplicantProfile(int32 PlayerSlot, const FString& ProfileId, const FString& HeroId, const FString& RoleId)
{
	if (!HasAuthority())
	{
		return;
	}
	if (FTrainApplicantInfo* Info = const_cast<FTrainApplicantInfo*>(FindApplicantBySlot(PlayerSlot)))
	{
		Info->ProfileId = ProfileId;
		if (!HeroId.IsEmpty())
		{
			Info->HeroId = HeroId;
		}
		if (!RoleId.IsEmpty())
		{
			Info->RoleId = RoleId;
		}
	}
}

void ATrainGameState::RemoveApplicantBySlot(int32 PlayerSlot)
{
	if (HasAuthority())
	{
		Applicants.RemoveAll([PlayerSlot](const FTrainApplicantInfo& Info) { return Info.PlayerSlot == PlayerSlot; });
	}
}

void ATrainGameState::RemoveApplicantByProfileId(const FString& ProfileId)
{
	if (HasAuthority())
	{
		Applicants.RemoveAll([&ProfileId](const FTrainApplicantInfo& Info) { return Info.ProfileId == ProfileId; });
	}
}

const FTrainApplicantInfo* ATrainGameState::FindApplicantByProfileId(const FString& ProfileId) const
{
	return Applicants.FindByPredicate([&ProfileId](const FTrainApplicantInfo& Info) { return Info.ProfileId == ProfileId; });
}

const FTrainApplicantInfo* ATrainGameState::FindApplicantBySlot(int32 PlayerSlot) const
{
	return Applicants.FindByPredicate([PlayerSlot](const FTrainApplicantInfo& Info) { return Info.PlayerSlot == PlayerSlot; });
}

void ATrainGameState::AddLog(const FString& Text, const FLinearColor& Color)
{
	// 只在服务器追加，客户端通过复制 LogEntries 获得同一份最近 5 条日志，
	// 避免"复制 + Multicast"两条路径造成客户端日志重复。
	if (!HasAuthority())
	{
		return;
	}

	FTrainLogEntry& Entry = LogEntries.AddDefaulted_GetRef();
	Entry.Text = Text;
	Entry.Color = Color;
	Entry.TimeSeconds = GetWorld()->GetTimeSeconds();
	while (LogEntries.Num() > 5)
	{
		LogEntries.RemoveAt(0);
	}
}

void ATrainGameState::AddDamageNumber(const FVector& WorldLocation, int32 Amount, int32 Kind)
{
	if (HasAuthority())
	{
		MulticastDamageNumber(WorldLocation, Amount, Kind);
	}
}

void ATrainGameState::MulticastDamageNumber_Implementation(const FVector& WorldLocation, int32 Amount, int32 Kind)
{
	FTrainDamageNumberEntry& Entry = DamageNumbers.AddDefaulted_GetRef();
	Entry.WorldLocation = WorldLocation;
	Entry.Amount = Amount;
	Entry.Kind = Kind;
	Entry.SpawnTime = GetWorld()->GetTimeSeconds();
	Entry.Lifetime = 0.9f;
	TrimDamageNumbers();
}

void ATrainGameState::TrimDamageNumbers()
{
	const float Now = GetWorld()->GetTimeSeconds();
	DamageNumbers.RemoveAll([Now](const FTrainDamageNumberEntry& Entry)
	{
		return Now - Entry.SpawnTime > Entry.Lifetime;
	});
}
