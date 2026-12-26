#include "TrainPlayerState.h"
#include "TrainAbilitySystemComponent.h"
#include "TrainAttributeSet.h"
#include "TrainDataAssets.h"
#include "TrainGameplayEffects.h"
#include "TrainGameplayTags.h"
#include "TrainGameData.h"
#include "TrainBaseHero.h"
#include "TrainPlayerController.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "Net/UnrealNetwork.h"

ATrainPlayerState::ATrainPlayerState()
{
	AbilitySystemComponent = CreateDefaultSubobject<UTrainAbilitySystemComponent>(TEXT("AbilitySystemComponent"));
	AbilitySystemComponent->SetReplicationMode(EGameplayEffectReplicationMode::Mixed);

	VitalAttributeSet = CreateDefaultSubobject<UTrainVitalAttributeSet>(TEXT("VitalAttributeSet"));
	HeroAttributeSet = CreateDefaultSubobject<UTrainHeroAttributeSet>(TEXT("HeroAttributeSet"));
	AbilitySystemComponent->AddAttributeSetSubobject(VitalAttributeSet.Get());
	AbilitySystemComponent->AddAttributeSetSubobject(HeroAttributeSet.Get());
}

void ATrainPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(ATrainPlayerState, PlayerSlot);
	DOREPLIFETIME(ATrainPlayerState, TeamId);
	DOREPLIFETIME(ATrainPlayerState, ProfileId);
	DOREPLIFETIME(ATrainPlayerState, HeroId);
	DOREPLIFETIME(ATrainPlayerState, RoleId);
	DOREPLIFETIME(ATrainPlayerState, bHostPlayer);
	DOREPLIFETIME(ATrainPlayerState, ReplicatedHealth);
	DOREPLIFETIME(ATrainPlayerState, ReplicatedMaxHealth);
	DOREPLIFETIME(ATrainPlayerState, bReplicatedAlive);
	DOREPLIFETIME(ATrainPlayerState, bReady);
	DOREPLIFETIME(ATrainPlayerState, bDowned);
	DOREPLIFETIME(ATrainPlayerState, DownedElapsed);
	DOREPLIFETIME(ATrainPlayerState, GlorySnapshot);
	DOREPLIFETIME(ATrainPlayerState, GrowthNetSnapshot);
}

void ATrainPlayerState::UpdateSessionVitals(float InHealth, float InMaxHealth, bool bInAlive)
{
	if (!HasAuthority())
	{
		return;
	}
	bool bChanged = false;
	if (!FMath::IsNearlyEqual(ReplicatedHealth, InHealth, 0.01f))
	{
		UE_LOG(LogTemp, Display, TEXT("[TrainSession] 同步生命：档案=%s 生命 %.1f→%.1f 存活=%d"), *ProfileId, ReplicatedHealth, InHealth, bInAlive ? 1 : 0);
		ReplicatedHealth = InHealth;
		bChanged = true;
	}
	if (!FMath::IsNearlyEqual(ReplicatedMaxHealth, InMaxHealth, 0.01f))
	{
		ReplicatedMaxHealth = InMaxHealth;
		bChanged = true;
	}
	if (bReplicatedAlive != bInAlive)
	{
		bReplicatedAlive = bInAlive;
		bChanged = true;
	}
	// PlayerState 默认网络更新频率低于 Pawn；生命/存活变化后强制下一次网络更新立即推送，
	// 避免客户端读到阵亡时的 0 生命（HUD/联机测试都读 ReplicatedHealth）。
	if (bChanged)
	{
		ForceNetUpdate();
	}
}

void ATrainPlayerState::SetProfileId(const FString& InProfileId)
{
	ProfileId = InProfileId;
	// S5：身份确定后立即按本机档案刷新养成快照（远端玩家由客户端上报）。
	RefreshGrowthFromLocalProfile();
}

