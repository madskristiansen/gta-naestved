#include "DkTrain.h"
#include "DkGeo.h"
#include "DkSound.h"
#include "DkWorld.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"

static constexpr float UNIT = 5910, CAR = 1960; // one train set, from middle to middle of its cars, cm
ADkTrains* ADkTrains::Get(const UObject* C) { for (TActorIterator<ADkTrains> I(C->GetWorld()); I; ++I) return *I; return nullptr; }
void ADkTrains::BeginPlay()
{
	Super::BeginPlay(); SetRootComponent(NewObject<USceneComponent>(this, TEXT("Root"))); RootComponent->RegisterComponent(); TSharedPtr<FJsonObject> J; if (!DkGeo::LoadGzJson(DkGeo::RegionDir() / TEXT("trains.json.gz"), J)) return;
	FDateTime::ParseIso8601(*(J->GetStringField(TEXT("start")) + TEXT("T00:00:00Z")), First); for (const auto& v : J->GetArrayField(TEXT("days"))) Days.Add(int32(v->AsNumber()));
	for (const auto& v : J->GetArrayField(TEXT("paths")))
	{
		const auto& O = v->AsObject(); FPath& P = Paths.AddDefaulted_GetRef(); const auto& p = O->GetArrayField(TEXT("p")); double s = 0; for (int32 i = 0; i + 2 < p.Num(); i += 3) { const FVector q = DkGeo::ToWorld(p[i]->AsNumber(), p[i + 1]->AsNumber(), p[i + 2]->AsNumber() + .3); if (P.P.Num()) s += FVector::Dist2D(q, P.P.Last()) / 100; P.P.Add(q); P.S.Add(s); }
		for (const auto& q : O->GetArrayField(TEXT("stops"))) P.Stops.Add(q->AsString()); for (const auto& q : O->GetArrayField(TEXT("at"))) P.At.Add(q->AsNumber()); P.Units = P.Stops.Contains(TEXT("Holme-Olstrup")) ? 1 : 2; // the small line has short platforms
	}
	for (const auto& k : J->GetArrayField(TEXT("kinds"))) { TArray<FRun>& L = Kinds.AddDefaulted_GetRef(); for (const auto& v : k->AsArray()) { const auto& a = v->AsArray(); FRun& R = L.AddDefaulted_GetRef(); R.Path = a[0]->AsNumber(); R.No = a[1]->AsString(); R.To = a[2]->AsString(); const auto& q = a[3]->AsArray(); for (int32 i = 0; i + 2 < q.Num(); i += 3) R.K.Add(FVector3f(q[i]->AsNumber(), q[i + 1]->AsNumber(), q[i + 2]->AsNumber())); } }
	for (const auto& v : J->GetArrayField(TEXT("cross"))) { const auto& O = v->AsObject(); FCross& C = Cross.AddDefaulted_GetRef(); auto N = [&](const TCHAR* K) { return O->GetNumberField(K); }; C.P = FVector2D(N(TEXT("x")), N(TEXT("y"))); C.D = FVector2D(N(TEXT("dx")), N(TEXT("dy"))); C.Z = N(TEXT("z")); C.Half = N(TEXT("half")); C.W = N(TEXT("w")); for (const auto& q : O->GetArrayField(TEXT("on"))) C.On.Add(FIntPoint(q->AsArray()[0]->AsNumber(), q->AsArray()[1]->AsNumber() * 100)); }
	UE_LOG(LogTemp, Display, TEXT("DK trains: %d ways, %d days, %d crossings"), Paths.Num(), Days.Num(), Cross.Num());
}
UStaticMeshComponent* ADkTrains::Mesh(const TCHAR* N, USceneComponent* To)
{ UStaticMeshComponent* M = NewObject<UStaticMeshComponent>(this); M->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Vehicles/Pack/Import/cars/StaticMeshes/DKC_%s.DKC_%s"), N, N))); M->SetCollisionEnabled(ECollisionEnabled::NoCollision); M->SetupAttachment(To ? To : RootComponent.Get()); M->RegisterComponent(); Hold.Add(M); return M; }
double ADkTrains::Leg(double D, double T, double t)
{ // from stand to stand: gathers speed, rolls, brakes; distance after t of T seconds
	if (T <= 1) return D; double a = FMath::Max(.8, 4.02 * D / (T * T)); const double v = (a * T - FMath::Sqrt(FMath::Max(0., a * a * T * T - 4 * a * D))) / 2, ta = v / a; t = FMath::Clamp(t, 0., T); return t < ta ? a * t * t / 2 : t < T - ta ? v * (t - ta / 2) : D - a * (T - t) * (T - t) / 2;
}
bool ADkTrains::Where(const FRun& R, double t, double& S, double* V) const
{
	if (t < R.K[0].Y || t > R.K.Last().Z) return false; auto Pos = [&](double q) { for (int32 i = 0; i < R.K.Num(); i++) { if (q <= R.K[i].Z) { if (q >= R.K[i].Y || !i) return double(R.K[i].X); const auto& p = R.K[i - 1]; return p.X + Leg(R.K[i].X - p.X, R.K[i].Y - p.Z, q - p.Z); } } return double(R.K.Last().X); };
	S = Pos(t); if (V) *V = Pos(t + .5) - Pos(t - .5); return true;
}
FVector ADkTrains::At(const FPath& P, double S) const
{ const int32 i = FMath::Clamp(Algo::UpperBound(P.S, float(S)) - 1, 0, P.S.Num() - 2); return FMath::Lerp(P.P[i], P.P[i + 1], (S - P.S[i]) / FMath::Max(.01f, P.S[i + 1] - P.S[i])); }
int32 ADkTrains::KindOf(const FDateTime& D) const
{ // outside the timetable: the same weekday inside it
	if (!Days.Num()) return -1; int32 d = int32((D.GetDate() - First).GetTotalDays() + .5); if (D < First) d = -1 - int32((First - D.GetDate()).GetTotalDays() - .5); if (d < 0) d += FMath::DivideAndRoundUp(-d, 7) * 7 + 14; if (d >= Days.Num()) d -= FMath::DivideAndRoundUp(d - Days.Num() + 1, 7) * 7; return Days.IsValidIndex(d) ? Days[d] : -1;
}
void ADkTrains::Make(FTrain& T, const FRun& R)
{
	const int32 n = Paths[R.Path].Units * 3; for (int32 i = 0; i < n; i++)
	{
		UBoxComponent* B = NewObject<UBoxComponent>(this); B->SetBoxExtent(FVector(i % 3 == 1 ? 920 : 1010, 155, 172)); B->SetUsingAbsoluteLocation(true); B->SetUsingAbsoluteRotation(true); B->SetCollisionProfileName(TEXT("BlockAllDynamic")); B->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore); B->SetCanEverAffectNavigation(false); B->SetupAttachment(RootComponent); B->SetWorldLocation(FVector(0, 0, -100000)); B->RegisterComponent(); Hold.Add(B); T.Box.Add(B);
		UStaticMeshComponent* M = Mesh(i % 3 == 1 ? TEXT("TogMidt") : TEXT("TogEnde"), B); M->SetRelativeLocationAndRotation(FVector(0, 0, -212), FRotator(0, i % 3 == 2 ? 180 : 0, 0));
	}
	for (int32 i = 0; i < Paths[R.Path].Units * 4; i++) { UStaticMeshComponent* M = Mesh(TEXT("Bogie"), nullptr); M->SetUsingAbsoluteLocation(true); M->SetUsingAbsoluteRotation(true); T.Bogie.Add(M); }
	T.Snd = NewObject<UDkEngineSound>(this); T.Snd->Pitch = .5f; T.Snd->SetupAttachment(T.Box[0]); T.Snd->RegisterComponent(); T.Snd->Start(); Hold.Add(T.Snd);
}
void ADkTrains::Drop(FTrain& T)
{
	T.Snd->Stop(); Hold.Remove(T.Snd); T.Snd->DestroyComponent(); for (UBoxComponent* B : T.Box) { TArray<USceneComponent*> K; B->GetChildrenComponents(true, K); for (USceneComponent* k : K) { Hold.Remove(k); k->DestroyComponent(); } Hold.Remove(B); B->DestroyComponent(); } for (UStaticMeshComponent* M : T.Bogie) { Hold.Remove(M); M->DestroyComponent(); }
}
void ADkTrains::Tick(float Dt)
{
	Super::Tick(Dt); ADkWorld* W = ADkWorld::Get(this); if (!W || !Paths.Num()) return; const double t = W->Hour * 3600; const int32 k = KindOf(W->Date == FDateTime(2026, 6, 14) ? FDateTime::Now() : W->Date); /* on the made-up summer day the trains of today */ if (k != Kind) { for (FTrain& T : Live) Drop(T); Live.Empty(); Kind = k; UE_LOG(LogTemp, Display, TEXT("DK trains: timetable %d for %s, %d trains"), k, *(W->Date == FDateTime(2026, 6, 14) ? FDateTime::Now() : W->Date).ToString(TEXT("%Y-%m-%d")), Kinds.IsValidIndex(k) ? Kinds[k].Num() : 0); } if (!Kinds.IsValidIndex(k)) return;
	const TArray<FRun>& L = Kinds[k]; double s = 0, v = 0;
	for (int32 i = 0; i < L.Num(); i++)
	{
		const FRun& R = L[i]; const FPath& P = Paths[R.Path]; int32 li = Live.IndexOfByPredicate([&](const FTrain& T) { return T.Run == i; }); const float half = P.Units * UNIT / 200; const bool on = Where(R, t, s, &v) && s > -half && s < P.S.Last() + half && FVector::Dist2D(At(P, FMath::Clamp(s, 0., double(P.S.Last()))), W->View) < (li >= 0 ? 320000 : 280000);
		if (!on) { if (li >= 0) { Drop(Live[li]); Live.RemoveAt(li); } continue; }
		if (li < 0) { li = Live.AddDefaulted(); Live[li].Run = i; Make(Live[li], R); UE_LOG(LogTemp, Display, TEXT("DK train %s to %s in sight, %.0f km/h"), *R.No, *R.To, v * 3.6); }
		FTrain& T = Live[li]; auto Put = [&](USceneComponent* C, double q, double reach, float up) { const bool see = q - reach > 0 && q + reach < P.S.Last(); C->SetVisibility(see, true); if (!see) { C->SetWorldLocation(FVector(0, 0, -100000)); return; } const FVector a = At(P, q - reach), b = At(P, q + reach); const FQuat r = FRotationMatrix::MakeFromXZ(b - a, FVector::UpVector).ToQuat(); C->SetWorldLocationAndRotation((a + b) / 2 + r.GetUpVector() * up, r); };
		for (int32 c = 0; c < T.Box.Num(); c++) Put(T.Box[c], s + half - (UNIT / 2 + (c / 3) * UNIT + (c % 3 - 1) * CAR) / 100, 7, 212); static const float BG[] = { -2640, -970, 970, 2640 }; for (int32 c = 0; c < T.Bogie.Num(); c++) Put(T.Bogie[c], s + half - (UNIT / 2 + (c / 4) * UNIT + BG[c % 4]) / 100, 1.2, 0);
		T.Snd->Feed(650 + FMath::Min(900., v * 45), v > .5 ? .55f : .12f, float(v * 3.6), 0, false);
	}
	Gates(t, Dt, W->View); if ((Told += Dt) > 5) { Told = 0; for (const FTrain& T : Live) { Where(L[T.Run], t, s, &v); const FVector2D e = DkGeo::ToEN(T.Box[T.Box.Num() / 2]->GetComponentLocation()); UE_LOG(LogTemp, Display, TEXT("DK train %s at %.0f m, %.0f km/h, %.0f,%.0f"), *L[T.Run].No, s, v * 3.6, e.X, e.Y); } }
}
void ADkTrains::Gates(double t, float Dt, const FVector& View)
{
	Shut.Reset(); const TArray<FRun>& L = Kinds[Kind];
	for (FCross& C : Cross)
	{
		const FVector w = DkGeo::ToWorld(C.P.X, C.P.Y, C.Z); if (FVector::Dist2D(w, View) > 150000) continue; bool shut = false; double a = 0, b = 0;
		for (const FRun& R : L) { if (t + 35 < R.K[0].Y || t > R.K.Last().Z) continue; for (const FIntPoint& o : C.On) if (o.X == R.Path) { const float h = Paths[R.Path].Units * UNIT / 200 + 4, x = o.Y / 100.f; if (Where(R, FMath::Max(t, double(R.K[0].Y)), a)) { if (!Where(R, t + 32, b)) b = a; if (a - h < x && b + h > x) shut = true; } } }
		static const bool bHold = FParse::Param(FCommandLine::Get(), TEXT("DkShut")); if (bHold) { shut |= GetWorld()->GetTimeSeconds() < 75; if (!C.bMade) UE_LOG(LogTemp, Display, TEXT("DK crossing at %.0f,%.0f, road direction %.2f,%.2f"), C.P.X, C.P.Y, C.D.X, C.D.Y); } // a test: closed for the first while
		if (!C.bMade)
		{ // a post on the right of each side of the road, its boom across that half; the narrow roads get one across it all
			C.bMade = true; ADkWorld* W = ADkWorld::Get(this); for (int32 s = -1; s <= 1; s += 2)
			{
				const FVector2D d = C.D * -s, n(d.Y, -d.X), q = C.P - d * C.Half + n * (C.W / 2 + .7); double z = C.Z; W->Ground(q, z); const float yaw = FMath::RadiansToDegrees(FMath::Atan2(-d.Y, d.X)); UStaticMeshComponent* Post = Mesh(TEXT("BomStander"), nullptr); Post->SetUsingAbsoluteLocation(true); Post->SetUsingAbsoluteRotation(true); Post->SetWorldLocationAndRotation(DkGeo::ToWorld(q.X, q.Y, z), FRotator(0, yaw, 0));
				USceneComponent* H = NewObject<USceneComponent>(this); H->SetupAttachment(Post); H->SetRelativeLocation(FVector(0, 0, 100)); H->RegisterComponent(); Hold.Add(H); C.Arms.Add(H); const float len = C.W > 5 ? C.W / 2 + .5f : C.W + .6f; const int32 m = FMath::CeilToInt(len); for (int32 i = 0; i < m; i++) { UStaticMeshComponent* B = Mesh(TEXT("Bom"), H); B->SetRelativeLocationAndRotation(FVector(-12, -(15 + i * 100.f * len / m), 0), FRotator(0, -90, 0)); B->SetRelativeScale3D(FVector(len / m, 1, 1)); }
				for (int32 i = -1; i <= 1; i += 2) { UStaticMeshComponent* Y = Mesh(TEXT("BomLys"), Post); Y->SetRelativeLocation(FVector(0, -25 + i * 22, 235)); C.Lamps.Add(Y); }
			}
		}
		C.Arm = FMath::FInterpConstantTo(C.Arm, shut ? 1 : 0, Dt, .16f); for (USceneComponent* H : C.Arms) H->SetRelativeRotation(FRotator(0, 0, 82 * (1 - C.Arm))); const bool bl = FMath::Fmod(t, 1.) < .5; for (int32 i = 0; i < C.Lamps.Num(); i++) C.Lamps[i]->SetVisibility(shut && (i % 2 != 0) == bl); if (shut || C.Arm > .3f) Shut.Add({ C.P, C.D, C.Half });
	}
}
FString ADkTrains::Board(const FVector2D& EN, const FVector& View) const
{
	if (!Kinds.IsValidIndex(Kind)) return FString(); const FString* St = nullptr; double b = 130; for (const FPath& P : Paths) for (int32 i = 0; i < P.At.Num(); i++) { const double d = FVector2D::Distance(DkGeo::ToEN(At(P, P.At[i])), EN); if (d < b) { b = d; St = &P.Stops[i]; } } if (!St) return FString();
	const double t = ADkWorld::Get(this)->Hour * 3600; struct FD { float T; const FRun* R; }; TArray<FD> D; for (const FRun& R : Kinds[Kind]) { const FPath& P = Paths[R.Path]; for (int32 i = 0; i < P.At.Num(); i++) if (P.Stops[i] == *St) for (int32 k = 0; k + 1 < R.K.Num(); k++) if (FMath::Abs(R.K[k].X - P.At[i]) < 1 && R.K[k].Z > t) D.Add({ R.K[k].Z, &R }); }
	D.Sort([](const FD& x, const FD& y) { return x.T < y.T; }); FString S = *St + TEXT(" St."); for (int32 i = 0; i < FMath::Min(3, D.Num()); i++) S += FString::Printf(TEXT("%s%02d:%02d  %s"), i ? TEXT("     ") : TEXT("     "), int32(D[i].T) / 3600, int32(D[i].T) / 60 % 60, *D[i].R->To); return S;
}
