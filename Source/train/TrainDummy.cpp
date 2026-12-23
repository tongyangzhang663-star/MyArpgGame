#include "TrainDummy.h"
#include "DrawDebugHelpers.h"
#include "EngineUtils.h"
#include "TrainAbilities.h"
#include "TrainAttributeSet.h"
#include "TrainBaseHero.h"
#include "TrainCombatConfig.h"
#include "TrainCombatLibrary.h"
#include "TrainDataAssets.h"
#include "TrainGameplayTags.h"

ATrainDummy::ATrainDummy()
{
	EnemyDefinitionClass = UTrainDummyDefinition::StaticClass();
}

void ATrainDummy::OnEnemyReset()
{
	NextSweepTime = -1.f;
	WindupEndTime = -1.f;
}

void ATrainDummy::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	DrawWindupCircle();
}

void ATrainDummy::DrawWindupCircle() const
{
	const UTrainEnemyDefinition* Def = GetEnemyDefinition();
	const float AttackRange = Def ? Def->AttackRange : TrainCombatConfig::DummyAttackRange;
	if (IsWindingUp() && !IsDead())
	{
		DrawDebugCircle(GetWorld(), GetActorLocation() - FVector(0.f, 0.f, 90.f),
			AttackRange, 64, FColor::Red, false, 0.f, 0, 2.f,
			FVector::ForwardVector, FVector::RightVector, false);
	}
}

void ATrainDummy::TickBehavior(float DeltaSeconds)
{
	const float Now = GetWorld()->GetTimeSeconds();
	UWorld* World = GetWorld();
	const UTrainEnemyDefinition* Def = GetEnemyDefinition();
	const float AttackRange = Def ? Def->AttackRange : TrainCombatConfig::DummyAttackRange;
	const float AttackInterval = Def ? Def->AttackInterval : TrainCombatConfig::DummyAttackInterval;
	const float Windup = Def ? Def->AttackWindup : TrainCombatConfig::DummyWindup;

	if (IsWindingUp())
	{
		SetWindingUp(true, FMath::Max(0.f, WindupEndTime - Now));
		if (Now >= WindupEndTime)
		{
			SetWindingUp(false, 0.f);
			ResolveSweep();
		}
		return;
	}

	if (NextSweepTime < 0.f)
	{
		NextSweepTime = Now;
	}

	if (Now >= NextSweepTime)
	{
		// 范围（3 m）内存在可攻击英雄时才开始前摇
		bool bHeroInRange = false;
		for (TActorIterator<ATrainBaseHero> It(World); It; ++It)
		{
			if (!It->IsAlive())
			{
				continue;
			}
			if (FVector::Dist2D(It->GetActorLocation(), GetActorLocation()) <= AttackRange)
			{
				bHeroInRange = true;
				break;
			}
		}

		if (bHeroInRange)
		{
			WindupEndTime = Now + Windup;
			SetWindingUp(true, Windup);
			NextSweepTime = Now + AttackInterval;
		}
		else
		{
			NextSweepTime = Now + 0.25f; // 稍后重试，避免每帧遍历
		}
	}
}

void ATrainDummy::ResolveSweep()
{
	const float Now = GetWorld()->GetTimeSeconds();
	const UTrainEnemyDefinition* Def = GetEnemyDefinition();
	const float AttackRange = Def ? Def->AttackRange : TrainCombatConfig::DummyAttackRange;

	TArray<ATrainBaseHero*> Heroes;
	for (TActorIterator<ATrainBaseHero> It(GetWorld()); It; ++It)
	{
		if (It->IsAlive())
		{
			Heroes.Add(*It);
		}
	}

	for (ATrainBaseHero* Hero : Heroes)
	{
		if (!IsValid(Hero))
		{
			continue;
		}
		if (FVector::Dist2D(Hero->GetActorLocation(), GetActorLocation()) > AttackRange)
		{
			continue;
		}

		if (Hero->IsInvincibleAt(Now))
		{
			Hero->NotifyDodgeSuccess();
		}
		else
		{
			ApplyDamageToHero(Hero);
		}
	}
}

void ATrainDummy::ApplyDamageToHero(ATrainBaseHero* Hero)
{
	if (!Hero)
	{
		return;
	}

	const UTrainEnemyDefinition* Def = GetEnemyDefinition();
	const float Damage = Def ? Def->AttackDamage : TrainCombatConfig::DummyAttackDamage;
	UTrainCombatLibrary::ApplyDamage(GetTrainASC(), Hero->GetTrainASC(), Damage, TrainGameplayTags::Damage_Enemy_Basic);
}
