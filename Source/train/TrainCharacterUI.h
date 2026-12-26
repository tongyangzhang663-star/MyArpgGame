#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/DeclarativeSyntaxSupport.h"

class UTrainSessionSubsystem;
class UTrainProfileSubsystem;
class UTrainGameData;
class SVerticalBox;
class SBox;
struct FTrainProfileItem;

/**
 * S5/S6 角色界面：A 属性 / B 技能 / C 装备 / D 铭文 / E 合成 + 邮件视图（顶部「邮件（N）」进入）。
 * B 键打开（默认/上次页签，先关 T/P）；F4 关闭最上层；与 T 队伍面板 / P 组队平台互斥；不使用 Esc 键。
 * 副本内只读：写按钮禁用并提示「副本内不可更换装备、武器、铭文或升级技能/流脉」。
 */
class TRAIN_API STrainCharacterWidget : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(STrainCharacterWidget) {}
		SLATE_ARGUMENT(UTrainSessionSubsystem*, Session)
		SLATE_ARGUMENT(int32, InitialTab)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;
	virtual bool SupportsKeyboardFocus() const override { return true; }

	/** 当前页签：0=A 属性 1=B 技能 2=C 装备 3=D 铭文 4=E 合成；5=邮件视图（仅顶部按钮进入）。 */
	int32 GetActiveTab() const { return ActiveTab; }
	void SetActiveTab(int32 Tab);
	bool HasModalOpen() const { return Modal != EModal::None; }
	/** 关闭最上层模态（宝石选择/分解确认/合成确认）；无模态返回 false。 */
	bool DismissTopModal();
	/** 打开宝石选择模态（槽位上已有已穿戴装备且背包有宝石）。 */
	bool OpenGemPicker(int32 SlotIndex);
	/** 打开分解确认模态。 */
	bool OpenDisassembleConfirm(const FString& InstanceId);
	/** S6：打开合成确认模态（配方存在且当前可用时）。 */
	bool OpenSynthesizeConfirm(const FString& RecipeId);
	/** S6：确认当前合成弹窗（与“确认”按钮同一路径：执行一次 Synthesize 并关闭弹窗）。 */
	bool ConfirmSynthesizeModal();
	/** S6：当前打开确认弹窗的配方（无则空）。 */
	const FString& GetPendingSynthesizeRecipeId() const { return PendingSynthesizeRecipeId; }
	/** 测试/外部查询：当前提示文本。 */
	const FString& GetMessage() const { return Message; }

private:
	enum class EModal : uint8
	{
		None,
		GemPicker,
		Disassemble,
		SynthesizeConfirm
	};

	UTrainProfileSubsystem* GetProfile() const;
	const UTrainGameData* GetData() const;
	bool IsReadOnly() const;
	void Rebuild();
	TSharedRef<SWidget> BuildTopBar();
	TSharedRef<SWidget> BuildTabBar();
	TSharedRef<SWidget> BuildAttrPage();
	TSharedRef<SWidget> BuildSkillPage();
	TSharedRef<SWidget> BuildEquipPage();
	TSharedRef<SWidget> BuildRunePage();
	TSharedRef<SWidget> BuildSynthesizePage();
	TSharedRef<SWidget> BuildMailPage();
	TSharedRef<SWidget> BuildGemPickerModal();
	TSharedRef<SWidget> BuildDisassembleModal();
	TSharedRef<SWidget> BuildSynthesizeModal();

	/** 执行一次养成写操作（Op 名 + 槽位 + 参数；个人世界/房主本机直接执行，房主世界客机经房主批准后执行）。 */
	void RunOp(const FString& Op, int32 SlotIndex, const FString& Arg);
	/** 只读拦截：只读时写入提示并返回 true。 */
	bool BlockIfReadOnly();
	void ShowMessage(const FString& InMessage);
	int32 CountSetMatches(const FString& SetId) const;
	int32 CountSocketedGemsOfSet(const FString& SetId) const;
	FString GetSocketText(const FTrainProfileItem& Item, const FTrainProfileItem* GemItem) const;
	FString BuildRunePreview(const FString& RuneId, int32 SlotIndex) const;
	FString BuildItemDetail(const FTrainProfileItem& Item, bool bWorn) const;
	FString FormatMailTime(int64 UtcSeconds) const;

	TWeakObjectPtr<UTrainSessionSubsystem> Session;
	TSharedPtr<SVerticalBox> MainBox;
	TSharedPtr<SBox> ModalBox;

	int32 ActiveTab = 0;
	int32 BagFilter = 0;
	int32 BagPage = 0;
	int32 RunePage = 0;
	FString SelectedBagId;
	int32 SelectedSlot = -1;
	FString SelectedRuneId;
	EModal Modal = EModal::None;
	int32 PendingSocketSlot = -1;
	FString PendingDisassembleId;
	FString PendingSynthesizeRecipeId;
	FString Message;
	int64 LastRevision = -1;
	int64 LastSignature = 0;
	FString LastSessionGrowthMessage;
};
