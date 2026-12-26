#include "TrainCharacterUI.h"
#include "TrainSession.h"
#include "TrainProfile.h"
#include "TrainGameData.h"
#include "TrainTableRows.h"
#include "TrainGrowth.h"
#include "TrainPlayerState.h"
#include "TrainPlayerController.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/SNullWidget.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SSpacer.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Input/SButton.h"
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
	FLinearColor CHexColor(uint8 R, uint8 G, uint8 B, float A = 1.f)
	{
		FLinearColor C = FLinearColor::FromSRGBColor(FColor(R, G, B));
		C.A = A;
		return C;
	}

	const FLinearColor CWhite = FLinearColor::White;
	const FLinearColor CNavy = CHexColor(27, 58, 92);
	const FLinearColor COrange = CHexColor(232, 97, 26);
	const FLinearColor CText = CHexColor(52, 64, 80);
	const FLinearColor CMuted = CHexColor(120, 134, 150);
	const FLinearColor CBorder = CHexColor(208, 218, 230);
	const FLinearColor CCardBg = CHexColor(250, 251, 253);
	const FLinearColor CBg = CHexColor(237, 242, 247);
	const FLinearColor CGood = CHexColor(34, 139, 72);
	const FLinearColor CBad = CHexColor(190, 52, 48);
	// 按钮底色（Slate 默认按钮画刷）偏暗，按钮内文字统一用浅色，保证可读。
	const FLinearColor CButtonText = CHexColor(245, 247, 250);
	const FLinearColor CButtonTextActive = CHexColor(255, 196, 130);
	const FLinearColor CButtonTextDisabled = CHexColor(198, 205, 214);
	const FLinearColor CButtonSubText = CHexColor(206, 214, 224);

	FSlateFontInfo CFont(const float Size, const bool bBold = false)
	{
		static TSharedPtr<FCompositeFont> Composite;
		if (!Composite.IsValid())
		{
			TSharedRef<const FCompositeFont> Base = FCoreStyle::GetDefaultFont();
			Composite = MakeShared<FCompositeFont>(*Base);
			const FString FallbackPath = FPaths::ConvertRelativePathToFull(FPaths::EngineContentDir() / TEXT("Slate/Fonts/DroidSansFallback.ttf"));
			Composite->FallbackTypeface.Typeface.AppendFont(TEXT("Regular"), FallbackPath, EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
		}
		return FSlateFontInfo(Composite, Size, bBold ? TEXT("Bold") : TEXT("Regular"));
	}

	TSharedRef<SWidget> CTextBlock(const FString& InText, const float Size, const FLinearColor& Color, const bool bWrap = false, const bool bBold = false)
	{
		return SNew(STextBlock)
			.Text(FText::FromString(InText))
			.Font(CFont(Size, bBold))
			.ColorAndOpacity(FSlateColor(Color))
			.AutoWrapText(bWrap);
	}

	const FSlateBrush* CPanelBrush()
	{
		static const FSlateRoundedBoxBrush Brush(CWhite, 12.f, CBorder, 1.5f);
		return &Brush;
	}
	const FSlateBrush* CCardBrush()
	{
		static const FSlateRoundedBoxBrush Brush(CCardBg, 8.f, CHexColor(226, 232, 240), 1.f);
		return &Brush;
	}
	const FSlateBrush* COverlayBrush()
	{
		static const FSlateColorBrush Brush(CHexColor(10, 18, 28, 0.55f));
		return &Brush;
	}
	const FSlateBrush* CModalBrush()
	{
		static const FSlateRoundedBoxBrush Brush(CWhite, 12.f, CBorder, 1.5f);
		return &Brush;
	}
	const FSlateBrush* CBgBrush()
	{
		static const FSlateColorBrush Brush(CBg);
		return &Brush;
	}

	TSharedRef<SWidget> CButton(const FString& Label, const bool bEnabled, TFunction<FReply()> OnClick)
	{
		return SNew(SButton)
			.IsEnabled(bEnabled)
			.ButtonColorAndOpacity(FSlateColor(bEnabled ? CHexColor(240, 244, 248) : CHexColor(228, 232, 238)))
			.ContentPadding(FMargin(10.f, 4.f))
			.OnClicked_Lambda([OnClick]()
			{
				if (OnClick)
				{
					return OnClick();
				}
				return FReply::Handled();
			})
			[
				CTextBlock(Label, 10.f, bEnabled ? CButtonText : CButtonTextDisabled)
			];
	}

	/** 分区卡片：标题 + 内容。 */
	TSharedRef<SWidget> CCard(const FString& Title, const TSharedRef<SWidget>& Content)
	{
		return SNew(SBorder)
			.BorderImage(CCardBrush())
			.Padding(FMargin(10.f, 8.f))
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 5)
				[
					CTextBlock(Title, 12.f, CNavy, false, true)
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					Content
				]
			];
	}

	TSharedRef<SWidget> CRow(const FString& Label, const FString& Value)
	{
		return SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 8, 0)
			[
				CTextBlock(Label, 10.f, CMuted)
			]
			+ SHorizontalBox::Slot().FillWidth(1.f)
			[
				CTextBlock(Value, 10.f, CText, true)
			];
	}

	FString FormatStatList(const UTrainGameData* Data, const FString& StatsText)
	{
		TMap<FString, float> M;
		TrainGrowth::ParseStatText(StatsText, M);
		TArray<FString> Parts;
		for (const FString& AttrId : TrainGrowth::GetAttributeOrder())
		{
			if (const float* V = M.Find(AttrId))
			{
				Parts.Add(FString::Printf(TEXT("%s +%s"), *TrainGrowth::GetAttributeDisplayName(Data, FName(*AttrId)), *TrainGrowth::FormatStat(AttrId, *V)));
			}
		}
		for (const TPair<FString, float>& P : M)
		{
			if (TrainGrowth::GetAttributeIndex(FName(*P.Key)) < 0)
			{
				Parts.Add(FString::Printf(TEXT("%s +%s"), *P.Key, *TrainGrowth::FormatStat(P.Key, P.Value)));
			}
		}
		return Parts.Num() > 0 ? FString::Join(Parts, TEXT("；")) : FString(TEXT("—"));
	}

	FString ItemFilterLabel(const int32 Filter)
	{
		switch (Filter)
		{
		case 1: return TEXT("装备");
		case 2: return TEXT("宝石");
		case 3: return TEXT("铭文");
		default: return TEXT("全部");
		}
	}

	bool ItemMatchesFilter(const FTrainProfileItem& Item, const int32 Filter)
	{
		switch (Filter)
		{
		case 1: return Item.IsKind(TEXT("Equipment"));
		case 2: return Item.IsKind(TEXT("Gem"));
		case 3: return Item.IsKind(TEXT("Rune"));
		default: return true;
		}
	}

	int32 FindBagIndexById(const FTrainProfileData& D, const FString& InstanceId)
	{
		for (int32 i = 0; i < D.Bag.Num(); ++i)
		{
			if (D.Bag[i].InstanceId == InstanceId)
			{
				return i;
			}
		}
		return INDEX_NONE;
	}

	const TCHAR* SlotKeyOf(const int32 Index)
	{
		return TrainEquipmentSlotKey(Index);
	}

	FString EquippedSetLine(const UTrainGameData* Data, const FTrainProfileItem& Item)
	{
		if (Item.IsEmpty())
		{
			return TEXT("空");
		}
		const FString Name = TrainGrowth::GetItemShortName(Data, Item);
		if (Item.IsKind(TEXT("Equipment")))
		{
			return FString::Printf(TEXT("%s · 荣耀装等 %d"), *Name, Item.GloryLevel);
		}
		return Name;
	}

	// ---- S6 合成页辅助 ----
	bool IsRecipeMaterialId(const FString& Id)
	{
		return Id == TEXT("SynthesisShard") || Id == TEXT("TrainingShard") || Id == TEXT("EssenceShard");
	}

	FString RecipeInputDisplayName(const UTrainGameData* Data, const FString& InputId)
	{
		return IsRecipeMaterialId(InputId) ? TrainGrowth::GetMaterialDisplayName(InputId) : TrainGrowth::GetGemDisplayName(Data, InputId);
	}

	int32 RecipeInputHeld(const FTrainProfileData& D, const FString& InputId)
	{
		if (IsRecipeMaterialId(InputId))
		{
			return D.Materials.FindRef(InputId);
		}
		int32 Count = 0;
		for (const FTrainProfileItem& Item : D.Bag)
		{
			if (Item.IsKind(TEXT("Gem")) && Item.DefinitionId.Equals(InputId, ESearchCase::IgnoreCase))
			{
				++Count;
			}
		}
		return Count;
	}

	/** 配方产物预览行（装备：显示名 + 荣耀装等 + 词条等级/词条值；宝石：显示名 + 属性）。 */
	FString RecipePreviewText(const UTrainGameData* Data, const FTrainRecipeRow& Row)
	{
		const FString Name = Row.DisplayName.IsEmpty() ? Row.OutputId : Row.DisplayName;
		if (Row.OutputKind == TEXT("Equipment"))
		{
			if (const FTrainEquipmentRow* EqRow = Data ? Data->FindEquipment(FName(*Row.OutputId)) : nullptr)
			{
				const float AffixValue = TrainGrowth::ComputeAffixValue(Data, Row.OutputId, Row.AffixLevel);
				return FString::Printf(TEXT("%s · 荣耀装等 %d · 词条 Lv.%d %s +%s"),
					*Name, Row.GloryLevel, Row.AffixLevel,
					*TrainGrowth::GetAttributeDisplayName(Data, FName(*EqRow->AffixType)),
					*TrainGrowth::FormatStat(EqRow->AffixType, AffixValue));
			}
			return FString::Printf(TEXT("%s · 荣耀装等 %d · 词条 Lv.%d"), *Name, Row.GloryLevel, Row.AffixLevel);
		}
		if (const FTrainGemRow* GemRow = Data ? Data->FindGem(FName(*Row.OutputId)) : nullptr)
		{
			return FString::Printf(TEXT("%s · %s +%s"),
				*Name,
				*TrainGrowth::GetAttributeDisplayName(Data, FName(*GemRow->AffixType)),
				*TrainGrowth::FormatStat(GemRow->AffixType, GemRow->AffixValue));
		}
		return Name;
	}
}

// ---------------------------------------------------------------------------
// 生命周期
// ---------------------------------------------------------------------------

UTrainProfileSubsystem* STrainCharacterWidget::GetProfile() const
{
	const UTrainSessionSubsystem* S = Session.Get();
	UGameInstance* GI = S ? S->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<UTrainProfileSubsystem>() : nullptr;
}

const UTrainGameData* STrainCharacterWidget::GetData() const
{
	const UTrainSessionSubsystem* S = Session.Get();
	return S ? UTrainGameData::Get(S->GetWorld()) : nullptr;
}

bool STrainCharacterWidget::IsReadOnly() const
{
	const UTrainSessionSubsystem* S = Session.Get();
	if (!S)
	{
		return true;
	}
	if (S->IsDungeonWorld())
	{
		return true;
	}
	return false;
}

void STrainCharacterWidget::Construct(const FArguments& InArgs)
{
	Session = InArgs._Session;
	ActiveTab = FMath::Clamp(InArgs._InitialTab, 0, 4);
	SetCanTick(true);

	ChildSlot
	[
		SNew(SOverlay)
		+ SOverlay::Slot().HAlign(HAlign_Fill).VAlign(VAlign_Fill)
		[
			SNew(SBorder)
			.BorderImage(COverlayBrush())
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Center)
			[
				SNew(SBox)
				.WidthOverride(1240.f)
				.MaxDesiredHeight(880.f)
				[
					SNew(SBorder)
					.BorderImage(CPanelBrush())
					.Padding(FMargin(20.f, 14.f))
					[
						SAssignNew(MainBox, SVerticalBox)
					]
				]
			]
		]
		+ SOverlay::Slot().HAlign(HAlign_Fill).VAlign(VAlign_Fill)
		[
			SAssignNew(ModalBox, SBox)
		]
	];

	Rebuild();
}

