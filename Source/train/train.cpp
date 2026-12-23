// Fill out your copyright notice in the Description page of Project Settings.

#include "train.h"
#include "Modules/ModuleManager.h"
#include "AbilitySystemGlobals.h"

class FTrainModule : public FDefaultGameModuleImpl
{
public:
	virtual void StartupModule() override
	{
		FDefaultGameModuleImpl::StartupModule();
		// GAS 全局数据（GameplayCue / Tag 等）在服务器与客户端都需要初始化。
		UAbilitySystemGlobals::Get().InitGlobalData();
	}
};

IMPLEMENT_PRIMARY_GAME_MODULE( FTrainModule, train, "train" );
