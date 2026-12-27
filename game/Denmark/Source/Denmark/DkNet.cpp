#include "DkNet.h"
#include "DkAnim.h"
#include "DkCraft.h"
#include "DkGame.h"
#include "DkGeo.h"
#include "DkPawns.h"
#include "DkWeather.h"
#include "DkWorld.h"
#include "Animation/AnimSequence.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "IPAddress.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "SocketSubsystem.h"
#include "Sockets.h"

static constexpr uint32 MAGIC = 0x314E4B44; // "DKN1": both sides must speak the same version
#pragma pack(push, 1)
struct FHead { uint32 M; uint8 T, Id; uint32 N; };
#pragma pack(pop)
enum : uint8 { T_JOIN = 1, T_TOKEN, T_WELCOME, T_STATE, T_HIT, T_AIR, T_BYE, T_NAME, T_FULL };
static FVector V3(const float* p) { return FVector(p[0], p[1], p[2]); } static void Put(float* p, const FVector& v) { p[0] = v.X; p[1] = v.Y; p[2] = v.Z; }
static bool Good(const float* p, int32 n, float Lim) { for (int32 i = 0; i < n; i++) if (!FMath::IsFinite(p[i]) || FMath::Abs(p[i]) > Lim) return false; return true; }
static bool Good(const FDkState& S) { return S.Kind < 3 && S.CraftType < 4 && Good(S.Car, 3, 4e6f) && Good(S.CarR, 3, 720) && Good(S.CarV, 3, 3e4f) && Good(&S.Steer, 1, 90) && Good(S.P, 3, 4e6f) && Good(S.PV, 3, 3e4f) && Good(&S.Yaw, 1, 720) && Good(S.C, 3, 4e6f) && Good(S.CR, 3, 720) && Good(S.CV, 3, 3e4f); }

// ------------------------------------------------------------------ the others
ADkGuest::ADkGuest()
{
	PrimaryActorTick.bCanEverTick = true; SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root"))); auto Abs = [&](USceneComponent* C) { C->SetupAttachment(RootComponent); C->SetUsingAbsoluteLocation(true); C->SetUsingAbsoluteRotation(true); };
	auto Part = [&](const TCHAR* N, const FString& P, USceneComponent* To) { UStaticMeshComponent* C = CreateDefaultSubobject<UStaticMeshComponent>(N); C->SetupAttachment(To); C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, *P)); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); return C; };
	auto Solid = [&](const TCHAR* N, const FVector& H) { UBoxComponent* B = CreateDefaultSubobject<UBoxComponent>(N); Abs(B); B->SetBoxExtent(H); B->SetCollisionProfileName(TEXT("BlockAllDynamic")); B->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore); return B; };
	CarBox = Solid(TEXT("CarBox"), FVector(231, 87, 31)); const FString K = TEXT("/Game/Vehicles/CLA/Import/cla/StaticMeshes/CLA_"); const FVector o(0, 0, -56); for (const TCHAR* N : { TEXT("Body"), TEXT("Glass") }) { auto* C = Part(*FString::Printf(TEXT("Car%s"), N), K + N + TEXT(".CLA_") + N, CarBox); C->SetRelativeLocation(o); CarM.Add(C); } for (int32 i = 0; i < 4; i++) { auto* C = Part(*FString::Printf(TEXT("Wheel%d"), i), K + TEXT("Wheel.CLA_Wheel"), CarBox); C->SetRelativeLocation(o + ADkCar::WheelAt(i)); CarM.Add(C); }
	for (int32 s = -1; s <= 1; s += 2) { USpotLightComponent* L = CreateDefaultSubobject<USpotLightComponent>(s < 0 ? TEXT("HeadL") : TEXT("HeadR")); L->SetupAttachment(CarBox); L->SetRelativeLocationAndRotation(FVector(215, s * 72, 6), FRotator(-3, s * 2, 0)); L->SetIntensityUnits(ELightUnits::Candelas); L->SetIntensity(120); L->SetAttenuationRadius(5000); L->SetOuterConeAngle(34); L->SetCastShadows(false); L->SetVisibility(false); Heads.Add(L); }
	Cap = CreateDefaultSubobject<UCapsuleComponent>(TEXT("Cap")); Abs(Cap); Cap->InitCapsuleSize(30, 90); Cap->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics); Cap->SetCollisionObjectType(ECC_Pawn); Cap->SetCollisionResponseToAllChannels(ECR_Ignore); Cap->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block); Man = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Man")); Man->SetupAttachment(Cap); Man->SetRelativeLocationAndRotation(FVector(0, 0, -90), FRotator(0, -90, 0)); Man->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CraftBox = Solid(TEXT("CraftBox"), FVector(190, 60, 45)); for (int32 i = 0; i < 2; i++) { auto* C = Part(i ? TEXT("CraftDisc") : TEXT("CraftBody"), TEXT("/Game/Craft/Import/craft/StaticMeshes/DK_Plane.DK_Plane"), CraftBox); CraftM.Add(C); } CraftM[1]->SetRelativeLocation(FVector(212, 0, -5)); CraftBox->SetVisibility(false, true); CraftBox->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}
