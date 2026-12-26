#include "TrainS3Test.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemInterface.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GenericPlatform/GenericPlatformMisc.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "InputKeyEventArgs.h"
#include "Input/Events.h"
#include "Framework/Application/SlateApplication.h"

#include "TrainAICompanion.h"
#include "TrainAbilityComponent.h"
#include "TrainAbilitySystemComponent.h"
#include "TrainAttributeSet.h"
#include "TrainBaseHero.h"
#include "TrainCombatLibrary.h"
#include "TrainDummy.h"
#include "TrainGameData.h"
#include "TrainGameState.h"
#include "TrainGameplayTags.h"
#include "TrainPlayerController.h"
#include "TrainPlayerState.h"
#include "TrainProfile.h"
#include "TrainSession.h"
#include "TrainShadowProxy.h"
#include "TrainTableRows.h"

namespace
{
	void SendSlateKey(const FKey Key, const bool bPressed)
	{
		if (!FSlateApplication::IsInitialized())
		{
			return;
		}
		const FKeyEvent Event(Key, FModifierKeysState(), 0, false, 0, 0);
		if (bPressed)
		{
			FSlateApplication::Get().ProcessKeyDownEvent(Event);
		}
		else
		{
			FSlateApplication::Get().ProcessKeyUpEvent(Event);
		}
	}
}

ATrainS3TestGameMode::ATrainS3TestGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
}

void ATrainS3TestGameMode::StartPlay()
{
	Super::StartPlay();
	SourceTablesDir = UTrainGameData::GetTablesDirectory();
	Stage = 0;
	StartTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
	UE_LOG(LogTemp, Display, TEXT("[S3Test] StartPlay"));
}

void ATrainS3TestGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bFinished)
	{
		return;
	}
	const float T = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
	if (T - StartTime > 90.f)
	{
		Check(false, TEXT("S3 自动化测试总超时 90 s"));
		Finish();
		return;
	}
	switch (Stage)
	{
	case 0:
		if (T - StartTime < 0.4f) return;
		Stage0_Sync();
		Stage = 10;
		StageTime = T;
		break;
	case 10:
	{
		// PlayerController 的 F4 绑定由 PlayerInput 在下一帧分发，这里做异步校验。
		if (T - StageTime < 0.2f) return;
		UGameInstance* GI = GetGameInstance();
		UTrainSessionSubsystem* Session = GI ? GI->GetSubsystem<UTrainSessionSubsystem>() : nullptr;
		ATrainPlayerController* PC = Cast<ATrainPlayerController>(GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr);
		Check(Session && !Session->IsPanelOpen() && !Session->IsPlatformOpen(), TEXT("F4（PlayerController）关闭队伍面板且不新建平台"));
		if (Session && PC)
		{
			Session->OpenPlatform();
			PC->SetInputMode(FInputModeGameOnly());
			PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::F4, IE_Pressed, 1.f));
			PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::F4, IE_Released, 0.f));
		}
		Stage = 11;
		StageTime = T;
		break;
	}
	case 11:
	{
		if (T - StageTime < 0.2f) return;
		UGameInstance* GI = GetGameInstance();
		UTrainSessionSubsystem* Session = GI ? GI->GetSubsystem<UTrainSessionSubsystem>() : nullptr;
		Check(Session && !Session->IsPlatformOpen() && !Session->IsPanelOpen(), TEXT("F4（PlayerController）关闭组队平台且不新建队伍面板"));
		Stage = 1;
		StageTime = T;
		break;
	}
	case 1:
		if (T - StageTime < 3.2f) return;
		Stage1_Check();
		Stage = 2;
		StageTime = T;
		break;
	case 2:
		if (T - StageTime < 2.4f) return;
		Stage2_Check();
		PrepareStage3();
		Stage = 3;
		StageTime = T;
		break;
	case 3:
		if (T - StageTime < 0.4f) return;
		Stage3_Check();
		Stage = 4;
		StageTime = T;
		break;
	case 4:
		if (T - StageTime < 2.6f) return;
		Stage4_Check();
		Finish();
		break;
	default:
		break;
	}
}

void ATrainS3TestGameMode::Check(bool bCondition, const FString& What)
{
	if (bCondition)
	{
		++PassCount;
		UE_LOG(LogTemp, Display, TEXT("[S3Test] OK: %s"), *What);
	}
	else
	{
		++FailCount;
		UE_LOG(LogTemp, Error, TEXT("[S3Test] FAIL: %s"), *What);
	}
}

