#include "TrainCombatLibrary.h"
#include "AbilitySystemComponent.h"
#include "GameplayEffect.h"
#include "TrainAttributeSet.h"
#include "TrainGameplayEffects.h"
#include "TrainGameplayTags.h"
#include "TrainBaseCharacter.h"
#include "TrainBaseHero.h"
#include "TrainGameState.h"
#include "TrainDummy.h"
#include "TrainAICompanion.h"
#include "TrainEnemies.h"
#include "TrainGameData.h"
#include "TrainPlayerState.h"
#include "TrainTableRows.h"

bool UTrainCombatLibrary::ApplyDamage(UAbilitySystemComponent* SourceASC, UAbilitySystemComponent* TargetASC, float Amount, FGameplayTag DamageType)
{
	if (!SourceASC || !TargetASC || Amount <= 0.f)
	{
		return false;
	}

	AActor* SourceAvatar = SourceASC->GetAvatarActor();
	AActor* TargetAvatar = TargetASC->GetAvatarActor();
	if (!TargetAvatar)
	{
		return false;
	}

	ATrainBaseCharacter* SourceChar = Cast<ATrainBaseCharacter>(SourceAvatar);
	ATrainBaseCharacter* TargetChar = Cast<ATrainBaseCharacter>(TargetAvatar);
	ATrainBoss* TargetBoss = Cast<ATrainBoss>(TargetAvatar);
	ATrainBoss* SourceBoss = Cast<ATrainBoss>(SourceAvatar);
	ATrainBaseHero* SourceHero = Cast<ATrainBaseHero>(SourceAvatar);
	ATrainBaseHero* TargetHero = Cast<ATrainBaseHero>(TargetAvatar);
	ATrainAICompanion* SourceAI = Cast<ATrainAICompanion>(SourceAvatar);
	UWorld* World = TargetAvatar->GetWorld();
	ATrainGameState* GS = World ? World->GetGameState<ATrainGameState>() : nullptr;

	auto GetAttr = [](const ATrainPlayerState* PS, FName Id, float Default) -> float
	{
		return PS ? PS->GetGrowthAttribute(Id, Default) : Default;
	};
	const ATrainPlayerState* SourcePS = SourceHero ? SourceHero->GetPlayerState<ATrainPlayerState>() : nullptr;
	const ATrainPlayerState* TargetPS = TargetHero ? TargetHero->GetPlayerState<ATrainPlayerState>() : nullptr;

	// S5：英雄来源按 3.5 伤害公式结算；敌人/AI 沿用 S4 数值。
	const bool bHeroBasic = SourceHero && DamageType == TrainGameplayTags::Damage_Hero_Basic;
	const bool bHeroDodge = SourceHero && DamageType == TrainGameplayTags::Damage_Hero_DodgeAttack;
	const bool bHeroQ = SourceHero && DamageType == TrainGameplayTags::Damage_Hero_Q;
	FName SkillId = NAME_None;
	FName TypeBonusAttr = NAME_None;
	FName ElementAttr = NAME_None;
	int32 SkillLevel = 1;
	if (bHeroQ)
	{
		SkillId = FName(TEXT("QSkill"));
		TypeBonusAttr = FName(TEXT("SkillDamageBonus"));
		ElementAttr = FName(TEXT("FireBonus"));
		SkillLevel = SourcePS ? SourcePS->GetQSkillLevel() : 1;
	}
	else if (bHeroBasic || bHeroDodge)
	{
		SkillId = bHeroDodge ? FName(TEXT("DodgeAttack")) : FName(TEXT("BasicAttack"));
		TypeBonusAttr = FName(TEXT("BasicAttackBonus"));
		ElementAttr = bHeroDodge ? FName(TEXT("IceBonus")) : FName(TEXT("PhysicalBonus"));
		SkillLevel = (bHeroBasic && SourcePS) ? SourcePS->GetBasicAttackLevel() : 1;
	}

	UTrainGameData* GameData = UTrainGameData::Get(TargetAvatar);
	const FTrainSkillRow* SkillRow = nullptr;
	float MaxCritRate = 1.f;
	float DefenseCurveK = 500.f;
	if (GameData)
	{
		GameData->EnsureLoaded();
		if (!SkillId.IsNone())
		{
			SkillRow = GameData->FindSkill(SkillId);
		}
		if (const FTrainGameRuleRow* Rule = GameData->FindGameRule(FName(TEXT("MaxCritRate"))))
		{
			MaxCritRate = Rule->Value;
		}
		if (const FTrainGameRuleRow* Rule = GameData->FindGameRule(FName(TEXT("DefenseCurveK"))))
		{
			DefenseCurveK = Rule->Value;
		}
	}

	float AttackPower = 0.f;
	float SkillMultiplier = 0.f;
	float TypeBonus = 0.f;
	float ValorValue = 0.f;
	float AllDamageBonus = 0.f;
	float ElementBonus = 0.f;
	float CritMultiplier = 1.f;
	float DefenseMultiplier = 1.f;
	bool bCrit = false;
	float WeakMult = 1.f;
	float GloryMult = 1.f;
	float BaseToughness = 0.f;
	float EffectiveToughness = 0.f;

	// 防御减伤：仅承伤方为玩家时应用。
	if (TargetHero)
	{
		const float Defense = GetAttr(TargetPS, FName(TEXT("Defense")), 0.f);
		const float Reduction = FMath::Clamp(Defense / (Defense + FMath::Max(DefenseCurveK, 1.f)), 0.f, 1.f);
		DefenseMultiplier = 1.f - Reduction;
	}

	float FinalAmount = Amount;
	if (SourceHero)
	{
		AttackPower = GetAttr(SourcePS, FName(TEXT("Attack")), 100.f);
		const float LevelDamageBonus = SkillRow ? SkillRow->LevelDamageBonus : 0.f;
		SkillMultiplier = (Amount / 100.f) * (1.f + (SkillLevel - 1) * LevelDamageBonus);
		TypeBonus = TypeBonusAttr.IsNone() ? 0.f : GetAttr(SourcePS, TypeBonusAttr, 0.f);
		ValorValue = GetAttr(SourcePS, FName(TEXT("Valor")), 0.f);
		AllDamageBonus = GetAttr(SourcePS, FName(TEXT("AllDamageBonus")), 0.f);
		ElementBonus = ElementAttr.IsNone() ? 0.f : GetAttr(SourcePS, ElementAttr, 0.f);

		const float CritRate = FMath::Clamp(GetAttr(SourcePS, FName(TEXT("CritRate")), 0.f), 0.f, MaxCritRate);
		if (!SkillId.IsNone() && CritRate > 0.f && FMath::FRand() < CritRate)
		{
			bCrit = true;
		}
		CritMultiplier = bCrit ? (1.f + GetAttr(SourcePS, FName(TEXT("CritDamage")), 0.f)) : 1.f;

		const float BaseOutput = SkillMultiplier * AttackPower
			* (1.f + TypeBonus + AllDamageBonus + ValorValue)
			* (1.f + ElementBonus);

		if (TargetBoss)
		{
			if (TargetBoss->IsBroken())
			{
				WeakMult = 1.f + TargetBoss->GetBreakDamageBonus()
					+ GetAttr(SourcePS, FName(TEXT("BreakPower")), 0.f)
					+ GetHeroRoleBonus(SourceHero, FName(TEXT("BreakPower")));
			}
			GloryMult = GetGloryDamageMultiplier(SourceHero, true);
		}
		FinalAmount = BaseOutput * CritMultiplier * DefenseMultiplier * WeakMult * GloryMult;
	}
	else if (TargetBoss)
	{
		if (SourceAI)
		{
			if (TargetBoss->IsBroken())
			{
				WeakMult = 1.f + TargetBoss->GetBreakDamageBonus();
			}
			FinalAmount = Amount * WeakMult;
		}
	}
	else if (TargetHero)
	{
		if (SourceBoss)
		{
			GloryMult = GetGloryDamageMultiplier(TargetHero, false);
		}
		FinalAmount = Amount * GloryMult * DefenseMultiplier;
	}

	if (TargetBoss)
	{
		const float TeamEfficiency = GetTeamBreakEfficiency(TargetAvatar, SourceHero);
		const float SkillToughness = GetSkillToughnessDamage(TargetAvatar, DamageType);
		const float PanelEfficiency = SourceHero ? GetAttr(SourcePS, FName(TEXT("BreakEfficiency")), 0.f) : 0.f;
		BaseToughness = SkillToughness;
		EffectiveToughness = SkillToughness * (1.f + TeamEfficiency + PanelEfficiency);
	}

	FGameplayEffectContextHandle Context = SourceASC->MakeEffectContext();
	if (SourceAvatar)
	{
		Context.AddSourceObject(SourceAvatar);
	}

	FGameplayEffectSpecHandle SpecHandle = SourceASC->MakeOutgoingSpec(UTrainDamageGameplayEffect::StaticClass(), 1.f, Context);
	if (!SpecHandle.IsValid() || !SpecHandle.Data.IsValid())
	{
		return false;
	}

	FGameplayEffectSpec* Spec = SpecHandle.Data.Get();
	Spec->SetSetByCallerMagnitude(FName(TEXT("Damage")), -FinalAmount);
	if (DamageType.IsValid())
	{
		Spec->AddDynamicAssetTag(DamageType);
	}

	// S3：记录本次有效伤害（目标剩余生命封顶），用于训练假人进度统计与玩家受击打断。
	float HealthBefore = 0.f;
	if (TargetChar)
	{
		if (const UTrainVitalAttributeSet* VitalBefore = TargetChar->GetVitalAttributeSet())
		{
			HealthBefore = FMath::Max(0.f, VitalBefore->GetHealth());
		}
	}

	SourceASC->ApplyGameplayEffectSpecToTarget(*Spec, TargetASC);

	const float EffectiveDamage = FMath::Clamp(FinalAmount, 0.f, HealthBefore);
	bool bTargetAliveAfterMain = true;
	if (TargetChar)
	{
		if (const UTrainVitalAttributeSet* VitalAfter = TargetChar->GetVitalAttributeSet())
		{
			bTargetAliveAfterMain = VitalAfter->GetHealth() > 0.f;
		}
	}

	// S5：追击 —— 普攻/闪避攻击命中后按追击率判定一次，追加同额普通攻击类型伤害。
	bool bFollowUp = false;
	float FollowUpAmount = 0.f;
	if (SourceHero && bTargetAliveAfterMain && (bHeroBasic || bHeroDodge))
	{
		const float FollowUpRate = FMath::Clamp(GetAttr(SourcePS, FName(TEXT("FollowUpRate")), 0.f), 0.f, 1.f);
		if (FollowUpRate > 0.f && FMath::FRand() < FollowUpRate)
		{
			bFollowUp = true;
			FollowUpAmount = FinalAmount;
		}
	}

	if (TargetBoss && (SourceHero || SourceAI) && SourceChar)
	{
		if (SourceHero)
		{
			TargetBoss->RecordAggroDamage(SourceHero, EffectiveDamage);
		}
		TargetBoss->ApplyToughnessDamage(BaseToughness, EffectiveToughness, SourceHero ? SourceHero->GetHeroDisplayName().ToString() : SourceAI->GetCompanionDisplayName());
		UE_LOG(LogTemp, Display, TEXT("[TrainDungeon] Boss=%s 技能=%s 基础=%.1f 攻击力=%.1f 技能倍率=%.4f 伤害类型增伤=%.4f 英勇=%.4f 元素增伤=%.4f 暴击=%d 暴击乘区=%.2f 防御减伤乘区=%.2f 虚弱乘区=%.2f 装等乘区=%.2f 追击=%d 削韧基础=%.1f 削韧实际=%.1f 最终=%.1f"),
			*TargetBoss->GetEnemyDefinitionId().ToString(), *DamageType.ToString(), Amount, AttackPower, SkillMultiplier, TypeBonus, ValorValue, ElementBonus, bCrit ? 1 : 0, CritMultiplier, DefenseMultiplier, WeakMult, GloryMult, bFollowUp ? 1 : 0, BaseToughness, EffectiveToughness, FinalAmount);
	}
	else if (TargetHero && SourceBoss)
	{
		UE_LOG(LogTemp, Display, TEXT("[TrainDungeon] Boss=%s 命中玩家 基础=%.1f 装等乘区=%.2f 防御减伤乘区=%.2f 最终=%.1f"),
			*SourceBoss->GetEnemyDefinitionId().ToString(), Amount, GloryMult, DefenseMultiplier, FinalAmount);
	}

	// 统一广播：事件日志 + 伤害数字
	if (GS)
	{
		const int32 RoundedAmount = FMath::RoundToInt(FinalAmount);
		FString LogText;
		FLinearColor Color = FLinearColor::White;
		int32 Kind = 0;

		if (DamageType == TrainGameplayTags::Damage_Hero_Basic)
		{
			LogText = FString::Printf(TEXT("普攻 命中 -%d"), RoundedAmount);
		}
		else if (DamageType == TrainGameplayTags::Damage_Hero_DodgeAttack)
		{
			LogText = FString::Printf(TEXT("闪避攻击 命中 -%d"), RoundedAmount);
			Kind = 1;
		}
		else if (DamageType == TrainGameplayTags::Damage_Hero_Q)
		{
			LogText = FString::Printf(TEXT("技能一 命中 -%d"), RoundedAmount);
			Kind = 2;
		}
		else if (DamageType == TrainGameplayTags::Damage_Enemy_Basic)
		{
			LogText = FString::Printf(TEXT("受击 -%d"), RoundedAmount);
			Color = FLinearColor(0.95f, 0.45f, 0.25f, 1.f);
		}
		else
		{
			LogText = FString::Printf(TEXT("命中 -%d"), RoundedAmount);
		}

		GS->AddLog(LogText, Color);

		const float HeightOffset = Cast<ATrainBaseHero>(TargetAvatar) ? 100.f : 70.f;
		GS->AddDamageNumber(TargetAvatar->GetActorLocation() + FVector(0.f, 0.f, HeightOffset), RoundedAmount, Kind);
	}

	// S3：训练假人进度（只统计有效伤害；击杀累计 dummyKills/等级），并写入房主档案。
	if (GS && GS->HasAuthority())
	{
		const float Effective = FMath::Clamp(FinalAmount, 0.f, HealthBefore);
		if (Effective > 0.f && TargetAvatar->IsA(ATrainDummy::StaticClass()))
		{
			GS->RecordDummyDamage(Effective);
		}
		if (TargetHero)
		{
			TargetHero->OnDamaged(EffectiveDamage);
		}
	}

	auto HandleTargetDeath = [&]()
	{
		if (TargetChar)
		{
			const UTrainVitalAttributeSet* Vital = TargetChar->GetVitalAttributeSet();
			if (Vital && Vital->GetHealth() <= 0.f && !TargetChar->IsDead())
			{
				if (GS && GS->HasAuthority() && TargetChar->IsA(ATrainDummy::StaticClass()))
				{
					GS->RecordDummyKill();
				}
				// S6：记录致死来源是否为玩家英雄（非玩家伤害会覆盖为空，避免陈旧归属）。
				if (ATrainBaseEnemy* EnemyChar = Cast<ATrainBaseEnemy>(TargetChar))
				{
					const FString KillerProfileId = (SourceHero && SourcePS && !SourcePS->GetProfileId().IsEmpty())
						? SourcePS->GetProfileId() : FString();
					EnemyChar->SetPendingKillProfileId(KillerProfileId);
				}
				TargetChar->HandleDeath();
			}
		}
	};

	// 死亡判定（即时 GE 同步结算后生命已更新）
	HandleTargetDeath();

	// S5：追击结算（不重新判暴击、不额外削韧、不再触发追击；计入累计/Boss 仇恨/日志/飘字）。
	if (bFollowUp && TargetChar)
	{
		const UTrainVitalAttributeSet* VitalBeforeFollow = TargetChar->GetVitalAttributeSet();
		const float FollowHpBefore = VitalBeforeFollow ? FMath::Max(0.f, VitalBeforeFollow->GetHealth()) : 0.f;
		if (FollowHpBefore > 0.f)
		{
			FGameplayEffectSpecHandle FollowSpecHandle = SourceASC->MakeOutgoingSpec(UTrainDamageGameplayEffect::StaticClass(), 1.f, Context);
			if (FollowSpecHandle.IsValid() && FollowSpecHandle.Data.IsValid())
			{
				FollowSpecHandle.Data->SetSetByCallerMagnitude(FName(TEXT("Damage")), -FollowUpAmount);
				FollowSpecHandle.Data->AddDynamicAssetTag(TrainGameplayTags::Damage_Hero_Basic.GetTag());
				SourceASC->ApplyGameplayEffectSpecToTarget(*FollowSpecHandle.Data.Get(), TargetASC);
				const float FollowEffective = FMath::Clamp(FollowUpAmount, 0.f, FollowHpBefore);
				if (TargetBoss)
				{
					TargetBoss->RecordAggroDamage(SourceHero, FollowEffective);
				}
				if (GS)
				{
					const int32 FollowRounded = FMath::RoundToInt(FollowUpAmount);
					GS->AddLog(FString::Printf(TEXT("追击 命中 -%d"), FollowRounded), FLinearColor::White);
					const float HeightOffset = Cast<ATrainBaseHero>(TargetAvatar) ? 100.f : 70.f;
					GS->AddDamageNumber(TargetAvatar->GetActorLocation() + FVector(0.f, 0.f, HeightOffset), FollowRounded, 0);
					if (GS->HasAuthority() && FollowEffective > 0.f && TargetAvatar->IsA(ATrainDummy::StaticClass()))
					{
						GS->RecordDummyDamage(FollowEffective);
					}
				}
				if (TargetHero && GS && GS->HasAuthority())
				{
					TargetHero->OnDamaged(FollowEffective);
				}
				HandleTargetDeath();
			}
		}
	}

	return true;
}

