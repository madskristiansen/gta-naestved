#include "DkBag.h"
#include "DkCraft.h"
#include "DkDent.h"
#include "DkDig.h"
#include "DkGame.h"
#include "DkGeo.h"
#include "DkGirl.h"
#include "DkHeli.h"
#include "DkLife.h"
#include "DkPawns.h"
#include "DkWorld.h"
#include "Engine/Texture2D.h"
#include "EngineUtils.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Rendering/DrawElements.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"
#include "Styling/CoreStyle.h"
#include "Widgets/SLeafWidget.h"

// ------------------------------------------------------------------ things
FString FDkBag::Name(uint8 K)
{
	static const TCHAR* Bl[] = { TEXT(""), TEXT("Jord"), TEXT("Planker"), TEXT("Mursten"), TEXT("Beton"), TEXT("Glas"), TEXT("Hvid puds"), TEXT("Tagtegl"), TEXT("Fliser"), TEXT("Halmballe"), TEXT("Falur\u00f8dt tr\u00e6"), TEXT("Arbejdsbord"), TEXT("Ovn"), TEXT("Kiste"), TEXT("Brosten"), TEXT("Tr\u00e6stamme") };
	static const TCHAR* Th[] = { TEXT("Pind"), TEXT("Kul"), TEXT("Tr\u00e6kul"), TEXT("Jernmalm"), TEXT("Jernbarre"), TEXT("Kobbermalm"), TEXT("Kobberbarre"), TEXT("Guldmalm"), TEXT("Guldbarre"), TEXT("Diamant"), TEXT("Kvarts"), TEXT("Ler"), TEXT("Teglsten"), TEXT("Sand"), TEXT("Olieskifer"), TEXT("Gummi"), TEXT("Halm"), TEXT("Sejldug"), TEXT("Hjul"), TEXT("Elektronik"), TEXT("Motor"), TEXT("Karosseri"), TEXT("Vinge"), TEXT("Propel"), TEXT("Rotor"), TEXT("Pandelampe"), TEXT("V\u00e6rkt\u00f8jskasse") };
	static const TCHAR* Tk[] = { TEXT("hakke"), TEXT("skovl"), TEXT("\u00f8kse"), TEXT("segl") }; static const TCHAR* Tm[] = { TEXT("Tr\u00e6"), TEXT("Sten"), TEXT("Jern"), TEXT("Guld"), TEXT("Diamant") }; static const TCHAR* Cr[] = { TEXT("Fly"), TEXT("Helikopter"), TEXT("Motorb\u00e5d"), TEXT("Sejlb\u00e5d"), TEXT("Jolle") };
	if (K < 16) return Bl[K]; if (K >= DkI::Stick && K <= DkI::Kit) return Th[K - DkI::Stick]; if (IsTool(K)) return FString(Tm[(K - DkI::Tool) / 4]) + Tk[(K - DkI::Tool) % 4]; if (K >= DkI::Car && K < DkI::Car + FDkModel::Num) return FDkModel::Get(K - DkI::Car).Name; if (K >= DkI::Craft && K < DkI::Craft + DkMade::Kinds) return Cr[K - DkI::Craft]; return FString();
}
int32 FDkBag::Max(uint8 K) { return IsTool(K) || K >= DkI::Car || K == DkI::Kit || K == DkI::Lamp ? 1 : 64; }
int32 FDkBag::Wear(uint8 K) { static const int32 W[] = { 59, 131, 250, 32, 1561 }; return IsTool(K) ? W[(K - DkI::Tool) / 4] : K == DkI::Kit ? 10 : 0; }
float FDkBag::Fuel(uint8 K) { using namespace DkI; return K == Coal || K == Charcoal ? 80 : K == Planks || K == Log || K == Bench || K == Chest || K == RedWood ? 15 : K == Stick ? 5 : IsTool(K) && K < Tool + 4 ? 10 : K == Craft + DkMade::Dinghy ? 60 : 0; }
uint8 FDkBag::Smelt(uint8 K) { using namespace DkI; switch (K) { case Log: return Charcoal; case RawIron: return Iron; case RawCopper: return Copper; case RawGold: return Gold; case Sand: return Glass; case Clay: return Brick; case Shale: return Rubber; } return 0; }

// ------------------------------------------------------------------ recipes
struct FDkLetter { char C; uint8 K; };
static const FDkLetter Letters[] = { { 'p', DkI::Planks }, { 's', DkI::Stick }, { 'c', DkI::Cobble }, { 'i', DkI::Iron }, { 'g', DkI::Gold }, { 'd', DkI::Diamond }, { 'w', DkI::Log }, { 'u', DkI::Copper }, { '1', DkI::RawCopper }, { 'z', DkI::Quartz }, { 'r', DkI::Rubber }, { 'l', DkI::Glass }, { 'm', DkI::Engine }, { 'h', DkI::Wheel }, { 'e', DkI::Chip }, { 'q', DkI::Shell }, { 'b', DkI::Brick }, { 'y', DkI::Clay }, { 'a', DkI::Sand }, { 't', DkI::Straw }, { 'x', DkI::StrawBale }, { 'v', DkI::Cloth }, { 'n', DkI::Wing }, { 'o', DkI::Prop }, { 'j', DkI::Rotor } };
uint8 FDkBag::Shown(char C) { for (const FDkLetter& L : Letters) if (L.C == C) return L.K; return 0; }
bool FDkBag::Fits(char C, uint8 K) { return K == Shown(C) || C == 'p' && K == DkI::RedWood; }
const TArray<FDkRecipe>& FDkBag::All()
{
	using namespace DkI; static TArray<FDkRecipe> R; if (R.Num()) return R;
	R = { { Planks, 4, "w", true }, { Stick, 4, "p|p" }, { Bench, 1, "pp|pp" }, { Oven, 1, "ccc|c c|ccc" }, { Chest, 1, "ppp|p p|ppp" } }; static const char Tm[] = { 'p', 'c', 'i', 'g', 'd' }; static const char* Tk[] = { "###| s | s ", "#|s|s", "##|#s| s", "##| s| s" }; static TArray<TArray<ANSICHAR>> Keep; Keep.Reserve(20); for (int32 t = 0; t < 5; t++) for (int32 k = 0; k < 4; k++) { TArray<ANSICHAR>& A = Keep.AddDefaulted_GetRef(); for (const char* q = Tk[k]; *q; q++) A.Add(*q == '#' ? Tm[t] : *q); A.Add(0); R.Add({ uint8(Tool + t * 4 + k), 1, A.GetData() }); }
	R.Append({ { Bricks, 1, "bb|bb" }, { RoofTile, 4, "b  |bb |bbb" }, { Paving, 4, "cc|cc" }, { Concrete, 8, "aaaaccccy", true }, { Plaster, 4, "aayy", true }, { RedWood, 8, "ppp|p1p|ppp" }, { StrawBale, 1, "ttt|ttt|ttt" }, { Straw, 9, "x", true }, { Cloth, 1, "ttt|ttt" },
		{ Wheel, 4, "rrr|rir|rrr" }, { Chip, 2, " u |zgz| u " }, { Engine, 1, "iii|ueu|iii" }, { Shell, 1, "ili|i i|iii" }, { Wing, 1, "iii|vvv" }, { Prop, 1, "i i| s |i i" }, { Rotor, 1, "oio" }, { Lamp, 1, "rlr| e " }, { Kit, 1, "isi|iii" },
		{ Craft + DkMade::Dinghy, 1, "p p|ppp" }, { Craft + DkMade::Sail, 1, " v |vsv|ppp" }, { Craft + DkMade::Motor, 1, "pmp|ppp" }, { Craft + DkMade::Plane, 1, " o |nqn|hmh" }, { Craft + DkMade::Heli, 1, " j |qme|i i" } });
	static const char* Cr[FDkModel::Num] = { " l | q |hmh", " l |iqi|hmh", "iil|iqi|hmh", "qqq|qmq|hhh", "lel|iqi|hmh", " g |eqe|hmh", " l |qpp|hmh", " q |hmh", "lll| q |hmh", " l |eqe|hmh", "lll|qqq|hmh", "lll|iqi|hmh", "rrr|iqi|hmh", "ll | q |hmh", "lel| q |hmh", "ded|eqe|hmh" }; for (int32 i = 0; i < FDkModel::Num; i++) R.Add({ uint8(Car + i), 1, Cr[i] }); return R;
}
static void Rows(const char* P, char (&G)[9], int32& W, int32& H)
{ // the pattern without empty edges, from the upper left corner
	char Q[9]; FMemory::Memset(Q, ' ', 9); int32 x = 0, y = 0; for (; *P; P++) if (*P == '|') { x = 0; y++; } else { if (x < 3 && y < 3) Q[y * 3 + x] = *P; x++; } int32 x0 = 3, x1 = -1, y0 = 3, y1 = -1; for (int32 i = 0; i < 9; i++) if (Q[i] != ' ') { x0 = FMath::Min(x0, i % 3); x1 = FMath::Max(x1, i % 3); y0 = FMath::Min(y0, i / 3); y1 = FMath::Max(y1, i / 3); } W = x1 - x0 + 1; H = y1 - y0 + 1; FMemory::Memset(G, ' ', 9); for (int32 j = 0; j < H; j++) for (int32 i = 0; i < W; i++) G[j * 3 + i] = Q[(j + y0) * 3 + i + x0];
}
FDkSlot FDkBag::Match(const FDkSlot* G)
{
	int32 x0 = 3, x1 = -1, y0 = 3, y1 = -1, n = 0; for (int32 i = 0; i < 9; i++) if (G[i].K) { n++; x0 = FMath::Min(x0, i % 3); x1 = FMath::Max(x1, i % 3); y0 = FMath::Min(y0, i / 3); y1 = FMath::Max(y1, i / 3); } if (!n) return {}; const int32 w = x1 - x0 + 1, h = y1 - y0 + 1;
	for (const FDkRecipe& R : All())
	{
		bool ok = false; if (R.bLoose) { TArray<uint8> L; for (int32 i = 0; i < 9; i++) if (G[i].K) L.Add(G[i].K); ok = L.Num() == FCStringAnsi::Strlen(R.P); for (const char* q = R.P; *q && ok; q++) { const int32 i = L.IndexOfByPredicate([&](uint8 k) { return Fits(*q, k); }); ok = i != INDEX_NONE; if (ok) L.RemoveAt(i); } }
		else { char P[9]; int32 W, H; Rows(R.P, P, W, H); if (W != w || H != h) continue; for (int32 m = 0; m < 2 && !ok; m++) { ok = true; for (int32 j = 0; j < h && ok; j++) for (int32 i = 0; i < w && ok; i++) { const char c = P[j * 3 + (m ? w - 1 - i : i)]; const uint8 k = G[(j + y0) * 3 + i + x0].K; ok = c == ' ' ? !k : Fits(c, k); } } }
		if (ok) return { R.Out, R.N, 0 };
	}
	return {};
}
void FDkBag::Made() { for (FDkSlot& q : Grid) if (q.K) q.Less(); bDirty = true; }
bool FDkBag::Lay(const FDkRecipe& R, bool bBench)
{
	char P[9]; int32 W, H; if (R.bLoose) { const int32 n = FCStringAnsi::Strlen(R.P), side = bBench ? 3 : 2; if (n > side * side) return false; FMemory::Memset(P, ' ', 9); for (int32 i = 0; i < n; i++) P[i / side * 3 + i % side] = R.P[i]; } else { Rows(R.P, P, W, H); if (!bBench && (W > 2 || H > 2)) return false; if (W == 1 && bBench) for (int32 j = 0; j < 3; j++) Swap(P[j * 3], P[j * 3 + 1]); }
	{ const FDkSlot h = Hand; Hand = FDkSlot(); bool same = true; for (int32 i = 0; i < 9; i++) same &= P[i] == ' ' ? !Grid[i].K : Fits(P[i], Grid[i].K); if (!same) Home(); Hand = h; } FDkSlot Was[36]; FDkSlot GWas[9]; for (int32 i = 0; i < 36; i++) Was[i] = S[i]; for (int32 i = 0; i < 9; i++) GWas[i] = Grid[i]; // one more of each, all or nothing
	for (int32 i = 0; i < 9; i++) if (P[i] != ' ') { bool got = false; if (Grid[i].K && !Fits(P[i], Grid[i].K) || Grid[i].N >= Max(Grid[i].K) && Grid[i].K) got = false; else for (FDkSlot& q : S) if (q.K && Fits(P[i], q.K) && (!Grid[i].K || Grid[i].K == q.K)) { if (Grid[i].K) Grid[i].N++; else Grid[i] = { q.K, 1, q.Worn }; q.Less(); got = true; break; } if (!got) { for (int32 k = 0; k < 36; k++) S[k] = Was[k]; for (int32 k = 0; k < 9; k++) Grid[k] = GWas[k]; return false; } }
	bDirty = true; return true;
}
TArray<FString> FDkBag::Prove() const
{ // each recipe gives what it says, and everything can be made from what is found in the ground, on trees and in fields
	TArray<FString> Bad; for (const FDkRecipe& R : All()) for (int32 m = 0; m < 2; m++) { FDkSlot G[9]; char P[9]; int32 W = 3, H = 3; if (R.bLoose) { FMemory::Memset(P, ' ', 9); for (int32 i = 0; R.P[i]; i++) P[m ? 8 - i : i] = R.P[i]; } else Rows(R.P, P, W, H); for (int32 j = 0; j < H; j++) for (int32 i = 0; i < W; i++) { const char c = P[j * 3 + (m && !R.bLoose ? W - 1 - i : i)]; if (c == ' ') continue; const int32 at = R.bLoose ? j * 3 + i : (j + 3 - H) * 3 + i + (m ? 3 - W : 0); G[at] = { Shown(c), 1, 0 }; if (!Shown(c)) Bad.Add(FString::Printf(TEXT("no thing for %c"), TCHAR(c))); } const FDkSlot q = Match(G); if (q.K != R.Out || q.N != R.N) Bad.Add(FString::Printf(TEXT("%s gives %d %s"), *Name(R.Out), int32(q.N), *Name(q.K))); }
	TSet<uint8> Got = { DkI::Dirt, DkI::Log, DkI::Straw, DkI::Clay, DkI::Sand, DkI::Cobble, DkI::Coal, DkI::RawIron, DkI::RawCopper, DkI::RawGold, DkI::Diamond, DkI::Quartz, DkI::Shale }; for (bool more = true; more;) { more = false; for (uint8 k = 1; k < DkI::Count; k++) if (Got.Contains(k) && Smelt(k) && !Got.Contains(Smelt(k))) { Got.Add(Smelt(k)); more = true; } for (const FDkRecipe& R : All()) { if (Got.Contains(R.Out)) continue; bool ok = true; for (const char* q = R.P; *q; q++) ok &= *q == ' ' || *q == '|' || Got.Contains(Shown(*q)); if (ok) { Got.Add(R.Out); more = true; } } }
	for (int32 k = 1; k < DkI::Count; k++) if (!Name(uint8(k)).IsEmpty() && !Got.Contains(uint8(k))) Bad.Add(Name(uint8(k)) + TEXT(" cannot be made")); return Bad;
}

