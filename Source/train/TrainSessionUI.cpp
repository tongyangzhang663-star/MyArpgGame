#include "TrainSessionUI.h"
#include "TrainSession.h"
#include "TrainProfile.h"
#include "TrainGameState.h"
#include "TrainGameMode.h"
#include "TrainGameData.h"
#include "TrainTableRows.h"
#include "TrainAICompanion.h"
#include "TrainShadowProxy.h"
#include "TrainPlayerState.h"
#include "TrainPlayerController.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerState.h"
#include "Framework/Application/SlateApplication.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Input/SSpinBox.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateBrush.h"
#include "Brushes/SlateColorBrush.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Fonts/CompositeFont.h"
#include "Misc/Paths.h"
#include "Input/Reply.h"
#include "Input/Events.h"

namespace
{
	FLinearColor HexColor(uint8 R, uint8 G, uint8 B, float A = 1.f)
	{
		FLinearColor C = FLinearColor::FromSRGBColor(FColor(R, G, B));
		C.A = A;
		return C;
	}

	const FLinearColor UiWhite = FLinearColor::White;
	const FLinearColor UiNavy = HexColor(27, 58, 92);
	const FLinearColor UiOrange = HexColor(232, 97, 26);
	const FLinearColor UiText = HexColor(52, 64, 80);
	const FLinearColor UiMuted = HexColor(120, 134, 150);
	const FLinearColor UiBorder = HexColor(208, 218, 230);
	const FLinearColor UiCardBg = HexColor(250, 251, 253);
	const FLinearColor UiBg = HexColor(237, 242, 247);
	// 按钮底色（Slate 默认按钮画刷）偏暗，按钮内文字统一用浅色，保证可读。
	const FLinearColor UiButtonText = HexColor(245, 247, 250);
	const FLinearColor UiButtonTextActive = HexColor(255, 196, 130);
	const FLinearColor UiButtonTextDisabled = HexColor(206, 214, 224);
	const FLinearColor UiButtonAccept = HexColor(150, 240, 180);

	FSlateFontInfo UiFont(const float Size, const bool bBold = false)
	{
		static TSharedPtr<FCompositeFont> Composite;
		if (!Composite.IsValid())
		{
			TSharedRef<const FCompositeFont> Base = FCoreStyle::GetDefaultFont();
			Composite = MakeShared<FCompositeFont>(*Base);
			// 引擎自带 DroidSansFallback 支持中文（与 HUD 一致）；使用存在的完整路径
			const FString FallbackPath = FPaths::ConvertRelativePathToFull(FPaths::EngineContentDir() / TEXT("Slate/Fonts/DroidSansFallback.ttf"));
			Composite->FallbackTypeface.Typeface.AppendFont(TEXT("Regular"), FallbackPath, EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
		}
		return FSlateFontInfo(Composite, Size, bBold ? TEXT("Bold") : TEXT("Regular"));
	}

	TSharedRef<SWidget> MakeText(const FString& InText, const float Size, const FLinearColor& Color, const bool bWrap = false)
	{
		return SNew(STextBlock)
			.Text(FText::FromString(InText))
			.Font(UiFont(Size))
			.ColorAndOpacity(FSlateColor(Color))
			.AutoWrapText(bWrap);
	}

	// BorderImage 只保存指针，画刷必须常驻；这里用函数内静态画刷供所有面板共享。
	const FSlateBrush* SectionBrush()
	{
		static const FSlateRoundedBoxBrush Brush(UiWhite, 8.f, UiBorder, 1.f);
		return &Brush;
	}
	const FSlateBrush* BackgroundBrush()
	{
		static const FSlateColorBrush Brush(UiBg);
		return &Brush;
	}
	const FSlateBrush* BigCardBrush()
	{
		static const FSlateRoundedBoxBrush Brush(UiWhite, 14.f, UiBorder, 1.5f);
		return &Brush;
	}
	const FSlateBrush* VersionBrush()
	{
		static const FSlateRoundedBoxBrush Brush(FLinearColor::White, 12.f, UiOrange, 1.f);
		return &Brush;
	}
	const FSlateBrush* OverlayBrush()
	{
		static const FSlateColorBrush Brush(HexColor(10, 18, 28, 0.55f));
		return &Brush;
	}
	const FSlateBrush* PanelBrush()
	{
		static const FSlateRoundedBoxBrush Brush(UiWhite, 12.f, UiBorder, 1.5f);
		return &Brush;
	}
	const FSlateBrush* MemberCardBrush()
	{
		static const FSlateRoundedBoxBrush Brush(HexColor(252, 253, 254), 6.f, HexColor(226, 232, 240), 1.f);
		return &Brush;
	}
	const FSlateBrush* MemberRowBrush()
	{
		static const FSlateRoundedBoxBrush Brush(HexColor(247, 250, 253), 6.f, HexColor(208, 218, 230), 1.f);
		return &Brush;
	}

	FString TierLabel(const ETrainQualityTier Tier)
	{
		switch (Tier)
		{
		case ETrainQualityTier::Low: return TEXT("低");
		case ETrainQualityTier::Medium: return TEXT("中");
		case ETrainQualityTier::High: return TEXT("高");
		default: return TEXT("低");
		}
	}

	UTrainProfileSubsystem* GetProfileOf(const UTrainSessionSubsystem* Session)
	{
		UGameInstance* GI = Session ? Session->GetGameInstance() : nullptr;
		return GI ? GI->GetSubsystem<UTrainProfileSubsystem>() : nullptr;
	}

	/** 分区卡片：左侧橙色编号 + 标题 + 内容。 */
	TSharedRef<SWidget> MakeSection(const FString& Tag, const FString& Title, const TSharedRef<SWidget>& Content)
	{
		return SNew(SBorder)
			.BorderImage(SectionBrush())
			.Padding(FMargin(12.f, 8.f))
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 6, 0)
					[
						MakeText(Tag, 12.f, UiOrange)
					]
					+ SHorizontalBox::Slot().AutoWidth()
					[
						MakeText(Title, 12.f, UiNavy)
					]
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					Content
				]
			];
	}

	/** 画质档 低/中/高 按钮行（共用）。 */
	TSharedRef<SWidget> BuildQualityButtons(TArray<ETrainQualityTier>& TierValues, TSharedPtr<STextBlock> TierLabels[3], TFunction<void(ETrainQualityTier)> OnTier)
	{
		TierValues = { ETrainQualityTier::Low, ETrainQualityTier::Medium, ETrainQualityTier::High };
		TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
		for (int32 i = 0; i < 3; ++i)
		{
			const ETrainQualityTier Tier = TierValues[i];
			Row->AddSlot().AutoWidth().Padding(i == 0 ? 0.f : 4.f, 0.f, 0.f, 0.f)
			[
				SNew(SButton)
				.ButtonColorAndOpacity(FSlateColor(HexColor(240, 244, 248)))
				.ContentPadding(FMargin(14.f, 5.f))
				.OnClicked_Lambda([OnTier, Tier]()
				{
					OnTier(Tier);
					return FReply::Handled();
				})
				[
					SAssignNew(TierLabels[i], STextBlock)
					.Text(FText::FromString(TierLabel(Tier)))
					.Font(UiFont(11.f))
					.ColorAndOpacity(FSlateColor(UiButtonText))
				]
			];
		}
		return Row;
	}

	void RefreshTierLabels(const UTrainProfileSubsystem* Profile, const TArray<ETrainQualityTier>& TierValues, TSharedPtr<STextBlock> TierLabels[3])
	{
		const ETrainQualityTier Current = (Profile && Profile->HasProfile()) ? Profile->GetData().Settings.QualityTier : ETrainQualityTier::Low;
		for (int32 i = 0; i < 3 && TierLabels[i].IsValid(); ++i)
		{
			const bool bActive = TierValues.IsValidIndex(i) && TierValues[i] == Current;
			TierLabels[i]->SetColorAndOpacity(FSlateColor(bActive ? UiButtonTextActive : UiButtonText));
		}
	}
}

// ---------------------------------------------------------------------------
// STrainStartupWidget
// ---------------------------------------------------------------------------

