#include "TrainEnemies.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "TrainAICompanion.h"
#include "TrainAbilitySystemComponent.h"
#include "TrainAttributeSet.h"
#include "TrainBaseHero.h"
#include "TrainCombatLibrary.h"
#include "TrainDataAssets.h"
#include "TrainDungeonActors.h"
#include "TrainGameData.h"
#include "TrainGameState.h"
#include "TrainGameplayTags.h"
#include "TrainPlayerState.h"
#include "TrainTableRows.h"

namespace
{
	void ApplyBossMeshColor(ATrainBaseEnemy* Enemy, const FLinearColor& Color, const FVector& Scale)
	{
		if (!Enemy)
		{
			return;
		}
		if (UStaticMeshComponent* BodyMesh = Enemy->FindComponentByClass<UStaticMeshComponent>())
		{
			if (UMaterialInterface* BaseMat = BodyMesh->GetMaterial(0))
			{
				if (UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(BaseMat, Enemy))
				{
					MID->SetVectorParameterValue(TEXT("Color"), Color);
					BodyMesh->SetMaterial(0, MID);
				}
			}
			BodyMesh->SetRelativeScale3D(Scale);
		}
	}

}

// ============================================================================
// ATrainMob
// ============================================================================

ATrainMob::ATrainMob()
{
	EnemyDefinitionClass = UTrainMobDefinition::StaticClass();
}

void ATrainMob::BeginPlay()
{
	Super::BeginPlay();
	HomeLocation = GetActorLocation();
	HomeRotation = GetActorRotation();
	if (const UTrainEnemyDefinition* Def = GetEnemyDefinition())
	{
		if (UCharacterMovementComponent* Move = GetCharacterMovement())
		{
			Move->MaxWalkSpeed = Def->MoveSpeed > 0.f ? Def->MoveSpeed : 360.f;
		}
		// 颜色区分：近战橙、远程蓝、突进紫。
		const FLinearColor Color = Def->Behavior == TEXT("Ranged")
			? FLinearColor(0.30f, 0.55f, 0.95f, 1.f)
			: (Def->Behavior == TEXT("Charge") ? FLinearColor(0.75f, 0.35f, 0.85f, 1.f) : FLinearColor(0.95f, 0.55f, 0.20f, 1.f));
		ApplyBossMeshColor(this, Color, FVector(0.65f, 0.65f, 1.50f));
	}
}

float ATrainMob::GetRespawnDelaySeconds() const
{
	const UTrainEnemyDefinition* Def = GetEnemyDefinition();
	if (!Def)
	{
		return 0.f;
	}
	return Def->RespawnDelay > 0.f ? Def->RespawnDelay : Def->ResetDelay;
}

void ATrainMob::HandleDeath()
{
	Super::HandleDeath();
	if (bChargeDashing || bWindingUp)
	{
		bChargeDashing = false;
		bWindingUp = false;
		WindupRemainingLocal = 0.f;
		ChargeRemaining = 0.f;
	}
}

void ATrainMob::OnEnemyReset()
{
	AttackCooldown = 0.f;
	WindupRemainingLocal = 0.f;
	bChargeDashing = false;
	bChargeHitDone = false;
	ChargeRemaining = 0.f;
	SetWindingUp(false, 0.f);
	SetActorLocationAndRotation(HomeLocation, HomeRotation, false, nullptr, ETeleportType::TeleportPhysics);
}

void ATrainMob::StopMove()
{
	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->StopMovementImmediately();
	}
}

void ATrainMob::FaceDirection(const FVector& Dir)
{
	FVector Flat = Dir;
	Flat.Z = 0.f;
	if (!Flat.IsNearlyZero())
	{
		SetActorRotation(Flat.Rotation());
	}
}

void ATrainMob::MoveToward(const FVector& Destination, float Speed)
{
	FVector Dir = Destination - GetActorLocation();
	Dir.Z = 0.f;
	const float Dist = Dir.Size();
	if (Dist <= 1.f)
	{
		StopMove();
		return;
	}
	Dir /= Dist;
	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->MaxWalkSpeed = Speed > 0.f ? Speed : 360.f;
	}
	AddMovementInput(Dir, 1.f);
}

