#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DkMesh.h"
#include "DkNav.h"
#include "DkWorld.generated.h"

USTRUCT() struct FDkLive
{
	GENERATED_BODY()
	int32 Lod = -1, Want = -1; bool bBusy = false, bMissing = false;
	UPROPERTY() TArray<TObjectPtr<USceneComponent>> Comps;
	UPROPERTY() TObjectPtr<UStaticMesh> Mesh; UPROPERTY() TObjectPtr<UStaticMesh> Pending; UPROPERTY() TObjectPtr<UStaticMesh> Pending2;
	TSharedPtr<FDkTile> Data; int32 Tris = 0; bool bStale = false; UPROPERTY() TObjectPtr<USceneComponent> Shell; UPROPERTY() TObjectPtr<USceneComponent> Ground; UPROPERTY() TObjectPtr<USceneComponent> Walls;
};

/** Streams geographic tiles around the viewer, and owns sun, sky and the road network. */
UCLASS() class ADkWorld : public AActor
{
	GENERATED_BODY()
public:
	ADkWorld();
	virtual void BeginPlay() override; virtual void Tick(float Dt) override; virtual void EndPlay(const EEndPlayReason::Type R) override;
	static ADkWorld* Get(const UObject* C);
	/** Ground height in metres at EN, or fallback when that tile is not loaded. */
	bool Ground(const FVector2D& EN, double& Z); /** Water surface height in metres, or false on dry land. */ bool Water(const FVector2D& EN, double& Z);
	bool Ready(const FVector2D& EN) const; int32 Busy() const; FString Stats() const; void SetTime(double LocalHour); double Hour = 15.0, UtcOff = 2; /** cloud cover 0-1, sight in metres, falling water in mm/h */ void SetSky(float Cloud, float Sight, float Fall); FDateTime Date = FDateTime(2026, 6, 14);
	FDkNav Nav; FVector2D SpawnEN = FVector2D(675406.4, 6123925.6); FString SpawnStreet; double Lat = 55.23, Lon = 11.76;
	FVector View = FVector::ZeroVector, Vel = FVector::ZeroVector; TArray<TWeakObjectPtr<AActor>> Keep; // actors that always need solid ground under them
	/** Lets a car break into houses: call each frame with the car's motion. Returns the mass knocked loose. */
	float Ram(const struct FDkRam& R, float HalfLen, int32& Bodies); UStaticMesh* BoxMesh(const FVector& SizeCm, EDkMat M, FColor C); UMaterialInterface* Mat(EDkMat M); /** Whether a house here may be opened without closing a nearer one. */ bool Room(const FVector& P) const; static constexpr int32 MaxOpen = 16; int32 HousesOpen() const { return Houses.Num(); } TSharedPtr<FDkTile> Data(const FIntPoint& K) const { const FDkLive* L = Tiles.Find(K); return L ? L->Data : nullptr; }
	double LastBuildMs = 0, MaxFinishMs = 0;
private:
	UPROPERTY() TMap<FIntPoint, FDkLive> Tiles; UPROPERTY() TMap<uint8, TObjectPtr<class UMaterialInterface>> Mats; UPROPERTY() TMap<FName, TObjectPtr<UStaticMesh>> PropMesh;
	float SunK = 1; UPROPERTY() TObjectPtr<class UMaterialInstanceDynamic> CloudM; UPROPERTY() TObjectPtr<class UDirectionalLightComponent> SunL; UPROPERTY() TObjectPtr<class USkyLightComponent> Sky; UPROPERTY() TObjectPtr<class UExponentialHeightFogComponent> Fog; UPROPERTY() TObjectPtr<class USkyAtmosphereComponent> Atmo; UPROPERTY() TObjectPtr<class UVolumetricCloudComponent> Cloud; UPROPERTY() TObjectPtr<class UPostProcessComponent> Post;
	UPROPERTY() TMap<FIntPoint, TObjectPtr<class UInstancedStaticMeshComponent>> Lawn; void GrowLawn(); // real blades of grass near the viewer
	UPROPERTY() TArray<TObjectPtr<class ADkHouse>> Houses; TMap<FIntPoint, TSet<int32>> Broken; TSet<uint64> Opening; void Open(const FIntPoint& K, int32 Index, const FVector& Near);
	struct FSwap { FIntPoint K; int32 Index; FVector Near; TSharedPtr<FDkHouse> H; TWeakObjectPtr<UStaticMeshComponent> Shell; TWeakObjectPtr<class UProceduralMeshComponent> Walls; double T; }; TArray<FSwap> Swaps; void Swap(); UStaticMeshComponent* AddShell(FDkLive& L, UStaticMesh* M, const FDkBuilt& B, const FVector& Loc, bool bShow);
	int32 Running = 0; TSharedPtr<bool> Alive; double Scan = 0;
	void Start(const FIntPoint& K, int32 Lod); void Finish(const FIntPoint& K, int32 Lod, TSharedPtr<FDkTile> D, TSharedPtr<FDkBuilt> B, TSharedPtr<FDkBuilt> B2); void Drop(FDkLive& L); UStaticMesh* Prop(FName N); static int32 LodAt(double D, int32 Cur);
};
