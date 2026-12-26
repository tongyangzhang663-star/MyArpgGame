#include "TrainBaseHero.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InputComponent.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "EnhancedInputComponent.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "TrainAbilityComponent.h"
#include "TrainAbilitySystemComponent.h"
#include "TrainAbilities.h"
#include "TrainAttributeSet.h"
#include "TrainCombatLibrary.h"
#include "TrainDataAssets.h"
#include "TrainGameData.h"
#include "TrainEquipmentComponent.h"
#include "TrainGameplayEffects.h"
#include "TrainGameplayTags.h"
#include "TrainGameState.h"
#include "TrainTableRows.h"
#include "TrainAICompanion.h"
#include "TrainInputConfig.h"
#include "TrainPlayerController.h"
#include "TrainPlayerState.h"
#include "TrainProfile.h"
#include "TrainRuneComponent.h"
#include "TrainBaseEnemy.h"
#include "TrainHeroes.h"
#include "Net/UnrealNetwork.h"

ATrainBaseHero::ATrainBaseHero()
{
	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(GetCapsuleComponent());
	CameraBoom->SetRelativeLocation(FVector(0.f, 0.f, 50.f));
	CameraBoom->TargetArmLength = 320.f;
	CameraBoom->SocketOffset = FVector(0.f, 70.f, 50.f);
	CameraBoom->bUsePawnControlRotation = true;
	CameraBoom->SetRelativeRotation(FRotator(-10.f, 0.f, 0.f));

	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;
	FollowCamera->FieldOfView = 90.f; // 运行时由数据表（Heroes.CameraFOV）覆盖

	AbilityComponent = CreateDefaultSubobject<UTrainAbilityComponent>(TEXT("AbilityComponent"));
	EquipmentComponent = CreateDefaultSubobject<UTrainEquipmentComponent>(TEXT("EquipmentComponent"));
	RuneComponent = CreateDefaultSubobject<UTrainRuneComponent>(TEXT("RuneComponent"));

	HeroDefinitionClass = UTrainHero01Definition::StaticClass();
}

void ATrainBaseHero::BeginPlay()
{
	Super::BeginPlay();
	SpawnLocation = GetActorLocation();
	SpawnRotation = GetActorRotation();

	BindAbilitySystem();
	UpdateInputMappingContext();
}

void ATrainBaseHero::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ATrainBaseHero, CurrentTarget);
	DOREPLIFETIME(ATrainBaseHero, bDowned);
	DOREPLIFETIME(ATrainBaseHero, DownedElapsed);
	DOREPLIFETIME(ATrainBaseHero, bRescuingHero);
	DOREPLIFETIME(ATrainBaseHero, RescueProgress);
	DOREPLIFETIME(ATrainBaseHero, RescueTargetSlot);
}

const UTrainHeroDefinition* ATrainBaseHero::GetHeroDefinition() const
{
	const UTrainHeroDefinition* CDO = HeroDefinitionClass ? GetDefault<UTrainHeroDefinition>(HeroDefinitionClass) : nullptr;
	if (!CDO)
	{
		return nullptr;
	}
	if (UTrainGameData* Data = UTrainGameData::Get(this))
	{
		Data->EnsureLoaded();
		if (UTrainHeroDefinition* Def = Data->GetHeroDefinition(CDO->HeroId))
		{
			return Def;
		}
	}
	return CDO;
}

namespace
{
	const FTrainSkillRow* FindTrainSkill(const UObject* Context, const TCHAR* SkillId)
	{
		if (UTrainGameData* Data = UTrainGameData::Get(Context))
		{
			Data->EnsureLoaded();
			return Data->FindSkill(FName(SkillId));
		}
		return nullptr;
	}
}

float ATrainBaseHero::GetBasicAttackDamage() const
{
	const FTrainSkillRow* Row = FindTrainSkill(this, TEXT("BasicAttack"));
	return Row ? Row->Damage : 0.f;
}

float ATrainBaseHero::GetDodgeAttackDamage() const
{
	const FTrainSkillRow* Row = FindTrainSkill(this, TEXT("DodgeAttack"));
	return Row ? Row->Damage : 0.f;
}

float ATrainBaseHero::GetQSkillDamage() const
{
	const FTrainSkillRow* Row = FindTrainSkill(this, TEXT("QSkill"));
	return Row ? Row->Damage : 0.f;
}

float ATrainBaseHero::GetQSkillCooldownSeconds() const
{
	const FTrainSkillRow* QRow = FindTrainSkill(this, TEXT("QSkill"));
	const float BaseCooldown = QRow ? QRow->CooldownSeconds : 0.f;
	float Reduction = 0.f;
	if (const ATrainPlayerState* PS = GetPlayerState<ATrainPlayerState>())
	{
		Reduction = PS->GetGrowthAttribute(TEXT("CooldownReduction"), 0.f);
	}
	float MaxReduction = 0.5f;
	if (UTrainGameData* Data = UTrainGameData::Get(this))
	{
		Data->EnsureLoaded();
		if (const FTrainGameRuleRow* Rule = Data->FindGameRule(TEXT("MaxCooldownReduction")))
		{
			MaxReduction = FMath::Clamp(Rule->Value, 0.f, 1.f);
		}
	}
	Reduction = FMath::Clamp(Reduction, 0.f, MaxReduction);
	return BaseCooldown * (1.f - Reduction);
}

float ATrainBaseHero::GetDodgeStaminaCost() const
{
	const FTrainSkillRow* Row = FindTrainSkill(this, TEXT("Dodge"));
	return Row ? Row->StaminaCost : 0.f;
}

float ATrainBaseHero::GetLockRange() const
{
	const UTrainHeroDefinition* Def = GetHeroDefinition();
	if (!Def)
	{
		return 0.f;
	}
	if (UTrainGameData* Data = UTrainGameData::Get(this))
	{
		Data->EnsureLoaded();
		if (const FTrainHeroRow* Row = Data->FindHero(Def->HeroId))
		{
			return Row->LockRange;
		}
	}
	return 0.f;
}

FText ATrainBaseHero::GetHeroDisplayName() const
{
	if (const UTrainHeroDefinition* Def = GetHeroDefinition())
	{
		return Def->DisplayName;
	}
	return FText::GetEmpty();
}

UAbilitySystemComponent* ATrainBaseHero::GetAbilitySystemComponent() const
{
	if (const ATrainPlayerState* PS = GetPlayerState<ATrainPlayerState>())
	{
		return PS->GetTrainASC();
	}
	return nullptr;
}

UTrainAbilityComponent* ATrainBaseHero::GetAbilityComponent() const
{
	return AbilityComponent;
}

