#include "DkBreak.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DkWorld.h"
#include "ProceduralMeshComponent.h"

static TArray<TWeakObjectPtr<UStaticMeshComponent>> GLoose; // oldest first
static constexpr int32 MaxLoose = 520; static constexpr float LampCd = 2.2f;

ADkHouse::ADkHouse()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root")); Vis = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Vis")); Vis->SetupAttachment(RootComponent); Vis->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}
void ADkHouse::Init(TSharedPtr<FDkHouse> H, const FVector& Origin, const FVector& Near)
{
	D = H; Org = Origin; { ADkWorld* W = ADkWorld::Get(this); const FColor BC = D->Wall == EDkMat::Brick ? D->WallCol : FColor(96, 40, 24), Li(170, 164, 152); // have the loose pieces ready before they are needed
		for (const FColor& C : { BC, Li }) { W->BoxMesh(FVector(22.8, 10.8, 5.4), EDkMat::Concrete, C); W->BoxMesh(FVector(12, 10.8, 5.4), EDkMat::Concrete, C); W->BoxMesh(FVector(34, 10.8, 19), D->Wall == EDkMat::Brick ? EDkMat::Brick : EDkMat::Concrete, C); } for (int32 g = 0; g < 6; g++) W->BoxMesh(FVector(8 + 6 * (g % 3), .6, 7 + 5 * (g % 2)), EDkMat::Glass, FColor(40, 52, 56)); W->BoxMesh(FVector(60, 2.2, 14), EDkMat::Wood, D->WallCol); }
	 Rnd.Initialize(Index * 7919 + Tile.X); SetActorLocation(Origin); D->M.GetKeys(Order); for (EDkMat m : Order) Show(m); Solid(nullptr);
	TArray<FDkFurniture> F = D->Items; auto W = [&](const FDkFurniture& f) { return Origin + FVector(f.P.X * 100, -f.P.Y * 100, f.P.Z * 100); }; F.Sort([&](const FDkFurniture& a, const FDkFurniture& b) { return FVector::DistSquared2D(W(a), Near) < FVector::DistSquared2D(W(b), Near); }); for (int32 i = 0; i < FMath::Min(F.Num(), 28); i++) if (FVector::Dist2D(W(F[i]), Near) < 1900) Queue.Add(F[i]);
	int32 n = 0; TArray<FVector> At; for (const FDkFurniture& f : F) { FVector p = W(f); p.Z = FMath::Min(D->Eave - .35f, D->Floor + 2.2f) * 100; bool far = true; for (const FVector& q : At) far &= FVector::Dist2D(p, q) > 420; if (!far || n >= 5 || FVector::Dist2D(p, Near) > 1500) continue; n++; At.Add(p); // ceiling lamps, one to each part of the room
		UPointLightComponent* L = NewObject<UPointLightComponent>(this); L->SetupAttachment(RootComponent); L->SetWorldLocation(p); L->IntensityUnits = ELightUnits::Candelas; L->SetIntensity(LampCd); L->SetAttenuationRadius(750); L->SetSourceRadius(12); L->bUseTemperature = true; L->Temperature = 3600; L->SetCastShadows(n <= 1); L->RegisterComponent(); }
	if (D->Floor - D->Low > 1.3f) { int32 k = 0; auto Bulb = [&](const FVector& P) { if (k++ >= 4) return; UPointLightComponent* U = NewObject<UPointLightComponent>(this); U->SetupAttachment(RootComponent); U->SetWorldLocation(FVector(P.X, P.Y, (D->Floor - .5f) * 100)); U->IntensityUnits = ELightUnits::Candelas; U->SetIntensity(9); U->SetAttenuationRadius(1300); U->bUseTemperature = true; U->Temperature = 3300; U->SetCastShadows(false); U->RegisterComponent(); }; Bulb(Near); for (const FVector& p : At) Bulb(p); } // the cellar under a house on a slope
}
void ADkHouse::Tick(float Dt) { Super::Tick(Dt); const double t = FPlatformTime::Seconds(); while (Queue.Num() && FPlatformTime::Seconds() - t < .003) { Furnish(Queue[0]); Queue.RemoveAt(0); } }
static void Push(UProceduralMeshComponent* C, int32 Id, const FDkSection& S, bool bCol)
{
	if (!S.I.Num()) { C->ClearMeshSection(Id); return; } TArray<int32> Map; Map.Init(-1, S.P.Num()); TArray<FVector> P, N; TArray<FVector2D> U; TArray<FColor> K; TArray<FProcMeshTangent> T; TArray<int32> I; I.Reserve(S.I.Num());
	for (int32 v : S.I) { if (Map[v] < 0) { Map[v] = P.Add(FVector(S.P[v])); if (!bCol) { N.Add(FVector(S.N[v])); U.Add(FVector2D(S.UV[v])); K.Add(FLinearColor(S.C[v].R / 255.f, S.C[v].G / 255.f, S.C[v].B / 255.f, S.C[v].A / 255.f).ToFColor(true)); /* same encoding as the static meshes, or the house changes colour when it opens */ T.Add(FProcMeshTangent(FVector(S.T[v]), false)); } } I.Add(Map[v]); }
	C->CreateMeshSection(Id, P, I, N, U, K, T, bCol);
}
void ADkHouse::Show(EDkMat M) { const int32 i = Order.Find(M); Push(Vis, i, D->M[M], false); Vis->SetMaterial(i, ADkWorld::Get(this)->Mat(M)); }
static FIntPoint CellOf(const FVector3f& p) { return FIntPoint(FMath::FloorToInt(p.X / 250), FMath::FloorToInt(p.Y / 250)); }
void ADkHouse::Solid(const TSet<FIntPoint>* Dirty)
{ // walls in cells of 2.5 m, so that only the damaged part has to be cooked again; floor and roof never change
	const EDkMat Inner = D->Wall != EDkMat::Plaster ? EDkMat::Plaster : EDkMat::Concrete; const FIntPoint Fixed(MAX_int32, 0); struct FC { TArray<FVector> V; TArray<int32> I; }; TMap<FIntPoint, FC> C; if (Dirty) for (const FIntPoint& k : *Dirty) C.Add(k);
	for (const auto& K : D->M)
	{
		if (K.Key == EDkMat::Trim || K.Key == EDkMat::Metal) continue; const FDkSection& S = K.Value; const bool wall = K.Key == D->Wall || K.Key == Inner || K.Key == EDkMat::Glass; if (Dirty && !wall) continue;
		for (int32 k = 0; k + 2 < S.I.Num(); k += 3) { const FVector3f a = S.P[S.I[k]], b = S.P[S.I[k + 1]], c = S.P[S.I[k + 2]]; const FIntPoint q = wall && FMath::Abs(S.N[S.I[k]].Z) < .9f ? CellOf((a + b + c) / 3) : Fixed; FC* X = Dirty ? C.Find(q) : &C.FindOrAdd(q); if (!X) continue; const int32 v = X->V.Num(); X->V.Append({ FVector(a), FVector(b), FVector(c) }); X->I.Append({ v, v + 1, v + 2 }); }
	}
	for (auto& X : C)
	{
		UProceduralMeshComponent* P; if (const int32* i = CellAt.Find(X.Key)) P = Cols[*i]; else { P = NewObject<UProceduralMeshComponent>(this); P->bUseComplexAsSimpleCollision = true; P->SetVisibility(false); P->SetCollisionProfileName(TEXT("BlockAll")); P->SetupAttachment(RootComponent); P->RegisterComponent(); CellAt.Add(X.Key, Cols.Add(P)); }
		P->bUseAsyncCooking = !Dirty; if (X.Value.I.Num()) P->CreateMeshSection(0, X.Value.V, X.Value.I, {}, {}, {}, {}, true); else P->ClearAllMeshSections();
	}
}
UStaticMeshComponent* ADkHouse::Piece(const FVector& Cm, EDkMat M, FColor C, const FTransform& X)
{
	UStaticMeshComponent* P = NewObject<UStaticMeshComponent>(this); P->SetStaticMesh(ADkWorld::Get(this)->BoxMesh(Cm, M, C)); P->SetMobility(EComponentMobility::Movable); P->SetCollisionProfileName(TEXT("BlockAllDynamic")); P->SetVisibleInRayTracing(false); P->SetWorldTransform(X); P->RegisterComponent(); return P;
}
void ADkHouse::Loose(UStaticMeshComponent* P, const FVector& V, float Spin)
{
	P->SetCollisionProfileName(TEXT("PhysicsActor")); P->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore); /* rubble must not press anybody through the ground */ P->SetSimulatePhysics(true); P->BodyInstance.SetMaxDepenetrationVelocity(250); P->SetPhysicsLinearVelocity(V); P->SetPhysicsAngularVelocityInDegrees(Rnd.VRand() * Spin); GLoose.Add(P);
	while (GLoose.Num() > MaxLoose) { if (GLoose[0].IsValid()) GLoose[0]->DestroyComponent(); GLoose.RemoveAt(0); }
}
void ADkHouse::Furnish(const FDkFurniture& F)
{
	FItem It; const FTransform B(FRotator(0, -FMath::RadiansToDegrees(F.Yaw), 0), Org + FVector(F.P.X * 100, -F.P.Y * 100, F.P.Z * 100)); It.C = B.GetLocation() + FVector(0, 0, 45);
	auto Add = [&](FVector c, FVector s, EDkMat M, FColor C) { It.Parts.Add(Piece(s, M, C, FTransform(FQuat::Identity, c) * B)); It.R = FMath::Max(It.R, float(c.Size2D() + s.Size2D() / 2)); }; const FString K = F.Kind.ToString(); const FColor Oak(92, 58, 28), Pine(140, 98, 52), White(190, 188, 180), Dark(24, 22, 21), Cloth = Rnd.FRand() < .5f ? FColor(46, 58, 74) : FColor(92, 78, 62); const EDkMat Wd = EDkMat::Wood, Pl = EDkMat::Concrete;
	auto Table = [&](float L, float W, float H, FColor C) { for (int32 i = 0; i < 5; i++) Add(FVector(0, (i - 2) * W / 5, H), FVector(L, W / 5 - .4f, 3.2f), Wd, C); for (int32 x = -1; x <= 1; x += 2) for (int32 y = -1; y <= 1; y += 2) Add(FVector(x * (L / 2 - 7), y * (W / 2 - 7), (H - 1.8f) / 2), FVector(6, 6, H - 1.8f), Wd, C); };
	auto Chair = [&](float x, float y, float s) { Add(FVector(x, y, 45), FVector(42, 42, 3), Wd, Pine); Add(FVector(x, y + s * 20, 70), FVector(42, 3, 44), Wd, Pine); for (int32 a = -1; a <= 1; a += 2) for (int32 b = -1; b <= 1; b += 2) Add(FVector(x + a * 18, y + b * 18, 21.7), FVector(4, 4, 43.4), Wd, Pine); };
	if (K == TEXT("table")) { Table(170, 88, 74, Oak); Chair(-42, 66, 1); Chair(42, 66, 1); Chair(-42, -66, -1); Chair(42, -66, -1); }
	else if (K == TEXT("coffee")) Table(110, 60, 46, Pine);
	else if (K == TEXT("bed")) { Add(FVector(0, 0, 20), FVector(204, 144, 26), Wd, Pine); Add(FVector(0, 0, 43), FVector(200, 140, 19), Pl, White); Add(FVector(-104, 0, 55), FVector(5, 146, 110), Wd, Pine); for (int32 s = -1; s <= 1; s += 2) Add(FVector(-76, s * 35, 59), FVector(42, 60, 12), Pl, White); }
	else if (K == TEXT("sofa")) { Add(FVector(0, 0, 21), FVector(196, 82, 40), Pl, Cloth); Add(FVector(0, 34, 62), FVector(196, 16, 42), Pl, Cloth); for (int32 s = -1; s <= 1; s += 2) Add(FVector(s * 91, -6, 51), FVector(14, 66, 20), Pl, Cloth); }
	else if (K == TEXT("tv")) { Add(FVector(0, 6, 24), FVector(150, 42, 48), Wd, White); Add(FVector(0, 8, 86), FVector(122, 5, 70), EDkMat::Glass, Dark); }
	else if (K == TEXT("crate")) { for (int32 i = 0; i < 2; i++) Add(FVector(0, 0, 25 + i * 50.5), FVector(70, 50, 50), Wd, i ? Pine : Oak); }
	else { const bool cup = K == TEXT("cupboard"); const float W = cup ? 110 : 90, H = cup ? 200 : 180, Dp = cup ? 50 : 30; const FColor C = cup ? White : Oak; for (int32 s = -1; s <= 1; s += 2) Add(FVector(s * W / 2, 0, H / 2), FVector(2.4, Dp, H), Wd, C); for (int32 i = 0; i < 6; i++) Add(FVector(0, 0, 2 + i * (H - 4) / 5), FVector(W - 3, Dp - 2, 2.4), Wd, C);
		if (!cup) for (int32 i = 0; i < 5; i++) for (int32 b = 0; b < 4; b++) { const float h = Rnd.FRandRange(18, 27), w = Rnd.FRandRange(6, 15); Add(FVector(-W / 2 + 14 + b * 19, 0, 3.4 + i * (H - 4) / 5 + h / 2), FVector(FMath::RoundToInt(w / 4) * 4, 20, FMath::RoundToInt(h / 4) * 4), Pl, FColor(40 + 40 * (b % 3), 30 + 25 * ((i + b) % 4), 40 + 30 * (i % 3))); } }
	Items.Add(MoveTemp(It));
}
bool ADkHouse::Hit(const FDkRam& R, const FVector& P, float Extra) const
{
	const FVector q = P - R.Pos; const double f = q | R.Dir, s = FMath::Abs(FVector::CrossProduct(R.Dir, q).Z), z = P.Z - R.Ground; if (z < -150 || f < -260 || f > R.Ahead + Extra) return false; const uint32 h = GetTypeHash(FIntVector(FMath::FloorToInt(P.X / 11), FMath::FloorToInt(P.Y / 11), FMath::FloorToInt(P.Z / 7.5))); const float n = (h % 1000) / 1000.f; // ragged, but the same every time
	if (s > R.Half + 6 + n * 26) return false; return z < R.Top + n * 26 + 50 * FMath::Max(0., 1 - s / R.Half); // the bricks above the opening come down in an arch
}
FBox ADkHouse::Bounds() const { return Vis ? Vis->Bounds.GetBox() : FBox(GetActorLocation(), GetActorLocation()); }
float ADkHouse::Smash(const FDkRam& R, bool bWalls, int32& Bodies)
{
	Bodies = 0; const double sp = R.Vel.Size(); auto Fling = [&](const FVector& P) { const double side = FVector::CrossProduct(R.Dir, P - R.Pos).Z; return R.Vel * Rnd.FRandRange(.35f, 1.05f) + FVector(-R.Dir.Y, R.Dir.X, 0) * (side * Rnd.FRandRange(.5f, 1.8f)) + FVector(0, 0, Rnd.FRandRange(0, .28f) * sp) + Rnd.VRand() * sp * .1f; };
	for (int32 i = Items.Num() - 1; i >= 0; i--)
	{ // furniture falls apart into its boards when the car, or the wall in front of the car, reaches it
		FItem& F = Items[i]; const FVector q = F.C - R.Pos; const double f = q | R.Dir, s = FMath::Abs(FVector::CrossProduct(R.Dir, q).Z); if (f < -260 - F.R || f > R.Ahead + F.R + 20 || s > R.Half + F.R) continue;
		for (auto& P : F.Parts) if (P.IsValid()) { const FVector L = P->GetComponentLocation(); const double d = FMath::Abs(FVector::CrossProduct(R.Dir, L - R.Pos).Z); Loose(P.Get(), Fling(L) * (d < R.Half + 25 ? .85 : .3), float(sp * .35)); Bodies++; } Items.RemoveAtSwap(i);
	}
	if (!bWalls) return 0; float Kg = 0, Lost = 0; const float Dens = D->Wall == EDkMat::Wood || D->Wall == EDkMat::Cladding ? 28 : 200; TSet<TPair<FIntVector, FIntVector>> Cut; auto Key = [](const FVector3f& p) { return FIntVector(FMath::RoundToInt(p.X * 2), FMath::RoundToInt(p.Y * 2), FMath::RoundToInt(p.Z * 2)); }; auto Edge = [&](const FVector3f& a, const FVector3f& b) { const FIntVector x = Key(a), y = Key(b); return x.X != y.X ? (x.X < y.X ? MakeTuple(x, y) : MakeTuple(y, x)) : x.Y != y.Y ? (x.Y < y.Y ? MakeTuple(x, y) : MakeTuple(y, x)) : (x.Z < y.Z ? MakeTuple(x, y) : MakeTuple(y, x)); };
	const EDkMat Inner = D->Wall != EDkMat::Plaster ? EDkMat::Plaster : EDkMat::Concrete; TSet<FIntPoint> Dirty; struct FBit { FVector P, N; float A; int32 Kind; }; TArray<FBit> Bits; const FVector3f o(Org);
	for (EDkMat M : { D->Wall, Inner, EDkMat::Glass, EDkMat::Trim })
	{
		FDkSection* S = D->M.Find(M); if (!S) continue; TArray<int32> Keep; Keep.Reserve(S->I.Num()); bool any = false;
		for (int32 k = 0; k + 2 < S->I.Num(); k += 3)
		{
			const FVector3f a = S->P[S->I[k]], b = S->P[S->I[k + 1]], c = S->P[S->I[k + 2]]; const FVector3f n = S->N[S->I[k]]; const FVector P = FVector(a + b + c) / 3 + Org; if ((FMath::Abs(n.Z) > .9f && (M == Inner || M == EDkMat::Wood)) || !Hit(R, P, M == Inner ? 40 : 0)) { Keep.Append({ S->I[k], S->I[k + 1], S->I[k + 2] }); continue; }
			any = true; Dirty.Add(CellOf((a + b + c) / 3)); const float A = FVector3f::CrossProduct(b - a, c - a).Size() / 20000; if (M == D->Wall && S->UV1[S->I[k]].X < .5f) { Cut.Add(Edge(a, b)); Cut.Add(Edge(b, c)); Cut.Add(Edge(c, a)); } if (S->UV1[S->I[k]].X > .5f) continue; if (M == EDkMat::Glass) Bits.Add({ P, FVector(n), A, 1 }); else if (M != EDkMat::Trim) { Lost += A; Kg += A * (M == Inner ? .45f : 1.f) * Dens; /* the inner leaf is usually light concrete */ Bits.Add({ P, FVector(n), A, M == Inner ? 2 : 0 }); }
		}
		if (!any) continue; S->I = MoveTemp(Keep);
		if (M == D->Wall)
		{ // close the broken edge between the outer and the inner leaf
			const float L = FDkHouse::Leaf * 100; const int32 n = S->I.Num(); for (int32 k = 0; k < n; k += 3) { if (S->UV1[S->I[k]].X > .5f) continue; const FVector3f N = S->N[S->I[k]]; if (FMath::Abs(N.Z) > .1f) continue; for (int32 e = 0; e < 3; e++) { const FVector3f a = S->P[S->I[k + e]], b = S->P[S->I[k + (e + 1) % 3]]; if (!Cut.Contains(Edge(a, b))) continue; const FColor C = FColor(uint8(D->WallCol.R * .8f), uint8(D->WallCol.G * .75f), uint8(D->WallCol.B * .7f)); const FVector3f t = (b - a).GetSafeNormal(), q = FVector3f::CrossProduct(N, t).GetSafeNormal(); Dirty.Add(CellOf((a + b) / 2 - N * L / 2)); const int32 v = S->P.Num(); const float l = (b - a).Size() / 100;
				for (int32 j = 0; j < 4; j++) { S->P.Add((j == 0 || j == 3 ? a : b) - N * (j > 1 ? L : 0)); S->N.Add(q); S->T.Add(t); S->UV.Add(FVector2f(j == 0 || j == 3 ? 0 : l, j > 1 ? .3f : 0)); S->UV1.Add(FVector2f(1, 0)); S->C.Add(C); } S->I.Append({ v, v + 1, v + 2, v, v + 2, v + 3, v, v + 2, v + 1, v, v + 3, v + 2 }); } }
		}
		Show(M);
	}
	if (!Bits.Num()) return 0; const double t0 = FPlatformTime::Seconds(); Solid(&Dirty); const double t1 = FPlatformTime::Seconds(); Area += Lost; const bool brick = D->Wall == EDkMat::Brick || D->Wall == EDkMat::Plaster || D->Wall == EDkMat::Concrete; int32 n = 0, g = 0; const FColor BC = D->Wall == EDkMat::Brick ? D->WallCol : FColor(96, 40, 24);
	const float want = Lost * 62, per = FMath::Min(1.f, 230 / FMath::Max(want, 1.f));
	for (const FBit& B : Bits)
	{
		const FQuat Q = FRotationMatrix::MakeFromXZ(FVector::CrossProduct(FVector::UpVector, B.N), FVector::UpVector).ToQuat(); if (B.Kind == 1) { for (int32 i = 0; i < 2 && g < 60; i++, g++) Loose(Piece(FVector(8 + 6 * (g % 3), .6, 7 + 5 * (g % 2)), EDkMat::Glass, FColor(40, 52, 56), FTransform(Q, B.P + Rnd.VRand() * 9)), Fling(B.P) * .8, 700); continue; }
		const float w = B.A * 62 * per; const int32 k = int32(w) + (Rnd.FRand() < FMath::Frac(w)); for (int32 i = 0; i < k; i++, n++) { const FVector P = B.P + Q.RotateVector(FVector(Rnd.FRandRange(-10, 10), Rnd.FRandRange(-3, 3), Rnd.FRandRange(-8, 8))) - B.N * 6; const bool lump = brick && n % 9 == 0;
			Loose(brick ? Piece(lump ? FVector(34, 10.8, 19) : n % 4 ? FVector(22.8, 10.8, 5.4) : FVector(12, 10.8, 5.4), lump && D->Wall == EDkMat::Brick ? EDkMat::Brick : EDkMat::Concrete, B.Kind == 2 && n % 3 == 0 ? FColor(170, 164, 152) : BC, FTransform(Q, P)) : Piece(FVector(60, 2.2, 14), EDkMat::Wood, D->WallCol, FTransform(Q, P)), Fling(P), float(sp * .5)); }
	}
	Bodies += n + g; UE_LOG(LogTemp, Display, TEXT("DK smash: collision %.0f ms, pieces %.0f ms"), (t1 - t0) * 1000, (FPlatformTime::Seconds() - t1) * 1000); return Kg;
}
