#pragma once
#include "CoreMinimal.h"
#include "ChaosVehicleWheel.h"
#include "GameFramework/Character.h"
#include "WheeledVehiclePawn.h"
#include "DkPawns.generated.h"

UCLASS() class UDkWheelFront : public UChaosVehicleWheel { GENERATED_BODY() public: UDkWheelFront(); };
UCLASS() class UDkWheelRear : public UChaosVehicleWheel { GENERATED_BODY() public: UDkWheelRear(); };

UCLASS() class ADkCar : public AWheeledVehiclePawn
{
	GENERATED_BODY()
public:
	ADkCar(const FObjectInitializer& O); static FVector WheelAt(int32 I); static void Prepare(); FString WheelInfo() const; virtual void Tick(float Dt) override; virtual void BeginPlay() override;
	void Drive(float Throttle, float Brake, float Steer, bool bHand); void NextCamera(); void ToggleLights(); void Upright(); void Look(float Yaw, float Pitch); double Kmh() const; float Rpm() const; int32 Gear() const; float Fuel = 48.f, OdoM = 0.f; UPROPERTY() TObjectPtr<class UDkEngineSound> Engine; float RunT = 0, Pedal = 0, Braking = 0;
	UPROPERTY() TObjectPtr<class UStaticMeshComponent> Body; UPROPERTY() TObjectPtr<class UStaticMeshComponent> Glass; UPROPERTY() TArray<TObjectPtr<class UStaticMeshComponent>> Wheels; UPROPERTY() TObjectPtr<class USpringArmComponent> Arm; UPROPERTY() TObjectPtr<class UCameraComponent> Chase; UPROPERTY() TObjectPtr<class UCameraComponent> Cockpit; UPROPERTY() TArray<TObjectPtr<class USpotLightComponent>> Heads;
	class UChaosWheeledVehicleMovementComponent* Move() const; bool bFrozen = true; float Knocked = 0; float WheelOff = 0; // furthest any wheel has been from its place, cm
private:
	FVector Rest[4]; void PlaceWheels(); void Crash(); float LookYaw = 0, LookPitch = 0, LookIdle = 0;
};

UCLASS() class ADkCharacter : public ACharacter
{
	GENERATED_BODY()
public:
	ADkCharacter(); virtual void Tick(float Dt) override; UPROPERTY() TObjectPtr<class UAnimSequence> Now; void ToggleView(); /** Walks towards a direction (length 0-1): the body turns first and the path curves, as with a real person. */ void Go(const FVector& Want, float Dt); float TurnV = 0, AirT = 0; UPROPERTY() TObjectPtr<class USpringArmComponent> Arm; UPROPERTY() TObjectPtr<class UCameraComponent> Cam; bool bFirst = false;
};
