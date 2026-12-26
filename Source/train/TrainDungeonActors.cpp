#include "TrainDungeonActors.h"
#include "Components/BoxComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "TrainBaseCharacter.h"
#include "TrainBaseEnemy.h"
#include "TrainBaseHero.h"
#include "TrainCombatLibrary.h"
#include "TrainGameplayTags.h"
#include "TrainGameState.h"
#include "TrainPlayerState.h"

namespace
{
	UStaticMesh* LoadBasicMesh(const TCHAR* Path)
	{
		return LoadObject<UStaticMesh>(nullptr, Path);
	}

	FLinearColor TrainProjectileColor(bool bBoss)
	{
		return bBoss ? FLinearColor(0.55f, 0.20f, 0.90f, 1.f) : FLinearColor(0.95f, 0.35f, 0.20f, 1.f);
	}
}

// ============================================================================
// ATrainProjectile
// ============================================================================

ATrainProjectile::ATrainProjectile()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetReplicateMovement(true);

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;
	Mesh->SetStaticMesh(LoadBasicMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere")));
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetRelativeScale3D(FVector(0.28f, 0.28f, 0.28f));
	Mesh->SetCanEverAffectNavigation(false);
}

void ATrainProjectile::BeginPlay()
{
	Super::BeginPlay();
	if (Mesh)
	{
		if (UMaterialInterface* BaseMat = Mesh->GetMaterial(0))
		{
			if (UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(BaseMat, this))
			{
				MID->SetVectorParameterValue(TEXT("Color"), TrainProjectileColor(HitDamage >= 75.f));
				Mesh->SetMaterial(0, MID);
			}
		}
	}
}

void ATrainProjectile::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ATrainProjectile, MoveDirection);
	DOREPLIFETIME(ATrainProjectile, Speed);
	DOREPLIFETIME(ATrainProjectile, RemainingDistance);
	DOREPLIFETIME(ATrainProjectile, HitDamage);
	DOREPLIFETIME(ATrainProjectile, InstigatorActor);
}

void ATrainProjectile::InitProjectile(const FVector& InDirection, float InSpeed, float InMaxDistance, float InDamage, AActor* InInstigatorActor)
{
	MoveDirection = InDirection.GetSafeNormal2D();
	if (MoveDirection.IsNearlyZero())
	{
		MoveDirection = FVector::ForwardVector;
	}
	Speed = FMath::Max(1.f, InSpeed);
	RemainingDistance = FMath::Max(1.f, InMaxDistance);
	HitDamage = FMath::Max(0.f, InDamage);
	InstigatorActor = InInstigatorActor;
	SetActorRotation(MoveDirection.Rotation());
	if (Mesh)
	{
		if (UMaterialInterface* BaseMat = Mesh->GetMaterial(0))
		{
			if (UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(BaseMat, this))
			{
				MID->SetVectorParameterValue(TEXT("Color"), TrainProjectileColor(HitDamage >= 75.f));
				Mesh->SetMaterial(0, MID);
			}
		}
	}
}

void ATrainProjectile::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (HasAuthority())
	{
		TickServer(DeltaSeconds);
	}
}