// ------------------------------------------------------------------ the ground
static uint32 BagHash(int32 x, int32 y, int32 z, uint32 s) { uint32 h = uint32(x) * 73856093u ^ uint32(y) * 19349663u ^ uint32(z) * 83492791u ^ s * 2654435761u; h ^= h >> 13; h *= 1274126177u; return h ^ (h >> 16); }
uint8 FDkBag::Earth(int32 X, int32 Y, int32 Z, int32 D)
{ // lumps of about three metres, the same for everybody; the deeper the dearer
	using namespace DkI; auto Lump = [&](int32 s, int32 k) { return BagHash(FMath::FloorToInt((X + s) / 3.f), FMath::FloorToInt((Y + s * 2) / 3.f), FMath::FloorToInt((Z + s) / 3.f), k) % 1000; }; const uint32 f = BagHash(X, Y, Z, 7) % 100; if (D < 1) return Dirt; if (D < 4) return Lump(0, 1) < 260 && f < 85 ? Clay : Lump(1, 2) < 280 && f < 85 ? Sand : Dirt; if (f >= 60) return Cobble;
	if (D >= 20 && Lump(2, 3) < 45) return Diamond; if (D >= 12 && Lump(0, 4) < 65) return RawGold; if (D >= 7 && Lump(1, 5) < 80) return Quartz; if (D >= 5 && Lump(2, 6) < 170) return RawIron; if (Lump(0, 8) < 120) return RawCopper; if (Lump(1, 9) < 140) return Shale; if (Lump(2, 10) < 170) return Coal; return Cobble;
}
float FDkBag::Time(uint8 W, bool bEarth, uint8 With, bool& bDrop)
{
	using namespace DkI; struct FH { float H; int32 Kind, Need; }; /* hardness, the tool for it, and the tier without which nothing is left: -1 any hand */ auto Of = [&]() -> FH { if (bEarth) switch (W) { case Dirt: case Sand: return { .5f, 1, -1 }; case Clay: return { .6f, 1, -1 }; case Cobble: return { 1.5f, 0, 0 }; case RawIron: case RawCopper: return { 3, 0, 1 }; case RawGold: case Diamond: return { 3, 0, 2 }; default: return { 3, 0, 0 }; }
		switch (W) { case Dirt: return { .5f, 1, -1 }; case Planks: case RedWood: case Log: return { 2, 2, -1 }; case Glass: return { .3f, -2, 9 }; case StrawBale: return { .5f, 3, -1 }; case Bench: case Chest: return { 2.5f, 2, -1 }; case Concrete: return { 1.8f, 0, 0 }; case Plaster: return { 1.25f, 0, 0 }; case Oven: return { 3.5f, 0, 0 }; default: return { 2, 0, 0 }; } };
	const FH h = Of(); const bool right = ToolKind(With) == h.Kind; const int32 t = IsTool(With) ? (With - Tool) / 4 : -1; static const int32 Level[] = { 0, 1, 2, 0, 3 }; static const float Sp[] = { 2, 4, 6, 12, 8 }; bDrop = h.Need < 0 || h.Need < 9 && right && Level[t] >= h.Need; const float per = (right ? Sp[t] : 1) / h.H / (bDrop || h.Need == 9 ? 30 : 100); return FMath::CeilToFloat(1 / per) / 20; // twentieths of a second
}

