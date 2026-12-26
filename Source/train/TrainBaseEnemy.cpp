#include "TrainBaseEnemy.h"
#include "AbilitySystemComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Net/UnrealNetwork.h"
#include "TrainAbilityComponent.h"
#include "TrainAbilitySystemComponent.h"
#include "TrainAIController.h"
#include "TrainAttributeSet.h"
#include "TrainDataAssets.h"
#include "TrainGameData.h"
#include "TrainGameState.h"
#include "TrainGameMode.h"
#include "TrainEnemies.h"
#include "TrainBaseHero.h"
#include "TrainPlayerState.h"
#include "Components/StaticMeshComponent.h"

ATrainBaseEnemy::ATrainBaseEnemy()
{
	PrimaryActorTick.bCanEverTick = true;

	AbilitySystemComponent = CreateDefaultSubobject<UTrainAbilitySystemComponent>(TEXT("AbilitySystemComponent"));
	AbilitySystemComponent->SetIsReplicated(true);
	AbilitySystemComponent->SetReplicationMode(EGameplayEffectReplicationMode::Minimal);

	AttributeSet = CreateDefaultSubobject<UTrainVitalAttributeSet>(TEXT("AttributeSet"));

	AbilityComponent = CreateDefaultSubobject<UTrainAbilityComponent>(TEXT("AbilityComponent"));

	EnemyDefinitionClass = UTrainMobDefinition::StaticClass();

	// 敌人默认由 AI 控制器占用（训练假人没有具体行为，保持原地）。
	AIControllerClass = ATrainAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

	TeamId = 1;
}

void ATrainBaseEnemy::BeginPlay()
{
	Super::BeginPlay();

	BuildAbilitySystem();

	if (ATrainGameState* GS = GetWorld() ? GetWorld()->GetGameState<ATrainGameState>() : nullptr)
	{
		GS->RegisterEnemy(this);
	}
}

void ATrainBaseEnemy::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (ATrainGameState* GS = GetWorld() ? GetWorld()->GetGameState<ATrainGameState>() : nullptr)
	{
		GS->UnregisterEnemy(this);
	}

	Super::EndPlay(EndPlayReason);
}

void ATrainBaseEnemy::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(ATrainBaseEnemy, bWindingUp);
	DOREPLIFETIME(ATrainBaseEnemy, WindupRemaining);
	DOREPLIFETIME(ATrainBaseEnemy, ResetRemaining);
}

void ATrainBaseEnemy::BuildAbilitySystem()
{
	if (!AbilitySystemComponent)
	{
		return;
	}

	if (!AttributeSet)
	{
		AttributeSet = NewObject<UTrainVitalAttributeSet>(this, TEXT("VitalAttributeSetRuntime"));
	}

	// 客户端也需要注册属性集子对象，才能接收服务器复制的属性值。
	if (!AbilitySystemComponent->GetSet<UTrainVitalAttributeSet>())
	{
		AbilitySystemComponent->AddAttributeSetSubobject(AttributeSet.Get());
	}

	AbilitySystemComponent->InitAbilityActorInfo(this, this);

	if (HasAuthority())
	{
		const UTrainEnemyDefinition* Def = GetEnemyDefinition();
		const float MaxHealth = Def ? Def->MaxHealth : 0.f;
		TeamId = Def ? Def->TeamId : 1;
		AbilitySystemComponent->SetNumericAttributeBase(UTrainVitalAttributeSet::GetMaxHealthAttribute(), MaxHealth);
		AbilitySystemComponent->SetNumericAttributeBase(UTrainVitalAttributeSet::GetHealthAttribute(), MaxHealth);
	}
}

UAbilitySystemComponent* ATrainBaseEnemy::GetAbilitySystemComponent() const
{
	return AbilitySystemComponent;
}

UTrainAbilityComponent* ATrainBaseEnemy::GetAbilityComponent() const
{
	return AbilityComponent;
}

const UTrainEnemyDefinition* ATrainBaseEnemy::GetEnemyDefinition() const
{
	const UTrainEnemyDefinition* CDO = EnemyDefinitionClass ? GetDefault<UTrainEnemyDefinition>(EnemyDefinitionClass) : nullptr;
	if (!CDO)
	{
		return nullptr;
	}
	const FName LookupId = EnemyIdOverride.IsNone() ? CDO->EnemyId : EnemyIdOverride;
	if (UTrainGameData* Data = UTrainGameData::Get(this))
	{
		Data->EnsureLoaded();
		if (UTrainEnemyDefinition* Def = Data->GetEnemyDefinition(LookupId))
		{
			return Def;
		}
	}
	return CDO;
}

FText ATrainBaseEnemy::GetEnemyDisplayName() const
{
	if (const UTrainEnemyDefinition* Def = GetEnemyDefinition())
	{
		return Def->DisplayName;
	}
	return FText::GetEmpty();
}

FName ATrainBaseEnemy::GetEnemyDefinitionId() const
{
	if (!EnemyIdOverride.IsNone())
	{
		return EnemyIdOverride;
	}
	const UTrainEnemyDefinition* CDO = EnemyDefinitionClass ? GetDefault<UTrainEnemyDefinition>(EnemyDefinitionClass) : nullptr;
	return CDO ? CDO->EnemyId : NAME_None;
}

float ATrainBaseEnemy::GetRespawnDelaySeconds() const
{
	const UTrainEnemyDefinition* Def = GetEnemyDefinition();
	return Def ? Def->ResetDelay : 0.f;
}