void ATrainPlayerState::EnsureHeroAttributesInitialized(const UTrainHeroDefinition* Definition)
{
	if (!HasAuthority() || bHeroAttributesInitialized || !Definition || !AbilitySystemComponent)
	{
		return;
	}
	bHeroAttributesInitialized = true;

	AbilitySystemComponent->SetNumericAttributeBase(UTrainVitalAttributeSet::GetMaxHealthAttribute(), Definition->MaxHealth);
	// S5：成长快照的 MaxHealth Override 已生效时，初始生命按有效上限（面板 + 角色基础）满值。
	const float EffectiveMaxHealth = FMath::Max(1.f, AbilitySystemComponent->GetNumericAttribute(UTrainVitalAttributeSet::GetMaxHealthAttribute()));
	AbilitySystemComponent->SetNumericAttributeBase(UTrainVitalAttributeSet::GetHealthAttribute(), EffectiveMaxHealth);
	AbilitySystemComponent->SetNumericAttributeBase(UTrainHeroAttributeSet::GetMaxStaminaAttribute(), Definition->MaxStamina);
	AbilitySystemComponent->SetNumericAttributeBase(UTrainHeroAttributeSet::GetStaminaAttribute(), Definition->MaxStamina);
}

int32 ATrainPlayerState::GetSkillLevel(FGameplayTag AbilityTag) const
{
	if (const int32* Found = SkillLevels.Find(AbilityTag))
	{
		return FMath::Max(1, *Found);
	}
	return 1;
}

void ATrainPlayerState::SetSkillLevel(FGameplayTag AbilityTag, int32 NewLevel)
{
	if (HasAuthority())
	{
		SkillLevels.Add(AbilityTag, FMath::Max(1, NewLevel));
	}
}

void ATrainPlayerState::OnRep_GrowthSnapshot()
{
}

float ATrainPlayerState::GetGrowthAttribute(FName AttributeId, float DefaultValue) const
{
	const int32 Index = TrainGrowth::GetAttributeIndex(AttributeId);
	if (GrowthNetSnapshot.bValid && GrowthNetSnapshot.Final.IsValidIndex(Index))
	{
		return GrowthNetSnapshot.Final[Index];
	}
	return DefaultValue;
}