// ------------------------------------------------------------------ carrying
int32 FDkBag::Add(uint8 K, int32 N, uint16 Worn)
{
	if (!K) return 0; const int32 m = Max(K); bDirty = true; for (FDkSlot& q : S) if (N > 0 && q.K == K && q.Worn == Worn && q.N < m) { const int32 n = FMath::Min(N, m - q.N); q.N += n; N -= n; } for (FDkSlot& q : S) if (N > 0 && !q.K) { const int32 n = FMath::Min(N, m); q = { K, uint8(n), Worn }; N -= n; } return N;
}
bool FDkBag::Room(uint8 K, int32 N) const { const int32 m = Max(K); for (const FDkSlot& q : S) N -= !q.K ? m : q.K == K && !q.Worn ? m - q.N : 0; return N <= 0; }
void FDkBag::Used(int32 n) { FDkSlot& q = S[At]; const int32 w = Wear(q.K); if (!w) return; bDirty = true; q.Worn += n; if (q.Worn >= w) q = FDkSlot(); }
void FDkBag::Home() { auto Put = [&](FDkSlot& q) { if (!q.K) return; const int32 r = Add(q.K, q.N, q.Worn); if (r) q.N = r; else q = FDkSlot(); }; Put(Hand); for (FDkSlot& q : Grid) Put(q); }
void FDkBag::Tick(float Dt)
{
	for (auto& o : Ovens)
	{ // ten seconds for each piece
		FDkOven& O = o.Value; const uint8 k = Smelt(O.In.K); const bool can = k && (!O.Out.K || O.Out.K == k && O.Out.N < Max(k)); if (O.Burn > 0) O.Burn -= Dt; if (O.Burn <= 0 && can && Fuel(O.Fuel.K) > 0) { O.Full = Fuel(O.Fuel.K); O.Burn += O.Full; O.Fuel.Less(); bDirty = true; } if (O.Burn <= 0) O.Burn = 0;
		if (O.Burn > 0 && can) { O.Done += Dt; if (O.Done >= 10) { O.Done = 0; O.In.Less(); if (O.Out.K) O.Out.N++; else O.Out = { k, 1, 0 }; bDirty = true; } } else O.Done = can ? FMath::Max(0.f, O.Done - Dt * 2) : 0;
	}
	if (bDirty && FPlatformTime::Seconds() > SaveAt) { SaveAt = FPlatformTime::Seconds() + 8; Save(); }
}
static FString BagFile() { return FPaths::ProjectSavedDir() / TEXT("DkBag.bin"); }
static void BagIO(FArchive& A, FDkBag& B)
{
	int32 v = 1; A << v; if (v != 1) { A.SetError(); return; } auto Sl = [&](FDkSlot& s) { A << s.K << s.N << s.Worn; if (s.K >= DkI::Count || FDkBag::Name(s.K).IsEmpty() || !s.N || s.N > FDkBag::Max(s.K)) s = FDkSlot(); }; for (FDkSlot& s : B.S) Sl(s); for (FDkSlot& s : B.Grid) Sl(s); Sl(B.Hand); A << B.At << B.bFree; B.At = FMath::Clamp(B.At, 0, 8);
	int32 n = B.Ovens.Num(); A << n; if (A.IsLoading()) { if (n < 0 || n > 100000) { A.SetError(); return; } for (int32 i = 0; i < n && !A.IsError(); i++) { FIntVector c; FDkOven o; A << c; Sl(o.In); Sl(o.Fuel); Sl(o.Out); A << o.Burn << o.Full << o.Done; o.Full = FMath::Max(1.f, o.Full); B.Ovens.Add(c, o); } } else for (auto& o : B.Ovens) { A << o.Key; Sl(o.Value.In); Sl(o.Value.Fuel); Sl(o.Value.Out); A << o.Value.Burn << o.Value.Full << o.Value.Done; }
	n = B.Chests.Num(); A << n; if (A.IsLoading()) { if (n < 0 || n > 100000) { A.SetError(); return; } for (int32 i = 0; i < n && !A.IsError(); i++) { FIntVector c; A << c; TArray<FDkSlot> q; q.SetNum(27); for (FDkSlot& s : q) Sl(s); B.Chests.Add(c, q); } } else for (auto& c : B.Chests) { A << c.Key; for (FDkSlot& s : c.Value) Sl(s); }
	n = B.Own.Num(); A << n; if (A.IsLoading()) { if (n < 0 || n > 2000) { A.SetError(); return; } B.Own.SetNum(n); } for (FDkBag::FOwn& o : B.Own) A << o.Id << o.P << o.R;
}
void FDkBag::Save() { bDirty = false; if (bTest) return; TArray<uint8> D; FMemoryWriter W(D); BagIO(W, *this); if (FFileHelper::SaveArrayToFile(D, *(BagFile() + TEXT(".new")))) IFileManager::Get().Move(*BagFile(), *(BagFile() + TEXT(".new"))); }
void FDkBag::Load() { TArray<uint8> D; if (bTest || !FFileHelper::LoadFileToArray(D, *BagFile(), FILEREAD_Silent)) return; FMemoryReader R(D); BagIO(R, *this); if (R.IsError()) { UE_LOG(LogTemp, Warning, TEXT("DK bag: the file cannot be read, kept as .bad")); IFileManager::Get().Copy(*(BagFile() + TEXT(".bad")), *BagFile()); *this = FDkBag(); } }

void FDkBag::Crafts(ADkPlayerController* PC, bool bBack)
{ // our own planes and boats stand where we left them, also after a night's sleep
	if (!PC->Sites) return; for (int32 i = Own.Num(); i--;) { FOwn& o = Own[i]; ADkCraft* C = nullptr; for (ADkCraft* q : PC->Sites->Crafts) if (IsValid(q) && q->Id == o.Id) C = q; if (bBack && !C) DkMade::Make(PC->GetWorld(), o.Id, o.P, o.R); else if (!bBack && C && !C->GetController() && FVector::Dist(C->GetActorLocation(), o.P) > 50) { o.P = C->GetActorLocation(); o.R = FRotator(0, C->GetActorRotation().Yaw, 0); C->HomeAt = FTransform(o.R, o.P); bDirty = true; } }
}
bool FDkBag::Use(ADkPlayerController* PC, ADkDig* D)
{
	const FDkSlot h = Held(); ADkCharacter* Me = PC->Man(); ADkWorld* W = ADkWorld::Get(PC); if (!h.K || !Me || !W) return false; auto Say = [&](const FString& T) { PC->Toast = T; PC->ToastT = 4; }; const FRotator Y(0, PC->GetControlRotation().Yaw, 0); const FVector f = Y.Vector(), P = Me->GetActorLocation();
	if (h.K == DkI::Kit) { ADkCar* C = PC->Car(); if (!C || FVector::Dist(C->GetActorLocation(), P) > 450) Say(TEXT("G\u00e5 hen til bilen med v\u00e6rkt\u00f8jskassen")); else if (!C->Dents || C->Dents->Blows == 0) Say(TEXT("Bilen fejler ikke noget")); else { C->Dents->Mend(); Used(); Say(TEXT("S\u00e5 er bilen rettet op")); } return true; }
	if (h.K < DkI::Car) return false; const bool car = h.K < DkI::Craft; const int32 k = h.K - DkI::Craft; const FDkModel* M = car ? &FDkModel::Get(h.K - DkI::Car) : nullptr; const float half = car ? M->HalfL : k == DkMade::Plane ? 380 : k == DkMade::Heli ? 200 : k == DkMade::Sail ? 460 : 300, side = car ? M->HalfW : k == DkMade::Plane ? 560 : k == DkMade::Heli ? 120 : 120;
	if (!car && k >= DkMade::Motor)
	{ // the nearest place where the whole hull is afloat, beside us rather than before us if that is nearer, and near enough to step aboard
		const float hl = k == DkMade::Sail ? 460 : k == DkMade::Dinghy ? 210 : 320, hw = k == DkMade::Sail ? 150 : k == DkMade::Dinghy ? 85 : 120; bool wet = false; const double t0 = FPlatformTime::Seconds(); FCollisionQueryParams Qb; Qb.AddIgnoredActor(Me); for (TActorIterator<ADkGirl> g(PC->GetWorld()); g; ++g) Qb.AddIgnoredActor(*g); // on a grid of half a metre: is it water, and deep enough
		TMap<FIntPoint, bool> Seen; auto Deep = [&](const FVector& p) { const FIntPoint g(FMath::RoundToInt(p.X / 50), FMath::RoundToInt(p.Y / 50)); if (const bool* b = Seen.Find(g)) return *b; const FVector c(g.X * 50., g.Y * 50., 0); double l; FHitResult h; return Seen.Add(g, W->Water(DkGeo::ToEN(c), l) && !PC->GetWorld()->LineTraceSingleByChannel(h, c + FVector(0, 0, l * 100 + 60), c + FVector(0, 0, l * 100 - (k == DkMade::Dinghy ? 45 : 60)), ECC_Vehicle, Qb)); };
		for (const double reach : { 320., 700. }) // rather close by; ADkSites::Near lets one board a boat of one's making a little farther out, for shallow shores
		{
		float best = 0; FVector at = P; FRotator Rb = Y;
		for (float d = 100; d < 1500; d += 40) for (int32 t = 0; t < 5; t++)
		{
			const FVector p = P + f.RotateAngleAxis((t + 1) / 2 * (t % 2 ? 14 : -14), FVector::UpVector) * d; double wl = 0; if (!W->Water(DkGeo::ToEN(p), wl)) continue; wet = true; if (!Deep(p)) continue; FRotator R = Y; float far = 0;
			for (int32 a = 0; a < 24; a++) { // the bow towards the most open water, or away from us where all is open
			const FRotator Rt(0, Y.Yaw + (a + 1) / 2 * (a % 2 ? 15 : -15), 0); const FVector u = Rt.Vector(), v(-u.Y, u.X, 0);
			bool ok = true; for (int32 m = -2; m < 3 && ok; m++) for (int32 n = -1; n < 2 && ok; n++) ok = Deep(p + u * (m * .5f * (hl + 60)) + v * (n * (hw + 50))); if (!ok) continue; const FVector o = P - p; const double gx = FMath::Max(0., FMath::Abs(o | u) - hl), gy = FMath::Max(0., FMath::Abs(o | v) - hw), gz = FMath::Max(0., P.Z - wl * 100 - 40); if (gx * gx + gy * gy + gz * gz > reach * reach) continue; float q = hl + 100; while (q < 4000 && Deep(p + u * q) && Deep(p + u * q + v * (hw + 50)) && Deep(p + u * q - v * (hw + 50))) q += 150; if (q > far + 100) { far = q; R = Rt; } }
			if (far <= 0) continue;
			const FVector to(p.X, p.Y, wl * 100); if (far - d <= best || PC->GetWorld()->OverlapBlockingTestByChannel(to + FVector(0, 0, 70), R.Quaternion(), ECC_Vehicle, FCollisionShape::MakeBox(FVector(hl, hw, 50)), Qb)) continue; best = far - d; at = to; Rb = R;
		}
		if (best <= 0) continue; const int32 id = DkMade::Free(PC->Sites, k); if (id < 0) return true; ADkCraft* C = DkMade::Make(PC->GetWorld(), id, at, Rb); if (!C) return true; Own.Add({ id, at, Rb }); S[At].Less(); bDirty = true; Say(Name(h.K) + TEXT(" er sat i vandet. Tryk E for at g\u00e5 om bord")); UE_LOG(LogTemp, Display, TEXT("DK make: %s %d in the water, reach %.0f, score %.0f m, %d looked at, %.0f ms"), *Name(h.K), id, reach, best / 100, Seen.Num(), (FPlatformTime::Seconds() - t0) * 1000); return true;
		}
		Say(wet ? TEXT("Her er for lavt eller smalt til den b\u00e5d. Pr\u00f8v helt ude ved kanten eller et andet sted") : TEXT("St\u00e5 ved vandet og se ud over det")); return true;
	}
	const FVector p = P + f * (half + 160); double z; if (!W->Ground(DkGeo::ToEN(p), z)) return true; FCollisionQueryParams Q; Q.AddIgnoredActor(Me); const FVector mid(p.X, p.Y, z * 100 + 130); if (double w; W->Water(DkGeo::ToEN(p), w) || PC->GetWorld()->OverlapBlockingTestByChannel(mid, Y.Quaternion(), ECC_Vehicle, FCollisionShape::MakeBox(FVector(half, side, 70)), Q)) { Say(TEXT("Her er ikke plads. Find et fladt sted uden noget i vejen")); return true; }
	if (car)
	{ // it becomes our own car; the old one stays where it stood
		ADkCar* C = PC->Car(); if (!C) return true; if (FVector::Dist(C->GetActorLocation(), P) < 24000 && PC->Traffic) PC->Traffic->Park(C->Model, C->Colour, C->GetActorTransform()); static const FLinearColor Cs[] = { { .5f, .02f, .02f }, { .02f, .06f, .3f }, { .55f, .56f, .58f }, { .8f, .8f, .78f }, { .02f, .02f, .025f }, { .03f, .2f, .06f }, { .7f, .35f, .02f }, { .1f, .35f, .5f } };
		C->SetActorLocationAndRotation(FVector(p.X, p.Y, z * 100 + 30), Y, false, nullptr, ETeleportType::TeleportPhysics); C->Dress(h.K - DkI::Car, Cs[FMath::RandRange(0, 7)]); C->Dents->Mend(); C->Fuel = 48;
	}
	else { const int32 id = DkMade::Free(PC->Sites, k); if (id < 0) return true; const FVector at(p.X, p.Y, z * 100 + (k == DkMade::Heli ? 97 : 117)); if (!DkMade::Make(PC->GetWorld(), id, at, Y)) return true; Own.Add({ id, at, Y }); }
	S[At].Less(); bDirty = true; Say(Name(h.K) + TEXT(" er klar. Tryk E for at stige ind")); UE_LOG(LogTemp, Display, TEXT("DK make: %s stands here"), *Name(h.K)); return true;
}

