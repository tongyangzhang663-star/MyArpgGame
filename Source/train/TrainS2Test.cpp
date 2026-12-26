#include "TrainS2Test.h"

#include "TrainGameData.h"
#include "TrainTableRows.h"
#include "TrainProfile.h"
#include "TrainQuality.h"
#include "TrainSession.h"
#include "TrainDataAssets.h"
#include "TrainAttributeSet.h"
#include "TrainBaseHero.h"
#include "TrainDummy.h"
#include "TrainDungeonEntrance.h"
#include "TrainPlayerController.h"
#include "AbilitySystemComponent.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "Engine/DataTable.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GenericPlatform/GenericPlatformMisc.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

static const TCHAR* GAllTables[] = {
	TEXT("Heroes"), TEXT("Skills"), TEXT("Attributes"), TEXT("Roles"), TEXT("Enemies"), TEXT("Bosses"),
	TEXT("BossSkills"), TEXT("Dungeons"), TEXT("Equipment"), TEXT("Sets"), TEXT("Gems"), TEXT("Runes"), TEXT("Drops"), TEXT("Flows"), TEXT("Companions"),
	TEXT("Weapons"), TEXT("Talents"), TEXT("GameRules"), TEXT("Recipes"),
};

ATrainS2TestGameMode::ATrainS2TestGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
}

void ATrainS2TestGameMode::StartPlay()
{
	Super::StartPlay();
	SourceTablesDir = UTrainGameData::GetTablesDirectory();
	TempTablesDir = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Tools/S2TestData"));
	StartTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
	bRan = false;
	bFinished = false;
	UE_LOG(LogTemp, Display, TEXT("[S2Test] StartPlay, game mode=%s"), *GetClass()->GetName());
}

void ATrainS2TestGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (bFinished)
	{
		return;
	}
	const float T = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
	if (T - StartTime > 240.f)
	{
		Check(false, TEXT("S2 自动化测试总超时 240 s"));
		Finish();
		return;
	}
	if (bRan)
	{
		return;
	}
	// 给角色 BeginPlay / 玩家状态初始化留一帧以上。
	if (T - StartTime < 0.3f)
	{
		return;
	}
	bRan = true;
	RunAll();
	Finish();
}

void ATrainS2TestGameMode::Check(bool bCondition, const FString& What)
{
	if (bCondition)
	{
		++PassCount;
		UE_LOG(LogTemp, Display, TEXT("[S2Test] OK: %s"), *What);
	}
	else
	{
		++FailCount;
		UE_LOG(LogTemp, Error, TEXT("[S2Test] FAIL: %s"), *What);
	}
}

void ATrainS2TestGameMode::Finish()
{
	if (bFinished)
	{
		return;
	}
	CleanupTestProfiles();
	bFinished = true;
	const bool bOk = FailCount == 0 && PassCount > 0;
	UE_LOG(LogTemp, Display, TEXT("[S2Test] ===== RESULT: %s (pass=%d fail=%d) ====="), bOk ? TEXT("PASS") : TEXT("FAIL"), PassCount, FailCount);
	FPlatformMisc::RequestExitWithStatus(false, bOk ? 0 : 1);
}

void ATrainS2TestGameMode::CleanupTestProfiles()
{
	if (UTrainProfileSubsystem* Profiles = GetGameInstance() ? GetGameInstance()->GetSubsystem<UTrainProfileSubsystem>() : nullptr)
	{
		Profiles->DeleteTestProfile(TEXT("Test_S2Unit"));
		Profiles->DeleteTestProfile(TEXT("Test_S2Unit2"));
		Profiles->DeleteTestProfile(TEXT("Test_S2V0"));
		Profiles->DeleteTestProfile(TEXT("Test_S2New"));
	}
	IFileManager& FM = IFileManager::Get();
	FM.Delete(*UTrainProfileSubsystem::GetProfileFilePath(TEXT("PIE-99")), false, true, true);
	FM.Delete(*UTrainProfileSubsystem::GetProfileFilePath(TEXT("PIE-99"), TEXT("bak")), false, true, true);
	FM.Delete(*UTrainProfileSubsystem::GetProfileFilePath(TEXT("PIE-99"), TEXT("tmp")), false, true, true);
	FM.DeleteDirectory(*TempTablesDir, false, true);
}

void ATrainS2TestGameMode::RunAll()
{
	TestDataTables();
	TestWorldData();
	TestDataValidation();
	TestProfiles();
	TestQuality();
	TestAddressAndSession();
}