void ATrainBaseHero::BindAbilitySystem()
{
	ATrainPlayerState* PS = GetPlayerState<ATrainPlayerState>();
	if (!PS)
	{
		return;
	}
	UTrainAbilitySystemComponent* ASC = PS->GetTrainASC();
	if (!ASC)
	{
		return;
	}

	if (ASC->GetOwnerActor() != PS || ASC->GetAvatarActor() != this)
	{
		ASC->InitAbilityActorInfo(PS, this);
	}

	if (const UTrainHeroDefinition* Def = GetHeroDefinition())
	{
		if (FollowCamera)
		{
			FollowCamera->FieldOfView = Def->CameraFOV;
		}
		if (UCharacterMovementComponent* Move = GetCharacterMovement())
		{
			Move->MaxWalkSpeed = Def->MoveSpeed;
		}
		if (HasAuthority())
		{
			TeamId = Def->TeamId;
			PS->EnsureHeroAttributesInitialized(Def);
			if (AbilityComponent)
			{
				AbilityComponent->GrantAbilities(Def->DefaultAbilities, PS);
			}
			RefreshRoleBonusServer();
		}
	}
}

void ATrainBaseHero::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);
	BindAbilitySystem();
}

void ATrainBaseHero::OnRep_PlayerState()
{
	Super::OnRep_PlayerState();
	BindAbilitySystem();
}

void ATrainBaseHero::PawnClientRestart()
{
	Super::PawnClientRestart();
	BindAbilitySystem();
	UpdateInputMappingContext();
}

void ATrainBaseHero::UpdateInputMappingContext()
{
	if (ATrainPlayerController* PC = Cast<ATrainPlayerController>(GetController()))
	{
		if (PC->IsLocalController())
		{
			PC->AddInputMappingContext();
		}
	}
}

void ATrainBaseHero::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	ATrainPlayerController* PC = Cast<ATrainPlayerController>(GetController());
	UEnhancedInputComponent* EIC = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	if (!PC || !EIC)
	{
		return;
	}
	UTrainInputConfig* Config = PC->GetInputConfig();
	if (!Config)
	{
		return;
	}

	if (Config->IA_Move)
	{
		EIC->BindAction(Config->IA_Move, ETriggerEvent::Triggered, this, &ATrainBaseHero::OnMove);
	}
	if (Config->IA_Look)
	{
		EIC->BindAction(Config->IA_Look, ETriggerEvent::Triggered, this, &ATrainBaseHero::OnLook);
	}
	if (Config->IA_Attack)
	{
		EIC->BindAction(Config->IA_Attack, ETriggerEvent::Started, this, &ATrainBaseHero::OnAttackPressed);
	}
	if (Config->IA_Q)
	{
		EIC->BindAction(Config->IA_Q, ETriggerEvent::Started, this, &ATrainBaseHero::OnQPressed);
	}
	if (Config->IA_Dodge)
	{
		EIC->BindAction(Config->IA_Dodge, ETriggerEvent::Started, this, &ATrainBaseHero::OnDodgePressed);
	}
	if (Config->IA_ToggleLog)
	{
		EIC->BindAction(Config->IA_ToggleLog, ETriggerEvent::Started, this, &ATrainBaseHero::OnToggleLogPressed);
	}
	if (Config->IA_ToggleDamageNumber)
	{
		EIC->BindAction(Config->IA_ToggleDamageNumber, ETriggerEvent::Started, this, &ATrainBaseHero::OnToggleDamageNumbersPressed);
	}
	if (Config->IA_ToggleInvincibleMarker)
	{
		EIC->BindAction(Config->IA_ToggleInvincibleMarker, ETriggerEvent::Started, this, &ATrainBaseHero::OnToggleInvincibleMarkerPressed);
	}
}

void ATrainBaseHero::OnMove(const FInputActionValue& Value)
{
	if (IsDead() || !Controller)
	{
		return;
	}
	const FVector2D MoveValue = Value.Get<FVector2D>();
	const FRotator YawRotation(0.f, Controller->GetControlRotation().Yaw, 0.f);
	const FVector Forward = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);
	const FVector Right = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);
	AddMovementInput(Forward, MoveValue.Y);
	AddMovementInput(Right, MoveValue.X);
}

void ATrainBaseHero::OnLook(const FInputActionValue& Value)
{
	if (!Controller)
	{
		return;
	}
	const FVector2D LookValue = Value.Get<FVector2D>();
	float Sensitivity = 1.f;
	if (const UGameInstance* GI = GetGameInstance())
	{
		if (const UTrainProfileSubsystem* Profile = GI->GetSubsystem<UTrainProfileSubsystem>())
		{
			if (Profile->HasProfile())
			{
				Sensitivity = Profile->GetData().Settings.MouseSensitivity;
			}
		}
	}
	AddControllerYawInput(LookValue.X * Sensitivity);
	AddControllerPitchInput(LookValue.Y * Sensitivity);
}

void ATrainBaseHero::OnAttackPressed()
{
	if (IsDead())
	{
		return;
	}
	ServerTryBasicAttack();
}

void ATrainBaseHero::OnQPressed()
{
	if (IsDead())
	{
		return;
	}
	ServerTryQSkill();
}

void ATrainBaseHero::OnDodgePressed()
{
	if (IsDead())
	{
		return;
	}
	ServerTryDodge();
}

void ATrainBaseHero::OnToggleLogPressed()
{
	if (ATrainPlayerController* PC = Cast<ATrainPlayerController>(GetController()))
	{
		PC->ToggleLog();
	}
}

void ATrainBaseHero::OnToggleDamageNumbersPressed()
{
	if (ATrainPlayerController* PC = Cast<ATrainPlayerController>(GetController()))
	{
		PC->ToggleDamageNumbers();
	}
}

void ATrainBaseHero::OnToggleInvincibleMarkerPressed()
{
	if (ATrainPlayerController* PC = Cast<ATrainPlayerController>(GetController()))
	{
		PC->ToggleInvincibleMarker();
	}
}

void ATrainBaseHero::ServerTryBasicAttack_Implementation()
{
	TryBasicAttack();
}

void ATrainBaseHero::ServerTryQSkill_Implementation()
{
	TryQSkill();
}

void ATrainBaseHero::ServerTryDodge_Implementation()
{
	TryDodge();
}

