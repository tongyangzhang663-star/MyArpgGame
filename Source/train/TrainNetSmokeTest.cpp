#include "TrainNetSmokeTest.h"
#include "TrainBaseHero.h"
#include "TrainBaseEnemy.h"
#include "TrainDummy.h"
#include "TrainGameState.h"
#include "TrainAttributeSet.h"
#include "TrainCombatConfig.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GenericPlatform/GenericPlatformMisc.h"

// ============================================================================
// ATrainNetSmokeTestGameMode（服务器）
// ============================================================================

ATrainNetSmokeTestGameMode::ATrainNetSmokeTestGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
}

float ATrainNetSmokeTestGameMode::Now() const
{
	return GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
}

void ATrainNetSmokeTestGameMode::Enter(EStage NewStage, float TimeoutSeconds)
{
	Stage = NewStage;
	StageStartTime = Now();
	StageTimeout = TimeoutSeconds;
}

void ATrainNetSmokeTestGameMode::Check(bool bCondition, const FString& What)
{
	if (bCondition)
	{
		++PassCount;
		UE_LOG(LogTemp, Display, TEXT("[NetSmoke] Server OK: %s"), *What);
	}
	else
	{
		++FailCount;
		UE_LOG(LogTemp, Error, TEXT("[NetSmoke] Server FAIL: %s"), *What);
	}
}

void ATrainNetSmokeTestGameMode::Finish(bool bPass, const FString& Reason)
{
	if (bFinished)
	{
		return;
	}
	bFinished = true;
	Stage = EStage::Done;
	bPassed = bPass && FailCount == 0 && PassCount > 0;
	UE_LOG(LogTemp, Display, TEXT("[NetSmoke] SERVER RESULT: %s (pass=%d fail=%d) %s"),
		bPassed ? TEXT("PASS") : TEXT("FAIL"), PassCount, FailCount, *Reason);
	// 先别退出：客户端收到结果后仍需约 0.8s 自行退出；服务器先断开连接会让客户端回到默认地图并挂住。
	ExitAtTime = Now() + 3.f;
}

void ATrainNetSmokeTestGameMode::RequestExit()
{
	if (bExitRequested)
	{
		return;
	}
	bExitRequested = true;
	UE_LOG(LogTemp, Display, TEXT("[NetSmoke] Server: requesting exit, code=%d"), bPassed ? 0 : 1);
	FPlatformMisc::RequestExitWithStatus(false, bPassed ? 0 : 1);
}

bool ATrainNetSmokeTestGameMode::HasLog(const FString& Needle) const
{
	if (const ATrainGameState* GS = GetWorld() ? GetWorld()->GetGameState<ATrainGameState>() : nullptr)
	{
		for (const FTrainLogEntry& Entry : GS->LogEntries)
		{
			if (Entry.Text.Contains(Needle))
			{
				return true;
			}
		}
	}
	return false;
}

APlayerController* ATrainNetSmokeTestGameMode::FindRemotePC() const
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		if (PC && !PC->IsLocalController() && Cast<ATrainBaseHero>(PC->GetPawn()))
		{
			return PC;
		}
	}
	return nullptr;
}

void ATrainNetSmokeTestGameMode::NotifyClientFinished(bool bOk)
{
	bClientFinished = true;
	bClientOk = bOk;
	UE_LOG(LogTemp, Display, TEXT("[NetSmoke] Server: client reported finish, ok=%s"), bOk ? TEXT("true") : TEXT("false"));
}

void ATrainNetSmokeTestGameMode::StartPlay()
{
	Super::StartPlay();
	TestStartTime = Now();
	Enter(EStage::WaitForRemoteHero, 60.f);
	UE_LOG(LogTemp, Display, TEXT("[NetSmoke] Server: StartPlay, waiting for remote client hero"));
}

void ATrainNetSmokeTestGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (bFinished)
	{
		if (Now() >= ExitAtTime)
		{
			RequestExit();
		}
		return;
	}

	if (Now() - TestStartTime > 150.f)
	{
		Check(false, TEXT("服务器总超时 150 s"));
		Finish(false, TEXT("服务器总超时"));
		return;
	}

	if (Stage != EStage::Done && Now() - StageStartTime > StageTimeout)
	{
		Check(false, FString::Printf(TEXT("服务器阶段 %d 超时（%.1f s）"), static_cast<int32>(Stage), StageTimeout));
		Finish(false, TEXT("服务器阶段超时"));
		return;
	}

	switch (Stage)
	{
	case EStage::WaitForRemoteHero:
	{
		if (!Dummy)
		{
			if (ATrainGameState* GS = GetWorld()->GetGameState<ATrainGameState>())
			{
				for (ATrainBaseEnemy* Enemy : GS->GetEnemies())
				{
					if (ATrainDummy* FoundDummy = Cast<ATrainDummy>(Enemy))
					{
						Dummy = FoundDummy;
						break;
					}
				}
			}
		}
		if (!RemoteHero)
		{
			if (APlayerController* RemotePC = FindRemotePC())
			{
				RemoteHero = Cast<ATrainBaseHero>(RemotePC->GetPawn());
				if (RemoteHero && Dummy)
				{
					// 生成归属远端客户端的复制监控者（客户端 -> 服务器 ServerFinish RPC 依赖 Owner）。
					FActorSpawnParameters SpawnParams;
					SpawnParams.Owner = RemotePC;
					SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
					GetWorld()->SpawnActor<ATrainNetSmokeTestMonitor>(
						ATrainNetSmokeTestMonitor::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, SpawnParams);

					// 传送到假人 X-350：普攻范围 4m 内、假人横扫范围 3m 外。攻击由客户端发起。
					RemoteHero->SetActorLocation(Dummy->GetActorLocation() + FVector(-350.f, 0.f, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
					TeleportTime = Now();
					UE_LOG(LogTemp, Display, TEXT("[NetSmoke] Server: remote hero %s found at %s, teleported to %s"),
						*RemoteHero->GetName(), *RemoteHero->GetActorLocation().ToString(), *(Dummy->GetActorLocation() + FVector(-350.f, 0.f, 0.f)).ToString());
					Enter(EStage::TeleportAndSettle, 15.f);
				}
			}
		}
		break;
	}
	case EStage::TeleportAndSettle:
	{
		// 等到服务器已锁定假人再做初检：客户端必须在收到锁敌目标后才会攻击，
		// 因此这一刻假人必为 10000 满血，避免“客户端已出手、服务器还没初检”的竞态。
		if (!bInitialChecksDone && RemoteHero && Dummy && RemoteHero->GetCurrentTarget() == Dummy)
		{
			bInitialChecksDone = true;
			const UTrainVitalAttributeSet* Set = RemoteHero ? RemoteHero->GetVitalAttributeSet() : nullptr;
			const UTrainHeroAttributeSet* HeroSet = RemoteHero ? RemoteHero->GetHeroAttributeSet() : nullptr;
			Check(RemoteHero != nullptr, TEXT("远端英雄有效"));
			Check(Dummy != nullptr, TEXT("服务器假人有效"));
			Check(Dummy && FMath::IsNearlyEqual(Dummy->GetHealthValue(), TrainCombatConfig::DummyMaxHealth, 0.5f), TEXT("传送后假人生命 10000"));
			Check(RemoteHero && RemoteHero->GetCurrentTarget() == Dummy, TEXT("远端英雄锁定假人"));
			Check(Set != nullptr, TEXT("远端英雄属性集有效"));
			if (Set)
			{
				Check(FMath::IsNearlyEqual(Set->GetHealth(), TrainCombatConfig::HeroMaxHealth, 0.5f), TEXT("传送后远端英雄生命 1000"));
				Check(FMath::IsNearlyEqual(HeroSet->GetStamina(), TrainCombatConfig::HeroMaxStamina, 0.5f), TEXT("传送后远端英雄耐力 100"));
			}
			Enter(EStage::WaitServerHit, 25.f);
		}
		break;
	}
	case EStage::WaitServerHit:
	{
		if (Dummy && Dummy->GetHealthValue() <= 9900.5f && HasLog(TEXT("普攻 命中 -100")))
		{
			const UTrainVitalAttributeSet* Set = RemoteHero ? RemoteHero->GetVitalAttributeSet() : nullptr;
			const UTrainHeroAttributeSet* HeroSet = RemoteHero ? RemoteHero->GetHeroAttributeSet() : nullptr;
			Check(FMath::IsNearlyEqual(Dummy->GetHealthValue(), TrainCombatConfig::DummyMaxHealth - TrainCombatConfig::BasicAttackDamage, 0.5f), TEXT("服务器假人生命 9900"));
			Check(HasLog(TEXT("普攻 命中 -100")), TEXT("服务器事件日志含 普攻 命中 -100"));
			Check(Set && FMath::IsNearlyEqual(Set->GetHealth(), TrainCombatConfig::HeroMaxHealth, 0.5f), TEXT("服务器远端英雄生命保持 1000"));
			Check(Set && FMath::IsNearlyEqual(HeroSet->GetStamina(), TrainCombatConfig::HeroMaxStamina, 0.5f), TEXT("服务器远端英雄耐力保持 100"));
			Check(RemoteHero && RemoteHero->GetCurrentTarget() == Dummy, TEXT("服务器攻击后仍锁定假人"));
			Enter(EStage::WaitQSkill, 20.f);
		}
		break;
	}
	case EStage::WaitQSkill:
	{
		if (Dummy && Dummy->GetHealthValue() <= TrainCombatConfig::DummyMaxHealth - TrainCombatConfig::BasicAttackDamage - TrainCombatConfig::QDamage + 0.5f
			&& HasLog(TEXT("技能一 命中 -250"))
			&& RemoteHero && RemoteHero->GetQCooldownRemaining() > 0.f)
		{
			const float QAfter = TrainCombatConfig::DummyMaxHealth - TrainCombatConfig::BasicAttackDamage - TrainCombatConfig::QDamage;
			const UTrainVitalAttributeSet* Set = RemoteHero ? RemoteHero->GetVitalAttributeSet() : nullptr;
			const UTrainHeroAttributeSet* HeroSet = RemoteHero ? RemoteHero->GetHeroAttributeSet() : nullptr;
			Check(FMath::IsNearlyEqual(Dummy->GetHealthValue(), QAfter, 0.5f), TEXT("服务器假人生命 9650"));
			Check(HasLog(TEXT("技能一 命中 -250")), TEXT("服务器事件日志含 技能一 命中 -250"));
			Check(RemoteHero && RemoteHero->GetQCooldownRemaining() > 0.f, TEXT("服务器 Q 冷却已开始"));
			Check(Set && FMath::IsNearlyEqual(Set->GetHealth(), TrainCombatConfig::HeroMaxHealth, 0.5f), TEXT("服务器 Q 后英雄生命保持 1000"));
			Check(Set && FMath::IsNearlyEqual(HeroSet->GetStamina(), TrainCombatConfig::HeroMaxStamina, 0.5f), TEXT("服务器 Q 后英雄耐力保持 100"));
			Check(RemoteHero && RemoteHero->GetCurrentTarget() == Dummy, TEXT("服务器 Q 后仍锁定假人"));

			// 传送进假人横扫范围（X-250：在普攻 4 m 内、假人横扫 3 m 内），让假人命中远端英雄。
			RemoteHero->SetActorLocation(Dummy->GetActorLocation() + FVector(-250.f, 0.f, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
			UE_LOG(LogTemp, Display, TEXT("[NetSmoke] Server: remote hero moved into dummy sweep range (%s)"), *RemoteHero->GetActorLocation().ToString());
			Enter(EStage::WaitDummyHit, 20.f);
		}
		break;
	}
	case EStage::WaitDummyHit:
	{
		if (RemoteHero && HasLog(TEXT("受击 -50")))
		{
			const UTrainVitalAttributeSet* Set = RemoteHero->GetVitalAttributeSet();
			const UTrainHeroAttributeSet* HeroSet = RemoteHero->GetHeroAttributeSet();
			Check(Set && FMath::IsNearlyEqual(Set->GetHealth(), TrainCombatConfig::HeroMaxHealth - TrainCombatConfig::DummyAttackDamage, 0.5f), TEXT("服务器假人横扫后英雄生命 950"));
			Check(HasLog(TEXT("受击 -50")), TEXT("服务器事件日志含 受击 -50"));
			Check(Set && FMath::IsNearlyEqual(HeroSet->GetStamina(), TrainCombatConfig::HeroMaxStamina, 0.5f), TEXT("服务器受击后耐力保持 100"));
			Check(Dummy && FMath::IsNearlyEqual(Dummy->GetHealthValue(), TrainCombatConfig::DummyMaxHealth - TrainCombatConfig::BasicAttackDamage - TrainCombatConfig::QDamage, 0.5f), TEXT("服务器受击后假人生命保持 9650"));
			Enter(EStage::WaitDodgeSuccess, 25.f);
		}
		break;
	}
	case EStage::WaitDodgeSuccess:
	{
		if (HasLog(TEXT("闪避成功")) && HasLog(TEXT("闪避攻击已触发")))
		{
			const UTrainVitalAttributeSet* Set = RemoteHero ? RemoteHero->GetVitalAttributeSet() : nullptr;
			const UTrainHeroAttributeSet* HeroSet = RemoteHero ? RemoteHero->GetHeroAttributeSet() : nullptr;
			Check(Set && FMath::IsNearlyEqual(Set->GetHealth(), TrainCombatConfig::HeroMaxHealth - TrainCombatConfig::DummyAttackDamage, 0.5f), TEXT("服务器闪避成功不掉血（生命保持 950）"));
			Check(Set && FMath::IsNearlyEqual(HeroSet->GetStamina(), TrainCombatConfig::HeroMaxStamina - TrainCombatConfig::DodgeStaminaCost, 1.5f), TEXT("服务器闪避后耐力约 75"));
			Check(RemoteHero && RemoteHero->GetDodgeAttackRemaining() > 0.f, TEXT("服务器闪避成功后进入闪避攻击状态"));
			Enter(EStage::WaitEnhancedHit, 20.f);
		}
		break;
	}
	case EStage::WaitEnhancedHit:
	{
		const float AfterDodgeAttack = TrainCombatConfig::DummyMaxHealth - TrainCombatConfig::BasicAttackDamage - TrainCombatConfig::QDamage - TrainCombatConfig::EnhancedAttackDamage;
		if (Dummy && Dummy->GetHealthValue() <= AfterDodgeAttack + 0.5f && HasLog(TEXT("闪避攻击 命中 -130"))
			&& RemoteHero && RemoteHero->GetDodgeAttackRemaining() <= 0.001f)
		{
			const UTrainVitalAttributeSet* Set = RemoteHero ? RemoteHero->GetVitalAttributeSet() : nullptr;
			const UTrainHeroAttributeSet* HeroSet = RemoteHero ? RemoteHero->GetHeroAttributeSet() : nullptr;
			Check(FMath::IsNearlyEqual(Dummy->GetHealthValue(), AfterDodgeAttack, 0.5f), TEXT("服务器闪避攻击后假人生命 9520"));
			Check(HasLog(TEXT("闪避攻击 命中 -130")), TEXT("服务器事件日志含 闪避攻击 命中 -130"));
			Check(HasLog(TEXT("闪避攻击状态结束")), TEXT("服务器事件日志含 闪避攻击状态结束"));
			Check(RemoteHero && RemoteHero->GetDodgeAttackRemaining() <= 0.001f, TEXT("服务器闪避攻击命中后状态立即结束"));
			Check(Set && FMath::IsNearlyEqual(Set->GetHealth(), TrainCombatConfig::HeroMaxHealth - TrainCombatConfig::DummyAttackDamage, 0.5f), TEXT("服务器闪避攻击后英雄生命保持 950"));
			Check(Set && FMath::IsNearlyEqual(HeroSet->GetStamina(), TrainCombatConfig::HeroMaxStamina - TrainCombatConfig::DodgeStaminaCost, 1.5f), TEXT("服务器闪避攻击后耐力约 75"));
			Enter(EStage::WaitClientFinished, 30.f);
		}
		break;
	}
	case EStage::WaitClientFinished:
	{
		if (bClientFinished)
		{
			Check(bClientOk, TEXT("客户端自检通过"));
			Finish(FailCount == 0 && PassCount > 0, TEXT("客户端回报完成"));
		}
		break;
	}
	default:
		break;
	}
}

// ============================================================================
// ATrainNetSmokeTestMonitor（复制到客户端的监控者）
// ============================================================================

ATrainNetSmokeTestMonitor::ATrainNetSmokeTestMonitor()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	bAlwaysRelevant = true;
	SetCanBeDamaged(false);
}

float ATrainNetSmokeTestMonitor::Now() const
{
	return GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
}

void ATrainNetSmokeTestMonitor::Enter(EClientStage NewStage, float TimeoutSeconds)
{
	Stage = NewStage;
	StageStartTime = Now();
	StageTimeout = TimeoutSeconds;
}

void ATrainNetSmokeTestMonitor::Check(bool bCondition, const FString& What)
{
	if (bCondition)
	{
		++PassCount;
		UE_LOG(LogTemp, Display, TEXT("[NetSmoke] Client OK: %s"), *What);
	}
	else
	{
		++FailCount;
		UE_LOG(LogTemp, Error, TEXT("[NetSmoke] Client FAIL: %s"), *What);
	}
}

bool ATrainNetSmokeTestMonitor::HasLog(const FString& Needle) const
{
	if (const ATrainGameState* GS = GetWorld() ? GetWorld()->GetGameState<ATrainGameState>() : nullptr)
	{
		for (const FTrainLogEntry& Entry : GS->LogEntries)
		{
			if (Entry.Text.Contains(Needle))
			{
				return true;
			}
		}
	}
	return false;
}

void ATrainNetSmokeTestMonitor::FindLocalHeroAndDummy()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	if (!Hero)
	{
		for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
		{
			APlayerController* PC = It->Get();
			if (PC && PC->IsLocalController())
			{
				if (ATrainBaseHero* H = Cast<ATrainBaseHero>(PC->GetPawn()))
				{
					Hero = H;
					break;
				}
			}
		}
	}
	if (!Dummy)
	{
		if (ATrainGameState* GS = World->GetGameState<ATrainGameState>())
		{
			for (ATrainBaseEnemy* Enemy : GS->GetEnemies())
			{
				if (ATrainDummy* FoundDummy = Cast<ATrainDummy>(Enemy))
				{
					Dummy = FoundDummy;
					break;
				}
			}
		}
	}
}

void ATrainNetSmokeTestMonitor::ServerFinish_Implementation(bool bOk)
{
	if (ATrainNetSmokeTestGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<ATrainNetSmokeTestGameMode>() : nullptr)
	{
		GM->NotifyClientFinished(bOk);
	}
}

void ATrainNetSmokeTestMonitor::FinishClient(bool bPass, const FString& Reason)
{
	if (bFinished)
	{
		return;
	}
	bFinished = true;
	const bool bOk = bPass && FailCount == 0 && PassCount > 0;
	UE_LOG(LogTemp, Display, TEXT("[NetSmoke] CLIENT RESULT: %s (pass=%d fail=%d) %s"),
		bOk ? TEXT("PASS") : TEXT("FAIL"), PassCount, FailCount, *Reason);
	ServerFinish(bOk);
	ExitAtTime = Now() + 0.8f;
	Stage = EClientStage::Finishing;
}

void ATrainNetSmokeTestMonitor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (HasAuthority())
	{
		return;
	}

	if (Stage == EClientStage::Finishing)
	{
		if (Now() >= ExitAtTime)
		{
			Stage = EClientStage::Done;
			FPlatformMisc::RequestExitWithStatus(false, (FailCount == 0 && PassCount > 0) ? 0 : 1);
		}
		return;
	}
	if (Stage == EClientStage::Done || bFinished)
	{
		return;
	}

	if (Now() - StageStartTime > StageTimeout)
	{
		Check(false, FString::Printf(TEXT("客户端阶段 %d 超时（%.1f s）"), static_cast<int32>(Stage), StageTimeout));
		FinishClient(false, TEXT("客户端阶段超时"));
		return;
	}

	switch (Stage)
	{
	case EClientStage::WaitReplicated:
	{
		FindLocalHeroAndDummy();
		if (Hero && Dummy)
		{
			UE_LOG(LogTemp, Display, TEXT("[NetSmoke] Client: local hero %s and dummy %s replicated"), *Hero->GetName(), *Dummy->GetName());
			Enter(EClientStage::WaitTargetLock, 25.f);
		}
		break;
	}
	case EClientStage::WaitTargetLock:
	{
		if (Hero && Dummy && Hero->GetCurrentTarget() == Dummy && Now() - StageStartTime >= 0.4f)
		{
			const UTrainVitalAttributeSet* Set = Hero->GetVitalAttributeSet();
			const UTrainHeroAttributeSet* HeroSet = Hero->GetHeroAttributeSet();
			Check(Hero != nullptr, TEXT("客户端本地英雄存在"));
			Check(Dummy != nullptr, TEXT("客户端收到复制的假人"));
			Check(Set != nullptr, TEXT("客户端英雄属性集有效"));
			Check(FMath::IsNearlyEqual(Dummy->GetMaxHealthValue(), TrainCombatConfig::DummyMaxHealth, 0.5f), TEXT("客户端假人最大生命 10000"));
			Check(FMath::IsNearlyEqual(Dummy->GetHealthValue(), TrainCombatConfig::DummyMaxHealth, 0.5f), TEXT("客户端假人生命 10000"));
			if (Set)
			{
				Check(FMath::IsNearlyEqual(Set->GetMaxHealth(), TrainCombatConfig::HeroMaxHealth, 0.5f), TEXT("客户端英雄最大生命 1000"));
				Check(FMath::IsNearlyEqual(Set->GetHealth(), TrainCombatConfig::HeroMaxHealth, 0.5f), TEXT("客户端英雄生命 1000"));
				Check(FMath::IsNearlyEqual(HeroSet->GetMaxStamina(), TrainCombatConfig::HeroMaxStamina, 0.5f), TEXT("客户端英雄最大耐力 100"));
				Check(FMath::IsNearlyEqual(HeroSet->GetStamina(), TrainCombatConfig::HeroMaxStamina, 0.5f), TEXT("客户端英雄耐力 100"));
			}
			Check(Hero->GetCurrentTarget() == Dummy, TEXT("客户端锁敌目标指向假人"));
			UE_LOG(LogTemp, Display, TEXT("[NetSmoke] Client: sending ServerTryBasicAttack"));
			Hero->ServerTryBasicAttack();
			Enter(EClientStage::WaitHitReplicated, 20.f);
		}
		break;
	}
	case EClientStage::WaitHitReplicated:
	{
		if (Dummy && Dummy->GetHealthValue() <= 9900.5f && HasLog(TEXT("普攻 命中 -100")))
		{
			const UTrainVitalAttributeSet* Set = Hero ? Hero->GetVitalAttributeSet() : nullptr;
			const UTrainHeroAttributeSet* HeroSet = Hero ? Hero->GetHeroAttributeSet() : nullptr;
			Check(FMath::IsNearlyEqual(Dummy->GetHealthValue(), TrainCombatConfig::DummyMaxHealth - TrainCombatConfig::BasicAttackDamage, 0.5f), TEXT("客户端假人生命 9900"));
			Check(HasLog(TEXT("普攻 命中 -100")), TEXT("客户端事件日志含 普攻 命中 -100"));
			Check(Set && FMath::IsNearlyEqual(Set->GetHealth(), TrainCombatConfig::HeroMaxHealth, 0.5f), TEXT("客户端英雄生命保持 1000"));
			Check(Set && FMath::IsNearlyEqual(HeroSet->GetStamina(), TrainCombatConfig::HeroMaxStamina, 0.5f), TEXT("客户端英雄耐力保持 100"));
			Check(Hero && Hero->GetCurrentTarget() == Dummy, TEXT("客户端攻击后仍锁定假人"));
			UE_LOG(LogTemp, Display, TEXT("[NetSmoke] Client: sending ServerTryQSkill"));
			Hero->ServerTryQSkill();
			Enter(EClientStage::WaitQSkillReplicated, 20.f);
		}
		break;
	}
	case EClientStage::WaitQSkillReplicated:
	{
		const float QAfter = TrainCombatConfig::DummyMaxHealth - TrainCombatConfig::BasicAttackDamage - TrainCombatConfig::QDamage;
		if (Dummy && Dummy->GetHealthValue() <= QAfter + 0.5f && HasLog(TEXT("技能一 命中 -250")) && Hero && Hero->GetQCooldownRemaining() > 0.f)
		{
			const UTrainVitalAttributeSet* Set = Hero->GetVitalAttributeSet();
			const UTrainHeroAttributeSet* HeroSet = Hero->GetHeroAttributeSet();
			Check(FMath::IsNearlyEqual(Dummy->GetHealthValue(), QAfter, 0.5f), TEXT("客户端假人生命 9650"));
			Check(HasLog(TEXT("技能一 命中 -250")), TEXT("客户端事件日志含 技能一 命中 -250"));
			Check(Hero->GetQCooldownRemaining() > 0.f && Hero->GetQCooldownRemaining() <= TrainCombatConfig::QCooldown + 0.1f, TEXT("客户端 Q 冷却剩余时间已复制（0~6s）"));
			Check(Set && FMath::IsNearlyEqual(Set->GetHealth(), TrainCombatConfig::HeroMaxHealth, 0.5f), TEXT("客户端 Q 后英雄生命保持 1000"));
			Check(Set && FMath::IsNearlyEqual(HeroSet->GetStamina(), TrainCombatConfig::HeroMaxStamina, 0.5f), TEXT("客户端 Q 后英雄耐力保持 100"));
			Check(Hero->GetCurrentTarget() == Dummy, TEXT("客户端 Q 后仍锁定假人"));
			Enter(EClientStage::WaitInRangeDummyHit, 25.f);
		}
		break;
	}
	case EClientStage::WaitInRangeDummyHit:
	{
		if (Hero && Dummy && HasLog(TEXT("受击 -50"))
			&& Hero->GetVitalAttributeSet()
			&& FMath::IsNearlyEqual(Hero->GetVitalAttributeSet()->GetHealth(), TrainCombatConfig::HeroMaxHealth - TrainCombatConfig::DummyAttackDamage, 0.5f))
		{
			const UTrainVitalAttributeSet* Set = Hero->GetVitalAttributeSet();
			const UTrainHeroAttributeSet* HeroSet = Hero->GetHeroAttributeSet();
			Check(FMath::IsNearlyEqual(Hero->GetVitalAttributeSet()->GetHealth(), TrainCombatConfig::HeroMaxHealth - TrainCombatConfig::DummyAttackDamage, 0.5f), TEXT("客户端假人横扫后英雄生命 950"));
			Check(HasLog(TEXT("受击 -50")), TEXT("客户端事件日志含 受击 -50"));
			Check(FMath::IsNearlyEqual(HeroSet->GetStamina(), TrainCombatConfig::HeroMaxStamina, 0.5f), TEXT("客户端受击后耐力保持 100"));
			Check(FMath::IsNearlyEqual(Dummy->GetHealthValue(), TrainCombatConfig::DummyMaxHealth - TrainCombatConfig::BasicAttackDamage - TrainCombatConfig::QDamage, 0.5f), TEXT("客户端受击后假人生命保持 9650"));
			Check(FMath::IsNearlyEqual(Dummy->GetMaxHealthValue(), TrainCombatConfig::DummyMaxHealth, 0.5f), TEXT("客户端假人血量上限不变"));
			Enter(EClientStage::WaitDodgeWindup, 25.f);
		}
		break;
	}
	case EClientStage::WaitDodgeWindup:
	{
		// 等到假人前摇尾声（剩余 <= 0.25s）再按闪避：服务器执行时无敌 0.3s 覆盖横扫结算点。
		if (Dummy && Dummy->IsWindingUp() && Dummy->GetWindupRemaining() > 0.f && Dummy->GetWindupRemaining() <= 0.25f)
		{
			UE_LOG(LogTemp, Display, TEXT("[NetSmoke] Client: dummy windup remaining %.2fs, sending ServerTryDodge"), Dummy->GetWindupRemaining());
			Hero->ServerTryDodge();
			Enter(EClientStage::WaitDodgeSuccess, 15.f);
		}
		break;
	}
	case EClientStage::WaitDodgeSuccess:
	{
		if (HasLog(TEXT("闪避成功")) && HasLog(TEXT("闪避攻击已触发"))
			&& Hero && Hero->GetVitalAttributeSet()
			&& Hero->GetHeroAttributeSet()->GetStamina() <= TrainCombatConfig::HeroMaxStamina - TrainCombatConfig::DodgeStaminaCost + 1.5f
			&& Hero->GetDodgeAttackRemaining() > 0.f
			&& Dummy && !Dummy->IsWindingUp())
		{
			const UTrainVitalAttributeSet* Set = Hero->GetVitalAttributeSet();
			const UTrainHeroAttributeSet* HeroSet = Hero->GetHeroAttributeSet();
			Check(HasLog(TEXT("闪避成功")), TEXT("客户端事件日志含 闪避成功"));
			Check(HasLog(TEXT("闪避攻击已触发")), TEXT("客户端事件日志含 闪避攻击已触发"));
			Check(FMath::IsNearlyEqual(Set->GetHealth(), TrainCombatConfig::HeroMaxHealth - TrainCombatConfig::DummyAttackDamage, 0.5f), TEXT("客户端闪避成功不掉血（生命保持 950）"));
			Check(FMath::IsNearlyEqual(HeroSet->GetStamina(), TrainCombatConfig::HeroMaxStamina - TrainCombatConfig::DodgeStaminaCost, 1.5f), TEXT("客户端闪避后耐力约 75"));
			Check(Hero->GetDodgeAttackRemaining() > 0.f, TEXT("客户端闪避攻击状态已复制"));
			Check(FMath::IsNearlyEqual(Dummy->GetHealthValue(), TrainCombatConfig::DummyMaxHealth - TrainCombatConfig::BasicAttackDamage - TrainCombatConfig::QDamage, 0.5f), TEXT("客户端闪避后假人生命保持 9650"));
			UE_LOG(LogTemp, Display, TEXT("[NetSmoke] Client: sending dodge-attack ServerTryBasicAttack"));
			Hero->ServerTryBasicAttack();
			Enter(EClientStage::WaitEnhancedHitReplicated, 20.f);
		}
		break;
	}
	case EClientStage::WaitEnhancedHitReplicated:
	{
		const float AfterDodgeAttack = TrainCombatConfig::DummyMaxHealth - TrainCombatConfig::BasicAttackDamage - TrainCombatConfig::QDamage - TrainCombatConfig::EnhancedAttackDamage;
		if (Dummy && Dummy->GetHealthValue() <= AfterDodgeAttack + 0.5f && HasLog(TEXT("闪避攻击 命中 -130"))
			&& Hero && Hero->GetDodgeAttackRemaining() <= 0.001f)
		{
			const UTrainVitalAttributeSet* Set = Hero ? Hero->GetVitalAttributeSet() : nullptr;
			const UTrainHeroAttributeSet* HeroSet = Hero ? Hero->GetHeroAttributeSet() : nullptr;
			Check(FMath::IsNearlyEqual(Dummy->GetHealthValue(), AfterDodgeAttack, 0.5f), TEXT("客户端闪避攻击后假人生命 9520"));
			Check(HasLog(TEXT("闪避攻击 命中 -130")), TEXT("客户端事件日志含 闪避攻击 命中 -130"));
			Check(HasLog(TEXT("闪避攻击状态结束")), TEXT("客户端事件日志含 闪避攻击状态结束"));
			Check(Hero && Hero->GetDodgeAttackRemaining() <= 0.001f, TEXT("客户端闪避攻击命中后状态立即结束"));
			Check(Set && FMath::IsNearlyEqual(Set->GetHealth(), TrainCombatConfig::HeroMaxHealth - TrainCombatConfig::DummyAttackDamage, 0.5f), TEXT("客户端闪避攻击后英雄生命保持 950"));
			Check(Set && FMath::IsNearlyEqual(HeroSet->GetStamina(), TrainCombatConfig::HeroMaxStamina - TrainCombatConfig::DodgeStaminaCost, 1.5f), TEXT("客户端闪避攻击后耐力约 75"));
			Check(Hero && Hero->GetCurrentTarget() == Dummy, TEXT("客户端闪避攻击后仍锁定假人"));
			FinishClient(FailCount == 0 && PassCount > 0, TEXT("完整核心循环复制完成"));
		}
		break;
	}
	default:
		break;
	}
}

// ============================================================================
// ATrainNetSmokeTestClientGameMode（客户端本地世界，随后 ClientTravel）
// ============================================================================

ATrainNetSmokeTestClientGameMode::ATrainNetSmokeTestClientGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
}

void ATrainNetSmokeTestClientGameMode::StartPlay()
{
	Super::StartPlay();
	StartTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
	bTravelRequested = false;
	UE_LOG(LogTemp, Display, TEXT("[NetSmoke] Client: local world started, will ClientTravel 127.0.0.1 in 2.0s"));
}

void ATrainNetSmokeTestClientGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (bTravelRequested)
	{
		return;
	}
	if (!GetWorld() || GetWorld()->GetTimeSeconds() - StartTime < 2.0f)
	{
		return;
	}
	bTravelRequested = true;
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		UE_LOG(LogTemp, Display, TEXT("[NetSmoke] Client: ClientTravel 127.0.0.1"));
		PC->ClientTravel(TEXT("127.0.0.1"), TRAVEL_Absolute);
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("[NetSmoke] Client: no first player controller for travel"));
	}
}
