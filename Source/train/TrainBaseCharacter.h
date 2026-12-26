#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "AbilitySystemInterface.h"
#include "GenericTeamAgentInterface.h"
#include "TrainBaseCharacter.generated.h"

class UTrainAbilityComponent;
class UTrainVitalAttributeSet;
class UTrainHeroAttributeSet;
class UTrainAbilitySystemComponent;

/**
 * 所有角色（英雄、敌人）的薄基类。
 * 负责：胶囊体/移动/占位表现宿主、通用队伍接口、死亡标记、ASC 访问入口。
 * 不负责：输入、相机、能力逻辑、AI、属性存储、UI、存档。
 */
UCLASS(Abstract)
class TRAIN_API ATrainBaseCharacter : public ACharacter, public IAbilitySystemInterface, public IGenericTeamAgentInterface
{
	GENERATED_BODY()

public:
	ATrainBaseCharacter();

	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// IAbilitySystemInterface
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;

	// IGenericTeamAgentInterface
	virtual FGenericTeamId GetGenericTeamId() const override { return FGenericTeamId(TeamId); }

	UTrainAbilitySystemComponent* GetTrainASC() const;
	const UTrainVitalAttributeSet* GetVitalAttributeSet() const;
	const UTrainHeroAttributeSet* GetHeroAttributeSet() const;
	virtual UTrainAbilityComponent* GetAbilityComponent() const;

	bool IsAlive() const { return !bDead; }
	bool IsDead() const { return bDead; }

	/** 服务器：伤害结算后生命归零时由统一战斗管线调用（子类按自身规则覆写）。 */
	virtual void HandleDeath() {}

	/** 服务器时间点是否处于无敌状态（闪避无敌帧等）。 */
	virtual bool IsInvincibleAt(double ServerTime) const { return false; }

	/** 服务器：闪避成功通知（由攻击结算管线统一调用）。 */
	virtual void NotifyDodgeSuccess() {}

	/** 服务器：受到有效伤害后通知（如玩家复活 AI 读条被打断）。 */
	virtual void OnDamaged(float Amount) {}

protected:
	void SetDead(bool bNewDead);
	void SyncDeadTag();

	UFUNCTION()
	void OnRep_Dead();

	/** 通用表现占位：圆柱网格（后续由定义资产替换为骨骼网格与 AnimBP）。 */
	UPROPERTY(VisibleAnywhere, Category = "Train|Visual")
	TObjectPtr<UStaticMeshComponent> PlaceholderMesh;

	UPROPERTY(EditDefaultsOnly, Category = "Train|Team")
	int32 TeamId = 0;

	UPROPERTY(ReplicatedUsing = OnRep_Dead)
	bool bDead = false;
};