void ATrainBaseHero::TryBasicAttack()
{
	if (!HasAuthority() || IsDead())
	{
		return;
	}
	UTrainAbilitySystemComponent* ASC = GetTrainASC();
	if (!ASC)
	{
		return;
	}

	const double Now = GetWorld()->GetTimeSeconds();
	const FTrainSkillRow* BasicRow = FindTrainSkill(this, TEXT("BasicAttack"));
	const float AttackInterval = BasicRow ? BasicRow->AttackInterval : 0.f;
	const float AttackRange = BasicRow ? BasicRow->Range : 0.f;
	if (AttackInterval <= 0.f)
	{
		return;
	}
	if (LastBasicAttackTime >= 0.0 && Now - LastBasicAttackTime < AttackInterval)
	{
		return;
	}

	UpdateTargetServer(Now);
	ATrainBaseEnemy* Target = CurrentTarget;
	if (!IsValid(Target) || !Target->IsAlive())
	{
		AddGameLog(TEXT("攻击落空：无目标"), FLinearColor(0.8f, 0.8f, 0.8f));
		return;
	}
	if (FVector::Dist2D(GetActorLocation(), Target->GetActorLocation()) > AttackRange)
	{
		AddGameLog(TEXT("攻击落空：超出范围"), FLinearColor(0.8f, 0.8f, 0.8f));
		return;
	}

	if (AbilityComponent && AbilityComponent->ActivateAbilityByTag(TrainGameplayTags::Ability_BasicAttack))
	{
		LastBasicAttackTime = Now;
	}
}

void ATrainBaseHero::TryQSkill()
{
	if (!HasAuthority() || IsDead())
	{
		return;
	}
	UTrainAbilitySystemComponent* ASC = GetTrainASC();
	if (!ASC)
	{
		return;
	}

	if (UTrainCombatLibrary::HasActiveEffect(ASC, UTrainQCooldownEffect::StaticClass()))
	{
		AddGameLog(TEXT("技能一 冷却中"), FLinearColor(0.7f, 0.7f, 0.7f));
		return;
	}

	const FTrainSkillRow* QRow = FindTrainSkill(this, TEXT("QSkill"));
	const float QRange = QRow ? QRow->Range : 0.f;

	UpdateTargetServer(GetWorld()->GetTimeSeconds());
	ATrainBaseEnemy* Target = CurrentTarget;
	if (!IsValid(Target) || !Target->IsAlive())
	{
		AddGameLog(TEXT("攻击落空：无目标"), FLinearColor(0.8f, 0.8f, 0.8f));
		return;
	}
	if (FVector::Dist2D(GetActorLocation(), Target->GetActorLocation()) > QRange)
	{
		AddGameLog(TEXT("攻击落空：超出范围"), FLinearColor(0.8f, 0.8f, 0.8f));
		return;
	}

	if (AbilityComponent)
	{
		AbilityComponent->ActivateAbilityByTag(TrainGameplayTags::Ability_QSkill);
	}
}

void ATrainBaseHero::TryDodge()
{
	if (!HasAuthority() || IsDead())
	{
		return;
	}
	if (GetStamina() < GetDodgeStaminaCost())
	{
		AddGameLog(TEXT("耐力不足"), FLinearColor(0.8f, 0.8f, 0.8f));
		return;
	}
	if (AbilityComponent)
	{
		AbilityComponent->ActivateAbilityByTag(TrainGameplayTags::Ability_Dodge);
	}
}

void ATrainBaseHero::ExecuteBasicAttack()
{
	if (!HasAuthority() || IsDead())
	{
		return;
	}
	UTrainAbilitySystemComponent* ASC = GetTrainASC();
	if (!ASC)
	{
		return;
	}

	const double Now = GetWorld()->GetTimeSeconds();
	UpdateTargetServer(Now);
	ATrainBaseEnemy* Target = CurrentTarget;
	if (!IsValid(Target) || !Target->IsAlive())
	{
		AddGameLog(TEXT("攻击落空：无目标"), FLinearColor(0.8f, 0.8f, 0.8f));
		return;
	}
	const FTrainSkillRow* BasicRow = FindTrainSkill(this, TEXT("BasicAttack"));
	if (FVector::Dist2D(GetActorLocation(), Target->GetActorLocation()) > (BasicRow ? BasicRow->Range : 0.f))
	{
		return;
	}

	const bool bUseDodgeAttack = bDodgeAttackActive
		&& UTrainCombatLibrary::HasActiveEffect(ASC, UTrainDodgeAttackStateEffect::StaticClass());
	const float Amount = bUseDodgeAttack ? GetDodgeAttackDamage() : GetBasicAttackDamage();
	FaceTarget(Target);
	UTrainCombatLibrary::ApplyDamage(ASC, Target->GetTrainASC(), Amount, bUseDodgeAttack ? TrainGameplayTags::Damage_Hero_DodgeAttack : TrainGameplayTags::Damage_Hero_Basic);

	if (bUseDodgeAttack)
	{
		EndDodgeAttackState();
	}
}

void ATrainBaseHero::ExecuteQSkill()
{
	if (!HasAuthority() || IsDead())
	{
		return;
	}
	UTrainAbilitySystemComponent* ASC = GetTrainASC();
	if (!ASC)
	{
		return;
	}

	// CommitAbility 已消耗/校验完毕，这里是能力效果本体。
	UpdateTargetServer(GetWorld()->GetTimeSeconds());
	ATrainBaseEnemy* Target = CurrentTarget;
	if (!IsValid(Target) || !Target->IsAlive())
	{
		return;
	}
	const FTrainSkillRow* QRow = FindTrainSkill(this, TEXT("QSkill"));
	if (FVector::Dist2D(GetActorLocation(), Target->GetActorLocation()) > (QRow ? QRow->Range : 0.f))
	{
		return;
	}

	FaceTarget(Target);
	UTrainCombatLibrary::ApplyDamage(ASC, Target->GetTrainASC(), GetQSkillDamage(), TrainGameplayTags::Damage_Hero_Q);
	UTrainCombatLibrary::ApplyEffectToSelf(ASC, UTrainQCooldownEffect::StaticClass(), this, TEXT("Duration"), GetQSkillCooldownSeconds());
}

void ATrainBaseHero::ExecuteDodge()
{
	if (!HasAuthority() || IsDead())
	{
		return;
	}
	UTrainAbilitySystemComponent* ASC = GetTrainASC();
	if (!ASC)
	{
		return;
	}

	// 耐力消耗以 SetByCaller 负值施加（数值来自数据表），随后施加无敌帧并重置耐力恢复延迟。
	const FTrainSkillRow* DodgeRow = FindTrainSkill(this, TEXT("Dodge"));
	if (!DodgeRow)
	{
		return;
	}
	UTrainCombatLibrary::ApplyEffectToSelf(ASC, UTrainDodgeCostEffect::StaticClass(), this, TEXT("StaminaCost"), -DodgeRow->StaminaCost);
	UTrainCombatLibrary::ApplyEffectToSelf(ASC, UTrainInvincibleEffect::StaticClass(), this, TEXT("Duration"), DodgeRow->InvincibleSeconds);
	StaminaRegenStartTime = GetWorld()->GetTimeSeconds() + (DodgeRow ? DodgeRow->StaminaRegenDelay : 0.f);
}

