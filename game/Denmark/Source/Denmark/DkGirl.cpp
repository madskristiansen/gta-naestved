#include "DkGirl.h"
#include "DkDig.h"
#include "DkFerry.h"
#include "DkAqua.h"
#include "DkDive.h"
#include "DkPeople.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundWaveProcedural.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "DkAnim.h"
#include "DkCraft.h"
#include "DkGame.h"
#include "DkNet.h"
#include "DkNisse.h"
#include "Misc/App.h"
#include "Misc/ConfigCacheIni.h"
#include "DkLife.h"
#include "DkPark.h"
#include "DkPawns.h"
#include "DkWorld.h"
#include "Animation/Skeleton.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "GameFramework/CharacterMovementComponent.h"

static constexpr float TALL = .86f; // 1.23 m
static constexpr float SEAT = 55, SEAT_BIG = 83; // from the soles to what one sits on, legs straight: the girl, a grown-up
USkeletalMesh* FDkLook::Model(int32 I) { static const TCHAR* L[Bodies] = { TEXT("p02"), TEXT("p05"), TEXT("p13"), TEXT("p14"), TEXT("p03"), TEXT("p08"), TEXT("p12") }; const TCHAR* n = L[I >= 0 && I < Bodies ? I : 0]; return LoadObject<USkeletalMesh>(nullptr, *FString::Printf(TEXT("/Game/People/SK_%s.SK_%s"), n, n)); }
FDkLook FDkLook::Load() { FDkLook K, N; auto G = [](const TCHAR* n, uint8& v) { int32 i = v; GConfig->GetInt(TEXT("Denmark"), n, i, GGameUserSettingsIni); v = uint8(FMath::Clamp(i, 0, 255)); }; G(TEXT("LookBody"), K.Body); G(TEXT("LookTall"), K.Tall); G(TEXT("LookBelly"), K.Belly); G(TEXT("LookMate"), K.Mate); return K.Good() ? K : N; }
void FDkLook::Save() const { if (FApp::IsUnattended()) return; auto P = [](const TCHAR* n, uint8 v) { GConfig->SetInt(TEXT("Denmark"), n, v, GGameUserSettingsIni); }; P(TEXT("LookBody"), Body); P(TEXT("LookTall"), Tall); P(TEXT("LookBelly"), Belly); P(TEXT("LookMate"), Mate); GConfig->Flush(false, GGameUserSettingsIni); }

