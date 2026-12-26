#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "TrainShadowProxy.generated.h"

class USpringArmComponent;
class UCameraComponent;
struct FInputActionValue;

/**
 * S3 虚影轻量代理：未成队/等待房主接受的申请人。
 * 只负责移动/镜头的表现（占位圆柱），无碰撞、无伤害、不可被选中、无 PlayerState、无 GAS；
 * 申请由 PostLogin 的 PlayerController（普通 PlayerState 仅用于复制档案显示）承载，
 * 接受后由 GameMode 在 1 帧内切换为 ATrainBaseHero 实体。
 */
UCLASS()
class TRAIN_API ATrainShadowProxy : public ACharacter
{
	GENERATED_BODY()

public:
	ATrainShadowProxy();

	virtual void BeginPlay() override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void PossessedBy(AController* NewController) override;
	virtual void OnRep_PlayerState() override;
	virtual void PawnClientRestart() override;

	void OnMove(const FInputActionValue& Value);
	void OnLook(const FInputActionValue& Value);

private:
	void UpdateInputMappingContext();

	UPROPERTY(VisibleAnywhere, Category = "Train|Proxy")
	TObjectPtr<USpringArmComponent> CameraBoom;

	UPROPERTY(VisibleAnywhere, Category = "Train|Proxy")
	TObjectPtr<UCameraComponent> FollowCamera;
};