void ATrainS3TestGameMode::Finish()
{
	if (bFinished)
	{
		return;
	}
	Cleanup();
	bFinished = true;
	const bool bOk = FailCount == 0 && PassCount > 0;
	UE_LOG(LogTemp, Display, TEXT("[S3Test] ===== RESULT: %s (pass=%d fail=%d) ====="), bOk ? TEXT("PASS") : TEXT("FAIL"), PassCount, FailCount);
	FPlatformMisc::RequestExitWithStatus(false, bOk ? 0 : 1);
}

void ATrainS3TestGameMode::Cleanup()
{
	if (UTrainSessionSubsystem* Session = GetGameInstance() ? GetGameInstance()->GetSubsystem<UTrainSessionSubsystem>() : nullptr)
	{
		Session->CloseRecruit();
		Session->CancelQuickMatch();
		Session->ClosePlatform();
	}
	if (UTrainProfileSubsystem* Profiles = GetGameInstance() ? GetGameInstance()->GetSubsystem<UTrainProfileSubsystem>() : nullptr)
	{
		Profiles->DeleteTestProfile(TEXT("Test_S3Unit"));
	}
	IFileManager& FM = IFileManager::Get();
	FM.Delete(*UTrainProfileSubsystem::GetProfileFilePath(TEXT("Test_S3Unit")), false, true, true);
	FM.Delete(*UTrainProfileSubsystem::GetProfileFilePath(TEXT("Test_S3Unit"), TEXT("bak")), false, true, true);
	FM.Delete(*UTrainProfileSubsystem::GetProfileFilePath(TEXT("Test_S3Unit"), TEXT("tmp")), false, true, true);
	FM.Delete(*(UTrainSessionSubsystem::GetLocalTeamsDirectory() / TEXT("Test_S3Unit.json")), false, true, true);
}

