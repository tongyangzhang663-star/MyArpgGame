#include "TrainSmokeTest.h"
#include "TrainBaseHero.h"
#include "TrainInputConfig.h"
#include "TrainDummy.h"
#include "TrainGameState.h"
#include "TrainAttributeSet.h"
#include "TrainPlayerController.h"
#include "TrainPlayerState.h"
#include "TrainProfile.h"
#include "TrainCombatConfig.h"
#include "AbilitySystemComponent.h"
#include "GenericPlatform/GenericPlatformMisc.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"

ATrainSmokeTestGameMode::ATrainSmokeTestGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
}

float ATrainSmokeTestGameMode::Now() const
{
	return GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
}

void ATrainSmokeTestGameMode::Enter(EStep NewStep, float TimeoutSeconds)
{
	Step = NewStep;
	StepStartTime = Now();
	StepTimeout = TimeoutSeconds;
}

bool ATrainSmokeTestGameMode::HasLog(const FString& Needle) const
{
	if (const ATrainGameState* GS = GetWorld() ? GetWorld()->GetGameState<ATrainGameState>() : nullptr)
	{
		for (const FTrainLogEntry& E : GS->LogEntries)
		{
			if (E.Text.Contains(Needle))
			{
				return true;
			}
		}
	}
	return false;
}

void ATrainSmokeTestGameMode::Check(bool bCondition, const FString& What)
{
	if (bCondition)
	{
		++PassCount;
		UE_LOG(LogTemp, Display, TEXT("[SmokeTest] OK: %s"), *What);
	}
	else
	{
		++FailCount;
		UE_LOG(LogTemp, Error, TEXT("[SmokeTest] FAIL: %s"), *What);
	}
}

void ATrainSmokeTestGameMode::Finish()
{
	if (bTestFinished)
	{
		return;
	}
	bTestFinished = true;
	Step = EStep::Done;
	const bool bOk = FailCount == 0 && PassCount > 0;
	UE_LOG(LogTemp, Display, TEXT("[SmokeTest] ===== RESULT: %s (pass=%d fail=%d) ====="), bOk ? TEXT("PASS") : TEXT("FAIL"), PassCount, FailCount);
	FPlatformMisc::RequestExitWithStatus(false, bOk ? 0 : 1);
}

void ATrainSmokeTestGameMode::TeleportHero(const FVector& Location)
{
	if (Hero)
	{
		Hero->SetActorLocation(Location, false, nullptr, ETeleportType::TeleportPhysics);
	}
}

void ATrainSmokeTestGameMode::StartPlay()
{
	Super::StartPlay();
	TestStartTime = Now();
	Step = EStep::Start;
	StepStartTime = TestStartTime;
	StepTimeout = 15.f;
	UE_LOG(LogTemp, Display, TEXT("[SmokeTest] StartPlay, game mode=%s"), *GetClass()->GetName());
}

void ATrainSmokeTestGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (bTestFinished)
	{
		return;
	}

	const float T = Now();
	if (T - TestStartTime > 180.f)
	{
		Check(false, TEXT("总超时 180 s"));
		Finish();
		return;
	}
	if (Step != EStep::Done && (T - StepStartTime) > StepTimeout)
	{
		Check(false, FString::Printf(TEXT("步骤 %d 超时（%.1f s）"), static_cast<int32>(Step), StepTimeout));
		Finish();
		return;
	}

	TickStep();
}

