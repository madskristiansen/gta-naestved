#include "DkDent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "StaticMeshResources.h"

void UDkDents::Parts(const TArray<UStaticMeshComponent*>& P) { Mend(); All.Empty(); for (UStaticMeshComponent* C : P) if (C && C->GetStaticMesh()) { FPart F; F.From = C; All.Add(F); } }
UDkDents::UDkDents() { PrimaryComponentTick.bCanEverTick = true; }
void UDkDents::Feel(const FVector& P, FVector N, float Dv)
{
	if (Dv < 100 || Dv <= HitV || !All.Num() || !All[0].From.IsValid()) return; const FTransform X = All[0].From->GetComponentTransform(); const FVector l = X.InverseTransformPosition(P); if (FMath::Abs(N.Z) > .7 && l.Z < 60) return; /* its underside on the ground */ FVector n = X.InverseTransformVectorNoScale(N).GetSafeNormal(); if ((n | (FVector(0, 0, 70) - l)) < 0) n = -n; HitV = Dv; HitP = FVector(l.X, l.Y * .8, FMath::Max(l.Z, 48.)); HitD = n;
}
void UDkDents::TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* F) { Super::TickComponent(Dt, Type, F); if ((Rest -= Dt) > 0) { HitV = 0; return; } if (HitV > 0) { const float v = HitV; HitV = 0; Rest = .12f; Blow(HitP, HitD, v); } }
void UDkDents::Mend()
{
	for (FPart& F : All) { if (F.C.IsValid()) F.C->DestroyComponent(); if (F.From.IsValid()) F.From->SetVisibility(true); F.C = nullptr; F.S.Empty(); } Keep.Empty(); Sum = 0; Blows = 0;
}
bool UDkDents::Copy(FPart& F)
{
	UStaticMeshComponent* C = F.From.Get(); if (!C) return false; UStaticMesh* M = C->GetStaticMesh(); const FStaticMeshRenderData* D = M ? M->GetRenderData() : nullptr; if (!D || !D->LODResources.Num()) return false; const FStaticMeshLODResources& L = D->LODResources[0]; const auto& Pb = L.VertexBuffers.PositionVertexBuffer; const auto& Vb = L.VertexBuffers.StaticMeshVertexBuffer;
	if (!M->bAllowCPUAccess || !Pb.GetNumVertices() || !Pb.GetVertexData() || !L.IndexBuffer.GetNumIndices()) { static TSet<FString> Said; if (!Said.Contains(M->GetName())) { Said.Add(M->GetName()); UE_LOG(LogTemp, Warning, TEXT("DK dent: %s cannot be dented (no copy in memory)"), *M->GetName()); } return false; }
	const double t = FPlatformTime::Seconds(); UProceduralMeshComponent* Q = NewObject<UProceduralMeshComponent>(GetOwner()); Q->SetCollisionEnabled(ECollisionEnabled::NoCollision); Q->SetupAttachment(C); Q->RegisterComponent(); F.C = Q; Keep.Add(Q); const FIndexArrayView I = L.IndexBuffer.GetArrayView(); int32 nv = 0;
	for (const FStaticMeshSection& S : L.Sections)
	{
		FPart::FSec& X = F.S.AddDefaulted_GetRef(); TArray<int32> Id; TMap<uint32, int32> Map; Id.Reserve(S.NumTriangles * 3); for (uint32 i = 0; i < S.NumTriangles * 3; i++)
		{
			const uint32 v = I[S.FirstIndex + i]; if (const int32* k = Map.Find(v)) { Id.Add(*k); continue; } const int32 k = X.P.Num(); Map.Add(v, k); Id.Add(k); X.P.Add(FVector(Pb.VertexPosition(v))); X.N.Add(FVector(FVector3f(Vb.VertexTangentZ(v)))); X.U.Add(FVector2D(Vb.GetVertexUV(v, 0))); X.T.Add(FProcMeshTangent(FVector(FVector3f(Vb.VertexTangentX(v))), Vb.VertexTangentZ(v).W < 0));
		}
		X.P0 = X.P; nv += X.P.Num(); const int32 s = F.S.Num() - 1; Q->CreateMeshSection(s, X.P, Id, X.N, X.U, {}, X.T, false); Q->SetMaterial(s, C->GetMaterial(S.MaterialIndex));
	}
	C->SetVisibility(false); UE_LOG(LogTemp, Display, TEXT("DK dent: %s copied, %d corners in %d parts, %.1f ms"), *M->GetName(), nv, F.S.Num(), (FPlatformTime::Seconds() - t) * 1000); return true;
}
void UDkDents::Blow(const FVector& At, const FVector& Dir, float Dv)
{
	const float Deep = FMath::Clamp((Dv - 120) * .024f, 0.f, 34.f); if (Deep < 1) return; const double t = FPlatformTime::Seconds(); const FVector D = Dir.GetSafeNormal(); const float R = 34 + Deep * 2.4f; const FVector Se(FMath::FRand() * 90, FMath::FRand() * 90, FMath::FRand() * 90); int32 moved = 0;
	auto Shift = [&](const FVector& p)
	{ // how far the metal at p goes: most in the middle, in folds rather than as a smooth bowl
		const FVector q = p - At; const double a = q | D, r2 = ((q - D * a).SizeSquared() + a * a * .45) / (R * R); if (r2 >= 1) return FVector::ZeroVector; const double w = FMath::Square(1 - r2); const FVector s = p + Se;
		const double f = FMath::Sin(s.X * .31 + s.Z * .17) * FMath::Sin(s.Y * .27 - s.Z * .21) + .5 * FMath::Sin(s.X * .73 - s.Y * .58) * FMath::Sin(s.Z * .81 + s.Y * .33); const FVector side(FMath::Sin(s.Y * .37 + s.Z * .29), FMath::Sin(s.X * .33 - s.Z * .41), FMath::Sin(s.X * .29 + s.Y * .35));
		return D * (Deep * w * (.8 + .3 * f)) + side * (Deep * .12 * w);
	};
	for (FPart& F : All)
	{
		if (!F.C.IsValid() && !Copy(F)) continue; for (int32 s = 0; s < F.S.Num(); s++)
		{
			FPart::FSec& X = F.S[s]; bool any = false; for (int32 i = 0; i < X.P.Num(); i++)
			{
				const FVector p = X.P[i], v = Shift(p); if (v.IsZero()) continue; const FVector g = X.P0[i], n0 = X.N[i]; FVector e = p + v - g; if (e.SizeSquared() > 42 * 42) e = e.GetSafeNormal() * 42; X.P[i] = g + e; any = true; moved++;
				FVector a, b; n0.FindBestAxisVectors(a, b); const FVector pa = a + (Shift(p + a) - v), pb = b + (Shift(p + b) - v); FVector n = FVector::CrossProduct(pa, pb).GetSafeNormal(); if ((n | n0) < 0) n = -n; if (!n.IsZero()) X.N[i] = n;
			}
			if (any) F.C->UpdateMeshSection(s, X.P, X.N, X.U, TArray<FColor>(), X.T);
		}
	}
	if (!moved) return; Sum += Deep; Blows++; UE_LOG(LogTemp, Display, TEXT("DK dent %d: %.0f km/h lost at (%.0f, %.0f, %.0f), %.0f cm deep, %d corners moved in %.1f ms, harm %.2f"), Blows, Dv * .036, At.X, At.Y, At.Z, Deep, moved, (FPlatformTime::Seconds() - t) * 1000, Harm());
}
float UDkDents::At(const FVector& P, float R) const
{
	float m = 0; for (const FPart& F : All) for (const auto& X : F.S) for (int32 i = 0; i < X.P.Num(); i += 3) if (FVector::DistSquared(X.P0[i], P) < R * R) m = FMath::Max(m, float(FVector::Dist(X.P[i], X.P0[i]))); return m;
}
