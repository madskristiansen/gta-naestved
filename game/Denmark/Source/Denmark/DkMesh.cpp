#include "DkMesh.h"
#include "DkAqua.h"
#include "DkSigns.h"
#include "DkPark.h"
#include "DkShip.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/StaticMesh.h"
#include "MeshDescription.h"
#include "StaticMeshAttributes.h"
#include "Math/RandomStream.h"

using V3 = FVector3f; using V2 = FVector2f;
static FColor S(int32 r, int32 g, int32 b, float k = 1, uint8 a = 0) { FLinearColor L = FLinearColor::FromSRGBColor(FColor(r, g, b)) * k; FColor C = L.ToFColor(false); C.A = a; return C; }

const TCHAR* DkMatName(EDkMat M)
{
	static const TCHAR* N[] = { TEXT("Terrain"), TEXT("Asphalt"), TEXT("AsphaltLight"), TEXT("Cycle"), TEXT("Sidewalk"), TEXT("Gravel"), TEXT("Paving"), TEXT("Ballast"), TEXT("Concrete"), TEXT("Driveway"), TEXT("Marking"), TEXT("Water"), TEXT("Brick"), TEXT("Plaster"), TEXT("Wood"), TEXT("Cladding"), TEXT("RoofTile"), TEXT("Eternit"), TEXT("Felt"), TEXT("Thatch"), TEXT("Glass"), TEXT("Trim"), TEXT("Metal"), TEXT("Hedge"), TEXT("Leaves"), TEXT("Bark"), TEXT("Canopy"), TEXT("Grass") };
	return N[(int32)M];
}

void FDkSection::Quad(const V3& a, const V3& b, const V3& c, const V3& d, const V3& n, FColor col, V2 o)
{
	const V3 t = (b - a).GetSafeNormal(); const V3 u = V3::CrossProduct(n, t).GetSafeNormal();
	if (Sub > 0)
	{
		const int32 nx = FMath::Clamp(FMath::CeilToInt((b - a).Size() / Sub), 1, 400), ny = FMath::Clamp(FMath::CeilToInt((d - a).Size() / Sub), 1, 100); if (nx * ny > 1)
		{
			const float s = Sub; Sub = 0; auto G = [&](int32 x, int32 y) { const float q = (float)x / nx, w = (float)y / ny; return FMath::Lerp(FMath::Lerp(a, b, q), FMath::Lerp(d, c, q), w); };
			for (int32 y = 0; y < ny; y++) for (int32 x = 0; x < nx; x++) { const V3 p = G(x, y), k = p - a; Quad(p, G(x + 1, y), G(x + 1, y + 1), G(x, y + 1), n, col, V2(o.X + V3::DotProduct(k, t), o.Y + V3::DotProduct(k, u))); } Sub = s; return;
		}
	}
	auto uv = [&](const V3& p) { const V3 q = p - a; return V2(o.X + V3::DotProduct(q, t), o.Y + V3::DotProduct(q, u)); };
	const int32 i = Vert(a, n, uv(a), col, t); Vert(b, n, uv(b), col, t); Vert(c, n, uv(c), col, t); Vert(d, n, uv(d), col, t); Tri(i, i + 1, i + 2); Tri(i, i + 2, i + 3);
}
void FDkSection::Face(const V3& a, const V3& b, const V3& c, FColor col)
{
	V3 n = V3::CrossProduct(b - a, c - a).GetSafeNormal(); if (n.Z < 0) n = -n; if (n.IsNearlyZero()) return;
	V3 t = V3::CrossProduct(V3(0, 0, 1), n); t = t.IsNearlyZero(.01f) ? V3(1, 0, 0) : t.GetSafeNormal(); const V3 u = V3::CrossProduct(n, t);
	auto uv = [&](const V3& p) { return V2(V3::DotProduct(p, t), V3::DotProduct(p, u)); };
	const int32 i = Vert(a, n, uv(a), col, t); Vert(b, n, uv(b), col, t); Vert(c, n, uv(c), col, t); Tri(i, i + 1, i + 2);
}
void FDkSection::Box(const V3& m, const V3& h, float A, FColor col, bool bBottom)
{
	const V3 x(FMath::Cos(A), FMath::Sin(A), 0), y(-x.Y, x.X, 0), z(0, 0, 1); const V3 X = x * h.X, Y = y * h.Y, Z = z * h.Z;
	Quad(m - X - Y - Z, m + X - Y - Z, m + X - Y + Z, m - X - Y + Z, -y, col); Quad(m + X + Y - Z, m - X + Y - Z, m - X + Y + Z, m + X + Y + Z, y, col);
	Quad(m + X - Y - Z, m + X + Y - Z, m + X + Y + Z, m + X - Y + Z, x, col); Quad(m - X + Y - Z, m - X - Y - Z, m - X - Y + Z, m - X + Y + Z, -x, col);
	Quad(m - X - Y + Z, m + X - Y + Z, m + X + Y + Z, m - X + Y + Z, z, col); if (bBottom) Quad(m - X - Y - Z, m - X + Y - Z, m + X + Y - Z, m + X - Y - Z, -z, col);
}
void FDkSection::Append(const FDkSection& O) { const int32 b = P.Num(); P.Append(O.P); N.Append(O.N); T.Append(O.T); UV.Append(O.UV); UV1.Append(O.UV1); C.Append(O.C); I.Reserve(I.Num() + O.I.Num()); for (int32 i : O.I) I.Add(b + i); }

// ------------------------------------------------------------------ terrain and roads
static FColor ClassColor(uint8 c)
{
	switch (c)
	{
	case 0: return S(98, 106, 62, 1, 30); case 1: return S(84, 104, 52, 1, 0); case 3: return S(74, 64, 46, 1, 200); case 4: return S(120, 118, 114, 1, 255); case 5: return S(134, 128, 120, 1, 255);
	case 6: return S(128, 120, 108, 1, 255); case 7: return S(186, 170, 134, 1, 255); case 8: return S(104, 84, 62, 1, 255); case 9: return S(92, 98, 58, 1, 60); case 10: return S(112, 118, 64, 1, 20);
	case 11: return S(58, 56, 44, 1, 255); case 12: return S(80, 88, 48, 1, 60); case 13: return S(124, 112, 94, 1, 255); case 14: return S(76, 112, 50, 1, 0);
	case 32: return S(176, 152, 92, 1, 70); case 33: return S(164, 146, 82, 1, 70); case 34: return S(94, 116, 56, 1, 10); case 35: return S(98, 78, 58, 1, 255); case 36: return S(150, 148, 70, 1, 40); case 37: return S(140, 134, 78, 1, 60); case 38: return S(88, 112, 52, 1, 10); case 39: return S(156, 136, 88, 1, 90);
	} return S(98, 106, 62);
}
float DkGrass(uint8 c, FLinearColor& Col)
{
	Col = ClassColor(c).ReinterpretAsLinear(); switch (c) { case 1: case 14: return 1; case 34: case 38: return 1.2f; case 0: return 1.5f; case 9: case 10: case 12: return 2.2f; } return 0;
}
static float LayerZ(uint32 L) { static const float Z[] = { .02f, .02f, .05f, .09f, .02f, .05f, .22f, .55f, .04f }; return Z[FMath::Min(L, 8u)]; }
static float RenderDrop(const FDkTile& T, int32 i, int32 j, int32 St, float D)
{
	for (int32 b = -St / 2; b <= St / 2; b++) for (int32 a = -St / 2; a <= St / 2; a++) { const int32 x = i + a, y = j + b; if (x >= 0 && y >= 0 && x < T.N && y < T.N && (T.C[y * T.N + x] & 128)) return D; }
	return 0;
}
/** How far each ground point has to sink so that no grass comes through the paving over it: a few centimetres at most. Well inside wide roads the ground keeps clear by more. */
static TArray<float> Sink(const FDkTile& T, const FBox2f* Only = nullptr)
{
	const int32 N = T.N; TArray<float> D; D.SetNumZeroed(N * N); float most = 0; for (const FDkSurface& F : T.Surfaces) for (int32 t = 0; t + 2 < F.I.Num(); t += 3)
	{
		const V2 a = F.V[F.I[t]], b = F.V[F.I[t + 1]], c = F.V[F.I[t + 2]]; if (Only && (FMath::Max3(a.X, b.X, c.X) < Only->Min.X || FMath::Min3(a.X, b.X, c.X) > Only->Max.X || FMath::Max3(a.Y, b.Y, c.Y) < Only->Min.Y || FMath::Min3(a.Y, b.Y, c.Y) > Only->Max.Y)) continue; const float za = T.Height(a.X, a.Y), zb = T.Height(b.X, b.Y), zc = T.Height(c.X, c.Y), dz = LayerZ(F.Layer); const int32 k = FMath::Clamp(FMath::CeilToInt(FMath::Max3((b - a).Size(), (c - b).Size(), (a - c).Size()) / .5f), 1, 12);
		for (int32 i = 0; i <= k; i++) for (int32 j = 0; j <= k - i; j++) { const float u = float(i) / k, v = float(j) / k; const V2 p = a + (b - a) * u + (c - a) * v; const float e = T.Height(p.X, p.Y) - (za + (zb - za) * u + (zc - za) * v + dz) + .012f; if (e <= 0) continue; const float gx = FMath::Clamp(p.X / 2, 0.f, N - 1.001f), gy = FMath::Clamp(p.Y / 2, 0.f, N - 1.001f); const int32 x = int32(gx), y = int32(gy); const bool lo = gx - x >= gy - y; for (int32 q : { y * N + x, (y + 1) * N + x + 1, lo ? y * N + x + 1 : (y + 1) * N + x }) D[q] = FMath::Max(D[q], FMath::Min(e, .25f)); }
	}
	for (int32 y = 1; y + 1 < N; y++) for (int32 x = 1; x + 1 < N; x++) { bool all = true; for (int32 j = -1; j <= 1 && all; j++) for (int32 i = -1; i <= 1; i++) all &= (T.C[(y + j) * N + x + i] & 128) != 0; if (all) D[y * N + x] = .25f; } return D;
}
static void Terrain(const FDkTile& T, int32 St, float Drop, FDkSection& O, const TSet<int32>* Cut)
{
	const TArray<float> Sk = St == 1 ? Sink(T) : TArray<float>();
	const int32 M = (T.N - 1) / St + 1; const int32 Base = O.P.Num();
	for (int32 j = 0; j < M; j++) for (int32 i = 0; i < M; i++)
	{
		const int32 gi = i * St, gj = j * St; const float x = gi * 2.f, y = gj * 2.f; const bool Edge = !i || !j || i == M - 1 || j == M - 1;
		const float z = T.H[gj * T.N + gi] - (St == 1 ? Sk[gj * T.N + gi] : Edge ? 0 : RenderDrop(T, gi, gj, St, Drop));
		O.Vert(V3(x, y, z), T.Normal(x, y), V2(x, -y), ClassColor(T.C[gj * T.N + gi] & 63));
	}
	for (int32 j = 0; j + 1 < M; j++) for (int32 i = 0; i + 1 < M; i++) { const int32 a = Base + j * M + i, b = a + 1, c = a + M, d = c + 1; if (Cut && St == 1 && Cut->Contains(i / 10 + 25 * (j / 10))) continue; if (((T.C[(j * T.N + i) * St] | T.C[(j * T.N + i + 1) * St] | T.C[((j + 1) * T.N + i) * St] | T.C[((j + 1) * T.N + i + 1) * St]) & 64) && St == 1) continue; /* the mouth of a tunnel */ O.TriUp(a, b, d); O.TriUp(a, d, c); }
	for (int32 s = 0; s < 4; s++) for (int32 k = 0; k + 1 < M; k++) // border skirts hide cracks between detail levels
	{
		auto G = [&](int32 q) { return s == 0 ? q : s == 1 ? (M - 1) * M + q : s == 2 ? q * M : q * M + M - 1; }; if (Cut && St == 1) { const int32 e = (M - 2) / 10; if (Cut->Contains(s == 0 ? k / 10 : s == 1 ? k / 10 + 25 * e : s == 2 ? 25 * (k / 10) : e + 25 * (k / 10))) continue; } const int32 a = Base + G(k), b = Base + G(k + 1);
		auto L = [&](int32 v) { O.T.Add(V3(O.T[v])); O.N.Add(V3(O.N[v])); O.UV.Add(V2(O.UV[v])); O.UV1.Add(V2(0, 0)); O.C.Add(FColor(O.C[v])); return O.P.Add(O.P[v] - V3(0, 0, 200.f * St)); }; const int32 c = L(a), d = L(b);
		O.I.Append({ a, b, d, a, d, c, a, d, b, a, c, d });
	}
}
static EDkMat LayerMat(uint32 L) { static const EDkMat M[] = { EDkMat::Asphalt, EDkMat::AsphaltLight, EDkMat::Cycle, EDkMat::Sidewalk, EDkMat::Gravel, EDkMat::Paving, EDkMat::Ballast, EDkMat::Concrete, EDkMat::Driveway }; return M[FMath::Min(L, 8u)]; }
static FColor LayerCol(uint32 L)
{
	switch (L) { case 0: return S(74, 74, 76); case 1: return S(88, 88, 88); case 2: return S(84, 80, 80); case 3: return S(146, 142, 136); case 4: return S(142, 130, 110); case 5: return S(146, 136, 124); case 6: return S(112, 104, 96); case 7: return S(150, 148, 144); } return S(138, 128, 120);
}
/** Cuts what lies on the ground along the lines of a grid of S metres and keeps the squares that Keep wants. */
struct FCutter
{
	float S = 1; FBox2f In; bool bPiece = false; TFunction<bool(int32, int32)> Keep; bool At(const V2& p) const { return p.X >= In.Min.X && p.Y >= In.Min.Y && p.X < In.Max.X && p.Y < In.Max.Y && Keep(FMath::FloorToInt(p.X / S), FMath::FloorToInt(p.Y / S)); }
	/** 0: nothing of this box stays, 1: some, 2: all. */ int32 Of(const V2& Lo, const V2& Hi) const
	{
		if (Hi.X < In.Min.X || Hi.Y < In.Min.Y || Lo.X > In.Max.X || Lo.Y > In.Max.Y) return bPiece ? 0 : 2; bool all = !bPiece || Lo.X >= In.Min.X && Lo.Y >= In.Min.Y && Hi.X <= In.Max.X && Hi.Y <= In.Max.Y, any = false; const V2 a = V2::Max(Lo, In.Min), b = V2::Min(Hi, In.Max - V2(.001f, .001f)); for (int32 y = FMath::FloorToInt(a.Y / S); y <= FMath::FloorToInt(b.Y / S); y++) for (int32 x = FMath::FloorToInt(a.X / S); x <= FMath::FloorToInt(b.X / S); x++) (Keep(x, y) ? any : all) = Keep(x, y); return !any ? 0 : all ? 2 : 1;
	}
	void Tri(const V2& A, const V2& B, const V2& C, TArray<V2>& Out) const
	{
		const V2 lo = V2::Max(V2::Min(V2::Min(A, B), C), In.Min), hi = V2::Min(V2::Max(V2::Max(A, B), C), In.Max - V2(.001f, .001f)); TArray<V2, TInlineAllocator<12>> P, Q; for (int32 y = FMath::FloorToInt(lo.Y / S); y <= FMath::FloorToInt(hi.Y / S); y++) for (int32 x = FMath::FloorToInt(lo.X / S); x <= FMath::FloorToInt(hi.X / S); x++) if (Keep(x, y))
		{
			P = { A, B, C }; for (int32 s = 0; s < 4 && P.Num() > 2; s++) { const float lim = s == 0 ? x * S : s == 1 ? -(x + 1) * S : s == 2 ? y * S : -(y + 1) * S; auto D = [&](const V2& p) { return (s == 0 ? p.X : s == 1 ? -p.X : s == 2 ? p.Y : -p.Y) - lim; }; Q.Reset(); for (int32 i = 0; i < P.Num(); i++) { const V2 p = P[i], q = P[(i + 1) % P.Num()]; const float a = D(p), b = D(q); if (a >= 0) Q.Add(p); if ((a >= 0) != (b >= 0)) Q.Add(p + (q - p) * (a / (a - b))); } P = Q; }
			for (int32 i = 1; i + 1 < P.Num(); i++) if (FMath::Abs((P[i] - P[0]) ^ (P[i + 1] - P[0])) > 1e-5f) Out.Append({ P[0], P[i], P[i + 1] });
		}
	}
	void Edge(const V2& p, const V2& q, TArray<FVector4f>& Out) const
	{
		TArray<float, TInlineAllocator<48>> t = { 0, 1 }; for (int32 k = 0; k < 2; k++) { const float a = k ? p.Y : p.X, d = (k ? q.Y : q.X) - a; if (FMath::Abs(d) < 1e-4f) continue; for (int32 g = FMath::CeilToInt(FMath::Min(a, a + d) / S); g * S <= FMath::Max(a, a + d); g++) t.Add(FMath::Clamp((g * S - a) / d, 0.f, 1.f)); } t.Sort();
		int32 from = -1; for (int32 i = 0; i < t.Num(); i++) { const bool in = i + 1 < t.Num() && (t[i + 1] - t[i] < 1e-5f ? from >= 0 : At(p + (q - p) * ((t[i] + t[i + 1]) / 2))); if (in && from < 0) from = i; if (!in && from >= 0) { const V2 a = p + (q - p) * t[from], b = p + (q - p) * t[i]; Out.Add(FVector4f(a.X, a.Y, b.X, b.Y)); from = -1; } }
	}
};
static void Surfaces(const FDkTile& T, int32 Lod, FDkBuilt& O, const FCutter* Cu = nullptr)
{
	TArray<V2> Bits; auto Three = [](const V2& a, const V2& b, const V2& c, V2& lo, V2& hi) { lo = V2::Min(V2::Min(a, b), c); hi = V2::Max(V2::Max(a, b), c); };
	for (const FDkSurface& F : T.Surfaces)
	{
		if (Lod == 2 && F.Layer > 1) continue;
		FDkSection& D = O.M.FindOrAdd(LayerMat(F.Layer)); const float dz = LayerZ(F.Layer) + (Lod == 2 ? .25f : 0); const FColor c = LayerCol(F.Layer); const int32 b = D.P.Num();
		auto Put = [&](const V2& v) { return D.Vert(V3(v.X, v.Y, T.Height(v.X, v.Y) + dz), T.Normal(v.X, v.Y), V2(v.X, -v.Y), c); }; if (!Cu || !Cu->bPiece) for (const V2& v : F.V) Put(v);
		for (int32 i = 0; i + 2 < F.I.Num(); i += 3) { if (Cu) { const V2& p = F.V[F.I[i]], & q = F.V[F.I[i + 1]], & r = F.V[F.I[i + 2]]; V2 lo, hi; Three(p, q, r, lo, hi); const int32 k = Cu->Of(lo, hi); if (k == 0) continue; if (k == 1 || Cu->bPiece) { Bits.Reset(); if (k == 1) Cu->Tri(p, q, r, Bits); else Bits = { p, q, r }; for (int32 j = 0; j < Bits.Num(); j += 3) { const int32 x = Put(Bits[j]), y = Put(Bits[j + 1]), z = Put(Bits[j + 2]); D.TriUp(x, y, z); } continue; } } D.TriUp(b + F.I[i], b + F.I[i + 1], b + F.I[i + 2]); }
		if (Lod == 2) continue;
		const bool kerb = F.Layer == 3 || F.Layer == 2 || F.Layer == 7; FDkSection& K = O.Kerbs.FindOrAdd(kerb ? EDkMat::Concrete : LayerMat(F.Layer)); const FColor kc = !kerb ? c : S(150, 147, 142);
		TArray<FVector4f> Left; if (Cu) for (const FVector4f& e : F.Edges) { const V2 p(e.X, e.Y), q(e.Z, e.W); const int32 k = Cu->Of(V2::Min(p, q), V2::Max(p, q)); if (k == 2) Left.Add(e); else if (k == 1) Cu->Edge(p, q, Left); }
		for (const FVector4f& e : Cu ? Left : F.Edges)
		{
			const V2 p(e.X, e.Y), q(e.Z, e.W); const V2 d = (q - p).GetSafeNormal(); const V3 n(d.Y, -d.X, 0); // surface lies on the left
			const V3 a(p.X, p.Y, T.Height(p.X, p.Y) + dz), g(q.X, q.Y, T.Height(q.X, q.Y) + dz), dn(0, 0, -(dz + .35f)); K.Quad(a, g, g + dn, a + dn, n, kc); if (Lod == 0 && F.Layer != 6 && F.Layer != 7) { const float r = .12f + dz * 3.2f; const V3 ao(p.X + n.X * r, p.Y + n.Y * r, T.Height(p.X + n.X * r, p.Y + n.Y * r) - .01f), go(q.X + n.X * r, q.Y + n.Y * r, T.Height(q.X + n.X * r, q.Y + n.Y * r) - .01f); O.Slopes.Quad(a, g, go, ao, (n * dz + V3(0, 0, r)).GetSafeNormal(), kc); } else if (Lod == 0) O.Slopes.Quad(a, g, g + dn, a + dn, n, kc);
			if (kerb) { const V3 in(-n.X * .12f, -n.Y * .12f, .004f); K.Quad(a + V3(0, 0, .004f), g + V3(0, 0, .004f), g + in, a + in, V3(0, 0, 1), kc); } // granite kerb top
		}
	}
	if (Lod == 2) return;
	FDkSection& W = O.M.FindOrAdd(EDkMat::Marking);
	for (int32 i = 0; i + 3 < T.Marks.Num(); i += 4)
	{
		if (Cu) { V2 lo, hi, l2, h2; Three(T.Marks[i], T.Marks[i + 1], T.Marks[i + 2], lo, hi); Three(T.Marks[i], T.Marks[i + 2], T.Marks[i + 3], l2, h2); const int32 k = Cu->Of(V2::Min(lo, l2), V2::Max(hi, h2)); if (k == 0) continue; if (k == 1) { Bits.Reset(); Cu->Tri(T.Marks[i], T.Marks[i + 1], T.Marks[i + 2], Bits); Cu->Tri(T.Marks[i], T.Marks[i + 2], T.Marks[i + 3], Bits); for (int32 j = 0; j < Bits.Num(); j += 3) { int32 w[3]; for (int32 m = 0; m < 3; m++) { const V2& p = Bits[j + m]; w[m] = W.Vert(V3(p.X, p.Y, T.Height(p.X, p.Y) + .035f), T.Normal(p.X, p.Y), V2(p.X, -p.Y), S(226, 226, 220)); } W.TriUp(w[0], w[1], w[2]); } continue; } }
		int32 v[4]; for (int32 k = 0; k < 4; k++) { const V2& p = T.Marks[i + k]; v[k] = W.Vert(V3(p.X, p.Y, T.Height(p.X, p.Y) + .035f), T.Normal(p.X, p.Y), V2(p.X, -p.Y), S(226, 226, 220)); } W.Tri(v[0], v[1], v[2]); W.Tri(v[0], v[2], v[3]);
	}
}

