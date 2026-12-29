#include "DkGeo.h"
#include "DkPark.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/Compression.h"
#include "Serialization/JsonSerializer.h"
#include "Dom/JsonObject.h"

FString DkGeo::Region()
{ // the area with the most tiles, if several have been built
	static const FString R = []
	{
		FString best; double most = 0; TSharedPtr<FJsonObject> J; FString T; const TSharedPtr<FJsonObject>* G = nullptr; if (FFileHelper::LoadFileToString(T, *(DataDir() / TEXT("manifest.json"))) && FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(T), J) && J && J->TryGetObjectField(TEXT("regions"), G))
			for (const auto& r : (*G)->Values) { const FString n(*r.Key); const TArray<TSharedPtr<FJsonValue>>* B = nullptr; const TSharedPtr<FJsonObject>* O = nullptr; if (!r.Value->TryGetObject(O) || !(*O)->TryGetArrayField(TEXT("bounds"), B) || B->Num() < 4 || !FPaths::FileExists(DataDir() / TEXT("regions") / n / TEXT("nav.json.gz"))) continue; const double a = ((*B)[2]->AsNumber() - (*B)[0]->AsNumber()) * ((*B)[3]->AsNumber() - (*B)[1]->AsNumber()); if (a > most) { most = a; best = n; } }
		return best.IsEmpty() ? FString(TEXT("naestved")) : best;
	}(); return R;
}
FString DkGeo::RegionDir() { return DataDir() / TEXT("regions") / Region(); }
FString DkGeo::Town(const FVector2D& P)
{
	struct FTown { FString N; FVector2D P; double R; }; static const TArray<FTown> L = [] { TArray<FTown> Q; TSharedPtr<FJsonObject> J; const TArray<TSharedPtr<FJsonValue>>* A = nullptr; if (LoadGzJson(RegionDir() / TEXT("sites.json.gz"), J) && J->TryGetArrayField(TEXT("towns"), A)) for (const auto& v : *A) { const auto& a = v->AsArray(); Q.Add({ a[0]->AsString(), FVector2D(a[1]->AsNumber(), a[2]->AsNumber()), a[3]->AsNumber() }); } return Q; }();
	FString b = TEXT("N\u00e6stved"); double m = 1e18; for (const FTown& t : L) { const double d = FVector2D::Distance(t.P, P) / t.R; if (d < m) { m = d; b = t.N; } } return b;
}
FString DkGeo::DataDir()
{
	static const FString D = []
	{ // the map data lives beside the project; a packaged game looks for it in the folders above itself
		FString P; if (FParse::Value(FCommandLine::Get(), TEXT("DkData="), P)) return FPaths::ConvertRelativePathToFull(P);
		P = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir()); for (int32 i = 0; i < 6; i++, P = FPaths::GetPath(P)) if (FPaths::DirectoryExists(P / TEXT("data/world"))) return P / TEXT("data/world");
		return FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / TEXT("../../data/world"));
	}(); return D;
}

static FString Utf8(const uint8* P, int64 L) { FUTF8ToTCHAR S(reinterpret_cast<const ANSICHAR*>(P), (int32)L); return FString(S.Length(), S.Get()); }

bool DkGeo::LoadGzJson(const FString& Path, TSharedPtr<FJsonObject>& Out)
{
	TArray64<uint8> B; if (!FFileHelper::LoadFileToArray(B, *Path) || B.Num() < 8) return false;
	const uint32 Size = *reinterpret_cast<const uint32*>(B.GetData() + B.Num() - 4);
	TArray64<uint8> R; R.SetNumUninitialized(Size);
	if (!FCompression::UncompressMemory(NAME_Gzip, R.GetData(), (int64)Size, B.GetData(), (int64)B.Num())) return false;
	return FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Utf8(R.GetData(), Size)), Out) && Out.IsValid();
}

void DkGeo::Sun(double Lat, double Lon, const FDateTime& Utc, double& Elev, double& Azim)
{
	const double D = Utc.GetJulianDay() - 2451545.0, R = PI / 180.0;
	const double g = (357.529 + 0.98560028 * D) * R, q = 280.459 + 0.98564736 * D;
	const double L = (q + 1.915 * FMath::Sin(g) + 0.020 * FMath::Sin(2 * g)) * R, e = (23.439 - 0.00000036 * D) * R;
	const double RA = FMath::Atan2(FMath::Cos(e) * FMath::Sin(L), FMath::Cos(L)), Dec = FMath::Asin(FMath::Sin(e) * FMath::Sin(L));
	const double HA = (280.46061837 + 360.98564736629 * D + Lon) * R - RA, P = Lat * R;
	Elev = FMath::Asin(FMath::Sin(P) * FMath::Sin(Dec) + FMath::Cos(P) * FMath::Cos(Dec) * FMath::Cos(HA)) / R;
	Azim = FMath::Atan2(-FMath::Sin(HA) * FMath::Cos(Dec), FMath::Sin(Dec) * FMath::Cos(P) - FMath::Cos(Dec) * FMath::Sin(P) * FMath::Cos(HA)) / R;
	Azim = FMath::Fmod(Azim - (Lon - 9.0) * FMath::Sin(P) + 720.0, 360.0); // true north -> UTM32 grid north
}

