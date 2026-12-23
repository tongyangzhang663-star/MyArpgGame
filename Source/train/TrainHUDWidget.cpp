#include "TrainHUDWidget.h"
#include "TrainPlayerController.h"
#include "TrainBaseHero.h"
#include "TrainBaseEnemy.h"
#include "TrainGameState.h"
#include "TrainAttributeSet.h"
#include "TrainCombatConfig.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Fonts/CompositeFont.h"
#include "Engine/World.h"

namespace
{
	float EstimateTextWidth(const FString& Str, int32 FontSize)
	{
		float Width = 0.f;
		for (const TCHAR Ch : Str)
		{
			Width += (Ch >= 0x2E80) ? (float)FontSize : (float)FontSize * 0.58f;
		}
		return Width;
	}

	FString FormatLogTime(float TimeSeconds)
	{
		const int32 Minutes = FMath::FloorToInt(TimeSeconds / 60.f);
		const float Seconds = TimeSeconds - Minutes * 60.f;
		return FString::Printf(TEXT("%02d:%04.1f"), Minutes, Seconds);
	}
}

void STrainHUDWidget::Construct(const FArguments& InArgs)
{
	OwnerController = InArgs._OwnerController;
	SetCanTick(false);
}

FVector2D STrainHUDWidget::ComputeDesiredSize(float LayoutScaleMultiplier) const
{
	return FVector2D(100.f, 100.f);
}