void STrainStartupWidget::Construct(const FArguments& InArgs)
{
	Session = InArgs._Session;
	SetCanTick(true);
	ProfileNameInput.Reset();

	ChildSlot
	[
		SNew(SBorder)
		.BorderImage(BackgroundBrush())
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		[
			SNew(SBox)
			.WidthOverride(920.f)
			[
				SNew(SBorder)
				.BorderImage(BigCardBrush())
				.Padding(FMargin(28.f, 20.f))
				[
					SNew(SVerticalBox)
					// 标题与版本
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().FillWidth(1.f)
						[
							SNew(SVerticalBox)
							+ SVerticalBox::Slot().AutoHeight()[ MakeText(TEXT("TRAIN ARPG"), 26.f, UiNavy) ]
							+ SVerticalBox::Slot().AutoHeight()[ MakeText(TEXT("求职 Demo · S2 数据与会话骨架"), 10.f, UiMuted) ]
						]
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
						[
							SNew(SBorder)
							.BorderImage(VersionBrush())
							.Padding(FMargin(12.f, 4.f))
							[
								MakeText(TEXT("v0.1.0"), 10.f, UiOrange)
							]
						]
					]
					// A 档案
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
					[
						MakeSection(TEXT("A"), TEXT("档案（每客户端独立）"),
							SNew(SVerticalBox)
							+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
							[
								SNew(SHorizontalBox)
								+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 6, 0).VAlign(VAlign_Center)
								[
									MakeText(TEXT("当前档案："), 11.f, UiNavy)
								]
								+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
								[
									SAssignNew(CurrentProfileText, STextBlock)
									.Font(UiFont(11.f))
									.ColorAndOpacity(FSlateColor(UiNavy))
									.AutoWrapText(true)
								]
							]
							+ SVerticalBox::Slot().AutoHeight().Padding(0, 2, 0, 4)
							[
								SNew(SHorizontalBox)
								+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 6, 0).VAlign(VAlign_Center)
								[
									MakeText(TEXT("新建 / 选择档案："), 11.f, UiNavy)
								]
								+ SHorizontalBox::Slot().FillWidth(1.f)
								[
									SAssignNew(ProfileInputBox, SEditableTextBox)
									.Font(UiFont(11.f))
									.HintText(FText::FromString(TEXT("输入 1–32 位：A-Z a-z 0-9 _ -")))
									.OnTextChanged(this, &STrainStartupWidget::OnProfileTextChanged)
								]
								+ SHorizontalBox::Slot().AutoWidth().Padding(8.f, 0, 0, 0)
								[
									SNew(SButton)
									.ButtonColorAndOpacity(FSlateColor(HexColor(240, 244, 248)))
									.ContentPadding(FMargin(14.f, 6.f))
									.OnClicked(this, &STrainStartupWidget::OnCreateOrSelectClicked)
									[
										MakeText(TEXT("创建并选中"), 11.f, UiButtonText)
									]
								]
							]
							+ SVerticalBox::Slot().AutoHeight().Padding(0, 2, 0, 0)
							[
								SAssignNew(ProfileListBox, SVerticalBox)
							]
						)
					]
					// B 进入个人世界
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
					[
						SNew(SButton)
						.ButtonColorAndOpacity(FSlateColor(UiNavy))
						.ContentPadding(FMargin(0.f, 12.f))
						.HAlign(HAlign_Center)
						.OnClicked(this, &STrainStartupWidget::OnEnterPersonalClicked)
						[
							SNew(SVerticalBox)
							+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ MakeText(TEXT("进入个人世界"), 16.f, UiWhite) ]
							+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ MakeText(TEXT("单人实例 · 使用当前档案 · 进入灰盒测试场 L_CombatGym"), 9.f, HexColor(200, 212, 228)) ]
						]
					]
					// C 加入房主世界
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
					[
						MakeSection(TEXT("C"), TEXT("加入房主世界（Listen Server）"),
							SNew(SVerticalBox)
							+ SVerticalBox::Slot().AutoHeight()
							[
								SNew(SHorizontalBox)
								+ SHorizontalBox::Slot().FillWidth(1.f)
								[
									SAssignNew(AddressInputBox, SEditableTextBox)
									.Font(UiFont(11.f))
									.HintText(FText::FromString(Session.IsValid() ? Session->GetLocalAddressString() : FString(TEXT("127.0.0.1:7777"))))
									.OnTextChanged(this, &STrainStartupWidget::OnAddressTextChanged)
								]
								+ SHorizontalBox::Slot().AutoWidth().Padding(8.f, 0, 0, 0)
								[
									SNew(SButton)
									.ButtonColorAndOpacity(FSlateColor(UiOrange))
									.ContentPadding(FMargin(30.f, 8.f))
									.OnClicked(this, &STrainStartupWidget::OnJoinClicked)
									[
										MakeText(TEXT("加入"), 12.f, UiWhite)
									]
								]
							]
							+ SVerticalBox::Slot().AutoHeight().Padding(0, 3, 0, 0)
							[
								MakeText(TEXT("PIE 自动填本机地址；连接失败/被拒绝/满员在 E 区显示可读原因"), 9.f, UiMuted)
							]
						)
					]
					// D 设置
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
					[
						MakeSection(TEXT("D"), TEXT("设置"),
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
							[
								BuildQualityButtons(TierValues, TierLabels, [this](ETrainQualityTier T) { OnTierClicked(T); })
							]
							+ SHorizontalBox::Slot().AutoWidth().Padding(16.f, 0, 4, 0).VAlign(VAlign_Center)
							[
								MakeText(TEXT("鼠标灵敏度："), 11.f, UiNavy)
							]
							+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
							[
								SAssignNew(SensitivitySpin, SSpinBox<float>)
								.MinValue(UTrainProfileSubsystem::MinMouseSensitivity)
								.MaxValue(UTrainProfileSubsystem::MaxMouseSensitivity)
								.Delta(0.1f)
								.MinDesiredWidth(90.f)
								.Font(UiFont(11.f))
								.Value_Lambda([this]() -> float
								{
									const UTrainProfileSubsystem* P = GetProfileOf(Session.Get());
									return (P && P->HasProfile()) ? P->GetData().Settings.MouseSensitivity : 1.0f;
								})
								.OnValueCommitted(this, &STrainStartupWidget::OnSensitivityCommitted)
							]
						)
					]
					// E 退出与可读提示
					+ SVerticalBox::Slot().AutoHeight()
					[
						MakeSection(TEXT("E"), TEXT("退出与可读提示"),
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().AutoWidth()
							[
								SNew(SButton)
								.ButtonColorAndOpacity(FSlateColor(HexColor(240, 244, 248)))
								.ContentPadding(FMargin(18.f, 6.f))
								.OnClicked(this, &STrainStartupWidget::OnExitClicked)
								[
									MakeText(TEXT("退出游戏"), 11.f, UiButtonText)
								]
							]
							+ SHorizontalBox::Slot().FillWidth(1.f).Padding(10.f, 0, 0, 0).VAlign(VAlign_Center)
							[
								SAssignNew(StatusText, STextBlock)
								.Text(FText::GetEmpty())
								.Font(UiFont(10.f))
								.ColorAndOpacity(FSlateColor(UiOrange))
								.AutoWrapText(true)
							]
						)
					]
				]
			]
		]
	];

	RefreshDynamic();
}

void STrainStartupWidget::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
	SCompoundWidget::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);
	RefreshDynamic();
}

FString STrainStartupWidget::BuildProfileLine() const
{
	const UTrainProfileSubsystem* Profile = GetProfileOf(Session.Get());
	if (Profile && Profile->HasProfile())
	{
		return FString::Printf(TEXT("%s（已选中）"), *Profile->GetProfileId());
	}
	return TEXT("未选择（新建或从已有档案中选择）");
}

FString STrainStartupWidget::BuildStatusLine() const
{
	if (Session.IsValid() && !Session->GetStatusMessage().IsEmpty())
	{
		return Session->GetStatusMessage();
	}
	const UTrainProfileSubsystem* Profile = GetProfileOf(Session.Get());
	if (Profile && !Profile->GetStatusMessage().IsEmpty())
	{
		return Profile->GetStatusMessage();
	}
	return TEXT("冷启动默认停在本界面；创建或选择档案后进入个人世界");
}

void STrainStartupWidget::RefreshDynamic()
{
	if (bRefreshing)
	{
		return;
	}
	bRefreshing = true;

	if (CurrentProfileText.IsValid())
	{
		CurrentProfileText->SetText(FText::FromString(BuildProfileLine()));
	}
	if (StatusText.IsValid())
	{
		StatusText->SetText(FText::FromString(BuildStatusLine()));
	}
	RefreshProfileList();
	RefreshTierLabels(GetProfileOf(Session.Get()), TierValues, TierLabels);

	if (Session.IsValid() && AddressInputBox.IsValid())
	{
		const FText Wanted = FText::FromString(Session->GetAddressInput());
		if (!AddressInputBox->GetText().EqualTo(Wanted))
		{
			AddressInputBox->SetText(Wanted);
		}
	}

	if (ProfileInputBox.IsValid())
	{
		const UTrainProfileSubsystem* Profile = GetProfileOf(Session.Get());
		if (ProfileNameInput.IsEmpty() && Profile && Profile->HasProfile() && ProfileInputBox->GetText().IsEmpty())
		{
			ProfileInputBox->SetText(FText::FromString(Profile->GetProfileId()));
		}
	}

	bRefreshing = false;
}

void STrainStartupWidget::RefreshProfileList()
{
	if (!ProfileListBox.IsValid())
	{
		return;
	}
	const UTrainProfileSubsystem* Profile = GetProfileOf(Session.Get());
	TArray<FString> Ids;
	if (Profile)
	{
		Profile->ListExistingProfiles(Ids);
	}
	const FString Signature = FString::Join(Ids, TEXT("|"));
	if (Signature == ProfileListSignature)
	{
		return;
	}
	ProfileListSignature = Signature;
	ProfileListBox->ClearChildren();
	if (Ids.Num() == 0)
	{
		ProfileListBox->AddSlot().AutoHeight()
		[
			MakeText(TEXT("（暂无已有档案，输入名称后点“创建并选中”）"), 9.f, UiMuted)
		];
		return;
	}
	for (const FString& Id : Ids)
	{
		ProfileListBox->AddSlot().AutoHeight().Padding(0, 1.f)
		[
			SNew(SButton)
			.ButtonColorAndOpacity(FSlateColor(HexColor(240, 244, 248)))
			.ContentPadding(FMargin(10.f, 3.f))
			.OnClicked_Lambda([this, Id]()
			{
				OnProfileButtonClicked(Id);
				return FReply::Handled();
			})
			[
				MakeText(FString::Printf(TEXT("选择已有档案：%s"), *Id), 10.f, UiButtonText)
			]
		];
	}
}

void STrainStartupWidget::OnProfileTextChanged(const FText& NewText)
{
	ProfileNameInput = NewText.ToString().TrimStartAndEnd();
}

void STrainStartupWidget::OnAddressTextChanged(const FText& NewText)
{
	if (!bRefreshing && Session.IsValid())
	{
		Session->SetAddressInput(NewText.ToString().TrimStartAndEnd());
	}
}

FReply STrainStartupWidget::OnCreateOrSelectClicked()
{
	if (!Session.IsValid())
	{
		return FReply::Handled();
	}
	UTrainProfileSubsystem* Profile = GetProfileOf(Session.Get());
	if (!Profile)
	{
		return FReply::Handled();
	}
	const FString Wanted = ProfileNameInput.IsEmpty() && ProfileInputBox.IsValid()
		? ProfileInputBox->GetText().ToString().TrimStartAndEnd()
		: ProfileNameInput;
	FString Err;
	if (!Profile->SelectOrCreateProfile(Wanted, Err))
	{
		Session->SetStatusMessage(Err);
		return FReply::Handled();
	}
	Session->SetStatusMessage(FString::Printf(TEXT("已选中档案 %s"), *Profile->GetProfileId()));
	if (ProfileInputBox.IsValid())
	{
		ProfileInputBox->SetText(FText::FromString(Profile->GetProfileId()));
	}
	return FReply::Handled();
}