void DkGroundPiece(const FDkTile& T, int32 Field, const TSet<int32>& Gone, FDkBuilt& O)
{
	const int32 x0 = Field % 25 * 20, y0 = Field / 25 * 20, N = T.N; FDkSection& D = O.M.FindOrAdd(EDkMat::Terrain); const FBox2f B(V2(x0 - 4, y0 - 4), V2(x0 + 24, y0 + 24)); const TArray<float> Sk = Sink(T, &B);
	auto Col = [&](int32 i, int32 j) { return ClassColor(T.C[j * N + i] & 63); }; for (int32 y = 0; y <= 20; y++) for (int32 x = 0; x <= 20; x++)
	{ // a point between two of the map's lies halfway, so that the seams fit
		const int32 X = x0 + x, Y = y0 + y, i = X / 2, j = Y / 2, i2 = i + (X & 1), j2 = j + (Y & 1); const float z = (T.H[j * N + i] - Sk[j * N + i] + T.H[j2 * N + i2] - Sk[j2 * N + i2]) / 2; const FColor a = Col(i, j), b = Col(i2, j2); D.Vert(V3(X, Y, z), T.Normal(X, Y), V2(X, -Y), FColor((a.R + b.R) / 2, (a.G + b.G) / 2, (a.B + b.B) / 2, (a.A + b.A) / 2));
	}
	for (int32 y = 0; y < 20; y++) for (int32 x = 0; x < 20; x++) { const int32 X = x0 + x, Y = y0 + y, i = X / 2, j = Y / 2; if (Gone.Contains(X + 500 * Y) || (T.C[j * N + i] | T.C[j * N + i + 1] | T.C[(j + 1) * N + i] | T.C[(j + 1) * N + i + 1]) & 64) continue; const int32 a = y * 21 + x; if ((X ^ Y) & 1) { D.TriUp(a, a + 1, a + 21); D.TriUp(a + 1, a + 22, a + 21); } else { D.TriUp(a, a + 1, a + 22); D.TriUp(a, a + 22, a + 21); } }
	O.GroundTris = D.I.Num() / 3; FCutter Cu; Cu.bPiece = true; Cu.In = FBox2f(V2(x0, y0), V2(x0 + 20, y0 + 20)); if (Gone.Num()) Cu.Keep = [&](int32 x, int32 y) { return !Gone.Contains(x + 500 * y); }; else { Cu.S = 20; Cu.Keep = [](int32, int32) { return true; }; } Surfaces(T, 0, O, &Cu);
}

// ------------------------------------------------------------------ buildings
static double Num(const TSharedPtr<FJsonObject>& o, const TCHAR* k, double d = 0) { double v; return o->TryGetNumberField(k, v) ? v : d; }
static FString Str(const TSharedPtr<FJsonObject>& o, const TCHAR* k) { FString v; o->TryGetStringField(k, v); return v; }
static V3 Pt(const TSharedPtr<FJsonValue>& v) { const auto& a = v->AsArray(); return V3(a[0]->AsNumber(), a[1]->AsNumber(), a.Num() > 2 ? a[2]->AsNumber() : 0); }

static bool Seen(const TSharedPtr<FJsonObject>& b) { const TSharedPtr<FJsonObject>* s = nullptr; return b->TryGetObjectField(TEXT("src"), s) && Str(*s, TEXT("style")) == TEXT("photo"); }
static void WallStyle(const FString& W, FRandomStream& R, EDkMat& M, FColor& C, bool Town = false, bool bSeen = false /* known from a picture */)
{
	const float k = R.FRandRange(.86f, 1.1f); M = EDkMat::Plaster;
	if (W == TEXT("brick_red")) { M = EDkMat::Brick; C = S(140, 74, 54, k); } else if (W == TEXT("brick_yellow")) { M = EDkMat::Brick; C = S(188, 156, 104, k); } else if (W == TEXT("brick_brown")) { M = EDkMat::Brick; C = S(108, 72, 54, k); } else if (W == TEXT("brick_dark")) { M = EDkMat::Brick; C = S(78, 70, 66, k); }
	else if (W == TEXT("plaster_white")) C = S(222, 218, 208, k); else if (W == TEXT("plaster_yellow")) C = Town ? S(214, 156, 66, k) : S(214, 178, 108, k); else if (W == TEXT("plaster_red")) C = Town ? S(160, 66, 46, k) : S(156, 82, 62, k); else if (W == TEXT("plaster_grey")) C = S(172, 170, 164, k);
	else if (W == TEXT("wood")) { M = EDkMat::Wood; C = S(126, 98, 70, k); } else if (W == TEXT("wood_black")) { M = EDkMat::Wood; C = S(48, 46, 44, k); }
	else if (W == TEXT("metal_grey")) { M = EDkMat::Cladding; C = S(136, 140, 142, k); } else if (W == TEXT("metal_white")) { M = EDkMat::Cladding; C = S(204, 206, 204, k); } else if (W == TEXT("metal_blue")) { M = EDkMat::Cladding; C = S(84, 104, 128, k); }
	else if (W == TEXT("glass")) { M = EDkMat::Glass; C = S(60, 74, 74); } else { M = EDkMat::Concrete; C = S(158, 155, 148, k); }
	if (Town && !bSeen && (W == TEXT("plaster_white") || W == TEXT("plaster_grey"))) { // colours seen on photos of the old town: mostly white, then sea green, slate blue, salmon and pale grey
		static const FColor P[] = { S(226, 222, 212), S(226, 222, 212), S(228, 226, 220), S(170, 186, 178), S(92, 106, 118), S(206, 134, 100), S(188, 186, 178) }; C = P[uint32(k * 9973) % 7]; }
}
static void RoofStyle(const FString& W, FRandomStream& R, EDkMat& M, FColor& C)
{
	const float k = R.FRandRange(.85f, 1.12f);
	if (W == TEXT("tile_red")) { M = EDkMat::RoofTile; C = S(158, 82, 54, k); } else if (W == TEXT("tile_black")) { M = EDkMat::RoofTile; C = S(62, 62, 64, k); } else if (W == TEXT("eternit")) { M = EDkMat::Eternit; C = S(122, 120, 116, k); }
	else if (W == TEXT("thatch")) { M = EDkMat::Thatch; C = S(122, 104, 74, k); } else if (W == TEXT("glass")) { M = EDkMat::Glass; C = S(80, 96, 96); } else { M = EDkMat::Felt; C = S(74, 74, 76, k); }
}

struct FWin { float W = 1.25f, H = 1.3f, Sill = .92f, Step = 2.9f; bool Tall = false, Old = false, Shop = false; FColor Sign; };

static void Wall(FDkBuilt& O, EDkMat M, FColor C, const V2& p, const V2& q, float z0, float zf, float top, int32 fl, float fh, const FWin& w, int32 Lod, bool bWin, bool bDoor, FColor Fr, FRandomStream& R)
{
	const float L = (q - p).Size(); if (L < .02f) return; const V2 d = (q - p) / L; const V3 D(d.X, d.Y, 0), n(d.Y, -d.X, 0); FDkSection& W = O.M.FindOrAdd(M);
	auto P = [&](float s, float z, float in = 0) { return V3(p.X + d.X * s - n.X * in, p.Y + d.Y * s - n.Y * in, z); };
	auto Q = [&](FDkSection& X, float s0, float s1, float a, float b, FColor c, float in = 0) { if (s1 - s0 > .001f && b - a > .001f) X.Quad(P(s0, a, in), P(s1, a, in), P(s1, b, in), P(s0, b, in), n, c, V2(s0, a - z0)); };
	if (w.Old && Lod < 2 && L > 1.5f)
	{ const bool low = zf - z0 < 1.5f; // on steep ground the wall goes on down in its own material // black tarred plinth and a painted cornice under the eaves
		const FColor Co = S(212, 208, 198); FDkSection& B = O.M.FindOrAdd(EDkMat::Concrete); FDkSection& T = O.M.FindOrAdd(EDkMat::Trim); if (low) Q(B, 0, L, z0, zf + .22f, S(36, 35, 34), -.03f); if (low) B.Quad(P(0, zf + .22f, -.03f), P(L, zf + .22f, -.03f), P(L, zf + .22f), P(0, zf + .22f), V3(0, 0, 1), S(44, 43, 42));
		for (int32 j = 0; j < 2; j++) { const float e = top - .06f - .16f * j, o = .16f - .08f * j; Q(T, 0, L, e - .16f, e, Co, -o); if (Lod == 0) T.Quad(P(0, e - .16f), P(L, e - .16f), P(L, e - .16f, -o), P(0, e - .16f, -o), V3(0, 0, -1), Co); }
	}
	const int32 k = bWin && Lod < 2 ? FMath::FloorToInt((L - .7f) / w.Step + .35f) : 0; if (k < 1) { Q(W, 0, L, z0, top, C); return; }
	const float st = L / k; FDkSection& G = O.M.FindOrAdd(EDkMat::Glass); FDkSection& T = O.M.FindOrAdd(EDkMat::Trim);
	if (Lod == 1) { Q(W, 0, L, z0, top, C); for (int32 f = 0; f < fl; f++) for (int32 i = 0; i < k; i++) { const float s = (i + .5f) * st, z = zf + f * fh + w.Sill; if (z + w.H < top) Q(G, s - w.W / 2, s + w.W / 2, z, z + w.H, S(46, 54, 60), -.03f); } return; }
	Q(W, 0, L, z0, zf, C);
	for (int32 f = 0; f < fl; f++)
	{
		const float a = zf + f * fh, b = f == fl - 1 ? top : a + fh; const float sl = a + w.Sill, hd = FMath::Min(sl + w.H, b - .12f);
		if (hd - sl < .4f) { Q(W, 0, L, a, b, C); continue; }
		if (f == 0 && w.Shop && L > 4 && b - a > 2.7f)
		{ // shop: large panes on a low sill, a recessed door in the middle and a sign board above
			const int32 m = FMath::Max(1, FMath::RoundToInt(L / 2.9f)); const float u = L / m, hi = a + 2.45f, in = .16f, t = .07f; float pr = 0; FDkSection& T2 = T; const FColor F2 = w.Sign; for (int32 i = 0; i < m; i++) { const bool dr = i == m / 2; const float l = (i + .5f) * u - (dr ? .55f : u / 2 - .28f), r = (i + .5f) * u + (dr ? .55f : u / 2 - .28f), lo = dr ? a : a + .42f; Q(W, pr, l, a, b, C); Q(W, l, r, a, lo, C); Q(W, l, r, hi, b, C); pr = r;
				W.Quad(P(l, lo), P(l, lo, in), P(l, hi, in), P(l, hi), D, C); W.Quad(P(r, lo, in), P(r, lo), P(r, hi), P(r, hi, in), -D, C); W.Quad(P(l, hi), P(r, hi), P(r, hi, in), P(l, hi, in), V3(0, 0, -1), C); T2.Quad(P(l, lo), P(r, lo), P(r, lo, in), P(l, lo, in), V3(0, 0, 1), S(150, 148, 142)); Q(G, l, r, lo, hi, S(40, 46, 48), in); const float fi = in - .04f; Q(T2, l, r, lo, lo + (dr ? .3f : t), F2, fi); Q(T2, l, r, hi - t, hi, F2, fi); Q(T2, l, l + t, lo, hi, F2, fi); Q(T2, r - t, r, lo, hi, F2, fi); if (!dr && r - l > 1.6f) Q(T2, (l + r) / 2 - t / 2, (l + r) / 2 + t / 2, lo, hi, F2, fi); }
			Q(W, pr, L, a, b, C); Q(T, .25f, L - .25f, hi + .1f, FMath::Min(hi + .5f, b - .05f), F2, -.05f); continue;
		}
		float prev = 0; const int32 di = bDoor && f == 0 ? k / 2 : -1;
		for (int32 i = 0; i < k; i++)
		{
			const bool dr = i == di; const float ww = dr ? 1.0f : FMath::Min(w.W * (R.FRand() < .18f && !w.Tall && k > 2 ? .62f : 1.f), st - .35f), s = (i + .5f) * st, l = s - ww / 2, r = s + ww / 2, lo = dr ? a : sl, hi = dr ? FMath::Min(a + 2.1f, hd + .1f) : hd;
			Q(W, prev, l, a, b, C); Q(W, l, r, a, lo, C); Q(W, l, r, hi, b, C); prev = r; const float in = .11f;
			W.Quad(P(l, lo), P(l, lo, in), P(l, hi, in), P(l, hi), D, C); W.Quad(P(r, lo, in), P(r, lo), P(r, hi), P(r, hi, in), -D, C); W.Quad(P(l, hi), P(r, hi), P(r, hi, in), P(l, hi, in), V3(0, 0, -1), C);
			const V3 up(0, 0, 1); T.Quad(P(l - .04f, lo, -.05f), P(r + .04f, lo, -.05f), P(r + .04f, lo + .02f, in), P(l - .04f, lo + .02f, in), up, S(170, 168, 162)); Q(T, l - .04f, r + .04f, lo - .06f, lo, S(170, 168, 162), -.05f);
			if (dr) { Q(T, l, r, lo, hi, R.FRand() < .5f ? S(70, 40, 32) : S(52, 66, 60), in); Q(G, l + .25f, r - .25f, lo + 1.35f, hi - .2f, S(40, 48, 52), in - .015f); continue; }
			Q(G, l, r, lo, hi, S(34, 42, 48), in); const float t = .065f, fi = in - .035f; Q(T, l, r, lo, lo + t, Fr, fi); Q(T, l, r, hi - t, hi, Fr, fi); Q(T, l, l + t, lo + t, hi - t, Fr, fi); Q(T, r - t, r, lo + t, hi - t, Fr, fi);
			if (ww > .9f) Q(T, s - t / 2, s + t / 2, lo + t, hi - t, Fr, fi); if (w.Old) { Q(T, l + t, r - t, lo + (hi - lo) * .66f, lo + (hi - lo) * .66f + t, Fr, fi); Q(T, l + t, r - t, lo + (hi - lo) * .33f, lo + (hi - lo) * .33f + .025f, Fr, fi); } else if (hi - lo > 1.7f) Q(T, l + t, r - t, hi - .5f, hi - .5f + t, Fr, fi);
		}
		Q(W, prev, L, a, b, C);
	}
}