bool ATrainBaseHero::IsInvincibleAt(double ServerTime) const
{
	if (IsDead())
	{
		return false;
	}
	return UTrainCombatLibrary::HasActiveEffect(GetTrainASC(), UTrainInvincibleEffect::StaticClass());
}

void ATrainBaseHero::NotifyDodgeSuccess()
{
	if (!HasAuthority() || IsDead())
	{
		return;
	}
	UTrainAbilitySystemComponent* ASC = GetTrainASC();
	if (!ASC)
	{
		return;
	}

	AddGameLog(TEXT("闪避成功"), FLinearColor(0.35f, 0.85f, 0.35f));
	ASC->RemoveActiveGameplayEffectBySourceEffect(UTrainDodgeAttackStateEffect::StaticClass(), nullptr);
	const FTrainSkillRow* DodgeAttackRow = FindTrainSkill(this, TEXT("DodgeAttack"));
	UTrainCombatLibrary::ApplyEffectToSelf(ASC, UTrainDodgeAttackStateEffect::StaticClass(), this, TEXT("Duration"), DodgeAttackRow ? DodgeAttackRow->DurationSeconds : 0.f);
	bDodgeAttackActive = true;
	AddGameLog(TEXT("闪避攻击已触发"), FLinearColor(1.f, 0.72f, 0.15f));
}

void ATrainBaseHero::HandleDeath()
{
	if (!HasAuthority() || IsDead())
	{
		return;
	}
	CancelReviveAI();
	CancelRescueHero();
	SetDead(true);
	const bool bInDungeon = [this]()
	{
		if (const ATrainGameState* GS = GetWorld() ? GetWorld()->GetGameState<ATrainGameState>() : nullptr)
		{
			return GS->IsInDungeon() && !GS->IsDungeonCleared();
		}
		return false;
	}();
	// S4：大世界不再自动 2s/10s 重置，改为死亡后立即按 F 在原出生点复活；
	// 副本内进入倒地状态（15s 后可自救或队友按住 F 1.5s 救援，消耗共享复活次数）。
	DeadEndTime = -1.0;
	CurrentTarget = nullptr;
	if (UTrainAbilitySystemComponent* ASC = GetTrainASC())
	{
		ASC->CancelAllAbilities();
	}
	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->StopMovementImmediately();
		Move->DisableMovement();
	}
	if (ATrainPlayerState* PS = GetPlayerState<ATrainPlayerState>())
	{
		PS->UpdateDowned(bInDungeon, 0.f);
	}
	if (bInDungeon)
	{
		bDowned = true;
		DownedStartTime = GetWorld()->GetTimeSeconds();
		DownedElapsed = 0.f;
		AddGameLog(FString::Printf(TEXT("%s 倒地（15s 后可自救或等待队友救援）"), *GetHeroDisplayName().ToString()), FLinearColor(1.f, 0.45f, 0.25f));
		UE_LOG(LogTemp, Display, TEXT("[TrainDungeon] 玩家倒地：%s"), *GetHeroDisplayName().ToString());
	}
	else
	{
		bDowned = false;
		DownedElapsed = 0.f;
		DownedStartTime = -1.0;
		AddGameLog(TEXT("英雄阵亡"), FLinearColor(1.f, 0.3f, 0.3f));
	}
	// 同步阵亡状态到 PlayerState，保证 HUD/队伍面板与 AI 复活判定能读到 bReplicatedAlive=false。
	SyncSessionVitalsServer();
}

void ATrainBaseHero::OnDamaged(float Amount)
{
	if (Amount > 0.f)
	{
		if (bRevivingAI)
		{
			CancelReviveAI();
		}
		if (bRescuingHero)
		{
			// 救援者受到攻击 → 中断救援，需重新按住 F。
			CancelRescueHero();
			AddGameLog(TEXT("救援被打断"), FLinearColor(0.95f, 0.55f, 0.25f));
		}
	}
}

void ATrainBaseHero::ReviveWithHealthFraction(float Fraction)
{
	if (!HasAuthority() || !IsDead())
	{
		return;
	}
	CancelReviveAI();
	SetDead(false);
	DeadEndTime = -1.0;
	LastBasicAttackTime = -1.0;
	StaminaRegenStartTime = -1.0;
	bDodgeAttackActive = false;
	bDowned = false;
	DownedElapsed = 0.f;
	DownedStartTime = -1.0;
	if (ATrainPlayerState* PS = GetPlayerState<ATrainPlayerState>())
	{
		PS->UpdateDowned(false, 0.f);
	}

	UTrainAbilitySystemComponent* ASC = GetTrainASC();
	if (ASC)
	{
		ASC->RemoveActiveGameplayEffectBySourceEffect(UTrainDodgeAttackStateEffect::StaticClass(), nullptr);
		ASC->RemoveActiveGameplayEffectBySourceEffect(UTrainInvincibleEffect::StaticClass(), nullptr);
		ASC->RemoveActiveGameplayEffectBySourceEffect(UTrainQCooldownEffect::StaticClass(), nullptr);
		const UTrainHeroDefinition* Def = GetHeroDefinition();
		const UTrainVitalAttributeSet* Vital = GetVitalAttributeSet();
		const float MaxHealth = (Vital && Vital->GetMaxHealth() > 0.f) ? Vital->GetMaxHealth() : (Def ? Def->MaxHealth : 1.f);
		const float MaxStamina = Def ? Def->MaxStamina : 0.f;
		const float NewHealth = FMath::Clamp(MaxHealth * FMath::Clamp(Fraction, 0.01f, 1.f), 1.f, MaxHealth);
		ASC->SetNumericAttributeBase(UTrainVitalAttributeSet::GetHealthAttribute(), NewHealth);
		ASC->SetNumericAttributeBase(UTrainHeroAttributeSet::GetStaminaAttribute(), MaxStamina);
	}
	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->SetMovementMode(MOVE_Walking);
	}
	SyncSessionVitalsServer();
	AddGameLog(FString::Printf(TEXT("%s 已被复活"), *GetHeroDisplayName().ToString()), FLinearColor(0.4f, 0.9f, 0.5f));
}

