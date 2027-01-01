#pragma once
#include "CoreMinimal.h"

/** The autopilot of the car (key X): keeps to the lane, the speed limit, the route and its distance to others. Without a route it follows the road it is on. Hands on the controls end it. */
struct FDkPilot
{
	FVector2D StuckAt = FVector2D::ZeroVector; int32 Stucks = 0; bool bHand = false; void Keys(class ADkPlayerController* PC, float Dt); bool bOn = false; /** How long it has stood for the police, s; it goes on by itself afterwards. */ float Law = 0; void Toggle(class ADkPlayerController* PC); void Off(class ADkPlayerController* PC, const FString& Why); void Drive(class ADkPlayerController* PC, class ADkCar* C, float Dt); FString Status() const; void Test(class ADkPlayerController* PC, float Dt); /** Nearest obstacle in the lane, m; what the car may do now, km/h. */ float Gap = 1e4f, Want = 0; int32 Backs = 0, Passes = 0;
private:
	TArray<FVector2D> Path; int32 At = 0, Edge = -1; bool bFwd = true, bRoute = false, bEnd = false, bYield = false, bGate = false; float Lane = 1.6f, Meet = 0, Ring = 1e4f, RingT = 0, Aside = 0, AsideM = 0, Still = 0, Stand = 0, Back = 0, BackSteer = 0, Tried = 0, Waited = 0, Creep = 0, Scan = 0, Steer = 0; FVector2D Last = FVector2D::ZeroVector;
	bool Join(class ADkPlayerController* PC); void Extend(class ADkPlayerController* PC); double Left(const FVector2D& P) const; FVector2D Point(const FVector2D& P, double L, FVector2D* D = nullptr) const;
};