/** Holsted Kirke (Sahls Tegnestue, 2001): plan from OSM, tower height from the tourist board, the rest judged by eye from photographs. u along the plan, v across, metres; the church is the square at the high end. */
static void Holsted(const TSharedPtr<FJsonObject>& b, int32 Lod, FDkBuilt& O)
{
	const auto& A = b->GetArrayField(TEXT("own")); const float ox = A[0]->AsNumber(), oy = A[1]->AsNumber(), an = FMath::DegreesToRadians(A[2]->AsNumber()), c = FMath::Cos(an), s = FMath::Sin(an), zf = Num(b, TEXT("z")) + .28f, lo = Num(b, TEXT("zmin")) - .6f - zf; auto P = [&](float u, float v, float z) { return V3(ox + u * c - v * s, oy + u * s + v * c, zf + z); }; auto N = [&](float u, float v, float z = 0) { return V3(u * c - v * s, u * s + v * c, z).GetSafeNormal(); };
	const FColor Br = S(166, 104, 78), Zn = S(124, 130, 134), Gl = S(38, 48, 56), Fr = S(62, 68, 72), Wh = S(222, 220, 212); FDkSection& W = O.M.FindOrAdd(EDkMat::Brick); FDkSection& Z = O.M.FindOrAdd(EDkMat::Cladding); FDkSection& G = O.M.FindOrAdd(EDkMat::Glass); FDkSection& T = O.M.FindOrAdd(EDkMat::Trim); FDkSection& L = O.Walls; const bool near = Lod == 0;
	auto F = [&](FDkSection& X, const V3& a, const V3& e, const V3& f, const V3& g, const V3& n, FColor k, bool hard) { X.Quad(a, e, f, g, n, k); if (hard && near) L.Quad(a, e, f, g, n, k); };
	/* a pane or panel on a wall from a to e (outward n), set off by o */ auto On = [&](FDkSection& X, float u0, float v0, float u1, float v1, float z0, float z1, const V3& n, float o, FColor k) { X.Quad(P(u0, v0, z0) + n * o, P(u1, v1, z0) + n * o, P(u1, v1, z1) + n * o, P(u0, v0, z1) + n * o, n, k); };
	// --- the low parish house round its courtyard: windows, white posts, wide grey roof
	const float U0 = -25.4f, U1 = 14.3f, V0 = -16.2f, V1 = 15.6f, u0 = -9.2f, u1 = 1.5f, v0 = -3.4f, v1 = 2.7f, ev = 2.9f, rd = 5.4f; struct E { float a, b, c, d; }; const E Out[] = { { U0, V0, U1, V0 }, { 21, 10.1f, 21, V1 }, { 21, V1, U0, V1 }, { U0, V1, U0, V0 }, { U1, V0, U1, -10.1f } }, In[] = { { u0, v0, u0, v1 }, { u0, v1, u1, v1 }, { u1, v1, u1, v0 }, { u1, v0, u0, v0 } };
	auto Low = [&](const E& e) { const V2 d = V2(e.c - e.a, e.d - e.b).GetSafeNormal(); const V3 n = N(d.Y, -d.X); const float len = V2(e.c - e.a, e.d - e.b).Size(); F(W, P(e.a, e.b, lo), P(e.c, e.d, lo), P(e.c, e.d, ev), P(e.a, e.b, ev), n, Br, true); if (Lod > 1) return; for (float q = 1.6f; q < len - 1.4f; q += 3.1f) { const float x0 = e.a + d.X * (q - .8f), y0 = e.b + d.Y * (q - .8f), x1 = e.a + d.X * (q + .8f), y1 = e.b + d.Y * (q + .8f); On(T, x0, y0, x1, y1, .55f, 2.35f, n, .02f, Fr); On(G, x0 + d.X * .07f, y0 + d.Y * .07f, x1 - d.X * .07f, y1 - d.Y * .07f, .62f, 2.28f, n, .035f, Gl); } };
	for (const E& e : Out) Low(e); for (const E& e : In) Low(e); { const float o = 1.5f, i = .5f, mu0 = (U0 + u0) / 2, mu1 = 7.9f, mv0 = (V0 + v0) / 2, mv1 = (V1 + v1) / 2; const V3 a[4] = { P(U0 - o, V0 - o, ev - .15f), P(U1 + .6f, V0 - o, ev - .15f), P(U1 + .6f, V1 + o, ev - .15f), P(U0 - o, V1 + o, ev - .15f) }, r[4] = { P(mu0, mv0, rd), P(mu1, mv0, rd), P(mu1, mv1, rd), P(mu0, mv1, rd) }, k[4] = { P(u0 + i, v0 + i, ev), P(u1 - i, v0 + i, ev), P(u1 - i, v1 - i, ev), P(u0 + i, v1 - i, ev) }; const V3 up[4] = { N(0, -.35f, 1), N(.35f, 0, 1), N(0, .35f, 1), N(-.35f, 0, 1) };
		auto Tr = [&](const V3& p, const V3& q, const V3& t) { Z.Face(p, q, t, Zn); if (near) L.Face(p, q, t, Zn); }; for (int32 q = 0; q < 4; q++) { const int32 w = (q + 1) % 4; Tr(a[q], a[w], r[w]); Tr(a[q], r[w], r[q]); Tr(r[q], r[w], k[w]); Tr(r[q], k[w], k[q]); T.Quad(a[q], a[w], a[w] + V3(0, 0, -.22f), a[q] + V3(0, 0, -.22f), up[q].GetSafeNormal2D(), Fr); T.Quad(a[q] + V3(0, 0, -.22f), a[w] + V3(0, 0, -.22f), r[w] + V3(0, 0, -2.7f), r[q] + V3(0, 0, -2.7f), V3(0, 0, -1), Wh); }
		F(Z, P(U1, 9.f, ev + .1f), P(22, 9.f, ev + .1f), P(22, V1 + o, ev - .1f), P(U1, V1 + o, ev - .1f), V3(0, 0, 1), Zn, true); if (Lod < 2) for (float u = U0 - 1.1f; u < U1; u += 3.6f) for (float v : { V0 - 1.2f, V1 + 1.2f }) T.Box(P(u, v, (ev + lo) / 2 - .1f), V3(.09f, .09f, (ev - lo) / 2 - .1f), an, Wh); }
	// --- the church room: brick in steps, a band of glass, and the curved roof floating over it
	const float C0 = 8.2f, C1 = 28.4f, CV = 10.1f; auto Bot = [&](float u) { const float t = FMath::Clamp((u - 6.2f) / 24.6f, 0.f, 1.f); return 6.0f + 6.1f * FMath::Pow(t, 1.45f); }; const int32 St = 6; const float sw = (C1 - C0) / St;
	for (int32 i = 0; i < St; i++) for (int32 q = -1; q <= 1; q += 2) { const float a = C0 + i * sw, e = a + sw, z = Bot(a) - .45f, y = q * CV; const V3 n = N(0, q); F(W, P(a, y, lo), P(e, y, lo), P(e, y, z), P(a, y, z), n, Br, true); T.Quad(P(a, y, z) + n * .05f, P(e, y, z) + n * .05f, P(e, y, z) - n * .3f, P(a, y, z) - n * .3f, V3(0, 0, 1), Fr); F(G, P(a, y, z) - n * .08f, P(e, y, z) - n * .08f, P(e, y, Bot(e)) - n * .08f, P(a, y, Bot(a)) - n * .08f, n, Gl, true); if (Lod < 2) for (float x : { a + .06f, (a + e) / 2 }) T.Quad(P(x - .05f, y, z) - n * .05f, P(x + .05f, y, z) - n * .05f, P(x + .05f, y, Bot(x)) - n * .05f, P(x - .05f, y, Bot(x)) - n * .05f, n, Fr); }
	const V3 ea = N(1, 0), we = N(-1, 0), so = N(0, -1), no = N(0, 1); const float ez = Bot(C1) - 1.75f; F(W, P(C1, -CV, lo), P(C1, CV, lo), P(C1, CV, ez), P(C1, -CV, ez), ea, Br, true); F(G, P(C1 - .08f, -CV, ez), P(C1 - .08f, CV, ez), P(C1 - .08f, CV, Bot(C1)), P(C1 - .08f, -CV, Bot(C1)), ea, Gl, true); On(T, C1, -CV, C1, CV, ez - .02f, ez + .1f, ea, .04f, Fr); if (Lod < 2) for (int32 i = 0; i <= 8; i++) { const float y = -CV + i * CV / 4; On(T, C1, FMath::Max(y - .06f, -CV), C1, FMath::Min(y + .06f, CV), ez, Bot(C1), ea, 0, Fr); }
	const float wz = Bot(C0) - .9f; F(W, P(C0, CV, lo), P(C0, -CV, lo), P(C0, -CV, wz), P(C0, CV, wz), we, Br, true); F(G, P(C0 + .08f, CV, wz), P(C0 + .08f, -CV, wz), P(C0 + .08f, -CV, Bot(C0)), P(C0 + .08f, CV, Bot(C0)), we, Gl, true);
	{ // the big window beside the tower, three panes wide and five high; the tall one to the north; the door; small square holes
		auto Pane = [&](float a, float e, float x, float z0, float z1, bool east, const V3& n, int32 nx, int32 nz) { auto R = [&](FDkSection& X, float p, float q, float g, float h, float o, FColor k) { if (east) On(X, x, p, x, q, g, h, n, o, k); else On(X, p, x, q, x, g, h, n, o, k); }; R(T, a - .1f, e + .1f, z0 - .1f, z1 + .1f, .015f, Fr); R(G, a, e, z0, z1, .03f, Gl); if (Lod < 2) { for (int32 i = 1; i < nx; i++) { const float m = a + (e - a) * i / nx; R(T, m - .04f, m + .04f, z0, z1, .045f, Fr); } for (int32 i = 1; i < nz; i++) { const float m = z0 + (z1 - z0) * i / nz; R(T, a, e, m - .04f, m + .04f, .045f, Fr); } } };
		Pane(-7.1f, -3.3f, C1, .7f, 7.3f, true, ea, 3, 5); Pane(17.4f, 18.8f, CV, .1f, 7.2f, false, no, 1, 6); Pane(22.8f, 25.2f, CV, 0, 2.5f, false, no, 2, 1); for (const V2& q : { V2(13.2f, 3.9f), V2(20.6f, 7.2f), V2(20.9f, 2.6f) }) Pane(q.X - .32f, q.X + .32f, -CV, q.Y - .35f, q.Y + .35f, false, so, 1, 1); for (const V2& q : { V2(11.2f, 3.2f), V2(14.4f, 5.2f) }) Pane(q.X - .32f, q.X + .32f, CV, q.Y - .35f, q.Y + .35f, false, no, 1, 1); }
	const int32 Sg = Lod == 2 ? 4 : 14; const float R0 = 6.2f, R1 = 30.8f, RV = CV + 1.f; for (int32 i = 0; i < Sg; i++) { const float a = R0 + (R1 - R0) * i / Sg, e = R0 + (R1 - R0) * (i + 1) / Sg; auto Th = [&](float u) { return .75f - .45f * FMath::Clamp((u - 26) / 4.8f, 0.f, 1.f); }; const float sl = (Bot(e) - Bot(a)) / (e - a); F(Z, P(a, -RV, Bot(a) + Th(a)), P(e, -RV, Bot(e) + Th(e)), P(e, RV, Bot(e) + Th(e)), P(a, RV, Bot(a) + Th(a)), N(-sl, 0, 1), Zn, true); T.Quad(P(a, -RV, Bot(a)), P(e, -RV, Bot(e)), P(e, RV, Bot(e)), P(a, RV, Bot(a)), -N(-sl, 0, 1), Wh); for (int32 q = -1; q <= 1; q += 2) Z.Quad(P(a, q * RV, Bot(a)), P(e, q * RV, Bot(e)), P(e, q * RV, Bot(e) + Th(e)), P(a, q * RV, Bot(a) + Th(a)), N(0, q), Zn); if (!i) Z.Quad(P(a, -RV, Bot(a)), P(a, RV, Bot(a)), P(a, RV, Bot(a) + Th(a)), P(a, -RV, Bot(a) + Th(a)), we, Zn); if (i == Sg - 1) Z.Quad(P(e, -RV, Bot(e)), P(e, RV, Bot(e)), P(e, RV, Bot(e) + Th(e)), P(e, -RV, Bot(e) + Th(e)), ea, Zn); }
	// --- the bell tower, 18 m, wider at the foot to the north and west; a flat top inside a parapet
	const float a0 = 25.5f, a1 = 29.3f, b0 = -13, b1 = -9.2f, H = 18, Dk = 16.95f, fz = 8.5f, fu = .7f, fv = 1.9f; F(W, P(a0 - fu, b0, lo), P(a1, b0, lo), P(a1, b0, fz), P(a0, b0, fz), so, Br, true); F(W, P(a0, b0, fz), P(a1, b0, fz), P(a1, b0, H), P(a0, b0, H), so, Br, true); F(W, P(a1, b0, lo), P(a1, b1 + fv, lo), P(a1, b1, fz), P(a1, b0, fz), ea, Br, true); F(W, P(a1, b0, fz), P(a1, b1, fz), P(a1, b1, H), P(a1, b0, H), ea, Br, true); F(W, P(a1, b1 + fv, lo), P(a0 - fu, b1 + fv, lo), P(a0, b1, fz), P(a1, b1, fz), N(0, 1, .2f), Br, true); F(W, P(a1, b1, fz), P(a0, b1, fz), P(a0, b1, H), P(a1, b1, H), no, Br, true); F(W, P(a0 - fu, b1 + fv, lo), P(a0 - fu, b0, lo), P(a0, b0, fz), P(a0, b1, fz), N(-1, 0, .08f), Br, true); F(W, P(a0, b1, fz), P(a0, b0, fz), P(a0, b0, H), P(a0, b1, H), we, Br, true);
	{ const float w = .3f, x0 = a0 + w, x1 = a1 - w, y0 = b0 + w, y1 = b1 - w; F(O.M.FindOrAdd(EDkMat::Felt), P(x0, y0, Dk), P(x1, y0, Dk), P(x1, y1, Dk), P(x0, y1, Dk), V3(0, 0, 1), S(84, 84, 86), true); F(W, P(x0, y0, Dk), P(x1, y0, Dk), P(x1, y0, H), P(x0, y0, H), no, Br, true); F(W, P(x0, y1, Dk), P(x1, y1, Dk), P(x1, y1, H), P(x0, y1, H), so, Br, true); F(W, P(x0, y0, Dk), P(x0, y1, Dk), P(x0, y1, H), P(x0, y0, H), ea, Br, true); F(W, P(x1, y0, Dk), P(x1, y1, Dk), P(x1, y1, H), P(x1, y0, H), we, Br, true); const V3 up(0, 0, 1); for (const E& e : { E{ a0, b0, a1, y0 }, E{ a0, y1, a1, b1 }, E{ a0, y0, x0, y1 }, E{ x1, y0, a1, y1 } }) F(Z, P(e.a, e.b, H), P(e.c, e.b, H), P(e.c, e.d, H), P(e.a, e.d, H), up, Fr, true); }
	const float mu = (a0 + a1) / 2, mv = (b0 + b1) / 2; const struct { float u, v, du, dv; V3 n; } Fc[] = { { mu + .5f, b0, 1, 0, so }, { a1, mv, 0, 1, ea }, { mu, b1, 1, 0, no }, { a0, mv, 0, 1, we } }; for (const auto& f : Fc) { auto R = [&](FDkSection& X, float p, float q, float g, float h, float o, FColor k) { On(X, f.u + f.du * p, f.v + f.dv * p, f.u + f.du * q, f.v + f.dv * q, g, h, f.n, o, k); }; R(T, -.5f, .5f, 13, 16.5f, .015f, S(40, 42, 44)); if (Lod < 2) for (float z = 13.1f; z < 16.3f; z += .42f) R(T, -.44f, .44f, z, z + .3f, .05f, S(116, 118, 116)); if (Lod < 2) T.Box(P(f.u, f.v, 16.58f) + f.n * .25f, V3(f.du ? .65f : .3f, f.du ? .3f : .65f, .05f), an, Fr); }
	On(T, 27.9f, b0, 28.9f, b0, 0, 2.5f, so, .02f, S(52, 58, 64)); // the tower's own door
}
/** What a church is built of where nobody has said it: brick in the north, farther south stone or plaster; the roof slate or tile. Denmark keeps its red brick and white lime. */
static thread_local FString ChLand; static thread_local double ChN = 0;
static void ChAt(const FDkTile& T) { ChLand = DkGeo::Land(FVector2D(T.X * 500. + 250, T.Y * 500. + 250)); ChN = T.Y * 500.; }
static bool ChAbroad() { return !ChLand.IsEmpty() && ChLand != TEXT("dk"); }
static void ChurchStyle(const TSharedPtr<FJsonObject>& b, EDkMat& WM, FColor& WC, EDkMat& RM, FColor& RC)
{
	const TSharedPtr<FJsonObject>* s = nullptr; if (!ChAbroad() || !b->TryGetObjectField(TEXT("src"), s) || Str(*s, TEXT("style")) != TEXT("inferred")) return;
	const uint32 h = GetTypeHash((int32)Num(b, TEXT("seed"))) * 2654435761u >> 8; const float k = .9f + (h % 20) * .01f; const uint32 q = (h >> 5) % 10, t = (h >> 9) % 10;
	if (ChN > 5820000 && q < 8) { WM = EDkMat::Brick; WC = q < 6 ? S(140, 74, 54, k) : S(116, 70, 54, k); }
	else { static const FColor St[] = { S(176, 164, 140), S(160, 150, 132), S(188, 172, 138), S(138, 132, 122), S(158, 112, 88), S(222, 216, 200), S(226, 222, 212), S(214, 190, 140), S(170, 158, 136), S(150, 144, 134) }; WM = EDkMat::Plaster; WC = St[q]; const float g = float(h % 20) * .008f + .9f; WC = S(WC.R, WC.G, WC.B, g); }
	RM = EDkMat::RoofTile; RC = t < (ChN > 5480000 && ChN < 5820000 ? 7u : 3u) ? S(66, 68, 74, k) : S(150, 80, 54, k);
}
/** A house with every face of its official model ("mesh", see pipeline/dkgeo/roofs.py), in metres over its floor. */
static void Shape(const TArray<TSharedPtr<FJsonValue>>& J, float zb, float z0, int32 Lod, EDkMat WM, FColor WC, EDkMat RM, FColor RC, bool bChurch, FDkBuilt& O)
{
	const auto& v = J[0]->AsArray(); TArray<V3> V; for (int32 i = 0; i + 2 < v.Num(); i += 3) { const float z = v[i + 2]->AsNumber(); V.Add(V3(v[i]->AsNumber(), v[i + 1]->AsNumber(), z < .3f ? zb : z0 + z)); }
	for (int32 k = 0; k < 2; k++)
	{
		const auto& I = J[1 + k]->AsArray(); FDkSection& D = O.M.FindOrAdd(k ? RM : WM); const FColor c = k ? RC : WC;
		for (int32 i = 0; i + 2 < I.Num(); i += 3)
		{
			const int32 x = I[i]->AsNumber(), y = I[i + 1]->AsNumber(), w = I[i + 2]->AsNumber(); if (!V.IsValidIndex(x) || !V.IsValidIndex(y) || !V.IsValidIndex(w)) continue; const V3 a = V[x], e = V[y], f = V[w]; const V3 n = V3::CrossProduct(e - a, f - a).GetSafeNormal(); if (n.IsNearlyZero()) continue;
			const V3 t = FMath::Abs(n.Z) > .99f ? V3(1, 0, 0) : V3(-n.Y, n.X, 0).GetSafeNormal(), u = V3::CrossProduct(n, t); auto Put = [&](FDkSection& X) { const int32 j = X.Vert(a, n, V2(a | t, a | u), c, t); X.Vert(e, n, V2(e | t, e | u), c, t); X.Vert(f, n, V2(f | t, f | u), c, t); X.Tri(j, j + 1, j + 2); }; Put(D); if (Lod == 0) Put(O.Walls);
		}
	}
	if (Lod == 2) return; FDkSection& G = O.M.FindOrAdd(EDkMat::Glass); FDkSection& T = O.M.FindOrAdd(EDkMat::Trim);
	for (const auto& q : J[3]->AsArray())
	{
		const auto& w = q->AsArray(); if (w.Num() < 6) continue; const float A = w[3]->AsNumber(), hw = w[4]->AsNumber() / 2, H = w[5]->AsNumber(); const V3 d(FMath::Cos(A), FMath::Sin(A), 0), n(d.Y, -d.X, 0), z(0, 0, 1), c = V3(w[0]->AsNumber(), w[1]->AsNumber(), z0 + w[2]->AsNumber());
		const float s = bChurch ? H - hw * 1.7f : H; auto Pane = [&](FDkSection& X, float g, float off, FColor col) { const V3 o = c + n * off; const float b = hw + g; X.Quad(o - d * b - z * g, o + d * b - z * g, o + d * b + z * s, o - d * b + z * s, n, col); if (bChurch) { const int32 i = X.Vert(o - d * b + z * s, n, V2(-b, s), col, d); X.Vert(o + d * b + z * s, n, V2(b, s), col, d); X.Vert(o + z * (H + g), n, V2(0, H), col, d); X.Tri(i, i + 1, i + 2); } };
		if (Lod == 0) Pane(T, .16f, .03f, S(150, 144, 130)); Pane(G, 0, .06f, S(38, 44, 52));
		if (Lod == 0) T.Box(c + n * .07f + z * (s / 2), V3(.04f, .02f, s / 2), A, S(96, 92, 86));
	}
}
static void Building(const TSharedPtr<FJsonObject>& b, int32 Lod, FDkBuilt& O)
{
	if (FDkAquaStore::Gone(b)) return; if (Str(b, TEXT("use")) == TEXT("holsted")) { Holsted(b, Lod, O); return; }
	const FString Use = Str(b, TEXT("use")); const auto& Ring = b->GetArrayField(TEXT("ring")); if (Ring.Num() < 3) return; if (Lod == 2 && Use == TEXT("shed")) return;
	FRandomStream R((int32)Num(b, TEXT("seed"))); EDkMat WM, RM; FColor WC, RC; WallStyle(Str(b, TEXT("wall")), R, WM, WC, Use == TEXT("town") || Seen(b), Seen(b)); RoofStyle(Str(b, TEXT("rmat")), R, RM, RC); if (Use == TEXT("church")) ChurchStyle(b, WM, WC, RM, RC);
	if (const TArray<TSharedPtr<FJsonValue>>* J; b->TryGetArrayField(TEXT("mesh"), J) && J->Num() == 4) { Shape(*J, Num(b, TEXT("zmin")) - .6f, Num(b, TEXT("z")), Lod, WM, WC, RM, RC, Use == TEXT("church"), O); return; }
	const float zb = Num(b, TEXT("zmin")) - .6f, zf = Num(b, TEXT("z")) + (Use == TEXT("shed") || Use == TEXT("barn") || Use == TEXT("hall") ? .05f : .28f), ev = zf + Num(b, TEXT("eave"), 3); const int32 fl = FMath::Clamp((int32)Num(b, TEXT("fl"), 1), 1, 20);
	const FString Roof = Str(b, TEXT("roof")); const bool flat = Roof == TEXT("flat"); const float top = flat ? ev + .28f : ev; const float fh = fl > 1 ? (ev - zf - .2f) / fl : ev - zf;
	bool win = Use != TEXT("shed") && Use != TEXT("tank") && Use != TEXT("hall") && Use != TEXT("barn"); FWin w; if (Use == TEXT("town")) { const uint32 h = GetTypeHash((int32)Num(b, TEXT("seed"))); static const FColor Sg[] = { S(38, 42, 40), S(32, 52, 46), S(58, 26, 26), S(210, 206, 196), S(34, 44, 66) }; w.W = 1.12f; w.H = 1.6f; w.Step = 2.1f + .2f * (h % 4); w.Old = true; w.Shop = (h >> 4) % 10 < 5; w.Sign = Sg[(h >> 9) % 5]; } if (Use == TEXT("apartments")) { w.W = 1.6f; w.H = 1.35f; w.Step = 3.2f; }
	if (Use == TEXT("civic")) { w.W = 1.9f; w.H = 1.7f; w.Step = 3.1f; w.Sill = .8f; } const bool church = Use == TEXT("church"); if (church) { w.W = 1.3f; w.H = (ev - zf) * .55f; w.Sill = (ev - zf) * .25f; w.Step = 4.6f; w.Tall = true; }
	const FColor Fr = R.FRand() < .8f ? S(224, 224, 218) : S(56, 62, 60); TSet<int32> party; const TArray<TSharedPtr<FJsonValue>>* pa; if (b->TryGetArrayField(TEXT("party"), pa)) for (const auto& v : *pa) party.Add((int32)v->AsNumber());
	FDkSection& CW = O.Walls; bool open = false; b->TryGetBoolField(TEXT("open"), open); bool addr = false; b->TryGetBoolField(TEXT("addr"), addr);
	auto Walls = [&](const TArray<TSharedPtr<FJsonValue>>& r, bool outer)
	{
		int32 best = -1; float bl = 0; for (int32 i = 0; i < r.Num(); i++) { const float l = (Pt(r[(i + 1) % r.Num()]) - Pt(r[i])).Size(); if (l > bl && !(outer && party.Contains(i))) { bl = l; best = i; } }
		for (int32 i = 0; i < r.Num(); i++)
		{
			const V3 p = Pt(r[i]), q = Pt(r[(i + 1) % r.Num()]); const bool pt = outer && party.Contains(i); if (pt && Lod == 2) continue;
			if (open) { if (Lod == 0) O.M.FindOrAdd(EDkMat::Wood).Box(V3(p.X, p.Y, (zb + ev) / 2), V3(.07f, .07f, (ev - zb) / 2), 0, S(110, 90, 70)); continue; }
			Wall(O, WM, WC, V2(p.X, p.Y), V2(q.X, q.Y), zb, zf, top, fl, fh, w, Lod, win && !pt, addr && outer && i == best && !church, Fr, R);
			if (Lod == 0) { const V3 d = (q - p).GetSafeNormal(); CW.Quad(V3(p.X, p.Y, zb), V3(q.X, q.Y, zb), V3(q.X, q.Y, top), V3(p.X, p.Y, top), V3(d.Y, -d.X, 0), WC); }
		}
	};
	Walls(Ring, true); for (const auto& h : b->GetArrayField(TEXT("holes"))) Walls(h->AsArray(), false);
	auto Cap = [&](const TArray<TSharedPtr<FJsonValue>>& m, FDkSection& D, float z, FColor c) { const auto& v = m[0]->AsArray(); const auto& i = m[1]->AsArray(); for (int32 k = 0; k + 2 < i.Num(); k += 3) { V3 a = Pt(v[(int32)i[k]->AsNumber()]), e = Pt(v[(int32)i[k + 1]->AsNumber()]), f = Pt(v[(int32)i[k + 2]->AsNumber()]); a.Z += z; e.Z += z; f.Z += z; D.Face(a, e, f, c); } };
	const TArray<TSharedPtr<FJsonValue>>* m; const bool gable = !flat && Roof != TEXT("skirt");
	if (b->TryGetArrayField(TEXT("cap"), m) && Roof != TEXT("skirt")) { Cap(*m, O.M.FindOrAdd(flat ? RM : EDkMat::Felt), ev, flat ? RC : S(74, 74, 76)); if (Lod == 0) Cap(*m, CW, ev, RC); }
	if (b->TryGetArrayField(TEXT("skirt"), m)) { Cap(*m, O.M.FindOrAdd(RM), ev, RC); if (Lod == 0) Cap(*m, CW, ev, RC); }
	if (b->TryGetArrayField(TEXT("top"), m)) Cap((*m)[0]->AsArray(), O.M.FindOrAdd(EDkMat::Felt), ev + (*m)[1]->AsNumber(), S(80, 80, 82));
	const TArray<TSharedPtr<FJsonValue>>* rc; const float tn = FMath::Tan(FMath::DegreesToRadians(Num(b, TEXT("pitch"), 30)));
	if (gable && b->TryGetArrayField(TEXT("rects"), rc)) for (int32 ri = 0; ri < rc->Num(); ri++)
	{
		const auto& r = (*rc)[ri]->AsArray(); const float A = r[4]->AsNumber(), hl = r[2]->AsNumber(), hw = r[3]->AsNumber(), h = hw * tn; const V3 c(r[0]->AsNumber(), r[1]->AsNumber(), ev), d(FMath::Cos(A), FMath::Sin(A), 0), y(-d.Y, d.X, 0), z(0, 0, 1);
		const float oh = Use == TEXT("shed") ? .12f : church ? .2f : .42f, og = Use == TEXT("shed") ? .08f : .18f; FDkSection& D = O.M.FindOrAdd(RM); const V3 t0 = c + z * (h + .06f), e0 = z * (.06f - oh * tn);
		for (int32 s = -1; s <= 1; s += 2)
		{
			const V3 E = c + y * (s * (hw + oh)) + e0, a = E - d * (hl + og), g = E + d * (hl + og), u = t0 + d * (hl + og), v = t0 - d * (hl + og), n = (y * (s * tn) + z).GetSafeNormal(); D.Quad(a, g, u, v, n, RC);
			if (Lod == 0) { CW.Quad(a, g, u, v, n, RC); D.Quad(a, g, u, v, -n, S(120, 110, 96)); FDkSection& T = O.M.FindOrAdd(EDkMat::Trim); T.Quad(a - z * .16f, g - z * .16f, g + z * .01f, a + z * .01f, y * s, S(110, 110, 110)); // gutter
				for (int32 e = -1; e <= 1; e += 2) { const V3 o = d * (e * (hl + og + .01f)); T.Quad(E + o - z * .17f, t0 + o - z * .17f, t0 + o + z * .02f, E + o + z * .02f, d * e, Fr); } }
			FDkSection& GW = O.M.FindOrAdd(WM); const V3 gc = c + d * (s * hl); const int32 i = GW.Vert(gc - y * hw, d * s, V2(-hw, 0), WC, y); GW.Vert(gc + y * hw, d * s, V2(hw, 0), WC, y); GW.Vert(gc + z * h, d * s, V2(0, h), WC, y); GW.Tri(i, i + 1, i + 2);
			if (Lod == 0 && win && !church && h > 2.2f) { FDkSection& G = O.M.FindOrAdd(EDkMat::Glass); const V3 q = gc + d * (s * .03f) + z * .7f; G.Quad(q - y * .55f, q + y * .55f, q + y * .55f + z * 1.1f, q - y * .55f + z * 1.1f, d * s, S(34, 42, 48)); O.M.FindOrAdd(EDkMat::Trim).Box(q + z * .55f, V3(.03f, .035f, .55f), A, Fr); }
		}
		if (ri == 0 && Lod < 2 && !church && Use != TEXT("shed") && Use != TEXT("barn") && R.FRand() < .7f) { const V3 q = c + d * (hl * R.FRandRange(-.6f, .6f)) + z * (h + .3f); O.M.FindOrAdd(EDkMat::Brick).Box(q, V3(.28f, .28f, .75f), A, S(130, 72, 54)); O.M.FindOrAdd(EDkMat::Concrete).Box(q + z * .79f, V3(.34f, .34f, .05f), A, S(140, 138, 134)); }
	}
	if (const FString Nm = Str(b, TEXT("name")); b->TryGetArrayField(TEXT("tower"), m) && m->Num() == 5 && !Nm.Contains(TEXT("mosch")) && !Nm.Contains(TEXT("mosk")) && !Nm.Contains(TEXT("meczet")) && !Nm.Contains(TEXT("camii")) && !Nm.Contains(TEXT("synagog")) && !Nm.Contains(TEXT("islam")) && !Nm.Contains(TEXT("muzu")))
	{
		const V3 c((*m)[0]->AsNumber(), (*m)[1]->AsNumber(), 0); const float h = (*m)[2]->AsNumber(), A = (*m)[3]->AsNumber(), t = zf + (*m)[4]->AsNumber(); FDkSection& W = O.M.FindOrAdd(WM); W.Box(c + V3(0, 0, (zb + t) / 2), V3(h, h, (t - zb) / 2), A, WC); if (Lod == 0) CW.Box(c + V3(0, 0, (zb + t) / 2), V3(h, h, (t - zb) / 2), A, WC);
		const V3 d(FMath::Cos(A), FMath::Sin(A), 0), y(-d.Y, d.X, 0), z(0, 0, 1); const float rh = h * 1.35f; const V3 e = c + z * t;
		if (ChAbroad())
		{ // stepped gables are Danish: elsewhere the tower ends in a point, slender in the north, lower in the south
			const uint32 k = GetTypeHash((int32)Num(b, TEXT("seed"))) % 10; const float H = h * (ChN > 5480000 ? 3.f + .3f * k : 1.6f + .25f * k), g = h + .25f; FDkSection& X = O.M.FindOrAdd(RM); const V3 P[4] = { e + d * g + y * g, e - d * g + y * g, e - d * g - y * g, e + d * g - y * g };
			for (int32 i = 0; i < 4; i++) X.Face(P[i], P[(i + 1) % 4], e + z * H, RC);
			for (int32 s = 0; s < 4; s++) { const V3 q = s & 1 ? y * (s > 1 ? -1.f : 1.f) : d * (s > 1 ? -1.f : 1.f); O.M.FindOrAdd(EDkMat::Glass).Box(e + q * h - z * 3.f, V3(s & 1 ? h * .2f : .03f, s & 1 ? .03f : h * .2f, 1.3f), A, S(26, 26, 28)); }
		}
		else for (int32 s = -1; s <= 1; s += 2)
		{
			O.M.FindOrAdd(RM).Quad(e + y * (s * h) - d * h, e + y * (s * h) + d * h, e + z * rh + d * h, e + z * rh - d * h, (y * (s * rh / h) + z).GetSafeNormal(), RC);
			const int32 st = 5; for (int32 i = 0; i < st; i++) { const float hw = h * (1 - (i + .0f) / st), z0 = t + rh * i / st; W.Box(V3(c.X, c.Y, z0 + rh / st / 2 + .15f) + d * (s * (h - .2f)), V3(.22f, hw, rh / st / 2 + .2f), A, WC); } // stepped gable (kamtakker)
			for (int32 k = -1; k <= 1; k += 2) O.M.FindOrAdd(EDkMat::Glass).Box(e + d * (s * h) + y * (k * h * .4f) - z * 3.f, V3(.03f, h * .16f, 1.2f), A, S(26, 26, 28)); // belfry openings
		}
	}
	if (Lod == 0 && flat && !open && Use != TEXT("shed")) for (int32 i = 0; i < Ring.Num(); i++) { const V3 p = Pt(Ring[i]), q = Pt(Ring[(i + 1) % Ring.Num()]); const V3 d = q - p; const float L = d.Size(); if (L > .1f) O.M.FindOrAdd(EDkMat::Metal).Box(V3((p.X + q.X) / 2, (p.Y + q.Y) / 2, top + .02f), V3(L / 2 + .05f, .14f, .035f), FMath::Atan2(d.Y, d.X), S(88, 90, 92)); }
}

