#include "TrainDataAssets.h"
#include "TrainAbilities.h"

// S2：运行期定义由 UTrainGameData 依据 Content/Data/Tables/*.csv 填充；
// 这里的构造默认值只保证对象可用，不再承载玩法数值。

UTrainHeroDefinition::UTrainHeroDefinition()
{
	HeroId = TEXT("Hero01");
	DisplayName = FText::FromString(TEXT("Hero01"));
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
}

UTrainDummyDefinition::UTrainDummyDefinition()
{
	EnemyId = TEXT("TrainingDummy");
	DisplayName = FText::FromString(TEXT("训练假人"));
}

UTrainMobDefinition::UTrainMobDefinition()
{
	EnemyId = TEXT("Mob");
	DisplayName = FText::FromString(TEXT("小怪"));
}

UTrainBossDefinition::UTrainBossDefinition()
{
	EnemyId = TEXT("Boss");
	DisplayName = FText::FromString(TEXT("Boss"));
}
