#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DkWorks.generated.h"

/** The council's road department: when a lamp post, a sign or the like has been run over, a truck comes with two people in orange vests who put it up again. */
UCLASS() class ADkWorks : public AActor
{
	GENERATED_BODY()
public:
	ADkWorks() { PrimaryActorTick.bCanEverTick = true; } virtual void BeginPlay() override; virtual void Tick(float Dt) override; static ADkWorks* Get(const UObject* C);
	/** Something was knocked over: it falls as a loose object and is put on the list. */ void Fell(const FIntPoint& Tile, const FIntVector& Key, FName Kind, const FTransform& Up, const struct FDkRam& R);
	bool Has(const FIntPoint& Tile, const FIntVector& Key) const { for (const FJob& J : Jobs) if (J.Tile == Tile && J.Key == Key) return true; return false; } int32 Waiting() const { return Jobs.Num(); } void Test(class ADkPlayerController* PC, float Dt);
private:
	struct FJob { FIntPoint Tile; FIntVector Key; FName Kind; FTransform Up, From; TWeakObjectPtr<class UStaticMeshComponent> Body; float T = 0; bool bStill = false; }; TArray<FJob> Jobs;
	enum EStep { Idle, Drive, Walk, Lift, Bolt, Pack }; EStep Step = Idle; float T = 0, Stuck = 0, Blink = 0, SendT = 0; int32 Mended = 0; FVector2D Road(const FVector& P) const;
	TWeakObjectPtr<class ADkRoadCar> Truck; TWeakObjectPtr<class ADkPerson> Crew[2]; TArray<TWeakObjectPtr<class UStaticMeshComponent>> Cones; UPROPERTY() TObjectPtr<class UMaterialInstanceDynamic> Amber; TWeakObjectPtr<class UPointLightComponent> Lamp;
	bool Send(const FVector2D& To); void Paint(class ADkRoadCar* A); void Arrive(); void Leave(); void Mend(int32 I); FVector Door(int32 I) const; void Go(int32 I, const FVector& To, const FVector& Look, const TCHAR* Act); bool Near(int32 I) const;
};