void ATrainProjectile::TickServer(float DeltaSeconds)
{
	const float Step = Speed * DeltaSeconds;
	const FVector NewLocation = GetActorLocation() + MoveDirection * FMath::Min(Step, RemainingDistance);
	SetActorLocation(NewLocation);
	RemainingDistance -= Step;

	// 命中判定：只对存活真人英雄（Boss 单体/小怪远程都只选真人目标）。
	UWorld* World = GetWorld();
	ATrainGameState* GS = World ? World->GetGameState<ATrainGameState>() : nullptr;
	if (GS && GS->HasAuthority())
	{
		for (APlayerState* PSBase : GS->PlayerArray)
		{
			ATrainPlayerState* PS = Cast<ATrainPlayerState>(PSBase);
			ATrainBaseHero* Hero = PS ? Cast<ATrainBaseHero>(PS->GetPawn()) : nullptr;
			if (!Hero || Hero->IsDead())
			{
				continue;
			}
			if (FVector::Dist2D(NewLocation, Hero->GetActorLocation()) <= 95.f)
			{
				ATrainBaseEnemy* InstigatorEnemy = Cast<ATrainBaseEnemy>(InstigatorActor);
				if (InstigatorEnemy)
				{
					UTrainCombatLibrary::ApplyEnemyAttack(InstigatorEnemy, Hero, HitDamage, TrainGameplayTags::Damage_Enemy_Basic);
				}
				else if (ATrainBaseCharacter* SourceChar = Cast<ATrainBaseCharacter>(InstigatorActor))
				{
					UTrainCombatLibrary::ApplyEnemyAttackToCharacter(SourceChar, Hero, HitDamage, TrainGameplayTags::Damage_Enemy_Basic);
				}
				Explode();
				return;
			}
		}
	}

	if (RemainingDistance <= 0.f)
	{
		Explode();
	}
}

void ATrainProjectile::Explode()
{
	Destroy();
}

// ============================================================================
// ATrainTelegraph
// ============================================================================

ATrainTelegraph::ATrainTelegraph()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	SetReplicateMovement(true);

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCanEverAffectNavigation(false);
	Mesh->SetStaticMesh(LoadBasicMesh(TEXT("/Engine/BasicShapes/Cube.Cube")));
	Mesh->SetCastShadow(false);
}

void ATrainTelegraph::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ATrainTelegraph, Shape);
	DOREPLIFETIME(ATrainTelegraph, ShapeOrigin);
	DOREPLIFETIME(ATrainTelegraph, ShapeDirection);
	DOREPLIFETIME(ATrainTelegraph, ShapeRange);
	DOREPLIFETIME(ATrainTelegraph, ShapeRadius);
	DOREPLIFETIME(ATrainTelegraph, ShapeConeAngle);
}

void ATrainTelegraph::InitTelegraph(ETrainTelegraphShape InShape, const FVector& InOrigin, const FVector& InDirection, float InRange, float InRadius, float InConeAngleDegrees)
{
	Shape = InShape;
	ShapeOrigin = InOrigin;
	ShapeDirection = InDirection.GetSafeNormal2D();
	if (ShapeDirection.IsNearlyZero())
	{
		ShapeDirection = FVector::ForwardVector;
	}
	ShapeRange = InRange;
	ShapeRadius = InRadius;
	ShapeConeAngle = InConeAngleDegrees;
	RebuildVisual();
}

void ATrainTelegraph::OnRep_Shape()
{
	RebuildVisual();
}