ATrainBaseHero* ATrainBaseEnemy::FindNearestAliveHero(float MaxRange, bool bChooseChargingTarget) const
{
	ATrainBaseHero* Best = nullptr;
	float BestDistSq = MaxRange > 0.f ? MaxRange * MaxRange : TNumericLimits<float>::Max();
	const UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}
	const ATrainGameState* GS = World->GetGameState<ATrainGameState>();
	if (!GS)
	{
		return nullptr;
	}
	for (APlayerState* PSBase : GS->PlayerArray)
	{
		const ATrainPlayerState* PS = Cast<ATrainPlayerState>(PSBase);
		if (!PS || PS->IsDowned())
		{
			continue;
		}
		const ATrainBaseHero* Hero = PS->GetPawn() ? Cast<ATrainBaseHero>(PS->GetPawn()) : nullptr;
		if (!Hero || Hero->IsDead())
		{
			continue;
		}
		const float DistSq = FVector::DistSquared2D(GetActorLocation(), Hero->GetActorLocation());
		if (DistSq <= BestDistSq)
		{
			BestDistSq = DistSq;
			Best = const_cast<ATrainBaseHero*>(Hero);
		}
	}
	return Best;
}

float ATrainBaseEnemy::GetHealthValue() const
{
	if (const UTrainVitalAttributeSet* Vital = GetVitalAttributeSet())
	{
		return Vital->GetHealth();
	}
	return AttributeSet ? AttributeSet->GetHealth() : 0.f;
}

float ATrainBaseEnemy::GetMaxHealthValue() const
{
	if (const UTrainVitalAttributeSet* Vital = GetVitalAttributeSet())
	{
		return Vital->GetMaxHealth();
	}
	return AttributeSet ? AttributeSet->GetMaxHealth() : 0.f;
}

void ATrainBaseEnemy::SetWindingUp(bool bInWindingUp, float InRemaining)
{
	bWindingUp = bInWindingUp;
	WindupRemaining = InRemaining;
}

void ATrainBaseEnemy::HandleDeath()
{
	if (!HasAuthority() || IsDead())
	{
		return;
	}

	SetDead(true);
	bWindingUp = false;
	WindupRemaining = 0.f;
	ResetRemaining = bDungeonEnemy ? 0.f : FMath::Max(0.f, GetRespawnDelaySeconds());

	if (AbilitySystemComponent)
	{
		AbilitySystemComponent->CancelAllAbilities();
	}
	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->StopMovementImmediately();
	}

	// 副本/大世界小怪被击败后隐藏，等待重生或副本清理；Boss 尸体消失。
	SetActorHiddenInGame(true);

	if (ATrainGameState* GS = GetWorld() ? GetWorld()->GetGameState<ATrainGameState>() : nullptr)
	{
		GS->AddLog(FString::Printf(TEXT("%s被击败"), *GetEnemyDisplayName().ToString()), FLinearColor(0.95f, 0.35f, 0.3f));
	}

	// S6：大世界三类小怪被真人玩家（英雄来源）击杀 → 通知 GameMode 给世界内所有真人玩家各结算一份奖励。
	// AI / 非玩家来源（PendingKillProfileId 为空）与副本内敌人不触发。
	if (HasAuthority() && !bDungeonEnemy && IsA(ATrainMob::StaticClass()) && !PendingKillProfileId.IsEmpty())
	{
		if (UWorld* World = GetWorld())
		{
			if (ATrainGameMode* GM = World->GetAuthGameMode<ATrainGameMode>())
			{
				if (!GM->IsDungeonWorld())
				{
					GM->HandleWorldMobKilled(this, PendingKillProfileId);
				}
			}
		}
	}
	PendingKillProfileId.Reset();
}

void ATrainBaseEnemy::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (HasAuthority())
	{
		TickServer(DeltaSeconds);
	}
}

void ATrainBaseEnemy::TickServer(float DeltaSeconds)
{
	if (IsDead())
	{
		if (bDungeonEnemy)
		{
			return;
		}
		ResetRemaining = FMath::Max(0.f, ResetRemaining - DeltaSeconds);
		if (ResetRemaining <= 0.f)
		{
			ResetEnemy();
		}
		return;
	}

	if (SpawnDelayRemaining > 0.f)
	{
		SpawnDelayRemaining = FMath::Max(0.f, SpawnDelayRemaining - DeltaSeconds);
		return;
	}

	TickBehavior(DeltaSeconds);
}

void ATrainBaseEnemy::ResetEnemy()
{
	const UTrainEnemyDefinition* Def = GetEnemyDefinition();
	const float MaxHealth = Def ? Def->MaxHealth : 0.f;
	if (AbilitySystemComponent)
	{
		AbilitySystemComponent->SetNumericAttributeBase(UTrainVitalAttributeSet::GetMaxHealthAttribute(), MaxHealth);
		AbilitySystemComponent->SetNumericAttributeBase(UTrainVitalAttributeSet::GetHealthAttribute(), MaxHealth);
	}

	SetDead(false);
	SetActorHiddenInGame(false);
	bWindingUp = false;
	WindupRemaining = 0.f;
	ResetRemaining = 0.f;
	PendingKillProfileId.Reset();
	OnEnemyReset();

	if (ATrainGameState* GS = GetWorld() ? GetWorld()->GetGameState<ATrainGameState>() : nullptr)
	{
		GS->AddLog(FString::Printf(TEXT("%s重置 %d/%d"), *GetEnemyDisplayName().ToString(), FMath::RoundToInt(MaxHealth), FMath::RoundToInt(MaxHealth)), FLinearColor::White);
	}
}
