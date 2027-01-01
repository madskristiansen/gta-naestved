#include "DkNav.h"
#include "DkGeo.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"

static constexpr double Cell = 100;
static FIntPoint CellOf(const FVector2D& p) { return FIntPoint(FMath::FloorToInt(p.X / Cell), FMath::FloorToInt(p.Y / Cell)); }

void FDkNavPart::Read(const TSharedPtr<FJsonObject>& J, const TSharedPtr<FJsonObject>& S)
{
	if (J)
	{
		for (const auto& v : J->GetArrayField(TEXT("nodes"))) { const auto& a = v->AsArray(); Id.Add(int64(a[0]->AsNumber())); Nodes.Add(FVector(a[1]->AsNumber(), a[2]->AsNumber(), a[3]->AsNumber())); }
		for (const auto& v : J->GetArrayField(TEXT("edges")))
		{
			const auto& o = v->AsObject(); FDkEdge& E = Edges.AddDefaulted_GetRef(); E.A = o->GetIntegerField(TEXT("a")); E.B = o->GetIntegerField(TEXT("b")); E.Name = o->GetStringField(TEXT("n")); E.Cls = o->GetStringField(TEXT("c")); E.Speed = o->GetIntegerField(TEXT("v")); E.OneWay = o->GetIntegerField(TEXT("o"));
			E.bCar = o->GetIntegerField(TEXT("car")) != 0; E.bRoundabout = o->GetIntegerField(TEXT("r")) != 0; E.Len = o->GetNumberField(TEXT("len")); E.Width = o->GetNumberField(TEXT("w")); E.bTunnel = o->HasField(TEXT("t")); if (const TArray<TSharedPtr<FJsonValue>>* z = nullptr; o->TryGetArrayField(TEXT("dz"), z)) for (const auto& q : *z) { const auto& c = q->AsArray(); E.Deck.Add(FVector2f(c[0]->AsNumber(), c[1]->AsNumber())); }
			for (const auto& p : o->GetArrayField(TEXT("p"))) E.P.Add(FVector2D(p->AsArray()[0]->AsNumber(), p->AsArray()[1]->AsNumber()));
		}
	}
	if (S)
	{
		for (const auto& K : S->GetObjectField(TEXT("addresses"))->Values) { FString St, City; FString Key(K.Key); Key.Split(TEXT("|"), &St, &City); for (const auto& v : K.Value->AsArray()) { const auto& a = v->AsArray(); Places.Add({ St + TEXT(" ") + a[0]->AsString() + TEXT(", ") + City, FVector2D(a[1]->AsNumber(), a[2]->AsNumber()) }); } }
		for (const auto& v : S->GetArrayField(TEXT("places"))) { const auto& a = v->AsArray(); Places.Add({ a[0]->AsString(), FVector2D(a[2]->AsNumber(), a[3]->AsNumber()) }); }
		const TArray<TSharedPtr<FJsonValue>>* T = nullptr; if (S->TryGetArrayField(TEXT("towns"), T)) for (const auto& v : *T) { const auto& a = v->AsArray(); Towns.Add({ a[0]->AsString(), FVector2D(a[1]->AsNumber(), a[2]->AsNumber()), a[3]->AsNumber() }); }
	}
}
void FDkNavPart::ReadFar(const TSharedPtr<FJsonObject>& J)
{
	if (!J) return; const int32 z = DkGeo::Frame().Zone; auto P = [z](double la, double lo) { return DkGeo::FromLatLon(FVector2D(la / 1e5, lo / 1e5), z); }; TArray<FString> Cls, Names; for (const auto& v : J->GetArrayField(TEXT("classes"))) Cls.Add(v->AsString()); for (const auto& v : J->GetArrayField(TEXT("names"))) Names.Add(v->AsString());
	for (const auto& v : J->GetArrayField(TEXT("nodes"))) { const auto& a = v->AsArray(); Id.Add(int64(a[0]->AsNumber())); Nodes.Add(FVector(P(a[1]->AsNumber(), a[2]->AsNumber()), 0)); }
	for (const auto& v : J->GetArrayField(TEXT("edges"))) // a, b, class, km/h, one way, name, metres, points between as differences
	{
		const auto& a = v->AsArray(); auto N = [&](int32 i) { return a[i]->AsNumber(); }; FDkEdge& E = Edges.AddDefaulted_GetRef(); E.A = int32(N(0)); E.B = int32(N(1)); E.Cls = Cls[int32(N(2))]; E.Speed = int32(N(3)); E.OneWay = int32(N(4)); E.Name = Names[int32(N(5))]; E.Len = N(6); E.Width = 8; E.bFar = true;
		const auto& n = J->GetArrayField(TEXT("nodes"))[E.A]->AsArray(); double la = n[1]->AsNumber(), lo = n[2]->AsNumber(); E.P.Add(FVector2D(Nodes[E.A])); const auto& p = a[7]->AsArray(); for (int32 i = 0; i + 1 < p.Num(); i += 2) { la += p[i]->AsNumber(); lo += p[i + 1]->AsNumber(); E.P.Add(P(la, lo)); } E.P.Add(FVector2D(Nodes[E.B]));
	}
	for (const auto& v : J->GetArrayField(TEXT("towns"))) { const auto& a = v->AsArray(); Places.Add({ a[0]->AsString(), P(a[1]->AsNumber(), a[2]->AsNumber()), a.Num() > 3 ? int32(a[3]->AsNumber()) : 1 }); }
}
static void DkCells(const FDkEdge& E, TSet<FIntPoint>& C) { for (int32 k = 0; k + 1 < E.P.Num(); k++) { const int32 n = FMath::CeilToInt((E.P[k + 1] - E.P[k]).Size() / 40) + 1; for (int32 q = 0; q <= n; q++) C.Add(CellOf(FMath::Lerp(E.P[k], E.P[k + 1], (double)q / n))); } }
void FDkNav::Put(int32 i)
{
	const FDkEdge& E = Edges[i]; if (E.bCar) { if (E.OneWay >= 0) { Out[E.A].Add(i); In[E.B].Add(i); } if (E.OneWay <= 0) { Out[E.B].Add(i); In[E.A].Add(i); } } TSet<FIntPoint> C; DkCells(E, C); for (const FIntPoint& c : C) Grid.FindOrAdd(c).Add(i);
}
void FDkNav::Cut(int32 i)
{ // taken off the map; the number stays, for whoever is still driving on it
	FDkEdge& E = Edges[i]; for (int32 n : { E.A, E.B }) { Out[n].Remove(i); In[n].Remove(i); } TSet<FIntPoint> C; DkCells(E, C); for (const FIntPoint& c : C) if (auto* G = Grid.Find(c)) G->Remove(i); E.bCar = false;
}
void FDkNav::Grow(TArray<int32>& Q, bool bBack)
{
	TBitArray<>& V = bBack ? Bw : Fw; const TArray<TArray<int32>>& L = bBack ? In : Out; for (int32 n : Q) V[n] = true; while (Q.Num()) { const int32 n = Q.Pop(EAllowShrinking::No); for (int32 e : L[n]) { const int32 m = Edges[e].A == n ? Edges[e].B : Edges[e].A; if (!V[m]) { V[m] = true; Q.Add(m); } } }
}
void FDkNav::Flags() { for (FDkEdge& E : Edges) { E.bMain = E.bCar && Fw[E.A] && Bw[E.A] && Fw[E.B] && Bw[E.B]; E.bFrom = E.bCar && ((E.OneWay >= 0 && Bw[E.B]) || (E.OneWay <= 0 && Bw[E.A])); E.bTo = E.bCar && ((E.OneWay >= 0 && Fw[E.A]) || (E.OneWay <= 0 && Fw[E.B])); } }
bool FDkNav::Load(const FString& Region)
{
	TSharedPtr<FJsonObject> J, S; const FString D = DkGeo::DataDir() / TEXT("regions") / Region; if (!DkGeo::LoadGzJson(D / TEXT("nav.json.gz"), J)) return false; DkGeo::LoadGzJson(D / TEXT("search.json.gz"), S); FDkNavPart N; N.Read(J, S);
	Nodes = MoveTemp(N.Nodes); Edges = MoveTemp(N.Edges); Places = MoveTemp(N.Places); for (int32 i = 0; i < N.Id.Num(); i++) ById.Add(N.Id[i], i); Out.SetNum(Nodes.Num()); In.SetNum(Nodes.Num()); for (int32 i = 0; i < Edges.Num(); i++) Put(i);
	const FBox2D Home = DkGeo::Frame().Home; for (int32 i = 0; i < Edges.Num(); i++) { const FDkEdge& E = Edges[i]; double l = E.Len / 2; FVector2D m = E.P[0]; for (int32 k = 0; k + 1 < E.P.Num(); k++) { const double q = (E.P[k + 1] - E.P[k]).Size(); if (l <= q || k + 2 == E.P.Num()) { m = FMath::Lerp(E.P[k], E.P[k + 1], FMath::Clamp(l / FMath::Max(q, 1e-6), 0.0, 1.0)); break; } l -= q; } if (Home.bIsValid && !Home.IsInside(m)) Loose.FindOrAdd(FIntPoint(FMath::FloorToInt(m.X / 500), FMath::FloorToInt(m.Y / 500))).Add(i); }
	{ // roads that can be both reached from and left towards the rest of the network; routes start and end on these
		int32 cars = 0, best = 0; TBitArray<> F, B; for (const FDkEdge& E : Edges) cars += E.bCar; for (int32 i = 0, tries = 0; i < Edges.Num() && tries < 20 && best < cars / 2; i += 997, tries++) { int32 k = i; while (k < Edges.Num() && !Edges[k].bCar) k++; if (k >= Edges.Num()) break; Fw.Init(false, Nodes.Num()); Bw.Init(false, Nodes.Num()); TArray<int32> q = { Edges[k].A }; Grow(q, false); q = { Edges[k].A }; Grow(q, true); int32 n = 0; for (const FDkEdge& E : Edges) n += E.bCar && Fw[E.A] && Bw[E.A] && Fw[E.B] && Bw[E.B]; if (n > best) { best = n; F = Fw; B = Bw; } }
		if (!best) { F.Init(false, Nodes.Num()); B = F; } Fw = F; Bw = B; Flags(); UE_LOG(LogTemp, Display, TEXT("DK connected road network: %d of %d drivable edges"), best, cars);
	}
	return true;
}
void FDkNav::AddFar(const FDkNavPart& N)
{
	TArray<int32> At; At.Reserve(N.Id.Num()); for (int32 i = 0; i < N.Id.Num(); i++) { int32& k = ById.FindOrAdd(N.Id[i], -1); if (k < 0) { k = Nodes.Add(N.Nodes[i]); Out.AddDefaulted(); In.AddDefaulted(); Fw.Add(false); Bw.Add(false); } At.Add(k); } OutFar.SetNum(Nodes.Num());
	for (const FDkEdge& e : N.Edges) { const int32 i = Edges.Add(e); FDkEdge& E = Edges[i]; E.A = At[e.A]; E.B = At[e.B]; if (E.OneWay >= 0) OutFar[E.A].Add(i); if (E.OneWay <= 0) OutFar[E.B].Add(i); TSet<FIntPoint> C; for (int32 k = 0; k + 1 < E.P.Num(); k++) { const int32 n = FMath::CeilToInt((E.P[k + 1] - E.P[k]).Size() / 900) + 1; for (int32 q = 0; q <= n; q++) { const FVector2D p = FMath::Lerp(E.P[k], E.P[k + 1], double(q) / n); C.Add(FIntPoint(FMath::FloorToInt(p.X / 2000), FMath::FloorToInt(p.Y / 2000))); } } for (const FIntPoint& c : C) GridFar.FindOrAdd(c).Add(i); }
	TArray<int32> F, B; for (int32 n : At) if (OutFar[n].Num() && (Out[n].Num() || In[n].Num())) { F.Add(n); B.Add(n); } Grow(F, false); Grow(B, true); Flags();
	TSet<FString> Have; for (const FDkPlace& p : Places) if (!p.Label.Contains(TEXT(", "))) Have.Add(p.Label); for (const FDkPlace& p : N.Places) if (!Have.Contains(p.Label)) Places.Add(p); Big.Append(N.Places); Big.StableSort([](const FDkPlace& a, const FDkPlace& b) { return a.Size > b.Size; }); FarEdges += N.Edges.Num(); Version++;
}
void FDkNav::FarNear(const FVector2D& P, float R, TArray<int32>& O) const { TSet<int32> S; const int32 n = FMath::CeilToInt(R / 2000), x = FMath::FloorToInt(P.X / 2000), y = FMath::FloorToInt(P.Y / 2000); if (n * n * 4 > GridFar.Num()) { for (const auto& G : GridFar) if (FMath::Abs(G.Key.X - x) <= n && FMath::Abs(G.Key.Y - y) <= n) S.Append(G.Value); } else for (int32 j = -n; j <= n; j++) for (int32 i = -n; i <= n; i++) if (const auto* G = GridFar.Find(FIntPoint(x + i, y + j))) S.Append(*G); O = S.Array(); }
void FDkNav::Mend(const TArray<int32>& New, TArray<int32>& Touched)
{
	const FBox2D Home = DkGeo::Frame().Home; for (FStub& S : Stubs)
	{
		const FDkEdge E = Edges[S.E]; FBox2D B(E.P); B = B.ExpandBy(1); float at = S.At; int32 node = -1; for (int32 n : New) { const FVector2D p(Nodes[n]); if (n == S.Home || !B.IsInside(p)) continue; const float l = E.Along(p); if (FVector2D::Distance(E.Spot(l), p) > .6) continue; const float m = S.bA ? l : E.Len - l; if (m > 1 && m < at) { at = m; node = n; } }
		if (node < 0) continue; S.At = at; if (S.Piece >= 0) { Cut(S.Piece); S.Piece = -1; } if (!Home.IsInside(E.Spot(S.bA ? at / 2 : E.Len - at / 2))) continue; // the piece next door has it
		FDkEdge R = E; R.bCar = true; R.Len = at; R.P.Reset(); R.Deck.Reset(); const float a = S.bA ? 0 : E.Len - at, b = S.bA ? at : E.Len; (S.bA ? R.B : R.A) = node; R.P.Add(E.Spot(a)); float l = 0; for (int32 i = 0; i < E.P.Num(); i++) { if (i) l += float((E.P[i] - E.P[i - 1]).Size()); if (l > a + .05f && l < b - .05f) R.P.Add(E.P[i]); } R.P.Add(E.Spot(b)); for (const FVector2f& d : E.Deck) if (d.X >= a && d.X <= b) R.Deck.Add(FVector2f(d.X - a, d.Y));
		S.Piece = Edges.Add(R); Put(S.Piece); Touched.Add(S.Home); UE_LOG(LogTemp, Display, TEXT("DK roads: %.0f m of '%s' joined over the edge of the first map"), at, *R.Name);
	}
}
void FDkNav::Add(const FDkNavPart& N)
{
	for (const FIntPoint& T : N.Tiles) if (TArray<int32> L; Loose.RemoveAndCopyValue(T, L)) for (int32 e : L) { const FDkEdge E = Edges[e]; Cut(e); if (E.bCar) for (int32 s = 0; s < 2; s++) if (DkGeo::Frame().Home.IsInside(s ? E.P.Last() : E.P[0])) Stubs.Add({ e, s ? E.B : E.A, -1, !s }); }
	TArray<int32> At, F, B; At.Reserve(N.Id.Num()); for (int32 i = 0; i < N.Id.Num(); i++) { int32& k = ById.FindOrAdd(N.Id[i], -1); if (k < 0) { k = Nodes.Add(N.Nodes[i]); Out.AddDefaulted(); In.AddDefaulted(); Fw.Add(false); Bw.Add(false); } else Nodes[k] = N.Nodes[i]; At.Add(k); }
	for (const FDkEdge& e : N.Edges) { const int32 i = Edges.Add(e); Edges[i].A = At[e.A]; Edges[i].B = At[e.B]; Put(i); } Mend(TArray<int32>(At), At); for (int32 n : At) { const bool far = OutFar.IsValidIndex(n) && OutFar[n].Num(); /* a junction of the main roads of the large map: from there one gets everywhere, also when home is 800 km away and nothing between is here */ if (Fw[n] || far) F.Add(n); if (Bw[n] || far) B.Add(n); } Grow(F, false); Grow(B, true); Flags(); Places.Append(N.Places); Version++;
}

