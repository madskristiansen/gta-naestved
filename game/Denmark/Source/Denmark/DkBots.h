#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DkBots.generated.h"

/** Players run by the computer, there while hardly anybody else is. They follow the clock along the real roads: drive somewhere, park, take a walk, drive on. Everybody with the same map sees the same ones in the same places, so nothing about them is sent. */
UCLASS() class ADkBots : public AActor
{
	GENERATED_BODY()
public:
	ADkBots() { PrimaryActorTick.bCanEverTick = true; } virtual void BeginPlay() override; virtual void Tick(float Dt) override; static ADkBots* Get(const UObject* C); UPROPERTY() TArray<TObjectPtr<class ADkGuest>> All; bool bWanted = true; void Want(bool b); void Test(class ADkPlayerController* PC, float Dt); static constexpr int32 Num = 5;
private:
	struct FTrip { int64 Slot = -1; TArray<FVector2D> P; TArray<float> T, V; TArray<FVector2D> Walk; float Sec = 0; }; FTrip Trip[Num]; float Lag[Num] = {}, Rate[Num] = {}, Stuck[Num] = {}, Z[Num] = {}; double Shift = 0; TArray<FVector2D> Stops; float Alone = 0; double Now() const; FVector2D Stop(int32 I, int64 Slot) const; bool Plan(int32 I, int64 Slot); void Drive(int32 I, float Dt); double Floor(const FVector2D& EN, double Was, bool bNear) const;
};
