#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DkAqua.generated.h"

/** An indoor water park as pipeline/dkgeo/ferries.py found it: a building that is a leisure=water_park. The ground plan is the map's, what stands in it is made by rule. */
struct FDkAqua { FString Name; int64 Id = 0; TArray<FVector2D> Ring; FVector2D Mid; };
/** All known so far; from any thread. Gone: the plain building is left out, for the hall is made here. */
struct FDkAquaStore { static void Read(const TSharedPtr<class FJsonObject>& J, TArray<FIntPoint>& Tiles); static TArray<TSharedPtr<const FDkAqua>> All(); static bool Gone(const TSharedPtr<class FJsonObject>& Building); };

/** The hall near us: glass over the ground plan, a raised floor with three sunken pools, and a tower with four slides that can be ridden with E. -DkAqua: pictures of the nearest and a ride. */
UCLASS() class ADkAquas : public AActor
{
	GENERATED_BODY()
public:
	ADkAquas(); virtual void Tick(float Dt) override; bool Use(class ADkCharacter* C); bool On() const { return At >= 0; } FString Prompt(const FVector& P) const; /** Her place behind him. */ bool GirlSeat(USceneComponent*& To, FTransform& X) const;
private:
	struct FPool { FVector2D C; double A, B; }; struct FSlide { TArray<FVector> P; FString Name; FColor Col; }; TSharedPtr<const FDkAqua> H; FTransform Fr; TArray<FVector2D> R; /* the plan in the hall's own frame, m */ TArray<FPool> Pools; FVector2D Tower; double TopZ = 8; TArray<FSlide> Slides; FVector Door, Out; bool bWave = false;
	UPROPERTY() TArray<TObjectPtr<UActorComponent>> Hold; UPROPERTY() TArray<TObjectPtr<class UStaticMesh>> Meshes; UPROPERTY() TObjectPtr<class USceneComponent> Seat; UPROPERTY() TObjectPtr<class UStaticMeshComponent> Wave; UPROPERTY() TObjectPtr<class ACameraActor> Eye; TWeakObjectPtr<class ADkCharacter> Who; int32 At = -1, Turn = 0; double S = 0, V = 0, Ran = 0; FVector Cam; double Next = 0;
	void Build(); void Clear(); double Roof(const FVector2D& p) const; double Edge(const FVector2D& p) const; class UStaticMeshComponent* Put(struct FDkShape& Q, bool bShade = true); void Solid(const FVector& C, const FVector& Half, const FQuat& Q = FQuat::Identity); FTransform Along(double s) const; void Off(); void Test(float Dt);
};
