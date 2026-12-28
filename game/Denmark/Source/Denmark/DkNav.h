#pragma once
#include "CoreMinimal.h"

struct FDkEdge { int32 A, B; FString Name, Cls; int32 Speed = 50, OneWay = 0; bool bCar = false, bRoundabout = false, bMain = false, bFrom = false, bTo = false; float Len = 0, Width = 5; TArray<FVector2D> P; };
struct FDkPlace { FString Label; FVector2D EN; };

/** The real road network: street lookup for the HUD, address search and A* routing. */
class FDkNav
{
public:
	TArray<FVector> Nodes; TArray<FDkEdge> Edges; TArray<TArray<int32>> Out; TArray<FDkPlace> Places;
	bool Load(const FString& Region);
	/** Nearest edge; Dir (may be zero) favours roads aligned with travel. Returns -1 if nothing within MaxD metres. */
	int32 Nearest(const FVector2D& EN, const FVector2D& Dir, float MaxD, bool bCarOnly, bool bNamed, FVector2D* Snap = nullptr, float* Dist = nullptr, const FString& Only = FString(), int32 Net = 0) const; // Net 1: main network, 2: roads that lead to it, 3: roads it leads to (they differ where one-way roads cross the map's edge)
	bool Route(const FVector2D& From, const FVector2D& To, TArray<FVector2D>& Path, TArray<int32>& PathEdges, float& Metres, float& Seconds) const;
	/** Which road to take from a junction towards a place, by time; Came: the road one comes from, turning round costs extra. Sec: the time it takes. */ int32 Toward(int32 Node, int32 Came, const FVector2D& To, float* Sec = nullptr) const;
	TArray<FDkPlace> Search(const FString& Q, int32 Max) const;
	void EdgesNear(const FVector2D& EN, float R, TArray<int32>& OutE) const;
private:
	TMap<FIntPoint, TArray<int32>> Grid;
};