FActiveGameplayEffectHandle UTrainCombatLibrary::ApplyEffectToSelf(UAbilitySystemComponent* ASC, TSubclassOf<UGameplayEffect> EffectClass, UObject* SourceObject, FName SetByCallerName, float SetByCallerValue)
{
	if (!ASC || !EffectClass)
	{
		return FActiveGameplayEffectHandle();
	}

	FGameplayEffectContextHandle Context = ASC->MakeEffectContext();
	if (SourceObject)
	{
		Context.AddSourceObject(SourceObject);
	}

	const bool bHasParam = !SetByCallerName.IsNone();
	if (!bHasParam)
	{
		return ASC->BP_ApplyGameplayEffectToSelf(EffectClass, 1.f, Context);
	}

	FGameplayEffectSpecHandle SpecHandle = ASC->MakeOutgoingSpec(EffectClass, 1.f, Context);
	if (!SpecHandle.IsValid() || !SpecHandle.Data.IsValid())
	{
		return FActiveGameplayEffectHandle();
	}
	SpecHandle.Data->SetSetByCallerMagnitude(SetByCallerName, SetByCallerValue);
	return ASC->ApplyGameplayEffectSpecToSelf(*SpecHandle.Data.Get());
}

float UTrainCombatLibrary::GetEffectTimeRemaining(UAbilitySystemComponent* ASC, TSubclassOf<UGameplayEffect> EffectClass)
{
	if (!ASC || !EffectClass)
	{
		return 0.f;
	}

	FGameplayEffectQuery Query;
	Query.EffectDefinition = EffectClass;
	const TArray<float> Remaining = ASC->GetActiveEffectsTimeRemaining(Query);
	float MaxRemaining = 0.f;
	for (float Value : Remaining)
	{
		MaxRemaining = FMath::Max(MaxRemaining, Value);
	}
	return MaxRemaining;
}