// ------------------------------------------------------------------ pictures, 32 x 32, painted here
struct FDkPaint
{
	FColor P[1024]; FDkPaint() { FMemory::Memzero(P, sizeof P); } void Set(int32 x, int32 y, FColor c) { if (x >= 0 && y >= 0 && x < 32 && y < 32) P[y * 32 + x] = c; } static FColor Lit(FColor c, float k) { return FColor(uint8(FMath::Clamp(c.R * k, 0.f, 255.f)), uint8(FMath::Clamp(c.G * k, 0.f, 255.f)), uint8(FMath::Clamp(c.B * k, 0.f, 255.f)), 255); }
	void Box(int32 x, int32 y, int32 w, int32 h, FColor c) { for (int32 j = 0; j < h; j++) for (int32 i = 0; i < w; i++) Set(x + i, y + j, Lit(c, i == 0 || j == 0 ? 1.18f : i == w - 1 || j == h - 1 ? .72f : 1)); }
	void Disc(float x, float y, float r, FColor c, float ry = 0) { if (!ry) ry = r; for (int32 j = 0; j < 32; j++) for (int32 i = 0; i < 32; i++) { const float a = (i + .5f - x) / r, b = (j + .5f - y) / ry, d = a * a + b * b; if (d < 1) Set(i, j, Lit(c, 1.15f - .3f * (a + b) - (d > .75f ? .2f : 0))); } }
	void Line(float x0, float y0, float x1, float y1, float w, FColor c) { for (int32 j = 0; j < 32; j++) for (int32 i = 0; i < 32; i++) { const FVector2D p(i + .5, j + .5), a(x0, y0), d = FVector2D(x1, y1) - a; const float t = FMath::Clamp(float(((p - a) | d) / FMath::Max(.01, d.SizeSquared())), 0.f, 1.f); const FVector2D o = p - a - d * t; if (o.Size() < w) Set(i, j, Lit(c, o.X + o.Y < 0 ? 1.12f : .85f)); } }
	void Rim() { FColor Q[1024]; FMemory::Memcpy(Q, P, sizeof P); auto At = [&](int32 x, int32 y) { return x >= 0 && y >= 0 && x < 32 && y < 32 && Q[y * 32 + x].A; }; for (int32 y = 0; y < 32; y++) for (int32 x = 0; x < 32; x++) if (!At(x, y) && (At(x - 1, y) || At(x + 1, y) || At(x, y - 1) || At(x, y + 1))) P[y * 32 + x] = FColor(22, 22, 26, 255); }
	void Cube(TFunctionRef<FColor(int32, int32, int32)> T) { for (int32 y = 0; y < 32; y++) for (int32 x = 0; x < 32; x++) { const float a = x + .5f - 16, b = y + .5f; const float u = (b - 1) + a * .5f, v = (b - 1) - a * .5f; if (u >= 0 && u < 15 && v >= 0 && v < 15) { Set(x, y, Lit(T(0, int32(u * 16 / 15), int32(v * 16 / 15)), 1.12f)); continue; } const float h = b - (16 - FMath::Abs(a) * .5f); if (FMath::Abs(a) < 15 && h >= 0 && h < 15) Set(x, y, Lit(T(a < 0 ? 1 : 2, a < 0 ? int32((a + 15) * 16 / 15) : int32(a * 16 / 15), int32(h * 16 / 15)), a < 0 ? .85f : .66f)); } }
};
static void PaintThing(FDkPaint& P, uint8 K)
{
	using namespace DkI; auto Rn = [&](int32 x, int32 y, int32 n) { return BagHash(x, y, K, 5) % n; }; const FColor Wood(168, 124, 78), Iron_(206, 208, 212), Dark(52, 54, 60), Rub(38, 38, 42);
	if (K && K < 16)
	{
		static const FColor Base[] = { FColor(), FColor(98, 72, 50), FColor(178, 134, 84), FColor(158, 74, 54), FColor(168, 166, 160), FColor(170, 210, 225), FColor(232, 230, 222), FColor(182, 84, 52), FColor(150, 148, 144), FColor(206, 176, 84), FColor(142, 40, 30), FColor(168, 118, 68), FColor(118, 118, 120), FColor(170, 116, 52), FColor(126, 126, 128), FColor(104, 78, 50) };
		P.Cube([&](int32 s, int32 u, int32 v) -> FColor { const FColor c = Base[K]; const float n = .92f + Rn(u + s * 31, v, 17) * .01f; switch (K) { case Planks: case RedWood: return FDkPaint::Lit(c, v % 4 == 3 || (u + v / 4 * 5) % 11 == 0 && v % 4 != 3 ? .72f : n); case Bricks: return v % 4 == 3 || (u + (v / 4 % 2) * 4) % 8 == 7 ? FColor(196, 188, 176) : FDkPaint::Lit(c, n); case Glass: return u < 1 || v < 1 || u > 14 || v > 14 ? FColor(228, 240, 244) : (u - v == 3 || u - v == 4) && u > 4 && u < 12 ? FColor(235, 248, 252) : c; case RoofTile: return FDkPaint::Lit(c, v % 5 == 4 ? .6f : u % 4 == 0 ? .8f : n + .05f); case Paving: return FDkPaint::Lit(c, u % 8 == 7 || v % 8 == 7 ? .68f : n); case StrawBale: return s == 0 ? FDkPaint::Lit(c, .8f + Rn(u, v, 9) * .045f) : v == 4 || v == 11 ? FColor(140, 50, 36) : FDkPaint::Lit(c, .85f + Rn(u, v / 3, 9) * .04f);
			case Cobble: { const int32 a = (u + v / 4 % 2 * 3) / 5, b = v / 4; return FDkPaint::Lit(c, (u + v / 4 % 2 * 3) % 5 == 4 || v % 4 == 3 ? .55f : .88f + BagHash(a, b, s, 3) % 30 * .01f); } case Log: return s ? FDkPaint::Lit(c, u % 3 == 0 ? .7f : .9f + Rn(u, v, 20) * .01f) : FVector2D(u - 7.5, v - 7.5).Size() > 7 ? c : FDkPaint::Lit(FColor(190, 150, 98), int32(FVector2D(u - 7.5, v - 7.5).Size()) % 2 ? .82f : 1); case Bench: return s == 0 ? (u == 0 || v == 0 || u > 14 || v > 14 || u % 5 == 0 || v % 5 == 0 ? FColor(98, 64, 36) : FColor(196, 152, 98)) : v < 3 ? FColor(98, 64, 36) : s == 1 && u > 3 && u < 6 && v > 4 && v < 13 || s == 1 && u > 1 && u < 9 && v > 4 && v < 7 ? FColor(190, 192, 196) : s == 2 && u > 8 && u < 11 && v > 5 && v < 14 ? FColor(210, 180, 130) : FDkPaint::Lit(c, n); case Oven: return s == 1 && u > 3 && u < 12 && v > 7 && v < 14 ? (v > 11 ? FColor(240, 130, 30) : FColor(26, 24, 24)) : FDkPaint::Lit(c, u % 8 == 7 || v % 5 == 4 ? .72f : n); case Chest: return u == 0 || v == 0 || u > 14 || v > 14 || s && v == 5 ? FColor(86, 54, 24) : s == 1 && u > 5 && u < 10 && v > 3 && v < 8 ? FColor(214, 216, 220) : FDkPaint::Lit(c, n); default: return FDkPaint::Lit(c, .88f + Rn(u + s * 17, v, 24) * .01f); } }); return;
	}
	auto Lump = [&](FColor a, FColor b) { P.Disc(15, 17, 10, a, 8); P.Disc(20, 13, 6, FDkPaint::Lit(a, 1.08f)); P.Disc(10, 13, 5, FDkPaint::Lit(a, .92f)); if (b.A) for (int32 i = 0; i < 7; i++) P.Disc(8 + BagHash(i, 1, K, 2) % 15, 11 + BagHash(i, 2, K, 2) % 11, 2, b); }; auto Bar = [&](FColor c) { for (int32 y = 0; y < 9; y++) for (int32 x = 5 - y / 3; x < 27 + y / 3; x++) P.Set(x, 13 + y, FDkPaint::Lit(c, y < 3 ? 1.22f : x < 9 ? .95f : .78f)); }; const FColor No(0, 0, 0, 0), St(124, 124, 126);
	if (FDkBag::IsTool(K))
	{
		static const FColor T[] = { FColor(158, 114, 68), FColor(134, 134, 136), FColor(218, 220, 224), FColor(246, 206, 60), FColor(96, 224, 216) }; const FColor c = T[(K - Tool) / 4]; const int32 k = (K - Tool) % 4; P.Line(6, 27, k == 1 ? 18 : 22, k == 1 ? 15 : 11, 1.7f, FColor(122, 84, 46));
		if (k == 0) { P.Line(10, 5.5f, 18, 6, 2.1f, c); P.Line(18, 6, 24, 9, 2.6f, c); P.Line(24, 9, 26.5f, 15, 2.6f, c); P.Line(26.5f, 15, 26.5f, 22, 2.1f, c); } else if (k == 1) { P.Disc(22.5f, 9.5f, 6, c); P.Line(17, 15, 21, 11, 3.4f, c); } else if (k == 2) { P.Disc(16, 10, 6, c); P.Disc(20, 12, 5, c); P.Line(22, 7, 25, 12, 2.2f, c); } else { P.Line(20, 12, 25, 5, 1.8f, c); P.Line(25, 5, 18, 3, 2, c); P.Line(18, 3, 9, 6, 2, c); P.Line(9, 6, 5, 11, 1.4f, c); } P.Rim(); return;
	}
	auto Wheels = [&](float a, float b, float y, float r) { for (float x : { a, b }) { P.Disc(x, y, r, Rub); P.Disc(x, y, r * .5f, Iron_); } };
	if (K >= Car && K < Car + FDkModel::Num)
	{ // from its own measures: long or short, low or high, where the cab is
		const FDkModel& m = FDkModel::Get(K - Car); static const FColor Cs[] = { FColor(196, 46, 40), FColor(50, 96, 176), FColor(236, 236, 230), FColor(226, 170, 40), FColor(188, 192, 198), FColor(230, 74, 30), FColor(60, 110, 70), FColor(120, 190, 200) }; const FColor c = Cs[(K - Car) % 8]; const float k = 29 / FMath::Max(440.f, m.HalfL * 2), l = m.HalfL * k, base = 24, r = FMath::Max(2.8f, m.R * k * 1.35f), top = base - m.High * k * 1.35f, belt = base - m.Belt * k * 1.35f, cx = 16 + m.CabX * k * -1, cl = m.CabL * k / 2; const bool tall = m.High > 190; // seen from its left, nose to the left
		P.Box(FMath::RoundToInt(16 - l), FMath::RoundToInt(belt), FMath::RoundToInt(l * 2), FMath::Max(3, FMath::RoundToInt(base - belt - 1)), c); for (int32 y = FMath::RoundToInt(top); y < FMath::RoundToInt(belt); y++) { const float q = tall ? .5f : (y - top) / FMath::Max(1.f, belt - top) * 3.2f; for (int32 x = FMath::RoundToInt(FMath::Max(16 - l, cx - cl + 3.2f - q)); x < FMath::RoundToInt(FMath::Min(16 + l, cx + cl - 2.4f + q * .7f)); x++) P.Set(x, y, y == FMath::RoundToInt(top) || tall && x % 5 == 0 ? FDkPaint::Lit(c, 1.1f) : FColor(120, 158, 178, 255)); } Wheels(16 - m.Front * k, 16 - m.Back * k, base, r); P.Rim(); return;
	}
	switch (K)
	{
	case Stick: P.Line(8, 26, 24, 6, 1.8f, FColor(138, 98, 56)); break; case Coal: Lump(FColor(44, 44, 48), No); break; case Charcoal: Lump(FColor(66, 56, 46), No); break; case RawIron: Lump(St, FColor(206, 160, 128)); break; case RawCopper: Lump(St, FColor(216, 116, 62)); break; case RawGold: Lump(St, FColor(248, 208, 64)); break; case Quartz: Lump(St, FColor(240, 236, 230)); break; case Clay: Lump(FColor(158, 128, 110), No); break; case Sand: P.Disc(16, 22, 12, FColor(222, 204, 150), 5); P.Disc(16, 18, 7, FColor(222, 204, 150), 6); break; case Shale: Lump(FColor(70, 62, 54), FColor(150, 116, 50)); break;
	case Iron: Bar(FColor(214, 214, 218)); break; case Copper: Bar(FColor(220, 122, 70)); break; case Gold: Bar(FColor(248, 208, 66)); break; case Brick: Bar(FColor(176, 84, 60)); break; case Rubber: P.Disc(16, 17, 10, Rub); P.Disc(16, 17, 5, No); for (int32 i = 0; i < 1024; i++) if (!P.P[i].R && !P.P[i].B) P.P[i] = No; break; case Diamond: for (int32 y = 0; y < 18; y++) { const float w = y < 5 ? 7 + y : 11 - (y - 5) * .88f; for (int32 x = 0; x < 32; x++) if (FMath::Abs(x + .5f - 16) < w) P.Set(x, 7 + y, FDkPaint::Lit(FColor(98, 226, 220), (x + y) % 7 < 2 ? 1.12f : x > 16 ? .82f : 1)); } break;
	case Straw: for (int32 i = 0; i < 6; i++) P.Line(12 + i * 1.6f, 27, 5 + i * 4.4f, 6 + (i % 2) * 2, 1, FColor(222, 190, 88)); P.Line(11, 19, 21, 19, 1.4f, FColor(150, 60, 40)); break; case Cloth: P.Box(6, 7, 20, 19, FColor(236, 232, 218)); for (int32 i = 0; i < 4; i++) P.Line(7, 11 + i * 4.2f, 25, 11 + i * 4.2f, .5f, FColor(204, 198, 180)); break; case Wheel: P.Disc(16, 16, 12, Rub); P.Disc(16, 16, 7, Iron_); P.Disc(16, 16, 2.4f, Dark); for (int32 i = 0; i < 5; i++) P.Disc(16 + 4.6f * FMath::Cos(i * 1.2566f), 16 + 4.6f * FMath::Sin(i * 1.2566f), 1.2f, Dark); break; case Chip: for (int32 i = 0; i < 5; i++) { P.Box(3, 7 + i * 4, 26, 2, FColor(222, 180, 70)); } P.Box(7, 5, 18, 22, FColor(36, 104, 62)); P.Box(11, 11, 10, 10, Dark); break;
	case Engine: P.Box(6, 12, 20, 13, FColor(136, 140, 146)); P.Box(8, 7, 16, 6, FColor(186, 50, 40)); for (int32 i = 0; i < 4; i++) P.Box(9 + i * 4, 4, 2, 4, Iron_); P.Disc(8, 20, 4.4f, Dark); P.Box(24, 15, 5, 4, Dark); break; case Shell: P.Box(2, 15, 28, 8, Iron_); P.Line(7, 15, 11, 9, 1, Iron_); P.Line(11, 9, 20, 9, 1, Iron_); P.Line(20, 9, 25, 15, 1, Iron_); P.Line(15.5f, 9, 15.5f, 15, .7f, Iron_); P.Disc(8, 24, 3.4f, No); P.Disc(24, 24, 3.4f, No); for (int32 y = 20; y < 28; y++) for (int32 x = 0; x < 32; x++) if (FVector2D(x + .5 - 8, y + .5 - 24).Size() < 3.6 || FVector2D(x + .5 - 24, y + .5 - 24).Size() < 3.6) P.Set(x, y, No); break;
	case Wing: P.Line(3, 22, 29, 10, 3.2f, FColor(236, 236, 230)); P.Line(23, 15.5f, 29, 12.5f, 1.4f, FColor(196, 44, 38)); break; case Prop: P.Line(6, 26, 26, 6, 2, FColor(60, 60, 66)); P.Line(5, 27, 8, 24, 2, FColor(236, 196, 50)); P.Line(24, 8, 27, 5, 2, FColor(236, 196, 50)); P.Disc(16, 16, 3.6f, Iron_); break; case Rotor: P.Line(1, 12, 31, 12, 1.2f, Dark); P.Line(1, 12, 4, 12, 1.2f, FColor(236, 196, 50)); P.Line(28, 12, 31, 12, 1.2f, FColor(236, 196, 50)); P.Box(14, 10, 5, 16, Iron_); break; case Lamp: P.Line(5, 20, 27, 20, 2, FColor(40, 70, 130)); P.Disc(16, 16, 7, Dark); P.Disc(16, 16, 5, FColor(255, 244, 170)); break; case Kit: P.Box(4, 13, 24, 13, FColor(196, 44, 38)); P.Line(11, 13, 11, 8, 1, Dark); P.Line(11, 8, 21, 8, 1, Dark); P.Line(21, 8, 21, 13, 1, Dark); P.Box(13, 16, 6, 4, Iron_); break;
	case Craft + DkMade::Plane: P.Line(4, 17, 26, 17, 3, FColor(236, 236, 230)); P.Line(26, 17, 29, 9, 1.6f, FColor(196, 44, 38)); P.Line(9, 11, 20, 11, 1.7f, FColor(196, 44, 38)); P.Line(12, 12, 12, 16, .6f, Dark); P.Line(2.5f, 11, 2.5f, 23, .8f, Dark); P.Disc(8, 23, 2, Rub); P.Disc(15, 23, 2, Rub); break; case Craft + DkMade::Heli: P.Line(15, 15, 29, 13, 1.5f, FColor(196, 44, 38)); P.Disc(10, 17, 7, FColor(196, 44, 38), 6); P.Disc(7.5f, 15.5f, 4, FColor(140, 190, 214)); P.Line(1, 7, 24, 7, .9f, Dark); P.Line(12, 7, 12, 11, .9f, Iron_); P.Line(3, 26, 19, 26, .9f, Dark); P.Line(7, 22, 6, 26, .7f, Dark); P.Line(14, 22, 15, 26, .7f, Dark); P.Line(29, 9, 29, 16, .9f, Dark); break;
	case Craft + DkMade::Motor: P.Line(5, 20, 27, 20, 3.4f, FColor(236, 236, 230)); P.Line(3, 17, 28, 17, 1, FColor(40, 80, 150)); P.Line(12, 16, 16, 10, 1, FColor(140, 190, 214)); P.Box(26, 14, 4, 9, Dark); break; case Craft + DkMade::Sail: P.Line(5, 25, 27, 25, 2.6f, Wood); P.Line(15, 3, 15, 23, .8f, FColor(122, 84, 46)); for (int32 y = 4; y < 22; y++) { for (int32 x = 17; x < 17 + (y - 3) * .55f; x++) P.Set(x, y, FColor(240, 238, 230)); for (int32 x = int32(14 - (y - 4) * .45f); x < 14; x++) P.Set(x, y, FColor(222, 220, 210)); } break; case Craft + DkMade::Dinghy: P.Line(6, 21, 26, 21, 3.4f, Wood); P.Line(3, 17, 29, 17, 1.2f, FColor(122, 84, 46)); P.Line(8, 24, 24, 10, .8f, FColor(200, 160, 110)); break;
	}
	P.Rim();
}
UTexture2D* FDkBag::Icon(uint8 K)
{
	static TMap<uint8, UTexture2D*> Have; if (UTexture2D** T = Have.Find(K)) return *T; FDkPaint P; PaintThing(P, K); UTexture2D* T = UTexture2D::CreateTransient(32, 32, PF_B8G8R8A8); T->Filter = TF_Nearest; T->SRGB = true; T->NeverStream = true; T->AddToRoot(); FTexture2DMipMap& M = T->GetPlatformData()->Mips[0]; FMemory::Memcpy(M.BulkData.Lock(LOCK_READ_WRITE), P.P, sizeof P.P); M.BulkData.Unlock(); T->UpdateResource(); return Have.Add(K, T);
}