void ATrainS2TestGameMode::TestDataTables()
{
	UGameInstance* GI = GetGameInstance();
	UTrainGameData* Data = GI ? GI->GetSubsystem<UTrainGameData>() : nullptr;
	Check(Data != nullptr, TEXT("可取得 UTrainGameData 子系统"));
	if (!Data)
	{
		return;
	}
	Data->EnsureLoaded();
	Check(Data->IsDataValid(), TEXT("19 张数据表加载且校验通过"));
	if (!Data->IsDataValid())
	{
		for (const FString& E : Data->GetLoadErrors())
		{
			UE_LOG(LogTemp, Error, TEXT("[S2Test] 数据错误：%s"), *E);
		}
		return;
	}
	Check(Data->GetLoadErrors().Num() == 0, TEXT("数据校验错误列表为空"));
	Check(Data->GetLoadWarnings().Num() == 0, TEXT("数据校验警告列表为空"));
	Check(Data->GetTotalRowCount() == 98, FString::Printf(TEXT("19 表合计 98 行（实际 %d）"), Data->GetTotalRowCount()));

	for (const TCHAR* TableName : GAllTables)
	{
		Check(Data->FindTable(TableName) != nullptr, FString::Printf(TEXT("表 %s 已加载"), TableName));
	}
	if (UDataTable* Heroes = Data->FindTable(TEXT("Heroes")))
	{
		Check(Heroes->GetRowNames().Num() == 2, TEXT("Heroes 2 行（Hero01/Hero02）"));
	}
	if (UDataTable* Skills = Data->FindTable(TEXT("Skills")))
	{
		Check(Skills->GetRowNames().Num() == 4, TEXT("Skills 4 行（BasicAttack/QSkill/Dodge/DodgeAttack）"));
	}
	if (UDataTable* Attributes = Data->FindTable(TEXT("Attributes")))
	{
		Check(Attributes->GetRowNames().Num() == 19, TEXT("Attributes 19 行"));
	}
	if (UDataTable* Roles = Data->FindTable(TEXT("Roles")))
	{
		Check(Roles->GetRowNames().Num() == 3, TEXT("Roles 3 行（Assault/Confront/Support）"));
	}
	if (UDataTable* Enemies = Data->FindTable(TEXT("Enemies")))
	{
		Check(Enemies->GetRowNames().Num() == 5, TEXT("Enemies 5 行（TrainingDummy/Mob/Mob_Melee/Mob_Ranged/Mob_Charge）"));
	}
	if (UDataTable* Bosses = Data->FindTable(TEXT("Bosses")))
	{
		Check(Bosses->GetRowNames().Num() == 2, TEXT("Bosses 2 行（Boss_1/Boss_2）"));
	}
	if (UDataTable* BossSkills = Data->FindTable(TEXT("BossSkills")))
	{
		Check(BossSkills->GetRowNames().Num() == 6, TEXT("BossSkills 6 行（每 Boss 3 招）"));
	}
	if (UDataTable* Dungeons = Data->FindTable(TEXT("Dungeons")))
	{
		Check(Dungeons->GetRowNames().Num() == 1, TEXT("Dungeons 1 行（Dungeon_S4）"));
	}
	if (UDataTable* Drops = Data->FindTable(TEXT("Drops")))
	{
		Check(Drops->GetRowNames().Num() == 15, TEXT("Drops 15 行（宝箱 7 + WorldKill 8）"));
	}
	{
		struct FExpectedRow { const TCHAR* Name; int32 Rows; };
		const FExpectedRow Expected[] = {
			{ TEXT("Equipment"), 10 }, { TEXT("Sets"), 2 }, { TEXT("Gems"), 2 }, { TEXT("Runes"), 3 },
			{ TEXT("Flows"), 4 }, { TEXT("Weapons"), 2 }, { TEXT("Talents"), 6 }, { TEXT("GameRules"), 5 },
		};
		for (const FExpectedRow& E : Expected)
		{
			if (UDataTable* Table = Data->FindTable(E.Name))
			{
				Check(Table->GetRowNames().Num() == E.Rows, FString::Printf(TEXT("S5 表 %s %d 行（实际 %d）"), E.Name, E.Rows, Table->GetRowNames().Num()));
			}
			else
			{
				Check(false, FString::Printf(TEXT("S5 表 %s 存在"), E.Name));
			}
		}
	}

	const FTrainHeroRow* Hero01 = Data->FindHero(TEXT("Hero01"));
	Check(Hero01 != nullptr, TEXT("Heroes 可查 Hero01"));
	if (Hero01)
	{
		Check(FMath::IsNearlyEqual(Hero01->MaxHealth, 1000.f), TEXT("Hero01 MaxHealth=1000"));
		Check(FMath::IsNearlyEqual(Hero01->MaxStamina, 100.f), TEXT("Hero01 MaxStamina=100"));
		Check(FMath::IsNearlyEqual(Hero01->MoveSpeed, 500.f), TEXT("Hero01 MoveSpeed=500"));
		Check(FMath::IsNearlyEqual(Hero01->CameraFOV, 90.f), TEXT("Hero01 CameraFOV=90"));
		Check(FMath::IsNearlyEqual(Hero01->LockRange, 2000.f), TEXT("Hero01 LockRange=2000"));
		Check(FMath::IsNearlyEqual(Hero01->HeroResetDelay, 2.f), TEXT("Hero01 HeroResetDelay=2"));
		Check(Hero01->DefaultAbilities.Contains(TEXT("BasicAttack")) && Hero01->DefaultAbilities.Contains(TEXT("QSkill")) && Hero01->DefaultAbilities.Contains(TEXT("Dodge")), TEXT("Hero01 DefaultAbilities=BasicAttack/QSkill/Dodge"));
	}
	Check(Data->FindHero(TEXT("Hero02")) != nullptr, TEXT("Heroes 可查 Hero02"));
	Check(Data->FindRole(TEXT("Assault")) != nullptr && Data->FindRole(TEXT("Confront")) != nullptr && Data->FindRole(TEXT("Support")) != nullptr, TEXT("Roles 可查 Assault/Confront/Support"));

	const FTrainSkillRow* Basic = Data->FindSkill(TEXT("BasicAttack"));
	Check(Basic && FMath::IsNearlyEqual(Basic->Damage, 100.f) && FMath::IsNearlyEqual(Basic->AttackInterval, 0.6f) && FMath::IsNearlyEqual(Basic->Range, 400.f), TEXT("BasicAttack 100/0.6/400"));
	Check(Basic && Basic->AbilityTag == TEXT("Ability.BasicAttack"), TEXT("BasicAttack AbilityTag=Ability.BasicAttack"));
	const FTrainSkillRow* Q = Data->FindSkill(TEXT("QSkill"));
	Check(Q && FMath::IsNearlyEqual(Q->Damage, 250.f) && FMath::IsNearlyEqual(Q->CooldownSeconds, 6.f) && FMath::IsNearlyEqual(Q->Range, 400.f), TEXT("QSkill 250/6/400"));
	const FTrainSkillRow* Dodge = Data->FindSkill(TEXT("Dodge"));
	Check(Dodge && FMath::IsNearlyEqual(Dodge->StaminaCost, 25.f) && FMath::IsNearlyEqual(Dodge->InvincibleSeconds, 0.3f) && FMath::IsNearlyEqual(Dodge->StaminaRegenDelay, 1.f) && FMath::IsNearlyEqual(Dodge->StaminaRegenPerSecond, 20.f), TEXT("Dodge 25/0.3/1/20"));
	const FTrainSkillRow* DodgeAttack = Data->FindSkill(TEXT("DodgeAttack"));
	Check(DodgeAttack && FMath::IsNearlyEqual(DodgeAttack->Damage, 130.f) && FMath::IsNearlyEqual(DodgeAttack->DurationSeconds, 3.f) && DodgeAttack->AbilityTag.IsEmpty(), TEXT("DodgeAttack 130/3/空 AbilityTag（被动状态）"));

	const FTrainEnemyRow* Dummy = Data->FindEnemy(TEXT("TrainingDummy"));
	Check(Dummy && FMath::IsNearlyEqual(Dummy->MaxHealth, 10000.f) && FMath::IsNearlyEqual(Dummy->AttackRange, 300.f) && FMath::IsNearlyEqual(Dummy->AttackInterval, 5.f) && FMath::IsNearlyEqual(Dummy->AttackWindup, 1.f) && FMath::IsNearlyEqual(Dummy->AttackDamage, 50.f) && FMath::IsNearlyEqual(Dummy->ResetDelay, 2.f), TEXT("TrainingDummy 10000/300/5/1/50/2"));
	Check(Data->FindEnemy(TEXT("Mob")) != nullptr, TEXT("Enemies 可查 Mob"));

	UTrainHeroDefinition* HeroDef = Data->GetHeroDefinition(TEXT("Hero01"));
	Check(HeroDef && FMath::IsNearlyEqual(HeroDef->MaxHealth, 1000.f) && HeroDef->DefaultAbilities.Num() == 3, TEXT("运行时 Hero01 定义由 CSV 构建（MaxHealth=1000，3 个能力）"));
	UTrainEnemyDefinition* DummyDef = Data->GetEnemyDefinition(TEXT("TrainingDummy"));
	Check(DummyDef && FMath::IsNearlyEqual(DummyDef->MaxHealth, 10000.f) && FMath::IsNearlyEqual(DummyDef->AttackDamage, 50.f), TEXT("运行时 TrainingDummy 定义由 CSV 构建"));
}

