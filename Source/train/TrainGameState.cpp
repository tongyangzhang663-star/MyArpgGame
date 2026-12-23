#include "TrainGameState.h"
#include "TrainBaseEnemy.h"
#include "EngineUtils.h"
#include "Net/UnrealNetwork.h"

ATrainGameState::ATrainGameState()
{
	PrimaryActorTick.bCanEverTick = true;
}

void ATrainGameState::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (DamageNumbers.Num() > 0)
	{
		TrimDamageNumbers();
	}
}

void ATrainGameState::BeginPlay()
{
	Super::BeginPlay();

	if (HasAuthority())
	{
		for (TActorIterator<ATrainBaseEnemy> It(GetWorld()); It; ++It)
		{
			RegisterEnemy(*It);
		}
	}
}

void ATrainGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(ATrainGameState, LogEntries);
	DOREPLIFETIME(ATrainGameState, Enemies);
}

void ATrainGameState::RegisterEnemy(ATrainBaseEnemy* Enemy)
{
	if (HasAuthority() && Enemy && !Enemies.Contains(Enemy))
	{
		Enemies.Add(Enemy);
	}
}

void ATrainGameState::UnregisterEnemy(ATrainBaseEnemy* Enemy)
{
	if (HasAuthority() && Enemy)
	{
		Enemies.Remove(Enemy);
	}
}

void ATrainGameState::AddLog(const FString& Text, const FLinearColor& Color)
{
	// 只在服务器追加，客户端通过复制 LogEntries 获得同一份最近 5 条日志，
	// 避免"复制 + Multicast"两条路径造成客户端日志重复。
	if (!HasAuthority())
	{
		return;
	}

	FTrainLogEntry& Entry = LogEntries.AddDefaulted_GetRef();
	Entry.Text = Text;
	Entry.Color = Color;
	Entry.TimeSeconds = GetWorld()->GetTimeSeconds();
	while (LogEntries.Num() > 5)
	{
		LogEntries.RemoveAt(0);
	}
}

void ATrainGameState::AddDamageNumber(const FVector& WorldLocation, int32 Amount, int32 Kind)
{
	if (HasAuthority())
	{
		MulticastDamageNumber(WorldLocation, Amount, Kind);
	}
}

void ATrainGameState::MulticastDamageNumber_Implementation(const FVector& WorldLocation, int32 Amount, int32 Kind)
{
	FTrainDamageNumberEntry& Entry = DamageNumbers.AddDefaulted_GetRef();
	Entry.WorldLocation = WorldLocation;
	Entry.Amount = Amount;
	Entry.Kind = Kind;
	Entry.SpawnTime = GetWorld()->GetTimeSeconds();
	Entry.Lifetime = 0.9f;
	TrimDamageNumbers();
}

void ATrainGameState::TrimDamageNumbers()
{
	const float Now = GetWorld()->GetTimeSeconds();
	DamageNumbers.RemoveAll([Now](const FTrainDamageNumberEntry& Entry)
	{
		return Now - Entry.SpawnTime > Entry.Lifetime;
	});
}