// ------------------------------------------------------------------ lines and props
static void Lines(const FDkTile& T, int32 Lod, FDkBuilt& O)
{
	TArray<TPair<V3, V3>> Dk; for (const auto& v : T.Lin) if (const auto& l = v->AsObject(); Str(l, TEXT("k")) == TEXT("railbridge")) { const auto& p = l->GetArrayField(TEXT("p")); for (int32 i = 0; i + 1 < p.Num(); i++) Dk.Add({ Pt(p[i]), Pt(p[i + 1]) }); }
	auto Bed = [&](const V3& e) { for (const auto& k : Dk) { const V2 a(k.Key.X, k.Key.Y), d(k.Value.X - a.X, k.Value.Y - a.Y), q = V2(e.X, e.Y) - a; const float s = (q | d) / FMath::Max(.01f, d | d); if (s > -.02f && s < 1.02f && (q - d * s).Size() < 1.2f) return FMath::Lerp(k.Key.Z, k.Value.Z, FMath::Clamp(s, 0.f, 1.f)) + .06f; } return T.Height(e.X, e.Y); }; // the track lies on the bridge, not on the road under it
	TArray<V2> Lx; if (Lod == 0) for (const auto& v : T.Lin) if (const auto& l = v->AsObject(); Str(l, TEXT("k")) == TEXT("rail"))
	{ // level crossings: where the track runs over a road
		const auto& p = l->GetArrayField(TEXT("p")); for (int32 i = 0; i + 1 < p.Num(); i++) { const V3 a = Pt(p[i]), b = Pt(p[i + 1]); const int32 n = FMath::CeilToInt(V2(b.X - a.X, b.Y - a.Y).Size()); for (int32 q = 0; q < n; q++) { const V3 e = FMath::Lerp(a, b, float(q) / n); if (Bed(e) > T.Height(e.X, e.Y) + .5f) continue; const V2 m(e.X, e.Y); bool in = false; for (const FDkSurface& F : T.Surfaces) if (F.Layer < 2 && !in) for (int32 k = 0; k + 2 < F.I.Num() && !in; k += 3) { const V2 &A = F.V[F.I[k]], &B = F.V[F.I[k + 1]], &C = F.V[F.I[k + 2]]; const float x = (B - A) ^ (m - A), y = (C - B) ^ (m - B), z = (A - C) ^ (m - C); in = x >= 0 && y >= 0 && z >= 0 || x <= 0 && y <= 0 && z <= 0; } if (in) Lx.Add(m); } }
	}
	auto Lie = [&](const V3& e) { float d = 1e6f; for (const V2& x : Lx) d = FMath::Min(d, (x - V2(e.X, e.Y)).Size()); return Bed(e) + FMath::Lerp(.04f, .3f, FMath::Clamp((d - 1.5f) / 9, 0.f, 1.f)); };
	TArray<V2> Mouths; for (const auto& lv : T.Lin) if (const auto& l = lv->AsObject(); Str(l, TEXT("k")) == TEXT("portal")) { const V3 q = Pt(l->GetArrayField(TEXT("p"))[0]); Mouths.Add(V2(q.X, q.Y)); }
	for (const auto& lv : T.Lin)
	{
		const auto& l = lv->AsObject(); const FString K = Str(l, TEXT("k")); const auto& p = l->GetArrayField(TEXT("p")); float h = Num(l, TEXT("h"), 1.2);
		const bool bridge = K.EndsWith(TEXT("bridge")); TSet<int32> Bare; /* sides without a railing, build.py: bare */ if (const TArray<TSharedPtr<FJsonValue>>* bx = nullptr; (bridge || K == TEXT("tunnel")) && l->TryGetArrayField(TEXT("x"), bx)) for (const auto& v : *bx) Bare.Add(int32(v->AsNumber()));
		if (K == TEXT("pier") || K == TEXT("cable"))
		{ // what holds a long bridge up: a pier stands on the ground (or the bottom of the sea) with its top at the height given, a cable or beam goes from point to point
			const float w = Num(l, TEXT("w"), 1) / 2; const bool pier = K == TEXT("pier"); if (w < .1f && Lod > 0) continue; for (int32 i = 0; i + 1 < p.Num(); i++)
			{
				const V3 a = Pt(p[i]), b = Pt(p[i + 1]); V3 c[8]; if (pier) { const V3 d = V3(b.X - a.X, b.Y - a.Y, 0).GetSafeNormal(), n(-d.Y * w, d.X * w, 0); const float g = FMath::Min(T.Height(a.X, a.Y), T.Height(b.X, b.Y)) - 1.5f; const V3 q[4] = { a - n, b - n, b + n, a + n }; for (int32 k = 0; k < 4; k++) { c[k] = V3(q[k].X, q[k].Y, g); c[k + 4] = q[k]; } }
				else { const V3 d = (b - a).GetSafeNormal(); V3 n = V3::CrossProduct(V3(0, 0, 1), d); n = (n.Size() < .05f ? V3(1, 0, 0) : n.GetSafeNormal()) * w; const V3 u = V3::CrossProduct(d, n.GetSafeNormal()) * w; c[0] = a - n - u; c[1] = a + n - u; c[2] = a + n + u; c[3] = a - n + u; for (int32 k = 0; k < 4; k++) c[k + 4] = c[k] + (b - a); }
				const V3 m = [&] { V3 s(0, 0, 0); for (const V3& x : c) s += x / 8; return s; }(); static const int32 F[6][4] = { { 0, 1, 5, 4 }, { 1, 2, 6, 5 }, { 2, 3, 7, 6 }, { 3, 0, 4, 7 }, { 4, 5, 6, 7 }, { 0, 1, 2, 3 } }; FDkSection& M = O.M.FindOrAdd(w > .6f ? EDkMat::Concrete : EDkMat::Metal);
				for (const auto& f : F) { const V3 o = (c[f[0]] + c[f[1]] + c[f[2]] + c[f[3]]) / 4 - m; V3 n = V3::CrossProduct(c[f[1]] - c[f[0]], c[f[3]] - c[f[0]]).GetSafeNormal(); if ((n | o) < 0) n = -n; M.Quad(c[f[0]], c[f[1]], c[f[2]], c[f[3]], n, w > .6f ? S(168, 167, 162) : S(150, 154, 156)); if (w > .6f) O.Collision.Quad(c[f[0]], c[f[1]], c[f[2]], c[f[3]], n, FColor::White); }
			}
			continue;
		}
		if (K == TEXT("tunnel") || K == TEXT("portal"))
		{ // a tube of concrete with a road in it, and the wall around its mouth
			if (Lod > (K == TEXT("portal") ? 1 : 0)) continue; const float w = Num(l, TEXT("w"), 8) / 2 + .7f, H = 5.4f; const int32 nl = FMath::Max(1, (int32)Num(l, TEXT("n"), 1)), lk = (int32)Num(l, TEXT("c"), 0) & 3; const FColor Li[4] = { S(196, 194, 186), S(150, 152, 150), S(206, 190, 152), S(176, 160, 142) }; /* the lining differs from tunnel to tunnel (cases.py) */ auto Q = [&](EDkMat M, const V3& a, const V3& b, const V3& c, const V3& d, const V3& n, const FColor& C, bool bSolid = true) { O.M.FindOrAdd(M).Quad(a, b, c, d, n, C); if (bSolid) O.Collision.Quad(a, b, c, d, n, FColor::White); };
			for (int32 i = 0; i + 1 < p.Num(); i++)
			{
				V3 a = Pt(p[i]) + V3(0, 0, .04f), b = Pt(p[i + 1]) + V3(0, 0, .04f); const V3 z(0, 0, 1), d = V3(b.X - a.X, b.Y - a.Y, 0).GetSafeNormal(), n(-d.Y, d.X, 0); const float L0 = V2(b.X - a.X, b.Y - a.Y).Size(); if (L0 < .05f) continue;
				if (K == TEXT("portal")) { const V3 lo = z * -2.f, hi = z * (H + 2.2f), e = z * H; const TArray<TSharedPtr<FJsonValue>>* wa = nullptr; l->TryGetArrayField(TEXT("a"), wa); const float Wr = w + (wa ? (*wa)[0]->AsNumber() : 5), Wl = w + (wa ? (*wa)[1]->AsNumber() : 5); const V3 g = n * FMath::Min(Wl, w + 3) - z * .03f, k = n * -FMath::Min(Wr, w + 3) - z * .03f; /* not into the lane of a tube beside it, which may lie lower */ { const V3 in = d * -9 - z * 1.1f; Q(EDkMat::Asphalt, a + k + d * 3, a + g + d * 3, a + g, a + k, z, S(70, 70, 72)); Q(EDkMat::Asphalt, a + k, a + g, a + g + in, a + k + in, z, S(70, 70, 72)); } /* floor, where the ground has a hole; inside it sinks below the floor of the tube, which may go down */ for (int32 s = -1; s <= 1; s += 2) { const float W = s < 0 ? Wr : Wl; if (W < w + .1f) continue; Q(EDkMat::Concrete, a + n * (s * w) + lo, a + n * (s * W) + lo, a + n * (s * W) + hi, a + n * (s * w) + hi, d, S(158, 156, 150)); Q(EDkMat::Concrete, a + n * (s * w) + lo - d * .5f, a + n * (s * W) + lo - d * .5f, a + n * (s * W) + hi - d * .5f, a + n * (s * w) + hi - d * .5f, -d, S(158, 156, 150)); } Q(EDkMat::Concrete, a - n * w + e, a + n * w + e, a + n * w + hi, a - n * w + hi, d, S(158, 156, 150)); Q(EDkMat::Concrete, a - n * Wr + hi, a + n * Wl + hi, a + n * Wl + hi - d * .5f, a - n * Wr + hi - d * .5f, z, S(158, 156, 150)); continue; }
				// pieces share their corners in a bend, or daylight shines in through a wedge; where another street takes over, they overlap a little instead
				auto Corner = [&](int32 e, int32 st) -> V3 { const V3 o = Pt(p[e]); for (int32 k = e + st; k >= 0 && k < p.Num(); k += st) { const V3 q = (Pt(p[k]) - o) * float(st); if (V2(q.X, q.Y).Size() < .05f) continue; const V3 f = V3(q.X, q.Y, 0).GetSafeNormal(), m = (V3(-f.Y, f.X, 0) + n).GetSafeNormal(); return m / FMath::Max(.6f, m | n); } return V3::ZeroVector; };
				V3 na = Corner(i, -1), nb = Corner(i + 1, 1); const V3 run = (b - a) * FMath::Min(.5f, .25f / L0); auto Mouth = [&](const V3& e) { for (const V2& x : Mouths) if ((x - V2(e.X, e.Y)).Size() < .6f) return true; return false; }; if (na.IsZero()) { na = n; if (!Mouth(a)) a -= run; } if (nb.IsZero()) { nb = n; if (!Mouth(b)) b += run; }
				Q(EDkMat::Asphalt, a - na * w, b - nb * w, b + nb * w, a + na * w, z, S(70, 70, 72)); Q(EDkMat::Concrete, a - na * w + z * H, b - nb * w + z * H, b + nb * w + z * H, a + na * w + z * H, -z, S(120, 120, 118));
				for (int32 s = -1; s <= 1; s += 2) { if (Bare.Contains(2 * i + (s > 0))) continue; /* here another tube joins this one */ const V3 e = na * (s * w), e2 = nb * (s * w); Q(EDkMat::Concrete, a + e - z * .3f, b + e2 - z * .3f, b + e2 + z * (H + .1f), a + e + z * (H + .1f), n * -s, Li[lk]); const V3 up = z * .02f; const float m0 = s * (w - 1) - .1f, m1 = m0 + .2f; Q(EDkMat::Marking, a + na * m0 + up, b + nb * m0 + up, b + nb * m1 + up, a + na * m1 + up, z, S(214, 212, 204), false); const V3 g = n * (s * w * .45f) + z * (H - .05f), hw = n * .14f; for (float q = 0; q + 3 < L0; q += 6) { const V3 u = FMath::Lerp(a, b, q / L0), v = FMath::Lerp(a, b, (q + 3) / L0); Q(EDkMat::Marking, u + g - hw, v + g - hw, v + g + hw, u + g + hw, -z, FColor::White, false); } }
				for (int32 k = 1; k < nl; k++) if (i % 2 == 0) { const V3 m = n * ((k - nl * .5f) * (2 * w - 2) / nl) + z * .02f, t = n * .06f; Q(EDkMat::Marking, a + m - t, b + m - t, b + m + t, a + m + t, z, S(214, 212, 204), false); }
			}
			continue;
		}
		if (Lod == 2 && !bridge) continue; if (Lod == 1 && (K == TEXT("rail") || K == TEXT("fence"))) continue; if (K == TEXT("powerline")) continue;
		for (int32 i = 0; i + 1 < p.Num(); i++)
		{
			V3 a = Pt(p[i]), b = Pt(p[i + 1]); const float L0 = V2(b.X - a.X, b.Y - a.Y).Size(); if (L0 < .05f) continue; const V3 d((b.X - a.X) / L0, (b.Y - a.Y) / L0, 0), n(-d.Y, d.X, 0), z(0, 0, 1); const float A = FMath::Atan2(d.Y, d.X);
			if (bridge)
			{
				const float w = Num(l, TEXT("w"), 6) / 2 + .5f; const uint32 Ly = (uint32)Num(l, TEXT("l")); a.Z += .06f; b.Z += .06f;
				if (K == TEXT("bridge")) for (int32 en = 0; en < 2; en++) if (en ? i + 2 == p.Num() : i == 0)
				{ // the ground at the end of a deck is often dug away for the road below: carry the deck on until it meets the ground again
					const V3 e = en ? b : a, o = d * (en ? 1.f : -1.f); const float hw = Num(l, TEXT("w"), 6) / 2 + .5f; float s = 0; bool met = false; auto G = [&](const V3& c) { return T.Height(c.X, c.Y) + .05f; }; for (; s <= 18; s += .5f) { const V3 q = e + o * s; if (G(q) > e.Z - .14f && G(q - n * hw) > e.Z - .6f && G(q + n * hw) > e.Z - .6f) { met = true; break; } }
					if (!met || s < .4f) continue; V3 f = e + o * (s + .3f), fl = f - n * hw, fr = f + n * hw; f.Z = FMath::Min(e.Z, G(f)); fl.Z = FMath::Min(e.Z, G(fl)); fr.Z = FMath::Min(e.Z, G(fr)); const V3 t = z * .5f, el = e - n * hw, er = e + n * hw; const uint32 Lq = (uint32)Num(l, TEXT("l")); for (FDkSection* Sc : { &O.M.FindOrAdd(LayerMat(Lq)), &O.Collision }) { Sc->Quad(el, fl, f, e, z, LayerCol(Lq)); Sc->Quad(e, f, fr, er, z, LayerCol(Lq)); } FDkSection& C = O.M.FindOrAdd(EDkMat::Concrete); C.Quad(el - t, fl - t, fr - t, er - t, -z, S(140, 138, 132)); C.Quad(el - t, fl - t, fl, el, -n, S(150, 148, 142)); C.Quad(er - t, fr - t, fr, er, n, S(150, 148, 142));
				}
				if (DkSwing::At(T.X * 500. + (a.X + b.X) / 2, T.Y * 500. + (a.Y + b.Y) / 2) >= 0) continue; // it turns: ADkShips makes it
				const V3 up = V3::CrossProduct(b - a, n).GetSafeNormal() * 1.f; const V3 u = up.Z < 0 ? -up : up;
				O.M.FindOrAdd(LayerMat(Ly)).Quad(a - n * w, b - n * w, b + n * w, a + n * w, u, LayerCol(Ly)); O.Collision.Quad(a - n * w, b - n * w, b + n * w, a + n * w, u, FColor::White);
				if (const int32 nl = (int32)Num(l, TEXT("n"), 0); nl > 0 && Lod < 2) { FDkSection& Mk = O.M.FindOrAdd(EDkMat::Marking); const float in = w - .8f, la = (2 * w - 1.8f) / nl; for (int32 k = 0; k <= nl; k++) { const bool edge = k == 0 || k == nl; if (!edge && i % 3) continue; const float o = edge ? (k ? in : -in) : (k - nl * .5f) * la, hw = edge ? .12f : .06f; const V3 q = n * o + z * .025f, t2 = n * hw; Mk.Quad(a + q - t2, b + q - t2, b + q + t2, a + q + t2, u, S(214, 212, 204)); } }
				FDkSection& C = O.M.FindOrAdd(EDkMat::Concrete); const V3 t = z * .8f;
				C.Quad(a - n * w - t, b - n * w - t, b + n * w - t, a + n * w - t, -z, S(140, 138, 132));
				for (int32 s = -1; s <= 1; s += 2) { const V3 e = n * (s * w); if (Bare.Contains(2 * i + (s > 0))) { C.Quad(a + e - t, b + e - t, b + e, a + e, n * s, S(150, 148, 142)); continue; } C.Quad(a + e - t, b + e - t, b + e + z * .15f, a + e + z * .15f, n * s, S(150, 148, 142)); if (Lod < 2) { FDkSection& M = O.M.FindOrAdd(EDkMat::Metal); const V3 r = e + z * 1.05f; for (int32 f = -1; f <= 1; f += 2) M.Quad(a + r - z * .04f, b + r - z * .04f, b + r + z * .04f, a + r + z * .04f, n * f, S(110, 114, 116)); for (float q = 0; q < L0; q += 1.5f) M.Box(FMath::Lerp(a, b, q / L0) + e + z * .5f, V3(.03f, .03f, .55f), A, S(110, 114, 116)); O.Collision.Quad(a + e, b + e, b + r, a + r, n * -s, FColor::White); } }
				continue;
			}
			if (K == TEXT("rail"))
			{
				FDkSection& M = O.M.FindOrAdd(EDkMat::Metal); FDkSection& C = O.M.FindOrAdd(EDkMat::Concrete); const int32 k = FMath::Max(1, FMath::CeilToInt(L0 / (Lx.Num() ? 2 : 6)));
				for (int32 q = 0; q < k; q++) { V3 e = FMath::Lerp(a, b, (float)q / k), f = FMath::Lerp(a, b, (float)(q + 1) / k); e.Z = Lie(e); f.Z = Lie(f); for (int32 s = -1; s <= 1; s += 2) { const V3 o = n * (s * .7175f), g = n * .035f; M.Quad(e + o - g, f + o - g, f + o + g, e + o + g, z, S(150, 146, 140)); for (int32 j = -1; j <= 1; j += 2) M.Quad(e + o + g * j, f + o + g * j, f + o + g * j - z * .14f, e + o + g * j - z * .14f, n * j, S(96, 66, 48)); } }
				for (float q = 0; q < L0; q += .6f) { V3 e = FMath::Lerp(a, b, q / L0); e.Z = Lie(e) - .11f; if (e.Z < Bed(e) + .1f) continue; C.Box(e, V3(.13f, 1.25f, .05f), A, S(136, 132, 124)); } continue;
			}
			const bool hedge = K == TEXT("hedge"), soft = Lod == 0 && (hedge || K == TEXT("fence")); /* gives way to a car: ADkWorld::Plough */ const int32 k = FMath::Max(1, FMath::CeilToInt(L0 / (soft ? 2 : 3))); const float w = hedge ? .36f : K == TEXT("fence") ? .03f : .14f; if (soft && !O.Soft.Num()) O.Soft.SetNum(2 * FDkBuilt::Cells * FDkBuilt::Cells); FDkSection& M0 = O.M.FindOrAdd(hedge ? EDkMat::Hedge : K == TEXT("fence") ? EDkMat::Wood : K == TEXT("guard_rail") ? EDkMat::Metal : EDkMat::Brick);
			const uint32 hs = GetTypeHash(p[0]->AsArray()[0]->AsNumber()); const FColor c = hedge ? S(62, 82, 38, .8f + (hs % 40) / 100.f) : K == TEXT("fence") ? (hs % 3 ? S(110, 88, 66) : S(60, 56, 52)) : K == TEXT("guard_rail") ? S(150, 152, 152) : S(140, 80, 60);
			for (int32 q = 0; q < k; q++)
			{
				V3 e = FMath::Lerp(a, b, (float)q / k), f = FMath::Lerp(a, b, (float)(q + 1) / k); e.Z = T.Height(e.X, e.Y) - .1f; f.Z = T.Height(f.X, f.Y) - .1f; const float he = h + .1f + (hedge ? .06f * FMath::Sin(e.X * 2.1f + e.Y * 1.7f) : 0), hf = h + .1f + (hedge ? .06f * FMath::Sin(f.X * 2.1f + f.Y * 1.7f) : 0); const float tw = hedge ? w * .8f : w;
				const V3 md = (e + f) / 2; auto Ce = [](float x) { return FMath::Clamp(int32(x / 500 * FDkBuilt::Cells), 0, FDkBuilt::Cells - 1); }; const int32 cell = (hedge ? 0 : FDkBuilt::Cells * FDkBuilt::Cells) + Ce(md.Y) * FDkBuilt::Cells + Ce(md.X); FDkSection& M = soft ? O.Soft[cell] : M0; const int32 v0 = M.P.Num();
				if (K == TEXT("guard_rail"))
				{ // two folded bands of steel on posts; a car meets it as a wall
					static const float Pz[5] = { .44f, .52f, .60f, .68f, .76f }, Pn[5] = { .10f, .17f, .11f, .17f, .10f }; const float up = h - .75f + .1f; FDkSection& G = O.M.FindOrAdd(EDkMat::Trim);
					for (int32 s = -1; s <= 1; s += 2) { if (Lod > 0) G.Quad(e + n * (s * .14f) + z * (Pz[0] + up), f + n * (s * .14f) + z * (Pz[0] + up), f + n * (s * .14f) + z * (Pz[4] + up), e + n * (s * .14f) + z * (Pz[4] + up), n * s, S(176, 180, 182)); else for (int32 j = 0; j < 4; j++) { const V3 r = (n * (s * .08f) + z * (Pn[j] > Pn[j + 1] ? .06f : -.06f)).GetSafeNormal(); G.Quad(e + n * (s * Pn[j]) + z * (Pz[j] + up), f + n * (s * Pn[j]) + z * (Pz[j] + up), f + n * (s * Pn[j + 1]) + z * (Pz[j + 1] + up), e + n * (s * Pn[j + 1]) + z * (Pz[j + 1] + up), r, S(176, 180, 182)); O.Collision.Quad(e + n * (s * w), f + n * (s * w), f + n * (s * w) + z * hf, e + n * (s * w) + z * he, n * s, c); } }
					if (Lod == 0) G.Box(e + z * (.38f + up / 2), V3(.05f, .08f, .38f + up / 2), A, S(150, 154, 156)); continue;
				}
				const V2 o(q * L0 / k, 0); for (int32 s = -1; s <= 1; s += 2) M.Quad(e + n * (s * w), f + n * (s * w), f + n * (s * tw) + z * hf, e + n * (s * tw) + z * he, n * s, c, o); M.Quad(e - n * tw + z * he, f - n * tw + z * hf, f + n * tw + z * hf, e + n * tw + z * he, z, c, o);
				if (soft || (q == 0 && i == 0)) M.Quad(e - n * w, e + n * w, e + n * tw + z * he, e - n * tw + z * he, -d, c); if (soft || (q == k - 1 && i == p.Num() - 2)) M.Quad(f - n * w, f + n * w, f + n * tw + z * hf, f - n * tw + z * hf, d, c);
				if (soft) { FDkSoft& Q = O.Softs.AddDefaulted_GetRef(); Q.A = V3(e.X * 100, -e.Y * 100, e.Z * 100); Q.B = V3(f.X * 100, -f.Y * 100, f.Z * 100); Q.H = (he + hf) * 50; Q.Cell = cell; Q.V0 = v0; Q.V1 = M.P.Num(); Q.bFence = !hedge; }
				else if (Lod == 0) for (int32 s = -1; s <= 1; s += 2) O.Collision.Quad(e + n * (s * w), f + n * (s * w), f + n * (s * w) + z * hf, e + n * (s * w) + z * he, n * s, c);
			}
		}
	}
}
FVector DkPostSize(FName K)
{ // what gives way to a car: thickness (cm), height (cm), what it takes from the car (kg)
	if (K.ToString().StartsWith(TEXT("flagpole_"))) K = TEXT("flagpole"); static const TMap<FName, FVector> M = { { TEXT("lamp"), FVector(14, 600, 25) }, { TEXT("traffic_signals"), FVector(14, 330, 25) }, { TEXT("flagpole"), FVector(11, 900, 12) }, { TEXT("bollard"), FVector(14, 95, 9) }, { TEXT("sign_post"), FVector(9, 300, 12) }, { TEXT("give_way"), FVector(6, 290, 5) }, { TEXT("stop"), FVector(6, 290, 5) }, { TEXT("bus_stop"), FVector(7, 280, 8) }, { TEXT("post_box"), FVector(42, 140, 15) }, { TEXT("waste_basket"), FVector(46, 85, 6) }, { TEXT("bench"), FVector(60, 90, 18) } }; const FVector* V = M.Find(K); return V ? *V : FVector::ZeroVector;
}
static void Props(const FDkTile& T, int32 Lod, FDkBuilt& O, const TSet<int32>* Cut)
{
	auto Put = [&](const FString& K, float x, float y, float yaw, float s, float r = 0) { if (Cut && K[0] == TEXT('t') && Cut->Contains(1000 + FMath::FloorToInt(x) + 500 * FMath::FloorToInt(y))) return; /* somebody has dug it up */ const float z = T.Height(x, y); O.Inst.FindOrAdd(FName(*K)).Add({ V3(x * 100, -y * 100, z * 100), -FMath::RadiansToDegrees(yaw), s }); if (Lod == 0 && r > 0 && DkPostSize(FName(*K)).IsZero()) /* those that give way are kept apart, see ADkWorld::Stakes */ O.Collision.Box(V3(x, y, z + 1.5f), V3(r, r, 1.6f), yaw, FColor::White); };
	FString Land; for (const auto& pv : T.Prp)
	{
		const auto& p = pv->AsObject(); const FString K = Str(p, TEXT("k")); const float x = Num(p, TEXT("x")), y = Num(p, TEXT("y")), a = Num(p, TEXT("a")), s = Num(p, TEXT("s"), 1), hg = Num(p, TEXT("hgt")); const uint32 h = GetTypeHash(FIntPoint(x * 10, y * 10));
		if (K == TEXT("tree")) { if (DkPark::Cleared(T.X * 500. + x, T.Y * 500. + y)) continue; const FString sp = Str(p, TEXT("sp")); const FString N = sp == TEXT("conifer") ? TEXT("tree_conifer") : sp == TEXT("fruit") ? TEXT("tree_fruit") : FString::Printf(TEXT("tree_broad%d"), h % 3); if (Lod < 2 || h % 2) Put(N, x, y, (h % 628) / 100.f, hg > 2 ? hg / 9 : sp == TEXT("fruit") ? s * 2 : s, .16f); }
		else if (Lod == 0 && (K == TEXT("lamp") || K == TEXT("give_way") || K == TEXT("stop") || K == TEXT("traffic_signals") || K == TEXT("bench") || K == TEXT("bus_stop") || K == TEXT("bollard") || K == TEXT("post_box") || K == TEXT("waste_basket"))) Put(K, x, y, a, 1, K == TEXT("lamp") || K == TEXT("traffic_signals") ? .08f : K == TEXT("bollard") ? .08f : 0);
		else if (Lod == 1 && K == TEXT("lamp")) Put(K, x, y, a, 1);
		else if (K == TEXT("flagpole") && Lod < 2)
		{ // the flag of the country; the poles in gardens are a guess that only fits the north
			if (Land.IsEmpty()) { Land = DkGeo::Land(FVector2D(T.X * 500. + 250, T.Y * 500. + 250)); if (Land.IsEmpty()) Land = TEXT("dk"); } const bool north = Land == TEXT("dk") || Land == TEXT("se") || Land == TEXT("no") || Land == TEXT("fi") || Land == TEXT("fo") || Land == TEXT("is"); if (!north && Str(p, TEXT("src")) == TEXT("inferred") && h % 12) continue;
			Put(Land == TEXT("dk") ? K : K + TEXT("_") + Land, x, y, a, hg > 3 ? hg / 9 : 1, .06f);
		} else if (K == TEXT("pylon")) Put(K, x, y, a, 1, 1.5f); else if (K == TEXT("mast") || K == TEXT("chimney") || K == TEXT("water_tower") || K == TEXT("tower"))
		{ // more than half of all masts carry lamps: where nothing is said, it is one of those
			const FString ty = Str(p, TEXT("ty")); const bool lamp = ty == TEXT("lighting") || K == TEXT("mast") && ty.IsEmpty() && hg < 20; if (K == TEXT("water_tower")) Put(K, x, y, a, hg > 8 ? hg / 30 : 1, 2.6f); else if (K == TEXT("chimney") || ty == TEXT("bell_tower")) Put(TEXT("chimney"), x, y, a, hg > 3 ? hg / 25 : K == TEXT("chimney") ? .8f : .3f, .8f); else if (lamp) { if (Lod < 2) Put(TEXT("mast_lamp"), x, y, (h % 628) / 100.f, hg > 3 ? hg / 16 : .8f + (h % 5) * .1f, .15f); } else Put(TEXT("mast_lattice"), x, y, (h % 628) / 100.f, hg > 3 ? hg / 36 : ty == TEXT("observation") ? .5f : .8f + (h % 7) * .07f, .6f);
		}
	}
	if (Lod < 2) for (const auto& S : FDkSignStore::At(FIntPoint(T.X, T.Y))) if (V2 m; S->Spot(T, m)) { V2 L[2]; S->Legs(m, L); const V3 z = S->Size(); float top = 0; for (const V2& p : L) top = FMath::Max(top, T.Height(p.X, p.Y)); for (const V2& p : L) Put(TEXT("sign_post"), p.X, p.Y, FMath::DegreesToRadians(S->Dir), (top + z.Z + z.Y - .05f - T.Height(p.X, p.Y)) / 3); }
	const float st = Lod == 0 ? 6.f : 9.f; // forests are scattered deterministically from the ground class
	if (Lod < 2) for (float y = 0; y < 500; y += st) for (float x = 0; x < 500; x += st)
	{
		const uint32 h = HashCombine(GetTypeHash(FIntPoint(T.X, T.Y)), GetTypeHash(FIntPoint(x, y))); const float px = FMath::Min(499.f, x + (h % 100) / 100.f * st), py = FMath::Min(499.f, y + (h / 100 % 100) / 100.f * st); const uint8 c = T.Class(px, py); if ((c == 3 || c == 12) && DkPark::Cleared(T.X * 500. + px, T.Y * 500. + py)) continue;
		if (c == 3 || c == 12) { bool road = false; for (int32 k = 0; k < 8 && !road; k++) road = T.Class(px + 1.8f * FMath::Cos(k * PI / 4), py + 1.8f * FMath::Sin(k * PI / 4)) >= 128; if (road) continue; } // no trunk in the roadway: 128 marks what is paved
		if (c == 3) { const FString N = h / 7 % 9 == 0 ? TEXT("tree_conifer") : FString::Printf(TEXT("tree_broad%d"), h / 11 % 3); Put(N, px, py, (h % 628) / 100.f, 1.15f + (h / 13 % 70) / 100.f, .18f); } else if (c == 12 && h % 2) Put(TEXT("tree_fruit"), px, py, (h % 628) / 100.f, .8f + (h / 13 % 60) / 100.f);
	}
	else
	{
		FDkSection& D = O.M.FindOrAdd(EDkMat::Canopy); const int32 q = 5; // distant forest as a canopy shell
		auto F = [&](int32 i, int32 j) { return i >= 0 && j >= 0 && i < 50 && j < 50 && T.C[(j * q + 2) * T.N + i * q + 2] == 3; }; auto Z = [&](int32 i, int32 j) { const uint32 h = HashCombine(GetTypeHash(T.X * 50 + i), GetTypeHash(T.Y * 50 + j)); return T.Height(i * 10.f, j * 10.f) + 10.5f + (h % 50) / 10.f; };
		for (int32 j = 0; j < 50; j++) for (int32 i = 0; i < 50; i++) if (F(i, j))
		{
			const float x = i * 10.f, y = j * 10.f; const V3 a(x, y, Z(i, j)), b(x + 10, y, Z(i + 1, j)), c(x + 10, y + 10, Z(i + 1, j + 1)), d(x, y + 10, Z(i, j + 1)), g(0, 0, -15); const FColor cc = S(66, 82, 42); D.Face(a, b, c, cc); D.Face(a, c, d, cc); const FColor e = S(52, 62, 36);
			if (!F(i, j - 1)) D.Quad(a, b, b + g, a + g, V3(0, -1, 0), e); if (!F(i, j + 1)) D.Quad(d, c, c + g, d + g, V3(0, 1, 0), e); if (!F(i - 1, j)) D.Quad(a, d, d + g, a + g, V3(-1, 0, 0), e); if (!F(i + 1, j)) D.Quad(b, c, c + g, b + g, V3(1, 0, 0), e);
		}
	}
}