void STrainStartupWidget::OnProfileButtonClicked(FString ProfileId)
{
	if (!Session.IsValid())
	{
		return;
	}
	UTrainProfileSubsystem* Profile = GetProfileOf(Session.Get());
	if (!Profile)
	{
		return;
	}
	FString Err;
	if (!Profile->SelectOrCreateProfile(ProfileId, Err))
	{
		Session->SetStatusMessage(Err);
		return;
	}
	ProfileNameInput = Profile->GetProfileId();
	if (ProfileInputBox.IsValid())
	{
		ProfileInputBox->SetText(FText::FromString(ProfileNameInput));
	}
	Session->SetStatusMessage(FString::Printf(TEXT("已选中档案 %s"), *Profile->GetProfileId()));
}

FReply STrainStartupWidget::OnEnterPersonalClicked()
{
	if (Session.IsValid())
	{
		Session->EnterPersonalWorld();
	}
	return FReply::Handled();
}

FReply STrainStartupWidget::OnJoinClicked()
{
	if (!Session.IsValid())
	{
		return FReply::Handled();
	}
	const UTrainProfileSubsystem* Profile = GetProfileOf(Session.Get());
	if (!Profile || !Profile->HasProfile())
	{
		Session->SetStatusMessage(TEXT("请先创建或选择有效档案"));
		return FReply::Handled();
	}
	const FString Address = AddressInputBox.IsValid() ? AddressInputBox->GetText().ToString().TrimStartAndEnd() : Session->GetAddressInput();
	Session->SetAddressInput(Address);
	Session->JoinByAddress(Address);
	return FReply::Handled();
}

FReply STrainStartupWidget::OnExitClicked()
{
	if (Session.IsValid())
	{
		Session->RequestExitGame();
	}
	return FReply::Handled();
}

void STrainStartupWidget::OnTierClicked(ETrainQualityTier Tier)
{
	if (!Session.IsValid())
	{
		return;
	}
	UTrainProfileSubsystem* Profile = GetProfileOf(Session.Get());
	if (!Profile || !Profile->HasProfile())
	{
		Session->SetStatusMessage(TEXT("请先创建或选择有效档案，再修改设置"));
		return;
	}
	FString Err;
	if (!Profile->SetQualityTier(Tier, Err))
	{
		Session->SetStatusMessage(Err);
		return;
	}
	Session->SetStatusMessage(FString::Printf(TEXT("已保存到档案 %s"), *Profile->GetProfileId()));
}

void STrainStartupWidget::OnSensitivityCommitted(float Value, ETextCommit::Type CommitType)
{
	if (!Session.IsValid())
	{
		return;
	}
	UTrainProfileSubsystem* Profile = GetProfileOf(Session.Get());
	if (!Profile || !Profile->HasProfile())
	{
		Session->SetStatusMessage(TEXT("请先创建或选择有效档案，再修改设置"));
		return;
	}
	FString Err;
	if (!Profile->SetMouseSensitivity(Value, Err))
	{
		Session->SetStatusMessage(Err);
		return;
	}
	Session->SetStatusMessage(FString::Printf(TEXT("已保存到档案 %s"), *Profile->GetProfileId()));
}

// ---------------------------------------------------------------------------
// STrainSessionPanel
// ---------------------------------------------------------------------------

void STrainSessionPanel::Construct(const FArguments& InArgs)
{
	Session = InArgs._Session;
	SetCanTick(true);

	ChildSlot
	[
		SNew(SBorder)
		.BorderImage(OverlayBrush())
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		[
			SNew(SBox)
			.WidthOverride(980.f)
			.MaxDesiredHeight(860.f)
			[
				SNew(SBorder)
				.BorderImage(PanelBrush())
				.Padding(FMargin(24.f, 16.f))
				[
					SNew(SVerticalBox)
					// 标题
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
						[
							SAssignNew(TitleText, STextBlock)
							.Font(UiFont(16.f))
							.ColorAndOpacity(FSlateColor(UiNavy))
						]
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
						[
							MakeText(TEXT("T 打开 · F4 关闭 · P 组队平台 · 游戏内随时可开"), 9.f, UiMuted)
						]
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
					[
						MakeText(TEXT("个人世界：输入房主地址加入；加入后：查看队友、离开队伍、设置。S3：支持 AI 队友与虚影入队申请。"), 10.f, UiMuted)
					]
					// A 队伍
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
					[
						MakeSection(TEXT("A"), TEXT("队伍（含 AI 队友）"),
							SNew(SVerticalBox)
							+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 2)
							[
								SNew(SHorizontalBox)
								+ SHorizontalBox::Slot().FillWidth(1.f)
								[
									SAssignNew(TeamHeaderText, STextBlock)
									.Font(UiFont(11.f))
									.ColorAndOpacity(FSlateColor(UiOrange))
								]
								+ SHorizontalBox::Slot().AutoWidth()
								[
									MakeText(TEXT("房主: Host"), 10.f, UiMuted)
								]
							]
							+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
							[
								SAssignNew(ProgressText, STextBlock)
								.Font(UiFont(10.f))
								.ColorAndOpacity(FSlateColor(UiText))
								.AutoWrapText(true)
							]
							+ SVerticalBox::Slot().AutoHeight().MaxHeight(210.f)
							[
								SNew(SScrollBox)
								+ SScrollBox::Slot()
								[
									SAssignNew(MemberBox, SVerticalBox)
								]
							]
							+ SVerticalBox::Slot().AutoHeight().Padding(0, 4, 0, 0)
							[
								SAssignNew(RuleText, STextBlock)
								.Text(FText::FromString(TEXT("规则：真人与 AI 合计最多 4 人；第 5 名真人连接被拒绝并提示“队伍已满（4/4）”；AI 不占档案与真人上限；房主可移出成员/移除 AI，成员可自行离开。")))
								.Font(UiFont(9.f))
								.ColorAndOpacity(FSlateColor(UiMuted))
								.AutoWrapText(true)
							]
						)
					]
					// B 操作 + C 虚影入队申请与加入
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().FillWidth(1.f).Padding(0, 0, 4, 0)
						[
							MakeSection(TEXT("B"), TEXT("队伍操作"),
								SNew(SVerticalBox)
								+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
								[
									SNew(SHorizontalBox)
									+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 4, 0)
									[
										SAssignNew(AddAIButton, SButton)
										.ButtonColorAndOpacity(FSlateColor(HexColor(240, 244, 248)))
										.ContentPadding(FMargin(10.f, 5.f))
										.OnClicked(this, &STrainSessionPanel::OnAddAIClicked)
										[
											MakeText(TEXT("补充 AI 队友"), 10.f, UiButtonText)
										]
									]
									+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 4, 0)
									[
										SAssignNew(PlatformButton, SButton)
										.ButtonColorAndOpacity(FSlateColor(HexColor(240, 244, 248)))
										.ContentPadding(FMargin(10.f, 5.f))
										.OnClicked(this, &STrainSessionPanel::OnPlatformClicked)
										[
											MakeText(TEXT("组队平台（P）"), 10.f, UiButtonText)
										]
									]
									+ SHorizontalBox::Slot().AutoWidth()
									[
										SAssignNew(AIFillButton, SButton)
										.ButtonColorAndOpacity(FSlateColor(HexColor(240, 244, 248)))
										.ContentPadding(FMargin(10.f, 5.f))
										.OnClicked(this, &STrainSessionPanel::OnToggleAIFillClicked)
										[
											SAssignNew(AIFillLabel, STextBlock)
											.Text(FText::FromString(TEXT("AI 自动补位：关")))
											.Font(UiFont(10.f))
											.ColorAndOpacity(FSlateColor(UiButtonText))
										]
									]
								]
								// S4：定位 / 准备 / 开始副本 / 退出放弃
								+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
								[
									SNew(SHorizontalBox)
									+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 4, 0)
									[
										SNew(SButton)
										.ButtonColorAndOpacity(FSlateColor(HexColor(240, 244, 248)))
										.ContentPadding(FMargin(8.f, 4.f))
										.OnClicked(this, &STrainSessionPanel::OnRoleClicked, FString(TEXT("Assault")))
										[
											MakeText(TEXT("强攻"), 10.f, UiButtonText)
										]
									]
									+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 4, 0)
									[
										SNew(SButton)
										.ButtonColorAndOpacity(FSlateColor(HexColor(240, 244, 248)))
										.ContentPadding(FMargin(8.f, 4.f))
										.OnClicked(this, &STrainSessionPanel::OnRoleClicked, FString(TEXT("Confront")))
										[
											MakeText(TEXT("对抗"), 10.f, UiButtonText)
										]
									]
									+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 4, 0)
									[
										SNew(SButton)
										.ButtonColorAndOpacity(FSlateColor(HexColor(240, 244, 248)))
										.ContentPadding(FMargin(8.f, 4.f))
										.OnClicked(this, &STrainSessionPanel::OnRoleClicked, FString(TEXT("Support")))
										[
											MakeText(TEXT("辅助"), 10.f, UiButtonText)
										]
									]
									+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
									[
										SAssignNew(RoleCountText, STextBlock)
										.Font(UiFont(9.f))
										.ColorAndOpacity(FSlateColor(UiMuted))
									]
									+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 4, 0)
									[
										SAssignNew(ReadyButton, SButton)
										.ButtonColorAndOpacity(FSlateColor(HexColor(240, 244, 248)))
										.ContentPadding(FMargin(8.f, 4.f))
										.OnClicked(this, &STrainSessionPanel::OnReadyClicked)
										[
											SAssignNew(ReadyLabel, STextBlock)
											.Font(UiFont(10.f))
											.ColorAndOpacity(FSlateColor(UiButtonText))
										]
									]
									+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 4, 0)
									[
										SAssignNew(StartDungeonButton, SButton)
										.ButtonColorAndOpacity(FSlateColor(UiOrange))
										.ContentPadding(FMargin(8.f, 4.f))
										.OnClicked(this, &STrainSessionPanel::OnStartDungeonClicked)
										[
											SAssignNew(StartDungeonLabel, STextBlock)
											.Font(UiFont(10.f))
											.ColorAndOpacity(FSlateColor(UiWhite))
											.Text(FText::FromString(TEXT("开始副本")))
										]
									]
									+ SHorizontalBox::Slot().AutoWidth()
									[
										SAssignNew(ExitAbandonButton, SButton)
										.ButtonColorAndOpacity(FSlateColor(HexColor(250, 236, 228)))
										.ContentPadding(FMargin(8.f, 4.f))
										.OnClicked(this, &STrainSessionPanel::OnExitAbandonClicked)
										[
											SAssignNew(ExitAbandonLabel, STextBlock)
											.Font(UiFont(10.f))
											.ColorAndOpacity(FSlateColor(UiButtonTextActive))
										]
									]
								]
								+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
								[
									SAssignNew(S4HintText, STextBlock)
									.Font(UiFont(9.f))
									.ColorAndOpacity(FSlateColor(UiMuted))
									.AutoWrapText(true)
								]
								+ SVerticalBox::Slot().AutoHeight()
								[
									SAssignNew(EndLeaveButton, SButton)
									.ButtonColorAndOpacity(FSlateColor(UiNavy))
									.ContentPadding(FMargin(0.f, 10.f))
									.HAlign(HAlign_Center)
									.OnClicked(this, &STrainSessionPanel::OnEndLeaveClicked)
									[
										SAssignNew(EndLeaveLabel, STextBlock)
										.Font(UiFont(12.f))
										.ColorAndOpacity(FSlateColor(UiWhite))
									]
								]
								+ SVerticalBox::Slot().AutoHeight().Padding(0, 4, 0, 0)
								[
									SAssignNew(HintsText, STextBlock)
									.Font(UiFont(9.f))
									.ColorAndOpacity(FSlateColor(UiMuted))
									.AutoWrapText(true)
								]
							)
						]
						+ SHorizontalBox::Slot().FillWidth(1.f).Padding(4, 0, 0, 0)
						[
							MakeSection(TEXT("C"), TEXT("虚影代理 / 入队申请"),
								SNew(SVerticalBox)
								+ SVerticalBox::Slot().AutoHeight()
								[
									SAssignNew(ApplicantBox, SVerticalBox)
								]
								+ SVerticalBox::Slot().AutoHeight().Padding(0, 2, 0, 2)
								[
									SAssignNew(LocalApplicantText, STextBlock)
									.Font(UiFont(10.f))
									.ColorAndOpacity(FSlateColor(UiOrange))
									.AutoWrapText(true)
								]
								+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
								[
									SAssignNew(CancelApplicationButton, SButton)
									.ButtonColorAndOpacity(FSlateColor(HexColor(250, 236, 228)))
									.ContentPadding(FMargin(12.f, 4.f))
									.OnClicked(this, &STrainSessionPanel::OnCancelApplicationClicked)
									[
										MakeText(TEXT("取消申请并返回个人世界"), 10.f, UiButtonTextActive)
									]
								]
								+ SVerticalBox::Slot().AutoHeight()
								[
									SNew(SHorizontalBox)
									+ SHorizontalBox::Slot().FillWidth(1.f)
									[
										SAssignNew(AddressInputBox, SEditableTextBox)
										.Font(UiFont(11.f))
										.HintText(FText::FromString(Session.IsValid() ? Session->GetLocalAddressString() : FString(TEXT("127.0.0.1:7777"))))
										.OnTextChanged(this, &STrainSessionPanel::OnAddressTextChanged)
									]
									+ SHorizontalBox::Slot().AutoWidth().Padding(8.f, 0, 0, 0)
									[
										SAssignNew(JoinButton, SButton)
										.ButtonColorAndOpacity(FSlateColor(UiOrange))
										.ContentPadding(FMargin(26.f, 8.f))
										.OnClicked(this, &STrainSessionPanel::OnJoinClicked)
										[
											MakeText(TEXT("加入"), 12.f, UiWhite)
										]
									]
								]
								+ SVerticalBox::Slot().AutoHeight().Padding(0, 4, 0, 0)
								[
									SAssignNew(JoinHintText, STextBlock)
									.Font(UiFont(9.f))
									.ColorAndOpacity(FSlateColor(UiMuted))
									.AutoWrapText(true)
								]
							)
						]
					]
					// D 设置
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
					[
						MakeSection(TEXT("D"), TEXT("设置（保存到当前档案）"),
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
							[
								BuildQualityButtons(TierValues, TierLabels, [this](ETrainQualityTier T) { OnTierClicked(T); })
							]
							+ SHorizontalBox::Slot().AutoWidth().Padding(16.f, 0, 4, 0).VAlign(VAlign_Center)
							[
								MakeText(TEXT("鼠标灵敏度："), 11.f, UiNavy)
							]
							+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
							[
								SAssignNew(SensitivitySpin, SSpinBox<float>)
								.MinValue(UTrainProfileSubsystem::MinMouseSensitivity)
								.MaxValue(UTrainProfileSubsystem::MaxMouseSensitivity)
								.Delta(0.1f)
								.MinDesiredWidth(90.f)
								.Font(UiFont(11.f))
								.Value_Lambda([this]() -> float
								{
									const UTrainProfileSubsystem* P = GetProfileOf(Session.Get());
									return (P && P->HasProfile()) ? P->GetData().Settings.MouseSensitivity : 1.0f;
								})
								.OnValueCommitted(this, &STrainSessionPanel::OnSensitivityCommitted)
							]
							+ SHorizontalBox::Slot().FillWidth(1.f).Padding(12.f, 0, 0, 0).VAlign(VAlign_Center)
							[
								SAssignNew(SaveHintText, STextBlock)
								.Font(UiFont(9.f))
								.ColorAndOpacity(FSlateColor(UiMuted))
								.AutoWrapText(true)
							]
						)
					]
					// E 可读提示
					+ SVerticalBox::Slot().AutoHeight()
					[
						MakeSection(TEXT("E"), TEXT("可读提示"),
							SAssignNew(StatusText, STextBlock)
							.Text(FText::GetEmpty())
							.Font(UiFont(10.f))
							.ColorAndOpacity(FSlateColor(UiOrange))
							.AutoWrapText(true)
						)
					]
				]
			]
		]
	];

	if (AddressInputBox.IsValid() && Session.IsValid())
	{
		AddressInputBox->SetText(FText::FromString(Session->GetAddressInput()));
	}
	RefreshDynamic();
}

