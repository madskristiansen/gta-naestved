#include "DkWorks.h"
#include "DkDig.h"
#include "DkBreak.h"
#include "DkGame.h"
#include "DkGeo.h"
#include "DkLife.h"
#include "DkPawns.h"
#include "DkPeople.h"
#include "DkWorld.h"
#include "Components/BoxComponent.h"
#include "Components/DecalComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"

ADkWorks* ADkWorks::Get(const UObject* C) { if (UWorld* W = C ? C->GetWorld() : nullptr) for (TActorIterator<ADkWorks> I(W); I; ++I) return *I; return nullptr; }
void ADkWorks::BeginPlay() { Super::BeginPlay(); SetRootComponent(NewObject<USceneComponent>(this, TEXT("Root"))); RootComponent->RegisterComponent(); }

void ADkWorks::Fell(const FIntPoint& Tile, const FIntVector& Key, FName Kind, const FTransform& Up, const FDkRam& R)
{
	ADkWorld* W = ADkWorld::Get(this); FJob J; J.Tile = Tile; J.Key = Key; J.Kind = Kind; J.Up = Up; UStaticMeshComponent* B = NewObject<UStaticMeshComponent>(this); B->SetMobility(EComponentMobility::Movable); B->SetStaticMesh(W->Prop(Kind)); B->SetupAttachment(RootComponent); B->SetUsingAbsoluteLocation(true); B->SetUsingAbsoluteRotation(true); B->SetUsingAbsoluteScale(true); B->SetWorldTransform(FTransform(Up.GetRotation(), Up.GetLocation() + FVector(0, 0, 12), Up.GetScale3D()));
	B->SetCollisionProfileName(TEXT("PhysicsActor")); B->SetCollisionResponseToAllChannels(ECR_Ignore); B->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block); /* lies on the ground, never in the way of wheels or feet */ B->BodyInstance.bUseCCD = true; B->RegisterComponent();
	B->SetSimulatePhysics(true); B->SetMassOverrideInKg(NAME_None, Kind == TEXT("lamp") ? 60.f : 20.f, true); B->BodyInstance.SetMaxDepenetrationVelocity(200); B->SetAngularDamping(.6f); const double v = R.Vel.Size2D(); const FVector ax = FVector::CrossProduct(FVector::UpVector, R.Dir); /* turning about this tips the top forwards */
	if (v < 900) { B->SetPhysicsLinearVelocity(R.Vel * .6); B->SetPhysicsAngularVelocityInDegrees(ax * (35 + v * .06)); } else { B->SetPhysicsLinearVelocity(R.Vel * .75 + FVector(0, 0, v * .1)); B->SetPhysicsAngularVelocityInDegrees(ax * -FMath::Min(160., v * .07) + FVector(0, 0, FMath::FRandRange(-60.f, 60.f))); } // hit fast, the foot is swept away and the top comes down behind
	J.Body = B; Jobs.Add(J); UE_LOG(LogTemp, Display, TEXT("DK works: %s knocked over at %.0f km/h, %d on the list"), *Kind.ToString(), v * .036, Jobs.Num());
	while (Jobs.Num() > 60) Mend(Step >= Walk ? 1 : 0);
}
void ADkWorks::Mend(int32 I)
{
	if (!Jobs.IsValidIndex(I)) return; const FJob& J = Jobs[I]; if (J.Body.IsValid()) J.Body->DestroyComponent(); if (ADkWorld* W = ADkWorld::Get(this)) W->Raise(J.Tile, J.Key); Jobs.RemoveAt(I); Mended++;
}
FVector2D ADkWorks::Road(const FVector& P) const { const FVector2D e = DkGeo::ToEN(P); FVector2D s = e; ADkWorld::Get(this)->Nav.Nearest(e, FVector2D::ZeroVector, 60, true, false, &s, nullptr, FString(), 3); return s; }
void ADkWorks::Paint(ADkRoadCar* A)
{
	const FDkModel& m = FDkModel::Get(A->Kind); UMaterialInterface* S = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Works/M_WorkSide.M_WorkSide")); TArray<UStaticMeshComponent*> Ms; A->GetComponents(Ms); for (UStaticMeshComponent* c : Ms) if (c->GetStaticMesh() && c->GetStaticMesh()->GetName().Contains(TEXT("Wheel"))) c->SetReceivesDecals(false);
	if (S) for (int32 s = -1; s <= 1; s += 2) { UDecalComponent* D = NewObject<UDecalComponent>(A); D->SetDecalMaterial(S); D->DecalSize = FVector(24, 17, 68); D->SetFadeScreenSize(.001f); D->SetupAttachment(A->Box); D->SetRelativeLocationAndRotation(FVector(m.CabX, s * (m.HalfW - 8), 98 - A->Mid), FRotationMatrix::MakeFromXZ(FVector(0, -s, 0), FVector(s, 0, 0)).ToQuat()); D->RegisterComponent(); }
	UMaterialInterface* B = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Works/M_WorkAmber.M_WorkAmber")); Amber = B ? UMaterialInstanceDynamic::Create(B, this) : nullptr; UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(A); C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"))); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetupAttachment(A->Box); C->SetRelativeLocation(FVector(m.CabX, 0, m.High - A->Mid + 6)); C->SetRelativeScale3D(FVector(.16f, .16f, .15f)); if (Amber) C->SetMaterial(0, Amber); C->RegisterComponent();
	UPointLightComponent* L = NewObject<UPointLightComponent>(A); L->SetupAttachment(A->Box); L->SetRelativeLocation(FVector(m.CabX, 0, m.High - A->Mid + 32)); L->SetLightColor(FLinearColor(1, .42f, .05f)); L->SetIntensityUnits(ELightUnits::Candelas); L->SetIntensity(0); L->SetAttenuationRadius(1800); L->SetCastShadows(false); L->RegisterComponent(); Lamp = L;
}
bool ADkWorks::Send(const FVector2D& To)
{ // from a road out of sight that leads here quickly
	auto* PC = Cast<ADkPlayerController>(GetWorld()->GetFirstPlayerController()); ADkWorld* W = ADkWorld::Get(this); if (!PC || !PC->Traffic || W->Busy() > 6) return false; TArray<int32> E; W->Nav.EdgesNear(To, 320, E); if (!E.Num()) return false;
	for (int32 k = 0; k < 10; k++)
	{
		const int32 e = E[FMath::RandRange(0, E.Num() - 1)]; const FDkEdge& G = W->Nav.Edges[e]; if (!G.bCar || G.Name.IsEmpty() || G.Len < 14 || G.P.Num() < 2 || G.bRoundabout || G.Cls == TEXT("track") || G.Cls == TEXT("service")) continue; const FVector2D m = G.Spot(G.Len * .5f); const double d = FVector2D::Distance(m, PC->EN()); if (d < 130 || d > 340 || !W->Ready(m)) continue; bool clear = true; for (const ADkRoadCar* A : PC->Traffic->Cars) if (IsValid(A) && FVector2D::Distance(A->EN, m) < 25) clear = false; if (!clear) continue;
		float a = 1e9f, b = 1e9f; W->Nav.Toward(G.B, -1, To, &a); W->Nav.Toward(G.A, -1, To, &b); const bool f = G.OneWay > 0 || (G.OneWay == 0 && a <= b); if ((f ? a : b) > 45 + 5 * Stuck) continue;
		ADkRoadCar* A = GetWorld()->SpawnActor<ADkRoadCar>(); A->Tint = FLinearColor(.86f, .13f, .004f); A->bWork = true; A->Goal = To; A->Setup(6, FMath::Rand(), e, f, G.Len * .5f); Paint(A); PC->Traffic->Cars.Add(A); Truck = A; UE_LOG(LogTemp, Display, TEXT("DK works: truck sent from %s, %.0f m, about %.0f s"), *G.Name, d, f ? a : b); return true;
	}
	Stuck++; return false;
}
FVector ADkWorks::Door(int32 I) const { const ADkRoadCar* A = Truck.Get(); if (!A) return FVector::ZeroVector; const FTransform X = A->Under(); return X.GetLocation() + X.GetUnitAxis(EAxis::X) * (FDkModel::Get(A->Kind).CabX - 15 - I * 130) + X.GetUnitAxis(EAxis::Y) * (A->Wide + 45); }
void ADkWorks::Go(int32 I, const FVector& To, const FVector& Look, const TCHAR* Act) { if (ADkPerson* P = Crew[I].Get()) { P->bCrew = true; P->CrewTo = To; P->CrewLook = Look; P->CrewAct = Act; } }
bool ADkWorks::Near(int32 I) const { const ADkPerson* P = Crew[I].Get(); return !P || P->bDown || FVector::Dist2D(P->GetActorLocation(), P->CrewTo) < 25; }
void ADkWorks::Arrive()
{
	ADkRoadCar* A = Truck.Get(); ADkPeople* Pe = ADkPeople::Get(this); if (!A || !Pe) return; UMaterialInterface* V = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Works/M_WorkVest.M_WorkVest"));
	for (int32 i = 0; i < 2; i++)
	{
		ADkPerson* P = GetWorld()->SpawnActor<ADkPerson>(); P->Stand(1 + 3 * i, i, Door(i), A->GetActorRotation().Yaw + 90); P->bPost = false; P->bStuck = false; Pe->Add(P); Crew[i] = P; Go(i, Door(i), Jobs[0].Up.GetLocation(), TEXT("idle"));
		if (V) { UDecalComponent* D = NewObject<UDecalComponent>(P); D->SetDecalMaterial(V); D->DecalSize = FVector(24, 23, 29); D->SetFadeScreenSize(.001f); const FQuat q = FRotationMatrix::MakeFromXZ(P->GetActorForwardVector(), FVector::UpVector).ToQuat(); D->SetWorldLocationAndRotation(P->GetActorLocation() + FVector(0, 0, 31), q); D->RegisterComponent(); P->Wear(D); }
	}
	UStaticMesh* K = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cone.Cone")); UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Works/M_WorkCone.M_WorkCone")); const FTransform X = A->Under(); ADkWorld* W = ADkWorld::Get(this);
	for (int32 i = 0; i < 4; i++) { FVector p = X.GetLocation() - X.GetUnitAxis(EAxis::X) * (A->Half + 120 + i * 170) - X.GetUnitAxis(EAxis::Y) * (A->Wide + 15 - i * 45); double z; if (W->Ground(DkGeo::ToEN(p), z)) p.Z = z * 100 + 26; UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this); C->SetStaticMesh(K); if (M) C->SetMaterial(0, M); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetupAttachment(RootComponent); C->SetUsingAbsoluteLocation(true); C->SetWorldLocation(p); C->SetWorldScale3D(FVector(.3f, .3f, .52f)); C->RegisterComponent(); Cones.Add(C); }
}
void ADkWorks::Leave()
{
	for (auto& P : Crew) { if (ADkPerson* p = P.Get()) if (!p->bDown) { if (ADkPeople* Pe = ADkPeople::Get(this)) Pe->Remove(p); p->Destroy(); } P = nullptr; } for (auto& C : Cones) if (C.IsValid()) C->DestroyComponent(); Cones.Empty();
	if (ADkRoadCar* A = Truck.Get()) { A->bWork = A->bThere = false; if (Lamp.IsValid()) Lamp->SetIntensity(0); if (Amber) Amber->SetScalarParameterValue(TEXT("Glow"), 0); } Truck = nullptr; Step = Idle; T = Stuck = 0; SendT = 6;
}
void ADkWorks::Tick(float Dt)
{
	Super::Tick(Dt); auto* PC = Cast<ADkPlayerController>(GetWorld()->GetFirstPlayerController()); ADkWorld* W = ADkWorld::Get(this); if (!PC || !PC->bStarted || !W) return; const FVector2D Me = PC->EN(); T += Dt; Blink += Dt; SendT -= Dt; static const bool bTest = FParse::Param(FCommandLine::Get(), TEXT("DkWorks"));
	for (int32 i = Jobs.Num(); i--;)
	{
		FJob& J = Jobs[i]; J.T += Dt; UStaticMeshComponent* B = J.Body.Get(); if (B && !J.bStill) { const FVector p = B->GetComponentLocation(); double z; if (W->Ground(DkGeo::ToEN(p), z) && p.Z < z * 100 - (FDkDigStore::Open(DkGeo::ToEN(p)) ? 4000 : 150)) { B->SetPhysicsLinearVelocity(FVector::ZeroVector); B->SetWorldLocation(FVector(p.X, p.Y, z * 100 + 25), false, nullptr, ETeleportType::TeleportPhysics); } if (J.T > 12 || J.T > 3 && B->GetPhysicsLinearVelocity().Size() < 4) { J.bStill = true; B->SetSimulatePhysics(false); B->SetCollisionEnabled(ECollisionEnabled::NoCollision); } }
		if (J.T > 90 && !FDkDigStore::Open(DkGeo::ToEN(J.Up.GetLocation())) && FVector2D::Distance(DkGeo::ToEN(J.Up.GetLocation()), Me) > 380 && !(i == 0 && Step >= Walk)) Mend(i); // done while we were elsewhere
	}
	if (ADkRoadCar* A = Truck.Get()) { const double t = FMath::Frac(Blink * 1.15); const float g = A->bWork ? FMath::Exp(-FMath::Square((float(t) - .5f) / .11f)) : 0; if (Lamp.IsValid()) Lamp->SetIntensity(g * 160); if (Amber) Amber->SetScalarParameterValue(TEXT("Glow"), g * 45); }
	if (Step != Idle && (!Truck.IsValid() || Truck->bLoose || !Jobs.Num() && Step < Pack)) { UE_LOG(LogTemp, Display, TEXT("DK works: truck lost, another one will come")); Leave(); SendT = 20; return; }
	if (Step > Drive && Step < Pack && (!Crew[0].IsValid() || Crew[0]->bDown) && (!Crew[1].IsValid() || Crew[1]->bDown)) { UE_LOG(LogTemp, Display, TEXT("DK works: nobody left to do the work")); Jobs[0].bStill = true; Leave(); SendT = 45; return; }
	if (Step == Idle)
	{
		if (SendT > 0 || !Jobs.Num()) return; SendT = .5f; int32 b = -1; for (int32 i = 0; i < Jobs.Num() && b < 0; i++) if (Jobs[i].bStill && !FDkDigStore::Open(DkGeo::ToEN(Jobs[i].Up.GetLocation())) /* nothing to stand on yet */ && Jobs[i].T > (bTest ? 6 : 25) && FVector2D::Distance(DkGeo::ToEN(Jobs[i].Up.GetLocation()), Me) < 260) b = i; if (b < 0) return; Jobs.Swap(0, b);
		if (Send(Road(Jobs[0].Up.GetLocation()))) { Step = Drive; T = Stuck = 0; if (FVector2D::Distance(DkGeo::ToEN(Jobs[0].Up.GetLocation()), Me) < 150) { PC->Toast = TEXT("Kommunen er p\u00e5 vej for at rydde op"); PC->ToastT = 4; } } return;
	}
	FJob* J = Jobs.Num() ? &Jobs[0] : nullptr;
	if (Step == Drive)
	{
		ADkRoadCar* A = Truck.Get(); const double d = FVector2D::Distance(A->EN, A->Goal); Stuck = A->V < .5f && !A->bThere ? Stuck + Dt : 0; if (d < 45 && Stuck > 7) A->bThere = true; if (A->bThere && A->V < .1f) { UE_LOG(LogTemp, Display, TEXT("DK works: truck there after %.0f s, %.0f m from it"), T, FVector::Dist2D(A->GetActorLocation(), J->Up.GetLocation()) / 100); if (!Cones.Num()) Arrive(); if (Crew[0].IsValid()) Crew[0]->Say(TEXT("crew_look")); Step = Walk; T = 0; }
		else if ((T > 110 || A->bGone) && FVector2D::Distance(A->EN, Me) > 70) { UE_LOG(LogTemp, Display, TEXT("DK works: truck did not get there, %.0f m left"), d); A->bGone = true; Leave(); } return;
	}
	const FVector F = J ? J->Up.GetLocation() : FVector::ZeroVector;
	if (Step == Walk)
	{
		if (T < 2) return; const FVector D = (Door(0) - F).GetSafeNormal2D(), S(-D.Y, D.X, 0); Go(0, F + D * 60, F, TEXT("crouch")); Go(1, F + (D * .25 + S).GetSafeNormal() * 75, F, TEXT("talk1"));
		if (T > 3 && Near(0) && Near(1) || T > 30) { J->bStill = true; UStaticMeshComponent* B = J->Body.Get(); if (B) { B->SetSimulatePhysics(false); if (FVector::Dist2D(B->GetComponentLocation(), F) > 2500) B->SetWorldLocation(F + D * 150, false, nullptr, ETeleportType::TeleportPhysics); J->From = B->GetComponentTransform(); } Step = Lift; T = 0; } return;
	}
	if (Step == Lift)
	{ // first carried to its place, then raised
		UStaticMeshComponent* B = J->Body.Get(); const float a = FMath::SmoothStep(0.f, 1.f, T / 2.5f), r = FMath::SmoothStep(0.f, 1.f, (T - 2) / 4.5f); if (B) B->SetWorldLocationAndRotation(FMath::Lerp(J->From.GetLocation(), F, a), FQuat::Slerp(J->From.GetRotation(), J->Up.GetRotation(), r));
		if (T > 6.6f) { Step = Bolt; T = 0; Go(1, Crew[1].IsValid() ? Crew[1]->CrewTo : F, F, TEXT("crouch")); } return;
	}
	if (Step == Bolt)
	{
		if (T < 6) return; UE_LOG(LogTemp, Display, TEXT("DK works: %s is up again"), *J->Kind.ToString()); Mend(0); if (Crew[1].IsValid() && !Crew[1]->bDown) Crew[1]->Say(TEXT("crew_done")); T = 0;
		int32 b = -1; double m = 4500; for (int32 i = 0; i < Jobs.Num(); i++) { const double d = FVector::Dist2D(Jobs[i].Up.GetLocation(), Truck->GetActorLocation()); if (d < m) { m = d; b = i; } } if (b >= 0) { Jobs.Swap(0, b); Step = Walk; T = 0; return; } Step = Pack; return;
	}
	if (Step == Pack) { if (T < 3) return; for (int32 i = 0; i < 2; i++) Go(i, Door(i), Truck->GetActorLocation(), TEXT("idle")); if (T > 4 && Near(0) && Near(1) || T > 30) { UE_LOG(LogTemp, Display, TEXT("DK works: driving off, %d mended so far"), Mended); Leave(); } }
}
void ADkWorks::Test(ADkPlayerController* PC, float Dt)
{ // -DkWorks: runs into a lamp post at 50 km/h and at walking pace, then waits for the council
	static float t = 0, v0 = 0, vm = 0, a = 0; static int32 I = 0; static FVector L, F; static AActor* Eye = nullptr; static EStep Was = Idle; static float sh = -1; ADkWorld* W = ADkWorld::Get(this); ADkCar* C = PC->Car(); t += Dt; if (!C) return; static const float Vs[] = { 50, 90, 6 }; auto Look = [&](const FVector& P, const FVector& At) { if (!Eye) { Eye = GetWorld()->SpawnActor<AActor>(); USceneComponent* R = NewObject<USceneComponent>(Eye); Eye->SetRootComponent(R); R->RegisterComponent(); } Eye->SetActorLocationAndRotation(P, (At - P).Rotation()); PC->SetViewTarget(Eye); };
	if (t < 8 || W->Busy() > 0 && I == 0) return; if (I == 0) { if (!PC->InCar()) PC->EnterExit(); if (PC->InCar()) { I = 1; a = 0; } return; }
	if (I <= 3)
	{
		if (a == 0)
		{
			FVector D; if (!W->FindPost(TEXT("lamp"), C->GetActorLocation(), 2500 * I, L, D)) { UE_LOG(LogTemp, Display, TEXT("DK works test: NO lamp post found")); FPlatformMisc::RequestExit(false); return; } F = I == 1 ? -D : D; const float v = Vs[I - 1]; FVector P = L - F * (I == 3 ? 480 : 900); double z; W->Ground(DkGeo::ToEN(P), z); P.Z = z * 100 + 30; C->SetActorLocationAndRotation(P, F.Rotation(), false, nullptr, ETeleportType::TeleportPhysics); C->GetMesh()->SetAllPhysicsLinearVelocity(F * v / .036); C->GetMesh()->SetAllPhysicsAngularVelocityInDegrees(FVector::ZeroVector); v0 = v; vm = 999; if (I == 1) Look(L - F * 500 + FVector(-F.Y, F.X, 0) * 700 + FVector(0, 0, 260), L + FVector(0, 0, 150));
		}
		a += Dt; if (I == 3) C->Drive(C->Kmh() < 7 ? .35f : 0, 0, 0, false); else C->Drive(.15f, 0, 0, false); const int32 n = Jobs.Num(); if (n < I) vm = C->Kmh(); static float hit = -1; if (n >= I && hit < 0) { hit = a; } if (hit >= 0 && a > hit + .25f && a - Dt <= hit + .25f && I == 1) PC->Shot(TEXT("w_hit"));
		if (hit >= 0 && a > hit + .6f) { UE_LOG(LogTemp, Display, TEXT("DK works test: post hit at %.0f km/h, %.1f s later %.0f km/h"), vm, .6f, C->Kmh()); hit = -1; a = 0; if (I == 3) { t = 100; C->Drive(0, 1, 0, true); } I++; } else if (a > 6) { UE_LOG(LogTemp, Display, TEXT("DK works test: post %d NOT hit, speed now %.0f"), I, C->Kmh()); hit = -1; a = 0; if (I == 3) t = 100; I++; } return;
	}
	C->Drive(0, 1, 0, true); if (I == 4) { static bool moved = false; if (!moved) { moved = true; const FVector2D r = Road(C->GetActorLocation()); FVector P = C->GetActorLocation(); const FVector2D o = DkGeo::ToEN(P), d = (o - r).GetSafeNormal(); const FVector2D q = r + d * 9 + FVector2D(-d.Y, d.X) * 25; double z; W->Ground(q, z); C->SetActorLocation(DkGeo::ToWorld(q.X, q.Y, z + .4), false, nullptr, ETeleportType::TeleportPhysics); } }
	const FVector J = Jobs.Num() ? Jobs[0].Up.GetLocation() : L; if (Step != Idle && Truck.IsValid()) { static FVector At = J; if (Step < Bolt && Step > Drive) At = J; const FVector q = Step == Drive ? Truck->GetActorLocation() : At, s = Truck->GetActorForwardVector(), r = Truck->GetActorRightVector(); Look(Step == Drive ? q + s * 750 + r * -450 + FVector(0, 0, 160) : (q + Truck->GetActorLocation()) / 2 + s * 850 - r * 260 + FVector(0, 0, 240), Step == Drive ? q : (q * 1.4 + Truck->GetActorLocation() * .6) / 2 + FVector(0, 0, 60)); }
	static int32 k = 0; if (Step != Was) { Was = Step; sh = 0; } if (sh >= 0 && (sh += Dt) > (Step == Lift ? 4.2f : 3.f)) { sh = -1; if (Step != Idle) PC->Shot(FString::Printf(TEXT("w_%d_step%d"), k++, int32(Step))); }
	if (!Jobs.Num() && Step == Idle || t > 100 + 260) { static float e = 0; if ((e += Dt) < 4) return; UE_LOG(LogTemp, Display, TEXT("DK works test: %d mended, %d left after %.0f s"), Mended, Jobs.Num(), t - 100); FPlatformMisc::RequestExit(false); e = -99; }
}
