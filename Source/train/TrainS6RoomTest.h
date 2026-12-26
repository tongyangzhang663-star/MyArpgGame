#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tickable.h"
#include "TrainProfile.h"
#include "TrainS6RoomTest.generated.h"

class APlayerController;
class ATrainPlayerController;
class ATrainBaseHero;
class ATrainGameState;
class ATrainPlayerState;
class UWorld;

/**
 * S6 联机击杀掉落与合成同步测试驱动（仅命令行显式启用，跨图存活）：
 *   -TrainS6RoomRole=Host|Client|Observer
 *   -TrainS6RoomAddress=127.0.0.1:7777
 *
 * Host：个人世界发测试包并分解 2 件 Ember → F 建房（大世界生成 3 类小怪）→ 接受 Client →
 *       房主英雄击杀 Mob_Melee（房主与在场客户端各自独立结算）→ 间隔后房主英雄? 由客户端英雄击杀 Mob_Ranged →
 *       对客户端重发 Mob_Melee 同一事件 RPC（幂等）→ 房主本地合成 Gem_Frost → 等待客户端完成合成/装备
 *       并上报新属性快照，验证房主端按新属性结算、双方档案互不影响 → 保活退出。
 * Client：个人世界发测试包/分解 5 件 Ember/合成 Gem_Frost → 加入房主世界 → 校验两次击杀各自独立到账
 *         （Melee：金币+训练碎片；Ranged：金币+精华碎片/宝石）→ 校验重复事件 RPC 不重复发放 →
 *         在房主世界经房主批准合成 Ember_Head 并装备 → 校验本机档案、复制回来的 PS 快照与英雄属性 → 退出。
 * Observer：未加入房主世界的旁观者进程，个人世界档案保持默认且全程无 WorldKill 事件（不补发）。
 */
UCLASS()
class TRAIN_API UTrainS6RoomTestSubsystem : public UGameInstanceSubsystem, public FTickableGameObject
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// FTickableGameObject
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool IsTickable() const override { return bActive && !bFinished; }

private:
	enum class ERole : uint8
	{
		None,
		Host,
		Client,
		Observer,
	};

	enum class EStage : uint8
	{
		Start,
		// Host
		HostWaitPersonal,
		HostReleaseF,
		HostWaitHosting,
		HostWaitApplicant,
		HostWaitJoined,
		HostWaitBeforeKill,
		HostKillMelee,
		HostWaitBeforeRanged,
		HostKillRanged,
		HostWaitBeforeDup,
		HostSendDuplicate,
		HostWaitBeforeSynth,
		HostLocalSynthesize,
		HostWaitClientSynced,
		HostKeepAlive,
		// Client
		ClientWaitPersonal,
		ClientWaitApplicant,
		ClientWaitAccepted,
		ClientWaitMeleeDrop,
		ClientWaitRangedDrop,
		ClientWaitDupWindow,
		ClientSubmitHostSynth,
		ClientWaitHostSynth,
		ClientSubmitHostEquip,
		ClientWaitHostEquip,
		ClientWaitSnapshot,
		ClientKeepAlive,
		// Observer
		ObsWaitPersonal,
		ObsWait,
		ObsCheck,
	};

	void Enter(EStage NewStage, float TimeoutSeconds);
	void TickHost();
	void TickClient();
	void TickObserver();

	void Check(bool bCondition, const FString& What);
	void Finish();
	FString RoleTag() const;
	FString GetOwnProfile() const;
	ATrainPlayerController* GetLocalPC() const;
	APlayerController* FindPlayerControllerByProfile(const FString& ProfileId) const;
	bool HasMemberWithProfile(const FString& ProfileId, bool* bOutIsHost = nullptr) const;
	ATrainBaseHero* GetHeroForPC(APlayerController* PC) const;
	int32 FindApplicantSlot(const FString& ProfileId) const;
	void SendKey(const FKey Key, bool bPressed);

	ERole Role = ERole::None;
	EStage Stage = EStage::Start;
	double StageStart = 0.0;
	double StageTimeout = 30.0;
	double ActiveStart = 0.0;
	double ApplicantSeenAt = 0.0;
	double DupWindowStart = 0.0;
	int32 PassCount = 0;
	int32 FailCount = 0;
	bool bActive = false;
	bool bFinished = false;
	FString Address;

	// Host 状态
	FString HostMeleeClientEventId;
	int32 HostGoldBeforeMelee = 0;
	int32 HostTrainShardBeforeMelee = 0;
	int32 HostGoldAfterMelee = 0;
	int32 HostTrainShardAfterMelee = 0;
	int32 HostGoldBeforeRanged = 0;
	int32 HostEssenceShardBeforeRanged = 0;
	int32 HostTrainShardBeforeRanged = 0;
	int32 HostBagBeforeRanged = 0;
	int32 HostMailboxBeforeRanged = 0;
	int32 HostGoldAfterRanged = 0;
	int32 HostEssenceShardAfterRanged = 0;
	int32 HostTrainShardAfterRanged = 0;
	int32 HostBagAfterRanged = 0;
	int32 HostMailboxAfterRanged = 0;
	int32 HostGoldBeforeSynth = 0;
	int32 HostSynthShardBeforeSynth = 0;
	int32 HostGemFlameBeforeSynth = 0;
	int32 HostGemFrostBeforeSynth = 0;
	int32 HostBagBeforeSynth = 0;
	int32 HostGoldAfterSynth = 0;
	int32 HostEssenceShardAfterSynth = 0;
	int32 HostTrainShardAfterSynth = 0;
	int32 HostSynthShardAfterSynth = 0;
	int32 HostGemFlameAfterSynth = 0;
	int32 HostGemFrostAfterSynth = 0;
	int32 HostBagAfterSynth = 0;
	int32 HostMailboxAfterSynth = 0;
	int32 HostEventsAfterSynth = 0;
	int64 HostRevisionAfterSynth = 0;

	// Client 状态
	int32 ClientBaseGold = 0;
	int32 ClientBaseTrainingShard = 0;
	int32 ClientBaseEssenceShard = 0;
	int32 ClientBaseBag = 0;
	int32 ClientBaseMailbox = 0;
	int32 ClientBaseEvents = 0;
	int32 ClientMeleeGold = 0;
	int32 ClientMeleeTrainingShard = 0;
	int32 ClientMeleeEssenceShard = 0;
	int32 ClientMeleeBag = 0;
	int32 ClientMeleeMailbox = 0;
	int32 ClientMeleeEvents = 0;
	int64 ClientMeleeRevision = 0;
	FString ClientMeleeLastMsg;
	int32 ClientRangedGold = 0;
	int32 ClientRangedTrainingShard = 0;
	int32 ClientRangedEssenceShard = 0;
	int32 ClientRangedBag = 0;
	int32 ClientRangedMailbox = 0;
	int32 ClientRangedEvents = 0;
	int64 ClientRangedRevision = 0;
	FString ClientRangedLastMsg;
	int32 ClientSynthGoldBefore = 0;
	int32 ClientSynthTrainingShardBefore = 0;
	int32 ClientSynthSynthShardBefore = 0;
	int32 ClientSynthBagBefore = 0;
	FString ClientSynthHeadInstanceId;
	float ClientAffixValue = 0.f;

	// Observer 状态
	int64 ObsStartRevision = 0;
};