void STrainSessionPanel::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
	SCompoundWidget::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);
	RefreshDynamic();
}

FReply STrainSessionPanel::OnPreviewKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent)
{
	if (InKeyEvent.GetKey() == EKeys::F4 && Session.IsValid())
	{
		// 先持有自身引用：关闭会从视口移除并释放会话面板，避免在事件回调内销毁 this。
		const TSharedRef<SWidget> Self = SharedThis(this);
		Session->ClosePanel();
		return FReply::Handled();
	}
	return SCompoundWidget::OnPreviewKeyDown(MyGeometry, InKeyEvent);
}

void STrainSessionPanel::RefreshDynamic()
{
	if (bRefreshing || !Session.IsValid())
	{
		return;
	}
	bRefreshing = true;

	const bool bHosting = Session->IsHosting();
	const bool bConnected = Session->IsConnectedClient();
	const bool bApplicant = Session->IsLocalApplicant();
	const bool bInTeam = Session->IsInTeam() && !bApplicant;
	const int32 HumanCount = Session->GetMemberCount();
	TArray<FTrainAICompanionInfo> AIs;
	Session->GetAICompanionInfos(AIs);
	const int32 TotalInTeam = HumanCount + AIs.Num();

	if (TitleText.IsValid())
	{
		TitleText->SetText(FText::FromString(
			bHosting ? TEXT("会话 / 队伍面板（房主视角 · 含 AI 队友）")
			: (bApplicant ? TEXT("会话 / 队伍面板（虚影代理 · 等待房主接受）")
				: (bConnected ? TEXT("会话 / 队伍面板（成员视角）") : TEXT("会话 / 队伍面板（个人世界 · 未组队）")))));
	}
	if (TeamHeaderText.IsValid())
	{
		FString Header;
		if (bHosting)
		{
			Header = FString::Printf(TEXT("A 队伍（%d / %d）· Listen Server 端口 %d"), TotalInTeam, UTrainSessionSubsystem::MaxPlayers, Session->GetListenPort());
		}
		else if (bConnected)
		{
			Header = bApplicant
				? FString::Printf(TEXT("A 虚影代理 · 等待房主接受（%d / %d）"), TotalInTeam, UTrainSessionSubsystem::MaxPlayers)
				: FString::Printf(TEXT("A 队伍（%d / %d）· 已加入房主 Listen Server"), TotalInTeam, UTrainSessionSubsystem::MaxPlayers);
		}
		else
		{
			Header = TEXT("个人世界 · 未组队");
		}
		TeamHeaderText->SetText(FText::FromString(Header));
	}
	if (ProgressText.IsValid())
	{
		const UTrainProfileSubsystem* Profile = GetProfileOf(Session.Get());
		FString Line;
		UWorld* World = Session->GetGameInstance() ? Session->GetGameInstance()->GetWorld() : nullptr;
		const ATrainGameState* GS = World ? World->GetGameState<ATrainGameState>() : nullptr;
		if ((bHosting || bConnected) && GS)
		{
			const FTrainWorldProgress& WP = GS->GetSharedWorldProgress();
			Line = FString::Printf(TEXT("进度来源：房主存档 Host（Lv.%d · 击败 %d · 伤害 %d）"), WP.Level, WP.DummyKills, WP.TotalDamage);
		}
		else if (Profile && Profile->HasProfile())
		{
			const FTrainWorldProgress& WP = Profile->GetData().WorldProgress;
			Line = FString::Printf(TEXT("自身进度：Lv.%d · 击败 %d · 伤害 %d（自身档案）"), WP.Level, WP.DummyKills, WP.TotalDamage);
		}
		ProgressText->SetText(FText::FromString(Line));
	}

	RefreshMembers();
	RefreshApplicants();

	if (EndLeaveButton.IsValid() && EndLeaveLabel.IsValid())
	{
		EndLeaveButton->SetVisibility(bInTeam ? EVisibility::Visible : EVisibility::Collapsed);
		EndLeaveLabel->SetText(FText::FromString(bHosting ? TEXT("结束队伍并关闭 Listen Server") : TEXT("离开队伍")));
	}
	// ---- S4：定位/准备/开始副本/退出放弃 ----
	{
		const bool bDungeonWorld = Session->IsDungeonWorld();
		int32 CountA = 0, CountC = 0, CountS = 0;
		Session->GetRoleCounts(CountA, CountC, CountS);
		const bool bLocalReady = Session->IsLocalReady();
		bool bAllReady = bInTeam && HumanCount > 0;
		int32 HumansTotal = 0;
		{
			TArray<FTrainSessionMember> MembersForCheck;
			Session->GetMembers(MembersForCheck);
			HumansTotal = MembersForCheck.Num();
			for (const FTrainSessionMember& M : MembersForCheck)
			{
				if (!M.bReady)
				{
					bAllReady = false;
				}
			}
		}
		bool bRoleValid = (CountC <= 1 && CountS <= 1);
		UWorld* LocalWorld = Session->GetGameInstance() ? Session->GetGameInstance()->GetWorld() : nullptr;
		const ATrainGameState* LocalGS = LocalWorld ? LocalWorld->GetGameState<ATrainGameState>() : nullptr;
		const int32 RequiredGlory = LocalGS ? FMath::RoundToInt(LocalGS->GetDungeonRequiredGlory()) : 10;
		const APlayerController* LocalPC = Session->GetGameInstance() ? Session->GetGameInstance()->GetFirstLocalPlayerController() : nullptr;
		const bool bNearEntrance = LocalPC && Session->IsPlayerNearEntrance(LocalPC->GetPawn());
		if (RoleCountText.IsValid())
		{
			RoleCountText->SetText(FText::FromString(FString::Printf(TEXT("定位计数 强攻 %d（不限）· 对抗 %d/1 · 辅助 %d/1 · 入口要求荣耀装等 %d"), CountA, CountC, CountS, RequiredGlory)));
		}
		if (ReadyButton.IsValid() && ReadyLabel.IsValid())
		{
			ReadyButton->SetVisibility(bInTeam ? EVisibility::Visible : EVisibility::Collapsed);
			ReadyLabel->SetText(FText::FromString(bLocalReady ? TEXT("取消准备") : TEXT("准备")));
		}
		if (StartDungeonButton.IsValid() && StartDungeonLabel.IsValid())
		{
			StartDungeonButton->SetVisibility((bHosting && !bDungeonWorld) ? EVisibility::Visible : EVisibility::Collapsed);
			StartDungeonButton->SetEnabled(bHosting && !bDungeonWorld && bAllReady && bRoleValid && bNearEntrance && HumansTotal > 0);
			StartDungeonLabel->SetText(FText::FromString(TEXT("开始副本")));
		}
		if (ExitAbandonButton.IsValid() && ExitAbandonLabel.IsValid())
		{
			const bool bCleared = LocalGS && LocalGS->IsDungeonCleared();
			ExitAbandonButton->SetVisibility((bHosting && bDungeonWorld) ? EVisibility::Visible : EVisibility::Collapsed);
			ExitAbandonLabel->SetText(FText::FromString(bCleared ? TEXT("退出副本") : TEXT("退出副本（放弃）")));
		}
		if (S4HintText.IsValid())
		{
			FString Hint;
			if (bDungeonWorld)
			{
				Hint = FString::Printf(TEXT("副本世界：定位 %s · %s（倒地/阵亡时不可切换定位；副本内对抗/辅助各最多 1，冲突拒绝）"),
					*Session->GetLocalRoleId(), bLocalReady ? TEXT("已准备") : TEXT("未准备"));
			}
			else if (bHosting)
			{
				FString Reason;
				if (HumansTotal == 0) Reason = TEXT("队伍内没有真人");
				else if (!bAllReady) Reason = TEXT("等待全部真人准备");
				else if (!bRoleValid) Reason = TEXT("定位冲突：最多 1 对抗、1 辅助");
				else if (!bNearEntrance) Reason = TEXT("房主需在副本入口 3m 内");
				Hint = Reason.IsEmpty() ? TEXT("开始条件已满足：可点击「开始副本」") : FString::Printf(TEXT("无法开始：%s"), *Reason);
			}
			else
			{
				Hint = TEXT("按定位按钮切换定位；点「准备」切换就绪状态。大世界不限定位数量。");
			}
			S4HintText->SetText(FText::FromString(Hint));
		}
	}
	if (AddAIButton.IsValid())
	{
		AddAIButton->SetVisibility(bHosting ? EVisibility::Visible : EVisibility::Collapsed);
	}
	if (AIFillButton.IsValid())
	{
		AIFillButton->SetVisibility(bHosting ? EVisibility::Visible : EVisibility::Collapsed);
	}
	if (AIFillLabel.IsValid())
	{
		AIFillLabel->SetText(FText::FromString(Session->IsLocalProfileAIFillEnabled() ? TEXT("AI 自动补位：开") : TEXT("AI 自动补位：关")));
	}
	if (PlatformButton.IsValid())
	{
		PlatformButton->SetVisibility(Session->GetState() == ETrainSessionState::StartupMenu ? EVisibility::Collapsed : EVisibility::Visible);
	}
	if (HintsText.IsValid())
	{
		FString Hint;
		if (bHosting)
		{
			Hint = TEXT("房主结束会通知并断开其余客户端，客户端自动返回个人世界；真人加入满员时自动移除最后补充的 AI。");
		}
		else if (bApplicant)
		{
			Hint = FString::Printf(TEXT("虚影代理：等待房主接受（剩余 %.1fs）。"), Session->GetLocalApplicantRemaining());
		}
		else if (bConnected)
		{
			Hint = TEXT("成员：可查看队友并自行离开；队伍操作由房主管理。");
		}
		else
		{
			Hint = TEXT("个人世界：走到副本入口按 F 创建队伍并开启 Listen Server，或按 P 打开组队平台。");
		}
		HintsText->SetText(FText::FromString(Hint));
	}

	if (JoinButton.IsValid())
	{
		JoinButton->SetEnabled(!bInTeam && !bApplicant);
	}
	if (AddressInputBox.IsValid())
	{
		AddressInputBox->SetEnabled(!bInTeam && !bApplicant);
		AddressInputBox->SetVisibility(bHosting || bApplicant ? EVisibility::Collapsed : EVisibility::Visible);
		if (!bInTeam && !bApplicant)
		{
			const FText Wanted = FText::FromString(Session->GetAddressInput());
			if (!AddressInputBox->GetText().EqualTo(Wanted))
			{
				AddressInputBox->SetText(Wanted);
			}
		}
	}
	if (JoinButton.IsValid())
	{
		JoinButton->SetVisibility(bHosting || bApplicant ? EVisibility::Collapsed : EVisibility::Visible);
	}
	if (JoinHintText.IsValid())
	{
		FString Hint;
		if (bInTeam)
		{
			const FString Connected = Session->IsHosting() ? FString::Printf(TEXT("%s（本机房主）"), *Session->GetLocalAddressString()) : Session->GetJoinAddress();
			Hint = FString::Printf(TEXT("当前连接：%s；已组队时不可再加入"), *Connected);
		}
		else if (bApplicant)
		{
			Hint = TEXT("等待房主在面板中接受你的入队申请；拒绝/超时/满员后返回个人世界。");
		}
		else
		{
			Hint = TEXT("输入房主地址（IP:端口）后点“加入”；PIE 自动填本机地址");
		}
		JoinHintText->SetText(FText::FromString(Hint));
	}
	if (LocalApplicantText.IsValid())
	{
		LocalApplicantText->SetVisibility(bApplicant ? EVisibility::Visible : EVisibility::Collapsed);
		if (bApplicant)
		{
			const FTrainApplicantInfo* Info = Session->GetLocalApplicant();
			LocalApplicantText->SetText(FText::FromString(FString::Printf(TEXT("申请人：%s · 英雄 %s · 剩余 %.1fs（虚影状态：无碰撞/无伤害/不可选）"),
				Info ? *Info->ProfileId : TEXT(""), Info ? *Info->HeroId : TEXT(""), Session->GetLocalApplicantRemaining())));
		}
	}
	if (CancelApplicationButton.IsValid())
	{
		CancelApplicationButton->SetVisibility(bApplicant ? EVisibility::Visible : EVisibility::Collapsed);
	}
	if (JoinHintText.IsValid() && bApplicant)
	{
		JoinHintText->SetVisibility(EVisibility::Visible);
	}

	const UTrainProfileSubsystem* Profile = GetProfileOf(Session.Get());
	RefreshTierLabels(Profile, TierValues, TierLabels);
	if (SaveHintText.IsValid())
	{
		FString Hint;
		if (Profile && Profile->HasProfile())
		{
			Hint = Profile->GetPersistenceMessage().IsEmpty()
				? FString::Printf(TEXT("当前档案：%s"), *Profile->GetProfileId())
				: Profile->GetPersistenceMessage();
		}
		else
		{
			Hint = TEXT("未选择档案");
		}
		SaveHintText->SetText(FText::FromString(Hint));
	}
	if (StatusText.IsValid())
	{
		FString Msg = Session->GetStatusMessage();
		if (Msg.IsEmpty())
		{
			Msg = bHosting ? TEXT("房主：可在左侧移出成员/移除 AI；C 区接受或拒绝虚影入队申请；结束时所有客户端自动返回个人世界。")
				: (bApplicant ? TEXT("虚影代理：等待房主接受；可在 C 区取消申请并返回个人世界。")
					: (bConnected ? TEXT("成员：可查看队友（含 AI）与进度来源；队伍操作由房主管理。")
						: TEXT("个人世界：走到副本入口按 F 创建队伍并开启 Listen Server，或按 P 组队平台。")));
		}
		StatusText->SetText(FText::FromString(Msg));
	}

	bRefreshing = false;
}