void STrainCharacterWidget::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
	SCompoundWidget::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);
	// S5 联机：客机养成操作的房主批准/拒绝/执行结果异步返回，回显到提示栏。
	if (Session.IsValid())
	{
		const FString& AsyncMsg = Session->GetLastGrowthOpMessage();
		if (!AsyncMsg.IsEmpty() && AsyncMsg != LastSessionGrowthMessage)
		{
			LastSessionGrowthMessage = AsyncMsg;
			ShowMessage(AsyncMsg);
		}
	}
	UTrainProfileSubsystem* Profile = GetProfile();
	const int64 Rev = Profile ? Profile->GetRevision() : 0;
	if (Rev != LastRevision)
	{
		Rebuild();
	}
}

void STrainCharacterWidget::SetActiveTab(int32 Tab)
{
	ActiveTab = FMath::Clamp(Tab, 0, 4);
	Rebuild();
}

bool STrainCharacterWidget::DismissTopModal()
{
	if (Modal == EModal::None)
	{
		return false;
	}
	Modal = EModal::None;
	PendingSocketSlot = -1;
	PendingDisassembleId.Reset();
	PendingSynthesizeRecipeId.Reset();
	Rebuild();
	return true;
}

void STrainCharacterWidget::ShowMessage(const FString& InMessage)
{
	Message = InMessage;
	UE_LOG(LogTemp, Display, TEXT("[TrainGrowthUI] %s"), *Message);
}

bool STrainCharacterWidget::OpenGemPicker(int32 SlotIndex)
{
	UTrainProfileSubsystem* Profile = GetProfile();
	const UTrainGameData* Data = GetData();
	if (!Profile || !Data || !Profile->HasProfile())
	{
		return false;
	}
	const FTrainProfileData& D = Profile->GetData();
	if (!D.Equipment.IsValidIndex(SlotIndex))
	{
		return false;
	}
	const FTrainProfileItem& Item = D.Equipment[SlotIndex];
	if (!Item.IsKind(TEXT("Equipment")) || !Item.Gem.IsEmpty())
	{
		return false;
	}
	const FTrainEquipmentRow* Row = Data->FindEquipment(FName(*Item.DefinitionId));
	if (!Row || Row->GemSockets != TEXT("1"))
	{
		return false;
	}
	bool bHasGem = false;
	for (const FTrainProfileItem& BagItem : D.Bag)
	{
		if (BagItem.IsKind(TEXT("Gem")))
		{
			bHasGem = true;
			break;
		}
	}
	if (!bHasGem)
	{
		return false;
	}
	SelectedSlot = SlotIndex;
	PendingSocketSlot = SlotIndex;
	Modal = EModal::GemPicker;
	Rebuild();
	return Modal == EModal::GemPicker;
}

bool STrainCharacterWidget::OpenDisassembleConfirm(const FString& InstanceId)
{
	UTrainProfileSubsystem* Profile = GetProfile();
	if (!Profile || !Profile->HasProfile() || InstanceId.IsEmpty())
	{
		return false;
	}
	const FTrainProfileData& D = Profile->GetData();
	const int32 BagIdx = FindBagIndexById(D, InstanceId);
	if (!D.Bag.IsValidIndex(BagIdx) || !D.Bag[BagIdx].IsKind(TEXT("Equipment")))
	{
		return false;
	}
	PendingDisassembleId = InstanceId;
	Modal = EModal::Disassemble;
	Rebuild();
	return Modal == EModal::Disassemble;
}

bool STrainCharacterWidget::OpenSynthesizeConfirm(const FString& RecipeId)
{
	UTrainProfileSubsystem* Profile = GetProfile();
	const UTrainGameData* Data = GetData();
	if (!Profile || !Data || !Profile->HasProfile() || RecipeId.IsEmpty() || IsReadOnly())
	{
		return false;
	}
	FString Reason;
	if (!TrainGrowth::CanSynthesize(Profile->GetData(), Data, RecipeId, Reason))
	{
		ShowMessage(Reason.IsEmpty() ? FString(TEXT("当前无法合成")) : Reason);
		Rebuild();
		return false;
	}
	PendingSynthesizeRecipeId = RecipeId;
	Modal = EModal::SynthesizeConfirm;
	Rebuild();
	return Modal == EModal::SynthesizeConfirm;
}

bool STrainCharacterWidget::ConfirmSynthesizeModal()
{
	if (Modal != EModal::SynthesizeConfirm || PendingSynthesizeRecipeId.IsEmpty())
	{
		return false;
	}
	const FString RecipeIdCopy = PendingSynthesizeRecipeId;
	Modal = EModal::None;
	PendingSynthesizeRecipeId.Reset();
	if (BlockIfReadOnly())
	{
		Rebuild();
		return false;
	}
	RunOp(TEXT("Synthesize"), 0, RecipeIdCopy);
	return true;
}

bool STrainCharacterWidget::BlockIfReadOnly()
{
	if (!IsReadOnly())
	{
		return false;
	}
	Message = TEXT("副本内不可更换装备、武器、铭文或升级技能/流脉");
	return true;
}

// ---------------------------------------------------------------------------
// 重建
// ---------------------------------------------------------------------------

void STrainCharacterWidget::Rebuild()
{
	if (!MainBox.IsValid())
	{
		return;
	}
	UTrainProfileSubsystem* Profile = GetProfile();
	const UTrainGameData* Data = GetData();
	LastRevision = Profile ? Profile->GetRevision() : 0;

	MainBox->ClearChildren();
	if (ModalBox.IsValid())
	{
		ModalBox->SetContent(SNullWidget::NullWidget);
	}

	if (!Profile || !Profile->HasProfile() || !Data)
	{
		MainBox->AddSlot().AutoHeight().Padding(0, 8.f)
		[
			CTextBlock(TEXT("档案或数据表不可用，无法打开角色界面"), 12.f, CBad)
		];
		return;
	}

	FTrainProfileData& D = Profile->GetMutableData();
	// 清理失效选择。
	if (SelectedBagId.Len() > 0 && FindBagIndexById(D, SelectedBagId) == INDEX_NONE)
	{
		SelectedBagId.Reset();
	}
	if (SelectedSlot >= TrainEquipmentSlotCount)
	{
		SelectedSlot = -1;
	}
	if (SelectedRuneId.Len() > 0)
	{
		const int32 Idx = FindBagIndexById(D, SelectedRuneId);
		if (Idx == INDEX_NONE || !D.Bag[Idx].IsKind(TEXT("Rune")))
		{
			SelectedRuneId.Reset();
		}
	}

	MainBox->AddSlot().AutoHeight().Padding(0, 0, 0, 6)
	[
		BuildTopBar()
	];
	MainBox->AddSlot().AutoHeight().Padding(0, 0, 0, 6)
	[
		BuildTabBar()
	];

	if (!Message.IsEmpty())
	{
		MainBox->AddSlot().AutoHeight().Padding(0, 0, 0, 6)
		[
			CTextBlock(Message, 11.f, COrange, true)
		];
	}
	if (IsReadOnly())
	{
		MainBox->AddSlot().AutoHeight().Padding(0, 0, 0, 6)
		[
			CTextBlock(TEXT("副本内不可更换装备、武器、铭文或升级技能/流脉"), 11.f, CBad, true)
		];
	}

	TSharedRef<SWidget> Body = SNullWidget::NullWidget;
	switch (ActiveTab)
	{
	case 0: Body = BuildAttrPage(); break;
	case 1: Body = BuildSkillPage(); break;
	case 2: Body = BuildEquipPage(); break;
	case 3: Body = BuildRunePage(); break;
	case 4: Body = BuildSynthesizePage(); break;
	case 5: Body = BuildMailPage(); break;
	default: break;
	}
	MainBox->AddSlot().FillHeight(1.f).Padding(0, 0, 0, 0)
	[
		Body
	];

	if (ModalBox.IsValid())
	{
		if (Modal == EModal::GemPicker)
		{
			ModalBox->SetContent(BuildGemPickerModal());
		}
		else if (Modal == EModal::Disassemble)
		{
			ModalBox->SetContent(BuildDisassembleModal());
		}
		else if (Modal == EModal::SynthesizeConfirm)
		{
			ModalBox->SetContent(BuildSynthesizeModal());
		}
	}
}

TSharedRef<SWidget> STrainCharacterWidget::BuildTopBar()
{
	UTrainProfileSubsystem* Profile = GetProfile();
	const UTrainGameData* Data = GetData();
	if (!Profile || !Data)
	{
		return SNullWidget::NullWidget;
	}
	const FTrainProfileData& D = Profile->GetData();
	const int32 CurrentGlory = TrainGrowth::ComputeCurrentGlory(D);
	const int32 HighestGlory = FMath::Max(D.Glory.Highest, CurrentGlory);
	FString HeroName = D.Hero.SelectedHeroId;
	if (const FTrainHeroRow* Hero = Data->FindHero(FName(*D.Hero.SelectedHeroId)))
	{
		HeroName = Hero->DisplayName.ToString();
	}
	FString RoleName = D.Hero.RoleId;
	if (const FTrainRoleRow* Role = Data->FindRole(FName(*D.Hero.RoleId)))
	{
		RoleName = Role->DisplayName.ToString();
	}
	const FString Summary = FString::Printf(TEXT("%s · %s · 当前荣耀装等 %d（历史最高 %d）"), *HeroName, *RoleName, CurrentGlory, HighestGlory);
	const FString Resources = FString::Printf(TEXT("金币 %d · 精华 %d · 合成材料 %d · 副本钥匙 %d · 背包 %d/%d"),
		D.Currencies.Gold, D.Currencies.Essence, D.Materials.FindRef(TEXT("SynthesisShard")), D.DungeonKeys, D.Bag.Num(), UTrainProfileSubsystem::MaxBagEntries);

	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 12, 0)
			[
				CTextBlock(TEXT("角色（B 打开 · F4 关闭）"), 16.f, CNavy, false, true)
			]
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
			[
				CTextBlock(TEXT("与 T 队伍面板 / P 组队平台互斥"), 9.f, CMuted)
			]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 4.f, 0, 0)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
			[
				CTextBlock(Summary, 11.f, CText)
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 8, 0)
			[
				CTextBlock(Resources, 10.f, CMuted)
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				CButton(FString::Printf(TEXT("邮件（%d）"), D.Mailbox.Num()), true, [this]()
				{
					ActiveTab = 5;
					Rebuild();
					return FReply::Handled();
				})
			]
		];
}

TSharedRef<SWidget> STrainCharacterWidget::BuildTabBar()
{
	static const TCHAR* Labels[5] = { TEXT("A 属性"), TEXT("B 技能"), TEXT("C 装备"), TEXT("D 铭文"), TEXT("E 合成") };
	TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
	for (int32 i = 0; i < 5; ++i)
	{
		const bool bActive = ActiveTab == i;
		Row->AddSlot().AutoWidth().Padding(0, 0, 6, 0)
		[
			SNew(SButton)
			.ButtonColorAndOpacity(FSlateColor(bActive ? CHexColor(255, 234, 214) : CHexColor(240, 244, 248)))
			.ContentPadding(FMargin(14.f, 5.f))
			.OnClicked_Lambda([this, i]()
			{
				ActiveTab = i;
				Rebuild();
				return FReply::Handled();
			})
			[
				CTextBlock(Labels[i], 12.f, bActive ? CButtonTextActive : CButtonText, false, bActive)
			]
		];
	}
	if (ActiveTab == 5)
	{
		Row->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(6.f, 0, 0, 0)
		[
			CTextBlock(TEXT("邮件视图（返回角色可回到页签）"), 9.f, CMuted)
		];
	}
	return Row;
}

// ---------------------------------------------------------------------------
// A 属性页
// ---------------------------------------------------------------------------

