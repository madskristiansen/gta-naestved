#pragma once
#include "CoreMinimal.h"
#include "ChaosVehicleWheel.h"
#include "GameFramework/Character.h"
#include "WheeledVehiclePawn.h"
#include "DkPawns.generated.h"

UCLASS() class UDkWheelFront : public UChaosVehicleWheel { GENERATED_BODY() public: UDkWheelFront(); };
UCLASS() class UDkWheelRear : public UChaosVehicleWheel { GENERATED_BODY() public: UDkWheelRear(); };

/** A car that can be driven and met in traffic. Sizes in cm, seen from the ground under its middle. Figures are typical for the class, not of a make. */
struct FDkModel
{
	const TCHAR *Name, *Body, *Glass, *Wheel; float HalfL, HalfW, High, Belt, CabX, CabL, Front, Back, Track, R, WheelR, WheelW; float Mass, Nm, Idle, MaxRpm, Up, Down, Final, Drag; int32 Drive; /* 0 front, 1 rear, 2 all */ float ComZ, Sound; FVector Eye; bool bSee; /* you can see who sits in it */ /** The top of a front seat; side -1 the driver, 1 the passenger. Measured: the CLA's roof is 130 cm high from 90 cm behind its middle to 10 cm in front of it, and the windscreen falls away steeply before that. */ FVector Seat(int32 Side) const { return High > 200 ? FVector(Eye.X - 25, Side * 70, Eye.Z - 80) : FVector(2, Side * 35, 45); }
	static constexpr int32 Num = 16, Own = 4; static const FDkModel& Get(int32 K);
};
UCLASS() class ADkCar : public AWheeledVehiclePawn
{
	GENERATED_BODY()
public:
	ADkCar(const FObjectInitializer& O); /** Turns it into another model: looks, outline, wheels, weight and engine. */ void Dress(int32 K, const FLinearColor& Colour); int32 Model = FDkModel::Own; FLinearColor Colour = FLinearColor(.42f, .43f, .45f); const FDkModel& Spec() const { return FDkModel::Get(Model); } static void Outline(int32 K); static UMaterialInterface* Paint(UObject* O, const FLinearColor& C, UMaterialInterface* Own = nullptr); static FVector WheelAt(int32 I); static void Prepare(); FString WheelInfo() const; virtual void Tick(float Dt) override; virtual void BeginPlay() override;
	void Drive(float Throttle, float Brake, float Steer, bool bHand); void NextCamera(); void ToggleLights(); void Upright(); void Look(float Yaw, float Pitch); double Kmh() const; float Rpm() const; int32 Gear() const; float Fuel = 48.f, OdoM = 0.f; UPROPERTY() TObjectPtr<class UDkEngineSound> Engine; float RunT = 0, Pedal = 0, Braking = 0;
	UPROPERTY() TObjectPtr<class UStaticMeshComponent> Body; UPROPERTY() TObjectPtr<class UStaticMeshComponent> Glass; UPROPERTY() TArray<TObjectPtr<class UStaticMeshComponent>> Wheels; UPROPERTY() TObjectPtr<class USpringArmComponent> Arm; UPROPERTY() TObjectPtr<class UCameraComponent> Chase; UPROPERTY() TObjectPtr<class UCameraComponent> Cockpit; UPROPERTY() TArray<TObjectPtr<class USpotLightComponent>> Heads;
	class UChaosWheeledVehicleMovementComponent* Move() const; bool bPolice = false, bBlue = false; UPROPERTY() TArray<TObjectPtr<class UMaterialInstanceDynamic>> BlueM; UPROPERTY() TArray<TObjectPtr<class UPointLightComponent>> BlueL; UPROPERTY() TObjectPtr<class UDkSiren> Siren; UPROPERTY() TArray<TObjectPtr<class UProceduralMeshComponent>> Plates; void Plate(); TArray<class UActorComponent*> Extra; /* markings and lamps of a patrol car */ bool bFrozen = true; float Knocked = 0; float WheelOff = 0; // furthest any wheel has been from its place, cm
	/** The bodywork gives way where it is hit. */ UPROPERTY() TObjectPtr<class UDkDents> Dents; virtual void NotifyHit(class UPrimitiveComponent* My, AActor* Other, class UPrimitiveComponent* OtherC, bool bSelf, FVector P, FVector N, FVector Imp, const FHitResult& H) override; void Dent(const FVector& P, const FVector& D, float Dv); void Mend(); int32 MendCost() const; bool bLampOut[2] = { false, false };
private:
	FVector HitP = FVector::ZeroVector, HitD = FVector::ZeroVector; float HitV = 0, WallV = 0, HitT = 0; void Bend(float Dt);
	FVector Rest[4]; void PlaceWheels(); void Crash(); float LookYaw = 0, LookPitch = 0, LookIdle = 0;
};

UCLASS() class ADkCharacter : public ACharacter
{
	GENERATED_BODY()
public:
	ADkCharacter(); virtual void Tick(float Dt) override; /** Puts on the chosen figure. */ void Wear(const struct FDkLook& L); float Size = 1, Fat = .55f; /** In deep water: 1, where in the stroke, and how far the body leans forward. */ float Swim = 0, Stroke = 0, Lean = 0; FVector SeatAt = FVector::ZeroVector; UPROPERTY() TObjectPtr<class UAnimSequence> Now; void ToggleView(); /** Walks towards a direction (length 0-1): the body turns first and the path curves, as with a real person. */ void Go(const FVector& Want, float Dt); bool bBack = false; float Hip = 0; float TurnV = 0, AirT = 0; /** Height of the middle of the body over the seat he sits on. */ static constexpr float SeatZ = 7; /** Sits down on something that moves; Seat: the top of the seat, facing x. */ void Sit(USceneComponent* To, const FTransform& Seat, bool bHold = true); /** Gets up, upright at a place. */ void Stand(const FVector& At); /** Called every frame: puts him in the seat of whatever he drives, and hides him where the eye is in his head. */ void Ride(APawn* P); TWeakObjectPtr<USceneComponent> Chair; bool bHeld = false; UPROPERTY() TObjectPtr<class USpringArmComponent> Arm; UPROPERTY() TObjectPtr<class UCameraComponent> Cam; bool bFirst = false;
};