FColor ADkGuest::Colour() const { static const FColor C[] = { FColor(90, 200, 255), FColor(255, 200, 70), FColor(130, 230, 120), FColor(255, 130, 200), FColor(255, 140, 80), FColor(180, 150, 255), FColor(90, 230, 210), FColor(240, 240, 120) }; return C[Id % 8]; }
FVector ADkGuest::Head() const { return S.Kind == 1 ? CarBox->GetComponentLocation() + FVector(0, 0, 130) : S.Kind == 2 ? CraftBox->GetComponentLocation() + FVector(0, 0, 220) : Cap->GetComponentLocation() + FVector(0, 0, 115); }
void ADkGuest::Take(const FDkState& N)
{
	S = N; Got = FPlatformTime::Seconds(); bAny = true;
	if (!Man->GetSkeletalMeshAsset()) { static const TCHAR* L[] = { TEXT("p05"), TEXT("p13"), TEXT("p14"), TEXT("p03"), TEXT("p08"), TEXT("p12"), TEXT("p02") }; Man->SetSkeletalMesh(LoadObject<USkeletalMesh>(nullptr, *FString::Printf(TEXT("/Game/People/SK_%s.SK_%s"), L[Id % 7], L[Id % 7]))); }
	const bool foot = S.Kind == 0, craft = S.Kind == 2; if (Man->IsVisible() != foot) { Man->SetVisibility(foot); Cap->SetCollisionEnabled(foot ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision); } for (auto& L : Heads) L->SetVisibility((S.Flags & 4) != 0);
	if (craft && Shown != S.CraftType) { Shown = S.CraftType; static const TCHAR* L[] = { TEXT("Plane"), TEXT("Motorboat"), TEXT("Sailboat"), TEXT("Dinghy") }; auto M = [](const TCHAR* n) { return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Craft/Import/craft/StaticMeshes/DK_%s.DK_%s"), n, n)); }; CraftM[0]->SetStaticMesh(M(L[Shown])); CraftM[1]->SetStaticMesh(Shown ? nullptr : M(TEXT("Disc"))); CraftBox->SetBoxExtent(Shown == 0 ? FVector(190, 60, 45) : Shown == 1 ? FVector(300, 105, 30) : Shown == 2 ? FVector(430, 130, 30) : FVector(195, 75, 30)); CraftBox->SetVisibility(true, true); CraftBox->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics); CraftBox->SetWorldLocation(V3(S.C)); }
	if (!craft) Free(); else if (Taken != S.Craft) { Free(); Taken = S.Craft; }
}
void ADkGuest::Free()
{ // they climbed out: the craft now stands where they left it, for everybody
	if (Shown < 0) return; CraftBox->SetVisibility(false, true); CraftBox->SetCollisionEnabled(ECollisionEnabled::NoCollision); const FTransform X = CraftBox->GetComponentTransform(); Shown = -1; const auto* PC = Cast<ADkPlayerController>(GetWorld()->GetFirstPlayerController()); if (PC && PC->Sites) for (ADkCraft* C : PC->Sites->Crafts) if (IsValid(C) && C->Id == Taken && C->bTaken) { C->bTaken = false; C->SetActorHiddenInGame(false); C->SetActorEnableCollision(true); C->Place(X.GetLocation(), X.Rotator(), FVector::ZeroVector); } Taken = -1;
}
void ADkGuest::Leave() { Free(); Destroy(); }
void ADkGuest::Move(USceneComponent* C, const float* P, const FRotator& R, const float* V, float Dt)
{ // carries on along the last known velocity, and closes the gap smoothly
	const double age = FMath::Min(.35, FPlatformTime::Seconds() - Got); const FVector T = V3(P) + V3(V) * age, L = C->GetComponentLocation(); const bool jump = bFresh || FVector::Dist(T, L) > 2500; const float a = jump ? 1 : 1 - FMath::Exp(-Dt * 14); C->SetWorldLocationAndRotation(FMath::Lerp(L + (jump ? FVector::ZeroVector : V3(V) * Dt), T, a), FQuat::Slerp(C->GetComponentQuat(), R.Quaternion(), a));
}
void ADkGuest::Tick(float Dt)
{
	Super::Tick(Dt); if (!bAny) return; const FRotator r(S.CarR[0], S.CarR[1], S.CarR[2]); FDkState Q = S; Put(Q.Car, V3(S.Car) + r.RotateVector(FVector(0, 0, 56))); Move(CarBox, Q.Car, r, S.CarV, Dt); Roll = FMath::Fmod(Roll - FMath::RadiansToDegrees(float(V3(S.CarV) | r.Vector()) / 30.1f) * Dt, 360.f); for (int32 i = 0; i < 4; i++) CarM[2 + i]->SetRelativeRotation(FQuat(FRotator(0, i < 2 ? S.Steer : 0, 0)) * FQuat(FRotator(Roll, 0, 0)) * FQuat(FRotator(0, i % 2 ? 180 : 0, 0)));
	if (S.Kind == 0)
	{
		Move(Cap, S.P, FRotator(0, S.Yaw, 0), S.PV, Dt); const float v = V3(S.PV).Size2D(); const bool air = S.Flags & 1; if (UDkAnim* A = UDkAnim::On(Man)) { if (air) A->Play(TEXT("run"), Dt, .12f); else if (S.Flags & 2) A->Play(TEXT("crouch"), Dt); else A->Gait(v, Dt); }
	}
	if (S.Kind == 2) { Move(CraftBox, S.C, FRotator(S.CR[0], S.CR[1], S.CR[2]), S.CV, Dt); if (const auto* PC = Cast<ADkPlayerController>(GetWorld()->GetFirstPlayerController())) if (PC->Sites) for (ADkCraft* C : PC->Sites->Crafts) if (IsValid(C) && C->Id == Taken && !C->bTaken && !C->GetController()) { C->bTaken = true; C->SetActorHiddenInGame(true); C->SetActorEnableCollision(false); } }
	bFresh = false;
}

// ------------------------------------------------------------------ the line between the games
ADkNet::ADkNet() { PrimaryActorTick.bCanEverTick = true; PrimaryActorTick.bTickEvenWhenPaused = true; }
ADkNet* ADkNet::Get(const UObject* C) { for (TActorIterator<ADkNet> It(C->GetWorld()); It; ++It) return *It; return nullptr; }
void ADkNet::BeginPlay()
{
	Super::BeginPlay(); Name = TEXT("Spiller"); GConfig->GetString(TEXT("Denmark"), TEXT("PlayerName"), Name, GGameUserSettingsIni); FParse::Value(FCommandLine::Get(), TEXT("DkName="), Name); Secret = uint32(FMath::Rand()) << 16 ^ FPlatformTime::Cycles(); FString A; if (FParse::Param(FCommandLine::Get(), TEXT("DkHost"))) Host(); else if (FParse::Value(FCommandLine::Get(), TEXT("DkJoin="), A)) Join(A == TEXT("lan") ? FString() : A);
}
void ADkNet::EndPlay(const EEndPlayReason::Type R) { Stop(); Super::EndPlay(R); }
bool ADkNet::Open(int32 P)
{
	ISocketSubsystem* SS = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM); So = SS->CreateSocket(NAME_DGram, TEXT("Denmark"), FNetworkProtocolTypes::IPv4); if (!So) return false; So->SetNonBlocking(true); So->SetBroadcast(true); int32 n = 0; So->SetReceiveBufferSize(1 << 18, n); TSharedRef<FInternetAddr> A = SS->CreateInternetAddr(FNetworkProtocolTypes::IPv4); A->SetAnyAddress(); A->SetPort(P); if (So->Bind(*A)) return true; SS->DestroySocket(So); So = nullptr; return false;
}
bool ADkNet::Host() { Stop(); if (!Open(Port)) { Said = TEXT("Kunne ikke \u00e5bne spillet for andre"); UE_LOG(LogTemp, Display, TEXT("DK net: port %d is taken"), Port); return false; } Mode = 1; Me = 0; bIn = true; Said.Reset(); UE_LOG(LogTemp, Display, TEXT("DK net: host on port %d"), Port); return true; }
bool ADkNet::Join(const FString& Where)
{
	Stop(); ISocketSubsystem* SS = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM); FString H = Where.TrimStartAndEnd(), P; int32 p = Port; if (H.Split(TEXT(":"), &H, &P)) p = FCString::Atoi(*P); TSharedRef<FInternetAddr> A = SS->CreateInternetAddr(FNetworkProtocolTypes::IPv4); bool ok = true; A->SetIp(H.IsEmpty() ? TEXT("255.255.255.255") : *H, ok); A->SetPort(p); if (!ok || p < 1 || p > 65535) { Said = TEXT("Adressen skal ligne 192.168.1.20"); return false; } if (!Open(0)) { Said = TEXT("Ingen netforbindelse"); return false; } To = A; Mode = 2; bIn = false; Token = 0; Hello = 0; Began = Heard = FPlatformTime::Seconds(); Said.Reset(); return true;
}
void ADkNet::Stop()
{
	if (So) { if (bIn) { if (Mode == 1) Spread(T_BYE, 0, 0, nullptr, 0); else if (To) Send(T_BYE, Me, Token, nullptr, 0, *To); } So->Close(); ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM)->DestroySocket(So); So = nullptr; } for (auto& G : Guests) if (G) G->Leave(); Guests.Empty(); Peers.Empty(); Out.Empty(); Todo.Empty(); All.Empty(); Seen.Empty(); if (Mode == 2) if (ADkWeather* W = ADkWeather::Get(this)) W->Guided(false); Mode = 0; bIn = false; To.Reset();
}
FString ADkNet::MyAddress() const { bool b; TSharedRef<FInternetAddr> A = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM)->GetLocalHostAddr(*GLog, b); return A->ToString(false); }
FString ADkNet::Status() const { return Mode == 0 ? Said : Mode == 1 ? FString::Printf(TEXT("Du er v\u00e6rt   %d med   Adresse %s"), Peers.Num(), *MyAddress()) : bIn ? FString::Printf(TEXT("Med i spillet   %d andre"), Guests.Num()) : TEXT("Leder efter spillet..."); }
uint32 ADkNet::Key(const FInternetAddr& A) const { return HashCombine(GetTypeHash(A.ToString(true)), Secret) | 1; }
void ADkNet::Send(uint8 T, uint8 Id, uint32 N, const void* D, int32 Len, const FInternetAddr& A) { if (!So) return; uint8 B[512]; check(Len + sizeof(FHead) <= sizeof(B)); const FHead H{ MAGIC, T, Id, N }; FMemory::Memcpy(B, &H, sizeof H); if (Len) FMemory::Memcpy(B + sizeof H, D, Len); int32 n = 0; So->SendTo(B, sizeof H + Len, n, A); }
void ADkNet::Spread(uint8 T, uint8 Id, uint32 N, const void* D, int32 Len, int32 Ex) { if (Mode == 2) { if (To && bIn) Send(T, Id, N, D, Len, *To); return; } for (const FPeer& P : Peers) if (P.Id != Ex) Send(T, Id, N, D, Len, *P.A); }
ADkGuest* ADkNet::Guest(int32 Id, bool bMake) { for (ADkGuest* G : Guests) if (G && G->Id == Id) return G; if (!bMake || Guests.Num() >= Max || Id == Me) return nullptr; ADkGuest* G = GetWorld()->SpawnActor<ADkGuest>(); G->Id = Id; G->Name = FString::Printf(TEXT("Spiller %d"), Id + 1); G->Heard = FPlatformTime::Seconds(); Guests.Add(G); return G; }
void ADkNet::Drop(int32 Id) { for (int32 i = Guests.Num(); i--;) if (Guests[i] && Guests[i]->Id == Id) { UE_LOG(LogTemp, Display, TEXT("DK net: player %d left"), Id); Guests[i]->Leave(); Guests.RemoveAt(i); } Peers.RemoveAll([&](const FPeer& P) { return P.Id == Id; }); }
void ADkNet::Broke(const FDkRam& R, float Len)
{
	const double t = FPlatformTime::Seconds(); if (!bIn || bApply || t < HitAt + .06) return; HitAt = t; FDkHit H; H.N = ++HitN; Put(H.Pos, R.Pos); Put(H.Dir, R.Dir); Put(H.Vel, R.Vel); H.Half = R.Half; H.Top = R.Top; H.Ground = R.Ground; H.Len = Len; Out.Add({ Me, H }); if (Mode == 1 && All.Num() < 600) All.Add({ Me, H });
}
void ADkNet::Hit(int32 From, const FDkHit& H)
{ // each blow is sent five times, because packets can get lost; it counts once
	const uint64 k = uint64(From) << 32 | H.N; if (Seen.Contains(k) || Todo.Num() > 600) return; if (!Good(H.Pos, 3, 4e6f) || !Good(H.Dir, 3, 1.01f) || !Good(H.Vel, 3, 2e4f) || !Good(&H.Half, 1, 300) || !Good(&H.Top, 1, 400) || !Good(&H.Ground, 1, 4e6f) || !Good(&H.Len, 1, 400)) return; if (Seen.Num() > 20000) Seen.Empty(); Seen.Add(k); Todo.Add({ From, H }); if (Mode == 1) { Out.Add({ From, H }); if (All.Num() < 600) All.Add({ From, H }); }
}
void ADkNet::Mine(FDkState& S) const
{
	FMemory::Memzero(S); S.Craft = -1; const auto* PC = Cast<ADkPlayerController>(GetWorld()->GetFirstPlayerController()); if (!PC) return; auto Rot = [](float* p, const FRotator& r) { p[0] = r.Pitch; p[1] = r.Yaw; p[2] = r.Roll; };
	if (const ADkCar* C = PC->Car()) { Put(S.Car, C->GetActorLocation()); Rot(S.CarR, C->GetActorRotation()); Put(S.CarV, C->GetVelocity()); S.Steer = FMath::Clamp(C->Wheels[0]->GetRelativeRotation().Yaw, -45.f, 45.f); if (C->Heads.Num() && C->Heads[0]->IsVisible()) S.Flags |= 4; } S.Kind = PC->InCar() ? 1 : PC->InCraft() ? 2 : 0;
	if (const ACharacter* M = Cast<ACharacter>(PC->GetPawn())) { Put(S.P, M->GetActorLocation()); Put(S.PV, M->GetVelocity()); S.Yaw = M->GetActorRotation().Yaw; if (const ADkCharacter* H = Cast<ADkCharacter>(M)) if (H->AirT > .22f) S.Flags |= 1; if (M->bIsCrouched) S.Flags |= 2; }
	if (const ADkCraft* C = PC->InCraft()) { S.Craft = C->Id; const ADkBoat* B = Cast<ADkBoat>(C); S.CraftType = !B ? 0 : B->Kind == TEXT("sail") ? 2 : B->Kind == TEXT("dinghy") ? 3 : 1; Put(S.C, C->GetActorLocation()); Rot(S.CR, C->GetActorRotation()); Put(S.CV, C->GetVelocity()); }
}
void ADkNet::Handle(const uint8* D, int32 Len, const FInternetAddr& A)
{ // everything that comes in from outside is checked before it is used
	FHead H; if (Len < int32(sizeof H)) return; FMemory::Memcpy(&H, D, sizeof H); if (H.M != MAGIC) return; D += sizeof H; Len -= sizeof H; const double t = FPlatformTime::Seconds(); auto Text = [&](const uint8* p, int32 n) { FString S(FUTF8ToTCHAR((const ANSICHAR*)p, FMath::Clamp(n, 0, 60))); FString R; for (TCHAR c : S) if (FChar::IsAlnum(c) || c == ' ' || c == '-' || c == '_' || c == '.') R += c; return R.Left(20).TrimStartAndEnd(); }; auto Call = [&](ADkGuest* G, const FString& S) { if (G && !S.IsEmpty()) G->Name = S; };
	if (Mode == 1)
	{
		FPeer* P = Peers.FindByPredicate([&](const FPeer& p) { return *p.A == A; });
		if (H.T == T_JOIN)
		{ // the caller first has to prove that it can hear us, so nobody can aim our answers at a third party
			const uint32 k = Key(A); if (H.N != k) { Send(T_TOKEN, 0, k, nullptr, 0, A); return; } if (!P) { if (Peers.Num() >= Max - 1) { Send(T_FULL, 0, 0, nullptr, 0, A); return; } int32 id = 1; while (Peers.ContainsByPredicate([&](const FPeer& p) { return p.Id == id; })) id++; FPeer N; N.A = A.Clone(); N.Id = id; N.Heard = t; P = &Peers[Peers.Add(N)]; Call(Guest(id, true), Text(D, Len)); UE_LOG(LogTemp, Display, TEXT("DK net: player %d joined"), id); for (auto It = Seen.CreateIterator(); It; ++It) if (*It >> 32 == uint64(id)) It.RemoveCurrent(); }
			P->Heard = t; Send(T_WELCOME, P->Id, 0, nullptr, 0, A); return;
		}
		if (!P) return; P->Heard = t; if (H.T == T_BYE) { const int32 id = P->Id; Drop(id); Spread(T_BYE, id, 0, nullptr, 0); return; }
		if (H.T == T_STATE && Len == sizeof(FDkState)) { FDkState S; FMemory::Memcpy(&S, D, Len); if (!Good(S)) return; if (ADkGuest* G = Guest(P->Id, true)) if (H.N > G->Seq) { G->Seq = H.N; G->Heard = t; G->Take(S); Spread(T_STATE, P->Id, H.N, D, Len, P->Id); } } else if (H.T == T_HIT && Len == sizeof(FDkHit)) { FDkHit K; FMemory::Memcpy(&K, D, Len); Hit(P->Id, K); }
		return;
	}
	if (H.T == T_TOKEN && !bIn) { To = A.Clone(); Token = H.N; Hello = 0; return; } if (!To || !(*To == A)) return; Heard = t;
	if (H.T == T_FULL) { Stop(); Said = TEXT("Spillet er fuldt"); return; } if (H.T == T_WELCOME) { if (!bIn) { bIn = true; Me = H.Id; UE_LOG(LogTemp, Display, TEXT("DK net: joined as player %d"), Me); if (ADkWeather* W = ADkWeather::Get(this)) W->Guided(true); } return; } if (!bIn) return;
	if (H.T == T_BYE) { if (H.Id == 0) { Stop(); Said = TEXT("V\u00e6rten lukkede spillet"); UE_LOG(LogTemp, Display, TEXT("DK net: the host left")); } else Drop(H.Id); }
	else if (H.T == T_STATE && Len == sizeof(FDkState) && H.Id < 64) { FDkState S; FMemory::Memcpy(&S, D, Len); if (!Good(S)) return; if (ADkGuest* G = Guest(H.Id, true)) if (H.N > G->Seq) { G->Seq = H.N; G->Heard = t; G->Take(S); } }
	else if (H.T == T_HIT && Len == sizeof(FDkHit) && H.Id != Me) { FDkHit K; FMemory::Memcpy(&K, D, Len); Hit(H.Id, K); }
	else if (H.T == T_NAME && H.Id != Me) Call(Guest(H.Id, false), Text(D, Len));
	else if (H.T == T_AIR && Len == sizeof(FDkAir)) { FDkAir K; FMemory::Memcpy(&K, D, Len); if (!Good(&K.Hour, 2, 48) || !Good(&K.Cloud, 10, 1e5f) || K.Day < 0 || K.Day > 200000) return; FDkSky S; S.Cloud = FMath::Clamp(K.Cloud, 0.f, 1.f); S.Rain = FMath::Clamp(K.Rain, 0.f, 50.f); S.Snow = FMath::Clamp(K.Snow, 0.f, 50.f); S.Depth = FMath::Clamp(K.Depth, 0.f, 2.f); S.Wind = FMath::Clamp(K.Wind, 0.f, 40.f); S.From = K.From; S.Gust = FMath::Clamp(K.Gust, 0.f, 60.f); S.Vis = FMath::Clamp(K.Vis, 60.f, 60000.f); S.Temp = K.Temp; S.Humid = K.Humid; S.Code = FMath::Clamp(K.Code, 0, 99); if (ADkWeather* W = ADkWeather::Get(this)) W->Guide(S, FDateTime(2020, 1, 1) + FTimespan::FromDays(K.Day), FMath::Clamp(K.Hour, 0.f, 24.f), FMath::Clamp(K.UtcOff, -12.f, 14.f)); }
}
void ADkNet::Read() { uint8 B[1024]; int32 n = 0; TSharedRef<FInternetAddr> A = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM)->CreateInternetAddr(FNetworkProtocolTypes::IPv4); for (int32 k = 0; k < 400 && So && So->RecvFrom(B, sizeof B, n, *A); k++) Handle(B, n, *A); }
void ADkNet::Tick(float Dt)
{
	Super::Tick(Dt); if (!So) return; Read(); if (!So) return; const double t = FPlatformTime::Seconds(); const FTCHARToUTF8 U(*Name.Left(20));
	if (Mode == 2 && !bIn) { if (t > Began + 12) { Stop(); Said = TEXT("Fandt ikke noget spil"); UE_LOG(LogTemp, Display, TEXT("DK net: found no game")); return; } if (t > Hello) { Hello = t + .7; Send(T_JOIN, 0, Token, U.Get(), U.Length(), *To); } return; }
	if (Mode == 2 && t > Heard + 8) { Stop(); Said = TEXT("Mistede forbindelsen"); UE_LOG(LogTemp, Display, TEXT("DK net: lost the host")); return; } if (Mode == 1) for (int32 i = Peers.Num(); i--;) if (t > Peers[i].Heard + 8) { const int32 id = Peers[i].Id; Drop(id); Spread(T_BYE, id, 0, nullptr, 0); }
	const auto* PC = Cast<ADkPlayerController>(GetWorld()->GetFirstPlayerController()); if (!PC || !PC->bStarted) return;
	if (t > Next) { Next = t + .05; FDkState S; Mine(S); Spread(T_STATE, Me, ++Seq, &S, sizeof S); if (Mode == 1) for (FPeer& P : Peers) if (P.Sent < All.Num()) { const FOld& O = All[P.Sent++]; if (O.From != P.Id) Send(T_HIT, O.From, 0, &O.H, sizeof(FDkHit), *P.A); } } // someone who comes later gets the damage done so far
	for (int32 i = Out.Num(); i--;) if (t > Out[i].At) { Out[i].At = t + .12; Spread(T_HIT, Out[i].From, 0, &Out[i].H, sizeof(FDkHit), Out[i].From); if (--Out[i].Left <= 0) Out.RemoveAt(i); }
	if (Mode == 1 && t > NextAir) { NextAir = t + 1; ADkWorld* W = ADkWorld::Get(this); const ADkWeather* X = ADkWeather::Get(this); if (W && X) { const FDkSky& S = X->Aim(); const FDkAir K{ float(W->Hour), float(W->UtcOff), int32((W->Date - FDateTime(2020, 1, 1)).GetDays()), S.Cloud, S.Rain, S.Snow, S.Depth, S.Wind, S.From, S.Gust, S.Vis, S.Temp, S.Humid, S.Code }; Spread(T_AIR, 0, 0, &K, sizeof K); } Spread(T_NAME, 0, 0, U.Get(), U.Length()); for (ADkGuest* G : Guests) if (G) { const FTCHARToUTF8 g(*G->Name); Spread(T_NAME, G->Id, 0, g.Get(), g.Length(), G->Id); } }
	ADkWorld* W = ADkWorld::Get(this); int32 done = 0; for (int32 i = 0; W && i < Todo.Num() && done < 4; i++)
	{ // the same blow on the same house here, once that part of the town is loaded
		FOld& O = Todo[i]; const FVector P = V3(O.H.Pos); if (!W->Ready(DkGeo::ToEN(P))) continue; if (!O.Until) O.Until = t + 6; FDkRam R; R.Pos = P; R.Dir = V3(O.H.Dir); R.Vel = V3(O.H.Vel); R.Half = O.H.Half; R.Top = O.H.Top; R.Ground = O.H.Ground; int32 n = 0; bApply = true; const float Kg = W->Ram(R, O.H.Len, n); bApply = false; done++; if (Kg > 0 || t > O.Until) { UE_LOG(LogTemp, Display, TEXT("DK net: blow from player %d %s, %.0f kg"), O.From, Kg > 0 ? TEXT("repeated") : TEXT("had no effect"), Kg); Todo.RemoveAt(i--); }
	}
}
