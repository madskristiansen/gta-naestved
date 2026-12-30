#include "DkLife.h"
#include "DkDent.h"
#include "DkNet.h"
#include "DkGirl.h"
#include "DkGeo.h"
#include "DkShip.h"
#include "DkTrain.h"
#include "DkGame.h"
#include "DkMesh.h"
#include "DkSound.h"
#include "DkPawns.h"
#include "DkPeople.h"
#include "DkWorld.h"
#include "Components/BoxComponent.h"
#include "Components/SphereComponent.h"
#include "Components/DecalComponent.h"
#include "Components/PointLightComponent.h"
#include "DkPolice.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"

template<class T> static T* Obj(const FString& P) { return LoadObject<T>(nullptr, *P); }
// ------------------------------------------------------------------ blood
ADkGore::ADkGore() { PrimaryActorTick.bCanEverTick = true; Balls = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Balls")); SetRootComponent(Balls); Balls->SetStaticMesh(Obj<UStaticMesh>(TEXT("/Engine/BasicShapes/Sphere.Sphere"))); Balls->SetMaterial(0, Obj<UMaterialInterface>(TEXT("/Game/Life/M_BloodDrop.M_BloodDrop"))); Balls->SetCollisionEnabled(ECollisionEnabled::NoCollision); Balls->SetCastShadow(false); }
ADkGore* ADkGore::Get(const UObject* C) { for (TActorIterator<ADkGore> I(C->GetWorld()); I; ++I) return *I; return nullptr; }
void ADkGore::Keep(UDecalComponent* D) { Decals.Add(D); if (Decals.Num() > 320) { if (IsValid(Decals[0])) Decals[0]->DestroyComponent(); Decals.RemoveAt(0); } }
void ADkGore::Mark(const FVector& P, const FVector& Down, const FVector& Along, float Size, bool bLong)
{
	if (!Splat.Num()) { UMaterialInterface* M = Obj<UMaterialInterface>(TEXT("/Game/Life/M_BloodDecal.M_BloodDecal")); for (int32 i = 0; i < 8; i++) { UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(M, this); D->SetTextureParameterValue(TEXT("Splat"), Obj<UTexture2D>(FString::Printf(TEXT("/Game/Life/T_Blood%d.T_Blood%d"), i, i))); Splat.Add(D); } }
	UDecalComponent* D = NewObject<UDecalComponent>(this); D->SetDecalMaterial(Splat[bLong ? FMath::RandRange(5, 7) : FMath::RandRange(0, 4)]); D->DecalSize = FVector(14, Size, Size); D->SetFadeScreenSize(.002f); D->SetWorldTransform(FTransform(FRotationMatrix::MakeFromXZ(Down, bLong ? Along : FMath::VRand()).ToQuat(), P)); D->RegisterComponent(); Keep(D);
}
void ADkGore::Burst(const FVector& P, const FVector& V, float A, USceneComponent* Car, const FVector& Half)
{
	const FVector d = V.GetSafeNormal2D(); const float v = V.Size(); const int32 n = 30 + int32(170 * A); for (int32 i = 0; i < n && Drops.Num() < 900; i++) { FDrop q; q.P = P + FMath::VRand() * 18; q.V = V * FMath::FRandRange(.15f, 1.15f) + FMath::VRand() * FMath::FRandRange(60.f, 200 + v * .3f) + FVector(0, 0, FMath::FRandRange(50.f, 180 + v * .25f)); q.R = .5f + 2.4f * FMath::Pow(FMath::FRand(), 3.f); Drops.Add(q); }
	const ADkWorld* W = ADkWorld::Get(this); FHitResult H; FCollisionObjectQueryParams St(ECC_WorldStatic); for (int32 i = 0; i < 2 + int32(5 * A); i++) { const FVector q = P + d * (i * (60 + 160 * A)) + FMath::VRand() * 40; if (GetWorld()->LineTraceSingleByObjectType(H, q + FVector(0, 0, 40), q - FVector(0, 0, 320), St)) Mark(H.ImpactPoint, -H.ImpactNormal, d, FMath::FRandRange(35.f, 70 + 90 * A), i > 0); }
	if (Car) for (int32 i = 0; i < 2 + int32(6 * A); i++) { if (!Splat.Num()) break; UDecalComponent* D = NewObject<UDecalComponent>(this); D->SetDecalMaterial(Splat[FMath::RandRange(0, 7)]); const bool top = i % 2 != 0; D->DecalSize = FVector(top ? 45 : 60, FMath::FRandRange(18.f, 40 + 30 * A), FMath::FRandRange(18.f, 40 + 30 * A)); D->SetupAttachment(Car); D->SetRelativeLocationAndRotation(top ? FVector(Half.X * FMath::FRandRange(.35f, .8f), FMath::FRandRange(-.6f, .6f) * Half.Y, 95) : FVector(Half.X * .95f, FMath::FRandRange(-.75f, .75f) * Half.Y, FMath::FRandRange(40.f, 75.f)), top ? FRotator(-90, FMath::FRandRange(0.f, 360.f), 0) : FRotator(0, 180, FMath::FRandRange(0.f, 360.f))); D->RegisterComponent(); Keep(D); }
}
void ADkGore::Tick(float Dt)
{
	Super::Tick(Dt); if (!Drops.Num()) { if (Balls->GetInstanceCount()) Balls->ClearInstances(); return; } Dt = FMath::Min(Dt, .05f); TArray<FTransform> X; X.Reserve(Drops.Num()); FHitResult H; const FCollisionObjectQueryParams St(ECC_WorldStatic);
	for (int32 i = Drops.Num(); i--;) { FDrop& q = Drops[i]; q.V.Z -= 981 * Dt; const FVector to = q.P + q.V * Dt; q.Age += Dt; if (GetWorld()->LineTraceSingleByObjectType(H, q.P, to, St)) { if (q.R > .9f || FMath::FRand() < .3f) Mark(H.ImpactPoint, -H.ImpactNormal, q.V.GetSafeNormal(), q.R * FMath::FRandRange(4.f, 11.f), false); Drops.RemoveAtSwap(i); continue; } q.P = to; if (q.Age > 5) { Drops.RemoveAtSwap(i); continue; } X.Add(FTransform(FRotationMatrix::MakeFromX(q.V).ToQuat(), q.P, FVector(1 + q.V.Size() * .0012f, 1, 1) * q.R / 50)); }
	Balls->ClearInstances(); if (X.Num()) Balls->AddInstances(X, false, true);
}

// ------------------------------------------------------------------ traffic
ADkRoadCar::ADkRoadCar() { PrimaryActorTick.bCanEverTick = true; Dents = CreateDefaultSubobject<UDkDents>(TEXT("Dents")); Box = CreateDefaultSubobject<UBoxComponent>(TEXT("Box")); SetRootComponent(Box); Box->SetCollisionProfileName(TEXT("BlockAllDynamic")); Box->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore); Box->SetCanEverAffectNavigation(false); }
void ADkRoadCar::NotifyHit(UPrimitiveComponent* My, AActor* Other, UPrimitiveComponent* OtherC, bool bSelf, FVector P, FVector N, FVector Imp, const FHitResult& H) { Super::NotifyHit(My, Other, OtherC, bSelf, P, N, Imp, H); if (bLoose) Dents->Feel(P, N, float(Imp.Size()) / FMath::Max(1.f, Mass)); }
void ADkRoadCar::Build(int32 K, const FLinearColor& C)
{
	Kind = K; Colour = C; const FDkModel& k = FDkModel::Get(K); Half = k.HalfL; Wide = k.HalfW; const float lo = 26; Mid = (k.High + lo) / 2; Mass = k.Mass; Box->SetBoxExtent(FVector(Half - 4, Wide - 2, (k.High - lo) / 2 - 2));
	auto Add = [&](const TCHAR* P, const FVector& O) { UStaticMeshComponent* M = NewObject<UStaticMeshComponent>(this); M->SetStaticMesh(Obj<UStaticMesh>(P)); M->SetCollisionEnabled(ECollisionEnabled::NoCollision); M->SetupAttachment(Box); M->SetRelativeLocation(O); M->RegisterComponent(); return M; }; const FVector o(0, 0, -Mid); Part.Add(Add(k.Body, o)); if (k.Glass) Part.Add(Add(k.Glass, o));
	const int32 slot = Part[0]->GetMaterialIndex(TEXT("Paint")); if (slot >= 0) if (UMaterialInterface* P = ADkCar::Paint(this, C, Part[0]->GetMaterial(slot))) Part[0]->SetMaterial(slot, P);
	Dents->Parts({ Part[0], Part.Num() > 1 ? Part[1].Get() : nullptr });
	for (int32 i = 0; i < 4; i++) { UStaticMeshComponent* M = Add(k.Wheel, o + FVector(i < 2 ? k.Front : k.Back, (i % 2 ? 1 : -1) * k.Track, k.R)); const float r = k.R / (k.WheelR > 0 ? k.WheelR : M->GetStaticMesh() ? M->GetStaticMesh()->GetBounds().BoxExtent.Z : 31); M->SetRelativeScale3D(FVector(r, k.WheelW, r)); M->SetRelativeRotation(FRotator(0, (i % 2 != 0) == (K != 2) ? 180 : 0, 0)); Wheel.Add(M); }
}
FTransform ADkRoadCar::Under() const { return FTransform(GetActorQuat(), GetActorLocation() - GetActorUpVector() * Mid); }
double DkStreetZ(const UObject* O, int32 Edge, double At, const FVector2D& P)
{ // the ground, or the deck of a bridge above it: which of the two follows from the height of the street's ends, looked at a little past them, as the ground is dug away under the end of a deck
	ADkWorld* W = ADkWorld::Get(O); double g = 0; W->Ground(P, g); const FDkEdge& E = W->Nav.Edges[Edge]; const int32 n = E.P.Num(); if (n < 2) return g;
	if (E.Deck.Num() > 1)
	{ // a long bridge says how high it is
		int32 k = 0; while (k + 2 < E.Deck.Num() && E.Deck[k + 1].X < At) k++; const FVector2f &a = E.Deck[k], &b = E.Deck[k + 1]; const double z = FMath::Lerp(a.Y, b.Y, FMath::Clamp((float(At) - a.X) / FMath::Max(.1f, b.X - a.X), 0.f, 1.f)) + .06; return z > g || E.bTunnel ? z : g;
	}
	auto End = [&](const FVector2D& e, const FVector2D& in) { const FVector2D d = (e - in).GetSafeNormal(); double z = -1e9, v; for (double s : { 0., 4., 8. }) if (W->Ground(e + d * s, v)) z = FMath::Max(z, v); return z; };
	static TMap<int32, FVector2D> Known; static TWeakObjectPtr<ADkWorld> Of; if (Of != W) { Of = W; Known.Reset(); } FVector2D& K = Known.FindOrAdd(Edge, FVector2D(-1e9)); if (K.X < -1e8) K.X = End(E.P[0], E.P[1]); if (K.Y < -1e8) K.Y = End(E.P[n - 1], E.P[n - 2]); // a long street may end in a tile that is not there yet, or no longer
	double a = K.X, b = K.Y; if (a < -1e8) a = b; if (b < -1e8) b = a; if (a < -1e8) return g; const double want = FMath::Lerp(a, b, FMath::Clamp(At / FMath::Max(E.Len, 1.f), 0., 1.)); if (want < g + 1.5) return g;
	const FVector q = DkGeo::ToWorld(P.X, P.Y, 0); FHitResult H; if (W->GetWorld()->LineTraceSingleByObjectType(H, FVector(q.X, q.Y, (want + 6) * 100), FVector(q.X, q.Y, g * 100 + 100), FCollisionObjectQueryParams(ECC_WorldStatic)) && H.ImpactNormal.Z > .8 && FMath::Abs(H.ImpactPoint.Z / 100 - want) < FMath::Abs(g - want)) return H.ImpactPoint.Z / 100; return g;
}
void ADkRoadCar::Setup(int32 K, uint32 Seed, int32 E, bool bF, float At)
{
	R.Initialize(Seed * 7919 + 3); static const FLinearColor Q[] = { { .02f, .02f, .022f }, { .42f, .43f, .45f }, { .75f, .75f, .74f }, { .12f, .125f, .135f }, { .35f, .01f, .012f }, { .01f, .035f, .16f }, { .2f, .21f, .22f }, { .7f, .7f, .68f }, { .03f, .09f, .06f }, { .16f, .13f, .1f } }; Build(K, Tint ? *Tint : White ? FLinearColor(.75f, .75f, .74f) : Q[K == 2 ? (R.RandRange(0, 2) ? 2 : 6) : R.RandRange(0, 9)]);
	Edge = E; bFwd = bF; S = At; bLeft = !bPolice && Half < 300 && R.FRand() < .22f; Side = SideTo(); Choose(); EN = Point(S, &Dir); Z = 0; Z = Road(EN);
	Z = DkStreetZ(this, E, bF ? S : ADkWorld::Get(this)->Nav.Edges[E].Len - S, EN); // begins in the middle of a bridge: on the deck, not under it
	V = ADkWorld::Get(this)->Nav.Edges[E].Speed / 3.6f * .7f; SetActorLocationAndRotation(DkGeo::ToWorld(EN.X, EN.Y, Z) + FVector(0, 0, Mid), FRotator(0, FMath::RadiansToDegrees(FMath::Atan2(-Dir.Y, Dir.X)), 0));
}
float ADkRoadCar::SideTo() const { const FDkEdge& E = ADkWorld::Get(this)->Nav.Edges[Edge]; return E.OneWay ? E.Right() * (bLeft && E.Fast() ? -1 : 1) : FMath::Clamp(E.Width / 4, 1.05f, 2.2f); }
FVector2D ADkRoadCar::On(int32 Ei, bool F, float s, FVector2D* D) const
{ // middle of the right-hand lane
	const FDkEdge& E = ADkWorld::Get(this)->Nav.Edges[Ei]; float a = FMath::Clamp(F ? s : E.Len - s, 0.f, E.Len); for (int32 i = 0; i + 1 < E.P.Num(); i++) { const FVector2D d = E.P[i + 1] - E.P[i]; const float l = d.Size(); if (a > l && i + 2 < E.P.Num()) { a -= l; continue; } const FVector2D u = (l > .01f ? d / l : FVector2D(1, 0)) * (F ? 1 : -1); if (D) *D = u; const float o = (E.OneWay ? Side : FMath::Clamp(E.Width / 4, 1.05f, 2.2f)) + Aside; return E.P[i] + d.GetSafeNormal() * FMath::Min(a, l) + FVector2D(u.Y, -u.X) * o; } return E.P[0];
}
FVector2D ADkRoadCar::Point(float s, FVector2D* D) const { const float L = ADkWorld::Get(this)->Nav.Edges[Edge].Len; return s <= L || Next < 0 ? On(Edge, bFwd, s, D) : On(Next, bNextF, s - L, D); }
void ADkRoadCar::Choose()
{
	const FDkNav& N = ADkWorld::Get(this)->Nav; const FDkEdge& E = N.Edges[Edge]; const int32 n = bFwd ? E.B : E.A;
	if (bChase || bWork)
	{ // the shortest way to the one we are after, turning round if need be
		if ((Next = N.Toward(n, Edge, Goal)) >= 0) { bNextF = N.Edges[Next].A == n; return; }
	}
	FVector2D d; On(Edge, bFwd, E.Len, &d); float sum = 0; TArray<TPair<int32, float>> C; for (int32 e : N.Out[n]) { const FDkEdge& Q = N.Edges[e]; if (e == Edge || Q.Cls == TEXT("track") || Q.Cls == TEXT("service") && E.Cls != TEXT("service")) continue; FVector2D q; On(e, Q.A == n, 0, &q); const float c = float(d | q); if (c < -.75f) continue; const float w = (Q.Speed / 50.f) * (Kind == 3 && Q.Width < 5.5f ? .05f : 1) * (c > .8f ? 2.2f : 1) * (Q.Len < 3 ? .6f : 1); C.Add({ e, w }); sum += w; }
	Next = -1; float r = R.FRand() * sum; for (const auto& c : C) if ((r -= c.Value) <= 0) { Next = c.Key; break; } if (Next < 0 && C.Num()) Next = C.Last().Key; if (Next >= 0) bNextF = N.Edges[Next].A == n;
}
double ADkRoadCar::Road(const FVector2D& P) const
{ // the ground, or the deck of a bridge at about the present height
	double g = Z; ADkWorld::Get(this)->Ground(P, g); FHitResult H; if (Z != 0 && FMath::Abs(Z - g) > .8 || Z != 0) { const FVector q = DkGeo::ToWorld(P.X, P.Y, Z); if (GetWorld()->LineTraceSingleByObjectType(H, q + FVector(0, 0, 130), q - FVector(0, 0, 200), FCollisionObjectQueryParams(ECC_WorldStatic)) && H.ImpactNormal.Z > .8 && (H.ImpactPoint.Z / 100 > g + 1.2 || FMath::Abs(H.ImpactPoint.Z / 100 - g) < .4 || FMath::Abs(H.ImpactPoint.Z / 100 - Z) < .3 /* where a deck meets the ground */)) return H.ImpactPoint.Z / 100; /* the paving lies a little over the bare ground */ } return g;
}
void ADkRoadCar::Loosen() { if (bLoose) return; if (Engine) Engine->Stop(); if (Siren) { Siren->Stop(); Siren->DestroyComponent(); Siren = nullptr; } bLoose = true; Old = 0; const FDkModel& k = FDkModel::Get(Kind); TArray<USphereComponent*> Feet; /* it stands on its wheels, not on its belly */ for (int32 i = 0; i < 4; i++) { USphereComponent* Ft = NewObject<USphereComponent>(this); Ft->InitSphereRadius(k.R); Ft->SetupAttachment(Box); Ft->SetRelativeLocation(FVector(i < 2 ? k.Front : k.Back, (i % 2 ? 1 : -1) * (k.Track - 4), k.R - Mid)); Ft->SetCollisionEnabled(Box->GetCollisionEnabled()); Ft->SetCollisionObjectType(Box->GetCollisionObjectType()); Ft->SetCollisionResponseToChannels(Box->GetCollisionResponseToChannels()); Ft->RegisterComponent(); Feet.Add(Ft); } Box->SetNotifyRigidBodyCollision(true); Box->SetSimulatePhysics(true); for (USphereComponent* Ft : Feet) Ft->WeldTo(Box); Box->SetMassOverrideInKg(NAME_None, Mass, true); Box->SetCenterOfMass(FVector(0, 0, -Mid * .35f)); Box->SetPhysicsLinearVelocity(GetActorForwardVector() * V * 100); Box->SetLinearDamping(.05f); Box->SetAngularDamping(.4f); Box->BodyInstance.SetMaxDepenetrationVelocity(400); }
void ADkRoadCar::Hunt(const FVector2D& G) { Goal = G; if (bChase) return; bChase = true; Think = 1.5f; if (Edge >= 0 && !bLoose) Choose(); }
void ADkRoadCar::FreeRun(bool b)
{
	if (b == bFree || bLoose || Edge < 0) return; bFree = b; Block = 0; if (b) return; const FDkNav& N = ADkWorld::Get(this)->Nav; FVector2D s; const int32 e = N.Nearest(EN, Dir, 80, true, false, &s, nullptr, FString(), 1); if (e < 0) { bGone = true; return; } // back into the lane
	const FDkEdge& E = N.Edges[e]; float at = 0, l = 0; double m = 1e18; FVector2D u(1, 0); for (int32 k = 0; k + 1 < E.P.Num(); k++) { const double d = FMath::PointDistToSegment(FVector(s, 0), FVector(E.P[k], 0), FVector(E.P[k + 1], 0)); if (d < m) { m = d; at = l + (s - E.P[k]).Size(); u = (E.P[k + 1] - E.P[k]).GetSafeNormal(); } l += (E.P[k + 1] - E.P[k]).Size(); } Edge = e; bFwd = E.OneWay ? E.OneWay > 0 : (u | Dir) >= 0; S = bFwd ? at : E.Len - at; Choose();
}
void ADkRoadCar::Tick(float Dt)
{
	Super::Tick(Dt); Dt = FMath::Min(Dt, .1f); if (Edge < 0 && !bLoose) return; if (bLoose) { Old += Dt; const float v = Box->GetPhysicsLinearVelocity() | GetActorForwardVector(); if (v > 100 && GetActorUpVector().Z > .7f) Box->AddForce(-Box->GetPhysicsLinearVelocity().GetSafeNormal2D() * Mass * 250); EN = DkGeo::ToEN(GetActorLocation()); return; }
	ADkWorld* W = ADkWorld::Get(this); const FDkNav& N = W->Nav; const FDkEdge& E = N.Edges[Edge]; Pass -= Dt; float want = E.Speed / 3.6f * (.86f + .12f * ((GetUniqueID() % 7) / 6.f)) * (bLeft && E.Fast() ? 1.1f : 1); if (bPolice && !bChase) bLeft = false; Side = FMath::FInterpConstantTo(Side, SideTo(), Dt, FMath::Clamp(V * .08f, .05f, 1.2f)); if (Kind == 3) want = FMath::Min(want, 22.f); if (bChase) { want = FMath::Min(44.f, FMath::Max(17.f, E.Speed / 3.6f * 1.75f)); if ((Think -= Dt) < 0) { Think = 1.5f; if (!bFree && S < E.Len - 8) Choose(); } } if (bYield && !bPolice) want = FMath::Min(want, 3.f); if (Pass <= 0) bAround = false; Aside = FMath::FInterpTo(Aside, bAround ? -2.9f : bChase ? -.9f : (bYield && Ahead > 25 || bWork && FVector2D::Distance(EN, Goal) < 40) && !bPolice ? FMath::Clamp(E.Width / 4, .5f, 1.2f) : 0, Dt, bAround ? 6.f : 1.6f); if (bAround) want = FMath::Min(want, 4.f); auto Turn = [&](float cosA, float dist) { const float a = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(cosA, -1.f, 1.f))); if (a > 14) { const float vt = FMath::Max(4.2f, 15 * (1 - a / 95)); want = FMath::Min(want, FMath::Sqrt(vt * vt * (bChase ? 1.5f : 1) + 2 * (bChase ? 5.f : 2.2f) * FMath::Max(0.f, dist))); } };
	FVector2D d0, d1; const float left = E.Len - S; Point(S, &d0); for (float q : { 6.f, 14.f, 28.f, 45.f }) { Point(S + q, &d1); Turn(float(d0 | d1), q - 5); } if (Next < 0) want = FMath::Min(want, FMath::Sqrt(FMath::Max(0.f, 2 * 2.5f * (left - 2)))); if (Pass <= 0 && Ahead < 200) { const float gp = Ahead - 2.2f - FMath::Min(V, AheadV) * .7f; /* 0.7 s behind the one in front */ want = FMath::Min(want, FMath::Sqrt(AheadV * AheadV + 2 * 3.2f * FMath::Max(0.f, gp)) * (Ahead < 2 ? 0 : gp < 0 ? .9f : 1)); } if (bWork) { const float g = float(FVector2D::Distance(EN, Goal)); if (g < 7.5f) bThere = true; want = bThere ? 0 : FMath::Min(want, FMath::Sqrt(2 * 1.8f * FMath::Max(.6f, g - 7))); } if (bFree)
	{ // straight for the other one, stopping a car's length away
		const FVector2D t = Goal - EN; const double d = t.Size(), x = t | Dir; want = FMath::Clamp(float(GoalV | t.GetSafeNormal()) + float(d - 8.5) * .8f, 0.f, 36.f); if (d < 13 && x < d * .5) want = 0; if (Ahead < 200) want = FMath::Min(want, FMath::Sqrt(AheadV * AheadV + 10 * FMath::Max(0.f, Ahead - 1.8f))); FHitResult H; FCollisionQueryParams Q; Q.AddIgnoredActor(this); const FVector a = GetActorLocation(), f = GetActorForwardVector() * (Half + 120 + V * 45); if (GetWorld()->SweepSingleByObjectType(H, a, a + f, FQuat::Identity, FCollisionObjectQueryParams(ECC_WorldStatic), FCollisionShape::MakeSphere(35), Q) && H.ImpactNormal.Z < .6f) { want = 0; Block += Dt; } else Block = 0;
	}
	if (bOut) { want = 0; Wait = 0; }
	Jam = V < .3f && bNose && !bFree ? Jam + Dt : 0; if (Back > 0) { Back -= Dt; want = V = 0; EN -= Dir * 1.5 * Dt; S = FMath::Max(.1f, S - 1.5f * Dt); }
	V = want > V ? FMath::Min(want, V + (bChase ? 4.2f : 1.9f) * Dt) : FMath::Max(want, V - 9.f * Dt); Wait = V < .3f && !bHold ? Wait + Dt : 0; if (Wait > 9) { bAround = bRound; Pass = bAround ? 5 : 3; Wait = 0; if (bAround) UE_LOG(LogTemp, Display, TEXT("DK traffic: %s goes round a standing car"), FDkModel::Get(Kind).Name); } if (Next < 0 && left < 3 && !bFree) bGone = true;
	if (bChase) { static const bool bT = FParse::Param(FCommandLine::Get(), TEXT("DkPolice")); if (bT && (Old += Dt) > 1) { Old = 0; float sec = -1; N.Toward(bFwd ? E.B : E.A, Edge, Goal, &sec); UE_LOG(LogTemp, Display, TEXT("DK hunt: %.0f,%.0f heading %.2f,%.2f to go %.0f m, %s edge %d at %.0f of %.0f, off lane %.1f m, next %d %s, then %.0f s, v %.0f want %.0f ahead %.0f"), EN.X, EN.Y, Dir.X, Dir.Y, FVector2D::Distance(EN, Goal), *E.Name, Edge, S, E.Len, FVector2D::Distance(EN, Point(S)), Next, Next >= 0 ? *N.Edges[Next].Name : TEXT("-"), sec, V * 3.6f, want * 3.6f, Ahead); } }
	const FVector2D to = ((bFree ? Goal : Point(S + 4.5f + V * .35f)) - EN).GetSafeNormal(); const double cr = Dir.X * to.Y - Dir.Y * to.X, ang = FMath::Atan2(cr, Dir | to), mx = V / (Kind == 3 ? 8.5 : 4.6) * Dt, st = FMath::Clamp(ang * FMath::Min(1.f, 6 * Dt * FMath::Max(1.f, V * .2f)), -mx, mx); Dir = Dir.GetRotated(FMath::RadiansToDegrees(st)).GetSafeNormal(); EN += Dir * V * Dt; if (!bFree) S += V * Dt * FMath::Max(.3f, float(Dir | d0)); if (S > E.Len && !bFree) { if (Next < 0) { bGone = true; return; } S -= E.Len; Edge = Next; bFwd = bNextF; Choose(); }
	const float hb = Half * .0055f; double zf = Road(EN + Dir * hb), zb = Road(EN - Dir * hb); if (!bFree && Z != 0) for (double* z : { &zf, &zb }) if (*z < Z - 1.2) *z = DkStreetZ(this, Edge, bFwd ? S : W->Nav.Edges[Edge].Len - S, z == &zf ? EN + Dir * hb : EN - Dir * hb); /* a joint in a deck is no reason to fall through it */ if (FMath::Abs(zf - zb) > 1.5) zf = zb = FMath::Max(zf, zb); Z = (zf + zb) / 2; const float yaw = FMath::RadiansToDegrees(FMath::Atan2(-Dir.Y, Dir.X)), pit = FMath::RadiansToDegrees(FMath::Atan2(zf - zb, 2 * hb)); const FQuat q = FQuat::Slerp(GetActorQuat(), FRotator(pit, yaw, 0).Quaternion(), FMath::Min(1.f, Dt * 12)); FVector L = DkGeo::ToWorld(EN.X, EN.Y, Z) + FVector(0, 0, Mid);
	if (FMath::Abs(L.Z - GetActorLocation().Z) > 150) { const FDkEdge& G = W->Nav.Edges[Edge]; double g = 0; W->Ground(EN, g); const float at = bFwd ? S : G.Len - S; UE_LOG(LogTemp, Display, TEXT("DK traffic: %s at %.0f,%.0f goes from %.1f to %.1f m, ground %.1f, road %.1f/%.1f, street %.1f/%.1f, edge %d %s %s at %.0f of %.0f, bridge %d, %d deck points, ready %d"), FDkModel::Get(Kind).Name, EN.X, EN.Y, (GetActorLocation().Z - Mid) / 100, Z, g, Road(EN + Dir * hb), Road(EN - Dir * hb), zf, zb, Edge, *G.Cls, *G.Name, at, G.Len, 0, G.Deck.Num(), W->Ready(EN)); }
	L.Z = FMath::Lerp(GetActorLocation().Z, L.Z, FMath::Min(1.f, Dt * 12)); SetActorLocationAndRotation(L, q);
	{ // heard when it is near
		const double far = FVector::Dist(GetActorLocation(), W->View); if (!Engine && far < 7000) { Engine = NewObject<UDkEngineSound>(this); Engine->Pitch = Kind == 3 ? .62f : Kind == 2 ? .85f : 1 + (GetUniqueID() % 5) * .06f; Engine->SetVolumeMultiplier(.55f); Engine->SetupAttachment(Box); Engine->RegisterComponent(); Engine->Start(); } else if (Engine && far > 9000) { Engine->Stop(); Engine->DestroyComponent(); Engine = nullptr; }
		if (Engine) { const float g = V < 5 ? 1 : V < 9 ? 2 : V < 14 ? 3 : V < 20 ? 4 : 5; static const float M[] = { 0, 520, 300, 195, 140, 105 }; Engine->Feed(FMath::Max(820.f, V * M[int32(g)]), want > V ? .6f : .1f, V * 3.6f, 0, false); }
	}
	Roll = FMath::Fmod(Roll - FMath::RadiansToDegrees(V * 100 / FDkModel::Get(Kind).R) * Dt, 360.f); const float steer = FMath::Clamp(float(-FMath::RadiansToDegrees(ang)) * .8f, -32.f, 32.f); for (int32 i = 0; i < 4; i++) Wheel[i]->SetRelativeRotation(FQuat(FRotator(0, i < 2 ? steer : 0, 0)) * FQuat(FRotator(Roll, 0, 0)) * FQuat(FRotator(0, (i % 2 != 0) == (Kind != 2) ? 180 : 0, 0)));
}
static bool Overlap(const FVector2D& a, const FVector2D& ax, float al, float aw, const FVector2D& b, const FVector2D& bx, float bl, float bw)
{ const FVector2D d = b - a, ay(-ax.Y, ax.X), by(-bx.Y, bx.X); for (const FVector2D& n : { ax, ay, bx, by }) if (FMath::Abs(d | n) > al * FMath::Abs(ax | n) + aw * FMath::Abs(ay | n) + bl * FMath::Abs(bx | n) + bw * FMath::Abs(by | n)) return false; return true; }
ADkRoadCar* ADkTraffic::Near(const AActor* P) const
{ // one that stands still, within reach of its sides
	ADkRoadCar* B = nullptr; double b = 220; for (ADkRoadCar* A : Cars) if (IsValid(A) && A->GetActorUpVector().Z > .6 && (A->bLoose ? A->GetVelocity().Size() < 250 : A->V < 2.5f)) { const FVector l = A->GetActorTransform().InverseTransformPosition(P->GetActorLocation()); const double d = FVector2D(FMath::Max(0., FMath::Abs(l.X) - A->Half), FMath::Max(0., FMath::Abs(l.Y) - A->Wide)).Size(); if (FMath::Abs(l.Z) < 300 && d < b) { b = d; B = A; } } return B;
}
void ADkTraffic::Park(int32 K, const FLinearColor& C, const FTransform& Ground)
{ ADkRoadCar* A = GetWorld()->SpawnActor<ADkRoadCar>(); A->Build(K, C); A->SetActorLocationAndRotation(Ground.GetLocation() + Ground.GetUnitAxis(EAxis::Z) * (A->Mid + 3), Ground.GetRotation()); A->EN = DkGeo::ToEN(A->GetActorLocation()); A->Loosen(); Cars.Add(A); }
bool ADkRoadCar::Meets(const FVector2D& C, const FVector2D& F, float L, float B) const
{ // the way it is going to drive while it could still stop, against a car that is there now; what it touches already does not count
	if (Overlap(C, F, L, B, EN, Dir, Half / 100, Wide / 100)) return (C - EN | Dir) > 0; for (float q = .7f; q < 2 + V * .3f + V * V / 9; q += .7f) { FVector2D d; const FVector2D p = Point(S + q, &d); if (Overlap(C, F, L, B, p, (d + Dir * .5f).GetSafeNormal(), Half / 100, Wide / 100)) return true; } return false;
}
void ADkTraffic::Tick(float Dt)
{
	Super::Tick(Dt); ADkWorld* W = ADkWorld::Get(this); const APlayerController* PC = GetWorld()->GetFirstPlayerController(); const APawn* Me = PC ? PC->GetPawn() : nullptr; if (!W || !Me) return; const FVector L = Me->GetActorLocation(); const FVector2D C = DkGeo::ToEN(L), F(Me->GetActorForwardVector().X, -Me->GetActorForwardVector().Y), Vm(Me->GetVelocity().X / 100, -Me->GetVelocity().Y / 100); const ADkCar* Car = Cast<ADkCar>(Me);
	TArray<FThing>& Th = Things; Th.Reset(); for (TActorIterator<ADkCar> I(GetWorld()); I; ++I) Th.Add({ DkGeo::ToEN(I->GetActorLocation()), FVector2D(I->GetVelocity().X, -I->GetVelocity().Y) / 100, I->Spec().HalfL / 100, *I, I->GetActorLocation().Z }); if (!Car && L.Z < 250000) Th.Add({ C, Vm, .5f, Me, L.Z }); for (TActorIterator<ADkGirl> I(GetWorld()); I; ++I) if (!I->IsHidden() && !I->bSeat) Th.Add({ DkGeo::ToEN(I->GetActorLocation()), FVector2D::ZeroVector, .5f, *I }); if (ADkPeople* P = ADkPeople::Get(this)) for (const auto& q : P->Walkers()) Th.Add({ DkGeo::ToEN(q.Key), FVector2D(q.Value.X, -q.Value.Y) / 100, .4f, nullptr, q.Key.Z }); for (ADkRoadCar* A : Cars) if (IsValid(A)) Th.Add({ A->EN, A->bLoose ? FVector2D(A->GetVelocity().X, -A->GetVelocity().Y) / 100 : A->Dir * A->V, A->Half / 100, A, A->GetActorLocation().Z });
	for (TActorIterator<ADkGuest> I(GetWorld()); I; ++I) if (I->bAny && !I->IsHidden()) { const FDkState& q = I->S; Th.Add({ DkGeo::ToEN(FVector(q.Car[0], q.Car[1], 0)), FVector2D(q.CarV[0], -q.CarV[1]) / 100, FDkModel::Get(q.Model).HalfL / 100, *I }); if (!q.Kind) Th.Add({ DkGeo::ToEN(FVector(q.P[0], q.P[1], 0)), FVector2D::ZeroVector, .5f, *I }); } // other players
	if (const ADkTrains* Tr = ADkTrains::Get(this)) for (const auto& q : Tr->Shut) for (float o : { -1.6f, 1.6f }) Th.Add({ q.P + FVector2D(-q.D.Y, q.D.X) * o, FVector2D::ZeroVector, q.Half, nullptr }); // closed barriers
	const ADkShips* Sh = ADkShips::Get(this); if (Sh) for (const FVector2D& q : Sh->Shut) Th.Add({ q, FVector2D::ZeroVector, 2.05f, nullptr });
	for (int32 i = Cars.Num(); i--;)
	{
		ADkRoadCar* A = Cars[i]; if (!IsValid(A)) { Cars.RemoveAt(i); continue; } const double far = FVector2D::Distance(A->EN, C); if (far > 430 || A->bGone && far > 60 || A->bPolice && !A->bChase && A->Edge >= 0 && far > 360 || A->bLoose && (far > 260 || A->Old > 40 && far > 90)) { A->Destroy(); Cars.RemoveAt(i); continue; } if (A->bLoose) continue; if (Sh && Sh->Open(A->EN) && Sh->Up(A->EN, A->GetActorLocation().Z)) { A->Loosen(); continue; } /* it did not get off the bridge in time */
		if (Car) { const float v = Car->GetVelocity().Size() / 100; if (far < 14 + v * .1f && FMath::Abs(L.Z - A->GetActorLocation().Z) < 350 && Overlap(C, F, Car->Spec().HalfL / 100 + .15f + v * Dt * 1.6f, Car->Spec().HalfW / 100 + .06f, A->EN, A->Dir, A->Half / 100 + .08f, A->Wide / 100 + .05f) && !(A->bPolice && A->Edge >= 0 && v < 4.5f) && !(A->Edge >= 0 && !A->bFree && !A->bLoose && v < 1.7f && A->V < 1.5f) /* a touch: it backs away */) { A->Loosen(); Hits++; HitV = v; UE_LOG(LogTemp, Display, TEXT("DK traffic: hit a %s at %.0f km/h, it went %.1f m/s, %.1f m ahead of us and %.1f to the side, room %.1f, hold %d, free %d"), FDkModel::Get(A->Kind).Name, v * 3.6, A->V, (A->EN - C) | F, (A->EN - C) ^ F, A->Ahead, A->bHold, A->bFree); continue; } }
		A->Ahead = 1e4f; A->bHold = A->bRound = A->bNose = false; const FThing* Mine = nullptr; const FVector2D n(-A->Dir.Y, A->Dir.X); for (const FThing& t : Th) if (t.A != A && t.Level(A->GetActorLocation().Z)) { const FVector2D d = t.P - A->EN; const double x = d | A->Dir, y = FMath::Abs(d | n); if (x < .5 || x > 12 + A->V * 2.6 || y > A->Wide / 100 + (t.R < 1 ? .5 : .85) + FMath::Max(0.f, A->Aside) + x * .015) continue; const float gap = float(x - A->Half / 100 - t.R); if (!t.A && t.R > 2) { if (gap < -1) continue; /* already on the crossing: get off it */ if (gap < 12) A->bHold = true; } if (t.A && (t.A->IsA<ADkCar>() || t.A->IsA<ADkGuest>()) && t.R > 1 && gap < 9 && t.V.Size() < .5) Mine = &t; if (const ADkRoadCar* o = Cast<ADkRoadCar>(t.A); o && o->bHold && gap < 9) A->bHold = true; if (gap < A->Ahead) { A->Ahead = FMath::Max(0.f, gap); A->AheadV = FMath::Max(0.f, float(t.V | A->Dir)); } }
		if (!A->bFree && A->Edge >= 0 && A->Next >= 0 && !A->bChase && A->Pass <= 0) if (const FDkEdge &e0 = W->Nav.Edges[A->Edge], &e1 = W->Nav.Edges[A->Next]; e1.bRoundabout && !e0.bRoundabout && e0.Len - A->S < 14 && e0.Len - A->S > 1)
		{ // who is in the roundabout goes first: they come from the left
			const FVector2D p = A->bFwd ? e0.P.Last() : e0.P[0]; for (const FThing& t : Th) if (t.A && t.A != A && t.R > 1 && t.Level(A->GetActorLocation().Z)) { const FVector2D d = t.P - A->EN, q = t.P - p; const double y = d | n, away = q.Size(); if (away > 17 || y < 1.2 || (t.V | A->Dir) < -3 && y < 5 /* coming out towards us, on its own side */) continue; if (t.V.Size() > .7 ? (t.V | q) < .2 * t.V.Size() * away : away < 6) { const float g = FMath::Max(0.f, float(e0.Len - A->S) - 2.f); if (g < A->Ahead) { A->Ahead = g; A->AheadV = 0; } } }
		}
		if (Car && !A->bFree && A->Edge >= 0 && (C - A->EN).SizeSquared() < 900 && FMath::Abs(L.Z - A->GetActorLocation().Z) < 350 && A->Meets(C, F, Car->Spec().HalfL / 100 + .3f, Car->Spec().HalfW / 100 + .15f)) { A->Ahead = A->AheadV = 0; A->bNose = true; if (!Mine) A->bHold = true; if (A->Jam > 6) { bool room = A->S > 5; for (const FThing& t : Th) if (t.A != A && t.Level(A->GetActorLocation().Z)) { const FVector2D d = t.P - A->EN; const double x = d | A->Dir; if (x < 0 && x > -A->Half / 100 - t.R - 5.5 && FMath::Abs(d | n) < A->Wide / 100 + t.R + .3) room = false; } A->Jam = 0; if (room) { A->Back = 3.4f; UE_LOG(LogTemp, Display, TEXT("DK traffic: %s backs out of our way"), FDkModel::Get(A->Kind).Name); } } } // a car that turns off looks along its new street, but its flank may still meet ours
		if (Mine)
		{ // a player's car stands in the way: never into it. Wait with it at a closed barrier or while somebody comes, otherwise go round
			A->Ahead = FMath::Max(0.f, A->Ahead - 2.5f); A->bRound = true; for (const FThing& t : Th) if (t.A != A && &t != Mine) { const FVector2D d = t.P - A->EN; const double x = d | A->Dir, y = d | n; if (x < -4 || x > 60) continue; if (!t.A && t.R > 2 && FMath::Abs(y) < 6) A->bHold = true; else if (y > 1.1 && y < 4.6 && (x < 18 || (t.V | A->Dir) < -1)) A->bHold = true; }
		}
	}
	if ((T -= Dt) > 0 || Cars.Num() >= Want || W->Busy() > 6 || L.Z > 250000) return; T = .15f; TArray<int32> E; W->Nav.EdgesNear(C, 330, E); if (!E.Num()) return;
	for (int32 k = 0; k < 8; k++)
	{
		const int32 e = E[FMath::RandRange(0, E.Num() - 1)]; const FDkEdge& G = W->Nav.Edges[e]; if (!G.bCar || G.Name.IsEmpty() || G.Len < 12 || G.P.Num() < 2 || G.bRoundabout || G.Cls == TEXT("track") || G.Cls == TEXT("service") || G.Speed <= 30 && FMath::FRand() < .7f || G.Speed < 60 && G.Cls == TEXT("residential") && FMath::FRand() < .5f) continue; const float c = G.Along(C), at = FMath::FRandRange(FMath::Clamp(c - 330, 4.f, G.Len - 4), FMath::Clamp(c + 330, 4.f, G.Len - 4)); const bool f = G.OneWay > 0 ? true : G.OneWay < 0 ? false : FMath::RandBool(); const float s = f ? at : G.Len - at; const FVector2D p = G.Spot(at); const double d = FVector2D::Distance(p, C); if (d < 130 || d > 330 || !W->Ready(p) || Sh && Sh->Closed(p, 15)) continue; bool clear = true; for (const FThing& t : Th) if (FVector2D::Distance(t.P, p) < 22) clear = false; if (!clear) continue;
		const float r = FMath::FRand(); static const struct { int32 K; float To; } Mix[] = { { 0, .15f }, { 7, .27f }, { 1, .41f }, { 13, .52f }, { 14, .62f }, { 8, .69f }, { 2, .78f }, { 10, .83f }, { 3, .87f }, { 11, .90f }, { 9, .93f }, { 6, .955f }, { 12, .97f }, { 4, .985f }, { 5, .993f }, { 15, 1.01f } }; int32 K = 0; for (const auto& q : Mix) if (r < q.To) { K = q.K; break; } if (K == 3 && G.Width < 6) K = 0; ADkRoadCar* A = GetWorld()->SpawnActor<ADkRoadCar>(); A->Setup(K, Seed++, e, f, s); Cars.Add(A); if (const double q = FVector2D::Distance(A->EN, C); q < 120) UE_LOG(LogTemp, Warning, TEXT("DK traffic: a car was put %.0f m from us"), q); if (Cars.Num() == Want) UE_LOG(LogTemp, Display, TEXT("DK traffic: %d cars on the road"), Want); return;
	}
}