FSlateFontInfo STrainHUDWidget::GetFont(int32 Size) const
{
	static TSharedPtr<FCompositeFont> Composite;
	if (!Composite.IsValid())
	{
		TSharedRef<const FCompositeFont> Base = FCoreStyle::GetDefaultFont();
		Composite = MakeShared<FCompositeFont>(*Base);
		// 引擎自带 DroidSansFallback 支持中文
		Composite->FallbackTypeface.Typeface.AppendFont(TEXT("Regular"), TEXT("DroidSansFallback.ttf"), EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
	}
	return FSlateFontInfo(Composite, (float)Size, TEXT("Regular"));
}

int32 STrainHUDWidget::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	ATrainPlayerController* PC = OwnerController.Get();
	if (!PC || !PC->GetWorld())
	{
		return LayerId;
	}

	UWorld* World = PC->GetWorld();
	ATrainBaseHero* Hero = Cast<ATrainBaseHero>(PC->GetPawn());
	ATrainBaseEnemy* Target = Hero ? Hero->GetCurrentTarget() : nullptr;
	ATrainGameState* GameState = World->GetGameState<ATrainGameState>();

	const FVector2D LocalSize = AllottedGeometry.GetLocalSize();
	const float Scale = FMath::Min(LocalSize.X / 1600.f, LocalSize.Y / 900.f);
	const FVector2D Offset((LocalSize.X - 1600.f * Scale) * 0.5, (LocalSize.Y - 900.f * Scale) * 0.5);

	auto PaintRect = [&](float X, float Y, float W, float H) -> FPaintGeometry
	{
		return AllottedGeometry.ToPaintGeometry(FVector2f(W * Scale, H * Scale), FSlateLayoutTransform(FVector2f(Offset.X + X * Scale, Offset.Y + Y * Scale)));
	};

	FSlateColorBrush WhiteBrush(FLinearColor::White);

	auto Box = [&](int32 Layer, float X, float Y, float W, float H, const FLinearColor& Color)
	{
		FSlateDrawElement::MakeBox(OutDrawElements, Layer, PaintRect(X, Y, W, H), &WhiteBrush, ESlateDrawEffect::None, Color);
	};

	auto Text = [&](int32 Layer, float X, float Y, const FString& Str, int32 FontSize, const FLinearColor& Color)
	{
		const int32 Scaled = FMath::Max(8, FMath::RoundToInt(FontSize * Scale));
		FSlateDrawElement::MakeText(OutDrawElements, Layer, PaintRect(X, Y, 1400.f, (float)FontSize * 2.f), Str, GetFont(Scaled), ESlateDrawEffect::None, Color);
	};

	auto TextRight = [&](int32 Layer, float RightX, float Y, const FString& Str, int32 FontSize, const FLinearColor& Color)
	{
		const int32 Scaled = FMath::Max(8, FMath::RoundToInt(FontSize * Scale));
		const float Width = EstimateTextWidth(Str, FontSize);
		Text(Layer, RightX - Width, Y, Str, FontSize, Color);
	};

	const FLinearColor PanelBg(0.055f, 0.075f, 0.105f, 0.80f);
	const FLinearColor BarBg(0.17f, 0.19f, 0.23f, 0.95f);
	const FLinearColor TextWhite(0.95f, 0.96f, 0.98f, 1.f);
	const FLinearColor TextDim(0.62f, 0.66f, 0.72f, 1.f);
	const FLinearColor Accent(1.f, 0.72f, 0.25f, 1.f);
	const FLinearColor Green(0.24f, 0.72f, 0.33f, 1.f);
	const FLinearColor Red(0.82f, 0.24f, 0.22f, 1.f);
	const FLinearColor Amber(0.95f, 0.68f, 0.20f, 1.f);
	const FLinearColor Cyan(0.45f, 0.82f, 1.f, 1.f);

	int32 BaseLayer = LayerId;
	int32 Layer = BaseLayer;

	// ---------------- 构建 / FPS（左上） ----------------
	{
		const int32 Fps = FMath::RoundToInt(1.f / FMath::Max(World->GetDeltaSeconds(), 0.0001f));
		Box(Layer, 16.f, 14.f, 330.f, 44.f, PanelBg);
		Text(Layer + 1, 26.f, 19.f, TEXT("构建 demo-s1b · L_CombatGym"), 14, TextWhite);
		Text(Layer + 1, 26.f, 38.f, FString::Printf(TEXT("FPS %d · 帧时间 %.1f ms · 每客户端一份 HUD"), Fps, World->GetDeltaSeconds() * 1000.f), 10, TextDim);
		Layer += 2;
	}

	// ---------------- A 目标（顶部居中） ----------------
	// 只显示本机英雄当前锁定的目标；没有目标时整块隐藏。
	if (Hero && Target && Target->IsAlive() && GameState)
	{
		const float Health = Target->GetHealthValue();
		const float MaxHealth = FMath::Max(1.f, Target->GetMaxHealthValue());
		const float Ratio = FMath::Clamp(Health / MaxHealth, 0.f, 1.f);
		const FString TargetName = Target->GetEnemyDisplayName().ToString();

		Box(Layer, 570.f, 14.f, 460.f, 56.f, PanelBg);
		Text(Layer + 1, 584.f, 18.f, FString::Printf(TEXT("A 目标 · %s"), *TargetName), 15, Accent);
		TextRight(Layer + 1, 1016.f, 21.f, TEXT("服务器权威 · 各客户端一致"), 10, TextDim);
		Box(Layer + 1, 584.f, 42.f, 432.f, 18.f, BarBg);
		if (Ratio > 0.f)
		{
			Box(Layer + 2, 584.f, 42.f, 432.f * Ratio, 18.f, Red);
		}
		TextRight(Layer + 3, 1010.f, 44.f, FString::Printf(TEXT("%d / %d"), FMath::RoundToInt(Health), FMath::RoundToInt(MaxHealth)), 11, TextWhite);
		Layer += 4;
	}

	// ---------------- B 自身（底部居中） ----------------
	if (Hero)
	{
		const UTrainVitalAttributeSet* Vital = Hero->GetVitalAttributeSet();
		const UTrainHeroAttributeSet* HeroSet = Hero->GetHeroAttributeSet();
		const float Health = Vital ? Vital->GetHealth() : 0.f;
		const float MaxHealth = Vital ? FMath::Max(1.f, Vital->GetMaxHealth()) : 1.f;
		const float Stamina = HeroSet ? HeroSet->GetStamina() : 0.f;
		const float MaxStamina = HeroSet ? FMath::Max(1.f, HeroSet->GetMaxStamina()) : 1.f;
		const float HealthRatio = FMath::Clamp(Health / MaxHealth, 0.f, 1.f);
		const float StaminaRatio = FMath::Clamp(Stamina / MaxStamina, 0.f, 1.f);

		Box(Layer, 500.f, 770.f, 600.f, 112.f, PanelBg);
		Text(Layer + 1, 514.f, 777.f, TEXT("B 自身 · 测试英雄"), 15, TextWhite);
		const float DodgeAttackRemaining = Hero->GetDodgeAttackRemaining();
		if (DodgeAttackRemaining > 0.f)
		{
			TextRight(Layer + 1, 1086.f, 779.f, FString::Printf(TEXT("闪避攻击 %.1fs"), DodgeAttackRemaining), 13, Accent);
		}

		// 生命条
		Box(Layer + 1, 514.f, 804.f, 572.f, 24.f, BarBg);
		if (HealthRatio > 0.f)
		{
			Box(Layer + 2, 514.f, 804.f, 572.f * HealthRatio, 24.f, Green);
		}
		TextRight(Layer + 3, 1078.f, 808.f, FString::Printf(TEXT("%d / %d"), FMath::RoundToInt(Health), FMath::RoundToInt(MaxHealth)), 12, TextWhite);

		// 耐力条
		Box(Layer + 1, 514.f, 834.f, 572.f, 16.f, BarBg);
		if (StaminaRatio > 0.f)
		{
			Box(Layer + 2, 514.f, 834.f, 572.f * StaminaRatio, 16.f, Amber);
		}
		Text(Layer + 3, 514.f, 856.f, FString::Printf(TEXT("耐力 %d / %d · 闪避消耗 %d"), FMath::RoundToInt(Stamina), FMath::RoundToInt(MaxStamina), FMath::RoundToInt(TrainCombatConfig::DodgeStaminaCost)), 10, TextDim);
		if (!Hero->IsAlive())
		{
			TextRight(Layer + 3, 1086.f, 856.f, TEXT("阵亡 · 即将重置"), 10, Red);
		}
		Layer += 4;
	}

	// ---------------- C 技能与闪避（右下） ----------------
	if (Hero)
	{
		const UTrainHeroAttributeSet* HeroSet = Hero->GetHeroAttributeSet();
		const float Stamina = HeroSet ? HeroSet->GetStamina() : 0.f;
		const bool bDodgeAttack = Hero->GetDodgeAttackRemaining() > 0.f;
		const float QRemaining = Hero->GetQCooldownRemaining();

		Box(Layer, 1110.f, 770.f, 330.f, 112.f, PanelBg);
		Text(Layer + 1, 1122.f, 777.f, TEXT("C 技能与闪避"), 15, TextWhite);
		TextRight(Layer + 1, 1428.f, 780.f, TEXT("仅 LMB / Q / Shift"), 10, TextDim);

		const float SlotY = 806.f;
		const float SlotH = 64.f;
		const float SlotW = 98.f;
		const float Xs[3] = { 1122.f, 1228.f, 1334.f };

		// LMB
		{
			const float X = Xs[0];
			Box(Layer + 1, X, SlotY, SlotW, SlotH, BarBg);
			Text(Layer + 2, X + 8.f, SlotY + 5.f, TEXT("LMB"), 10, bDodgeAttack ? Accent : TextDim);
			Text(Layer + 2, X + 8.f, SlotY + 20.f, FString::Printf(TEXT("%d"), FMath::RoundToInt(bDodgeAttack ? TrainCombatConfig::EnhancedAttackDamage : TrainCombatConfig::BasicAttackDamage)), 17, bDodgeAttack ? Accent : TextWhite);
			Text(Layer + 2, X + 8.f, SlotY + 46.f, bDodgeAttack ? TEXT("闪避攻击") : TEXT("普攻"), 10, bDodgeAttack ? Accent : TextDim);
		}
		// Q
		{
			const float X = Xs[1];
			Box(Layer + 1, X, SlotY, SlotW, SlotH, BarBg);
			Text(Layer + 2, X + 8.f, SlotY + 5.f, TEXT("Q"), 10, QRemaining > 0.f ? TextDim : Accent);
			if (QRemaining > 0.f)
			{
				Text(Layer + 2, X + 8.f, SlotY + 20.f, FString::Printf(TEXT("%.1f"), QRemaining), 17, Cyan);
				Text(Layer + 2, X + 8.f, SlotY + 46.f, TEXT("技能一 · 冷却"), 10, TextDim);
			}
			else
			{
				Text(Layer + 2, X + 8.f, SlotY + 20.f, TEXT("就绪"), 14, TextWhite);
				Text(Layer + 2, X + 8.f, SlotY + 46.f, TEXT("技能一 · 250"), 10, TextDim);
			}
		}
		// Shift
		{
			const float X = Xs[2];
			const bool bEnough = Stamina >= TrainCombatConfig::DodgeStaminaCost;
			Box(Layer + 1, X, SlotY, SlotW, SlotH, bEnough ? BarBg : FLinearColor(0.10f, 0.11f, 0.13f, 0.9f));
			Text(Layer + 2, X + 8.f, SlotY + 5.f, TEXT("Shift"), 10, bEnough ? TextDim : FLinearColor(0.42f, 0.44f, 0.48f));
			Text(Layer + 2, X + 8.f, SlotY + 20.f, FString::Printf(TEXT("%d"), FMath::RoundToInt(TrainCombatConfig::DodgeStaminaCost)), 17, bEnough ? Accent : FLinearColor(0.42f, 0.44f, 0.48f));
			Text(Layer + 2, X + 8.f, SlotY + 46.f, bEnough ? TEXT("闪避") : TEXT("耐力不足"), 10, bEnough ? TextDim : FLinearColor(0.42f, 0.44f, 0.48f));
		}
		Layer += 4;
	}

	// ---------------- D 事件日志（左下，F1） ----------------
	if (PC->IsLogVisible() && GameState)
	{
		const float PanelX = 20.f, PanelY = 768.f, PanelW = 470.f, PanelH = 114.f;
		Box(Layer, PanelX, PanelY, PanelW, PanelH, PanelBg);
		Text(Layer + 1, PanelX + 12.f, PanelY + 6.f, TEXT("D 事件日志（F1）"), 14, TextWhite);
		TextRight(Layer + 1, PanelX + PanelW - 12.f, PanelY + 9.f, TEXT("默认开"), 10, TextDim);

		float Y = PanelY + 30.f;
		const int32 Num = GameState->LogEntries.Num();
		if (Num == 0)
		{
			Text(Layer + 1, PanelX + 12.f, Y, TEXT("（暂无事件）"), 10, TextDim);
		}
		for (int32 i = 0; i < Num; ++i)
		{
			const FTrainLogEntry& Entry = GameState->LogEntries[i];
			Text(Layer + 1, PanelX + 12.f, Y, FString::Printf(TEXT("%s  %s"), *FormatLogTime(Entry.TimeSeconds), *Entry.Text), 11, Entry.Color);
			Y += 16.f;
		}
		Layer += 2;
	}

	// ---------------- E 调试开关（右上） ----------------
	{
		Box(Layer, 1250.f, 14.f, 334.f, 96.f, PanelBg);
		Text(Layer + 1, 1262.f, 19.f, TEXT("E 调试开关"), 15, TextWhite);
		const FLinearColor OnColor = Accent;
		const FLinearColor OffColor(0.45f, 0.47f, 0.52f, 1.f);
		Text(Layer + 1, 1262.f, 42.f, FString::Printf(TEXT("F1 事件日志：%s"), PC->IsLogVisible() ? TEXT("开") : TEXT("关")), 12, PC->IsLogVisible() ? OnColor : OffColor);
		Text(Layer + 1, 1262.f, 60.f, FString::Printf(TEXT("F2 伤害数字：%s"), PC->IsDamageNumbersVisible() ? TEXT("开") : TEXT("关")), 12, PC->IsDamageNumbersVisible() ? OnColor : OffColor);
		Text(Layer + 1, 1262.f, 78.f, FString::Printf(TEXT("F3 无敌帧标记：%s"), PC->IsInvincibleMarkerVisible() ? TEXT("开") : TEXT("关")), 12, PC->IsInvincibleMarkerVisible() ? OnColor : OffColor);
		Layer += 2;
	}

	// ---------------- 伤害数字飘字（F2） ----------------
	if (GameState && PC->IsDamageNumbersVisible())
	{
		const float Now = World->GetTimeSeconds();
		for (const FTrainDamageNumberEntry& Entry : GameState->DamageNumbers)
		{
			const float Age = Now - Entry.SpawnTime;
			if (Age < 0.f || Age > Entry.Lifetime)
			{
				continue;
			}
			const float Alpha = 1.f - Age / Entry.Lifetime;
			const FVector WorldLoc = Entry.WorldLocation + FVector(0.f, 0.f, 30.f + 50.f * (Age / Entry.Lifetime));
			FVector2D ScreenPos;
			if (!PC->ProjectWorldLocationToScreen(WorldLoc, ScreenPos, true))
			{
				continue;
			}

			const FVector2f LocalPos = AllottedGeometry.AbsoluteToLocal(FVector2f(ScreenPos.X, ScreenPos.Y));
			FLinearColor Color = TextWhite;
			if (Entry.Kind == 1)
			{
				Color = Accent;
			}
			else if (Entry.Kind == 2)
			{
				Color = Cyan;
			}
			Color.A = Alpha;

			const FString Str = FString::Printf(TEXT("-%d"), Entry.Amount);
			const int32 FontSize = FMath::Max(10, FMath::RoundToInt(18.f * Scale));
			const FPaintGeometry PG = AllottedGeometry.ToPaintGeometry(FVector2f(160.f, 40.f), FSlateLayoutTransform(LocalPos - FVector2f(22.f, 14.f)));
			FSlateDrawElement::MakeText(OutDrawElements, Layer + 3, PG, Str, GetFont(FontSize), ESlateDrawEffect::None, Color);
		}
		Layer += 3;
	}

	// ---------------- 无敌帧标记（F3，本机英雄身上） ----------------
	if (PC->IsInvincibleMarkerVisible() && Hero && Hero->GetInvincibleRemaining() > 0.f)
	{
		FVector2D ScreenPos;
		if (PC->ProjectWorldLocationToScreen(Hero->GetActorLocation() + FVector(0.f, 0.f, 110.f), ScreenPos, true))
		{
			const FVector2f Center = AllottedGeometry.AbsoluteToLocal(FVector2f(ScreenPos.X, ScreenPos.Y));
			const float Half = 34.f * Scale;
			const FPaintGeometry PG = AllottedGeometry.ToPaintGeometry(FVector2f(Half * 2.f, Half * 2.f), FSlateLayoutTransform(Center - FVector2f(Half, Half)));
			const FLinearColor MarkColor(0.35f, 0.85f, 1.f, 0.45f);
			FSlateDrawElement::MakeBox(OutDrawElements, Layer + 3, PG, &WhiteBrush, ESlateDrawEffect::None, MarkColor);

			const FString Str = FString::Printf(TEXT("无敌帧 %.1fs"), Hero->GetInvincibleRemaining());
			const int32 FontSize = FMath::Max(10, FMath::RoundToInt(14.f * Scale));
			const FPaintGeometry TextPG = AllottedGeometry.ToPaintGeometry(FVector2f(160.f, 30.f), FSlateLayoutTransform(Center - FVector2f(24.f, Half + 22.f)));
			FSlateDrawElement::MakeText(OutDrawElements, Layer + 4, TextPG, Str, GetFont(FontSize), ESlateDrawEffect::None, Cyan);
		}
		Layer += 4;
	}

	return Layer + 1;
}