// ------------------------------------------------------------------ the panel
class SDkBag : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SDkBag) {} SLATE_END_ARGS()
	void Construct(const FArguments&, TSharedRef<FDkBag> InB, int32 InMode, const FIntVector& InCell, TFunction<void()> InShut) { B = InB; Mode = InMode; Cell = InCell; Shut = InShut; if (Mode == 3) { TArray<FDkSlot>& C = B->Chests.FindOrAdd(Cell); C.SetNum(27); } if (Mode == 2) B->Ovens.FindOrAdd(Cell); }
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(1000, 700); } virtual bool SupportsKeyboardFocus() const override { return true; }
	enum ERole { Plain, Result, FuelIn, OvenOut, Bin }; struct FSpot { FDkSlot* S; FVector2D P; ERole R; int32 Part; /* 0 at hand, 1 the bag, 2 above */ };
	static constexpr float Q = 46, Gap = 50, W = 1010, H = 640, Lx = 28, Rx = 520;
	FVector2D Org(const FGeometry& G) const { return FVector2D((G.GetLocalSize().X - W) / 2, (G.GetLocalSize().Y - H) / 2); }
	TArray<FSpot> Spots() const
	{
		TArray<FSpot> L; for (int32 i = 0; i < 9; i++) L.Add({ &B->S[i], FVector2D(Lx + i * Gap, 566), Plain, 0 }); for (int32 i = 0; i < 27; i++) L.Add({ &B->S[9 + i], FVector2D(Lx + i % 9 * Gap, 402 + i / 9 * Gap), Plain, 1 });
		if (Mode < 2) { const int32 n = Mode ? 3 : 2; const float x = Mode ? Lx + 50 : Lx + 100, y = Mode ? 110 : 135; for (int32 j = 0; j < n; j++) for (int32 i = 0; i < n; i++) L.Add({ &B->Grid[j * 3 + i], FVector2D(x + i * Gap, y + j * Gap), Plain, 2 }); Out = FDkBag::Match(B->Grid); L.Add({ &Out, FVector2D(Lx + 320, 160), Result, 2 }); }
		else if (Mode == 2) { FDkOven& O = B->Ovens.FindOrAdd(Cell); L.Add({ &O.In, FVector2D(Lx + 120, 100), Plain, 2 }); L.Add({ &O.Fuel, FVector2D(Lx + 120, 210), FuelIn, 2 }); L.Add({ &O.Out, FVector2D(Lx + 300, 155), OvenOut, 2 }); }
		else { TArray<FDkSlot>& C = B->Chests.FindOrAdd(Cell); for (int32 i = 0; i < 27; i++) L.Add({ &C[i], FVector2D(Lx + i % 9 * Gap, 110 + i / 9 * Gap), Plain, 2 }); } L.Add({ &Trash, FVector2D(Lx + 400, 326), Bin, 3 }); return L;
	}
	int32 Book(const FVector2D& P) const { const int32 x = FMath::FloorToInt((P.X - Rx) / 46), y = FMath::FloorToInt((P.Y - 66) / 46), n = y * 10 + x; return P.X >= Rx && x < 10 && P.Y >= 66 && FDkBag::All().IsValidIndex(n) ? n : -1; }
	bool Can(const FDkRecipe& R) const { TArray<int32> N; N.SetNumZeroed(256); for (const FDkSlot& s : B->S) N[s.K] += s.N; for (const FDkSlot& s : B->Grid) N[s.K] += s.N; if (Mode != 1) { int32 w = 0, h = 1, m = 0; for (const char* q = R.P; *q; q++) if (*q == '|') { h++; w = 0; } else m = FMath::Max(m, ++w); if (R.bLoose ? m > 4 : m > 2 || h > 2) return false; } for (const char* q = R.P; *q; q++) if (*q != ' ' && *q != '|') { bool ok = false; for (int32 k = 1; k < 256 && !ok; k++) if (N[k] && FDkBag::Fits(*q, uint8(k))) { N[k]--; ok = true; } if (!ok) return false; } return true; }
	virtual int32 OnPaint(const FPaintArgs& A, const FGeometry& G, const FSlateRect& Cull, FSlateWindowElementList& E, int32 L, const FWidgetStyle& Sty, bool bOn) const override
	{
		const FVector2D O = Org(G); const FSlateBrush* Wh = FCoreStyle::Get().GetBrush("GenericWhiteBox"); auto Box = [&](const FVector2D& P, const FVector2D& Sz, const FLinearColor& C, int32 l) { FSlateDrawElement::MakeBox(E, L + l, G.ToPaintGeometry(FVector2f(Sz), FSlateLayoutTransform(FVector2f(O + P))), Wh, ESlateDrawEffect::None, C); }; auto Txt = [&](const FString& S, const FVector2D& P, int32 z, const FLinearColor& C, int32 l, bool bBold = false) { FSlateDrawElement::MakeText(E, L + l, G.ToPaintGeometry(FVector2f(700, 40), FSlateLayoutTransform(FVector2f(O + P))), S, FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", z), ESlateDrawEffect::None, C); };
		auto Pic = [&](uint8 K, const FVector2D& P, float z, int32 l, float a = 1) { FSlateBrush& Br = Brush.FindOrAdd(K); if (!Br.GetResourceObject()) { Br.SetResourceObject(FDkBag::Icon(K)); Br.ImageSize = FVector2D(32, 32); Br.DrawAs = ESlateBrushDrawType::Image; } FSlateDrawElement::MakeBox(E, L + l, G.ToPaintGeometry(FVector2f(z, z), FSlateLayoutTransform(FVector2f(O + P))), &Br, ESlateDrawEffect::None, FLinearColor(a, a, a, a < 1 ? .55f : 1)); };
		auto Stack = [&](const FDkSlot& s, const FVector2D& P, int32 l) { if (!s.K) return; Pic(s.K, P + FVector2D(4, 4), Q - 8, l); if (const int32 w = FDkBag::Wear(s.K); w && s.Worn) { const float f = 1 - float(s.Worn) / w; Box(P + FVector2D(6, Q - 8), FVector2D(Q - 12, 4), FLinearColor(.01f, .01f, .01f), l + 1); Box(P + FVector2D(6, Q - 8), FVector2D((Q - 12) * f, 3), FLinearColor(1 - f, f, .05f), l + 2); } if (s.N > 1) { const FString n = FString::FromInt(s.N); const FVector2D p = P + FVector2D(Q - 5 - n.Len() * 9.5, Q - 21); Txt(n, p + FVector2D(1.5, 1.5), 12, FLinearColor(0, 0, 0, .9f), l + 1, true); Txt(n, p, 12, FLinearColor::White, l + 2, true); } };
		const FLinearColor Gr(.62f, .66f, .7f); Box(FVector2D(0, 0), FVector2D(W, H), FLinearColor(.025f, .03f, .036f, .95f), 0); Box(FVector2D(Rx - 20, 20), FVector2D(1, H - 40), FLinearColor(1, 1, 1, .12f), 1); static const TCHAR* T[] = { TEXT("Taske"), TEXT("Arbejdsbord"), TEXT("Ovn"), TEXT("Kiste") }; Txt(T[Mode], FVector2D(Lx, 20), 20, FLinearColor::White, 1, true); Txt(TEXT("Opskrifter"), FVector2D(Rx, 20), 20, FLinearColor::White, 1, true); Txt(TEXT("I tasken"), FVector2D(Lx, 374), 12, Gr, 1); Txt(TEXT("Smid v\u00e6k"), FVector2D(Lx + 318, 340), 12, Gr, 1);
		const TArray<FSpot> S = Spots(); const int32 over = Under(S, Mouse); if (Mode < 2) { Txt(TEXT("\u2192"), FVector2D(Lx + 245, 154), 34, Gr, 1); if (!Mode) Txt(TEXT("Lav"), FVector2D(Lx + 100, 108), 12, Gr, 1); } if (Mode == 2) { const FDkOven& o = B->Ovens.FindOrAdd(Cell); Box(FVector2D(Lx + 190, 172), FVector2D(90, 12), FLinearColor(1, 1, 1, .1f), 1); Box(FVector2D(Lx + 190, 172), FVector2D(9 * o.Done, 12), FLinearColor(.95f, .95f, .95f), 2); Box(FVector2D(Lx + 131, 156), FVector2D(24, 44), FLinearColor(1, 1, 1, .08f), 1); const float f = o.Burn > 0 ? o.Burn / o.Full : 0; Box(FVector2D(Lx + 131, 200 - 44 * f), FVector2D(24, 44 * f), FLinearColor(1, .32f, .03f), 2); Txt(TEXT("Br\u00e6ndsel"), FVector2D(Lx + 30, 222), 12, Gr, 1); }
		for (int32 i = 0; i < S.Num(); i++) { const FSpot& s = S[i]; const bool at = s.Part == 0 && s.S == &B->S[B->At]; Box(s.P - FVector2D(1, 1), FVector2D(Q + 2, Q + 2), at ? FLinearColor(.9f, .9f, .9f, .8f) : FLinearColor(1, 1, 1, .1f), 1); Box(s.P, FVector2D(Q, Q), i == over || Drag.Contains(s.S) ? FLinearColor(.24f, .27f, .3f) : s.R == Bin ? FLinearColor(.12f, .035f, .03f) : FLinearColor(.075f, .085f, .1f), 2); Stack(*s.S, s.P, 3); }
		const auto& R = FDkBag::All(); const int32 bk = Book(Mouse); for (int32 i = 0; i < R.Num(); i++) { const FVector2D p(Rx + i % 10 * 46, 66 + i / 10 * 46); const bool can = Can(R[i]); Box(p, FVector2D(43, 43), i == bk ? FLinearColor(.24f, .27f, .3f) : can ? FLinearColor(.05f, .16f, .07f) : FLinearColor(.05f, .056f, .066f), 2); Pic(R[i].Out, p + FVector2D(5, 5), 34, 3, can ? 1 : .55f); }
		if (bk >= 0) { See = bk; } if (R.IsValidIndex(See))
		{ // how it is laid, and what of
			const FDkRecipe& r = R[See]; const float y0 = 400; Txt(FDkBag::Name(r.Out) + (r.N > 1 ? FString::Printf(TEXT("  x %d"), int32(r.N)) : FString()), FVector2D(Rx, y0), 16, FLinearColor::White, 1, true); int32 x = 0, y = 0; bool big = false; TMap<uint8, int32> N; const bool lo = r.bLoose; for (const char* q = r.P; *q; q++) { if (*q == '|') { x = 0; y++; continue; } big |= x > 1 && !lo || y > 1; const FVector2D p(Rx + x * 40, y0 + 34 + y * 40); Box(p, FVector2D(38, 38), FLinearColor(.075f, .085f, .1f), 2); if (*q != ' ') { Pic(FDkBag::Shown(*q), p + FVector2D(3, 3), 32, 3); N.FindOrAdd(FDkBag::Shown(*q))++; } if (++x > 2 && lo) { x = 0; y++; } } big |= lo && FCStringAnsi::Strlen(r.P) > 4;
			float ty = y0 + 34; for (const auto& n : N) { int32 have = 0; for (const FDkSlot& s : B->S) if (s.K == n.Key || n.Key == DkI::Planks && s.K == DkI::RedWood) have += s.N; Txt(FString::Printf(TEXT("%d %s   (har %d)"), n.Value, *FDkBag::Name(n.Key), have), FVector2D(Rx + 140, ty), 13, have >= n.Value ? FLinearColor(.45f, .9f, .5f) : FLinearColor(.95f, .55f, .45f), 1); ty += 22; } Txt(big ? TEXT("P\u00e5 et arbejdsbord") : TEXT("Kan laves i h\u00e5nden"), FVector2D(Rx + 140, ty + 4), 12, Gr, 1);
		}
		else Txt(TEXT("Peg p\u00e5 en ting for at se, hvordan den laves"), FVector2D(Rx, 404), 13, Gr, 1);
		Txt(TEXT("Ovnen: malm til barrer, sand til glas,"), FVector2D(Rx + 262, 586), 10, Gr, 1); Txt(TEXT("ler til teglsten, olieskifer til gummi"), FVector2D(Rx + 262, 602), 10, Gr, 1); Box(FVector2D(Rx, 590), FVector2D(250, 30), Mouse.X > Rx && Mouse.X < Rx + 250 && Mouse.Y > 590 && Mouse.Y < 620 ? FLinearColor(.24f, .27f, .3f) : FLinearColor(.09f, .1f, .12f), 2); Txt(B->bFree ? TEXT("Frit byggeri: til") : TEXT("Frit byggeri: fra"), FVector2D(Rx + 12, 595), 13, FLinearColor::White, 3); Txt(TEXT("Tab: luk"), FVector2D(W - 90, 24), 12, Gr, 1);
		if (B->Hand.K) Stack(B->Hand, Mouse - FVector2D(Q / 2, Q / 2), 8); else if (const uint8 k = over >= 0 ? S[over].S->K : 0) { const FString n = FDkBag::Name(k); const FVector2D p = Mouse + FVector2D(14, -26); Box(p, FVector2D(n.Len() * 9.5 + 18, 26), FLinearColor(0, 0, 0, .95f), 8); Txt(n, p + FVector2D(8, 3), 13, FLinearColor::White, 9); } return L + 12;
	}
	int32 Under(const TArray<FSpot>& S, const FVector2D& P) const { for (int32 i = 0; i < S.Num(); i++) if (P.X >= S[i].P.X - 2 && P.Y >= S[i].P.Y - 2 && P.X < S[i].P.X + Q + 2 && P.Y < S[i].P.Y + Q + 2) return i; return -1; }
	static bool Takes(const FSpot& s, uint8 K) { return s.R == Plain || s.R == Bin || s.R == FuelIn && FDkBag::Fuel(K) > 0; }
	static void Into(FDkSlot& From, FDkSlot& To, int32 n) { n = FMath::Min(n, int32(From.N)); if (!From.K || n <= 0) return; if (!To.K) { To = From; To.N = uint8(FMath::Min(n, FDkBag::Max(From.K))); From.Less(To.N); } else if (To.Same(From)) { n = FMath::Min(n, FDkBag::Max(To.K) - To.N); if (n > 0) { To.N += n; From.Less(n); } } }
	void Send(FDkSlot& F, const TArray<FSpot>& S, TFunctionRef<bool(const FSpot&)> Ok) { for (int32 k = 0; k < 2; k++) for (const FSpot& s : S) if (F.K && s.S != &F && s.R != Bin && Ok(s) && Takes(s, F.K) && (k ? !s.S->K : s.S->K != 0)) Into(F, *s.S, F.N); }
	/** A click as the rules have it. b: 0 left, 1 right. */ void Click(int32 i, int32 b, bool bShift)
	{
		const TArray<FSpot> S = Spots(); if (!S.IsValidIndex(i)) return; const FSpot s = S[i]; FDkSlot &h = B->Hand, &t = *s.S; B->bDirty = true; if (s.R == Bin) { if (h.K) { t = h; if (b) { t.N = 1; h.Less(); } else h = FDkSlot(); } else { h = t; t = FDkSlot(); } return; }
		if (s.R == Result) { if (!t.K) return; if (bShift) { const FDkSlot r = t; for (int32 k = 0; k < 64 && B->Room(r.K, r.N); k++) { const FDkSlot n = FDkBag::Match(B->Grid); if (n.K != r.K) break; B->Made(); B->Add(n.K, n.N); } } else if (!h.K) { h = t; B->Made(); } else if (h.Same(t) && h.N + t.N <= FDkBag::Max(h.K)) { h.N += t.N; B->Made(); } return; }
		if (bShift) { if (!t.K) return; if (s.Part == 2) { Send(t, S, [](const FSpot& q) { return q.Part == 1; }); Send(t, S, [](const FSpot& q) { return q.Part == 0; }); } else if (Mode == 3) Send(t, S, [](const FSpot& q) { return q.Part == 2; }); else if (Mode == 2 && FDkBag::Smelt(t.K)) Send(t, S, [](const FSpot& q) { return q.Part == 2 && q.R == Plain; }); else if (Mode == 2 && FDkBag::Fuel(t.K) > 0) Send(t, S, [](const FSpot& q) { return q.R == FuelIn; }); else { const int32 to = s.Part ? 0 : 1; Send(t, S, [to](const FSpot& q) { return q.Part == to; }); } return; }
		if (s.R == OvenOut) { if (!h.K) { h = t; t = FDkSlot(); } else if (h.Same(t)) Into(t, h, t.N); return; }
		if (!h.K) { if (!t.K) return; const int32 n = b ? (t.N + 1) / 2 : t.N; h = t; h.N = uint8(n); t.Less(n); } else if (!Takes(s, h.K)) return; else if (!t.K || t.Same(h) && FDkBag::Max(h.K) > 1) Into(h, t, b ? 1 : h.N); else if (h.N <= FDkBag::Max(h.K)) Swap(h, t);
	}
	virtual FReply OnMouseButtonDown(const FGeometry& G, const FPointerEvent& E) override
	{
		Mouse = G.AbsoluteToLocal(E.GetScreenSpacePosition()) - Org(G); const int32 b = E.GetEffectingButton() == EKeys::RightMouseButton ? 1 : 0; const TArray<FSpot> S = Spots(); const int32 i = Under(S, Mouse); if (const int32 k = Book(Mouse); k >= 0) { if (Mode < 2) B->Lay(FDkBag::All()[k], Mode == 1); return FReply::Handled(); } if (Mouse.X > Rx && Mouse.X < Rx + 250 && Mouse.Y > 590 && Mouse.Y < 620) { B->bFree = !B->bFree; B->bDirty = true; return FReply::Handled(); } if (i < 0) return FReply::Handled();
		if (B->Hand.K && !E.IsShiftDown() && Takes(S[i], B->Hand.K) && S[i].R != Bin && (!S[i].S->K || S[i].S->Same(B->Hand))) { Drag = { S[i].S }; DragB = b; bDrag = true; return FReply::Handled().CaptureMouse(SharedThis(this)); } /* may be drawn over several */ Click(i, b, E.IsShiftDown()); return FReply::Handled();
	}
	virtual FReply OnMouseMove(const FGeometry& G, const FPointerEvent& E) override { Mouse = G.AbsoluteToLocal(E.GetScreenSpacePosition()) - Org(G); if (bDrag) { const TArray<FSpot> S = Spots(); const int32 i = Under(S, Mouse); if (i >= 0 && S[i].R != Bin && Takes(S[i], B->Hand.K) && (!S[i].S->K || S[i].S->Same(B->Hand)) && Drag.Num() < B->Hand.N) Drag.AddUnique(S[i].S); } return FReply::Handled(); }
	virtual FReply OnMouseButtonUp(const FGeometry& G, const FPointerEvent& E) override
	{
		if (!bDrag) return FReply::Handled(); bDrag = false; if (Drag.Num() == 1) { const TArray<FSpot> S = Spots(); for (int32 i = 0; i < S.Num(); i++) if (S[i].S == Drag[0]) { Click(i, DragB, false); break; } } else { const int32 n = DragB ? 1 : B->Hand.N / Drag.Num(); for (FDkSlot* s : Drag) Into(B->Hand, *s, n); B->bDirty = true; } Drag.Empty(); return FReply::Handled().ReleaseMouseCapture();
	}
	virtual FReply OnMouseButtonDoubleClick(const FGeometry& G, const FPointerEvent& E) override { if (E.GetEffectingButton() != EKeys::LeftMouseButton || !B->Hand.K || E.IsShiftDown()) return OnMouseButtonDown(G, E); for (const FSpot& s : Spots()) if (s.R != Result && s.R != Bin && s.S->Same(B->Hand)) Into(*s.S, B->Hand, FDkBag::Max(B->Hand.K) - B->Hand.N); B->bDirty = true; return FReply::Handled(); }
	virtual FReply OnKeyDown(const FGeometry& G, const FKeyEvent& E) override
	{
		const FKey K = E.GetKey(); if (K == EKeys::Tab || K == EKeys::Escape || K == EKeys::E) { const TFunction<void()> F = Shut; F(); return FReply::Handled(); } static const FKey N[] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine };
		for (int32 n = 0; n < 9; n++) if (K == N[n]) { const TArray<FSpot> S = Spots(); const int32 i = Under(S, Mouse); if (i >= 0 && !B->Hand.K && S[i].S != &B->S[n]) { if (S[i].R == Plain) Swap(*S[i].S, B->S[n]); else if (S[i].R != Bin && (!B->S[n].K || B->S[n].Same(*S[i].S) && B->S[n].N + S[i].S->N <= FDkBag::Max(B->S[n].K))) { if (S[i].S->K) { if (S[i].R == Result) { FDkSlot r = *S[i].S; B->Made(); Into(r, B->S[n], r.N); } else Into(*S[i].S, B->S[n], S[i].S->N); } } B->bDirty = true; } return FReply::Handled(); } return FReply::Unhandled();
	}
	TSharedPtr<FDkBag> B; int32 Mode = 0; FIntVector Cell; TFunction<void()> Shut; mutable FVector2D Mouse = FVector2D(-100, -100); mutable FDkSlot Out, Trash; mutable int32 See = -1; mutable TMap<uint8, FSlateBrush> Brush; TArray<FDkSlot*> Drag; int32 DragB = 0; bool bDrag = false;
};
TSharedRef<SWidget> FDkBag::Panel(TSharedRef<FDkBag> B, int32 Mode, const FIntVector& Cell, TFunction<void()> Shut) { return SNew(SDkBag, B, Mode, Cell, Shut); }
TArray<FString> FDkBag::Clicks()
{ // the rules of the clicks, one by one, on a bag of its own
	TArray<FString> Bad; auto Is = [&](const TCHAR* W, const FDkSlot& s, int32 K, int32 N) { if (s.K != K || s.N != N) Bad.Add(FString::Printf(TEXT("%s: %d %s, not %d %s"), W, int32(s.N), *Name(s.K), N, *Name(uint8(K)))); }; TSharedRef<FDkBag> B = MakeShared<FDkBag>(); B->bTest = true; TSharedRef<SDkBag> P = SNew(SDkBag, B, 1, FIntVector::ZeroValue, [] {}); using namespace DkI;
	auto Of = [&](const FDkSlot* s) { const auto S = P->Spots(); for (int32 i = 0; i < S.Num(); i++) if (S[i].S == s) return i; return -1; }; auto Res = [&] { const auto S = P->Spots(); for (int32 i = 0; i < S.Num(); i++) if (S[i].R == SDkBag::Result) return i; return -1; };
	B->S[0] = { Log, 7, 0 }; P->Click(Of(&B->S[0]), 1, false); Is(TEXT("right takes half"), B->Hand, Log, 4); Is(TEXT("and leaves the rest"), B->S[0], Log, 3); P->Click(Of(&B->Grid[4]), 1, false); Is(TEXT("right lays one"), B->Grid[4], Log, 1); P->Click(Of(&B->Grid[4]), 0, false); Is(TEXT("left lays all"), B->Grid[4], Log, 4); Is(TEXT("the hand is empty"), B->Hand, 0, 0);
	P->Click(Res(), 0, false); Is(TEXT("planks in the hand"), B->Hand, Planks, 4); P->Click(Res(), 0, false); Is(TEXT("more of them"), B->Hand, Planks, 8); Is(TEXT("two logs used"), B->Grid[4], Log, 2); P->Click(Of(&B->S[1]), 0, false); P->Click(Res(), 0, true); Is(TEXT("shift makes all"), B->S[1], Planks, 16); Is(TEXT("grid is empty"), B->Grid[4], 0, 0);
	B->S[2] = { Coal, 5, 0 }; P->Click(Of(&B->S[2]), 0, false); P->Click(Of(&B->S[1]), 0, false); Is(TEXT("changed places"), B->S[1], Coal, 5); Is(TEXT("in the hand"), B->Hand, Planks, 16); P->Click(Of(&B->S[2]), 0, false); P->Click(Of(&B->S[2]), 0, true); Is(TEXT("shift to the bag"), B->S[9], Planks, 16); P->Click(Of(&B->S[9]), 0, true); Is(TEXT("shift to the hand row"), B->S[2], Planks, 16);
	B->S[3] = { Tool, 1, 7 }; B->S[4] = { Tool, 1, 7 }; P->Click(Of(&B->S[3]), 0, false); P->Click(Of(&B->S[4]), 0, false); if (B->S[4].N != 1 || B->Hand.N != 1) Bad.Add(TEXT("tools lie on top of each other")); B->Hand = FDkSlot();
	B->Ovens.Add(FIntVector(5, -6, 7), { { RawIron, 9, 0 }, { Coal, 3, 0 }, { Iron, 2, 0 }, 33, 80, 4 }); TArray<FDkSlot> C; C.SetNum(27); C[26] = { Tool + 8, 1, 77 }; B->Chests.Add(FIntVector(1, 2, 3), C); B->Own.Add({ 2411, FVector(1, 2, 3), FRotator(0, 90, 0) }); B->At = 4; TArray<uint8> D; { FMemoryWriter Wr(D); BagIO(Wr, *B); } FDkBag N; { FMemoryReader Rd(D); BagIO(Rd, N); if (Rd.IsError() || Rd.Tell() != D.Num()) Bad.Add(TEXT("the saved bag cannot be read")); } // saved and read again
	for (int32 i = 0; i < 36; i++) if (!N.S[i].Same(B->S[i]) || N.S[i].N != B->S[i].N) Bad.Add(TEXT("a slot was lost in the file")); const FDkOven* o = N.Ovens.Find(FIntVector(5, -6, 7)); const TArray<FDkSlot>* c = N.Chests.Find(FIntVector(1, 2, 3)); if (!o || o->In.N != 9 || o->Burn != 33 || !c || (*c)[26].Worn != 77 || N.Own.Num() != 1 || N.Own[0].Id != 2411 || N.At != 4) Bad.Add(TEXT("oven, chest or craft was lost in the file")); return Bad;
}
