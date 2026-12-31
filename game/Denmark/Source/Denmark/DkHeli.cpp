#include "DkHeli.h"
#include "DkBreak.h"
#include "DkGame.h"
#include "DkGeo.h"
#include "DkMesh.h"
#include "DkPeople.h"
#include "DkWeather.h"
#include "DkWorld.h"
#include "Camera/CameraComponent.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/SpringArmComponent.h"

static FColor HelCol(int32 r, int32 g, int32 b) { return FLinearColor::FromSRGBColor(FColor(r, g, b)).ToFColor(false); }
/** A sheet from a formula, facing away from Mid; centimetres. */
static void HelSheet(FDkSection& D, int32 Nu, int32 Nv, const FVector& Mid, TFunctionRef<FVector(float, float)> P, TFunctionRef<FColor(float, float)> C)
{
	const int32 o = D.P.Num(); TArray<FVector> Q; for (int32 j = 0; j <= Nv; j++) for (int32 i = 0; i <= Nu; i++) Q.Add(P(float(i) / Nu, float(j) / Nv)); auto I = [&](int32 i, int32 j) { return j * (Nu + 1) + i; }; const bool shut = (Q[I(0, Nv / 2)] - Q[I(Nu, Nv / 2)]).Size() < .02; double out = 0; TArray<FVector> N;
	for (int32 j = 0; j <= Nv; j++) for (int32 i = 0; i <= Nu; i++) { const FVector du = Q[I(i < Nu ? i + 1 : shut ? 1 : Nu, j)] - Q[I(i ? i - 1 : shut ? Nu - 1 : 0, j)], dv = Q[I(i, FMath::Min(Nv, j + 1))] - Q[I(i, FMath::Max(0, j - 1))]; FVector n = FVector::CrossProduct(du, dv).GetSafeNormal(); if (n.IsZero()) n = (Q[I(i, j)] - Mid).GetSafeNormal(); else out += n | (Q[I(i, j)] - Mid).GetSafeNormal(); N.Add(n); }
	for (int32 j = 0; j <= Nv; j++) for (int32 i = 0; i <= Nu; i++) { FVector n = N[I(i, j)] * (out < 0 ? -1 : 1); D.P.Add(FVector3f(Q[I(i, j)])); D.N.Add(FVector3f(n)); D.T.Add(FVector3f(FVector::CrossProduct(FMath::Abs(n.Z) < .9 ? FVector::UpVector : FVector::ForwardVector, n).GetSafeNormal())); D.UV.Add(FVector2f(float(i) / Nu, float(j) / Nv)); D.UV1.Add(FVector2f::ZeroVector); D.C.Add(C(float(i) / Nu, float(j) / Nv)); }
	auto T = [&](int32 x, int32 y, int32 z) { const FVector3f f = FVector3f::CrossProduct(D.P[y] - D.P[x], D.P[z] - D.P[x]); if (f.SizeSquared() < 1e-10f) return; if ((f | (D.N[x] + D.N[y] + D.N[z])) > 0) Swap(y, z); D.I.Append({ x, y, z }); }; for (int32 j = 0; j < Nv; j++) for (int32 i = 0; i < Nu; i++) { T(o + I(i, j), o + I(i + 1, j), o + I(i + 1, j + 1)); T(o + I(i, j), o + I(i + 1, j + 1), o + I(i, j + 1)); }
}
static void HelTube(FDkSection& D, const TArray<FVector>& P, float R0, float R1, FColor C)
{
	FVector m(0); for (const FVector& p : P) m += p / P.Num(); auto At = [&](float t) { const float x = FMath::Clamp(t, 0.f, 1.f) * (P.Num() - 1); const int32 i = FMath::Min(int32(x), P.Num() - 2); return FMath::Lerp(P[i], P[i + 1], x - i); };
	for (int32 i = 0; i + 1 < P.Num(); i++) { const FVector a = P[i], b = P[i + 1], d = (b - a).GetSafeNormal(), s = FVector::CrossProduct(d, FMath::Abs(d.Z) < .9 ? FVector::UpVector : FVector::RightVector).GetSafeNormal(), u = FVector::CrossProduct(d, s); const float ra = FMath::Lerp(R0, R1, float(i) / (P.Num() - 1)), rb = FMath::Lerp(R0, R1, float(i + 1) / (P.Num() - 1)); HelSheet(D, 14, 5, (a + b) / 2, [&](float q, float v) { const float t = FMath::Clamp((v - .2f) / .6f, 0.f, 1.f), r = v <= 0 || v >= 1 ? .01f : FMath::Lerp(ra, rb, t); return FMath::Lerp(a, b, t) + (s * FMath::Cos(q * UE_TWO_PI) + u * FMath::Sin(q * UE_TWO_PI)) * r; }, [&](float, float) { return C; }); }
}
static void HelBox(FDkSection& D, const FVector& C, const FVector& H, FColor K, const FQuat& Q = FQuat::Identity)
{
	for (int32 a = 0; a < 3; a++) for (int32 s = -1; s <= 1; s += 2) { FVector n(0), u(0), v(0); n[a] = s; u[(a + 1) % 3] = 1; v[(a + 2) % 3] = 1; HelSheet(D, 1, 1, C, [&](float x, float y) { return C + Q.RotateVector((n + u * (x * 2 - 1) + v * (y * 2 - 1)) * H); }, [&](float, float) { return K; }); }
}
UStaticMesh* ADkHeli::Shape(const UObject* Cx, bool bRotor)
{
	static TWeakObjectPtr<UStaticMesh> Kept[2]; if (UStaticMesh* S = Kept[bRotor].Get()) return S; ADkWorld* W = ADkWorld::Get(Cx); if (!W) return nullptr; FDkMeshes M; FDkSection &Paint = M.FindOrAdd(EDkMat::Trim), &Mt = M.FindOrAdd(EDkMat::Metal), &Gl = M.FindOrAdd(EDkMat::Glass); const FColor red = HelCol(196, 32, 30), wh = HelCol(236, 236, 230), dk = HelCol(38, 40, 44), al = HelCol(168, 172, 176);
	if (bRotor)
	{ // about its own hub
		for (int32 s = -1; s <= 1; s += 2) { HelBox(Mt, FVector(s * 255, 0, 0), FVector(232, 11, 1.6), dk, FQuat::Identity); HelBox(Mt, FVector(s * 478, 0, .2), FVector(10, 11.2, 1.7), HelCol(230, 190, 40)); } HelBox(Mt, FVector(0, 0, -2), FVector(30, 8, 5), al); HelTube(Mt, { FVector(0, 0, -14), FVector(0, 0, 8) }, 9, 6, al);
	}
	else
	{
		auto Hull = [](float x, float a) { const float t = FMath::Clamp((x + 172) / 372, 0.f, 1.f), q = FMath::Pow(FMath::Max(0.f, 1 - FMath::Pow(FMath::Abs(2 * t - 1), 2.7f)), .5f), c = FMath::Cos(a), s = FMath::Sin(a); auto P = [](float v) { return FMath::Sign(v) * FMath::Pow(FMath::Abs(v), .8f); }; return FVector(x, 74 * q * P(c), 12 + (s > 0 ? 80 : 66) * q * P(s) - 8 * FMath::Square(t) * (s > 0)); };
		const FVector mid(14, 0, 12); auto Strip = [&](FDkSection& D, float x0, float x1, float a0, float a1, float out, FColor C) { HelSheet(D, 26, 22, mid, [&](float u, float v) { const FVector p = Hull(FMath::Lerp(x0, x1, v), FMath::DegreesToRadians(FMath::Lerp(a0, a1, u))); return p + (p - mid).GetSafeNormal() * out; }, [&](float, float) { return C; }); };
		Strip(Paint, -172, 200, -182, -12, 0, red); Strip(Paint, -172, 200, -12, 8, 0, wh); Strip(Paint, -172, 200, 172, 192, 0, wh); /* belly, and the band round it */ Strip(Paint, -172, -28, 8, 172, 0, red); Strip(Gl, -28, 200, 8, 172, 0, FColor::White); Strip(Paint, 44, 52, 8, 172, 1.2f, red); Strip(Paint, -30, -24, 8, 172, 1.2f, dk); Strip(Paint, 48, 199, 87.5f, 92.5f, 1.2f, red); // glass in front, with its posts
		HelTube(Paint, { FVector(-130, 0, 34), FVector(-300, 0, 46), FVector(-470, 0, 56), FVector(-640, 0, 64) }, 27, 9, red); HelTube(Paint, { FVector(-60, 0, 78), FVector(0, 0, 96), FVector(-20, 0, 118) }, 34, 15, red); HelTube(Mt, { FVector(0, 0, 100), FVector(0, 0, 168) }, 6, 5, al);
		HelBox(Paint, FVector(-640, 0, 110), FVector(20, 2.4, 52), red, FRotator(18, 0, 0).Quaternion()); HelBox(Paint, FVector(-632, 0, 36), FVector(15, 2.2, 30), wh, FRotator(-22, 0, 0).Quaternion()); HelBox(Paint, FVector(-560, 0, 60), FVector(20, 62, 2), wh); HelTube(Mt, { FVector(-640, 0, 66), FVector(-640, -20, 66) }, 5, 5, al); for (int32 s = -1; s <= 1; s += 2) HelBox(Mt, FVector(-640 + s * 26, -20, 66 + s * 26), FVector(38, 1, 6), dk, FRotator(45, 0, 0).Quaternion());
		for (int32 s = -1; s <= 1; s += 2) { HelTube(Mt, { FVector(-140, s * 96, -92), FVector(40, s * 96, -92), FVector(150, s * 96, -91), FVector(178, s * 96, -82), FVector(194, s * 96, -66) }, 4.5f, 4.5f, dk); for (float x : { -70.f, 85.f }) HelTube(Mt, { FVector(x, s * 30, -44), FVector(x, s * 70, -62), FVector(x, s * 96, -90) }, 4, 4, dk); HelBox(Paint, FVector(28, s * 32, -36), FVector(24, 23, 7), dk); HelBox(Paint, FVector(0, s * 32, 6), FVector(6, 23, 38), dk, FRotator(12, 0, 0).Quaternion()); }
	}
	UStaticMesh* S = NewObject<UStaticMesh>(W, NAME_None, RF_Transient); S->NeverStream = true; for (const auto& K : M) if (K.Value.I.Num()) { FStaticMaterial Q(W->Mat(K.Key), DkMatName(K.Key)); Q.UVChannelData = FMeshUVChannelInfo(1.f); S->GetStaticMaterials().Add(Q); } for (auto It = M.CreateIterator(); It; ++It) if (!It->Value.I.Num()) It.RemoveCurrent(); TArray<EDkMat> Sl; DkFillMesh(S, { &M }, Sl); S->AddToRoot(); Kept[bRotor] = S; return S;
}
ADkHeli::ADkHeli()
{
	Mass = 850; Box->SetBoxExtent(FVector(150, 96, 94)); Rotor = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Rotor")); Rotor->SetupAttachment(Box); Rotor->SetRelativeLocation(FVector(0, 0, 172)); Rotor->SetCollisionEnabled(ECollisionEnabled::NoCollision); Arm->TargetArmLength = 1250; Arm->SocketOffset = FVector(0, 0, 220); Inside->SetRelativeLocation(FVector(48, -32, 52));
}
void ADkHeli::BeginPlay() { Super::BeginPlay(); Body->SetStaticMesh(Shape(this, false)); Rotor->SetStaticMesh(Shape(this, true)); }
FString ADkHeli::Prompt() const { return TEXT("E   S\u00e6t dig ind i helikopteren"); }
void ADkHeli::Home() { Turn = 0; Want = FVector::ZeroVector; Super::Home(); }
bool ADkHeli::CanLeave(FVector& At, FString& Why) { if (Kmh() > 6 || !bDown && !bBroken) { Why = TEXT("Land helikopteren f\u00f8rst"); return false; } At = GetActorLocation() - GetActorRightVector().GetSafeNormal2D() * 190 + FVector(0, 0, 30); return true; }
void ADkHeli::Break(const TCHAR* Why, float S) { if (bBroken) return; bBroken = true; UE_LOG(LogTemp, Display, TEXT("DK heli broken: %s at %.1f m/s, %.1f m over ground"), Why, S, HeightM); if (S > 9) if (ADkPeople* A = ADkPeople::Get(this)) A->Crash(GetActorLocation()); }
void ADkHeli::Tick(float Dt)
{
	Super::Tick(Dt); const bool on = bLive && GetController() && !bBroken; Turn = FMath::FInterpConstantTo(Turn, on ? 1 : 0, Dt, on ? .3f : .22f); Spin = FMath::Fmod(Spin + Turn * 2100 * Dt, 360.f); Rotor->SetRelativeRotation(FRotator(0, Spin, 0));
}
void ADkHeli::Hud(TArray<FString>& L) const
{
	const FVector V = Box->GetPhysicsLinearVelocity(); L.Add(FString::Printf(TEXT("%.0f"), bLive ? V.Size2D() * .036 : 0.)); L.Add(TEXT("km/t")); L.Add(FString::Printf(TEXT("%.0f m over jorden   %+.1f m/s"), FMath::Max(0.f, HeightM), bLive ? V.Z / 100 : 0.)); L.Add(FString::Printf(TEXT("Rotor %.0f %%"), Turn * 100)); L.Add(bBroken ? TEXT("Helikopteren er smadret - R: ny helikopter") : TEXT("")); L.Add(TEXT("W/S op og ned   Pil op/ned: frem og tilbage   Pil h\u00f8jre/venstre: til siden   A/D drej   Slip: st\u00e5 stille i luften   C kamera"));
}
void ADkHeli::Simulate(float Dt)
{
	ADkWorld* W = ADkWorld::Get(this); if (!W) return; const FTransform X = Box->GetComponentTransform(); const FVector C = X.GetLocation(), V = Box->GetPhysicsLinearVelocity() / 100, Om = Box->GetPhysicsAngularVelocityInRadians(), Up = X.GetUnitAxis(EAxis::Z); double gz = 0; W->Ground(DkGeo::ToEN(C), gz); HeightM = float(C.Z / 100 - .94 - gz); FHitResult H; FCollisionQueryParams Q; Q.AddIgnoredActor(this); bDown = GetWorld()->LineTraceSingleByChannel(H, C, C - FVector(0, 0, 118), ECC_Visibility, Q); if (bDown) HeightM = 0;
	const ADkWeather* Wx = ADkWeather::Get(this); const FVector Air = V - (Wx ? Wx->Wind(HeightM) * .3 : FVector::ZeroVector); Force(-Air * Air.Size() * 1.1, C); // the air holds it back
	if (Turn > .85f && !bBroken && GetController() && !(bDown && Stick.Throttle <= 0))
	{ // what is asked for, then the tilt that gives it: all force comes from the rotor, along its own axis
		const double y = FMath::DegreesToRadians(X.Rotator().Yaw); const FVector f(FMath::Cos(y), FMath::Sin(y), 0), r(-f.Y, f.X, 0); FVector want = f * (Stick.Pitch > 0 ? 44. : 12.) * Stick.Pitch + r * 12 * Stick.Roll; want.Z = Stick.Throttle > 0 ? 7 * Stick.Throttle : (HeightM < 8 ? 2. : 6.) * Stick.Throttle; if (bDown) want.X = want.Y = 0; Want = FMath::VInterpConstantTo(Want, want, Dt, 9);
		FVector a = (Want - V) * .9; a.Z = 0; a = a.GetClampedToMaxSize(6.4) + Air * Air.Size() * 1.1 / Mass * FVector(1, 1, 0); a = a.GetClampedToMaxSize(7.2); const double az = FMath::Clamp((Want.Z - V.Z) * 1.8, -4., 5.), T = FMath::Clamp(Mass * (9.81 + az) / FMath::Max(.6, Up.Z), 0., Mass * 17.); Force(Up * T, C);
		const FVector to = (a + FVector(0, 0, 9.81)).GetSafeNormal(), e = FVector::CrossProduct(Up, to); Box->AddTorqueInRadians(e * 9 - FVector(Om.X, Om.Y, 0) * 5 + FVector(0, 0, (Stick.Yaw * 1.3 - Om.Z) * 4), NAME_None, true);
	}
	else if (!bDown) Force(Up * Mass * (bBroken ? 1.5 : 7.5 * Turn), C); // no longer flown: it comes down, not like a stone
	const FVector J = Box->GetPhysicsLinearVelocity() - Was; if (Skip <= 0 && J.Size() > 520) Break(TEXT("hard knock"), J.Size() / 100); double wl; if (W->Water(DkGeo::ToEN(C), wl) && C.Z / 100 - .6 < wl) { Break(TEXT("water"), V.Size()); const double d = FMath::Clamp(wl - (C.Z / 100 - .6), 0., 1.2); Force(FVector(0, 0, 11500 * d) - V * (900 * d), C); }
	const double v = V.Size(); if (HeightM < 40 && V.Size2D() > 4) { FDkRam M; M.Vel = V * 100; M.Dir = M.Vel.GetSafeNormal2D(); M.Pos = C; M.Ground = C.Z - 94; M.Half = 110; M.Top = 200; int32 cnt = 0; const float Kg = W->Ram(M, 200, cnt); if (Kg > 30) { Box->SetPhysicsLinearVelocity(V * 100 * (Mass / (Mass + .55 * Kg))); Break(TEXT("house"), v); } }
}

int32 DkMade::Free(const ADkSites* S, int32 K) { for (int32 t = 0; t < 900; t++) { const int32 i = 2000 + K * 400 + FMath::RandRange(0, 399); if (!S->Crafts.ContainsByPredicate([&](const ADkCraft* C) { return IsValid(C) && C->Id == i; })) return i; } return -1; }
ADkCraft* DkMade::Make(UWorld* W, int32 Id, const FVector& At, const FRotator& R)
{
	const int32 K = KindOf(Id); const auto* PC = Cast<ADkPlayerController>(W->GetFirstPlayerController()); if (K < 0 || !PC || !PC->Sites) return nullptr; FActorSpawnParameters SP; SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn; ADkCraft* C; if (K == Plane) C = W->SpawnActor<ADkPlane>(At, R, SP); else if (K == Heli) C = W->SpawnActor<ADkHeli>(At, R, SP); else { ADkBoat* B = W->SpawnActor<ADkBoat>(At, R, SP); B->Setup(K == Sail ? TEXT("sail") : K == Dinghy ? TEXT("dinghy") : TEXT("motor")); C = B; }
	C->Id = Id; C->HomeAt = C->GetActorTransform(); PC->Sites->Crafts.Add(C); return C;
}