bool ATrainBaseHero::TryStartReviveAI(ATrainAICompanion* Target)
{
	if (!HasAuthority() || IsDead() || !IsValid(Target) || !Target->IsPlayerReviveAvailable())
	{
		return false;
	}
	ATrainGameState* GS = GetWorld() ? GetWorld()->GetGameState<ATrainGameState>() : nullptr;
	const bool bInDungeon = GS && GS->IsInDungeon() && !GS->IsDungeonCleared();
	if (bInDungeon)
	{
		// S4 统一倒地规则：副本内救起 AI 与救起玩家一致，消耗 1 次队伍共享复活。
		if (Target->IsDowned() && Target->GetDownedRemaining() > 0.f)
		{
			AddGameLog(FString::Printf(TEXT("AI 队友倒地保护中，还需 %.1fs"), Target->GetDownedRemaining()), FLinearColor(0.85f, 0.85f, 0.85f));
			return false;
		}
		if (GS->DungeonRevivesRemaining <= 0)
		{
			AddGameLog(TEXT("队伍复活次数已用完，无法救援"), FLinearColor(1.f, 0.4f, 0.3f));
			return false;
		}
	}
	UTrainGameData* Data = UTrainGameData::Get(this);
	if (!Data)
	{
		return false;
	}
	Data->EnsureLoaded();
	const FTrainCompanionRow* Row = Data->FindCompanion(FName(*Target->GetCompanionKey()));
	const float Range = Row ? Row->ReviveRange : 350.f;
	float Channel = Row ? Row->ReviveChannelSeconds : 2.f;
	if (bInDungeon)
	{
		const FTrainDungeonRow* DungeonRow = Data->FindDungeon(TEXT("Dungeon_S4"));
		Channel = DungeonRow ? FMath::Max(0.1f, DungeonRow->RescueHoldSeconds) : 1.5f;
	}
	if (FVector::Dist2D(GetActorLocation(), Target->GetActorLocation()) > Range)
	{
		AddGameLog(TEXT("距离太远，无法复活 AI 队友"), FLinearColor(0.8f, 0.8f, 0.8f));
		return false;
	}
	if (bRevivingAI && AIReviveTarget == Target)
	{
		return true;
	}
	if (bRevivingAI)
	{
		bRevivingAI = false;
		AIReviveTarget = nullptr;
		AIReviveEndTime = -1.0;
	}
	bRevivingAI = true;
	AIReviveTarget = Target;
	AIReviveTotal = FMath::Max(0.1f, Channel);
	AIReviveEndTime = GetWorld()->GetTimeSeconds() + AIReviveTotal;
	AIReviveStartLocation = GetActorLocation();
	AddGameLog(FString::Printf(TEXT("正在复活 AI 队友 %s…"), *Target->GetCompanionDisplayName()), FLinearColor(0.55f, 0.75f, 1.f));
	UE_LOG(LogTemp, Display, TEXT("[TrainDungeon] AI 救援开始：%s -> AI %s（读条 %.1fs 副本内=%d）"), *GetHeroDisplayName().ToString(), *Target->GetCompanionDisplayName(), AIReviveTotal, bInDungeon ? 1 : 0);
	return true;
}

void ATrainBaseHero::CancelReviveAI()
{
	if (!bRevivingAI)
	{
		return;
	}
	bRevivingAI = false;
	AIReviveTarget = nullptr;
	AIReviveEndTime = -1.0;
	AIReviveTotal = 0.f;
	AddGameLog(TEXT("复活 AI 队友被打断"), FLinearColor(0.8f, 0.8f, 0.8f));
}

float ATrainBaseHero::GetReviveAIProgress() const
{
	if (!bRevivingAI || AIReviveEndTime <= 0.0 || !GetWorld())
	{
		return 0.f;
	}
	const double Remaining = AIReviveEndTime - GetWorld()->GetTimeSeconds();
	return AIReviveTotal > 0.f ? FMath::Clamp(1.f - static_cast<float>(Remaining) / AIReviveTotal, 0.f, 1.f) : 0.f;
}

float ATrainBaseHero::GetReviveAIRemaining() const
{
	if (!bRevivingAI || AIReviveEndTime <= 0.0 || !GetWorld())
	{
		return 0.f;
	}
	return FMath::Max(0.f, static_cast<float>(AIReviveEndTime - GetWorld()->GetTimeSeconds()));
}

void ATrainBaseHero::TickReviveAIServer(double Now)
{
	if (!bRevivingAI)
	{
		return;
	}
	if (IsDead() || !IsValid(AIReviveTarget) || !AIReviveTarget->IsPlayerReviveAvailable())
	{
		CancelReviveAI();
		return;
	}
	UTrainGameData* Data = UTrainGameData::Get(this);
	const FTrainCompanionRow* Row = Data ? Data->FindCompanion(FName(*AIReviveTarget->GetCompanionKey())) : nullptr;
	const float Range = Row ? Row->ReviveRange : 350.f;
	if (FVector::Dist2D(GetActorLocation(), AIReviveTarget->GetActorLocation()) > Range
		|| FVector::Dist2D(GetActorLocation(), AIReviveStartLocation) > 60.f)
	{
		CancelReviveAI();
		return;
	}
	if (Now >= AIReviveEndTime)
	{
		ATrainAICompanion* Target = AIReviveTarget;
		bRevivingAI = false;
		AIReviveTarget = nullptr;
		AIReviveEndTime = -1.0;
		AIReviveTotal = 0.f;
		ATrainGameState* GS = GetWorld() ? GetWorld()->GetGameState<ATrainGameState>() : nullptr;
		if (GS && GS->IsInDungeon() && !GS->IsDungeonCleared())
		{
			// S4 统一倒地规则：副本内救起 AI 消耗 1 次队伍共享复活，满血复活。
			if (!GS->ConsumeDungeonRevive())
			{
				AddGameLog(TEXT("队伍复活次数已用完，无法救援"), FLinearColor(1.f, 0.4f, 0.3f));
				return;
			}
			Target->ReviveInDungeon();
			UE_LOG(LogTemp, Display, TEXT("[TrainDungeon] AI 救援完成：%s 救起 AI %s 剩余队伍复活=%d"), *GetHeroDisplayName().ToString(), *Target->GetCompanionDisplayName(), GS->DungeonRevivesRemaining);
		}
		else
		{
			Target->CompleteReviveFromPlayer();
		}
	}
}

void ATrainBaseHero::ServerTryReviveAI_Implementation()
{
	if (!HasAuthority() || IsDead())
	{
		return;
	}
	ATrainGameState* GS = GetWorld() ? GetWorld()->GetGameState<ATrainGameState>() : nullptr;
	if (!GS)
	{
		return;
	}
	UTrainGameData* Data = UTrainGameData::Get(this);
	ATrainAICompanion* Best = nullptr;
	float BestDist = 1e9f;
	for (ATrainAICompanion* C : GS->GetAICompanions())
	{
		if (!IsValid(C) || !C->IsPlayerReviveAvailable())
		{
			continue;
		}
		const FTrainCompanionRow* Row = Data ? Data->FindCompanion(FName(*C->GetCompanionKey())) : nullptr;
		const float Range = Row ? Row->ReviveRange : 350.f;
		const float D = FVector::Dist2D(GetActorLocation(), C->GetActorLocation());
		if (D <= Range && D < BestDist)
		{
			BestDist = D;
			Best = C;
		}
	}
	if (Best)
	{
		TryStartReviveAI(Best);
	}
}

