#include "TrainDungeonEntrance.h"
#include "TrainSession.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"

ATrainDungeonEntrance::ATrainDungeonEntrance()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	bAlwaysRelevant = true;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Root);
	Mesh->SetRelativeLocation(FVector(0.f, 0.f, 130.f));
	Mesh->SetRelativeScale3D(FVector(0.9f, 0.9f, 2.6f));
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCanEverAffectNavigation(false);
}

void ATrainDungeonEntrance::BeginPlay()
{
	Super::BeginPlay();

	if (Mesh && !Mesh->GetStaticMesh())
	{
		if (UStaticMesh* Cylinder = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder")))
		{
			Mesh->SetStaticMesh(Cylinder);
		}
	}

	if (UWorld* World = GetWorld())
	{
		if (UGameInstance* GI = World->GetGameInstance())
		{
			if (UTrainSessionSubsystem* Session = GI->GetSubsystem<UTrainSessionSubsystem>())
			{
				Session->SetEntranceLocation(GetActorLocation(), GetWorld());
				UE_LOG(LogTemp, Display, TEXT("[TrainSession] 副本入口已注册：%s"), *GetActorLocation().ToString());
			}
		}
	}
}
