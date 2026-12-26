#include "TrainS4Test.h"

#include "TrainGameInstance.h"
#include "TrainGameMode.h"
#include "TrainGameState.h"
#include "TrainPlayerController.h"
#include "TrainPlayerState.h"
#include "TrainBaseHero.h"
#include "TrainBaseEnemy.h"
#include "TrainEnemies.h"
#include "TrainDummy.h"
#include "TrainDungeonEntrance.h"
#include "TrainDungeonActors.h"
#include "TrainCombatLibrary.h"
#include "TrainGameplayTags.h"
#include "TrainAbilitySystemComponent.h"
#include "TrainAttributeSet.h"
#include "TrainGameData.h"
#include "TrainTableRows.h"
#include "TrainProfile.h"
#include "TrainSession.h"
#include "TrainHUDWidget.h"

#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "InputKeyEventArgs.h"
#include "HAL/PlatformMisc.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

void UTrainS4TestSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	if (!FParse::Param(FCommandLine::Get(), TEXT("TrainS4Unit")))
	{
		bActive = false;
		return;
	}
	bActive = true;
	bFinished = false;
	PassCount = 0;
	FailCount = 0;
	ActiveStart = FPlatformTime::Seconds();
	Stage = EStage::Boot;
	StageStart = ActiveStart;
	StageTimeout = 60.0;
	UE_LOG(LogTemp, Display, TEXT("[S4Unit] 启动：单进程 S4 自动化测试（-TrainS4Unit）"));
}

void UTrainS4TestSubsystem::Deinitialize()
{
	bActive = false;
	Super::Deinitialize();
}

TStatId UTrainS4TestSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UTrainS4TestSubsystem, STATGROUP_Tickables);
}

void UTrainS4TestSubsystem::Enter(EStage NewStage, float TimeoutSeconds)
{
	Stage = NewStage;
	StageStart = FPlatformTime::Seconds();
	StageTimeout = TimeoutSeconds;
}

void UTrainS4TestSubsystem::Check(bool bCondition, const FString& What)
{
	if (bCondition)
	{
		++PassCount;
		UE_LOG(LogTemp, Display, TEXT("[S4Unit] OK: %s"), *What);
	}
	else
	{
		++FailCount;
		UE_LOG(LogTemp, Error, TEXT("[S4Unit] FAIL: %s"), *What);
	}
}

void UTrainS4TestSubsystem::Finish()
{
	if (bFinished)
	{
		return;
	}
	bFinished = true;
	const bool bOk = (FailCount == 0) && (PassCount > 0);
	UE_LOG(LogTemp, Display, TEXT("===== [S4Unit] RESULT: %s (pass=%d fail=%d) ====="), bOk ? TEXT("PASS") : TEXT("FAIL"), PassCount, FailCount);
	FPlatformMisc::RequestExitWithStatus(false, bOk ? 0 : 1);
}

void UTrainS4TestSubsystem::SendKey(const FKey Key, bool bPressed)
{
	UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
	ATrainPlayerController* PC = GetPC(World);
	if (!PC)
	{
		return;
	}
	PC->InputKey(FInputKeyEventArgs::CreateSimulated(Key, bPressed ? IE_Pressed : IE_Released, bPressed ? 1.f : 0.f));
}

ATrainPlayerController* UTrainS4TestSubsystem::GetPC(UWorld* World) const
{
	return World ? Cast<ATrainPlayerController>(World->GetFirstPlayerController()) : nullptr;
}

ATrainBaseHero* UTrainS4TestSubsystem::GetHero(UWorld* World) const
{
	APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	return PC ? Cast<ATrainBaseHero>(PC->GetPawn()) : nullptr;
}

ATrainGameState* UTrainS4TestSubsystem::GetGS(UWorld* World) const
{
	return World ? World->GetGameState<ATrainGameState>() : nullptr;
}

ATrainGameMode* UTrainS4TestSubsystem::GetGM(UWorld* World) const
{
	return World ? Cast<ATrainGameMode>(World->GetAuthGameMode()) : nullptr;
}

UTrainSessionSubsystem* UTrainS4TestSubsystem::GetSession() const
{
	return GetGameInstance() ? GetGameInstance()->GetSubsystem<UTrainSessionSubsystem>() : nullptr;
}

UTrainProfileSubsystem* UTrainS4TestSubsystem::GetProfile() const
{
	return GetGameInstance() ? GetGameInstance()->GetSubsystem<UTrainProfileSubsystem>() : nullptr;
}

int32 UTrainS4TestSubsystem::CountAliveMobs(UWorld* World, TMap<FString, int32>* OutIds) const
{
	int32 Count = 0;
	if (!World)
	{
		return 0;
	}
	for (TActorIterator<ATrainMob> It(World); It; ++It)
	{
		ATrainMob* Mob = *It;
		if (Mob && !Mob->IsDead())
		{
			++Count;
			if (OutIds)
			{
				const FString Id = Mob->GetEnemyDefinitionId().ToString();
				OutIds->FindOrAdd(Id) += 1;
			}
		}
	}
	return Count;
}

int32 UTrainS4TestSubsystem::CountAliveEnemies(UWorld* World) const
{
	int32 Count = 0;
	if (!World)
	{
		return 0;
	}
	for (TActorIterator<ATrainBaseEnemy> It(World); It; ++It)
	{
		if (*It && !It->IsDead())
		{
			++Count;
		}
	}
	return Count;
}

ATrainBoss* UTrainS4TestSubsystem::FindBoss(UWorld* World, const FString& EnemyId) const
{
	if (!World)
	{
		return nullptr;
	}
	for (TActorIterator<ATrainBoss> It(World); It; ++It)
	{
		ATrainBoss* Boss = *It;
		if (Boss && Boss->GetEnemyDefinitionId().ToString() == EnemyId)
		{
			return Boss;
		}
	}
	return nullptr;
}

