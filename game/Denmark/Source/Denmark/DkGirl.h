#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DkGirl.generated.h"

/** How a player looks and who walks along, as chosen with H and as the others see it. */
struct FDkLook
{
	uint8 Body = 255 /* 0 to 6; 255: never chosen */, Tall = 50, Belly = 55 /* 0 to 100 */, Mate = 1 /* 0 nobody, 1 the girl, 2 to 8 one of the bodies; +128 her other clothes */;
	static constexpr int32 Bodies = 7, Mates = 9; bool Good() const { return (Body < Bodies || Body == 255) && Tall <= 100 && Belly <= 100 && (Mate & 127) < Mates; } float Size() const { return .92f + .0016f * Tall; } static class USkeletalMesh* Model(int32 I); static FDkLook Load(); void Save() const;
};

/** Bends the knees of somebody who sits in a car until the soles rest on its floor rather than under it. */ void DkFeet(class USkeletalMeshComponent* M, class USceneComponent* Car, float High, float Dt);
/** Lowers somebody who sits in a car until the head is under the roof. */ void DkDuck(class USkeletalMeshComponent* M, class USceneComponent* Car, float High, float Size);

/** Somebody who walks in a player's footsteps and cannot come to harm. This class is the companion of another player. */
UCLASS() class ADkMate : public AActor
{
	GENERATED_BODY()
public:
	ADkMate(); virtual void Tick(float Dt) override; bool bSeat = false; FVector SeatAt = FVector::ZeroVector; /** 0 nobody, 1 the girl, 2 and up a grown-up. */ void Become(int32 K); int32 Kind = -1; /** Everyday clothes or the turquoise outfit. */ void Dress(bool bFancy); bool bFancy = false; float Behind() const { return Left; } TWeakObjectPtr<class ADkGuest> Of; /** A small spade in the hands, and a blow with it. */ void Spade(bool bOn, float Swing); /** On a deck that moved from A to B. */ void Carry(const FTransform& A, const FTransform& B);
protected:
	UPROPERTY() TObjectPtr<class USkeletalMeshComponent> Mesh; UPROPERTY() TArray<TObjectPtr<class UStaticMeshComponent>> Things; TArray<FVector> Trail; float Left = 0, V = 0, Yaw = 0, Size = 1; UPROPERTY() TObjectPtr<class UMaterialInstanceDynamic> Cloth; FVector Feet = FVector::ZeroVector; void Come(const FVector& Feet, float InYaw); /** Behind somebody whose soles are at P. */ void Follow(const FVector& P, const FVector& Fwd, bool bAir, float Dt);
};

/** The player's own companion: rides along in the car, and the girl talks. */
UCLASS() class ADkGirl : public ADkMate
{
	GENERATED_BODY()
public:
	virtual void BeginPlay() override; virtual void Tick(float Dt) override; /** One of the lines of this kind; Who: spoken by somebody else. */ void Say(const TCHAR* Kind, const TCHAR* Who = nullptr);
private:
	float SayT = 25, Fast = 0; UPROPERTY() TObjectPtr<class UAudioComponent> Voice; TMap<FString, int32> Last; float Quiet = 0, Was = 0; TWeakObjectPtr<USceneComponent> Chair;
};