void ATrainBaseHero::ResetAfterDeath()
{
	RestoreAtCheckpoint(SpawnLocation);
	AddGameLog(TEXT("英雄已重置"), FLinearColor(0.8f, 0.8f, 0.8f));
}

float ATrainBaseHero::GetDownedRemaining() const
{
	float Delay = 15.f;
	if (UTrainGameData* Data = UTrainGameData::Get(this))
	{
		Data->EnsureLoaded();
		if (const FTrainDungeonRow* Row = Data->FindDungeon(TEXT("Dungeon_S4")))
		{
			Delay = FMath::Max(0.1f, Row->ReviveDelaySeconds);
		}
	}
	return FMath::Max(0.f, Delay - DownedElapsed);
}

bool ATrainBaseHero::TrySelfRevive()
{
	if (!HasAuthority() || !IsDead() || !bDowned)
	{
		return false;
	}
	ATrainGameState* GS = GetWorld() ? GetWorld()->GetGameState<ATrainGameState>() : nullptr;
	if (!GS || !GS->IsInDungeon() || GS->IsDungeonCleared())
	{
		return false;
	}
	if (GetDownedRemaining() > 0.f)
	{
		AddGameLog(FString::Printf(TEXT("自救保护中，还需 %.1fs"), GetDownedRemaining()), FLinearColor(0.85f, 0.85f, 0.85f));
		return false;
	}
	if (GS->DungeonRevivesRemaining <= 0)
	{
		AddGameLog(TEXT("队伍复活次数已用完，无法复活"), FLinearColor(1.f, 0.4f, 0.3f));
		return false;
	}
	GS->ConsumeDungeonRevive();
	ReviveInDungeon();
	UE_LOG(LogTemp, Display, TEXT("[TrainDungeon] 玩家自救：%s 剩余队伍复活=%d"), *GetHeroDisplayName().ToString(), GS->DungeonRevivesRemaining);
	return true;
}

void ATrainBaseHero::ServerTrySelfRevive_Implementation()
{
	TrySelfRevive();
}

bool ATrainBaseHero::TryWorldRevive()
{
	if (!HasAuthority() || !IsDead() || bDowned)
	{
		return false;
	}
	const ATrainGameState* GS = GetWorld() ? GetWorld()->GetGameState<ATrainGameState>() : nullptr;
	if (GS && GS->IsInDungeon())
	{
		return false;
	}
	ResetAfterDeath();
	return true;
}

void ATrainBaseHero::ServerTryWorldRevive_Implementation()
{
	TryWorldRevive();
}

void ATrainBaseHero::ReviveInDungeon()
{
	if (!HasAuthority() || !IsDead())
	{
		return;
	}
	CancelReviveAI();
	CancelRescueHero();
	SetDead(false);
	DeadEndTime = -1.0;
	bDowned = false;
	DownedElapsed = 0.f;
	DownedStartTime = -1.0;
	// S4 3.7：复活后 100% 生命、无无敌，保留技能冷却（C 区倒计时不重置）与持续增益。
	if (UTrainAbilitySystemComponent* ASC = GetTrainASC())
	{
		const UTrainVitalAttributeSet* Vital = GetVitalAttributeSet();
		const float MaxHealth = Vital ? Vital->GetMaxHealth() : 1.f;
		ASC->SetNumericAttributeBase(UTrainVitalAttributeSet::GetHealthAttribute(), MaxHealth);
	}
	if (ATrainPlayerState* PS = GetPlayerState<ATrainPlayerState>())
	{
		PS->UpdateDowned(false, 0.f);
	}
	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->SetMovementMode(MOVE_Walking);
	}
	SyncSessionVitalsServer();
	AddGameLog(FString::Printf(TEXT("%s 已复活"), *GetHeroDisplayName().ToString()), FLinearColor(0.4f, 0.9f, 0.5f));
	UE_LOG(LogTemp, Display, TEXT("[TrainDungeon] 玩家复活：%s"), *GetHeroDisplayName().ToString());
}

void ATrainBaseHero::RestoreAtCheckpoint(const FVector& Location)
{
	CancelReviveAI();
	CancelRescueHero();
	SetDead(false);
	DeadEndTime = -1.0;
	LastBasicAttackTime = -1.0;
	StaminaRegenStartTime = -1.0;
	bDodgeAttackActive = false;
	bDowned = false;
	DownedElapsed = 0.f;
	DownedStartTime = -1.0;

	if (UTrainAbilitySystemComponent* ASC = GetTrainASC())
	{
		ASC->RemoveActiveGameplayEffectBySourceEffect(UTrainDodgeAttackStateEffect::StaticClass(), nullptr);
		ASC->RemoveActiveGameplayEffectBySourceEffect(UTrainInvincibleEffect::StaticClass(), nullptr);
		ASC->RemoveActiveGameplayEffectBySourceEffect(UTrainQCooldownEffect::StaticClass(), nullptr);
		const UTrainHeroDefinition* Def = GetHeroDefinition();
		const UTrainVitalAttributeSet* Vital = GetVitalAttributeSet();
		const float MaxHealth = (Vital && Vital->GetMaxHealth() > 0.f) ? Vital->GetMaxHealth() : (Def ? Def->MaxHealth : 1.f);
		const float MaxStamina = Def ? Def->MaxStamina : 0.f;
		ASC->SetNumericAttributeBase(UTrainVitalAttributeSet::GetHealthAttribute(), MaxHealth);
		ASC->SetNumericAttributeBase(UTrainHeroAttributeSet::GetMaxStaminaAttribute(), MaxStamina);
		ASC->SetNumericAttributeBase(UTrainHeroAttributeSet::GetStaminaAttribute(), MaxStamina);
	}

	SetActorLocationAndRotation(Location, SpawnRotation, false, nullptr, ETeleportType::TeleportPhysics);
	if (ATrainPlayerState* PS = GetPlayerState<ATrainPlayerState>())
	{
		PS->UpdateDowned(false, 0.f);
	}
	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->SetMovementMode(MOVE_Walking);
	}
	SyncSessionVitalsServer();
}

