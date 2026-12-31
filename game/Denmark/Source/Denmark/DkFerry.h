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
struct FDkFerryStore { static void Read(const TSharedPtr<class FJsonObject>& J, TArray<FIntPoint>& Tiles); static TArray<TSharedPtr<const FDkCrossing>> All(); /** Where the elevation model has the ramps of a quay with two storeys as a mound on the lower road, the ground is taken away. */ static void Cut(struct FDkTile& T); /** Whether such a quay is in this tile. */ static bool At(const FIntPoint& T); };

/** The ferries near us, their ramps, barriers and the signs that count the minutes. They sail by the clock, so all players see the same. A car on deck is held fast at sea. -DkFerry=s moves their clock; -DkFerryTest: drives on board at the nearest quay and over; with -DkFerryWalk on foot through the ship on the way. */
UCLASS() class ADkFerries : public AActor
{
	GENERATED_BODY()
public:
	ADkFerries(); virtual void Tick(float Dt) override; /** What to tell somebody here; empty: nothing. */ FString Board() const { return Note; } /** On board at sea: be there now. */ bool Skip(); static bool bAboard; /** E on foot on board: buys, sits down, gets up. */ bool Use(class ADkCharacter* C); bool Sits() const { return SitI >= 0; } /** Her seat beside him. */ bool GirlSeat(class USceneComponent*& To, FTransform& X) const;
private:
	struct FQuay { bool bMade = false; class USceneComponent* Arm[2] = {}; class UBoxComponent* Bar[2] = {}; /* the lower road and, at a quay with two storeys, the upper */ TArray<class UTextRenderComponent*> Text, Lamps; /* the display: time, place, minutes */ float Down = 1; FVector2D Shore; FString Said; };
	struct FSpot { FVector At; int32 Kind = 0; /* restaurant, cafe, shop */ float Half = 0; /* of the counter, along Y */ }; struct FSeat { FTransform X; bool bTable = false, bBench = false, bTaken = false; }; struct FFolk { FVector At; float Yaw = 0; bool bSit = false; TWeakObjectPtr<class ADkPerson> Who; };
	struct FShip { class USceneComponent* Root = nullptr; class UBoxComponent* Bar[4] = {}; /* at either end, below and above */ class UDkEngineSound* Snd = nullptr; /* what is above the car decks; Kit: only made when we are near */ int32 Style = 0; class USceneComponent* In = nullptr; class USceneComponent* Meal[3] = {}; class UTextRenderComponent* Say = nullptr; TArray<TWeakObjectPtr<UActorComponent>> Kit; TArray<FSpot> Spots; TArray<FSeat> Seats; TArray<FFolk> Folk; bool bFolk = false; FString Said; };
	/** Heights over the water in cm: car deck, upper car deck (or what is over the only one), saloon, sun deck. */ struct FPlan { bool bBig = false, bMid = false; float k = 0, w = 0, D = 0, U = 0, P = 0, Roof = 0, hl = 0, l2 = 0, w2 = 0; }; static FPlan PlanOf(const FDkCrossing& C);
	struct FLine { TSharedPtr<const FDkCrossing> C; FQuay Q[2]; TArray<FShip> S; double Zw = 0; bool bZ = false; }; TArray<FLine> Lines; UPROPERTY() TArray<TObjectPtr<UActorComponent>> Hold; UPROPERTY() TArray<TObjectPtr<class UStaticMesh>> Meshes;
	FString Note; double Next = 0; int32 OnL = -1, OnS = -1; FTransform CarAt; bool bCar = false; TWeakObjectPtr<class ADkCar> Car; int32 LandL = -1, LandE = 0; float LandT = 0;
	double Clock() const; void Make(FLine& F, FShip& S); void Make(FLine& F, int32 End); USceneComponent* Node(USceneComponent* To, const FTransform& X); void Put(struct FDkShape& S, USceneComponent* To); UBoxComponent* Solid(USceneComponent* To, const FVector& C, const FVector& H, const FQuat& Q = FQuat::Identity, bool bCam = false); class UTextRenderComponent* Letters(USceneComponent* To, const FString& S, const FTransform& X, float H); void Land(float Dt); void Test(float Dt);
	// DkFerryRooms.cpp
	int32 SitI = -1, Bought = -1, Pick[3] = {}; float SatT = 0, EatT = 0; FShip* SitS = nullptr; bool bWalked = false; void House(FShip& S, const FPlan& P, struct FDkShape& H, FColor Hull); void Furnish(FShip& S, const FPlan& P, const FDkCrossing& C); void Clear(FShip& S); void People(FShip& S, bool bThere); int32 Reach(const FShip& S, const FVector& Feet) const; void Rise(); void Carry(FShip& S, const FTransform& O, const FTransform& X); void Aboard(float Dt); void TestWalk(float Dt);
};