bool FDkNav::NoFoot(int32 Edge) const
{
	if (!Edges.IsValidIndex(Edge)) return true; const FDkEdge& E0 = Edges[Edge]; if (E0.Fast()) return true; auto Larger = [](const FDkEdge& E) { return E.Cls.StartsWith(TEXT("primary")) || E.Cls.StartsWith(TEXT("secondary")) || E.Cls.StartsWith(TEXT("tertiary")); }; if (!Larger(E0)) return false;
	TArray<int32, TInlineAllocator<16>> Seen; Seen.Add(Edge); float tube = 0; for (int32 k = 0; k < Seen.Num() && Seen.Num() < 14; k++)
	{
		const FDkEdge& E = Edges[Seen[k]]; if (E.bTunnel) { tube += E.Len; if (tube > 60) return true; } if (E0.Name.IsEmpty() || k > 0 && !E.bTunnel && E.Len > 250) continue;
		for (int32 n : { E.A, E.B }) for (const auto* L : { &Out, &In }) if (L->IsValidIndex(n)) for (int32 e : (*L)[n]) { const FDkEdge& Q = Edges[e]; if ((Q.bTunnel || E0.OneWay && Q.OneWay || E0.bTunnel) && Q.Name == E0.Name && Larger(Q)) Seen.AddUnique(e); }
	}
	return false;
}
bool FDkNav::Tunnel(const FVector2D& P, double Z) const
{
	TArray<int32> C; EdgesNear(P, 12, C); for (int32 e : C) { const FDkEdge& E = Edges[e]; if (!E.bTunnel || E.Deck.Num() < 2) continue; double l = 0, b = 1e18, at = 0; for (int32 k = 0; k + 1 < E.P.Num(); k++) { const FVector2D q = FMath::ClosestPointOnSegment2D(P, E.P[k], E.P[k + 1]); if ((q - P).Size() < b) { b = (q - P).Size(); at = l + (q - E.P[k]).Size(); } l += (E.P[k + 1] - E.P[k]).Size(); } if (b > E.Width / 2 + 1.5) continue;
		int32 k = 0; while (k + 2 < E.Deck.Num() && E.Deck[k + 1].X < at) k++; const FVector2f &u = E.Deck[k], &v = E.Deck[k + 1]; const double z = FMath::Lerp(u.Y, v.Y, FMath::Clamp((float(at) - u.X) / FMath::Max(.1f, v.X - u.X), 0.f, 1.f)); if (Z > z - 1.5 && Z < z + 6) return true; }
	return false;
}
void FDkNav::EdgesNear(const FVector2D& P, float R, TArray<int32>& O) const
{
	const FIntPoint a = CellOf(P - FVector2D(R, R)), b = CellOf(P + FVector2D(R, R)); TSet<int32> S; for (int32 y = a.Y; y <= b.Y; y++) for (int32 x = a.X; x <= b.X; x++) if (const auto* G = Grid.Find(FIntPoint(x, y))) S.Append(*G); O = S.Array();
}