void UTrainS4TestSubsystem::RunDataAndWorldChecks(UWorld* World, ATrainPlayerController* PC, ATrainBaseHero* Hero, ATrainGameState* GS, ATrainGameMode* GM)
{
	UTrainGameData* Data = UTrainGameData::Get(World);
	Data->EnsureLoaded();
	Check(Data->IsDataValid(), TEXT("数据：IsDataValid=true"));
	Check(Data->GetLoadErrors().Num() == 0, FString::Printf(TEXT("数据：加载错误 0 条（实际 %d）"), Data->GetLoadErrors().Num()));
	Check(Data->GetLoadWarnings().Num() == 0, FString::Printf(TEXT("数据：加载警告 0 条（实际 %d）"), Data->GetLoadWarnings().Num()));
	Check(Data->GetTotalRowCount() == 98, FString::Printf(TEXT("数据：19 张表共 98 行（实际 %d）"), Data->GetTotalRowCount()));
	Check(Data->GetHeroIds().Num() == 2 && Data->GetSkillIds().Num() == 4 && Data->GetEnemyIds().Num() == 5 && Data->GetBossIds().Num() == 2
		&& Data->GetBossSkillIds().Num() == 6 && Data->GetDungeonIds().Num() == 1 && Data->GetCompanionIds().Num() == 3, TEXT("数据：基础表行数（2/4/5/2/6/1/3）"));
	const FTrainRoleRow* RAssault = Data->FindRole(FName(TEXT("Assault")));
	const FTrainRoleRow* RConfront = Data->FindRole(FName(TEXT("Confront")));
	const FTrainRoleRow* RSupport = Data->FindRole(FName(TEXT("Support")));
	const FTrainSkillRow* SQ = Data->FindSkill(FName(TEXT("QSkill")));
	const FTrainSkillRow* SBasic = Data->FindSkill(FName(TEXT("BasicAttack")));
	const FTrainSkillRow* SDodgeAtk = Data->FindSkill(FName(TEXT("DodgeAttack")));
	Check(RAssault && FMath::IsNearlyEqual(RAssault->EffectValue, 0.15f, 0.001f) && RAssault->DungeonLimit == -1, TEXT("Roles：强攻 BreakPower 0.15、无限"));
	Check(RConfront && FMath::IsNearlyEqual(RConfront->EffectValue, 0.20f, 0.001f) && RConfront->DungeonLimit == 1, TEXT("Roles：对抗 BreakEfficiency 0.20、上限 1"));
	Check(RSupport && FMath::IsNearlyEqual(RSupport->EffectValue, 0.20f, 0.001f) && RSupport->DungeonLimit == 1, TEXT("Roles：辅助 HealingPower 0.20、上限 1"));
	Check(SQ && SQ->ToughnessDamage == 20.f && SBasic && SBasic->ToughnessDamage == 10.f && SDodgeAtk && SDodgeAtk->ToughnessDamage == 15.f,
		TEXT("Skills：削韧 BasicAttack 10 / QSkill 20 / DodgeAttack 15"));
	const FTrainBossRow* B1 = Data->FindBoss(FName(TEXT("Boss_1")));
	const FTrainBossRow* B2 = Data->FindBoss(FName(TEXT("Boss_2")));
	Check(B1 && FMath::IsNearlyEqual(B1->MaxHealth, 6000.f, 0.1f) && FMath::IsNearlyEqual(B1->Toughness, 600.f, 0.1f)
		&& FMath::IsNearlyEqual(B1->BreakDuration, 5.f, 0.01f) && FMath::IsNearlyEqual(B1->BreakDamageBonus, 0.20f, 0.001f), TEXT("Bosses：Boss_1 6000/600/5s/0.20"));
	Check(B2 && FMath::IsNearlyEqual(B2->MaxHealth, 5500.f, 0.1f) && FMath::IsNearlyEqual(B2->Toughness, 700.f, 0.1f), TEXT("Bosses：Boss_2 5500/700"));
	const FTrainBossSkillRow* Bolt = Data->FindBossSkill(FName(TEXT("Boss2_Bolt")));
	Check(Bolt && Bolt->Pattern == TEXT("Projectile") && FMath::IsNearlyEqual(Bolt->ProjectileSpeed, 900.f, 0.1f) && FMath::IsNearlyEqual(Bolt->TelegraphSeconds, 0.8f, 0.01f), TEXT("BossSkills：Boss2_Bolt Projectile 0.8s 900"));
	Check(Data->GetBossSkillIdsForBoss(FName(TEXT("Boss_1"))).Num() == 3 && Data->GetBossSkillIdsForBoss(FName(TEXT("Boss_2"))).Num() == 3, TEXT("BossSkills：每只 Boss 3 招"));
	const FTrainEnemyRow* Ranged = Data->FindEnemy(FName(TEXT("Mob_Ranged")));
	const FTrainEnemyRow* Melee = Data->FindEnemy(FName(TEXT("Mob_Melee")));
	const FTrainEnemyRow* Charge = Data->FindEnemy(FName(TEXT("Mob_Charge")));
	Check(Melee && Ranged && Charge && FMath::IsNearlyEqual(Melee->MaxHealth, 600.f, 0.1f) && FMath::IsNearlyEqual(Ranged->MaxHealth, 450.f, 0.1f)
		&& FMath::IsNearlyEqual(Charge->MaxHealth, 700.f, 0.1f), TEXT("Enemies：三小怪 600/450/700"));
	Check(Ranged && Ranged->Behavior == TEXT("Ranged") && FMath::IsNearlyEqual(Ranged->RespawnDelay, 8.f, 0.01f) && FMath::IsNearlyEqual(Ranged->ProjectileSpeed, 1200.f, 0.1f), TEXT("Enemies：远程 8s 重生、弹速 1200"));
	Check(Charge && Charge->Behavior == TEXT("Charge") && FMath::IsNearlyEqual(Charge->ChargeDistance, 600.f, 0.1f) && FMath::IsNearlyEqual(Charge->ChargeSpeed, 1100.f, 0.1f), TEXT("Enemies：突进 600/1100"));
	const FTrainDungeonRow* D = Data->FindDungeon(FName(TEXT("Dungeon_S4")));
	Check(D && D->RequiredGlory == 10 && FMath::IsNearlyEqual(D->TimeLimitSeconds, 900.f, 0.1f) && D->ReviveCount == 5 && D->ReviveDelaySeconds == 15
		&& FMath::IsNearlyEqual(D->RescueHoldSeconds, 1.5f, 0.01f) && FMath::IsNearlyEqual(D->AggroWindowSeconds, 10.f, 0.01f), TEXT("Dungeons：Dungeon_S4 装等10/900s/5次/15s/1.5s/10s"));
	Check(D && D->Wave1Enemies.Contains(TEXT("Mob_Melee")) && D->Wave1Enemies.Contains(TEXT("Mob_Ranged")) && D->Wave1Enemies.Contains(TEXT("Mob_Charge"))
		&& D->Wave2Boss == TEXT("Boss_1") && D->Wave3Boss == TEXT("Boss_2"), TEXT("Dungeons：波次 小怪→Boss_1→Boss_2"));
	const FTrainDropRow* DEquip1 = Data->FindDrop(FName(TEXT("Chest_S4_Equip1")));
	const FTrainDropRow* DEquip2 = Data->FindDrop(FName(TEXT("Chest_S4_Equip2")));
	const FTrainDropRow* DGem = Data->FindDrop(FName(TEXT("Chest_S4_Gem")));
	const FTrainDropRow* DGold = Data->FindDrop(FName(TEXT("Chest_S4_Gold")));
	const FTrainDropRow* DEssence = Data->FindDrop(FName(TEXT("Chest_S4_Essence")));
	const FTrainDropRow* DMatA = Data->FindDrop(FName(TEXT("Chest_S4_MatA")));
	const FTrainDropRow* DMatB = Data->FindDrop(FName(TEXT("Chest_S4_MatB")));
	Check(DEquip1 && DEquip1->ItemType == TEXT("Equipment") && DEquip1->ItemId == TEXT("SetEquip") && DEquip1->MinCount == 1 && DEquip1->MaxCount == 1
		&& DEquip2 && DEquip2->ItemType == TEXT("Equipment") && DEquip2->ItemId == TEXT("SetEquip"), TEXT("Drops：Chest_S4_Equip1/2 随机套装装备"));
	Check(DGem && DGem->ItemType == TEXT("Gem") && DGem->ItemId == TEXT("SetGem") && DGold && DGold->ItemId == TEXT("Gold") && DGold->MinCount == 80 && DGold->MaxCount == 120
		&& DEssence && DEssence->ItemId == TEXT("Essence") && DEssence->MinCount == 10 && DEssence->MaxCount == 20, TEXT("Drops：Chest_S4_Gem/Gold(80-120)/Essence(10-20)"));
	Check(DMatA && DMatA->ItemId == TEXT("TrainingShard") && DMatA->MinCount == 1 && DMatA->MaxCount == 2 && FMath::IsNearlyEqual(DMatA->DropChance, 1.0f, 0.001f)
		&& DMatB && DMatB->ItemId == TEXT("EssenceShard") && DMatB->MaxCount == 1 && FMath::IsNearlyEqual(DMatB->DropChance, 0.5f, 0.001f), TEXT("Drops：Chest_S4_MatA 1-2/1.0、MatB 1/0.5"));
	Check(Data->GetRowNamesOf(TEXT("Drops")).Num() == 15 && DEquip1 && DEquip2 && DGem && DGold && DEssence && DMatA && DMatB,
		FString::Printf(TEXT("Drops：宝箱 7 行 + WorldKill 8 行（实际 %d）"), Data->GetRowNamesOf(TEXT("Drops")).Num()));

	// 大世界
	Check(World->GetMapName().Contains(TEXT("L_CombatGym")), FString::Printf(TEXT("大世界：地图 L_CombatGym（%s）"), *World->GetMapName()));
	Check(!GS->IsInDungeon() && !GM->IsDungeonWorld(), TEXT("大世界：IsInDungeon=false"));
	TMap<FString, int32> MobIds;
	const int32 MobCount = CountAliveMobs(World, &MobIds);
	Check(MobCount == 3 && MobIds.FindRef(TEXT("Mob_Melee")) == 1 && MobIds.FindRef(TEXT("Mob_Ranged")) == 1 && MobIds.FindRef(TEXT("Mob_Charge")) == 1,
		FString::Printf(TEXT("大世界：3 类小怪各 1（实际 %d 只）"), MobCount));
	ATrainDummy* Dummy = nullptr;
	for (TActorIterator<ATrainDummy> It(World); It; ++It)
	{
		Dummy = *It;
		break;
	}
	Check(Dummy && Dummy->IsAlive(), TEXT("大世界：训练假人存在且存活"));
	int32 EntranceCount = 0;
	for (TActorIterator<ATrainDungeonEntrance> It(World); It; ++It)
	{
		++EntranceCount;
	}
	int32 MarkerCount = 0;
	bool bReviveMarker = false;
	for (TActorIterator<ATrainWorldMarker> It(World); It; ++It)
	{
		++MarkerCount;
		if (FVector::Dist2D(It->GetActorLocation(), FVector(-350.f, 880.f, 0.f)) < 10.f)
		{
			bReviveMarker = true;
		}
	}
	Check(EntranceCount == 1, FString::Printf(TEXT("大世界：副本入口 1 个（实际 %d）"), EntranceCount));
	Check(MarkerCount == 4 && bReviveMarker, FString::Printf(TEXT("大世界：复活点 + 3 障碍（实际 %d 个标记，复活点=%d）"), MarkerCount, bReviveMarker ? 1 : 0));

	// S4 跨图修复：Listen Server 的 ServerTravel URL 必须保留当前监听端口（PIE 不是默认 7777），
	// 否则客户端重连仍指向旧端口，进不了 L_CombatDungeon。
	Check(TrainBuildListenTravelURL(TEXT("L_CombatDungeon"), 17777) == TEXT("L_CombatDungeon?listen?Port=17777"),
		FString::Printf(TEXT("跨图：Listen Server 旅行 URL 保留端口（%s）"), *TrainBuildListenTravelURL(TEXT("L_CombatDungeon"), 17777)));
	Check(TrainBuildListenTravelURL(TEXT("L_CombatDungeon"), 0) == TEXT("L_CombatDungeon?listen"),
		FString::Printf(TEXT("跨图：无端口时旅行 URL 仍为 ?listen（%s）"), *TrainBuildListenTravelURL(TEXT("L_CombatDungeon"), 0)));
	Check(TrainBuildListenTravelURL(TEXT("L_CombatGym"), 7777) == TEXT("L_CombatGym?listen?Port=7777"),
		FString::Printf(TEXT("跨图：回世界同样保留端口（%s）"), *TrainBuildListenTravelURL(TEXT("L_CombatGym"), 7777)));

	WorldSpawn = Hero->GetActorLocation();
	KeysBeforeChest = GetProfile() ? GetProfile()->GetData().DungeonKeys : 0;
	BagBeforeChest = GetProfile() ? GetProfile()->GetData().Bag.Num() : 0;
	ProcBeforeChest = GetProfile() ? GetProfile()->GetData().ProcessedRewardIds.Num() : 0;
	MailBeforeChest = GetProfile() ? GetProfile()->GetData().Mailbox.Num() : 0;
	Check(KeysBeforeChest == 5 && BagBeforeChest == 0 && ProcBeforeChest == 1, TEXT("档案：测试档案初始 钥匙5/背包0/已处理1（初始铭文标记）"));

	RunRoleChecks(World, PC, Hero);
}

