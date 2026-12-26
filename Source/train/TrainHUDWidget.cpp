#include "TrainHUDWidget.h"
#include "TrainPlayerController.h"
#include "TrainBaseHero.h"
#include "TrainBaseEnemy.h"
#include "TrainAICompanion.h"
#include "TrainShadowProxy.h"
#include "TrainGameState.h"
#include "TrainPlayerState.h"
#include "TrainAttributeSet.h"
#include "TrainSession.h"
#include "TrainProfile.h"
#include "Engine/GameInstance.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Fonts/CompositeFont.h"
#include "Misc/Paths.h"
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
		// 引擎自带 DroidSansFallback 支持中文；必须给出存在的完整路径，否则运行时读不到裸文件名
		const FString FallbackPath = FPaths::ConvertRelativePathToFull(FPaths::EngineContentDir() / TEXT("Slate/Fonts/DroidSansFallback.ttf"));
		Composite->FallbackTypeface.Typeface.AppendFont(TEXT("Regular"), FallbackPath, EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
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
		const bool bInDungeonMap = World->GetMapName().Contains(TEXT("L_CombatDungeon"));
		Box(Layer, 16.f, 14.f, 330.f, 44.f, PanelBg);
		Text(Layer + 1, 26.f, 19.f, FString::Printf(TEXT("构建 demo-s6 · %s"), bInDungeonMap ? TEXT("L_CombatDungeon") : TEXT("L_CombatGym")), 14, TextWhite);
		Text(Layer + 1, 26.f, 38.f, FString::Printf(TEXT("FPS %d · 帧时间 %.1f ms · 每客户端一份 HUD"), Fps, World->GetDeltaSeconds() * 1000.f), 10, TextDim);
		Layer += 2;
	}

	// ---------------- A 目标（顶部居中） ----------------
	// S4：副本世界显示 Boss 生命/韧性/虚弱/计时/波次/复活次数与预警；大世界沿用锁定目标。
	if (GameState && GameState->IsInDungeon())
	{
		const int32 Wave = GameState->GetDungeonWave();
		const float TimeLeft = FMath::Max(0.f, GameState->GetDungeonTimeRemaining());
		const FString TimeStr = FString::Printf(TEXT("%02d:%02d"), FMath::FloorToInt(TimeLeft / 60.f), FMath::FloorToInt(FMath::Fmod(TimeLeft, 60.f)));
		if (GameState->IsBossActive() && GameState->GetBossMaxHealth() > 0.f)
		{
			const float BHealth = GameState->GetBossHealth();
			const float BMax = FMath::Max(1.f, GameState->GetBossMaxHealth());
			const float BTough = GameState->GetBossToughness();
			const float BMaxTough = FMath::Max(1.f, GameState->GetBossMaxToughness());
			const float HpRatio = FMath::Clamp(BHealth / BMax, 0.f, 1.f);
			const float ToughRatio = FMath::Clamp(BTough / BMaxTough, 0.f, 1.f);
			Box(Layer, 570.f, 14.f, 460.f, 94.f, PanelBg);
			Text(Layer + 1, 584.f, 18.f, FString::Printf(TEXT("目标 · 第 %d/3 波 · %s"), Wave, *GameState->GetBossId()), 14, Accent);
			TextRight(Layer + 1, 1016.f, 20.f, TEXT("服务器权威 · 各客户端一致"), 9, TextDim);
			Box(Layer + 1, 584.f, 40.f, 432.f, 16.f, BarBg);
			if (HpRatio > 0.f)
			{
				Box(Layer + 2, 584.f, 40.f, 432.f * HpRatio, 16.f, Red);
			}
			TextRight(Layer + 3, 1010.f, 41.f, FString::Printf(TEXT("%d / %d"), FMath::RoundToInt(BHealth), FMath::RoundToInt(BMax)), 10, TextWhite);
			Box(Layer + 1, 584.f, 60.f, 432.f, 10.f, BarBg);
			if (ToughRatio > 0.f)
			{
				Box(Layer + 2, 584.f, 60.f, 432.f * ToughRatio, 10.f, Amber);
			}
			TextRight(Layer + 3, 1010.f, 57.f, FString::Printf(TEXT("韧性 %d / %d"), FMath::RoundToInt(BTough), FMath::RoundToInt(BMaxTough)), 9, TextWhite);
			FString Sub = FString::Printf(TEXT("Boss %s · 副本剩余 %s · 波次 %d/3 · 队伍复活 %d/%d"), *GameState->GetBossDisplayName(), *TimeStr, Wave, GameState->GetDungeonRevivesRemaining(), GameState->GetDungeonRevivesMax());
			if (GameState->GetBossWeakRemaining() > 0.f)
			{
				Sub += FString::Printf(TEXT(" · 虚弱 %.1fs"), GameState->GetBossWeakRemaining());
			}
			Text(Layer + 3, 584.f, 78.f, Sub, 10, GameState->GetBossWeakRemaining() > 0.f ? Cyan : TextDim);
			Layer += 4;
		}
		else
		{
			Box(Layer, 570.f, 14.f, 460.f, 64.f, PanelBg);
			Text(Layer + 1, 584.f, 18.f, FString::Printf(TEXT("副本 · 第 %d/3 波%s"), Wave, GameState->IsDungeonCleared() ? TEXT(" · 已通关") : TEXT("")), 14, Accent);
			TextRight(Layer + 1, 1016.f, 20.f, TEXT("服务器权威 · 各客户端一致"), 9, TextDim);
			Text(Layer + 2, 584.f, 44.f, FString::Printf(TEXT("副本剩余 %s · 剩余敌人 %d · 队伍复活 %d/%d"), *TimeStr, GameState->GetDungeonWaveEnemiesRemaining(), GameState->GetDungeonRevivesRemaining(), GameState->GetDungeonRevivesMax()), 10, TextWhite);
			Layer += 3;
		}
	}
	else if (Hero && Target && Target->IsAlive() && GameState)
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
		Text(Layer + 3, 514.f, 856.f, FString::Printf(TEXT("耐力 %d / %d · 闪避消耗 %d"), FMath::RoundToInt(Stamina), FMath::RoundToInt(MaxStamina), FMath::RoundToInt(Hero->GetDodgeStaminaCost())), 10, TextDim);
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
			Text(Layer + 2, X + 8.f, SlotY + 20.f, FString::Printf(TEXT("%d"), FMath::RoundToInt(bDodgeAttack ? Hero->GetDodgeAttackDamage() : Hero->GetBasicAttackDamage())), 17, bDodgeAttack ? Accent : TextWhite);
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
				Text(Layer + 2, X + 8.f, SlotY + 46.f, FString::Printf(TEXT("技能一 · %d"), FMath::RoundToInt(Hero->GetQSkillDamage())), 10, TextDim);
			}
		}
		// Shift
		{
			const float X = Xs[2];
			const float DodgeCost = Hero->GetDodgeStaminaCost();
			const bool bEnough = Stamina >= DodgeCost;
			Box(Layer + 1, X, SlotY, SlotW, SlotH, bEnough ? BarBg : FLinearColor(0.10f, 0.11f, 0.13f, 0.9f));
			Text(Layer + 2, X + 8.f, SlotY + 5.f, TEXT("Shift"), 10, bEnough ? TextDim : FLinearColor(0.42f, 0.44f, 0.48f));
			Text(Layer + 2, X + 8.f, SlotY + 20.f, FString::Printf(TEXT("%d"), FMath::RoundToInt(DodgeCost)), 17, bEnough ? Accent : FLinearColor(0.42f, 0.44f, 0.48f));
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

	// ---------------- F 队伍与入口交互（S2 增补；S3 进度/AI/虚影；S4 副本状态/倒地） ----------------
	const UTrainSessionSubsystem* Session = PC->GetGameInstance() ? PC->GetGameInstance()->GetSubsystem<UTrainSessionSubsystem>() : nullptr;
	if (Session && !Session->ShouldShowStartupMenu())
	{
		const float PanelX = 20.f, PanelY = 170.f, PanelW = 420.f;
		TArray<FTrainSessionMember> Members;
		Session->GetMembers(Members);
		TArray<FTrainAICompanionInfo> AIs;
		Session->GetAICompanionInfos(AIs);
		const bool bApplicant = Session->IsLocalApplicant();
		const bool bInTeam = Session->IsInTeam() && !bApplicant;
		const int32 TotalInTeam = Members.Num() + AIs.Num();

		// 队友/成员行（最多 3 行：真人队友 + AI 队友，自身不列）。
		TArray<FString> MemberLines;
		for (const FTrainSessionMember& M : Members)
		{
			if (!M.bIsSelf && MemberLines.Num() < 3)
			{
				const FString Role = M.bIsHost ? TEXT("房主") : TEXT("成员");
				const FString State = M.bDowned
					? FString::Printf(TEXT("倒地 %.1fs"), M.DownedElapsed)
					: FString::Printf(TEXT("%s · 生命 %d/%d"), M.bReady ? TEXT("已准备") : TEXT("未准备"), FMath::RoundToInt(M.Health), FMath::RoundToInt(M.MaxHealth));
				MemberLines.Add(FString::Printf(TEXT("[%s] %s · %s · %s"), *Role, *M.ProfileId, *M.HeroName, *State));
			}
		}
		for (const FTrainAICompanionInfo& A : AIs)
		{
			if (MemberLines.Num() < 3)
			{
				const FString AIDetail = GameState && GameState->IsInDungeon() && A.StateText.Contains(TEXT("倒地"))
					? FString::Printf(TEXT("[AI] %s · %s（队友靠近按住 F 救援，消耗 1 次队伍复活）"), *A.DisplayName, *A.StateText)
					: FString::Printf(TEXT("[AI] %s · %s · 生命 %d/%d"), *A.DisplayName, *A.StateText, FMath::RoundToInt(A.Health), FMath::RoundToInt(A.MaxHealth));
				MemberLines.Add(AIDetail);
			}
		}

		FString ProgressLine;
		const UTrainProfileSubsystem* Profile = PC->GetGameInstance()->GetSubsystem<UTrainProfileSubsystem>();
		if ((bInTeam || (GameState && GameState->IsInDungeon())) && GameState)
		{
			const FTrainWorldProgress& WP = GameState->GetSharedWorldProgress();
			ProgressLine = FString::Printf(TEXT("进度来源：房主存档 Host（Lv.%d · 击败 %d · 伤害 %d）"), WP.Level, WP.DummyKills, WP.TotalDamage);
		}
		else if (bApplicant)
		{
			ProgressLine = FString::Printf(TEXT("虚影代理：等待房主接受（剩余 %.1fs）"), Session->GetLocalApplicantRemaining());
		}
		else if (Profile && Profile->HasProfile())
		{
			const FTrainWorldProgress& WP = Profile->GetData().WorldProgress;
			ProgressLine = FString::Printf(TEXT("进度：Lv.%d · 击败 %d · 伤害 %d（自身档案）"), WP.Level, WP.DummyKills, WP.TotalDamage);
		}

		int32 HintLines = 0;
		if (!bInTeam && !bApplicant)
		{
			HintLines = 2;
		}
		else if (MemberLines.Num() == 0)
		{
			HintLines = 2;
		}
		// S5：始终追加一行键位/邮件提示（B 键角色界面 + 邮件（N）未领取提醒）。
		HintLines += 1;
		const float PanelH = 58.f + (ProgressLine.IsEmpty() ? 0.f : 18.f) + MemberLines.Num() * 22.f + HintLines * 18.f;
		Box(Layer, PanelX, PanelY, PanelW, PanelH, PanelBg);

		FString Header = TEXT("F 队伍（个人世界 · 未组队）");
		if (Session->IsHosting())
		{
			Header = FString::Printf(TEXT("F 队伍（房主世界 · %d/%d）"), TotalInTeam, UTrainSessionSubsystem::MaxPlayers);
		}
		else if (Session->GetState() == ETrainSessionState::ConnectedClient)
		{
			Header = bApplicant
				? FString::Printf(TEXT("F 队伍（虚影代理 · 等待房主接受）"))
				: FString::Printf(TEXT("F 队伍（房主世界 · %d/%d）"), TotalInTeam, UTrainSessionSubsystem::MaxPlayers);
		}
		Text(Layer + 1, PanelX + 12.f, PanelY + 6.f, Header, 13, Accent);
		float Y = PanelY + 28.f;
		if (!ProgressLine.IsEmpty())
		{
			Text(Layer + 1, PanelX + 12.f, Y, ProgressLine, 10, TextDim);
			Y += 18.f;
		}
		if (MemberLines.Num() > 0)
		{
			for (const FString& Line : MemberLines)
			{
				Text(Layer + 1, PanelX + 12.f, Y, Line, 10, TextWhite);
				Y += 22.f;
			}
		}
		else if (bApplicant)
		{
			Text(Layer + 1, PanelX + 12.f, Y, TEXT("T：队伍面板（可取消申请）"), 10, TextDim);
			Y += 18.f;
			Text(Layer + 1, PanelX + 12.f, Y, TEXT("P：组队平台（只读状态）"), 10, TextDim);
		}
		else if (!bInTeam)
		{
			const int32 RequiredGlory = GameState ? FMath::RoundToInt(GameState->GetDungeonRequiredGlory()) : 10;
			Text(Layer + 1, PanelX + 12.f, Y, FString::Printf(TEXT("F：队伍列表（3m 内 · 要求荣耀装等 %d） · G：单人副本"), RequiredGlory), 10, TextDim);
			Y += 18.f;
			Text(Layer + 1, PanelX + 12.f, Y, TEXT("P：组队平台 · T：队伍面板（定位/准备/开始副本）"), 10, TextDim);
			Y += 18.f;
		}
		else
		{
			Text(Layer + 1, PanelX + 12.f, Y, TEXT("P：组队平台 · T：队伍面板（定位/准备/开始副本）"), 10, TextDim);
			Y += 18.f;
			Text(Layer + 1, PanelX + 12.f, Y, TEXT("F：入口创建队伍/交互 · G：单人副本（需在入口 3m 内）"), 10, TextDim);
			Y += 18.f;
		}
		{
			const int32 MailCount = (Profile && Profile->HasProfile()) ? Profile->GetData().Mailbox.Num() : 0;
			const FString CharacterKeyLine = MailCount > 0
				? FString::Printf(TEXT("B：角色界面 · 邮件（%d）未领取提醒"), MailCount)
				: FString(TEXT("B：角色界面（A 属性 / B 技能 / C 装备 / D 铭文）"));
			Text(Layer + 1, PanelX + 12.f, Y, CharacterKeyLine, 10, MailCount > 0 ? Amber : TextDim);
			Y += 18.f;
		}
		Layer += 2;

		// AI 队友读条复活进度条（玩家对 AI 或 AI 对玩家）。
		if (Hero && Hero->IsPlayerRevivingAI())
		{
			const float Progress = FMath::Clamp(Hero->GetReviveAIProgress(), 0.f, 1.f);
			Box(Layer, 560.f, 640.f, 480.f, 34.f, FLinearColor(0.05f, 0.07f, 0.10f, 0.92f));
			Box(Layer + 1, 572.f, 660.f, 456.f, 8.f, BarBg);
			Box(Layer + 2, 572.f, 660.f, 456.f * Progress, 8.f, Cyan);
			Text(Layer + 3, 572.f, 646.f, FString::Printf(TEXT("正在复活 AI 队友… 剩余 %.1fs（松开 F 中断）"), Hero->GetReviveAIRemaining()), 11, TextWhite);
			Layer += 4;
		}

		// 顶部可读横幅（一次性事件提示）
		const FString Banner = Session->GetBannerText();
		if (!Banner.IsEmpty())
		{
			// S5：开箱结果等多行提示（按行渲染，横幅高度随行数增长）。
			TArray<FString> BannerLines;
			Banner.ParseIntoArrayLines(BannerLines, false);
			const int32 LineCount = FMath::Max(1, BannerLines.Num());
			const float BannerH = 24.f + LineCount * 20.f;
			Box(Layer, 380.f, 80.f, 760.f, BannerH, FLinearColor(0.05f, 0.07f, 0.10f, 0.92f));
			float LineY = 88.f;
			for (const FString& BannerLine : BannerLines)
			{
				Text(Layer + 1, 396.f, LineY, BannerLine, 14, Accent);
				LineY += 20.f;
			}
			Layer += 2;
		}

		// 交互提示条（入口附近）
		const FString Hint = Session->GetInteractionHint(Hero);
		if (!Hint.IsEmpty())
		{
			Box(Layer, 540.f, 700.f, 520.f, 40.f, FLinearColor(0.05f, 0.07f, 0.10f, 0.92f));
			Text(Layer + 1, 556.f, 710.f, Hint, 13, Accent);
			Layer += 2;
		}
	}

	// ---------------- S4：Boss 预警 / 倒地自救与救援 / 退出请求 / 大世界阵亡 ----------------
	if (GameState && Hero && World)
	{
		if (GameState->IsInDungeon())
		{
			// Boss 招式预警横幅（前摇期间）。
			const FString Telegraph = GameState->GetBossTelegraphText();
			if (!Telegraph.IsEmpty() && GameState->GetBossTelegraphRemaining() > 0.f)
			{
				Box(Layer, 430.f, 112.f, 740.f, 40.f, FLinearColor(0.30f, 0.06f, 0.05f, 0.92f));
				Text(Layer + 1, 446.f, 122.f, FString::Printf(TEXT("预警：%s（前摇 %.1fs）"), *Telegraph, GameState->GetBossTelegraphRemaining()), 14, FLinearColor(1.f, 0.72f, 0.35f));
				Layer += 2;
			}

			// 自身倒地：自救倒计时与救援提示。
			if (Hero->IsDowned())
			{
				const float DownedRemain = Hero->GetDownedRemaining();
				const float Elapsed = Hero->GetDownedElapsed();
				Box(Layer, 500.f, 690.f, 600.f, 70.f, FLinearColor(0.28f, 0.06f, 0.06f, 0.92f));
				Text(Layer + 1, 516.f, 700.f, FString::Printf(TEXT("你已倒地（已过 %.1fs / 保护 %.1fs）"), Elapsed, DownedRemain), 15, FLinearColor(1.f, 0.75f, 0.45f));
				if (DownedRemain > 0.f)
				{
					Text(Layer + 1, 516.f, 726.f, FString::Printf(TEXT("等待保护结束（剩余 %.1fs）后可 F 自救，或队友按住 F 救援"), DownedRemain), 11, TextWhite);
				}
				else
				{
					Text(Layer + 1, 516.f, 726.f, TEXT("F：自救（消耗 1 次队伍复活）· 队友按住 F 可救援（受击/离开/倒地中断）"), 11, TextWhite);
				}
				Layer += 2;
			}
			else if (Hero->IsRescuingHero())
			{
				const float Progress = FMath::Clamp(Hero->GetRescueProgress(), 0.f, 1.f);
				const ATrainBaseHero* Rt = Hero->GetRescueTarget();
				const FString TargetName = Rt && Rt->GetController() && Rt->GetController()->PlayerState ? Cast<ATrainPlayerState>(Rt->GetController()->PlayerState)->GetProfileId() : FString(TEXT("队友"));
				Box(Layer, 560.f, 640.f, 480.f, 34.f, FLinearColor(0.05f, 0.07f, 0.10f, 0.92f));
				Box(Layer + 1, 572.f, 660.f, 456.f, 8.f, BarBg);
				Box(Layer + 2, 572.f, 660.f, 456.f * Progress, 8.f, Green);
				Text(Layer + 3, 572.f, 646.f, FString::Printf(TEXT("正在救援 %s… 剩余 %.1fs（受击/离开/倒地中断）"), *TargetName, Hero->GetRescueRemaining()), 11, TextWhite);
				Layer += 4;
			}

			// 通关后：房主看到成员退出请求提示。
			const FString ExitReq = GameState->GetExitRequestProfileId();
			if (GameState->IsDungeonCleared() && !ExitReq.IsEmpty() && Session && Session->IsHosting())
			{
				Box(Layer, 450.f, 120.f, 700.f, 36.f, FLinearColor(0.05f, 0.07f, 0.10f, 0.92f));
				Text(Layer + 1, 466.f, 128.f, FString::Printf(TEXT("%s 请求退出副本，请在出口按 F 确认"), *ExitReq), 12, Accent);
				Layer += 2;
			}
		}
		else if (!Hero->IsAlive() && !Hero->IsDowned())
		{
			// 大世界阵亡：F 立即复活于初始出生点。
			Box(Layer, 560.f, 690.f, 480.f, 52.f, FLinearColor(0.28f, 0.06f, 0.06f, 0.92f));
			Text(Layer + 1, 574.f, 700.f, TEXT("英雄已阵亡"), 14, FLinearColor(1.f, 0.75f, 0.45f));
			Text(Layer + 1, 574.f, 722.f, TEXT("按 F 立即复活于初始出生点（不消耗副本复活次数）"), 11, TextWhite);
			Layer += 2;
		}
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
