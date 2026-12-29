#include "DkBots.h"
#include "DkPlate.h"
#include "DkGame.h"
#include "DkGeo.h"
#include "DkLife.h"
#include "DkNet.h"
#include "DkPawns.h"
#include "DkWorld.h"
#include "EngineUtils.h"
#include "Misc/App.h"
#include "Misc/ConfigCacheIni.h"

static constexpr double SLOT = 480; // seconds from one departure to the next
static constexpr float STEP = 4; // metres between the points of a way
struct FWho { const TCHAR* Name; int32 Car; FColor Paint; FDkLook Look; };
static const FWho& Who(int32 I)
{
	auto L = [](uint8 b, uint8 t, uint8 f, uint8 m) { FDkLook K; K.Body = b; K.Tall = t; K.Belly = f; K.Mate = m; return K; };
	static const FWho W[ADkBots::Num] = { { TEXT("Preben (bot)"), 1, FColor(120, 16, 14), L(4, 40, 100, 0) }, { TEXT("Flemming (bot)"), 7, FColor(28, 52, 96), L(1, 70, 50, 4) }, { TEXT("Bjarne (bot)"), 13, FColor(200, 200, 196), L(3, 30, 75, 0) }, { TEXT("Kaj (bot)"), 0, FColor(30, 60, 38), L(2, 50, 25, 7) }, { TEXT("Ole (bot)"), 8, FColor(40, 42, 46), L(6, 80, 25, 0) } }; return W[I];
}
ADkBots* ADkBots::Get(const UObject* C) { for (TActorIterator<ADkBots> It(C->GetWorld()); It; ++It) return *It; return nullptr; }
void ADkBots::BeginPlay() { Super::BeginPlay(); GConfig->GetBool(TEXT("Denmark"), TEXT("Bots"), bWanted, GGameUserSettingsIni); if (FApp::IsUnattended()) bWanted = FParse::Param(FCommandLine::Get(), TEXT("DkBots")) || FParse::Param(FCommandLine::Get(), TEXT("DkBotsOn")); if (bWanted && FApp::IsUnattended()) Shift = SLOT - FMath::Fmod(Now(), SLOT) - 25; /* a test sees the last bit of a walk, then the departure */ }
void ADkBots::Want(bool b) { bWanted = b; if (!FApp::IsUnattended()) { GConfig->SetBool(TEXT("Denmark"), TEXT("Bots"), b, GGameUserSettingsIni); GConfig->Flush(false, GGameUserSettingsIni); } }
double ADkBots::Now() const { return (FDateTime::UtcNow() - FDateTime(2026, 1, 1)).GetTotalSeconds() + Shift; }
FVector2D ADkBots::Stop(int32 I, int64 S) const { uint32 h = uint32(S) * 2654435761u ^ uint32(I + 1) * 40503u; h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; h *= 3266489917u; h ^= h >> 16; return Stops[h % uint32(Stops.Num())]; }
bool ADkBots::Plan(int32 I, int64 S)
{
	FTrip& K = Trip[I]; K = FTrip(); K.Slot = S; Lag[I] = 0; const FDkNav& N = ADkWorld::Get(this)->Nav; TArray<FVector2D> R; TArray<int32> E; float m = 0, sec = 0; if (!N.Route(Stop(I, S), Stop(I, S + 1), R, E, m, sec) || R.Num() < 2 || m < 60) return false;
	TArray<FVector2D> Q; double left = 0; for (int32 i = 0; i + 1 < R.Num(); i++) { const double l = FVector2D::Distance(R[i], R[i + 1]); double s = left; for (; s < l; s += STEP) Q.Add(FMath::Lerp(R[i], R[i + 1], s / l)); left = s - l; } const int32 n = Q.Num(); if (n < 12) return false;
	// on the right hand side, corners rounded, and to the kerb at the end
	TArray<FVector2D> O; TArray<float> Lim, Wd; O.SetNum(n); Lim.SetNum(n); Wd.SetNum(n); int32 e = -1; for (int32 i = 0; i < n; i++) { const FVector2D d = (Q[FMath::Min(i + 1, n - 1)] - Q[FMath::Max(i - 1, 0)]).GetSafeNormal(); if (e < 0 || i % 3 == 0) e = N.Nearest(Q[i], d, 12, true, false); const FDkEdge* G = e >= 0 ? &N.Edges[e] : nullptr; Wd[i] = G ? FMath::Clamp(G->Width, 3.f, 16.f) : 5; Lim[i] = (G ? FMath::Clamp(G->Speed, 15, 110) : 40) / 3.6f * .92f; const float end = FMath::Clamp(FMath::Max((i - (n - 9)) / 6.f, (6 - i) / 5.f), 0.f, 1.f), off = FMath::Lerp(G && G->OneWay ? 0.f : FMath::Min(Wd[i] / 4, 2.6f), FMath::Max(.6f, Wd[i] / 2 - 1.1f), end); O[i] = Q[i] + FVector2D(d.Y, -d.X) * off; }
	K.P.SetNum(n); for (int32 i = 0; i < n; i++) { FVector2D s = FVector2D::ZeroVector; int32 c = 0; for (int32 j = FMath::Max(0, i - 2); j <= FMath::Min(n - 1, i + 2); j++) { s += O[j]; c++; } K.P[i] = i < 2 || i > n - 3 ? O[i] : s / c; }
	K.V.SetNum(n); for (int32 i = 0; i < n; i++) { const FVector2D a = (K.P[i] - K.P[FMath::Max(0, i - 2)]).GetSafeNormal(), b = (K.P[FMath::Min(n - 1, i + 2)] - K.P[i]).GetSafeNormal(); const float turn = float(FMath::Acos(FMath::Clamp(a | b, -1., 1.))) / (2 * STEP); K.V[i] = FMath::Clamp(turn > .002f && !a.IsZero() && !b.IsZero() ? FMath::Sqrt(2.4f / turn) : 99.f, 2.5f, Lim[i]); } K.V[0] = K.V[n - 1] = .8f;
	for (int32 i = 1; i < n; i++) K.V[i] = FMath::Min(K.V[i], FMath::Sqrt(K.V[i - 1] * K.V[i - 1] + 2 * 1.7f * STEP)); for (int32 i = n - 1; i--;) K.V[i] = FMath::Min(K.V[i], FMath::Sqrt(K.V[i + 1] * K.V[i + 1] + 2 * 2.3f * STEP));
	K.T.SetNum(n); K.T[0] = 0; for (int32 i = 1; i < n; i++) K.T[i] = K.T[i - 1] + float(FVector2D::Distance(K.P[i], K.P[i - 1])) / FMath::Max(.5f, (K.V[i] + K.V[i - 1]) / 2); K.Sec = K.T.Last(); if (K.Sec > SLOT - 40) { const float f = float(SLOT - 40) / K.Sec; for (float& t : K.T) t *= f; for (float& v : K.V) v /= f; K.Sec *= f; }
	for (int32 i = n - 1; i >= FMath::Max(0, n - 18); i--) { const FVector2D d = (Q[FMath::Min(i + 1, n - 1)] - Q[FMath::Max(i - 1, 0)]).GetSafeNormal(); K.Walk.Add(Q[i] + FVector2D(d.Y, -d.X) * (Wd[i] / 2 + 1.2f)); } // back along the pavement
	UE_LOG(LogTemp, Display, TEXT("DK bot %s: %.1f km in %.0f s"), Who(I).Name, m / 1000, K.Sec); return true;
}
double ADkBots::Floor(const FVector2D& EN, double Was, bool bNear) const
{
	ADkWorld* W = ADkWorld::Get(this); double z = Was; if (!W->Ready(EN) || !W->Ground(EN, z)) return Was; if (!bNear) return z; FHitResult H; const FVector a = DkGeo::ToWorld(EN.X, EN.Y, z); return GetWorld()->LineTraceSingleByObjectType(H, a + FVector(0, 0, 110), a - FVector(0, 0, 150), FCollisionObjectQueryParams(ECC_WorldStatic)) ? H.ImpactPoint.Z / 100 : z;
}
void ADkBots::Drive(int32 I, float Dt)
{
	ADkGuest* G = All[I]; FTrip& K = Trip[I]; ADkWorld* W = ADkWorld::Get(this); const double now = Now(), at = FMath::Min(now - double(K.Slot) * SLOT, SLOT - .01); /* the next way may take a few frames to find */ const int32 n = K.P.Num(); if (n < 2) { G->SetActorHiddenInGame(true); G->bAny = false; return; } const float t = FMath::Max(0.f, float(at) - Lag[I]); const bool go = t < K.Sec; int32 i = FMath::Clamp(Algo::UpperBound(K.T, t) - 1, 0, n - 2); const float f = FMath::Clamp((t - K.T[i]) / FMath::Max(.001f, K.T[i + 1] - K.T[i]), 0.f, 1.f);
	const FVector2D p = FMath::Lerp(K.P[i], K.P[i + 1], f), d0 = (K.P[i + 1] - K.P[i]).GetSafeNormal(), d1 = (K.P[FMath::Min(i + 2, n - 1)] - K.P[FMath::Min(i + 1, n - 2)]).GetSafeNormal(), d = FMath::Lerp(d0, d1, f).GetSafeNormal(); float v = go ? FMath::Lerp(K.V[i], K.V[i + 1], f) : 0; const FVector2D me = DkGeo::ToEN(W->View); const bool near = FVector2D::Distance(me, p) < 220;
	if (go)
	{ // holds back for whoever is in front, and catches up afterwards
		float want = Lag[I] > .5f ? 1.12f : 1; if (near && Stuck[I] < 9) { const float reach = 7 + v * 1.6f; auto Ahead = [&](const FVector2D& q, float r) { const FVector2D o = q - p; const double x = o | d, y = FMath::Abs(o.X * d.Y - o.Y * d.X); if (x > 0 && x < reach + r && y < 1.7) want = FMath::Min(want, float(FMath::Clamp((x - r - 4) / reach, 0., 1.))); }; for (TActorIterator<ADkCar> C(GetWorld()); C; ++C) Ahead(DkGeo::ToEN(C->GetActorLocation()), 2.3f); if (const APlayerController* PC = GetWorld()->GetFirstPlayerController()) if (Cast<ADkCharacter>(PC->GetPawn())) Ahead(DkGeo::ToEN(PC->GetPawn()->GetActorLocation()), .5f); for (TActorIterator<ADkTraffic> T(GetWorld()); T; ++T) for (ADkRoadCar* C : T->Cars) if (IsValid(C)) Ahead(C->EN, C->Half / 100); }
		if (want < .05f) Stuck[I] += Dt; else if (Stuck[I] > 9) { if ((Stuck[I] += Dt) > 13) Stuck[I] = 0; } else Stuck[I] = 0; Rate[I] = FMath::FInterpTo(Rate[I], want, Dt, 4); Lag[I] = FMath::Max(0.f, Lag[I] + (1 - Rate[I]) * Dt); v *= Rate[I];
	}
	FDkState S; S.Kind = go ? 1 : 0; S.Look = Who(I).Look; S.Model = uint8(Who(I).Car); FDkPlate::Pack(S.Plate, FDkPlate::Random(77 + I)); S.Col[0] = Who(I).Paint.R; S.Col[1] = Who(I).Paint.G; S.Col[2] = Who(I).Paint.B; auto Put = [](float* q, const FVector& x) { q[0] = x.X; q[1] = x.Y; q[2] = x.Z; }; const double z0 = Floor(p + d * 1.4, Z[I], near), z1 = Floor(p - d * 1.4, Z[I], near), z = (z0 + z1) / 2; const bool jump = FMath::Abs(z - Z[I]) > 2; Z[I] = jump ? float(z) : FMath::FInterpTo(Z[I], float(z), Dt, 10);
	DkWire::Set(S.Car, DkGeo::ToWorld(p.X, p.Y, Z[I])); S.CarR[0] = FMath::Clamp(float(FMath::RadiansToDegrees(FMath::Atan2(z0 - z1, 2.8))), -14.f, 14.f); S.CarR[1] = float(FMath::RadiansToDegrees(FMath::Atan2(-d.Y, d.X))); S.CarR[2] = 0; Put(S.CarV, FVector(d.X, -d.Y, 0) * v * 100); S.Steer = FMath::Clamp(float(FMath::RadiansToDegrees(FMath::Atan2(d0.Y * d1.X - d0.X * d1.Y, d0 | d1))) * 2, -32.f, 32.f); if (W->Hour < 8 || W->Hour > 17) S.Flags |= go ? 4 : 0;
	DkWire::Set(S.P, DkGeo::ToWorld(p.X, p.Y, Z[I] + .9)); Put(S.PV, FVector::ZeroVector); S.Yaw = S.CarR[1]; DkWire::Set(S.C, DkWire::Zero()); Put(S.CR, FVector::ZeroVector); Put(S.CV, FVector::ZeroVector);
	if (!go && K.Walk.Num() > 3)
	{ // up and down the pavement, with a rest at each end; back at the car when it is time to leave
		const float len = (K.Walk.Num() - 1) * STEP, one = len / 1.25f + 9, left = float(SLOT) - float(at), u = FMath::Fmod(left, 2 * one); const bool back = u < one; float s = FMath::Clamp((back ? u : 2 * one - u) - 4.5f, 0.f, one - 9) * 1.25f; const float out = FMath::Max(0.f, t - K.Sec - 1.5f) * 1.25f; const bool first = s > out; /* on the way out from the car */ s = FMath::Min(s, out); const bool walk = s > 0 && s < len - .01f; const int32 j = FMath::Clamp(int32(s / STEP), 0, K.Walk.Num() - 2); const FVector2D q = FMath::Lerp(K.Walk[j], K.Walk[j + 1], FMath::Clamp(s / STEP - j, 0.f, 1.f)), w = (K.Walk[j + 1] - K.Walk[j]).GetSafeNormal() * (back && !first ? -1 : 1);
		DkWire::Set(S.P, DkGeo::ToWorld(q.X, q.Y, Floor(q, Z[I], near) + .9)); S.Yaw = float(FMath::RadiansToDegrees(FMath::Atan2(-w.Y, w.X))); if (walk) Put(S.PV, FVector(w.X, -w.Y, 0) * 125);
	}
	G->SetActorHiddenInGame(!W->Ready(p)); G->Heard = FPlatformTime::Seconds(); G->Take(S);
}
void ADkBots::Tick(float Dt)
{
	Super::Tick(Dt); ADkWorld* W = ADkWorld::Get(this); const auto* PC = Cast<ADkPlayerController>(GetWorld()->GetFirstPlayerController()); if (!W || !PC || !PC->bStarted || !W->Nav.Places.Num()) return;
	int32 real = 0; if (const ADkNet* N = ADkNet::Get(this)) for (const ADkGuest* G : N->Guests) if (G && !(G->S.Flags & 8)) real++; const bool on = bWanted && real <= 1; Alone = on ? FMath::Min(Alone + Dt, 3.f) : FMath::Max(Alone - Dt, 0.f); // not back and forth when somebody's line drops for a moment
	if (Alone <= 0 || !bWanted) { if (All.Num()) UE_LOG(LogTemp, Display, TEXT("DK bots: leave, %d real players"), real); for (ADkGuest* G : All) if (G) G->Leave(); All.Empty(); return; } if (!All.Num() && Alone < 3) return;
	if (!Stops.Num())
	{ // addresses within 2 km of the middle of the town: the same list for everybody with this map
		const auto& A = W->Nav.Places; TArray<double> X, Y; for (const FDkPlace& P : A) { X.Add(P.EN.X); Y.Add(P.EN.Y); } X.Sort(); Y.Sort(); const FVector2D c(X[X.Num() / 2], Y[Y.Num() / 2]); for (int32 i = 0; i < A.Num(); i += 7) if (FVector2D::Distance(A[i].EN, c) < 2000) Stops.Add(A[i].EN); if (Stops.Num() < 10) for (const FDkPlace& P : A) Stops.Add(P.EN); UE_LOG(LogTemp, Display, TEXT("DK bots: %d places to go"), Stops.Num());
	}
	if (!All.Num()) for (int32 i = 0; i < Num; i++) { ADkGuest* G = GetWorld()->SpawnActor<ADkGuest>(); G->Id = 64 + i; G->Name = Who(i).Name; All.Add(G); Trip[i].Slot = -1; }
	const int64 s = int64(Now() / SLOT); for (int32 i = 0; i < Num; i++) if (Trip[i].Slot != s) { if (!Plan(i, s)) UE_LOG(LogTemp, Display, TEXT("DK bot %s: no way this time"), Who(i).Name); break; } // one a frame
	for (int32 i = 0; i < Num; i++) if (All[i] && Trip[i].Slot >= 0) Drive(i, Dt);
}
void ADkBots::Test(ADkPlayerController* PC, float Dt)
{ // -DkBots: beside one on foot, then beside the road one is coming along, then the maps
	if (All.Num() < Num || !All[Num - 1]->bAny) return; static float t = 0; const float o = t; t += Dt; auto At = [&](float x) { return o < x && t >= x; }; ADkWorld* W = ADkWorld::Get(this); ACharacter* Me = Cast<ACharacter>(PC->GetPawn()); if (!Me) return; static int32 B = 0; static FVector2D Where; static bool bHere = false; static double Fast = 0, Worst = 0; static FVector2D Was[Num];
	for (int32 i = 0; i < Num; i++) { const FVector2D e = DkGeo::ToEN(DkWire::Pos(All[i]->S.Car)); if (!Was[i].IsZero() && t > 1) { const double v = FVector2D::Distance(e, Was[i]) / FMath::Max(Dt, .001f); Fast = FMath::Max(Fast, v); if (v > 45) Worst = FMath::Max(Worst, v); } Was[i] = e; }
	auto Go = [&](const FVector2D& p) { Where = p; bHere = false; }; if (!Where.IsZero() && !bHere) { double z = 30; const bool ok = W->Ready(Where) && W->Ground(Where, z); Me->SetActorLocation(DkGeo::ToWorld(Where.X, Where.Y, z + (ok ? 1.3 : 40)), false, nullptr, ETeleportType::TeleportPhysics); if (ok) bHere = true; }
	auto See = [&](int32 i) { const FVector h = All[i]->Head(); PC->SetControlRotation((h - FVector(0, 0, 60) - Me->GetActorLocation()).Rotation() + FRotator(-5, 0, 0)); }; auto Tell = [&](const TCHAR* s) { for (int32 i = 0; i < Num; i++) { const FDkState& S = All[i]->S; UE_LOG(LogTemp, Display, TEXT("DK bot test %s: %s kind %d, %.0f km/h, %.0f m away, lag %.1f, hidden %d, z %.1f"), s, *All[i]->Name, S.Kind, FVector(S.CarV[0], S.CarV[1], 0).Size() * .036, FVector::Dist(All[i]->Head(), Me->GetActorLocation()) / 100, Lag[i], All[i]->IsHidden(), Z[i]); } };
	if (At(.2f)) for (int32 i = 0; i < Num; i++) if (All[i]->S.Kind == 0 && Trip[i].Walk.Num()) { B = i; Go(Trip[i].P.Last() + (Trip[i].P.Last() - Trip[i].Walk[0]).GetSafeNormal() * 5); break; } if (t < 30) See(B); if (At(11)) { Tell(TEXT("walk")); PC->Shot(TEXT("b_walk")); } if (At(18)) PC->Shot(TEXT("b_walk2"));
	static float Best = -1; if (At(33)) { for (int32 i = 0; i < Num; i++) if (Trip[i].Sec > Best) { Best = Trip[i].Sec; B = i; } const FTrip& K = Trip[B]; const float a = float(FMath::Fmod(Now(), SLOT)) + 16; const int32 j = FMath::Clamp(Algo::UpperBound(K.T, a), 1, K.P.Num() - 2); const FVector2D d = (K.P[j + 1] - K.P[j - 1]).GetSafeNormal(); Go(K.P[j] + FVector2D(d.Y, -d.X) * 6); } if (t > 33 && t < 60) See(B);
	for (int32 i = 0; i < 5; i++) if (At(44 + i * 1.5f)) { Tell(TEXT("drive")); PC->Shot(*FString::Printf(TEXT("b_drive%d"), i)); } if (At(53)) { PC->MapC = PC->EN(); PC->MapScale = 6000; PC->bMap = true; } if (At(55)) PC->Shot(TEXT("b_map")); if (At(56)) { PC->bMap = false; UE_LOG(LogTemp, Display, TEXT("DK bot test done: fastest %.0f km/h, jumps %.0f"), Fast * 3.6, Worst); } if (At(57)) FPlatformMisc::RequestExit(false);
}
