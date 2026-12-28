#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DkUpdate.generated.h"

/** Asks GitHub at start, every 20 minutes and on the key U whether there is a newer version, offers it, downloads the changed parts and hands over to Update.ps1, which swaps the files once the game has closed. */
UCLASS() class ADkUpdate : public AActor
{
	GENERATED_BODY()
public:
	virtual void BeginPlay() override; virtual void EndPlay(const EEndPlayReason::Type R) override; static FString Version(); /** Where the world that is open to everybody is now: told along with the newest version, so it can move. Empty when there is none. */ static FString Server(); static ADkUpdate* Get(const UObject* C); /** Asks for the newest version now. bShow: the player asked, so always answer on screen; otherwise only a notice in the corner. */ void Check(bool bShow); /** The newer version, or empty. */ FString Newer() const { return Todo.Num() && !bBusy ? NewVersion : FString(); }
private:
	struct FPart { FString Name, Url, Sha, Part, From; int64 Size = 0; }; /* Part, From: a patch for that part, made from that older one */ TMap<FString, FPart> Full; FString Local; /** Builds the changed files of a patch in Update/new from the installed ones. Returns what went wrong. */ static FString Apply(const FString& Patch, const FString& Root, const FString& To); void Next(bool bGot); TArray<FPart> Todo; FString NewText, NewVersion, Notes; int32 At = 0; int64 Total = 0, Done = 0; FString Line; bool bBusy = false, bAuto = false, bShow = true, bAsking = false, bQuietStart = false; FTimerHandle Again; void Tell(const FString& S); TSharedPtr<class SWidget> Box; TSharedPtr<class IHttpRequest, ESPMode::ThreadSafe> Req; static FString Root(); static FString Dir(); void Got(const FString& Text); void Ask(); void Close(); void Load(); void Finish(); void Fail(const TCHAR* Why);
};
