#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DkLife.generated.h"

/** Blood: drops that fly and leave a mark where they land, pools, and splashes on the car. */
UCLASS() class ADkGore : public AActor
{
	GENERATED_BODY()
public:
	ADkGore(); static ADkGore* Get(const UObject* C); virtual void Tick(float Dt) override; void Burst(const FVector& P, const FVector& V, float Amount, class USceneComponent* Car, const FVector& CarHalf); void Mark(const FVector& P, const FVector& Down, const FVector& Along, float Size, bool bLong); int32 Marks() const { return Decals.Num(); }
private:
	struct FDrop { FVector P, V; float R; float Age = 0; }; TArray<FDrop> Drops; UPROPERTY() TObjectPtr<class UInstancedStaticMeshComponent> Balls; UPROPERTY() TArray<TObjectPtr<class UDecalComponent>> Decals; UPROPERTY() TArray<TObjectPtr<class UMaterialInstanceDynamic>> Splat; void Keep(class UDecalComponent* D);
};

/** One of the other road users. Follows its lane until something hits it, and is an ordinary loose object after that. */
/** Height of a street at a place At metres along it: the ground, or the deck when it is a bridge. */
double DkStreetZ(const UObject* O, int32 Edge, double At, const FVector2D& P);
UCLASS() class ADkRoadCar : public AActor
{
	GENERATED_BODY()
public:
	bool bFix = false, bTurn = false, bShut = false; /* in the queue before it */ float Dead = 0; /* the road is shut by a hole or the like: it turns back after a while */ bool bRound = false, bAround = false, bHold = false; /* waits at closed barriers */ bool bOut = false; /* a patrol car whose crew is on foot */
	bool bPolice = false, bChase = false, bFree = false, bYield = false, White = false; /* bFree: leaves the lane and goes straight for Goal; bYield: pulls over for the blue lights */ FVector2D Goal = FVector2D::ZeroVector, GoalV = FVector2D::ZeroVector; bool bWork = false, bThere = false; /* the council's truck: drives to Goal and stays there */ TOptional<FLinearColor> Tint; float Block = 0, Aside = 0; void FreeRun(bool b); void Hunt(const FVector2D& G); float Think = 0; UPROPERTY() TArray<TObjectPtr<class UMaterialInstanceDynamic>> BlueM; UPROPERTY() TArray<TObjectPtr<class UPointLightComponent>> BlueL; UPROPERTY() TObjectPtr<class UDkSiren> Siren;
	ADkRoadCar(); void Build(int32 K, const FLinearColor& C); /** Where it stands on the ground. */ FTransform Under() const; FLinearColor Colour = FLinearColor::White; float Mid = 60; void Setup(int32 Kind, uint32 Seed, int32 E, bool bF, float At); virtual void Tick(float Dt) override; void Loosen(); UPROPERTY() TObjectPtr<class UDkDents> Dents; virtual void NotifyHit(class UPrimitiveComponent* My, AActor* Other, class UPrimitiveComponent* OtherC, bool bSelf, FVector P, FVector N, FVector Imp, const FHitResult& H) override; bool bLoose = false; float V = 0, Limit = 0, Half = 230, Wide = 90, Old = 0; FVector2D EN, Dir; UPROPERTY() TObjectPtr<class UBoxComponent> Box; bool bGone = false; UPROPERTY() TObjectPtr<class UDkEngineSound> Engine; int32 Kind = 0; int32 Edge = -1; float Ahead = 1e4f, AheadV = 0;
private:
	bool bLeft = false; /* keeps to the left lane of a motorway */ float Side = 0; /* from the middle of a one-way road, changes gently */ float SideTo() const;
	UPROPERTY() TArray<TObjectPtr<class UStaticMeshComponent>> Part; UPROPERTY() TArray<TObjectPtr<class UStaticMeshComponent>> Wheel; bool bFwd = true, bNextF = true; int32 Next = -1; float S = 0, Z = 0, Roll = 0, Mass = 1350, Wait = 0, Pass = 0, Jam = 0, Back = 0 /* seconds left of backing out of somebody's way */; bool bNose = false /* stands with its nose in the player's way */; FRandomStream R; void Choose(); FVector2D Point(float s, FVector2D* D = nullptr) const; bool Meets(const FVector2D& C, const FVector2D& F, float L, float B) const; friend class ADkTraffic; FVector2D On(int32 E, bool F, float s, FVector2D* D) const; double Road(const FVector2D& P) const;
};
UCLASS() class ADkTraffic : public AActor
{
	GENERATED_BODY()
public:
	ADkTraffic() { PrimaryActorTick.bCanEverTick = true; } virtual void Tick(float Dt) override; UPROPERTY() TArray<TObjectPtr<ADkRoadCar>> Cars; int32 Hits = 0; struct FThing { FVector2D P, V; float R; const AActor* A; double Z = 1e9; /* cm, or unknown */ bool Fixed = false; /* a hole, a wall, a fallen tree: never goes away by itself */ bool Level(double z) const { return Z > 1e8 || FMath::Abs(Z - z) < 350; } /* not on another floor of a bridge */ }; /** Everything on and beside the roads that somebody could run into, as of this frame; closed barriers have no actor and R > 2. */ TArray<FThing> Things; float HitV = 0; /* our speed at the last one, m/s */ ADkRoadCar* Near(const AActor* P) const; void Park(int32 K, const FLinearColor& C, const FTransform& Ground); static constexpr int32 Want = 16;
private:
	uint32 Seed = 1; float T = 0;
};

/** A tall guyed transmitter mast from sites.json.gz: always there, so it is seen from the whole town. It can be climbed. */
UCLASS() class ADkMast : public AActor
{
	GENERATED_BODY()
public:
	ADkMast() { PrimaryActorTick.bCanEverTick = true; } virtual void BeginPlay() override; virtual void Tick(float Dt) override; bool Use(class ADkCharacter* C); FString Prompt(const class ADkCharacter* C) const; bool Climb(class ADkCharacter* C, float Up, bool bFast, bool bLetGo, float Dt); bool On() const { return bOn; } void Test(class ADkPlayerController* PC, class ADkCharacter* C, float Dt); FString Height() const; FVector Base = FVector::ZeroVector; float Tall = 0; FString Name;
private:
	UPROPERTY() TMap<uint32, TObjectPtr<class UInstancedStaticMeshComponent>> Bits; UPROPERTY() TArray<TObjectPtr<class UStaticMeshComponent>> Lamps; UPROPERTY() TObjectPtr<class UMaterialInstanceDynamic> Glow; TArray<float> Decks; UPROPERTY() TArray<TObjectPtr<class UStaticMeshComponent>> Far; bool bOn = false; float H = 0; void B(FColor C, const FVector& A, const FVector& Z, float Thick); void Solid(const FVector& Mid, const FVector& Half); float Reach = 125; int32 DeckAt(float h) const; struct FLadder { FVector Foot; float Yaw, Top; FString Name; }; TArray<FLadder> More; mutable int32 Cur = -1; /* -1 the mast */ int32 Which(const class ADkCharacter* C) const; FVector Spot(float Out, float Z) const;
};