bool ATrainBaseHero::TryStartRescueHero(ATrainBaseHero* Target)
{
	if (!HasAuthority() || IsDead() || bDowned || !IsValid(Target) || Target == this)
	{
		return false;
	}
	if (!Target->IsDead() || !Target->IsDowned())
	{
		return false;
	}
	ATrainGameState* GS = GetWorld() ? GetWorld()->GetGameState<ATrainGameState>() : nullptr;
	if (!GS || !GS->IsInDungeon() || GS->IsDungeonCleared())
	{
		return false;
	}
	if (GS->DungeonRevivesRemaining <= 0)
	{
		AddGameLog(TEXT("队伍复活次数已用完，无法救援"), FLinearColor(1.f, 0.4f, 0.3f));
		return false;
	}
	UTrainGameData* Data = UTrainGameData::Get(this);
	Data->EnsureLoaded();
	const FTrainDungeonRow* Row = Data->FindDungeon(TEXT("Dungeon_S4"));
	const float Range = 350.f;
	const float HoldSeconds = Row ? FMath::Max(0.1f, Row->RescueHoldSeconds) : 1.5f;
	if (FVector::Dist2D(GetActorLocation(), Target->GetActorLocation()) > Range)
	{
		AddGameLog(TEXT("距离太远，无法救援队友"), FLinearColor(0.8f, 0.8f, 0.8f));
		return false;
	}
	if (bRescuingHero && RescueTarget.Get() == Target)
	{
		return true;
	}
	if (bRescuingHero)
	{
		ClearRescueState();
	}
	bRescuingHero = true;
	RescueTarget = Target;
	RescueElapsed = 0.0;
	RescueDuration = HoldSeconds;
	RescueProgress = 0.f;
	if (const ATrainPlayerState* TPS = Target->GetPlayerState<ATrainPlayerState>())
	{
		RescueTargetSlot = TPS->GetPlayerSlot();
	}
	else
	{
		RescueTargetSlot = -1;
	}
	AddGameLog(FString::Printf(TEXT("正在救援 %s…"), *Target->GetHeroDisplayName().ToString()), FLinearColor(0.55f, 0.75f, 1.f));
	UE_LOG(LogTemp, Display, TEXT("[TrainDungeon] 救援开始：%s -> %s"), *GetHeroDisplayName().ToString(), *Target->GetHeroDisplayName().ToString());
	return true;
}

void ATrainBaseHero::ClearRescueState()
{
	bRescuingHero = false;
	RescueProgress = 0.f;
	RescueTargetSlot = -1;
	RescueTarget = nullptr;
	RescueElapsed = 0.0;
}

void ATrainBaseHero::CancelRescueHero()
{
	if (!bRescuingHero)
	{
		return;
	}
	ClearRescueState();
}

void ATrainBaseHero::TickRescueServer(float DeltaSeconds)
{
	if (!bRescuingHero)
	{
		return;
	}
	ATrainBaseHero* Target = RescueTarget.Get();
	ATrainGameState* GS = GetWorld() ? GetWorld()->GetGameState<ATrainGameState>() : nullptr;
	if (IsDead() || bDowned || !IsValid(Target) || !Target->IsDead() || !Target->IsDowned() || !GS || !GS->IsInDungeon() || GS->DungeonRevivesRemaining <= 0)
	{
		AddGameLog(TEXT("救援被打断"), FLinearColor(0.95f, 0.55f, 0.25f));
		ClearRescueState();
		return;
	}
	UTrainGameData* Data = UTrainGameData::Get(this);
	Data->EnsureLoaded();
	const FTrainDungeonRow* Row = Data->FindDungeon(TEXT("Dungeon_S4"));
	const float Range = 350.f;
	if (FVector::Dist2D(GetActorLocation(), Target->GetActorLocation()) > Range)
	{
		AddGameLog(TEXT("救援被打断"), FLinearColor(0.95f, 0.55f, 0.25f));
		ClearRescueState();
		return;
	}
	RescueElapsed += DeltaSeconds;
	RescueProgress = FMath::Clamp(static_cast<float>(RescueElapsed / FMath::Max(0.05, static_cast<double>(RescueDuration))), 0.f, 1.f);
	if (RescueElapsed >= RescueDuration)
	{
		GS->ConsumeDungeonRevive();
		Target->ReviveInDungeon();
		UE_LOG(LogTemp, Display, TEXT("[TrainDungeon] 救援完成：%s 救起 %s 剩余队伍复活=%d"), *GetHeroDisplayName().ToString(), *Target->GetHeroDisplayName().ToString(), GS->DungeonRevivesRemaining);
		ClearRescueState();
	}
}

void ATrainBaseHero::ServerTryStartRescueHero_Implementation()
{
	if (!HasAuthority() || IsDead() || bDowned)
	{
		return;
	}
	ATrainGameState* GS = GetWorld() ? GetWorld()->GetGameState<ATrainGameState>() : nullptr;
	if (!GS || !GS->IsInDungeon() || GS->IsDungeonCleared())
	{
		return;
	}
	UTrainGameData* Data = UTrainGameData::Get(this);
	Data->EnsureLoaded();
	const FTrainDungeonRow* Row = Data->FindDungeon(TEXT("Dungeon_S4"));
	const float Range = 350.f;
	ATrainBaseHero* Best = nullptr;
	float BestDist = 1e9f;
	for (APlayerState* PSBase : GS->PlayerArray)
	{
		ATrainPlayerState* PS = Cast<ATrainPlayerState>(PSBase);
		if (!PS || PS == GetPlayerState() || !PS->IsDowned())
		{
			continue;
		}
		ATrainBaseHero* Other = PS->GetPawn() ? Cast<ATrainBaseHero>(PS->GetPawn()) : nullptr;
		if (!Other || !Other->IsDead() || !Other->IsDowned())
		{
			continue;
		}
		const float D = FVector::Dist2D(GetActorLocation(), Other->GetActorLocation());
		if (D <= Range && D < BestDist)
		{
			BestDist = D;
			Best = Other;
		}
	}
	if (Best)
	{
		TryStartRescueHero(Best);
	}
}

void ATrainBaseHero::ServerCancelRescueHero_Implementation()
{
	CancelRescueHero();
}

float ATrainBaseHero::GetRescueRemaining() const
{
	if (!bRescuingHero)
	{
		return 0.f;
	}
	return FMath::Max(0.f, static_cast<float>(RescueDuration) - static_cast<float>(RescueElapsed));
}

float ATrainBaseHero::GetRoleBonus(FName Stat) const
{
	return UTrainCombatLibrary::GetHeroRoleBonus(this, Stat);
}

float ATrainBaseHero::GetHealingPower() const
{
	// S5：治疗强度 = 面板（装备/强化/宝石/英勇）+ 定位加成（辅助 +0.20）。
	const float Panel = GetHeroAttributeSet() ? FMath::Max(0.f, static_cast<float>(GetHeroAttributeSet()->GetHealingPower())) : 0.f;
	return Panel + GetRoleBonus(TEXT("HealingPower"));
}