int32 DkHitBuilding(const FDkTile& T, const V2& a, const V2& b, float& T01)
{
	int32 best = -1; T01 = 1; const V2 d = b - a; for (int32 i = 0; i < T.Bld.Num(); i++)
	{
		const auto o = T.Bld[i]->AsObject(); bool open = false; o->TryGetBoolField(TEXT("open"), open); if (open || o->HasField(TEXT("own")) || o->HasField(TEXT("mesh")) || FDkAquaStore::Gone(o)) continue; /* shapes of their own do not break */ const auto& r = o->GetArrayField(TEXT("ring")); if (r.Num() < 3) continue; const V3 f = Pt(r[0]); if (FMath::Abs(f.X - a.X) + FMath::Abs(f.Y - a.Y) > 260) continue;
		for (int32 k = 0; k < r.Num(); k++) { const V3 p = Pt(r[k]), q = Pt(r[(k + 1) % r.Num()]); const V2 e(q.X - p.X, q.Y - p.Y), w(p.X - a.X, p.Y - a.Y); const float x = d.X * e.Y - d.Y * e.X; if (FMath::Abs(x) < 1e-6f) continue; const float t = (w.X * e.Y - w.Y * e.X) / x, s = (w.X * d.Y - w.Y * d.X) / x; if (t >= 0 && t < T01 && s >= 0 && s <= 1) { T01 = t; best = i; } }
	}
	return best;
}
bool DkBuildHouse(const FDkTile& T, int32 Index, FDkHouse& H)
{
	if (!T.Bld.IsValidIndex(Index)) return false; const auto b = T.Bld[Index]->AsObject(); const auto& Ring = b->GetArrayField(TEXT("ring")); float per = 0; for (int32 i = 0; i < Ring.Num(); i++) { const V3 p = Pt(Ring[i]); H.Ring.Add(V2(p.X, p.Y)); per += (Pt(Ring[(i + 1) % Ring.Num()]) - p).Size(); }
	const FString Use = Str(b, TEXT("use")); FRandomStream R((int32)Num(b, TEXT("seed"))); WallStyle(Str(b, TEXT("wall")), R, H.Wall, H.WallCol, Use == TEXT("town") || Seen(b), Seen(b)); ChAt(T); if (Use == TEXT("church")) { EDkMat m; FColor c; ChurchStyle(b, H.Wall, H.WallCol, m, c); } const float zf = Num(b, TEXT("z")) + .28f; H.Eave = Num(b, TEXT("z")) + (Use == TEXT("shed") || Use == TEXT("barn") || Use == TEXT("hall") ? .05f : .28f) + Num(b, TEXT("eave"), 3);
	const float area = per * (H.Eave - zf); const float sub = area < 900 ? .24f : area < 2500 ? .34f : .5f; FDkBuilt O; O.M.Reserve(64); for (EDkMat m : { H.Wall, EDkMat::Glass, EDkMat::Trim }) O.M.FindOrAdd(m).Sub = sub; Building(b, 0, O);
	// inner leaf: a copy of every outer wall piece, moved inwards and turned round
	H.Floor = -1e9f; V2 lo(1e9f, 1e9f), hi(-1e9f, -1e9f); for (const V2& p : H.Ring) { H.Floor = FMath::Max(H.Floor, T.Height(p.X, p.Y)); lo = V2::Min(lo, p); hi = V2::Max(hi, p); } H.Floor += .05f; H.Low = H.Floor; for (const V2& p : H.Ring) H.Low = FMath::Min(H.Low, T.Height(p.X, p.Y)); const bool cellar = H.Floor - H.Low > .5f; // on a slope there is a room under the floor
	const FDkSection& W = O.M[H.Wall]; FDkSection In; const FColor ic = Use == TEXT("shed") || Use == TEXT("barn") ? H.WallCol : S(226, 220, 206); const float L = FDkHouse::Leaf * 100; struct FEdge { V2 p, d, n; float l; }; TArray<FEdge> E; for (int32 i = 0; i < H.Ring.Num(); i++) { const V2 p = H.Ring[i], q = H.Ring[(i + 1) % H.Ring.Num()]; const float l = (q - p).Size(); if (l > .05f) { const V2 d = (q - p) / l; E.Add({ p, d, V2(d.Y, -d.X), l }); } }
	for (int32 k = 0; k + 2 < W.I.Num(); k += 3)
	{
		const V3 c = (W.P[W.I[k]] + W.P[W.I[k + 1]] + W.P[W.I[k + 2]]) / 300; const V2 m(c.X, -c.Y); const V3 n(W.N[W.I[k]].X, -W.N[W.I[k]].Y, W.N[W.I[k]].Z); if (c.Z < (cellar ? H.Low - .5f : H.Floor - .05f) || c.Z > H.Eave) continue;
		const FEdge* F = E.FindByPredicate([&](const FEdge& e) { const V2 v = m - e.p; const float s = V2::DotProduct(v, e.d); return FMath::Abs(V2::DotProduct(v, e.n)) < .02f && s > 0 && s < e.l && n.X * e.n.X + n.Y * e.n.Y > .98f; }); if (!F) continue; const int32 a = In.P.Num();
		for (int32 j : { 0, 2, 1 }) { const int32 v = W.I[k + j]; In.P.Add(W.P[v] - W.N[v] * L); In.N.Add(-W.N[v]); In.T.Add(W.T[v]); In.UV.Add(W.UV[v]); In.UV1.Add(V2(0, 0)); In.C.Add(ic); } In.I.Append({ a, a + 1, a + 2 });
	}
	O.M.FindOrAdd(EDkMat::Plaster); if (H.Wall != EDkMat::Plaster) O.M[EDkMat::Plaster].Append(In); else { O.M.FindOrAdd(EDkMat::Concrete).Append(In); } // separate material, so that outer and inner wall can be told apart
	// floor and ceiling from the triangulated outline
	const TArray<TSharedPtr<FJsonValue>>* m; if (!b->TryGetArrayField(TEXT("cap"), m)) b->TryGetArrayField(TEXT("skirt"), m) ; if (b->HasField(TEXT("cap")))
	{
		const auto& v = (*m)[0]->AsArray(); const auto& ix = (*m)[1]->AsArray(); const int32 fl = FMath::Clamp((int32)Num(b, TEXT("fl"), 1), 1, 20); const float fh = fl > 1 ? (H.Eave - zf - .2f) / fl : H.Eave - zf; FDkSection& Fl = O.M.FindOrAdd(EDkMat::Wood); FDkSection& Ce = O.M.FindOrAdd(H.Wall != EDkMat::Plaster ? EDkMat::Plaster : EDkMat::Concrete);
		for (int32 k = 0; k + 2 < ix.Num(); k += 3) { V3 q[3]; for (int32 j = 0; j < 3; j++) { q[j] = Pt(v[(int32)ix[k + j]->AsNumber()]); q[j].Z = H.Floor; } Fl.Face(q[0], q[1], q[2], S(156, 122, 84)); const int32 i = Ce.P.Num(); for (int32 j = 0; j < 3; j++) Ce.Vert(V3(q[j].X, q[j].Y, FMath::Min(zf + fh, H.Eave) - .03f), V3(0, 0, -1), V2(q[j].X, q[j].Y), S(232, 230, 224)); Ce.Tri(i, i + 1, i + 2); if (cellar) { const int32 u = Ce.P.Num(); for (int32 j = 0; j < 3; j++) Ce.Vert(V3(q[j].X, q[j].Y, H.Floor - .16f), V3(0, 0, -1), V2(q[j].X, q[j].Y), S(168, 164, 156)); Ce.Tri(u, u + 1, u + 2); } }
		H.bInside = true;
	}
	// furniture along the inside of the walls and in the middle of the rooms
	auto Inside = [&](const V2& p, float r) { bool in = false; for (int32 i = 0, j = H.Ring.Num() - 1; i < H.Ring.Num(); j = i++) { const V2 a = H.Ring[i], c = H.Ring[j]; if ((a.Y > p.Y) != (c.Y > p.Y) && p.X < (c.X - a.X) * (p.Y - a.Y) / (c.Y - a.Y) + a.X) in = !in; } if (!in) return false; for (const FEdge& e : E) { const V2 v = p - e.p; const float s = FMath::Clamp(V2::DotProduct(v, e.d), 0.f, e.l); if ((v - e.d * s).Size() < r) return false; } return true; };
	if (H.bInside && Use != TEXT("tank") && Use != TEXT("church"))
	{
		const bool shed = Use == TEXT("shed") || Use == TEXT("barn") || Use == TEXT("hall"); TArray<V2> Used; auto Put = [&](FName K, const V2& p, float yaw, float r) { if (H.Items.Num() >= 60) return; if (!Inside(p, r * .55f + FDkHouse::Leaf)) return; for (const V2& u : Used) if ((u - p).Size() < r + .8f) return; Used.Add(p); H.Items.Add({ K, V3(p.X, p.Y, H.Floor), yaw }); };
		static const FName Mid[] = { TEXT("table"), TEXT("coffee"), TEXT("table"), TEXT("bed") }, Side[] = { TEXT("shelf"), TEXT("sofa"), TEXT("cupboard"), TEXT("shelf"), TEXT("tv") }; int32 q = R.RandRange(0, 4), w = R.RandRange(0, 3);
		for (const FEdge& e : E) for (float s = 1.4f; s < e.l - .9f; s += 2.6f) Put(shed ? FName(TEXT("crate")) : Side[q++ % 5], e.p + e.d * s - e.n * (FDkHouse::Leaf + .42f), FMath::Atan2(e.d.Y, e.d.X), .75f);
		for (float y = lo.Y + 1.6f; y < hi.Y; y += 3.1f) for (float x = lo.X + 1.6f; x < hi.X; x += 3.1f) Put(shed ? FName(TEXT("crate")) : Mid[w++ % 4], V2(x, y), R.FRand() * .5f + (E.Num() ? FMath::Atan2(E[0].d.Y, E[0].d.X) : 0), 1.1f);
	}
	for (auto& K : O.M) if (K.Value.I.Num()) { K.Value.Sub = 0; H.M.Add(K.Key, MoveTemp(K.Value)); } return true;
}

