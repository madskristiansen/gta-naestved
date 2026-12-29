#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DkBirds.generated.h"

/** Wild birds round the player: swans and ducks on the water, gulls over it, crows, pigeons and sparrows on roofs and ground, geese passing over. They live only near the viewer and are not shared with other players.
	Models and calls: birds.bin and wav files made by pipeline/birds.py. */
UCLASS() class ADkBirds : public AActor
{
	GENERATED_BODY()
public:
	ADkBirds(); virtual void Tick(float Dt) override; static ADkBirds* Get(const UObject* C); void Test(class ADkPlayerController* PC, float Dt);
private:
	enum EDo : uint8 { Swim, Land, Air }; struct FPart { FName Name; int32 Parent = -1; FVector At; class UInstancedStaticMeshComponent* C = nullptr; };
	struct FKind { FString Name; float Stand = 10, Floats = 5; TArray<FPart> Parts; int32 N = 0; }; TArray<FKind> Kinds;
	struct FBird { int32 K = 0, Flock = 0; EDo Do = Land; FVector P, Goal, Off = FVector::ZeroVector; float Yaw = 0, Pitch = 0, Roll = 0, V = 0, Beat = 0, Flap = 0, T = 0, Dip = 0, DipTo = 0, Head = 0, Size = 1, Seed = 0, Z = 0; bool bLand = false, bWater = false; }; TArray<FBird> Birds;
	struct FFlock { int32 Id = 0; uint8 Kind = 0; /* 0 water, 1 gulls, 2 on land, 3 passing over */ FVector Mid; float Call = 5, Calm = 0; }; TArray<FFlock> Flocks; TMap<FString, TArray<uint8>> Wav;
	UPROPERTY() TArray<TObjectPtr<UObject>> Hold; UPROPERTY() TArray<TObjectPtr<class UAudioComponent>> Voice; int32 NextId = 1, Loaded = 0, NextV = 0; float Look = 0, Pass = 40, Quiet = 0; bool bDay = true, bFirst = true; int32 Fled = 0;
	bool Load(); int32 KindOf(const TCHAR* N) const; void Add(int32 K, FFlock& F, const FVector& P, EDo Do); void Fill(const FVector& View); bool Wet(const FVector2D& EN, float Room, double& Z) const; bool Perch(const FVector& From, float Min, float Max, FVector& P, bool& bRoof) const; void Move(FBird& B, FFlock& F, float Dt); void Scare(FBird& B, const FVector& From, bool bLoud); void Draw(); void Call(const TCHAR* N, const FVector& P, float Loud = 1);
};
