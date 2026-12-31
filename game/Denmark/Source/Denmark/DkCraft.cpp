#include "DkCraft.h"
#include "DkDive.h"
#include "DkBreak.h"
#include "DkGeo.h"
#include "DkPark.h"
#include "DkPeople.h"
#include "DkWeather.h"
#include "DkWorld.h"
#include "Camera/CameraComponent.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "UObject/ConstructorHelpers.h"

static UStaticMesh* CraftMesh(const TCHAR* N) { const FString S = FString::Printf(TEXT("/Game/Craft/Import/craft/StaticMeshes/DK_%s.DK_%s"), N, N); return LoadObject<UStaticMesh>(nullptr, *S); }
UStaticMesh* ADkCraft::MeshOf(const TCHAR* N) { return CraftMesh(N); }

// ------------------------------------------------------------------ common
ADkCraft::ADkCraft()
{
	PrimaryActorTick.bCanEverTick = true; Box = CreateDefaultSubobject<UBoxComponent>(TEXT("Box")); SetRootComponent(Box); Box->SetCollisionProfileName(TEXT("BlockAllDynamic")); Box->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore); Box->SetCanEverAffectNavigation(false);
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body")); Body->SetupAttachment(Box); Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Arm = CreateDefaultSubobject<USpringArmComponent>(TEXT("Arm")); Arm->SetupAttachment(Box); Arm->bInheritPitch = Arm->bInheritRoll = false; Arm->bEnableCameraRotationLag = true; Arm->CameraRotationLagSpeed = 4; Arm->bDoCollisionTest = true; Arm->ProbeChannel = ECC_Camera; Arm->SocketOffset = FVector(0, 0, 160);
	Chase = CreateDefaultSubobject<UCameraComponent>(TEXT("Chase")); Chase->SetupAttachment(Arm); Chase->FieldOfView = 80; Chase->SetRelativeRotation(FRotator(-6, 0, 0)); Inside = CreateDefaultSubobject<UCameraComponent>(TEXT("Inside")); Inside->SetupAttachment(Box); Inside->FieldOfView = 84; Inside->bAutoActivate = false;
}
void ADkCraft::Enter()
{
	Stick = FDkStick(); if (bLive) { Box->WakeAllRigidBodies(); return; } bLive = true; Skip = 3; Box->SetMobility(EComponentMobility::Movable); Box->SetSimulatePhysics(true); Box->SetMassOverrideInKg(NAME_None, Mass, true); const float got = Box->GetMass(); if (got > Mass * 1.01f) Box->SetMassOverrideInKg(NAME_None, Mass * Mass / got, true); UE_LOG(LogTemp, Display, TEXT("DK craft mass %.0f, corrected to %.0f (body %.0f)"), got, Box->GetMass(), Box->BodyInstance.GetBodyMass()); Box->SetLinearDamping(0); Box->SetAngularDamping(.05f); Box->BodyInstance.SetMaxDepenetrationVelocity(300); Box->BodyInstance.bUseCCD = true;
	const FVector c = Box->GetComponentTransform().InverseTransformPosition(Box->GetCenterOfMass()); Box->SetCenterOfMass(-c); // the forces below are written about the mesh origin
}
void ADkCraft::Home() { bBroken = false; Stick = FDkStick(); Place(HomeAt.GetLocation(), HomeAt.Rotator(), FVector::ZeroVector); }
void ADkCraft::Place(const FVector& L, const FRotator& R, const FVector& V) { SetActorLocationAndRotation(L, R, false, nullptr, ETeleportType::TeleportPhysics); Skip = 3; Was = V; if (bLive) { Box->SetPhysicsLinearVelocity(V); Box->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector); Box->WakeAllRigidBodies(); } }
double ADkCraft::Kmh() const { return bLive ? Box->GetPhysicsLinearVelocity().Size() * .036 : 0; }
void ADkCraft::Look(float Y, float P) { if (Y || P) LookIdle = 0; LookYaw = FMath::UnwindDegrees(LookYaw + Y); LookPitch = FMath::Clamp(LookPitch + P, -60.f, 45.f); }
void ADkCraft::NextCamera() { const bool in = Inside->IsActive(); Inside->SetActive(!in); Chase->SetActive(in); }
void ADkCraft::Force(const FVector& N, const FVector& At) { if (!N.ContainsNaN()) Box->AddForceAtLocation(N * 100, At); }
void ADkCraft::Edge()
{ // the map ends: warn first, then turn round
	const FVector2D E = DkGeo::ToEN(GetActorLocation()); if (!Bounds.bIsValid || Bounds.ExpandBy(-500).IsInside(E)) return; Note = TEXT("Kortet slutter her - vend om"); NoteT = .5f; if (Bounds.ExpandBy(-60).IsInside(E)) return;
	const FVector2D c = Bounds.GetCenter() - E; const FVector v = Box->GetPhysicsLinearVelocity(); if (v.X * c.X - v.Y * c.Y > 0) return; FRotator R = GetActorRotation(); R.Yaw += 180; R.Roll = 0; Place(GetActorLocation(), R, FVector(-v.X, -v.Y, v.Z));
}
void ADkCraft::Tick(float Dt)
{
	Super::Tick(Dt); NoteT -= Dt; if (!bLive) return;
	if (!GetController()) { Idle = Box->GetPhysicsLinearVelocity().Size() < 60 ? Idle + Dt : 0; const ADkWorld* W = ADkWorld::Get(this); if (Idle > 1.5f || W && !W->Ready(DkGeo::ToEN(GetActorLocation()))) { Box->SetSimulatePhysics(false); bLive = false; return; } } else Idle = 0; // left behind: stands still, so it cannot fall when the ground under it is unloaded
	Dt = FMath::Min(Dt, .05f); LookIdle += Dt; if (LookIdle > 2.5f && Kmh() > 8) { LookYaw = FMath::FInterpTo(LookYaw, 0, Dt, 3); LookPitch = FMath::FInterpTo(LookPitch, 0, Dt, 3); }
	Arm->SetRelativeRotation(FRotator(LookPitch, LookYaw, 0)); Inside->SetRelativeRotation(FRotator(LookPitch, FMath::Clamp(LookYaw, -140.f, 140.f), 0)); Simulate(Dt); Edge(); Was = Box->GetPhysicsLinearVelocity(); if (Skip > 0) Skip--;
}

