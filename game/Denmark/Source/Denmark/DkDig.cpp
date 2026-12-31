#include "DkDig.h"
#include "DkAnim.h"
#include "DkGame.h"
#include "DkGeo.h"
#include "DkGirl.h"
#include "DkMesh.h"
#include "DkPawns.h"
#include "DkWorld.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "PhysicsEngine/BodySetup.h"
#include "ProceduralMeshComponent.h"

using P3 = FVector3f; static constexpr uint8 Nature = 255; static constexpr int32 Earth = 100, Side = 20, Plot64 = 64;
static TSet<FIntPoint> DigCut, DigOpen; static TMap<TWeakObjectPtr<const UPrimitiveComponent>, int32> DigBare; // game thread only: a tile gets its copy when its building starts
static FIntPoint TileOf(const FIntPoint& F) { return FIntPoint(FMath::FloorToInt(F.X / 25.), FMath::FloorToInt(F.Y / 25.)); }
TSet<int32> FDkDigStore::Cut(const FIntPoint& T) { TSet<int32> S; for (const FIntPoint& f : DigCut) if (TileOf(f) == T) S.Add(f.X - T.X * 25 + 25 * (f.Y - T.Y * 25)); for (const FIntPoint& c : DigOpen) if (FMath::FloorToInt(c.X / 500.) == T.X && FMath::FloorToInt(c.Y / 500.) == T.Y) S.Add(1000 + c.X - T.X * 500 + 500 * (c.Y - T.Y * 500)); return S; }
bool FDkDigStore::Open(const FVector2D& E) { return DigOpen.Num() && DigOpen.Contains(FIntPoint(FMath::FloorToInt(E.X), FMath::FloorToInt(E.Y))); }
TArray<FIntPoint> FDkDigStore::Holes(const FIntPoint& T) { TArray<FIntPoint> R; for (const FIntPoint& c : DigOpen) if (FMath::FloorToInt(c.X / 500.) == T.X && FMath::FloorToInt(c.Y / 500.) == T.Y) R.Add(c); return R; }
void FDkDigStore::Hole(const FIntPoint& C, bool b) { if (b) DigOpen.Add(C); else DigOpen.Remove(C); }
void FDkDigStore::Set(const FIntPoint& F, bool b) { if (b) DigCut.Add(F); else DigCut.Remove(F); }
void FDkDigStore::Clear() { DigCut.Empty(); DigOpen.Empty(); DigBare.Empty(); }
int32 FDkDigStore::Bare(const UPrimitiveComponent* C) { const int32* n = DigBare.Find(C); return n ? *n : 0; }

static FColor DigCol(int32 r, int32 g, int32 b, uint8 a = 0) { FColor C = FLinearColor::FromSRGBColor(FColor(r, g, b)).ToFColor(false); C.A = a; return C; }
struct FDkStuff { const TCHAR* Name; EDkMat M; FColor C; float Hard; };
static const FDkStuff& Stuff(int32 K)
{ // 1 to 10; what is dug up is 0
	static const FDkStuff S[] = { { TEXT("Jord"), EDkMat::Terrain, FColor(98, 72, 50), .3f }, { TEXT("Tr\u00e6"), EDkMat::Wood, FColor(168, 124, 78), .5f }, { TEXT("Mursten"), EDkMat::Brick, FColor(158, 74, 54), .8f }, { TEXT("Beton"), EDkMat::Concrete, FColor(168, 166, 160), 1.f }, { TEXT("Glas"), EDkMat::Glass, FColor(150, 190, 205), .25f }, { TEXT("Hvid puds"), EDkMat::Plaster, FColor(232, 230, 222), .6f }, { TEXT("Tagtegl"), EDkMat::RoofTile, FColor(172, 78, 48), .6f }, { TEXT("Fliser"), EDkMat::Paving, FColor(150, 148, 144), .9f }, { TEXT("Str\u00e5"), EDkMat::Thatch, FColor(170, 146, 98), .3f }, { TEXT("Falur\u00f8dt tr\u00e6"), EDkMat::Wood, FColor(128, 36, 28), .5f } }; return S[FMath::Clamp(K - 1, 0, 9)];
}
const TCHAR* ADkDig::Kind(int32 K) { return Stuff(K + 1).Name; }
FLinearColor ADkDig::Colour(int32 K) { return FLinearColor(Stuff(K + 1).C); }
static FIntPoint Reg(int32 x, int32 y) { return FIntPoint(FMath::FloorToInt(double(x) / Side), FMath::FloorToInt(double(y) / Side)); }

