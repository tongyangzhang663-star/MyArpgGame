#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "TrainRuneComponent.generated.h"

/**
 * 铭文组件（仅英雄挂载）。
 * 职责边界（本阶段只建接口与空骨架，不实现铭文规则）：管理铭文槽与铭文属性贡献，
 * 属性修正通过 GAS GE 叠加到玩家 ASC，不直接写入 AttributeSet。
 * 后续 S2 规格确认后填充铭文槽位与数值。
 */
UCLASS(ClassGroup = (Train), meta = (BlueprintSpawnableComponent))
class TRAIN_API UTrainRuneComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UTrainRuneComponent();

	/** 铭文槽数量（仅占位接口；规则在 S2 规格后补充）。 */
	int32 GetRuneSlotCount() const { return 0; }
};
