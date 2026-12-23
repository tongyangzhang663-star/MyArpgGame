#pragma once

#include "CoreMinimal.h"
#include "Widgets/SLeafWidget.h"

class ATrainPlayerController;
struct FSlateFontInfo;

/**
 * S1 调试 HUD：全部由 C++ Slate 在 OnPaint 中即时绘制。
 * 布局参考 1600x900 设计稿，按视口等比缩放。
 */
class STrainHUDWidget : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(STrainHUDWidget) : _OwnerController(nullptr) {}
		SLATE_ARGUMENT(ATrainPlayerController*, OwnerController)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	virtual FVector2D ComputeDesiredSize(float LayoutScaleMultiplier) const override;
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:
	FSlateFontInfo GetFont(int32 Size) const;

	TWeakObjectPtr<ATrainPlayerController> OwnerController;
};