ADkDig::ADkDig() { PrimaryActorTick.bCanEverTick = true; SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root"))); }
ADkDig* ADkDig::Get(const UObject* C) { for (TActorIterator<ADkDig> I(C->GetWorld()); I; ++I) return *I; return nullptr; }
void ADkDig::EndPlay(const EEndPlayReason::Type R) { if (bOwn && bSave) Save(); FDkDigStore::Clear(); Super::EndPlay(R); }

bool ADkDig::High(double X, double Y, double& Z) const { ADkWorld* W = ADkWorld::Get(this); return W && W->Ground(FVector2D(X, Y), Z); }
/** The highest cell of a column that is earth: the ground lies half a metre to one and a half above its floor. */
int32 ADkDig::Top(int32 X, int32 Y) const { double z; return High(X + .5, Y + .5, z) ? FMath::FloorToInt(z - .5) : -100000; }
int32 ADkDig::At(const FIntVector& C) const { if (const uint8* q = Cells.Find(C)) return *q; return C.Z <= Top(C.X, C.Y) ? Earth : 0; }
bool ADkDig::Gone(int32 X, int32 Y) const { return Cols.Contains(FIntPoint(X, Y)) && Cells.Contains(FIntVector(X, Y, Top(X, Y))); }
bool ADkDig::InHole(const FVector& P) const
{
	const FVector2D E = DkGeo::ToEN(P); const int32 x = FMath::FloorToInt(E.X), y = FMath::FloorToInt(E.Y); for (int32 j = -1; j <= 1; j++) for (int32 i = -1; i <= 1; i++) if (Cols.Contains(FIntPoint(x + i, y + j))) return true; return false;
}
void ADkDig::Set(const FIntVector& C, uint8 What)
{
	const FIntPoint c(C.X, C.Y); if (What == Nature) { Cells.Remove(C); if (TArray<int32>* A = Cols.Find(c)) { A->Remove(C.Z); if (!A->Num()) Cols.Remove(c); } } else { Cells.Add(C, What); Cols.FindOrAdd(c).AddUnique(C.Z); }
	for (int32 i = -1; i <= 1; i++) { Dirty.Add(Reg(C.X + i, C.Y)); Dirty.Add(Reg(C.X, C.Y + i)); } bSave = bSpots = true; FDkDigStore::Hole(c, Gone(c.X, c.Y)); Sunk.FindOrAdd(FIntPoint(FMath::FloorToInt(C.X / 500.), FMath::FloorToInt(C.Y / 500.))) |= bLive; if (ADkWorld* W = ADkWorld::Get(this)) for (int32 j = 0; j < 2; j++) for (int32 i = 0; i < 2; i++) W->Mow(FVector2D(C.X + i, C.Y + j));
}
void ADkDig::Do(const FIntVector& C, uint8 What)
{ // here at once, for the others when the server has said yes
	TGuardValue<bool> Lv(bLive, true); 	const uint8* o = Cells.Find(C); if ((o ? *o : Nature) == What) return; if (bShared) { const double t = FPlatformTime::Seconds(); if (FWait* w = Wait.Find(C)) { w->What = What; w->At = t; w->Sent = 0; } else Wait.Add(C, FWait{ What, o ? *o : Nature, o != nullptr, t, 0 }); } Set(C, What);
}
uint32 ADkDig::Land(int32 X, int32 Y, uint32 From, uint32 Upto, const FDkCell* C, int32 N)
{
	uint32& n = Have.FindOrAdd(FIntPoint(X, Y)); if (From != n) return n; TGuardValue<bool> Lv(bLive, From > 0); if (!From) { TArray<FIntVector> Old; for (const auto& q : Cells) if (FMath::FloorToInt(double(q.Key.X) / Plot64) == X && FMath::FloorToInt(double(q.Key.Y) / Plot64) == Y && !Wait.Contains(q.Key)) Old.Add(q.Key); for (const FIntVector& q : Old) Set(q, Nature); }
	for (int32 i = 0; i < N; i++) { const FIntVector c(C[i].X, C[i].Y, C[i].Z); if (C[i].What > 15 && C[i].What != Nature || FMath::FloorToInt(double(c.X) / Plot64) != X || FMath::FloorToInt(double(c.Y) / Plot64) != Y) continue; if (const FWait* w = Wait.Find(c)) { if (w->What != C[i].What) continue; Wait.Remove(c); } Set(c, C[i].What); } n = Upto; return n;
}
void ADkDig::Joined(bool bOther) { if (bOther) Empty(); Have.Empty(); }
void ADkDig::Empty() { for (auto& m : Mesh) if (m.Value) m.Value->DestroyComponent(); for (const auto& c : Cols) { FDkDigStore::Hole(c.Key, false); Sunk.FindOrAdd(FIntPoint(FMath::FloorToInt(c.Key.X / 500.), FMath::FloorToInt(c.Key.Y / 500.))); } bSpots = true; Mesh.Empty(); Cells.Empty(); Cols.Empty(); Wait.Empty(); Have.Empty(); Dirty.Empty(); for (const FIntPoint& R : Held.Array()) { Leave(R); if (bOut) Take(R); } }
void ADkDig::Take(const FIntPoint& R) { if (Held.Contains(R)) return; Held.Add(R); FDkDigStore::Set(R, true); Dirty.Add(R); if (ADkWorld* W = ADkWorld::Get(this)) W->Redo(TileOf(R)); }
void ADkDig::Leave(const FIntPoint& R) { Held.Remove(R); FDkDigStore::Set(R, false); if (ADkWorld* W = ADkWorld::Get(this)) W->Redo(TileOf(R)); }
void ADkDig::Fields(ADkPlayerController* PC)
{ // the ground round somebody with a spade is taken over before it is needed, and given back when nothing was done to it
	ADkWorld* W = ADkWorld::Get(this); const FVector2D E = PC->EN(); if (bOut && PC->GetPawn() == PC->Man()) for (int32 j = -1; j <= 1; j++) for (int32 i = -1; i <= 1; i++) Take(Reg(FMath::FloorToInt(E.X + i * 9), FMath::FloorToInt(E.Y + j * 9)));
	for (const FIntPoint& R : Held.Array()) { if (((FVector2D(R) + .5) * Side - E).Size() < (bOut ? 60 : 15)) continue; bool any = false; for (int32 y = 0; y < Side && !any; y++) for (int32 x = 0; x < Side && !any; x++) any = Gone(R.X * Side + x, R.Y * Side + y); if (!any) Leave(R); }
	for (auto It = Land_.CreateIterator(); It; ++It) { UProceduralMeshComponent* P = It->Value; const bool cut = W->IsCut(It->Key); if (!P || !Held.Contains(It->Key) && !cut) { if (P) P->DestroyComponent(); It.RemoveCurrent(); continue; } if (P->IsVisible() != cut) { P->SetVisibility(cut); P->SetCollisionEnabled(cut ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision); } }
}
static void Fill(UProceduralMeshComponent* P, const FDkMeshes& M, ADkWorld* W, int32& i)
{
	for (const auto& s : M) { const FDkSection& S = s.Value; if (!S.I.Num()) continue; TArray<FVector> V, N; TArray<FVector2D> U; TArray<FProcMeshTangent> G; V.Reserve(S.P.Num()); N.Reserve(S.P.Num()); U.Reserve(S.P.Num()); G.Reserve(S.P.Num()); for (int32 j = 0; j < S.P.Num(); j++) { V.Add(FVector(S.P[j])); N.Add(FVector(S.N[j])); U.Add(FVector2D(S.UV[j])); G.Add(FProcMeshTangent(FVector(S.T[j]), false)); } TArray<FColor> K; K.Reserve(S.C.Num()); for (const FColor& c : S.C) { FColor q = FLinearColor(c.R / 255.f, c.G / 255.f, c.B / 255.f).ToFColor(true); q.A = c.A; K.Add(q); } /* as it happens to the colours of a tile when it is built: otherwise the field is darker than what is round it */ P->CreateMeshSection(i, V, S.I, N, U, K, G, false); P->SetMaterial(i++, W->Mat(s.Key)); }
}
/** What one can stand on, as one unseen section: every section with collision would be cooked anew for each that follows. */
static void Firm(UProceduralMeshComponent* P, const FDkSection& S, int32& i) { if (!S.I.Num()) return; TArray<FVector> V; V.Reserve(S.P.Num()); for (const FVector3f& p : S.P) V.Add(FVector(p)); P->CreateMeshSection(i, V, S.I, {}, {}, {}, {}, true); P->SetMeshSectionVisible(i++, false); }
static FString OwnFile() { return FPaths::ProjectSavedDir() / TEXT("DkDig.bin"); }
void ADkDig::Save() { TArray<uint8> B; for (const auto& q : Cells) { const FDkCell c{ q.Key.X, q.Key.Y, int16(q.Key.Z), q.Value, 0 }; B.Append((const uint8*)&c, sizeof c); } const FString F = OwnFile(); if (FFileHelper::SaveArrayToFile(B, *(F + TEXT(".new")))) IFileManager::Get().Move(*F, *(F + TEXT(".new"))); bSave = false; }
void ADkDig::Load() { TArray<uint8> B; if (!FFileHelper::LoadFileToArray(B, *OwnFile(), FILEREAD_Silent)) return; for (int32 i = 0; i + int32(sizeof(FDkCell)) <= B.Num(); i += sizeof(FDkCell)) { FDkCell c; FMemory::Memcpy(&c, B.GetData() + i, sizeof c); if (c.What < 16) Set(FIntVector(c.X, c.Y, c.Z), c.What); } bSave = false; UE_LOG(LogTemp, Display, TEXT("DK dig: %d cells of our own"), Cells.Num()); }

bool ADkDig::Build(const FIntPoint& R)
{ // the walls of the holes and the blocks in one field, and the smooth ground round them
	ADkWorld* W = ADkWorld::Get(this); const int32 x0 = R.X * Side, y0 = R.Y * Side; for (int32 k = 0; k < 4; k++) if (!W->Ready(FVector2D(x0 + (k & 1 ? Side - 1 : 1), y0 + (k & 2 ? Side - 1 : 1)))) return false;
	FDkMeshes M; auto Bit = [&](EDkMat m, const P3& a, const P3& b, const P3& c, const P3& d, const P3& n, FColor Col) { FDkSection& S = M.FindOrAdd(m); const FVector2f o(FMath::Abs(n.X) > .5f ? a.Y : a.X, n.Z ? a.Y : a.Z); S.Quad(a, b, c, d, n, Col, o); }; auto H = [&](int32 x, int32 y) { double z = 0; High(x, y, z); return float(z); };
	static const FIntVector Dir[6] = { { 1, 0, 0 }, { -1, 0, 0 }, { 0, 1, 0 }, { 0, -1, 0 }, { 0, 0, 1 }, { 0, 0, -1 } }; TSet<int32> Bared; const FIntPoint T = TileOf(R);
	for (int32 y = y0; y < y0 + Side; y++) for (int32 x = x0; x < x0 + Side; x++)
	{
		const TArray<int32>* Zs = Cols.Find(FIntPoint(x, y)); const int32 zt = Top(x, y); const bool gone = Zs && Gone(x, y); if (gone) Bared.Add((y - T.Y * 500) * 500 + x - T.X * 500); if (!Zs) continue;
		const float fx = x - x0, fy = y - y0; const auto Soil = [&](float z) { const float d = zt + .5f - z; const int32 v = int32((uint32(x * 73856093) ^ uint32(y * 19349663) ^ uint32(int32(z) * 83492791)) % 9) - 4; return d < 1 ? DigCol(78 + v, 58 + v, 42 + v, 255) : d < 4 ? DigCol(140 + v, 108 + v, 74 + v, 255) : DigCol(158 + v, 150 + v, 134 + v, 255); };
		// the two corners of the side towards d, seen from inside the cell
		auto Edge = [&](int32 d, FIntPoint& a, FIntPoint& b) { a = d == 0 ? FIntPoint(1, 0) : d == 1 ? FIntPoint(0, 1) : d == 2 ? FIntPoint(1, 1) : FIntPoint(0, 0); b = d == 0 ? FIntPoint(1, 1) : d == 1 ? FIntPoint(0, 0) : d == 2 ? FIntPoint(0, 1) : FIntPoint(1, 0); };
		for (int32 z : *Zs)
		{
			const FIntVector C(x, y, z); const int32 K = Cells[C];
			if ((K == 0 || K == 5) && z <= zt) // open to look into: the earth round it shows
				for (int32 d = 0; d < 6; d++)
				{
					const FIntVector N = C + Dir[d]; const int32 q = At(N); const P3 n(-Dir[d].X, -Dir[d].Y, -Dir[d].Z);
					if (d == 5) { if (q == Earth) Bit(EDkMat::Terrain, P3(fx, fy, z), P3(fx + 1, fy, z), P3(fx + 1, fy + 1, z), P3(fx, fy + 1, z), P3(0, 0, 1), Soil(z)); continue; }
					if (d == 4) { if (q == Earth) Bit(EDkMat::Terrain, P3(fx, fy, z + 1), P3(fx + 1, fy, z + 1), P3(fx + 1, fy + 1, z + 1), P3(fx, fy + 1, z + 1), P3(0, 0, -1), Soil(z + 1)); continue; }
					FIntPoint a, b; Edge(d, a, b); const int32 zn = Top(N.X, N.Y); float ha = z + 1, hb = z + 1; const bool open = Gone(N.X, N.Y); if (z == zt && !open) { if (q != Earth && q != 0) continue; ha = FMath::Max(float(z), H(x + a.X, y + a.Y)); hb = FMath::Max(float(z), H(x + b.X, y + b.Y)); } else if (q != Earth) continue; else if (z == zn) { ha = FMath::Clamp(H(x + a.X, y + a.Y), float(z), z + 1.f); hb = FMath::Clamp(H(x + b.X, y + b.Y), float(z), z + 1.f); }
					if (ha < z + .01f && hb < z + .01f) continue; const float ax = fx + a.X, ay = fy + a.Y, bx = fx + b.X, by = fy + b.Y; Bit(EDkMat::Terrain, P3(ax, ay, z), P3(bx, by, z), P3(bx, by, hb), P3(ax, ay, ha), n, Soil(z + .5f));
				}
			if (K > 0 && z == zt && !Cells.Contains(FIntVector(x, y, z + 1))) for (int32 d = 0; d < 4; d++) if (!Gone(x + Dir[d].X, y + Dir[d].Y))
			{ // the turf round a block that is let into the ground
				FIntPoint a, b; Edge(d, a, b); const float ha = H(x + a.X, y + a.Y), hb = H(x + b.X, y + b.Y); if (ha < z + 1.01f && hb < z + 1.01f) continue; Bit(EDkMat::Terrain, P3(fx + a.X, fy + a.Y, z + 1), P3(fx + b.X, fy + b.Y, z + 1), P3(fx + b.X, fy + b.Y, FMath::Max(hb, z + 1.f)), P3(fx + a.X, fy + a.Y, FMath::Max(ha, z + 1.f)), P3(-Dir[d].X, -Dir[d].Y, 0), Soil(z + 1));
			}
			if (K > 0)
			{
				const FDkStuff& F = Stuff(K); const FColor Col = DigCol(F.C.R, F.C.G, F.C.B, F.M == EDkMat::Terrain ? 255 : 0); float lo = z; const bool rests = z - 1 == zt && !gone; if (rests) lo = FMath::Min3(FMath::Min(H(x, y), H(x + 1, y)), FMath::Min(H(x, y + 1), H(x + 1, y + 1)), lo) - .05f; /* no air under a block on a slope */
				for (int32 d = 0; d < 6; d++)
				{
					const FIntVector N = C + Dir[d]; const int32 q = At(N); const bool full = q == Earth ? N.Z < Top(N.X, N.Y) : q > 0 && (q != 5 || K == 5); if (full && !(rests && d < 4) || d == 5 && rests) continue; const P3 n(Dir[d].X, Dir[d].Y, Dir[d].Z);
					if (d > 3) { const float h = d == 4 ? z + 1 : z; Bit(F.M, P3(fx, fy, h), P3(fx + 1, fy, h), P3(fx + 1, fy + 1, h), P3(fx, fy + 1, h), n, Col); continue; }
					FIntPoint a, b; Edge(d, a, b); Bit(F.M, P3(fx + a.X, fy + a.Y, lo), P3(fx + b.X, fy + b.Y, lo), P3(fx + b.X, fy + b.Y, z + 1), P3(fx + a.X, fy + a.Y, z + 1), n, Col);
				}
			}
		}
	}
	auto New = [&](const TCHAR* Tag, const FVector2D& O) { UProceduralMeshComponent* P = NewObject<UProceduralMeshComponent>(this); P->bUseAsyncCooking = false; P->bUseComplexAsSimpleCollision = true; P->SetCollisionProfileName(TEXT("BlockAll")); P->SetupAttachment(RootComponent); P->ComponentTags.Add(Tag); P->RegisterComponent(); P->SetWorldLocation(DkGeo::ToWorld(O.X, O.Y, 0)); return P; };
	if (Bared.Num()) Take(R); if (Held.Contains(R)) if (TSharedPtr<FDkTile> D = W->Data(T); D && D->N == 251)
	{
		FDkBuilt B; DkGroundPiece(*D, R.X - T.X * 25 + 25 * (R.Y - T.Y * 25), Bared, B); TObjectPtr<UProceduralMeshComponent>& P = Land_.FindOrAdd(R); if (!P) { P = New(TEXT("ground"), FVector2D(T) * 500.); P->SetVisibility(false); P->SetCollisionEnabled(ECollisionEnabled::NoCollision); } P->ClearAllMeshSections(); int32 i = 0; for (const auto& m : B.M) if (m.Key != EDkMat::Marking) B.Collision.Append(m.Value); B.Collision.Append(B.Slopes); Fill(P, B.M, W, i); Fill(P, B.Kerbs, W, i); Firm(P, B.Collision, i); DigBare.Add(P.Get(), B.GroundTris);
	}
	TObjectPtr<UProceduralMeshComponent>& P = Mesh.FindOrAdd(R); if (P) P->ClearAllMeshSections(); if (!M.Num()) { if (P) P->DestroyComponent(); Mesh.Remove(R); return true; }
	if (!P) P = New(TEXT("dug"), FVector2D(x0, y0)); int32 i = 0; Fill(P, M, W, i); FDkSection All; for (const auto& m : M) All.Append(m.Value); Firm(P, All, i); return true;
}

void ADkDig::Tick(float Dt)
{
	Super::Tick(Dt); ADkWorld* W = ADkWorld::Get(this); ADkNet* N = ADkNet::Get(this); ADkPlayerController* PC = Cast<ADkPlayerController>(GetWorld()->GetFirstPlayerController()); if (!W || !PC || !PC->bStarted) return; const bool sh = N && N->Seeks(); const double t = FPlatformTime::Seconds();
	if (sh != bShared || !sh && !bOwn) { if (bOwn && bSave) Save(); Empty(); bShared = sh; bOwn = !sh; if (bOwn) Load(); }
	if (bShared && N->Shared())
	{ // told again until the server has it; what it will not have goes back to what it was
		TArray<FDkCell> S; for (auto It = Wait.CreateIterator(); It; ++It) { FWait& w = It->Value; if (t > w.At + 6) { const FIntVector c = It->Key; const uint8 was = w.bWas ? w.Was : Nature; It.RemoveCurrent(); Set(c, was); PC->Toast = TEXT("Det gik ikke igennem til de andre"); PC->ToastT = 3; continue; } if (t > w.Sent + .35 && S.Num() < 16) { w.Sent = t; S.Add({ It->Key.X, It->Key.Y, int16(It->Key.Z), w.What, 0 }); } } if (S.Num()) N->Dig(S);
	}
	if (t > SeeAt) { SeeAt = t + .2; Fields(PC); }
	if (Sunk.Num() && t > SinkT) { SinkT = t + .4; for (const auto& s : Sunk) W->Sink(s.Key, s.Value); Sunk.Empty(); }
	if (bOwn && bSave && t > SaveAt) { SaveAt = t + 10; Save(); }
	if (Dirty.Num())
	{ // nearest first, a few at a time
		const FVector2D E = DkGeo::ToEN(W->View); TArray<FIntPoint> D = Dirty.Array(); D.Sort([&](const FIntPoint& a, const FIntPoint& b) { return FVector2D::DistSquared(FVector2D(a) * Side, E) < FVector2D::DistSquared(FVector2D(b) * Side, E); }); int32 k = 0; for (int32 i = 0; i < D.Num() && i < 24 && k < 3; i++) { const double t0 = FPlatformTime::Seconds(); if (Build(D[i])) { Dirty.Remove(D[i]); k++; } SlowB = FMath::Max(SlowB, (FPlatformTime::Seconds() - t0) * 1000); if (FPlatformTime::Seconds() - t > .008) break; }
	}
	Swing = FMath::Max(0.f, Swing - Dt * 2.6f); Cool -= Dt; ADkCharacter* Me = PC->Man(); const bool on = bOut && Me && PC->GetPawn() == Me; Hold(Me ? Me->GetMesh() : nullptr, on, bPick, Swing, Me ? Me->Size : 1); Help = FMath::Max(0.f, Help - Dt * 2.2f); for (TActorIterator<ADkGirl> G(GetWorld()); G; ++G) G->Spade(on, FMath::Clamp(Help, 0.f, 1.f)); if (Me) Me->GetCharacterMovement()->JumpZVelocity = on || InHole(Me->GetActorLocation()) ? 560 : 420; /* out of a hole one deep */ if (!on && Frame) Frame->SetVisibility(false);
}

const TArray<ADkDig::FSpot>& ADkDig::OnRoad(const FVector2D& Me)
{ // worked out anew only when something was changed or we have moved on
	const double t = FPlatformTime::Seconds(); if (t < SpotT || !bSpots && FVector2D::Distance(Me, SpotAt) < 60) return Spots; SpotT = t + .5; bSpots = false; SpotAt = Me; Spots.Reset(); ADkWorld* W = ADkWorld::Get(this);
	for (const auto& c : Cols) { const FVector2D p(c.Key.X + .5, c.Key.Y + .5); if (FMath::Abs(p.X - Me.X) > 420 || FMath::Abs(p.Y - Me.Y) > 420) continue; const FIntPoint T(FMath::FloorToInt(p.X / 500), FMath::FloorToInt(p.Y / 500)); const auto D = W->Data(T); if (!D || D->Class(p.X - T.X * 500., p.Y - T.Y * 500.) < 128) continue; const int32 h = Top(c.Key.X, c.Key.Y); if (h < -9999) continue; bool in = Gone(c.Key.X, c.Key.Y) && At(FIntVector(c.Key.X, c.Key.Y, h)) == 0; for (int32 k = 1; k <= 2; k++) in |= At(FIntVector(c.Key.X, c.Key.Y, h + k)) != 0; if (in) Spots.Add({ p, h + 1. }); if (Spots.Num() >= 400) break; }
	return Spots;
}
void ADkDig::Look(ADkPlayerController* PC, ADkCharacter* Me)
{ // the cell one looks at, and the one before it
	bAim = bPut = false; FVector O; FRotator r; PC->GetPlayerViewPoint(O, r); const FVector F = r.Vector(), B = Me->GetActorLocation() + FVector(0, 0, 40); FCollisionQueryParams Q(NAME_None, true, Me); for (TActorIterator<ADkGirl> G(GetWorld()); G; ++G) Q.AddIgnoredActor(*G); FHitResult H; const double back = FMath::Max(0., (B - O) | F); if (!GetWorld()->LineTraceSingleByChannel(H, O + F * back, O + F * (back + 520), ECC_Visibility, Q) || !H.GetComponent()) return; const bool mine = H.GetComponent()->ComponentHasTag(TEXT("dug")), land = H.GetComponent()->ComponentHasTag(TEXT("ground")); if (!mine && !land) return;
	auto Cell = [](const FVector& P) { const FVector2D E = DkGeo::ToEN(P); return FIntVector(FMath::FloorToInt(E.X), FMath::FloorToInt(E.Y), FMath::FloorToInt(P.Z / 100)); }; if (land) { Aim = Cell(H.ImpactPoint); double z; if (!High(Aim.X + .5, Aim.Y + .5, z)) return; if (H.ImpactPoint.Z / 100 > z + 1.5) return; /* a deck, a roof */ if (double w; ADkWorld::Get(this)->Water(FVector2D(Aim.X + .5, Aim.Y + .5), w)) return; Aim.Z = Top(Aim.X, Aim.Y); Put = FIntVector(Aim.X, Aim.Y, Aim.Z + 1); bAim = At(Aim) != 0; bPut = true; }
	else { Aim = Cell(H.ImpactPoint - H.ImpactNormal * 3); Put = Cell(H.ImpactPoint + H.ImpactNormal * 3); bAim = At(Aim) != 0; bPut = At(Put) == 0; if (!bAim && H.ImpactNormal.Z > .7) { Aim.Z--; bAim = At(Aim) != 0; } }
	if (bPut) { const FVector c = DkGeo::ToWorld(Put.X + .5, Put.Y + .5, Put.Z + .5); auto In = [&](const FVector& p, float rad, float hh) { const FVector d = (p - c).GetAbs(); return d.X < 50 + rad && d.Y < 50 + rad && d.Z < 48 + hh; }; if (In(Me->GetActorLocation(), 30, 88)) bPut = false; for (TActorIterator<ADkGirl> G(GetWorld()); G; ++G) if (In(G->GetActorLocation() + FVector(0, 0, 60), 22, 60)) bPut = false; }
}
bool ADkDig::Keys(ADkPlayerController* PC, ADkCharacter* Me, float Dt)
{
	auto Hit = [&](const FKey& K) { return PC->WasInputKeyJustPressed(K); }; auto Dn = [&](const FKey& K) { return PC->IsInputKeyDown(K); }; if (Hit(EKeys::I)) { bOut = !bOut; if (bOut) { PC->Toast = TEXT("Skovl og hakke fremme. Venstre museknap graver, h\u00f8jre bygger, hjulet v\u00e6lger klods"); PC->ToastT = 6; for (TActorIterator<ADkGirl> G(GetWorld()); G; ++G) G->Say(TEXT("girl_dig")); } } if (!bOut) return false;
	if (Hit(EKeys::MouseScrollUp)) Pick = (Pick + Kinds - 1) % Kinds; if (Hit(EKeys::MouseScrollDown)) Pick = (Pick + 1) % Kinds; Look(PC, Me); if (!Frame) { Frame = NewObject<UProceduralMeshComponent>(this); Frame->SetCollisionEnabled(ECollisionEnabled::NoCollision); Frame->SetCastShadow(false); Frame->SetupAttachment(RootComponent); Frame->RegisterComponent(); FDkSection S; for (int32 e = 0; e < 12; e++) { const float a = e & 1 ? .505f : -.505f, b = e & 2 ? .505f : -.505f; const int32 x = e / 4; S.Box(x == 0 ? P3(0, a, b) : x == 1 ? P3(a, 0, b) : P3(a, b, 0), x == 0 ? P3(.512f, .007f, .007f) : x == 1 ? P3(.007f, .512f, .007f) : P3(.007f, .007f, .512f), 0, FColor::White, true); } TArray<FVector> V, N; TArray<FVector2D> U; for (int32 j = 0; j < S.P.Num(); j++) { V.Add(FVector(S.P[j])); N.Add(FVector(S.N[j])); U.Add(FVector2D(S.UV[j])); } Frame->CreateMeshSection(0, V, S.I, N, U, S.C, {}, false); Frame->SetMaterial(0, ADkWorld::Get(this)->Mat(EDkMat::Marking)); }
	Frame->SetVisibility(bAim); if (bAim) Frame->SetWorldLocation(DkGeo::ToWorld(Aim.X + .5, Aim.Y + .5, Aim.Z + .5)); const bool dig = Dn(EKeys::LeftMouseButton) || Dn(EKeys::Gamepad_RightShoulder), put = Dn(EKeys::RightMouseButton) || Dn(EKeys::Gamepad_LeftShoulder); ADkNet* Nt = ADkNet::Get(this); if ((dig || put) && bShared && !(Nt && Nt->Shared())) { PC->Toast = TEXT("Vent: vi har ikke forbindelse til den f\u00e6lles verden"); PC->ToastT = 2; return true; }
	if (!dig) Row = 0; if (Cool > 0) return true; if (dig && bAim)
	{
		const int32 k = At(Aim); const bool earth = k == Earth; if (earth && !ADkWorld::Get(this)->IsCut(Reg(Aim.X, Aim.Y))) return true; /* in a moment */ if (Aim.Z < Top(Aim.X, Aim.Y) - 40) { PC->Toast = TEXT("Dybere kan man ikke komme"); PC->ToastT = 2; return true; } bPick = !earth && Stuff(k).Hard > .55f; Swing = 1; Cool = earth ? .32f : Stuff(k).Hard * .6f; const FIntVector c = Aim; Do(c, !earth && c.Z > Top(c.X, c.Y) ? Nature : 0); Row++;
		if (earth && Row >= 3 && Help <= 0) { // she takes the one beside it
			static const FIntPoint S[4] = { { 1, 0 }, { 0, 1 }, { -1, 0 }, { 0, -1 } }; for (TActorIterator<ADkGirl> G(GetWorld()); G; ++G) if (!G->IsHidden()) { const FIntPoint s = S[int32(Row) % 4]; FIntVector q(c.X + s.X, c.Y + s.Y, c.Z); q.Z = FMath::Min(q.Z, Top(q.X, q.Y)); const FVector w = DkGeo::ToWorld(q.X + .5, q.Y + .5, q.Z + .5); if (At(q) == Earth && ADkWorld::Get(this)->IsCut(Reg(q.X, q.Y)) && !Cells.Contains(q + FIntVector(0, 0, 1)) && FVector::Dist2D(w, G->GetActorLocation()) > 70 && FVector::Dist2D(w, Me->GetActorLocation()) > 80 && FVector::Dist2D(w, G->GetActorLocation()) < 420) { Do(q, 0); Help = 1; } break; } }
	}
	else if (put && bPut) { Swing = .6f; Cool = .26f; Do(Put, uint8(Pick + 1)); } return true;
}
FString ADkDig::Note() const { return FString::Printf(TEXT("%s   (%d af %d)"), Kind(Pick), Pick + 1, Kinds); }

void ADkDig::Hold(USkeletalMeshComponent* M, bool bOn, bool bPick, float Sw, float Size)
{
	if (!M || !M->GetOwner()) return; if (UDkAnim* A = UDkAnim::On(M)) { A->Tool = FMath::FInterpTo(A->Tool, bOn ? 1.f : 0.f, M->GetWorld()->GetDeltaSeconds(), 8); A->Strike = Sw; } UProceduralMeshComponent* T[2] = {}; for (UActorComponent* c : M->GetOwner()->GetComponents()) for (int32 i = 0; i < 2; i++) if (c && c->ComponentHasTag(i ? TEXT("dkpick") : TEXT("dkspade"))) T[i] = Cast<UProceduralMeshComponent>(c);
	if (!T[0] && !bOn) return; if (!T[0]) for (int32 i = 0; i < 2; i++)
	{ // the shaft lies along X with the hands at zero, the iron in front
		FDkMeshes S; FDkSection& W = S.FindOrAdd(EDkMat::Wood); FDkSection& F = S.FindOrAdd(EDkMat::Metal); const FColor w = DigCol(156, 112, 66), f = DigCol(120, 124, 130); if (i == 0) { W.Box(P3(.42f, 0, 0), P3(.42f, .016f, .016f), 0, w, true); W.Box(P3(0, 0, 0), P3(.018f, .07f, .016f), 0, w, true); F.Box(P3(.97f, 0, 0), P3(.15f, .10f, .008f), 0, f, true); F.Box(P3(1.14f, 0, 0), P3(.03f, .07f, .006f), 0, f, true); } else { W.Box(P3(.42f, 0, 0), P3(.46f, .018f, .018f), 0, w, true); F.Box(P3(.86f, 0, .0f), P3(.028f, .025f, .16f), 0, f, true); F.Box(P3(.84f, 0, .20f), P3(.018f, .015f, .07f), 0, f, true); F.Box(P3(.84f, 0, -.20f), P3(.018f, .015f, .07f), 0, f, true); }
		UProceduralMeshComponent* c = T[i] = NewObject<UProceduralMeshComponent>(M->GetOwner()); c->ComponentTags.Add(i ? TEXT("dkpick") : TEXT("dkspade")); c->SetCollisionEnabled(ECollisionEnabled::NoCollision); c->SetupAttachment(M->GetOwner()->GetRootComponent()); c->RegisterComponent(); M->GetOwner()->AddInstanceComponent(c); int32 k = 0; for (const auto& s : S) { TArray<FVector> V, N; TArray<FVector2D> U; for (int32 j = 0; j < s.Value.P.Num(); j++) { V.Add(FVector(s.Value.P[j])); N.Add(FVector(s.Value.N[j])); U.Add(FVector2D(s.Value.UV[j])); } c->CreateMeshSection(k, V, s.Value.I, N, U, s.Value.C, {}, false); if (ADkWorld* Wd = ADkWorld::Get(M)) c->SetMaterial(k, Wd->Mat(s.Key)); k++; }
	}
	for (int32 i = 0; i < 2; i++) if (T[i]) T[i]->SetVisibility(bOn && M->IsVisible() && !M->GetOwner()->IsHidden() && i == int32(bPick)); if (!bOn) return;
	FVector L = FVector::ZeroVector, R = L; for (int32 i = 0; i < M->GetNumBones(); i++) { const FString n = M->GetBoneName(i).ToString(); if (!n.EndsWith(TEXT("Hand"))) continue; const FString s = n.LeftChop(4); int32 e = s.Len(); while (e > 0 && !FChar::IsAlnum(s[e - 1])) e--; (e > 0 && FChar::ToUpper(s[e - 1]) == 'L' ? L : R) = M->GetBoneLocation(M->GetBoneName(i)); } if (L.IsZero() || R.IsZero()) return;
	const FVector F = M->GetOwner()->GetActorForwardVector(); const FVector d = ((L - R).GetSafeNormal() + F * .25f - FVector(0, 0, .12f)).GetSafeNormal(); const FVector at = R - d * 8; T[bPick]->SetWorldLocationAndRotation(at, FRotationMatrix::MakeFromXZ(d, FVector::UpVector).ToQuat()); const float k = FMath::Clamp(Size, .6f, 1.2f); T[bPick]->SetWorldScale3D(FVector(k)); T[bPick]->SetOwnerNoSee(M->bOwnerNoSee);
}

void ADkDig::Test(ADkPlayerController* PC, float Dt)
{ // -DkDig: a hole with a step, a small house beside it, then out of the hole again; what is measured goes to the log
	ADkCharacter* Me = PC->Man(); ADkWorld* W = ADkWorld::Get(this); if (!Me || !W) return; TestT += Dt; static FIntVector O; static FVector2D F; static float worst = 0; static FVector Stand; if (TestI == 3 && TestT < .9f) worst = FMath::Max(worst, Dt); /* not while a picture is written */ auto Next = [&] { TestI++; TestT = 0; }; auto Cell = [&](int32 a, int32 b) { return FIntPoint(O.X + a, O.Y + b); }; auto Eye = [&](const FVector& At) { const FVector E = Me->GetActorLocation() + FVector(0, 0, 60); PC->SetControlRotation((At - E).Rotation()); };
	if (TestI == 0) { if (TestT < 14 || W->Busy() > 2 && TestT < 60) return; const FVector2D E = PC->EN(); FVector2D at = E; for (int32 r = 0; r < 60; r++) { const FVector2D p = E + FVector2D(FMath::Cos(r * 2.4), FMath::Sin(r * 2.4)) * r; FLinearColor c; const FIntPoint T(FMath::FloorToInt(p.X / 500), FMath::FloorToInt(p.Y / 500)); const auto D = W->Data(T); bool ok = D.IsValid(); for (int32 y = -4; ok && y <= 8; y += 2) for (int32 x = -4; x <= 8; x += 2) { const float u = p.X - T.X * 500. + x, v = p.Y - T.Y * 500. + y; if (u < 0 || v < 0 || u > 499 || v > 499 || DkGrass(D->Class(u, v) & 63, c) <= 0) { ok = false; break; } } if (ok) { at = p; break; } } static const bool here = FParse::Param(FCommandLine::Get(), TEXT("DkHere")); if (here) at = E; double z; W->Ground(at, z); O = FIntVector(FMath::FloorToInt(at.X), FMath::FloorToInt(at.Y), 0); Me->SetActorLocation(DkGeo::ToWorld(O.X - 1.5, O.Y - 1.5, z + 1.1), false, nullptr, ETeleportType::TeleportPhysics); bOut = true; UE_LOG(LogTemp, Display, TEXT("DK dig: at %d,%d, ground %.2f"), O.X, O.Y, z); Next(); return; }
	if (TestI == 1) { const bool ok = W->IsCut(Reg(O.X, O.Y)) && W->IsCut(Reg(O.X + 3, O.Y + 3)); if (ok && TestT > 2 || TestT > 20) { UE_LOG(LogTemp, Display, TEXT("DK dig: the ground was taken over after %.1f s: %d"), TestT, int32(ok)); PC->Shot(TEXT("g_before")); Next(); } return; }
	if (TestI == 2) { if (TestT < 1) return; for (int32 y = 0; y < 3; y++) for (int32 x = 0; x < 3; x++) { const FIntPoint c = Cell(x, y); const int32 t = Top(c.X, c.Y); for (int32 k = 0; k < (x == 0 ? 1 : 3); k++) Do(FIntVector(c.X, c.Y, t - k), 0); } Swing = .7f; Next(); return; }
	if (TestI == 3) { Eye(DkGeo::ToWorld(O.X + 1.5, O.Y + 1.5, Top(O.X + 1, O.Y + 1) - 1)); if (TestT > 1 && TestT - Dt <= 1) { PC->Shot(TEXT("g_hole")); FHitResult H; const FVector a = DkGeo::ToWorld(O.X + 2.5, O.Y + 1.5, Top(O.X + 2, O.Y + 1) + 4); FCollisionQueryParams Q; Q.AddIgnoredActor(Me); GetWorld()->LineTraceSingleByChannel(H, a, a - FVector(0, 0, 2000), ECC_Visibility, Q); UE_LOG(LogTemp, Display, TEXT("DK dig: bottom at %.2f, wanted %d"), H.ImpactPoint.Z / 100, Top(O.X + 2, O.Y + 1) - 2); } if (TestT > 2) { static const uint8 Wl[] = { 3, 3, 5, 3 }; for (int32 h = 0; h < 4; h++) for (int32 y = 0; y < 5; y++) for (int32 x = 0; x < 5; x++) { const FIntPoint c = Cell(x + 5, y - 1); const int32 t = Top(c.X, c.Y) + 1; const bool rim = !x || !y || x == 4 || y == 4; if (h == 3) Do(FIntVector(c.X, c.Y, t + h), 7); else if (rim && !(x == 0 && y == 2 && h < 2)) Do(FIntVector(c.X, c.Y, t + h), h == 1 && (x == 2 || y == 2) ? 5 : Wl[0]); } for (int32 k = 0; k < Kinds; k++) { const FIntPoint c = Cell(k - 2, 6); Do(FIntVector(c.X, c.Y, Top(c.X, c.Y) + 1), uint8(k + 1)); } Next(); } return; }
	if (TestI == 4) { Eye(DkGeo::ToWorld(O.X + 5.5, O.Y + 2, Top(O.X + 5, O.Y) + 1.5)); if (TestT > 1.5 && TestT - Dt <= 1.5) PC->Shot(TEXT("g_house")); if (TestT > 2.5) { Me->SetActorLocation(DkGeo::ToWorld(O.X + 2.5, O.Y + 1.5, Top(O.X + 2, O.Y + 1) + .5), false, nullptr, ETeleportType::TeleportPhysics); Next(); } return; }
	if (TestI == 5) { Eye(DkGeo::ToWorld(O.X - 1, O.Y + 1.5, Top(O.X, O.Y) + .5)); if (TestT > 3 && TestT - Dt <= 3) { UE_LOG(LogTemp, Display, TEXT("DK dig: standing at the bottom, soles at %.2f, bottom %d"), Me->GetActorLocation().Z / 100 - .9, Top(O.X + 2, O.Y + 1) - 2); PC->Shot(TEXT("g_down")); } if (TestT > 4) Next(); return; }
	if (TestI == 6) { const FVector To = DkGeo::ToWorld(O.X - 2, O.Y + 1.5, 0); Me->Go((To - Me->GetActorLocation()).GetSafeNormal2D(), Dt); if (int32(TestT * 1.2f) != int32((TestT - Dt) * 1.2f)) Me->Jump(); if (TestT > 3 && TestT - Dt <= 3) { const FIntPoint c = Cell(1, 1); Do(FIntVector(c.X, c.Y, Top(c.X, c.Y) - 2), 4); } if (TestT > 8) { const FVector2D E = PC->EN(); UE_LOG(LogTemp, Display, TEXT("DK dig: after climbing %.1f m from the hole, soles %.2f, ground there %d"), O.X - E.X, Me->GetActorLocation().Z / 100 - .9, Top(E.X, E.Y)); Next(); } return; }
	if (TestI == 7) { for (TActorIterator<ADkGirl> G(GetWorld()); G; ++G) Eye(G->GetActorLocation() + FVector(0, 0, 70)); if (TestT > .5) Swing = Help = FMath::Frac(TestT * .8f); if (TestT > 2 && TestT - Dt <= 2) PC->Shot(TEXT("g_both")); if (TestT > 3) { UE_LOG(LogTemp, Display, TEXT("DK dig: %d cells, %d fields of ground, slowest frame %.0f ms, slowest field %.1f ms, %s"), Cells.Num(), Land_.Num(), worst * 1000, SlowB, *W->Stats()); Next(); } return; }
	if (TestI == 8) { const ADkGuest* B = nullptr; for (TActorIterator<ADkGuest> G(GetWorld()); G; ++G) if (G->bAny) B = *G; if (!B) { Next(); return; } const FVector P = B->Stands().GetLocation(); if (TestT - Dt <= 0) Me->SetActorLocation(P + FVector(330, 260, 60), false, nullptr, ETeleportType::TeleportPhysics); Eye(P); if (TestT > 2.5 && TestT - Dt <= 2.5) PC->Shot(TEXT("g_other")); if (TestT > 3.5) { UE_LOG(LogTemp, Display, TEXT("DK dig: with %s, who holds a tool: %d; %d cells known, %d not yet with the server"), *B->Name, int32((B->S.Flags & 32) != 0), Cells.Num(), Wait.Num()); Next(); } return; }
	if (TestI == 9 && TestT > 1) { FPlatformMisc::RequestExit(false); Next(); }
}
void ADkDig::Press(ADkPlayerController* PC, float Dt)
{ // -DkDig -DkPress: the same through the keys and the mouse
	if (GetWorld()->GetTimeSeconds() < 12) return; const float w = TestT; TestT += Dt; auto At_ = [&](float t) { return w < t && TestT >= t; }; auto Key = [&](const FKey& K, bool b) { PC->InputKey(FInputKeyEventArgs::CreateSimulated(K, b ? IE_Pressed : IE_Released, b ? 1.f : 0.f)); }; auto Say = [&](const TCHAR* W) { int32 n[2] = {}; for (const auto& c : Cells) n[c.Value > 0]++; UE_LOG(LogTemp, Display, TEXT("DK dig keys: %s: out %d, %d dug, %d built, chosen %s, aims at %d, can put %d"), W, int32(bOut), n[0], n[1], Kind(Pick), int32(bAim), int32(bPut)); };
	static float yaw = PC->GetControlRotation().Yaw; if (TestT > .5) PC->SetControlRotation(FRotator(TestT < 14 ? -42 : -24, yaw + (TestT > 5 && TestT < 13 ? (TestT - 9) * 9 : 0), 0));
	if (At_(1)) Key(EKeys::I, true); if (At_(1.1f)) Key(EKeys::I, false); if (At_(4.8f)) Say(TEXT("after I")); if (At_(5)) Key(EKeys::LeftMouseButton, true); if (At_(13)) { Key(EKeys::LeftMouseButton, false); Say(TEXT("after 8 s of digging")); PC->Shot(TEXT("k_dug")); }
	for (int32 i = 0; i < 2; i++) { if (At_(14 + i * .4f)) Key(EKeys::MouseScrollDown, true); if (At_(14.2f + i * .4f)) Key(EKeys::MouseScrollDown, false); } if (At_(15.5f)) { Say(TEXT("after two clicks of the wheel")); Key(EKeys::RightMouseButton, true); } if (At_(17)) { Key(EKeys::RightMouseButton, false); Say(TEXT("after building for 1.5 s")); PC->Shot(TEXT("k_built")); }
	if (At_(18)) Key(EKeys::LeftMouseButton, true); if (At_(18.3f)) { Key(EKeys::LeftMouseButton, false); } if (At_(19)) { Say(TEXT("after one blow at it")); Key(EKeys::I, true); } if (At_(19.1f)) Key(EKeys::I, false); if (At_(20)) { Say(TEXT("after I")); FPlatformMisc::RequestExit(false); }
}
void ADkDig::TestFall(ADkPlayerController* PC, float Dt)
{ // -DkFall: the ground is taken away under a lamp post and a tree, then half a street and at last the whole of it, with the traffic looking on
	ADkCharacter* Me = PC->Man(); ADkWorld* W = ADkWorld::Get(this); if (!Me || !W) return; TestT += Dt; static FVector L, U; static AActor* Eye = nullptr; static FVector2D M, D2; static float Wd = 0; auto Next = [&] { TestI++; TestT = 0; }; auto Look = [&](const FVector& P, const FVector& At) { if (!Eye) { Eye = GetWorld()->SpawnActor<AActor>(); USceneComponent* C = NewObject<USceneComponent>(Eye); Eye->SetRootComponent(C); C->RegisterComponent(); } Eye->SetActorLocationAndRotation(P, (At - P).Rotation()); PC->SetViewTarget(Eye); };
	auto Pit = [&](const FVector2D& c, float along, float across, const FVector2D& u, int32 deep) { TSet<FIntPoint> S; for (float a = -along; a <= along; a += .4f) for (float b = -across; b <= across; b += .4f) { const FVector2D p = c + u * a + FVector2D(-u.Y, u.X) * b; S.Add(FIntPoint(FMath::FloorToInt(p.X), FMath::FloorToInt(p.Y))); } for (const FIntPoint& p : S) { Take(Reg(p.X, p.Y)); const int32 t = Top(p.X, p.Y); for (int32 k = 0; k < deep; k++) Do(FIntVector(p.X, p.Y, t - k), 0); } };
	if (TestI == 0) { if (TestT < 14 || W->Busy() > 2 && TestT < 60) return; if (!W->FindPost(TEXT("lamp"), Me->GetActorLocation(), 1500, L, U)) { UE_LOG(LogTemp, Warning, TEXT("DK fall test: no lamp")); TestI = 3; TestT = 0; return; } const FVector s(-U.Y, U.X, 0); Look(L + U * 800 + s * 500 + FVector(0, 0, 300), L + FVector(0, 0, 150)); Take(Reg(FMath::FloorToInt(DkGeo::ToEN(L).X), FMath::FloorToInt(DkGeo::ToEN(L).Y))); Next(); return; }
	if (TestI == 1) { if (TestT > 3 && TestT - Dt <= 3) Pit(DkGeo::ToEN(L), .6f, .6f, FVector2D(1, 0), 2); if (TestT > 4.4f && TestT - Dt <= 4.4f) PC->Shot(TEXT("f_lamp1")); if (TestT > 9) { PC->Shot(TEXT("f_lamp2")); UE_LOG(LogTemp, Display, TEXT("DK fall test: lamp lies %d"), int32(W->Lies(TEXT("lamp"), L))); Next(); } return; }
	if (TestI == 2) { if (TestT < 1) return; FVector T; if (!W->FindTree(L, T)) { UE_LOG(LogTemp, Warning, TEXT("DK fall test: no tree")); TestI = 3; TestT = 0; return; } L = T; const FVector away = (T - Me->GetActorLocation()).GetSafeNormal2D(); Look(T - away * 1700 + FVector(0, 0, 500), T + FVector(0, 0, 250)); const FVector2D e = DkGeo::ToEN(T); Take(Reg(FMath::FloorToInt(e.X), FMath::FloorToInt(e.Y))); TestI = 21; TestT = 0; return; }
	if (TestI == 21) { if (TestT > 3 && TestT - Dt <= 3) Pit(DkGeo::ToEN(L), 1, 1, FVector2D(1, 0), 2); if (TestT > 5 && TestT - Dt <= 5) PC->Shot(TEXT("f_tree1")); if (TestT > 10) { PC->Shot(TEXT("f_tree2")); TestI = 3; TestT = 0; } return; }
	if (TestI == 3)
	{
		if (TestT < 1) return; TArray<int32> E; W->Nav.EdgesNear(PC->EN(), 260, E); float best = 0; int32 k = -1; for (int32 e : E) { const FDkEdge& G = W->Nav.Edges[e]; const float s = G.Speed * FMath::Min(G.Len, 160.f) * (G.bCar && !G.OneWay && !G.bRoundabout && G.Cls != TEXT("service") && G.Cls != TEXT("track") && !G.Name.IsEmpty() && G.Width >= 5 && G.Deck.Num() < 2); if (s > best) { best = s; k = e; } } if (k < 0) { UE_LOG(LogTemp, Warning, TEXT("DK fall test: no street")); FPlatformMisc::RequestExit(false); TestI = 9; return; } const FDkEdge& G = W->Nav.Edges[k]; M = G.Spot(G.Len / 2); D2 = (G.Spot(G.Len / 2 + 1) - M).GetSafeNormal(); Wd = G.Width; UE_LOG(LogTemp, Display, TEXT("DK fall test: %s, %.1f m wide, at %.0f,%.0f"), *G.Name, Wd, M.X, M.Y); double z; W->Ground(M, z); const FVector q = DkGeo::ToWorld(M.X, M.Y, z), u(D2.X, -D2.Y, 0), s(-u.Y, u.X, 0); Me->SetActorLocation(q + s * (Wd * 50 + 350) + u * 300 + FVector(0, 0, 120), false, nullptr, ETeleportType::TeleportPhysics); Look(q + s * (Wd * 50 + 500) - u * 1300 + FVector(0, 0, 750), q); TestI = 4; TestT = 0; return;
	}
	if (TestI == 4) { if (TestT > 5 && TestT - Dt <= 5) { const FVector2D r(D2.Y, -D2.X); Pit(M + r * Wd / 4, 1.5f, 1, D2, 2); UE_LOG(LogTemp, Display, TEXT("DK fall test: half the street is gone, %d spots on roads"), OnRoad(PC->EN()).Num()); } if (int32(TestT / 9) != int32((TestT - Dt) / 9) && TestT > 10) PC->Shot(FString::Printf(TEXT("f_half%d"), int32(TestT / 9))); if (TestT > 60) Next(); return; }
	if (TestI == 5) { if (TestT - Dt <= 0) { Pit(M, 1.5f, Wd / 2 + .5f, D2, 2); UE_LOG(LogTemp, Display, TEXT("DK fall test: the whole street is gone")); } if (int32(TestT / 9) != int32((TestT - Dt) / 9)) PC->Shot(FString::Printf(TEXT("f_full%d"), int32(TestT / 9))); if (TestT > 50) { UE_LOG(LogTemp, Display, TEXT("DK fall test: done, %d spots on roads, %s"), OnRoad(PC->EN()).Num(), *W->Stats()); FPlatformMisc::RequestExit(false); TestI = 9; } }
}
