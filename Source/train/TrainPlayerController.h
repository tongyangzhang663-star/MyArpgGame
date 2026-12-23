#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "TrainPlayerController.generated.h"

class STrainHUDWidget;
class UTrainInputConfig;

UCLASS()
class TRAIN_API ATrainPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	ATrainPlayerController();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void SetupInputComponent() override;

	void ToggleLog() { bShowLog = !bShowLog; }
	void ToggleDamageNumbers() { bShowDamageNumbers = !bShowDamageNumbers; }
	void ToggleInvincibleMarker() { bShowInvincibleMarker = !bShowInvincibleMarker; }

	bool IsLogVisible() const { return bShowLog; }
	bool IsDamageNumbersVisible() const { return bShowDamageNumbers; }
	bool IsInvincibleMarkerVisible() const { return bShowInvincibleMarker; }

	/** 输入配置（延迟构建运行时 IMC/IA；由本地英雄绑定输入时使用）。 */
	UTrainInputConfig* GetInputConfig();

	/** 本地 PlayerController：向 Enhanced Input 子系统注册映射上下文。 */
	void AddInputMappingContext();

private:
	TSharedPtr<STrainHUDWidget> HUDWidget;

	UPROPERTY()
	TObjectPtr<UTrainInputConfig> InputConfig;

	// 调试开关：F1 默认开、F2 默认开、F3 默认关
	bool bShowLog = true;
	bool bShowDamageNumbers = true;
	bool bShowInvincibleMarker = false;
};