void ATrainS3TestGameMode::Stage0_Sync()
{
	UWorld* World = GetWorld();
	UGameInstance* GI = GetGameInstance();
	UTrainGameData* Data = GI ? GI->GetSubsystem<UTrainGameData>() : nullptr;
	UTrainProfileSubsystem* Profiles = GI ? GI->GetSubsystem<UTrainProfileSubsystem>() : nullptr;
	UTrainSessionSubsystem* Session = GI ? GI->GetSubsystem<UTrainSessionSubsystem>() : nullptr;
	ATrainGameState* GS = World ? World->GetGameState<ATrainGameState>() : nullptr;
	ATrainPlayerController* PC = Cast<ATrainPlayerController>(World ? World->GetFirstPlayerController() : nullptr);
	Hero = Cast<ATrainBaseHero>(PC ? PC->GetPawn() : nullptr);
	for (TActorIterator<ATrainDummy> It(World); It; ++It)
	{
		Dummy = *It;
		break;
	}
	Check(Data && Profiles && Session && GS && Hero.IsValid() && Dummy.IsValid(), TEXT("S3 测试环境子系统/英雄/假人就绪"));
	if (!Data || !Profiles || !Session || !GS || !Hero.IsValid() || !Dummy.IsValid())
	{
		return;
	}

	// ---- 1) Companions.csv 第 13 张表 ----
	Check(Data->IsDataValid(), TEXT("18 张数据表加载校验通过"));
	Check(Data->FindTable(TEXT("Companions")) != nullptr, TEXT("Companions 表存在"));
	const TArray<FName> CompanionIds = Data->GetCompanionIds();
	Check(CompanionIds.Num() == 3, FString::Printf(TEXT("Companions 默认 3 行（实际 %d）"), CompanionIds.Num()));
	const FTrainCompanionRow* Mu = Data->FindCompanion(TEXT("Companion_Mu"));
	Check(Mu != nullptr, TEXT("FindCompanion(Companion_Mu) 可查询"));
	if (Mu)
	{
		Check(Mu->DisplayName.ToString() == TEXT("阿木"), TEXT("阿木显示名"));
		Check(Mu->HeroDefinitionId == TEXT("Hero01"), TEXT("阿木 HeroDefinitionId=Hero01"));
		Check(FMath::IsNearlyEqual(Mu->FollowDistance, 250.f), TEXT("阿木跟随距离 250"));
		Check(FMath::IsNearlyEqual(Mu->AttackRange, 350.f) && FMath::IsNearlyEqual(Mu->AttackInterval, 0.6f), TEXT("阿木攻击范围 350/间隔 0.6"));
		Check(Mu->BasicAttackSkillId == TEXT("BasicAttack") && Mu->SkillSkillId == TEXT("QSkill"), TEXT("阿木技能引用 BasicAttack/QSkill"));
		Check(FMath::IsNearlyEqual(Mu->ReviveChannelSeconds, 2.f) && FMath::IsNearlyEqual(Mu->ReviveRange, 350.f), TEXT("阿木复活读条 2s/范围 350"));
		Check(FMath::IsNearlyEqual(Mu->ReviveHealthPercent, 50.f) && FMath::IsNearlyEqual(Mu->RespawnDelay, 5.f), TEXT("阿木复活生命 50%/重生延迟 5s"));
	}
	Check(Data->FindCompanion(TEXT("Companion_Man")) != nullptr && Data->FindCompanion(TEXT("Companion_He")) != nullptr, TEXT("小满/小禾行存在"));

	// ---- 2) 档案 v2 默认值与进度 ----
	Profiles->DeleteTestProfile(TEXT("Test_S3Unit"));
	FString Err;
	Check(Profiles->SelectOrCreateProfile(TEXT("Test_S3Unit"), Err), TEXT("新建测试档案 Test_S3Unit"));
	{
		const FTrainProfileData& Fresh = Profiles->GetData();
		Check(Fresh.SchemaVersion == 3, TEXT("档案 schemaVersion=3"));
		Check(Fresh.WorldProgress.Level == 1 && Fresh.WorldProgress.DummyKills == 0 && Fresh.WorldProgress.TotalDamage == 0, TEXT("档案默认 worldProgress = Lv.1/0/0"));
		Check(!Fresh.Party.bAiFillEnabled && Fresh.Party.PreferredRoleId == TEXT("Assault"), TEXT("档案默认 party = AI补位关/Assault"));
	}
	// S5 3.7 回归适配：S3 旧数值断言对应“未养成默认状态”，清空 S5 新增的初始铭文并刷新英雄快照（攻击力回到 100、暴击率 0）。
	{
		Profiles->GetMutableData().Runes.Reset();
		const bool bSavedRunes = Profiles->Save(Err);
		Check(bSavedRunes, FString::Printf(TEXT("S3 夹具：清空初始铭文并保存（%s）"), *Err));
		if (ATrainPlayerState* TestPS = PC ? PC->GetPlayerState<ATrainPlayerState>() : nullptr)
		{
			// S5 3.7 回归适配：PlayerState 的 ProfileId 仍指向启动档案，切换当前档后需同步身份再刷新快照，
			// 否则 RefreshGrowthFromLocalProfile 会因 ProfileId 不一致而跳过，英雄保留启动档的初始铭文加成。
			TestPS->SetProfileId(TEXT("Test_S3Unit"));
		}
	}
	GS->InitSharedWorldProgress(FTrainWorldProgress());
	GS->RecordDummyDamage(130.6f);
	Check(GS->GetSharedWorldProgress().TotalDamage == 131, FString::Printf(TEXT("RecordDummyDamage(130.6)=131（实际 %d）"), GS->GetSharedWorldProgress().TotalDamage));
	Check(Profiles->GetData().WorldProgress.TotalDamage == 131, TEXT("伤害同步到档案内存"));
	GS->SaveSharedWorldProgressToProfile();
	Check(Profiles->SelectOrCreateProfile(TEXT("Test_S3Unit"), Err) && Profiles->GetData().WorldProgress.TotalDamage == 131, TEXT("伤害保存后重载保持 131"));
	GS->SetSharedWorldProgress(FTrainWorldProgress());
	for (int32 i = 0; i < 4; ++i)
	{
		GS->RecordDummyKill();
	}
	Check(GS->GetSharedWorldProgress().DummyKills == 4 && GS->GetSharedWorldProgress().Level == 1, TEXT("4 次击杀仍 Lv.1"));
	GS->RecordDummyKill();
	Check(GS->GetSharedWorldProgress().DummyKills == 5 && GS->GetSharedWorldProgress().Level == 2, TEXT("第 5 次击杀升至 Lv.2"));
	GS->SaveSharedWorldProgressToProfile();
	Check(Profiles->SelectOrCreateProfile(TEXT("Test_S3Unit"), Err) && Profiles->GetData().WorldProgress.Level == 2 && Profiles->GetData().WorldProgress.DummyKills == 5, TEXT("升级进度保存后重载保持 Lv.2/5"));
	for (int32 i = 0; i < 5; ++i)
	{
		GS->RecordDummyKill();
	}
	Check(GS->GetSharedWorldProgress().Level == 3 && GS->GetSharedWorldProgress().DummyKills == 10, TEXT("10 次击杀升至 Lv.3"));
	GS->SetSharedWorldProgress(FTrainWorldProgress());
	Check(Profiles->GetData().WorldProgress.DummyKills == 0, TEXT("进度重置并写回档案"));

	// ---- 3) 战斗进度钩子（真实 GAS 伤害） ----
	UAbilitySystemComponent* DummyASC = Dummy->GetAbilitySystemComponent();
	UAbilitySystemComponent* HeroASC = Hero->GetTrainASC();
	const float DummyMax = Dummy->GetMaxHealthValue();
	const float DummyBefore = Dummy->GetHealthValue();
	Check(UTrainCombatLibrary::ApplyDamage(HeroASC, DummyASC, 100.f, TrainGameplayTags::Damage_Hero_Basic), TEXT("对假人造成 100 伤害"));
	Check(FMath::IsNearlyEqual(Dummy->GetHealthValue(), DummyBefore - 100.f), FString::Printf(TEXT("假人生命 -100（%.0f→%.0f）"), DummyBefore, Dummy->GetHealthValue()));
	Check(GS->GetSharedWorldProgress().TotalDamage == 100, FString::Printf(TEXT("共享进度 totalDamage=100（实际 %d）"), GS->GetSharedWorldProgress().TotalDamage));
	Check(Profiles->GetData().WorldProgress.TotalDamage == 100, TEXT("战斗伤害同步至房主档案内存"));
	Check(UTrainCombatLibrary::ApplyDamage(HeroASC, DummyASC, 99999.f, TrainGameplayTags::Damage_Hero_Basic), TEXT("击杀训练假人"));
	Check(Dummy->IsDead(), TEXT("假人死亡"));
	Check(GS->GetSharedWorldProgress().DummyKills == 1 && GS->GetSharedWorldProgress().Level == 1, TEXT("击杀钩子 dummyKills+1（Lv.1）"));
	Check(Profiles->SelectOrCreateProfile(TEXT("Test_S3Unit"), Err) && Profiles->GetData().WorldProgress.DummyKills == 1 && Profiles->GetData().WorldProgress.TotalDamage >= 100, TEXT("击杀进度已落盘（重载后 kills=1）"));
	Check(FMath::IsNearlyEqual(DummyMax, 10000.f), TEXT("假人最大生命 10000"));

	// ---- 4) 虚影轻量代理属性 ----
	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ATrainShadowProxy* Proxy = World->SpawnActor<ATrainShadowProxy>(ATrainShadowProxy::StaticClass(), Dummy->GetActorLocation() + FVector(220.f, 0.f, 100.f), FRotator::ZeroRotator, SpawnParams);
	Check(Proxy != nullptr, TEXT("生成虚影轻量代理"));
	if (Proxy)
	{
		Check(Cast<ATrainBaseHero>(Proxy) == nullptr, TEXT("虚影不是 ATrainBaseHero（无 GAS/属性）"));
		Check(Proxy->GetCapsuleComponent() && Proxy->GetCapsuleComponent()->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Ignore, TEXT("虚影对 Pawn 无碰撞（不可被阻挡/不可交互）"));
		Check(Proxy->GetCapsuleComponent()->GetCollisionResponseToChannel(ECC_Visibility) == ECR_Ignore, TEXT("虚影不可被射线选中"));
		Check(Proxy->GetNetUpdateFrequency() <= 5.f, FString::Printf(TEXT("虚影 NetUpdateFrequency=%.1f ≤ 5"), Proxy->GetNetUpdateFrequency()));
		Check(Proxy->GetClass()->ImplementsInterface(UAbilitySystemInterface::StaticClass()) == false, TEXT("虚影不实现 IAbilitySystemInterface"));
		Proxy->Destroy();
	}

	// ---- 5) 入队申请倒计时与超时 ----
	GS->RegisterApplicant(TEXT("Test_Ghost_S3"), 8, TEXT("Hero01"), TEXT("Assault"), 1.0f);
	const FTrainApplicantInfo* Applicant = GS->FindApplicantBySlot(8);
	Check(Applicant != nullptr && Applicant->ProfileId == TEXT("Test_Ghost_S3") && Applicant->TimeRemaining > 0.f, TEXT("注册虚影入队申请（1s 超时用例）"));

	// ---- 6) 组队平台：3 条模拟 + 本机注册文件 + 发布/关闭 + 快速匹配 ----
	Session->CloseRecruit();
	IFileManager::Get().Delete(*(UTrainSessionSubsystem::GetLocalTeamsDirectory() / TEXT("Test_S3Unit.json")), false, true, true);
	Session->RefreshPlatformEntries();
	{
		int32 SimCount = 0;
		for (const FTrainPlatformTeamInfo& E : Session->GetPlatformEntries())
		{
			if (E.bSimulated) ++SimCount;
		}
		Check(SimCount >= 3, FString::Printf(TEXT("平台含 3 条模拟招募（实际 %d）"), SimCount));
	}
	const FString RecruitTitle = TEXT("S3 测试招募");
	Check(Session->PublishRecruit(RecruitTitle, Err), FString::Printf(TEXT("发布招募成功（错误：%s）"), *Err));
	Check(Session->IsRecruitPublished(), TEXT("IsRecruitPublished=true"));
	const FString TeamFile = UTrainSessionSubsystem::GetLocalTeamsDirectory() / TEXT("Test_S3Unit.json");
	Check(IFileManager::Get().FileExists(*TeamFile), TEXT("本机队伍注册文件已写入 Saved/SaveGames/Party/local_teams/Test_S3Unit.json"));
	{
		bool bOwn = false;
		for (const FTrainPlatformTeamInfo& E : Session->GetPlatformEntries())
		{
			if (E.HostProfileId == TEXT("Test_S3Unit") || E.bOwnTeam) bOwn = true;
		}
		Check(bOwn, TEXT("平台列表出现本机真实队伍"));
	}
	Session->CloseRecruit();
	Check(!Session->IsRecruitPublished() && !IFileManager::Get().FileExists(*TeamFile), TEXT("关闭招募后移除本机注册文件"));
	Check(Session->StartQuickMatch(), TEXT("开始快速匹配"));
	Check(Session->IsQuickMatching(), TEXT("IsQuickMatching=true（2s 模拟中）"));

	// ---- 6b) 关闭键回归：F4 只关闭不新建，B 不切换角色界面（项目规则禁止 Esc 作为输入；Slate 路径） ----
	Check(!Session->IsPanelOpen() && !Session->IsPlatformOpen(), TEXT("面板关闭键回归：初始无打开面板"));
	Session->OpenPanel();
	Check(Session->IsPanelOpen(), TEXT("打开队伍面板"));
	SendSlateKey(EKeys::B, true);
	SendSlateKey(EKeys::B, false);
	Check(Session->IsPanelOpen() && !Session->IsPlatformOpen() && !Session->IsCharacterPanelOpen(), TEXT("B 不关闭队伍面板，也不新建角色界面"));
	SendSlateKey(EKeys::F4, true);
	SendSlateKey(EKeys::F4, false);
	Check(!Session->IsPanelOpen() && !Session->IsPlatformOpen(), TEXT("F4（界面预览键）关闭队伍面板且不新建平台"));
	SendSlateKey(EKeys::F4, true);
	SendSlateKey(EKeys::F4, false);
	Check(!Session->IsPanelOpen() && !Session->IsPlatformOpen(), TEXT("无面板时按 F4 不会新建面板"));
	Session->OpenPlatform();
	Check(Session->IsPlatformOpen() && !Session->IsPanelOpen(), TEXT("打开组队平台且队伍面板保持关闭"));
	SendSlateKey(EKeys::B, true);
	SendSlateKey(EKeys::B, false);
	Check(Session->IsPlatformOpen() && !Session->IsPanelOpen() && !Session->IsCharacterPanelOpen(), TEXT("B 不关闭组队平台，也不新建队伍/角色界面"));
	SendSlateKey(EKeys::F4, true);
	SendSlateKey(EKeys::F4, false);
	Check(!Session->IsPlatformOpen() && !Session->IsPanelOpen(), TEXT("F4（界面预览键）关闭组队平台且不新建队伍面板"));

	// 焦点丢失场景（用户反馈“偶尔关不掉”）：键盘焦点不在面板/平台控件上时，F4 仍须可靠关闭。
	Session->OpenPanel();
	Check(Session->IsPanelOpen(), TEXT("焦点丢失用例：重新打开队伍面板"));
	FSlateApplication::Get().ClearAllUserFocus();
	SendSlateKey(EKeys::F4, true);
	SendSlateKey(EKeys::F4, false);
	Check(!Session->IsPanelOpen() && !Session->IsPlatformOpen(), TEXT("焦点不在面板时 F4 仍关闭队伍面板（全局输入预处理器）"));
	Session->OpenPlatform();
	Check(Session->IsPlatformOpen(), TEXT("焦点丢失用例：重新打开组队平台"));
	FSlateApplication::Get().ClearAllUserFocus();
	SendSlateKey(EKeys::F4, true);
	SendSlateKey(EKeys::F4, false);
	Check(!Session->IsPlatformOpen() && !Session->IsPanelOpen(), TEXT("焦点不在平台时 F4 仍关闭组队平台（全局输入预处理器）"));

	// ---- 7) AI 队友补充（单进程 Standalone 无法走 Listen Server 建房，直接按 AddAICompanion 相同流程生成注册） ----
	GS->SetRescueWindowEnabled(false);
	Check(AddAICompanion() == nullptr, TEXT("非 Listen Server 世界不允许补充 AI（Standalone 返回空）"));
	auto SpawnTestAI = [World, GS](const TCHAR* Id) -> ATrainAICompanion*
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		const FTransform T(FRotator::ZeroRotator, FVector(-350.f, 500.f, 100.f));
		ATrainAICompanion* NewAI = World->SpawnActorDeferred<ATrainAICompanion>(ATrainAICompanion::StaticClass(), T, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (!NewAI) return nullptr;
		NewAI->InitCompanion(FName(Id));
		NewAI->FinishSpawning(T);
		GS->RegisterAICompanion(NewAI);
		return NewAI;
	};
	ATrainAICompanion* AI0 = SpawnTestAI(TEXT("Companion_Mu"));
	ATrainAICompanion* AI1 = SpawnTestAI(TEXT("Companion_Man"));
	ATrainAICompanion* AI2 = SpawnTestAI(TEXT("Companion_He"));
	Check(AI0 != nullptr && AI1 != nullptr && AI2 != nullptr, TEXT("依次生成 3 名 AI 队友（阿木/小满/小禾）"));
	Check(GetAICount() == 3 && GS->GetAICompanions().Num() == 3, TEXT("AI 注册表 3 名"));
	TestAI = AI1;
	if (AI0 && AI1 && AI2)
	{
		Check(AI0->GetCompanionKey() == TEXT("Companion_Mu") && AI1->GetCompanionKey() == TEXT("Companion_Man") && AI2->GetCompanionKey() == TEXT("Companion_He"), TEXT("补充顺序：阿木/小满/小禾"));
		Check(AI0->GetCompanionDisplayName() == TEXT("阿木") && AI1->GetCompanionDisplayName() == TEXT("小满") && AI2->GetCompanionDisplayName() == TEXT("小禾"), TEXT("AI 显示名来自 Companions.csv"));
		Check(AI0->GetCompanionHeroId() == TEXT("Hero01") && AI1->GetCompanionHeroId() == TEXT("Hero02"), TEXT("AI 英雄来源 Hero01/Hero02"));
	}
	// 把英雄与 3 名 AI 放到假人附近，等待战斗回合后检查 AI 攻击与进度计入。
	const FVector DummyLoc = Dummy->GetActorLocation();
	Hero->SetActorLocation(DummyLoc + FVector(150.f, 0.f, 100.f), false, nullptr, ETeleportType::TeleportPhysics);
	for (int32 i = 0; i < 3; ++i)
	{
		if (ATrainAICompanion* AI = GS->GetAICompanions().IsValidIndex(i) ? GS->GetAICompanions()[i] : nullptr)
		{
			AI->SetActorLocation(DummyLoc + FVector(150.f, (i - 1) * 90.f, 100.f), false, nullptr, ETeleportType::TeleportPhysics);
		}
	}
	BaselineDamage = GS->GetSharedWorldProgress().TotalDamage;

	// 面板关闭键 PlayerController 兜底路径：F4 输入由 PlayerInput 在下一帧分发，打开面板并发送模拟按键，交给 Stage 10/11 异步校验。
	if (PC)
	{
		Session->OpenPanel();
		Check(Session->IsPanelOpen(), TEXT("重新打开队伍面板（PlayerController F4 校验前）"));
		PC->SetInputMode(FInputModeGameOnly());
		PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::F4, IE_Pressed, 1.f));
		PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::F4, IE_Released, 0.f));
	}
}

