#include "DkPeople.h"
#include "DkDig.h"
#include "DkShip.h"
#include "DkPolice.h"
#include "DkLife.h"
#include "DkAnim.h"
#include "Animation/AnimSequence.h"
#include "Components/AudioComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Animation/MorphTarget.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "DkGeo.h"
#include "DkPawns.h"
#include "DkWorld.h"
#include "Dom/JsonObject.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Misc/FileHelper.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Sound/SoundWaveProcedural.h"

FDkTalk& FDkTalk::Get() { static FDkTalk T = Read(DkGeo::DataDir() / TEXT("npc")); return T; }
FDkTalk& FDkTalk::At(const FVector& P)
{
	static const FString Test = [] { FString L; FParse::Value(FCommandLine::Get(), TEXT("DkLand="), L); return L; }(); const FString Land = Test.IsEmpty() ? DkGeo::Land(DkGeo::ToEN(P)) : Test; const FString S = Land.IsEmpty() ? FString(TEXT("da")) : DkGeo::Speech(Land); if (S == TEXT("da")) return Get();
	static TMap<FString, TUniquePtr<FDkTalk>> Of; TUniquePtr<FDkTalk>* T = Of.Find(S); if (!T) { const FString D = DkGeo::DataDir() / TEXT("npc") / S; T = &Of.Add(S, FPaths::FileExists(D / TEXT("talk.json")) ? MakeUnique<FDkTalk>(Read(D)) : nullptr); } return *T && (*T)->Say.Num() ? **T : Get();
}
const TArray<FDkLine>* FDkTalk::Lines(const FVector& P, const FString& K) { const TArray<FDkLine>* L = At(P).Say.Find(K); return L && L->Num() ? L : Get().Say.Find(K); }
FDkTalk FDkTalk::Read(const FString& D)
{
	FDkTalk T; FString s; TSharedPtr<FJsonObject> J; if (!FFileHelper::LoadFileToString(s, *(D / TEXT("talk.json"))) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(s), J) || !J) { UE_LOG(LogTemp, Error, TEXT("DK no talk.json in %s"), *D); return T; }
	for (const auto& a : J->GetArrayField(TEXT("ask"))) { const auto& q = a->AsArray(); T.Ask.Add({ q[0]->AsString(), q[1]->AsString() }); } const TArray<TSharedPtr<FJsonValue>>* Nm = nullptr; if (J->TryGetArrayField(TEXT("names"), Nm)) for (const auto& n : *Nm) T.Names.Add(n->AsString());
	for (const auto& k : J->GetObjectField(TEXT("say"))->Values) for (const auto& v : k.Value->AsArray())
	{
		FDkLine L; L.Text = v->AsObject()->GetStringField(TEXT("t")); v->AsObject()->TryGetStringField(TEXT("d"), L.Da); TArray<uint8> W; if (!FFileHelper::LoadFileToArray(W, *(D / v->AsObject()->GetStringField(TEXT("f")))) || W.Num() < 48) continue; L.Rate = *(int32*)&W[24]; int32 i = 12; while (i + 8 < W.Num() && FMemory::Memcmp(&W[i], "data", 4)) i += 8 + *(int32*)&W[i + 4]; if (i + 8 >= W.Num()) continue; const int32 n = FMath::Min(*(int32*)&W[i + 4], W.Num() - i - 8) & ~1; L.Pcm.Append(&W[i + 8], n); L.Len = n / 2.f / L.Rate;
		const int16* p = (const int16*)L.Pcm.GetData(); const int32 h = L.Rate / 50; for (int32 q = 0; q + h <= n / 2; q += h) { double e = 0; for (int32 z = 0; z < h; z++) e += double(p[q + z]) * p[q + z]; L.Loud.Add(FMath::Clamp(FMath::Sqrt(e / h) / 7000., 0., 1.)); } T.Say.FindOrAdd(FString(*k.Key)).Add(MoveTemp(L));
	}
	int32 n = 0; for (const auto& k : T.Say) n += k.Value.Num(); UE_LOG(LogTemp, Display, TEXT("DK talk: %d lines, %d questions from %s"), n, T.Ask.Num(), *FPaths::GetCleanFilename(D)); return T;
}