// ------------------------------------------------------------------ aeroplane
ADkPlane::ADkPlane()
{
	Mass = 1000; Box->SetBoxExtent(FVector(190, 50, 48)); Body->SetStaticMesh(MeshOf(TEXT("Plane"))); WingBox = CreateDefaultSubobject<UBoxComponent>(TEXT("Wing")); WingBox->SetupAttachment(Box); WingBox->SetRelativeLocation(FVector(-15, 0, 104)); WingBox->SetBoxExtent(FVector(70, 540, 9)); WingBox->SetCollisionProfileName(TEXT("BlockAllDynamic")); WingBox->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	Prop = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Prop")); Prop->SetupAttachment(Box); Prop->SetRelativeLocation(FVector(212, 0, -5)); Prop->SetStaticMesh(MeshOf(TEXT("Prop"))); Prop->SetCollisionEnabled(ECollisionEnabled::NoCollision); Disc = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Disc")); Disc->SetupAttachment(Box); Disc->SetRelativeLocation(FVector(212, 0, -5)); Disc->SetStaticMesh(MeshOf(TEXT("Disc"))); Disc->SetCollisionEnabled(ECollisionEnabled::NoCollision); Disc->SetCastShadow(false); Disc->SetVisibility(false);
	Arm->TargetArmLength = 1150; Inside->SetRelativeLocation(FVector(8, -27, 60)); Arm->bEnableCameraLag = false;
}
FString ADkPlane::Prompt() const { return TEXT("E   S\u00e6t dig ind i flyet"); }
void ADkPlane::Home() { Power = Flaps = FlapsWant = 0; Trim = 0; bHold = bAutoFlap = false; Super::Home(); }
bool ADkPlane::CanLeave(FVector& At, FString& Why) { if (Kmh() > 8 || OnGround <= 0 && !bBroken) { Why = TEXT("Land og stop flyet f\u00f8rst"); return false; } Power = 0; At = GetActorLocation() - GetActorRightVector().GetSafeNormal2D() * 190 + FVector(0, 0, 60); return true; }
void ADkPlane::Break(const TCHAR* Why, float S) { if (bBroken) return; bBroken = true; Power = 0; UE_LOG(LogTemp, Display, TEXT("DK plane broken: %s at %.1f m/s, %.1f m over ground"), Why, S, HeightM); if (S > 9) if (ADkPeople* A = ADkPeople::Get(this)) A->Crash(GetActorLocation()); }
void ADkPlane::Tick(float Dt)
{
	Super::Tick(Dt); const float rpm = bBroken || !bLive || !GetController() ? 0 : 650 + 1900 * Power; Spin = FMath::Fmod(Spin + rpm * 6 * Dt, 360.f); Prop->SetRelativeRotation(FRotator(0, 0, Spin)); if (Disc->IsVisible() != (rpm > 900)) { Disc->SetVisibility(rpm > 900); }
}
void ADkPlane::Hud(TArray<FString>& L) const
{
	const FVector V = Box->GetPhysicsLinearVelocity(); L.Add(FString::Printf(TEXT("%.0f"), bLive ? FMath::Max(double(Air > 5 ? Air : 0), 0.) : 0.)); L.Add(TEXT("km/t gennem luften")); L.Add(FString::Printf(TEXT("%.0f m over jorden   %+.1f m/s"), FMath::Max(0.f, HeightM), V.Z / 100)); L.Add(FString::Printf(TEXT("Gas %.0f %%   Flaps %.0f\u00b0"), Power * 100, Flaps * 30));
	L.Add(bBroken ? TEXT("Flyet er smadret - R: nyt fly") : bStall ? TEXT("STALL - n\u00e6sen ned!") : TEXT("")); L.Add(OnGround > 0 && Air < 60 ? TEXT("Hold W: flyet letter selv, n\u00e5r farten er h\u00f8j nok   A/D: styr p\u00e5 jorden   R: hen til startbanen   Hold mellemrum: bremse") : TEXT("W/S gas   Pil ned/op: stig/dyk   A/D kr\u00e6ng   Pil h\u00f8jre/venstre: ror   F flaps   Hold mellemrum: bremse   C kamera"));
}
void ADkPlane::Simulate(float Dt)
{
	ADkWorld* W = ADkWorld::Get(this); if (!W) return; const FTransform X = Box->GetComponentTransform(); const FVector C = X.GetLocation(), Vw = Box->GetPhysicsLinearVelocity() / 100; const ADkWeather* Wx = ADkWeather::Get(this); const FVector V = X.InverseTransformVectorNoScale(Vw - (Wx ? Wx->Wind(HeightM) : FVector::ZeroVector)), Om = X.InverseTransformVectorNoScale(Box->GetPhysicsAngularVelocityInRadians()); const double p = -Om.X, q = -Om.Y, r = Om.Z, S = 16.2, b = 11., c = 1.47;
	const double v = FMath::Max(1., V.Size()), qd = .6125 * V.SizeSquared(); double gz = 0; W->Ground(DkGeo::ToEN(C), gz); HeightM = float(C.Z / 100 - 1.17 - gz); Air = float(v * 3.6);
	const float want = GetController() && !bBroken ? 1.f : 0.f; Power = bBroken ? 0 : FMath::Clamp(Power + Stick.Throttle * Dt * .55f, 0.f, 1.f) * want; Flaps = FMath::FInterpConstantTo(Flaps, FlapsWant, Dt, .25f); auto Ease = [&](float& a, float t) { a = FMath::FInterpConstantTo(a, t, Dt, 3.2f); }; Ease(P, Stick.Pitch); Ease(R, Stick.Roll); Ease(Y, Stick.Yaw);
	// The keys ask for what the aeroplane should do and this pilot moves the control surfaces: up/down sets the slope of the flight path, left/right the bank.
	// Let go and it flies on straight with level wings. It never pulls into a stall and leaves the runway by itself when it is fast enough.
	const double th = FMath::Asin(FMath::Clamp(X.GetUnitAxis(EAxis::X).Z, -1., 1.)), bank = FMath::Atan2(-X.GetUnitAxis(EAxis::Y).Z, X.GetUnitAxis(EAxis::Z).Z), al = FMath::Atan2(-V.Z, FMath::Max(.5, V.X)); const bool air = OnGround <= 0 && V.X > 15; const double kq = 980 / FMath::Max(260., .6125 * V.SizeSquared() + (bBroken ? 0 : .45 * Power * 2750 / 2.84)); double de, da, dr;
	if (air)
	{
		const double ga = FMath::Asin(FMath::Clamp(Vw.Z / FMath::Max(8., Vw.Size()), -1., 1.)); if (!bHold) { bHold = true; Hold = Power > .6f ? FMath::Max(ga, .09) : ga; Trim = 0; }
		if (FMath::Abs(P) > .02f) Hold = FMath::Clamp(Hold + P * .22 * Dt, ga - .09, ga + .09); Hold = FMath::Clamp(double(Hold), -.5, HeightM < 6 && Power < .3f ? .3 : FMath::GetMappedRangeValueClamped(FVector2D(26, 40), FVector2D(-.02, .24), v));
		const double turn = 9.81 / v * FMath::Tan(FMath::Clamp(bank, -1., 1.)) * FMath::Sin(bank), guard = FMath::Max(0., al - (.20 - .02 * Flaps)) * 4, want_q = FMath::Clamp((Hold - ga) * 1.3 + P * .04, -.3, .3) + turn - guard, eq = want_q - q; Trim = FMath::Clamp(Trim + float(eq * kq * 3.2 * Dt), -.4f, .4f); de = Trim + eq * kq * 1.1;
		const double want_p = FMath::Clamp((R * .78 - bank) * 1.9, -.9, .9); da = (want_p - p) * kq * .42; dr = Y * .22 + FMath::Clamp((9.81 / v * FMath::Sin(bank) - r) * .9, -.2, .2) * (FMath::Abs(Y) < .05f);
	}
	else
	{ // on the wheels: the nose may rise a little, but not so far that the tail hits the ground
		bHold = false; Trim = 0; const double lift = V.X > 24 && Power > .6f ? .125 : 0, tgt = FMath::Max(lift, P > 0 ? P * .14 * FMath::Clamp((V.X - 14) / 8, 0., 1.) : 0.); de = tgt > .005 ? (tgt - th) * 2.2 * kq - q * .8 * kq : FMath::Min(0.f, P) * .2; if (OnGround <= 0) de = -q * .5; da = -bank * .45 - p * .1; dr = Y * .35 - r * .25;
		if (Power > .7f && FlapsWant < .05f && V.X < 20) { FlapsWant = 1.f / 3; bAutoFlap = true; }
	}
	if (bAutoFlap && HeightM > 45 && v > 34) { bAutoFlap = false; if (FlapsWant < .4f) FlapsWant = 0; }
	de = FMath::Clamp(de, -.45, .45); da = FMath::Clamp(da, -.34, .34); dr = FMath::Clamp(dr, -.35, .35);
	// air
	const double a = FMath::Atan2(-V.Z, FMath::Max(.5, V.X)), be = FMath::Asin(FMath::Clamp(V.Y / v, -1., 1.)); Alpha = float(a); const double st = 1 / (1 + FMath::Exp(-(FMath::Abs(a + .02) - (.275 - .03 * Flaps)) * 45)), ge = 1 - .35 * FMath::Exp(-FMath::Max(0., HeightM + 2.1) / 3.5);
	const double CL = (.31 + 5.0 * a + .62 * Flaps) * (1 - st) + st * 1.05 * FMath::Sin(2 * a), CD = .033 + .054 * CL * CL * ge + .035 * Flaps + st * 1.4 * FMath::Square(FMath::Sin(a)) + .25 * be * be; bStall = air && st > .35; const double sg = V.X < 0 ? 0 : 1;
	const FVector dir = V / v, up(FMath::Sin(a), 0, FMath::Cos(a)); const double T = Power * FMath::Min(3250., 134000 * .8 / FMath::Max(1., V.X)); /* the propeller pulls with a tail wind too */ const FVector F = up * (qd * S * CL * sg) - dir * (qd * S * CD) + FVector(0, -.35 * be * qd * S, 0) + FVector(T, 0, 0); Force(X.TransformVectorNoScale(F), C);
	const double qt = qd + (bBroken ? 0 : .45 * T / 2.84), Lr = qd * S * b * (-.089 * be - .47 * p * b / (2 * v) + .10 * r * b / (2 * v) + .178 * da * (1 - .6 * st)), My = qd * S * c * (-.89 * a - 17 * q * c / (2 * v) + .02 * Flaps) + qt * S * c * 1.28 * de, Nz = qd * S * b * (.065 * be - .115 * r * b / (2 * v)) + qt * S * b * .066 * dr;
	Box->AddTorqueInRadians(X.TransformVectorNoScale(FVector(-Lr / 1285, -My / 1825, Nz / 2667)), NAME_None, true);
	// undercarriage: springs, rolling resistance on grass, brakes, steerable nose wheel
	const FVector Wh[3] = { { 152, 0, -117 }, { -45, -128, -117 }, { -45, 128, -117 } }; OnGround = 0; bTail = false; FCollisionQueryParams Q; Q.AddIgnoredActor(this);
	for (int32 i = 0; i < 3; i++)
	{
		const FVector top = X.TransformPosition(Wh[i] + FVector(0, 0, 70)), bot = X.TransformPosition(Wh[i] - FVector(0, 0, 9)); FHitResult H; if (!GetWorld()->LineTraceSingleByChannel(H, top, bot, ECC_Visibility, Q)) continue; const FVector At = H.ImpactPoint, n = H.ImpactNormal, vp = Box->GetPhysicsLinearVelocityAtPoint(At) / 100; const double x = (bot - H.ImpactPoint).Size() / 100, k = i ? 45000 : 26000, d = i ? 5200 : 3000; const double N = FMath::Clamp(k * x + (x > .16 ? 1.6e5 * (x - .16) : 0) - d * (vp | n), 0., 45000.); if (N <= 0) continue; OnGround += 1;
		FVector f = X.GetUnitAxis(EAxis::X); if (!i) f = f.RotateAngleAxis(Y * 24 / (1 + v * .12), X.GetUnitAxis(EAxis::Z)); f = FVector::VectorPlaneProject(f, n).GetSafeNormal(); const FVector s = FVector::CrossProduct(n, f); const double mu = (i ? .045 + .42 * Stick.Brake : .045) + (GetController() ? 0 : .4); Force(n * N - f * FMath::Clamp((vp | f) * 6000, -mu * N, mu * N) - s * FMath::Clamp((vp | s) * 5000, -.75 * N, .75 * N), At);
	}
	{ // the tail end: slides over the ground instead of through it
		const FVector t = X.TransformPosition(FVector(-520, 0, 12)); FHitResult H; if (GetWorld()->LineTraceSingleByChannel(H, t + FVector(0, 0, 150), t, ECC_Visibility, Q)) { const FVector vp = Box->GetPhysicsLinearVelocityAtPoint(t) / 100, g = FVector::VectorPlaneProject(vp, H.ImpactNormal); const double N = FMath::Clamp(3e4 * (H.ImpactPoint.Z - t.Z) / 100 - 2600 * (vp | H.ImpactNormal), 0., 12000.); bTail = N > 0; Force(H.ImpactNormal * N - g.GetClampedToMaxSize(1) * .35 * N, t); }
	}
	// damage
	const FVector J = Box->GetPhysicsLinearVelocity() - Was; if (Skip <= 0 && J.Size() > 550) Break(TEXT("hard knock"), J.Size() / 100); double wl; if (W->Water(DkGeo::ToEN(C), wl) && C.Z / 100 - .8 < wl) { Break(TEXT("water"), v); const double d = FMath::Clamp(wl - (C.Z / 100 - .8), 0., 1.2); Force(FVector(0, 0, 13500 * d) - Vw * (900 * d), C); }
	if (HeightM < 14 && v > 5) { FDkRam M; M.Vel = Vw * 100; M.Dir = M.Vel.GetSafeNormal2D(); M.Pos = C; M.Ground = C.Z - 117; M.Half = 150; M.Top = 240; int32 cnt = 0; const float Kg = W->Ram(M, 215, cnt); if (Kg > 0) { const double v1 = v * Mass / (Mass + .55 * Kg); Box->SetPhysicsLinearVelocity(Vw * 100 * (v1 / v)); if (Kg > 30) Break(TEXT("house"), v); } }
}