void DkBuildTile(const FDkTile& T, int32 Lod, FDkBuilt& O, const TSet<int32>* Skip, int32 Part, const TSet<int32>* Cut)
{
	O.M.Reserve(64); // sections are held by reference while others are added: the map must never move them
	ChAt(T);
	if (Part == 2) { for (int32 i = 0; i < T.Bld.Num(); i++) if (!Skip || !Skip->Contains(i)) Building(T.Bld[i]->AsObject(), Lod, O); for (auto It = O.M.CreateIterator(); It; ++It) { if (!It->Value.I.Num()) It.RemoveCurrent(); else O.Tris += It->Value.I.Num() / 3; } return; }
	Terrain(T, Lod == 0 ? 1 : Lod == 1 ? 2 : 5, Lod == 0 ? .25f : Lod == 1 ? .4f : .9f, O.M.FindOrAdd(EDkMat::Terrain), Lod == 0 && Cut && Cut->Num() ? Cut : nullptr); if (Lod == 0 && Cut && Cut->Num()) { O.Cut = *Cut; FCutter Cu; Cu.S = 20; Cu.In = FBox2f(V2(0, 0), V2(500, 500)); Cu.Keep = [Cut](int32 x, int32 y) { return !Cut->Contains(x + 25 * y); }; Surfaces(T, Lod, O, &Cu); } else Surfaces(T, Lod, O);
	if (Lod == 0) for (const auto& M : { EDkMat::Terrain, EDkMat::Asphalt, EDkMat::AsphaltLight, EDkMat::Cycle, EDkMat::Sidewalk, EDkMat::Gravel, EDkMat::Paving, EDkMat::Ballast, EDkMat::Driveway, EDkMat::Concrete }) if (const FDkSection* Q = O.M.Find(M)) { if (M == EDkMat::Terrain) O.GroundTris = Q->I.Num() / 3; O.Collision.Append(*Q); }
	if (Lod == 0) O.Collision.Append(O.Slopes); for (auto& k : O.Kerbs) O.M.FindOrAdd(k.Key).Append(k.Value); O.Kerbs.Empty();
	if (T.WI.Num()) { FDkSection& W = O.M.FindOrAdd(EDkMat::Water); for (int32 i = 0; i < T.WV.Num(); i++) W.Vert(V3(T.WV[i].X, T.WV[i].Y, T.WZ[i]), V3(0, 0, 1), V2(T.WV[i].X, -T.WV[i].Y), S(30, 42, 40)); for (int32 i = 0; i + 2 < T.WI.Num(); i += 3) W.Tri(T.WI[i], T.WI[i + 1], T.WI[i + 2]); }
	if (Part != 1) for (int32 i = 0; i < T.Bld.Num(); i++) if (!Skip || !Skip->Contains(i)) Building(T.Bld[i]->AsObject(), Lod, O); Lines(T, Lod, O); Props(T, Lod, O, Cut);
	for (auto It = O.M.CreateIterator(); It; ++It) { if (!It->Value.I.Num()) It.RemoveCurrent(); else O.Tris += It->Value.I.Num() / 3; }
}

