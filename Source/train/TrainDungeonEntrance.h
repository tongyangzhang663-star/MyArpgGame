#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TrainDungeonEntrance.generated.h"

class UStaticMeshComponent;

/**
 * 个人世界里的副本入口灰盒占位（S2 不实现副本）。
 * 由 GameMode 在服务器/单人生成并复制；靠近后按 F 创建队伍或打开面板。
 */
UCLASS()
class TRAIN_API ATrainDungeonEntrance : public AActor
{
	GENERATED_BODY()

public:
	ATrainDungeonEntrance();

	virtual void BeginPlay() override;

	FVector GetEntranceLocation() const { return GetActorLocation(); }

protected:
	UPROPERTY(VisibleAnywhere, Category = "Train|Entrance")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, Category = "Train|Entrance")
	TObjectPtr<UStaticMeshComponent> Mesh;
};