bool UTrainCombatLibrary::HasActiveEffect(UAbilitySystemComponent* ASC, TSubclassOf<UGameplayEffect> EffectClass)
{
	return GetEffectTimeRemaining(ASC, EffectClass) > 0.f;
}

bool UTrainCombatLibrary::ApplyEnemyAttackToCharacter(ATrainBaseCharacter* SourceChar, ATrainBaseCharacter* TargetChar, float Amount, FGameplayTag DamageType)
{
	if (!SourceChar || !TargetChar || !TargetChar->IsAlive())
	{
		return false;
	}
	UWorld* World = TargetChar->GetWorld();
	const double Now = World ? World->GetTimeSeconds() : 0.0;
	if (TargetChar->IsInvincibleAt(Now))
	{
		TargetChar->NotifyDodgeSuccess();
		return false;
	}
	return ApplyDamage(SourceChar->GetAbilitySystemComponent(), TargetChar->GetAbilitySystemComponent(), Amount, DamageType);
}

bool UTrainCombatLibrary::ApplyEnemyAttack(ATrainBaseEnemy* SourceEnemy, ATrainBaseCharacter* TargetChar, float Amount, FGameplayTag DamageType)
{
	return ApplyEnemyAttackToCharacter(SourceEnemy, TargetChar, Amount, DamageType);
}