void ATrainMob::TickBehavior(float DeltaSeconds)
{
	const UTrainEnemyDefinition* Def = GetEnemyDefinition();
	if (!Def)
	{
		return;
	}
	const FString Behavior = !Def->Behavior.IsEmpty() ? Def->Behavior : TEXT("");
	if (Behavior.IsEmpty() || Behavior == TEXT("Dummy"))
	{
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	AttackCooldown = FMath::Max(0.f, AttackCooldown - DeltaSeconds);

	if (Behavior == TEXT("Melee"))
	{
		TickMelee(DeltaSeconds, static_cast<float>(Now));
	}
	else if (Behavior == TEXT("Ranged"))
	{
		TickRanged(DeltaSeconds, static_cast<float>(Now));
	}
	else if (Behavior == TEXT("Charge"))
	{
		TickCharge(DeltaSeconds, static_cast<float>(Now));
	}
}

void ATrainMob::TickMelee(float DeltaSeconds, float Now)
{
	const UTrainEnemyDefinition* Def = GetEnemyDefinition();
	const float AttackRange = Def ? Def->AttackRange : 0.f;
	ATrainBaseHero* Target = FindNearestAliveHero(Def ? Def->AggroRange : 0.f);

	if (IsWindingUp())
	{
		WindupRemainingLocal = FMath::Max(0.f, WindupRemainingLocal - DeltaSeconds);
		SetWindingUp(true, WindupRemainingLocal);
		if (Target)
		{
			FaceDirection(Target->GetActorLocation() - GetActorLocation());
		}
		if (WindupRemainingLocal <= 0.f)
		{
			SetWindingUp(false, 0.f);
			if (Target && Target->IsAlive() && FVector::Dist2D(GetActorLocation(), Target->GetActorLocation()) <= AttackRange + 30.f)
			{
				UTrainCombatLibrary::ApplyEnemyAttack(this, Target, Def ? Def->AttackDamage : 0.f, TrainGameplayTags::Damage_Enemy_Basic);
			}
			AttackCooldown = Def ? Def->AttackInterval : 2.f;
		}
		return;
	}

	if (!Target)
	{
		StopMove();
		return;
	}

	const float Dist = FVector::Dist2D(GetActorLocation(), Target->GetActorLocation());
	if (Dist <= AttackRange)
	{
		StopMove();
		FaceDirection(Target->GetActorLocation() - GetActorLocation());
		if (AttackCooldown <= 0.f)
		{
			WindupRemainingLocal = Def ? Def->AttackWindup : 0.6f;
			SetWindingUp(true, WindupRemainingLocal);
		}
	}
	else
	{
		MoveToward(Target->GetActorLocation(), Def ? Def->MoveSpeed : 380.f);
	}
}

void ATrainMob::TickRanged(float DeltaSeconds, float Now)
{
	const UTrainEnemyDefinition* Def = GetEnemyDefinition();
	const float AttackRange = Def ? Def->AttackRange : 900.f;
	ATrainBaseHero* Target = FindNearestAliveHero(Def ? Def->AggroRange : 0.f);

	if (IsWindingUp())
	{
		WindupRemainingLocal = FMath::Max(0.f, WindupRemainingLocal - DeltaSeconds);
		SetWindingUp(true, WindupRemainingLocal);
		if (Target)
		{
			LockedAimDirection = (Target->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
			FaceDirection(LockedAimDirection);
		}
		if (WindupRemainingLocal <= 0.f)
		{
			SetWindingUp(false, 0.f);
			LockedAimDirection = Target ? (Target->GetActorLocation() - GetActorLocation()).GetSafeNormal2D() : LockedAimDirection;
			if (LockedAimDirection.IsNearlyZero())
			{
				LockedAimDirection = GetActorForwardVector();
			}
			const FVector SpawnLoc = GetActorLocation() + LockedAimDirection * 90.f;
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			Params.Owner = this;
			ATrainProjectile* Proj = GetWorld()->SpawnActor<ATrainProjectile>(ATrainProjectile::StaticClass(), SpawnLoc, LockedAimDirection.Rotation(), Params);
			if (Proj)
			{
				Proj->InitProjectile(LockedAimDirection, Def ? Def->ProjectileSpeed : 1200.f, AttackRange, Def ? Def->AttackDamage : 45.f, this);
			}
			AttackCooldown = Def ? Def->AttackInterval : 2.6f;
		}
		return;
	}

	if (!Target)
	{
		StopMove();
		return;
	}

	const float Dist = FVector::Dist2D(GetActorLocation(), Target->GetActorLocation());
	if (Dist <= AttackRange && AttackCooldown <= 0.f)
	{
		StopMove();
		FaceDirection(Target->GetActorLocation() - GetActorLocation());
		WindupRemainingLocal = Def ? Def->AttackWindup : 0.8f;
		LockedAimDirection = (Target->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
		SetWindingUp(true, WindupRemainingLocal);
		return;
	}
	// 保持 500–900 距离。
	if (Dist < 500.f)
	{
		FVector Away = GetActorLocation() - Target->GetActorLocation();
		Away.Z = 0.f;
		if (!Away.IsNearlyZero())
		{
			Away.Normalize();
			if (UCharacterMovementComponent* Move = GetCharacterMovement())
			{
				Move->MaxWalkSpeed = Def ? Def->MoveSpeed : 320.f;
			}
			AddMovementInput(Away, 1.f);
		}
	}
	else if (Dist > AttackRange)
	{
		MoveToward(Target->GetActorLocation(), Def ? Def->MoveSpeed : 320.f);
	}
	else
	{
		StopMove();
		FaceDirection(Target->GetActorLocation() - GetActorLocation());
	}
}

void ATrainMob::TickCharge(float DeltaSeconds, float Now)
{
	const UTrainEnemyDefinition* Def = GetEnemyDefinition();
	const float AttackRange = Def ? Def->AttackRange : 700.f;

	if (bChargeDashing)
	{
		const float Speed = Def ? Def->ChargeSpeed : 1100.f;
		const float Step = FMath::Min(Speed * DeltaSeconds, ChargeRemaining);
		SetActorLocation(GetActorLocation() + ChargeDirection * Step, true);
		ChargeRemaining -= Step;
		if (!bChargeHitDone)
		{
			ATrainBaseHero* Hit = FindNearestAliveHero(140.f);
			if (Hit)
			{
				bChargeHitDone = true;
				UTrainCombatLibrary::ApplyEnemyAttack(this, Hit, Def ? Def->AttackDamage : 80.f, TrainGameplayTags::Damage_Enemy_Basic);
			}
		}
		if (ChargeRemaining <= 0.f)
		{
			bChargeDashing = false;
			StopMove();
		}
		return;
	}

	ATrainBaseHero* Target = FindNearestAliveHero(Def ? Def->AggroRange : 1200.f);

	if (IsWindingUp())
	{
		WindupRemainingLocal = FMath::Max(0.f, WindupRemainingLocal - DeltaSeconds);
		SetWindingUp(true, WindupRemainingLocal);
		if (Target)
		{
			LockedAimDirection = (Target->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
		}
		FaceDirection(LockedAimDirection);
		if (WindupRemainingLocal <= 0.f)
		{
			SetWindingUp(false, 0.f);
			bChargeDashing = true;
			bChargeHitDone = false;
			ChargeDirection = LockedAimDirection.IsNearlyZero() ? GetActorForwardVector() : LockedAimDirection;
			ChargeRemaining = Def ? Def->ChargeDistance : 600.f;
			AttackCooldown = Def ? Def->AttackInterval : 4.f;
		}
		return;
	}

	if (!Target)
	{
		StopMove();
		return;
	}

	const float Dist = FVector::Dist2D(GetActorLocation(), Target->GetActorLocation());
	if (Dist >= 300.f && Dist <= AttackRange && AttackCooldown <= 0.f)
	{
		StopMove();
		LockedAimDirection = (Target->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
		FaceDirection(LockedAimDirection);
		WindupRemainingLocal = Def ? Def->AttackWindup : 0.9f;
		SetWindingUp(true, WindupRemainingLocal);
	}
	else if (Dist > 600.f)
	{
		MoveToward(Target->GetActorLocation(), Def ? Def->MoveSpeed : 360.f);
	}
	else
	{
		// 已经在 300–700 内但冷却中：停手等待冷却。
		StopMove();
		FaceDirection(Target->GetActorLocation() - GetActorLocation());
	}
}

// ============================================================================
// ATrainBoss
// ============================================================================

ATrainBoss::ATrainBoss()
{
	EnemyDefinitionClass = UTrainBossDefinition::StaticClass();
}

void ATrainBoss::BeginPlay()
{
	Super::BeginPlay();
	const UTrainBossDefinition* Def = GetBossDefinition();
	if (Def)
	{
		MaxToughness = FMath::Max(1.f, Def->Toughness);
		Toughness = MaxToughness;
		WeakRemaining = 0.f;
		bBroken = false;
	}
	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->MaxWalkSpeed = 240.f;
	}
	const bool bBoss2 = GetEnemyDefinitionId() == TEXT("Boss_2");
	ApplyBossMeshColor(this, bBoss2 ? FLinearColor(0.55f, 0.25f, 0.60f, 1.f) : FLinearColor(0.72f, 0.35f, 0.25f, 1.f), FVector(1.3f, 1.3f, 2.4f));
}

void ATrainBoss::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ATrainBoss, Toughness);
	DOREPLIFETIME(ATrainBoss, MaxToughness);
	DOREPLIFETIME(ATrainBoss, bBroken);
	DOREPLIFETIME(ATrainBoss, WeakRemaining);
	DOREPLIFETIME(ATrainBoss, TelegraphSkillId);
	DOREPLIFETIME(ATrainBoss, TelegraphText);
	DOREPLIFETIME(ATrainBoss, TelegraphRemaining);
	DOREPLIFETIME(ATrainBoss, TelegraphTotal);
}

const UTrainBossDefinition* ATrainBoss::GetBossDefinition() const
{
	return Cast<UTrainBossDefinition>(GetEnemyDefinition());
}

float ATrainBoss::GetBreakDamageBonus() const
{
	const UTrainBossDefinition* Def = GetBossDefinition();
	return Def ? Def->BreakDamageBonus : 0.2f;
}

float ATrainBoss::GetAggroWindowSeconds() const
{
	if (UTrainGameData* Data = UTrainGameData::Get(this))
	{
		Data->EnsureLoaded();
		if (const FTrainDungeonRow* Row = Data->FindDungeon(TEXT("Dungeon_S4")))
		{
			return FMath::Max(0.1f, Row->AggroWindowSeconds);
		}
	}
	return 10.f;
}

void ATrainBoss::ApplyToughnessDamage(float BaseToughnessDamage, float EffectiveToughnessDamage, const FString& AttackerName)
{
	if (!HasAuthority() || IsDead() || bBroken || EffectiveToughnessDamage <= 0.f)
	{
		return;
	}
	Toughness = FMath::Max(0.f, Toughness - EffectiveToughnessDamage);
	UE_LOG(LogTemp, Display, TEXT("[TrainDungeon] Boss=%s 破韧 攻击者=%s 基础=%.1f 实际=%.1f 剩余韧性=%.1f/%.1f"),
		*GetEnemyDefinitionId().ToString(), *AttackerName, BaseToughnessDamage, EffectiveToughnessDamage, Toughness, MaxToughness);
	if (Toughness <= 0.f)
	{
		EnterBreak(AttackerName);
	}
	SyncStateToGameState();
}

void ATrainBoss::EnterBreak(const FString& AttackerName)
{
	if (bBroken)
	{
		return;
	}
	const UTrainBossDefinition* Def = GetBossDefinition();
	bBroken = true;
	Toughness = 0.f;
	WeakRemaining = Def ? FMath::Max(0.1f, Def->BreakDuration) : 5.f;
	CancelCast(true);
	UE_LOG(LogTemp, Display, TEXT("[TrainDungeon] Boss=%s 被破韧 进入虚弱 %.1fs（攻击者 %s）"), *GetEnemyDefinitionId().ToString(), WeakRemaining, *AttackerName);
	SyncStateToGameState();
}

void ATrainBoss::EndBreak()
{
	bBroken = false;
	WeakRemaining = 0.f;
	Toughness = MaxToughness;
	UE_LOG(LogTemp, Display, TEXT("[TrainDungeon] Boss=%s 虚弱结束 韧性回满 %.1f/%.1f"), *GetEnemyDefinitionId().ToString(), Toughness, MaxToughness);
	SyncStateToGameState();
}

void ATrainBoss::RecordAggroDamage(ATrainBaseHero* Hero, float EffectiveDamage)
{
	if (!HasAuthority() || !Hero || EffectiveDamage <= 0.f)
	{
		return;
	}
	FAggroHit& Hit = AggroHits.AddDefaulted_GetRef();
	Hit.Hero = Hero;
	Hit.Time = GetWorld()->GetTimeSeconds();
	Hit.Damage = EffectiveDamage;
}

ATrainBaseHero* ATrainBoss::PickAggroTarget()
{
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	const float Window = GetAggroWindowSeconds();
	AggroHits.RemoveAll([Now, Window](const FAggroHit& H) { return !H.Hero.IsValid() || (Now - H.Time) > Window; });

	ATrainGameState* GS = GetWorld() ? GetWorld()->GetGameState<ATrainGameState>() : nullptr;
	if (!GS)
	{
		return nullptr;
	}

	struct FCandidate
	{
		ATrainBaseHero* Hero = nullptr;
		ATrainPlayerState* PS = nullptr;
		float WindowDamage = 0.f;
		float DistSq = 0.f;
		int32 Slot = 999;
		bool bConfront = false;
	};
	TArray<FCandidate> Alive;
	for (APlayerState* PSBase : GS->PlayerArray)
	{
		ATrainPlayerState* PS = Cast<ATrainPlayerState>(PSBase);
		if (!PS || PS->IsDowned())
		{
			continue;
		}
		ATrainBaseHero* Hero = PS->GetPawn() ? Cast<ATrainBaseHero>(PS->GetPawn()) : nullptr;
		if (!Hero || Hero->IsDead())
		{
			continue;
		}
		FCandidate C;
		C.Hero = Hero;
		C.PS = PS;
		C.DistSq = FVector::DistSquared2D(GetActorLocation(), Hero->GetActorLocation());
		C.Slot = PS->GetPlayerSlot();
		C.bConfront = PS->GetRoleId().Equals(TEXT("Confront"), ESearchCase::IgnoreCase);
		for (const FAggroHit& H : AggroHits)
		{
			if (H.Hero.Get() == Hero)
			{
				C.WindowDamage += H.Damage;
			}
		}
		Alive.Add(C);
	}
	if (Alive.Num() == 0)
	{
		AggroTarget = nullptr;
		AggroProfileId.Reset();
		return nullptr;
	}

	auto Better = [](const FCandidate& A, const FCandidate& B)
	{
		// 优先级：窗口伤害高 → 距离近 → 槽位小。
		if (!FMath::IsNearlyEqual(A.WindowDamage, B.WindowDamage, 0.01f))
		{
			return A.WindowDamage > B.WindowDamage;
		}
		if (!FMath::IsNearlyEqual(A.DistSq, B.DistSq, 1.f))
		{
			return A.DistSq < B.DistSq;
		}
		return A.Slot < B.Slot;
	};

	// ① 存活对抗优先。
	const FCandidate* Best = nullptr;
	for (const FCandidate& C : Alive)
	{
		if (C.bConfront && (!Best || Better(C, *Best)))
		{
			Best = &C;
		}
	}
	// ② 无存活对抗 → 窗口内有效伤害最高的存活真人；③ 无伤害记录 → 最近的存活真人。
	if (!Best)
	{
		for (const FCandidate& C : Alive)
		{
			if (C.WindowDamage > 0.f && (!Best || Better(C, *Best)))
			{
				Best = &C;
			}
		}
	}
	if (!Best)
	{
		for (const FCandidate& C : Alive)
		{
			if (!Best || Better(C, *Best))
			{
				Best = &C;
			}
		}
	}
	if (Best)
	{
		AggroTarget = Best->Hero;
		AggroProfileId = Best->PS ? Best->PS->GetProfileId() : FString();
	}
	return AggroTarget.Get();
}

void ATrainBoss::TickBehavior(float DeltaSeconds)
{
	if (!HasAuthority() || IsDead())
	{
		return;
	}
	UWorld* World = GetWorld();
	const double Now = World->GetTimeSeconds();
	const UTrainBossDefinition* Def = GetBossDefinition();
	for (auto& Pair : SkillCooldowns)
	{
		Pair.Value = FMath::Max(0.f, Pair.Value - DeltaSeconds);
	}

	if (bBroken)
	{
		WeakRemaining = FMath::Max(0.f, WeakRemaining - DeltaSeconds);
		if (UCharacterMovementComponent* Move = GetCharacterMovement())
		{
			Move->StopMovementImmediately();
		}
		if (WeakRemaining <= 0.f)
		{
			EndBreak();
		}
		SyncStateToGameState();
		return;
	}

	if (bCasting)
	{
		TelegraphRemaining = FMath::Max(0.f, TelegraphRemaining - DeltaSeconds);
		if (TelegraphRemaining <= 0.f)
		{
			ResolveSkill();
		}
		SyncStateToGameState();
		return;
	}

	const bool bTargetValid = AggroTarget.IsValid() && !AggroTarget->IsDead();
	if (!bTargetValid || Now >= NextAggroRecalcTime)
	{
		NextAggroRecalcTime = Now + 0.5;
		PickAggroTarget();
	}
	ATrainBaseHero* Target = AggroTarget.Get();
	if (!Target || Target->IsDead())
	{
		PickAggroTarget();
		Target = AggroTarget.Get();
	}
	if (!Target)
	{
		if (UCharacterMovementComponent* Move = GetCharacterMovement())
		{
			Move->StopMovementImmediately();
		}
		SyncStateToGameState();
		return;
	}

	// 选择招式：从上次位置开始轮转，优先冷却已完成且目标在射程内的招式。
	UTrainGameData* Data = UTrainGameData::Get(this);
	if (Data && Def && Def->SkillIds.Num() > 0)
	{
		const int32 Num = Def->SkillIds.Num();
		for (int32 k = 0; k < Num; ++k)
		{
			const int32 Idx = (NextSkillIndex + k) % Num;
			const FName SkillId = Def->SkillIds[Idx];
			if (SkillCooldowns.FindRef(SkillId) > 0.f)
			{
				continue;
			}
			const FTrainBossSkillRow* Row = Data->FindBossSkill(SkillId);
			if (!Row)
			{
				continue;
			}
			const float Dist = FVector::Dist2D(GetActorLocation(), Target->GetActorLocation());
			if (Row->Range > 0.f && Dist > Row->Range)
			{
				continue;
			}
			StartSkill(SkillId, *Row, Target);
			NextSkillIndex = (Idx + 1) % Num;
			return;
		}
	}

	// 全部冷却中或不在射程：普通追击（保持 180cm 攻击距离）。
	const float Dist = FVector::Dist2D(GetActorLocation(), Target->GetActorLocation());
	if (Dist > 200.f)
	{
		FVector Dir = Target->GetActorLocation() - GetActorLocation();
		Dir.Z = 0.f;
		if (!Dir.IsNearlyZero())
		{
			Dir.Normalize();
			if (UCharacterMovementComponent* Move = GetCharacterMovement())
			{
				Move->MaxWalkSpeed = 240.f;
			}
			AddMovementInput(Dir, 1.f);
		}
	}
	else
	{
		if (UCharacterMovementComponent* Move = GetCharacterMovement())
		{
			Move->StopMovementImmediately();
		}
	}
	SyncStateToGameState();
}

void ATrainBoss::StartSkill(FName SkillId, const FTrainBossSkillRow& Row, ATrainBaseHero* Target)
{
	CurrentSkillId = SkillId;
	bCasting = true;
	TelegraphSkillId = SkillId.ToString();
	TelegraphText = FString::Printf(TEXT("Boss 蓄力：%s"), *Row.DisplayName.ToString());
	TelegraphTotal = FMath::Max(0.1f, Row.TelegraphSeconds);
	TelegraphRemaining = TelegraphTotal;
	SkillCooldowns.Add(SkillId, FMath::Max(0.f, Row.CooldownSeconds));
	CastOrigin = GetActorLocation();
	CastDirection = Target ? (Target->GetActorLocation() - GetActorLocation()).GetSafeNormal2D() : GetActorForwardVector();
	if (CastDirection.IsNearlyZero())
	{
		CastDirection = GetActorForwardVector();
	}
	CastTargetLocation = Target ? Target->GetActorLocation() : (GetActorLocation() + CastDirection * 300.f);
	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->StopMovementImmediately();
	}
	if (Target)
	{
		FVector Flat = CastDirection;
		Flat.Z = 0.f;
		SetActorRotation(Flat.Rotation());
	}

	// 地面范围指示。
	ETrainTelegraphShape Shape = ETrainTelegraphShape::Circle;
	FVector TeleVisualOrigin = CastOrigin;
	FVector TeleVisualDir = CastDirection;
	float Radius = Row.Radius;
	float Range = Row.Range;
	if (Row.Pattern == TEXT("Circle"))
	{
		Shape = ETrainTelegraphShape::Circle;
		// 自身中心（Range=0）或目标点范围（Range>0）。
		TeleVisualOrigin = Range > 0.f ? CastTargetLocation : CastOrigin;
	}
	else if (Row.Pattern == TEXT("Line"))
	{
		Shape = ETrainTelegraphShape::Line;
	}
	else if (Row.Pattern == TEXT("Cone"))
	{
		Shape = ETrainTelegraphShape::Cone;
	}
	else if (Row.Pattern == TEXT("Projectile"))
	{
		Shape = ETrainTelegraphShape::Projectile;
		TeleVisualOrigin = CastOrigin;
		Radius = 80.f;
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ATrainTelegraph* Tele = GetWorld()->SpawnActor<ATrainTelegraph>(ATrainTelegraph::StaticClass(), FVector(TeleVisualOrigin.X, TeleVisualOrigin.Y, 4.f), FRotator::ZeroRotator, Params);
	if (Tele)
	{
		Tele->InitTelegraph(Shape, TeleVisualOrigin, TeleVisualDir, Range, Radius, Row.ConeAngleDegrees);
		TelegraphActor = Tele;
	}
	UE_LOG(LogTemp, Display, TEXT("[TrainDungeon] Boss=%s 招式=%s 开始前摇 基础=%.1f 前摇=%.1fs 冷却=%.1fs"),
		*GetEnemyDefinitionId().ToString(), *SkillId.ToString(), Row.Damage, TelegraphTotal, Row.CooldownSeconds);
	SyncStateToGameState();
}

void ATrainBoss::ApplyAreaHit(ATrainBaseCharacter* Target) const
{
	if (!Target || !Target->IsAlive())
	{
		return;
	}
	const bool bHero = Target->IsA(ATrainBaseHero::StaticClass());
	if (!bHero && !Target->IsA(ATrainAICompanion::StaticClass()))
	{
		return;
	}
	if (bHero)
	{
		const ATrainPlayerState* PS = Cast<ATrainPlayerState>(Target->GetPlayerState());
		if (PS && PS->IsDowned())
		{
			return;
		}
	}
	UTrainGameData* Data = UTrainGameData::Get(this);
	const FTrainBossSkillRow* Row = Data ? Data->FindBossSkill(CurrentSkillId) : nullptr;
	if (!Row)
	{
		return;
	}
	UTrainCombatLibrary::ApplyEnemyAttack(const_cast<ATrainBoss*>(this), Target, Row->Damage, TrainGameplayTags::Damage_Enemy_Basic);
}

void ATrainBoss::ResolveSkill()
{
	UTrainGameData* Data = UTrainGameData::Get(this);
	const FTrainBossSkillRow* Row = Data ? Data->FindBossSkill(CurrentSkillId) : nullptr;
	const FName ResolvedSkillId = CurrentSkillId;
	const bool bWasBroken = bBroken;
	bCasting = false;
	TelegraphRemaining = 0.f;
	TelegraphText.Reset();
	TelegraphSkillId.Reset();
	if (TelegraphActor.IsValid())
	{
		TelegraphActor->Destroy();
		TelegraphActor = nullptr;
	}
	if (!Row || IsDead() || bWasBroken)
	{
		return;
	}

	const FString Pattern = Row->Pattern;
	if (Pattern == TEXT("Circle"))
	{
		const FVector Center = Row->Range > 0.f ? CastTargetLocation : GetActorLocation();
		const float Radius = FMath::Max(1.f, Row->Radius);
		ATrainGameState* GS = GetWorld()->GetGameState<ATrainGameState>();
		if (GS)
		{
			TArray<ATrainBaseCharacter*> Hits;
			for (TActorIterator<ATrainBaseCharacter> It(GetWorld()); It; ++It)
			{
				ATrainBaseCharacter* C = *It;
				if (!C || C == this || C->IsDead())
				{
					continue;
				}
				if (C->IsA(ATrainBaseHero::StaticClass()) || C->IsA(ATrainAICompanion::StaticClass()))
				{
					if (FVector::Dist2D(C->GetActorLocation(), Center) <= Radius)
					{
						Hits.Add(C);
					}
				}
			}
			for (ATrainBaseCharacter* C : Hits)
			{
				ApplyAreaHit(C);
			}
		}
	}
	else if (Pattern == TEXT("Line"))
	{
		const FVector Dir = CastDirection.IsNearlyZero() ? GetActorForwardVector() : CastDirection;
		const float Length = FMath::Max(1.f, Row->Range);
		const float HalfWidth = FMath::Max(1.f, Row->Radius);
		TArray<ATrainBaseCharacter*> Hits;
		for (TActorIterator<ATrainBaseCharacter> It(GetWorld()); It; ++It)
		{
			ATrainBaseCharacter* C = *It;
			if (!C || C == this || C->IsDead())
			{
				continue;
			}
			if (!C->IsA(ATrainBaseHero::StaticClass()) && !C->IsA(ATrainAICompanion::StaticClass()))
			{
				continue;
			}
			const FVector To = C->GetActorLocation() - CastOrigin;
			const FVector Flat(To.X, To.Y, 0.f);
			const float Proj = FVector::DotProduct(Flat, Dir);
			if (Proj < 0.f || Proj > Length)
			{
				continue;
			}
			const float Perp = FMath::Abs(Flat.X * Dir.Y - Flat.Y * Dir.X);
			if (Perp <= HalfWidth)
			{
				Hits.Add(C);
			}
		}
		for (ATrainBaseCharacter* C : Hits)
		{
			ApplyAreaHit(C);
		}
	}
	else if (Pattern == TEXT("Cone"))
	{
		const FVector Dir = CastDirection.IsNearlyZero() ? GetActorForwardVector() : CastDirection;
		const float Length = FMath::Max(1.f, Row->Range);
		const float HalfAngle = FMath::DegreesToRadians(FMath::Clamp(Row->ConeAngleDegrees, 1.f, 179.f) * 0.5f);
		const float CosHalf = FMath::Cos(HalfAngle);
		TArray<ATrainBaseCharacter*> Hits;
		for (TActorIterator<ATrainBaseCharacter> It(GetWorld()); It; ++It)
		{
			ATrainBaseCharacter* C = *It;
			if (!C || C == this || C->IsDead())
			{
				continue;
			}
			if (!C->IsA(ATrainBaseHero::StaticClass()) && !C->IsA(ATrainAICompanion::StaticClass()))
			{
				continue;
			}
			FVector To = C->GetActorLocation() - CastOrigin;
			To.Z = 0.f;
			const float Dist = To.Size();
			if (Dist <= 1.f || Dist > Length)
			{
				continue;
			}
			To /= Dist;
			if (FVector::DotProduct(To, Dir) >= CosHalf)
			{
				Hits.Add(C);
			}
		}
		for (ATrainBaseCharacter* C : Hits)
		{
			ApplyAreaHit(C);
		}
	}
	else if (Pattern == TEXT("Projectile"))
	{
		const FVector Dir = CastDirection.IsNearlyZero() ? GetActorForwardVector() : CastDirection;
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Params.Owner = this;
		const FVector SpawnLoc = GetActorLocation() + Dir * 90.f;
		ATrainProjectile* Proj = GetWorld()->SpawnActor<ATrainProjectile>(ATrainProjectile::StaticClass(), SpawnLoc, Dir.Rotation(), Params);
		if (Proj)
		{
			Proj->InitProjectile(Dir, Row->ProjectileSpeed > 0.f ? Row->ProjectileSpeed : 900.f, FMath::Max(1.f, Row->Range), Row->Damage, this);
			CastProjectiles.Add(Proj);
		}
	}

	UE_LOG(LogTemp, Display, TEXT("[TrainDungeon] Boss=%s 招式=%s 结算 基础=%.1f"), *GetEnemyDefinitionId().ToString(), *ResolvedSkillId.ToString(), Row->Damage);
	SyncStateToGameState();
}

void ATrainBoss::CancelCast(bool bDestroyProjectiles)
{
	bCasting = false;
	TelegraphRemaining = 0.f;
	TelegraphText.Reset();
	TelegraphSkillId.Reset();
	CurrentSkillId = NAME_None;
	if (TelegraphActor.IsValid())
	{
		TelegraphActor->Destroy();
		TelegraphActor = nullptr;
	}
	if (bDestroyProjectiles)
	{
		for (TWeakObjectPtr<ATrainProjectile>& P : CastProjectiles)
		{
			if (P.IsValid())
			{
				P->Destroy();
			}
		}
		CastProjectiles.Reset();
	}
}

void ATrainBoss::HandleDeath()
{
	if (!HasAuthority() || IsDead())
	{
		return;
	}
	CancelCast(true);
	AggroHits.Reset();
	AggroTarget = nullptr;
	AggroProfileId.Reset();
	bBroken = false;
	WeakRemaining = 0.f;
	Toughness = 0.f;
	Super::HandleDeath();
	SyncStateToGameState();
	UE_LOG(LogTemp, Display, TEXT("[TrainDungeon] Boss=%s 被击败（取消未结算招式与投射物）"), *GetEnemyDefinitionId().ToString());
}

void ATrainBoss::OnEnemyReset()
{
	ResetBossForWave();
}

void ATrainBoss::ResetBossForWave()
{
	if (!HasAuthority())
	{
		return;
	}
	CancelCast(true);
	AggroHits.Reset();
	AggroTarget = nullptr;
	AggroProfileId.Reset();
	SkillCooldowns.Reset();
	NextSkillIndex = 0;
	NextAggroRecalcTime = 0.0;
	bBroken = false;
	WeakRemaining = 0.f;
	const UTrainBossDefinition* Def = GetBossDefinition();
	MaxToughness = FMath::Max(1.f, Def ? Def->Toughness : MaxToughness);
	Toughness = MaxToughness;
	SetActorHiddenInGame(false);
	SetActorEnableCollision(true);
	if (UTrainAbilitySystemComponent* ASC = GetTrainASC())
	{
		const float MaxHealth = Def ? Def->MaxHealth : 1.f;
		ASC->SetNumericAttributeBase(UTrainVitalAttributeSet::GetMaxHealthAttribute(), MaxHealth);
		ASC->SetNumericAttributeBase(UTrainVitalAttributeSet::GetHealthAttribute(), MaxHealth);
	}
	SetDead(false);
	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->SetMovementMode(MOVE_Walking);
	}
	SyncStateToGameState();
}

void ATrainBoss::SyncStateToGameState()
{
	if (!HasAuthority())
	{
		return;
	}
	if (ATrainGameState* GS = GetWorld() ? GetWorld()->GetGameState<ATrainGameState>() : nullptr)
	{
		const bool bActive = IsValid(this) && !IsDead();
		GS->bBossActive = bActive;
		GS->BossId = bActive ? GetEnemyDefinitionId().ToString() : FString();
		GS->BossDisplayName = bActive ? GetEnemyDisplayName().ToString() : FString();
		GS->BossHealth = bActive ? GetHealthValue() : 0.f;
		GS->BossMaxHealth = bActive ? GetMaxHealthValue() : 0.f;
		GS->BossToughness = bActive ? Toughness : 0.f;
		GS->BossMaxToughness = bActive ? MaxToughness : 0.f;
		GS->BossWeakRemaining = bActive ? WeakRemaining : 0.f;
		GS->BossTelegraphText = (bActive && bCasting) ? TelegraphText : FString();
		GS->BossTelegraphSkillId = (bActive && bCasting) ? TelegraphSkillId : FString();
		GS->BossTelegraphRemaining = bActive ? TelegraphRemaining : 0.f;
	}
}
