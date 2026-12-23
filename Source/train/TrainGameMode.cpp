#include "TrainGameMode.h"
#include "TrainBaseHero.h"
#include "TrainHeroes.h"
#include "TrainPlayerController.h"
#include "TrainPlayerState.h"
#include "TrainGameState.h"
#include "GameFramework/PlayerStart.h"
#include "EngineUtils.h"

ATrainGameMode::ATrainGameMode()
{
	DefaultPawnClass = ATrainHero01::StaticClass();
	PlayerControllerClass = ATrainPlayerController::StaticClass();
	GameStateClass = ATrainGameState::StaticClass();
	PlayerStateClass = ATrainPlayerState::StaticClass();
	HUDClass = nullptr;
}

void ATrainGameMode::PostLogin(APlayerController* NewPlayer)
{
	ATrainPlayerController* PC = Cast<ATrainPlayerController>(NewPlayer);
	if (!PC)
	{
		Super::PostLogin(NewPlayer);
		return;
	}

	// 先分配槽位，Super::PostLogin 内的 RestartPlayer -> ChoosePlayerStart 会用到。
	const int32 Slot = NextPlayerSlot++;
	PendingSlots.Add(PC, Slot);

	// 若 PlayerState 已存在，先写入槽位/队伍/ProfileId（英雄 PossessedBy 时才看得到）。
	auto ApplyIdentity = [Slot](ATrainPlayerState* PS)
	{
		if (PS)
		{
			PS->SetPlayerSlot(Slot);
			PS->SetTeamId(0);
			PS->SetProfileId(FString::Printf(TEXT("Player%d"), Slot));
		}
	};
	ApplyIdentity(PC->GetPlayerState<ATrainPlayerState>());

	Super::PostLogin(NewPlayer);

	PendingSlots.Remove(PC);
	// Super::PostLogin 过程中 PlayerState 可能才创建完成，这里再写一次（幂等）。
	ApplyIdentity(PC->GetPlayerState<ATrainPlayerState>());
}

AActor* ATrainGameMode::ChoosePlayerStart_Implementation(AController* Player)
{
	int32 Slot = 0;
	if (const APlayerController* PC = Cast<APlayerController>(Player))
	{
		if (const int32* Pending = PendingSlots.Find(TWeakObjectPtr<APlayerController>(const_cast<APlayerController*>(PC))))
		{
			Slot = *Pending;
		}
		else if (const ATrainPlayerState* PS = PC->GetPlayerState<ATrainPlayerState>())
		{
			Slot = PS->GetPlayerSlot();
		}
	}

	TArray<APlayerStart*> Starts;
	for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It)
	{
		Starts.Add(*It);
	}
	if (Starts.Num() > 0)
	{
		// 按 Y 再 X 排序，保证不同客户端拿到相同顺序（不依赖 Actor 名）。
		Starts.Sort([](const APlayerStart& A, const APlayerStart& B)
		{
			const FVector LA = A.GetActorLocation();
			const FVector LB = B.GetActorLocation();
			if (!FMath::IsNearlyEqual(LA.Y, LB.Y))
			{
				return LA.Y < LB.Y;
			}
			return LA.X < LB.X;
		});
		return Starts[FMath::Abs(Slot) % Starts.Num()];
	}

	return Super::ChoosePlayerStart_Implementation(Player);
}
