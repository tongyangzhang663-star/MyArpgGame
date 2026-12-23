#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "InputAction.h"
#include "TrainInputConfig.generated.h"

class UInputAction;
class UInputMappingContext;

/**
 * 输入配置资产（由 PlayerController 持有并交给本地英雄绑定）。
 * 默认在运行时构建 IMC/IA（无头与 PIE 可用）；后续可替换为编辑器资产。
 */
UCLASS()
class TRAIN_API UTrainInputConfig : public UDataAsset
{
	GENERATED_BODY()

public:
	UTrainInputConfig();

	/** 首次使用时构建运行时 IMC/IA 并完成按键映射（幂等）。 */
	void BuildRuntimeDefaults();

	/** 校验 WASD 位移映射的方向语义。 */
	bool VerifyMoveMapping(FString& OutDetail) const;

	UPROPERTY()
	TObjectPtr<UInputMappingContext> IMC;

	UPROPERTY()
	TObjectPtr<UInputAction> IA_Move;

	UPROPERTY()
	TObjectPtr<UInputAction> IA_Look;

	UPROPERTY()
	TObjectPtr<UInputAction> IA_Attack;

	UPROPERTY()
	TObjectPtr<UInputAction> IA_Q;

	UPROPERTY()
	TObjectPtr<UInputAction> IA_Dodge;

	UPROPERTY()
	TObjectPtr<UInputAction> IA_ToggleLog;

	UPROPERTY()
	TObjectPtr<UInputAction> IA_ToggleDamageNumber;

	UPROPERTY()
	TObjectPtr<UInputAction> IA_ToggleInvincibleMarker;

private:
	UInputAction* MakeAction(const TCHAR* Name, EInputActionValueType ValueType);
};
