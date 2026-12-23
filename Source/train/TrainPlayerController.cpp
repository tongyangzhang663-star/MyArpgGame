#include "TrainPlayerController.h"
#include "TrainHUDWidget.h"
#include "TrainInputConfig.h"
#include "Engine/LocalPlayer.h"
#include "Engine/GameViewportClient.h"
#include "Framework/Application/SlateApplication.h"
#include "EnhancedInputSubsystems.h"

ATrainPlayerController::ATrainPlayerController()
{
	bShowMouseCursor = false;
}

void ATrainPlayerController::BeginPlay()
{
	Super::BeginPlay();

	// 无头/命令行模式下 Slate 可能未初始化，此时不创建视口 HUD。
	if (IsLocalController() && GetLocalPlayer() && FSlateApplication::IsInitialized())
	{
		if (UGameViewportClient* ViewportClient = GetLocalPlayer()->ViewportClient)
		{
			HUDWidget = SNew(STrainHUDWidget).OwnerController(this);
			ViewportClient->AddViewportWidgetContent(HUDWidget.ToSharedRef(), 10);
		}
	}
}

void ATrainPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (HUDWidget.IsValid() && GetLocalPlayer() && FSlateApplication::IsInitialized())
	{
		if (UGameViewportClient* ViewportClient = GetLocalPlayer()->ViewportClient)
		{
			ViewportClient->RemoveViewportWidgetContent(HUDWidget.ToSharedRef());
		}
	}
	HUDWidget.Reset();

	Super::EndPlay(EndPlayReason);
}

void ATrainPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
}

UTrainInputConfig* ATrainPlayerController::GetInputConfig()
{
	if (!InputConfig)
	{
		InputConfig = NewObject<UTrainInputConfig>(this, TEXT("InputConfig"));
		InputConfig->BuildRuntimeDefaults();
	}
	return InputConfig;
}

void ATrainPlayerController::AddInputMappingContext()
{
	if (!IsLocalController() || !GetLocalPlayer())
	{
		return;
	}
	if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
	{
		if (UTrainInputConfig* Config = GetInputConfig())
		{
			if (Config->IMC)
			{
				Subsystem->AddMappingContext(Config->IMC, 0);
			}
		}
	}
}