void STrainSessionPanel::RefreshMembers()
{
	if (!MemberBox.IsValid() || !Session.IsValid())
	{
		return;
	}
	TArray<FTrainSessionMember> Members;
	Session->GetMembers(Members);
	TArray<FTrainAICompanionInfo> AIs;
	Session->GetAICompanionInfos(AIs);

	FString Signature;
	for (const FTrainSessionMember& M : Members)
	{
		Signature += FString::Printf(TEXT("%s|%d|%s|%s|%d|%.1f|%.1f|%d|%d|%d|%.1f;"), *M.ProfileId, M.PlayerSlot, *M.HeroId, *M.RoleId, M.bIsHost ? 1 : 0, M.Health, M.MaxHealth, M.bAlive ? 1 : 0, M.bReady ? 1 : 0, M.bDowned ? 1 : 0, M.DownedElapsed);
	}
	for (const FTrainAICompanionInfo& A : AIs)
	{
		Signature += FString::Printf(TEXT("AI:%s|%s|%.0f|%.0f|%d|%.1f|%.1f;"), *A.CompanionId, *A.StateText, A.Health, A.MaxHealth, A.bAlive ? 1 : 0, A.ReviveRemaining, A.RespawnRemaining);
	}
	if (Signature == MemberSignature)
	{
		return;
	}
	MemberSignature = Signature;

	MemberBox->ClearChildren();
	const bool bHosting = Session->IsHosting();

	auto AddEmptySlot = [this]()
	{
		MemberBox->AddSlot().AutoHeight().Padding(0, 2.f)
		[
			SNew(SBorder)
			.BorderImage(MemberCardBrush())
			.Padding(FMargin(10.f, 5.f))
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 12.f, 0)[ MakeText(TEXT("空位"), 10.f, UiMuted) ]
				+ SHorizontalBox::Slot().FillWidth(1.f)[ MakeText(TEXT("等待加入（等待加入）"), 10.f, UiMuted) ]
			]
		];
	};

	for (const FTrainSessionMember& M : Members)
	{
		const FString RoleTag = M.bIsHost ? TEXT("房主") : TEXT("成员");
		const FString HealthText = M.bDowned
			? FString::Printf(TEXT("倒地 %.1fs"), M.DownedElapsed)
			: FString::Printf(TEXT("%s %.0f / %.0f"), M.bAlive ? TEXT("生命") : TEXT("阵亡"), M.Health, FMath::Max(1.f, M.MaxHealth));
		const FString ReadyText = M.bReady ? TEXT("已准备") : TEXT("未准备");
		MemberBox->AddSlot().AutoHeight().Padding(0, 2.f)
		[
			SNew(SBorder)
			.BorderImage(MemberRowBrush())
			.Padding(FMargin(10.f, 5.f))
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 10.f, 0)
				[
					MakeText(RoleTag, 10.f, M.bIsHost ? UiOrange : UiMuted)
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 10.f, 0)
				[
					MakeText(M.ProfileId, 11.f, UiNavy)
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 10.f, 0)
				[
					MakeText(FString::Printf(TEXT("英雄 %s · 定位 %s"), *M.HeroName, *M.RoleName), 10.f, UiText)
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 10.f, 0)
				[
					MakeText(HealthText, 10.f, M.bAlive ? UiText : UiOrange)
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 10.f, 0)
				[
					MakeText(ReadyText, 10.f, M.bReady ? HexColor(40, 140, 80) : UiMuted)
				]
				+ SHorizontalBox::Slot().FillWidth(1.f)
				[
					SNew(SSpacer)
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					M.bIsSelf
					? MakeText(TEXT("自己"), 10.f, UiMuted)
					: (bHosting && !M.bIsHost
						? SNew(SButton)
							.ButtonColorAndOpacity(FSlateColor(HexColor(250, 236, 228)))
							.ContentPadding(FMargin(12.f, 3.f))
							.OnClicked_Lambda([this, Slot = M.PlayerSlot, Id = M.ProfileId]()
							{
								OnKickClicked(Slot, Id);
								return FReply::Handled();
							})
							[
								MakeText(TEXT("移出"), 10.f, UiButtonTextActive)
							]
						: MakeText(TEXT(""), 10.f, UiMuted))
				]
			]
		];
	}

	// S3：AI 队友行（服务器托管，不占档案与真人上限）。
	for (int32 i = 0; i < AIs.Num(); ++i)
	{
		const FTrainAICompanionInfo& A = AIs[i];
		const FString HealthText = FString::Printf(TEXT("%s %.0f / %.0f"), A.bAlive ? TEXT("生命") : TEXT("阵亡"), A.Health, FMath::Max(1.f, A.MaxHealth));
		MemberBox->AddSlot().AutoHeight().Padding(0, 2.f)
		[
			SNew(SBorder)
			.BorderImage(MemberRowBrush())
			.Padding(FMargin(10.f, 5.f))
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 10.f, 0)
				[
					MakeText(TEXT("AI"), 10.f, HexColor(40, 96, 160))
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 10.f, 0)
				[
					MakeText(FString::Printf(TEXT("AI · %s"), *A.DisplayName), 11.f, UiNavy)
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 10.f, 0)
				[
					MakeText(FString::Printf(TEXT("%s · %s"), *A.StateText, *HealthText), 10.f, A.bAlive ? UiText : UiOrange)
				]
				+ SHorizontalBox::Slot().FillWidth(1.f)
				[
					SNew(SSpacer)
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					bHosting
					? SNew(SButton)
						.ButtonColorAndOpacity(FSlateColor(HexColor(250, 236, 228)))
						.ContentPadding(FMargin(12.f, 3.f))
						.OnClicked_Lambda([this, Index = i]()
						{
							OnRemoveAIClicked(Index);
							return FReply::Handled();
						})
						[
							MakeText(TEXT("移除 AI"), 10.f, UiButtonTextActive)
						]
					: MakeText(TEXT(""), 10.f, UiMuted)
				]
			]
		];
	}

	const int32 UsedSlots = Members.Num() + AIs.Num();
	for (int32 i = UsedSlots; i < UTrainSessionSubsystem::MaxPlayers; ++i)
	{
		AddEmptySlot();
	}
}

