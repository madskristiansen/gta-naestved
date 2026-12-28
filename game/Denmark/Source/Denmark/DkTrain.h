#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DkTrain.generated.h"

/** Trains on the real tracks after the real timetable (trains.json.gz, made by pipeline/trains.py), and the barriers they close.
 *  Where a train is follows from the clock alone, so everybody in a shared world sees the same one. */
UCLASS() class ADkTrains : public AActor
{
	GENERATED_BODY()
public:
	ADkTrains() { PrimaryActorTick.bCanEverTick = true; } virtual void BeginPlay() override; virtual void Tick(float Dt) override; static ADkTrains* Get(const UObject* C);
	/** Next departures when standing at a station, else empty. */ FString Board(const FVector2D& EN, const FVector& View) const;
	struct FShut { FVector2D P, D; float Half; }; /** Crossings that are closed now. */ TArray<FShut> Shut;
private:
	struct FPath { TArray<FVector> P; TArray<float> S; TArray<FString> Stops; TArray<float> At; int32 Units = 1; };
	struct FRun { int32 Path; FString No, To; TArray<FVector3f> K; /* place, arrives, leaves */ };
	struct FCross { FVector2D P, D; float Z, Half, W, Arm = 0; TArray<FIntPoint> On; /* path, place in cm */ TArray<TObjectPtr<class USceneComponent>> Arms, Lamps; bool bMade = false; };
	struct FTrain { int32 Run = -1; TArray<class UBoxComponent*> Box; TArray<class UStaticMeshComponent*> Bogie; class UDkEngineSound* Snd = nullptr; };
	TArray<FPath> Paths; TArray<TArray<FRun>> Kinds; TArray<int32> Days; FDateTime First; TArray<FCross> Cross; TArray<FTrain> Live; int32 Kind = -1; float Told = 0;
	UPROPERTY() TArray<TObjectPtr<class USceneComponent>> Hold;
	static double Leg(double D, double T, double t); bool Where(const FRun& R, double t, double& S, double* V = nullptr) const; FVector At(const FPath& P, double S) const; int32 KindOf(const FDateTime& D) const; void Make(FTrain& T, const FRun& R); void Drop(FTrain& T); void Gates(double t, float Dt, const FVector& View); class UStaticMeshComponent* Mesh(const TCHAR* N, class USceneComponent* To);
};