void ATrainS2TestGameMode::TestWorldData()
{
	APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	ATrainBaseHero* Hero = PC ? Cast<ATrainBaseHero>(PC->GetPawn()) : nullptr;
	Check(Hero != nullptr, TEXT("世界内存在 ATrainBaseHero"));
	ATrainDummy* Dummy = nullptr;
	for (TActorIterator<ATrainDummy> It(GetWorld()); It; ++It)
	{
		Dummy = *It;
		break;
	}
	Check(Dummy != nullptr, TEXT("世界内存在 ATrainDummy"));
	if (Hero)
	{
		const UTrainVitalAttributeSet* Vital = Hero->GetVitalAttributeSet();
		const UTrainHeroAttributeSet* HeroSet = Hero->GetHeroAttributeSet();
		Check(Vital && HeroSet, TEXT("英雄属性集可用"));
		if (Vital)
		{
			Check(FMath::IsNearlyEqual(Vital->GetHealth(), 1000.f, 0.01f) && FMath::IsNearlyEqual(Vital->GetMaxHealth(), 1000.f, 0.01f), TEXT("英雄初始生命 1000/1000（来自 CSV）"));
		}
		if (HeroSet)
		{
			Check(FMath::IsNearlyEqual(HeroSet->GetStamina(), 100.f, 0.01f) && FMath::IsNearlyEqual(HeroSet->GetMaxStamina(), 100.f, 0.01f), TEXT("英雄初始耐力 100/100（来自 CSV）"));
		}
		if (const UCharacterMovementComponent* Move = Hero->GetCharacterMovement())
		{
			Check(FMath::IsNearlyEqual(Move->MaxWalkSpeed, 500.f, 0.01f), FString::Printf(TEXT("英雄移动速度 500（实际 %.1f）"), Move->MaxWalkSpeed));
		}
		Check(FMath::IsNearlyEqual(Hero->GetBasicAttackDamage(), 100.f) && FMath::IsNearlyEqual(Hero->GetQSkillDamage(), 250.f) && FMath::IsNearlyEqual(Hero->GetDodgeAttackDamage(), 130.f) && FMath::IsNearlyEqual(Hero->GetDodgeStaminaCost(), 25.f) && FMath::IsNearlyEqual(Hero->GetLockRange(), 2000.f), TEXT("英雄技能与锁敌数值来自 CSV"));
	}
	if (Dummy)
	{
		Check(FMath::IsNearlyEqual(Dummy->GetHealthValue(), 10000.f, 0.01f) && FMath::IsNearlyEqual(Dummy->GetMaxHealthValue(), 10000.f, 0.01f), TEXT("假人初始生命 10000/10000（来自 CSV）"));
	}

	UTrainSessionSubsystem* Session = GetGameInstance() ? GetGameInstance()->GetSubsystem<UTrainSessionSubsystem>() : nullptr;
	Check(Session != nullptr, TEXT("可取得 UTrainSessionSubsystem 子系统"));
	ATrainDungeonEntrance* Entrance = nullptr;
	for (TActorIterator<ATrainDungeonEntrance> It(GetWorld()); It; ++It)
	{
		Entrance = *It;
		break;
	}
	Check(Entrance != nullptr, TEXT("个人世界内生成副本入口占位"));
	if (Session && Entrance && Hero)
	{
		Check(Session->HasEntranceLocation(), TEXT("会话子系统记录入口位置"));
		Check(!Session->IsPlayerNearEntrance(Hero), TEXT("远离入口时不显示交互提示"));
		Hero->SetActorLocation(Entrance->GetActorLocation() + FVector(0.f, 0.f, 100.f), false, nullptr, ETeleportType::TeleportPhysics);
		Check(Session->IsPlayerNearEntrance(Hero), TEXT("靠近入口进入交互范围"));
		const FString Hint = Session->GetInteractionHint(Hero);
		Check(Hint.Contains(TEXT("创建队伍")), FString::Printf(TEXT("个人世界入口提示包含“创建队伍”（实际：%s）"), *Hint));
		Hero->SetActorLocation(FVector(400.f, -400.f, 100.f), false, nullptr, ETeleportType::TeleportPhysics);
	}
}

