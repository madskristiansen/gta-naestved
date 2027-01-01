#pragma once
#include "CoreMinimal.h"

struct FDkEdge { int32 A, B; FString Name, Cls; int32 Speed = 50, OneWay = 0; bool bCar = false, bRoundabout = false, bMain = false, bFrom = false, bTo = false, bFar = false /* known only as a line on the large map */; float Len = 0, Width = 5; TArray<FVector2D> P; TArray<FVector2f> Deck; /* a long bridge or a tunnel: metres along it, height */ bool bTunnel = false;
	/** The place so many metres along it. Between the ends of a long street the straight line is no guide: a bridge can bend by hundreds of metres. */ FVector2D Spot(float M) const { for (int32 i = 0; i + 1 < P.Num(); i++) { const float l = float((P[i + 1] - P[i]).Size()); if (M <= l || i + 2 == P.Num()) return FMath::Lerp(P[i], P[i + 1], l > .01f ? FMath::Clamp(M / l, 0.f, 1.f) : 0.f); M -= l; } return P.Num() ? P[0] : FVector2D::ZeroVector; }
	/** How far along it the place nearest to Q is. */ float Along(const FVector2D& Q) const { float at = 0, l = 0; double m = 1e18; for (int32 i = 0; i + 1 < P.Num(); i++) { const FVector2D q = FMath::ClosestPointOnSegment2D(Q, P[i], P[i + 1]); if (const double d = (q - Q).SizeSquared(); d < m) { m = d; at = l + float((q - P[i]).Size()); } l += float((P[i + 1] - P[i]).Size()); } return at; }
	/** No place for people on foot. */ bool Fast() const { return Cls.StartsWith(TEXT("motorway")) || Cls.StartsWith(TEXT("trunk")); }
	/** Metres from the middle of a one-way road to the middle of its right-hand lane; as wide as the pipeline paints it (roads.py: width, markings). */ float Right() const { const int32 n = bRoundabout || Cls == TEXT("service") ? 1 : FMath::Max(1, FMath::RoundToInt32((Width - 1) / 3.4f)); return (n - 1) * .5f * (Width - .8f) / n; } };
struct FDkPlace { FString Label; FVector2D EN; int32 Size = 0; /* 3 city, 2 town, 1 village */ }; struct FDkTown { FString N; FVector2D P; double R; };
/** Roads and places of one piece of the map, read on any thread; Id are the junctions' OSM numbers. */
struct FDkNavPart { TArray<int64> Id; TArray<FVector> Nodes; TArray<FDkEdge> Edges; TArray<FDkPlace> Places; TArray<FDkTown> Towns; TArray<FIntPoint> Tiles; void Read(const TSharedPtr<class FJsonObject>& Nav, const TSharedPtr<class FJsonObject>& Find); /** The main roads of all there is, in degrees. */ void ReadFar(const TSharedPtr<class FJsonObject>& J); };

/** The real road network: street lookup for the HUD, address search and A* routing. */
class FDkNav
{
public:
	TArray<FVector> Nodes; TArray<FDkEdge> Edges; TArray<TArray<int32>> Out; TArray<FDkPlace> Places;
	bool Load(const FString& Region);
	/** Joins another piece to the network. Numbers of nodes and edges stay as they are. */ void Add(const FDkNavPart& N); int32 Version = 0; /* goes up when the network grew */
	/** Nearest edge; Dir (may be zero) favours roads aligned with travel. Returns -1 if nothing within MaxD metres. */
	int32 Nearest(const FVector2D& EN, const FVector2D& Dir, float MaxD, bool bCarOnly, bool bNamed, FVector2D* Snap = nullptr, float* Dist = nullptr, const FString& Only = FString(), int32 Net = 0) const; // Net 1: main network, 2: roads that lead to it, 3: roads it leads to (they differ where one-way roads cross the map's edge)
	bool Route(const FVector2D& From, const FVector2D& To, TArray<FVector2D>& Path, TArray<int32>& PathEdges, float& Metres, float& Seconds, bool* bFar = nullptr, bool bLines = false /* the first and last piece may be a line of the large map even where the road itself is here */, TArray<int32>* Of = nullptr /* the edge that leads to each point */) const; // bFar: part of it leads over roads that are not here yet
	/** Which road to take from a junction towards a place, by time; Came: the road one comes from, turning round costs extra. Sec: the time it takes. */ int32 Toward(int32 Node, int32 Came, const FVector2D& To, float* Sec = nullptr) const;
	TArray<FDkPlace> Search(const FString& Q, int32 Max) const;
	/** Main roads of the whole world map, for planning beyond what is loaded. */ void AddFar(const FDkNavPart& N); void FarNear(const FVector2D& EN, float R, TArray<int32>& OutE) const; int32 FarEdges = 0; /** Towns of the large map, the biggest first. */ TArray<FDkPlace> Big;
	/** No place for people on foot: a motorway, a car tunnel of some length, and the ramps with its name. */ bool NoFoot(int32 Edge) const;
	/** Inside a road tunnel; Z in metres. */ bool Tunnel(const FVector2D& EN, double Z) const;
	void EdgesNear(const FVector2D& EN, float R, TArray<int32>& OutE) const;
private:
	TMap<FIntPoint, TArray<int32>> Grid; TMap<int64, int32> ById; TArray<TArray<int32>> In; TBitArray<> Fw, Bw; TArray<TArray<int32>> OutFar; TMap<FIntPoint, TArray<int32>> GridFar; TMap<FIntPoint, TArray<int32>> Loose; /* roads of the first map that reach out of it: they give way to those of the piece next door */
	/** What is left of such a road inside the first map: from its end there to the first junction the piece next door knows on it. Neither of the two has that stretch as a road of its own, because they are cut at different junctions. */ struct FStub { int32 E, Home, Piece = -1; bool bA; float At = 1e9f; }; TArray<FStub> Stubs; void Mend(const TArray<int32>& New, TArray<int32>& Touched);
	void Put(int32 E); void Cut(int32 E); void Grow(TArray<int32>& Q, bool bBack); void Flags();
};