void STrainSessionPanel::RefreshApplicants()
{
	if (!ApplicantBox.IsValid() || !Session.IsValid())
	{
		return;
	}
	const bool bHosting = Session->IsHosting();
	TArray<FTrainApplicantInfo> Applicants;
	if (bHosting)
	{
		Session->GetApplicantInfos(Applicants);
	}
	FString Signature = bHosting ? TEXT("host;") : TEXT("client;");
	for (const FTrainApplicantInfo& A : Applicants)
	{
		Signature += FString::Printf(TEXT("%d|%s|%s|%d;"), A.PlayerSlot, *A.ProfileId, *A.HeroId, FMath::RoundToInt(A.TimeRemaining));
	}
	if (Signature == ApplicantSignature)
	{
		return;
	}
	ApplicantSignature = Signature;
	ApplicantBox->ClearChildren();

	if (!bHosting)
	{
		return;
	}
	if (Applicants.Num() == 0)
	{
		ApplicantBox->AddSlot().AutoHeight().Padding(0, 2.f)
		[
			MakeText(TEXT("暂无虚影入队申请"), 10.f, UiMuted)
		];
		return;
	}
	for (const FTrainApplicantInfo& A : Applicants)
	{
		const FString HeroName = [&]()
		{
			UTrainGameData* Data = UTrainGameData::Get(Session.Get());
			if (Data)
			{
				if (const FTrainHeroRow* Row = Data->FindHero(FName(*A.HeroId)))
				{
					return Row->DisplayName.ToString();
				}
			}
			return A.HeroId.IsEmpty() ? FString(TEXT("Hero01")) : A.HeroId;
		}();
		ApplicantBox->AddSlot().AutoHeight().Padding(0, 2.f)
		[
			SNew(SBorder)
			.BorderImage(MemberRowBrush())
			.Padding(FMargin(8.f, 4.f))
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
				[
					MakeText(FString::Printf(TEXT("虚影：%s · %s · 剩余 %.0fs"), *A.ProfileId, *HeroName, A.TimeRemaining), 10.f, UiText)
				]
				+ SHorizontalBox::Slot().AutoWidth().Padding(2.f, 0).VAlign(VAlign_Center)
				[
					SNew(SButton)
					.ButtonColorAndOpacity(FSlateColor(HexColor(226, 245, 232)))
					.ContentPadding(FMargin(10.f, 3.f))
					.OnClicked_Lambda([this, Slot = A.PlayerSlot]()
					{
						OnAcceptApplicant(Slot);
						return FReply::Handled();
					})
					[
						MakeText(TEXT("接受"), 10.f, UiButtonAccept)
					]
				]
				+ SHorizontalBox::Slot().AutoWidth().Padding(2.f, 0).VAlign(VAlign_Center)
				[
					SNew(SButton)
					.ButtonColorAndOpacity(FSlateColor(HexColor(250, 236, 228)))
					.ContentPadding(FMargin(10.f, 3.f))
					.OnClicked_Lambda([this, Slot = A.PlayerSlot]()
					{
						OnRejectApplicant(Slot);
						return FReply::Handled();
					})
					[
						MakeText(TEXT("拒绝"), 10.f, UiButtonTextActive)
					]
				]
			]
		];
	}
}

FReply STrainSessionPanel::OnAddAIClicked()
{
	if (Session.IsValid())
	{
		Session->AddAICompanionLocal();
	}
	return FReply::Handled();
}

FReply STrainSessionPanel::OnPlatformClicked()
{
	if (Session.IsValid())
	{
		Session->OpenPlatform();
	}
	return FReply::Handled();
}

FReply STrainSessionPanel::OnToggleAIFillClicked()
{
	if (Session.IsValid())
	{
		FString Err;
		Session->SetAIFillEnabled(!Session->IsLocalProfileAIFillEnabled(), Err);
		if (!Err.IsEmpty())
		{
			Session->SetStatusMessage(Err);
		}
	}
	return FReply::Handled();
}

FReply STrainSessionPanel::OnCancelApplicationClicked()
{
	if (Session.IsValid())
	{
		Session->CancelOwnApplication();
	}
	return FReply::Handled();
}

