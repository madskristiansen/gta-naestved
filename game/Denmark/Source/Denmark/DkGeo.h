#pragma once
#include "CoreMinimal.h"

struct FDkTown;
/** Authoritative coordinates are metres (E, N, height) in the UTM zone the map is made in (zone 32, EPSG:25832, for all of Denmark). A place on earth is a zone + E, N; a tile is a zone + floor(E/500), floor(N/500). Unreal: X = east, Y = south, Z = up, cm, counted from Frame(): always go through ToWorld and ToEN. */
namespace DkGeo
{
	/** Where Unreal's zero is: near the start of the map in use, the same from start to end of the program. South of the equator Zone is negative. -DkOrigin=E,N puts it elsewhere, to test what distance does. */
	struct FFrame { int32 Zone = 32; double E = 676000, N = 6126000, SpawnE = 675406.4, SpawnN = 6123925.6; /** What the map that came with the game covers. */ FBox2D Home = FBox2D(ForceInit); }; const FFrame& Frame();
	constexpr double Tile = 500.0;
	inline FVector ToWorld(double E, double N, double Z) { return FVector((E - Frame().E) * 100.0, -(N - Frame().N) * 100.0, Z * 100.0); }
	inline FVector2D ToEN(const FVector& W) { return FVector2D(W.X / 100.0 + Frame().E, -W.Y / 100.0 + Frame().N); }
	/** Degrees (X = latitude, Y = longitude) to metres in a zone and back, to the millimetre also far outside the zone; pipeline/dkgeo/region.py does the same with PROJ. */ FVector2D FromLatLon(const FVector2D& LL, int32 Zone); FVector2D ToLatLon(const FVector2D& EN, int32 Zone);
	/** The zone a place belongs to: six degrees each, but all of Denmark is in 32. */ int32 HomeZone(const FVector2D& LL); /** Degrees from true north to the north of the zone's grid, clockwise. */ double GridNorth(const FVector2D& LL, int32 Zone);
	/** The country a place is in, two small letters, at sea the nearest one; empty far out or where it is not known (lands.gz, pipeline/dkgeo/lands.py). */ FString Land(const FVector2D& EN); /** Its name in Danish. */ FString LandName(const FString& Land); /** What is mostly spoken there: da, de, sv ... */ FString Speech(const FString& Land);
	/** File of a tile, from DataDir(). */ FString TileFile(int32 Zone, int32 TX, int32 TY); /** Projections against known points. */ bool SelfTest();
	FString DataDir(); /** The largest area whose data is there; its name is Region(). */ FString RegionDir(); FString Region(); /** Nearest town or village to a point. */ FString Town(const FVector2D& EN);
	void AddTowns(const TArray<FDkTown>& T); bool GzJson(const uint8* P, int64 N, TSharedPtr<class FJsonObject>& Out);
	bool LoadGzJson(const FString& Path, TSharedPtr<class FJsonObject>& Out);
	/** Sun elevation/azimuth in degrees (azimuth from the north of the frame's grid, clockwise). */
	void Sun(double Lat, double Lon, const FDateTime& Utc, double& Elev, double& Azim);
}

struct FDkSurface { uint32 Layer = 0; TArray<FVector2f> V; TArray<uint32> I; TArray<FVector4f> Edges; };

struct FDkTile
{
	int32 X = 0, Y = 0, N = 0; bool bCut = false; /* the quays of the big ferries in it have been seen to */
	TArray<float> H; TArray<uint8> C;
	TArray<FDkSurface> Surfaces;
	TArray<FVector2f> WV; TArray<float> WZ; TArray<uint32> WI;
	TArray<FVector2f> Marks;
	TArray<TSharedPtr<class FJsonValue>> Bld, Lin, Prp;

	bool Load(int32 TX, int32 TY);
	/** Terrain height exactly as the 2 m mesh is triangulated. x, y in tile metres. */
	float Height(float x, float y) const;
	uint8 Class(float x, float y) const { return C[FMath::Clamp(FMath::RoundToInt(y / 2), 0, N - 1) * N + FMath::Clamp(FMath::RoundToInt(x / 2), 0, N - 1)]; }
	FVector3f Normal(float x, float y) const;
};
