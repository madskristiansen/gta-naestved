#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DkGirl.generated.h"

/** The player's daughter. Walks in his footsteps, rides along in the car, and cannot come to harm. */
UCLASS() class ADkGirl : public AActor
{
	GENERATED_BODY()
public:
	ADkGirl(); virtual void BeginPlay() override; virtual void Tick(float Dt) override; bool bSeat = false; /** Everyday clothes or the turquoise outfit. */ void Dress(bool bFancy); bool bFancy = false; float Behind() const { return Left; } /** One of the lines of this kind; Who: spoken by somebody else. */ void Say(const TCHAR* Kind, const TCHAR* Who = nullptr);
private:
	UPROPERTY() TObjectPtr<class USkeletalMeshComponent> Mesh; UPROPERTY() TArray<TObjectPtr<class UStaticMeshComponent>> Things; TArray<FVector> Trail; float Left = 0, V = 0, Yaw = 0, SayT = 25, Fast = 0; int32 Said = -1; int32 Body = -1; UPROPERTY() TObjectPtr<class UMaterialInstanceDynamic> Cloth; void Come(const FVector& Feet, float InYaw); UPROPERTY() TObjectPtr<class UAudioComponent> Voice; TMap<FString, int32> Last; float Quiet = 0, Was = 0; FVector Feet = FVector::ZeroVector; TWeakObjectPtr<USceneComponent> Chair;
};
