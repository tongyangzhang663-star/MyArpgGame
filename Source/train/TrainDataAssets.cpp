#include "TrainDataAssets.h"
#include "TrainAbilities.h"

UTrainHeroDefinition::UTrainHeroDefinition()
{
	HeroId = TEXT("Hero01");
	DisplayName = FText::FromString(TEXT("Hero01"));
	DefaultAbilities = {
		UTrainBasicAttackAbility::StaticClass(),
		UTrainQSkillAbility::StaticClass(),
		UTrainDodgeAbility::StaticClass()
	};
}

UTrainHero01Definition::UTrainHero01Definition()
{
	HeroId = TEXT("Hero01");
	DisplayName = FText::FromString(TEXT("Hero01"));
}

UTrainHero02Definition::UTrainHero02Definition()
{
	HeroId = TEXT("Hero02");
	DisplayName = FText::FromString(TEXT("Hero02"));
}

UTrainEnemyDefinition::UTrainEnemyDefinition()
{
	EnemyId = TEXT("Mob");
	DisplayName = FText::FromString(TEXT("Mob"));
	MaxHealth = 1000.f;
	TeamId = 1;
	AttackRange = 0.f;
	AttackInterval = 0.f;
	AttackWindup = 0.f;
	AttackDamage = 0.f;
	ResetDelay = TrainCombatConfig::DummyResetDelay;
}

UTrainDummyDefinition::UTrainDummyDefinition()
{
	EnemyId = TEXT("TrainingDummy");
	DisplayName = FText::FromString(TEXT("训练假人"));
	MaxHealth = TrainCombatConfig::DummyMaxHealth;
	AttackRange = TrainCombatConfig::DummyAttackRange;
	AttackInterval = TrainCombatConfig::DummyAttackInterval;
	AttackWindup = TrainCombatConfig::DummyWindup;
	AttackDamage = TrainCombatConfig::DummyAttackDamage;
	ResetDelay = TrainCombatConfig::DummyResetDelay;
}

UTrainMobDefinition::UTrainMobDefinition()
{
	EnemyId = TEXT("Mob");
	DisplayName = FText::FromString(TEXT("小怪"));
	MaxHealth = 1000.f;
}

UTrainBossDefinition::UTrainBossDefinition()
{
	EnemyId = TEXT("Boss");
	DisplayName = FText::FromString(TEXT("Boss"));
	MaxHealth = 1000.f;
}
