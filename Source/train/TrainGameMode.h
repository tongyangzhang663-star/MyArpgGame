#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "TrainGameMode.generated.h"

class APlayerController;

/**
 * 游戏 GameMode（仅服务器）：指定默认 Pawn / PlayerController / GameState，
 * 登录时分配 PlayerSlot / TeamId / ProfileId 到 PlayerState，并按槽位选择出生点。
 */
UCLASS()
class TRAIN_API ATrainGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ATrainGameMode();

	virtual void PostLogin(APlayerController* NewPlayer) override;
	virtual AActor* ChoosePlayerStart_Implementation(AController* Player) override;

private:
	int32 NextPlayerSlot = 0;

	/** 登录过程中临时保存槽位：Super::PostLogin 内 RestartPlayer -> ChoosePlayerStart 会用到。 */
	TMap<TWeakObjectPtr<APlayerController>, int32> PendingSlots;
};
