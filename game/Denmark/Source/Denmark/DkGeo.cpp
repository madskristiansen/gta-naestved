#include "DkGeo.h"
#include "DkAtlas.h"
#include "DkFerry.h"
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
		if (FString w; FParse::Value(FCommandLine::Get(), TEXT("DkRegion="), w)) return w;
		FString best; double most = 0; TSharedPtr<FJsonObject> J; FString T; const TSharedPtr<FJsonObject>* G = nullptr; if (FFileHelper::LoadFileToString(T, *(DataDir() / TEXT("manifest.json"))) && FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(T), J) && J && J->TryGetObjectField(TEXT("regions"), G))
			for (const auto& r : (*G)->Values) { const FString n(*r.Key); const TArray<TSharedPtr<FJsonValue>>* B = nullptr; const TSharedPtr<FJsonObject>* O = nullptr; if (!r.Value->TryGetObject(O) || !(*O)->TryGetArrayField(TEXT("bounds"), B) || B->Num() < 4 || !FPaths::FileExists(DataDir() / TEXT("regions") / n / TEXT("nav.json.gz"))) continue; const double a = ((*B)[2]->AsNumber() - (*B)[0]->AsNumber()) * ((*B)[3]->AsNumber() - (*B)[1]->AsNumber()); if (a > most) { most = a; best = n; } }
		return best.IsEmpty() ? FString(TEXT("naestved")) : best;
	}(); return R;
}
const DkGeo::FFrame& DkGeo::Frame()
{
	static const FFrame F = []
	{
		FFrame f; TSharedPtr<FJsonObject> J; FString T; const TSharedPtr<FJsonObject>*G = nullptr, *O = nullptr, *S = nullptr; if (FFileHelper::LoadFileToString(T, *(DataDir() / TEXT("manifest.json"))) && FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(T), J) && J && J->TryGetObjectField(TEXT("regions"), G) && (*G)->TryGetObjectField(Region(), O))
		{ (*O)->TryGetNumberField(TEXT("zone"), f.Zone); if (const TArray<TSharedPtr<FJsonValue>>* H = nullptr; (*O)->TryGetArrayField(TEXT("bounds"), H) && H->Num() == 4) f.Home = FBox2D(FVector2D((*H)[0]->AsNumber(), (*H)[1]->AsNumber()), FVector2D((*H)[2]->AsNumber(), (*H)[3]->AsNumber())); double e = 0, n = 0; if ((*O)->TryGetObjectField(TEXT("spawn"), S) && (*S)->TryGetNumberField(TEXT("e"), e) && (*S)->TryGetNumberField(TEXT("n"), n)) { f.SpawnE = e; f.SpawnN = n; f.E = FMath::RoundToDouble(e / 2000) * 2000; f.N = FMath::RoundToDouble(n / 2000) * 2000; } }
		FString o, x, y; if (FParse::Value(FCommandLine::Get(), TEXT("DkOrigin="), o, false) && o.Split(TEXT(","), &x, &y)) { f.E = FCString::Atod(*x); f.N = FCString::Atod(*y); }
		UE_LOG(LogTemp, Display, TEXT("DK frame: zone %d, origin %.0f,%.0f, region %s"), f.Zone, f.E, f.N, *Region()); return f;
	}(); return F;
}
// Transverse Mercator after Krueger, to the fourth power of the flattening (GRS80, which for this purpose is WGS84)
namespace { constexpr double UtmF = 1 / 298.257222101, UtmN = UtmF / (2 - UtmF), UtmN2 = UtmN * UtmN, UtmN3 = UtmN2 * UtmN, UtmN4 = UtmN2 * UtmN2, UtmA = 6378137.0 / (1 + UtmN) * (1 + UtmN2 / 4 + UtmN4 / 64) * .9996; double UtmMid(int32 Zone) { return (FMath::Abs(Zone) * 6 - 183) * UE_DOUBLE_PI / 180; } }
FVector2D DkGeo::FromLatLon(const FVector2D& LL, int32 Zone)
{
	static const double A[4] = { UtmN / 2 - UtmN2 * 2 / 3 + UtmN3 * 5 / 16 + UtmN4 * 41 / 180, UtmN2 * 13 / 48 - UtmN3 * 3 / 5 + UtmN4 * 557 / 1440, UtmN3 * 61 / 240 - UtmN4 * 103 / 140, UtmN4 * 49561 / 161280 };
	const double la = LL.X * UE_DOUBLE_PI / 180, dl = LL.Y * UE_DOUBLE_PI / 180 - UtmMid(Zone), e = 2 * sqrt(UtmN) / (1 + UtmN), t = sinh(atanh(sin(la)) - e * atanh(e * sin(la))), x = atan2(t, cos(dl)), y = asinh(sin(dl) / sqrt(t * t + cos(dl) * cos(dl))); double X = x, Y = y;
	for (int32 i = 0; i < 4; i++) { const double k = 2 * (i + 1); X += A[i] * sin(k * x) * cosh(k * y); Y += A[i] * cos(k * x) * sinh(k * y); } return FVector2D(500000 + UtmA * Y, UtmA * X + (Zone < 0 ? 1e7 : 0));
}
FVector2D DkGeo::ToLatLon(const FVector2D& EN, int32 Zone)
{
	static const double B[4] = { UtmN / 2 - UtmN2 * 2 / 3 + UtmN3 * 37 / 96 - UtmN4 / 360, UtmN2 / 48 + UtmN3 / 15 - UtmN4 * 437 / 1440, UtmN3 * 17 / 480 - UtmN4 * 37 / 840, UtmN4 * 4397 / 161280 };
	const double x = (EN.Y - (Zone < 0 ? 1e7 : 0)) / UtmA, y = (EN.X - 500000) / UtmA, e = 2 * sqrt(UtmN) / (1 + UtmN); double X = x, Y = y; for (int32 i = 0; i < 4; i++) { const double k = 2 * (i + 1); X -= B[i] * sin(k * x) * cosh(k * y); Y -= B[i] * cos(k * x) * sinh(k * y); }
	const double q = atanh(sin(X) / cosh(Y)); double s = tanh(q); for (int32 i = 0; i < 8; i++) s = tanh(q + e * atanh(e * s)); return FVector2D(asin(s) * 180 / UE_DOUBLE_PI, (atan2(sinh(Y), cos(X)) + UtmMid(Zone)) * 180 / UE_DOUBLE_PI);
}
int32 DkGeo::HomeZone(const FVector2D& P)
{
	if (P.X > 54.5 && P.X < 57.8 && P.Y > 8 && P.Y < 15.25 && !(P.Y > 12.75 && P.X > 55.3)) return 32; // Denmark with Bornholm, as its own maps have it; Scania goes to 33
	const int32 z = FMath::Clamp(int32(FMath::FloorToDouble((P.Y + 180) / 6)) + 1, 1, 60); return P.X < 0 ? -z : z;
}
double DkGeo::GridNorth(const FVector2D& P, int32 Zone) { const FVector2D a = FromLatLon(P, Zone), b = FromLatLon(P + FVector2D(.001, 0), Zone); return -FMath::RadiansToDegrees(atan2(b.X - a.X, b.Y - a.Y)); }
FString DkGeo::TileFile(int32 Zone, int32 TX, int32 TY) { return Zone == 32 ? FString::Printf(TEXT("tiles/%d_%d.dkt"), TX, TY) : FString::Printf(TEXT("tiles/%d/%d_%d.dkt"), Zone, TX, TY); } // the first map had no zones in its names
bool DkGeo::SelfTest()
{ // zone, latitude, longitude, E, N by PROJ (pipeline/dkgeo/region.py prints them)
	static const double K[][5] = {
		{ 32, 55.23, 11.76, 675518.0736, 6123859.8180 },
		{ 32, 55.68, 12.57, 724436.4150, 6176243.2550 },
		{ 32, 55.1, 14.9, 876244.7793, 6121830.5584 },
		{ 33, 55.23, 11.76, 293967.5798, 6125173.4762 },
		{ 33, 55.6, 13, 373988.3716, 6163377.1163 },
		{ 31, 41.39, 2.17, 430608.4966, 4582384.5609 },
		{ 32, 41.39, 2.17, -71184.5304, 4604618.8900 },
		{ 37, 55.75, 37.62, 413380.7203, 6179118.1466 },
		{ 1, 65, -179.9, 363283.2171, 7211591.2520 },
		{ -34, -33.9, 18.4, 259583.2217, 6245888.0455 },
		{ -19, -54.8, -68.3, 545000.0534, 3927239.3814 },
		{ 33, 78.2, 15.6, 513696.9454, 8680760.0531 },
		{ 30, 0, -3, 500000.0000, 0.0000 },
	};
	double most = 0, back = 0; for (const auto& k : K) { const FVector2D p(k[1], k[2]), q(k[3], k[4]); most = FMath::Max(most, FVector2D::Distance(FromLatLon(p, int32(k[0])), q)); const FVector2D r = ToLatLon(q, int32(k[0])); back = FMath::Max(back, FMath::Max(FMath::Abs(r.X - p.X), FMath::Abs(r.Y - p.Y)) * 111000); }
	const bool ok = most < .002 && back < .002 && HomeZone(FVector2D(55.23, 11.76)) == 32 && HomeZone(FVector2D(55.68, 12.57)) == 32 && HomeZone(FVector2D(55.1, 14.9)) == 32 && HomeZone(FVector2D(55.6, 13)) == 33 && HomeZone(FVector2D(41.39, 2.17)) == 31 && HomeZone(FVector2D(55.75, 37.62)) == 37 && HomeZone(FVector2D(-33.9, 18.4)) == -34;
	UE_LOG(LogTemp, Display, TEXT("DK geo test %s: %d places, %.2f mm there, %.2f mm back, grid north here %.2f"), ok ? TEXT("ok") : TEXT("FAILED"), int32(UE_ARRAY_COUNT(K)), most * 1000, back * 1000, GridNorth(FVector2D(55.23, 11.76), 32));
	FString Ls; for (const FVector2D& p : { FVector2D(55.23, 11.76), FVector2D(54.656, 11.349), FVector2D(54.5, 11.229), FVector2D(50.45, 30.5), FVector2D(48.85, 2.35), FVector2D(52.23, 21.01), FVector2D(41.39, 2.17) }) Ls += Land(FromLatLon(p, Frame().Zone)) + TEXT(" "); UE_LOG(LogTemp, Display, TEXT("DK geo lands %s: %s"), Ls == TEXT("dk dk de ua fr pl es ") ? TEXT("ok") : TEXT("FAILED"), *Ls); return ok;
}
FString DkGeo::RegionDir() { return DataDir() / TEXT("regions") / Region(); }
static TArray<FDkTown>& DkTowns() { static TArray<FDkTown> L = [] { TArray<FDkTown> Q; TSharedPtr<FJsonObject> J; const TArray<TSharedPtr<FJsonValue>>* A = nullptr; if (DkGeo::LoadGzJson(DkGeo::RegionDir() / TEXT("sites.json.gz"), J) && J->TryGetArrayField(TEXT("towns"), A)) for (const auto& v : *A) { const auto& a = v->AsArray(); Q.Add({ a[0]->AsString(), FVector2D(a[1]->AsNumber(), a[2]->AsNumber()), a[3]->AsNumber() }); } return Q; }(); return L; }
void DkGeo::AddTowns(const TArray<FDkTown>& T) { DkTowns().Append(T); }
FString DkGeo::Town(const FVector2D& P)
{
	FString b = TEXT("N\u00e6stved"); double m = 1e18; for (const FDkTown& t : DkTowns()) { const double d = FVector2D::Distance(t.P, P) / t.R; if (d < m) { m = d; b = t.N; } } return b;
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
	TArray64<uint8> B; return FFileHelper::LoadFileToArray(B, *Path) && GzJson(B.GetData(), B.Num(), Out);
}
bool DkGeo::GzJson(const uint8* P, int64 N, TSharedPtr<FJsonObject>& Out)
{
	if (N < 18) return false; uint32 Size; FMemory::Memcpy(&Size, P + N - 4, 4);
	TArray64<uint8> R; R.SetNumUninitialized(Size);
	if (!FCompression::UncompressMemory(NAME_Gzip, R.GetData(), (int64)Size, P, N)) return false;
	return FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Utf8(R.GetData(), Size)), Out) && Out.IsValid();
}

