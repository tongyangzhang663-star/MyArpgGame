#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "TrainEquipmentComponent.generated.h"

/**
 * 装备组件（仅英雄挂载）。
 * 职责边界（本阶段只建接口与空骨架，不实现装备规则）：管理装备槽、武器、宝石与套装效果，
 * 装备变化时通过 GAS GE 向玩家 ASC 施加/刷新属性修正，不直接写 AttributeSet。
 * 后续 S2 规格确认后填充槽位、套装表与宝石逻辑。
 */
UCLASS(ClassGroup = (Train), meta = (BlueprintSpawnableComponent))
class TRAIN_API UTrainEquipmentComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UTrainEquipmentComponent();

	/** 装备槽数量（仅占位接口；规则在 S2 规格后补充）。 */
	int32 GetEquipmentSlotCount() const { return 0; }
};
