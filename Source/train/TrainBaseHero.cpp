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
#include "TrainCombatConfig.h"
#include "TrainCombatLibrary.h"
#include "TrainDataAssets.h"
#include "TrainEquipmentComponent.h"
#include "TrainGameplayEffects.h"
#include "TrainGameplayTags.h"
#include "TrainGameState.h"
#include "TrainInputConfig.h"
#include "TrainPlayerController.h"
#include "TrainPlayerState.h"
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
	FollowCamera->FieldOfView = TrainCombatConfig::CameraFOV;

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
}

const UTrainHeroDefinition* ATrainBaseHero::GetHeroDefinition() const
{
	return HeroDefinitionClass ? GetDefault<UTrainHeroDefinition>(HeroDefinitionClass) : nullptr;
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

	if (HasAuthority())
	{
		if (const UTrainHeroDefinition* Def = GetHeroDefinition())
		{
			TeamId = Def->TeamId;
			if (UCharacterMovementComponent* Move = GetCharacterMovement())
			{
				Move->MaxWalkSpeed = Def->MoveSpeed;
			}
			if (FollowCamera)
			{
				FollowCamera->FieldOfView = Def->CameraFOV;
			}
			PS->EnsureHeroAttributesInitialized(Def);
			if (AbilityComponent)
			{
				AbilityComponent->GrantAbilities(Def->DefaultAbilities, PS);
			}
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
	AddControllerYawInput(LookValue.X);
	AddControllerPitchInput(LookValue.Y);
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
	if (LastBasicAttackTime >= 0.0 && Now - LastBasicAttackTime < TrainCombatConfig::AttackInterval)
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
	if (FVector::Dist2D(GetActorLocation(), Target->GetActorLocation()) > TrainCombatConfig::AttackRange)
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

	UpdateTargetServer(GetWorld()->GetTimeSeconds());
	ATrainBaseEnemy* Target = CurrentTarget;
	if (!IsValid(Target) || !Target->IsAlive())
	{
		AddGameLog(TEXT("攻击落空：无目标"), FLinearColor(0.8f, 0.8f, 0.8f));
		return;
	}
	if (FVector::Dist2D(GetActorLocation(), Target->GetActorLocation()) > TrainCombatConfig::AttackRange)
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
	if (GetStamina() < TrainCombatConfig::DodgeStaminaCost)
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
	if (FVector::Dist2D(GetActorLocation(), Target->GetActorLocation()) > TrainCombatConfig::AttackRange)
	{
		return;
	}

	const bool bUseDodgeAttack = bDodgeAttackActive
		&& UTrainCombatLibrary::HasActiveEffect(ASC, UTrainDodgeAttackStateEffect::StaticClass());
	const float Amount = bUseDodgeAttack ? TrainCombatConfig::EnhancedAttackDamage : TrainCombatConfig::BasicAttackDamage;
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
	if (FVector::Dist2D(GetActorLocation(), Target->GetActorLocation()) > TrainCombatConfig::AttackRange)
	{
		return;
	}

	FaceTarget(Target);
	UTrainCombatLibrary::ApplyDamage(ASC, Target->GetTrainASC(), TrainCombatConfig::QDamage, TrainGameplayTags::Damage_Hero_Q);
	UTrainCombatLibrary::ApplyEffectToSelf(ASC, UTrainQCooldownEffect::StaticClass(), this);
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

	// 耐力由 GA 的 Cost GE（UTrainDodgeCostEffect）扣除；这里只施加无敌帧并重置耐力恢复延迟。
	UTrainCombatLibrary::ApplyEffectToSelf(ASC, UTrainInvincibleEffect::StaticClass(), this);
	StaminaRegenStartTime = GetWorld()->GetTimeSeconds() + TrainCombatConfig::StaminaRegenDelay;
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
	UTrainCombatLibrary::ApplyEffectToSelf(ASC, UTrainDodgeAttackStateEffect::StaticClass(), this);
	bDodgeAttackActive = true;
	AddGameLog(TEXT("闪避攻击已触发"), FLinearColor(1.f, 0.72f, 0.15f));
}

void ATrainBaseHero::HandleDeath()
{
	if (!HasAuthority() || IsDead())
	{
		return;
	}
	SetDead(true);
	DeadEndTime = GetWorld()->GetTimeSeconds() + TrainCombatConfig::HeroResetDelay;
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
	AddGameLog(TEXT("英雄阵亡"), FLinearColor(1.f, 0.3f, 0.3f));
}

void ATrainBaseHero::ResetAfterDeath()
{
	SetDead(false);
	DeadEndTime = -1.0;
	LastBasicAttackTime = -1.0;
	StaminaRegenStartTime = -1.0;
	bDodgeAttackActive = false;

	if (UTrainAbilitySystemComponent* ASC = GetTrainASC())
	{
		ASC->RemoveActiveGameplayEffectBySourceEffect(UTrainDodgeAttackStateEffect::StaticClass(), nullptr);
		ASC->RemoveActiveGameplayEffectBySourceEffect(UTrainInvincibleEffect::StaticClass(), nullptr);
		ASC->RemoveActiveGameplayEffectBySourceEffect(UTrainQCooldownEffect::StaticClass(), nullptr);
		const UTrainHeroDefinition* Def = GetHeroDefinition();
		const float MaxHealth = Def ? Def->MaxHealth : TrainCombatConfig::HeroMaxHealth;
		const float MaxStamina = Def ? Def->MaxStamina : TrainCombatConfig::HeroMaxStamina;
		ASC->SetNumericAttributeBase(UTrainVitalAttributeSet::GetMaxHealthAttribute(), MaxHealth);
		ASC->SetNumericAttributeBase(UTrainVitalAttributeSet::GetHealthAttribute(), MaxHealth);
		ASC->SetNumericAttributeBase(UTrainHeroAttributeSet::GetMaxStaminaAttribute(), MaxStamina);
		ASC->SetNumericAttributeBase(UTrainHeroAttributeSet::GetStaminaAttribute(), MaxStamina);
	}

	SetActorLocationAndRotation(SpawnLocation, SpawnRotation, false, nullptr, ETeleportType::TeleportPhysics);
	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->SetMovementMode(MOVE_Walking);
	}
	AddGameLog(TEXT("英雄已重置"), FLinearColor(0.8f, 0.8f, 0.8f));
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
		if (DeadEndTime > 0.0 && Now >= DeadEndTime)
		{
			ResetAfterDeath();
		}
		return;
	}
	TickDodgeAttackState();
	TickStaminaRegen(Now, DeltaSeconds);
	UpdateTargetServer(Now);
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
		const float NewStamina = FMath::Min(MaxStamina, Stamina + TrainCombatConfig::StaminaRegenPerSecond * DeltaSeconds);
		ASC->SetNumericAttributeBase(UTrainHeroAttributeSet::GetStaminaAttribute(), NewStamina);
	}
}

void ATrainBaseHero::UpdateTargetServer(double Now)
{
	ATrainBaseEnemy* Best = IsValid(CurrentTarget) && CurrentTarget->IsAlive() ? CurrentTarget : nullptr;
	if (Best && FVector::Dist(GetActorLocation(), Best->GetActorLocation()) > TrainCombatConfig::LockRange)
	{
		Best = nullptr;
	}
	if (!Best)
	{
		float BestDistSq = TrainCombatConfig::LockRange * TrainCombatConfig::LockRange;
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