// ------------------------------------------------------------------ countries
struct FDkLands
{
	int32 Rows = 0, Cols = 0, Num = 0; double W = 0, S = 0, Step = 1; TArray<FString> Names; TArray64<uint8> R; int64 At = 0;
	FDkLands()
	{ // see pipeline/dkgeo/lands.py for how it is laid out
		TArray64<uint8> B; const FString P = DkGeo::DataDir() / TEXT("lands.gz"); if (!FFileHelper::LoadFileToArray(B, *P, FILEREAD_Silent) || B.Num() < 40) { UE_LOG(LogTemp, Display, TEXT("DK lands: no %s"), *P); return; } uint32 Size; FMemory::Memcpy(&Size, B.GetData() + B.Num() - 4, 4); if (Size < 64 || Size > (64u << 20)) return; R.SetNumUninitialized(Size);
		if (!FCompression::UncompressMemory(NAME_Gzip, R.GetData(), int64(Size), B.GetData(), B.Num()) || FMemory::Memcmp(R.GetData(), "DKL1", 4)) return; int64 o = 4; auto Get = [&](auto& v) { FMemory::Memcpy(&v, R.GetData() + o, sizeof v); o += sizeof v; }; int32 r = 0; Get(r); Get(Cols); Get(W); Get(S); Get(Step); Get(Num); if (r < 1 || Num < 1 || Num > 255 || o + Num * 2 + (int64(r) + 1) * 4 > int64(Size)) return;
		for (int32 i = 0; i < Num; i++) { TCHAR c[3] = { TCHAR(R[o + i * 2]), TCHAR(R[o + i * 2 + 1]), 0 }; Names.Add(c); } At = o + Num * 2; uint32 e; FMemory::Memcpy(&e, R.GetData() + At + int64(r) * 4, 4); if (At + (int64(r) + 1) * 4 + int64(e) * 3 == int64(Size)) Rows = r;
	}
	FString Of(const FVector2D& LL) const
	{
		const int32 y = FMath::FloorToInt((LL.X - S) / Step), x = FMath::FloorToInt((LL.Y - W) / Step); if (y < 0 || x < 0 || y >= Rows || x >= Cols) return FString(); uint32 a, b; FMemory::Memcpy(&a, R.GetData() + At + int64(y) * 4, 4); FMemory::Memcpy(&b, R.GetData() + At + int64(y) * 4 + 4, 4); const uint8* Q = R.GetData() + At + (int64(Rows) + 1) * 4;
		while (b - a > 1) { const uint32 m = (a + b) / 2; if (Q[m * 3] + Q[m * 3 + 1] * 256 <= x) a = m; else b = m; } const int32 k = Q[a * 3 + 2]; return Names.IsValidIndex(k - 1) ? Names[k - 1] : FString();
	}
};
FString DkGeo::Land(const FVector2D& EN) { static const FDkLands L; return L.Rows ? L.Of(ToLatLon(EN, Frame().Zone)) : FString(); }
static const TCHAR* DkLandNames[][3] = { { TEXT("dk"), TEXT("Danmark"), TEXT("da") }, { TEXT("de"), TEXT("Tyskland"), TEXT("de") }, { TEXT("se"), TEXT("Sverige"), TEXT("sv") }, { TEXT("no"), TEXT("Norge"), TEXT("no") }, { TEXT("fi"), TEXT("Finland"), TEXT("fi") }, { TEXT("pl"), TEXT("Polen"), TEXT("pl") }, { TEXT("ua"), TEXT("Ukraine"), TEXT("uk") }, { TEXT("fr"), TEXT("Frankrig"), TEXT("fr") }, { TEXT("es"), TEXT("Spanien"), TEXT("es") }, { TEXT("pt"), TEXT("Portugal"), TEXT("pt") }, { TEXT("it"), TEXT("Italien"), TEXT("it") }, { TEXT("nl"), TEXT("Holland"), TEXT("nl") }, { TEXT("be"), TEXT("Belgien"), TEXT("fr") }, { TEXT("lu"), TEXT("Luxembourg"), TEXT("fr") }, { TEXT("ch"), TEXT("Schweiz"), TEXT("de") }, { TEXT("at"), TEXT("\u00d8strig"), TEXT("de") }, { TEXT("cz"), TEXT("Tjekkiet"), TEXT("cs") }, { TEXT("sk"), TEXT("Slovakiet"), TEXT("sk") }, { TEXT("hu"), TEXT("Ungarn"), TEXT("hu") }, { TEXT("ro"), TEXT("Rum\u00e6nien"), TEXT("ro") }, { TEXT("bg"), TEXT("Bulgarien"), TEXT("bg") }, { TEXT("gr"), TEXT("Gr\u00e6kenland"), TEXT("el") }, { TEXT("al"), TEXT("Albanien"), TEXT("sq") }, { TEXT("mk"), TEXT("Nordmakedonien"), TEXT("mk") }, { TEXT("xk"), TEXT("Kosovo"), TEXT("sq") }, { TEXT("rs"), TEXT("Serbien"), TEXT("sr") }, { TEXT("me"), TEXT("Montenegro"), TEXT("sr") }, { TEXT("ba"), TEXT("Bosnien-Hercegovina"), TEXT("bs") }, { TEXT("hr"), TEXT("Kroatien"), TEXT("hr") }, { TEXT("si"), TEXT("Slovenien"), TEXT("sl") }, { TEXT("gb"), TEXT("Storbritannien"), TEXT("en") }, { TEXT("ie"), TEXT("Irland"), TEXT("en") }, { TEXT("is"), TEXT("Island"), TEXT("is") }, { TEXT("ee"), TEXT("Estland"), TEXT("et") }, { TEXT("lv"), TEXT("Letland"), TEXT("lv") }, { TEXT("lt"), TEXT("Litauen"), TEXT("lt") }, { TEXT("by"), TEXT("Belarus"), TEXT("be") }, { TEXT("md"), TEXT("Moldova"), TEXT("ro") }, { TEXT("ru"), TEXT("Rusland"), TEXT("ru") }, { TEXT("tr"), TEXT("Tyrkiet"), TEXT("tr") }, { TEXT("li"), TEXT("Liechtenstein"), TEXT("de") }, { TEXT("mc"), TEXT("Monaco"), TEXT("fr") }, { TEXT("ad"), TEXT("Andorra"), TEXT("ca") }, { TEXT("sm"), TEXT("San Marino"), TEXT("it") }, { TEXT("va"), TEXT("Vatikanstaten"), TEXT("it") }, { TEXT("mt"), TEXT("Malta"), TEXT("mt") }, { TEXT("cy"), TEXT("Cypern"), TEXT("el") }, { TEXT("fo"), TEXT("F\u00e6r\u00f8erne"), TEXT("fo") } };
FString DkGeo::LandName(const FString& Land) { for (const auto& n : DkLandNames) if (Land == n[0]) return n[1]; return Land.ToUpper(); }
FString DkGeo::Speech(const FString& Land) { for (const auto& n : DkLandNames) if (Land == n[0]) return n[2]; return TEXT("en"); }

