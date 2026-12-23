#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "TrainGameState.generated.h"

class ATrainBaseEnemy;

USTRUCT(BlueprintType)
struct FTrainLogEntry
{
	GENERATED_BODY()

	UPROPERTY()
	FString Text;

	UPROPERTY()
	FLinearColor Color = FLinearColor::White;

	UPROPERTY()
	float TimeSeconds = 0.f;
};

USTRUCT(BlueprintType)
struct FTrainDamageNumberEntry
{
	GENERATED_BODY()

	FVector WorldLocation = FVector::ZeroVector;
	int32 Amount = 0;
	int32 Kind = 0; // 0 普通，1 闪避攻击，2 技能一
	float SpawnTime = 0.f;
	float Lifetime = 0.9f;
};

UCLASS()
class TRAIN_API ATrainGameState : public AGameStateBase
{
	GENERATED_BODY()

public:
	ATrainGameState();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** 服务器调用：广播一条事件日志（同时更新服务器本地与所有客户端）。 */
	void AddLog(const FString& Text, const FLinearColor& Color);

	/** 服务器调用：广播一个伤害数字。 */
	void AddDamageNumber(const FVector& WorldLocation, int32 Amount, int32 Kind);

	UFUNCTION(NetMulticast, Reliable)
	void MulticastDamageNumber(const FVector& WorldLocation, int32 Amount, int32 Kind);

	/** 服务器：注册/注销敌人（可在任意时刻由敌人 BeginPlay/EndPlay 调用，去重）。 */
	void RegisterEnemy(ATrainBaseEnemy* Enemy);
	void UnregisterEnemy(ATrainBaseEnemy* Enemy);

	/** 场景内已注册的敌人列表（复制到客户端，供 HUD/测试查询）。 */
	const TArray<TObjectPtr<ATrainBaseEnemy>>& GetEnemies() const { return Enemies; }

	UPROPERTY(Replicated)
	TArray<FTrainLogEntry> LogEntries;

	/** 本客户端本地维护的飘字列表（由 Multicast 填充，按本地时间淡出）。 */
	TArray<FTrainDamageNumberEntry> DamageNumbers;

	/** 场景内敌人注册表（服务器注册，复制到客户端）。 */
	UPROPERTY(Replicated)
	TArray<TObjectPtr<ATrainBaseEnemy>> Enemies;

private:
	void TrimDamageNumbers();
};
