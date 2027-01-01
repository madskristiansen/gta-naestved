#include "DkPolice.h"
#include "DkGame.h"
#include "DkGeo.h"
#include "DkGirl.h"
#include "DkLife.h"
#include "DkMesh.h"
#include "DkPawns.h"
#include "DkPeople.h"
#include "DkWorld.h"
#include "Components/BoxComponent.h"
#include "Components/DecalComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"

UDkSiren::UDkSiren(const FObjectInitializer& O) : Super(O) { bAutoActivate = false; NumChannels = 1; bAllowSpatialization = true; bOverrideAttenuation = true; AttenuationOverrides.bAttenuate = AttenuationOverrides.bSpatialize = true; AttenuationOverrides.AttenuationShapeExtents = FVector(900); AttenuationOverrides.FalloffDistance = 45000; AttenuationOverrides.DistanceAlgorithm = EAttenuationDistanceModel::NaturalSound; AttenuationOverrides.dBAttenuationAtMax = -46; }
bool UDkSiren::Init(int32& R) { NumChannels = 1; Rate = R; return true; }
int32 UDkSiren::OnGenerateAudio(float* Out, int32 N)
{
	const bool f = bFast; for (int32 i = 0; i < N; i++) { T += 1 / Rate; const double c = FMath::Frac(T / (f ? .34 : 1.1)); const float hz = f ? 650 + 800 * float(c < .5 ? c * 2 : 2 - c * 2) : c < .5 ? 440.f : 585.f; Ph = FMath::Frac(Ph + hz / Rate); const float s = FMath::Sin(Ph * 2 * PI), x = FMath::Tanh(2.6f * s + .7f * FMath::Sin(Ph * 6 * PI)); L += (x - L) * .38f; Out[i] = L * .34f; } return N;
}

