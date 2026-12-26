#include "TrainShadowProxy.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InputComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "EnhancedInputComponent.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "TrainInputConfig.h"
#include "TrainPlayerController.h"
#include "TrainPlayerState.h"

ATrainShadowProxy::ATrainShadowProxy()
{
	PrimaryActorTick.bCanEverTick = true;

	// 无碰撞：不能被撞、不能被选中、不能被伤害（伤害管线也只认 ATrainBaseCharacter）。
	bReplicates = true;
	SetReplicateMovement(true);
	NetUpdateFrequency = 4.f;
	NetCullDistanceSquared = FMath::Square(200000.f);

	GetCapsuleComponent()->InitCapsuleSize(34.f, 80.f);
	// 只与地面/墙体（WorldStatic）碰撞以便角色移动组件能落地；与 Pawn/假人/其他通道全部忽略（不可碰撞/不可被选中）。
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	GetCapsuleComponent()->SetCollisionObjectType(ECC_Pawn);
	GetCapsuleComponent()->SetCollisionResponseToAllChannels(ECR_Ignore);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	GetCapsuleComponent()->SetGenerateOverlapEvents(false);

	UStaticMeshComponent* Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ShadowBody"));
	Body->SetupAttachment(GetCapsuleComponent());
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->SetRelativeLocation(FVector(0.f, 0.f, -80.f));
	Body->SetRelativeScale3D(FVector(0.62f, 0.62f, 1.6f));
	Body->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder")));
	Body->SetCastShadow(false);

	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->bOrientRotationToMovement = false;
		Move->MaxWalkSpeed = 500.f;
		Move->MaxAcceleration = 2048.f;
		Move->BrakingDecelerationWalking = 2000.f;
		Move->GravityScale = 1.5f;
		Move->bUseControllerDesiredRotation = true;
	}

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(GetCapsuleComponent());
	CameraBoom->SetRelativeLocation(FVector(0.f, 0.f, 50.f));
	CameraBoom->TargetArmLength = 320.f;
	CameraBoom->SocketOffset = FVector(0.f, 70.f, 50.f);
	CameraBoom->bUsePawnControlRotation = true;
	CameraBoom->SetRelativeRotation(FRotator(-10.f, 0.f, 0.f));

	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;
	FollowCamera->FieldOfView = 90.f;

	bUseControllerRotationYaw = false;
}

void ATrainShadowProxy::BeginPlay()
{
	Super::BeginPlay();

	// 蓝色半透明占位：优先用引擎自带半透明调试材质（Color 参数含透明度），不可用时回退 BasicShapeMaterial 蓝色。
	if (UStaticMeshComponent* Body = FindComponentByClass<UStaticMeshComponent>())
	{
		UMaterialInterface* Translucent = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/EngineDebugMaterials/M_SimpleTranslucent.M_SimpleTranslucent"));
		UMaterialInterface* BaseMat = Translucent ? Translucent : Body->GetMaterial(0);
		if (BaseMat)
		{
			if (UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(BaseMat, this))
			{
				MID->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.05f, 0.25f, 0.85f, Translucent ? 0.45f : 1.f));
				Body->SetMaterial(0, MID);
			}
		}
	}
	UpdateInputMappingContext();
}

void ATrainShadowProxy::UpdateInputMappingContext()
{
	if (ATrainPlayerController* PC = Cast<ATrainPlayerController>(GetController()))
	{
		if (PC->IsLocalController())
		{
			PC->AddInputMappingContext();
		}
	}
}

void ATrainShadowProxy::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);
	UpdateInputMappingContext();
}

void ATrainShadowProxy::OnRep_PlayerState()
{
	Super::OnRep_PlayerState();
	UpdateInputMappingContext();
}

void ATrainShadowProxy::PawnClientRestart()
{
	Super::PawnClientRestart();
	UpdateInputMappingContext();
}

void ATrainShadowProxy::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	ATrainPlayerController* PC = Cast<ATrainPlayerController>(GetController());
	UEnhancedInputComponent* EIC = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	if (!PC || !EIC)
	{
		return;
	}
	UTrainInputConfig* Config = PC->GetInputConfig();
	if (!Config)
	{
		return;
	}
	if (Config->IA_Move)
	{
		EIC->BindAction(Config->IA_Move, ETriggerEvent::Triggered, this, &ATrainShadowProxy::OnMove);
	}
	if (Config->IA_Look)
	{
		EIC->BindAction(Config->IA_Look, ETriggerEvent::Triggered, this, &ATrainShadowProxy::OnLook);
	}
}

void ATrainShadowProxy::OnMove(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();
	if (!Controller || Axis.IsNearlyZero())
	{
		return;
	}
	const FRotator YawRotation(0.f, Controller->GetControlRotation().Yaw, 0.f);
	const FRotationMatrix RotMatrix(YawRotation);
	AddMovementInput(RotMatrix.GetUnitAxis(EAxis::X), Axis.Y);
	AddMovementInput(RotMatrix.GetUnitAxis(EAxis::Y), Axis.X);
}

void ATrainShadowProxy::OnLook(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();
	if (!Controller)
	{
		return;
	}
	AddControllerYawInput(Axis.X);
	AddControllerPitchInput(-Axis.Y);
}