void DkFeet(USkeletalMeshComponent* M, USceneComponent* Car, float High, float Dt)
{
	UDkAnim* A = UDkAnim::On(M); if (!A) return; const float floor = High > 200 ? 78 : 26; double lo = 1e9; for (int32 i = 0; i < M->GetNumBones(); i++) { const FName b = M->GetBoneName(i); const FString n = b.ToString(); const bool toe = n.EndsWith(TEXT("Toe0")); if (toe || n.EndsWith(TEXT("Foot"))) lo = FMath::Min(lo, Car->GetComponentTransform().InverseTransformPosition(M->GetBoneLocation(b)).Z - (toe ? 3 : 8)); } if (lo > 1e8) return;
	A->Knee = FMath::Clamp(A->Knee + FMath::Clamp(float(lo - floor), -20.f, 20.f) * FMath::Min(1.f, Dt * 8), 0.f, 80.f); if (High <= 200 && A->Lift == 0) A->Knee = 22; A->Lift = High > 200 ? 0 : 24; static const bool bTell = FParse::Param(FCommandLine::Get(), TEXT("DkSeats")); static TMap<const void*, double> Tm; double& Told = Tm.FindOrAdd(M); const double t = M->GetWorld()->GetTimeSeconds(); if (bTell && t > Told) { Told = t + 1.27; UE_LOG(LogTemp, Display, TEXT("DK seat: soles of %s %.0f cm over the ground, knee %.0f"), *M->GetOwner()->GetName(), lo, A->Knee); }
}
void DkDuck(USkeletalMeshComponent* M, USceneComponent* Car, float High, float Size)
{
	if (!M || !Car || !M->GetSkeletalMeshAsset()) return; const FReferenceSkeleton& K = M->GetSkeletalMeshAsset()->GetRefSkeleton(); FName H; for (int32 i = 0; i < K.GetNum() && H.IsNone(); i++) if (K.GetBoneName(i).ToString().EndsWith(TEXT("Head"))) H = K.GetBoneName(i); if (H.IsNone()) return;
	const double over = Car->GetComponentTransform().InverseTransformPosition(M->GetBoneLocation(H)).Z + 28 * Size - (High - 17); if (over < .5 || over > 60) return; FVector L = M->GetRelativeLocation(); L.Z -= over; M->SetRelativeLocation(L); UE_LOG(LogTemp, Display, TEXT("DK seat: %s lowered %.0f cm"), *M->GetSkeletalMeshAsset()->GetName(), over);
}
ADkMate::ADkMate() { PrimaryActorTick.bCanEverTick = true; PrimaryActorTick.TickGroup = TG_PostPhysics; SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root"))); Mesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Mesh")); Mesh->SetupAttachment(RootComponent); Mesh->SetRelativeRotation(FRotator(0, -90, 0)); Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision); }
void ADkMate::Become(int32 Who)
{
	if (Who == Kind) return; Kind = Who; for (auto& C : Things) if (C) C->DestroyComponent(); Things.Empty(); Cloth = nullptr; if (Kind <= 0) { SetActorHiddenInGame(true); return; }
	USkeletalMesh* S = Kind == 1 ? LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/People/SK_p90.SK_p90")) : FDkLook::Model(Kind - 2); if (!S) { UE_LOG(LogTemp, Warning, TEXT("DK girl: no model %d"), Kind); Kind = 0; SetActorHiddenInGame(true); return; }
	Mesh->SetRelativeLocation(FVector::ZeroVector); Mesh->EmptyOverrideMaterials(); Mesh->SetSkeletalMesh(S); Size = Kind == 1 ? TALL : 1; Mesh->SetRelativeScale3D(FVector(Size)); if (UDkAnim* A = UDkAnim::On(Mesh)) { A->Belly = Kind == 1 ? .85f : .4f; if (Kind == 1) A->OwnBones(Mesh); else { A->Own.Empty(); A->Ratio = 1; } } if (Kind > 1) { UE_LOG(LogTemp, Display, TEXT("DK girl: companion %d"), Kind); return; }
	const FReferenceSkeleton& K = S->GetRefSkeleton(); const TCHAR* N[][2] = { { TEXT("GirlHair"), TEXT("Head") }, { TEXT("GirlBand"), TEXT("Head") }, { TEXT("GirlSkirt"), TEXT("Pelvis") }, { TEXT("GirlBows"), TEXT("Head") }, { TEXT("GirlKnit"), TEXT("Pelvis") } };
	for (const auto& n : N) { int32 b = -1; for (int32 i = 0; i < K.GetNum() && b < 0; i++) if (K.GetBoneName(i).ToString().EndsWith(n[1])) b = i; UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Craft/Import/craft/StaticMeshes/DK_%s.DK_%s"), n[0], n[0])); if (b < 0 || !M) { UE_LOG(LogTemp, Warning, TEXT("DK girl: %s not fitted"), n[0]); continue; } FTransform X = FTransform::Identity; for (int32 i = b; i >= 0; i = K.GetParentIndex(i)) X = X * K.GetRefBonePose()[i]; UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this); C->SetStaticMesh(M); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetupAttachment(Mesh, K.GetBoneName(b)); C->SetRelativeTransform(FTransform(FRotator(0, 90, 0), FVector::ZeroVector, FCString::Strcmp(n[1], TEXT("Pelvis")) ? FVector(1) : FVector(1.07, 1.07, 1)).GetRelativeTransform(X)); C->RegisterComponent(); Things.Add(C); }
	int32 Body = Mesh->GetMaterialIndex(TEXT("cf001_body")); if (Body < 0) Body = 0; Cloth = Mesh->CreateDynamicMaterialInstance(Body); Dress(bFancy);
	UE_LOG(LogTemp, Display, TEXT("DK girl: %.0f cm tall, %d things on"), S->GetBounds().BoxExtent.Z * 2 * TALL, Things.Num());
}
void ADkMate::Dress(bool b)
{ // things: hair, cat-ear hairband, skirt, bows, knitted skirt
	bFancy = b; if (Cloth) if (UTexture2D* T = LoadObject<UTexture2D>(nullptr, b ? TEXT("/Game/People/Tex/T_p90_body2_C.T_p90_body2_C") : TEXT("/Game/People/Tex/T_p90_body_C.T_p90_body_C"))) Cloth->SetTextureParameterValue(TEXT("Color"), T); if (Things.Num() == 5) { Things[1]->SetVisibility(b); Things[2]->SetVisibility(b && !bSeat); Things[3]->SetVisibility(!b); Things[4]->SetVisibility(!b && !bSeat); }
}
void ADkMate::Come(const FVector& F, float Y) { Trail.Reset(); Feet = F; Yaw = Y; V = 0; FHitResult H; if (GetWorld()->LineTraceSingleByObjectType(H, F + FVector(0, 0, 90), F - FVector(0, 0, 200), FCollisionObjectQueryParams(ECC_WorldStatic))) Feet.Z = H.ImpactPoint.Z; SetActorLocationAndRotation(Feet, FRotator(0, Yaw, 0)); }
void ADkGirl::Say(const TCHAR* K, const TCHAR* Who)
{ // text and voice from data/world/npc (pipeline/girl_voices.py)
	if (!Who && Kind != 1) return; auto* PC = Cast<ADkPlayerController>(GetWorld()->GetFirstPlayerController()); const TArray<FDkLine>* L = Who ? FDkTalk::Lines(GetActorLocation(), K) : FDkTalk::Get().Say.Find(K); if (!PC || !L || !L->Num()) return; int32& o = Last.FindOrAdd(K, -1); o = o < 0 ? FMath::RandRange(0, L->Num() - 1) : (o + 1 + FMath::RandRange(0, FMath::Max(0, L->Num() - 2))) % L->Num(); const FDkLine& q = (*L)[o];
	static const FString Nm = [] { FString S, N; FFileHelper::LoadFileToString(S, *FPaths::Combine(FPlatformMisc::GetEnvironmentVariable(TEXT("LOCALAPPDATA")), TEXT("Denmark/personal.ini")), FFileHelper::EHashOptions::None, FILEREAD_Silent); return FParse::Value(*S, TEXT("Daughter="), N) && !N.IsEmpty() ? N : FString(); }(); // her name stays on the player's own computer
	PC->Toast = (Who ? FString(Who) : !Nm.IsEmpty() ? Nm : ADkNet::Get(this) ? FDkNisse::MateOf(ADkNet::Get(this)->Name, 1) : FString(TEXT("Pigen"))) + TEXT(": ") + q.Text + (q.Da.IsEmpty() ? FString() : TEXT("  (") + q.Da + TEXT(")")); PC->ToastT = FMath::Max(3.5f, q.Len + 1.5f); if (!Voice) { Voice = NewObject<UAudioComponent>(this); Voice->bAutoActivate = false; Voice->bAllowSpatialization = false; Voice->SetupAttachment(GetRootComponent()); Voice->RegisterComponent(); }
	Voice->Stop(); USoundWaveProcedural* W = NewObject<USoundWaveProcedural>(this); W->SetSampleRate(q.Rate); W->NumChannels = 1; W->Duration = INDEFINITELY_LOOPING_DURATION; W->SoundGroup = SOUNDGROUP_Voice; W->bLooping = false; W->QueueAudio(q.Pcm.GetData(), q.Pcm.Num()); Voice->SetSound(W); Voice->SetVolumeMultiplier(1.3f); Voice->Play(); UE_LOG(LogTemp, Display, TEXT("DK girl says (%s, %.1f s, sound %s): %s"), K, q.Len, Voice->IsPlaying() ? TEXT("on") : TEXT("off"), *q.Text);
}
void ADkGirl::Tick(float Dt)
{
	Super::Tick(Dt); auto* PC = Cast<ADkPlayerController>(GetWorld()->GetFirstPlayerController()); UDkAnim* A = UDkAnim::On(Mesh); if (!PC || !A || !PC->GetPawn()) return; ADkCar* Car = Cast<ADkCar>(PC->GetPawn()); ADkCharacter* D = Cast<ADkCharacter>(PC->GetPawn()); if (Kind <= 0) { if (bSeat) { bSeat = false; Chair = nullptr; DetachFromActor(FDetachmentTransformRules::KeepWorldTransform); } SetActorHiddenInGame(true); Feet = FVector::ZeroVector; return; } if (PC->Dive && (PC->Dive->On() || D && PC->Dive->Wet(D))) { A->Play(TEXT("idle"), Dt); Trail.Reset(); return; } /* she stays where she is, dry, in the boat or on land, while he swims */ SayT -= Dt; ADkPark* Pk = ADkPark::Get(this); ADkCraft* B = Cast<ADkCraft>(PC->GetPawn()); USceneComponent* To = nullptr; FTransform X; bool vis = true; const bool slide = PC->Aqua && PC->Aqua->On(), ride = slide || Pk && Pk->On(); if (PC->Ferries && PC->Ferries->Sits()) PC->Ferries->GirlSeat(To, X); else if (slide) PC->Aqua->GirlSeat(To, X); else if (ride) Pk->GirlSeat(To, X); else if (B) { if (B->SeatOf(1, X)) To = B->Body; } else if (Car) { To = Car->GetMesh(); X = FTransform(Car->Spec().Seat(1)); vis = Car->Spec().bSee; } A->Sit = To ? 1.f : 0.f; A->Knee = Cast<ADkPlane>(B) ? 22 : 74;
	if (To && (Chair.Get() != To || Car && !X.GetLocation().Equals(SeatAt, 1))) { SeatAt = X.GetLocation(); Chair = To; Mesh->SetRelativeLocation(FVector::ZeroVector); const bool was = bSeat; bSeat = true; AttachToComponent(To, FAttachmentTransformRules::SnapToTargetNotIncludingScale); SetActorRelativeTransform(FTransform(FQuat::Identity, FVector(0, 0, Kind == 1 ? -SEAT : -SEAT_BIG)) * X); if (!was) Dress(bFancy); SayT = FMath::Max(SayT, 6.f); } if (To && IsHidden() == vis) SetActorHiddenInGame(!vis); if (To && !Car) { A->Lift = 0; A->Knee = Cast<ADkPlane>(B) ? 22 : 74; A->Play(TEXT("idle"), Dt); if (!ride && SayT <= 0) { Say(Cast<ADkPlane>(B) ? TEXT("girl_fly") : ADkFerries::bAboard ? TEXT("girl_ferry") : TEXT("girl_boat")); SayT = FMath::FRandRange(50.f, 100.f); } return; }
	if (Car)
	{ // front passenger seat
		A->Play(TEXT("idle"), Dt); if (vis) DkFeet(Mesh, Car->GetMesh(), Car->Spec().High, Dt); if (vis) DkDuck(Mesh, Car->GetMesh(), Car->Spec().High, Size); const float kmh = FMath::Abs(Car->Kmh()); const bool over = kmh > 135 || PC->Limit > 0 && kmh > PC->Limit + 25; Fast = over ? Fast + Dt : 0; Quiet -= Dt; const bool bang = Was - kmh > 14 && Was > 25; Was = kmh; if (bang && Quiet <= 0) { Say(TEXT("girl_crash")); Quiet = 9; return; }
		if (Fast > 1.5f && Quiet <= 0) { Say(TEXT("girl_fast")); Quiet = 16; SayT = FMath::Max(SayT, 30.f); } else if (SayT <= 0 && Quiet <= 0) { Say(ADkFerries::bAboard ? TEXT("girl_ferry") : TEXT("girl_car")); SayT = FMath::FRandRange(70.f, 130.f); } return;
	}
	if (bSeat) { bSeat = false; Chair = nullptr; Mesh->SetRelativeLocation(FVector::ZeroVector); Dress(bFancy); DetachFromActor(FDetachmentTransformRules::KeepWorldTransform); if (D) { const FVector r = D->GetActorRightVector(); Come(D->GetActorLocation() - FVector(0, 0, 90) - D->GetActorForwardVector() * 110 + r * -60, D->GetActorRotation().Yaw); } }
	if (!D) { SetActorHiddenInGame(true); return; } SetActorHiddenInGame(false); if (ride || PC->Mast && PC->Mast->On()) { V = 0; Trail.Reset(); A->Gait(0, Dt); return; } // waits at the foot of the mast
	Follow(D->GetActorLocation() - FVector(0, 0, 90), D->GetActorForwardVector(), D->GetCharacterMovement()->IsFalling(), Dt);
	if (SayT <= 0) { Say(ADkFerries::bAboard ? TEXT("girl_ferry") : TEXT("girl_walk")); SayT = FMath::FRandRange(70.f, 140.f); }
}
void ADkMate::Carry(const FTransform& A, const FTransform& B)
{ if (Feet.IsZero() || bSeat) return; auto To = [&](const FVector& p) { return B.TransformPosition(A.InverseTransformPosition(p)); }; if (FVector::Dist(To(Feet), Feet) > 5000) { Feet = FVector::ZeroVector; Trail.Reset(); return; } Feet = To(Feet); for (FVector& t : Trail) t = To(t); Yaw += FMath::FindDeltaAngleDegrees(float(A.Rotator().Yaw), float(B.Rotator().Yaw)); SetActorLocationAndRotation(To(GetActorLocation()), FRotator(0, Yaw, 0)); }
void ADkMate::Follow(const FVector& P, const FVector& Fwd, bool bAir, float Dt)
{
	UDkAnim* A = UDkAnim::On(Mesh); if (!A) return; if (Feet.IsZero() || FVector::Dist(P, Feet) > 2500) { if (!Feet.IsZero() && FVector::Dist2D(P, Feet) < 1500) { A->Gait(0, Dt); return; } if (bAir) return; const FVector f = Fwd; Come(P - f * 120 + FVector(-f.Y, f.X, 0) * 50, f.Rotation().Yaw); }
	if (!Trail.Num() || FVector::Dist2D(Trail.Last(), P) > 22) Trail.Add(P); if (Trail.Num() > 400) Trail.RemoveAt(0);
	Left = 0; { FVector q = Feet; for (const FVector& t : Trail) { Left += FVector::Dist2D(q, t); q = t; } Left = FMath::Min(Left, float(FVector::Dist2D(Feet, P)) * 1.6f + 20); } const float want = Left < 135 ? 0 : FMath::Clamp((Left - 120) * 1.5f, 60.f, 600.f); V = FMath::FInterpConstantTo(V, want, Dt, want > V ? 500 : 900); float go = V * Dt; const FVector o = Feet; while (go > 0 && Trail.Num()) { const FVector d = Trail[0] - Feet; const float l = d.Size2D(); if (l <= go || l < 1) { Feet = Trail[0]; go -= l; Trail.RemoveAt(0); } else { Feet += d * (go / l); go = 0; } }
	FHitResult H; if (GetWorld()->LineTraceSingleByObjectType(H, Feet + FVector(0, 0, 60), Feet - FVector(0, 0, 400), FCollisionObjectQueryParams(ECC_WorldStatic))) Feet.Z = H.ImpactPoint.Z; else Feet.Z = P.Z; const FVector at(Feet.X, Feet.Y, FMath::FInterpTo(GetActorLocation().Z, Feet.Z, Dt, 14)); const FVector mv = Feet - o, see = V > 25 ? mv : P - Feet; if (see.Size2D() > .2) Yaw += FMath::Clamp(FMath::FindDeltaAngleDegrees(Yaw, float(see.Rotation().Yaw)) * FMath::Min(1.f, 7 * Dt), -360 * Dt, 360 * Dt); SetActorLocationAndRotation(at, FRotator(0, Yaw, 0)); A->Gait(V / Size, Dt);
}
void ADkMate::Tick(float Dt)
{
	Super::Tick(Dt); if (IsA<ADkGirl>()) return; const ADkGuest* G = Of.Get(); if (!G) { Destroy(); return; } if (Kind <= 0 || !G->bAny || G->S.Kind) { SetActorHiddenInGame(true); Feet = FVector::ZeroVector; Trail.Reset(); return; } SetActorHiddenInGame(false); const FTransform X = G->Stands(); Follow(X.GetLocation() - FVector(0, 0, 90), X.GetUnitAxis(EAxis::X), (G->S.Flags & 1) != 0, Dt);
}
void ADkMate::Spade(bool bOn, float Sw) { if (Mesh) ADkDig::Hold(Mesh, bOn && !bSeat && Kind > 0 && !IsHidden(), false, Sw, Size * (Kind == 1 ? .72f : 1)); }
void ADkGirl::BeginPlay() { Super::BeginPlay(); const FDkLook K = FDkLook::Load(); bFancy = (K.Mate & 128) != 0; Become(K.Mate & 127); }
