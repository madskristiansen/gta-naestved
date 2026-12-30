#pragma once
#include "CoreMinimal.h"
#include "DkNav.h"

/** The world beyond the map that comes with the game: blocks of 5 x 5 km, fetched over the net ahead of the player and kept on disk (pipeline/dkgeo/atlas.py makes them).
 *  An index tells what there is; a block holds tiles, roads, addresses and town names. -DkAtlas=<address of an index>, -DkAtlas=no: none, -DkAtlasFresh: forget what was kept. */
class FDkAtlas
{
public:
	static FDkAtlas& Get(); ~FDkAtlas();
	/** The packed tile, from any thread. */ bool Read(int32 TX, int32 TY, TArray64<uint8>& Out) const;
	/** What is known of a tile that is not on the disk. */ enum class ESay : uint8 { No, Coming, Here }; ESay Has(const FIntPoint& Tile) const;
	/** On the game thread, a few times a second. Ahead: places we are likely to pass, nearest first. */ void Tick(class ADkWorld* W, const FVector2D& EN, const TArray<FVector2D>& Ahead);
	/** A picture of the map (pipeline/dkgeo/charts.py): level 0 is 5 km wide, each next one five times as wide, level 4 is all of it. Null: none, or on its way. Game thread. */ class UTexture2D* Chart(int32 Z, int32 X, int32 Y); static constexpr double ChartStep[4] = { 5000, 25000, 125000, 625000 };
	FString Say() const; int32 Charted = 0, Fetched = 0, Failed = 0; int64 Bytes = 0;
private:
	struct FEntry { int64 Size = 0; FString Sha, Tag, Pack; int64 At = 0; /* many blocks lie in one file: ours begins here */ }; struct FBlock { FString File; int64 Base = 0; TMap<FIntPoint, TPair<int64, int32>> Tiles; };
	TMap<FIntPoint, FEntry> Known; TMap<FIntPoint, TSharedPtr<FBlock>> Blocks; TSet<FIntPoint> Busy; TMap<FIntPoint, double> Later; FString Url, IndexUrl; mutable FRWLock Lock; bool bAsked = false, bNone = false /* nobody answers */, bMain = false; FEntry Main; void FetchMain(TWeakObjectPtr<class ADkWorld> W); void OpenMain(const FString& File, TWeakObjectPtr<class ADkWorld> W); double Ask = 0; TSharedPtr<bool> Alive = MakeShared<bool>(true);
	struct FChart { FEntry E; class UTexture2D* Tex = nullptr; /* rooted */ double Used = 0, Later = 0; bool bBusy = false; }; TMap<FIntVector, FChart> Charts; int32 ChartBusy = 0; void OpenChart(const FIntVector& K, const FString& Sha, TSharedPtr<TArray<uint8>> D, const FString& Save);
	/** Direction signs in squares of 50 km (pipeline/dkgeo/signs.py), from an address of their own. */ TMap<FString, FEntry> SignFiles; TSet<FString> SignHave; TMap<FString, double> SignLater; FString SignUrl; void Signs(TWeakObjectPtr<class ADkWorld> W, const FVector2D& EN); void OpenSigns(const FString& Sha, TSharedPtr<TArray<uint8>> D, const FString& File, TWeakObjectPtr<class ADkWorld> W);
	void Index(const FString& Json, bool bKeep); void Fetch(const FIntPoint& B, TWeakObjectPtr<class ADkWorld> W); void Open(const FIntPoint& B, const FString& File, TWeakObjectPtr<class ADkWorld> W); static FString Dir(); FString FileOf(const FIntPoint& B, const FEntry& E) const; void Tidy();
};