void UTrainS4TestSubsystem::RunRoleChecks(UWorld* World, ATrainPlayerController* PC, ATrainBaseHero* Hero)
{
	ATrainGameMode* GM = GetGM(World);
	ATrainPlayerState* PS = PC ? PC->GetPlayerState<ATrainPlayerState>() : nullptr;
	if (!GM || !PS || !Hero)
	{
		Check(false, TEXT("定位检查：缺少 GM/PS/Hero"));
		return;
	}
	GM->RequestSetRole(PC, FName(TEXT("Assault")));
	Check(PS->GetRoleId() == TEXT("Assault") && FMath::IsNearlyEqual(Hero->GetRoleBonus(FName(TEXT("BreakPower"))), 0.15f, 0.001f), TEXT("定位：强攻 BreakPower 0.15"));
	GM->RequestSetRole(PC, FName(TEXT("Confront")));
	Check(PS->GetRoleId() == TEXT("Confront") && FMath::IsNearlyEqual(Hero->GetRoleBonus(FName(TEXT("BreakEfficiency"))), 0.20f, 0.001f),
		TEXT("定位：对抗 BreakEfficiency 0.20"));
	Check(FMath::IsNearlyEqual(UTrainCombatLibrary::GetTeamBreakEfficiency(World, Hero), 0.20f, 0.001f), TEXT("定位：对抗给全队削韧 +20%"));
	GM->RequestSetRole(PC, FName(TEXT("Support")));
	Check(PS->GetRoleId() == TEXT("Support") && FMath::IsNearlyEqual(Hero->GetHealingPower(), 0.20f, 0.001f), TEXT("定位：辅助 HealingPower 0.20"));
	GM->RequestSetRole(PC, FName(TEXT("NoSuchRole")));
	Check(PS->GetRoleId() == TEXT("Support"), TEXT("定位：未知定位被拒绝"));
	GM->RequestSetRole(PC, FName(TEXT("Assault")));
	Check(PS->GetRoleId() == TEXT("Assault") && FMath::IsNearlyEqual(UTrainCombatLibrary::GetTeamBreakEfficiency(World, Hero), 0.0f, 0.001f), TEXT("定位：切回强攻后无对抗全队加成"));
}