ADkPerson::ADkPerson()
{
	PrimaryActorTick.bCanEverTick = true; Cap = CreateDefaultSubobject<UCapsuleComponent>(TEXT("Cap")); RootComponent = Cap; Cap->InitCapsuleSize(26, 90); Cap->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics); Cap->SetCollisionObjectType(ECC_Pawn); Cap->SetCollisionResponseToAllChannels(ECR_Ignore); Cap->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	Mesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Mesh")); Mesh->SetupAttachment(Cap); Mesh->SetRelativeLocationAndRotation(FVector(0, 0, -90), FRotator(0, -90, 0)); Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision); Mesh->bEnableUpdateRateOptimizations = true; 
	Voice = CreateDefaultSubobject<UAudioComponent>(TEXT("Voice")); Voice->SetupAttachment(Cap); Voice->SetRelativeLocation(FVector(10, 0, 72)); Voice->bAutoActivate = false; Voice->bOverrideAttenuation = true; Voice->AttenuationOverrides.bSpatialize = true; Voice->AttenuationOverrides.bAttenuate = true; Voice->AttenuationOverrides.AttenuationShapeExtents = FVector(260); Voice->AttenuationOverrides.FalloffDistance = 3200;
}
FString ADkPerson::Name() const { if (bCop) return TEXT("Betjenten"); static const TCHAR* N[] = { TEXT("B\u00f8rge"), TEXT("Kaj"), TEXT("Poul Erik"), TEXT("Svend"), TEXT("Verner"), TEXT("Bent"), TEXT("Jens Ole"), TEXT("Frede") }; const TArray<FString>& O = FDkTalk::At(GetActorLocation()).Names; return O.Num() ? O[Who % O.Num()] : FString(N[Who % 8]); }
void ADkPerson::Anim(const TCHAR* N, float Rate) { Act = N; ActRate = Rate; }
FVector2D ADkPerson::Point(float s, FVector2D* Dir) const
{ // a point on the pavement: the street line moved sideways by half the width and a bit
	const FDkEdge& E = ADkWorld::Get(this)->Nav.Edges[Edge]; float a = FMath::Clamp(bFwd ? s : E.Len - s, 0.f, E.Len); for (int32 i = 0; i + 1 < E.P.Num(); i++) { const FVector2D d = E.P[i + 1] - E.P[i]; const float l = d.Size(); if (a > l && i + 2 < E.P.Num()) { a -= l; continue; } const FVector2D u = (l > .01f ? d / l : FVector2D(1, 0)) * (bFwd ? 1 : -1); if (Dir) *Dir = u; const float o = E.bCar ? E.Width / 2 + Off : FMath::Min(Off, .5f); return E.P[i] + d.GetSafeNormal() * FMath::Min(a, l) + FVector2D(u.Y, -u.X) * o; } return E.P[0];
}
bool ADkPerson::Free(const FVector2D& P) const
{ // room for a body here? (fences, hedges, walls, houses, parked things)
	double z; if (!ADkWorld::Get(this)->Ground(P, z)) return true; if (const ADkDig* G = ADkDig::Get(this)) if (G->Open(P)) return false; FCollisionQueryParams Q; Q.AddIgnoredActor(this); if (const APlayerController* PC = GetWorld()->GetFirstPlayerController()) if (PC->GetPawn()) Q.AddIgnoredActor(PC->GetPawn()); return !GetWorld()->OverlapAnyTestByObjectType(DkGeo::ToWorld(P.X, P.Y, z) + FVector(0, 0, 95), FQuat::Identity, FCollisionObjectQueryParams(FCollisionObjectQueryParams::AllStaticObjects), FCollisionShape::MakeCapsule(30, 55), Q);
}
bool ADkPerson::Clear(float s) { static const float O[] = { 1.05f, .5f, 0.f, -.6f, 1.8f }; for (float o : O) { Off = o; if (Free(Point(s))) return true; } return false; }
void ADkPerson::Setup(int32 InWho, int32 Look, int32 InEdge, float At, bool bForward)
{
	Who = InWho; Edge = InEdge; S = At; bFwd = bForward; R.Initialize(InWho * 977 + 13); static const TCHAR* L[] = { TEXT("p03"), TEXT("p05"), TEXT("p14"), TEXT("p13"), TEXT("p08"), TEXT("p12") }; const FString n = FString::Printf(TEXT("/Game/People/SK_%s.SK_%s"), L[Look % 6], L[Look % 6]); USkeletalMesh* M = LoadObject<USkeletalMesh>(nullptr, *n); if (!M) { UE_LOG(LogTemp, Error, TEXT("DK missing %s"), *n); return; } Mesh->SetSkeletalMesh(M);
	static const float P[] = { .9f, 1.02f, .94f, .86f, .98f, 1.06f, 1.f, .88f }; Pitch = P[Who % 8]; for (UMorphTarget* T : M->GetMorphTargets()) if (T && T->GetName().EndsWith(TEXT("VI_10_aa"))) { Jaw = T->GetFName(); break; }
	static bool once = false; if (!once) { once = true; FString Q; for (UMorphTarget* T : M->GetMorphTargets()) Q += T->GetName() + TEXT(" "); UE_LOG(LogTemp, Display, TEXT("DK person height %.0f cm, mouth %s, morphs %d: %s"), M->GetBounds().BoxExtent.Z * 2, *Jaw.ToString(), M->GetMorphTargets().Num(), *Q.Left(500)); }
	if (!ADkWorld::Get(this)->Nav.Edges.IsValidIndex(Edge)) return; /* at sea: somebody who only stands */ bStuck = !Clear(S); FVector2D d; const FVector2D p = Point(S, &d); double z = 0; ADkWorld::Get(this)->Ground(p, z); Yaw = FMath::RadiansToDegrees(FMath::Atan2(-d.Y, d.X)); SetActorLocationAndRotation(DkGeo::ToWorld(p.X, p.Y, z) + FVector(0, 0, 90), FRotator(0, Yaw, 0)); Anim(TEXT("walk"));
}
void ADkPerson::Stand(int32 InWho, int32 Look, const FVector& Feet, float InYaw)
{ InWho &= 0x7fffffff; Look &= 0x7fffffff; /* both come from hashes and pick from lists */ // somebody who stays where they are, such as a shopkeeper
	Setup(InWho, Look, 0, 0, true); bPost = true; bStuck = false; Yaw = PostYaw = InYaw; SetActorLocationAndRotation(Feet + FVector(0, 0, 90), FRotator(0, InYaw, 0)); Anim(TEXT("idle"));
}
void ADkPerson::Say(const FString& K, int32 Pick)
{
	const auto* L = FDkTalk::Lines(GetActorLocation(), K); if (!L || !L->Num()) return; int32 i = Pick; if (i < 0) { i = R.RandRange(0, L->Num() - 1); if (const int32* o = Last.Find(K)) if (*o == i) i = (i + 1) % L->Num(); } i %= L->Num(); Last.Add(K, i); Line = &(*L)[i]; LineT = 0; Voice->Stop(); USoundWaveProcedural* W = NewObject<USoundWaveProcedural>(this); W->SetSampleRate(Line->Rate); W->NumChannels = 1; W->Duration = INDEFINITELY_LOOPING_DURATION; W->SoundGroup = SOUNDGROUP_Voice; W->bLooping = false; W->QueueAudio(Line->Pcm.GetData(), Line->Pcm.Num()); Voice->SetSound(W); Voice->SetPitchMultiplier(Pitch); Voice->Play();
	Anim(K == TEXT("crash") || K == TEXT("close") ? TEXT("angry") : i % 2 ? TEXT("talk1") : TEXT("talk2")); UE_LOG(LogTemp, Display, TEXT("DK %s says (%s, %.1f s, sound %s): %s"), *Name(), *K, Line->Len / Pitch, Voice->IsPlaying() ? TEXT("on") : TEXT("off"), *Line->Text);
}
void ADkPerson::NextEdge()
{
	const FDkNav& N = ADkWorld::Get(this)->Nav; const FDkEdge& E = N.Edges[Edge]; const int32 n = bFwd ? E.B : E.A; TArray<int32> C; if (N.Out.IsValidIndex(n)) for (int32 e : N.Out[n]) if (N.Edges.IsValidIndex(e) && e != Edge && !N.Edges[e].bRoundabout && N.Edges[e].Speed <= 60 && !N.NoFoot(e) && N.Edges[e].Len > 4) C.Add(e); S = 0; if (!C.Num() || R.FRand() < .1f) { bFwd = !bFwd; return; } const int32 e = C[R.RandRange(0, C.Num() - 1)]; bFwd = N.Edges[e].A == n; Edge = e;
}
void ADkPerson::Dodge(const FVector& From, const FVector& V)
{
	const double t = GetWorld()->GetTimeSeconds(); if (t < DodgeT + 2.5) return; DodgeT = t; const FVector d = V.GetSafeNormal2D(), q = GetActorLocation() - From; const double s = FVector::CrossProduct(d, q).Z; DodgeV = FVector(-d.Y, d.X, 0) * (s >= 0 ? 1 : -1) * 420; Say(TEXT("close"));
}
void ADkPerson::Tick(float Dt)
{
	Super::Tick(Dt); if (bDown) { DownT += Dt; const FVector P = Mesh->GetBoneLocation(Mesh->GetBoneName(1)); if ((Smear -= Dt) <= 0 && DownT < 8) { Smear = .16f; const FVector v = Mesh->GetPhysicsLinearVelocity(); FHitResult H; if (v.Size() > 90 && GetWorld()->LineTraceSingleByObjectType(H, P + FVector(0, 0, 20), P - FVector(0, 0, 60), FCollisionObjectQueryParams(ECC_WorldStatic))) if (ADkGore* G = ADkGore::Get(this)) G->Mark(H.ImpactPoint, -H.ImpactNormal, v.GetSafeNormal(), FMath::FRandRange(18.f, 42.f), true); } if (DownT > 5 && DownT - Dt <= 5) if (ADkGore* G = ADkGore::Get(this)) { FHitResult H; if (GetWorld()->LineTraceSingleByObjectType(H, P + FVector(0, 0, 20), P - FVector(0, 0, 90), FCollisionObjectQueryParams(ECC_WorldStatic))) G->Mark(H.ImpactPoint, -H.ImpactNormal, FVector::ForwardVector, 75, false); } if (P.Z < -20000 || DownT > 180) bStuck = true; return; }
	ADkWorld* W = ADkWorld::Get(this); if (!W || Edge < 0) return; const double t = GetWorld()->GetTimeSeconds(); FVector L = GetActorLocation(); float want = Yaw;
	if (Line) { LineT += Dt; if (LineT * Pitch > Line->Len + .25f) { Line = nullptr; Voice->Stop(); } } const float m = Line && Line->Loud.Num() ? Line->Loud[FMath::Clamp(int32(LineT * Pitch * 50), 0, Line->Loud.Num() - 1)] * (LineT * Pitch < Line->Len) : 0; Mouth = FMath::FInterpTo(Mouth, m, Dt, 22); if (!Jaw.IsNone()) Mesh->SetMorphTarget(Jaw, FMath::Clamp(Mouth * 1.1f, 0.f, 1.f));
	if (t < DodgeT + .55) { L += DodgeV * Dt; Anim(TEXT("run"), 1.2f); want = DodgeV.Rotation().Yaw; }
	else if (!bCop && (bChat || Line || t < DodgeT + 3)) { if (!LookAt.IsZero() && !bSit) want = (LookAt - L).Rotation().Yaw; if (!Line) Anim(bChat ? TEXT("listen") : TEXT("idle")); }
	else if (bCrew) { const FVector d = CrewTo - L; const double far = d.Size2D(); if (far > 12) { FVector s = d.GetSafeNormal2D() * FMath::Min(far, double(CrewV * Dt)); const double full = s.Size2D(); if (bCop) { s = Slide(L, s); Blocked = s.Size2D() < full * .3 ? Blocked + Dt : 0; } L += s; want = (bCop && s.Size2D() > full * .3 ? s : d).Rotation().Yaw; Anim(CrewV > 250 ? TEXT("run") : TEXT("walk"), 1.05f); } else { want = (CrewLook - L).Rotation().Yaw; Anim(CrewAct); } }
	else if (bPost) { want = PostYaw; Anim(Who % 2 ? TEXT("idle") : TEXT("idle2")); }
	else if (Pause > 0) { Pause -= Dt; Anim(Who % 2 ? TEXT("idle") : TEXT("idle2")); }
	else
	{
		LookAt = FVector::ZeroVector; float v = 1.15f + .05f * (Who % 5); if (const ADkShips* Sh = ADkShips::Get(this)) { const FVector2D me = DkGeo::ToEN(L); if (!Sh->Up(me, L.Z, 12)) {} else if (Sh->Closed(me, 4)) { if (Sh->Open(me)) bStuck = true; else v *= 2.3f; } /* hurry off the bridge */ else if (Sh->Closed(Point(FMath::Min(S + 2, W->Nav.Edges[Edge].Len)), 7)) v = 0; } S += v * Dt; if (S > W->Nav.Edges[Edge].Len) { NextEdge(); if (R.FRand() < .25f) Pause = R.FRandRange(4, 14); } Peek -= Dt; if (Peek < 0) { Peek = .35f; const float n = FMath::Min(S + .8f, W->Nav.Edges[Edge].Len); if (!Clear(n)) { if (!Free(DkGeo::ToEN(L))) bStuck = true; S = W->Nav.Edges[Edge].Len - S; bFwd = !bFwd; } } const FVector2D p = Point(S), e = DkGeo::ToEN(L); FVector2D d = p - e; const double far = d.Size(); if (far > 6) S -= v * Dt; const FVector2D st = far > .001 ? d / far * FMath::Min(far, double(v * 1.35f * Dt)) : FVector2D::ZeroVector; L += FVector(st.X, -st.Y, 0) * 100; if (st.Size() > .2 * v * Dt) want = FMath::RadiansToDegrees(FMath::Atan2(-st.Y, st.X)); Anim(TEXT("walk"), v / 1.25f);
	}
	double z = 0; if (!bPost && W->Ground(DkGeo::ToEN(L), z))
	{ // paving lies up to a kerb's height over the bare terrain, so feel for the surface itself
		if ((SoleT -= Dt) <= 0) { SoleT = .06f; FHitResult H; const ADkDig* Dg = ADkDig::Get(this); const float low = Dg && Dg->Open(DkGeo::ToEN(L)) ? 1200 : 60; Sole = GetWorld()->LineTraceSingleByObjectType(H, FVector(L.X, L.Y, z * 100 + 75), FVector(L.X, L.Y, z * 100 - low), FCollisionObjectQueryParams(ECC_WorldStatic)) && H.ImpactNormal.Z > .6f ? H.ImpactPoint.Z - z * 100 : 0; } HopT = FMath::Max(0.f, HopT - Dt); L.Z = FMath::FInterpTo(L.Z, z * 100 + 90 + Sole + (HopT > 0 ? 75 : 0), Dt, 14);
	} { const FVector2D o(GetActorLocation()); const float v = FVector2D::Distance(o, FVector2D(L)) / FMath::Max(Dt, .001f); if (UDkAnim* A = UDkAnim::On(Mesh)) { if (bSit) { A->Sit = 1; A->Lift = 0; A->Knee = 74; } if (Act == TEXT("walk") || Act == TEXT("run")) A->Gait(FMath::Min(v, 600.f), Dt); else A->Play(*Act, Dt, ActRate); } } const float turn = FMath::FindDeltaAngleDegrees(Yaw, want); Yaw = FRotator::NormalizeAxis(Yaw + FMath::Clamp(turn * 5 * Dt, -Dt * (t < DodgeT + .55 ? 900 : bCop ? 420 : 200), Dt * (t < DodgeT + .55 ? 900 : bCop ? 420 : 200))); SetActorLocationAndRotation(L, FRotator(0, Yaw, 0));
}

