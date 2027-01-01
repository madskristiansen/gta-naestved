#pragma once
#include "CoreMinimal.h"
#include "Components/SynthComponent.h"
#include "GameFramework/Actor.h"
#include "DkPolice.generated.h"

/** Siren: two tones, or a quick rise and fall when close behind. Made by calculation, no recording. */
UCLASS() class UDkSiren : public USynthComponent
{
	GENERATED_BODY()
public:
	UDkSiren(const FObjectInitializer& O); TAtomic<bool> bFast{ false };
protected:
	virtual bool Init(int32& SampleRate) override; virtual int32 OnGenerateAudio(float* Out, int32 N) override;
private:
	float Rate = 48000, Ph = 0, L = 0; double T = 0;
};

/** The local police: a patrol among the traffic, what it sees or is told about, the chase, and fines after the real Danish rates. */
UCLASS() class ADkPolice : public AActor
{
	GENERATED_BODY()
public:
	enum EWhat { Speeding, Person, Crash, House, Theft, Num };
	ADkPolice() { PrimaryActorTick.bCanEverTick = true; } virtual void BeginPlay() override; virtual void Tick(float Dt) override; static ADkPolice* Get(const UObject* C);
	/** Something punishable happened; Seen: a patrol saw it, else somebody has to ring first. */ void Report(EWhat W, bool bSeen = false); /** They give up. */ void Forget() { Clear(); }
	/** Paints a road car as a patrol car, with lamps. */ static void Livery(class ADkRoadCar* A); static void Livery(class ADkCar* A);
	struct FFine { int32 Kr = 0; int32 What = 0; /* 0 fine, 1 klip, 2 betinget, 3 ubetinget */ bool bMad = false; }; static FFine Speed(int32 Limit, float Kmh);
	int32 Wanted = 0; bool bSee = false; float Unseen = 0, BoxT = 0; TArray<FString> Box; FString Station; int32 Paid = 0, Klip = 0; TArray<FVector2D> Cars() const; void Test(class ADkPlayerController* PC, float Dt);
	bool Jailed() const { return Jail >= 0; } int32 OnFoot() const { return Cops.Num(); }
private:
	/** An officer out of the car. Runs for whom they see, else after the trail that one left. */ struct FCop { TWeakObjectPtr<class ADkPerson> P; TWeakObjectPtr<class ADkRoadCar> Car; FVector To; int32 I = 0; float T = 0, Look = 0, Side = 0, Way = 1, Grab = 0, Talk = 6, Back = 0, Wait = 0, StillT = 0; FVector Still = FVector::ZeroVector; bool bSee = false; }; TArray<FCop> Cops; TArray<FVector> Trail; float FootT = 0; bool bRan = false, bGrab = false; int32 Shift = 0;
	void Foot(class ADkPlayerController* PC, APawn* Me, class ADkCar* Car, bool bFly, float Dt); void GetOut(class ADkRoadCar* A, bool bInCar); FVector Door(const class ADkRoadCar* A, int32 I) const; void TestFoot(class ADkPlayerController* PC, float Dt);
	bool bCleared = false; void Flash(TArray<TObjectPtr<class UMaterialInstanceDynamic>>& M, TArray<TObjectPtr<class UPointLightComponent>>& L, bool bOn) const; static void Dress(AActor* A, class USceneComponent* R, int32 Kind, float Mid, TArray<TObjectPtr<class UMaterialInstanceDynamic>>& BlueM, TArray<TObjectPtr<class UPointLightComponent>>& BlueL, TArray<class UActorComponent*>& Made);
	struct FPost { FString Name; FVector2D EN; TArray<FVector> Spots; FVector Sign; bool bCars = false; UPROPERTY() class UStaticMeshComponent* Board = nullptr; }; TArray<FPost> Posts; TArray<class ADkRoadCar*> Patrols() const; bool Sees(const class ADkRoadCar* A, const class APawn* Me) const; bool Send(const FVector2D& To, bool bChase); void Stopped(class ADkPlayerController* PC); void Clear();
	int32 Count[Num] = {}, FastLimit = 0; float Fast = 0, Call = -1, SendT = 5, Near = 0, Blink = 0, Jail = -1; FVector2D Last; TArray<int32> Told; int32 Hits = 0, Tried = 0; float Knocked = 0; TWeakObjectPtr<class ADkRoadCar> By; bool bFled = false;
};
