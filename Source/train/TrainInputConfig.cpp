#include "TrainInputConfig.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "InputCoreTypes.h"

UTrainInputConfig::UTrainInputConfig()
{
}

UInputAction* UTrainInputConfig::MakeAction(const TCHAR* Name, EInputActionValueType ValueType)
{
	UInputAction* Action = NewObject<UInputAction>(this, FName(Name));
	Action->ValueType = ValueType;
	return Action;
}

void UTrainInputConfig::BuildRuntimeDefaults()
{
	if (IMC)
	{
		return;
	}

	IMC = NewObject<UInputMappingContext>(this, TEXT("IMC_TrainRuntime"));

	IA_Move = MakeAction(TEXT("IA_Move"), EInputActionValueType::Axis2D);
	IA_Look = MakeAction(TEXT("IA_Look"), EInputActionValueType::Axis2D);
	IA_Attack = MakeAction(TEXT("IA_Attack"), EInputActionValueType::Boolean);
	IA_Q = MakeAction(TEXT("IA_Q"), EInputActionValueType::Boolean);
	IA_Dodge = MakeAction(TEXT("IA_Dodge"), EInputActionValueType::Boolean);
	IA_ToggleLog = MakeAction(TEXT("IA_ToggleLog"), EInputActionValueType::Boolean);
	IA_ToggleDamageNumber = MakeAction(TEXT("IA_ToggleDamageNumber"), EInputActionValueType::Boolean);
	IA_ToggleInvincibleMarker = MakeAction(TEXT("IA_ToggleInvincibleMarker"), EInputActionValueType::Boolean);

	// WASD 移动：键盘按键的横向原始值先 Swizzle(XY → YX) 得到前进分量，必要时取反。
	{
		FEnhancedActionKeyMapping& Mapping = IMC->MapKey(IA_Move, EKeys::W);
		Mapping.Modifiers.Add(NewObject<UInputModifierSwizzleAxis>(IMC));
	}
	{
		FEnhancedActionKeyMapping& Mapping = IMC->MapKey(IA_Move, EKeys::S);
		Mapping.Modifiers.Add(NewObject<UInputModifierSwizzleAxis>(IMC));
		Mapping.Modifiers.Add(NewObject<UInputModifierNegate>(IMC));
	}
	{
		IMC->MapKey(IA_Move, EKeys::D);
	}
	{
		FEnhancedActionKeyMapping& Mapping = IMC->MapKey(IA_Move, EKeys::A);
		Mapping.Modifiers.Add(NewObject<UInputModifierNegate>(IMC));
	}

	// 视角：鼠标 Y 轴（屏幕向下为正）需取反，X 轴保持不变。
	{
		FEnhancedActionKeyMapping& Mapping = IMC->MapKey(IA_Look, EKeys::Mouse2D);
		UInputModifierNegate* Negate = NewObject<UInputModifierNegate>(IMC);
		Negate->bX = false;
		Negate->bY = true;
		Negate->bZ = true;
		Mapping.Modifiers.Add(Negate);
	}

	// 战斗
	IMC->MapKey(IA_Attack, EKeys::LeftMouseButton);
	IMC->MapKey(IA_Q, EKeys::Q);
	IMC->MapKey(IA_Dodge, EKeys::LeftShift);
	IMC->MapKey(IA_Dodge, EKeys::RightMouseButton);

	// 调试
	IMC->MapKey(IA_ToggleLog, EKeys::F1);
	IMC->MapKey(IA_ToggleDamageNumber, EKeys::F2);
	IMC->MapKey(IA_ToggleInvincibleMarker, EKeys::F3);
}

bool UTrainInputConfig::VerifyMoveMapping(FString& OutDetail) const
{
	if (!IMC || !IA_Move)
	{
		OutDetail = TEXT("缺少 IMC 或 IA_Move");
		return false;
	}

	const TArray<FEnhancedActionKeyMapping>& Mappings = IMC->GetMappings();
	int32 MoveMappingCount = 0;
	for (const FEnhancedActionKeyMapping& Mapping : Mappings)
	{
		if (Mapping.Action == IA_Move)
		{
			++MoveMappingCount;
		}
	}
	if (MoveMappingCount != 4)
	{
		OutDetail = FString::Printf(TEXT("IA_Move 映射数量=%d（期望 4）"), MoveMappingCount);
		return false;
	}

	struct FExpectedMove
	{
		FKey Key;
		FVector2D Value;
		const TCHAR* Name;
	};
	const FExpectedMove Expected[] = {
		{ EKeys::W, FVector2D(0.f, 1.f), TEXT("W") },
		{ EKeys::S, FVector2D(0.f, -1.f), TEXT("S") },
		{ EKeys::D, FVector2D(1.f, 0.f), TEXT("D") },
		{ EKeys::A, FVector2D(-1.f, 0.f), TEXT("A") },
	};

	for (const FExpectedMove& Expect : Expected)
	{
		const FEnhancedActionKeyMapping* Found = nullptr;
		for (const FEnhancedActionKeyMapping& Mapping : Mappings)
		{
			if (Mapping.Action == IA_Move && Mapping.Key == Expect.Key)
			{
				Found = &Mapping;
				break;
			}
		}
		if (!Found)
		{
			OutDetail = FString::Printf(TEXT("缺少 %s 的映射"), Expect.Name);
			return false;
		}

		// 以原始横向单位 (1, 0) 应用修饰器，得到最终二维方向。
		FVector2D Raw(1.f, 0.f);
		for (const UInputModifier* Modifier : Found->Modifiers)
		{
			if (const UInputModifierSwizzleAxis* Swizzle = Cast<UInputModifierSwizzleAxis>(Modifier))
			{
				if (Swizzle->Order == EInputAxisSwizzle::YXZ)
				{
					Swap(Raw.X, Raw.Y);
				}
				else if (Swizzle->Order == EInputAxisSwizzle::ZYX)
				{
					Swap(Raw.X, Raw.Y);
					Swap(Raw.X, Raw.Y); // ZYX: (x,y,z) -> (x,y,z) 仅示意，当前项目只用 YXZ
				}
			}
			else if (const UInputModifierNegate* Negate = Cast<UInputModifierNegate>(Modifier))
			{
				if (Negate->bX)
				{
					Raw.X = -Raw.X;
				}
				if (Negate->bY)
				{
					Raw.Y = -Raw.Y;
				}
			}
		}

		if (!FMath::IsNearlyEqual(Raw.X, Expect.Value.X, 0.01f) || !FMath::IsNearlyEqual(Raw.Y, Expect.Value.Y, 0.01f))
		{
			OutDetail = FString::Printf(TEXT("%s 映射结果 (%0.2f,%0.2f) 与期望 (%0.2f,%0.2f) 不符"), Expect.Name, Raw.X, Raw.Y, Expect.Value.X, Expect.Value.Y);
			return false;
		}
	}

	OutDetail = TEXT("WASD 映射校验通过");
	return true;
}
