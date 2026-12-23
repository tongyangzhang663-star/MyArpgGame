#include "TrainEnemies.h"
#include "TrainDataAssets.h"

ATrainMob::ATrainMob()
{
	EnemyDefinitionClass = UTrainMobDefinition::StaticClass();
}

ATrainBoss::ATrainBoss()
{
	EnemyDefinitionClass = UTrainBossDefinition::StaticClass();
}