bool ATrainPlayerState::SetGrowthSnapshotServer(const FTrainAttributeSnapshot& Snapshot, int32 InBasicAttackLevel, int32 InQSkillLevel)
{
	if (!HasAuthority() || !AbilitySystemComponent)
	{
		return false;
	}

	const TArray<FString>& Order = TrainGrowth::GetAttributeOrder();
	TArray<float> NewFinal;
	NewFinal.SetNumZeroed(Order.Num());
	for (int32 i = 0; i < Order.Num(); ++i)
	{
		NewFinal[i] = Snapshot.Final.FindRef(Order[i]);
	}
	const bool bValid = Snapshot.bHasData;
	const int32 BasicLevel = FMath::Max(1, InBasicAttackLevel);
	const int32 QLevel = FMath::Max(1, InQSkillLevel);

	const bool bChanged = GrowthNetSnapshot.bValid != bValid
		|| !GrowthNetSnapshot.ProfileId.Equals(ProfileId, ESearchCase::IgnoreCase)
		|| GrowthNetSnapshot.Final != NewFinal
		|| GrowthNetSnapshot.BasicAttackLevel != BasicLevel
		|| GrowthNetSnapshot.QSkillLevel != QLevel
		|| GrowthNetSnapshot.GloryCurrent != Snapshot.GloryCurrent
		|| GrowthNetSnapshot.GloryHighest != Snapshot.GloryHighest;

	GrowthSnapshot = Snapshot;
	GrowthNetSnapshot.ProfileId = ProfileId;
	GrowthNetSnapshot.Final = NewFinal;
	GrowthNetSnapshot.BasicAttackLevel = BasicLevel;
	GrowthNetSnapshot.QSkillLevel = QLevel;
	GrowthNetSnapshot.GloryCurrent = Snapshot.GloryCurrent;
	GrowthNetSnapshot.GloryHighest = Snapshot.GloryHighest;
	GrowthNetSnapshot.bValid = bValid;
	SkillLevels.Add(TrainGameplayTags::Ability_BasicAttack, BasicLevel);
	SkillLevels.Add(TrainGameplayTags::Ability_QSkill, QLevel);

	if (bValid)
	{
		const float OldMax = VitalAttributeSet ? VitalAttributeSet->GetMaxHealth() : 0.f;
		const float OldHealth = VitalAttributeSet ? VitalAttributeSet->GetHealth() : 0.f;

		// 聚合 GE：移除旧应用后按新快照 Override 应用（不散写属性）
		AbilitySystemComponent->RemoveActiveGameplayEffectBySourceEffect(UTrainGrowthStatsEffect::StaticClass(), nullptr);
		FGameplayEffectContextHandle Context = AbilitySystemComponent->MakeEffectContext();
		Context.AddSourceObject(this);
		FGameplayEffectSpecHandle SpecHandle = AbilitySystemComponent->MakeOutgoingSpec(UTrainGrowthStatsEffect::StaticClass(), 1.f, Context);
		if (SpecHandle.IsValid() && SpecHandle.Data.IsValid())
		{
			for (int32 i = 0; i < Order.Num(); ++i)
			{
				SpecHandle.Data->SetSetByCallerMagnitude(FName(*Order[i]), NewFinal[i]);
			}
			AbilitySystemComponent->ApplyGameplayEffectSpecToSelf(*SpecHandle.Data.Get());
		}

		const float NewMax = VitalAttributeSet ? VitalAttributeSet->GetMaxHealth() : OldMax;
		const ATrainBaseHero* Hero = Cast<ATrainBaseHero>(GetPawn());
		const bool bAlive = !Hero || (!Hero->IsDead() && !Hero->IsDowned());
		if (bAlive && NewMax > 0.f)
		{
			// 存活时当前生命随上限增量同步（不低于 1、不超过新上限）；倒地/阵亡不改当前生命
			const float NewHealth = FMath::Clamp(OldHealth + (NewMax - OldMax), 1.f, NewMax);
			AbilitySystemComponent->SetNumericAttributeBase(UTrainVitalAttributeSet::GetHealthAttribute(), NewHealth);
		}
	}

	if (bChanged)
	{
		ForceNetUpdate();
	}
	return bChanged;
}

bool ATrainPlayerState::RefreshGrowthFromLocalProfile()
{
	if (!HasAuthority() || !AbilitySystemComponent)
	{
		return false;
	}
	UWorld* World = GetWorld();
	UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	UTrainProfileSubsystem* Profile = GI ? GI->GetSubsystem<UTrainProfileSubsystem>() : nullptr;
	if (!Profile || !Profile->HasProfile())
	{
		return false;
	}
	// 仅本机玩家读取本机档案；远端玩家由客户端上报写入。
	if (ATrainPlayerController* PC = Cast<ATrainPlayerController>(GetOwner()))
	{
		if (!PC->IsLocalController())
		{
			return false;
		}
	}
	if (ProfileId.IsEmpty() || !Profile->GetProfileId().Equals(ProfileId, ESearchCase::IgnoreCase))
	{
		return false;
	}
	UTrainGameData* GameData = UTrainGameData::Get(this);
	if (!GameData)
	{
		return false;
	}
	GameData->EnsureLoaded();
	if (!GameData->IsDataValid())
	{
		return false;
	}

	const int64 Rev = Profile->GetRevision();
	if (LastGrowthProfileRevision == Rev && LastGrowthProfileId.Equals(ProfileId, ESearchCase::IgnoreCase))
	{
		return false;
	}
	LastGrowthProfileRevision = Rev;
	LastGrowthProfileId = ProfileId;

	const FTrainProfileData& ProfileData = Profile->GetData();
	const FTrainAttributeSnapshot Snapshot = TrainGrowth::BuildSnapshot(ProfileData, GameData);
	const int32 BasicLevel = TrainGrowth::GetProfileSkillLevel(ProfileData, TEXT("BasicAttack"));
	const int32 QLevel = TrainGrowth::GetProfileSkillLevel(ProfileData, TEXT("QSkill"));
	SetGrowthSnapshotServer(Snapshot, BasicLevel, QLevel);
	if (GrowthNetSnapshot.Revision != Rev)
	{
		GrowthNetSnapshot.Revision = Rev;
		ForceNetUpdate();
	}
	UE_LOG(LogTemp, Display, TEXT("[TrainGrowth] 属性快照同步：Profile=%s 来源=本机档案 版本=%lld"), *ProfileId, Rev);
	return true;
}

