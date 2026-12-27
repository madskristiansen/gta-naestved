#pragma once
#include "CoreMinimal.h"

/** Authoritative coordinates are EPSG:25832 metres (E, N, height). Unreal: X = east, Y = south, Z = up, cm. */
namespace DkGeo
{
	constexpr double OriginE = 676000.0, OriginN = 6126000.0;
	constexpr double Tile = 500.0;
	inline FVector ToWorld(double E, double N, double Z) { return FVector((E - OriginE) * 100.0, -(N - OriginN) * 100.0, Z * 100.0); }
	inline FVector2D ToEN(const FVector& W) { return FVector2D(W.X / 100.0 + OriginE, -W.Y / 100.0 + OriginN); }
	FString DataDir(); /** The largest area whose data is there; its name is Region(). */ FString RegionDir(); FString Region(); /** Nearest town or village to a point. */ FString Town(const FVector2D& EN);
	bool LoadGzJson(const FString& Path, TSharedPtr<class FJsonObject>& Out);
	/** Sun elevation/azimuth in degrees (azimuth from grid north, clockwise). */
	void Sun(double Lat, double Lon, const FDateTime& Utc, double& Elev, double& Azim);
}

struct FDkSurface { uint32 Layer = 0; TArray<FVector2f> V; TArray<uint32> I; TArray<FVector4f> Edges; };

struct FDkTile
{
	int32 X = 0, Y = 0, N = 0;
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