void STrainSessionPanel::OnAcceptApplicant(int32 PlayerSlot)
{
	if (Session.IsValid())
	{
		Session->AcceptApplicant(PlayerSlot);
	}
}

void STrainSessionPanel::OnRejectApplicant(int32 PlayerSlot)
{
	if (Session.IsValid())
	{
		Session->RejectApplicant(PlayerSlot);
	}
}

void STrainSessionPanel::OnRemoveAIClicked(int32 Index)
{
	if (Session.IsValid())
	{
		Session->RemoveAICompanionByIndex(Index);
	}
}

FReply STrainSessionPanel::OnEndLeaveClicked()
{
	if (!Session.IsValid())
	{
		return FReply::Handled();
	}
	if (Session->IsHosting())
	{
		Session->EndTeam();
	}
	else if (Session->IsConnectedClient())
	{
		Session->LeaveTeam();
	}
	return FReply::Handled();
}

FReply STrainSessionPanel::OnJoinClicked()
{
	if (!Session.IsValid())
	{
		return FReply::Handled();
	}
	const UTrainProfileSubsystem* Profile = GetProfileOf(Session.Get());
	if (!Profile || !Profile->HasProfile())
	{
		Session->SetStatusMessage(TEXT("请先选择有效档案"));
		return FReply::Handled();
	}
	const FString Address = AddressInputBox.IsValid() ? AddressInputBox->GetText().ToString().TrimStartAndEnd() : Session->GetAddressInput();
	Session->SetAddressInput(Address);
	Session->JoinByAddress(Address);
	return FReply::Handled();
}

void STrainSessionPanel::OnAddressTextChanged(const FText& NewText)
{
	if (!bRefreshing && Session.IsValid())
	{
		Session->SetAddressInput(NewText.ToString().TrimStartAndEnd());
	}
}

void STrainSessionPanel::OnTierClicked(ETrainQualityTier Tier)
{
	if (!Session.IsValid())
	{
		return;
	}
	UTrainProfileSubsystem* Profile = GetProfileOf(Session.Get());
	if (!Profile || !Profile->HasProfile())
	{
		Session->SetStatusMessage(TEXT("请先选择有效档案，再修改设置"));
		return;
	}
	FString Err;
	if (!Profile->SetQualityTier(Tier, Err))
	{
		Session->SetStatusMessage(Err);
		return;
	}
	Session->SetStatusMessage(FString::Printf(TEXT("已保存到档案 %s"), *Profile->GetProfileId()));
}

void STrainSessionPanel::OnSensitivityCommitted(float Value, ETextCommit::Type CommitType)
{
	if (!Session.IsValid())
	{
		return;
	}
	UTrainProfileSubsystem* Profile = GetProfileOf(Session.Get());
	if (!Profile || !Profile->HasProfile())
	{
		Session->SetStatusMessage(TEXT("请先选择有效档案，再修改设置"));
		return;
	}
	FString Err;
	if (!Profile->SetMouseSensitivity(Value, Err))
	{
		Session->SetStatusMessage(Err);
		return;
	}
	Session->SetStatusMessage(FString::Printf(TEXT("已保存到档案 %s"), *Profile->GetProfileId()));
}

FReply STrainSessionPanel::OnRoleClicked(FString RoleId)
{
	if (Session.IsValid())
	{
		Session->SetLocalRole(RoleId);
	}
	return FReply::Handled();
}

FReply STrainSessionPanel::OnReadyClicked()
{
	if (Session.IsValid())
	{
		Session->ToggleLocalReady();
	}
	return FReply::Handled();
}

FReply STrainSessionPanel::OnStartDungeonClicked()
{
	if (Session.IsValid())
	{
		Session->RequestStartDungeon();
	}
	return FReply::Handled();
}

FReply STrainSessionPanel::OnExitAbandonClicked()
{
	if (Session.IsValid())
	{
		Session->RequestExitOrAbandon();
	}
	return FReply::Handled();
}

void STrainSessionPanel::OnKickClicked(int32 PlayerSlot, FString ProfileId)
{
	if (!Session.IsValid())
	{
		return;
	}
	UGameInstance* GI = Session->GetGameInstance();
	UWorld* World = GI ? GI->GetWorld() : nullptr;
	const AGameStateBase* GS = World ? World->GetGameState() : nullptr;
	if (!GS)
	{
		return;
	}
	for (APlayerState* PS : GS->PlayerArray)
	{
		ATrainPlayerState* TrainPS = Cast<ATrainPlayerState>(PS);
		if (TrainPS && TrainPS->GetProfileId() == ProfileId && TrainPS->GetPlayerSlot() == PlayerSlot)
		{
			Session->KickMember(TrainPS);
			break;
		}
	}
}

// ---------------------------------------------------------------------------
// STrainPlatformWidget（S3 组队平台）
// ---------------------------------------------------------------------------

void STrainPlatformWidget::Construct(const FArguments& InArgs)
{
	Session = InArgs._Session;
	SetCanTick(true);

	ChildSlot
	[
		SNew(SBorder)
		.BorderImage(OverlayBrush())
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		[
			SNew(SBox)
			.WidthOverride(1180.f)
			.MaxDesiredHeight(840.f)
			[
				SNew(SBorder)
				.BorderImage(PanelBrush())
				.Padding(FMargin(24.f, 16.f))
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
						[
							MakeText(TEXT("组队平台（本地模拟 · 无账号 · 无公网）"), 16.f, UiNavy)
						]
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
						[
							MakeText(TEXT("P 打开 · F4 关闭 · C++ Slate 临时界面"), 9.f, UiMuted)
						]
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 2, 0, 8)
					[
						MakeText(TEXT("本地模拟招募 / 匹配；本机真实队伍来自 SaveGames/Party/local_teams；不联网、不访问账号。"), 10.f, UiMuted)
					]
					+ SVerticalBox::Slot().FillHeight(1.f)
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().FillWidth(0.60f).Padding(0, 0, 6, 0)
						[
							MakeSection(TEXT("A"), TEXT("招募列表（本地模拟数据 + 本机真实队伍）"),
								SNew(SScrollBox)
								+ SScrollBox::Slot()
								[
									SAssignNew(EntryBox, SVerticalBox)
								]
							)
						]
						+ SHorizontalBox::Slot().FillWidth(0.40f).Padding(6, 0, 0, 0)
						[
							SNew(SVerticalBox)
							+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
							[
								MakeSection(TEXT("B"), TEXT("快速匹配"),
									SNew(SVerticalBox)
									+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
									[
										SNew(SHorizontalBox)
										+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 6, 0)
										[
											MakeText(TEXT("目标副本："), 10.f, UiText)
										]
										+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 4, 0)
										[
											SNew(SButton)
											.ButtonColorAndOpacity(FSlateColor(UiNavy))
											.ContentPadding(FMargin(10.f, 4.f))
											.OnClicked(this, &STrainPlatformWidget::OnTargetClicked, FString(TEXT("训练假人")))
											[
												MakeText(TEXT("训练假人"), 10.f, UiWhite)
											]
										]
										+ SHorizontalBox::Slot().AutoWidth()
										[
											SNew(SButton)
											.ButtonColorAndOpacity(FSlateColor(HexColor(240, 244, 248)))
											.ContentPadding(FMargin(10.f, 4.f))
											.IsEnabled(false)
											[
												MakeText(TEXT("三波副本（占位）"), 10.f, UiButtonTextDisabled)
											]
										]
									]
									+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
									[
										SNew(SHorizontalBox)
										+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 6, 0)
										[
											MakeText(TEXT("定位："), 10.f, UiText)
										]
										+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 4, 0)
										[
											SNew(SButton)
											.ButtonColorAndOpacity(FSlateColor(HexColor(240, 244, 248)))
											.ContentPadding(FMargin(10.f, 4.f))
											.OnClicked(this, &STrainPlatformWidget::OnRoleClicked, FString(TEXT("Assault")))
											[ MakeText(TEXT("强攻"), 10.f, UiButtonText) ]
										]
										+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 4, 0)
										[
											SNew(SButton)
											.ButtonColorAndOpacity(FSlateColor(HexColor(240, 244, 248)))
											.ContentPadding(FMargin(10.f, 4.f))
											.OnClicked(this, &STrainPlatformWidget::OnRoleClicked, FString(TEXT("Confront")))
											[ MakeText(TEXT("对抗"), 10.f, UiButtonText) ]
										]
										+ SHorizontalBox::Slot().AutoWidth()
										[
											SNew(SButton)
											.ButtonColorAndOpacity(FSlateColor(HexColor(240, 244, 248)))
											.ContentPadding(FMargin(10.f, 4.f))
											.OnClicked(this, &STrainPlatformWidget::OnRoleClicked, FString(TEXT("Support")))
											[ MakeText(TEXT("辅助"), 10.f, UiButtonText) ]
										]
									]
									+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
									[
										SAssignNew(QuickTargetText, STextBlock)
										.Font(UiFont(9.f))
										.ColorAndOpacity(FSlateColor(UiMuted))
										.AutoWrapText(true)
									]
									+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
									[
										SAssignNew(QuickRoleText, STextBlock)
										.Font(UiFont(9.f))
										.ColorAndOpacity(FSlateColor(UiMuted))
										.AutoWrapText(true)
									]
									+ SVerticalBox::Slot().AutoHeight()
									[
										SNew(SHorizontalBox)
										+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 4, 0)
										[
											SNew(SButton)
											.ButtonColorAndOpacity(FSlateColor(UiOrange))
											.ContentPadding(FMargin(16.f, 7.f))
											.OnClicked(this, &STrainPlatformWidget::OnStartMatchClicked)
											[ MakeText(TEXT("开始匹配"), 11.f, UiWhite) ]
										]
										+ SHorizontalBox::Slot().AutoWidth()
										[
											SNew(SButton)
											.ButtonColorAndOpacity(FSlateColor(HexColor(240, 244, 248)))
											.ContentPadding(FMargin(16.f, 7.f))
											.OnClicked(this, &STrainPlatformWidget::OnCancelMatchClicked)
											[ MakeText(TEXT("取消匹配"), 11.f, UiButtonText) ]
										]
									]
									+ SVerticalBox::Slot().AutoHeight().Padding(0, 4, 0, 0)
									[
										SAssignNew(MatchStatusText, STextBlock)
										.Font(UiFont(10.f))
										.ColorAndOpacity(FSlateColor(UiText))
										.AutoWrapText(true)
									]
								)
							]
							+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
							[
								MakeSection(TEXT("C"), TEXT("发布招募（房主）"),
									SNew(SVerticalBox)
									+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
									[
										SAssignNew(TitleBox, SEditableTextBox)
										.Font(UiFont(11.f))
										.HintText(FText::FromString(TEXT("招募标题：木桩试炼·随便来")))
										.OnTextChanged(this, &STrainPlatformWidget::OnTitleChanged)
									]
									+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
									[
										SNew(SHorizontalBox)
										+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 4, 0)
										[
											SNew(SButton)
											.ButtonColorAndOpacity(FSlateColor(UiNavy))
											.ContentPadding(FMargin(16.f, 7.f))
											.OnClicked(this, &STrainPlatformWidget::OnPublishClicked)
											[ MakeText(TEXT("发布招募"), 11.f, UiWhite) ]
										]
										+ SHorizontalBox::Slot().AutoWidth()
										[
											SNew(SButton)
											.ButtonColorAndOpacity(FSlateColor(HexColor(240, 244, 248)))
											.ContentPadding(FMargin(16.f, 7.f))
											.OnClicked(this, &STrainPlatformWidget::OnCloseRecruitClicked)
											[ MakeText(TEXT("关闭招募"), 11.f, UiButtonText) ]
										]
									]
									+ SVerticalBox::Slot().AutoHeight().Padding(0, 4, 0, 0)
									[
										SAssignNew(RecruitHintText, STextBlock)
										.Font(UiFont(9.f))
										.ColorAndOpacity(FSlateColor(UiMuted))
										.AutoWrapText(true)
									]
								)
							]
							+ SVerticalBox::Slot().AutoHeight()
							[
								MakeSection(TEXT("D"), TEXT("申请与状态"),
									SAssignNew(DStateText, STextBlock)
									.Font(UiFont(10.f))
									.ColorAndOpacity(FSlateColor(UiOrange))
									.AutoWrapText(true)
								)
							]
						]
					]
				]
			]
		]
	];

	if (TitleBox.IsValid() && Session.IsValid())
	{
		TitleBox->SetText(FText::FromString(Session->GetRecruitTitleInput()));
	}
	RefreshDynamic();
}

