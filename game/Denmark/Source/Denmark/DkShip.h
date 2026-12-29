#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DkShip.generated.h"

/** Swing bridges of the region (ships.json.gz, made by pipeline/ships.py). Their decks are left out of the tiles and made here, so that they can turn. */
namespace DkSwing
{
	struct FDeck { float W, O, A, B, Za, Zb; int32 Layer; }; /* width, place across, from-to along, heights */ struct FSpan { FString Name; FVector2D C, D; float Len; TArray<FDeck> Decks; };
	const TArray<FSpan>& Spans(); /** Whether a place (EPSG:25832) is on one; which. */ int32 At(double E, double N, float Extra = 0);
}

/** Working ships that sail by the clock alone, so everybody in a shared world sees the same one, and the bridges that open for them. */
UCLASS() class ADkShips : public AActor
{
	GENERATED_BODY()
public:
	ADkShips(); virtual void BeginPlay() override; virtual void Tick(float Dt) override; static ADkShips* Get(const UObject* C);
	/** Where those who drive must stop now: before a barrier, in their own lane. */ TArray<FVector2D> Shut; /** Whether the deck at a place is turned away or about to be. */ bool Closed(const FVector2D& EN, float Extra = 0) const; bool Open(const FVector2D& EN) const; /** Whether something at this height (cm) is up on the bridge rather than on the path or water below it. */ static bool Up(const FVector2D& EN, double Z, float Extra = 0); /** A line to show at the quay or before the bridge, else empty. */ FString Board(const FVector2D& EN) const;
private:
	struct FGate { int32 Span; double Out, In; }; struct FShip { FString Name, Home; float L, B; FVector2D Berth; double Yaw = 0; TArray<FVector2D> Out, In; double StepO = 5, StepI = 5; TArray<FGate> Gates; class USceneComponent* Root = nullptr; class USceneComponent* Sand = nullptr; class USceneComponent* Pipe = nullptr; class USceneComponent* Spill = nullptr; class UDkEngineSound* Snd = nullptr; double Zw = 0; bool bZ = false; };
	struct FBridge { TArray<class USceneComponent*> Leaf; TArray<class USceneComponent*> Arm; TArray<class USceneComponent*> Lamp; TArray<FVector2D> Stop; float Turn = 0, Down = 0, Swing = 90; bool bMade = false; };
	/** The state of a ship at a second of its round. */ struct FNow { FVector2D P; double Yaw = 0, V = 0; float Full = 0, Pump = 0; int32 Phase = 0; };
	TArray<FShip> Ships; TArray<FBridge> Bridges; UPROPERTY() TArray<TObjectPtr<UActorComponent>> Hold; UPROPERTY() TArray<TObjectPtr<class UStaticMesh>> Meshes; float Told = 0;
	double Clock() const; FNow Where(const FShip& S, double t) const; double Reach(const FShip& S, int32 G, bool bOut) const; void Make(FShip& S); void Make(FBridge& B, int32 I); class UStaticMeshComponent* Put(struct FDkShape& S, USceneComponent* To, const FTransform& X); class UBoxComponent* Solid(USceneComponent* To, const FVector& C, const FVector& H, const FQuat& Q = FQuat::Identity); void Letters(USceneComponent* To, const FString& S, const FTransform& X, float H, FColor C); USceneComponent* Node(USceneComponent* To, const FTransform& X);
};