float UTrainCombatLibrary::GetRoleBonus(const UObject* Context, const FString& RoleId, FName EffectStat)
{
	if (!Context || RoleId.IsEmpty())
	{
		return 0.f;
	}
	UTrainGameData* Data = UTrainGameData::Get(Context);
	if (!Data)
	{
		return 0.f;
	}
	Data->EnsureLoaded();
	const FTrainRoleRow* Role = Data->FindRole(FName(*RoleId));
	if (Role && Role->EffectStat.Equals(EffectStat.ToString(), ESearchCase::IgnoreCase))
	{
		return Role->EffectValue;
	}
	return 0.f;
}

float UTrainCombatLibrary::GetHeroRoleBonus(const ATrainBaseHero* Hero, FName EffectStat)
{
	if (!Hero)
	{
		return 0.f;
	}
	const ATrainPlayerState* PS = Hero->GetPlayerState<ATrainPlayerState>();
	return PS ? GetRoleBonus(Hero, PS->GetRoleId(), EffectStat) : 0.f;
}

float UTrainCombatLibrary::GetGloryDamageMultiplier(const ATrainBaseHero* Hero, bool bPlayerToBoss)
{
	if (!Hero)
	{
		return 1.f;
	}
	const ATrainPlayerState* PS = Hero->GetPlayerState<ATrainPlayerState>();
	const ATrainGameState* GS = Hero->GetWorld() ? Hero->GetWorld()->GetGameState<ATrainGameState>() : nullptr;
	if (!PS || !GS)
	{
		return 1.f;
	}
	const float Diff = static_cast<float>(PS->GetGlorySnapshot()) - GS->GetDungeonRequiredGlory();
	if (FMath::IsNearlyZero(Diff))
	{
		return 1.f;
	}
	return bPlayerToBoss
		? FMath::Clamp(1.f + 0.01f * Diff, 0.80f, 1.20f)
		: FMath::Clamp(1.f - 0.01f * Diff, 0.80f, 1.20f);
}

