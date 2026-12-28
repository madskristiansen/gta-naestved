#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Pawn.h"
#include "DkCraft.generated.h"

struct FDkStick { float Throttle = 0, Pitch = 0, Roll = 0, Yaw = 0, Brake = 0; };

/** Something other than a car that the player can climb into. It stands still until then, and is a simulated rigid body from then on. */
UCLASS(Abstract) class ADkCraft : public APawn
{
	GENERATED_BODY()
public:
	ADkCraft(); virtual void Tick(float Dt) override; virtual void Enter(); virtual void Leave() { Stick = FDkStick(); } virtual void Home(); virtual FString Prompt() const { return FString(); } virtual bool CanLeave(FVector& At, FString& Why) { return false; } virtual void Hud(TArray<FString>& L) const {} /** Top of a seat in the axes of the body: 0 whoever steers, 1 the passenger. */ virtual bool SeatOf(int32 I, FTransform& X) const { return false; }
	void Look(float Yaw, float Pitch); void NextCamera(); double Kmh() const; bool Used() const { return bLive; } bool Away() const { return bLive || FVector::Dist2D(GetActorLocation(), HomeAt.GetLocation()) > 300; } void Place(const FVector& L, const FRotator& R, const FVector& Vel);
	FDkStick Stick; FTransform HomeAt; int32 Id = -1; bool bBroken = false, bTaken = false; /* somebody else is in it */ FString Note; float NoteT = 0; FBox2D Bounds = FBox2D(ForceInit);
	UPROPERTY() TObjectPtr<class UBoxComponent> Box; UPROPERTY() TObjectPtr<class UStaticMeshComponent> Body; UPROPERTY() TObjectPtr<class USpringArmComponent> Arm; UPROPERTY() TObjectPtr<class UCameraComponent> Chase; UPROPERTY() TObjectPtr<class UCameraComponent> Inside;
protected:
	bool bLive = false; float LookYaw = 0, LookPitch = 0, LookIdle = 0, Mass = 1000; FVector Was = FVector::ZeroVector; int32 Skip = 0; float Idle = 0; virtual void Simulate(float Dt) {} void Edge(); void Force(const FVector& Newton, const FVector& At); class UStaticMesh* MeshOf(const TCHAR* N);
};

/** Four-seat single-engine aeroplane: lift, drag, stall, control surfaces and undercarriage from the published figures of that class. */
UCLASS() class ADkPlane : public ADkCraft
{
	GENERATED_BODY()
public:
	ADkPlane(); virtual void Tick(float Dt) override; virtual void Home() override; virtual FString Prompt() const override; virtual bool CanLeave(FVector& At, FString& Why) override; virtual void Hud(TArray<FString>& L) const override;
	virtual bool SeatOf(int32 I, FTransform& X) const override { X = FTransform(FVector(-2, I ? 23 : -23, -4)); return true; } float Power = 0, Flaps = 0, FlapsWant = 0, Alpha = 0, Air = 0, OnGround = 0, HeightM = 0; bool bStall = false, bTail = false; void Break(const TCHAR* Why, float Speed);
private:
	UPROPERTY() TObjectPtr<class UStaticMeshComponent> Prop; UPROPERTY() TObjectPtr<class UStaticMeshComponent> Disc; UPROPERTY() TObjectPtr<class UBoxComponent> WingBox; float Spin = 0, Trim = 0, Hold = 0, P = 0, R = 0, Y = 0; bool bHold = false, bAutoFlap = false; virtual void Simulate(float Dt) override;
};

UCLASS() class ADkBoat : public ADkCraft
{
	GENERATED_BODY()
public:
	ADkBoat(); void Setup(const FString& K); virtual void Tick(float Dt) override; virtual FString Prompt() const override; virtual bool CanLeave(FVector& At, FString& Why) override; virtual void Hud(TArray<FString>& L) const override; virtual bool SeatOf(int32 I, FTransform& X) const override; FString Kind; float Level = 0;
private:
	FVector Size = FVector(6.4, 2.4, .4); float Vmax = 15, Thrust = 5000, Thr = 0, Rud = 0, LevelT = 0; bool bWet = true; virtual void Simulate(float Dt) override;
};

/** Airfields and harbours of the region (sites.json.gz): hangars, piers, wind sock, parked planes and moored boats, made when the viewer comes near. */
UCLASS() class ADkSites : public AActor
{
	GENERATED_BODY()
public:
	ADkSites(); virtual void BeginPlay() override; virtual void Tick(float Dt) override; ADkCraft* Near(const FVector& P) const; ADkPlane* FirstPlane() const; ADkBoat* Boat(const FString& Kind, const FVector2D& EN) const;
	struct FRunway { FVector2D A, B; float W; FString Name, Ref; }; TArray<FRunway> Runways; UPROPERTY() TArray<TObjectPtr<ADkCraft>> Crafts;
private:
	struct FItem { int32 Kind; FVector2D EN, B; float Yaw = 0, X = 0, Y = 0; FString Name; TArray<TWeakObjectPtr<USceneComponent>> Made; TWeakObjectPtr<ADkCraft> Craft; bool bMade = false; }; TArray<FItem> Items; FBox2D Bounds; float T = 0; void Make(FItem& I, int32 Id); void Solid(FItem& I, const FTransform& X, const FVector& HalfCm);
	UPROPERTY() TObjectPtr<class UStaticMesh> Hangar; UPROPERTY() TObjectPtr<class UStaticMesh> Sock; TWeakObjectPtr<USceneComponent> Flag;
};