void UTrainS4TestSubsystem::Tick(float DeltaTime)
{
	if (!bActive || bFinished)
	{
		return;
	}
	const double Now = FPlatformTime::Seconds();
	UWorld* W = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
	if (!W)
	{
		if (Now - StageStart > StageTimeout)
		{
			Check(false, FString::Printf(TEXT("阶段 %d 超时（无世界，%.0fs）"), static_cast<int32>(Stage), StageTimeout));
			Finish();
		}
		return;
	}
	ATrainPlayerController* PC = GetPC(W);
	ATrainBaseHero* Hero = GetHero(W);
	ATrainGameState* GS = GetGS(W);
	ATrainGameMode* GM = GetGM(W);
	UTrainSessionSubsystem* Session = GetSession();
	UTrainProfileSubsystem* Prof = GetProfile();
	const double StageElapsed = Now - StageStart;

	if (Stage != EStage::Done && StageElapsed > StageTimeout)
	{
		Check(false, FString::Printf(TEXT("阶段 %d 超时（%.0fs）"), static_cast<int32>(Stage), StageTimeout));
		Finish();
		return;
	}
	if (Now - ActiveStart > 360.0)
	{
		Check(false, TEXT("S4 单进程测试总超时 360s"));
		Finish();
		return;
	}

	switch (Stage)
	{
	case EStage::Boot:
	{
		if (!PC || !Hero || !GS || !GM || !Session || !Prof)
		{
			return;
		}
		if (Session->ShouldShowStartupMenu())
		{
			if (StageElapsed > 2.0)
			{
				Session->EnterPersonalWorld();
			}
			return;
		}
		if (Session->GetState() != ETrainSessionState::PersonalWorld)
		{
			return;
		}
		Check(true, TEXT("Boot：已进入个人世界（PC/Hero/GS/GM/Session 就绪）"));
		Check(Prof->HasProfile(), TEXT("Boot：存在本地档案"));
		ProfileId = Prof->GetProfileId();
		FTrainProfileData& Data = Prof->GetMutableData();
		// S5 3.7 回归适配：荣耀装等 20 由 5 件旧版宝箱装备夹具得到（贡献 0 属性，保持 S4 数值断言不变）。
		Data.Equipment.Init(FTrainProfileItem(), TrainEquipmentSlotCount);
		for (int32 SlotIndex = 0; SlotIndex < TrainEquipmentSlotCount; ++SlotIndex)
		{
			FTrainProfileItem LegacyItem;
			LegacyItem.Kind = TEXT("Equipment");
			LegacyItem.InstanceId = FString::Printf(TEXT("S4Legacy_%d"), SlotIndex + 1);
			LegacyItem.DefinitionId = TEXT("LegacyEquip");
			LegacyItem.GloryLevel = 20;
			Data.Equipment[SlotIndex] = LegacyItem;
		}
		Data.Glory.Current = 20;
		Data.Glory.Highest = 20;
		// S5 3.7 回归适配：S4 默认未养成状态不含铭文（初始铭文为 S5 新增默认），清空以保持 S4 数值断言不变。
		Data.Runes.Reset();
		Data.DungeonKeys = 5;
		Data.Bag.Reset();
		Data.Mailbox.Reset();
		Data.Materials.Reset();
		Data.ProcessedRewardIds.Reset();
		Data.ProcessedRewardIds.Add(TEXT("InitRunes:S5"));
		FString Err;
		const bool bSaved = Prof->Save(Err);
		Check(bSaved, FString::Printf(TEXT("Boot：测试档案初始化并保存（%s）"), *Err));
		Enter(EStage::WorldChecks, 20.f);
		break;
	}
	case EStage::WorldChecks:
	{
		if (StageElapsed < 0.8 || !PC || !Hero || !GS || !GM || !Session || !Prof)
		{
			return;
		}
		RunDataAndWorldChecks(W, PC, Hero, GS, GM);
		Hero->SetActorLocation(FVector(0.f, 900.f, 100.f), false, nullptr, ETeleportType::TeleportPhysics);
		FString Reason;
		const bool bFarOk = GM->CanStartDungeon(PC, true, &Reason);
		Check(!bFarOk && Reason.Contains(TEXT("请靠近副本入口")), FString::Printf(TEXT("入口：远离入口拒绝开始（%s）"), *Reason));
		Check(!GM->RequestStartDungeon(PC, true), TEXT("入口：远离入口请求单人副本不传送"));
		Hero->SetActorLocation(FVector(-350.f, 500.f, 100.f), false, nullptr, ETeleportType::TeleportPhysics);
		Reason.Reset();
		const bool bNearOk = GM->CanStartDungeon(PC, true, &Reason);
		Check(bNearOk, FString::Printf(TEXT("入口：靠近入口可开始单人副本（%s）"), *Reason));
		Enter(EStage::HitMob, 6.f);
		break;
	}
	case EStage::HitMob:
	{
		if (!PC || !Hero || !GS || !GM)
		{
			return;
		}
		if (!MeleeMob.IsValid())
		{
			for (TActorIterator<ATrainMob> It(W); It; ++It)
			{
				if (It->GetEnemyDefinitionId() == FName(TEXT("Mob_Melee")) && !It->IsDead())
				{
					MeleeMob = *It;
					break;
				}
			}
			if (!MeleeMob.IsValid())
			{
				return;
			}
		}
		ATrainMob* Mob = MeleeMob.Get();
		Check(!Mob->IsDead(), TEXT("小怪：近战小怪存活"));
		Check(FMath::IsNearlyEqual(Mob->GetHealthValue(), 600.f, 1.f), FString::Printf(TEXT("小怪：初始血量 600（实际 %.1f）"), Mob->GetHealthValue()));
		UTrainCombatLibrary::ApplyDamage(Hero->GetTrainASC(), Mob->GetTrainASC(), 10000.f, TrainGameplayTags::Damage_Hero_Q);
		MobKillWorldTime = W->GetTimeSeconds();
		Check(Mob->IsDead(), TEXT("小怪：被击杀"));
		Check(Mob->IsHidden(), TEXT("小怪：死亡后隐藏"));
		Check(GS->LogEntries.Num() > 0 && GS->LogEntries.Last().Text.Contains(TEXT("被击败")), TEXT("小怪：击杀写入日志"));
		ATrainDummy* Dummy = nullptr;
		for (TActorIterator<ATrainDummy> It(W); It; ++It)
		{
			Dummy = *It;
			break;
		}
		Check(Dummy && !Dummy->IsDead(), TEXT("小怪：训练假人不受影响"));
		const int32 Alive = CountAliveMobs(W);
		Check(Alive == 2, FString::Printf(TEXT("小怪：其余 2 只仍存活（实际 %d）"), Alive));
		Enter(EStage::WaitMobRespawn, 20.f);
		break;
	}
	case EStage::WaitMobRespawn:
	{
		if (!PC || !Hero || !GS || !GM)
		{
			return;
		}
		ATrainMob* Mob = MeleeMob.Get();
		if (!Mob || Mob->IsDead())
		{
			return;
		}
		const float RespawnWorldElapsed = W->GetTimeSeconds() - MobKillWorldTime;
		Check(RespawnWorldElapsed >= 7.0f && RespawnWorldElapsed <= 9.0f, FString::Printf(TEXT("小怪：重生于 8s 左右（世界时间 %.2fs，实际计时 %.2fs）"), RespawnWorldElapsed, StageElapsed));
		Check(!Mob->IsHidden(), TEXT("小怪：重生后重新显示"));
		Check(FMath::IsNearlyEqual(Mob->GetHealthValue(), 600.f, 1.f), FString::Printf(TEXT("小怪：重生满血 600（实际 %.1f）"), Mob->GetHealthValue()));
		Check(CountAliveMobs(W) == 3, FString::Printf(TEXT("小怪：重生后共 3 只存活（实际 %d）"), CountAliveMobs(W)));
		Enter(EStage::WorldDeath, 6.f);
		break;
	}
	case EStage::WorldDeath:
	{
		if (!PC || !Hero || !GS || !GM)
		{
			return;
		}
		ATrainMob* Mob = MeleeMob.Get();
		ATrainPlayerState* PS = PC->GetPlayerState<ATrainPlayerState>();
		if (!Mob || !PS)
		{
			return;
		}
		UTrainCombatLibrary::ApplyDamage(Mob->GetTrainASC(), Hero->GetTrainASC(), 100000.f, TrainGameplayTags::Damage_Enemy_Basic);
		DeathLocation = Hero->GetActorLocation();
		Check(Hero->IsDead(), TEXT("大世界死亡：英雄进入死亡"));
		Check(!Hero->IsDowned() && !PS->IsDowned(), TEXT("大世界死亡：不是倒地状态"));
		Check(!Hero->TrySelfRevive(), TEXT("大世界死亡：不能用副本自救"));
		Enter(EStage::WaitWorldDeadHold, 6.f);
		break;
	}
	case EStage::WaitWorldDeadHold:
	{
		if (StageElapsed < 2.2 || !PC || !Hero || !GS || !GM || !Prof)
		{
			return;
		}
		ATrainPlayerState* PS = PC->GetPlayerState<ATrainPlayerState>();
		Check(Hero->IsDead(), TEXT("大世界死亡：2.2s 后仍未自动复活（S1 自动重置已移除）"));
		Check(!Hero->IsDowned() && PS && !PS->IsDowned(), TEXT("大世界死亡：保持非倒地"));
		Check(FVector::Dist2D(Hero->GetActorLocation(), DeathLocation) < 60.f, TEXT("大世界死亡：死亡后位置不变"));
		Check(Prof->GetData().DungeonKeys == KeysBeforeChest, TEXT("大世界死亡：不消耗副本钥匙"));
		SendKey(EKeys::F, true);
		SendKey(EKeys::F, false);
		Enter(EStage::WaitWorldRevive, 6.f);
		break;
	}
	case EStage::WaitWorldRevive:
	{
		if (!PC || !Hero || !GS || !GM || !Prof)
		{
			return;
		}
		if (Hero->IsDead())
		{
			return;
		}
		ATrainPlayerState* PS = PC->GetPlayerState<ATrainPlayerState>();
		Check(Hero->IsAlive() && !Hero->IsDowned() && PS && !PS->IsDowned(), TEXT("大世界复活：按 F 立即复活且非倒地"));
		Check(FMath::IsNearlyEqual(Hero->GetVitalAttributeSet()->GetHealth(), 1000.f, 1.f), FString::Printf(TEXT("大世界复活：满血 1000（实际 %.1f）"), Hero->GetVitalAttributeSet()->GetHealth()));
		Check(Hero->GetCharacterMovement()->MovementMode == MOVE_Walking, TEXT("大世界复活：移动模式恢复 Walking"));
		Check(FVector::Dist2D(Hero->GetActorLocation(), WorldSpawn) < 80.f, FString::Printf(TEXT("大世界复活：回到初始出生点（距离 %.0f）"), FVector::Dist2D(Hero->GetActorLocation(), WorldSpawn)));
		Check(FMath::IsNearlyEqual(Hero->GetRoleBonus(FName(TEXT("BreakPower"))), 0.15f, 0.001f), TEXT("大世界复活：保留强攻定位增益"));
		Check(Prof->GetData().DungeonKeys == KeysBeforeChest && Prof->GetData().Bag.Num() == BagBeforeChest, TEXT("大世界复活：不消耗钥匙/不改背包"));
		Enter(EStage::StartSingle, 10.f);
		break;
	}
	case EStage::StartSingle:
	{
		if (StageElapsed < 0.4 || !PC || !Hero || !GM)
		{
			return;
		}
		Hero->SetActorLocation(FVector(-350.f, 500.f, 100.f), false, nullptr, ETeleportType::TeleportPhysics);
		SendKey(EKeys::G, true);
		SendKey(EKeys::G, false);
		Enter(EStage::WaitDungeonEnter, 45.f);
		break;
	}
	case EStage::WaitDungeonEnter:
	{
		if (!PC || !Hero || !GS || !GM || !Session || !Prof)
		{
			return;
		}
		if (!GS->IsInDungeon() || StageElapsed < 0.9)
		{
			return;
		}
		Check(W->GetMapName().Contains(TEXT("L_CombatDungeon")), FString::Printf(TEXT("进本：地图 L_CombatDungeon（%s）"), *W->GetMapName()));
		Check(GM->IsDungeonWorld(), TEXT("进本：GameMode.IsDungeonWorld=true"));
		Check(GS->GetDungeonId() == TEXT("Dungeon_S4") && FMath::IsNearlyEqual(GS->GetDungeonRequiredGlory(), 10.f, 0.01f), TEXT("进本：Dungeon_S4 要求荣耀装等 10"));
		Check(GS->GetDungeonTimeLimit() >= 899.f && GS->GetDungeonTimeRemaining() <= 900.f && GS->GetDungeonTimeRemaining() > 800.f,
			FString::Printf(TEXT("进本：倒计时 900s 已启动（剩余 %.1f）"), GS->GetDungeonTimeRemaining()));
		Check(GS->GetDungeonRevivesMax() == 5 && GS->GetDungeonRevivesRemaining() == 5, TEXT("进本：复活次数 5/5"));
		Check(GS->GetDungeonCheckpoint() == 0, TEXT("进本：检查点 0"));
		Check(FVector::Dist2D(Hero->GetActorLocation(), GS->GetDungeonCheckpointLocation()) < 260.f, FString::Printf(TEXT("进本：英雄在初始房间出生点附近（位置 %s，检查点 %s）"), *Hero->GetActorLocation().ToString(), *GS->GetDungeonCheckpointLocation().ToString()));
		Check(!Hero->IsDead() && !Hero->IsDowned(), TEXT("进本：英雄存活"));
		Check(W->GetNetMode() != NM_ListenServer, TEXT("进本：单进程测试为 Standalone（非 Listen Server）"));
		Check(Session->IsDungeonWorld(), TEXT("进本：Session.IsDungeonWorld=true"));
		FString Reason;
		const bool bCan = GM->CanStartDungeon(PC, false, &Reason);
		Check(!bCan && Reason.Contains(TEXT("已经在副本中")), FString::Printf(TEXT("进本：副本内再次开始被拒绝（%s）"), *Reason));
		ATrainPlayerState* PS = PC->GetPlayerState<ATrainPlayerState>();
		Check(PS && PS->GetGlorySnapshot() == 20, FString::Printf(TEXT("进本：荣耀快照 20（实际 %d）"), PS ? PS->GetGlorySnapshot() : -1));
		Check(Prof->GetData().DungeonKeys == KeysBeforeChest && Prof->GetData().Bag.Num() == BagBeforeChest, TEXT("进本：不扣钥匙/不改背包"));
		Enter(EStage::WaitWave1, 25.f);
		break;
	}
	case EStage::WaitWave1:
	{
		if (!PC || !Hero || !GS || !GM)
		{
			return;
		}
		TMap<FString, int32> Ids;
		const int32 Alive = CountAliveMobs(W, &Ids);
		if (Alive < 4)
		{
			return;
		}
		Check(Alive == 4, FString::Printf(TEXT("第 1 波：4 只小怪（实际 %d）"), Alive));
		Check(Ids.FindRef(TEXT("Mob_Melee")) == 2 && Ids.FindRef(TEXT("Mob_Ranged")) == 1 && Ids.FindRef(TEXT("Mob_Charge")) == 1, TEXT("第 1 波：2 近战 + 1 远程 + 1 突进"));
		Check(!GS->IsBossActive() && GS->GetDungeonWave() == 1, FString::Printf(TEXT("第 1 波：波次=1 且无 Boss（wave=%d）"), GS->GetDungeonWave()));
		Check(GS->GetDungeonTimeRemaining() <= 900.f && GS->GetDungeonTimeRemaining() > 700.f, FString::Printf(TEXT("第 1 波：副本计时进行中（剩余 %.1f）"), GS->GetDungeonTimeRemaining()));
		Enter(EStage::KillWave1, 6.f);
		break;
	}
	case EStage::KillWave1:
	{
		if (!PC || !Hero || !GS || !GM)
		{
			return;
		}
		int32 Killed = 0;
		for (TActorIterator<ATrainMob> It(W); It; ++It)
		{
			ATrainMob* Mob = *It;
			if (Mob && !Mob->IsDead())
			{
				UTrainCombatLibrary::ApplyDamage(Hero->GetTrainASC(), Mob->GetTrainASC(), 10000.f, TrainGameplayTags::Damage_Hero_Q);
				if (Mob->IsDead())
				{
					++Killed;
				}
			}
		}
		Check(Killed == 4, FString::Printf(TEXT("第 1 波：4 只全部击杀（实际 %d）"), Killed));
		Check(CountAliveMobs(W) == 0, FString::Printf(TEXT("第 1 波：清波后无存活小怪（实际 %d）"), CountAliveMobs(W)));
		Enter(EStage::WaitCheckpoint1, 15.f);
		break;
	}
	case EStage::WaitCheckpoint1:
	{
		if (!PC || !Hero || !GS || !GM)
		{
			return;
		}
		if (GS->GetDungeonCheckpoint() != 1 || GS->GetDungeonWave() != 2)
		{
			return;
		}
		Check(GS->GetDungeonRevivesRemaining() == 5, TEXT("检查点 1：复活次数 5/5"));
		Check(!Hero->IsDead() && !Hero->IsDowned(), TEXT("检查点 1：英雄存活"));
		Check(FMath::IsNearlyEqual(Hero->GetVitalAttributeSet()->GetHealth(), 1000.f, 1.f), FString::Printf(TEXT("检查点 1：全员满血（实际 %.1f）"), Hero->GetVitalAttributeSet()->GetHealth()));
		Check(FVector::Dist2D(Hero->GetActorLocation(), GS->GetDungeonCheckpointLocation()) < 260.f, FString::Printf(TEXT("检查点 1：传送到检查点附近（位置 %s，检查点 %s）"), *Hero->GetActorLocation().ToString(), *GS->GetDungeonCheckpointLocation().ToString()));
		Enter(EStage::WaitBoss1, 25.f);
		break;
	}
	case EStage::WaitBoss1:
	{
		if (!PC || !Hero || !GS || !GM)
		{
			return;
		}
		ATrainBoss* Boss = FindBoss(W, TEXT("Boss_1"));
		if (!Boss || Boss->GetMaxToughnessValue() < 599.f)
		{
			return;
		}
		Boss1Actor = Boss;
		Check(GS->IsBossActive() && GS->GetBossId() == TEXT("Boss_1") && GS->GetDungeonCheckpoint() == 1 && GS->GetDungeonWave() == 2, TEXT("第 2 波：Boss_1 出场（wave=2/检查点1）"));
		Check(FMath::IsNearlyEqual(GS->GetBossMaxHealth(), 6000.f, 0.5f) && FMath::IsNearlyEqual(GS->GetBossMaxToughness(), 600.f, 0.5f), TEXT("Boss_1：GS 生命 6000/韧性 600"));
		Check(FMath::IsNearlyEqual(GS->GetBossWeakRemaining(), 0.f, 0.01f), TEXT("Boss_1：初始非虚弱"));
		Check(!Boss->IsBroken() && FMath::IsNearlyEqual(Boss->GetToughnessValue(), 600.f, 0.5f) && FMath::IsNearlyEqual(Boss->GetHealthValue(), 6000.f, 0.5f), TEXT("Boss_1：Actor 韧性 600/生命 6000"));
		const ATrainPlayerState* PS = PC->GetPlayerState<ATrainPlayerState>();
		Check(PS && PS->GetGlorySnapshot() == 20, TEXT("Boss_1：荣耀快照仍为 20"));
		Check(FMath::IsNearlyEqual(UTrainCombatLibrary::GetGloryDamageMultiplier(Hero, true), 1.10f, 0.001f), TEXT("荣耀装等：20→Boss 伤害乘区 1.10"));
		Check(FMath::IsNearlyEqual(UTrainCombatLibrary::GetGloryDamageMultiplier(Hero, false), 0.90f, 0.001f), TEXT("荣耀装等：20→Boss 对英雄承伤乘区 0.90"));
		Check(FMath::IsNearlyEqual(UTrainCombatLibrary::GetTeamBreakEfficiency(W, Hero), 0.0f, 0.001f), TEXT("副本定位：强攻不提供全队削韧"));
		// 副本内定位切换
		GM->RequestSetRole(PC, FName(TEXT("Confront")));
		Check(PS && PS->GetRoleId() == TEXT("Confront") && FMath::IsNearlyEqual(UTrainCombatLibrary::GetTeamBreakEfficiency(W, Hero), 0.20f, 0.001f), TEXT("副本定位：切对抗成功并给全队 +20%"));
		GM->RequestSetRole(PC, FName(TEXT("Support")));
		Check(PS && PS->GetRoleId() == TEXT("Support") && FMath::IsNearlyEqual(Hero->GetHealingPower(), 0.20f, 0.001f), TEXT("副本定位：切辅助成功 HealingPower 0.20"));
		GM->RequestSetRole(PC, FName(TEXT("Assault")));
		Check(PS && PS->GetRoleId() == TEXT("Assault") && FMath::IsNearlyEqual(Hero->GetRoleBonus(FName(TEXT("BreakPower"))), 0.15f, 0.001f), TEXT("副本定位：切回强攻 BreakPower 0.15"));
		Enter(EStage::Boss1Cast, 25.f);
		break;
	}
	case EStage::Boss1Cast:
	{
		if (!PC || !Hero || !GS || !GM)
		{
			return;
		}
		ATrainBoss* Boss = Boss1Actor.Get();
		if (!Boss || !Boss->IsCastingSkill() || Boss->GetTelegraphRemaining() <= 0.f)
		{
			return;
		}
		Check(!Boss->GetTelegraphSkillIdString().IsEmpty() && Boss->GetTelegraphTotal() > 0.f, FString::Printf(TEXT("Boss_1：招数预警中（%s / %.2fs）"), *Boss->GetTelegraphSkillIdString(), Boss->GetTelegraphTotal()));
		Check(GS->GetBossTelegraphRemaining() > 0.f && !GS->GetBossTelegraphText().IsEmpty() && !GS->BossTelegraphSkillId.IsEmpty(),
			FString::Printf(TEXT("Boss_1：GS 预警同步（%s / %.2fs）"), *GS->GetBossTelegraphText(), GS->GetBossTelegraphRemaining()));
		const float ToughBefore = Boss->GetToughnessValue();
		Check(FMath::IsNearlyEqual(ToughBefore, 600.f, 0.5f), FString::Printf(TEXT("破韧：初始韧性 600（实际 %.1f）"), ToughBefore));
		Boss->ApplyToughnessDamage(600.f, 600.f, TEXT("S4Unit"));
		Check(Boss->IsBroken() && FMath::IsNearlyEqual(Boss->GetToughnessValue(), 0.f, 0.01f), TEXT("破韧：韧性归零进入虚弱"));
		Check(!Boss->IsCastingSkill() && FMath::IsNearlyEqual(Boss->GetTelegraphRemaining(), 0.f, 0.001f), TEXT("破韧：打断当前招式并清空预警"));
		Check(Boss->GetWeakRemaining() > 4.5f && GS->GetBossWeakRemaining() > 4.5f && FMath::IsNearlyEqual(GS->GetBossToughness(), 0.f, 0.01f), TEXT("破韧：虚弱约 5s 且 GS 同步"));
		Check(FMath::IsNearlyEqual(Boss->GetBreakDamageBonus(), 0.20f, 0.001f), TEXT("破韧：虚弱承伤 +20%"));
		Check(!GS->GetBossTelegraphText().IsEmpty() == false, TEXT("破韧：GS 预警文字清空"));
		// 虚弱期伤害乘区核对：强攻 0.15 + 虚弱 0.20 + 荣耀 1.10 = 148.5
		const float HpBefore = Boss->GetHealthValue();
		UTrainCombatLibrary::ApplyDamage(Hero->GetTrainASC(), Boss->GetTrainASC(), 100.f, TrainGameplayTags::Damage_Hero_Basic);
		const float HpAfter = Boss->GetHealthValue();
		const float Delta = HpBefore - HpAfter;
		Check(FMath::IsNearlyEqual(Delta, 148.5f, 2.0f), FString::Printf(TEXT("虚弱期伤害：100 普攻实际扣血 %.1f（期望 148.5 = 100×1.10×1.35）"), Delta));
		Boss1BreakLoc = Boss->GetActorLocation();
		bBreakCastDetected = false;
		bBreakMovedDetected = false;
		Enter(EStage::WaitBoss1WeakEnd, 12.f);
		break;
	}
	case EStage::WaitBoss1WeakEnd:
	{
		if (!PC || !Hero || !GS || !GM)
		{
			return;
		}
		ATrainBoss* Boss = Boss1Actor.Get();
		if (!Boss)
		{
			Check(false, TEXT("虚弱结束：Boss_1 丢失"));
			Finish();
			return;
		}
		if (Boss->IsBroken())
		{
			if (Boss->IsCastingSkill())
			{
				bBreakCastDetected = true;
			}
			if (FVector::Dist2D(Boss->GetActorLocation(), Boss1BreakLoc) > 60.f)
			{
				bBreakMovedDetected = true;
			}
			return;
		}
		Check(!bBreakCastDetected && !bBreakMovedDetected, TEXT("虚弱期：Boss 不选招/不移动"));
		Check(StageElapsed >= 3.0f && StageElapsed <= 8.0f, FString::Printf(TEXT("虚弱期：持续约 5s（实际 %.2fs）"), StageElapsed));
		Check(FMath::IsNearlyEqual(Boss->GetToughnessValue(), 600.f, 0.5f) && FMath::IsNearlyEqual(GS->GetBossToughness(), 600.f, 0.5f), TEXT("虚弱结束：韧性回满 600 并同步 GS"));
		Check(FMath::IsNearlyEqual(Boss->GetWeakRemaining(), 0.f, 0.01f) && FMath::IsNearlyEqual(GS->GetBossWeakRemaining(), 0.f, 0.01f), TEXT("虚弱结束：虚弱计时归零"));
		Enter(EStage::KillBoss1, 6.f);
		break;
	}
	case EStage::KillBoss1:
	{
		if (!PC || !Hero || !GS || !GM)
		{
			return;
		}
		ATrainBoss* Boss = Boss1Actor.Get();
		if (!Boss)
		{
			return;
		}
		Check(!Boss->IsDead(), TEXT("Boss_1：击杀前存活"));
		UTrainCombatLibrary::ApplyDamage(Hero->GetTrainASC(), Boss->GetTrainASC(), 100000.f, TrainGameplayTags::Damage_Hero_Q);
		Check(Boss->IsDead(), TEXT("Boss_1：血量归零死亡"));
		Enter(EStage::WaitBoss2, 20.f);
		break;
	}
	case EStage::WaitBoss2:
	{
		if (!PC || !Hero || !GS || !GM)
		{
			return;
		}
		ATrainBoss* Boss = FindBoss(W, TEXT("Boss_2"));
		if (!Boss || Boss->GetMaxToughnessValue() < 699.f)
		{
			return;
		}
		Boss2Actor = Boss;
		ATrainBoss* OldBoss = Boss1Actor.Get();
		Check(!OldBoss || OldBoss->IsDead() || OldBoss->IsHidden(), TEXT("第 3 波：Boss_1 已清理"));
		Check(GS->IsBossActive() && GS->GetBossId() == TEXT("Boss_2") && GS->GetDungeonWave() == 3 && GS->GetDungeonCheckpoint() == 2, TEXT("第 3 波：Boss_2 出场（wave=3/检查点2）"));
		Check(FMath::IsNearlyEqual(GS->GetBossMaxHealth(), 5500.f, 0.5f) && FMath::IsNearlyEqual(GS->GetBossMaxToughness(), 700.f, 0.5f), TEXT("Boss_2：GS 生命 5500/韧性 700"));
		Check(FMath::IsNearlyEqual(Boss->GetHealthValue(), 5500.f, 0.5f) && FMath::IsNearlyEqual(Boss->GetToughnessValue(), 700.f, 0.5f), TEXT("Boss_2：Actor 生命 5500/韧性 700"));
		Check(!Boss->IsBroken() && FMath::IsNearlyEqual(GS->GetBossWeakRemaining(), 0.f, 0.01f), TEXT("Boss_2：初始非虚弱"));
		Check(GS->GetDungeonRevivesRemaining() == 5 && !Hero->IsDead(), TEXT("第 3 波：进入前重置复活次数 5/5 且英雄存活"));
		Check(FVector::Dist2D(Hero->GetActorLocation(), GS->GetDungeonCheckpointLocation()) < 260.f, FString::Printf(TEXT("第 3 波：回到检查点 2 附近（位置 %s，检查点 %s）"), *Hero->GetActorLocation().ToString(), *GS->GetDungeonCheckpointLocation().ToString()));
		Enter(EStage::Boss2Cast, 25.f);
		break;
	}
	case EStage::Boss2Cast:
	{
		if (!PC || !Hero || !GS || !GM)
		{
			return;
		}
		ATrainBoss* Boss = Boss2Actor.Get();
		if (!Boss || !Boss->IsCastingSkill() || Boss->GetTelegraphRemaining() <= 0.f)
		{
			return;
		}
		Check(!Boss->GetTelegraphSkillIdString().IsEmpty() && Boss->GetTelegraphTotal() > 0.f, FString::Printf(TEXT("Boss_2：招数预警中（%s / %.2fs）"), *Boss->GetTelegraphSkillIdString(), Boss->GetTelegraphTotal()));
		Check(GS->GetBossTelegraphRemaining() > 0.f && !GS->GetBossTelegraphText().IsEmpty() && !GS->BossTelegraphSkillId.IsEmpty(), TEXT("Boss_2：GS 预警同步"));
		Boss->ApplyToughnessDamage(700.f, 700.f, TEXT("S4Unit"));
		Check(Boss->IsBroken() && FMath::IsNearlyEqual(Boss->GetToughnessValue(), 0.f, 0.01f) && FMath::IsNearlyEqual(GS->GetBossToughness(), 0.f, 0.01f), TEXT("Boss_2：破韧归零并同步"));
		Check(!Boss->IsCastingSkill() && FMath::IsNearlyEqual(Boss->GetTelegraphRemaining(), 0.f, 0.001f) && GS->GetBossTelegraphRemaining() <= 0.f, TEXT("Boss_2：破韧打断招式/预警清空"));
		Check(Boss->GetWeakRemaining() > 4.5f && GS->GetBossWeakRemaining() > 4.5f, TEXT("Boss_2：虚弱约 5s"));
		Check(FMath::IsNearlyEqual(Boss->GetBreakDamageBonus(), 0.20f, 0.001f), TEXT("Boss_2：虚弱承伤 +20%"));
		Boss2BreakLoc = Boss->GetActorLocation();
		bBreakCastDetected = false;
		bBreakMovedDetected = false;
		Enter(EStage::KillBoss2, 6.f);
		break;
	}
	case EStage::KillBoss2:
	{
		if (!PC || !Hero || !GS || !GM)
		{
			return;
		}
		ATrainBoss* Boss = Boss2Actor.Get();
		if (!Boss)
		{
			return;
		}
		if (StageElapsed < 1.2)
		{
			if (Boss->IsCastingSkill())
			{
				bBreakCastDetected = true;
			}
			if (FVector::Dist2D(Boss->GetActorLocation(), Boss2BreakLoc) > 60.f)
			{
				bBreakMovedDetected = true;
			}
			return;
		}
		Check(!bBreakCastDetected && !bBreakMovedDetected, TEXT("Boss_2 虚弱期：不选招/不移动"));
		Check(Boss->IsBroken(), TEXT("Boss_2 虚弱期：1.2s 后仍在虚弱"));
		UTrainCombatLibrary::ApplyDamage(Hero->GetTrainASC(), Boss->GetTrainASC(), 100000.f, TrainGameplayTags::Damage_Hero_Q);
		Check(Boss->IsDead(), TEXT("Boss_2：血量归零死亡"));
		Enter(EStage::WaitCleared, 12.f);
		break;
	}
	case EStage::WaitCleared:
	{
		if (!PC || !Hero || !GS || !GM)
		{
			return;
		}
		if (!GS->IsDungeonCleared())
		{
			return;
		}
		ClearedTimeRemaining = GS->GetDungeonTimeRemaining();
		Check(GS->IsChestAvailable() && GS->IsExitAvailable(), TEXT("通关：共享宝箱与出口开启"));
		Check(FVector::Dist2D(GS->GetDungeonChestLocation(), FVector(0.f, 2100.f, 100.f)) < 5.f && FVector::Dist2D(GS->GetDungeonExitLocation(), FVector(550.f, 2100.f, 100.f)) < 5.f,
			FString::Printf(TEXT("通关：宝箱 (0,2100,100) / 出口 (550,2100,100)（实际 %s / %s）"), *GS->GetDungeonChestLocation().ToString(), *GS->GetDungeonExitLocation().ToString()));
		int32 ChestCount = 0;
		int32 ExitCount = 0;
		for (TActorIterator<ATrainDungeonChest> It(W); It; ++It)
		{
			++ChestCount;
		}
		for (TActorIterator<ATrainDungeonExit> It(W); It; ++It)
		{
			++ExitCount;
		}
		Check(ChestCount == 1 && ExitCount == 1, FString::Printf(TEXT("通关：宝箱/出口 Actor 各 1（实际 %d / %d）"), ChestCount, ExitCount));
		Check(CountAliveEnemies(W) == 0, FString::Printf(TEXT("通关：清空敌人/投射物（存活敌人 %d）"), CountAliveEnemies(W)));
		Check(!GS->IsBossActive() && FMath::IsNearlyEqual(GS->GetBossHealth(), 0.f, 0.01f), TEXT("通关：Boss 状态清空"));
		Check(GS->GetDungeonCheckpoint() == 2, TEXT("通关：检查点保持 2"));
		Enter(EStage::ChestTests, 8.f);
		break;
	}
	case EStage::ChestTests:
	{
		if (StageElapsed < 0.6 || !PC || !Hero || !GS || !GM || !Session || !Prof)
		{
			return;
		}
		Check(FMath::IsNearlyEqual(GS->GetDungeonTimeRemaining(), ClearedTimeRemaining, 0.05f), FString::Printf(TEXT("通关：0.6s 后倒计时冻结（%.2f → %.2f）"), ClearedTimeRemaining, GS->GetDungeonTimeRemaining()));
		Check(!GM->RequestOpenChest(PC), TEXT("宝箱：远离宝箱（>300）开箱被拒绝"));
		Check(Prof->GetData().DungeonKeys == KeysBeforeChest && Prof->GetData().Bag.Num() == BagBeforeChest, TEXT("宝箱：拒绝时未改档案"));
		Hero->SetActorLocation(FVector(GS->GetDungeonChestLocation().X, GS->GetDungeonChestLocation().Y, 100.f), false, nullptr, ETeleportType::TeleportPhysics);
		SendKey(EKeys::F, true);
		SendKey(EKeys::F, false);
		Enter(EStage::WaitChestResult, 8.f);
		break;
	}
	case EStage::WaitChestResult:
	{
		if (!PC || !Hero || !GS || !GM || !Session || !Prof)
		{
			return;
		}
		if (!GS->IsChestOpenedBy(ProfileId) && StageElapsed < 3.0)
		{
			return;
		}
		Check(GS->IsChestOpenedBy(ProfileId), TEXT("宝箱：靠近宝箱按 F 开启成功（GS 记录已开启）"));
		const FTrainProfileData& After = Prof->GetData();
		KeysAfterChest = After.DungeonKeys;
		BagAfterChest = After.Bag.Num();
		ProcAfterChest = After.ProcessedRewardIds.Num();
		MailAfterChest = After.Mailbox.Num();
		Check(KeysAfterChest == KeysBeforeChest - 1, FString::Printf(TEXT("宝箱：消耗 1 把钥匙（%d → %d）"), KeysBeforeChest, KeysAfterChest));
		Check(BagAfterChest == BagBeforeChest + 3, FString::Printf(TEXT("宝箱：背包新增 2 件装备 + 1 颗宝石（%d → %d）"), BagBeforeChest, BagAfterChest));
		int32 NewGlory = 0;
		int32 NewEquipment = 0;
		int32 NewGem = 0;
		for (int32 i = BagBeforeChest; i < After.Bag.Num(); ++i)
		{
			const FTrainProfileItem& It = After.Bag[i];
			if (It.IsKind(TEXT("Equipment")))
			{
				++NewEquipment;
				NewGlory = It.GloryLevel;
			}
			else if (It.IsKind(TEXT("Gem")))
			{
				++NewGem;
			}
		}
		Check(NewEquipment == 2 && NewGem == 1 && (NewGlory == 22 || NewGlory == 24), FString::Printf(TEXT("宝箱：2 件随机套装装备按最高荣耀装等 20 生成 +2/+4（装备=%d 宝石=%d 装等=%d）"), NewEquipment, NewGem, NewGlory));
		int32 ProcAfterChestNoWorldKill = 0;
		for (const FString& Id : After.ProcessedRewardIds)
		{
			if (!Id.StartsWith(TEXT("WorldKill:")))
			{
				++ProcAfterChestNoWorldKill;
			}
		}
		Check(ProcAfterChestNoWorldKill == ProcBeforeChest + 1, FString::Printf(TEXT("宝箱：已处理奖励 +1（%d → %d，不含 S6 大世界击杀事件）"), ProcBeforeChest, ProcAfterChestNoWorldKill));
		Check(Session->GetBannerText().Contains(TEXT("荣耀装等")), FString::Printf(TEXT("宝箱：结果横幅可读（%s）"), *Session->GetBannerText()));
		const int32 BagSnapshot = After.Bag.Num();
		const int32 KeysSnapshot = After.DungeonKeys;
		const int32 ProcSnapshot = After.ProcessedRewardIds.Num();
		Check(!GM->RequestOpenChest(PC), TEXT("宝箱：重复开启被拒绝"));
		Check(Prof->GetData().Bag.Num() == BagSnapshot && Prof->GetData().DungeonKeys == KeysSnapshot && Prof->GetData().ProcessedRewardIds.Num() == ProcSnapshot,
			TEXT("宝箱：重复开启不扣钥匙/不重复奖励"));
		FTrainProfileData Reloaded;
		FString LoadErr;
		const bool bReloaded = Prof->LoadProfileById(ProfileId, Reloaded, LoadErr);
		Check(bReloaded && Reloaded.DungeonKeys == KeysSnapshot && Reloaded.Bag.Num() == BagSnapshot && Reloaded.ProcessedRewardIds.Num() == ProcSnapshot,
			FString::Printf(TEXT("宝箱：落盘一致（读回失败=%s，钥匙=%d 背包=%d 已处理=%d）"), *LoadErr, Reloaded.DungeonKeys, Reloaded.Bag.Num(), Reloaded.ProcessedRewardIds.Num()));
		Check(GS->IsExitAvailable(), TEXT("出口：仍可用"));
		Enter(EStage::ExitTests, 8.f);
		break;
	}
	case EStage::ExitTests:
	{
		if (!PC || !Hero || !GS || !GM || !Session)
		{
			return;
		}
		GM->RequestExitOrAbandon(PC);
		Check(!Session->IsConfirmModalOpen(), TEXT("出口：远离出口（>300）按 F 不弹确认框"));
		Hero->SetActorLocation(FVector(GS->GetDungeonExitLocation().X, GS->GetDungeonExitLocation().Y, 100.f), false, nullptr, ETeleportType::TeleportPhysics);
		SendKey(EKeys::F, true);
		SendKey(EKeys::F, false);
		Enter(EStage::WaitExitModal, 6.f);
		break;
	}
	case EStage::WaitExitModal:
	{
		if (!PC || !Hero || !GS || !GM || !Session)
		{
			return;
		}
		if (!Session->IsConfirmModalOpen() && StageElapsed < 3.0)
		{
			return;
		}
		Check(Session->IsConfirmModalOpen(), TEXT("出口：出口处按 F 弹出确认框"));
		Check(Session->GetConfirmModalTitle().Contains(TEXT("退出")) && !Session->GetConfirmModalMessage().IsEmpty(), FString::Printf(TEXT("出口：确认框文案（%s / %s）"), *Session->GetConfirmModalTitle(), *Session->GetConfirmModalMessage()));
		Session->ConfirmModalAccept();
		Enter(EStage::WaitWorldBack, 35.f);
		break;
	}
	case EStage::WaitWorldBack:
	{
		if (!PC || !Hero || !GS || !GM || !Session || !Prof)
		{
			return;
		}
		if (GS->IsInDungeon() || GM->IsDungeonWorld() || W->GetMapName().Contains(TEXT("L_CombatDungeon")) || StageElapsed < 0.8 || Hero->IsDead())
		{
			return;
		}
		Check(W->GetMapName().Contains(TEXT("L_CombatGym")), FString::Printf(TEXT("退出：返回大世界 L_CombatGym（%s）"), *W->GetMapName()));
		Check(!GS->IsInDungeon() && !GM->IsDungeonWorld(), TEXT("退出：副本状态清空"));
		Check(!GS->IsDungeonCleared() && !GS->IsChestAvailable() && !GS->IsExitAvailable(), TEXT("退出：通关/宝箱/出口状态清空"));
		Check(FVector::Dist2D(Hero->GetActorLocation(), FVector(-350.f, 500.f, 100.f)) < 260.f, FString::Printf(TEXT("退出：英雄回到房主大世界副本入口附近（位置 %s）"), *Hero->GetActorLocation().ToString()));
		Check(!Hero->IsDead() && !Hero->IsDowned(), TEXT("退出：英雄存活非倒地"));
		Check(Prof->GetData().DungeonKeys == KeysAfterChest && Prof->GetData().Bag.Num() == BagAfterChest && Prof->GetData().ProcessedRewardIds.Num() == ProcAfterChest,
			FString::Printf(TEXT("退出：钥匙 %d / 背包 %d / 已处理 %d 保持通关后状态"), Prof->GetData().DungeonKeys, Prof->GetData().Bag.Num(), Prof->GetData().ProcessedRewardIds.Num()));
		Check(!Session->IsConfirmModalOpen(), TEXT("退出：确认框已关闭"));
		Check(!Session->IsDungeonWorld(), TEXT("退出：Session.IsDungeonWorld=false"));
		Check(CountAliveMobs(W) == 3, FString::Printf(TEXT("退出：大世界小怪重新生成 3 只（实际 %d）"), CountAliveMobs(W)));
		Enter(EStage::AbandonEnter, 10.f);
		break;
	}
	case EStage::AbandonEnter:
	{
		if (StageElapsed < 0.5 || !PC || !Hero || !GM || !Prof)
		{
			return;
		}
		Hero->SetActorLocation(FVector(-350.f, 500.f, 100.f), false, nullptr, ETeleportType::TeleportPhysics);
		SendKey(EKeys::G, true);
		SendKey(EKeys::G, false);
		Enter(EStage::WaitAbandonDungeon, 45.f);
		break;
	}
	case EStage::WaitAbandonDungeon:
	{
		if (!PC || !Hero || !GS || !GM || !Session || !Prof)
		{
			return;
		}
		if (!GS->IsInDungeon() || StageElapsed < 1.0)
		{
			return;
		}
		AbandonKeysBefore = Prof->GetData().DungeonKeys;
		AbandonBagBefore = Prof->GetData().Bag.Num();
		AbandonProcBefore = Prof->GetData().ProcessedRewardIds.Num();
		AbandonMailBefore = Prof->GetData().Mailbox.Num();
		Check(!GS->IsDungeonCleared() && !GS->IsChestAvailable() && !GS->IsExitAvailable(), TEXT("放弃：二次进本未通关/无宝箱/无出口"));
		Check(AbandonKeysBefore == KeysAfterChest && AbandonBagBefore == BagAfterChest, TEXT("放弃：二次进本不扣钥匙/不改背包"));
		Check(Hero->IsAlive() && !Hero->IsDowned(), TEXT("放弃：二次进本英雄存活"));
		GM->RequestExitOrAbandon(PC);
		Check(Session->IsConfirmModalOpen() && Session->GetConfirmModalTitle().Contains(TEXT("放弃")), FString::Printf(TEXT("放弃：弹出放弃确认框（%s）"), *Session->GetConfirmModalTitle()));
		Session->ConfirmModalCancel();
		Check(!Session->IsConfirmModalOpen() && GS->IsInDungeon(), TEXT("放弃：取消确认后仍在副本内且确认框关闭"));
		GM->RequestExitOrAbandon(PC);
		Check(Session->IsConfirmModalOpen(), TEXT("放弃：再次打开确认框"));
		Session->ConfirmModalAccept();
		Enter(EStage::WaitAbandonWorld, 35.f);
		break;
	}
	case EStage::WaitAbandonWorld:
	{
		if (!PC || !Hero || !GS || !GM || !Session || !Prof)
		{
			return;
		}
		if (GS->IsInDungeon() || GM->IsDungeonWorld() || W->GetMapName().Contains(TEXT("L_CombatDungeon")) || StageElapsed < 0.8 || Hero->IsDead())
		{
			return;
		}
		Check(W->GetMapName().Contains(TEXT("L_CombatGym")) && !GM->IsDungeonWorld(), TEXT("放弃：返回大世界 L_CombatGym"));
		Check(Prof->GetData().DungeonKeys == AbandonKeysBefore && Prof->GetData().Bag.Num() == AbandonBagBefore
			&& Prof->GetData().ProcessedRewardIds.Num() == AbandonProcBefore && Prof->GetData().Mailbox.Num() == AbandonMailBefore,
			FString::Printf(TEXT("放弃：不改档案（钥匙 %d / 背包 %d / 已处理 %d / 邮件 %d）"), Prof->GetData().DungeonKeys, Prof->GetData().Bag.Num(), Prof->GetData().ProcessedRewardIds.Num(), Prof->GetData().Mailbox.Num()));
		Check(FVector::Dist2D(Hero->GetActorLocation(), FVector(-350.f, 500.f, 100.f)) < 260.f, FString::Printf(TEXT("放弃：英雄回到入口附近（位置 %s）"), *Hero->GetActorLocation().ToString()));
		Check(Hero->IsAlive() && !Hero->IsDowned(), TEXT("放弃：英雄存活非倒地"));
		Check(!GS->IsInDungeon() && !GS->IsDungeonCleared() && !GS->IsChestAvailable() && !GS->IsExitAvailable(), TEXT("放弃：副本状态清空"));
		Check(CountAliveMobs(W) == 3, FString::Printf(TEXT("放弃：大世界小怪重新生成 3 只（实际 %d）"), CountAliveMobs(W)));
		Check(!Session->IsConfirmModalOpen(), TEXT("放弃：确认框已关闭"));
		Enter(EStage::WipeReenter, 10.f);
		break;
	}
	case EStage::WipeReenter:
	{
		if (!PC || !Hero || !GS || !GM || !Prof || StageElapsed < 0.8)
		{
			return;
		}
		Hero->SetActorLocation(FVector(-350.f, 500.f, 100.f), false, nullptr, ETeleportType::TeleportPhysics);
		GM->RequestSetRole(PC, FName(TEXT("Assault")));
		Check(!Hero->IsDead() && !Hero->IsDowned() && !GS->IsInDungeon(), TEXT("团灭：第三次进本前在大世界存活"));
		const bool bStarted = GM->RequestStartDungeon(PC, true);
		Check(bStarted, TEXT("团灭：第三次单人进本请求成功"));
		Enter(EStage::WaitWipeDungeon, 45.f);
		break;
	}
	case EStage::WaitWipeDungeon:
	{
		if (!PC || !Hero || !GS || !GM || !W || !Session)
		{
			return;
		}
		if (!(GS->IsInDungeon() && GM->IsDungeonWorld() && W->GetMapName().Contains(TEXT("L_CombatDungeon"))))
		{
			return;
		}
		if (CountAliveEnemies(W) < 4)
		{
			return;
		}
		Check(CountAliveEnemies(W) == 4, FString::Printf(TEXT("团灭：第三次进本第 1 波刷出 4 只小怪（实际 %d）"), CountAliveEnemies(W)));
		ATrainBaseEnemy* Enemy = nullptr;
		for (TActorIterator<ATrainBaseEnemy> It(W); It; ++It)
		{
			Enemy = *It;
			break;
		}
		if (!Enemy || !Hero->GetTrainASC())
		{
			return;
		}
		WipeTimeBefore = GS->GetDungeonTimeRemaining();
		UTrainCombatLibrary::ApplyDamage(Enemy->GetTrainASC(), Hero->GetTrainASC(), 100000.f, TrainGameplayTags::Damage_Enemy_Basic);
		Enter(EStage::WaitWipeRestore, 15.f);
		break;
	}
	case EStage::WaitWipeRestore:
	{
		if (!PC || !Hero || !GS || !GM || !W || !Prof)
		{
			return;
		}
		if (!GS->IsInDungeon() || GS->IsDungeonCleared())
		{
			return;
		}
		bool bWipeLogged = false;
		for (const FTrainLogEntry& Entry : GS->LogEntries)
		{
			if (Entry.Text.Contains(TEXT("团灭：全队真人同时倒地")))
			{
				bWipeLogged = true;
				break;
			}
		}
		if (!bWipeLogged || Hero->IsDowned() || Hero->IsDead())
		{
			return;
		}
		if (!(GS->GetDungeonCheckpoint() == 0 && GS->GetDungeonRevivesRemaining() == 5 && GS->GetDungeonWave() == 1
			&& GS->GetDungeonTimeRemaining() > WipeTimeBefore))
		{
			return;
		}
		const FVector CheckpointLoc = FVector(0.f, -300.f, 100.f);
		const float Health = Hero->GetVitalAttributeSet() ? Hero->GetVitalAttributeSet()->GetHealth() : 0.f;
		Check(true, TEXT("团灭：全员倒地触发团灭并写日志（团灭：全队真人同时倒地，回到最近检查点）"));
		Check(GS->GetDungeonCheckpoint() == 0, FString::Printf(TEXT("团灭：回到最近检查点 0（检查点 %d）"), GS->GetDungeonCheckpoint()));
		Check(GS->GetDungeonRevivesRemaining() == 5 && GS->GetDungeonRevivesMax() == 5, FString::Printf(TEXT("团灭：队伍复活次数重置 5/5（实际 %d/%d）"), GS->GetDungeonRevivesRemaining(), GS->GetDungeonRevivesMax()));
		Check(Hero->IsAlive() && !Hero->IsDowned(), TEXT("团灭：英雄满状态存活非倒地"));
		Check(FMath::IsNearlyEqual(Health, 1000.f, 1.f), FString::Printf(TEXT("团灭：英雄满血 1000（实际 %.1f）"), Health));
		Check(FVector::Dist2D(Hero->GetActorLocation(), CheckpointLoc) < 180.f, FString::Printf(TEXT("团灭：英雄回到检查点 0 附近（位置 %s）"), *Hero->GetActorLocation().ToString()));
		Check(GS->GetDungeonTimeRemaining() > WipeTimeBefore && GS->GetDungeonTimeRemaining() <= 900.f, FString::Printf(TEXT("团灭：副本计时重置（%.2f → %.2f，时限 %.0f）"), WipeTimeBefore, GS->GetDungeonTimeRemaining(), GS->GetDungeonTimeLimit()));
		Enter(EStage::WaitWipeRespawn, 20.f);
		break;
	}
	case EStage::WaitWipeRespawn:
	{
		if (!PC || !Hero || !GS || !GM || !W)
		{
			return;
		}
		if (!GS->IsInDungeon() || GS->GetDungeonWave() != 1 || CountAliveEnemies(W) < 4)
		{
			return;
		}
		Check(CountAliveEnemies(W) == 4, FString::Printf(TEXT("团灭：第 1 波重打并重新刷出 4 只小怪（实际 %d）"), CountAliveEnemies(W)));
		Check(GS->GetDungeonCheckpoint() == 0, TEXT("团灭：重打波次期间检查点保持 0"));
		GS->DungeonTimeRemaining = 0.05f;
		Enter(EStage::WaitWipeTimeoutRestore, 15.f);
		break;
	}
	case EStage::WaitWipeTimeoutRestore:
	{
		if (!PC || !Hero || !GS || !GM || !W || !Prof)
		{
			return;
		}
		if (!GS->IsInDungeon() || GS->IsDungeonCleared())
		{
			return;
		}
		bool bTimeoutLogged = false;
		for (const FTrainLogEntry& Entry : GS->LogEntries)
		{
			if (Entry.Text.Contains(TEXT("团灭：副本计时超时")))
			{
				bTimeoutLogged = true;
				break;
			}
		}
		if (!bTimeoutLogged || Hero->IsDowned() || Hero->IsDead())
		{
			return;
		}
		if (!(GS->GetDungeonCheckpoint() == 0 && GS->GetDungeonRevivesRemaining() == 5 && GS->GetDungeonTimeRemaining() > 800.f))
		{
			return;
		}
		const FVector CheckpointLoc = FVector(0.f, -300.f, 100.f);
		const float Health = Hero->GetVitalAttributeSet() ? Hero->GetVitalAttributeSet()->GetHealth() : 0.f;
		Check(true, TEXT("超时：副本计时归零触发团灭并写日志（团灭：副本计时超时，回到最近检查点）"));
		Check(GS->GetDungeonCheckpoint() == 0, FString::Printf(TEXT("超时：回到最近检查点 0（检查点 %d）"), GS->GetDungeonCheckpoint()));
		Check(GS->GetDungeonRevivesRemaining() == 5, FString::Printf(TEXT("超时：队伍复活次数重置 5/5（实际 %d）"), GS->GetDungeonRevivesRemaining()));
		Check(Hero->IsAlive() && !Hero->IsDowned(), TEXT("超时：英雄满状态存活非倒地"));
		Check(FMath::IsNearlyEqual(Health, 1000.f, 1.f), FString::Printf(TEXT("超时：英雄满血 1000（实际 %.1f）"), Health));
		Check(FVector::Dist2D(Hero->GetActorLocation(), CheckpointLoc) < 180.f, FString::Printf(TEXT("超时：英雄回到检查点 0 附近（位置 %s）"), *Hero->GetActorLocation().ToString()));
		Check(GS->GetDungeonTimeRemaining() > 800.f && GS->GetDungeonTimeRemaining() <= 900.f, FString::Printf(TEXT("超时：副本计时重置（%.2f，时限 %.0f）"), GS->GetDungeonTimeRemaining(), GS->GetDungeonTimeLimit()));
		Enter(EStage::WaitWipeTimeoutRespawn, 20.f);
		break;
	}
	case EStage::WaitWipeTimeoutRespawn:
	{
		if (!PC || !Hero || !GS || !GM || !W)
		{
			return;
		}
		if (!GS->IsInDungeon() || GS->GetDungeonWave() != 1 || CountAliveEnemies(W) < 4)
		{
			return;
		}
		Check(CountAliveEnemies(W) == 4, FString::Printf(TEXT("超时：第 1 波重打并重新刷出 4 只小怪（实际 %d）"), CountAliveEnemies(W)));
		Check(GS->GetDungeonCheckpoint() == 0, TEXT("超时：重打波次期间检查点保持 0"));
		Enter(EStage::Done, 5.f);
		Finish();
		break;
	}
	default:
		return;
	}
}
