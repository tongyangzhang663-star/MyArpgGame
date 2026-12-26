#include "TrainAICompanion.h"
#include "AbilitySystemComponent.h"
#include "Components/StaticMeshComponent.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameStateBase.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/CommandLine.h"
#include "Net/UnrealNetwork.h"
#include "TrainAIController.h"
#include "TrainAbilitySystemComponent.h"
#include "TrainAttributeSet.h"
#include "TrainBaseHero.h"
#include "TrainCombatLibrary.h"
#include "TrainDataAssets.h"
#include "TrainBaseEnemy.h"
#include "TrainDummy.h"
#include "TrainGameData.h"
#include "TrainGameplayTags.h"
#include "TrainGameState.h"
#include "TrainPlayerState.h"
#include "TrainTableRows.h"

namespace
{
	constexpr float TrainAIRescueWindowSeconds = 8.f;
	constexpr float TrainAIAttackSlack = 20.f;
	/** S4 副本内 AI 主动参战：目标在 AI 或主人 1100cm 内即接近并攻击（不跨房间乱跑）。 */
	constexpr float TrainAIDungeonEngageRange = 1100.f;
	/** 主人离 AI 超过该距离时放弃追击并回到主人身边（跟队优先）。 */
	constexpr float TrainAIDungeonLeashRange = 1800.f;

	bool IsShadowJoinEnabledFlag()
	{
		return !FParse::Param(FCommandLine::Get(), TEXT("TrainNoShadowJoin"));
	}
}

ATrainAICompanion::ATrainAICompanion()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetReplicateMovement(true);
	TeamId = 0;

	AbilitySystemComponent = CreateDefaultSubobject<UTrainAbilitySystemComponent>(TEXT("AbilitySystemComponent"));
	AbilitySystemComponent->SetIsReplicated(true);
	AbilitySystemComponent->SetReplicationMode(EGameplayEffectReplicationMode::Minimal);

	AttributeSet = CreateDefaultSubobject<UTrainVitalAttributeSet>(TEXT("AttributeSet"));

	// AI 队友必须拥有控制器，服务器上才是“本地控制”角色，CharacterMovement 才会消费 AddMovementInput；
	// 没有控制器时只能原地攻击、无法移动/跟随（副本里尤其明显）。
	AIControllerClass = ATrainAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
}

void ATrainAICompanion::InitCompanion(FName InCompanionId)
{
	CompanionId = InCompanionId.ToString();
}

const FTrainCompanionRow* ATrainAICompanion::GetCompanionRow() const
{
	if (UTrainGameData* Data = UTrainGameData::Get(this))
	{
		Data->EnsureLoaded();
		return Data->FindCompanion(FName(*CompanionId));
	}
	return nullptr;
}

FString ATrainAICompanion::GetCompanionDisplayName() const
{
	if (const FTrainCompanionRow* Row = GetCompanionRow())
	{
		return Row->DisplayName.ToString();
	}
	return CompanionId;
}

FString ATrainAICompanion::GetCompanionHeroId() const
{
	if (const FTrainCompanionRow* Row = GetCompanionRow())
	{
		return Row->HeroDefinitionId;
	}
	return TEXT("Hero01");
}

FString ATrainAICompanion::GetStateText() const
{
	switch (CompanionState)
	{
	case ETrainAICompanionState::Following: return TEXT("跟随");
	case ETrainAICompanionState::Attacking: return TEXT("战斗");
	case ETrainAICompanionState::RevivingPlayer: return TEXT("复活读条");
	case ETrainAICompanionState::Dead:
		return RespawnCountdown > 0.f
			? FString::Printf(TEXT("重生 %.1fs"), RespawnCountdown)
			: TEXT("阵亡");
	case ETrainAICompanionState::Downed:
		return FString::Printf(TEXT("倒地 %.1fs"), DownedElapsed);
	default: return TEXT("跟随");
	}
}