float UTrainCombatLibrary::GetSkillToughnessDamage(const UObject* Context, FGameplayTag DamageType)
{
	if (!Context)
	{
		return 0.f;
	}
	UTrainGameData* Data = UTrainGameData::Get(Context);
	if (!Data)
	{
		return 0.f;
	}
	Data->EnsureLoaded();
	const TCHAR* SkillId = nullptr;
	if (DamageType == TrainGameplayTags::Damage_Hero_Basic)
	{
		SkillId = TEXT("BasicAttack");
	}
	else if (DamageType == TrainGameplayTags::Damage_Hero_DodgeAttack)
	{
		SkillId = TEXT("DodgeAttack");
	}
	else if (DamageType == TrainGameplayTags::Damage_Hero_Q)
	{
		SkillId = TEXT("QSkill");
	}
	if (!SkillId)
	{
		return 0.f;
	}
	const FTrainSkillRow* Row = Data->FindSkill(FName(SkillId));
	return Row ? Row->ToughnessDamage : 0.f;
}

float UTrainCombatLibrary::GetTeamBreakEfficiency(const UObject* WorldContextObject, const ATrainBaseHero* SourceHero)
{
	if (!WorldContextObject)
	{
		return 0.f;
	}
	const float ConfrontBonus = GetRoleBonus(WorldContextObject, TEXT("Confront"), FName(TEXT("BreakEfficiency")));
	if (ConfrontBonus <= 0.f)
	{
		return 0.f;
	}
	bool bHasAliveConfront = false;
	if (const UWorld* World = WorldContextObject->GetWorld())
	{
		if (const ATrainGameState* GS = World->GetGameState<ATrainGameState>())
		{
			for (APlayerState* PSBase : GS->PlayerArray)
			{
				const ATrainPlayerState* PS = Cast<ATrainPlayerState>(PSBase);
				if (!PS || !PS->GetRoleId().Equals(TEXT("Confront"), ESearchCase::IgnoreCase))
				{
					continue;
				}
				const ATrainBaseHero* Hero = PS->GetPawn() ? Cast<ATrainBaseHero>(PS->GetPawn()) : nullptr;
				if (Hero && Hero->IsAlive())
				{
					bHasAliveConfront = true;
					break;
				}
			}
		}
	}
	if (!bHasAliveConfront && SourceHero && SourceHero->IsAlive())
	{
		const ATrainPlayerState* SrcPS = SourceHero->GetPlayerState<ATrainPlayerState>();
		if (SrcPS && SrcPS->GetRoleId().Equals(TEXT("Confront"), ESearchCase::IgnoreCase))
		{
			bHasAliveConfront = true;
		}
	}
	return bHasAliveConfront ? ConfrontBonus : 0.f;
}