void ATrainTelegraph::RebuildVisual()
{
	if (!Mesh)
	{
		return;
	}
	// 全部用基础几何体简化表现：圆=扁圆柱，线/锥=扁长方体（沿方向摆放）。
	const FVector Ground = FVector(ShapeOrigin.X, ShapeOrigin.Y, 4.f);
	const FLinearColor Color(0.95f, 0.22f, 0.15f, 0.45f);
	if (Shape == ETrainTelegraphShape::Circle || Shape == ETrainTelegraphShape::Projectile)
	{
		Mesh->SetStaticMesh(LoadBasicMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder")));
		const float R = FMath::Max(50.f, ShapeRadius > 0.f ? ShapeRadius : 60.f);
		SetActorLocationAndRotation(Ground, FRotator::ZeroRotator, false, nullptr, ETeleportType::TeleportPhysics);
		Mesh->SetRelativeScale3D(FVector(R * 2.f / 100.f, R * 2.f / 100.f, 0.04f));
		SetActorRotation(FRotator::ZeroRotator);
	}
	else
	{
		Mesh->SetStaticMesh(LoadBasicMesh(TEXT("/Engine/BasicShapes/Cube.Cube")));
		const float Length = FMath::Max(100.f, ShapeRange);
		const float HalfWidth = Shape == ETrainTelegraphShape::Cone
			? FMath::Max(80.f, Length * FMath::Tan(FMath::DegreesToRadians(FMath::Clamp(ShapeConeAngle, 10.f, 170.f) * 0.5f)))
			: FMath::Max(60.f, ShapeRadius > 0.f ? ShapeRadius : 120.f);
		const FVector Center = ShapeOrigin + ShapeDirection * (Length * 0.5f);
		const FVector Pos(Center.X, Center.Y, 4.f);
		SetActorLocationAndRotation(Pos, ShapeDirection.Rotation(), false, nullptr, ETeleportType::TeleportPhysics);
		Mesh->SetRelativeScale3D(FVector(Length / 100.f, HalfWidth * 2.f / 100.f, 0.04f));
	}
	if (UMaterialInterface* BaseMat = Mesh->GetMaterial(0))
	{
		if (UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(BaseMat, this))
		{
			MID->SetVectorParameterValue(TEXT("Color"), Color);
			Mesh->SetMaterial(0, MID);
		}
	}
}

// ============================================================================
// ATrainDungeonChest / ATrainDungeonExit / ATrainWorldMarker
// ============================================================================

ATrainDungeonChest::ATrainDungeonChest()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;
	Mesh->SetStaticMesh(LoadBasicMesh(TEXT("/Engine/BasicShapes/Cube.Cube")));
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetRelativeScale3D(FVector(1.1f, 1.1f, 1.1f));
	if (UMaterialInterface* BaseMat = Mesh->GetMaterial(0))
	{
		if (UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(BaseMat, this))
		{
			MID->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.85f, 0.65f, 0.20f, 1.f));
			Mesh->SetMaterial(0, MID);
		}
	}
}

ATrainDungeonExit::ATrainDungeonExit()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;
	Mesh->SetStaticMesh(LoadBasicMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder")));
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetRelativeScale3D(FVector(0.9f, 0.9f, 2.4f));
	if (UMaterialInterface* BaseMat = Mesh->GetMaterial(0))
	{
		if (UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(BaseMat, this))
		{
			MID->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.35f, 0.55f, 0.95f, 1.f));
			Mesh->SetMaterial(0, MID);
		}
	}
}

ATrainWorldMarker::ATrainWorldMarker()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

	Box = CreateDefaultSubobject<UBoxComponent>(TEXT("Box"));
	RootComponent = Box;
	Box->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Box->SetBoxExtent(FVector(50.f, 50.f, 100.f));

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Box);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetStaticMesh(LoadBasicMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder")));
}

void ATrainWorldMarker::ConfigureMarker(int32 InKind, const FVector& InScale)
{
	SetActorScale3D(InScale);
	if (InKind == 1)
	{
		// 障碍：带碰撞的方块。
		Mesh->SetStaticMesh(LoadBasicMesh(TEXT("/Engine/BasicShapes/Cube.Cube")));
		Box->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		Box->SetCollisionProfileName(TEXT("BlockAll"));
		Box->SetBoxExtent(FVector(50.f, 50.f, 50.f));
		SetActorLocation(GetActorLocation() + FVector(0.f, 0.f, 50.f * InScale.Z));
	}
	else
	{
		Box->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetStaticMesh(LoadBasicMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder")));
		Mesh->SetRelativeScale3D(FVector(1.2f, 1.2f, 0.06f));
	}
	if (UMaterialInterface* BaseMat = Mesh->GetMaterial(0))
	{
		if (UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(BaseMat, this))
		{
			MID->SetVectorParameterValue(TEXT("Color"), InKind == 1 ? FLinearColor(0.45f, 0.48f, 0.52f, 1.f) : FLinearColor(0.35f, 0.80f, 0.55f, 1.f));
			Mesh->SetMaterial(0, MID);
		}
	}
}