TSharedRef<SWidget> STrainCharacterWidget::BuildAttrPage()
{
	UTrainProfileSubsystem* Profile = GetProfile();
	const UTrainGameData* Data = GetData();
	if (!Profile || !Data)
	{
		return SNullWidget::NullWidget;
	}
	const FTrainProfileData& D = Profile->GetData();
	const FTrainAttributeSnapshot Snap = TrainGrowth::BuildSnapshot(D, Data);

	TSharedRef<SVerticalBox> Table = SNew(SVerticalBox);
	// 表头
	Table->AddSlot().AutoHeight().Padding(0, 0, 0, 4)
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.6f)[CTextBlock(TEXT("属性"), 10.f, CMuted, false, true)]
		+ SHorizontalBox::Slot().FillWidth(1.f)[CTextBlock(TEXT("基础"), 10.f, CMuted, false, true)]
		+ SHorizontalBox::Slot().FillWidth(1.2f)[CTextBlock(TEXT("装备与养成"), 10.f, CMuted, false, true)]
		+ SHorizontalBox::Slot().FillWidth(1.f)[CTextBlock(TEXT("定位"), 10.f, CMuted, false, true)]
		+ SHorizontalBox::Slot().FillWidth(1.f)[CTextBlock(TEXT("最终"), 10.f, CMuted, false, true)]
	];
	for (int32 i = 0; i < TrainGrowth::GetAttributeOrder().Num(); ++i)
	{
		const FString AttrId = TrainGrowth::GetAttributeIdByIndex(i);
		const FString Name = TrainGrowth::GetAttributeDisplayName(Data, FName(*AttrId));
		const FString Base = TrainGrowth::FormatStat(AttrId, Snap.GetBase(FName(*AttrId)));
		const FString Growth = TrainGrowth::FormatStat(AttrId, Snap.GetGrowth(FName(*AttrId)));
		const FString Role = TrainGrowth::FormatStat(AttrId, Snap.GetRole(FName(*AttrId)));
		const FString Final = TrainGrowth::FormatStat(AttrId, Snap.GetFinal(FName(*AttrId)));
		Table->AddSlot().AutoHeight().Padding(0, 1.f)
		[
			SNew(SBorder)
			.BorderImage(CBgBrush())
			.Padding(FMargin(6.f, 2.f))
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.6f)[CTextBlock(Name, 10.f, CText)]
				+ SHorizontalBox::Slot().FillWidth(1.f)[CTextBlock(Base, 10.f, CMuted)]
				+ SHorizontalBox::Slot().FillWidth(1.2f)[CTextBlock(Growth, 10.f, CText)]
				+ SHorizontalBox::Slot().FillWidth(1.f)[CTextBlock(Role, 10.f, CMuted)]
				+ SHorizontalBox::Slot().FillWidth(1.f)[CTextBlock(Final, 10.f, CNavy, false, true)]
			]
		];
	}

	// 套装摘要
	TArray<TSharedRef<SWidget>> SetLines;
	for (const FName& SetName : Data->GetRowNamesOf(TEXT("Sets")))
	{
		const FTrainSetRow* SetRow = Data->FindSet(SetName);
		if (!SetRow)
		{
			continue;
		}
		const int32 Count = CountSetMatches(SetName.ToString());
		SetLines.Add(CTextBlock(FString::Printf(TEXT("%s：词条计数 %d（装备 %d + 宝石 %d）；2 件：%s；4 件：%s"),
			*SetRow->DisplayName.ToString(), Count, FMath::Max(0, Count - CountSocketedGemsOfSet(SetName.ToString())), CountSocketedGemsOfSet(SetName.ToString()),
			*SetRow->Effect2, *SetRow->Effect4), 10.f, CText, true));
	}

	// 用真实英雄/定位名称
	FString HeroName = D.Hero.SelectedHeroId;
	if (const FTrainHeroRow* Hero = Data->FindHero(FName(*D.Hero.SelectedHeroId)))
	{
		HeroName = Hero->DisplayName.ToString();
	}
	FString RoleName = D.Hero.RoleId;
	if (const FTrainRoleRow* Role = Data->FindRole(FName(*D.Hero.RoleId)))
	{
		RoleName = Role->DisplayName.ToString();
	}

	TSharedRef<SVerticalBox> RightCol = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
		[
			CRow(TEXT("英雄与定位："), FString::Printf(TEXT("%s · %s"), *HeroName, *RoleName))
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
		[
			CRow(TEXT("荣耀装等："), FString::Printf(TEXT("当前 %d / 历史最高 %d"), Snap.GloryCurrent, Snap.GloryHighest))
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
		[
			CTextBlock(TEXT("套装摘要"), 12.f, CNavy, false, true)
		];

	TSharedRef<SVerticalBox> SetsBox = SNew(SVerticalBox);
	for (const TSharedRef<SWidget>& Line : SetLines)
	{
		SetsBox->AddSlot().AutoHeight().Padding(0, 2.f)
		[
			Line
		];
	}
	RightCol->AddSlot().AutoHeight().Padding(0, 0, 0, 4)
	[
		SetsBox
	];

	return SNew(SScrollBox)
		+ SScrollBox::Slot()
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.3f).Padding(0, 0, 8, 0)
			[
				CCard(TEXT("属性表（基础 + 装备与养成 = 最终；定位增益在战斗结算叠加，不计入面板）"), Table)
			]
			+ SHorizontalBox::Slot().FillWidth(1.f)
			[
				CCard(TEXT("角色摘要与套装效果"), RightCol)
			]
		];
}

// ---------------------------------------------------------------------------
// B 技能页
// ---------------------------------------------------------------------------