// ------------------------------------------------------------------ boats
ADkBoat::ADkBoat() { Inside->SetRelativeLocation(FVector(-60, 50, 150)); }
void ADkBoat::Setup(const FString& K)
{
	Kind = K; if (K == TEXT("sail")) { Size = FVector(9.2, 3, .4); Mass = 3200; Vmax = 3.6f; Thrust = 1900; Body->SetStaticMesh(MeshOf(TEXT("Sailboat"))); Arm->TargetArmLength = 1500; Inside->SetRelativeLocation(FVector(-340, 0, 235)); } else if (K == TEXT("dinghy")) { Size = FVector(4.2, 1.7, .2); Mass = 280; Vmax = 6.2f; Thrust = 620; Body->SetStaticMesh(MeshOf(TEXT("Dinghy"))); Arm->TargetArmLength = 700; Inside->SetRelativeLocation(FVector(-150, 0, 120)); } else if (K == TEXT("duck")) { Size = FVector(2.7, 1.7, .22); Mass = 260; Vmax = 1.9f; Thrust = 150; Body->SetStaticMesh(DkPark::Duck(this)); Arm->TargetArmLength = 520; Inside->SetRelativeLocation(FVector(-34, 30, 118)); } else { Body->SetStaticMesh(MeshOf(TEXT("Motorboat"))); Mass = 1300; Vmax = 15.4f; Thrust = 5200; Arm->TargetArmLength = 950; }
	Box->SetBoxExtent(FVector(Size.X * 47, Size.Y * 44, 30)); Arm->SocketOffset = FVector(0, 0, K == TEXT("sail") ? 260 : 150);
}
bool ADkBoat::SeatOf(int32 I, FTransform& X) const
{
	if (Kind == TEXT("sail")) X = FTransform(FRotator(0, I ? 90 : -90, 0), FVector(-330, I ? -105 : 105, 92)); else if (Kind == TEXT("dinghy")) X = FTransform(FRotator(0, I ? 180 : 0, 0), FVector(I ? -21 : -143, 0, 32)); else if (Kind == TEXT("duck")) X = FTransform(FVector(-38, I ? -30 : 30, 36)); else X = FTransform(FVector(-51, I ? -50 : 50, 50)); return true;
}
FString ADkBoat::Prompt() const { return Kind == TEXT("duck") ? TEXT("E   Tag en tur i andeb\u00e5den") : Kind == TEXT("sail") ? TEXT("E   G\u00e5 ombord i sejlb\u00e5den") : Kind == TEXT("dinghy") ? TEXT("E   G\u00e5 ombord i jollen") : TEXT("E   G\u00e5 ombord i motorb\u00e5den"); }
void ADkBoat::Tick(float Dt) { Super::Tick(Dt); if (!bLive) { const double t = GetWorld()->GetTimeSeconds() + Id * 1.7; Body->SetRelativeLocationAndRotation(FVector(0, 0, 2.2 * FMath::Sin(t * 1.1)), FRotator(.5 * FMath::Sin(t * .9), 0, 1.1 * FMath::Sin(t * .7))); } else Body->SetRelativeLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator); }
void ADkBoat::Hud(TArray<FString>& L) const { const double v = Box->GetPhysicsLinearVelocity().Size2D() / 100; L.Add(FString::Printf(TEXT("%.0f"), v * 1.944)); L.Add(TEXT("knob")); L.Add(FString::Printf(TEXT("%.0f km/t"), v * 3.6)); L.Add(FString::Printf(TEXT("Gas %.0f %%"), Thr * 100)); L.Add(bWet ? TEXT("") : TEXT("P\u00e5 grund - R: tilbage til havnen")); L.Add(TEXT("W frem   S bak   A/D ror   C kamera   R tilbage til havnen   E g\u00e5 i land")); }
bool ADkBoat::CanLeave(FVector& At, FString& Why)
{ // step ashore: the nearest pier or dry ground within reach
	if (Kmh() > 8) { Why = TEXT("Stop b\u00e5den f\u00f8rst"); return false; } ADkWorld* W = ADkWorld::Get(this); FCollisionQueryParams Q; Q.AddIgnoredActor(this); const FVector C = GetActorLocation(); for (double r = Size.Y * 50 + 60; r < Size.X * 50 + 420; r += 50) for (int32 i = 0; i < 24; i++) { const double a = i * UE_TWO_PI / 24; const FVector P = C + FVector(FMath::Cos(a), FMath::Sin(a), 0) * r; FHitResult H; if (!GetWorld()->LineTraceSingleByChannel(H, P + FVector(0, 0, 350), P - FVector(0, 0, 200), ECC_Visibility, Q) || H.bStartPenetrating || H.ImpactNormal.Z < .75 || Cast<ADkCraft>(H.GetActor())) continue; double wl; if (W->Water(DkGeo::ToEN(P), wl) && H.ImpactPoint.Z < wl * 100 + 12) continue; At = H.ImpactPoint + FVector(0, 0, 110); return true; } if (ADkDive::Beside(this, At)) return true; /* nothing to step onto: into the water */ Why = TEXT("L\u00e6g til ved en bro eller ved land f\u00f8rst"); return false;
}
void ADkBoat::Simulate(float Dt)
{
	ADkWorld* W = ADkWorld::Get(this); const FTransform X = Box->GetComponentTransform(); const FVector C = X.GetLocation(), V = X.InverseTransformVectorNoScale(Box->GetPhysicsLinearVelocity() / 100), Om = X.InverseTransformVectorNoScale(Box->GetPhysicsAngularVelocityInRadians()); LevelT -= Dt; if (LevelT <= 0) { LevelT = .25f; double z; bWet = W->Water(DkGeo::ToEN(C), z); if (bWet) Level = float(z); }
	const bool man = GetController() != nullptr; Thr = FMath::FInterpConstantTo(Thr, man ? FMath::Clamp(Stick.Throttle - .45f * Stick.Brake, -.45f, 1.f) : 0, Dt, .9f); Rud = FMath::FInterpConstantTo(Rud, man ? Stick.Roll : 0, Dt, 1.8f); const double t = GetWorld()->GetTimeSeconds(), dr = Size.Z, m = Mass, v = V.X; int32 wet = 0;
	for (int32 i = 0; i < 4; i++) { const FVector P = X.TransformPosition(FVector((i & 1 ? 1 : -1) * Size.X * 36, (i & 2 ? 1 : -1) * Size.Y * 38, 0)); const double w = Level + .035 * FMath::Sin(t * 1.3 + P.X * .008) + .025 * FMath::Sin(t * 1.9 + P.Y * .011), d = FMath::Clamp(w - (P.Z / 100 - dr), 0., dr * 2.6); if (d <= 0) continue; wet++; const double vz = Box->GetPhysicsLinearVelocityAtPoint(P).Z / 100; Force(FVector(0, 0, m * 9.81 / 4 * d / dr - vz * m * .9), P); }
	if (!wet) return; const double k = Thrust / (Vmax * Vmax), side = m * 1.6; Force(X.TransformVectorNoScale(FVector(Thr * Thrust - k * v * FMath::Abs(v) - m * .03 * v, -side * V.Y, 0)) * FVector(1, 1, 0), C);
	const double turn = Rud * FMath::Clamp(v / (Vmax * .35), -1., 1.) * (Kind == TEXT("sail") ? .38 : .62) + Rud * FMath::Abs(Thr) * .12, plane = FMath::Clamp(v / Vmax, 0., 1.); const double tr = 2.4 * (turn - Om.Z), roll = Kind == TEXT("sail") ? 0 : -turn * plane * 1.5, pitch = Kind == TEXT("sail") ? 0 : -FMath::Sin(plane * PI) * .55; Box->AddTorqueInRadians(X.TransformVectorNoScale(FVector(roll - Om.X * 1.6, pitch - Om.Y * 1.6, tr)), NAME_None, true);
}

