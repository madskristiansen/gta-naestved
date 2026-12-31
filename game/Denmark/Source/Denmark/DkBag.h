// What one carries and what can be made of it: stacks, a grid of 2 x 2 or 3 x 3, an oven, chests and tools that wear out. By the well-known rules of worlds of blocks.
#pragma once
#include "CoreMinimal.h"

class ADkPlayerController; class ADkDig; class UTexture2D;

/** The numbers are in the saved files: only add. 1 to 15 are the blocks of the shared world. */
namespace DkI { enum : uint8 { None, Dirt, Planks, Bricks, Concrete, Glass, Plaster, RoofTile, Paving, StrawBale, RedWood, Bench, Oven, Chest, Cobble, Log, Stick = 20, Coal, Charcoal, RawIron, Iron, RawCopper, Copper, RawGold, Gold, Diamond, Quartz, Clay, Brick, Sand, Shale, Rubber, Straw, Cloth, Wheel, Chip, Engine, Shell, Wing, Prop, Rotor, Lamp, Kit, Tool = 60 /* + 4 * tier (wood, stone, iron, gold, diamond) + kind (pick, spade, axe, sickle) */, Car = 100 /* + model */, Craft = 130 /* + kind, see DkMade */, Count = 140 }; }

struct FDkSlot { uint8 K = 0, N = 0; uint16 Worn = 0; bool Same(const FDkSlot& o) const { return K == o.K && Worn == o.Worn; } void Less(int32 n = 1) { if (N <= n) *this = FDkSlot(); else N -= n; } };
struct FDkOven { FDkSlot In, Fuel, Out; float Burn = 0, Full = 1, Done = 0; };
struct FDkRecipe { uint8 Out, N; const char* P; /* rows with | between them, a letter for each thing */ bool bLoose = false; /* in any order */ };

struct FDkBag
{
	FDkSlot S[36] /* the first nine are at hand */, Grid[9], Hand; int32 At = 0; bool bFree = false; /* build without end, as before there was a bag */ TMap<FIntVector, FDkOven> Ovens; TMap<FIntVector, TArray<FDkSlot>> Chests; bool bDirty = false; bool bTest = false; double SaveAt = 0;
	static FString Name(uint8 K); static int32 Max(uint8 K); static int32 Wear(uint8 K); static bool IsTool(uint8 K) { return K >= DkI::Tool && K < DkI::Tool + 20; } static int32 ToolKind(uint8 K) { return IsTool(K) ? (K - DkI::Tool) % 4 : -1; } static float Fuel(uint8 K); static uint8 Smelt(uint8 K); static UTexture2D* Icon(uint8 K);
	static const TArray<FDkRecipe>& All(); static bool Fits(char C, uint8 K); static uint8 Shown(char C); /** What the grid gives; nothing: K is 0. */ static FDkSlot Match(const FDkSlot* G); void Made(); /* takes one of each from the grid */ /** Lays a recipe into the grid from the bag. */ bool Lay(const FDkRecipe& R, bool bBench);
	/** What the earth of this cell is made of; Down: 0 the uppermost. */ static uint8 Earth(int32 X, int32 Y, int32 Z, int32 Down); static bool Ore(uint8 K) { return K == DkI::Coal || K == DkI::RawIron || K == DkI::RawCopper || K == DkI::RawGold || K == DkI::Diamond || K == DkI::Quartz || K == DkI::Shale; }
	/** Seconds until it gives way to what is in the hand, and whether anything is left of it. */ static float Time(uint8 What, bool bEarth, uint8 With, bool& bDrop);
	const FDkSlot& Held() const { return S[At]; } /** How many did not fit. */ int32 Add(uint8 K, int32 N, uint16 Worn = 0); bool Room(uint8 K, int32 N) const; void Used(int32 n = 1); void Tick(float Dt); void Load(); void Save(); void Home(); /* what lies in the grid and in the hand goes back */
	/** Puts down a car, a craft or uses a thing; true: it was one of those. */ bool Use(ADkPlayerController* PC, ADkDig* D); struct FOwn { int32 Id; FVector P; FRotator R; }; TArray<FOwn> Own; bool bOwn = false; void Crafts(ADkPlayerController* PC, bool bBack); TArray<FString> Prove() const; /* what is wrong with the recipes */ static TArray<FString> Clicks(); /* and with the clicks in the panel */
	/** The panel: 0 the bag, 1 a bench, 2 an oven, 3 a chest. */ static TSharedRef<class SWidget> Panel(TSharedRef<FDkBag> B, int32 Mode, const FIntVector& Cell, TFunction<void()> Shut);
};