// ------------------------------------------------------------------ shared props
static void Tube(FDkSection& D, const V3& a, const V3& b, float ra, float rb, FColor c, int32 n = 8)
{
	const V3 d = (b - a).GetSafeNormal(); V3 x = V3::CrossProduct(d, FMath::Abs(d.Z) > .9f ? V3(1, 0, 0) : V3(0, 0, 1)).GetSafeNormal(); const V3 y = V3::CrossProduct(d, x); const int32 k = D.P.Num(); const float L = (b - a).Size();
	for (int32 i = 0; i <= n; i++) { const float t = 2 * PI * i / n; const V3 r = x * FMath::Cos(t) + y * FMath::Sin(t); D.Vert(a + r * ra, r, V2((float)i / n * 2 * PI * ra, 0), c, V3::CrossProduct(r, d)); D.Vert(b + r * rb, r, V2((float)i / n * 2 * PI * ra, L), c, V3::CrossProduct(r, d)); }
	for (int32 i = 0; i < n; i++) { const int32 q = k + i * 2; D.Tri(q, q + 1, q + 2); D.Tri(q + 1, q + 3, q + 2); }
}
static void Card(FDkSection& D, const V3& c, const V3& r, const V3& u, const V3& n, FColor col)
{
	const int32 i = D.Vert(c - r - u, n, V2(0, 1), col, r.GetSafeNormal()); D.Vert(c + r - u, n, V2(1, 1), col, r.GetSafeNormal()); D.Vert(c + r + u, n, V2(1, 0), col, r.GetSafeNormal()); D.Vert(c - r + u, n, V2(0, 0), col, r.GetSafeNormal()); D.I.Append({ i, i + 1, i + 2, i, i + 2, i + 3 });
}
/** A flag on its pole: h stripes from the top, v from the pole, x a cross as in the north (ground, border, middle), c the Swiss one. Arms and other small things are left out. */
static void DkFlag(FDkSection& T, const FString& Land)
{
	static const TMap<FString, const char*> F = { { TEXT("de"), "h kkkrrrggg" }, { TEXT("nl"), "h rrrwwwbbb" }, { TEXT("lu"), "h rrrwwwlll" }, { TEXT("at"), "h rrrwwwrrr" }, { TEXT("hu"), "h rrrwwwnnn" }, { TEXT("bg"), "h wwwnnnrrr" }, { TEXT("ee"), "h qqqkkkwww" }, { TEXT("lt"), "h yyynnnrrr" }, { TEXT("ru"), "h wwwbbbrrr" }, { TEXT("es"), "h rryyyyrr" }, { TEXT("lv"), "h ooowooo" }, { TEXT("pl"), "h wr" }, { TEXT("ua"), "h qy" }, { TEXT("mc"), "h rw" }, { TEXT("cz"), "h wr" }, { TEXT("sk"), "h wbr" }, { TEXT("si"), "h wbr" }, { TEXT("rs"), "h rbw" }, { TEXT("hr"), "h rwb" }, { TEXT("gr"), "h qwqwqwqwq" }, { TEXT("fr"), "v bwr" }, { TEXT("be"), "v kyr" }, { TEXT("it"), "v nwr" }, { TEXT("ie"), "v nwg" }, { TEXT("ro"), "v byr" }, { TEXT("md"), "v byr" }, { TEXT("ad"), "v byr" }, { TEXT("pt"), "v nnrrr" }, { TEXT("mt"), "v wr" }, { TEXT("se"), "x qyy" }, { TEXT("no"), "x rwb" }, { TEXT("fi"), "x wbb" }, { TEXT("is"), "x bwr" }, { TEXT("fo"), "x wbr" }, { TEXT("ch"), "c rw" }, { TEXT("gb"), "x bwr" }, { TEXT("al"), "h r" }, { TEXT("tr"), "h r" }, { TEXT("me"), "h r" }, { TEXT("mk"), "h r" }, { TEXT("xk"), "h b" }, { TEXT("by"), "h rrn" }, { TEXT("li"), "h br" }, { TEXT("cy"), "h w" }, { TEXT("sm"), "h wl" }, { TEXT("va"), "v yw" } }; const char* const* f = F.Find(Land); const char* q = f ? *f : "h b"; auto S = [](int32 r, int32 g, int32 b) { return FColor(r, g, b); }; Tube(T, V3(0, 0, -.2f), V3(0, 0, 9), .055f, .03f, S(224, 224, 220)); auto Of = [&](char c) { switch (c) { case 'k': return S(24, 24, 26); case 'r': return S(196, 30, 44); case 'g': return S(236, 190, 40); case 'w': return S(230, 230, 226); case 'b': return S(30, 60, 140); case 'l': return S(60, 150, 210); case 'n': return S(28, 110, 66); case 'o': return S(120, 34, 44); case 'y': return S(244, 208, 40); case 'q': return S(40, 96, 176); } return S(128, 128, 128); };
	const float W = 2.f, H = 1.4f; for (int32 s = -1; s <= 1; s += 2) { auto Q = [&](float x0, float x1, float z0, float z1, char c, float off = 0) { const float o = (.012f + off) * s; T.Quad(V3(.06f + x0, o, 7.4f + z0), V3(.06f + x1, o, 7.4f + z0), V3(.06f + x1, o, 7.4f + z1), V3(.06f + x0, o, 7.4f + z1), V3(0, s, 0), Of(c)); }; const char* p = q + 2; const int32 n = FCStringAnsi::Strlen(p);
		if (*q == 'h') for (int32 i = 0; i < n; i++) Q(0, W, H * (n - 1 - i) / n, H * (n - i) / n, p[i]); else if (*q == 'v') for (int32 i = 0; i < n; i++) Q(W * i / n, W * (i + 1) / n, 0, H, p[i]); else if (*q == 'c') { Q(0, H, 0, H, p[0]); Q(H * .2f, H * .8f, H * .4f, H * .6f, p[1], .004f); Q(H * .4f, H * .6f, H * .2f, H * .8f, p[1], .004f); }
		else { Q(0, W, 0, H, p[0]); for (int32 i = 1; i < 3; i++) { const float a = i == 1 ? .15f : .075f; Q(.72f - a, .72f + a, 0, H, p[i], i * .004f); Q(0, W, H / 2 - a, H / 2 + a, p[i], i * .004f); } } }
}
void DkBuildProp(FName KindN, FDkMeshes& M)
{
	FString K = KindN.ToString(); const bool far = K.RemoveFromEnd(TEXT("_far")); FRandomStream R(GetTypeHash(K)); const V3 z(0, 0, 1); FDkSection& X = M.FindOrAdd(EDkMat::Metal);
	if (K == TEXT("grass"))
	{ // one tuft of blades; normals point up so that the lawn is lit like the ground under it
		FDkSection& G = M.FindOrAdd(EDkMat::Grass); for (int32 i = 0; i < 46; i++)
		{
			const float a = R.FRand() * 2 * PI, r = .24f * FMath::Sqrt(R.FRand()), b = R.FRand() * 2 * PI, h = R.FRandRange(.045f, .10f), w = R.FRandRange(.004f, .0075f), l = h * R.FRandRange(.1f, .75f); const V3 p(r * FMath::Cos(a), r * FMath::Sin(a), -.01f), s(FMath::Cos(b) * w, FMath::Sin(b) * w, 0), d(-FMath::Sin(b) * l, FMath::Cos(b) * l, 0); const uint8 t = R.RandRange(200, 255); const V3 n = (z + d * 3).GetSafeNormal();
			auto Q = [&](const V3& q, float k, float v) { return G.Vert(q, n, V2(0, v), FColor(uint8(t * k), uint8(255 * k), uint8(t * k * .9f), uint8(255 * v))); }; const int32 A = Q(p - s, .55f, 0), B = Q(p + s, .55f, 0), C = Q(p - s * .8f + d * .35f + z * h * .6f, .85f, .5f), D = Q(p + s * .8f + d * .35f + z * h * .6f, .85f, .5f), E = Q(p + d + z * h, 1, 1); G.Tri(A, B, C); G.Tri(B, D, C); G.Tri(C, D, E);
		}
		return;
	}
	if (K == TEXT("twig") || K == TEXT("slat"))
	{ // what flies about when a car goes through a hedge or a fence
		if (K == TEXT("slat")) { M.FindOrAdd(EDkMat::Wood).Box(V3(0, 0, 0), V3(.5f, .05f, .012f), 0, S(104, 84, 64), true); return; }
		FDkSection& L = M.FindOrAdd(EDkMat::Leaves); for (int32 i = 0; i < 3; i++) { const float a = i * 1.05f; const V3 r(FMath::Cos(a), FMath::Sin(a), 0); Card(L, V3(0, 0, 0), r * .17f, (z + V3(-r.Y, r.X, 0) * .5f).GetSafeNormal() * .17f, z, S(62, 84, 38, R.FRandRange(.8f, 1.2f))); } return;
	}
	if (K.StartsWith(TEXT("tree")))
	{
		const bool con = K.Contains(TEXT("conifer")), fru = K.Contains(TEXT("fruit")); FDkSection& B = M.FindOrAdd(EDkMat::Bark); FDkSection& L = M.FindOrAdd(EDkMat::Leaves); const FColor bc = S(92, 80, 66); const float H = fru ? 3.6f : 9;
		Tube(B, V3(0, 0, -.3f), V3(0, 0, H * (con ? .95f : .55f)), H * .024f, H * .009f, bc, far ? 4 : 8);
		if (con) { const int32 n = far ? 14 : 90; for (int32 i = 0; i < n; i++) { const float t = (i + .5f) / n, a = i * 2.4f, r = (1 - t) * 2.1f + .25f; const V3 o(FMath::Cos(a), FMath::Sin(a), 0), c = o * (r * .55f) + z * (1 + t * 8.2f); const float s = (far ? 1.5f : .8f) * (1.15f - .6f * t); Card(L, c, o * s, V3(-o.Y, o.X, -.25f).GetSafeNormal() * s * .8f, (o + z * .6f).GetSafeNormal(), S(44, 66, 40, R.FRandRange(.8f, 1.1f))); } return; }
		const V3 C(0, 0, H * (fru ? .62f : .64f)), E(H * (fru ? .34f : .33f), H * (fru ? .34f : .33f), H * (fru ? .32f : .36f));
		if (!far) for (int32 i = 0; i < 7; i++) { const float a = i * 2.4f + R.FRand(); const V3 s(0, 0, H * (.24f + .045f * i)), e = C + V3(FMath::Cos(a) * E.X * .75f, FMath::Sin(a) * E.Y * .75f, E.Z * (-.35f + .18f * i)); Tube(B, s, e, H * .010f, H * .003f, bc, 5); }
		const int32 n = far ? 16 : fru ? 70 : 170; const float sz = H * (far ? .165f : fru ? .085f : .072f); const FColor base = S(74, 98, 40);
		for (int32 i = 0; i < n; i++)
		{
			const float u = 1 - 2 * (i + .5f) / n, a = i * 2.39996f, q = FMath::Sqrt(FMath::Max(0.f, 1 - u * u)), rr = (far ? .72f : R.FRandRange(.55f, 1.f)) * (1 + .16f * FMath::Sin(a * 3 + R.FRand())); const V3 o(q * FMath::Cos(a), q * FMath::Sin(a), u), c = C + V3(o.X * E.X, o.Y * E.Y, o.Z * E.Z) * rr;
			V3 r = V3(R.FRandRange(-1, 1), R.FRandRange(-1, 1), R.FRandRange(-.4f, .4f)).GetSafeNormal(); V3 up = V3::CrossProduct(r, (o + V3(R.FRandRange(-.6f, .6f), R.FRandRange(-.6f, .6f), R.FRandRange(-.6f, .6f)))).GetSafeNormal(); if (up.IsNearlyZero()) up = z; const float s = sz * R.FRandRange(.8f, 1.25f); Card(L, c, r * s, up * s, (o + z * .35f).GetSafeNormal(), FColor(FMath::Min(255, int32(base.R * R.FRandRange(.8f, 1.25f))), FMath::Min(255, int32(base.G * (.7f + .45f * rr))), base.B, 0));
		}
		return;
	}
	const FColor gal = S(130, 134, 136); FDkSection& T = M.FindOrAdd(EDkMat::Trim);
	auto Plate = [&](const TArray<V2>& p, float zc, float off, FColor c) { TArray<int32> f, b; for (const V2& q : p) { f.Add(T.Vert(V3(-off, q.X, zc + q.Y), V3(-1, 0, 0), q, c, V3(0, 1, 0))); } for (int32 i = 1; i + 1 < p.Num(); i++) T.Tri(f[0], f[i], f[i + 1]); };
	if (K == TEXT("lamp")) { Tube(X, V3(0, 0, -.2f), V3(0, 0, 6), .07f, .045f, gal); Tube(X, V3(0, 0, 5.95f), V3(1.1f, 0, 6.2f), .035f, .03f, gal, 6); X.Box(V3(1.35f, 0, 6.2f), V3(.3f, .12f, .05f), 0, S(90, 94, 96)); M.FindOrAdd(EDkMat::Glass).Box(V3(1.35f, 0, 6.14f), V3(.24f, .09f, .015f), 0, S(200, 200, 190), true); }
	else if (K == TEXT("sign_post")) Tube(X, V3(0, 0, -.2f), V3(0, 0, 3), .035f, .035f, gal, 8);
	else if (K == TEXT("give_way") || K == TEXT("stop"))
	{ // faces oncoming traffic (local -X)
		Tube(X, V3(0, 0, -.2f), V3(0, 0, 2.9f), .03f, .03f, gal, 6); const bool st = K == TEXT("stop"); TArray<V2> o, i; if (st) for (int32 k = 0; k < 8; k++) { const float a = (k + .5f) * PI / 4; o.Add(V2(FMath::Cos(a), FMath::Sin(a)) * .38f); i.Add(V2(FMath::Cos(a), FMath::Sin(a)) * .35f); } else { o = { V2(-.45f, .26f), V2(.45f, .26f), V2(0, -.52f) }; i = { V2(-.31f, .18f), V2(.31f, .18f), V2(0, -.36f) }; }
		Plate(o, 2.45f, .035f, S(176, 28, 30)); Plate(i, 2.45f, .04f, st ? S(186, 30, 32) : S(228, 226, 216)); X.Quad(V3(.03f, -.3f, 2.2f), V3(.03f, .3f, 2.2f), V3(.03f, .3f, 2.7f), V3(.03f, -.3f, 2.7f), V3(1, 0, 0), gal);
	}
	else if (K == TEXT("traffic_signals")) { Tube(X, V3(0, 0, -.2f), V3(0, 0, 3.2f), .06f, .05f, S(60, 62, 62)); T.Box(V3(-.1f, 0, 2.85f), V3(.1f, .15f, .45f), 0, S(24, 24, 24)); int32 k = 0; for (const FColor c : { S(200, 30, 24), S(90, 66, 16), S(16, 60, 30) }) T.Box(V3(-.21f, 0, 3.13f - .28f * k++), V3(.012f, .09f, .09f), 0, c); }
	else if (K == TEXT("bench")) { FDkSection& W = M.FindOrAdd(EDkMat::Wood); W.Box(V3(0, 0, .45f), V3(.9f, .22f, .03f), 0, S(130, 98, 66)); W.Box(V3(0, .22f, .75f), V3(.9f, .025f, .16f), 0, S(130, 98, 66)); for (int32 s = -1; s <= 1; s += 2) X.Box(V3(s * .7f, 0, .22f), V3(.03f, .2f, .22f), 0, S(60, 60, 60)); }
	else if (K == TEXT("bus_stop")) { Tube(X, V3(0, 0, -.2f), V3(0, 0, 2.8f), .035f, .035f, gal, 6); T.Box(V3(0, 0, 2.5f), V3(.3f, .02f, .28f), 0, S(214, 178, 30)); }
	else if (K == TEXT("bollard")) Tube(X, V3(0, 0, -.1f), V3(0, 0, .95f), .07f, .07f, S(50, 52, 54)); else if (K == TEXT("post_box")) T.Box(V3(0, 0, .9f), V3(.22f, .2f, .5f), 0, S(170, 24, 28)); else if (K == TEXT("waste_basket")) Tube(X, V3(0, 0, 0), V3(0, 0, .85f), .22f, .24f, S(54, 66, 58));
	else if (K == TEXT("flagpole")) { Tube(T, V3(0, 0, -.2f), V3(0, 0, 9), .055f, .03f, S(224, 224, 220)); const FColor rd = S(190, 24, 38), wh = S(230, 230, 226); for (int32 s = -1; s <= 1; s += 2) { const V3 n(0, s, 0); auto Q = [&](float x0, float x1, float z0, float z1, FColor c) { T.Quad(V3(.06f + x0, .012f * s, 7.3f + z0), V3(.06f + x1, .012f * s, 7.3f + z0), V3(.06f + x1, .012f * s, 7.3f + z1), V3(.06f + x0, .012f * s, 7.3f + z1), n, c); }; const float u = 1.5f / 28; Q(0, 12 * u, 0, 12 * u, rd); Q(16 * u, 37 * u, 0, 12 * u, rd); Q(0, 12 * u, 16 * u, 28 * u, rd); Q(16 * u, 37 * u, 16 * u, 28 * u, rd); Q(12 * u, 16 * u, 0, 28 * u, wh); Q(0, 12 * u, 12 * u, 16 * u, wh); Q(16 * u, 37 * u, 12 * u, 16 * u, wh); } } // Dannebrog, official 28:37 proportions
	else if (K.StartsWith(TEXT("flagpole_"))) DkFlag(T, K.RightChop(9));
	else if (K == TEXT("pylon")) { for (int32 i = 0; i < 4; i++) { const float a = PI / 4 + i * PI / 2; const V3 f(FMath::Cos(a) * 3, FMath::Sin(a) * 3, 0), t(FMath::Cos(a) * .5f, FMath::Sin(a) * .5f, 27); Tube(X, f, t, .12f, .08f, gal, 4); const float b = a + PI / 2; for (int32 q = 0; q < 6; q++) { const float u = q / 6.f, v = (q + 1) / 6.f; Tube(X, FMath::Lerp(f, t, u), FMath::Lerp(V3(FMath::Cos(b) * 3, FMath::Sin(b) * 3, 0), V3(FMath::Cos(b) * .5f, FMath::Sin(b) * .5f, 27), v), .04f, .04f, gal, 3); } } for (int32 i = 0; i < 2; i++) X.Box(V3(0, 0, 20 + i * 5.f), V3(6.f - i * 1.5f, .15f, .15f), 0, gal); }
	else if (K == TEXT("chimney")) { FDkSection& B = M.FindOrAdd(EDkMat::Concrete); Tube(B, V3(0, 0, -.5f), V3(0, 0, 25), .75f, .5f, S(170, 168, 164), 14); Tube(B, V3(0, 0, 24.2f), V3(0, 0, 25.1f), .58f, .58f, S(110, 108, 106), 14); }
	else if (K == TEXT("water_tower")) { FDkSection& B = M.FindOrAdd(EDkMat::Concrete); const FColor c = S(196, 194, 188); Tube(B, V3(0, 0, -.5f), V3(0, 0, 21), 2.4f, 2.1f, c, 20); Tube(B, V3(0, 0, 21), V3(0, 0, 25), 2.1f, 7.5f, c, 28); Tube(B, V3(0, 0, 25), V3(0, 0, 28.6f), 7.5f, 7.5f, c, 28); Tube(B, V3(0, 0, 28.6f), V3(0, 0, 30), 7.5f, .3f, S(150, 150, 148), 28); }
	else if (K == TEXT("mast_lamp")) { Tube(X, V3(0, 0, -.3f), V3(0, 0, 16), .16f, .08f, gal, 8); X.Box(V3(0, 0, 15.9f), V3(1.1f, .06f, .06f), 0, gal); for (int32 i = -1; i <= 1; i++) X.Box(V3(i * .85f, -.18f, 15.75f), V3(.24f, .2f, .09f), 0, S(70, 74, 76)); }
	else if (K == TEXT("mast_lattice"))
	{
		const float H = 36; auto P = [&](int32 i, float z) { const float a = i * 2 * PI / 3, r = FMath::Lerp(1.05f, .3f, z / H); return V3(FMath::Cos(a) * r, FMath::Sin(a) * r, z); }; for (int32 i = 0; i < 3; i++) { Tube(X, P(i, 0) - V3(0, 0, .3f), P(i, H), .07f, .04f, gal, 4); for (int32 k = 0; k < 18; k++) Tube(X, P(k % 2 ? i : i + 1, k * 2.f), P(k % 2 ? i + 1 : i, k * 2.f + 2), .025f, .025f, gal, 3); }
		Tube(X, V3(0, 0, H - 2), V3(0, 0, H + 2.5f), .04f, .02f, gal, 4); for (int32 i = 0; i < 6; i++) { const float a = i * PI / 3; X.Box(V3(FMath::Cos(a) * .75f, FMath::Sin(a) * .75f, H - 1.6f - i / 3 * 3.f), V3(.07f, .14f, .95f), a, S(206, 208, 206)); }
	}
	for (auto It = M.CreateIterator(); It; ++It) if (!It->Value.I.Num()) It.RemoveCurrent();
}