// ------------------------------------------------------------------ the transmitter mast
void ADkMast::B(FColor C, const FVector& A, const FVector& Z, float Th)
{ auto* F = Bits.Find(C.DWColor()); UInstancedStaticMeshComponent* I = F ? F->Get() : nullptr; if (!I) { I = NewObject<UInstancedStaticMeshComponent>(this); I->SetStaticMesh(ADkWorld::Get(this)->BoxMesh(FVector(100), EDkMat::Trim, C)); I->SetCollisionEnabled(ECollisionEnabled::NoCollision); I->SetupAttachment(RootComponent); I->SetCullDistance(0); I->RegisterComponent(); Bits.Add(C.DWColor(), I); } const FVector d = Z - A; I->AddInstance(FTransform(FRotationMatrix::MakeFromX(d).ToQuat(), (A + Z) / 2, FVector(d.Size(), Th, Th) / 100)); }
void ADkMast::Solid(const FVector& M, const FVector& Hf) { UBoxComponent* Q = NewObject<UBoxComponent>(this); Q->SetBoxExtent(Hf); Q->SetCollisionProfileName(TEXT("BlockAll")); Q->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore); Q->SetupAttachment(RootComponent); Q->SetRelativeLocation(M); Q->RegisterComponent(); }
void ADkMast::BeginPlay()
{
	Super::BeginPlay(); SetRootComponent(NewObject<USceneComponent>(this, TEXT("Root"))); RootComponent->RegisterComponent(); TSharedPtr<FJsonObject> J; const TArray<TSharedPtr<FJsonValue>>* A = nullptr; if (!DkGeo::LoadGzJson(DkGeo::RegionDir() / TEXT("sites.json.gz"), J) ) return;
	if (J->TryGetArrayField(TEXT("marks"), A)) for (const auto& v : *A)
	{ // buildings with a shape of their own
		const auto& m = v->AsArray(); const FString n = m[0]->AsString(); UStaticMesh* S = Obj<UStaticMesh>(TEXT("/Game/Craft/Import/craft/StaticMeshes/DK_") + n + TEXT(".DK_") + n); if (!S) continue; UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this); C->SetStaticMesh(S); C->SetUsingAbsoluteLocation(true); C->SetUsingAbsoluteRotation(true); C->SetupAttachment(RootComponent); C->SetWorldLocationAndRotation(DkGeo::ToWorld(m[1]->AsNumber(), m[2]->AsNumber(), m[3]->AsNumber()), FRotator(0, m[4]->AsNumber(), 0)); C->SetCollisionProfileName(TEXT("BlockAll")); C->RegisterComponent(); UE_LOG(LogTemp, Display, TEXT("DK landmark %s"), *n);
	}
	const TArray<TSharedPtr<FJsonValue>>* Ld = nullptr; if (J->TryGetArrayField(TEXT("ladders"), Ld)) for (const auto& v : *Ld) { const auto& q = v->AsArray(); More.Add({ DkGeo::ToWorld(q[1]->AsNumber(), q[2]->AsNumber(), q[3]->AsNumber()), float(q[4]->AsNumber()), float(q[5]->AsNumber()) * 100, q[0]->AsString() }); }
	if (!J->TryGetArrayField(TEXT("masts"), A) || !A->Num()) return; const auto& a = (*A)[0]->AsArray(); Name = a[0]->AsString(); Tall = a[4]->AsNumber(); Base = DkGeo::ToWorld(a[1]->AsNumber(), a[2]->AsNumber(), a[3]->AsNumber()); SetActorLocation(Base);
	for (const FLadder& l : More) { const FRotator R(0, l.Yaw, 0); auto X = [&](float x, float y, float z) { return l.Foot - Base + R.RotateVector(FVector(x, y, z)); }; for (int32 s = -1; s <= 1; s += 2) B(FColor(150, 153, 156), X(-12, s * 22, 10), X(-12, s * 22, l.Top + 190), 4); for (float z = 30; z < l.Top + 185; z += 30) B(FColor(150, 153, 156), X(-12, -22, z), X(-12, 22, z), 2.4f); UE_LOG(LogTemp, Display, TEXT("DK ladder %s, %.0f m"), *l.Name, l.Top / 100); }
	const float w = 85, T = Tall * 100, top = T - 1400; const FColor Red(128, 10, 6), White(228, 228, 224), Steel(150, 153, 156); auto Col = [&](float z) { return int32(z / (T / 11)) % 2 ? White : Red; }; const FVector2D K[4] = { { -w, -w }, { w, -w }, { w, w }, { -w, w } };
	for (float z = 0; z < top - 1; z += 200) { const FColor c = Col(z + 100); const float z1 = FMath::Min(z + 200, top); for (int32 i = 0; i < 4; i++) { const FVector2D& p = K[i], & q = K[(i + 1) % 4]; B(c, FVector(p, z), FVector(p, z1), 14); B(c, FVector(p, z1), FVector(q, z1), 6); const bool f = int32(z / 200) % 2 != 0; B(c, FVector(f ? p : q, z), FVector(f ? q : p, z1), 5); } }
	for (int32 s = -1; s <= 1; s += 2) B(Steel, FVector(-w - 9, s * 21, 40), FVector(-w - 9, s * 21, top), 4); for (float z = 60; z < top; z += 30) B(Steel, FVector(-w - 9, -21, z), FVector(-w - 9, 21, z), 2.4f); B(White, FVector(0, 0, top), FVector(0, 0, T), 46); B(FColor(140, 140, 138), FVector(0, 0, -200), FVector(0, 0, 25), 330); Solid(FVector(0, 0, top / 2), FVector(w + 6, w + 6, top / 2));
	for (int32 g = 1; g <= 4; g++) { const float z = top * g / 4.05f, r = g <= 2 ? 6200 : 12500; for (int32 i = 0; i < 3; i++) { const double an = PI * 2 * i / 3 + .3; const FVector e(FMath::Cos(an) * r, FMath::Sin(an) * r, 0); double gz = Base.Z / 100; ADkWorld::Get(this)->Ground(DkGeo::ToEN(Base + e), gz); const FVector f(e.X, e.Y, gz * 100 - Base.Z + 60), s(FMath::Cos(an) * w, FMath::Sin(an) * w, z); FVector p = s; for (int32 q = 1; q <= 10; q++) { const float t = q / 10.f; const FVector n = FMath::Lerp(s, f, t) - FVector(0, 0, 4 * t * (1 - t) * r * .018f); B(Steel, p, n, 5); p = n; } if (g % 2 == 0) B(FColor(140, 140, 138), f - FVector(0, 0, 260), f + FVector(0, 0, 40), 190); } }
	Decks = { top * .5f, top }; for (float z : Decks) { const float o = 190; B(Steel, FVector(-w - o, 0, z - 4), FVector(z >= top ? w + 60 : -w, 0, z - 4), 8); UStaticMeshComponent* M = NewObject<UStaticMeshComponent>(this); const FVector Sz(z >= top ? 2 * w + 130 : o - 60, 2 * w + 60, 8); const FVector C(z >= top ? 65 - 65 : -w - 60 - (o - 60) / 2, 0, z + 2); M->SetStaticMesh(ADkWorld::Get(this)->BoxMesh(Sz, EDkMat::Metal, Steel)); M->SetCollisionEnabled(ECollisionEnabled::NoCollision); M->SetupAttachment(RootComponent); M->SetRelativeLocation(C); M->RegisterComponent(); Solid(C, Sz / 2); for (int32 s = -1; s <= 1; s += 2) { B(White, C + FVector(-Sz.X / 2, s * Sz.Y / 2, 105), C + FVector(Sz.X / 2, s * Sz.Y / 2, 105), 4); Solid(C + FVector(0, s * Sz.Y / 2, 55), FVector(Sz.X / 2, 3, 55)); for (int32 e = -1; e <= 1; e += 2) B(White, C + FVector(e * Sz.X / 2, s * Sz.Y / 2, 0), C + FVector(e * Sz.X / 2, s * Sz.Y / 2, 105), 4); } const float back = z >= top ? 1 : -1; B(White, C + FVector(back * Sz.X / 2, -Sz.Y / 2, 105), C + FVector(back * Sz.X / 2, Sz.Y / 2, 105), 4); Solid(C + FVector(back * Sz.X / 2, 0, 55), FVector(3, Sz.Y / 2, 55)); }
	for (float z = 1500; z < top - 900; z += 2600) for (int32 i = 0; i < 2; i++) { const float s = i ? 1 : -1; B(White, FVector(40, s * (w + 45), z), FVector(40, s * (w + 45), z + 260), 26); } Glow = UMaterialInstanceDynamic::Create(Obj<UMaterialInterface>(TEXT("/Game/Life/M_Beacon.M_Beacon")), this);
	for (float z : { T + 30, top * .75f, top * .5f - 200, top * .25f }) for (int32 i = 0; i < (z > T ? 1 : 2); i++) { UStaticMeshComponent* M = NewObject<UStaticMeshComponent>(this); M->SetStaticMesh(Obj<UStaticMesh>(TEXT("/Engine/BasicShapes/Sphere.Sphere"))); M->SetMaterial(0, Glow); M->SetCollisionEnabled(ECollisionEnabled::NoCollision); M->SetCastShadow(false); M->SetupAttachment(RootComponent); M->SetRelativeLocation(z > T ? FVector(0, 0, z) : FVector((i ? 1 : -1) * (w + 30), (i ? 1 : -1) * (w + 30), z)); M->RegisterComponent(); Lamps.Add(M); }
	for (int32 i = 0; i < 11; i++) { UStaticMeshComponent* M = NewObject<UStaticMeshComponent>(this); M->SetStaticMesh(ADkWorld::Get(this)->BoxMesh(FVector(100, 100, T / 11), EDkMat::Trim, i % 2 ? White : Red)); M->SetCollisionEnabled(ECollisionEnabled::NoCollision); M->SetCastShadow(false); M->SetupAttachment(RootComponent); M->SetRelativeLocation(FVector(0, 0, T / 11 * (i + .5f))); M->SetVisibility(false); M->RegisterComponent(); Far.Add(M); }
	int32 n = 0; for (auto& b : Bits) n += b.Value->GetInstanceCount(); UE_LOG(LogTemp, Display, TEXT("DK mast %s: %.1f m at %.0f,%.0f, foot %.1f m, %d pieces"), *Name, Tall, a[1]->AsNumber(), a[2]->AsNumber(), a[3]->AsNumber(), n);
}
void ADkMast::Tick(float Dt)
{ // red obstruction lights; far away they are drawn a little larger, as a bright lamp looks to the eye
	Super::Tick(Dt); if (!Glow) return; const ADkWorld* W = ADkWorld::Get(this); const double t = FMath::Fmod(GetWorld()->GetTimeSeconds(), 1.5); const float on = t < .55 ? 1 : .04f; const bool dark = W && (W->Hour < 8 || W->Hour > 16.5); Glow->SetScalarParameterValue(TEXT("Glow"), on * (dark ? 40 : 90)); if (W)
	{ // from the town the lattice is thinner than a pixel, so a plain pole of about the width the eye makes out stands in for it
		const double d = FVector::Dist2D(Base, W->View); const bool far = d > 110000; for (auto& M : Far) { M->SetVisibility(far); if (far) { const double w = FMath::Max(1.4, d * .0013 / 100); M->SetRelativeScale3D(FVector(w, w, 1)); } }
	}
	if (W) for (auto& L : Lamps) { const double d = FVector::Dist(L->GetComponentLocation(), W->View); L->SetWorldScale3D(FVector(FMath::Clamp(d * .0019, 32., 1800.) / 100 * (on > .5f ? 1 : .6f))); }
}
int32 ADkMast::Which(const ADkCharacter* C) const { for (int32 i = 0; i < More.Num(); i++) { const FVector d = FRotator(0, -More[i].Yaw, 0).RotateVector(C->GetActorLocation() - More[i].Foot); if (FMath::Abs(d.Y) < 170 && (d.Z < 300 ? d.X > -230 && d.X < 60 : d.Z > More[i].Top - 100 && d.X > -100 && d.X < 330)) return i; } return -1; }
FVector ADkMast::Spot(float Out, float Z) const { return Cur < 0 ? Base + FVector(-Reach - Out, 0, Z) : More[Cur].Foot + FRotator(0, More[Cur].Yaw, 0).RotateVector(FVector(-40 - Out, 0, Z)); }
int32 ADkMast::DeckAt(float h) const { if (Cur >= 0) return FMath::Abs(h - More[Cur].Top) < 160 ? 0 : -1; for (int32 i = 0; i < Decks.Num(); i++) if (FMath::Abs(h - Decks[i]) < 160) return i; return -1; }
void ADkMast::Test(ADkPlayerController* PC, ADkCharacter* C, float Dt)
{ // -DkLadder: up the first extra ladder, off at the top, round the platform
	static float T = 0; static int32 I = 0; if (!More.Num()) return; const FLadder& l = More[0]; T += Dt; ADkWorld* W = ADkWorld::Get(this); auto Say = [&](const TCHAR* s) { UE_LOG(LogTemp, Display, TEXT("DK ladder test: %s, %.1f m up, prompt '%s'"), s, (C->GetActorLocation().Z - l.Foot.Z) / 100 - .9, *Prompt(C)); }; const FVector at = l.Foot + FRotator(0, l.Yaw, 0).RotateVector(FVector(-110, 0, 110));
	if (I == 0) { C->GetCharacterMovement()->DisableMovement(); C->SetActorLocation(at, false, nullptr, ETeleportType::TeleportPhysics); if (T < 4 || !W->Ready(DkGeo::ToEN(at))) return; C->GetCharacterMovement()->SetMovementMode(MOVE_Falling); I = 1; T = 0; return; }
	if (I == 1) { if (T < 1.5f) return; Say(TEXT("at the foot")); Use(C); I = 2; T = 0; } if (I == 2) { Climb(C, 1, true, false, Dt); PC->SetControlRotation(FRotator(-10, l.Yaw - 35, 0)); if (T > 3 && T - Dt <= 3) PC->Shot(TEXT("k_up")); if (H < l.Top - 1) return; Say(TEXT("at the top")); Use(C); I = 3; T = 0; }
	if (I == 3) { PC->SetControlRotation(FRotator(-16, l.Yaw + 200, 0)); if (T < 2.5f) return; Say(TEXT("off the ladder")); PC->Shot(TEXT("k_top")); I = 4; T = 0; } if (I == 4 && T > 1.5f) { const FVector p = C->GetActorLocation(); C->SetActorLocation(l.Foot + FRotator(0, l.Yaw, 0).RotateVector(FVector(90, 0, l.Top + 95))); Say(TEXT("back at the edge")); Use(C); Climb(C, -1, true, false, Dt); Say(On() ? TEXT("on the way down") : TEXT("NOT on the ladder")); FPlatformMisc::RequestExit(false); I = 5; }
}
FString ADkMast::Height() const { return FString::Printf(TEXT("%.0f m oppe"), H / 100); }
FString ADkMast::Prompt(const ADkCharacter* C) const
{ if (!C || !Tall) return FString(); if (bOn) return DeckAt(H) >= 0 ? TEXT("E   Tr\u00e6d ud p\u00e5 platformen") : TEXT("W/S  op og ned   Shift  hurtigt   Mellemrum  giv slip"); Cur = Which(C); if (Cur >= 0) return TEXT("E   Klatr op ad stigen"); const FVector d = C->GetActorLocation() - Base; if (FVector2D(d.X + 125, d.Y).Size() > 260) return FString(); return d.Z < 400 || DeckAt(d.Z - 90) >= 0 ? TEXT("E   Klatr i masten") : FString(); }
bool ADkMast::Use(ADkCharacter* C)
{
	if (Prompt(C).IsEmpty()) return false; UCharacterMovementComponent* M = C->GetCharacterMovement(); M->StopMovementImmediately();
	if (bOn) { const int32 i = DeckAt(H); if (i < 0) return true; bOn = false; C->SetActorLocation(Cur >= 0 ? Spot(-230, More[Cur].Top + 100) : Base + FVector(i ? -40 : -Reach - 75, 0, Decks[i] + 100), false, nullptr, ETeleportType::TeleportPhysics); M->SetMovementMode(MOVE_Falling); return true; }
	bOn = true; H = FMath::Max(20.f, float(C->GetActorLocation().Z - (Cur >= 0 ? More[Cur].Foot.Z : Base.Z)) - 90); M->SetMovementMode(MOVE_Flying); return true;
}
bool ADkMast::Climb(ADkCharacter* C, float Up, bool bFast, bool bLetGo, float Dt)
{
	if (!bOn) return false; UCharacterMovementComponent* M = C->GetCharacterMovement(); if (bLetGo) { bOn = false; C->SetActorLocation(Spot(60, H + 90)); M->SetMovementMode(MOVE_Falling); return true; } const float top = Cur >= 0 ? More[Cur].Top : Decks.Num() ? Decks.Last() : 0; H = FMath::Clamp(H + Up * Dt * (bFast ? 330 : 95), 0.f, top); if (H <= 1 && Up < 0) { bOn = false; M->SetMovementMode(MOVE_Falling); return true; } M->Velocity = FVector::ZeroVector; C->SetActorLocationAndRotation(Spot(14, H + 90), FRotator(0, Cur >= 0 ? More[Cur].Yaw : 0, 0), false, nullptr, ETeleportType::TeleportPhysics); return true;
}