int32 FDkNav::Nearest(const FVector2D& P, const FVector2D& Dir, float MaxD, bool bCar, bool bNamed, FVector2D* Snap, float* Dist, const FString& Only, int32 Net) const
{
	TArray<int32> C; EdgesNear(P, MaxD, C); int32 best = -1; double bs = 1e18; const FVector2D dn = Dir.GetSafeNormal();
	for (int32 i : C)
	{
		const FDkEdge& E = Edges[i]; if ((bCar && !E.bCar) || (Net == 1 && !E.bMain) || (Net == 2 && !E.bFrom) || (Net == 3 && !E.bTo) || (bNamed && E.Name.IsEmpty()) || (!Only.IsEmpty() && E.Name != Only)) continue;
		for (int32 k = 0; k + 1 < E.P.Num(); k++)
		{
			const FVector2D s = E.P[k + 1] - E.P[k]; const double t = FMath::Clamp(FVector2D::DotProduct(P - E.P[k], s) / FMath::Max(1e-6, s.SizeSquared()), 0.0, 1.0); const FVector2D q = E.P[k] + s * t; const double d = (P - q).Size(); if (d > MaxD) continue;
			const double sc = FMath::Max(0.0, d - E.Width * .4) + (dn.IsNearlyZero() ? 0 : 8 * (1 - FMath::Abs(FVector2D::DotProduct(dn, s.GetSafeNormal())))); if (sc < bs) { bs = sc; best = i; if (Snap) *Snap = q; if (Dist) *Dist = d; }
		}
	}
	return best;
}

