#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "TrainProfile.h"
#include "Widgets/Input/SSpinBox.h"

class UTrainSessionSubsystem;
class SEditableTextBox;
class SButton;
class STextBlock;
class SHorizontalBox;
class SVerticalBox;

/**
 * 启动 / 档案与加入入口（图 1，C++ Slate 临时界面）。
 * A 档案 / B 进入个人世界 / C 加入房主世界 / D 设置 / E 退出与可读提示。
 */
class STrainStartupWidget : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(STrainStartupWidget) {}
		SLATE_ARGUMENT(UTrainSessionSubsystem*, Session)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;
	virtual bool SupportsKeyboardFocus() const override { return true; }

private:
	void RefreshDynamic();
	void RefreshProfileList();
	void OnProfileTextChanged(const FText& NewText);
	void OnAddressTextChanged(const FText& NewText);
	FReply OnCreateOrSelectClicked();
	void OnProfileButtonClicked(FString ProfileId);
	FReply OnEnterPersonalClicked();
	FReply OnJoinClicked();
	FReply OnExitClicked();
	void OnTierClicked(ETrainQualityTier Tier);
	void OnSensitivityCommitted(float Value, ETextCommit::Type CommitType);
	FString BuildProfileLine() const;
	FString BuildStatusLine() const;

	TWeakObjectPtr<UTrainSessionSubsystem> Session;
	TSharedPtr<SEditableTextBox> ProfileInputBox;
	TSharedPtr<SEditableTextBox> AddressInputBox;
	TSharedPtr<STextBlock> CurrentProfileText;
	TSharedPtr<STextBlock> StatusText;
	TSharedPtr<SSpinBox<float>> SensitivitySpin;
	TSharedPtr<SVerticalBox> ProfileListBox;
	TSharedPtr<STextBlock> TierLabels[3];
	TArray<ETrainQualityTier> TierValues;
	FString ProfileNameInput;
	FString ProfileListSignature;
	bool bRefreshing = false;
};

/**
 * 会话 / 队伍面板（图 3，房主 / 成员 / 未组队三种视角由状态决定；S3 增加 AI 队友与虚影入队申请）。
 * A 队伍 / B 房主或成员操作 / C 虚影入队申请与加入 / D 设置 / E 可读提示。
 */
class STrainSessionPanel : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(STrainSessionPanel) {}
		SLATE_ARGUMENT(UTrainSessionSubsystem*, Session)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;
	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnPreviewKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override;

private:
	void RefreshDynamic();
	void RefreshMembers();
	void RefreshApplicants();
	FReply OnEndLeaveClicked();
	FReply OnJoinClicked();
	FReply OnAddAIClicked();
	FReply OnPlatformClicked();
	FReply OnToggleAIFillClicked();
	FReply OnCancelApplicationClicked();
	void OnAcceptApplicant(int32 PlayerSlot);
	void OnRejectApplicant(int32 PlayerSlot);
	void OnRemoveAIClicked(int32 Index);
	void OnTierClicked(ETrainQualityTier Tier);
	void OnSensitivityCommitted(float Value, ETextCommit::Type CommitType);
	void OnAddressTextChanged(const FText& NewText);
	void OnKickClicked(int32 PlayerSlot, FString ProfileId);
	// S4：定位 / 准备 / 开始副本 / 退出放弃
	FReply OnRoleClicked(FString RoleId);
	FReply OnReadyClicked();
	FReply OnStartDungeonClicked();
	FReply OnExitAbandonClicked();

	TWeakObjectPtr<UTrainSessionSubsystem> Session;
	TSharedPtr<STextBlock> TitleText;
	TSharedPtr<STextBlock> TeamHeaderText;
	TSharedPtr<STextBlock> ProgressText;
	TSharedPtr<SVerticalBox> MemberBox;
	TSharedPtr<STextBlock> RuleText;
	TSharedPtr<SButton> EndLeaveButton;
	TSharedPtr<STextBlock> EndLeaveLabel;
	TSharedPtr<SButton> AddAIButton;
	TSharedPtr<SButton> PlatformButton;
	TSharedPtr<SButton> AIFillButton;
	TSharedPtr<STextBlock> AIFillLabel;
	TSharedPtr<STextBlock> HintsText;
	TSharedPtr<SVerticalBox> ApplicantBox;
	TSharedPtr<STextBlock> LocalApplicantText;
	TSharedPtr<SButton> CancelApplicationButton;
	TSharedPtr<SEditableTextBox> AddressInputBox;
	TSharedPtr<SButton> JoinButton;
	TSharedPtr<STextBlock> JoinHintText;
	TSharedPtr<STextBlock> SaveHintText;
	TSharedPtr<SSpinBox<float>> SensitivitySpin;
	TSharedPtr<STextBlock> TierLabels[3];
	TArray<ETrainQualityTier> TierValues;
	TSharedPtr<STextBlock> StatusText;
	TSharedPtr<STextBlock> RoleCountText;
	TSharedPtr<SButton> ReadyButton;
	TSharedPtr<STextBlock> ReadyLabel;
	TSharedPtr<SButton> StartDungeonButton;
	TSharedPtr<STextBlock> StartDungeonLabel;
	TSharedPtr<SButton> ExitAbandonButton;
	TSharedPtr<STextBlock> ExitAbandonLabel;
	TSharedPtr<STextBlock> S4HintText;
	FString MemberSignature;
	FString ApplicantSignature;
	bool bRefreshing = false;
};

/**
 * S3 组队平台（图 1，本地模拟招募 / 匹配，C++ Slate 临时界面）。
 * A 招募列表（本地模拟3条 + 本机真实队伍）/ B 快速匹配 / C 发布招募 / D 申请与状态。
 */
class STrainPlatformWidget : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(STrainPlatformWidget) {}
		SLATE_ARGUMENT(UTrainSessionSubsystem*, Session)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;
	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnPreviewKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override;

private:
	void RefreshDynamic();
	void RefreshEntries();
	FReply OnEntryClicked(FString EntryId);
	FReply OnStartMatchClicked();
	FReply OnCancelMatchClicked();
	FReply OnTargetClicked(FString Target);
	FReply OnRoleClicked(FString RoleId);
	FReply OnPublishClicked();
	FReply OnCloseRecruitClicked();
	void OnTitleChanged(const FText& NewText);

	TWeakObjectPtr<UTrainSessionSubsystem> Session;
	TSharedPtr<SVerticalBox> EntryBox;
	TSharedPtr<SEditableTextBox> TitleBox;
	TSharedPtr<STextBlock> MatchStatusText;
	TSharedPtr<STextBlock> QuickTargetText;
	TSharedPtr<STextBlock> QuickRoleText;
	TSharedPtr<STextBlock> RecruitHintText;
	TSharedPtr<STextBlock> DStateText;
	FString EntrySignature;
	bool bRefreshing = false;
};
