#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DkMesh.h"
#include "DkBreak.generated.h"

/** The volume a moving car is about to sweep through, in world cm. */
struct FDkRam { FVector Pos, Dir, Vel; float Ahead = 0, Half = 95, Top = 145, Ground = 0; };

/** A single building that can be driven through: walls lose the pieces that are hit, loose bricks and furniture are rigid bodies. */
UCLASS() class ADkHouse : public AActor
{
	GENERATED_BODY()
public:
	ADkHouse(); void Init(TSharedPtr<FDkHouse> H, const FVector& Origin, const FVector& Near);
	/** Breaks what lies in the way. Returns the mass (kg) of wall knocked loose; Bodies counts new loose pieces. */
	float Smash(const FDkRam& R, bool bWalls, int32& Bodies);
	virtual void Tick(float Dt) override; TArray<FDkFurniture> Queue;
	FBox Bounds() const; FVector Middle() const { return Bounds().GetCenter(); } FIntPoint Tile; int32 Index = -1; float Area = 0;
private:
	struct FItem { TArray<TWeakObjectPtr<class UStaticMeshComponent>> Parts; FVector C; float R = 0; };
	UPROPERTY() TObjectPtr<class UProceduralMeshComponent> Vis; UPROPERTY() TArray<TObjectPtr<class UProceduralMeshComponent>> Cols; TMap<FIntPoint, int32> CellAt;
	TSharedPtr<FDkHouse> D; TArray<EDkMat> Order; FDkSection Rim; TArray<FItem> Items; FVector Org = FVector::ZeroVector; FRandomStream Rnd;
	void Show(EDkMat M); void Solid(const TSet<FIntPoint>* Dirty); void Furnish(const FDkFurniture& F); void Loose(class UStaticMeshComponent* C, const FVector& V, float Spin);
	class UStaticMeshComponent* Piece(const FVector& SizeCm, EDkMat M, FColor Col, const FTransform& X); bool Hit(const FDkRam& R, const FVector& P, float Extra) const;
};