void DkFillMesh(UStaticMesh* Mesh, const TArray<const FDkMeshes*>& Lods, TArray<EDkMat>& Slots)
{
	for (const FDkMeshes* M : Lods) for (const auto& K : *M) if (K.Value.I.Num()) Slots.AddUnique(K.Key); if (!Mesh->GetStaticMaterials().Num()) for (EDkMat S : Slots) Mesh->GetStaticMaterials().Add(FStaticMaterial(nullptr, DkMatName(S))); /* outside the editor sections find their material by slot name during the build */ // empty groups are dropped by the engine and would shift every later material
	TArray<FMeshDescription> Ds; Ds.SetNum(Lods.Num()); TArray<const FMeshDescription*> Ptr;
	for (int32 l = 0; l < Lods.Num(); l++)
	{
		FMeshDescription& D = Ds[l]; FStaticMeshAttributes A(D); A.Register(); A.GetVertexInstanceUVs().SetNumChannels(1); int32 nv = 0, nt = 0; for (const auto& K : *Lods[l]) { nv += K.Value.P.Num(); nt += K.Value.I.Num() / 3; }
		D.ReserveNewVertices(nv); D.ReserveNewVertexInstances(nv); D.ReserveNewTriangles(nt); D.ReserveNewEdges(nt * 2); auto Pos = A.GetVertexPositions(); auto Nor = A.GetVertexInstanceNormals(); auto Tan = A.GetVertexInstanceTangents(); auto Bin = A.GetVertexInstanceBinormalSigns(); auto Uv = A.GetVertexInstanceUVs(); auto Col = A.GetVertexInstanceColors(); auto Nm = A.GetPolygonGroupMaterialSlotNames();
		for (EDkMat Sl : Slots)
		{
			const FPolygonGroupID G = D.CreatePolygonGroup(); Nm[G] = DkMatName(Sl); const FDkSection* Q = Lods[l]->Find(Sl); if (!Q) continue; TArray<FVertexInstanceID> V; V.SetNumUninitialized(Q->P.Num());
			for (int32 i = 0; i < Q->P.Num(); i++) { const FVertexID v = D.CreateVertex(); Pos[v] = Q->P[i]; V[i] = D.CreateVertexInstance(v); Nor[V[i]] = Q->N[i]; Tan[V[i]] = Q->T[i]; Bin[V[i]] = 1; Uv.Set(V[i], 0, Q->UV[i]); Col[V[i]] = FVector4f(Q->C[i].R, Q->C[i].G, Q->C[i].B, Q->C[i].A) / 255.f; }
			for (int32 i = 0; i + 2 < Q->I.Num(); i += 3) { const int32 a = Q->I[i], b = Q->I[i + 1], c = Q->I[i + 2]; if (a == b || b == c || a == c) continue; const FVertexInstanceID t[3] = { V[a], V[b], V[c] }; D.CreateTriangle(G, MakeArrayView(t, 3)); }
		}
		Ptr.Add(&D);
	}
	UStaticMesh::FBuildMeshDescriptionsParams Bp; Bp.bMarkPackageDirty = false; Bp.bCommitMeshDescription = false; Bp.bFastBuild = true; Mesh->BuildFromMeshDescriptions(Ptr, Bp);
}