FVector ADkPerson::Slide(const FVector& L, FVector s)
{ // along walls, tall hedges and cars; what ends below the chest is hopped over
	FCollisionQueryParams Q; Q.AddIgnoredActor(this); if (const APlayerController* PC = GetWorld()->GetFirstPlayerController()) if (PC->GetPawn()) Q.AddIgnoredActor(PC->GetPawn()); FCollisionObjectQueryParams St(ECC_WorldStatic), Dy(ECC_WorldDynamic); Dy.AddObjectTypesToQuery(ECC_Vehicle); Dy.AddObjectTypesToQuery(ECC_PhysicsBody); const float base = HopT > 0 ? 75 : 0; const FVector hi = L + FVector(0, 0, 62 - base), lo = L + FVector(0, 0, -10 - base); FHitResult H; const FVector ahead = s.GetSafeNormal2D() * 45;
	if (HopT <= 0 && GetWorld()->SweepSingleByObjectType(H, lo, lo + ahead, FQuat::Identity, St, FCollisionShape::MakeSphere(22), Q) && H.ImpactNormal.Z < .6f && !GetWorld()->SweepSingleByObjectType(H, hi, hi + ahead * 2, FQuat::Identity, St, FCollisionShape::MakeSphere(22), Q)) HopT = .55f;
	for (int32 k = 0; k < 3; k++)
	{
		const bool a = GetWorld()->SweepSingleByObjectType(H, hi, hi + s + s.GetSafeNormal2D() * 4, FQuat::Identity, St, FCollisionShape::MakeCapsule(26, 32), Q) || GetWorld()->SweepSingleByObjectType(H, lo, lo + s + s.GetSafeNormal2D() * 4, FQuat::Identity, Dy, FCollisionShape::MakeCapsule(26, 45), Q); if (!a) return s; const FVector n = (H.bStartPenetrating ? H.Normal : H.ImpactNormal).GetSafeNormal2D(); if (n.IsNearlyZero()) return s; if (H.bStartPenetrating) return n * FMath::Max(s.Size2D(), 2.); const double in = s | n; if (in >= 0) return s; s -= n * in * 1.02;
	}
	return FVector::ZeroVector;
}
void ADkPerson::Uniform(int32 I)
{
	bCop = true; UTexture2D* T = LoadObject<UTexture2D>(nullptr, I % 2 ? TEXT("/Game/Police/T_Cop1.T_Cop1") : TEXT("/Game/Police/T_Cop0.T_Cop0")); const TArray<FName> N = Mesh->GetMaterialSlotNames(); for (int32 i = 0; i < N.Num() && T; i++) { const FString q = N[i].ToString().ToLower(); if (q.Contains(TEXT("head")) || q.Contains(TEXT("opac")) || q.Contains(TEXT("hair"))) continue; if (UMaterialInstanceDynamic* M = Mesh->CreateDynamicMaterialInstance(i)) M->SetTextureParameterValue(TEXT("Color"), T); }
}
void ADkPerson::Struck(const FVector& V, const FVector& At)
{ // thrown by a car: from here on the body is loose limbs
	if (bDown) return; bDown = true; Line = nullptr; Voice->Stop(); if (!Jaw.IsNone()) Mesh->SetMorphTarget(Jaw, .5f); Cap->SetCollisionEnabled(ECollisionEnabled::NoCollision); Mesh->SetCollisionProfileName(TEXT("Ragdoll")); Mesh->SetCollisionResponseToChannel(ECC_Vehicle, ECR_Ignore); Mesh->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore); Mesh->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore); Mesh->bEnableUpdateRateOptimizations = false; Mesh->SetSimulatePhysics(true); const FVector o = V * .85f + FVector(0, 0, V.Size() * .22f); Mesh->SetAllPhysicsLinearVelocity(o); Mesh->SetAllPhysicsAngularVelocityInDegrees(FVector::CrossProduct(FVector::UpVector, V.GetSafeNormal()) * -V.Size() * .25f + FMath::VRand() * 120);
}
void ADkPerson::Wear(USceneComponent* C)
{ // hangs on the upper body and follows it
	FName b; for (const TCHAR* N : { TEXT("Spine1"), TEXT("Spine2"), TEXT("Spine") }) { for (int32 i = 0; i < Mesh->GetNumBones() && b.IsNone(); i++) if (Mesh->GetBoneName(i).ToString().EndsWith(N)) b = Mesh->GetBoneName(i); if (!b.IsNone()) break; } C->AttachToComponent(Mesh, FAttachmentTransformRules::KeepWorldTransform, b); UE_LOG(LogTemp, Display, TEXT("DK works: vest on bone %s"), *b.ToString());
}
TArray<TPair<FVector, FVector>> ADkPeople::Walkers() const { TArray<TPair<FVector, FVector>> R; for (const ADkPerson* A : All) if (A && !A->bDown && !A->bPost) R.Emplace(A->GetActorLocation(), A->Vel); return R; }
TArray<FVector> ADkPeople::Places() const { TArray<FVector> R; for (const ADkPerson* A : All) if (A && !A->bDown && !A->bPost) R.Add(A->GetActorLocation()); return R; }
ADkPeople::ADkPeople() { PrimaryActorTick.bCanEverTick = true; }
ADkPeople* ADkPeople::Get(const UObject* O) { for (TActorIterator<ADkPeople> I(O->GetWorld()); I; ++I) return *I; return nullptr; }
ADkPerson* ADkPeople::Near(const FVector& P, float Max) const { ADkPerson* B = nullptr; for (ADkPerson* A : All) if (A && !A->bDown) { const float d = FVector::Dist(A->GetActorLocation(), P); if (d < Max) { Max = d; B = A; } } return B; }
ADkPerson* ADkPeople::Speaker(const FVector& P) const { ADkPerson* B = nullptr; double m = 3500; for (ADkPerson* A : All) if (A && A->Talking()) { const double d = FVector::Dist(A->GetActorLocation(), P); if (d < m) { m = d; B = A; } } return B; }
void ADkPeople::Crash(const FVector& P) { const double t = GetWorld()->GetTimeSeconds(); if (t < CrashAt + 6) return; ADkPerson* A = Near(P, 7000); if (!A || A->Talking()) return; CrashAt = t; A->LookAt = P; A->Say(TEXT("crash")); }
void ADkPeople::Tick(float Dt)
{
	Super::Tick(Dt); for (ADkPerson* A : All) if (A && Dt > .001f) { const FVector L = A->GetActorLocation(), d = L - A->Was; A->Was = L; A->Vel = d.Size() > 100 ? FVector::ZeroVector : FMath::Lerp(A->Vel, d / Dt, FMath::Min(1.f, Dt * 6)); }
	ADkWorld* W = ADkWorld::Get(this); APlayerController* PC = GetWorld()->GetFirstPlayerController(); if (!W || !PC || !PC->GetPawn() || W->Busy() > 6) return; const FVector P = PC->GetPawn()->GetActorLocation(); const FVector2D C = DkGeo::ToEN(P);
	for (int32 i = All.Num() - 1; i >= 0; i--) if (!All[i] || (All[i]->bStuck && !All[i]->bChat) || FVector::Dist2D(All[i]->GetActorLocation(), P) > 15000) { if (All[i]) All[i]->Destroy(); All.RemoveAt(i); }
	if (const ADkCar* Car = Cast<ADkCar>(PC->GetPawn())) { const FVector V = Car->GetVelocity(); const double v = V.Size2D(); const FTransform X = Car->GetActorTransform(); if (v > 150) for (ADkPerson* A : All) if (!A->bPost && !A->bDown)
		{ // under the bumper?
			const FVector l = X.InverseTransformPosition(A->GetActorLocation()), vl = X.InverseTransformVectorNoScale(V); if (FMath::Abs(l.Y) > 112 || l.X > 250 + FMath::Max(0., vl.X) * Dt * 1.5 || l.X < -255 + FMath::Min(0., vl.X) * Dt * 1.5 || FMath::Abs(l.Z - 80) > 130) continue; const FVector p = A->GetActorLocation() + FVector(0, 0, -5); A->Struck(V, p); if (ADkGore* G = ADkGore::Get(this)) if (v > 330) G->Burst(p, V * .8, FMath::Clamp(float(v - 300) / 1500, .08f, 1.f), Car->GetRootComponent(), FVector(232, 88, 60)); const_cast<ADkCar*>(Car)->GetMesh()->SetPhysicsLinearVelocity(V * (1530. / 1605.)); UE_LOG(LogTemp, Display, TEXT("DK hit %s at %.0f km/h, blood marks %d"), *A->Name(), v * .036, ADkGore::Get(this) ? ADkGore::Get(this)->Marks() : 0); CrashAt = -100; Crash(P); if (ADkPolice* O = ADkPolice::Get(this)) O->Report(ADkPolice::Person);
		}
		if (v < 60) for (ADkPerson* A : All) if (!A->bPost && !A->bDown && FVector::DistSquared2D(A->GetActorLocation(), P) < 490000) A->Hurry(Dt); // a car waits: no pause in the middle of the street
		if (v > 300) for (ADkPerson* A : All) if (!A->bPost && !A->bDown && A->Who % 5 < 2 /* the others are looking at their phone */) { const FVector q = A->GetActorLocation() - P, d = V / v; const double f = q | d, s = FMath::Abs(FVector::CrossProduct(d, q).Z); if (f > 0 && f < 250 + v * 1.1 && s < 210) A->Dodge(P, V); } }
	int32 up = 0; for (const ADkPerson* A : All) up += A && !A->bDown; if (up >= 14 || All.Num() > 40) return; TArray<int32> E; W->Nav.EdgesNear(C, 110, E); if (!E.Num()) return;
	for (int32 k = 0; k < 6; k++)
	{
		const int32 e = E[FMath::RandRange(0, E.Num() - 1)]; const FDkEdge& G = W->Nav.Edges[e]; if (G.Name.IsEmpty() || G.Len < 8 || G.Speed > 60 || W->Nav.NoFoot(e) || G.bRoundabout || G.P.Num() < 2) continue; const float s = FMath::FRandRange(0, G.Len); const double d = FVector2D::Distance(G.Spot(s), C); if (d > 120 || d < (bFirst ? 9 : 45)) continue;
		ADkPerson* A = GetWorld()->SpawnActor<ADkPerson>(); A->Setup(Next, Next, e, s, FMath::RandBool()); if (A->bStuck) { A->Destroy(); continue; } Next++; All.Add(A); if (All.Num() >= 14) { if (bFirst) UE_LOG(LogTemp, Display, TEXT("DK people: %d out walking"), All.Num()); bFirst = false; } return;
	}
}