bool FDkNav::Route(const FVector2D& From, const FVector2D& To, TArray<FVector2D>& Path, TArray<int32>& PE, float& Metres, float& Seconds, bool* bFar, bool bLines, TArray<int32>* Of) const
{
	Path.Reset(); PE.Reset(); if (Of) Of->Reset(); auto Mark = [&](int32 e) { if (Of) while (Of->Num() < Path.Num()) Of->Add(e); }; FVector2D sa, sb; bool exact = false; if (bFar) *bFar = false; int32 ea = Nearest(From, FVector2D::ZeroVector, 600, true, false, &sa, nullptr, FString(), 2), eb = Nearest(To, FVector2D::ZeroVector, 600, true, false, &sb, nullptr, FString(), 3);
	if (FarEdges && (ea < 0 || eb < 0 || !Edges[eb].bMain))
	{ // from or to a place that is not here yet: the nearest point of a main road will do until it is
		auto Main = [&](const FVector2D& p, FVector2D& s) { TArray<int32> L; double b = 1e18; int32 k = -1; for (float r : { 2000.f, 15000.f }) { FarNear(p, r, L); for (int32 i : L) for (int32 j = 0; j + 1 < Edges[i].P.Num(); j++) { const FVector2D q = FMath::ClosestPointOnSegment2D(p, Edges[i].P[j], Edges[i].P[j + 1]); const double d = FVector2D::Distance(p, q); if (d < b) { b = d; k = i; s = q; } } if (k >= 0 && b < r) break; } return b < 15000 ? k : -1; };
		// the line is up to 4 m beside the road (atlas.py: simple): where the road itself is here, take that. Far from home what is here is an island, so Nearest did not find it
		auto Exact = [&](int32 k, FVector2D& p) { if (k < 0 || bLines) return k; const FDkEdge& F = Edges[k]; auto Dir = [](const FDkEdge& E, const FVector2D& c, FVector2D& on) { double b = 1e18; FVector2D d(1, 0); for (int32 j = 0; j + 1 < E.P.Num(); j++) { const FVector2D q = FMath::ClosestPointOnSegment2D(c, E.P[j], E.P[j + 1]); const double l = FVector2D::Distance(c, q); if (l < b && E.P[j] != E.P[j + 1]) { b = l; on = q; d = (E.P[j + 1] - E.P[j]).GetSafeNormal() * (E.OneWay < 0 ? -1 : 1); } } return d; };
			FVector2D q = p, at = p; const FVector2D f = Dir(F, p, q); TArray<int32> C; EdgesNear(p, 9, C); double b = 9; int32 o = k; for (int32 i : C) { const FDkEdge& E = Edges[i]; if (E.bFar || !E.bCar || E.Cls != F.Cls || (E.OneWay != 0) != (F.OneWay != 0)) continue; const double c = Dir(E, p, q) | f, l = FVector2D::Distance(p, q); if ((F.OneWay ? c : FMath::Abs(c)) > .8 && l < b) { b = l; o = i; at = q; } } if (o != k) { p = at; exact = true; } return o; };
		if (ea < 0) ea = Exact(Main(From, sa), sa); if (eb < 0 || !Edges[eb].bMain) { FVector2D q; if (const int32 k = Main(To, q); k >= 0) { eb = Exact(k, q); sb = q; } }
	}
	if (ea < 0 || eb < 0) return false;
	auto Time = [&](const FDkEdge& E) { const double pen = E.Cls == TEXT("service") || E.Cls == TEXT("track") ? 2.5 : 1.0; return E.Len / (FMath::Max(10, E.Speed) / 3.6 * .85) * pen + 1.5; };
	auto Along = [](const FDkEdge& E, const FVector2D& p) { double l = 0, bl = 0, bd = 1e18; for (int32 k = 0; k + 1 < E.P.Num(); k++) { const FVector2D s = E.P[k + 1] - E.P[k]; const double L = s.Size(), t = FMath::Clamp(FVector2D::DotProduct(p - E.P[k], s) / FMath::Max(1e-6, s.SizeSquared()), 0.0, 1.0), d = (p - E.P[k] - s * t).Size(); if (d < bd) { bd = d; bl = l + L * t; } l += L; } return bl; };
	auto Part = [](const FDkEdge& E, double a, double b) { TArray<FVector2D> R; const bool rev = a > b; if (rev) Swap(a, b); auto At = [&](double q) { for (int32 k = 0; k + 1 < E.P.Num(); k++) { const double L = (E.P[k + 1] - E.P[k]).Size(); if (q <= L || k + 2 == E.P.Num()) return FMath::Lerp(E.P[k], E.P[k + 1], FMath::Clamp(q / FMath::Max(L, 1e-6), 0.0, 1.0)); q -= L; } return E.P.Last(); }; R.Add(At(a)); double l = 0; for (int32 k = 0; k < E.P.Num(); k++) { if (k) l += (E.P[k] - E.P[k - 1]).Size(); if (l > a + .1 && l < b - .1) R.Add(E.P[k]); } R.Add(At(b)); if (rev) Algo::Reverse(R); return R; };
	const FDkEdge &A = Edges[ea], &B = Edges[eb]; const double la = Along(A, sa), lb = Along(B, sb);
	if (ea == eb && (A.OneWay == 0 || (A.OneWay > 0) == (lb >= la))) { Path = Part(A, la, lb); PE.Add(ea); Mark(ea); }
	else
	{
		TArray<double> G; G.Init(1e18, Nodes.Num()); TArray<int32> Prev; Prev.Init(-1, Nodes.Num()); struct Q { double f; int32 n; bool operator<(const Q& o) const { return f < o.f; } }; TArray<Q> H; auto Heu = [&](int32 n) { return (FVector2D(Nodes[n]) - sb).Size() / 36.0; };
		if (A.OneWay >= 0) { G[A.B] = (A.Len - la) / 10; H.HeapPush({ G[A.B] + Heu(A.B), A.B }); } if (A.OneWay <= 0) { const double g = la / 10; if (g < G[A.A]) { G[A.A] = g; H.HeapPush({ g + Heu(A.A), A.A }); } }
		auto Real = [&](int32 n) { return Out[n].Num() || In[n].Num(); }; double best = 1e18; int32 end = -1; TArray<bool> Done; Done.Init(false, Nodes.Num());
		while (H.Num())
		{
			Q q; H.HeapPop(q); if (q.f >= best) break; if (Done[q.n]) continue; Done[q.n] = true; if (q.n == B.A && B.OneWay >= 0 && G[q.n] + lb / 10 < best) { best = G[q.n] + lb / 10; end = q.n; } if (q.n == B.B && B.OneWay <= 0 && G[q.n] + (B.Len - lb) / 10 < best) { best = G[q.n] + (B.Len - lb) / 10; end = q.n; }
			for (int32 f = 0; f < 2; f++) if (f == 0 || OutFar.IsValidIndex(q.n)) for (int32 e : f ? OutFar[q.n] : Out[q.n]) { const FDkEdge& E = Edges[e]; const int32 m = E.A == q.n ? E.B : E.A; const double g = G[q.n] + Time(E) * (!f ? 1 : Real(E.A) && Real(E.B) ? 4 : 1.05) /* where the real roads have come, not the line on the large map: it cuts corners */; if (g < G[m]) { G[m] = g; Prev[m] = e; H.HeapPush({ g + Heu(m), m }); } }
		}
		if (end < 0) return exact && Route(From, To, Path, PE, Metres, Seconds, bFar, true, Of); TArray<int32> Es; int32 n = end; while (Prev[n] >= 0) { const int32 e = Prev[n]; Es.Add(e); n = Edges[e].A == n ? Edges[e].B : Edges[e].A; } Algo::Reverse(Es);
		Path = Part(A, la, n == A.B && A.OneWay >= 0 ? A.Len : 0); PE.Add(ea); Mark(ea); for (int32 e : Es) { const FDkEdge& E = Edges[e]; if (E.A == n) { for (int32 k = 1; k < E.P.Num(); k++) Path.Add(E.P[k]); n = E.B; } else { for (int32 k = E.P.Num() - 2; k >= 0; k--) Path.Add(E.P[k]); n = E.A; } PE.Add(e); Mark(e); }
		const TArray<FVector2D> L = Part(B, n == B.A ? 0 : B.Len, lb); for (int32 k = 1; k < L.Num(); k++) Path.Add(L[k]); PE.Add(eb); Mark(eb);
	}
	Metres = 0; for (int32 k = 1; k < Path.Num(); k++) Metres += (Path[k] - Path[k - 1]).Size(); Seconds = 0; for (int32 e : PE) { Seconds += Time(Edges[e]); if (bFar && Edges[e].bFar) *bFar = true; } return Path.Num() > 1;
}

