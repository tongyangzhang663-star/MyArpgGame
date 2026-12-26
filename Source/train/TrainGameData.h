#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "TrainTableRows.h"
#include "TrainGameData.generated.h"

class UDataTable;
class UTrainHeroDefinition;
class UTrainEnemyDefinition;

/**
 * 数据表单例（GameInstance 子系统）。
 * Content/Data/Tables/*.csv 为唯一数据源；首次取数前一次性加载并校验，
 * 校验失败时 IsDataValid() 为 false，调用方（启动界面）据此阻止进入个人世界。
 */
UCLASS()
class TRAIN_API UTrainGameData : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	static UTrainGameData* Get(const UObject* WorldContextObject);

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	/** 首次调用时加载；已尝试过则直接复用结果。 */
	void EnsureLoaded();
	/** 强制重新加载磁盘目录。 */
	bool Reload();
	/** 从指定目录重新加载（测试用：可指向临时目录注入错误数据）。 */
	bool ReloadFromDirectory(const FString& InDirectory);

	bool HasAttemptedLoad() const { return bLoadAttempted; }
	bool IsDataValid() const { return bLoadSucceeded; }
	const TArray<FString>& GetLoadErrors() const { return LoadErrors; }
	const TArray<FString>& GetLoadWarnings() const { return LoadWarnings; }

	/** 表名（不含扩展名，如 Heroes）→ DataTable（未加载/不存在时为空）。 */
	UDataTable* FindTable(const FString& TableName) const;

	template<typename RowT>
	const RowT* FindRow(const FString& TableName, FName RowName) const
	{
		const UDataTable* Table = FindTable(TableName);
		if (!Table || Table->GetRowStruct() != RowT::StaticStruct())
		{
			return nullptr;
		}
		return Table->FindRow<RowT>(RowName, TEXT("TrainGameData"));
	}

	const FTrainHeroRow* FindHero(FName HeroId) const { return FindRow<FTrainHeroRow>(TEXT("Heroes"), HeroId); }
	const FTrainSkillRow* FindSkill(FName SkillId) const { return FindRow<FTrainSkillRow>(TEXT("Skills"), SkillId); }
	const FTrainEnemyRow* FindEnemy(FName EnemyId) const { return FindRow<FTrainEnemyRow>(TEXT("Enemies"), EnemyId); }
	const FTrainRoleRow* FindRole(FName RoleId) const { return FindRow<FTrainRoleRow>(TEXT("Roles"), RoleId); }
	const FTrainCompanionRow* FindCompanion(FName CompanionId) const { return FindRow<FTrainCompanionRow>(TEXT("Companions"), CompanionId); }
	const FTrainBossRow* FindBoss(FName BossId) const { return FindRow<FTrainBossRow>(TEXT("Bosses"), BossId); }
	const FTrainBossSkillRow* FindBossSkill(FName BossSkillId) const { return FindRow<FTrainBossSkillRow>(TEXT("BossSkills"), BossSkillId); }
	const FTrainDungeonRow* FindDungeon(FName DungeonId) const { return FindRow<FTrainDungeonRow>(TEXT("Dungeons"), DungeonId); }
	const FTrainDropRow* FindDrop(FName DropId) const { return FindRow<FTrainDropRow>(TEXT("Drops"), DropId); }

	/** S5 查询接口。 */
	const FTrainAttributeRow* FindAttribute(FName AttributeId) const { return FindRow<FTrainAttributeRow>(TEXT("Attributes"), AttributeId); }
	const FTrainEquipmentRow* FindEquipment(FName EquipmentId) const { return FindRow<FTrainEquipmentRow>(TEXT("Equipment"), EquipmentId); }
	const FTrainSetRow* FindSet(FName SetId) const { return FindRow<FTrainSetRow>(TEXT("Sets"), SetId); }
	const FTrainGemRow* FindGem(FName GemId) const { return FindRow<FTrainGemRow>(TEXT("Gems"), GemId); }
	const FTrainRuneRow* FindRune(FName RuneId) const { return FindRow<FTrainRuneRow>(TEXT("Runes"), RuneId); }
	const FTrainFlowRow* FindFlow(FName FlowRowId) const { return FindRow<FTrainFlowRow>(TEXT("Flows"), FlowRowId); }
	const FTrainWeaponRow* FindWeapon(FName WeaponId) const { return FindRow<FTrainWeaponRow>(TEXT("Weapons"), WeaponId); }
	const FTrainTalentRow* FindTalent(FName TalentId) const { return FindRow<FTrainTalentRow>(TEXT("Talents"), TalentId); }
	const FTrainGameRuleRow* FindGameRule(FName RuleId) const { return FindRow<FTrainGameRuleRow>(TEXT("GameRules"), RuleId); }

	/** S6 查询接口。 */
	const FTrainRecipeRow* FindRecipe(FName RecipeId) const { return FindRow<FTrainRecipeRow>(TEXT("Recipes"), RecipeId); }
	TArray<FName> GetRecipeIds() const;

	/** 按 FlowId + Level 查找流脉行（遍历 Flows 表）。 */
	const FTrainFlowRow* FindFlowLevel(FName FlowId, int32 Level) const;
	/** 该流脉的最大等级（无行返回 0）。 */
	int32 GetMaxFlowLevel(FName FlowId) const;
	/** 按 ChoiceGroup 查找天赋行（同组 2 行，按 TalentId 结尾 A/B 排序，A 在前）。 */
	TArray<const FTrainTalentRow*> FindTalentGroup(const FString& Group, FName HeroId, FName FlowId, int32 UnlockLevel) const;

	TArray<FName> GetRowNamesOf(const FString& TableName) const;
	TArray<FName> GetEquipmentIds() const;
	TArray<FName> GetGemIds() const;
	TArray<FName> GetRuneIds() const;
	TArray<FName> GetWeaponIds() const;
	TArray<FName> GetTalentIds() const;

	/** 运行期定义（由 CSV 构建，GameInstance 生命周期内有效）。 */
	UTrainHeroDefinition* GetHeroDefinition(FName HeroId) const;
	UTrainEnemyDefinition* GetEnemyDefinition(FName EnemyId) const;

	TArray<FName> GetHeroIds() const;
	TArray<FName> GetSkillIds() const;
	TArray<FName> GetEnemyIds() const;
	TArray<FName> GetCompanionIds() const;
	TArray<FName> GetBossIds() const;
	TArray<FName> GetBossSkillIds() const;
	TArray<FName> GetBossSkillIdsForBoss(FName BossId) const;
	TArray<FName> GetDungeonIds() const;
	int32 GetTotalRowCount() const;

	/** 数据表所在目录。 */
	static FString GetTablesDirectory();

private:
	bool LoadAllFromDirectory(const FString& InDirectory);
	void BuildRuntimeDefinitions();
	void ResetState();

	UPROPERTY(Transient)
	TMap<FString, TObjectPtr<UDataTable>> Tables;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTrainHeroDefinition>> HeroDefinitions;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTrainEnemyDefinition>> EnemyDefinitions;

	bool bLoadAttempted = false;
	bool bLoadSucceeded = false;
	FString SourceDirectory;
	TArray<FString> LoadErrors;
	TArray<FString> LoadWarnings;
};