ADkPolice* ADkPolice::Get(const UObject* C) { if (UWorld* W = C ? C->GetWorld() : nullptr) for (TActorIterator<ADkPolice> I(W); I; ++I) return *I; return nullptr; }
void ADkPolice::BeginPlay()
{
	Super::BeginPlay(); SetRootComponent(NewObject<USceneComponent>(this, TEXT("Root"))); RootComponent->RegisterComponent(); TSharedPtr<FJsonObject> J; const TArray<TSharedPtr<FJsonValue>>* A = nullptr; Station = TEXT("Politiet"); if (!DkGeo::LoadGzJson(DkGeo::RegionDir() / TEXT("sites.json.gz"), J) || !J->TryGetArrayField(TEXT("police"), A)) return;
	for (const auto& v : *A) { const auto& o = v->AsObject(); FPost P; P.Name = o->GetStringField(TEXT("name")); P.EN = FVector2D(o->GetNumberField(TEXT("x")), o->GetNumberField(TEXT("y"))); const auto& s = o->GetArrayField(TEXT("sign")); P.Sign = FVector(s[0]->AsNumber(), s[1]->AsNumber(), s[2]->AsNumber()); for (const auto& c : o->GetArrayField(TEXT("cars"))) { const auto& q = c->AsArray(); P.Spots.Add(FVector(q[0]->AsNumber(), q[1]->AsNumber(), q[2]->AsNumber())); } Posts.Add(P); UE_LOG(LogTemp, Display, TEXT("DK police: station %s, %d cars"), *P.Name, P.Spots.Num()); }
	if (Posts.Num()) Station = Posts[0].Name;
}
void ADkPolice::Livery(ADkRoadCar* A) { if (!A || A->bPolice) return; A->bPolice = true; TArray<UActorComponent*> P; Dress(A, A->Box, A->Kind, A->Mid, A->BlueM, A->BlueL, P); }
void ADkPolice::Livery(ADkCar* A) { if (!A || A->bPolice) return; A->bPolice = true; Dress(A, A->Body, A->Model, 0, A->BlueM, A->BlueL, A->Extra); }
void ADkPolice::Flash(TArray<TObjectPtr<UMaterialInstanceDynamic>>& M, TArray<TObjectPtr<UPointLightComponent>>& L, bool bOn) const
{ const ADkWorld* W = ADkWorld::Get(this); for (int32 i = 0; i < L.Num(); i++) { const double t = FMath::Frac(Blink * 1.9 + i * .5); const bool on = bOn && (t < .09 || t > .16 && t < .25); L[i]->SetVisibility(bOn); L[i]->SetIntensity(on ? (W->Hour < 7 || W->Hour > 18 ? 420 : 260) : 0); if (M.IsValidIndex(i) && M[i]) M[i]->SetScalarParameterValue(TEXT("Glow"), on ? 60 : 0); } }
void ADkPolice::Dress(AActor* A, USceneComponent* R, int32 Kind, float Mid, TArray<TObjectPtr<UMaterialInstanceDynamic>>& BlueM, TArray<TObjectPtr<UPointLightComponent>>& BlueL, TArray<UActorComponent*>& Made)
{
	const FDkModel& m = FDkModel::Get(Kind); TArray<UStaticMeshComponent*> Ms; A->GetComponents(Ms); for (UStaticMeshComponent* c : Ms) if (c->GetStaticMesh() && c->GetStaticMesh()->GetName().Contains(TEXT("Wheel"))) c->SetReceivesDecals(false); auto Decal = [&](const TCHAR* N, const FVector& At, const FVector& In, const FVector& Right, const FVector& Size) { UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/Police/M_Pol%s.M_Pol%s"), N, N)); if (!M) return; UDecalComponent* D = NewObject<UDecalComponent>(A); D->SetDecalMaterial(M); D->DecalSize = Size; D->SetFadeScreenSize(.001f); D->SetupAttachment(R); D->SetRelativeLocationAndRotation(At, FRotationMatrix::MakeFromXZ(In, Right).ToQuat()); /* the picture runs along Z, downwards along Y */ D->RegisterComponent(); Made.Add(D); };
	const float z = 55 - Mid, w = m.HalfW; Decal(TEXT("SideR"), FVector(0, w - 8, z), FVector(0, -1, 0), FVector(1, 0, 0), FVector(26, 50, 240)); Decal(TEXT("SideL"), FVector(0, -w + 8, z), FVector(0, 1, 0), FVector(-1, 0, 0), FVector(26, 50, 240)); Decal(TEXT("Hood"), FVector(m.HalfL - 75, 0, 88 - Mid), FVector(0, 0, -1), FVector(0, -1, 0), FVector(30, 20, 70));
	UStaticMesh* Cy = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder")); UMaterialInterface* B = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Police/M_PolBlue.M_PolBlue"));
	for (int32 s = -1; s <= 1; s += 2) { UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(A); C->SetStaticMesh(Cy); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetupAttachment(R); C->SetRelativeLocation(FVector(m.CabX + 22, s * 42, m.High - Mid + 5)); C->SetRelativeScale3D(FVector(.15f, .15f, .13f)); UMaterialInstanceDynamic* D = B ? UMaterialInstanceDynamic::Create(B, A) : nullptr; if (D) C->SetMaterial(0, D); C->RegisterComponent(); Made.Add(C); BlueM.Add(D); UPointLightComponent* L = NewObject<UPointLightComponent>(A); L->SetupAttachment(R); L->SetRelativeLocation(FVector(m.CabX + 22, s * 60, m.High - Mid + 28)); L->SetLightColor(FLinearColor(.05f, .2f, 1)); L->SetIntensityUnits(ELightUnits::Candelas); L->SetIntensity(0); L->SetAttenuationRadius(2600); L->SetCastShadows(false); L->SetVisibility(false); L->RegisterComponent(); Made.Add(L); BlueL.Add(L); }
}
ADkPolice::FFine ADkPolice::Speed(int32 Limit, float Kmh)
{ // rates of 2026 for ordinary cars, the 1000 kr. to the victims' fund included, as printed by FDM for limits of 50, 80, 110 and 130; other limits go by the same percentages
	struct R { int32 From, Kr, What; }; static const R A50[] = { { 51, 1200, 0 }, { 60, 1800, 0 }, { 65, 3000, 0 }, { 66, 4000, 1 }, { 70, 4600, 1 }, { 80, 5200, 1 }, { 81, 5200, 2 }, { 85, 5800, 2 }, { 90, 6400, 2 }, { 95, 7600, 2 }, { 100, 8400, 2 }, { 101, 8400, 3 } }, A80[] = { { 81, 1200, 0 }, { 96, 1800, 0 }, { 104, 3000, 0 }, { 105, 4000, 1 }, { 112, 4600, 1 }, { 128, 5200, 1 }, { 129, 5200, 2 }, { 136, 5800, 2 }, { 140, 7000, 2 }, { 144, 7600, 2 }, { 150, 8200, 2 }, { 152, 9400, 2 }, { 160, 10800, 2 }, { 161, 10800, 3 } },
		A110[] = { { 111, 1200, 0 }, { 132, 1800, 0 }, { 140, 3000, 0 }, { 143, 3600, 0 }, { 144, 4600, 1 }, { 150, 5200, 1 }, { 154, 5800, 1 }, { 160, 6400, 2 }, { 165, 6900, 2 }, { 170, 7600, 2 }, { 176, 8400, 2 }, { 180, 8800, 2 }, { 187, 10000, 2 }, { 190, 10600, 2 }, { 198, 11300, 2 }, { 200, 11800, 3 }, { 209, 13600, 3 }, { 210, 14200, 3 }, { 220, 16000, 3 } }, A130[] = { { 131, 1200, 0 }, { 140, 2400, 0 }, { 150, 3000, 0 }, { 156, 3600, 0 }, { 160, 5200, 2 }, { 169, 5800, 2 }, { 170, 6400, 2 }, { 180, 7000, 2 }, { 182, 7600, 2 }, { 190, 8400, 2 }, { 195, 8800, 2 }, { 200, 9400, 3 }, { 208, 10000, 3 }, { 210, 10600, 3 }, { 220, 11200, 3 }, { 221, 11600, 3 } };
	FFine F; const int32 k = FMath::FloorToInt(Kmh); if (Limit <= 0 || k <= Limit) return F; auto Look = [&](TArrayView<const R> T, int32 L) { const float v = L == Limit ? float(k) : float(k) * L / Limit; F.Kr = T[0].Kr; F.What = T[0].What; for (const R& r : T) if (v >= r.From) { F.Kr = r.Kr; F.What = r.What; } }; if (Limit < 75) Look(A50, 50); else if (Limit <= 95) Look(A80, 80); else if (Limit <= 120) Look(A110, 110); else Look(A130, 130);
	F.bMad = k >= 200 || k > 2 * Limit && k > 100; return F;
}
TArray<ADkRoadCar*> ADkPolice::Patrols() const { TArray<ADkRoadCar*> L; const auto* PC = Cast<ADkPlayerController>(GetWorld()->GetFirstPlayerController()); if (PC && PC->Traffic) for (ADkRoadCar* A : PC->Traffic->Cars) if (IsValid(A) && A->bPolice && !A->bLoose) L.Add(A); return L; }
TArray<FVector2D> ADkPolice::Cars() const { TArray<FVector2D> L; if (Wanted) for (const ADkRoadCar* A : Patrols()) L.Add(A->EN); for (const FCop& c : Cops) if (c.P.IsValid()) L.Add(DkGeo::ToEN(c.P->GetActorLocation())); return L; }
bool ADkPolice::Sees(const ADkRoadCar* A, const APawn* Me) const
{
	const FVector a = A->GetActorLocation() + FVector(0, 0, 60), b = Me->GetActorLocation() + FVector(0, 0, 70); if (FVector::Dist(a, b) > 14000) return false; FCollisionQueryParams Q; Q.AddIgnoredActor(A); Q.AddIgnoredActor(Me); FHitResult H; return !GetWorld()->LineTraceSingleByObjectType(H, a, b, FCollisionObjectQueryParams(ECC_WorldStatic), Q);
}
void ADkPolice::Report(EWhat W, bool bSeen)
{
	if (Jail >= 0) return; if (auto* Q = Cast<ADkPlayerController>(GetWorld()->GetFirstPlayerController()); Q && Q->Pilot.bOn && Q->InCar() && W != Theft)
	{ // the autopilot is a careful driver whom nobody hunts: an accident is for the insurance, or one comes back to a car that stands and waits
		UE_LOG(LogTemp, Display, TEXT("DK police: accident on autopilot (kind %d), no chase"), int32(W)); Q->Toast = TEXT("Uheld p\u00e5 autopilot: forsikringen ordner det"); Q->ToastT = 4; return;
	}
	Count[W]++; const int32 w = W == Person ? (Count[W] > 2 ? 3 : 2) : 1; if (bSeen || Wanted) { if (Wanted < w) UE_LOG(LogTemp, Display, TEXT("DK police: wanted %d (kind %d)"), w, int32(W)); Wanted = FMath::Max(Wanted, w); Unseen = 0; const auto* PC = Cast<ADkPlayerController>(GetWorld()->GetFirstPlayerController()); if (PC) Last = PC->EN(); } else if (Call < 0) Call = W == Person ? 5 : 11; // somebody rings
}
bool ADkPolice::Send(const FVector2D& To, bool bChase)
{ // a patrol car on a road out of sight, heading the way that leads here
	auto* PC = Cast<ADkPlayerController>(GetWorld()->GetFirstPlayerController()); ADkWorld* W = ADkWorld::Get(this); if (!PC || !PC->Traffic || W->Busy() > 6) return false; TArray<int32> E; W->Nav.EdgesNear(To, 330, E); if (!E.Num()) return false;
	for (int32 k = 0; k < 12; k++)
	{
		const int32 e = E[FMath::RandRange(0, E.Num() - 1)]; const FDkEdge& G = W->Nav.Edges[e]; if (!G.bCar || G.Name.IsEmpty() || G.Len < 14 || G.P.Num() < 2 || G.bRoundabout || G.Cls == TEXT("track") || G.Cls == TEXT("service")) continue; const FVector2D m = G.Spot(G.Len * .5f); const double d = FVector2D::Distance(m, PC->EN()); if (d < 140 || d > 330 || !W->Ready(m)) continue; bool clear = true; for (const ADkRoadCar* A : PC->Traffic->Cars) if (IsValid(A) && FVector2D::Distance(A->EN, m) < 25) clear = false; if (!clear) continue;
		bool f = G.OneWay > 0 ? true : G.OneWay < 0 ? false : FMath::RandBool(); float sec = 0; if (bChase) { float a = 1e9f, b = 1e9f; W->Nav.Toward(G.B, -1, To, &a); W->Nav.Toward(G.A, -1, To, &b); if (G.OneWay) sec = G.OneWay > 0 ? a : b; else { f = a <= b; sec = FMath::Min(a, b); } if (sec > 28 + 14 * Tried) continue; /* near as the crow flies can be minutes away by road */ }
		ADkRoadCar* A = GetWorld()->SpawnActor<ADkRoadCar>(); A->White = true; A->Setup(14, FMath::Rand(), e, f, G.Len * .5f); Livery(A); A->Goal = To; if (bChase) A->Hunt(To); PC->Traffic->Cars.Add(A); UE_LOG(LogTemp, Display, TEXT("DK police: patrol sent from %s, %.0f m and %.0f s away%s"), *G.Name, d, sec, bChase ? TEXT(", blue lights") : TEXT("")); return true;
	}
	return false;
}
void ADkPolice::Clear() { Wanted = 0; Unseen = Near = Fast = 0; FastLimit = 0; Call = -1; bFled = bRan = bGrab = false; FootT = 0; for (int32& c : Count) c = 0; for (ADkRoadCar* A : Patrols()) { A->bChase = false; A->FreeRun(false); } }
static FString Kr(int32 K) { FString S = FString::FromInt(K); for (int32 i = S.Len() - 3; i > 0; i -= 3) S.InsertAt(i, TEXT(".")); return S + TEXT(" kr."); }
void ADkPolice::Stopped(ADkPlayerController* PC)
{
	Box.Reset(); Box.Add(Station); int32 sum = 0; bool gaol = Count[Person] > 0 || Count[Theft] > 0 || bRan;
	if (Fast > 0) { const FFine F = Speed(FastLimit, Fast); static const TCHAR* W[] = { TEXT(""), TEXT(", klip i k\u00f8rekortet"), TEXT(", betinget frakendelse"), TEXT(", k\u00f8rekortet er frakendt") }; Box.Add(FString::Printf(TEXT("%.0f km/t, hvor man m\u00e5 k\u00f8re %d:  %s%s"), Fast, FastLimit, *Kr(F.Kr), W[F.What])); sum += F.Kr; Klip += F.What == 1; if (F.bMad) { Box.Add(TEXT("Vanvidsk\u00f8rsel: bilen kan beslagl\u00e6gges")); gaol = true; } }
	if (Count[Person]) Box.Add(FString::Printf(TEXT("P\u00e5k\u00f8rt %d %s:  sag i retten"), Count[Person], Count[Person] == 1 ? TEXT("person") : TEXT("personer"))); if (Count[Theft]) Box.Add(TEXT("Brugstyveri af bil:  sag i retten")); if (Count[Crash]) Box.Add(FString::Printf(TEXT("P\u00e5k\u00f8rt %d %s:  forsikringen betaler"), Count[Crash], Count[Crash] == 1 ? TEXT("bil") : TEXT("biler"))); if (Count[House]) Box.Add(TEXT("Smadret hus eller hegn:  erstatning")); if (bRan) Box.Add(TEXT("L\u00f8b fra politiet:  sag i retten")); if (bFled) Box.Add(TEXT("Standsede ikke for politiet:  sag i retten"));
	Paid += sum; if (sum) Box.Add(TEXT("B\u00f8der i alt:  ") + Kr(Paid) + (Klip ? FString::Printf(TEXT("     Klip:  %d"), Klip) : FString())); Box.Add(gaol ? TEXT("Du er anholdt og k\u00f8res til stationen") : TEXT("K\u00f8r forsigtigt videre")); BoxT = gaol ? 9 : 11; if (gaol) Jail = 6;
	FCop* By1 = nullptr; for (FCop& c : Cops) if (c.P.IsValid() && (!By1 || FVector::Dist(c.P->GetActorLocation(), PC->GetPawn()->GetActorLocation()) < FVector::Dist(By1->P->GetActorLocation(), PC->GetPawn()->GetActorLocation()))) By1 = &c; for (FCop& c : Cops) c.Wait = gaol ? 0 : 5;
	if (By1) { By1->P->LookAt = PC->GetPawn()->GetActorLocation(); By1->P->Say(bRan || gaol && !PC->InCar() ? TEXT("cop_got") : gaol ? TEXT("cop_arrest") : PC->InCar() ? TEXT("cop_stop") : TEXT("cop_foot")); if (gaol && PC->InCar()) { PC->EnterExit(); PC->Toast = TEXT("Betjentene hiver dig ud af bilen"); PC->ToastT = 4; } }
	else for (TActorIterator<ADkGirl> G(GetWorld()); G; ++G) { G->Say(gaol ? TEXT("cop_arrest") : PC->InCar() ? TEXT("cop_stop") : TEXT("cop_foot"), TEXT("Betjenten")); break; } UE_LOG(LogTemp, Display, TEXT("DK police: stopped: %s"), *FString::Join(Box, TEXT(" / "))); Clear();
}
void ADkPolice::Tick(float Dt)
{
	Super::Tick(Dt); auto* PC = Cast<ADkPlayerController>(GetWorld()->GetFirstPlayerController()); APawn* Me = PC ? PC->GetPawn() : nullptr; ADkWorld* W = ADkWorld::Get(this); if (!Me || !W || !PC->bStarted || !PC->Traffic) return; const FVector2D P = PC->EN(); const FVector V3 = Me->GetVelocity(); const FVector2D V(V3.X / 100, -V3.Y / 100); BoxT = FMath::Max(0.f, BoxT - Dt); ADkCar* Car = PC->InCar(); const bool fly = PC->InCraft() != nullptr;
	for (FPost& q : Posts)
	{ // the station: a sign on the wall, patrol cars outside
		const double d = FVector2D::Distance(q.EN, DkGeo::ToEN(W->View)); if (!q.Board && d < 500 && W->Ready(FVector2D(q.Sign.X, q.Sign.Y))) { double z = 0; W->Ground(FVector2D(q.Sign.X, q.Sign.Y), z); q.Board = NewObject<UStaticMeshComponent>(this); q.Board->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"))); q.Board->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Police/M_PolSign.M_PolSign"))); q.Board->SetCollisionEnabled(ECollisionEnabled::NoCollision); q.Board->SetUsingAbsoluteLocation(true); q.Board->SetUsingAbsoluteRotation(true); q.Board->SetupAttachment(RootComponent); const FRotator F(0, -q.Sign.Z, 0); q.Board->SetWorldLocationAndRotation(DkGeo::ToWorld(q.Sign.X, q.Sign.Y, z + 2.75), FRotationMatrix::MakeFromZX(F.Vector(), FVector::CrossProduct(F.Vector(), FVector::UpVector)).ToQuat()); q.Board->SetWorldScale3D(FVector(2.4, .6, 1)); q.Board->RegisterComponent(); }
		if (!q.bCars && FVector2D::Distance(q.EN, P) < 240 && W->Ready(q.EN)) { q.bCars = true; for (const FVector& s : q.Spots) { double z = 0; W->Ground(FVector2D(s.X, s.Y), z); PC->Traffic->Park(14, FLinearColor(.75f, .75f, .74f), FTransform(FRotator(0, -s.Z, 0), DkGeo::ToWorld(s.X, s.Y, z))); Livery(PC->Traffic->Cars.Last()); } } else if (q.bCars && FVector2D::Distance(q.EN, P) > 330) q.bCars = false;
	}
	Blink += Dt; for (ADkRoadCar* A : PC->Traffic->Cars) if (IsValid(A) && A->bPolice)
	{ // lamps and siren
		Flash(A->BlueM, A->BlueL, A->bChase);
		const bool loud = A->bChase && !A->bLoose && A->V > 2.5f; if (loud && !A->Siren) { A->Siren = NewObject<UDkSiren>(A); A->Siren->SetVolumeMultiplier(.6f); A->Siren->SetupAttachment(A->Box); A->Siren->RegisterComponent(); A->Siren->Start(); } else if (!loud && A->Siren) { A->Siren->Stop(); A->Siren->DestroyComponent(); A->Siren = nullptr; } if (A->Siren) A->Siren->bFast = FVector2D::Distance(A->EN, P) < 45;
	}
	if (ADkCar* C = PC->Car(); C && C->bPolice)
	{ // the one we have taken: blue lights with B, and people pull over for them
		Flash(C->BlueM, C->BlueL, C->bBlue); if (C->bBlue && Car && !C->Siren) { C->Siren = NewObject<UDkSiren>(C); C->Siren->SetVolumeMultiplier(.45f); C->Siren->SetupAttachment(C->Body); C->Siren->RegisterComponent(); C->Siren->Start(); } else if ((!C->bBlue || !Car) && C->Siren) { C->Siren->Stop(); C->Siren->DestroyComponent(); C->Siren = nullptr; } if (C->Siren) C->Siren->bFast = FMath::Abs(C->Kmh()) > 70;
	}
	{ const ADkCar* C = PC->Car(); const bool on = Car && C->bPolice && C->bBlue; if (on || bCleared) for (ADkRoadCar* A : PC->Traffic->Cars) if (IsValid(A) && !A->bPolice && !Wanted) A->bYield = on && FVector2D::Distance(A->EN, P) < 60; bCleared = on; }
	Foot(PC, Me, Car, fly, Dt); if (Jail >= 0) { if (!Car && !fly) Me->GetMovementComponent()->StopMovementImmediately(); if (Car) Car->Drive(0, 1, 0, true); if ((Jail -= Dt) < 0) { Jail = -1; if (Posts.Num()) PC->ToStation(Posts[0].EN); } return; }
	// what happened since last time
	if (PC->Traffic->Hits > Hits) { Hits = PC->Traffic->Hits; if (PC->Traffic->HitV > 2.5f) Report(Crash); } if (Car) { if (Car->Knocked < Knocked) Knocked = Car->Knocked; if (Car->Knocked > Knocked + 150) { Knocked = Car->Knocked; Report(House); } }
	if (Call >= 0 && (Call -= Dt) < 0) { Call = -1; Wanted = FMath::Max(Wanted, Count[Person] > 2 ? 3 : Count[Person] ? 2 : 1); Unseen = 0; Last = P; PC->Toast = TEXT("Nogen har ringet til politiet"); PC->ToastT = 4; UE_LOG(LogTemp, Display, TEXT("DK police: somebody rang, wanted %d"), Wanted); }
	TArray<ADkRoadCar*> L = Patrols(); L.RemoveAll([](const ADkRoadCar* A) { return A->Edge < 0; }); bSee = false; ADkRoadCar* N = nullptr; double nd = 1e9; for (ADkRoadCar* A : L) { const double d = FVector2D::Distance(A->EN, P); if (d < nd) { nd = d; N = A; } if (!fly && Sees(A, Me)) bSee = true; } for (const FCop& c : Cops) if (c.bSee && !fly) bSee = true;
	if (Car && bSee && !PC->Pilot.bOn && PC->Limit > 0 && !PC->bNoLimit) { const float raw = FMath::Abs(Car->Kmh()), v = raw - FMath::Max(3.f, raw * .03f); if (v > PC->Limit + 1 && (!FastLimit || v / PC->Limit > Fast / FastLimit)) { const bool first = !FastLimit; Fast = v; FastLimit = PC->Limit; if (first) { Report(Speeding, true); PC->Toast = FString::Printf(TEXT("Politiet har m\u00e5lt dig til %.0f km/t"), v); PC->ToastT = 4; for (TActorIterator<ADkGirl> G(GetWorld()); G; ++G) { if (G->bSeat) G->Say(TEXT("girl_fast")); break; } } } }
	const bool send = (SendT -= Dt) <= 0; if (!Wanted) { if (send) { SendT = L.Num() ? 20 : 6; if (!L.Num() && !fly) if (Send(P, false)) SendT = 45; } return; }
	// the chase
	if (bSee) { Unseen = 0; Last = P; } else Unseen += nd < 150 ? Dt * .5f : Dt; /* they look longer when they are near */ if (Unseen > 40) { UE_LOG(LogTemp, Display, TEXT("DK police: lost")); PC->Toast = TEXT("Politiet har mistet dig"); PC->ToastT = 5; Clear(); return; }
	if (bSee && V.Size() > 8 && nd < 60 && !PC->Pilot.bOn /* it is pulling over */) bFled = true; const int32 want = Wanted; if (send) { SendT = 3; if (L.Num() < want) { if (Send(Last, true)) Tried = 0; else { Tried = FMath::Min(Tried + 1, 8); SendT = .5f; } } }
	int32 i = 0; for (ADkRoadCar* A : L) { if (A->bOut) continue; A->Hunt(bSee ? P : Last); A->GoalV = bSee ? V : FVector2D::ZeroVector; const double d = FVector2D::Distance(A->EN, A->Goal); if (!A->bFree && bSee && d < 38 && Sees(A, Me)) A->FreeRun(true); else if (A->bFree && (d > 60 || !bSee || A->Block > 1.2f)) A->FreeRun(false); i++; }
	for (ADkRoadCar* A : PC->Traffic->Cars) if (IsValid(A) && !A->bPolice) { A->bYield = false; for (const ADkRoadCar* q : L) if (FVector2D::Distance(A->EN, q->EN) < 55) A->bYield = true; if (Car && Car->bPolice && Car->bBlue && FVector2D::Distance(A->EN, P) < 60) A->bYield = true; }
	const bool still = V.Size() < (Car ? 1.2f : 2.2f); Near = N && nd < (Car ? 15 : 9) && still && !fly ? Near + Dt : 0; if (Near > 9 || bGrab) Stopped(PC); /* the officers are normally there before that */
}
void ADkPolice::Test(ADkPlayerController* PC, float Dt)
{ // -DkPolice: speeding past a patrol, stopping for it; hitting somebody and being taken to the station; getting away
	static float T = 0, Log = 0, LookedBack = 0; static int32 I = 0; T += Dt; ADkCar* C = PC->Car(); if (!C) return; auto Say = [&](const FString& S) { UE_LOG(LogTemp, Display, TEXT("DK police test: %s (%.1f s)"), *S, T); }; auto Next = [&] { I++; T = 0; };
	if ((Log += Dt) > 3) { Log = 0; double d = 1e9; const ADkRoadCar* N = nullptr; for (const ADkRoadCar* A : Patrols()) if (A->Edge >= 0 && FVector2D::Distance(A->EN, PC->EN()) < d) { d = FVector2D::Distance(A->EN, PC->EN()); N = A; } UE_LOG(LogTemp, Display, TEXT("DK police now: step %d, wanted %d, seen %d, unseen %.0f s, patrols %d, nearest %.0f m at %.0f km/h, free %d, own speed %.0f"), I, Wanted, int32(bSee), Unseen, Patrols().Num(), N ? d : -1., N ? N->V * 3.6f : 0.f, N ? int32(N->bFree) : 0, C->Kmh()); }
	static const bool bCops = FParse::Param(FCommandLine::Get(), TEXT("DkCops")); if (bCops) { TestFoot(PC, Dt); return; }
	static const bool bMany = FParse::Param(FCommandLine::Get(), TEXT("DkChases"));
	if (bMany && T > 0)
	{ // -DkChases: patrols sent one at a time from random roads: how long until they have stopped us?
		static int32 n = 0, ok = 0; static float t = -9, was = 0; if (t < 0) { t += Dt; if (t >= 0 && !PC->InCar()) PC->EnterExit(); return; } C->Drive(0, 0, 0, true); if (t == 0 || BoxT > 0) { if (BoxT > 0) { ok++; UE_LOG(LogTemp, Display, TEXT("DK chase %d: stopped after %.0f s"), n, t - was); } BoxT = 0; for (ADkRoadCar* A : Patrols()) if (A->Edge >= 0) A->bGone = true, A->Destroy(); if (++n > 10) { UE_LOG(LogTemp, Display, TEXT("DK chases: %d of 10 stopped us"), ok); FPlatformMisc::RequestExit(false); return; } Clear(); Fast = 71; FastLimit = 50; Report(Speeding, true); SendT = 0; was = t; } t += Dt;
		if (!Wanted && BoxT <= 0) { UE_LOG(LogTemp, Display, TEXT("DK chase %d: LOST after %.0f s"), n, t - was); if (n >= 10) { UE_LOG(LogTemp, Display, TEXT("DK chases: %d of 10 stopped us"), ok); FPlatformMisc::RequestExit(false); return; } n++; Fast = 71; FastLimit = 50; Report(Speeding, true); SendT = 0; was = t; } return;
	}
	if (I == 0) { static bool said = false; if (!said) { said = true; for (const FIntPoint q : { FIntPoint(50, 58), FIntPoint(50, 66), FIntPoint(50, 85), FIntPoint(50, 104), FIntPoint(80, 110), FIntPoint(90, 118), FIntPoint(130, 160), FIntPoint(30, 45) }) { const FFine F = Speed(q.X, q.Y); UE_LOG(LogTemp, Display, TEXT("DK police fine: %d in %d: %d kr, step %d, mad %d"), q.Y, q.X, F.Kr, F.What, int32(F.bMad)); } } if (T < 9) return; if (!PC->InCar()) PC->EnterExit(); if (!PC->InCar()) return; Fast = 71; FastLimit = 50; Report(Speeding, true); Next(); return; }
	if (I == 1) { C->Drive(0, 1, 0, true); static bool shot = false; double d = 1e9; for (const ADkRoadCar* A : Patrols()) d = FMath::Min(d, FVector2D::Distance(A->EN, PC->EN())); if (d < 60) C->Look(LookedBack < 165 ? 2.f : .001f, 0), LookedBack += LookedBack < 165 ? 2 : 0; if (!shot && d < 17) { shot = true; PC->Shot(TEXT("pol_near")); } if (BoxT > 0) { Say(TEXT("stopped and fined")); Next(); } else if (T > 60) { Say(TEXT("NOT stopped within 60 s")); Next(); } return; }
	if (I == 2) { C->Look(.9f, 0); if (T > 1.5f && T - Dt <= 1.5f) PC->Shot(TEXT("pol_box")); if (T > 3 && T - Dt <= 3) PC->Shot(TEXT("pol_side")); if (T < 4.5f) return; Report(Person); Next(); return; }
	if (I == 3) { C->Drive(0, 1, 0, true); if (Jail >= 0) { Say(TEXT("arrested")); Next(); } else if (T > 70) { Say(TEXT("NOT arrested within 70 s")); Next(); } return; }
	if (I == 4) { if (T < 10) return; if (T - Dt < 10) Say(FString::Printf(TEXT("%.0f m from the station"), Posts.Num() ? FVector2D::Distance(PC->EN(), Posts[0].EN) : -1.)); if (T < 14) return; PC->Shot(TEXT("pol_station")); Report(Crash, true); Next(); return; }
	if (I == 5) { if (T > 2 && T - Dt <= 2) { const FVector2D a = PC->EN() + FVector2D(0, 900); PC->ToStation(a); } if (T > 5 && !Wanted) { Say(TEXT("got away")); Next(); } else if (T > 60) { Say(TEXT("NOT lost after 60 s")); Next(); } return; }
	if (I == 6)
	{ // a real one: past a patrol at full throttle
		bool any = false; for (ADkRoadCar* A : Patrols()) if (A->Edge >= 0) { any = true; if (!bSee) A->Hunt(PC->EN()); else A->bChase = false; } if (!any && T > 3) { SendT = 9; if (FMath::Frac(T) < Dt) Send(PC->EN(), false); } static float g = 0; if (bSee && any || g > 0) { g += Dt; C->Drive(1, 0, 0, false); } if (FastLimit) { Say(FString::Printf(TEXT("measured at %.0f in %d, the speedometer says %.0f"), Fast, FastLimit, C->Kmh())); Next(); } else if (T > 80) { Say(TEXT("NOT measured")); Next(); } return;
	}
	if (I == 7 && T > 1) { Say(TEXT("done")); FPlatformMisc::RequestExit(false); Next(); }
}
FVector ADkPolice::Door(const ADkRoadCar* A, int32 I) const { const FTransform X = A->Under(); return X.GetLocation() + X.GetUnitAxis(EAxis::X) * (FDkModel::Get(A->Kind).CabX + 25) + X.GetUnitAxis(EAxis::Y) * ((I ? 1 : -1) * (A->Wide + 48)); }
void ADkPolice::GetOut(ADkRoadCar* A, bool bInCar)
{
	ADkPeople* Pe = ADkPeople::Get(this); if (!Pe) return; for (int32 i = 0; i < 2; i++) { ADkPerson* P = GetWorld()->SpawnActor<ADkPerson>(); const int32 n = Shift++; P->Stand(2 + n % 2 + 5 * (n / 2 % 3), i ? 2 : 4, Door(A, i), A->GetActorRotation().Yaw); P->bPost = false; P->bStuck = false; P->bCrew = true; P->Uniform(i); P->CrewTo = P->GetActorLocation(); P->CrewLook = P->CrewTo + P->GetActorForwardVector() * 200; Pe->Add(P); FCop c; c.P = P; c.Car = A; c.I = i; c.To = P->CrewTo; Cops.Add(c); if (!i && !bInCar) P->Say(TEXT("cop_halt")); }
	UE_LOG(LogTemp, Display, TEXT("DK police: two officers out of the car, %d on foot"), Cops.Num());
}
void ADkPolice::Foot(ADkPlayerController* PC, APawn* Me, ADkCar* Car, bool bFly, float Dt)
{
	const FVector p = Me->GetActorLocation(); const FVector2D EN = DkGeo::ToEN(p); const double own = Me->GetVelocity().Size2D() / 100; const bool hunt = Wanted && Jail < 0 && !bFly;
	if (Car || !hunt) Trail.Reset(); else if (!Trail.Num() || FVector::Dist(Trail.Last(), p) > 90) { Trail.Add(p); if (Trail.Num() > 160) Trail.RemoveAt(0, 40); }
	for (ADkRoadCar* A : Patrols())
	{ // the car stops, and out they get
		if (A->Edge < 0) continue; const bool out = Cops.ContainsByPredicate([&](const FCop& c) { return c.Car == A; }); if (out) { A->bOut = true; continue; } const double d = FVector2D::Distance(A->EN, EN); A->bOut = hunt && Cops.Num() < 4 && (Car ? own < 1.2 && d < 17 && Sees(A, Me) : d < 27 && Sees(A, Me) || d < 130 && Unseen > 18 /* no road leads there: the rest on foot */); if (A->bOut && A->V < .4f) GetOut(A, Car != nullptr);
	}
	for (int32 i = Cops.Num() - 1; i >= 0; i--)
	{
		FCop& c = Cops[i]; ADkPerson* P = c.P.Get(); ADkRoadCar* A = c.Car.Get(); if (!P || P->bDown) { Cops.RemoveAt(i); continue; } const FVector l = P->GetActorLocation(); const double d = FVector::Dist2D(l, p); auto Off = [&] { if (ADkPeople* Pe = ADkPeople::Get(this)) Pe->Remove(P); P->Destroy(); Cops.RemoveAt(i); };
		c.T += Dt; if (d > 13000) { Off(); continue; } if (P->Talking()) P->LookAt = p; if (!hunt) c.bSee = false;
		if (Jail >= 0) { P->CrewTo = d < 2500 ? p + (l - p).GetSafeNormal2D() * (c.I ? 130 : 95) : l; P->CrewV = 300; P->CrewLook = p; P->CrewAct = TEXT("talk1"); continue; }
		if (c.Wait > 0) { c.Wait -= Dt; P->CrewTo = l; P->CrewLook = p; P->CrewAct = P->Talking() ? TEXT("talk1") : TEXT("idle"); continue; }
		if (!hunt || Car && own > 3 && d > 1500)
		{ // back to the car, which waits
			c.bSee = false; if (c.Back <= 0 && !Wanted && c.I == 0 && c.T > 8 && Jail < 0 && BoxT <= 0) P->Say(TEXT("cop_lost")); c.Back += Dt; if (!A || A->bLoose || c.Back > 25) { if (c.Back > 1 && (d > 3500 || c.Back > 25)) { Off(); continue; } P->CrewTo = l; continue; } P->CrewTo = Door(A, c.I); P->CrewV = Wanted ? 520 : 230; P->CrewLook = A->GetActorLocation(); P->CrewAct = TEXT("idle"); if (FVector::Dist2D(l, P->CrewTo) < 60) Off(); continue;
		}
		c.Back = 0; const FVector goal = Car ? Car->GetActorLocation() - Car->GetActorRightVector() * (Car->Spec().HalfW + 60) + Car->GetActorForwardVector() * 20 : p;
		if ((c.Look -= Dt) < 0)
		{ // does this one see the player, and if not, where did the player go?
			c.Look = .22f; FCollisionQueryParams Q; Q.AddIgnoredActor(P); Q.AddIgnoredActor(Me); if (A) Q.AddIgnoredActor(A); auto Clear = [&](const FVector& t) { FHitResult H; return !GetWorld()->LineTraceSingleByObjectType(H, l + FVector(0, 0, 65), t + FVector(0, 0, 45), FCollisionObjectQueryParams(ECC_WorldStatic), Q); };
			c.bSee = d < 7000 && Clear(p); c.To = c.bSee || Car ? goal : DkGeo::ToWorld(Last.X, Last.Y, l.Z / 100); if (!c.bSee && !Car) for (int32 k = Trail.Num() - 1, n = 0; k >= 0 && n < 60; k--, n++) if (Clear(Trail[k])) { c.To = Trail[k]; break; }
		}
		if (c.bSee) c.To = goal; if (FVector::Dist2D(l, c.Still) > 90) { c.Still = l; c.StillT = 0; } else if (d > 250) c.StillT += Dt; if ((P->Blocked > .7f || c.StillT > 1) && c.Side <= 0) { c.StillT = 0; c.Side = 1.1f; c.Way = -c.Way; P->Blocked = 0; } c.Side -= Dt; const FVector u = (c.To - l).GetSafeNormal2D(); P->CrewTo = c.Side > 0 ? l + (FVector(-u.Y, u.X, 0) * c.Way + u * .25) * 250 : c.To; P->CrewLook = p;
		P->CrewV = Car ? 300 : d < 220 ? 420 : c.T < 13 ? 590 : 480; /* fresh out of the car they are faster than you, later they are not */ P->CrewAct = d < 400 ? TEXT("angry") : TEXT("idle"); if ((c.Talk -= Dt) < 0 && !Car && c.bSee && d > 250) { c.Talk = FMath::FRandRange(7.f, 12.f); if (!P->Talking()) P->Say(c.T > 15 ? TEXT("cop_tired") : TEXT("cop_run")); }
		const bool at = FVector::Dist2D(l, goal) < (Car ? 85 : 125) && FMath::Abs(l.Z - p.Z) < 170 && (!Car || own < 1.2); c.Grab = at ? c.Grab + Dt : 0; if (c.Grab > (Car ? .7f : .3f)) { UE_LOG(LogTemp, Display, TEXT("DK police: caught by an officer after %.0f s"), c.T); bGrab = true; }
	}
	if (hunt && !Car && own > 3 && Cops.ContainsByPredicate([](const FCop& c) { return c.bSee; })) { if ((FootT += Dt) > 2) bRan = true; }
}
void ADkPolice::TestFoot(ADkPlayerController* PC, float Dt)
{ // -DkCops: standing still for them on foot; running; in the car with a serious charge
	static float T = 0, Log = 0, Cam = 0; static int32 I = 0; T += Dt; auto* H = Cast<ACharacter>(PC->GetPawn()); auto Next = [&](const TCHAR* S) { UE_LOG(LogTemp, Display, TEXT("DK cops test: step %d %s (%.1f s)"), I, S, T); I++; T = 0; Cam = 0; };
	const FCop* N = nullptr; double d = 1e9; for (const FCop& c : Cops) if (c.P.IsValid()) { const double q = FVector::Dist2D(c.P->GetActorLocation(), PC->GetPawn()->GetActorLocation()); if (q < d) { d = q; N = &c; } } if ((Log += Dt) > 1) { Log = 0; UE_LOG(LogTemp, Display, TEXT("DK cops: step %d, wanted %d, on foot %d, nearest %.1f m, sees %d, blocked %.1f, side %.1f, own %.1f m/s, jail %.1f"), I, Wanted, Cops.Num(), N ? d / 100 : -1., N ? int32(N->bSee) : 0, N ? N->P->Blocked : 0.f, N ? N->Side : 0.f, PC->GetPawn()->GetVelocity().Size2D() / 100, Jail); }
	if (N && H) PC->SetControlRotation(FRotator(-6, (N->P->GetActorLocation() - H->GetActorLocation()).Rotation().Yaw + 14, 0)); if (N) Cam += Dt; auto Pic = [&](float at, const TCHAR* S) { if (Cam >= at && Cam - Dt < at) PC->Shot(S); };
	{ static float W = 0; if ((W += Dt) > 5 && PC->Traffic) { W = 0; for (const ADkRoadCar* A : PC->Traffic->Cars) if (IsValid(A) && FVector::Dist(A->GetActorLocation(), PC->GetPawn()->GetActorLocation()) < 12000) { const FVector u = A->Under().GetLocation(); FHitResult h; FCollisionQueryParams Q; Q.AddIgnoredActor(A); if (GetWorld()->LineTraceSingleByObjectType(h, u + FVector(0, 0, 60), u - FVector(0, 0, 100), FCollisionObjectQueryParams(ECC_WorldStatic), Q)) UE_LOG(LogTemp, Display, TEXT("DK wheels: %s, police %d, standing loose %d: %.0f cm over the surface"), FDkModel::Get(A->Kind).Name, int32(A->bPolice), int32(A->bLoose), u.Z - h.ImpactPoint.Z); } } }
	if (I == 0) { if (T < 9) return; if (PC->InCar()) PC->EnterExit(); Report(Crash, true); SendT = 0; Next(TEXT("wanted")); return; }
	if (I == 1) { Pic(.4f, TEXT("cop_a1")); Pic(1.2f, TEXT("cop_a2")); if (BoxT > 0) { PC->Shot(TEXT("cop_a3")); Next(TEXT("stopped while standing")); } else if (T > 90) Next(TEXT("NOT caught")); return; }
	if (I == 2) { Pic(4, TEXT("cop_b0")); if (T < 16 || Cops.Num() && T < 40) return; Report(Crash, true); SendT = 0; Next(TEXT("back in the car, wanted again")); return; }
	if (I == 3) { if (H && N && Jail < 0) { H->GetCharacterMovement()->MaxWalkSpeed = 520; H->AddMovementInput((H->GetActorLocation() - N->P->GetActorLocation()).GetSafeNormal2D()); } Pic(1.5f, TEXT("cop_c1")); Pic(4, TEXT("cop_c2")); Pic(8, TEXT("cop_c3")); if (Jail >= 0) { PC->Shot(TEXT("cop_c4")); Next(TEXT("caught running")); } else if (!Wanted) Next(TEXT("got away")); else if (T > 110) Next(TEXT("neither")); return; }
	if (I == 4) { if (Jail >= 0 || T < 12) return; if (!PC->InCar()) PC->EnterExit(); if (!PC->InCar()) return; Report(Person, true); SendT = 0; Next(TEXT("in the car")); return; }
	if (I == 5) { if (ADkCar* C = PC->InCar()) C->Drive(0, 0, 0, true), C->Look(T < .5f ? 200 * Dt : .001f, 0); Pic(1.2f, TEXT("cop_d1")); if (Jail >= 0) { if (Jail < 4.5f) { PC->Shot(TEXT("cop_d2")); Next(TEXT("pulled out")); } } else if (T > 80) Next(TEXT("NOT arrested")); return; }
	if (I == 6 && T > 2) FPlatformMisc::RequestExit(false);
}
