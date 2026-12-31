#include "DkNet.h"
#include "DkNisse.h"
#include "DkDent.h"
#include "DkPlate.h"
#include "ProceduralMeshComponent.h"
#include "DkAnim.h"
#include "DkCraft.h"
#include "DkHeli.h"
#include "DkGame.h"
#include "DkGeo.h"
#include "DkPawns.h"
#include "DkWeather.h"
#include "DkWorld.h"
#include "DkUpdate.h"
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
#include "DkDig.h"
#include "Misc/App.h"
#include "Misc/Parse.h"
#include "SocketSubsystem.h"
#include "Sockets.h"
#include "AddressInfoTypes.h"
#include "Async/Async.h"
#include "Misc/SecureHash.h"

static constexpr uint32 MAGIC = 0x584E4B44; // "DKNX". This, the header, JOIN's first two bytes, TOKEN and OLD never change: that is how two versions can tell each other that they differ
static constexpr uint16 PROTO = 5; // goes up when any other packet changes, here and in server/denmark_server.py; server/check_sync.py watches over it
#pragma pack(push, 1)
struct FHead { uint32 M; uint8 T, Id; uint32 N; };
#pragma pack(pop)
enum : uint8 { T_JOIN = 1, T_TOKEN, T_WELCOME, T_STATE, T_HIT, T_AIR, T_BYE, T_NAME, T_FULL, T_SAVED, T_THING, T_ACK, T_DENY, T_OLD, T_DIG, T_LAND, T_HAVE }; // from T_SAVED on: only with server/denmark_server.py
#pragma pack(push, 1)
struct FThing { int16 Id; float P[3], R[3]; };
#pragma pack(pop)
static_assert(sizeof(FHead) == 10 && sizeof(FDkState) == 125 && sizeof(FDkHit) == 56 && sizeof(FThing) == 26 && sizeof(FDkAir) == 56 && sizeof(FDkCell) == 12, "a packet changed: raise PROTO here and in the server, and mend server/denmark_server.py");
static FVector V3(const float* p) { return FVector(p[0], p[1], p[2]); } static void Put(float* p, const FVector& v) { p[0] = v.X; p[1] = v.Y; p[2] = v.Z; }
static bool Good(const float* p, int32 n, float Lim) { for (int32 i = 0; i < n; i++) if (!FMath::IsFinite(p[i]) || FMath::Abs(p[i]) > Lim) return false; return true; }
static bool Good(const FDkHit& H) { return Good(H.Pos, 3, 4e8f) && Good(H.Dir, 3, 1.01f) && Good(H.Vel, 3, 2e4f) && Good(&H.Half, 1, 300) && Good(&H.Top, 1, 400) && Good(&H.Ground, 1, 4e8f) && Good(&H.Len, 1, 400); }
static bool Good(const FDkState& S) { return S.Kind < 3 && S.CraftType < 4 && Good(S.Car, 3, 4e8f) && Good(S.CarR, 3, 720) && Good(S.CarV, 3, 3e4f) && Good(&S.Steer, 1, 90) && Good(S.P, 3, 4e8f) && Good(S.PV, 3, 3e4f) && Good(&S.Yaw, 1, 720) && Good(S.C, 3, 4e8f) && Good(S.CR, 3, 720) && Good(S.CV, 3, 3e4f) && S.Model < FDkModel::Num && S.Look.Good() && FDkPlate::Good(S.Plate); }