void ATrainAICompanion::BeginPlay()
{
	Super::BeginPlay();
	InitialSpawnLocation = GetActorLocation();
	BuildAbilitySystem();

	if (UStaticMeshComponent* BodyMesh = PlaceholderMesh)
	{
		if (UMaterialInterface* BaseMat = BodyMesh->GetMaterial(0))
		{
			if (UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(BaseMat, this))
			{
				MID->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.10f, 0.40f, 0.95f, 1.f));
				BodyMesh->SetMaterial(0, MID);
			}
		}
	}
}

void ATrainAICompanion::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (ATrainGameState* GS = GetWorld() ? GetWorld()->GetGameState<ATrainGameState>() : nullptr)
	{
		GS->UnregisterAICompanion(this);
	}
	Super::EndPlay(EndPlayReason);
}

void ATrainAICompanion::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ATrainAICompanion, CompanionState);
	DOREPLIFETIME(ATrainAICompanion, CompanionId);
	DOREPLIFETIME(ATrainAICompanion, ReviveChannelRemaining);
	DOREPLIFETIME(ATrainAICompanion, ReviveChannelTotal);
	DOREPLIFETIME(ATrainAICompanion, ReviveTargetSlot);
	DOREPLIFETIME(ATrainAICompanion, ReviveWindowRemaining);
	DOREPLIFETIME(ATrainAICompanion, RespawnCountdown);
	DOREPLIFETIME(ATrainAICompanion, DownedElapsed);
}

UAbilitySystemComponent* ATrainAICompanion::GetAbilitySystemComponent() const
{
	return AbilitySystemComponent;
}

void ATrainAICompanion::BuildAbilitySystem()
{
	if (!AbilitySystemComponent)
	{
		return;
	}
	if (AttributeSet && !AbilitySystemComponent->GetSet<UTrainVitalAttributeSet>())
	{
		AbilitySystemComponent->AddAttributeSetSubobject(AttributeSet.Get());
	}
	AbilitySystemComponent->InitAbilityActorInfo(this, this);

	if (HasAuthority())
	{
		const FTrainCompanionRow* Row = GetCompanionRow();
		const UTrainGameData* Data = UTrainGameData::Get(this);
		const UTrainHeroDefinition* Def = Row && Data ? Data->GetHeroDefinition(FName(*Row->HeroDefinitionId)) : nullptr;
		const float MaxHealth = Def ? Def->MaxHealth : 1000.f;
		AbilitySystemComponent->SetNumericAttributeBase(UTrainVitalAttributeSet::GetMaxHealthAttribute(), MaxHealth);
		AbilitySystemComponent->SetNumericAttributeBase(UTrainVitalAttributeSet::GetHealthAttribute(), MaxHealth);
		if (UCharacterMovementComponent* Move = GetCharacterMovement())
		{
			Move->MaxWalkSpeed = Def && Def->MoveSpeed > 0.f ? Def->MoveSpeed : 500.f;
		}
	}
}

void ATrainAICompanion::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (HasAuthority())
	{
		TickServer(DeltaSeconds);
	}
}

void ATrainAICompanion::HandleDeath()
{
	if (!HasAuthority() || IsDead())
	{
		return;
	}
	SetDead(true);
	ReviveChannelRemaining = 0.f;
	ReviveChannelTotal = 0.f;
	ReviveTargetSlot = -1;
	ReviveChannelElapsed = 0.0;
	BasicAttackCooldown = 0.f;

	if (AbilitySystemComponent)
	{
		AbilitySystemComponent->CancelAllAbilities();
	}
	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->StopMovementImmediately();
	}
	ATrainGameState* GS = GetWorld() ? GetWorld()->GetGameState<ATrainGameState>() : nullptr;
	const bool bDungeonDowned = GS && GS->IsInDungeon() && !GS->IsDungeonCleared();
	if (bDungeonDowned)
	{
		// S4：副本内与玩家一致进入倒地状态（不自动重生；15s 保护后队友可按住 F 救援，消耗 1 次共享复活）。
		CompanionState = ETrainAICompanionState::Downed;
		DownedStartTime = GetWorld()->GetTimeSeconds();
		DownedElapsed = 0.f;
		ReviveWindowRemaining = 0.f;
		RespawnCountdown = 0.f;
		GS->AddLog(FString::Printf(TEXT("AI 队友 %s 倒地（等待队友按住 F 救援）"), *GetCompanionDisplayName()), FLinearColor(0.95f, 0.45f, 0.3f));
		UE_LOG(LogTemp, Display, TEXT("[TrainDungeon] AI 队友倒地：%s"), *GetCompanionDisplayName());
	}
	else
	{
		CompanionState = ETrainAICompanionState::Dead;
		DownedStartTime = -1.0;
		DownedElapsed = 0.f;
		ReviveWindowRemaining = TrainAIRescueWindowSeconds;
		RespawnCountdown = 0.f;
		if (GS)
		{
			GS->AddLog(FString::Printf(TEXT("AI 队友 %s 阵亡"), *GetCompanionDisplayName()), FLinearColor(0.95f, 0.45f, 0.3f));
		}
	}
}

