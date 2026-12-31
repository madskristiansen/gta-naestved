#pragma once
#include "CoreMinimal.h"
#include "DkGeo.h"

enum class EDkMat : uint8 { Terrain, Asphalt, AsphaltLight, Cycle, Sidewalk, Gravel, Paving, Ballast, Concrete, Driveway, Marking, Water, Brick, Plaster, Wood, Cladding, RoofTile, Eternit, Felt, Thatch, Glass, Trim, Metal, Hedge, Leaves, Bark, Canopy, Grass, Count };
const TCHAR* DkMatName(EDkMat M);

/** Geometry for one material. Input points are tile metres (x east, y north, z up); stored as Unreal cm. */
struct FDkSection
{
	float Sub = 0; // > 0: split quads into pieces of about this size (m), so that parts can be knocked out
	TArray<FVector3f> P, N, T; TArray<FVector2f> UV, UV1; TArray<FColor> C; TArray<int32> I;
	int32 Vert(const FVector3f& p, const FVector3f& n, FVector2f uv, FColor c, const FVector3f& t = FVector3f(1, 0, 0), FVector2f uv1 = FVector2f::ZeroVector)
	{ T.Add(FVector3f(t.X, -t.Y, t.Z)); N.Add(FVector3f(n.X, -n.Y, n.Z)); UV.Add(uv); UV1.Add(uv1); C.Add(c); return P.Add(FVector3f(p.X * 100, -p.Y * 100, p.Z * 100)); }
	/** Adds a triangle facing its first vertex normal, whatever order it is given in. */
	void Tri(int32 a, int32 b, int32 c)
	{ if (FVector3f::DotProduct(FVector3f::CrossProduct(P[b] - P[a], P[c] - P[a]), N[a]) > 0) Swap(b, c); I.Append({ a, b, c }); }
	/** The same for the ground, which always faces up: on a steep bank the smoothed normal of a corner can point the other way. */
	void TriUp(int32 a, int32 b, int32 c)
	{ if (FVector3f::CrossProduct(P[b] - P[a], P[c] - P[a]).Z > 0) Swap(b, c); I.Append({ a, b, c }); }
	/** Planar quad, corners in order; n = outward normal in tile space. */
	void Quad(const FVector3f& a, const FVector3f& b, const FVector3f& c, const FVector3f& d, const FVector3f& n, FColor col, FVector2f uvo = FVector2f::ZeroVector);
	void Face(const FVector3f& a, const FVector3f& b, const FVector3f& c, FColor col); // flat triangle, normal faces up
	void Box(const FVector3f& Centre, const FVector3f& Half, float Angle, FColor col, bool bBottom = false);
	void Append(const FDkSection& O);
};
using FDkMeshes = TMap<EDkMat, FDkSection>;

/** A piece of a hedge or a fence that a car can drive through: its foot from A to B (cm), height, and its vertices V0-V1 in the section Cell. */ struct FDkSoft { FVector3f A, B; float H = 0; int32 Cell = 0, V0 = 0, V1 = 0; bool bFence = false, bDown = false; FIntVector Key() const { return FIntVector(FMath::RoundToInt((A.X + B.X) / 20), FMath::RoundToInt((A.Y + B.Y) / 20), 10007); } };
struct FDkInstance { FVector3f P; float Yaw = 0, S = 1; };
/** Everything built off-thread for one tile at one detail level (0 = full, 1 = medium, 2 = far). */
struct FDkBuilt
{
	FDkMeshes M, Kerbs; TArray<FDkSection> Soft; TArray<FDkSoft> Softs; static constexpr int32 Cells = 8; /* hedges, then fences, in Cells x Cells fields each, so that little has to be changed when something breaks */ FDkSection Collision, Walls, Slopes; int32 GroundTris = 0; /* the first of the collision: bare ground */ TSet<int32> Cut; /* fields of 20 m left to ADkDig */ /* ground etc., buildings */ TMap<FName, TArray<FDkInstance>> Inst;
	class UStaticMesh* Mesh = nullptr; TArray<EDkMat> Slots; int32 Tris = 0;
};
/** Lawn or meadow at this terrain class: height factor, 0 = no grass. Col gets the matching ground colour. */
float DkGrass(uint8 Class, FLinearColor& Col);
void DkBuildTile(const FDkTile& T, int32 Lod, FDkBuilt& Out, const TSet<int32>* Skip = nullptr, int32 Part = 0, const TSet<int32>* Cut = nullptr); // Part: 0 everything, 1 all but buildings, 2 only buildings
/** The ground and paving of one field of 20 x 20 m (east + 25 * north) in pieces of 1 m, without the columns that are Gone (east + 500 * north). */ void DkGroundPiece(const FDkTile& T, int32 Field, const TSet<int32>& Gone, FDkBuilt& Out);
/** One building as a shell that can be broken: outer walls in small pieces, an inner leaf, floor, ceiling and furniture places. */
struct FDkFurniture { FName Kind; FVector3f P; float Yaw = 0; };
struct FDkHouse
{
	FDkMeshes M; EDkMat Wall = EDkMat::Brick; FColor WallCol; float Floor = 0, Eave = 0, Low = 0; /* ground at the lowest corner */ bool bInside = false; TArray<FVector2f> Ring; TArray<FDkFurniture> Items;
	static constexpr float Leaf = .30f; // distance between outer and inner face, m
};
bool DkBuildHouse(const FDkTile& T, int32 Index, FDkHouse& Out);
/** Building outline hit first by the segment a-b (tile metres), or -1. T01 = position along the segment. */
int32 DkHitBuilding(const FDkTile& T, const FVector2f& a, const FVector2f& b, float& T01);
/** Procedural plants and street furniture, shared by all tiles. */
void DkBuildProp(FName Kind, FDkMeshes& Out);
/** Thickness and height in cm and weight felt by a car, for street furniture that can be knocked over; zero for all else. */
FVector DkPostSize(FName Kind);
void DkFillMesh(class UStaticMesh* Mesh, const TArray<const FDkMeshes*>& Lods, TArray<EDkMat>& Slots);
