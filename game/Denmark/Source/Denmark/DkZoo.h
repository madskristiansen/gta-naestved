#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DkZoo.generated.h"

/** The zoo, run by its animals. Pens and paths come from the map (zoo.json.gz, pipeline/zoo.py), the animals from animals.bin (pipeline/animals.py).
	What goes on there is invented: five cases to look into for the inspector, and a parade when they are solved. */
UCLASS() class ADkZoo : public AActor
{
	GENERATED_BODY()
public:
	ADkZoo(); virtual void BeginPlay() override; virtual void Tick(float Dt) override; static ADkZoo* Get(const UObject* C); bool Use(class ADkCharacter* C); FString Prompt(const FVector& P) const; FString Status(const FVector& P) const; TArray<FString> Box; float BoxT = 0; void Test(class ADkPlayerController* PC, float Dt);
private:
	struct FPart { FName Name; int32 Parent = -1; FVector Pivot; class UStaticMesh* Mesh = nullptr; }; struct FKind { FString Name, Gait; float Hip = 50, Speed = 80; TArray<FPart> Parts; TSharedPtr<class FJsonObject> J; }; TArray<FKind> Kinds; TArray<uint8> Raw; int64 Off = 0;
	struct FBeast { int32 K = 0, Pen = -1, From = 0, To = -1; TArray<class UStaticMeshComponent*> C; FVector P, Goal; float Yaw = 0, V = 0, Phase = 0, T = 0, Neck = 0, Turn = 0, NeckTo = 0, Size = 1, Pat = 0; FString Role; int32 N = 0; bool bGraze = false; };
	struct FPen { FString Name; TArray<FVector> Ring, At; TArray<TArray<int32>> To; TArray<FString> Who; float High = 150; }; TArray<FPen> Pens; TArray<FVector> Walk; TMap<FString, FTransform> Spot; TArray<FBeast> Beasts;
	UPROPERTY() TArray<TObjectPtr<UActorComponent>> Hold; UPROPERTY() TArray<TObjectPtr<class UStaticMesh>> Meshes; UPROPERTY() TObjectPtr<class ADkPerson> Man; class UStaticMeshComponent* Wagon = nullptr; class UStaticMeshComponent* Door = nullptr; class UStaticMeshComponent* Smile[2] = { nullptr, nullptr }; class UStaticMeshComponent* Fleck[5] = {};
	FVector Mid = FVector::ZeroVector, WagonP; bool bBuilt = false, Found[5] = {}, bTold = false; int32 Step = 0; float WagonS = 0, WagonV = 0, WagonYaw = 0, DoorA = 0, SkunkT = -1, Party = 0, Chatter = 12, HushT = 0; TArray<FVector> Trail;
	bool Load(); void MakeKind(FKind& K); void Fence(const FPen& P); void Things(); void Clear(); int32 Add(const FString& Kind, const FVector& P, float Yaw, const FString& Role = FString()); void Move(FBeast& B, const FVector& To, float V, float Dt); void Pose(FBeast& B, float Dt, bool bNear); void Say(const TCHAR* Kind, const TCHAR* Who); int32 Case(const FVector& P) const; FVector Case(int32 I) const; int32 Count() const { int32 n = 0; for (bool b : Found) n += b; return n; } FTransform WalkAt(float S) const; FVector Ground(FVector P) const;
	class UStaticMeshComponent* Put(struct FDkShape& S, const FTransform& X, float Far = 40000); void Sign(const FString& S, const FTransform& X, float H, FColor C, USceneComponent* To = nullptr); void Solid(const FTransform& X, const FVector& Half);
};