float ATrainAICompanion::GetDownedRemaining() const
{
	if (!IsDowned())
	{
		return 0.f;
	}
	float Delay = 15.f;
	if (UTrainGameData* Data = UTrainGameData::Get(this))
	{
		Data->EnsureLoaded();
		if (const FTrainDungeonRow* Row = Data->FindDungeon(TEXT("Dungeon_S4")))
		{
			Delay = FMath::Max(0.1f, Row->ReviveDelaySeconds);
		}
	}
	return FMath::Max(0.f, Delay - DownedElapsed);
}

bool ATrainAICompanion::IsPlayerReviveAvailable() const
{
	if (!IsDead())
	{
		return false;
	}
	const ATrainGameState* GS = GetWorld() ? GetWorld()->GetGameState<ATrainGameState>() : nullptr;
	if (GS && GS->IsInDungeon() && !GS->IsDungeonCleared())
	{
		return IsDowned() && GetDownedRemaining() <= 0.f;
	}
	return RespawnCountdown <= 0.f && ReviveWindowRemaining > 0.f;
}

void ATrainAICompanion::ReviveInDungeon()
{
	if (!HasAuthority() || !IsDead())
	{
		return;
	}
	const float MaxHealth = AttributeSet ? AttributeSet->GetMaxHealth() : 1000.f;
	ReviveWithHealth(MaxHealth);
	if (ATrainGameState* GS = GetWorld() ? GetWorld()->GetGameState<ATrainGameState>() : nullptr)
	{
		GS->AddLog(FString::Printf(TEXT("AI 队友 %s 已被队友救起"), *GetCompanionDisplayName()), FLinearColor(0.35f, 0.85f, 0.35f));
	}
	UE_LOG(LogTemp, Display, TEXT("[TrainDungeon] AI 队友复活：%s 满血"), *GetCompanionDisplayName());
}

void ATrainAICompanion::ReviveWithHealth(float HealthAmount)
{
	if (!HasAuthority())
	{
		return;
	}
	const float MaxHealth = AttributeSet ? AttributeSet->GetMaxHealth() : 1000.f;
	if (AbilitySystemComponent)
	{
		AbilitySystemComponent->SetNumericAttributeBase(UTrainVitalAttributeSet::GetHealthAttribute(), FMath::Clamp(HealthAmount, 1.f, FMath::Max(1.f, MaxHealth)));
	}
	SetDead(false);
	CompanionState = ETrainAICompanionState::Following;
	ReviveWindowRemaining = 0.f;
	RespawnCountdown = 0.f;
	DownedElapsed = 0.f;
	DownedStartTime = -1.0;
	ReviveChannelRemaining = 0.f;
	ReviveChannelTotal = 0.f;
	ReviveTargetSlot = -1;
	ReviveChannelElapsed = 0.0;
	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->SetMovementMode(MOVE_Walking);
	}
}