bool ATrainS2TestGameMode::RestoreTempTables()
{
	IFileManager& FM = IFileManager::Get();
	FM.DeleteDirectory(*TempTablesDir, false, true);
	if (!FM.MakeDirectory(*TempTablesDir, true))
	{
		return false;
	}
	for (const TCHAR* TableName : GAllTables)
	{
		const FString Src = FPaths::Combine(SourceTablesDir, FString(TableName) + TEXT(".csv"));
		const FString Dst = FPaths::Combine(TempTablesDir, FString(TableName) + TEXT(".csv"));
		FString Text;
		if (!FFileHelper::LoadFileToString(Text, *Src) || !FFileHelper::SaveStringToFile(Text, *Dst, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
		{
			return false;
		}
	}
	return true;
}

bool ATrainS2TestGameMode::InjectAndExpect(const FString& TableName, const FString& NewContent, const FString& ExpectedFragment, const FString& CaseName)
{
	UTrainGameData* Data = GetGameInstance() ? GetGameInstance()->GetSubsystem<UTrainGameData>() : nullptr;
	if (!Data)
	{
		Check(false, CaseName + TEXT("：无 UTrainGameData"));
		return false;
	}
	if (!RestoreTempTables())
	{
		Check(false, CaseName + TEXT("：临时数据目录准备失败"));
		return false;
	}
	const FString Path = FPaths::Combine(TempTablesDir, TableName + TEXT(".csv"));
	if (!FFileHelper::SaveStringToFile(NewContent, *Path, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
	{
		Check(false, CaseName + TEXT("：写入临时 CSV 失败"));
		return false;
	}
	const bool bOk = Data->ReloadFromDirectory(TempTablesDir);
	Check(!bOk && !Data->IsDataValid(), CaseName + TEXT("：加载被拒绝"));
	bool bFound = false;
	for (const FString& E : Data->GetLoadErrors())
	{
		if (E.Contains(ExpectedFragment))
		{
			bFound = true;
			break;
		}
	}
	Check(bFound, FString::Printf(TEXT("%s：错误信息含“%s”"), *CaseName, *ExpectedFragment));
	if (!bFound)
	{
		for (const FString& E : Data->GetLoadErrors())
		{
			UE_LOG(LogTemp, Error, TEXT("[S2Test] %s 实际错误：%s"), *CaseName, *E);
		}
	}
	return bOk == false && bFound;
}

void ATrainS2TestGameMode::TestDataValidation()
{
	UTrainGameData* Data = GetGameInstance() ? GetGameInstance()->GetSubsystem<UTrainGameData>() : nullptr;
	if (!Data)
	{
		return;
	}

	FString Roles;
	FString Heroes;
	FString Skills;
	FFileHelper::LoadFileToString(Roles, *FPaths::Combine(SourceTablesDir, TEXT("Roles.csv")));
	FFileHelper::LoadFileToString(Heroes, *FPaths::Combine(SourceTablesDir, TEXT("Heroes.csv")));
	FFileHelper::LoadFileToString(Skills, *FPaths::Combine(SourceTablesDir, TEXT("Skills.csv")));

	// 1) 重复 ID
	InjectAndExpect(TEXT("Roles"), Roles + TEXT("Assault,重复,重复行,,,0,-1\n"), TEXT("重复 ID"), TEXT("重复 ID"));

	// 2) 缺必需列
	InjectAndExpect(TEXT("Skills"), TEXT("SkillId,DisplayName,AbilityTag\nBasicAttack,普攻,Ability.BasicAttack\n"), TEXT("缺少必需列"), TEXT("缺少必需列"));

	// 3) 非法数值
	FString BadNum = Heroes;
	BadNum.ReplaceInline(TEXT("Hero01,Hero01,1000,100,500,90"), TEXT("Hero01,Hero01,abc,100,500,90"));
	InjectAndExpect(TEXT("Heroes"), BadNum, TEXT("不是有效数字"), TEXT("非法数值"));

	// 4) 技能引用不存在
	FString BadRef = Heroes;
	BadRef.ReplaceInline(TEXT("Hero01,Hero01,1000,100,500,90,0,BasicAttack、QSkill、Dodge"), TEXT("Hero01,Hero01,1000,100,500,90,0,BasicAttack、QSkill、NoSuchSkill"));
	InjectAndExpect(TEXT("Heroes"), BadRef, TEXT("引用了不存在的技能"), TEXT("技能引用不存在"));

	// 5) S1 必需行缺失（删掉 Hero01 行）
	FString MissingRow;
	{
		TArray<FString> Lines;
		Heroes.ParseIntoArrayLines(Lines, false);
		MissingRow.Reset();
		for (const FString& Line : Lines)
		{
			if (Line.StartsWith(TEXT("Hero01,Hero01,")))
			{
				continue;
			}
			if (!MissingRow.IsEmpty())
			{
				MissingRow += TEXT("\n");
			}
			MissingRow += Line;
		}
		MissingRow += TEXT("\n");
	}
	InjectAndExpect(TEXT("Heroes"), MissingRow, TEXT("缺少必需行 Hero01"), TEXT("必需行缺失"));

	// 6) 缺表文件
	{
		if (RestoreTempTables())
		{
			IFileManager::Get().Delete(*FPaths::Combine(TempTablesDir, TEXT("Runes.csv")), false, true, true);
			const bool bOk = Data->ReloadFromDirectory(TempTablesDir);
			bool bFound = false;
			for (const FString& E : Data->GetLoadErrors())
			{
				if (E.Contains(TEXT("缺少文件 Runes.csv")))
				{
					bFound = true;
				}
			}
			Check(!bOk && bFound, TEXT("缺必需/可选表文件均报可读错误（Runes.csv）"));
		}
	}

	// 恢复正式数据目录
	IFileManager::Get().DeleteDirectory(*TempTablesDir, false, true);
	Check(Data->Reload() && Data->IsDataValid(), TEXT("注入测试后重新加载正式数据恢复有效"));
	Check(Data->GetTotalRowCount() == 98, TEXT("恢复后数据仍为 19 表 98 行"));
}

void ATrainS2TestGameMode::TestProfiles()
{
	UGameInstance* GI = GetGameInstance();
	UTrainProfileSubsystem* P = GI ? GI->GetSubsystem<UTrainProfileSubsystem>() : nullptr;
	Check(P != nullptr, TEXT("可取得 UTrainProfileSubsystem 子系统"));
	if (!P)
	{
		return;
	}

	Check(UTrainProfileSubsystem::IsValidProfileId(TEXT("Alice_01")), TEXT("合法档案名 Alice_01"));
	Check(UTrainProfileSubsystem::IsValidProfileId(TEXT("Test_a-b")), TEXT("合法档案名 Test_a-b"));
	Check(!UTrainProfileSubsystem::IsValidProfileId(TEXT("")), TEXT("非法档案名：空"));
	Check(!UTrainProfileSubsystem::IsValidProfileId(TEXT("a b")), TEXT("非法档案名：空格"));
	Check(!UTrainProfileSubsystem::IsValidProfileId(TEXT("a/b")), TEXT("非法档案名：斜杠"));
	Check(!UTrainProfileSubsystem::IsValidProfileId(TEXT("测试")), TEXT("非法档案名：非 ASCII"));
	Check(!UTrainProfileSubsystem::IsValidProfileId(FString::ChrN(33, TEXT('a'))), TEXT("非法档案名：超 32 位"));

	Check(UTrainProfileSubsystem::GetProfilesDirectory().EndsWith(TEXT("Profiles")), FString::Printf(TEXT("档案目录 Saved/SaveGames/Profiles（实际 %s）"), *UTrainProfileSubsystem::GetProfilesDirectory()));

	P->DeleteTestProfile(TEXT("Test_S2Unit"));
	P->DeleteTestProfile(TEXT("Test_S2Unit2"));
	FString Err;
	Check(P->SelectOrCreateProfile(TEXT("Test_S2Unit"), Err), TEXT("新建/选择档案 Test_S2Unit"));
	Check(P->HasProfile() && P->GetProfileId() == TEXT("Test_S2Unit"), TEXT("当前档案为 Test_S2Unit"));
	{
		const FTrainProfileData& D = P->GetData();
		Check(D.SchemaVersion == 3, TEXT("档案 schemaVersion=3"));
		Check(D.Hero.SelectedHeroId == TEXT("Hero01") && D.Hero.RoleId == TEXT("Assault"), TEXT("默认 Hero01/Assault"));
		Check(D.Equipment.Num() == 5 && D.Runes.Num() == 3 && D.DungeonKeys == 5 && D.Weapon.Level == 1, TEXT("默认槽位 5/3、副本钥匙 5、武器等级 1"));
		Check(D.Skills.Num() == 3, TEXT("默认技能 3 项（BasicAttack/QSkill/Dodge）"));
		Check(D.Settings.QualityTier == ETrainQualityTier::Low && FMath::IsNearlyEqual(D.Settings.MouseSensitivity, 1.0f), TEXT("默认画质 Low、灵敏度 1.0"));
	}
	Check(IFileManager::Get().FileExists(*UTrainProfileSubsystem::GetProfileFilePath(TEXT("Test_S2Unit"))), TEXT("档案文件已落盘 Saved/SaveGames/Profiles/<id>.json"));

	FString OutErr;
	Check(P->SetMouseSensitivity(2.5f, OutErr), TEXT("设置灵敏度 2.5 并保存"));
	Check(P->SetQualityTier(ETrainQualityTier::High, OutErr), TEXT("设置画质 High 并保存"));
	Check(IFileManager::Get().FileExists(*UTrainProfileSubsystem::GetProfileFilePath(TEXT("Test_S2Unit"), TEXT("bak"))), TEXT("二次保存后保留 .json.bak 备份"));

	// 重新从磁盘加载验证持久化
	Check(P->SelectOrCreateProfile(TEXT("Test_S2Unit"), Err), TEXT("重新加载 Test_S2Unit"));
	Check(FMath::IsNearlyEqual(P->GetData().Settings.MouseSensitivity, 2.5f) && P->GetData().Settings.QualityTier == ETrainQualityTier::High, TEXT("灵敏度 2.5 与画质 High 已持久化"));

	// S2-14：档案只保存跨会话字段，不保存位置/生命/冷却/日志/队伍等世界动态状态
	{
		FString SavedJson;
		FFileHelper::LoadFileToString(SavedJson, *UTrainProfileSubsystem::GetProfileFilePath(TEXT("Test_S2Unit")));
		const bool bHasDynamicState = SavedJson.Contains(TEXT("Location")) || SavedJson.Contains(TEXT("Position")) || SavedJson.Contains(TEXT("Health"))
			|| SavedJson.Contains(TEXT("Cooldown")) || SavedJson.Contains(TEXT("LogEntries")) || SavedJson.Contains(TEXT("PlayerSlot"))
			|| SavedJson.Contains(TEXT("Session")) || SavedJson.Contains(TEXT("Transform")) || SavedJson.Contains(TEXT("Velocity"));
		Check(!bHasDynamicState && SavedJson.Contains(TEXT("settings")), TEXT("档案 JSON 不含位置/生命/冷却/日志/会话等世界动态字段（重启不恢复动态状态）"));
	}

	// 灵敏度越界拒绝
	Check(!P->SetMouseSensitivity(9.0f, OutErr) && OutErr.Contains(TEXT("0.2–3.0")), TEXT("灵敏度 9.0 被拒绝且提示 0.2–3.0"));
	Check(FMath::IsNearlyEqual(P->GetData().Settings.MouseSensitivity, 2.5f), TEXT("越界设置不修改内存数据"));

	// 多档案隔离
	Check(P->SelectOrCreateProfile(TEXT("Test_S2Unit2"), Err), TEXT("新建第二档案 Test_S2Unit2"));
	Check(P->GetProfileId() == TEXT("Test_S2Unit2") && FMath::IsNearlyEqual(P->GetData().Settings.MouseSensitivity, 1.0f) && P->GetData().Settings.QualityTier == ETrainQualityTier::Low, TEXT("第二档案默认值互不串档"));
	Check(P->SetMouseSensitivity(0.5f, OutErr), TEXT("第二档案设置灵敏度 0.5"));
	Check(P->SelectOrCreateProfile(TEXT("Test_S2Unit"), Err) && FMath::IsNearlyEqual(P->GetData().Settings.MouseSensitivity, 2.5f), TEXT("切回第一档案仍为 2.5"));
	Check(P->SelectOrCreateProfile(TEXT("Test_S2Unit2"), Err) && FMath::IsNearlyEqual(P->GetData().Settings.MouseSensitivity, 0.5f), TEXT("切回第二档案仍为 0.5"));

	// 主档损坏 → 从 .bak 恢复
	{
		const FString MainPath = UTrainProfileSubsystem::GetProfileFilePath(TEXT("Test_S2Unit"));
		FFileHelper::SaveStringToFile(TEXT("{broken json"), *MainPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
		Check(P->SelectOrCreateProfile(TEXT("Test_S2Unit"), Err), TEXT("主档损坏时仍能加载档案"));
		Check(P->GetPersistenceMessage().Contains(TEXT("恢复备份")) || P->GetStatusMessage().Contains(TEXT("恢复备份")), FString::Printf(TEXT("恢复提示为“存档损坏，已恢复备份”（实际：%s / %s）"), *P->GetPersistenceMessage(), *P->GetStatusMessage()));
		Check(P->GetProfileId() == TEXT("Test_S2Unit") && FMath::IsNearlyEqual(P->GetData().Settings.MouseSensitivity, 2.5f), TEXT("恢复后数据来自有效备份"));
		TArray<FString> CorruptFiles;
		IFileManager::Get().FindFiles(CorruptFiles, *(UTrainProfileSubsystem::GetProfilesDirectory() / TEXT("Test_S2Unit.json.corrupt.*")), true, false);
		Check(CorruptFiles.Num() >= 1, TEXT("损坏主档已隔离为 .json.corrupt.<UTC>"));
	}

	// 主档与备份都损坏 → 新建默认档案并提示
	{
		const FString MainPath = UTrainProfileSubsystem::GetProfileFilePath(TEXT("Test_S2Unit"));
		const FString BakPath = UTrainProfileSubsystem::GetProfileFilePath(TEXT("Test_S2Unit"), TEXT("bak"));
		FFileHelper::SaveStringToFile(TEXT("not-json-main"), *MainPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
		FFileHelper::SaveStringToFile(TEXT("not-json-bak"), *BakPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
		Check(P->SelectOrCreateProfile(TEXT("Test_S2Unit"), Err), TEXT("主档与备份均损坏时新建默认档案"));
		Check(P->GetPersistenceMessage().Contains(TEXT("已新建档案")), FString::Printf(TEXT("损坏重建提示（实际：%s）"), *P->GetPersistenceMessage()));
		Check(FMath::IsNearlyEqual(P->GetData().Settings.MouseSensitivity, 1.0f) && P->GetData().Settings.QualityTier == ETrainQualityTier::Low, TEXT("损坏重建后为默认设置"));
		Check(IFileManager::Get().FileExists(*MainPath), TEXT("损坏重建后主档重新存在"));
	}

	// .tmp 残留不影响主档
	{
		const FString TmpPath = UTrainProfileSubsystem::GetProfileFilePath(TEXT("Test_S2Unit"), TEXT("tmp"));
		FFileHelper::SaveStringToFile(TEXT("stale-tmp"), *TmpPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
		Check(P->SelectOrCreateProfile(TEXT("Test_S2Unit"), Err) && !IFileManager::Get().FileExists(*TmpPath), TEXT("残留 .tmp 被清理且不影响主档加载"));
	}

	// v0 → v2 迁移（经 v1→v2）
	{
		P->DeleteTestProfile(TEXT("Test_S2V0"));
		const FString V0Json = TEXT("{\"profileId\":\"Test_S2V0\",\"heroId\":\"Hero02\",\"settings\":{\"qualityTier\":\"Medium\"}}");
		const FString MainPath = UTrainProfileSubsystem::GetProfileFilePath(TEXT("Test_S2V0"));
		FFileHelper::SaveStringToFile(V0Json, *MainPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
		Check(P->SelectOrCreateProfile(TEXT("Test_S2V0"), Err), TEXT("v0 存档可加载"));
		if (P->HasProfile() && P->GetProfileId() == TEXT("Test_S2V0"))
		{
			Check(P->GetPersistenceMessage().Contains(TEXT("迁移")), FString::Printf(TEXT("v0 迁移提示（实际：%s）"), *P->GetPersistenceMessage()));
			Check(P->GetData().SchemaVersion == 3 && P->GetData().Hero.SelectedHeroId == TEXT("Hero02") && P->GetData().Settings.QualityTier == ETrainQualityTier::Medium, TEXT("v0 迁移保留 heroId=Hero02 与 qualityTier=Medium，schemaVersion=3"));
			Check(P->GetData().Skills.Num() == 3 && P->GetData().DungeonKeys == 5 && FMath::IsNearlyEqual(P->GetData().Settings.MouseSensitivity, 1.0f), TEXT("v0 迁移补齐默认字段"));
			FString BakText;
			const FString BakPath = UTrainProfileSubsystem::GetProfileFilePath(TEXT("Test_S2V0"), TEXT("bak"));
			Check(FFileHelper::LoadFileToString(BakText, *BakPath) && BakText.Contains(TEXT("Hero02")), TEXT("v0 旧档已备份为 .json.bak"));
			Check(P->SelectOrCreateProfile(TEXT("Test_S2V0"), Err) && P->GetData().Hero.SelectedHeroId == TEXT("Hero02"), TEXT("迁移后 v3 存档可再次加载"));
		}
	}

	// v1 → v2 迁移：保留 v1 字段并补默认 worldProgress/party，v1 旧档先备份为 .bak
	{
		P->DeleteTestProfile(TEXT("Test_S2V1"));
		const FString V1Json = TEXT("{\"schemaVersion\":1,\"profileId\":\"Test_S2V1\",\"hero\":{\"selectedHeroId\":\"Hero02\",\"roleId\":\"Support\"},\"weapon\":{\"level\":3},\"dungeonKeys\":7,\"settings\":{\"qualityTier\":\"High\",\"mouseSensitivity\":2.0}}");
		const FString MainPath = UTrainProfileSubsystem::GetProfileFilePath(TEXT("Test_S2V1"));
		FFileHelper::SaveStringToFile(V1Json, *MainPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
		Check(P->SelectOrCreateProfile(TEXT("Test_S2V1"), Err), TEXT("v1 存档可加载并迁移"));
		if (P->HasProfile() && P->GetProfileId() == TEXT("Test_S2V1"))
		{
			const FTrainProfileData& D = P->GetData();
			Check(P->GetPersistenceMessage().Contains(TEXT("迁移")), FString::Printf(TEXT("v1→v2 迁移提示（实际：%s）"), *P->GetPersistenceMessage()));
			Check(D.SchemaVersion == 3 && D.Hero.SelectedHeroId == TEXT("Hero02") && D.Hero.RoleId == TEXT("Support") && D.Weapon.Level == 2 && D.DungeonKeys == 7 && D.Settings.QualityTier == ETrainQualityTier::High && FMath::IsNearlyEqual(D.Settings.MouseSensitivity, 2.0f), TEXT("v1→v3 迁移保留 v1 字段（weapon.level 3 按 Weapons.MaxLevel 裁剪到 2）"));
			Check(D.WorldProgress.Level == 1 && D.WorldProgress.DummyKills == 0 && D.WorldProgress.TotalDamage == 0, TEXT("v1→v2 迁移补齐默认 worldProgress（Lv.1/0/0）"));
			Check(!D.Party.bAiFillEnabled && D.Party.PreferredRoleId == TEXT("Assault"), TEXT("v1→v2 迁移补齐默认 party（AI 补位关/Assault）"));
			FString BakText;
			const FString BakPath = UTrainProfileSubsystem::GetProfileFilePath(TEXT("Test_S2V1"), TEXT("bak"));
			Check(FFileHelper::LoadFileToString(BakText, *BakPath) && BakText.Contains(TEXT("\"schemaVersion\":1")), TEXT("v1 旧档已备份为 .json.bak"));
			Check(P->SelectOrCreateProfile(TEXT("Test_S2V1"), Err) && P->GetData().SchemaVersion == 3 && P->GetData().Hero.RoleId == TEXT("Support"), TEXT("迁移后 v3 存档可再次加载"));
		}
		P->DeleteTestProfile(TEXT("Test_S2V1"));
	}

	// 高版本不覆盖、不加载
	{
		P->DeleteTestProfile(TEXT("Test_S2New"));
		const FString TooNewJson = TEXT("{\"schemaVersion\":99,\"profileId\":\"Test_S2New\"}");
		const FString MainPath = UTrainProfileSubsystem::GetProfileFilePath(TEXT("Test_S2New"));
		FFileHelper::SaveStringToFile(TooNewJson, *MainPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
		FString NewErr;
		Check(!P->SelectOrCreateProfile(TEXT("Test_S2New"), NewErr) && NewErr.Contains(TEXT("存档版本过新")), FString::Printf(TEXT("高版本存档被拒绝并提示“存档版本过新”（实际：%s）"), *NewErr));
		FString After;
		FFileHelper::LoadFileToString(After, *MainPath);
		Check(After == TooNewJson, TEXT("高版本存档原文件未被覆盖"));
	}

	// PIE 槽位自动档案：PIE-<id> 独立创建、落盘、重复解析幂等（修复 PIE 客户端“请选择或新建档案”）
	{
		IFileManager& FM = IFileManager::Get();
		auto DeletePIE99 = [&FM]()
		{
			FM.Delete(*UTrainProfileSubsystem::GetProfileFilePath(TEXT("PIE-99")), false, true, true);
			FM.Delete(*UTrainProfileSubsystem::GetProfileFilePath(TEXT("PIE-99"), TEXT("bak")), false, true, true);
			FM.Delete(*UTrainProfileSubsystem::GetProfileFilePath(TEXT("PIE-99"), TEXT("tmp")), false, true, true);
		};
		DeletePIE99();
		FString PIEErr;
		Check(P->EnsureProfileForPIE(99, PIEErr), FString::Printf(TEXT("PIE 槽位 99 自动分配档案（%s）"), *PIEErr));
		Check(P->HasProfile() && P->GetProfileId() == TEXT("PIE-99"), TEXT("PIE 槽位 99 档案 ID=PIE-99"));
		Check(IFileManager::Get().FileExists(*UTrainProfileSubsystem::GetProfileFilePath(TEXT("PIE-99"))), TEXT("PIE 槽位档案落盘 PIE-99.json"));
		Check(P->EnsureProfileForPIE(99, PIEErr) && P->GetProfileId() == TEXT("PIE-99"), TEXT("PIE 槽位档案解析幂等"));
		DeletePIE99();
	}

	P->DeleteTestProfile(TEXT("Test_S2Unit"));
	P->DeleteTestProfile(TEXT("Test_S2Unit2"));
	P->DeleteTestProfile(TEXT("Test_S2V0"));
	P->DeleteTestProfile(TEXT("Test_S2New"));
}

void ATrainS2TestGameMode::TestQuality()
{
	UGameInstance* GI = GetGameInstance();
	UTrainProfileSubsystem* P = GI ? GI->GetSubsystem<UTrainProfileSubsystem>() : nullptr;
	if (!P)
	{
		return;
	}
	auto GetIntCVar = [](const TCHAR* Name) -> int32
	{
		if (IConsoleVariable* CVar = IConsoleManager::Get().FindConsoleVariable(Name))
		{
			return CVar->GetInt();
		}
		return -999;
	};
	auto GetFloatCVar = [](const TCHAR* Name) -> float
	{
		if (IConsoleVariable* CVar = IConsoleManager::Get().FindConsoleVariable(Name))
		{
			return CVar->GetFloat();
		}
		return -999.f;
	};
	auto BaselineLow = [&]() -> bool
	{
		return GetIntCVar(TEXT("r.RayTracing")) == 0 && GetIntCVar(TEXT("r.DynamicGlobalIlluminationMethod")) == 0 && GetIntCVar(TEXT("r.ReflectionMethod")) == 0 && GetIntCVar(TEXT("r.Shadow.Virtual.Enable")) == 0 && GetIntCVar(TEXT("r.Substrate")) == 0;
	};
	FString Err;
	Check(P->SelectOrCreateProfile(TEXT("Test_S2Unit"), Err), TEXT("画质测试选择 Test_S2Unit"));
	Check(P->SetQualityTier(ETrainQualityTier::Low, Err), TEXT("设置画质 Low"));
	Check(FMath::IsNearlyEqual(GetFloatCVar(TEXT("sg.ShadowQuality")), 1.f) && FMath::IsNearlyEqual(GetFloatCVar(TEXT("sg.PostProcessQuality")), 1.f) && FMath::IsNearlyEqual(GetFloatCVar(TEXT("sg.EffectsQuality")), 1.f) && BaselineLow(), TEXT("Low：低缩放组且渲染基线关闭光追/Lumen/VSM/Substrate"));
	Check(P->SetQualityTier(ETrainQualityTier::Medium, Err), TEXT("设置画质 Medium"));
	Check(FMath::IsNearlyEqual(GetFloatCVar(TEXT("sg.ShadowQuality")), 2.f) && FMath::IsNearlyEqual(GetFloatCVar(TEXT("sg.PostProcessQuality")), 2.f) && FMath::IsNearlyEqual(GetFloatCVar(TEXT("sg.EffectsQuality")), 2.f) && BaselineLow(), TEXT("Medium：中缩放组，运行期不改全局渲染 CVar"));
	Check(P->SetQualityTier(ETrainQualityTier::High, Err), TEXT("设置画质 High"));
	Check(FMath::IsNearlyEqual(GetFloatCVar(TEXT("sg.ShadowQuality")), 3.f) && FMath::IsNearlyEqual(GetFloatCVar(TEXT("sg.PostProcessQuality")), 3.f) && FMath::IsNearlyEqual(GetFloatCVar(TEXT("sg.EffectsQuality")), 3.f) && BaselineLow(), TEXT("High：高缩放组且未热切全局渲染 CVar"));
	Check(P->SetQualityTier(ETrainQualityTier::Low, Err), TEXT("画质恢复测试默认 Low"));
}

void ATrainS2TestGameMode::TestAddressAndSession()
{
	FString Out;
	Check(UTrainSessionSubsystem::IsValidJoinAddress(TEXT("127.0.0.1:7777"), Out) && Out == TEXT("127.0.0.1:7777"), TEXT("地址 127.0.0.1:7777 合法"));
	Check(UTrainSessionSubsystem::IsValidJoinAddress(TEXT(" localhost:7777 "), Out) && Out == TEXT("localhost:7777"), TEXT("地址 localhost:7777 合法且去空白"));
	Check(UTrainSessionSubsystem::IsValidJoinAddress(TEXT("127.0.0.1:65535"), Out), TEXT("端口 65535 合法"));
	Check(UTrainSessionSubsystem::IsValidJoinAddress(TEXT("10.0.0.1:1"), Out), TEXT("端口 1 合法"));
	Check(!UTrainSessionSubsystem::IsValidJoinAddress(TEXT("127.0.0.1"), Out), TEXT("缺端口非法"));
	Check(!UTrainSessionSubsystem::IsValidJoinAddress(TEXT("127.0.0.1:0"), Out), TEXT("端口 0 非法"));
	Check(!UTrainSessionSubsystem::IsValidJoinAddress(TEXT("127.0.0.1:65536"), Out), TEXT("端口 65536 非法"));
	Check(!UTrainSessionSubsystem::IsValidJoinAddress(TEXT("256.0.0.1:7777"), Out), TEXT("IP 段 256 非法"));
	Check(!UTrainSessionSubsystem::IsValidJoinAddress(TEXT("127.0.0.1:7777:1"), Out), TEXT("多余冒号非法"));
	Check(!UTrainSessionSubsystem::IsValidJoinAddress(TEXT("example.com:7777"), Out), TEXT("域名地址非法（仅 IPv4/localhost）"));
	Check(!UTrainSessionSubsystem::IsValidJoinAddress(TEXT("127.0.0.1:abc"), Out), TEXT("非数字端口非法"));

	UTrainSessionSubsystem* Session = GetGameInstance() ? GetGameInstance()->GetSubsystem<UTrainSessionSubsystem>() : nullptr;
	Check(Session != nullptr, TEXT("会话子系统存在"));
	if (Session)
	{
		Check(Session->GetState() == ETrainSessionState::PersonalWorld, TEXT("自动进入个人世界后会话状态为 PersonalWorld"));
		Check(Session->IsAutoEnterPersonalWorld(), TEXT("-TrainAutoEnterPersonalWorld 生效"));
		Check(Session->GetMemberCount() == 1, TEXT("个人世界成员数为 1"));
		TArray<FTrainSessionMember> Members;
		Session->GetMembers(Members);
		Check(Members.Num() == 1 && Members[0].bIsHost && Members[0].bIsSelf, TEXT("个人世界成员为自己且带房主标记"));
		Check(Session->GetInteractionHint(nullptr).IsEmpty(), TEXT("无 Pawn 时不显示交互提示"));
	}
}