bool ATrainPlayerState::BuildGrowthNetSnapshotFromProfile(const UTrainProfileSubsystem* Profile, const UTrainGameData* GameData, FTrainGrowthNetSnapshot& Out)
{
	Out = FTrainGrowthNetSnapshot();
	if (!Profile || !Profile->HasProfile() || !GameData || !GameData->IsDataValid())
	{
		return false;
	}
	const FTrainProfileData& Data = Profile->GetData();
	const FTrainAttributeSnapshot Snap = TrainGrowth::BuildSnapshot(Data, GameData);
	if (!Snap.bHasData)
	{
		return false;
	}
	const TArray<FString>& Order = TrainGrowth::GetAttributeOrder();
	Out.ProfileId = Data.ProfileId;
	Out.Final.SetNumZeroed(Order.Num());
	for (int32 i = 0; i < Order.Num(); ++i)
	{
		Out.Final[i] = Snap.Final.FindRef(Order[i]);
	}
	Out.BasicAttackLevel = TrainGrowth::GetProfileSkillLevel(Data, TEXT("BasicAttack"));
	Out.QSkillLevel = TrainGrowth::GetProfileSkillLevel(Data, TEXT("QSkill"));
	Out.GloryCurrent = Snap.GloryCurrent;
	Out.GloryHighest = Snap.GloryHighest;
	Out.Revision = Profile->GetRevision();
	Out.bValid = true;
	return true;
}

bool ATrainPlayerState::ApplyReportedGrowthSnapshotServer(const FTrainGrowthNetSnapshot& Reported)
{
	if (!HasAuthority() || !AbilitySystemComponent)
	{
		return false;
	}
	if (!Reported.bValid)
	{
		return false;
	}
	if (ProfileId.IsEmpty() || !Reported.ProfileId.Equals(ProfileId, ESearchCase::IgnoreCase))
	{
		return false;
	}
	const TArray<FString>& Order = TrainGrowth::GetAttributeOrder();
	if (Reported.Final.Num() != Order.Num())
	{
		return false;
	}
	for (const float Value : Reported.Final)
	{
		if (!FMath::IsFinite(Value) || Value < 0.f)
		{
			return false;
		}
	}
	FTrainAttributeSnapshot Snap;
	Snap.bHasData = true;
	Snap.GloryCurrent = FMath::Max(0, Reported.GloryCurrent);
	Snap.GloryHighest = FMath::Max(Snap.GloryCurrent, Reported.GloryHighest);
	for (int32 i = 0; i < Order.Num(); ++i)
	{
		Snap.Final.Add(Order[i], Reported.Final[i]);
	}
	GlorySnapshot = Snap.GloryCurrent;
	SetGrowthSnapshotServer(Snap, Reported.BasicAttackLevel, Reported.QSkillLevel);
	if (GrowthNetSnapshot.Revision != Reported.Revision)
	{
		GrowthNetSnapshot.Revision = Reported.Revision;
		ForceNetUpdate();
	}
	UE_LOG(LogTemp, Display, TEXT("[TrainGrowth] 房主应用上报快照：Profile=%s 槽位=%d 荣耀=%d/%d 普攻=%d Q=%d 版本=%lld"),
		*ProfileId, PlayerSlot, Snap.GloryCurrent, Snap.GloryHighest, Reported.BasicAttackLevel, Reported.QSkillLevel, Reported.Revision);
	return true;
}