void ATrainAICompanion::CompleteReviveFromPlayer()
{
	if (!HasAuthority() || !IsDead())
	{
		return;
	}
	const FTrainCompanionRow* Row = GetCompanionRow();
	const float MaxHealth = AttributeSet ? AttributeSet->GetMaxHealth() : 1000.f;
	const float Percent = Row ? FMath::Clamp(Row->ReviveHealthPercent / 100.f, 0.f, 1.f) : 0.5f;
	ReviveWithHealth(FMath::Max(1.f, MaxHealth * Percent));
	if (ATrainGameState* GS = GetWorld() ? GetWorld()->GetGameState<ATrainGameState>() : nullptr)
	{
		GS->AddLog(FString::Printf(TEXT("AI 队友 %s 已被复活"), *GetCompanionDisplayName()), FLinearColor(0.35f, 0.85f, 0.35f));
	}
}

void ATrainAICompanion::RespawnNearMaster()
{
	ATrainBaseHero* Master = FindMasterHero();
	FVector Location = InitialSpawnLocation;
	if (Master)
	{
		// 房主附近 300cm 内（用一个固定偏移，保证落地在 300cm 内）。
		Location = Master->GetActorLocation() + FVector(150.f, 150.f, 0.f);
		Location.Z = Master->GetActorLocation().Z;
	}
	SetActorLocationAndRotation(Location, FRotator::ZeroRotator, false, nullptr, ETeleportType::TeleportPhysics);
	const float MaxHealth = AttributeSet ? AttributeSet->GetMaxHealth() : 1000.f;
	ReviveWithHealth(MaxHealth);
	InitialSpawnLocation = Location;
	if (ATrainGameState* GS = GetWorld() ? GetWorld()->GetGameState<ATrainGameState>() : nullptr)
	{
		GS->AddLog(FString::Printf(TEXT("AI 队友 %s 已在房主附近重生"), *GetCompanionDisplayName()), FLinearColor(0.35f, 0.85f, 0.35f));
	}
}

ATrainBaseHero* ATrainAICompanion::FindMasterHero() const
{
	ATrainBaseHero* Best = nullptr;
	float BestDistSq = TNumericLimits<float>::Max();
	if (const UWorld* World = GetWorld())
	{
		if (const AGameStateBase* GS = World->GetGameState())
		{
			for (APlayerState* PSBase : GS->PlayerArray)
			{
				const ATrainPlayerState* PS = Cast<ATrainPlayerState>(PSBase);
				if (!PS)
				{
					continue;
				}
				ATrainBaseHero* Hero = PS->GetPawn() ? Cast<ATrainBaseHero>(PS->GetPawn()) : nullptr;
				if (!Hero || !Hero->IsAlive())
				{
					continue;
				}
				if (PS->IsHostPlayer())
				{
					return Hero;
				}
				const float DistSq = FVector::DistSquared(GetActorLocation(), Hero->GetActorLocation());
				if (DistSq < BestDistSq)
				{
					BestDistSq = DistSq;
					Best = Hero;
				}
			}
		}
	}
	return Best;
}

ATrainDummy* ATrainAICompanion::FindNearestDummy() const
{
	ATrainDummy* Best = nullptr;
	float BestDistSq = TNumericLimits<float>::Max();
	if (ATrainGameState* GS = GetWorld() ? GetWorld()->GetGameState<ATrainGameState>() : nullptr)
	{
		for (ATrainBaseEnemy* Enemy : GS->GetEnemies())
		{
			ATrainDummy* Dummy = Cast<ATrainDummy>(Enemy);
			if (!IsValid(Dummy) || !Dummy->IsAlive())
			{
				continue;
			}
			const float DistSq = FVector::DistSquared2D(GetActorLocation(), Dummy->GetActorLocation());
			if (DistSq < BestDistSq)
			{
				BestDistSq = DistSq;
				Best = Dummy;
			}
		}
	}
	return Best;
}

ATrainBaseEnemy* ATrainAICompanion::FindNearestDungeonEnemy() const
{
	ATrainBaseEnemy* Best = nullptr;
	float BestDistSq = TNumericLimits<float>::Max();
	if (ATrainGameState* GS = GetWorld() ? GetWorld()->GetGameState<ATrainGameState>() : nullptr)
	{
		for (ATrainBaseEnemy* Enemy : GS->GetEnemies())
		{
			if (!IsValid(Enemy) || !Enemy->IsAlive() || Cast<ATrainDummy>(Enemy))
			{
				continue;
			}
			const float DistSq = FVector::DistSquared2D(GetActorLocation(), Enemy->GetActorLocation());
			if (DistSq < BestDistSq)
			{
				BestDistSq = DistSq;
				Best = Enemy;
			}
		}
	}
	return Best;
}