TSharedRef<SWidget> STrainCharacterWidget::BuildSkillPage()
{
	UTrainProfileSubsystem* Profile = GetProfile();
	const UTrainGameData* Data = GetData();
	if (!Profile || !Data)
	{
		return SNullWidget::NullWidget;
	}
	FTrainProfileData& D = Profile->GetMutableData();
	const bool bReadOnly = IsReadOnly();

	// ---- 左栏：武器 + 4 技能 ----
	TSharedRef<SVerticalBox> Left = SNew(SVerticalBox);

	// 武器卡
	{
		const FTrainWeaponRow* WRow = Data->FindWeapon(FName(*D.Weapon.WeaponId));
		const FString WName = WRow ? WRow->DisplayName.ToString() : D.Weapon.WeaponId;
		const int32 MaxLv = WRow ? WRow->MaxLevel : 1;
		const float Bonus = WRow ? WRow->AttackBonusPerLevel * FMath::Max(0, D.Weapon.Level - 1) : 0.f;
		FString Reason;
		const bool bCan = TrainGrowth::CanUpgradeWeapon(D, Data, Reason);
		const bool bAtMax = D.Weapon.Level >= MaxLv;
		const FString BtnLabel = bAtMax ? TEXT("已达上限") : TEXT("升级");
		Left->AddSlot().AutoHeight().Padding(0, 0, 0, 6)
		[
			CCard(TEXT("武器"), SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					CRow(TEXT("名称："), FString::Printf(TEXT("%s  Lv.%d/%d"), *WName, D.Weapon.Level, MaxLv))
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					CRow(TEXT("攻击加成："), FString::Printf(TEXT("+%s（每级 +%s）"), *TrainGrowth::FormatStat(TEXT("Attack"), Bonus), *TrainGrowth::FormatStat(TEXT("Attack"), WRow ? WRow->AttackBonusPerLevel : 0.f)))
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					CRow(TEXT("升级费用："), FString::Printf(TEXT("金币 %d / 精华 %d"), WRow ? WRow->UpgradeGoldCost : 0, WRow ? WRow->UpgradeEssenceCost : 0))
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 4.f, 0, 0)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 8, 0)
					[
						CButton(BtnLabel, !bReadOnly && bCan, [this]()
						{
							if (BlockIfReadOnly()) { Rebuild(); return FReply::Handled(); }
							RunOp(TEXT("UpgradeWeapon"), 0, FString());
							return FReply::Handled();
						})
					]
					+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
					[
						CTextBlock(bAtMax ? TEXT("已达最高等级") : Reason, 9.f, bCan ? CGood : CMuted, true)
					]
				]
			)
		];
	}

	// 技能卡
	TSharedRef<SVerticalBox> SkillsBox = SNew(SVerticalBox);
	const FString HeroSkillIds[4] = { TEXT("BasicAttack"), TEXT("QSkill"), TEXT("Dodge"), TEXT("DodgeAttack") };
	for (int32 i = 0; i < 4; ++i)
	{
		const FString& SkillId = HeroSkillIds[i];
		const FTrainSkillRow* SRow = Data->FindSkill(FName(*SkillId));
		if (!SRow)
		{
			continue;
		}
		const int32 Lv = TrainGrowth::GetProfileSkillLevel(D, SkillId);
		const int32 MaxLv = FMath::Max(1, SRow->MaxLevel);
		const bool bUpgradable = MaxLv > 1 && Lv < MaxLv;
		const float CurMul = TrainGrowth::GetSkillMultiplier(Data, SkillId, Lv);
		const float NextMul = bUpgradable ? TrainGrowth::GetSkillMultiplier(Data, SkillId, Lv + 1) : CurMul;
		FString Reason;
		const bool bCan = TrainGrowth::CanUpgradeSkill(D, Data, SkillId, Reason);
		FString MulText = FString::Printf(TEXT("元素：%s · 倍率 %.2f"), *SRow->Element, CurMul);
		if (bUpgradable)
		{
			MulText += FString::Printf(TEXT(" → Lv.%d 倍率 %.2f"), Lv + 1, NextMul);
		}
		FString CostText = SRow->UpgradeMaterialCount > 0
			? FString::Printf(TEXT("金币 %d / 精华 %d / %s ×%d"), SRow->UpgradeGoldCost, SRow->UpgradeEssenceCost, *TrainGrowth::GetMaterialDisplayName(SRow->UpgradeMaterialId), SRow->UpgradeMaterialCount)
			: FString::Printf(TEXT("金币 %d / 精华 %d"), SRow->UpgradeGoldCost, SRow->UpgradeEssenceCost);
		FString KeyText = FString::Printf(TEXT("冷却 %.1fs · 体力 %.1f · 基础伤害 %.0f"), SRow->CooldownSeconds, SRow->StaminaCost, SRow->Damage);
		if (SRow->ToughnessDamage > 0.f)
		{
			KeyText += FString::Printf(TEXT(" · 削韧 %.1f"), SRow->ToughnessDamage);
		}
		const FString BtnLabel = (!bUpgradable) ? (MaxLv <= 1 ? TEXT("不可升级") : TEXT("已达上限")) : TEXT("升级");
		const FString ReasonText = (!bUpgradable) ? (MaxLv <= 1 ? TEXT("该技能不可升级") : TEXT("已达最高等级")) : Reason;

		SkillsBox->AddSlot().AutoHeight().Padding(0, 0, 0, 4)
		[
			SNew(SBorder)
			.BorderImage(CBgBrush())
			.Padding(FMargin(8.f, 5.f))
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(1.f)
					[
						CTextBlock(FString::Printf(TEXT("%s  Lv.%d/%d"), *SRow->DisplayName.ToString(), Lv, MaxLv), 11.f, CNavy, false, true)
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 6, 0)
					[
						CTextBlock(ReasonText, 9.f, bCan ? CGood : CMuted, true)
					]
					+ SHorizontalBox::Slot().AutoWidth()
					[
						CButton(BtnLabel, !bReadOnly && bCan, [this, SkillId]()
						{
							if (BlockIfReadOnly()) { Rebuild(); return FReply::Handled(); }
							RunOp(TEXT("UpgradeSkill"), 0, SkillId);
							return FReply::Handled();
						})
					]
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 2.f, 0, 0)
				[
					CTextBlock(FString::Printf(TEXT("%s · %s"), *MulText, *KeyText), 9.f, CText, true)
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 1.f, 0, 0)
				[
					CTextBlock(FString::Printf(TEXT("升级费用：%s"), *CostText), 9.f, CMuted, true)
				]
			]
		];
	}
	Left->AddSlot().AutoHeight()
	[
		CCard(TEXT("技能（普攻 / Q / 闪避 / 闪避攻击）"), SkillsBox)
	];

	// ---- 右栏：流脉 + 固定天赋 + 二选一天赋 ----
	TSharedRef<SVerticalBox> Right = SNew(SVerticalBox);
	const FString FlowId = D.Flow.FlowId;
	const FName HeroId = FName(*D.Hero.SelectedHeroId);
	const int32 FlowLevel = FMath::Max(0, D.Flow.Level);
	const int32 FlowMax = Data->GetMaxFlowLevel(FName(*FlowId));
	{
		// 已生效各级 StatBonus（1..FlowLevel）
		TArray<FString> CurrentBonus;
		for (int32 L = 1; L <= FlowLevel; ++L)
		{
			if (const FTrainFlowRow* FR = Data->FindFlowLevel(FName(*FlowId), L))
			{
				CurrentBonus.Add(FString::Printf(TEXT("Lv.%d：%s"), L, *FormatStatList(Data, FR->StatBonus)));
			}
		}
		const FTrainFlowRow* NextRow = Data->FindFlowLevel(FName(*FlowId), FlowLevel + 1);
		FString NextText;
		if (NextRow)
		{
			NextText = FString::Printf(TEXT("下一级（Lv.%d）：%s；消耗：金币 %d / 精华 %d / %s ×%d"),
				NextRow->Level, *FormatStatList(Data, NextRow->StatBonus), NextRow->GoldCost, NextRow->EssenceCost,
				*TrainGrowth::GetMaterialDisplayName(NextRow->MaterialId), NextRow->MaterialCount);
			if (NextRow->Level >= 2)
			{
				NextText += TEXT("；将解锁二选一天赋");
			}
		}
		else
		{
			NextText = TEXT("已达最高等级");
		}
		FString Reason;
		const bool bCanFlow = TrainGrowth::CanUpgradeFlow(D, Data, Reason);
		Right->AddSlot().AutoHeight().Padding(0, 0, 0, 6)
		[
			CCard(TEXT("流脉"), SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					CRow(TEXT("流脉："), FString::Printf(TEXT("%s · Lv.%d/%d"), *FlowId, FlowLevel, FlowMax))
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					CRow(TEXT("已生效："), CurrentBonus.Num() > 0 ? FString::Join(CurrentBonus, TEXT("；")) : FString(TEXT("暂无")))
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					CRow(TEXT("下一级："), NextText)
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 4.f, 0, 0)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 8, 0)
					[
						CButton(FlowLevel >= FlowMax ? TEXT("已达最高等级") : TEXT("流脉升级"), !bReadOnly && bCanFlow, [this]()
						{
							if (BlockIfReadOnly()) { Rebuild(); return FReply::Handled(); }
							RunOp(TEXT("UpgradeFlow"), 0, FString());
							return FReply::Handled();
						})
					]
					+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
					[
						CTextBlock(FlowLevel >= FlowMax ? TEXT("已达最高等级") : Reason, 9.f, bCanFlow ? CGood : CMuted, true)
					]
				]
			)
		];

		// 固定天赋（Lv1 解锁）
		const FTrainTalentRow* Fixed = nullptr;
		const FTrainTalentRow* ChoiceA = nullptr;
		const FTrainTalentRow* ChoiceB = nullptr;
		TrainGrowth::GetTalentRowForChoice(Data, FlowId, HeroId, 1, D.Flow.TalentChoice, Fixed, ChoiceA, ChoiceB);
		FString FixedText = TEXT("暂无");
		if (Fixed)
		{
			FixedText = FString::Printf(TEXT("%s（%s）· %s · %s"), *Fixed->DisplayName.ToString(),
				FlowLevel >= Fixed->UnlockLevel ? TEXT("已解锁") : TEXT("未解锁"), *Fixed->Description, *FormatStatList(Data, FString::Printf(TEXT("%s:%.4f"), *Fixed->Stat, Fixed->Value)));
		}
		Right->AddSlot().AutoHeight().Padding(0, 0, 0, 6)
		[
			CCard(TEXT("固定天赋（流脉 Lv1 解锁）"), SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					CTextBlock(FixedText, 10.f, CText, true)
				]
			)
		];

		// 二选一天赋（Lv2 解锁，免费切换）
		const FTrainTalentRow* UnlockFixed = nullptr;
		const FTrainTalentRow* RowA = nullptr;
		const FTrainTalentRow* RowB = nullptr;
		TrainGrowth::GetTalentRowForChoice(Data, FlowId, HeroId, 2, D.Flow.TalentChoice, UnlockFixed, RowA, RowB);
		const bool bChoiceUnlocked = FlowLevel >= 2;
		const FString& Choice = D.Flow.TalentChoice;
		auto MakeChoiceCard = [&](const FTrainTalentRow* Row, const FString& Key)
		{
			if (!Row)
			{
				return SNullWidget::NullWidget;
			}
			const bool bSelected = Choice.Equals(Key, ESearchCase::IgnoreCase);
			const FString Label = FString::Printf(TEXT("%s：%s · %s"), *Key, *Row->DisplayName.ToString(), *Row->Description);
			const FString StatText = FormatStatList(Data, FString::Printf(TEXT("%s:%.4f"), *Row->Stat, Row->Value));
			return StaticCastSharedRef<SWidget>(SNew(SBorder)
				.BorderImage(CBgBrush())
				.Padding(FMargin(8.f, 4.f))
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
					[
						CTextBlock(FString::Printf(TEXT("%s｜%s"), *Label, *StatText), 10.f, bSelected ? COrange : CText, true)
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
					[
						bSelected ? CTextBlock(TEXT("已选择"), 9.f, COrange, false, true)
						: CButton(bChoiceUnlocked ? TEXT("切换") : TEXT("未解锁（流脉 Lv2）"), !bReadOnly && bChoiceUnlocked && !bSelected, [this, Key]()
						{
							if (BlockIfReadOnly()) { Rebuild(); return FReply::Handled(); }
							RunOp(TEXT("SelectTalent"), 0, Key);
							return FReply::Handled();
						})
					]
				]);
		};
		TSharedRef<SVerticalBox> ChoiceBox = SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
			[
				MakeChoiceCard(RowA, TEXT("A"))
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
			[
				MakeChoiceCard(RowB, TEXT("B"))
			]
			+ SVerticalBox::Slot().AutoHeight()
			[
				CTextBlock(bChoiceUnlocked ? TEXT("二选一天赋可免费切换；默认 A 高亮。") : TEXT("未解锁（流脉 Lv2）"), 9.f, CMuted, true)
			];
		Right->AddSlot().AutoHeight()
		[
			CCard(TEXT("二选一天赋（流脉 Lv2 解锁）"), ChoiceBox)
		];
	}

	return SNew(SScrollBox)
		+ SScrollBox::Slot()
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.05f).Padding(0, 0, 8, 0)
			[
				Left
			]
			+ SHorizontalBox::Slot().FillWidth(1.f)
			[
				Right
			]
		];
}

// ---------------------------------------------------------------------------
// 套装计数辅助
// ---------------------------------------------------------------------------

int32 STrainCharacterWidget::CountSetMatches(const FString& SetId) const
{
	UTrainProfileSubsystem* Profile = GetProfile();
	const UTrainGameData* Data = GetData();
	if (!Profile || !Data)
	{
		return 0;
	}
	const FTrainProfileData& D = Profile->GetData();
	int32 Count = 0;
	for (int32 i = 0; i < D.Equipment.Num() && i < TrainEquipmentSlotCount; ++i)
	{
		const FTrainProfileItem& Item = D.Equipment[i];
		if (Item.IsEmpty() || !Item.IsKind(TEXT("Equipment")) || Item.DefinitionId.Equals(TEXT("LegacyEquip")))
		{
			continue;
		}
		const FTrainEquipmentRow* Row = Data->FindEquipment(FName(*Item.DefinitionId));
		if (!Row || Row->SetId != SetId)
		{
			continue;
		}
		Count += 1;
		if (!Item.Gem.IsEmpty())
		{
			Count += 1;
		}
	}
	return Count;
}

int32 STrainCharacterWidget::CountSocketedGemsOfSet(const FString& SetId) const
{
	UTrainProfileSubsystem* Profile = GetProfile();
	const UTrainGameData* Data = GetData();
	if (!Profile || !Data)
	{
		return 0;
	}
	const FTrainProfileData& D = Profile->GetData();
	int32 Count = 0;
	for (int32 i = 0; i < D.Equipment.Num() && i < TrainEquipmentSlotCount; ++i)
	{
		const FTrainProfileItem& Item = D.Equipment[i];
		if (Item.IsEmpty() || !Item.IsKind(TEXT("Equipment")) || Item.Gem.IsEmpty() || Item.DefinitionId.Equals(TEXT("LegacyEquip")))
		{
			continue;
		}
		const FTrainEquipmentRow* Row = Data->FindEquipment(FName(*Item.DefinitionId));
		if (Row && Row->SetId == SetId)
		{
			Count += 1;
		}
	}
	return Count;
}

// ---------------------------------------------------------------------------
// C 装备页
// ---------------------------------------------------------------------------

