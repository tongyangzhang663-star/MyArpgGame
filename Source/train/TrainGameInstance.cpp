#include "TrainGameInstance.h"
#include "TrainSession.h"
#include "Engine/Engine.h"

UTrainSessionSubsystem* UTrainGameInstance::GetTrainSession() const
{
	return const_cast<UTrainGameInstance*>(this)->GetSubsystem<UTrainSessionSubsystem>();
}

void UTrainGameInstance::Init()
{
	Super::Init();

	if (GEngine)
	{
		NetworkFailureHandle = GEngine->OnNetworkFailure().AddUObject(this, &UTrainGameInstance::HandleNetworkFailureInternal);
		TravelFailureHandle = GEngine->OnTravelFailure().AddUObject(this, &UTrainGameInstance::HandleTravelFailureInternal);
	}
}

void UTrainGameInstance::Shutdown()
{
	if (GEngine)
	{
		GEngine->OnNetworkFailure().Remove(NetworkFailureHandle);
		GEngine->OnTravelFailure().Remove(TravelFailureHandle);
	}
	NetworkFailureHandle.Reset();
	TravelFailureHandle.Reset();

	Super::Shutdown();
}

void UTrainGameInstance::HandleNetworkFailureInternal(UWorld* World, UNetDriver* NetDriver, ENetworkFailure::Type FailureType, const FString& ErrorString)
{
	if (UTrainSessionSubsystem* Session = GetTrainSession())
	{
		FString Message;
		const bool bHandled = Session->HandleEngineNetworkFailure(FailureType, ErrorString, Message);
		if (bHandled && !Message.IsEmpty())
		{
			UE_LOG(LogTemp, Display, TEXT("[TrainSession] 网络失败：%s"), *Message);
		}
	}
}

void UTrainGameInstance::HandleTravelFailureInternal(UWorld* World, ETravelFailure::Type FailureType, const FString& ErrorString)
{
	if (UTrainSessionSubsystem* Session = GetTrainSession())
	{
		FString Message;
		const bool bHandled = Session->HandleEngineTravelFailure(FailureType, ErrorString, Message);
		if (bHandled && !Message.IsEmpty())
		{
			UE_LOG(LogTemp, Display, TEXT("[TrainSession] 切换失败：%s"), *Message);
		}
	}
}