// ------------------------------------------------------------------ airfields and harbours
ADkSites::ADkSites() { PrimaryActorTick.bCanEverTick = true; SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root"))); Hangar = CraftMesh(TEXT("Hangar")); Sock = CraftMesh(TEXT("Windsock")); CraftMesh(TEXT("Motorboat")); CraftMesh(TEXT("Sailboat")); CraftMesh(TEXT("Dinghy")); }
void ADkSites::BeginPlay()
{
	Super::BeginPlay(); ADkWorld* W = ADkWorld::Get(this); TSharedPtr<FJsonObject> J; if (!W || !DkGeo::LoadGzJson(DkGeo::RegionDir() / TEXT("sites.json.gz"), J)) return; auto V2 = [](const TSharedPtr<FJsonValue>& v) { const auto& a = v->AsArray(); return FVector2D(a[0]->AsNumber(), a[1]->AsNumber()); }; const auto& B = J->GetArrayField(TEXT("bounds")); Bounds = FBox2D(FVector2D(B[0]->AsNumber(), B[1]->AsNumber()), FVector2D(B[2]->AsNumber(), B[3]->AsNumber()));
	for (const auto& v : J->GetArrayField(TEXT("runways"))) { const auto& o = v->AsObject(); FRunway R{ V2(o->TryGetField(TEXT("a"))), V2(o->TryGetField(TEXT("b"))), (float)o->GetNumberField(TEXT("w")), o->GetStringField(TEXT("name")), o->GetStringField(TEXT("ref")) }; Runways.Add(R); FItem I; I.Kind = 2; I.EN = R.A; I.B = R.B; I.X = R.W; Items.Add(I); }
	for (const auto& v : J->GetArrayField(TEXT("hangars"))) { const auto& o = v->AsObject(); FItem I; I.Kind = 0; I.EN = FVector2D(o->GetNumberField(TEXT("x")), o->GetNumberField(TEXT("y"))); I.Yaw = -o->GetNumberField(TEXT("yaw")); I.X = o->GetNumberField(TEXT("d")); I.Y = o->GetNumberField(TEXT("l")); Items.Add(I); }
	for (const auto& v : J->GetArrayField(TEXT("piers"))) { const auto& o = v->AsObject(); const auto& P = o->GetArrayField(TEXT("p")); for (int32 i = 0; i + 1 < P.Num(); i++) { FItem I; I.Kind = 1; I.EN = V2(P[i]); I.B = V2(P[i + 1]); I.X = o->GetNumberField(TEXT("w")); I.Y = o->GetNumberField(TEXT("z")); Items.Add(I); } }
	for (const auto& v : J->GetArrayField(TEXT("planes"))) { const auto& a = v->AsArray(); FItem I; I.Kind = 3; I.EN = V2(v); I.Yaw = -a[2]->AsNumber(); Items.Add(I); } for (const auto& v : J->GetArrayField(TEXT("boats"))) { const auto& a = v->AsArray(); FItem I; I.Kind = 4; I.EN = V2(v); I.Yaw = -a[2]->AsNumber(); I.Name = a[3]->AsString(); Items.Add(I); }
	for (const auto& v : J->GetArrayField(TEXT("places"))) { const auto& a = v->AsArray(); const FString N = a[0]->AsString(); if (!W->Nav.Places.ContainsByPredicate([&](const FDkPlace& q) { return q.Label == N; })) W->Nav.Places.Add({ N, FVector2D(a[1]->AsNumber(), a[2]->AsNumber()) }); } UE_LOG(LogTemp, Display, TEXT("DK sites: %d runways, %d things"), Runways.Num(), Items.Num());
}
void ADkSites::Solid(FItem& I, const FTransform& X, const FVector& H) { UBoxComponent* B = NewObject<UBoxComponent>(this); B->SetBoxExtent(H); B->SetCollisionProfileName(TEXT("BlockAll")); B->SetWorldTransform(X); B->SetupAttachment(RootComponent); B->RegisterComponent(); B->SetWorldTransform(X); I.Made.Add(B); }
void ADkSites::Make(FItem& I, int32 Id)
{
	ADkWorld* W = ADkWorld::Get(this); double z = 0; W->Ground(I.EN, z); I.bMade = true; auto Put = [&](UStaticMesh* M, const FTransform& X) { UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this); C->SetStaticMesh(M); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetupAttachment(RootComponent); C->RegisterComponent(); C->SetWorldTransform(X); I.Made.Add(C); };
	if (I.Kind == 0) { double lo = z; for (int32 k = 0; k < 4; k++) { double q; const double a = FMath::DegreesToRadians(-I.Yaw), sx = (k & 1 ? .5 : -.5) * I.X, sy = (k & 2 ? .5 : -.5) * I.Y; if (W->Ground(I.EN + FVector2D(FMath::Cos(a) * sx - FMath::Sin(a) * sy, FMath::Sin(a) * sx + FMath::Cos(a) * sy), q)) lo = FMath::Min(lo, q); } const FTransform X(FRotator(0, I.Yaw, 0), DkGeo::ToWorld(I.EN.X, I.EN.Y, lo), FVector(I.X, I.Y, 1)); Put(Hangar, X); Solid(I, FTransform(X.GetRotation(), X.GetLocation() + FVector(0, 0, 165)), FVector(I.X * 50, I.Y * 50, 165)); }
	else if (I.Kind == 1)
	{ // deck on posts, 60 cm over the water
		double a = I.Y, q; if (W->Water((I.EN + I.B) / 2, q)) a = q; else if (W->Water(I.EN, q)) a = q; const FVector A = DkGeo::ToWorld(I.EN.X, I.EN.Y, a + .6), B = DkGeo::ToWorld(I.B.X, I.B.Y, a + .6), d = B - A; const double L = d.Size(); if (L < 30) return; const FRotator R = d.Rotation(); const FVector s = R.RotateVector(FVector::RightVector); const FColor Wd(150, 128, 100), Pd(105, 88, 70); Put(W->BoxMesh(FVector(L + I.X * 40, I.X * 100, 9), EDkMat::Wood, Wd), FTransform(R, (A + B) / 2 - FVector(0, 0, 4.5))); Solid(I, FTransform(R, (A + B) / 2 - FVector(0, 0, 15)), FVector(L / 2 + I.X * 20, I.X * 50, 15));
		for (double t = 40; t < L; t += 400) for (int32 k = -1; k <= 1; k += 2) { const FVector p = A + R.Vector() * t + s * (k * (I.X * 50 + 8)); double g; const float len = 100 * FMath::CeilToInt(FMath::Clamp(W->Ground(DkGeo::ToEN(p), g) ? float(p.Z - g * 100) + 80 : 300.f, 200.f, 900.f) / 100); /* down into the bottom */ Put(W->BoxMesh(FVector(20, 20, len), EDkMat::Wood, Pd), FTransform(R, p + FVector(0, 0, 50 - len / 2))); }
	}
	else if (I.Kind == 2)
	{ // grass strip: white markers along the edges and a wind sock
		const FVector2D d = (I.B - I.EN).GetSafeNormal(), n(-d.Y, d.X); const double L = (I.B - I.EN).Size(); UStaticMesh* M = W->BoxMesh(FVector(90, 30, 14), EDkMat::Plaster, FColor(240, 240, 238)); const float yaw = FMath::RadiansToDegrees(FMath::Atan2(-d.Y, d.X)); auto At = [&](const FVector2D& E, float Yaw) { double g = 0; W->Ground(E, g); Put(M, FTransform(FRotator(0, Yaw, 0), DkGeo::ToWorld(E.X, E.Y, g + .05))); };
		for (double t = 0; t <= L; t += 30) for (int32 k = -1; k <= 1; k += 2) At(I.EN + d * t + n * (k * (I.X / 2 + 1)), yaw); for (int32 k = -3; k <= 3; k++) { At(I.EN + n * (k * I.X / 7), yaw); At(I.B + n * (k * I.X / 7), yaw); } const FVector2D w = I.EN + d * (L * .75) + n * (I.X / 2 + 14); double g = 0; W->Ground(w, g); Put(Sock, FTransform(FRotator(0, 35, 0), DkGeo::ToWorld(w.X, w.Y, g))); Flag = I.Made.Last();
	}
	else
	{
		FActorSpawnParameters SP; SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn; ADkCraft* C; double wl; if (I.Kind == 3) C = GetWorld()->SpawnActor<ADkPlane>(DkGeo::ToWorld(I.EN.X, I.EN.Y, z + 1.17), FRotator(0, I.Yaw, 0), SP); else { if (!W->Water(I.EN, wl)) return; ADkBoat* B = GetWorld()->SpawnActor<ADkBoat>(DkGeo::ToWorld(I.EN.X, I.EN.Y, wl), FRotator(0, I.Yaw, 0), SP); B->Setup(I.Name); C = B; } C->Id = Id; C->Bounds = Bounds; C->HomeAt = C->GetActorTransform(); I.Craft = C; Crafts.Add(C);
	}
}
void ADkSites::Tick(float Dt)
{
	Super::Tick(Dt); if (Flag.IsValid()) if (const ADkWeather* A = ADkWeather::Get(this)) { const FVector v = A->Wind(6); Flag->SetWorldRotation(FRotator(0, v.Rotation().Yaw + 4 * FMath::Sin(GetWorld()->GetTimeSeconds() * 2.3), 0)); }
	T -= Dt; if (T > 0) return; T = .1f; ADkWorld* W = ADkWorld::Get(this); if (!W) return; const FVector2D E = DkGeo::ToEN(W->View); const double t0 = FPlatformTime::Seconds();
	for (int32 i = 0; i < Items.Num(); i++)
	{
		FItem& I = Items[i]; const double d = I.Kind == 1 || I.Kind == 2 ? FMath::PointDistToSegment(FVector(E, 0), FVector(I.EN, 0), FVector(I.B, 0)) : (E - I.EN).Size(); if (!I.bMade && d < (I.Kind == 4 ? 700 : 1500)) { Make(I, i); if (FPlatformTime::Seconds() - t0 > .002) return; T = .02f; continue; }
		if (I.bMade && d > (I.Kind == 4 ? 900 : 1900)) { if (I.Craft.IsValid()) { if (I.Craft->Away() || I.Craft->GetController()) continue; Crafts.Remove(I.Craft.Get()); I.Craft->Destroy(); } for (auto& c : I.Made) if (c.IsValid()) c->DestroyComponent(); I.Made.Empty(); I.bMade = false; }
	}
}
ADkCraft* ADkSites::Near(const FVector& P) const { ADkCraft* R = nullptr; double b = 1e9; for (ADkCraft* C : Crafts) if (IsValid(C) && !C->GetController() && !C->bTaken) { FVector q; C->Box->GetClosestPointOnCollision(P, q); const double d = FVector::Dist(q, P); if (d < (C->Id >= 2800 && C->Id < 4000 ? 720 : 330) && d < b) { b = d; R = C; } } return R; }
ADkPlane* ADkSites::FirstPlane() const { for (ADkCraft* C : Crafts) if (ADkPlane* P = Cast<ADkPlane>(C)) return P; return nullptr; }
ADkBoat* ADkSites::Boat(const FString& K, const FVector2D& EN) const { ADkBoat* R = nullptr; double b = 1e9; for (ADkCraft* C : Crafts) if (ADkBoat* P = Cast<ADkBoat>(C)) if (P->Kind == K) { const double d = (DkGeo::ToEN(P->GetActorLocation()) - EN).Size(); if (d < b) { b = d; R = P; } } return R; }