TSharedRef<SWidget> STrainCharacterWidget::BuildEquipPage()
{
	UTrainProfileSubsystem* Profile = GetProfile();
	const UTrainGameData* Data = GetData();
	if (!Profile || !Data)
	{
		return SNullWidget::NullWidget;
	}
	FTrainProfileData& D = Profile->GetMutableData();
	const bool bReadOnly = IsReadOnly();

	// ---- 左栏：5 槽 + 武器摘要 + 套装效果 ----
	TSharedRef<SVerticalBox> Left = SNew(SVerticalBox);
	TSharedRef<SVerticalBox> SlotsBox = SNew(SVerticalBox);
	for (int32 i = 0; i < TrainEquipmentSlotCount; ++i)
	{
		const bool bSelected = SelectedSlot == i && SelectedBagId.IsEmpty();
		const FTrainProfileItem* Item = D.Equipment.IsValidIndex(i) ? &D.Equipment[i] : nullptr;
		const FString Text = FString::Printf(TEXT("%d. %s：%s"), i + 1, TrainEquipmentSlotDisplayName(i), Item && !Item->IsEmpty() ? *EquippedSetLine(Data, *Item) : TEXT("空"));
		SlotsBox->AddSlot().AutoHeight().Padding(0, 2.f)
		[
			StaticCastSharedRef<SWidget>(SNew(SButton)
				.ButtonColorAndOpacity(FSlateColor(bSelected ? CHexColor(255, 234, 214) : CHexColor(240, 244, 248)))
				.ContentPadding(FMargin(8.f, 4.f))
				.OnClicked_Lambda([this, i]()
				{
					SelectedSlot = i;
					SelectedBagId.Reset();
					Rebuild();
					return FReply::Handled();
				})
				[
					CTextBlock(Text, 10.f, bSelected ? CButtonTextActive : CButtonText, true)
				])
		];
	}
	Left->AddSlot().AutoHeight().Padding(0, 0, 0, 6)
	[
		CCard(TEXT("装备槽（点击查看详情）"), SlotsBox)
	];

	// 武器摘要
	{
		const FTrainWeaponRow* WRow = Data->FindWeapon(FName(*D.Weapon.WeaponId));
		const FString WName = WRow ? WRow->DisplayName.ToString() : D.Weapon.WeaponId;
		Left->AddSlot().AutoHeight().Padding(0, 0, 0, 6)
		[
			CCard(TEXT("武器"), SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					CTextBlock(FString::Printf(TEXT("%s  Lv.%d/%d（升级在技能页操作）"), *WName, D.Weapon.Level, WRow ? WRow->MaxLevel : 1), 10.f, CText, true)
				]
			)
		];
	}

	// 套装效果区
	TSharedRef<SVerticalBox> SetBox = SNew(SVerticalBox);
	for (const FName& SetName : Data->GetRowNamesOf(TEXT("Sets")))
	{
		const FTrainSetRow* SetRow = Data->FindSet(SetName);
		if (!SetRow)
		{
			continue;
		}
		const int32 Gems = CountSocketedGemsOfSet(SetName.ToString());
		const int32 Total = CountSetMatches(SetName.ToString());
		const int32 Pieces = Total - Gems;
		const bool b2 = Total >= SetRow->Threshold2;
		const bool b4 = Total >= SetRow->Threshold4;
		const FString Eff2 = b2 ? FString::Printf(TEXT("已解锁 %s"), *SetRow->Effect2)
			: FString::Printf(TEXT("未解锁 %s"), *SetRow->Effect2);
		const FString Eff4 = b4 ? FString::Printf(TEXT("已解锁 %s"), *SetRow->Effect4)
			: FString::Printf(TEXT("未解锁 %s"), *SetRow->Effect4);
		SetBox->AddSlot().AutoHeight().Padding(0, 0, 0, 4)
		[
			CTextBlock(FString::Printf(TEXT("%s：装备 %d + 宝石 %d = %d（2 件：%s；4 件：%s）"),
				*SetRow->DisplayName.ToString(), Pieces, Gems, Total, *Eff2, *Eff4), 10.f, CText, true)
		];
	}
	Left->AddSlot().AutoHeight()
	[
		CCard(TEXT("套装效果"), SetBox)
	];

	// ---- 中栏：背包 ----
	TArray<int32> Filtered;
	for (int32 i = 0; i < D.Bag.Num(); ++i)
	{
		if (ItemMatchesFilter(D.Bag[i], BagFilter))
		{
			Filtered.Add(i);
		}
	}
	const int32 PageSize = 10;
	const int32 TotalPages = FMath::Max(1, FMath::CeilToInt((float)Filtered.Num() / (float)PageSize));
	BagPage = FMath::Clamp(BagPage, 0, TotalPages - 1);
	const int32 Start = BagPage * PageSize;
	const int32 End = FMath::Min(Filtered.Num(), Start + PageSize);

	TSharedRef<SVerticalBox> Middle = SNew(SVerticalBox);
	Middle->AddSlot().AutoHeight().Padding(0, 0, 0, 4)
	[
		CTextBlock(FString::Printf(TEXT("背包（%d/%d）"), D.Bag.Num(), UTrainProfileSubsystem::MaxBagEntries), 12.f, CNavy, false, true)
	];
	{
		TSharedRef<SHorizontalBox> FilterRow = SNew(SHorizontalBox);
		for (int32 f = 0; f < 4; ++f)
		{
			const bool bActive = BagFilter == f;
			FilterRow->AddSlot().AutoWidth().Padding(0, 0, 4, 0)
			[
				SNew(SButton)
				.ButtonColorAndOpacity(FSlateColor(bActive ? CHexColor(255, 234, 214) : CHexColor(240, 244, 248)))
				.ContentPadding(FMargin(8.f, 3.f))
				.OnClicked_Lambda([this, f]()
				{
					BagFilter = f;
					BagPage = 0;
					Rebuild();
					return FReply::Handled();
				})
				[
					CTextBlock(ItemFilterLabel(f), 10.f, bActive ? CButtonTextActive : CButtonText)
				]
			];
		}
		Middle->AddSlot().AutoHeight().Padding(0, 0, 0, 4)
		[
			FilterRow
		];
	}
	Middle->AddSlot().AutoHeight().Padding(0, 0, 0, 4)
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 6, 0)
		[
			CButton(TEXT("上一页"), BagPage > 0, [this]()
			{
				--BagPage;
				Rebuild();
				return FReply::Handled();
			})
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 6, 0)
		[
			CTextBlock(FString::Printf(TEXT("第 %d/%d 页"), BagPage + 1, TotalPages), 10.f, CMuted)
		]
		+ SHorizontalBox::Slot().AutoWidth()
		[
			CButton(TEXT("下一页"), BagPage + 1 < TotalPages, [this]()
			{
				++BagPage;
				Rebuild();
				return FReply::Handled();
			})
		]
	];

	TSharedRef<SVerticalBox> BagList = SNew(SVerticalBox);
	if (Filtered.Num() == 0)
	{
		BagList->AddSlot().AutoHeight().Padding(0, 4.f)
		[
			CTextBlock(TEXT("背包为空"), 10.f, CMuted)
		];
	}
	for (int32 k = Start; k < End; ++k)
	{
		const FTrainProfileItem& Item = D.Bag[Filtered[k]];
		const bool bSelected = SelectedBagId == Item.InstanceId;
		const FString Name = TrainGrowth::GetItemShortName(Data, Item);
		FString Line = Name;
		if (Item.IsKind(TEXT("Equipment")))
		{
			Line = FString::Printf(TEXT("%s（荣耀装等 %d）"), *Name, Item.GloryLevel);
		}
		const FString IdCopy = Item.InstanceId;
		BagList->AddSlot().AutoHeight().Padding(0, 1.f)
		[
			StaticCastSharedRef<SWidget>(SNew(SButton)
				.ButtonColorAndOpacity(FSlateColor(bSelected ? CHexColor(255, 234, 214) : CHexColor(240, 244, 248)))
				.ContentPadding(FMargin(8.f, 3.f))
				.OnClicked_Lambda([this, IdCopy]()
				{
					SelectedBagId = IdCopy;
					SelectedSlot = -1;
					Rebuild();
					return FReply::Handled();
				})
				[
					CTextBlock(Line, 10.f, bSelected ? CButtonTextActive : CButtonText, true)
				])
		];
	}
	Middle->AddSlot().AutoHeight()
	[
		CCard(TEXT("背包"), BagList)
	];

	// ---- 右栏：详情与操作 ----
	TSharedRef<SWidget> Detail = SNullWidget::NullWidget;
	TSharedRef<SWidget> Actions = SNullWidget::NullWidget;
	FString DetailTitle = TEXT("物品详情");
	if (SelectedSlot >= 0 && D.Equipment.IsValidIndex(SelectedSlot))
	{
		const FTrainProfileItem& Item = D.Equipment[SelectedSlot];
		DetailTitle = FString::Printf(TEXT("已穿戴 · %s"), TrainEquipmentSlotDisplayName(SelectedSlot));
		if (!Item.IsEmpty())
		{
			Detail = CTextBlock(BuildItemDetail(Item, true), 10.f, CText, true);
			const bool bHasSocket = GetSocketText(Item, nullptr) != TEXT("无孔");
			bool bBagHasGem = false;
			for (const FTrainProfileItem& B : D.Bag)
			{
				if (B.IsKind(TEXT("Gem")))
				{
					bBagHasGem = true;
					break;
				}
			}
			TSharedRef<SHorizontalBox> ActRow = SNew(SHorizontalBox);
			ActRow->AddSlot().AutoWidth().Padding(0, 0, 6, 0)
			[
				CButton(TEXT("卸下"), !bReadOnly, [this]()
				{
					if (BlockIfReadOnly()) { Rebuild(); return FReply::Handled(); }
					const int32 Slot = SelectedSlot;
					RunOp(TEXT("UnequipItem"), Slot, FString());
					return FReply::Handled();
				})
			];
			if (bHasSocket && bBagHasGem)
			{
				ActRow->AddSlot().AutoWidth().Padding(0, 0, 6, 0)
				[
					CButton(TEXT("镶嵌宝石"), !bReadOnly, [this]()
					{
						if (BlockIfReadOnly()) { Rebuild(); return FReply::Handled(); }
						OpenGemPicker(SelectedSlot);
						return FReply::Handled();
					})
				];
			}
			if (!Item.Gem.IsEmpty())
			{
				ActRow->AddSlot().AutoWidth().Padding(0, 0, 6, 0)
				[
					CButton(TEXT("卸下宝石"), !bReadOnly, [this]()
					{
						if (BlockIfReadOnly()) { Rebuild(); return FReply::Handled(); }
						const int32 Slot = SelectedSlot;
						RunOp(TEXT("UnsocketGem"), Slot, FString());
						return FReply::Handled();
					})
				];
			}
			Actions = ActRow;
		}
		else
		{
			Detail = CTextBlock(TEXT("空槽（从背包选择装备后点击「装备」）"), 10.f, CMuted, true);
		}
	}
	else if (!SelectedBagId.IsEmpty())
	{
		const int32 BagIdx = FindBagIndexById(D, SelectedBagId);
		if (D.Bag.IsValidIndex(BagIdx))
		{
			const FTrainProfileItem& Item = D.Bag[BagIdx];
			DetailTitle = FString::Printf(TEXT("背包物品 · %s"), Item.IsKind(TEXT("Equipment")) ? TEXT("装备") : Item.IsKind(TEXT("Gem")) ? TEXT("宝石") : TEXT("铭文"));
			Detail = CTextBlock(BuildItemDetail(Item, false), 10.f, CText, true);
			const FString IdCopy = Item.InstanceId;
			if (Item.IsKind(TEXT("Equipment")))
			{
				TSharedRef<SHorizontalBox> ActRow = SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 6, 0)
					[
						CButton(TEXT("装备"), !bReadOnly, [this, IdCopy]()
						{
							if (BlockIfReadOnly()) { Rebuild(); return FReply::Handled(); }
							RunOp(TEXT("EquipItem"), 0, IdCopy);
							return FReply::Handled();
						})
					]
					+ SHorizontalBox::Slot().AutoWidth()
					[
						CButton(TEXT("分解"), !bReadOnly, [this, IdCopy]()
						{
							if (BlockIfReadOnly()) { Rebuild(); return FReply::Handled(); }
							OpenDisassembleConfirm(IdCopy);
							return FReply::Handled();
						})
					];
				Actions = SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()
					[
						CTextBlock(TEXT("背包装备：装备 / 分解；镶嵌宝石需先装备到槽位后在已穿戴详情中操作。"), 9.f, CMuted, true)
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 4.f, 0, 0)
					[
						ActRow
					];
			}
			else if (Item.IsKind(TEXT("Gem")))
			{
				Actions = CTextBlock(TEXT("宝石操作说明：选择已穿戴且带空宝石孔的装备，点击「镶嵌宝石」选择本宝石（计入所在套装词条 +1）。"), 9.f, CMuted, true);
			}
			else
			{
				Actions = CTextBlock(TEXT("铭文操作说明：在「D 铭文」页签选择本铭文并点击「装备到」槽位按钮。"), 9.f, CMuted, true);
			}
		}
	}
	else
	{
		Detail = CTextBlock(TEXT("从左侧装备槽或中间背包中选择一件物品查看详情。"), 10.f, CMuted, true);
	}

	TSharedRef<SVerticalBox> Right = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			Detail
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 6.f, 0, 0)
		[
			Actions
		];
	Right->AddSlot().AutoHeight().Padding(0, 4.f, 0, 0)
	[
		CTextBlock(TEXT("当前/历史最高荣耀装等见顶栏。"), 9.f, CMuted)
	];

	return SNew(SScrollBox)
		+ SScrollBox::Slot()
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(0, 0, 6, 0)
			[
				Left
			]
			+ SHorizontalBox::Slot().FillWidth(1.05f).Padding(0, 0, 6, 0)
			[
				Middle
			]
			+ SHorizontalBox::Slot().FillWidth(1.25f)
			[
				CCard(DetailTitle, Right)
			]
		];
}