void DkGeo::Sun(double Lat, double Lon, const FDateTime& Utc, double& Elev, double& Azim)
{
	const double D = Utc.GetJulianDay() - 2451545.0, R = PI / 180.0;
	const double g = (357.529 + 0.98560028 * D) * R, q = 280.459 + 0.98564736 * D;
	const double L = (q + 1.915 * FMath::Sin(g) + 0.020 * FMath::Sin(2 * g)) * R, e = (23.439 - 0.00000036 * D) * R;
	const double RA = FMath::Atan2(FMath::Cos(e) * FMath::Sin(L), FMath::Cos(L)), Dec = FMath::Asin(FMath::Sin(e) * FMath::Sin(L));
	const double HA = (280.46061837 + 360.98564736629 * D + Lon) * R - RA, P = Lat * R;
	Elev = FMath::Asin(FMath::Sin(P) * FMath::Sin(Dec) + FMath::Cos(P) * FMath::Cos(Dec) * FMath::Cos(HA)) / R;
	Azim = FMath::Atan2(-FMath::Sin(HA) * FMath::Cos(Dec), FMath::Sin(Dec) * FMath::Cos(P) - FMath::Cos(Dec) * FMath::Sin(P) * FMath::Cos(HA)) / R;
	Azim = FMath::Fmod(Azim - GridNorth(FVector2D(Lat, Lon), Frame().Zone) + 720.0, 360.0);
}

