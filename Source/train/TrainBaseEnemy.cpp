#include "TrainBaseEnemy.h"
#include "AbilitySystemComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Net/UnrealNetwork.h"
#include "TrainAbilityComponent.h"
#include "TrainAbilitySystemComponent.h"
#include "TrainAIController.h"
#include "TrainAttributeSet.h"
#include "TrainCombatConfig.h"
#include "TrainDataAssets.h"
#include "TrainGameState.h"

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
		const float MaxHealth = Def ? Def->MaxHealth : TrainCombatConfig::DummyMaxHealth;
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
	return EnemyDefinitionClass ? GetDefault<UTrainEnemyDefinition>(EnemyDefinitionClass) : nullptr;
}

FText ATrainBaseEnemy::GetEnemyDisplayName() const
{
	if (const UTrainEnemyDefinition* Def = GetEnemyDefinition())
	{
		return Def->DisplayName;
	}
	return FText::GetEmpty();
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
	return AttributeSet ? AttributeSet->GetMaxHealth() : TrainCombatConfig::DummyMaxHealth;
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
	const UTrainEnemyDefinition* Def = GetEnemyDefinition();
	ResetRemaining = Def ? Def->ResetDelay : TrainCombatConfig::DummyResetDelay;

	if (AbilitySystemComponent)
	{
		AbilitySystemComponent->CancelAllAbilities();
	}
	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->StopMovementImmediately();
	}

	if (ATrainGameState* GS = GetWorld() ? GetWorld()->GetGameState<ATrainGameState>() : nullptr)
	{
		GS->AddLog(FString::Printf(TEXT("%s被击败"), *GetEnemyDisplayName().ToString()), FLinearColor(0.95f, 0.35f, 0.3f));
	}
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
		ResetRemaining = FMath::Max(0.f, ResetRemaining - DeltaSeconds);
		if (ResetRemaining <= 0.f)
		{
			ResetEnemy();
		}
		return;
	}

	TickBehavior(DeltaSeconds);
}

void ATrainBaseEnemy::ResetEnemy()
{
	const UTrainEnemyDefinition* Def = GetEnemyDefinition();
	const float MaxHealth = Def ? Def->MaxHealth : TrainCombatConfig::DummyMaxHealth;
	if (AbilitySystemComponent)
	{
		AbilitySystemComponent->SetNumericAttributeBase(UTrainVitalAttributeSet::GetMaxHealthAttribute(), MaxHealth);
		AbilitySystemComponent->SetNumericAttributeBase(UTrainVitalAttributeSet::GetHealthAttribute(), MaxHealth);
	}

	SetDead(false);
	bWindingUp = false;
	WindupRemaining = 0.f;
	ResetRemaining = 0.f;
	OnEnemyReset();

	if (ATrainGameState* GS = GetWorld() ? GetWorld()->GetGameState<ATrainGameState>() : nullptr)
	{
		GS->AddLog(FString::Printf(TEXT("%s重置 %d/%d"), *GetEnemyDisplayName().ToString(), FMath::RoundToInt(MaxHealth), FMath::RoundToInt(MaxHealth)), FLinearColor::White);
	}
}
