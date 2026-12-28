#pragma once
#include "CoreMinimal.h"
#include "DkMesh.h"
#include "GameFramework/Actor.h"
#include "DkShops.generated.h"

/** The mapped shops: a door and a sign on the building, and a furnished room behind it that is built when somebody goes in. The room stands high above the map, so no building has to be hollowed out. */
UCLASS() class ADkShops : public AActor
{
	GENERATED_BODY()
public:
	ADkShops(); virtual void BeginPlay() override; virtual void Tick(float Dt) override; bool Use(class ADkCharacter* C); FString Prompt(const FVector& P) const; bool Inside() const { return In >= 0; } FString Name() const { return In >= 0 ? List[In].Name : FString(); } int32 Find(const FString& N) const; void Front(int32 I, FVector& P, float& Yaw) const; FString Info() const; int32 Num() const { return List.Num(); } FVector2D At(int32 I) const { return List[I].EN; } FString NameOf(int32 I) const { return List[I].Name; } FString KindOf(int32 I) const { return List[I].Kind; }
private:
	struct FShop { FString Name, Kind; FVector2D EN; float Yaw, Area; TArray<TWeakObjectPtr<USceneComponent>> Door; }; TArray<FShop> List; int32 In = -1; float T = 0, Hello = 0; FVector O = FVector::ZeroVector;
	UPROPERTY() TArray<TObjectPtr<USceneComponent>> Room; UPROPERTY() TMap<uint64, TObjectPtr<class UInstancedStaticMeshComponent>> Bits; UPROPERTY() TArray<TObjectPtr<class ADkPerson>> Staff; UPROPERTY() TObjectPtr<class UMaterialInterface> TextM; UPROPERTY() TObjectPtr<class UFont> Font;
	int32 Near(const FVector& P) const; void MakeDoor(FShop& S); void Build(const FShop& S); void Clear(); void B(EDkMat M, FColor C, const FVector& Mid, const FVector& Size, bool bSolid = false, float Yaw = 0); void Lamp(const FVector& P, float Cd); class UTextRenderComponent* Sign(const FString& S, const FTransform& X, float H, FColor C);
};