FString STrainCharacterWidget::GetSocketText(const FTrainProfileItem& Item, const FTrainProfileItem* GemItem) const
{
	const UTrainGameData* Data = GetData();
	if (!Item.IsKind(TEXT("Equipment")) || Item.DefinitionId.Equals(TEXT("LegacyEquip")))
	{
		return TEXT("无孔");
	}
	const FTrainEquipmentRow* Row = Data ? Data->FindEquipment(FName(*Item.DefinitionId)) : nullptr;
	if (!Row)
	{
		return TEXT("无孔");
	}
	TArray<FString> Pairs;
	Row->GemSockets.ParseIntoArray(Pairs, TEXT(";"), true);
	if (Pairs.Num() == 0)
	{
		return TEXT("无孔");
	}
	if (Item.Gem.IsEmpty())
	{
		return TEXT("空（可镶嵌）");
	}
	const FTrainGemRow* GemRow = Data ? Data->FindGem(FName(*Item.Gem)) : nullptr;
	if (GemRow)
	{
		return FString::Printf(TEXT("已镶嵌：%s（%s +%s）"), *TrainGrowth::GetGemDisplayName(Data, Item.Gem),
			*TrainGrowth::GetAttributeDisplayName(Data, FName(*GemRow->AffixType)), *TrainGrowth::FormatStat(GemRow->AffixType, GemRow->AffixValue));
	}
	return FString::Printf(TEXT("已镶嵌：%s"), *Item.Gem);
}

FString STrainCharacterWidget::BuildItemDetail(const FTrainProfileItem& Item, bool bWorn) const
{
	const UTrainProfileSubsystem* Profile = GetProfile();
	const UTrainGameData* Data = GetData();
	const FTrainProfileData* D = Profile ? &Profile->GetData() : nullptr;
	TArray<FString> Lines;
	Lines.Add(TrainGrowth::GetItemDisplayName(Data, Item));
	if (Item.IsKind(TEXT("Equipment")))
	{
		const FTrainEquipmentRow* Row = Data ? Data->FindEquipment(FName(*Item.DefinitionId)) : nullptr;
		if (Item.DefinitionId.Equals(TEXT("LegacyEquip")))
		{
			Lines.Add(TEXT("旧版宝箱装备：无套装/部位/词条/宝石孔"));
		}
		else if (Row)
		{
			FString SetName = Row->SetId;
			if (const FTrainSetRow* SetRow = Data->FindSet(FName(*Row->SetId)))
			{
				SetName = SetRow->DisplayName.ToString();
			}
			const int32 SlotIdx = TrainEquipmentSlotIndexFromKey(Row->Slot);
			const FString SlotName = SlotIdx >= 0 ? FString(TrainEquipmentSlotDisplayName(SlotIdx)) : Row->Slot;
			Lines.Add(FString::Printf(TEXT("套装：%s · 部位：%s"), *SetName, *SlotName));
			Lines.Add(FString::Printf(TEXT("基础属性：%s"), *FormatStatList(Data, Row->BaseStats)));
			Lines.Add(FString::Printf(TEXT("固定词条：%s Lv.%d +%s"), *TrainGrowth::GetAttributeDisplayName(Data, FName(*Row->AffixType)), Item.AffixLevel, *TrainGrowth::FormatStat(Row->AffixType, Item.AffixValue)));
			Lines.Add(FString::Printf(TEXT("宝石孔：%s"), *GetSocketText(Item, nullptr)));
			const int32 Total = CountSetMatches(Row->SetId);
			const FTrainSetRow* SetRow = Data->FindSet(FName(*Row->SetId));
			if (SetRow)
			{
				const int32 Gems = CountSocketedGemsOfSet(Row->SetId);
				Lines.Add(FString::Printf(TEXT("套装词条计数：装备 %d + 宝石 %d = %d；2 件：%s（%s）；4 件：%s（%s）"),
					Total - Gems, Gems, Total,
					*SetRow->Effect2, Total >= SetRow->Threshold2 ? TEXT("已解锁") : TEXT("未解锁"),
					*SetRow->Effect4, Total >= SetRow->Threshold4 ? TEXT("已解锁") : TEXT("未解锁")));
			}
			Lines.Add(TEXT("分解产出：合成材料 ×1（不可恢复；已装备物品需先卸下）"));
		}
	}
	else if (Item.IsKind(TEXT("Gem")))
	{
		const FTrainGemRow* Row = Data ? Data->FindGem(FName(*Item.DefinitionId)) : nullptr;
		if (Row)
		{
			Lines.Add(FString::Printf(TEXT("词条效果：%s +%s"), *TrainGrowth::GetAttributeDisplayName(Data, FName(*Row->AffixType)), *TrainGrowth::FormatStat(Row->AffixType, Row->AffixValue)));
			Lines.Add(TEXT("计入所在装备套装词条 +1；镶嵌到已穿戴装备的宝石孔。"));
		}
	}
	else if (Item.IsKind(TEXT("Rune")))
	{
		const FTrainRuneRow* Row = Data ? Data->FindRune(FName(*Item.DefinitionId)) : nullptr;
		if (Row)
		{
			Lines.Add(FString::Printf(TEXT("属性效果：%s +%s"), *TrainGrowth::GetAttributeDisplayName(Data, FName(*Row->Stat)), *TrainGrowth::FormatStat(Row->Stat, Row->Value)));
			Lines.Add(FString::Printf(TEXT("槽类型：%s"), Row->SlotType.IsEmpty() ? TEXT("Any") : *Row->SlotType));
		}
	}
	if (D)
	{
		const int32 Current = TrainGrowth::ComputeCurrentGlory(*D);
		Lines.Add(FString::Printf(TEXT("当前荣耀装等：%d（历史最高 %d）"), Current, FMath::Max(D->Glory.Highest, Current)));
	}
	if (bWorn)
	{
		Lines.Add(TEXT("已穿戴：可卸下 / 镶嵌 / 卸下宝石。"));
	}
	return FString::Join(Lines, TEXT("\n"));
}

// ---------------------------------------------------------------------------
// 模态：宝石选择 / 分解确认
// ---------------------------------------------------------------------------

TSharedRef<SWidget> STrainCharacterWidget::BuildGemPickerModal()
{
	UTrainProfileSubsystem* Profile = GetProfile();
	const UTrainGameData* Data = GetData();
	if (!Profile || !Data)
	{
		return SNullWidget::NullWidget;
	}
	const FTrainProfileData& D = Profile->GetData();
	const int32 Slot = PendingSocketSlot;
	TSharedRef<SVerticalBox> List = SNew(SVerticalBox);
	int32 GemCount = 0;
	for (int32 i = 0; i < D.Bag.Num(); ++i)
	{
		const FTrainProfileItem& Item = D.Bag[i];
		if (!Item.IsKind(TEXT("Gem")))
		{
			continue;
		}
		++GemCount;
		const FTrainGemRow* Row = Data->FindGem(FName(*Item.DefinitionId));
		const FString Line = Row
			? FString::Printf(TEXT("%s：%s +%s · 计入所在套装词条 +1"), *TrainGrowth::GetGemDisplayName(Data, Item.DefinitionId),
				*TrainGrowth::GetAttributeDisplayName(Data, FName(*Row->AffixType)), *TrainGrowth::FormatStat(Row->AffixType, Row->AffixValue))
			: TrainGrowth::GetGemDisplayName(Data, Item.DefinitionId);
		const FString IdCopy = Item.InstanceId;
		List->AddSlot().AutoHeight().Padding(0, 2.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
			[
				CTextBlock(Line, 10.f, CText, true)
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				CButton(TEXT("镶嵌"), !IsReadOnly(), [this, IdCopy, Slot]()
				{
					if (BlockIfReadOnly()) { Modal = EModal::None; Rebuild(); return FReply::Handled(); }
					Modal = EModal::None;
					PendingSocketSlot = -1;
					RunOp(TEXT("SocketGem"), Slot, IdCopy);
					return FReply::Handled();
				})
			]
		];
	}
	if (GemCount == 0)
	{
		List->AddSlot().AutoHeight().Padding(0, 4.f)
		[
			CTextBlock(TEXT("背包中没有可镶嵌的宝石"), 10.f, CMuted)
		];
	}

	return SNew(SBorder)
		.BorderImage(COverlayBrush())
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		[
			SNew(SBox)
			.WidthOverride(640.f)
			.MaxDesiredHeight(560.f)
			[
				SNew(SBorder)
				.BorderImage(CModalBrush())
				.Padding(FMargin(20.f, 14.f))
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
					[
						CTextBlock(TEXT("选择宝石镶嵌"), 14.f, CNavy, false, true)
					]
					+ SVerticalBox::Slot().AutoHeight().MaxHeight(380.f)
					[
						SNew(SScrollBox)
						+ SScrollBox::Slot()
						[
							List
						]
					]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right).Padding(0, 8.f, 0, 0)
					[
						CButton(TEXT("取消"), true, [this]()
						{
							Modal = EModal::None;
							PendingSocketSlot = -1;
							Rebuild();
							return FReply::Handled();
						})
					]
				]
			]
		];
}

TSharedRef<SWidget> STrainCharacterWidget::BuildDisassembleModal()
{
	UTrainProfileSubsystem* Profile = GetProfile();
	const UTrainGameData* Data = GetData();
	FString Name = PendingDisassembleId;
	int32 Glory = 0;
	if (Profile && Data)
	{
		const FTrainProfileData& D = Profile->GetData();
		const int32 Idx = FindBagIndexById(D, PendingDisassembleId);
		if (D.Bag.IsValidIndex(Idx))
		{
			Name = TrainGrowth::GetItemShortName(Data, D.Bag[Idx]);
			Glory = D.Bag[Idx].GloryLevel;
		}
	}
	const FString Body = FString::Printf(TEXT("确认分解「%s（荣耀装等 %d）」？分解后获得 合成材料 ×1，不可恢复；已装备物品需先卸下。"), *Name, Glory);
	const FString IdCopy = PendingDisassembleId;
	return SNew(SBorder)
		.BorderImage(COverlayBrush())
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		[
			SNew(SBox)
			.WidthOverride(560.f)
			[
				SNew(SBorder)
				.BorderImage(CModalBrush())
				.Padding(FMargin(22.f, 16.f))
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
					[
						CTextBlock(TEXT("分解确认"), 14.f, CNavy, false, true)
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 12)
					[
						CTextBlock(Body, 11.f, CText, true)
					]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 8, 0)
						[
							CButton(TEXT("确认分解"), !IsReadOnly(), [this, IdCopy]()
							{
								Modal = EModal::None;
								PendingDisassembleId.Reset();
								if (BlockIfReadOnly()) { Rebuild(); return FReply::Handled(); }
								RunOp(TEXT("DisassembleItem"), 0, IdCopy);
								return FReply::Handled();
							})
						]
						+ SHorizontalBox::Slot().AutoWidth()
						[
							CButton(TEXT("取消"), true, [this]()
							{
								Modal = EModal::None;
								PendingDisassembleId.Reset();
								Rebuild();
								return FReply::Handled();
							})
						]
					]
				]
			]
		];
}

// ---------------------------------------------------------------------------
// D 铭文页
// ---------------------------------------------------------------------------

FString STrainCharacterWidget::BuildRunePreview(const FString& RuneId, int32 SlotIndex) const
{
	const UTrainProfileSubsystem* Profile = GetProfile();
	const UTrainGameData* Data = GetData();
	const FTrainRuneRow* Row = Data ? Data->FindRune(FName(*RuneId)) : nullptr;
	if (!Profile || !Data || !Row)
	{
		return FString();
	}
	const FTrainProfileData& D = Profile->GetData();
	FTrainProfileData Copy = D;
	if (!Copy.Runes.IsValidIndex(SlotIndex))
	{
		Copy.Runes.SetNum(TrainRuneSlotCount);
	}
	Copy.Runes[SlotIndex] = RuneId;
	const FTrainAttributeSnapshot Before = TrainGrowth::BuildSnapshot(D, Data);
	const FTrainAttributeSnapshot After = TrainGrowth::BuildSnapshot(Copy, Data);
	const FName Attr(*Row->Stat);
	const FString AttrName = TrainGrowth::GetAttributeDisplayName(Data, Attr);
	return FString::Printf(TEXT("%s %s → %s"), *AttrName,
		*TrainGrowth::FormatStat(Row->Stat, Before.GetFinal(Attr)), *TrainGrowth::FormatStat(Row->Stat, After.GetFinal(Attr)));
}

