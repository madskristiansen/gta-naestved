#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DkFerry.generated.h"

/** A car ferry as pipeline/dkgeo/ferries.py wrote it, and its timetable, which follows from the length of the crossing alone. */
struct FDkCrossing
{
	FString Name, To[2]; /* what lies at either end */ double Sail = 0, Turn = 0, Round = 0; /* s: over, at the quay, there and back */ int32 Ships = 1; float L = 38, B = 11, Deck = 1.7f, Gap = 6; /* m, deck over the water, end of the road to the bow: long enough for a gentle ramp from a high quay */
	TArray<FVector2D> Line; TArray<double> At; /* where the middle of the ship goes, metres along it */ TArray<FVector2D> Road[2]; /* from the quay inland */ FVector2D P[2], D[2]; /* the end of the road, and the way out to sea */
	struct FNow { FVector2D P; double Yaw = 0; /* of the hull, which has two bows: always as when sailing from the first end */ int32 Quay = -1; /* the end it lies at */ double Left = 0; /* s until it sails or arrives */ int32 Goal = 0; float Way = 0; };
	FNow Where(int32 Ship, double Clock) const; /** Seconds until one sails from this end; Open: it lies there and takes cars on board. */ double Next(int32 End, double Clock, bool& bOpen) const; /** Seconds until each of the next. */ TArray<double> Coming(int32 End, double Clock, int32 Many) const; void Plan();
};
/** All known so far; from any thread. */
struct FDkFerryStore { static void Read(const TSharedPtr<class FJsonObject>& J); static TArray<TSharedPtr<const FDkCrossing>> All(); };

/** The ferries near us, their ramps, barriers and the signs that count the minutes. They sail by the clock, so all players see the same. A car on deck is held fast at sea. -DkFerry=s moves their clock; -DkFerryTest: drives on board at the nearest quay and over. */
UCLASS() class ADkFerries : public AActor
{
	GENERATED_BODY()
public:
	ADkFerries(); virtual void Tick(float Dt) override; /** What to tell somebody here; empty: nothing. */ FString Board() const { return Note; } /** On board at sea: be there now. */ bool Skip(); static bool bAboard;
private:
	struct FQuay { bool bMade = false; class USceneComponent* Arm = nullptr; class UBoxComponent* Bar = nullptr; TArray<class UTextRenderComponent*> Text, Lamps; /* the display: time, place, minutes */ float Down = 1; FVector2D Shore; FString Said; };
	struct FShip { class USceneComponent* Root = nullptr; class UBoxComponent* Bar[2] = {}; class UDkEngineSound* Snd = nullptr; };
	struct FLine { TSharedPtr<const FDkCrossing> C; FQuay Q[2]; TArray<FShip> S; double Zw = 0; bool bZ = false; }; TArray<FLine> Lines; UPROPERTY() TArray<TObjectPtr<UActorComponent>> Hold; UPROPERTY() TArray<TObjectPtr<class UStaticMesh>> Meshes;
	FString Note; double Next = 0; int32 OnL = -1, OnS = -1; FTransform CarAt; bool bCar = false; TWeakObjectPtr<class ADkCar> Car; int32 LandL = -1, LandE = 0; float LandT = 0;
	double Clock() const; void Make(FLine& F, FShip& S); void Make(FLine& F, int32 End); USceneComponent* Node(USceneComponent* To, const FTransform& X); void Put(struct FDkShape& S, USceneComponent* To); UBoxComponent* Solid(USceneComponent* To, const FVector& C, const FVector& H, const FQuat& Q = FQuat::Identity); class UTextRenderComponent* Letters(USceneComponent* To, const FString& S, const FTransform& X, float H); void Land(float Dt); void Test(float Dt);
};