void STrainPlatformWidget::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
	SCompoundWidget::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);
	RefreshDynamic();
}

FReply STrainPlatformWidget::OnPreviewKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent)
{
	if (InKeyEvent.GetKey() == EKeys::F4 && Session.IsValid())
	{
		// 先持有自身引用：关闭会从视口移除并释放组队平台，避免在事件回调内销毁 this。
		const TSharedRef<SWidget> Self = SharedThis(this);
		Session->ClosePlatform();
		return FReply::Handled();
	}
	return SCompoundWidget::OnPreviewKeyDown(MyGeometry, InKeyEvent);
}

FReply STrainPlatformWidget::OnEntryClicked(FString EntryId)
{
	if (Session.IsValid())
	{
		Session->ApplyToPlatformEntry(EntryId);
	}
	return FReply::Handled();
}

FReply STrainPlatformWidget::OnStartMatchClicked()
{
	if (Session.IsValid())
	{
		Session->StartQuickMatch();
	}
	return FReply::Handled();
}

FReply STrainPlatformWidget::OnCancelMatchClicked()
{
	if (Session.IsValid())
	{
		Session->CancelQuickMatch();
	}
	return FReply::Handled();
}

FReply STrainPlatformWidget::OnTargetClicked(FString Target)
{
	if (Session.IsValid())
	{
		Session->SetQuickMatchTarget(Target);
	}
	return FReply::Handled();
}

FReply STrainPlatformWidget::OnRoleClicked(FString RoleId)
{
	if (Session.IsValid())
	{
		Session->SetQuickMatchRole(RoleId);
	}
	return FReply::Handled();
}

FReply STrainPlatformWidget::OnPublishClicked()
{
	if (Session.IsValid())
	{
		FString Err;
		const FString Title = TitleBox.IsValid() ? TitleBox->GetText().ToString() : Session->GetRecruitTitleInput();
		Session->SetRecruitTitleInput(Title);
		if (!Session->PublishRecruit(Title, Err) && !Err.IsEmpty())
		{
			Session->SetPlatformStatus(Err);
		}
	}
	return FReply::Handled();
}

FReply STrainPlatformWidget::OnCloseRecruitClicked()
{
	if (Session.IsValid())
	{
		Session->CloseRecruit();
	}
	return FReply::Handled();
}

void STrainPlatformWidget::OnTitleChanged(const FText& NewText)
{
	if (!bRefreshing && Session.IsValid())
	{
		Session->SetRecruitTitleInput(NewText.ToString());
	}
}

void STrainPlatformWidget::RefreshDynamic()
{
	if (!Session.IsValid())
	{
		return;
	}
	bRefreshing = true;
	RefreshEntries();
	if (QuickTargetText.IsValid())
	{
		QuickTargetText->SetText(FText::FromString(FString::Printf(TEXT("当前目标：%s（训练假人固定可选；三波副本占位不可用）"), *Session->GetQuickMatchTarget())));
	}
	if (QuickRoleText.IsValid())
	{
		const FString Role = Session->GetQuickMatchRole();
		const FString RoleName = Role == TEXT("Confront") ? TEXT("对抗") : (Role == TEXT("Support") ? TEXT("辅助") : TEXT("强攻"));
		QuickRoleText->SetText(FText::FromString(FString::Printf(TEXT("当前定位：%s（默认强攻）"), *RoleName)));
	}
	if (MatchStatusText.IsValid())
	{
		FString Text;
		if (Session->IsQuickMatching())
		{
			Text = FString::Printf(TEXT("状态：匹配中…（模拟 2 秒，剩余 %.1fs）"), Session->GetQuickMatchRemaining());
		}
		else if (Session->GetPlatformEntries().ContainsByPredicate([](const FTrainPlatformTeamInfo& E) { return E.EntryId == TEXT("quick_match_result"); }))
		{
			Text = TEXT("状态：匹配成功 · 已生成“快速匹配 · 模拟队伍”（AI 补满 4 人），可在左侧加入");
		}
		else
		{
			Text = TEXT("状态：未匹配。开始匹配约 2 秒后生成一条模拟队伍（本地模拟，不访问网络）。");
		}
		MatchStatusText->SetText(FText::FromString(Text));
	}
	if (RecruitHintText.IsValid())
	{
		FString Hint = TEXT("目标：训练假人（固定） · 发布后在本机生成一条真实队伍招募；关闭招募不关闭已有 Listen Server。");
		if (Session->IsRecruitPublished())
		{
			Hint = TEXT("当前已发布招募；关闭后会移除本机注册条目，但仍保持当前 Listen Server。");
		}
		RecruitHintText->SetText(FText::FromString(Hint));
	}
	if (TitleBox.IsValid())
	{
		const FText Wanted = FText::FromString(Session->GetRecruitTitleInput());
		if (!TitleBox->GetText().EqualTo(Wanted))
		{
			TitleBox->SetText(Wanted);
		}
	}
	if (DStateText.IsValid())
	{
		FString Msg = Session->GetPlatformStatus();
		if (Msg.IsEmpty())
		{
			Msg = TEXT("已发送申请：等待房主接受… / 真实本机队伍会直接连入房主世界成为虚影，由房主在队伍面板接受。");
		}
		DStateText->SetText(FText::FromString(Msg));
	}
	bRefreshing = false;
}

void STrainPlatformWidget::RefreshEntries()
{
	if (!EntryBox.IsValid() || !Session.IsValid())
	{
		return;
	}
	const TArray<FTrainPlatformTeamInfo>& Entries = Session->GetPlatformEntries();
	FString Signature;
	for (const FTrainPlatformTeamInfo& E : Entries)
	{
		Signature += FString::Printf(TEXT("%s|%s|%s|%d|%d|%s|%s|%s;"), *E.EntryId, *E.Title, *E.HostName, E.MemberCount, E.MaxMembers, *E.ButtonLabel, E.bSimulated ? TEXT("sim") : TEXT("real"), E.bOwnTeam ? TEXT("own") : TEXT("other"));
	}
	if (Signature == EntrySignature && Signature != TEXT("empty"))
	{
		return;
	}
	EntrySignature = Signature;
	EntryBox->ClearChildren();

	for (const FTrainPlatformTeamInfo& E : Entries)
	{
		const FString EntryTag = E.bSimulated ? TEXT("本地模拟") : (E.bOwnTeam ? TEXT("本机真实队伍 · 自己的") : TEXT("本机真实队伍"));
		EntryBox->AddSlot().AutoHeight().Padding(0, 3.f)
		[
			SNew(SBorder)
			.BorderImage(MemberRowBrush())
			.Padding(FMargin(10.f, 6.f))
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()
					[ MakeText(FString::Printf(TEXT("%s"), *E.Title), 11.f, UiNavy) ]
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 2, 0, 0)
					[ MakeText(FString::Printf(TEXT("房主 %s · 队伍 %d/%d · 目标 %s · 需求 %s · %s"), *E.HostName, E.MemberCount, E.MaxMembers, *E.TargetName, *E.RoleName, *EntryTag), 9.f, UiText, true) ]
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(8.f, 0, 0, 0)
				[
					SNew(SButton)
					.ButtonColorAndOpacity(FSlateColor(E.bOwnTeam ? UiNavy : UiOrange))
					.ContentPadding(FMargin(14.f, 6.f))
					.OnClicked(this, &STrainPlatformWidget::OnEntryClicked, E.EntryId)
					[
						MakeText(E.ButtonLabel, 10.f, UiWhite)
					]
				]
			]
		];
	}

	if (Entries.Num() == 0)
	{
		EntryBox->AddSlot().AutoHeight().Padding(0, 4.f)[ MakeText(TEXT("（暂无招募）"), 10.f, UiMuted) ];
	}
}
