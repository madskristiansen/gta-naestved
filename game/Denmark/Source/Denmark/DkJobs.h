#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DkJobs.generated.h"

/** The aim of the game: earn money by honest work and buy the town, place by place. What is for sale, the bus stops and the round trip come from jobs.json.gz (pipeline/jobs.py). J opens the list. */
UCLASS() class ADkJobs : public AActor
{
	GENERATED_BODY()
public:
	ADkJobs() { PrimaryActorTick.bCanEverTick = true; } virtual void BeginPlay() override; virtual void Tick(float Dt) override; static ADkJobs* Get(const UObject* C); static FString Kr(int64 K);
	enum EJob { None, Parcel, Taxi, Bus, Fly };
	struct FPlace { FString Name, Say; FVector2D EN; int32 Price = 0; float R = 50; bool bMine = false; }; TArray<FPlace> Sale; int64 Money = 1000; int32 Page = 0; /* 0 shut, 1 jobs, 2 what is for sale */
	int32 Owned() const; int32 Income() const; bool Working() const { return Job != None; } bool Owns(const TCHAR* Name) const;
	/** J, and the number keys while the list is open. */ void Toggle() { Page = Page ? 0 : 1; } bool Key(int32 N); void Lines(TArray<FString>& L) const; void Status(TArray<FString>& L) const; FString Prompt() const;
	/** Where to go now; false if there is nowhere. */ bool Target(FVector& P, FString& Text) const; /** Adds to the money and saves it. */ void Earn(int64 K); float BoxT = 0; TArray<FString> Box; /** Drives the test; true while the car should drive itself along the route. */ bool Test(class ADkPlayerController* PC, float Dt);
private:
	struct FStop { FVector2D EN, Kerb; FString Name; }; TArray<FStop> Stops; int32 At = 0; EJob Job = None; int32 Pay = 0, Got = 0, Bumps = 0, Fined = -1; float Left = -1, Hold = 0, Time = 0, Board = -1, Inc = 0, VT = 0, WorstA = 0; FString What; FVector2D Was = FVector2D::ZeroVector; bool bWas = false;
	TArray<TWeakObjectPtr<class ADkPerson>> Folk; TArray<FVector2D> Halts, Tour; TArray<FString> TourName; TArray<FPlace> Never; FVector2D Air = FVector2D::ZeroVector; bool bCalled = false;
	bool Start(EJob J); bool Address(const FVector2D& From, float Min, float Max, FStop& S) const; bool Snap(const FVector2D& P, FStop& S) const; bool Lead(); void Arrived(); void Finish(); void NoRoute(); void Fail(const FString& Why); void Send(); void Call(int32 N); void Say(const TCHAR* K); void Tell(std::initializer_list<FString> L, float Sec = 7); void Save() const; int32 Here() const; void Buy(int32 I); TArray<int32> Order() const; class ADkPlayerController* PC() const; static int32 BusModel(); bool N2(const FVector2D& A, const FVector2D& B, TArray<FVector2D>& R, TArray<int32>& E, float& M, float& S) const;
};
