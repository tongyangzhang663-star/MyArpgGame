#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "TrainAIController.generated.h"

/**
 * 敌人通用 AI 控制器占位。
 * S1 阶段不实现行为逻辑（训练假人原地不动）；后续在子类/行为树上承载小怪与 Boss 的 AI。
 */
UCLASS()
class TRAIN_API ATrainAIController : public AAIController
{
	GENERATED_BODY()

public:
	ATrainAIController();
};
