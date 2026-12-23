#include "TrainBaseCharacter.h"
#include "TrainAbilitySystemComponent.h"
#include "TrainAttributeSet.h"
#include "TrainGameplayTags.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Net/UnrealNetwork.h"

ATrainBaseCharacter::ATrainBaseCharacter()
{
	bReplicates = true;

	GetCapsuleComponent()->InitCapsuleSize(42.f, 88.f);

	// 占位表现：圆柱网格（不参与碰撞）。骨骼网格与 AnimBP 后续接入。
	PlaceholderMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PlaceholderMesh"));
	PlaceholderMesh->SetupAttachment(GetCapsuleComponent());
	PlaceholderMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PlaceholderMesh->SetRelativeLocation(FVector(0.f, 0.f, -88.f));
	PlaceholderMesh->SetRelativeScale3D(FVector(0.7f, 0.7f, 1.76f));
	PlaceholderMesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder")));

	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->bOrientRotationToMovement = true;
	Move->RotationRate = FRotator(0.f, 540.f, 0.f);
	Move->MaxWalkSpeed = 500.f;
	Move->MaxAcceleration = 2048.f;
	Move->BrakingDecelerationWalking = 2000.f;
	Move->GravityScale = 1.5f;

	bUseControllerRotationYaw = false;
}

void ATrainBaseCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
}

void ATrainBaseCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(ATrainBaseCharacter, bDead);
}

UAbilitySystemComponent* ATrainBaseCharacter::GetAbilitySystemComponent() const
{
	return nullptr;
}

UTrainAbilitySystemComponent* ATrainBaseCharacter::GetTrainASC() const
{
	return Cast<UTrainAbilitySystemComponent>(GetAbilitySystemComponent());
}

const UTrainVitalAttributeSet* ATrainBaseCharacter::GetVitalAttributeSet() const
{
	if (const UAbilitySystemComponent* ASC = GetAbilitySystemComponent())
	{
		return ASC->GetSet<UTrainVitalAttributeSet>();
	}
	return nullptr;
}

const UTrainHeroAttributeSet* ATrainBaseCharacter::GetHeroAttributeSet() const
{
	if (const UAbilitySystemComponent* ASC = GetAbilitySystemComponent())
	{
		return ASC->GetSet<UTrainHeroAttributeSet>();
	}
	return nullptr;
}

UTrainAbilityComponent* ATrainBaseCharacter::GetAbilityComponent() const
{
	return nullptr;
}

void ATrainBaseCharacter::SetDead(bool bNewDead)
{
	if (bDead == bNewDead)
	{
		return;
	}
	bDead = bNewDead;
	SyncDeadTag();
}

void ATrainBaseCharacter::OnRep_Dead()
{
	SyncDeadTag();
}

void ATrainBaseCharacter::SyncDeadTag()
{
	if (UAbilitySystemComponent* ASC = GetAbilitySystemComponent())
	{
		if (bDead)
		{
			ASC->AddLooseGameplayTag(TrainGameplayTags::State_Dead);
		}
		else
		{
			ASC->RemoveLooseGameplayTag(TrainGameplayTags::State_Dead);
		}
	}
}