// ------------------------------------------------------------------ the others
ADkGuest::ADkGuest()
{
	PrimaryActorTick.bCanEverTick = true; Dents = CreateDefaultSubobject<UDkDents>(TEXT("Dents")); SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root"))); auto Abs = [&](USceneComponent* C) { C->SetupAttachment(RootComponent); C->SetUsingAbsoluteLocation(true); C->SetUsingAbsoluteRotation(true); };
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
	const FVector v0 = bAny && S.Kind == 1 ? V3(S.CarV) : FVector::ZeroVector; S = N; Got = FPlatformTime::Seconds(); bAny = true; Dress();
	if (!(S.Flags & 16)) { if (Dents->Blows) Dents->Mend(); DentAt = 0; }
	else
	{ // where they were hit is seen from how their speed changed; one who comes with an old dent gets one in front
		const FTransform X(FRotator(S.CarR[0], S.CarR[1], S.CarR[2])); const FDkModel& m = FDkModel::Get(S.Model); const FVector dv = v0.IsZero() ? FVector::ZeroVector : V3(S.CarV) - v0; if (!DentAt) DentAt = Got; const FVector d = X.InverseTransformVectorNoScale(dv).GetSafeNormal2D();
		if (dv.Size2D() > 350) Dents->Blow(FVector(FMath::Clamp(-d.X * 1.4, -1., 1.) * m.HalfL, FMath::Clamp(-d.Y * 1.4, -1., 1.) * m.HalfW, 58), d, float(dv.Size2D())); else if (!Dents->Blows && Got > DentAt + 1) Dents->Blow(FVector(m.HalfL, 0, 58), FVector(-1, 0, 0), 600);
	}
	Figure();
	const bool foot = S.Kind == 0, craft = S.Kind == 2; if (Man->IsVisible() != foot) { Man->SetVisibility(foot); Cap->SetCollisionEnabled(foot ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision); } for (auto& L : Heads) L->SetVisibility((S.Flags & 4) != 0);
	if (const int32 ct = S.CraftType == 0 && DkMade::KindOf(S.Craft) == DkMade::Heli ? 4 : S.CraftType; craft && ct == 4 && Shown != 4) { Shown = 4; CraftM[0]->SetStaticMesh(ADkHeli::Shape(this, false)); CraftM[1]->SetStaticMesh(ADkHeli::Shape(this, true)); CraftM[1]->SetRelativeLocation(FVector(0, 0, 172)); CraftBox->SetBoxExtent(FVector(150, 90, 90)); CraftBox->SetVisibility(true, true); CraftBox->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics); CraftBox->SetWorldLocation(DkWire::Pos(S.C)); }
	else if (craft && Shown != ct) { Shown = ct; CraftM[1]->SetRelativeLocationAndRotation(FVector(212, 0, -5), FRotator::ZeroRotator); static const TCHAR* L[] = { TEXT("Plane"), TEXT("Motorboat"), TEXT("Sailboat"), TEXT("Dinghy") }; auto M = [](const TCHAR* n) { return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Craft/Import/craft/StaticMeshes/DK_%s.DK_%s"), n, n)); }; CraftM[0]->SetStaticMesh(M(L[Shown])); CraftM[1]->SetStaticMesh(Shown ? nullptr : M(TEXT("Disc"))); CraftBox->SetBoxExtent(Shown == 0 ? FVector(190, 60, 45) : Shown == 1 ? FVector(300, 105, 30) : Shown == 2 ? FVector(430, 130, 30) : FVector(195, 75, 30)); CraftBox->SetVisibility(true, true); CraftBox->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics); CraftBox->SetWorldLocation(DkWire::Pos(S.C)); }
	if (!craft) Free(); else if (Taken != S.Craft) { Free(); Taken = S.Craft; }
}
FTransform ADkGuest::Stands() const { return Cap->GetComponentTransform(); }
void ADkGuest::Figure()
{ // the body they chose, and who walks along
	const int32 b = S.Look.Body < FDkLook::Bodies ? S.Look.Body : 1 + Id % (FDkLook::Bodies - 1); if (b != Body) { Body = b; Man->SetSkeletalMesh(FDkLook::Model(b)); } if (Man->GetRelativeScale3D().X != S.Look.Size()) Man->SetRelativeScale3D(FVector(S.Look.Size()));
	const int32 k = S.Flags & 8 ? 0 : S.Look.Mate & 127; const bool f = (S.Look.Mate & 128) != 0; if (k && !Mate) { Mate = GetWorld()->SpawnActor<ADkMate>(); Mate->Of = this; } if (Mate) { if (Mate->bFancy != f) Mate->Dress(f); Mate->Become(k); }
}
void ADkGuest::Dress()
{ // the model and colour they drive
	const uint32 c = S.Col[0] | S.Col[1] << 8 | S.Col[2] << 16; const FString q = FDkPlate::Unpack(S.Plate); if (Look == S.Model && LookC == c && Plate == q) return; Plate = q; Look = S.Model; LookC = c; const FDkModel& m = FDkModel::Get(Look); auto L = [](const TCHAR* P) { return P ? LoadObject<UStaticMesh>(nullptr, P) : nullptr; }; MidZ = 56 + (m.High - 142) / 2; WheelR = m.R; CarBox->SetBoxExtent(FVector(m.HalfL, m.HalfW, MidZ - 25));
	UStaticMesh* W = L(m.Wheel); CarM[0]->EmptyOverrideMaterials(); CarM[0]->SetStaticMesh(L(m.Body)); CarM[1]->SetStaticMesh(L(m.Glass)); if (Look != FDkModel::Own) { const int32 i = CarM[0]->GetMaterialIndex(TEXT("Paint")); if (i >= 0) CarM[0]->SetMaterial(i, ADkCar::Paint(this, FLinearColor(FColor(S.Col[0], S.Col[1], S.Col[2])), CarM[0]->GetMaterial(i))); }
	const FVector o(0, 0, -MidZ); CarM[0]->SetRelativeLocation(o); CarM[1]->SetRelativeLocation(o); const float mr = m.WheelR > 0 ? m.WheelR : W ? W->GetBounds().BoxExtent.Z : 31, k = m.R / mr; for (int32 i = 0; i < 4; i++) { CarM[2 + i]->SetStaticMesh(W); CarM[2 + i]->SetRelativeScale3D(FVector(k, m.WheelW, k)); CarM[2 + i]->SetRelativeLocation(o + FVector(i < 2 ? m.Front : m.Back, i % 2 ? m.Track : -m.Track, m.R)); } for (int32 i = 0; i < Heads.Num(); i++) Heads[i]->SetRelativeLocation(FVector(m.HalfL - 17, (i ? 1 : -1) * (m.HalfW - 17), 62 - MidZ)); Dents->Parts({ CarM[0], CarM[1] }); FDkPlate::Mount(CarM[0], Look, Plate, false, Plates);
}
void ADkGuest::Free()
{ // they climbed out: the craft now stands where they left it, for everybody
	if (Shown < 0) return; CraftBox->SetVisibility(false, true); CraftBox->SetCollisionEnabled(ECollisionEnabled::NoCollision); const FTransform X = CraftBox->GetComponentTransform(); Shown = -1; const auto* PC = Cast<ADkPlayerController>(GetWorld()->GetFirstPlayerController()); if (PC && PC->Sites) for (ADkCraft* C : PC->Sites->Crafts) if (IsValid(C) && C->Id == Taken && C->bTaken) { C->bTaken = false; C->SetActorHiddenInGame(false); C->SetActorEnableCollision(true); C->Place(X.GetLocation(), X.Rotator(), FVector::ZeroVector); } Taken = -1;
}
void ADkGuest::Leave() { Free(); if (Mate) Mate->Destroy(); Destroy(); }
void ADkGuest::Move(USceneComponent* C, const float* P, const FRotator& R, const float* V, float Dt)
{ // carries on along the last known velocity, and closes the gap smoothly
	const double age = FMath::Min(.35, FPlatformTime::Seconds() - Got); const FVector T = DkWire::Pos(P) + V3(V) * age, L = C->GetComponentLocation(); const bool jump = bFresh || FVector::Dist(T, L) > 2500; const float a = jump ? 1 : 1 - FMath::Exp(-Dt * 14); C->SetWorldLocationAndRotation(FMath::Lerp(L + (jump ? FVector::ZeroVector : V3(V) * Dt), T, a), FQuat::Slerp(C->GetComponentQuat(), R.Quaternion(), a));
}
void ADkGuest::Tick(float Dt)
{
	Super::Tick(Dt); if (!bAny) return; const FRotator r(S.CarR[0], S.CarR[1], S.CarR[2]); FDkState Q = S; DkWire::Set(Q.Car, DkWire::Pos(S.Car) + r.RotateVector(FVector(0, 0, MidZ))); Move(CarBox, Q.Car, r, S.CarV, Dt); Roll = FMath::Fmod(Roll - FMath::RadiansToDegrees(float(V3(S.CarV) | r.Vector()) / WheelR) * Dt, 360.f); for (int32 i = 0; i < 4; i++) CarM[2 + i]->SetRelativeRotation(FQuat(FRotator(0, i < 2 ? S.Steer : 0, 0)) * FQuat(FRotator(Roll, 0, 0)) * FQuat(FRotator(0, i % 2 ? 180 : 0, 0)));
	if (S.Kind == 0)
	{
		Move(Cap, S.P, FRotator(0, S.Yaw, 0), S.PV, Dt); const float v = V3(S.PV).Size2D(); const bool air = S.Flags & 1; if (UDkAnim* A = UDkAnim::On(Man)) { A->Belly = S.Look.Belly / 100.f; if (air) A->Play(TEXT("run"), Dt, .12f); else if (S.Flags & 2) A->Play(TEXT("crouch"), Dt); else A->Gait(v / S.Look.Size(), Dt); } if (S.Flags & 64 && Swing <= 0) Swing = 1; Swing = FMath::Max(0.f, Swing - Dt * 2.6f); ADkDig::Hold(Man, (S.Flags & 32) != 0, false, Swing, S.Look.Size()); if (Mate) Mate->Spade((S.Flags & 32) != 0, 0);
	}
	if (S.Kind == 2) { if (Shown == 4) CraftM[1]->AddLocalRotation(FRotator(0, 2100 * Dt, 0)); Move(CraftBox, S.C, FRotator(S.CR[0], S.CR[1], S.CR[2]), S.CV, Dt); if (const auto* PC = Cast<ADkPlayerController>(GetWorld()->GetFirstPlayerController())) if (PC->Sites) for (ADkCraft* C : PC->Sites->Crafts) if (IsValid(C) && C->Id == Taken && !C->bTaken && !C->GetController()) { C->bTaken = true; C->SetActorHiddenInGame(true); C->SetActorEnableCollision(false); } }
	bFresh = false;
}

// ------------------------------------------------------------------ the line between the games
ADkNet::ADkNet() { PrimaryActorTick.bCanEverTick = true; PrimaryActorTick.bTickEvenWhenPaused = true; }
ADkNet* ADkNet::Get(const UObject* C) { for (TActorIterator<ADkNet> It(C->GetWorld()); It; ++It) return *It; return nullptr; }
void ADkNet::BeginPlay()
{
	Super::BeginPlay(); GConfig->GetString(TEXT("Denmark"), TEXT("PlayerName"), Name, GGameUserSettingsIni); FParse::Value(FCommandLine::Get(), TEXT("DkName="), Name); Secret = uint32(FMath::Rand()) << 16 ^ FPlatformTime::Cycles(); FString A, K; auto Ini = [](const TCHAR* n, FString& v) { GConfig->GetString(TEXT("Denmark"), n, v, GGameUserSettingsIni); }; Ini(TEXT("ServerAddress"), Address); Ini(TEXT("ServerCode"), Code); Ini(TEXT("PlayerKey"), K); if (K.Len() != 32) { K = FGuid::NewGuid().ToString(EGuidFormats::Digits); GConfig->SetString(TEXT("Denmark"), TEXT("PlayerKey"), *K, GGameUserSettingsIni); GConfig->Flush(false, GGameUserSettingsIni); } /* this key is who we are to a server: it finds our place again by it */
	FParse::Value(FCommandLine::Get(), TEXT("DkCode="), Code); FParse::Value(FCommandLine::Get(), TEXT("DkKey="), K); if (K.Len() == 32) HexToBytes(K, MyKey); if (Name.IsEmpty() || Name == TEXT("Spiller")) Name = FDkNisse::Called(FCrc::StrCrc32(*K)); /* a name that goes with who we are, until another is chosen */ UE_LOG(LogTemp, Display, TEXT("DK name: %s, with %s"), *Name, *FDkNisse::MateOf(Name, 1)); bool bAuto = true; /* together unless the player once chose to be alone */ const bool chose = GConfig->GetBool(TEXT("Denmark"), TEXT("ServerAuto"), bAuto, GGameUserSettingsIni); FString Test; const bool test = FParse::Value(FCommandLine::Get(), TEXT("DkWorld="), Test); if (!chose || Address.IsEmpty() || test) Address = TEXT("*"); if (test && FApp::IsUnattended()) bAuto = true; if (FParse::Param(FCommandLine::Get(), TEXT("DkAlone"))) bAuto = false;
	if (FParse::Param(FCommandLine::Get(), TEXT("DkHost"))) Host(); else if (FParse::Value(FCommandLine::Get(), TEXT("DkJoin="), A)) Join(A == TEXT("lan") ? FString() : A); else if (bAuto && (test || !FApp::IsUnattended()) && (Address != TEXT("*") || !ADkUpdate::Server().IsEmpty())) { Join(Address); Again = FPlatformTime::Seconds() + 5; /* keeps trying when the server is down just now */ }
}
void ADkNet::Remember(bool b) { GConfig->SetString(TEXT("Denmark"), TEXT("ServerAddress"), *Address, GGameUserSettingsIni); GConfig->SetString(TEXT("Denmark"), TEXT("ServerCode"), *Code, GGameUserSettingsIni); GConfig->SetBool(TEXT("Denmark"), TEXT("ServerAuto"), b, GGameUserSettingsIni); GConfig->Flush(false, GGameUserSettingsIni); }
void ADkNet::EndPlay(const EEndPlayReason::Type R) { Stop(); Super::EndPlay(R); }
bool ADkNet::Open(int32 P)
{
	ISocketSubsystem* SS = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM); So = SS->CreateSocket(NAME_DGram, TEXT("Denmark"), FNetworkProtocolTypes::IPv4); if (!So) return false; So->SetNonBlocking(true); So->SetBroadcast(true); int32 n = 0; So->SetReceiveBufferSize(1 << 18, n); TSharedRef<FInternetAddr> A = SS->CreateInternetAddr(FNetworkProtocolTypes::IPv4); A->SetAnyAddress(); A->SetPort(P); if (So->Bind(*A)) return true; SS->DestroySocket(So); So = nullptr; return false;
}
bool ADkNet::Host() { Stop(); if (!Open(Port)) { Said = TEXT("Kunne ikke \u00e5bne spillet for andre"); UE_LOG(LogTemp, Display, TEXT("DK net: port %d is taken"), Port); return false; } Mode = 1; Me = 0; bIn = true; Said.Reset(); UE_LOG(LogTemp, Display, TEXT("DK net: host on port %d"), Port); return true; }
bool ADkNet::Join(const FString& Where)
{
	Stop(); ISocketSubsystem* SS = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM); const FString Full = Where.TrimStartAndEnd(); /* *: the world that is open to everybody, wherever it is now */ const bool open = Full == TEXT("*"); FString H = open ? ADkUpdate::Server() : Full, P; if (open && H.IsEmpty()) { Said = TEXT("Der er ingen \u00e5ben verden lige nu"); return false; } int32 p = Port; if (H.Split(TEXT(":"), &H, &P)) p = FCString::Atoi(*P); TSharedRef<FInternetAddr> A = SS->CreateInternetAddr(FNetworkProtocolTypes::IPv4); bool ok = true; A->SetIp(H.IsEmpty() ? TEXT("255.255.255.255") : *H, ok); A->SetPort(p); if (p < 1 || p > 65535) { Said = TEXT("Adressen skal ligne 192.168.1.20 eller spil.eksempel.dk"); return false; } if (!Open(0)) { Said = TEXT("Ingen netforbindelse"); return false; } Address = Full; const int32 No = ++JoinNo; if (ok) To = A; else { /* a name: look it up without holding the game up */ TWeakObjectPtr<ADkNet> Me_(this); Async(EAsyncExecution::Thread, [=] { const FAddressInfoResult R = SS->GetAddressInfo(*H, nullptr, EAddressInfoFlags::Default, FNetworkProtocolTypes::IPv4); TSharedPtr<FInternetAddr> F; if (R.ReturnCode == SE_NO_ERROR && R.Results.Num()) { F = R.Results[0].Address; F->SetPort(p); } AsyncTask(ENamedThreads::GameThread, [=] { ADkNet* N = Me_.Get(); if (!N || N->JoinNo != No || N->Mode != 2) return; if (F) { N->To = F; N->Began = FPlatformTime::Seconds(); } else { N->Stop(); N->Said = TEXT("Kender ikke adressen ") + H; } }); }); } Mode = 2; bIn = false; Token = 0; Hello = 0; Began = Heard = FPlatformTime::Seconds(); Said.Reset(); return true;
}
void ADkNet::Stop()
{
	if (So) { if (bIn) { if (Mode == 1) Spread(T_BYE, 0, 0, nullptr, 0); else if (To) Send(T_BYE, Me, Token, nullptr, 0, *To); } So->Close(); ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM)->DestroySocket(So); So = nullptr; } for (auto& G : Guests) if (G) G->Leave(); Guests.Empty(); Peers.Empty(); Out.Empty(); Todo.Empty(); All.Empty(); Seen.Empty(); if (Mode == 2) if (ADkWeather* W = ADkWeather::Get(this)) W->Guided(false); Mode = 0; bIn = false; To.Reset(); JoinNo++; Again = 0; Early.Empty(); if (bServer) { bServer = false; if (ADkWeather* W = ADkWeather::Get(this)) W->Shared(false); }
}
FString ADkNet::MyAddress() const { bool b; TSharedRef<FInternetAddr> A = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM)->GetLocalHostAddr(*GLog, b); return A->ToString(false); }
FString ADkNet::Status() const { return Mode == 0 ? Said : Mode == 1 ? FString::Printf(TEXT("Du er v\u00e6rt   %d med   Adresse %s"), Peers.Num(), *MyAddress()) : bIn ? FString::Printf(TEXT("%s   %d andre"), bServer ? TEXT("Den f\u00e6lles verden") : TEXT("Med i spillet"), [&] { int32 n = 0; for (const ADkGuest* G : Guests) if (G && !(G->S.Flags & 8)) n++; return n; }()) + (bServer && FPlatformTime::Seconds() < InAt + 40 ? TEXT("   De kan se dit navn, din bil og hvor du er. Tryk O for at skifte navn eller spille alene") : TEXT("")) : TEXT("Leder efter spillet..."); }
uint32 ADkNet::Key(const FInternetAddr& A) const { return HashCombine(GetTypeHash(A.ToString(true)), Secret) | 1; }
void ADkNet::Send(uint8 T, uint8 Id, uint32 N, const void* D, int32 Len, const FInternetAddr& A) { if (!So) return; uint8 B[512]; check(Len + sizeof(FHead) <= sizeof(B)); const FHead H{ MAGIC, T, Id, N }; FMemory::Memcpy(B, &H, sizeof H); if (Len) FMemory::Memcpy(B + sizeof H, D, Len); int32 n = 0; So->SendTo(B, sizeof H + Len, n, A); }
void ADkNet::Spread(uint8 T, uint8 Id, uint32 N, const void* D, int32 Len, int32 Ex) { if (Mode == 2) { if (To && bIn) Send(T, Id, N, D, Len, *To); return; } for (const FPeer& P : Peers) if (P.Id != Ex) Send(T, Id, N, D, Len, *P.A); }
ADkGuest* ADkNet::Guest(int32 Id, bool bMake) { for (ADkGuest* G : Guests) if (G && G->Id == Id) return G; if (!bMake || Guests.Num() >= (bServer ? Room : Max) || Id == Me) return nullptr; ADkGuest* G = GetWorld()->SpawnActor<ADkGuest>(); G->Id = Id; G->Name = FString::Printf(TEXT("Spiller %d"), Id + 1); G->Heard = FPlatformTime::Seconds(); Guests.Add(G); return G; }
void ADkNet::Drop(int32 Id) { for (int32 i = Guests.Num(); i--;) if (Guests[i] && Guests[i]->Id == Id) { UE_LOG(LogTemp, Display, TEXT("DK net: player %d left"), Id); Guests[i]->Leave(); Guests.RemoveAt(i); } Peers.RemoveAll([&](const FPeer& P) { return P.Id == Id; }); }
void ADkNet::Broke(const FDkRam& R, float Len)
{
	const double t = FPlatformTime::Seconds(); if (!bIn || bApply || t < HitAt + .06) return; HitAt = t; FDkHit H; H.N = ++HitN; DkWire::Set(H.Pos, R.Pos); Put(H.Dir, R.Dir); Put(H.Vel, R.Vel); H.Half = R.Half; H.Top = R.Top; H.Ground = R.Ground; H.Len = Len; Out.Add({ Me, H }); if (Mode == 1 && All.Num() < 600) All.Add({ Me, H });
}
void ADkNet::Hit(int32 From, const FDkHit& H)
{ // each blow is sent five times, because packets can get lost; it counts once
	const uint64 k = uint64(From) << 32 | H.N; if (Seen.Contains(k) || Todo.Num() > 600) return; if (!Good(H)) return; if (Seen.Num() > 20000) Seen.Empty(); Seen.Add(k); Todo.Add({ From, H }); if (Mode == 1) { Out.Add({ From, H }); if (All.Num() < 600) All.Add({ From, H }); }
}
void ADkNet::Dig(const TArray<FDkCell>& C) { if (bIn && bServer && To && C.Num() && C.Num() <= 16) Send(T_DIG, Me, 0, C.GetData(), C.Num() * sizeof(FDkCell), *To); }
void ADkNet::Mine(FDkState& S) const
{
	FMemory::Memzero(&S, sizeof S); S.Craft = -1; S.Look = FDkLook(); S.Model = FDkModel::Own; const auto* PC = Cast<ADkPlayerController>(GetWorld()->GetFirstPlayerController()); if (!PC) return; S.Look = PC->Look; FDkPlate::Pack(S.Plate, FDkPlate::Mine()); auto Rot = [](float* p, const FRotator& r) { p[0] = r.Pitch; p[1] = r.Yaw; p[2] = r.Roll; };
	if (const ADkCar* C = PC->Car()) { S.Model = C->Model; const FColor c = C->Colour.ToFColor(true); S.Col[0] = c.R; S.Col[1] = c.G; S.Col[2] = c.B; DkWire::Set(S.Car, C->GetActorLocation()); Rot(S.CarR, C->GetActorRotation()); Put(S.CarV, C->GetVelocity()); S.Steer = FMath::Clamp(C->Wheels[0]->GetRelativeRotation().Yaw, -45.f, 45.f); if (C->Heads.Num() > 1 && (C->Heads[0]->IsVisible() || C->Heads[1]->IsVisible())) S.Flags |= 4; if (C->Dents->Blows) S.Flags |= 16; } S.Kind = PC->InCar() ? 1 : PC->InCraft() ? 2 : 0;
	if (const ACharacter* M = Cast<ACharacter>(PC->GetPawn())) { DkWire::Set(S.P, M->GetActorLocation()); Put(S.PV, M->GetVelocity()); S.Yaw = M->GetActorRotation().Yaw; if (const ADkCharacter* H = Cast<ADkCharacter>(M)) if (H->AirT > .22f) S.Flags |= 1; if (M->bIsCrouched) S.Flags |= 2; if (const ADkDig* G = ADkDig::Get(this)) if (G->bOut) S.Flags |= G->Swing > .3f ? 96 : 32; }
	if (const ADkCraft* C = PC->InCraft()) { S.Craft = C->Id; const ADkBoat* B = Cast<ADkBoat>(C); S.CraftType = !B ? 0 : B->Kind == TEXT("sail") ? 2 : B->Kind == TEXT("dinghy") ? 3 : 1; DkWire::Set(S.C, C->GetActorLocation()); Rot(S.CR, C->GetActorRotation()); Put(S.CV, C->GetVelocity()); }
}
void ADkNet::Handle(const uint8* D, int32 Len, const FInternetAddr& A)
{ // everything that comes in from outside is checked before it is used
	FHead H; if (Len < int32(sizeof H)) return; FMemory::Memcpy(&H, D, sizeof H); if (H.M != MAGIC) return; D += sizeof H; Len -= sizeof H; const double t = FPlatformTime::Seconds(); auto Text = [&](const uint8* p, int32 n) { FString S(FUTF8ToTCHAR((const ANSICHAR*)p, FMath::Clamp(n, 0, 60))); FString R; for (TCHAR c : S) if (FChar::IsAlnum(c) || c == ' ' || c == '-' || c == '_' || c == '.') R += c; return R.Left(20).TrimStartAndEnd(); }; auto Call = [&](ADkGuest* G, const FString& S) { if (G && !S.IsEmpty()) G->Name = S; };
	if (Mode == 1)
	{
		FPeer* P = Peers.FindByPredicate([&](const FPeer& p) { return *p.A == A; });
		if (H.T == T_JOIN)
		{ // the caller first has to prove that it can hear us, so nobody can aim our answers at a third party
			const uint32 k = Key(A); if (H.N != k) { Send(T_TOKEN, 0, k, nullptr, 0, A); return; } if (Len < 2) return; uint16 v; FMemory::Memcpy(&v, D, 2); if (v != PROTO) { Send(T_OLD, 1, PROTO, nullptr, 0, A); return; } D += 2; Len -= 2; if (Len < 36) return; if (!P) { if (Peers.Num() >= Max - 1) { Send(T_FULL, 0, 0, nullptr, 0, A); return; } int32 id = 1; while (Peers.ContainsByPredicate([&](const FPeer& p) { return p.Id == id; })) id++; FPeer N; N.A = A.Clone(); N.Id = id; N.Heard = t; P = &Peers[Peers.Add(N)]; Call(Guest(id, true), Text(D + 36, Len - 36)); UE_LOG(LogTemp, Display, TEXT("DK net: player %d joined"), id); for (auto It = Seen.CreateIterator(); It; ++It) if (*It >> 32 == uint64(id)) It.RemoveCurrent(); }
			P->Heard = t; Send(T_WELCOME, P->Id, 0, nullptr, 0, A); return;
		}
		if (!P) return; P->Heard = t; if (H.T == T_BYE) { const int32 id = P->Id; Drop(id); Spread(T_BYE, id, 0, nullptr, 0); return; }
		if (H.T == T_STATE && Len == sizeof(FDkState)) { FDkState S; FMemory::Memcpy(&S, D, Len); if (!Good(S)) return; if (ADkGuest* G = Guest(P->Id, true)) if (H.N > G->Seq) { G->Seq = H.N; G->Heard = t; G->Take(S); Spread(T_STATE, P->Id, H.N, D, Len, P->Id); } } else if (H.T == T_HIT && Len == sizeof(FDkHit)) { FDkHit K; FMemory::Memcpy(&K, D, Len); Hit(P->Id, K); }
		return;
	}
	if (H.T == T_TOKEN && !bIn) { To = A.Clone(); Token = H.N; Hello = 0; return; } if (!To || !(*To == A)) return; Heard = t;
	if (H.T == T_OLD && !bIn)
	{ // the two sides are of different versions. A server that is behind is about to be updated; one that is ahead needs this game updated
		const bool newer = H.N > PROTO, host = H.Id == 1; UE_LOG(LogTemp, Display, TEXT("DK net: the other side speaks version %u, this game %d"), H.N, PROTO); const FString A0 = Address; Stop(); Address = A0;
		if (newer) { Said = TEXT("Der er en ny version af spillet. Tryk U for at opdatere"); if (!host) Remember(true); /* joins by itself after the update */ if (ADkUpdate* Up = ADkUpdate::Get(this)) Up->Check(true); }
		else if (host) Said = TEXT("V\u00e6rtens spil er en \u00e6ldre version. V\u00e6rten skal opdatere"); else { Said = TEXT("Serveren er ved at blive opdateret. Pr\u00f8ver igen..."); Again = t + 15; } return;
	}
	if (H.T == T_FULL) { const bool all = Address == TEXT("*") || Again > 0; Stop(); Said = all ? TEXT("Den f\u00e6lles verden er fuld. Pr\u00f8ver igen...") : TEXT("Spillet er fuldt"); if (all) Again = t + 15; UE_LOG(LogTemp, Display, TEXT("DK net: full")); return; } if (H.T == T_DENY) { Stop(); Said = TEXT("Forkert adgangskode"); UE_LOG(LogTemp, Display, TEXT("DK net: wrong code")); return; }
	auto Enter = [&](int32 Id) { if (ADkDig* G = ADkDig::Get(this)) G->Joined(false); bIn = true; InAt = t; Me = Id; UE_LOG(LogTemp, Display, TEXT("DK net: joined as player %d%s"), Me, bServer ? TEXT(" on a server") : TEXT("")); if (ADkWeather* W = ADkWeather::Get(this)) { if (bServer) W->Shared(true); else W->Guided(true); } if (bServer && !FApp::IsUnattended()) Remember(true); }; ADkPlayerController* PC = Cast<ADkPlayerController>(GetWorld()->GetFirstPlayerController());
	if (H.T == T_WELCOME) { if (bIn) return; if (Len == 12) { uint32 w[3]; FMemory::Memcpy(w, D, 12); if (w[0] != World) { if (ADkDig* G = ADkDig::Get(this)) G->Joined(true); World = w[0]; bPlaced = false; Past.Empty(); Did.Empty(); Until.Empty(); } bServer = true; if (w[2] && !bPlaced) { Me = H.Id; return; /* first our saved place, or we would overwrite it */ } if (!bPlaced && Address == TEXT("*")) { /* new in the open world: never show others where we came from */ if (!PC || !PC->bStarted) return; FDkState S; Mine(S); if (!PC->Newcomer(S)) { Stop(); Said = TEXT("Fandt ikke et sted at starte"); return; } PC->Restore(S); if (!PC->bRestore) { Stop(); Said = TEXT("Stig ud, f\u00f8r du g\u00e5r med"); return; } } bPlaced = true; } Enter(H.Id); return; }
	if (H.T == T_SAVED && bServer && !bIn && !bPlaced && Len == sizeof(FDkState)) { FDkState S; FMemory::Memcpy(&S, D, Len); if (!PC || !PC->bStarted) return; bPlaced = true; if (Good(S)) PC->Restore(S); Enter(H.Id); return; } if (!bIn) return;
	if (bServer && H.T == T_HIT && Len == sizeof(FDkHit)) { FDkHit K; FMemory::Memcpy(&K, D, Len); if (H.N <= uint32(Past.Num()) || H.N > uint32(Past.Num()) + 5000) return; if (!Good(K)) K.Len = -1; /* keeps its number, does nothing */ Early.Add(H.N, { K, H.Id == Me }); while (const auto* q = Early.Find(Past.Num() + 1)) { Past.Add(q->Key); Did.Add(q->Value || q->Key.Len < 0); Early.Remove(Past.Num()); } return; }
	if (bServer && H.T == T_LAND && Len >= 12 && (Len - 12) % sizeof(FDkCell) == 0) { struct { int32 X, Y; uint32 N; } h; FMemory::Memcpy(&h, D, 12); TArray<FDkCell> C; C.SetNumUninitialized((Len - 12) / sizeof(FDkCell)); FMemory::Memcpy(C.GetData(), D + 12, Len - 12); if (ADkDig* G = ADkDig::Get(this)) { h.N = G->Land(h.X, h.Y, H.N, h.N, C.GetData(), C.Num()); Send(T_HAVE, Me, 0, &h, sizeof h, *To); } return; }
	if (H.T == T_THING && Len == sizeof(FThing)) { FThing K; FMemory::Memcpy(&K, D, Len); if (Good(K.P, 3, 4e8f) && Good(K.R, 3, 720) && PC && PC->Sites) for (ADkCraft* C : PC->Sites->Crafts) if (IsValid(C) && C->Id == K.Id && !C->bTaken && !C->GetController() && FVector::Dist(C->GetActorLocation(), DkWire::Pos(K.P)) > 300) { C->Place(DkWire::Pos(K.P), FRotator(K.R[0], K.R[1], K.R[2]), FVector::ZeroVector); UE_LOG(LogTemp, Display, TEXT("DK net: craft %d stands where it was left"), C->Id); } if (Good(K.P, 3, 4e8f) && Good(K.R, 3, 720) && PC && PC->Sites && PC->bStarted && DkMade::KindOf(K.Id) >= 0 && !PC->Sites->Crafts.ContainsByPredicate([&](const ADkCraft* C) { return IsValid(C) && C->Id == K.Id; }) && FVector::Dist2D(DkWire::Pos(K.P), PC->PlayerCameraManager->GetCameraLocation()) < 250000) if (DkMade::Make(GetWorld(), K.Id, DkWire::Pos(K.P), FRotator(K.R[0], K.R[1], K.R[2]))) UE_LOG(LogTemp, Display, TEXT("DK net: craft %d, made by somebody, stands here"), K.Id); /* what players have built */ return; }
	if (H.T == T_BYE) { if (H.Id == 0) { const bool sv = bServer; const FString A0 = Address; Stop(); Said = sv ? TEXT("Serveren genstarter. Du kommer selv med igen...") : TEXT("V\u00e6rten lukkede spillet"); if (sv) { Address = A0; Again = t + 5; } UE_LOG(LogTemp, Display, TEXT("DK net: the host left")); } else Drop(H.Id); }
	else if (H.T == T_STATE && Len == sizeof(FDkState) && H.Id < 64) { FDkState S; FMemory::Memcpy(&S, D, Len); if (!Good(S)) return; if (ADkGuest* G = Guest(H.Id, true)) if (H.N > G->Seq) { G->Seq = H.N; G->Heard = t; G->Take(S); } }
	else if (H.T == T_HIT && Len == sizeof(FDkHit) && H.Id != Me) { FDkHit K; FMemory::Memcpy(&K, D, Len); Hit(H.Id, K); }
	else if (H.T == T_NAME && H.Id != Me) Call(Guest(H.Id, false), Text(D, Len));
	else if (H.T == T_AIR && Len == sizeof(FDkAir)) { FDkAir K; FMemory::Memcpy(&K, D, Len); if (!Good(&K.Hour, 2, 48) || !Good(&K.Cloud, 10, 1e5f) || K.Day < 0 || K.Day > 200000) return; FDkSky S; S.Cloud = FMath::Clamp(K.Cloud, 0.f, 1.f); S.Rain = FMath::Clamp(K.Rain, 0.f, 50.f); S.Snow = FMath::Clamp(K.Snow, 0.f, 50.f); S.Depth = FMath::Clamp(K.Depth, 0.f, 2.f); S.Wind = FMath::Clamp(K.Wind, 0.f, 40.f); S.From = K.From; S.Gust = FMath::Clamp(K.Gust, 0.f, 60.f); S.Vis = FMath::Clamp(K.Vis, 60.f, 60000.f); S.Temp = K.Temp; S.Humid = K.Humid; S.Code = FMath::Clamp(K.Code, 0, 99); if (ADkWeather* W = ADkWeather::Get(this)) W->Guide(S, FDateTime(2020, 1, 1) + FTimespan::FromDays(K.Day), FMath::Clamp(K.Hour, 0.f, 24.f), FMath::Clamp(K.UtcOff, -12.f, 14.f)); }
}
void ADkNet::Read() { uint8 B[1024]; int32 n = 0; TSharedRef<FInternetAddr> A = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM)->CreateInternetAddr(FNetworkProtocolTypes::IPv4); for (int32 k = 0; k < 400 && So && So->RecvFrom(B, sizeof B, n, *A); k++) Handle(B, n, *A); }
void ADkNet::Tick(float Dt)
{
	Super::Tick(Dt); const auto* Pc = Cast<ADkPlayerController>(GetWorld()->GetFirstPlayerController()); if (!StartAt && Pc && Pc->bStarted) StartAt = FPlatformTime::Seconds(); if (!So) { if (Again > 0 && !bPlaced && StartAt && FPlatformTime::Seconds() > StartAt + 45) { /* joining puts the player somewhere else: not in the middle of what they are doing alone by now */ Again = 0; Said = TEXT("Du spiller alene. Tryk O for at pr\u00f8ve den f\u00e6lles verden igen"); UE_LOG(LogTemp, Display, TEXT("DK net: alone for now")); } if (Again > 0 && FPlatformTime::Seconds() > Again) { const FString A = Address; Join(A); Again = FPlatformTime::Seconds() + 5; } return; } Read(); if (!So) return; const double t = FPlatformTime::Seconds(); const FTCHARToUTF8 U(*Name.Left(20));
	if (Mode == 2 && !bIn) { if (t > Began + 12) { const bool sv = Again > 0; Stop(); if (sv) Again = t + 10; Said = sv ? TEXT("Den f\u00e6lles verden svarer ikke. Pr\u00f8ver igen...") : TEXT("Fandt ikke noget spil"); UE_LOG(LogTemp, Display, TEXT("DK net: found no game")); return; } if (t > Hello) { Hello = t + .7; if (To) { uint8 B[120]; static const uint16 Pr = [] { int32 v = PROTO; FParse::Value(FCommandLine::Get(), TEXT("DkProto="), v); return uint16(v); }(); FMemory::Memcpy(B, &Pr, 2); const FTCHARToUTF8 c(*Code.TrimStartAndEnd()); FSHA1::HMACBuffer(c.Get(), c.Length(), &Token, 4, B + 2); FMemory::Memcpy(B + 22, MyKey, 16); const int32 n = FMath::Min(80, U.Length()); FMemory::Memcpy(B + 38, U.Get(), n); Send(T_JOIN, 0, Token, B, 38 + n, *To); } } return; }
	if (Mode == 2 && t > Heard + 8) { const bool sv = bServer; Stop(); Said = TEXT("Mistede forbindelsen"); if (sv) Again = t + 3; UE_LOG(LogTemp, Display, TEXT("DK net: lost the host")); return; } if (Mode == 1) for (int32 i = Peers.Num(); i--;) if (t > Peers[i].Heard + 8) { const int32 id = Peers[i].Id; Drop(id); Spread(T_BYE, id, 0, nullptr, 0); }
	const auto* PC = Cast<ADkPlayerController>(GetWorld()->GetFirstPlayerController()); if (!PC || !PC->bStarted) return;
	if (bServer) { if (t > NextAck) { NextAck = t + .2; Send(T_ACK, Me, Past.Num(), nullptr, 0, *To); for (int32 i = Guests.Num(); i--;) if (Guests[i] && t > Guests[i]->Heard + 12) Drop(Guests[i]->Id); } if (!PC->bRestore) Relive(t); }
	if (t > Next && !PC->bRestore) { Next = t + .05; FDkState S; Mine(S); Spread(T_STATE, Me, ++Seq, &S, sizeof S); if (Mode == 1) for (FPeer& P : Peers) if (P.Sent < All.Num()) { const FOld& O = All[P.Sent++]; if (O.From != P.Id) Send(T_HIT, O.From, 0, &O.H, sizeof(FDkHit), *P.A); } } // someone who comes later gets the damage done so far
	for (int32 i = Out.Num(); i--;) if (t > Out[i].At) { Out[i].At = t + .12; Spread(T_HIT, Out[i].From, 0, &Out[i].H, sizeof(FDkHit), Out[i].From); if (--Out[i].Left <= 0) Out.RemoveAt(i); }
	if (Mode == 1 && t > NextAir) { NextAir = t + 1; ADkWorld* W = ADkWorld::Get(this); const ADkWeather* X = ADkWeather::Get(this); if (W && X) { const FDkSky& S = X->Aim(); const FDkAir K{ float(W->Hour), float(W->UtcOff), int32((W->Date - FDateTime(2020, 1, 1)).GetDays()), S.Cloud, S.Rain, S.Snow, S.Depth, S.Wind, S.From, S.Gust, S.Vis, S.Temp, S.Humid, S.Code }; Spread(T_AIR, 0, 0, &K, sizeof K); } Spread(T_NAME, 0, 0, U.Get(), U.Length()); for (ADkGuest* G : Guests) if (G) { const FTCHARToUTF8 g(*G->Name); Spread(T_NAME, G->Id, 0, g.Get(), g.Length(), G->Id); } }
	ADkWorld* W = ADkWorld::Get(this); int32 done = 0; for (int32 i = 0; W && i < Todo.Num() && done < 4; i++)
	{ // the same blow on the same house here, once that part of the town is loaded
		FOld& O = Todo[i]; const FVector P = DkWire::Pos(O.H.Pos); if (!W->Ready(DkGeo::ToEN(P))) continue; if (!O.Until) O.Until = t + 6; FDkRam R; R.Pos = P; R.Dir = V3(O.H.Dir); R.Vel = V3(O.H.Vel); R.Half = O.H.Half; R.Top = O.H.Top; R.Ground = O.H.Ground; int32 n = 0; bApply = true; const float Kg = W->Ram(R, O.H.Len, n); bApply = false; done++; if (Kg > 0 || t > O.Until) { UE_LOG(LogTemp, Display, TEXT("DK net: blow from player %d %s, %.0f kg"), O.From, Kg > 0 ? TEXT("repeated") : TEXT("had no effect"), Kg); Todo.RemoveAt(i--); }
	}
}
void ADkNet::Healed(const FBox& B) { if (!bServer) return; const FBox E = B.ExpandBy(400); for (int32 i = 0; i < Past.Num(); i++) if (Past[i].Len >= 0 && E.IsInsideXY(DkWire::Pos(Past[i].Pos))) { Did[i] = 0; Until.Remove(i); } }
void ADkNet::Relive(double t)
{ // what has been broken in this world so far, done again here as we come near it
	ADkWorld* W = ADkWorld::Get(this); if (!W) return; int32 done = 0; for (int32 k = FMath::Min(600, Past.Num()); k-- && done < 3;)
	{
		if (++Scan >= Past.Num()) Scan = 0; const int32 i = Scan; if (Did[i]) continue; const FDkHit& H = Past[i]; const FVector P = DkWire::Pos(H.Pos); if (FVector::Dist2D(P, W->View) > 22000 || !W->Room(P) || !W->Ready(DkGeo::ToEN(P))) { Until.Remove(i); continue; } double& u = Until.FindOrAdd(i); if (!u) u = t + 12;
		FDkRam R; R.Pos = P; R.Dir = V3(H.Dir); R.Vel = V3(H.Vel); R.Half = H.Half; R.Top = H.Top; R.Ground = H.Ground; int32 n = 0; bApply = true; const float Kg = W->Ram(R, H.Len, n); bApply = false; done++; if (Kg > 0 || t > u) { Did[i] = 1; Until.Remove(i); UE_LOG(LogTemp, Display, TEXT("DK net: old blow %d of %d %s, %.0f kg"), i + 1, Past.Num(), Kg > 0 ? TEXT("repeated") : TEXT("had no effect"), Kg); }
	}
}