void ATrainBaseHero::RefreshRoleBonusServer()
{
	if (!HasAuthority())
	{
		return;
	}
	if (UTrainAbilitySystemComponent* ASC = GetTrainASC())
	{
		if (const UTrainHeroAttributeSet* Set = GetHeroAttributeSet())
		{
			// 属性保存面板值，定位加成由 GetHealingPower() 叠加（避免与成长快照 GE Override 重复/丢失）。
			ASC->SetNumericAttributeBase(Set->GetHealingPowerAttribute(), 0.f);
		}
	}
}

void ATrainBaseHero::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (HasAuthority())
	{
		TickServer(DeltaSeconds);
	}
}

void ATrainBaseHero::TickServer(float DeltaSeconds)
{
	const double Now = GetWorld()->GetTimeSeconds();
	if (IsDead())
	{
		if (bDowned)
		{
			DownedElapsed = DownedStartTime > 0.0 ? FMath::Max(0.f, static_cast<float>(Now - DownedStartTime)) : DownedElapsed;
			if (ATrainPlayerState* PS = GetPlayerState<ATrainPlayerState>())
			{
				PS->UpdateDowned(true, DownedElapsed);
			}
		}
		// S4：大世界与副本均不再自动重置（按 F 复活）。
		return;
	}
	TickDodgeAttackState();
	TickStaminaRegen(Now, DeltaSeconds);
	TickReviveAIServer(Now);
	TickRescueServer(DeltaSeconds);
	UpdateTargetServer(Now);
	SyncSessionVitalsServer();
}

void ATrainBaseHero::SyncSessionVitalsServer()
{
	ATrainPlayerState* PS = GetPlayerState<ATrainPlayerState>();
	const UTrainVitalAttributeSet* Vital = GetVitalAttributeSet();
	if (PS && Vital)
	{
		PS->UpdateSessionVitals(Vital->GetHealth(), Vital->GetMaxHealth(), !IsDead());
	}
}

void ATrainBaseHero::TickDodgeAttackState()
{
	if (!bDodgeAttackActive)
	{
		return;
	}
	if (!UTrainCombatLibrary::HasActiveEffect(GetTrainASC(), UTrainDodgeAttackStateEffect::StaticClass()))
	{
		bDodgeAttackActive = false;
		AddGameLog(TEXT("闪避攻击状态结束"), FLinearColor(0.7f, 0.7f, 0.7f));
	}
}

void ATrainBaseHero::EndDodgeAttackState()
{
	if (bDodgeAttackActive)
	{
		bDodgeAttackActive = false;
		AddGameLog(TEXT("闪避攻击状态结束"), FLinearColor(0.7f, 0.7f, 0.7f));
	}
	if (UTrainAbilitySystemComponent* ASC = GetTrainASC())
	{
		ASC->RemoveActiveGameplayEffectBySourceEffect(UTrainDodgeAttackStateEffect::StaticClass(), nullptr);
	}
}

void ATrainBaseHero::TickStaminaRegen(double Now, float DeltaSeconds)
{
	const UTrainHeroAttributeSet* HeroSet = GetHeroAttributeSet();
	UTrainAbilitySystemComponent* ASC = GetTrainASC();
	if (!HeroSet || !ASC)
	{
		return;
	}
	const float MaxStamina = HeroSet->GetMaxStamina();
	const float Stamina = HeroSet->GetStamina();
	if (Stamina < MaxStamina && Now >= StaminaRegenStartTime)
	{
		const FTrainSkillRow* DodgeRow = FindTrainSkill(this, TEXT("Dodge"));
		const float RegenPerSecond = DodgeRow ? DodgeRow->StaminaRegenPerSecond : 0.f;
		const float NewStamina = FMath::Min(MaxStamina, Stamina + RegenPerSecond * DeltaSeconds);
		ASC->SetNumericAttributeBase(UTrainHeroAttributeSet::GetStaminaAttribute(), NewStamina);
	}
}

void ATrainBaseHero::UpdateTargetServer(double Now)
{
	const float LockRange = GetLockRange();
	ATrainBaseEnemy* Best = IsValid(CurrentTarget) && CurrentTarget->IsAlive() ? CurrentTarget : nullptr;
	if (Best && FVector::Dist(GetActorLocation(), Best->GetActorLocation()) > LockRange)
	{
		Best = nullptr;
	}
	if (!Best)
	{
		float BestDistSq = LockRange * LockRange;
		for (TActorIterator<ATrainBaseEnemy> It(GetWorld()); It; ++It)
		{
			ATrainBaseEnemy* Enemy = *It;
			if (!IsValid(Enemy) || !Enemy->IsAlive())
			{
				continue;
			}
			const float DistSq = FVector::DistSquared(GetActorLocation(), Enemy->GetActorLocation());
			if (DistSq <= BestDistSq)
			{
				BestDistSq = DistSq;
				Best = Enemy;
			}
		}
	}
	if (CurrentTarget != Best)
	{
		CurrentTarget = Best;
	}
}

void ATrainBaseHero::FaceTarget(ATrainBaseEnemy* Target)
{
	if (!Target)
	{
		return;
	}
	FVector Dir = Target->GetActorLocation() - GetActorLocation();
	Dir.Z = 0.f;
	if (!Dir.IsNearlyZero())
	{
		SetActorRotation(Dir.Rotation());
	}
}

float ATrainBaseHero::GetDodgeAttackRemaining() const
{
	return UTrainCombatLibrary::GetEffectTimeRemaining(GetTrainASC(), UTrainDodgeAttackStateEffect::StaticClass());
}

float ATrainBaseHero::GetQCooldownRemaining() const
{
	return UTrainCombatLibrary::GetEffectTimeRemaining(GetTrainASC(), UTrainQCooldownEffect::StaticClass());
}

float ATrainBaseHero::GetInvincibleRemaining() const
{
	return UTrainCombatLibrary::GetEffectTimeRemaining(GetTrainASC(), UTrainInvincibleEffect::StaticClass());
}

bool ATrainBaseHero::HasDodgeAttackState() const
{
	return bDodgeAttackActive && UTrainCombatLibrary::HasActiveEffect(GetTrainASC(), UTrainDodgeAttackStateEffect::StaticClass());
}

float ATrainBaseHero::GetStamina() const
{
	const UTrainHeroAttributeSet* HeroSet = GetHeroAttributeSet();
	return HeroSet ? HeroSet->GetStamina() : 0.f;
}

void ATrainBaseHero::AddGameLog(const FString& Text, const FLinearColor& Color) const
{
	if (UWorld* World = GetWorld())
	{
		if (ATrainGameState* GS = World->GetGameState<ATrainGameState>())
		{
			GS->AddLog(Text, Color);
		}
	}
}
