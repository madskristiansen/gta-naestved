#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DkSigns.generated.h"

/** One direction sign, as pipeline/dkgeo/signs.py wrote it: where it stands and what it says. How it looks is the custom of its country. */
struct FDkSign
{
	struct FRow { TCHAR Arrow = 'u'; TArray<FString> Ref, To; bool bFast = false; }; FVector2D EN; float Dir = 0; /* of travel, degrees anticlockwise from east */ int32 Kind = 0; /* 0 at an exit, 1 before it, 2 before a junction, 3 where a town begins */ FString Land, Num, Name; TArray<FRow> Rows; int32 M = 0;
	/** Width and height of the board and the height of its lower edge, m. */ FVector3f Size() const; /** Height of a line of text, m. */ float Line() const { return Kind < 2 ? .46f : .27f; }
	/** Where its middle stands in this tile: beside the road, clear of paving and houses. False: no room. Used by the tile's builder (the posts) and by ADkSigns (the board). */ bool Spot(const struct FDkTile& T, FVector2f& Mid) const;
	/** The two posts, in tile metres. */ void Legs(const FVector2f& Mid, FVector2f (&P)[2]) const;
};
/** All signs known so far, by tile; from any thread. */
struct FDkSignStore { static void Read(const TSharedPtr<class FJsonObject>& J, TArray<FIntPoint>& Tiles); static TArray<TSharedPtr<const FDkSign>> At(const FIntPoint& Tile); };

/** The boards of the signs near us, drawn when we come near. Their posts belong to the tiles, so they fall, are mended and are shared like lamp posts. -DkSigns: pictures of the nearest, the second of them is run into; -DkLand=de: all as in that country. */
UCLASS() class ADkSigns : public AActor
{
	GENERATED_BODY()
public:
	ADkSigns(); virtual void Tick(float Dt) override; void Test(class ADkPlayerController* PC, float Dt);
private:
	struct FBoard { TSharedPtr<const FDkSign> S; FVector P, Leg, Leg2; FRotator R; bool bDown = false; }; TMap<const FDkSign*, FBoard> Boards; UPROPERTY() TMap<uint64, TObjectPtr<class UProceduralMeshComponent>> Mesh; UPROPERTY() TMap<uint64, TObjectPtr<class UTextureRenderTarget2D>> Pic; double Next = 0;
	class UTextureRenderTarget2D* Draw(const FDkSign& S); void Drop(const FDkSign* S);
};