void ATrainS3TestGameMode::Stage1_Check()
{
	UWorld* World = GetWorld();
	UGameInstance* GI = GetGameInstance();
	UTrainGameData* Data = GI ? GI->GetSubsystem<UTrainGameData>() : nullptr;
	UTrainSessionSubsystem* Session = GI ? GI->GetSubsystem<UTrainSessionSubsystem>() : nullptr;
	ATrainGameState* GS = World ? World->GetGameState<ATrainGameState>() : nullptr;
	ATrainDummy* D = Dummy.Get();
	if (!Data || !Session || !GS || !D)
	{
		Check(false, TEXT("Stage1 上下文缺失"));
		return;
	}

	// 申请超时：GameState Tick 推进 TimeRemaining 并移除
	Check(GS->FindApplicantBySlot(8) == nullptr, TEXT("入队申请超时后自动移除"));
	// 假人 2s 重置（重置后立即处于 AI 持续攻击中，因此只要求存活且生命高于 0 且不超过上限）
	Check(!D->IsDead() && D->GetHealthValue() > 0.f && D->GetHealthValue() <= D->GetMaxHealthValue(), FString::Printf(TEXT("训练假人 2s 原地重置后存活并继续被 AI 攻击（%.0f/%.0f）"), D->GetHealthValue(), D->GetMaxHealthValue()));
	// 快速匹配 2s 完成
	Check(!Session->IsQuickMatching(), TEXT("快速匹配 2s 结束"));
	Session->RefreshPlatformEntries();
	const FTrainPlatformTeamInfo* MatchEntry = nullptr;
	for (const FTrainPlatformTeamInfo& E : Session->GetPlatformEntries())
	{
		if (E.EntryId == TEXT("quick_match_result")) MatchEntry = &E;
	}
	Check(MatchEntry != nullptr, TEXT("快速匹配 2s 后生成模拟队伍条目"));
	if (MatchEntry)
	{
		Check(MatchEntry->bSimulated && MatchEntry->MemberCount == 4 && MatchEntry->MaxMembers == 4, TEXT("快速匹配队伍 4 人（AI 补满）"));
	}
	// AI 输出：假人掉血且进度增加
	Check(D->GetHealthValue() < D->GetMaxHealthValue(), FString::Printf(TEXT("AI 队友攻击使假人掉血（%.0f/%.0f）"), D->GetHealthValue(), D->GetMaxHealthValue()));
	Check(GS->GetSharedWorldProgress().TotalDamage > BaselineDamage, FString::Printf(TEXT("AI 对假人伤害计入共享进度（%d > %.0f）"), GS->GetSharedWorldProgress().TotalDamage, BaselineDamage));
	Check(!GS->IsRescueWindowEnabled(), TEXT("个人世界（Standalone 测试）未开启 S3 救援窗口，沿用 S1 2s 重置"));

	// 玩家 F 复活 AI 准备：击杀第 2 名 AI（小满），靠近并触发交互
	if (ATrainAICompanion* Target = TestAI.Get())
	{
		UAbilitySystemComponent* DummyASC = D->GetTrainASC();
		Check(UTrainCombatLibrary::ApplyDamage(DummyASC, Target->GetTrainASC(), 99999.f, TrainGameplayTags::Damage_Enemy_Basic) && Target->IsDead(), TEXT("对 AI 小满造成致命伤害后阵亡"));
		if (ATrainBaseHero* H = Hero.Get())
		{
			H->SetActorLocation(Target->GetActorLocation() + FVector(60.f, 0.f, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
			Session->HandleInteract(H);
			Check(H->GetReviveAITarget() == Target, TEXT("玩家靠近阵亡 AI 按 F 开始读条（目标=小满）"));
			Check(H->GetReviveAIProgress() >= 0.f, TEXT("复活读条进度可读取"));
		}
	}
	else
	{
		Check(false, TEXT("Stage1 测试 AI 无效"));
	}
}

void ATrainS3TestGameMode::Stage2_Check()
{
	ATrainAICompanion* Target = TestAI.Get();
	if (!Target)
	{
		Check(false, TEXT("Stage2 测试 AI 无效"));
		return;
	}
	Check(!Target->IsDead(), TEXT("玩家读条 2s 后 AI 小满复活"));
	if (UTrainAbilitySystemComponent* ASC = Target->GetTrainASC())
	{
		const float Health = ASC->GetNumericAttribute(UTrainVitalAttributeSet::GetHealthAttribute());
		const float MaxHealth = ASC->GetNumericAttribute(UTrainVitalAttributeSet::GetMaxHealthAttribute());
		Check(MaxHealth > 0.f && FMath::IsNearlyEqual(Health, MaxHealth * 0.5f, 5.f), FString::Printf(TEXT("AI 复活生命 50%%（%.0f/%.0f）"), Health, MaxHealth));
	}
}

void ATrainS3TestGameMode::PrepareStage3()
{
	// 再次击杀小满并开始读条，然后把玩家传到远处，验证读条因离开范围取消
	UWorld* World = GetWorld();
	UGameInstance* GI = GetGameInstance();
	UTrainSessionSubsystem* Session = GI ? GI->GetSubsystem<UTrainSessionSubsystem>() : nullptr;
	ATrainDummy* D = Dummy.Get();
	ATrainBaseHero* H = Hero.Get();
	ATrainAICompanion* Target = TestAI.Get();
	if (!World || !Session || !D || !H || !Target)
	{
		return;
	}
	UTrainCombatLibrary::ApplyDamage(D->GetTrainASC(), Target->GetTrainASC(), 99999.f, TrainGameplayTags::Damage_Enemy_Basic);
	if (!Target->IsDead())
	{
		Check(false, TEXT("PrepareStage3 再次击杀 AI 失败"));
		return;
	}
	H->SetActorLocation(Target->GetActorLocation() + FVector(60.f, 0.f, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
	Session->HandleInteract(H);
	Check(H->GetReviveAITarget() == Target, TEXT("再次靠近阵亡 AI 开始读条"));
	H->SetActorLocation(Target->GetActorLocation() + FVector(2000.f, 0.f, 100.f), false, nullptr, ETeleportType::TeleportPhysics);
}

void ATrainS3TestGameMode::Stage3_Check()
{
	ATrainBaseHero* H = Hero.Get();
	ATrainAICompanion* Target = TestAI.Get();
	ATrainDummy* D = Dummy.Get();
	ATrainGameState* GS = GetWorld() ? GetWorld()->GetGameState<ATrainGameState>() : nullptr;
	if (!H || !Target || !D || !GS)
	{
		Check(false, TEXT("Stage3 上下文缺失"));
		return;
	}
	Check(H->GetReviveAITarget() == nullptr, TEXT("玩家离开范围后取消复活读条"));
	Check(Target->IsDead(), TEXT("读条取消后 AI 仍阵亡"));
	Check(Target->IsPlayerReviveAvailable(), TEXT("AI 阵亡后处于可救窗口内"));

	// 为 AI 复活玩家测试：复活小满并聚集到假人旁，开启房主救援窗口（Listen Server 行为），击杀玩家。
	Target->ReviveWithHealth(1000.f);
	const FVector DummyLoc = D->GetActorLocation();
	H->SetActorLocation(DummyLoc + FVector(150.f, 0.f, 100.f), false, nullptr, ETeleportType::TeleportPhysics);
	for (int32 i = 0; i < GS->GetAICompanions().Num(); ++i)
	{
		if (ATrainAICompanion* AI = GS->GetAICompanions()[i])
		{
			AI->SetActorLocation(DummyLoc + FVector(150.f, (i - 1) * 90.f, 100.f), false, nullptr, ETeleportType::TeleportPhysics);
		}
	}
	GS->SetRescueWindowEnabled(true);
	Check(UTrainCombatLibrary::ApplyDamage(D->GetTrainASC(), H->GetTrainASC(), 99999.f, TrainGameplayTags::Damage_Enemy_Basic) && H->IsDead(), TEXT("击杀玩家英雄（房主世界救援窗口开启）"));
}

void ATrainS3TestGameMode::Stage4_Check()
{
	ATrainBaseHero* H = Hero.Get();
	if (!H)
	{
		Check(false, TEXT("Stage4 测试英雄无效"));
		return;
	}
	Check(!H->IsDead(), TEXT("AI 队友读条 2s 后复活玩家"));
	if (UTrainAbilitySystemComponent* ASC = H->GetTrainASC())
	{
		const float Health = ASC->GetNumericAttribute(UTrainVitalAttributeSet::GetHealthAttribute());
		const float MaxHealth = ASC->GetNumericAttribute(UTrainVitalAttributeSet::GetMaxHealthAttribute());
		Check(MaxHealth > 0.f && FMath::IsNearlyEqual(Health, MaxHealth * 0.5f, 5.f), FString::Printf(TEXT("玩家复活生命 50%%（%.0f/%.0f）"), Health, MaxHealth));
	}
	Check(GetAICount() == 3, TEXT("AI 队友仍为 3 名且已复活玩家"));
}
