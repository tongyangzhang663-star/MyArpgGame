#include "TrainQuality.h"
#include "HAL/IConsoleManager.h"

namespace
{
	struct FFloatCvarSetting
	{
		const TCHAR* Name;
		float Low;
		float Medium;
		float High;
	};

	// 运行期只切缩放组（sg.*）——引擎保证可安全热切换；
	// r.Substrate / r.RayTracing / Lumen 方法 / VSM 等决定全局着色器排列，运行期修改会导致断言。
	const FFloatCvarSetting GFloatSettings[] = {
		{ TEXT("sg.ShadowQuality"), 1.f, 2.f, 3.f },
		{ TEXT("sg.PostProcessQuality"), 1.f, 2.f, 3.f },
		{ TEXT("sg.EffectsQuality"), 1.f, 2.f, 3.f },
	};

	// 仅用于日志记录（项目基线在 DefaultEngine.ini 中固定为低档渲染特性）。
	const TCHAR* GBaselineCVars[] = {
		TEXT("r.RayTracing"),
		TEXT("r.DynamicGlobalIlluminationMethod"),
		TEXT("r.ReflectionMethod"),
		TEXT("r.Shadow.Virtual.Enable"),
		TEXT("r.Substrate"),
	};

	float Pick(const FFloatCvarSetting& S, ETrainQualityTier Tier)
	{
		switch (Tier)
		{
		case ETrainQualityTier::Medium: return S.Medium;
		case ETrainQualityTier::High: return S.High;
		default: return S.Low;
		}
	}
}

void TrainQuality::Apply(ETrainQualityTier Tier, FString& OutSummary)
{
	TArray<FString> Parts;
	for (const FFloatCvarSetting& S : GFloatSettings)
	{
		if (IConsoleVariable* Var = IConsoleManager::Get().FindConsoleVariable(S.Name))
		{
			const float Old = Var->GetFloat();
			const float New = Pick(S, Tier);
			if (!FMath::IsNearlyEqual(Old, New))
			{
				Var->Set(New, ECVF_SetByConsole);
			}
			const float Now = Var->GetFloat();
			Parts.Add(FString::Printf(TEXT("%s %.0f→%.0f"), S.Name, Old, Now));
		}
	}
	TArray<FString> BaselineParts;
	for (const TCHAR* Name : GBaselineCVars)
	{
		if (const IConsoleVariable* Var = IConsoleManager::Get().FindConsoleVariable(Name))
		{
			BaselineParts.Add(FString::Printf(TEXT("%s=%d"), Name, Var->GetInt()));
		}
	}
	OutSummary = FString::Printf(TEXT("已应用画质档 %s (%s; 渲染基线 %s，需重启生效项不热切)"),
		*UTrainProfileSubsystem::QualityTierToString(Tier),
		*FString::Join(Parts, TEXT("; ")),
		*FString::Join(BaselineParts, TEXT(" ")));
	UE_LOG(LogTemp, Display, TEXT("[TrainQuality] %s"), *OutSummary);
}

void TrainQuality::LogCurrent(const TCHAR* Reason)
{
	TArray<FString> Parts;
	for (const FFloatCvarSetting& S : GFloatSettings)
	{
		if (const IConsoleVariable* Var = IConsoleManager::Get().FindConsoleVariable(S.Name))
		{
			Parts.Add(FString::Printf(TEXT("%s=%.0f"), S.Name, Var->GetFloat()));
		}
	}
	for (const TCHAR* Name : GBaselineCVars)
	{
		if (const IConsoleVariable* Var = IConsoleManager::Get().FindConsoleVariable(Name))
		{
			Parts.Add(FString::Printf(TEXT("%s=%d"), Name, Var->GetInt()));
		}
	}
	UE_LOG(LogTemp, Display, TEXT("[TrainQuality] %s：%s"), Reason ? Reason : TEXT("当前"), *FString::Join(Parts, TEXT("; ")));
}

FString TrainQuality::DescribeTier(ETrainQualityTier Tier)
{
	switch (Tier)
	{
	case ETrainQualityTier::Medium:
		return TEXT("中：中档阴影/后处理/特效缩放组；渲染特性沿用项目低档基线（关光追/Lumen/VSM/Substrate，重启生效）");
	case ETrainQualityTier::High:
		return TEXT("高：高档阴影/后处理/特效缩放组；渲染特性沿用项目低档基线（关光追/Lumen/VSM/Substrate，重启生效）");
	default:
		return TEXT("低：低档阴影/后处理/特效缩放组；关光追/Lumen/VSM/Substrate（项目基线）");
	}
}