ATrainBaseHero* ATrainAICompanion::FindDeadHeroInRange() const
{
	const FTrainCompanionRow* Row = GetCompanionRow();
	const float Range = Row ? Row->ReviveRange : 350.f;
	ATrainBaseHero* Best = nullptr;
	float BestDistSq = Range * Range;
	if (const UWorld* World = GetWorld())
	{
		if (const AGameStateBase* GS = World->GetGameState())
		{
			for (APlayerState* PSBase : GS->PlayerArray)
			{
				const ATrainPlayerState* PS = Cast<ATrainPlayerState>(PSBase);
				if (!PS || PS->IsReplicatedAlive())
				{
					continue;
				}
				ATrainBaseHero* Hero = PS->GetPawn() ? Cast<ATrainBaseHero>(PS->GetPawn()) : nullptr;
				if (!Hero || Hero->IsAlive())
				{
					continue;
				}
				const float DistSq = FVector::DistSquared2D(GetActorLocation(), Hero->GetActorLocation());
				if (DistSq <= BestDistSq)
				{
					BestDistSq = DistSq;
					Best = Hero;
				}
			}
		}
	}
	return Best;
}

void ATrainAICompanion::StartReviveChannel(ATrainBaseHero* Target)
{
	const FTrainCompanionRow* Row = GetCompanionRow();
	if (!Target || !Row)
	{
		return;
	}
	ReviveChannelElapsed = 0.0;
	ReviveChannelTotal = FMath::Max(0.1f, Row->ReviveChannelSeconds);
	ReviveChannelRemaining = ReviveChannelTotal;
	ReviveTargetSlot = Target->GetPlayerState<ATrainPlayerState>() ? Target->GetPlayerState<ATrainPlayerState>()->GetPlayerSlot() : -1;
	CompanionState = ETrainAICompanionState::RevivingPlayer;
	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->StopMovementImmediately();
	}
	if (ATrainGameState* GS = GetWorld() ? GetWorld()->GetGameState<ATrainGameState>() : nullptr)
	{
		GS->AddLog(FString::Printf(TEXT("AI 队友 %s 正在复活 玩家"), *GetCompanionDisplayName()), FLinearColor(0.35f, 0.85f, 0.35f));
	}
}

void ATrainAICompanion::TickReviveChannel(float DeltaSeconds)
{
	const FTrainCompanionRow* Row = GetCompanionRow();
	const float Range = Row ? Row->ReviveRange : 350.f;
	ATrainBaseHero* Target = nullptr;
	if (ATrainGameState* GS = GetWorld() ? GetWorld()->GetGameState<ATrainGameState>() : nullptr)
	{
		for (APlayerState* PSBase : GS->PlayerArray)
		{
			ATrainPlayerState* PS = Cast<ATrainPlayerState>(PSBase);
			if (PS && PS->GetPlayerSlot() == ReviveTargetSlot)
			{
				Target = PS->GetPawn() ? Cast<ATrainBaseHero>(PS->GetPawn()) : nullptr;
				break;
			}
		}
	}

	if (!Target || Target->IsAlive() || FVector::Dist2D(Target->GetActorLocation(), GetActorLocation()) > Range)
	{
		// 目标已复活/离开范围：取消读条。
		ReviveChannelElapsed = 0.0;
		ReviveChannelRemaining = 0.f;
		ReviveChannelTotal = 0.f;
		ReviveTargetSlot = -1;
		CompanionState = ETrainAICompanionState::Following;
		return;
	}

	ReviveChannelElapsed += DeltaSeconds;
	ReviveChannelRemaining = FMath::Max(0.f, ReviveChannelTotal - static_cast<float>(ReviveChannelElapsed));
	if (ReviveChannelElapsed >= ReviveChannelTotal)
	{
		const float Percent = Row ? FMath::Clamp(Row->ReviveHealthPercent / 100.f, 0.f, 1.f) : 0.5f;
		Target->ReviveWithHealthFraction(Percent);
		if (ATrainGameState* GS = GetWorld() ? GetWorld()->GetGameState<ATrainGameState>() : nullptr)
		{
			GS->AddLog(FString::Printf(TEXT("玩家 已被 AI 队友 %s 复活"), *GetCompanionDisplayName()), FLinearColor(0.35f, 0.85f, 0.35f));
		}
		ReviveChannelElapsed = 0.0;
		ReviveChannelRemaining = 0.f;
		ReviveChannelTotal = 0.f;
		ReviveTargetSlot = -1;
		CompanionState = ETrainAICompanionState::Following;
	}
}

