// Digging and building in cells of one metre, as in a world of blocks: the ground is smooth until somebody touches it.
#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DkNet.h"
#include "DkDig.generated.h"

/** The fields of 20 x 20 m whose ground is drawn here, in pieces of 1 m, and left out of the mesh of the tile: there digging shows at once. By field counted from 0,0 (east, north). */
struct FDkDigStore { /** Those of a tile: east + 25 * north. */ static TSet<int32> Cut(const FIntPoint& Tile); static void Set(const FIntPoint& Field, bool bCut); static void Clear(); /** Columns of 1 m whose top is gone: nothing that stood there can go on standing. In Cut() they are 1000 + east + 500 * north. */ static bool Open(const FVector2D& EN); static TArray<FIntPoint> Holes(const FIntPoint& Tile); static void Hole(const FIntPoint& Column, bool bOpen); /** How many of the first triangles of this piece are bare ground, where grass can grow. */ static int32 Bare(const class UPrimitiveComponent* C); };

UCLASS() class ADkDig : public AActor
{
	GENERATED_BODY()
public:
	ADkDig(); static ADkDig* Get(const UObject* C); virtual void Tick(float Dt) override; virtual void EndPlay(const EEndPlayReason::Type R) override;
	/** On foot: what the keys do. True: the mouse buttons and the wheel are taken. */ bool Keys(class ADkPlayerController* PC, class ADkCharacter* Me, float Dt); bool bOut = false; int32 Pick = 0; float Swing = 0; /* 1: just struck, falls to 0 */ FString Note() const; static const TCHAR* Kind(int32 K); static constexpr int32 Kinds = 10; static FLinearColor Colour(int32 K);
	/** From the shared world: what changed in a square of 64 m after number From, up to number Upto. Returns the number up to which all is known now. */ uint32 Land(int32 X, int32 Y, uint32 From, uint32 Upto, const FDkCell* C, int32 N); /** Joined: everything is told from the start again. */ void Joined(bool bOther);
	/** Whether the top of the ground is gone here (metres east and north). */ bool Open(const FVector2D& P) const { return Gone(FMath::FloorToInt(P.X), FMath::FloorToInt(P.Y)); } /** Whether somebody whose soles are here stands in a hole, where being under the ground is as it should be. */ bool InHole(const FVector& P) const; /** A tool in the hands of a figure; Swing as above. */ static void Hold(class USkeletalMeshComponent* M, bool bOn, bool bPick, float Swing, float Size); void Test(class ADkPlayerController* PC, float Dt); void Press(class ADkPlayerController* PC, float Dt); void TestFall(class ADkPlayerController* PC, float Dt);
 /** How deep it is here, metres. */ int32 Deep(const FVector2D& P) const { const int32 x = FMath::FloorToInt(P.X), y = FMath::FloorToInt(P.Y), t = Top(x, y); int32 k = 0; while (k < 40 && At(FIntVector(x, y, t - k)) == 0) k++; return k; } /** What is in the way on the roads near us: holes, and what somebody has built. */ struct FSpot { FVector2D P; double Z; }; const TArray<FSpot>& OnRoad(const FVector2D& Me);
private:
	TArray<FSpot> Spots; FVector2D SpotAt = FVector2D(1e9); bool bSpots = true; double SpotT = 0, SinkT = 0; TMap<FIntPoint, bool> Sunk; /* tiles where something may have lost its footing; true: just now, so it is seen falling */
	struct FWait { uint8 What, Was; bool bWas; double At, Sent; }; TMap<FIntVector, uint8> Cells; TMap<FIntPoint, TArray<int32>> Cols; /* the changed heights of a column */ TMap<FIntVector, FWait> Wait; TMap<FIntPoint, uint32> Have; TSet<FIntPoint> Dirty; UPROPERTY() TMap<FIntPoint, TObjectPtr<class UProceduralMeshComponent>> Mesh; /** The smooth ground of a field. */ UPROPERTY() TMap<FIntPoint, TObjectPtr<class UProceduralMeshComponent>> Land_; TSet<FIntPoint> Held; double SeeAt = 0, SlowB = 0; float TestT = 0; int32 TestI = 0; void Take(const FIntPoint& R); void Leave(const FIntPoint& R); void Fields(class ADkPlayerController* PC); UPROPERTY() TObjectPtr<class UProceduralMeshComponent> Frame; bool bShared = false, bOwn = false, bSave = false, bLive = false; double SaveAt = 0; float Cool = 0, Row = 0, Help = 0; bool bPick = false; FIntVector Aim, Put; bool bAim = false, bPut = false;
	void Set(const FIntVector& C, uint8 What); void Do(const FIntVector& C, uint8 What); int32 Top(int32 X, int32 Y) const; bool High(double X, double Y, double& Z) const; int32 At(const FIntVector& C) const; bool Gone(int32 X, int32 Y) const; bool Build(const FIntPoint& R); void Look(class ADkPlayerController* PC, class ADkCharacter* Me); void Empty(); void Load(); void Save();
};
