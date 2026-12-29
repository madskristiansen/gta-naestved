#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DkDive.generated.h"

/** Swimming and diving, what the world looks like from under the surface, and the things that lie on the bottom (finds.json.gz, pipeline/finds.py). Nobody drowns: without air one goes up. */
UCLASS() class ADkDive : public AActor
{
	GENERATED_BODY()
public:
	ADkDive(); virtual void BeginPlay() override; virtual void Tick(float Dt) override; static ADkDive* Get(const UObject* C);
	/** Moves a person who is in deep water; false when they stand on something. */ bool Swim(class ADkCharacter* C, float Fwd, float Side, bool bFast, bool bUp, bool bDown, float Dt);
	bool On() const { return bSwim; } /** Their feet are well under the surface, or about to be. */ bool Wet(const class ADkCharacter* C) const; bool Under() const { return bUnder; } /** Picks something up or climbs out. */ bool Use(class ADkCharacter* C); FString Prompt() const; void Status(TArray<FString>& L) const; TArray<FString> Box; float BoxT = 0; void Test(class ADkPlayerController* PC, float Dt);
	/** A place beside a boat where one can jump in. */ static bool Beside(const class ADkCraft* B, FVector& At);
private:
	struct FFind { FString Kind; FVector P; float Yaw = 0; bool bGot = false; class UStaticMeshComponent* C = nullptr; }; TArray<FFind> Finds; UPROPERTY() TMap<FString, TObjectPtr<class UStaticMesh>> Mesh;
	UPROPERTY() TArray<TObjectPtr<UObject>> Hold; UPROPERTY() TObjectPtr<class UPostProcessComponent> Look; UPROPERTY() TObjectPtr<class UStaticMeshComponent> Skin; UPROPERTY() TObjectPtr<class UPointLightComponent> Glint; UPROPERTY() TArray<TObjectPtr<class UPointLightComponent>> Day; UPROPERTY() TArray<TObjectPtr<class UPointLightComponent>> Tube; /* daylight under water: the surface is solid to the sun */ UPROPERTY() TArray<TObjectPtr<class UInstancedStaticMeshComponent>> Plants; UPROPERTY() TObjectPtr<class UInstancedStaticMeshComponent> Fish;
	bool bSwim = false, bUnder = false, bSpent = false; float Air = 45, Level = 0, Seek = 0, NearM = 1e9f; int32 Near = -1; FVector Sown = FVector(1e12), Out; bool bOut = false; struct FFish { FVector P, O; float Yaw = 0, S = 1, Seed = 0; }; TArray<FFish> School; FVector To[3];
	class UStaticMesh* MeshOf(const FString& K); void Sow(const FVector& V); void Swarm(const FVector& V, float Dt); int32 Got() const; void Save() const;
};