TSharedRef<SWidget> STrainCharacterWidget::BuildRunePage()
{
	UTrainProfileSubsystem* Profile = GetProfile();
	const UTrainGameData* Data = GetData();
	if (!Profile || !Data)
	{
		return SNullWidget::NullWidget;
	}
	FTrainProfileData& D = Profile->GetMutableData();
	const bool bReadOnly = IsReadOnly();

	// ---- 左栏：3 槽 ----
	TSharedRef<SVerticalBox> Left = SNew(SVerticalBox);
	TSharedRef<SVerticalBox> Slots = SNew(SVerticalBox);
	for (int32 i = 0; i < TrainRuneSlotCount; ++i)
	{
		const FString RuneId = D.Runes.IsValidIndex(i) ? D.Runes[i] : FString();
		FString Line;
		FString Effect;
		if (RuneId.IsEmpty())
		{
			Line = FString::Printf(TEXT("槽位 %d：空槽（可从背包选择铭文装备）"), i + 1);
		}
		else
		{
			const FTrainRuneRow* Row = Data->FindRune(FName(*RuneId));
			Line = FString::Printf(TEXT("槽位 %d：%s"), i + 1, *TrainGrowth::GetRuneDisplayName(Data, RuneId));
			if (Row)
			{
				Effect = FString::Printf(TEXT("%s +%s"), *TrainGrowth::GetAttributeDisplayName(Data, FName(*Row->Stat)), *TrainGrowth::FormatStat(Row->Stat, Row->Value));
			}
		}
		Slots->AddSlot().AutoHeight().Padding(0, 0, 0, 4)
		[
			SNew(SBorder)
			.BorderImage(CBgBrush())
			.Padding(FMargin(8.f, 5.f))
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()[CTextBlock(Line, 10.f, CText, true)]
					+ SVerticalBox::Slot().AutoHeight()[CTextBlock(Effect, 9.f, CMuted, true)]
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					RuneId.IsEmpty() ? TSharedRef<SWidget>(SNullWidget::NullWidget)
					: StaticCastSharedRef<SWidget>(CButton(TEXT("卸下"), !bReadOnly, [this, i]()
					{
						if (BlockIfReadOnly()) { Rebuild(); return FReply::Handled(); }
						const int32 Slot = i;
						RunOp(TEXT("UnequipRune"), Slot, FString());
						return FReply::Handled();
					}))
				]
			]
		];
	}
	Left->AddSlot().AutoHeight().Padding(0, 0, 0, 6)
	[
		CCard(TEXT("铭文槽（3 槽）"), Slots)
	];
	// 当前铭文属性合计
	{
		TArray<FString> Totals;
		for (const FString& AttrId : TrainGrowth::GetAttributeOrder())
		{
			float Sum = 0.f;
			for (int32 i = 0; i < TrainRuneSlotCount && i < D.Runes.Num(); ++i)
			{
				if (D.Runes[i].IsEmpty())
				{
					continue;
				}
				if (const FTrainRuneRow* Row = Data->FindRune(FName(*D.Runes[i])))
				{
					if (Row->Stat == AttrId)
					{
						Sum += Row->Value;
					}
				}
			}
			if (!FMath::IsNearlyZero(Sum, 1e-5f))
			{
				Totals.Add(FString::Printf(TEXT("%s +%s"), *TrainGrowth::GetAttributeDisplayName(Data, FName(*AttrId)), *TrainGrowth::FormatStat(AttrId, Sum)));
			}
		}
		Left->AddSlot().AutoHeight()
		[
			CCard(TEXT("铭文规则与当前合计"),
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					CTextBlock(TEXT("规则：同铭文不可重复装备；装备后背包 -1；卸下需背包有空格；副本内只读。"), 9.f, CMuted, true)
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 3.f, 0, 0)
				[
					CRow(TEXT("当前铭文属性合计："), Totals.Num() > 0 ? FString::Join(Totals, TEXT("；")) : FString(TEXT("无")))
				]
			)
		];
	}

	// ---- 中栏：背包铭文列表 ----
	TArray<int32> RuneIndices;
	for (int32 i = 0; i < D.Bag.Num(); ++i)
	{
		if (D.Bag[i].IsKind(TEXT("Rune")))
		{
			RuneIndices.Add(i);
		}
	}
	const int32 PageSize = 10;
	const int32 TotalPages = FMath::Max(1, FMath::CeilToInt((float)RuneIndices.Num() / (float)PageSize));
	RunePage = FMath::Clamp(RunePage, 0, TotalPages - 1);
	const int32 Start = RunePage * PageSize;
	const int32 End = FMath::Min(RuneIndices.Num(), Start + PageSize);

	TSharedRef<SVerticalBox> Middle = SNew(SVerticalBox);
	Middle->AddSlot().AutoHeight().Padding(0, 0, 0, 4)
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
		[
			CTextBlock(FString::Printf(TEXT("背包 · 铭文（%d）"), RuneIndices.Num()), 12.f, CNavy, false, true)
		]
		+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 6, 0)
		[
			CButton(TEXT("上一页"), RunePage > 0, [this]()
			{
				--RunePage;
				Rebuild();
				return FReply::Handled();
			})
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 6, 0)
		[
			CTextBlock(FString::Printf(TEXT("第 %d/%d 页"), RunePage + 1, TotalPages), 10.f, CMuted)
		]
		+ SHorizontalBox::Slot().AutoWidth()
		[
			CButton(TEXT("下一页"), RunePage + 1 < TotalPages, [this]()
			{
				++RunePage;
				Rebuild();
				return FReply::Handled();
			})
		]
	];

	TSharedRef<SVerticalBox> RuneList = SNew(SVerticalBox);
	if (RuneIndices.Num() == 0)
	{
		RuneList->AddSlot().AutoHeight().Padding(0, 4.f)
		[
			CTextBlock(TEXT("背包中没有未装备的铭文"), 10.f, CMuted)
		];
	}
	for (int32 k = Start; k < End; ++k)
	{
		const FTrainProfileItem& Item = D.Bag[RuneIndices[k]];
		const FTrainRuneRow* Row = Data->FindRune(FName(*Item.DefinitionId));
		const FString Name = TrainGrowth::GetRuneDisplayName(Data, Item.DefinitionId);
		const FString Effect = Row
			? FString::Printf(TEXT("%s +%s · 槽类型 %s"), *TrainGrowth::GetAttributeDisplayName(Data, FName(*Row->Stat)), *TrainGrowth::FormatStat(Row->Stat, Row->Value), Row->SlotType.IsEmpty() ? TEXT("Any") : *Row->SlotType)
			: FString();
		const bool bSelected = SelectedRuneId == Item.InstanceId;
		const FString IdCopy = Item.InstanceId;
		RuneList->AddSlot().AutoHeight().Padding(0, 1.f)
		[
			StaticCastSharedRef<SWidget>(SNew(SButton)
				.ButtonColorAndOpacity(FSlateColor(bSelected ? CHexColor(255, 234, 214) : CHexColor(240, 244, 248)))
				.ContentPadding(FMargin(8.f, 3.f))
				.OnClicked_Lambda([this, IdCopy]()
				{
					SelectedRuneId = IdCopy;
					Rebuild();
					return FReply::Handled();
				})
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()[CTextBlock(Name, 10.f, bSelected ? CButtonTextActive : CButtonText, false, true)]
					+ SVerticalBox::Slot().AutoHeight()[CTextBlock(Effect, 9.f, CButtonSubText, true)]
				])
		];
	}
	Middle->AddSlot().AutoHeight()
	[
		CCard(TEXT("未装备铭文"), RuneList)
	];

	// ---- 右栏：所选铭文 + 装备到槽位 ----
	TSharedRef<SVerticalBox> Right = SNew(SVerticalBox);
	const int32 SelIdx = FindBagIndexById(D, SelectedRuneId);
	if (D.Bag.IsValidIndex(SelIdx) && D.Bag[SelIdx].IsKind(TEXT("Rune")))
	{
		const FTrainProfileItem& Item = D.Bag[SelIdx];
		const FTrainRuneRow* Row = Data->FindRune(FName(*Item.DefinitionId));
		const FString Name = TrainGrowth::GetRuneDisplayName(Data, Item.DefinitionId);
		const FString Effect = Row
			? FString::Printf(TEXT("%s +%s"), *TrainGrowth::GetAttributeDisplayName(Data, FName(*Row->Stat)), *TrainGrowth::FormatStat(Row->Stat, Row->Value))
			: FString();
		Right->AddSlot().AutoHeight()[
			CRow(TEXT("名称："), Name)
		];
		Right->AddSlot().AutoHeight()[
			CRow(TEXT("属性效果："), Effect)
		];
		Right->AddSlot().AutoHeight().Padding(0, 0, 0, 6)[
			CRow(TEXT("槽类型："), Row && !Row->SlotType.IsEmpty() ? Row->SlotType : FString(TEXT("Any")))
		];
		Right->AddSlot().AutoHeight().Padding(0, 0, 0, 4)[
			CTextBlock(TEXT("装备到："), 10.f, CNavy, false, true)
		];
		const FString IdCopy = Item.InstanceId;
		const FString RuneIdCopy = Item.DefinitionId;
		for (int32 slot = 0; slot < TrainRuneSlotCount; ++slot)
		{
			const bool bOccupied = D.Runes.IsValidIndex(slot) && !D.Runes[slot].IsEmpty();
			const bool bSame = bOccupied && D.Runes[slot] == RuneIdCopy;
			const FString Label = bOccupied ? FString::Printf(TEXT("槽位 %d（%s）"), slot + 1, bSame ? TEXT("已安装") : TEXT("已占用")) : FString::Printf(TEXT("槽位 %d（空）"), slot + 1);
			Right->AddSlot().AutoHeight().Padding(0, 1.f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 6, 0)
				[
					CButton(Label, !bReadOnly && !bOccupied, [this, slot, IdCopy]()
					{
						if (BlockIfReadOnly()) { Rebuild(); return FReply::Handled(); }
						const int32 Slot = slot;
						RunOp(TEXT("EquipRune"), Slot, IdCopy);
						return FReply::Handled();
					})
				]
				+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
				[
					CTextBlock(bOccupied ? TEXT("已占用") : BuildRunePreview(RuneIdCopy, slot), 9.f, CMuted, true)
				]
			];
		}
		Right->AddSlot().AutoHeight().Padding(0, 4.f, 0, 0)[
			CTextBlock(TEXT("装备后背包 -1；卸下需背包有空格；副本内只读"), 9.f, CMuted, true)
		];
	}
	else
	{
		Right->AddSlot().AutoHeight()
		[
			CTextBlock(TEXT("从中间列表选择一枚未装备铭文查看属性与装备槽位。"), 10.f, CMuted, true)
		];
	}

	return SNew(SScrollBox)
		+ SScrollBox::Slot()
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(0, 0, 6, 0)
			[
				Left
			]
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(0, 0, 6, 0)
			[
				Middle
			]
			+ SHorizontalBox::Slot().FillWidth(1.1f)
			[
				CCard(TEXT("所选铭文与属性变化预览"), Right)
			]
		];
}

// ---------------------------------------------------------------------------
// E 合成页（S6）
// ---------------------------------------------------------------------------