namespace
{
	struct FCur
	{
		const uint8* P; const uint8* End;
		template <class T> T Get() { T V; FMemory::Memcpy(&V, P, sizeof(T)); P += sizeof(T); return V; }
		float Q() { return Get<uint16>() / 100.f - 50.f; }
	};
}

/** Under a bridge the laser met the deck, so the water level there swells up. Where water near a bridge lies higher than all of the same water 45 to 80 m away, it takes that level. */
static void CalmWater(FDkTile& T)
{
	if (!T.WV.Num()) return; TArray<TPair<FVector2f, FVector2f>> B; for (const auto& v : T.Lin) { const auto& O = v->AsObject(); FString K; if (!O->TryGetStringField(TEXT("k"), K) || K != TEXT("bridge")) continue; const auto& P = O->GetArrayField(TEXT("p")); for (int32 i = 0; i + 1 < P.Num(); i++) { const auto &a = P[i]->AsArray(), &b = P[i + 1]->AsArray(); B.Emplace(FVector2f(a[0]->AsNumber(), a[1]->AsNumber()), FVector2f(b[0]->AsNumber(), b[1]->AsNumber())); } } if (!B.Num()) return;
	TArray<float> D; D.SetNumUninitialized(T.WV.Num()); float lo = 1e9f, hi = -1e9f; for (int32 i = 0; i < D.Num(); i++) { D[i] = 1e9f; for (const auto& b : B) { const FVector2f d = b.Value - b.Key, q = T.WV[i] - b.Key; const float t = FMath::Clamp((q | d) / FMath::Max(d.SizeSquared(), .01f), 0.f, 1.f); D[i] = FMath::Min(D[i], (q - d * t).Size()); } if (D[i] < 80) { lo = FMath::Min(lo, T.WZ[i]); hi = FMath::Max(hi, T.WZ[i]); } } if (hi - lo < .3f) return;
	TArray<int32> R; R.SetNumUninitialized(D.Num()); TMap<FIntPoint, int32> At; auto Root = [&](int32 i) { while (R[i] != i) i = R[i] = R[R[i]]; return i; }; for (int32 i = 0; i < R.Num(); i++) { const int32& k = At.FindOrAdd(FIntPoint(FMath::RoundToInt(T.WV[i].X * 100), FMath::RoundToInt(T.WV[i].Y * 100)), i); R[i] = k; } for (int32 i = 0; i + 2 < T.WI.Num(); i += 3) for (int32 k = 1; k < 3; k++) { const int32 a = Root(T.WI[i]), b = Root(T.WI[i + k]); if (a != b) R[a] = b; } // which water is one
	TMap<int32, TArray<int32>> Ring; for (int32 i = 0; i < D.Num(); i++) if (D[i] >= 45 && D[i] < 80) Ring.FindOrAdd(Root(i)).Add(i); for (int32 i = 0; i < D.Num(); i++) if (D[i] < 45) if (const auto* Q = Ring.Find(Root(i))) { float m = -1e9f; for (int32 j : *Q) if (FVector2f::DistSquared(T.WV[i], T.WV[j]) < 14400) m = FMath::Max(m, T.WZ[j]); if (m > -1e8f && T.WZ[i] > m + .3f) T.WZ[i] = m; }
}
bool FDkTile::Load(int32 TX, int32 TY)
{
	X = TX; Y = TY; TArray64<uint8> B;
	if (!FFileHelper::LoadFileToArray(B, *(DkGeo::DataDir() / FString::Printf(TEXT("tiles/%d_%d.dkt"), TX, TY)), FILEREAD_Silent) || B.Num() < 8) return false;
	const uint32 Size = *reinterpret_cast<const uint32*>(B.GetData()); TArray64<uint8> R; R.SetNumUninitialized(Size);
	if (!FCompression::UncompressMemory(NAME_Zlib, R.GetData(), (int64)Size, B.GetData() + 4, (int64)B.Num() - 4)) return false;
	FCur M{ R.GetData(), R.GetData() + Size }; if (M.Get<uint32>() != 0x31544B44u) return false; // 'DKT1'
	for (uint32 K = M.Get<uint32>(); K; --K)
	{
		ANSICHAR T[5] = {}; FMemory::Memcpy(T, M.P, 4); M.P += 4; const uint32 L = M.Get<uint32>(); FCur S{ M.P, M.P + L }; M.P += L; const FString Tag(T);
		if (Tag == TEXT("HGT ")) { N = S.Get<uint32>(); const float Base = S.Get<float>(), Sc = S.Get<float>(); H.SetNumUninitialized(N * N); for (float& V : H) V = Base + S.Get<uint16>() * Sc; }
		else if (Tag == TEXT("CLS ")) { S.Get<uint32>(); C.Append(S.P, N * N); }
		else if (Tag == TEXT("SRF "))
		{
			for (uint32 J = S.Get<uint32>(); J; --J)
			{
				FDkSurface& F = Surfaces.AddDefaulted_GetRef(); F.Layer = S.Get<uint32>(); const uint32 NV = S.Get<uint32>(), NT = S.Get<uint32>(), NE = S.Get<uint32>();
				F.V.SetNumUninitialized(NV); for (FVector2f& V : F.V) { V.X = S.Q(); V.Y = S.Q(); }
				F.I.SetNumUninitialized(NT * 3); FMemory::Memcpy(F.I.GetData(), S.P, NT * 12); S.P += NT * 12;
				F.Edges.SetNumUninitialized(NE); for (FVector4f& E : F.Edges) { E.X = S.Q(); E.Y = S.Q(); E.Z = S.Q(); E.W = S.Q(); }
			}
		}
		else if (Tag == TEXT("WAT "))
		{
			const uint32 NV = S.Get<uint32>(), NT = S.Get<uint32>(); WV.SetNumUninitialized(NV); for (FVector2f& V : WV) { V.X = S.Q(); V.Y = S.Q(); }
			WZ.SetNumUninitialized(NV); FMemory::Memcpy(WZ.GetData(), S.P, NV * 4); for (float& z : WZ) if (z > -2.2f && z < .6f) z = .03f; /* tidal water is level; the laser returns are not */ S.P += NV * 4; WI.SetNumUninitialized(NT * 3); FMemory::Memcpy(WI.GetData(), S.P, NT * 12);
		}
		else if (Tag == TEXT("MRK ")) { Marks.SetNumUninitialized(S.Get<uint32>() * 4); for (FVector2f& V : Marks) { V.X = S.Q(); V.Y = S.Q(); } }
		else
		{
			TArray<TSharedPtr<FJsonValue>>* D = Tag == TEXT("BLD ") ? &Bld : Tag == TEXT("LIN ") ? &Lin : Tag == TEXT("PRP ") ? &Prp : nullptr;
			if (D) FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Utf8(S.P, L)), *D);
			if (D == &Bld) { const auto& Pk = DkPark::Map(); if (Pk.J) { auto Id = [](const TSharedPtr<FJsonValue>& v) { double d = 0; v->AsObject()->TryGetNumberField(TEXT("id"), d); return int64(d); }; Bld.RemoveAll([&](const TSharedPtr<FJsonValue>& v) { return Pk.Hide.Contains(Id(v)); }); for (const auto& v : Bld) if (Pk.Open.Contains(Id(v))) v->AsObject()->SetBoolField(TEXT("open"), true); for (const auto& v : Bld) if (const auto* s = Pk.Style.Find(Id(v))) { const auto o = v->AsObject(); o->SetStringField(TEXT("wall"), s->Get<0>()); o->SetStringField(TEXT("rmat"), s->Get<1>()); if (s->Get<2>() > 0) o->SetNumberField(TEXT("eave"), s->Get<2>()); } } }
		}
	}
	CalmWater(*this); return N > 1 && C.Num() == N * N;
}

float FDkTile::Height(float x, float y) const
{
	const float gx = FMath::Clamp(x / 2, 0.f, N - 1.001f), gy = FMath::Clamp(y / 2, 0.f, N - 1.001f); const int32 i = (int32)gx, j = (int32)gy; const float u = gx - i, v = gy - j;
	const float a = H[j * N + i], b = H[j * N + i + 1], c = H[(j + 1) * N + i], d = H[(j + 1) * N + i + 1];
	return u >= v ? a + (b - a) * u + (d - b) * v : a + (d - c) * u + (c - a) * v; // diagonal a-d
}

FVector3f FDkTile::Normal(float x, float y) const
{
	const float dx = (Height(x + 2, y) - Height(x - 2, y)) / 4, dy = (Height(x, y + 2) - Height(x, y - 2)) / 4;
	return FVector3f(-dx, dy, 1).GetSafeNormal(); // y (north) flips to -Y
}