namespace
{
	struct FCur
	{
		const uint8* P; const uint8* End;
		template <class T> T Get() { T V; FMemory::Memcpy(&V, P, sizeof(T)); P += sizeof(T); return V; }
		float Q() { return Get<uint16>() / 100.f - 50.f; }
		/** Numbers stored as differences, low bytes first, then the higher ones (pack() in atlas.py). */
		template <class T> void Deltas(TArray<T>& O, int64 n, int32 Cols = 1) { O.SetNumUninitialized(n); const int64 rows = n / Cols; for (int32 c = 0; c < Cols; c++) { T was = 0; for (int64 r = 0; r < rows; r++) { const int64 i = c * rows + r; uint32 z = 0; for (int32 b = 0; b < int32(sizeof(T)); b++) z |= uint32(P[b * n + i]) << (8 * b); was = T(was + T((z >> 1) ^ (0u - (z & 1)))); O[r * Cols + c] = was; } } P += n * sizeof(T); }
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
	if (!FFileHelper::LoadFileToArray(B, *(DkGeo::DataDir() / DkGeo::TileFile(DkGeo::Frame().Zone, TX, TY)), FILEREAD_Silent) && !FDkAtlas::Get().Read(TX, TY, B) || B.Num() < 8) return false;
	const uint32 Size = *reinterpret_cast<const uint32*>(B.GetData()); TArray64<uint8> R; R.SetNumUninitialized(Size);
	if (!FCompression::UncompressMemory(NAME_Zlib, R.GetData(), (int64)Size, B.GetData() + 4, (int64)B.Num() - 4)) return false;
	FCur M{ R.GetData(), R.GetData() + Size }; if (M.Get<uint32>() != 0x31544B44u) return false; // 'DKT1'
	for (uint32 K = M.Get<uint32>(); K; --K)
	{
		ANSICHAR T[5] = {}; FMemory::Memcpy(T, M.P, 4); M.P += 4; const uint32 L = M.Get<uint32>(); FCur S{ M.P, M.P + L }; M.P += L; const FString Tag(T);
		if (Tag == TEXT("HGT ")) { N = S.Get<uint32>(); const float Base = S.Get<float>(), Sc = S.Get<float>(); H.SetNumUninitialized(N * N); for (float& V : H) V = Base + S.Get<uint16>() * Sc; }
		else if (Tag == TEXT("HGD "))
		{ // each height less what its three neighbours lead one to expect
			N = S.Get<uint32>(); const float Base = S.Get<float>(), Sc = S.Get<float>(); const int32 n = N * N; TArray<uint16> U; U.SetNumUninitialized(n); H.SetNumUninitialized(n);
			for (int32 j = 0, i = 0; j < N; j++) for (int32 q = 0; q < N; q++, i++) { const uint32 z = S.P[i] | uint32(S.P[n + i]) << 8; U[i] = uint16(((z >> 1) ^ (0u - (z & 1))) + (q ? U[i - 1] : 0) + (j ? U[i - N] : 0) - (q && j ? U[i - N - 1] : 0)); H[i] = Base + U[i] * Sc; }
		}
		else if (Tag == TEXT("CLS ")) { S.Get<uint32>(); C.Append(S.P, N * N); }
		else if (Tag == TEXT("SRD "))
		{
			for (uint32 J = S.Get<uint32>(); J; --J)
			{
				FDkSurface& F = Surfaces.AddDefaulted_GetRef(); F.Layer = S.Get<uint32>(); const uint32 NV = S.Get<uint32>(), NT = S.Get<uint32>(), NE = S.Get<uint32>(); TArray<uint16> U; auto f = [](uint16 q) { return q / 100.f - 50.f; };
				S.Deltas(U, NV * 2, 2); F.V.SetNumUninitialized(NV); for (uint32 i = 0; i < NV; i++) F.V[i] = FVector2f(f(U[i * 2]), f(U[i * 2 + 1])); S.Deltas(F.I, NT * 3); S.Deltas(U, NE * 4, 4); F.Edges.SetNumUninitialized(NE); for (uint32 i = 0; i < NE; i++) F.Edges[i] = FVector4f(f(U[i * 4]), f(U[i * 4 + 1]), f(U[i * 4 + 2]), f(U[i * 4 + 3]));
			}
		}
		else if (Tag == TEXT("WAD "))
		{
			const uint32 NV = S.Get<uint32>(), NT = S.Get<uint32>(); const float Base = S.Get<float>(); TArray<uint16> U; S.Deltas(U, NV * 2, 2); WV.SetNumUninitialized(NV); for (uint32 i = 0; i < NV; i++) WV[i] = FVector2f(U[i * 2] / 100.f - 50, U[i * 2 + 1] / 100.f - 50); S.Deltas(U, NV); WZ.SetNumUninitialized(NV); for (uint32 i = 0; i < NV; i++) { const float z = Base + U[i] / 100.f; WZ[i] = z > -2.2f && z < .6f ? .03f : z; } S.Deltas(WI, NT * 3);
		}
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
	if (N == 126 && C.Num() == N * N)
	{ // ground far from where one is meant to be, every 4 m: filled in, so that all else can count on 2 m
		constexpr int32 W = 251; TArray<float> h; TArray<uint8> c; h.SetNumUninitialized(W * W); c.SetNumUninitialized(W * W); for (int32 j = 0; j < W; j++) for (int32 i = 0; i < W; i++) { const int32 a = j / 2 * 126 + i / 2, x = i & 1, y = (j & 1) * 126; h[j * W + i] = (H[a] + H[a + x] + H[a + y] + H[a + x + y]) / 4; c[j * W + i] = C[a]; } H = MoveTemp(h); C = MoveTemp(c); N = W;
	}
	CalmWater(*this); if (N < 2 || C.Num() != N * N) return false; FDkFerryStore::Cut(*this); return true;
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
