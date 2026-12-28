#pragma once
#include "CoreMinimal.h"
#include "DkMesh.h"
#include "GameFramework/Actor.h"
#include "DkPark.generated.h"

/** What a park changes in the map around it (park.json.gz, made by pipeline/park.py). Read once, from any thread. */
namespace DkPark
{
	struct FMap { TSet<int64> Hide, Open; TMap<int64, TTuple<FString, FString, float>> Style; TSet<FIntPoint> Clear; TSharedPtr<class FJsonObject> J; };
	const FMap& Map(); inline bool Cleared(double E, double N) { const FMap& M = Map(); return M.Clear.Num() && M.Clear.Contains(FIntPoint(FMath::FloorToInt(E), FMath::FloorToInt(N))); }
	/** A table full of pot plants, three kinds, and the duck-shaped pedal boat. */ class UStaticMesh* Plants(UObject* C, int32 Kind); class UStaticMesh* Duck(UObject* C);
}
/** Puts simple shapes together into one mesh. Everything in Unreal axes and cm. */
struct FDkShape
{
	FDkMeshes M; EDkMat Mat = EDkMat::Trim; void Box(const FVector& C, const FVector& Half, FColor Col, const FQuat& Q = FQuat::Identity); void Tube(const FVector& A, const FVector& B, float Ra, float Rb, FColor Col, int32 N = 8, bool bCaps = false); void Ball(const FVector& C, const FVector& R, TFunctionRef<FColor(float U, float V)> Col, const FQuat& Q = FQuat::Identity, int32 N = 16); void Ball(const FVector& C, const FVector& R, FColor Col, const FQuat& Q = FQuat::Identity, int32 N = 12) { Ball(C, R, [Col](float, float) { return Col; }, Q, N); }
	void Pipe(const TArray<FVector>& P, float R, TFunctionRef<FColor(int32)> Col, bool bShut, int32 N = 8); /** One strip of a sweep, from corner a to corner b of each cross-section. */ void Strip(const TArray<FVector>& A, const TArray<FVector>& B, const TArray<FVector>& Normal, FColor Col, bool bBoth = false); void Quad(const FVector& A, const FVector& B, const FVector& C, const FVector& D, FColor Col, bool bBoth = false); class UStaticMesh* Make(UObject* Outer);
};

/** The amusement park: tracks with trains that follow the speeds worked out in the pipeline, the other rides, stalls, gate and visitors. Everything can be ridden. */
UCLASS() class ADkPark : public AActor
{
	GENERATED_BODY()
public:
	ADkPark(); virtual void BeginPlay() override; virtual void Tick(float Dt) override; static ADkPark* Get(const UObject* C);
	bool Use(class ADkCharacter* C, bool bForce = false); FString Prompt(const FVector& P) const; bool On() const { return At >= 0; } void Look(float Yaw, float Pitch) { LookY = FMath::UnwindDegrees(LookY + Yaw); LookP = FMath::Clamp(LookP + Pitch, -70.f, 70.f); } void NextCamera() { bFirst = !bFirst; LookY = LookP = 0; } /** Her seat beside him; false when she waits on the ground. */ bool GirlSeat(USceneComponent*& To, FTransform& X) const; void Hud(TArray<FString>& L) const; void Test(class ADkPlayerController* PC, float Dt);
private:
	struct FRide
	{
		FString Name, Kind; bool bTrack = false, bShut = true; TArray<FVector> P, U; TArray<float> T, G; float Ds = 50, S = 0; int32 Cars = 1, Trains = 1, Seats = 2, Rows = 1, Min = 0; float Gap = 200, Dwell = 10, Run = 30; FVector Board, O; float Yaw = 0, Arm = 0, Pivot = 0, R = 0, Top = 0, Spin = 0, Len = 0, Water = 0, High = 0; TArray<float> A; TArray<FIntPoint> Tunnel; FColor Rail, Spine, Leg, Car, Trim; double Shift = 0; float Reach = 350;
		TArray<class UStaticMeshComponent*> C; TArray<FTransform> Seat; class UStaticMeshComponent* Arms = nullptr; /* the part between hub and seats */
	};
	struct FRider { int32 Ride, Car, Seat; class USkeletalMeshComponent* M; };
	TArray<FRide> Rides; TArray<FRider> Riders; UPROPERTY() TArray<TObjectPtr<UActorComponent>> Hold; UPROPERTY() TArray<TObjectPtr<class UStaticMesh>> Meshes; UPROPERTY() TArray<TObjectPtr<class ADkPerson>> Staff; UPROPERTY() TArray<TObjectPtr<class ADkBoat>> Ducks; UPROPERTY() TObjectPtr<class UMaterialInstanceDynamic> Glow; UPROPERTY() TObjectPtr<class ACameraActor> Eye; UPROPERTY() TObjectPtr<class UInstancedStaticMeshComponent> Bulbs; UPROPERTY() TObjectPtr<class UDkEngineSound> Air;
	FVector Mid = FVector::ZeroVector; bool bBuilt = false, bFirst = true; int32 Step = 0, At = -1, AtCar = 0; float LookY = 0, LookP = 0, Speed = 0, High = 0, OffT = 0, Done = 0; FVector Back, Was; TWeakObjectPtr<class ADkCharacter> Who; bool bGirl = false; double RideT = 0; int32 SayI = 0; float SayT = 0; FVector Cam; float Gs = 1, FromYaw = 90;
	void Build(); void Clear(); void MakeTrack(FRide& R); void MakeCars(FRide& R); void MakeRide(FRide& R); void MakeStation(FRide& R); void Gate(const TSharedPtr<class FJsonObject>& O); void Things(); void Garden(const TSharedPtr<class FJsonObject>& O); class UStaticMeshComponent* Put(FDkShape& S, const FTransform& X, bool bMove = false, float Far = 90000); void Sign(const FString& S, const FTransform& X, float H, FColor C); void Solid(const FTransform& X, const FVector& Half); void Bulb(const FVector& P, float R = 7) { Lamp.Add(FTransform(FQuat::Identity, P, FVector(R / 50))); } TArray<FTransform> Lamp;
	FTransform Along(const FRide& R, double S) const; /** Where carriage I of a ride is at a time. */ FTransform Where(const FRide& R, int32 I, double Time) const; double Phase(const FRide& R, int32 Train, double Time) const; void Off(); int32 NearRide(const FVector& P) const; void Seated(class USkeletalMeshComponent* M);
};