TSharedRef<SWidget> STrainCharacterWidget::BuildSynthesizePage()
{
	UTrainProfileSubsystem* Profile = GetProfile();
	const UTrainGameData* Data = GetData();
	if (!Profile || !Data)
	{
		return SNullWidget::NullWidget;
	}
	const FTrainProfileData& D = Profile->GetData();
	const bool bReadOnly = IsReadOnly();

	TSharedRef<SVerticalBox> Cards = SNew(SVerticalBox);
	const TArray<FName> RecipeIds = Data->GetRecipeIds();
	if (RecipeIds.Num() == 0)
	{
		Cards->AddSlot().AutoHeight().Padding(0, 6.f)
		[
			CTextBlock(TEXT("暂无可用配方"), 11.f, CMuted)
		];
	}
	for (const FName& RecipeName : RecipeIds)
	{
		const FString RecipeId = RecipeName.ToString();
		const FTrainRecipeRow* Row = Data->FindRecipe(RecipeName);
		if (!Row)
		{
			continue;
		}
		FString Reason;
		const bool bCan = TrainGrowth::CanSynthesize(D, Data, RecipeId, Reason);
		const bool bButtonEnabled = !bReadOnly && bCan;
		const FString CardStatus = bReadOnly
			? FString(TEXT("副本内不可更换装备、武器、铭文或升级技能/流脉"))
			: (Reason.IsEmpty() ? FString(TEXT("可合成")) : Reason);

		TSharedRef<SVerticalBox> CardBody = SNew(SVerticalBox);
		CardBody->AddSlot().AutoHeight().Padding(0, 0, 0, 3)
		[
			CTextBlock(FString::Printf(TEXT("产物预览：%s"), *RecipePreviewText(Data, *Row)), 10.f, CText, true)
		];

		auto AddInputLine = [&CardBody, Data, &D](const FString& InputId, int32 Need)
		{
			if (InputId.IsEmpty() || Need <= 0)
			{
				return;
			}
			const int32 Held = RecipeInputHeld(D, InputId);
			CardBody->AddSlot().AutoHeight().Padding(0, 0, 0, 2)
			[
				CTextBlock(FString::Printf(TEXT("消耗：%s %d/%d"), *RecipeInputDisplayName(Data, InputId), Held, Need), 10.f, CText)
			];
		};
		AddInputLine(Row->Input1Id, Row->Input1Count);
		AddInputLine(Row->Input2Id, Row->Input2Count);

		CardBody->AddSlot().AutoHeight().Padding(0, 0, 0, 2)
		[
			CTextBlock(FString::Printf(TEXT("费用：金币 %d / 精华 %d"), Row->GoldCost, Row->EssenceCost), 10.f, CText)
		];
		if (!Row->Description.IsEmpty())
		{
			CardBody->AddSlot().AutoHeight().Padding(0, 0, 0, 2)
			[
				CTextBlock(Row->Description, 9.f, CMuted, true)
			];
		}
		CardBody->AddSlot().AutoHeight().Padding(0, 4.f, 0, 0)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 10.f, 0)
			[
				CButton(TEXT("合成"), bButtonEnabled, [this, RecipeId]()
				{
					if (BlockIfReadOnly()) { Rebuild(); return FReply::Handled(); }
					PendingSynthesizeRecipeId = RecipeId;
					Modal = EModal::SynthesizeConfirm;
					Rebuild();
					return FReply::Handled();
				})
			]
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
			[
				CTextBlock(CardStatus, 9.f, bButtonEnabled ? CGood : CMuted, true)
			]
		];

		Cards->AddSlot().AutoHeight().Padding(0, 0, 0, 6)
		[
			SNew(SBorder)
			.BorderImage(CCardBrush())
			.Padding(FMargin(10.f, 8.f))
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
				[
					CTextBlock(Row->DisplayName.IsEmpty() ? Row->OutputId : Row->DisplayName, 12.f, CNavy, false, true)
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					CardBody
				]
			]
		];
	}

	return SNew(SScrollBox)
		+ SScrollBox::Slot()
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
			[
				CTextBlock(TEXT("E 合成"), 14.f, CNavy, false, true)
			]
			+ SVerticalBox::Slot().AutoHeight()
			[
				CCard(TEXT("配方列表（按 Recipes.csv 顺序）"), Cards)
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 6.f, 0, 0)
			[
				CTextBlock(TEXT("规则：合成消耗材料/宝石/金币/精华并产出一个新物品实例（装备进入背包不自动穿戴；宝石按 C 装备页规则镶嵌）；副本内只读不可合成。"), 9.f, CMuted, true)
			]
		];
}

TSharedRef<SWidget> STrainCharacterWidget::BuildSynthesizeModal()
{
	UTrainProfileSubsystem* Profile = GetProfile();
	const UTrainGameData* Data = GetData();
	if (!Profile || !Data)
	{
		return SNullWidget::NullWidget;
	}
	const FTrainProfileData& D = Profile->GetData();
	const FTrainRecipeRow* Row = Data->FindRecipe(FName(*PendingSynthesizeRecipeId));
	if (!Row)
	{
		return SNullWidget::NullWidget;
	}
	TArray<FString> Lines;
	Lines.Add(FString::Printf(TEXT("产物：%s"), *RecipePreviewText(Data, *Row)));
	auto AddConsume = [&Lines, Data, &D](const FString& InputId, int32 Need)
	{
		if (InputId.IsEmpty() || Need <= 0)
		{
			return;
		}
		const int32 Held = RecipeInputHeld(D, InputId);
		Lines.Add(FString::Printf(TEXT("消耗：%s %d → %d"), *RecipeInputDisplayName(Data, InputId), Held, FMath::Max(0, Held - Need)));
	};
	AddConsume(Row->Input1Id, Row->Input1Count);
	AddConsume(Row->Input2Id, Row->Input2Count);
	Lines.Add(FString::Printf(TEXT("消耗：金币 %d → %d"), D.Currencies.Gold, D.Currencies.Gold - Row->GoldCost));
	Lines.Add(FString::Printf(TEXT("消耗：精华 %d → %d"), D.Currencies.Essence, D.Currencies.Essence - Row->EssenceCost));
	Lines.Add(TEXT("确认后本次操作只执行一次；取消不改变任何数据。"));
	const FString Body = FString::Join(Lines, TEXT("\n"));

	return SNew(SBorder)
		.BorderImage(COverlayBrush())
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		[
			SNew(SBox)
			.WidthOverride(620.f)
			[
				SNew(SBorder)
				.BorderImage(CModalBrush())
				.Padding(FMargin(22.f, 16.f))
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
					[
						CTextBlock(TEXT("确认合成"), 14.f, CNavy, false, true)
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 12)
					[
						CTextBlock(Body, 11.f, CText, true)
					]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 8, 0)
						[
							CButton(TEXT("确认"), !IsReadOnly(), [this]()
							{
								ConfirmSynthesizeModal();
								return FReply::Handled();
							})
						]
						+ SHorizontalBox::Slot().AutoWidth()
						[
							CButton(TEXT("取消"), true, [this]()
							{
								Modal = EModal::None;
								PendingSynthesizeRecipeId.Reset();
								Rebuild();
								return FReply::Handled();
							})
						]
					]
				]
			]
		];
}

// ---------------------------------------------------------------------------
// 邮件视图
// ---------------------------------------------------------------------------

FString STrainCharacterWidget::FormatMailTime(int64 UtcSeconds) const
{
	if (UtcSeconds <= 0)
	{
		return TEXT("—");
	}
	const FDateTime Local = FDateTime::FromUnixTimestamp(UtcSeconds) + (FDateTime::Now() - FDateTime::UtcNow());
	return Local.ToString(TEXT("%Y-%m-%d %H:%M"));
}

TSharedRef<SWidget> STrainCharacterWidget::BuildMailPage()
{
	UTrainProfileSubsystem* Profile = GetProfile();
	const UTrainGameData* Data = GetData();
	if (!Profile || !Data)
	{
		return SNullWidget::NullWidget;
	}
	const FTrainProfileData& D = Profile->GetData();
	const bool bReadOnly = IsReadOnly();
	const int32 Capacity = TrainGrowth::GetMailboxCapacity(Data);

	TSharedRef<SVerticalBox> List = SNew(SVerticalBox);
	if (D.Mailbox.Num() == 0)
	{
		List->AddSlot().AutoHeight().Padding(0, 6.f)
		[
			CTextBlock(TEXT("暂无邮件"), 11.f, CMuted)
		];
	}
	for (const FTrainProfileMail& Mail : D.Mailbox)
	{
		TArray<FString> Attachments;
		for (const FTrainProfileItem& A : Mail.Attachments)
		{
			if (A.IsKind(TEXT("Equipment")))
			{
				Attachments.Add(FString::Printf(TEXT("%s（荣耀装等 %d）"), *TrainGrowth::GetItemShortName(Data, A), A.GloryLevel));
			}
			else
			{
				Attachments.Add(TrainGrowth::GetItemShortName(Data, A));
			}
		}
		const FString AttachText = Attachments.Num() > 0 ? FString::Join(Attachments, TEXT("；")) : FString(TEXT("（无附件）"));
		const FString MailIdCopy = Mail.MailId;
		List->AddSlot().AutoHeight().Padding(0, 0, 0, 6)
		[
			SNew(SBorder)
			.BorderImage(CBgBrush())
			.Padding(FMargin(10.f, 7.f))
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
					[
						CTextBlock(FString::Printf(TEXT("%s"), *Mail.Subject), 11.f, CNavy, false, true)
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 8, 0)
					[
						CTextBlock(FString::Printf(TEXT("发件人：系统 · %s"), *FormatMailTime(Mail.CreatedAt)), 9.f, CMuted)
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
					[
						CButton(TEXT("领取"), !bReadOnly && Mail.Attachments.Num() > 0, [this, MailIdCopy]()
						{
							if (BlockIfReadOnly()) { Rebuild(); return FReply::Handled(); }
							RunOp(TEXT("ClaimMail"), 0, MailIdCopy);
							return FReply::Handled();
						})
					]
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 3.f, 0, 0)
				[
					CTextBlock(Mail.Body, 10.f, CText, true)
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 2.f, 0, 0)
				[
					CTextBlock(FString::Printf(TEXT("附件：%s"), *AttachText), 10.f, CText, true)
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 2.f, 0, 0)
				[
					CTextBlock(Mail.ExpiresAt > 0 ? FString::Printf(TEXT("过期时间：%s"), *FormatMailTime(Mail.ExpiresAt)) : TEXT("过期时间：永不过期"), 9.f, CMuted)
				]
			]
		];
	}

	return SNew(SScrollBox)
		+ SScrollBox::Slot()
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 12.f, 0)
				[
					CTextBlock(FString::Printf(TEXT("邮件（%d）· 系统邮件"), D.Mailbox.Num()), 14.f, CNavy, false, true)
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					CButton(TEXT("返回角色"), true, [this]()
					{
						ActiveTab = 0;
						Rebuild();
						return FReply::Handled();
					})
				]
			]
			+ SVerticalBox::Slot().AutoHeight()
			[
				CCard(TEXT("邮件列表"), List)
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 6.f, 0, 0)
			[
				CTextBlock(FString::Printf(TEXT("容量 %d/%d；领取规则：附件全部进入背包（宝石/铭文/装备逐件占格），背包不足时整封不可领取；过期邮件由系统自动移除。"), D.Mailbox.Num(), Capacity), 9.f, CMuted, true)
			]
		];
}

// ---------------------------------------------------------------------------
// 写操作统一入口
// ---------------------------------------------------------------------------

void STrainCharacterWidget::RunOp(const FString& Op, int32 SlotIndex, const FString& Arg)
{
	if (BlockIfReadOnly())
	{
		Rebuild();
		return;
	}
	UTrainProfileSubsystem* Profile = GetProfile();
	if (!Profile || !Profile->HasProfile())
	{
		ShowMessage(TEXT("档案不可用"));
		Rebuild();
		return;
	}
	FString Msg;
	bool bOk = false;
	if (Session.IsValid())
	{
		// 个人世界/房主本机直接执行；房主世界客机提交房主校验批准后在本机执行（结果异步回显）。
		bOk = Session->RequestGrowthOp(Op, SlotIndex, Arg, Msg);
	}
	else
	{
		bOk = TrainGrowth::ExecuteGrowthOp(Profile, Op, SlotIndex, Arg, Msg);
	}
	if (Msg.IsEmpty())
	{
		Msg = bOk ? TEXT("已完成") : TEXT("操作失败");
	}
	ShowMessage(Msg);
	if (Session.IsValid())
	{
		Session->ShowBanner(Msg, 3.5f);
	}
	Rebuild();
}