void ATrainAICompanion::TickServer(float DeltaSeconds)
{
	const FTrainCompanionRow* Row = GetCompanionRow();
	if (!Row)
	{
		return;
	}

	BasicAttackCooldown = FMath::Max(0.f, BasicAttackCooldown - DeltaSeconds);
	QCooldown = FMath::Max(0.f, QCooldown - DeltaSeconds);

	if (IsDead())
	{
		if (ReviveChannelRemaining > 0.f || ReviveChannelTotal > 0.f)
		{
			ReviveChannelRemaining = 0.f;
			ReviveChannelTotal = 0.f;
			ReviveTargetSlot = -1;
		}
		if (CompanionState == ETrainAICompanionState::Downed)
		{
			// S4 副本倒地：不自动重生，保持倒地直到队友按住 F 救起或检查点/团灭恢复。
			DownedElapsed = DownedStartTime > 0.0 && GetWorld()
				? FMath::Max(0.f, static_cast<float>(GetWorld()->GetTimeSeconds() - DownedStartTime))
				: DownedElapsed;
			return;
		}
		if (ReviveWindowRemaining > 0.f)
		{
			ReviveWindowRemaining = FMath::Max(0.f, ReviveWindowRemaining - DeltaSeconds);
			if (ReviveWindowRemaining <= 0.f && RespawnCountdown <= 0.f)
			{
				RespawnCountdown = FMath::Max(0.1f, Row->RespawnDelay);
			}
		}
		else if (RespawnCountdown > 0.f)
		{
			RespawnCountdown = FMath::Max(0.f, RespawnCountdown - DeltaSeconds);
			if (RespawnCountdown <= 0.f)
			{
				RespawnNearMaster();
			}
		}
		return;
	}

	ATrainGameState* GS = GetWorld() ? GetWorld()->GetGameState<ATrainGameState>() : nullptr;
	const bool bInDungeon = GS && GS->IsInDungeon();

	// 阵营/档案保护：AI 不是英雄、不注册为敌人；只通过 CombatLibrary 对假人/副本敌人造成伤害。
	if (CompanionState == ETrainAICompanionState::RevivingPlayer)
	{
		if (bInDungeon)
		{
			// S4：副本内关闭 AI 自动救援真人（真人走倒地自救/队友按住 F 救援）。
			ReviveChannelElapsed = 0.0;
			ReviveChannelRemaining = 0.f;
			ReviveChannelTotal = 0.f;
			ReviveTargetSlot = -1;
			CompanionState = ETrainAICompanionState::Following;
		}
		else
		{
			TickReviveChannel(DeltaSeconds);
			return;
		}
	}

	// 优先复活范围内的阵亡真人（仅大世界；副本内关闭 AI 自动救援真人）。
	if (!bInDungeon)
	{
		if (ATrainBaseHero* DeadHero = FindDeadHeroInRange())
		{
			StartReviveChannel(DeadHero);
			return;
		}
	}

	const float AttackRange = Row->AttackRange;
	ATrainBaseEnemy* Target = bInDungeon ? FindNearestDungeonEnemy() : FindNearestDummy();
	ATrainBaseHero* Master = FindMasterHero();
	const float TargetDist = Target ? FVector::Dist2D(GetActorLocation(), Target->GetActorLocation()) : TNumericLimits<float>::Max();
	const float StopRange = AttackRange + TrainAIAttackSlack;

	// S4 副本内：AI 主动参战（靠近并攻击小怪/Boss），而不是只在敌人恰好贴脸时才出手；
	// 主人离得太远时放弃追击先跟队，避免 AI 被留在战斗房间或跨房间乱跑。
	bool bEngage = false;
	if (bInDungeon)
	{
		if (Target)
		{
			const float MasterDist = Master ? FVector::Dist2D(GetActorLocation(), Master->GetActorLocation()) : 0.f;
			const float MasterToTarget = Master ? FVector::Dist2D(Master->GetActorLocation(), Target->GetActorLocation()) : TNumericLimits<float>::Max();
			bEngage = MasterDist <= TrainAIDungeonLeashRange
				&& (TargetDist <= TrainAIDungeonEngageRange || MasterToTarget <= TrainAIDungeonEngageRange);
		}
	}
	else
	{
		bEngage = Target != nullptr && TargetDist <= StopRange;
	}

	if (bEngage && Target)
	{
		CompanionState = ETrainAICompanionState::Attacking;
		FVector Dir = Target->GetActorLocation() - GetActorLocation();
		Dir.Z = 0.f;
		if (TargetDist > StopRange)
		{
			// 副本内主动接近目标；大世界（bEngage 只在射程内成立）不会走到这里。
			if (!Dir.IsNearlyZero())
			{
				Dir.Normalize();
				AddMovementInput(Dir, 1.f);
				SetActorRotation(Dir.Rotation());
			}
			return;
		}
		if (UCharacterMovementComponent* Move = GetCharacterMovement())
		{
			Move->StopMovementImmediately();
		}
		if (!Dir.IsNearlyZero())
		{
			SetActorRotation(Dir.Rotation());
		}

		UTrainAbilitySystemComponent* ASC = GetTrainASC();
		if (!ASC)
		{
			return;
		}
		const UTrainGameData* Data = UTrainGameData::Get(this);
		if (BasicAttackCooldown <= 0.f)
		{
			const FTrainSkillRow* BasicRow = Data ? Data->FindSkill(FName(*Row->BasicAttackSkillId)) : nullptr;
			const float Amount = BasicRow ? BasicRow->Damage : 0.f;
			if (Amount > 0.f)
			{
				UTrainCombatLibrary::ApplyDamage(ASC, Target->GetTrainASC(), Amount, TrainGameplayTags::Damage_Hero_Basic);
				BasicAttackCooldown = FMath::Max(0.05f, Row->AttackInterval);
			}
		}
		if (QCooldown <= 0.f)
		{
			const FTrainSkillRow* QRow = Data ? Data->FindSkill(FName(*Row->SkillSkillId)) : nullptr;
			const float Amount = QRow ? QRow->Damage : 0.f;
			if (Amount > 0.f)
			{
				UTrainCombatLibrary::ApplyDamage(ASC, Target->GetTrainASC(), Amount, TrainGameplayTags::Damage_Hero_Q);
				QCooldown = QRow ? FMath::Max(0.1f, QRow->CooldownSeconds) : 6.f;
			}
		}
		return;
	}

	// 跟随主人：超出 FollowDistance 直线靠近（MaxWalkSpeed 由英雄定义，默认 500）。
	CompanionState = ETrainAICompanionState::Following;
	if (Master)
	{
		const FVector ToMaster = Master->GetActorLocation() - GetActorLocation();
		const float Dist2D = ToMaster.Size2D();
		if (Dist2D > Row->FollowDistance)
		{
			FVector Dir = ToMaster;
			Dir.Z = 0.f;
			if (!Dir.IsNearlyZero())
			{
				Dir.Normalize();
				AddMovementInput(Dir, 1.f);
			}
		}
		else if (UCharacterMovementComponent* Move = GetCharacterMovement())
		{
			Move->StopMovementImmediately();
		}
	}
}
