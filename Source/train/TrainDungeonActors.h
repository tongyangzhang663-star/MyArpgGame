#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TrainDungeonActors.generated.h"

class USphereComponent;
class UStaticMeshComponent;
class UBoxComponent;

/** S4：Boss 招式地面范围指示形状。 */
UENUM()
enum class ETrainTelegraphShape : uint8
{
	Circle,
	Line,
	Cone,
	Projectile
};

/** S4：敌人投射物（直线飞行；服务器判定命中真人，客户端只看到复制移动）。 */
UCLASS()
class TRAIN_API ATrainProjectile : public AActor
{
	GENERATED_BODY()

public:
	ATrainProjectile();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** 服务器：初始化并开始飞行。Direction 为水平方向。 */
	void InitProjectile(const FVector& InDirection, float InSpeed, float InMaxDistance, float InDamage, AActor* InInstigatorActor);

	UPROPERTY(Replicated)
	FVector MoveDirection = FVector::ForwardVector;

	UPROPERTY(Replicated)
	float Speed = 900.f;

	UPROPERTY(Replicated)
	float RemainingDistance = 1000.f;

	UPROPERTY(Replicated)
	float HitDamage = 0.f;

	/** 发射者（关卡内的敌人，服务器/客户端都可复制）。 */
	UPROPERTY(Replicated)
	TObjectPtr<AActor> InstigatorActor;

private:
	void TickServer(float DeltaSeconds);
	void Explode();

	UPROPERTY(VisibleAnywhere, Category = "Train|Projectile")
	TObjectPtr<UStaticMeshComponent> Mesh;
};

/** S4：Boss 招式前摇地面范围指示（灰盒，仅表现）。 */
UCLASS()
class TRAIN_API ATrainTelegraph : public AActor
{
	GENERATED_BODY()

public:
	ATrainTelegraph();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** 服务器：设置指示形状与范围（Line/Cone/Circle/Projectile）。 */
	void InitTelegraph(ETrainTelegraphShape InShape, const FVector& InOrigin, const FVector& InDirection, float InRange, float InRadius, float InConeAngleDegrees);

	UPROPERTY(ReplicatedUsing = OnRep_Shape)
	ETrainTelegraphShape Shape = ETrainTelegraphShape::Circle;

	UPROPERTY(ReplicatedUsing = OnRep_Shape)
	FVector ShapeOrigin = FVector::ZeroVector;

	UPROPERTY(ReplicatedUsing = OnRep_Shape)
	FVector ShapeDirection = FVector::ForwardVector;

	UPROPERTY(ReplicatedUsing = OnRep_Shape)
	float ShapeRange = 0.f;

	UPROPERTY(ReplicatedUsing = OnRep_Shape)
	float ShapeRadius = 0.f;

	UPROPERTY(ReplicatedUsing = OnRep_Shape)
	float ShapeConeAngle = 0.f;

private:
	UFUNCTION()
	void OnRep_Shape();
	void RebuildVisual();

	UPROPERTY(VisibleAnywhere, Category = "Train|Telegraph")
	TObjectPtr<UStaticMeshComponent> Mesh;
};

/** S4：通关共享宝箱（世界占位表现 + 位置查询；开箱逻辑在服务器 GameMode）。 */
UCLASS()
class TRAIN_API ATrainDungeonChest : public AActor
{
	GENERATED_BODY()

public:
	ATrainDungeonChest();

protected:
	UPROPERTY(VisibleAnywhere, Category = "Train|Dungeon")
	TObjectPtr<UStaticMeshComponent> Mesh;
};

/** S4：副本出口（世界占位表现 + 位置查询；退出逻辑在服务器 GameMode）。 */
UCLASS()
class TRAIN_API ATrainDungeonExit : public AActor
{
	GENERATED_BODY()

public:
	ATrainDungeonExit();

protected:
	UPROPERTY(VisibleAnywhere, Category = "Train|Dungeon")
	TObjectPtr<UStaticMeshComponent> Mesh;
};

/** S4：大世界复活点标记 / 固定障碍等灰盒占位。 */
UCLASS()
class TRAIN_API ATrainWorldMarker : public AActor
{
	GENERATED_BODY()

public:
	ATrainWorldMarker();

	/** 服务器：按类型配置外观（0=复活点圆柱，1=障碍方块）。 */
	void ConfigureMarker(int32 InKind, const FVector& InScale);

protected:
	UPROPERTY(VisibleAnywhere, Category = "Train|World")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(VisibleAnywhere, Category = "Train|World")
	TObjectPtr<UBoxComponent> Box;
};