void ATrainSmokeTestGameMode::TickStep()
{
	switch (Step)
	{
	case EStep::Start:
	{
		if (!Hero)
		{
			if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
			{
				Hero = Cast<ATrainBaseHero>(PC->GetPawn());
			}
			if (!Hero)
			{
				return;
			}
		}
		if (!Dummy)
		{
			for (TActorIterator<ATrainDummy> It(GetWorld()); It; ++It)
			{
				Dummy = *It;
				break;
			}
			if (!Dummy)
			{
				return;
			}
		}
		ATrainGameState* GS = GetWorld()->GetGameState<ATrainGameState>();
		const UTrainVitalAttributeSet* Attr = Hero->GetVitalAttributeSet();
		const UTrainHeroAttributeSet* HeroSet = Hero->GetHeroAttributeSet();
		if (!GS || !Attr || !HeroSet)
		{
			return;
		}
		if (Hero->GetCurrentTarget() != Dummy)
		{
			return; // 等待下一次 TickServer 完成自动锁定
		}

		InitialHeroLocation = Hero->GetActorLocation();

		// S5 3.7 回归适配：旧数值断言对应“未养成默认状态”，清空 S5 新增的初始铭文并刷新英雄快照
		// （攻击力回到 100、暴击率 0），不改变原玩法与数值断言。
		if (ATrainPlayerController* SmokePC = Cast<ATrainPlayerController>(GetWorld()->GetFirstPlayerController()))
		{
			UGameInstance* GI = GetGameInstance();
			UTrainProfileSubsystem* Profiles = GI ? GI->GetSubsystem<UTrainProfileSubsystem>() : nullptr;
			ATrainPlayerState* SmokePS = SmokePC->GetPlayerState<ATrainPlayerState>();
			if (Profiles && Profiles->HasProfile() && SmokePS)
			{
				Profiles->GetMutableData().Runes.Reset();
				FString Err;
				const bool bSaved = Profiles->Save(Err);
				Check(bSaved, FString::Printf(TEXT("S1 夹具：清空初始铭文并保存（%s）"), *Err));
				SmokePS->SetProfileId(Profiles->GetProfileId());
			}
		}

		Check(FMath::IsNearlyEqual(Attr->GetHealth(), TrainCombatConfig::HeroMaxHealth, 0.01f), TEXT("初始生命 1000/1000"));
		Check(FMath::IsNearlyEqual(Attr->GetMaxHealth(), TrainCombatConfig::HeroMaxHealth, 0.01f), TEXT("初始最大生命 1000"));
		Check(FMath::IsNearlyEqual(HeroSet->GetStamina(), TrainCombatConfig::HeroMaxStamina, 0.01f), TEXT("初始耐力 100/100"));
		Check(FMath::IsNearlyEqual(Dummy->GetHealthValue(), TrainCombatConfig::DummyMaxHealth, 0.01f), TEXT("假人初始生命 10000/10000"));
		Check(FMath::IsNearlyEqual(Dummy->GetMaxHealthValue(), TrainCombatConfig::DummyMaxHealth, 0.01f), TEXT("假人最大生命 10000"));
		UAbilitySystemComponent* ASC = Hero->GetAbilitySystemComponent();
		Check(ASC && ASC->GetActivatableAbilities().Num() >= 3, TEXT("GAS 已授予 3 个能力"));
		Check(Hero->GetCurrentTarget() == Dummy, TEXT("初始自动锁定假人"));

		FString MoveDetail;
		ATrainPlayerController* InputPC = Cast<ATrainPlayerController>(GetWorld()->GetFirstPlayerController());
		UTrainInputConfig* InputConfig = InputPC ? InputPC->GetInputConfig() : nullptr;
		const bool bMoveOk = InputConfig && InputConfig->VerifyMoveMapping(MoveDetail);
		Check(bMoveOk, FString::Printf(TEXT("WASD 移动映射方向正确 %s"), *MoveDetail));

		if (const ATrainPlayerController* PC = Cast<ATrainPlayerController>(GetWorld()->GetFirstPlayerController()))
		{
			Check(PC->IsLogVisible(), TEXT("F1 事件日志默认开"));
			Check(PC->IsDamageNumbersVisible(), TEXT("F2 伤害数字默认开"));
			Check(!PC->IsInvincibleMarkerVisible(), TEXT("F3 无敌标记默认关"));
		}

		Enter(EStep::InputPress, 2.f);
		break;
	}

	case EStep::InputPress:
	{
		APlayerController* PC = GetWorld()->GetFirstPlayerController();
		if (!PC || !Hero)
		{
			return;
		}
		static const FKey Keys[] = { EKeys::W, EKeys::S, EKeys::A, EKeys::D };
		InputStartLocation = Hero->GetActorLocation();
		PC->InputKey(FInputKeyEventArgs::CreateSimulated(Keys[InputTestIndex], IE_Pressed, 1.f));
		Enter(EStep::InputCheck, 2.f);
		break;
	}

	case EStep::InputCheck:
	{
		if (Now() - StepStartTime < 0.35f)
		{
			return;
		}
		APlayerController* PC = GetWorld()->GetFirstPlayerController();
		static const FKey Keys[] = { EKeys::W, EKeys::S, EKeys::A, EKeys::D };
		// 期望的 (前/后, 右/左) 分量：W 前、S 后、A 左、D 右
		static const FVector2D ExpectedComponents[] = {
			FVector2D(1.f, 0.f), FVector2D(-1.f, 0.f), FVector2D(0.f, -1.f), FVector2D(0.f, 1.f) };
		const float ControlYaw = PC ? PC->GetControlRotation().Yaw : 0.f;
		const FRotator YawRotation(0.f, ControlYaw, 0.f);
		const FVector Forward = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);
		const FVector Right = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);
		FVector Expected = Forward * ExpectedComponents[InputTestIndex].X + Right * ExpectedComponents[InputTestIndex].Y;
		Expected.Z = 0.f;
		Expected.Normalize();

		const FVector Delta = Hero->GetActorLocation() - InputStartLocation;
		const FVector Delta2D(Delta.X, Delta.Y, 0.f);
		const float Dot = Delta2D.IsNearlyZero() ? -1.f : FVector::DotProduct(Delta2D.GetSafeNormal(), Expected);
		Check(Delta2D.Size() > 20.f && Dot > 0.9f,
			FString::Printf(TEXT("实际按键 %s 移动方向正确（位移 %.0f cm，方向点积 %.2f）"), *Keys[InputTestIndex].ToString(), Delta2D.Size(), Dot));

		if (PC)
		{
			PC->InputKey(FInputKeyEventArgs::CreateSimulated(Keys[InputTestIndex], IE_Released, 0.f));
		}
		Enter(EStep::InputRelease, 2.f);
		break;
	}

	case EStep::InputRelease:
	{
		if (Hero && Hero->GetVelocity().Size2D() > 20.f && Now() - StepStartTime < 0.8f)
		{
			return;
		}
		++InputTestIndex;
		if (InputTestIndex < 4)
		{
			Enter(EStep::InputPress, 2.f);
		}
		else
		{
			InputTestIndex = 0;
			TeleportHero(InitialHeroLocation);
			Enter(EStep::MissPress, 2.f);
		}
		break;
	}

	case EStep::MissPress:
	{
		// 出生点距假人约 8.5 m，超出 4 m 攻击距离
		Hero->ServerTryBasicAttack_Implementation();
		Enter(EStep::MissCheck, 2.f);
		break;
	}

	case EStep::MissCheck:
	{
		Check(FMath::IsNearlyEqual(Dummy->GetHealthValue(), TrainCombatConfig::DummyMaxHealth, 0.01f), TEXT("超距普攻不造成伤害"));
		Check(HasLog(TEXT("攻击落空")), TEXT("超距普攻写“攻击落空”日志"));
		TeleportHero(FVector(0.f, 0.f, 2500.f));
		Enter(EStep::TargetLoseCheck, 2.f);
		break;
	}

	case EStep::TargetLoseCheck:
	{
		if (Hero->GetCurrentTarget() != nullptr)
		{
			return; // 等待一次 TickServer 刷新目标
		}
		Check(Hero->GetCurrentTarget() == nullptr, TEXT("超出 20 m 自动丢失目标"));
		TeleportHero(FVector(-350.f, 0.f, 100.f));
		Enter(EStep::BackToRangeCheck, 2.f);
		break;
	}

	case EStep::BackToRangeCheck:
	{
		if (Hero->GetCurrentTarget() != Dummy)
		{
			return;
		}
		Check(Hero->GetCurrentTarget() == Dummy, TEXT("回到 4 m 内自动重新锁定假人"));
		Enter(EStep::Basic1Press, 2.f);
		break;
	}

	case EStep::Basic1Press:
	{
		Hero->ServerTryBasicAttack_Implementation();
		Enter(EStep::Basic1Check, 2.f);
		break;
	}

	case EStep::Basic1Check:
	{
		Check(FMath::IsNearlyEqual(Dummy->GetHealthValue(), 9900.f, 0.01f), TEXT("普攻命中 -100（10000→9900）"));
		Check(HasLog(TEXT("普攻 命中 -100")), TEXT("普攻命中写日志“普攻 命中 -100”"));
		FirstBasicTime = Now();
		Enter(EStep::BasicIntervalPress, 2.f);
		break;
	}

	case EStep::BasicIntervalPress:
	{
		Hero->ServerTryBasicAttack_Implementation();
		Enter(EStep::BasicIntervalCheck, 2.f);
		break;
	}

	case EStep::BasicIntervalCheck:
	{
		Check(FMath::IsNearlyEqual(Dummy->GetHealthValue(), 9900.f, 0.01f), TEXT("0.6 s 内普攻被拒绝（血量不变）"));
		Check((Now() - FirstBasicTime) < 0.6f, FString::Printf(TEXT("间隔测试发生在 0.6 s 窗口内（%.3f s）"), Now() - FirstBasicTime));
		Enter(EStep::Basic2Wait, 2.f);
		break;
	}

	case EStep::Basic2Wait:
	{
		if ((Now() - FirstBasicTime) < 0.7f)
		{
			return;
		}
		Enter(EStep::Basic2Press, 2.f);
		break;
	}

	case EStep::Basic2Press:
	{
		Hero->ServerTryBasicAttack_Implementation();
		Enter(EStep::Basic2Check, 2.f);
		break;
	}

	case EStep::Basic2Check:
	{
		Check(FMath::IsNearlyEqual(Dummy->GetHealthValue(), 9800.f, 0.01f), TEXT("间隔后可再次普攻 -100（9900→9800）"));
		Enter(EStep::QPress, 2.f);
		break;
	}

	case EStep::QPress:
	{
		QPressTime = Now();
		Hero->ServerTryQSkill_Implementation();
		Enter(EStep::QCheck, 2.f);
		break;
	}

	case EStep::QCheck:
	{
		Check(FMath::IsNearlyEqual(Dummy->GetHealthValue(), 9550.f, 0.01f), TEXT("Q 命中 -250（9800→9550）"));
		Check(Hero->GetQCooldownRemaining() > 5.f && Hero->GetQCooldownRemaining() <= 6.01f, FString::Printf(TEXT("Q 进入约 6 s 冷却（剩余 %.2f s）"), Hero->GetQCooldownRemaining()));
		Check(HasLog(TEXT("技能一 命中 -250")), TEXT("Q 命中写日志“技能一 命中 -250”"));
		Enter(EStep::QCooldownPress, 2.f);
		break;
	}

	case EStep::QCooldownPress:
	{
		Hero->ServerTryQSkill_Implementation();
		Enter(EStep::QCooldownCheck, 2.f);
		break;
	}

	case EStep::QCooldownCheck:
	{
		Check(FMath::IsNearlyEqual(Dummy->GetHealthValue(), 9550.f, 0.01f), TEXT("Q 冷却中不重复伤害"));
		Check(HasLog(TEXT("技能一 冷却中")), TEXT("Q 冷却中写日志“技能一 冷却中”"));
		Enter(EStep::QWaitReady, 10.f);
		break;
	}

	case EStep::QWaitReady:
	{
		if (Hero->GetQCooldownRemaining() > 0.f)
		{
			return;
		}
		const float Elapsed = Now() - QPressTime;
		Check(Elapsed >= 5.9f && Elapsed <= 6.5f, FString::Printf(TEXT("Q 冷却约为 6 s（实测 %.2f s）"), Elapsed));
		Enter(EStep::Q2Press, 2.f);
		break;
	}

	case EStep::Q2Press:
	{
		Hero->ServerTryQSkill_Implementation();
		Enter(EStep::Q2Check, 2.f);
		break;
	}

	case EStep::Q2Check:
	{
		Check(FMath::IsNearlyEqual(Dummy->GetHealthValue(), 9300.f, 0.01f), TEXT("Q 冷却结束后可再次命中 -250（9550→9300）"));
		Check(HasLog(TEXT("技能一 命中 -250")), TEXT("第二次 Q 写日志“技能一 命中 -250”"));
		Enter(EStep::MeleeTeleport, 2.f);
		break;
	}

	case EStep::MeleeTeleport:
	{
		TeleportHero(FVector(-250.f, 0.f, 100.f)); // 假人 3 m 内
		Enter(EStep::MeleeWait, 2.f);
		break;
	}

	case EStep::MeleeWait:
	{
		if ((Now() - StepStartTime) < 0.15f)
		{
			return;
		}
		Enter(EStep::DodgeWaitWindup, 8.f);
		break;
	}

	case EStep::DodgeWaitWindup:
	{
		if (Hero->GetVitalAttributeSet()->GetHealth() < TrainCombatConfig::HeroMaxHealth - 0.5f)
		{
			Check(false, TEXT("等待前摇期间英雄提前受击"));
			Finish();
			return;
		}
		if (Dummy->IsWindingUp() && Dummy->GetWindupRemaining() <= 0.22f && Dummy->GetWindupRemaining() > 0.f)
		{
			Hero->ServerTryDodge_Implementation();
			DodgeCallTime = Now();
			Check(FMath::IsNearlyEqual(Hero->GetHeroAttributeSet()->GetStamina(), 75.f, 0.01f), TEXT("闪避扣 25 耐力（100→75）"));
			Enter(EStep::DodgeWaitSuccess, 2.f);
		}
		break;
	}

	case EStep::DodgeWaitSuccess:
	{
		if (Hero->GetDodgeAttackRemaining() <= 0.f || Dummy->IsWindingUp())
		{
			return;
		}
		EnhancedExpectedEndTime = Now() + Hero->GetDodgeAttackRemaining();
		Enter(EStep::DodgeCheck, 2.f);
		break;
	}

	case EStep::DodgeCheck:
	{
		const UTrainVitalAttributeSet* Attr = Hero->GetVitalAttributeSet();
		Check(FMath::IsNearlyEqual(Attr->GetHealth(), TrainCombatConfig::HeroMaxHealth, 0.5f), TEXT("无敌帧内闪避：不扣血（1000/1000）"));
		Check(Hero->GetDodgeAttackRemaining() > 0.f, TEXT("闪避成功后进入闪避攻击状态"));
		Check(HasLog(TEXT("闪避成功")), TEXT("闪避成功写日志“闪避成功”"));
		Check(HasLog(TEXT("闪避攻击已触发")), TEXT("闪避成功写日志“闪避攻击已触发”"));
		Enter(EStep::StaminaRegenWait, 4.f);
		break;
	}

	case EStep::StaminaRegenWait:
	{
		if ((Now() - DodgeCallTime) < 2.2f)
		{
			return;
		}
		Enter(EStep::StaminaRegenCheck, 2.f);
		break;
	}

	case EStep::StaminaRegenCheck:
	{
		const float Stamina = Hero->GetHeroAttributeSet()->GetStamina();
		const float Expected = FMath::Min(100.f, 75.f + TrainCombatConfig::StaminaRegenPerSecond * FMath::Max(0.f, Now() - DodgeCallTime - TrainCombatConfig::StaminaRegenDelay));
		Check(Stamina > 88.f && Stamina <= 100.01f, FString::Printf(TEXT("消耗 1 s 后耐力恢复（当前 %.1f）"), Stamina));
		Check(FMath::Abs(Stamina - Expected) <= 3.f, FString::Printf(TEXT("耐力恢复速度约 20/s（当前 %.1f，期望约 %.1f）"), Stamina, Expected));
		Enter(EStep::StaminaInsuffPress, 2.f);
		break;
	}

	case EStep::StaminaInsuffPress:
	{
		UAbilitySystemComponent* ASC = Hero->GetAbilitySystemComponent();
		const UTrainHeroAttributeSet* HeroSet = Hero->GetHeroAttributeSet();
		if (!ASC || !HeroSet)
		{
			Check(false, TEXT("缺少 ASC/AttributeSet"));
			Finish();
			return;
		}
		ASC->SetNumericAttributeBase(UTrainHeroAttributeSet::GetStaminaAttribute(), 10.f);
		const float BeforeStamina = HeroSet->GetStamina();
		Hero->ServerTryDodge_Implementation();
		const float AfterStamina = HeroSet->GetStamina();
		Check(FMath::IsNearlyEqual(BeforeStamina, AfterStamina, 0.01f), TEXT("耐力不足时不扣耐力、不执行闪避"));
		Check(Hero->GetInvincibleRemaining() <= 0.001f, TEXT("耐力不足时不获得无敌帧"));
		ASC->SetNumericAttributeBase(UTrainHeroAttributeSet::GetStaminaAttribute(), TrainCombatConfig::HeroMaxStamina);
		Enter(EStep::StaminaInsuffCheck, 2.f);
		break;
	}

	case EStep::StaminaInsuffCheck:
	{
		Check(HasLog(TEXT("耐力不足")), TEXT("耐力不足写日志“耐力不足”"));
		Enter(EStep::EnhancedExpireWait, 4.f);
		break;
	}

	case EStep::EnhancedExpireWait:
	{
		if (Hero->GetDodgeAttackRemaining() > 0.f)
		{
			return;
		}
		Check(FMath::Abs(Now() - EnhancedExpectedEndTime) <= 0.25f, FString::Printf(TEXT("闪避攻击状态持续约 3 s（结束偏差 %.2f s）"), Now() - EnhancedExpectedEndTime));
		Enter(EStep::EnhancedExpireCheck, 2.f);
		break;
	}

	case EStep::EnhancedExpireCheck:
	{
		Check(HasLog(TEXT("闪避攻击状态结束")), TEXT("闪避攻击状态到期写日志“闪避攻击状态结束”"));
		Check(FMath::IsNearlyEqual(Dummy->GetHealthValue(), 9300.f, 0.01f), TEXT("未触发闪避攻击时假人生命保持 9300"));
		Enter(EStep::DodgeAttackWaitWindup, 8.f);
		break;
	}

	case EStep::DodgeAttackWaitWindup:
	{
		if (Dummy->IsWindingUp() && Dummy->GetWindupRemaining() <= 0.22f && Dummy->GetWindupRemaining() > 0.f)
		{
			Hero->ServerTryDodge_Implementation();
			Enter(EStep::DodgeAttackWaitSuccess, 2.f);
		}
		break;
	}

	case EStep::DodgeAttackWaitSuccess:
	{
		if (Hero->GetDodgeAttackRemaining() <= 0.f || Dummy->IsWindingUp())
		{
			return;
		}
		Enter(EStep::DodgeAttackPress, 2.f);
		break;
	}

	case EStep::DodgeAttackPress:
	{
		DodgeAttackTime = Now();
		Hero->ServerTryBasicAttack_Implementation();
		Enter(EStep::DodgeAttackCheck, 2.f);
		break;
	}

	case EStep::DodgeAttackCheck:
	{
		Check(FMath::IsNearlyEqual(Dummy->GetHealthValue(), 9170.f, 0.01f), TEXT("闪避攻击 -130（9300→9170）"));
		Check(HasLog(TEXT("闪避攻击 命中 -130")), TEXT("闪避攻击写日志“闪避攻击 命中 -130”"));
		Check(HasLog(TEXT("闪避攻击状态结束")), TEXT("触发一次闪避攻击后写日志“闪避攻击状态结束”"));
		Check(Hero->GetDodgeAttackRemaining() <= 0.001f, TEXT("闪避攻击命中后状态立即结束"));
		Enter(EStep::BasicAfterDodgeAttackWait, 2.f);
		break;
	}

	case EStep::BasicAfterDodgeAttackWait:
	{
		if ((Now() - DodgeAttackTime) < 0.7f)
		{
			return;
		}
		Enter(EStep::BasicAfterDodgeAttackPress, 2.f);
		break;
	}

	case EStep::BasicAfterDodgeAttackPress:
	{
		Hero->ServerTryBasicAttack_Implementation();
		Enter(EStep::BasicAfterDodgeAttackCheck, 2.f);
		break;
	}

	case EStep::BasicAfterDodgeAttackCheck:
	{
		Check(FMath::IsNearlyEqual(Dummy->GetHealthValue(), 9070.f, 0.01f), TEXT("闪避攻击状态结束后下一次普攻恢复 -100（9170→9070）"));
		Check(HasLog(TEXT("普攻 命中 -100")), TEXT("状态结束后的普攻写日志“普攻 命中 -100”"));
		Check(Hero->GetDodgeAttackRemaining() <= 0.001f, TEXT("闪避攻击状态保持结束"));
		Enter(EStep::HitWait, 8.f);
		break;
	}

	case EStep::HitWait:
	{
		if (Hero->GetVitalAttributeSet()->GetHealth() > 950.5f)
		{
			return;
		}
		Enter(EStep::HitCheck, 2.f);
		break;
	}

	case EStep::HitCheck:
	{
		Check(FMath::IsNearlyEqual(Hero->GetVitalAttributeSet()->GetHealth(), 950.f, 0.5f), TEXT("假人横扫命中 -50（1000→950）"));
		Check(HasLog(TEXT("受击 -50")), TEXT("受击写日志“受击 -50”"));
		// 把英雄设为残血，等待下一次横扫将其击杀
		Hero->GetAbilitySystemComponent()->SetNumericAttributeBase(UTrainVitalAttributeSet::GetHealthAttribute(), 40.f);
		Enter(EStep::HeroDeathWait, 8.f);
		break;
	}

	case EStep::HeroDeathWait:
	{
		if (!Hero->IsDead())
		{
			return;
		}
		Enter(EStep::HeroDeathCheck, 2.f);
		break;
	}

	case EStep::HeroDeathCheck:
	{
		Check(Hero->IsDead(), TEXT("英雄 0 血后死亡"));
		Check(HasLog(TEXT("英雄阵亡")), TEXT("英雄死亡写日志“英雄阵亡”"));
		Enter(EStep::HeroResetWait, 4.f);
		break;
	}

	case EStep::HeroResetWait:
	{
		// S4：大世界死亡不再 2 s 自动重置；保持死亡 2 s 后按 F 在初始出生点立即复活
		if (Now() - StepStartTime < 2.1f)
		{
			return;
		}
		Check(Hero->IsDead(), TEXT("大世界死亡 2.1 s 后未自动复活（S4 按 F 复活）"));
		APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
		if (PC)
		{
			PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::F, IE_Pressed, 1.f));
			PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::F, IE_Released, 0.f));
		}
		Enter(EStep::HeroResetCheck, 4.f);
		break;
	}

	case EStep::HeroResetCheck:
	{
		if (Hero->IsDead())
		{
			return;
		}
		const UTrainVitalAttributeSet* Attr = Hero->GetVitalAttributeSet();
		const UTrainHeroAttributeSet* HeroSet = Hero->GetHeroAttributeSet();
		Check(!Hero->IsDead(), TEXT("按 F 后英雄立即复活"));
		Check(FMath::IsNearlyEqual(Attr->GetHealth(), TrainCombatConfig::HeroMaxHealth, 0.5f), TEXT("重置后满血 1000/1000"));
		Check(FMath::IsNearlyEqual(HeroSet->GetStamina(), TrainCombatConfig::HeroMaxStamina, 0.5f), TEXT("重置后满耐力 100/100"));
		Check(Hero->GetQCooldownRemaining() <= 0.001f, TEXT("重置后 Q 就绪"));
		Check(Hero->GetDodgeAttackRemaining() <= 0.001f, TEXT("重置后闪避攻击状态清空"));
		Check(FVector::Dist(Hero->GetActorLocation(), InitialHeroLocation) <= 5.f, FString::Printf(TEXT("重置后回到出生点（偏差 %.1f cm）"), FVector::Dist(Hero->GetActorLocation(), InitialHeroLocation)));
		Check(HasLog(TEXT("英雄已重置")), TEXT("英雄重置写日志“英雄已重置”"));
		Enter(EStep::DummyKillTeleport, 2.f);
		break;
	}

	case EStep::DummyKillTeleport:
	{
		TeleportHero(FVector(-350.f, 0.f, 100.f));
		Enter(EStep::DummyKillWait, 2.f);
		break;
	}

	case EStep::DummyKillWait:
	{
		if (Hero->GetCurrentTarget() != Dummy)
		{
			return;
		}
		if ((Now() - StepStartTime) < 0.15f)
		{
			return;
		}
		Enter(EStep::DummyKillPress, 2.f);
		break;
	}

	case EStep::DummyKillPress:
	{
		Dummy->GetAbilitySystemComponent()->SetNumericAttributeBase(UTrainVitalAttributeSet::GetHealthAttribute(), 100.f);
		Hero->ServerTryBasicAttack_Implementation();
		Enter(EStep::DummyKillCheck, 2.f);
		break;
	}

	case EStep::DummyKillCheck:
	{
		Check(!Dummy->IsAlive() && Dummy->GetHealthValue() <= 0.f, TEXT("假人血量归零进入死亡"));
		Check(HasLog(TEXT("训练假人被击败")), TEXT("假人死亡写日志“训练假人被击败”"));
		DummyDeathTime = Now();
		Enter(EStep::TargetClearedCheck, 2.f);
		break;
	}

	case EStep::TargetClearedCheck:
	{
		if (Hero->GetCurrentTarget() != nullptr)
		{
			return;
		}
		Check(Hero->GetCurrentTarget() == nullptr, TEXT("假人死亡后清空目标"));
		Enter(EStep::DummyResetWait, 4.f);
		break;
	}

	case EStep::DummyResetWait:
	{
		if (!Dummy->IsAlive())
		{
			return;
		}
		Enter(EStep::DummyResetCheck, 2.f);
		break;
	}

	case EStep::DummyResetCheck:
	{
		if (Hero->GetCurrentTarget() != Dummy)
		{
			return;
		}
		const float Elapsed = Now() - DummyDeathTime;
		Check(FMath::IsNearlyEqual(Dummy->GetHealthValue(), TrainCombatConfig::DummyMaxHealth, 0.5f), TEXT("假人重置为 10000/10000"));
		Check(HasLog(TEXT("训练假人重置")), TEXT("假人重置写日志“训练假人重置 10000/10000”"));
		Check(Elapsed >= 1.8f && Elapsed <= 2.4f, FString::Printf(TEXT("假人约 2 s 后重置（实测 %.2f s）"), Elapsed));
		Check(Hero->GetCurrentTarget() == Dummy, TEXT("假人重置后重新被自动锁定"));
		Finish();
		break;
	}

	default:
		break;
	}
}