int32 FDkNav::Toward(int32 N, int32 Came, const FVector2D& To, float* Sec) const
{
	FVector2D s; const int32 eb = Nearest(To, FVector2D::ZeroVector, 600, true, false, &s, nullptr, FString(), 3); if (eb < 0) return -1; const FDkEdge& B = Edges[eb]; const double la = FVector2D::Distance(s, B.P[0]), lb = FVector2D::Distance(s, B.P.Last()); auto Time = [](const FDkEdge& E) { return E.Len / (FMath::Max(10, E.Speed) / 3.6 * .85) * (E.Cls == TEXT("service") || E.Cls == TEXT("track") ? 2.5 : 1.) + 1.5; };
	struct Q { double f, g; int32 n, First; bool operator<(const Q& o) const { return f < o.f; } }; TArray<Q> H; TMap<int32, double> G; auto Heu = [&](int32 n) { return (FVector2D(Nodes[n]) - s).Size() / 36.; }; H.HeapPush({ Heu(N), 0, N, -1 }); G.Add(N, 0); double best = 1e18; int32 R = -1; TSet<int32> Done;
	while (H.Num()) { Q q; H.HeapPop(q); if (q.f >= best) break; if (Done.Contains(q.n)) continue; Done.Add(q.n); const double u = eb == Came && q.n == N ? 6 : 0; if (q.n == B.A && B.OneWay >= 0 && q.g + la / 10 + u < best) { best = q.g + la / 10 + u; R = q.First < 0 ? eb : q.First; } if (q.n == B.B && B.OneWay <= 0 && q.g + lb / 10 + u < best) { best = q.g + lb / 10 + u; R = q.First < 0 ? eb : q.First; }
		for (int32 e : Out[q.n]) { const FDkEdge& E = Edges[e]; const int32 m = E.A == q.n ? E.B : E.A; const double g = q.g + Time(E) + (e == Came && q.n == N ? 6 : 0); const double* o = G.Find(m); if (!o || g < *o) { G.Add(m, g); H.HeapPush({ g + Heu(m), g, m, q.First < 0 ? e : q.First }); } } }
	if (Sec) *Sec = float(best); return R;
}

TArray<FDkPlace> FDkNav::Search(const FString& Q0, int32 Max) const
{
	const FString Q = Q0.TrimStartAndEnd(); TArray<FDkPlace> R; if (Q.Len() < 2) return R; TArray<TPair<int32, int32>> S;
	for (int32 i = 0; i < Places.Num(); i++) { const FString& L = Places[i].Label; const int32 at = L.Find(Q, ESearchCase::IgnoreCase); if (at < 0) continue; const TCHAR nx = at + Q.Len() < L.Len() ? L[at + Q.Len()] : TCHAR(','); S.Add({ (at ? 1000 : 0) + (FChar::IsAlnum(nx) ? 500 : 0) + L.Len(), i }); }
	S.Sort([](const auto& a, const auto& b) { return a.Key < b.Key; }); for (int32 i = 0; i < FMath::Min(Max, S.Num()); i++) R.Add(Places[S[i].Value]); return R;
}
