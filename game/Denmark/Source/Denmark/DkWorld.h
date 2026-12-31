#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DkMesh.h"
#include "DkNav.h"
#include "DkWorld.generated.h"

/** A lamp post, sign or the like that can be knocked over. */
struct FDkPost { FName K; FVector P; float Yaw = 0, S = 1; int32 I = 0; TWeakObjectPtr<class UHierarchicalInstancedStaticMeshComponent> H; bool bDown = false; FIntVector Key() const { return FIntVector(FMath::RoundToInt(P.X / 10), FMath::RoundToInt(P.Y / 10), GetTypeHash(K.ToString()) % 9973); } FTransform X() const { return FTransform(FRotator(0, Yaw, 0), P, FVector(S)); } };
USTRUCT() struct FDkLive
{
	GENERATED_BODY()
	int32 Lod = -1, Want = -1; bool bBusy = false, bMissing = false;
	UPROPERTY() TArray<TObjectPtr<USceneComponent>> Comps;
	UPROPERTY() TObjectPtr<UStaticMesh> Mesh; UPROPERTY() TObjectPtr<UStaticMesh> Pending; UPROPERTY() TObjectPtr<UStaticMesh> Pending2;
	TArray<FDkPost> Posts; UPROPERTY() TObjectPtr<class UProceduralMeshComponent> Stake; /* hedges and fences */ TArray<struct FDkSection> Soft; TArray<struct FDkSoft> Softs; UPROPERTY() TObjectPtr<class UProceduralMeshComponent> SoftC; bool bStakes = false; TSharedPtr<FDkTile> Data; int32 Tris = 0; bool bStale = false; UPROPERTY() TObjectPtr<USceneComponent> Shell; UPROPERTY() TObjectPtr<USceneComponent> Ground; UPROPERTY() TObjectPtr<USceneComponent> Walls; TSet<int32> Cut; int32 GroundTris = 0;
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
	/** Tiles that have come over the net. */ void Arrived(const TArray<FIntPoint>& T); /** Places we are about to pass, for fetching the map in time. */ TArray<FVector2D> Ahead; /** 0: there is ground here or it is being built, 1: it is on its way over the net, 2: the map ends. */ int32 Edge(const FVector2D& EN) const;
	bool Ready(const FVector2D& EN) const; int32 Busy() const; FString Stats() const; void SetTime(double LocalHour); double Hour = 15.0, UtcOff = 2; /** cloud cover 0-1, sight in metres, falling water in mm/h */ void SetSky(float Cloud, float Sight, float Fall); /** The viewer is under the surface: thick green light instead of air. */ void Under(bool b); /** 0 at night, 1 in the middle of a clear day. */ float Daylight() const; bool bUnder = false; float SkyC = .3f, SkyS = 15000, SkyF = 0; FDateTime Date = FDateTime(2026, 6, 14);
	FDkNav Nav; FVector2D SpawnEN = FVector2D(DkGeo::Frame().SpawnE, DkGeo::Frame().SpawnN); FString SpawnStreet; double Lat = 55.23, Lon = 11.76;
	FVector View = FVector::ZeroVector, Vel = FVector::ZeroVector; TArray<TWeakObjectPtr<AActor>> Keep; // actors that always need solid ground under them
	/** Lets a car break into houses: call each frame with the car's motion. Returns the mass knocked loose. */
	float Ram(const struct FDkRam& R, float HalfLen, int32& Bodies); UStaticMesh* BoxMesh(const FVector& SizeCm, EDkMat M, FColor C); UMaterialInterface* Mat(EDkMat M); /** Whether a house here may be opened without closing a nearer one. */ bool Room(const FVector& P) const; static constexpr int32 MaxOpen = 16; int32 HousesOpen() const { return Houses.Num(); } TSharedPtr<FDkTile> Data(const FIntPoint& K) const { const FDkLive* L = Tiles.Find(K); return L ? L->Data : nullptr; }
	/** Knocks over the posts and signs the car touches; returns the weight it felt. */ float Topple(const struct FDkRam& R, float HalfLen); FVector Struck = FVector::ZeroVector; /** Puts one up again. */ void Raise(const FIntPoint& Tile, const FIntVector& Key); /** Whether the post that stood there has been knocked over. */ bool Lies(FName N, const FVector& P) const; /** The nearest standing one at least Min cm away, and the way along the street. */ /** Tests: have the tile here built again. */ void Again(const FVector2D& EN) { if (FDkLive* L = Tiles.Find(FIntPoint(FMath::FloorToInt(EN.X / 500), FMath::FloorToInt(EN.Y / 500)))) L->bStale = true; } bool FindPost(FName K, const FVector& Near, double Min, FVector& P, FVector& Along) const; UStaticMesh* Prop(FName N);
	/** Drives through hedges and fences; returns the weight it felt. */ float Plough(const struct FDkRam& R, float HalfLen); int32 Ploughed = 0; /** The middle of the hedge or fence nearest to P, and the way across it. */ bool FindSoft(const FVector& Near, bool bFence, FVector& P, FVector& Across) const;
	/** Posts, trees, hedges and fences in this tile that have a hole where they stood give way; bSeen: and are seen to fall. */ void Sink(const FIntPoint& Tile, bool bSeen); void Sinking(float Dt); /** The tree nearest to P. */ bool FindTree(const FVector& P, FVector& At); struct FTree { TWeakObjectPtr<UStaticMeshComponent> C; FVector Foot, Dir; float Yaw = 0, S = 1, A = .03f, W = 0, Down = 0, V = 0, Deep = 0, Tall = 0, T = 0; bool bLies = false; }; /** Trees on their way down or lying there. */ TArray<FTree> Felled;
	double LastBuildMs = 0, MaxFinishMs = 0; /** Fields of 20 m whose ground ADkDig draws. */ void Redo(const FIntPoint& Tile) { if (FDkLive* L = Tiles.Find(Tile)) L->bStale = true; } bool IsCut(const FIntPoint& Field) const; /** Lets the grass here grow anew. */ void Mow(const FVector2D& EN);
private:
	UPROPERTY() TMap<FIntPoint, FDkLive> Tiles; UPROPERTY() TMap<uint8, TObjectPtr<class UMaterialInterface>> Mats; UPROPERTY() TMap<FName, TObjectPtr<UStaticMesh>> PropMesh;
	float SunK = 1; UPROPERTY() TObjectPtr<class UMaterialInstanceDynamic> CloudM; UPROPERTY() TObjectPtr<class UDirectionalLightComponent> SunL; UPROPERTY() TObjectPtr<class USkyLightComponent> Sky; UPROPERTY() TObjectPtr<class UExponentialHeightFogComponent> Fog; UPROPERTY() TObjectPtr<class USkyAtmosphereComponent> Atmo; UPROPERTY() TObjectPtr<class UVolumetricCloudComponent> Cloud; UPROPERTY() TObjectPtr<class UPostProcessComponent> Post;
	UPROPERTY() TMap<FIntPoint, TObjectPtr<class UInstancedStaticMeshComponent>> Lawn; void GrowLawn(); // real blades of grass near the viewer
	UPROPERTY() TArray<TObjectPtr<class ADkHouse>> Houses; TMap<FIntPoint, TSet<int32>> Broken; TSet<uint64> Opening; void Open(const FIntPoint& K, int32 Index, const FVector& Near);
	struct FSwap { FIntPoint K; int32 Index; FVector Near; TSharedPtr<FDkHouse> H; TWeakObjectPtr<UStaticMeshComponent> Shell; TWeakObjectPtr<class UProceduralMeshComponent> Walls; double T; }; TArray<FSwap> Swaps; void Swap(); UStaticMeshComponent* AddShell(FDkLive& L, UStaticMesh* M, const FDkBuilt& B, const FVector& Loc, bool bShow);
	struct FBit { FVector P, V, W; FRotator R; float T, S; int32 K; }; TArray<FBit> Bits; UPROPERTY() TObjectPtr<class UInstancedStaticMeshComponent> BitC[2]; void Litter(float Dt); static void Flat(FDkLive& L, struct FDkSoft& Q);
	int32 Running = 0; TSharedPtr<bool> Alive; double Scan = 0;
	void Start(const FIntPoint& K, int32 Lod); void Finish(const FIntPoint& K, int32 Lod, TSharedPtr<FDkTile> D, TSharedPtr<FDkBuilt> B, TSharedPtr<FDkBuilt> B2); struct FOldGround { TWeakObjectPtr<UProceduralMeshComponent> Old, New; double T; }; TArray<FOldGround> Fading; void Drop(FDkLive& L); TSet<TPair<FIntPoint, FIntVector>> SunkPosts; TMap<FIntPoint, TSet<FIntPoint>> Bare; /* by tile: columns whose tree or hedge is gone */ void Remesh(FDkLive& L, const TSet<int32>& Ch); void Stakes(FDkLive& L, const FIntPoint& K); void Show(FDkPost& P, bool bUp); TMap<FIntPoint, TSet<FIntVector>> Fallen; static int32 LodAt(double D, int32 Cur);
};
