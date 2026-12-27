#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DkUpdate.generated.h"

/** Asks GitHub at start whether there is a newer version, offers it, downloads the changed parts and hands over to Update.ps1, which swaps the files once the game has closed. */
UCLASS() class ADkUpdate : public AActor
{
	GENERATED_BODY()
public:
	virtual void BeginPlay() override; virtual void EndPlay(const EEndPlayReason::Type R) override; static FString Version();
private:
	struct FPart { FString Name, Url, Sha; int64 Size = 0; }; TArray<FPart> Todo; FString NewText, NewVersion, Notes; int32 At = 0; int64 Total = 0, Done = 0; FString Line; bool bBusy = false, bAuto = false; TSharedPtr<class SWidget> Box; TSharedPtr<class IHttpRequest, ESPMode::ThreadSafe> Req; static FString Root(); static FString Dir(); void Got(const FString& Text); void Ask(); void Close(); void Load(); void Finish(); void Fail(const TCHAR* Why);
};
