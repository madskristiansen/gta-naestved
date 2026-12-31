#include "DkWorld.h"
#include "DkDig.h"
#include "DkFerry.h"
#include "DkAtlas.h"
#include "DkNet.h"
#include "DkBreak.h"
#include "DkWorks.h"
#include "Async/Async.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "PhysicsEngine/BodySetup.h"
#include "ProceduralMeshComponent.h"
#include "StaticMeshResources.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#if WITH_EDITORONLY_DATA
#define SLOTNAME(Q, m) Q.ImportedMaterialSlotName = DkMatName(m)
#else
#define SLOTNAME(Q, m)
#endif

ADkWorld* ADkWorld::Get(const UObject* C) { for (TActorIterator<ADkWorld> It(C->GetWorld()); It; ++It) return *It; return nullptr; }

ADkWorld::ADkWorld()
{
	PrimaryActorTick.bCanEverTick = true; RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SunL = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Sun")); SunL->SetupAttachment(RootComponent); SunL->SetMobility(EComponentMobility::Movable); SunL->Intensity = 9; SunL->bAtmosphereSunLight = true; SunL->LightSourceAngle = .53f; SunL->DynamicShadowDistanceMovableLight = 30000; SunL->DynamicShadowCascades = 4; SunL->CascadeDistributionExponent = 3; SunL->bCastCloudShadows = false;
	Atmo = CreateDefaultSubobject<USkyAtmosphereComponent>(TEXT("Atmosphere")); Atmo->SetupAttachment(RootComponent); Atmo->TransformMode = ESkyAtmosphereTransformMode::PlanetTopAtComponentTransform; // the top of the planet comes with us: its surface curves, our map does not
	Sky = CreateDefaultSubobject<USkyLightComponent>(TEXT("Sky")); Sky->SetupAttachment(RootComponent); Sky->SetMobility(EComponentMobility::Movable); Sky->bRealTimeCapture = true; Sky->bLowerHemisphereIsBlack = false; Sky->Intensity = 1.5f; Sky->LightColor = FColor(255, 246, 232);
	Fog = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("Fog")); Fog->SetupAttachment(RootComponent); Fog->FogDensity = .006f; Fog->FogMaxOpacity = .75f; Fog->StartDistance = 15000; Fog->FogHeightFalloff = .02f; Fog->FogInscatteringLuminance = FLinearColor(.50f, .64f, .82f); Fog->bEnableVolumetricFog = false;
	Cloud = CreateDefaultSubobject<UVolumetricCloudComponent>(TEXT("Clouds")); Cloud->SetupAttachment(RootComponent);
	Post = CreateDefaultSubobject<UPostProcessComponent>(TEXT("Post")); Post->SetupAttachment(RootComponent); Post->bUnbound = true; FPostProcessSettings& P = Post->Settings; P.bOverride_AutoExposureMinBrightness = P.bOverride_AutoExposureMaxBrightness = true; P.AutoExposureMinBrightness = .3f; P.AutoExposureMaxBrightness = 4.f; P.bOverride_LocalExposureHighlightContrastScale = P.bOverride_LocalExposureShadowContrastScale = true; P.LocalExposureHighlightContrastScale = .65f; P.LocalExposureShadowContrastScale = .8f; P.bOverride_AutoExposureBias = true; P.AutoExposureBias = -.25f; P.bOverride_MotionBlurAmount = true; P.MotionBlurAmount = .25f;
}

void ADkWorld::BeginPlay()
{
	if (IConsoleVariable* G = IConsoleManager::Get().FindConsoleVariable(TEXT("gc.TimeBetweenPurgingPendingKillObjects"))) G->Set(30.f); // old tiles are large: do not let a minute of fast driving pile up
	if (IConsoleVariable* G = IConsoleManager::Get().FindConsoleVariable(TEXT("r.Shadow.UseOctreeForCulling"))) G->Set(0); // that tree ends 10.5 km from Unreal's zero, and nothing beyond has a shadow in the sun
	Super::BeginPlay(); GAreScreenMessagesEnabled = false; if (FParse::Param(FCommandLine::Get(), TEXT("DkGeo"))) DkGeo::SelfTest(); Alive = MakeShared<bool>(true); const double t = FPlatformTime::Seconds(); const bool ok = Nav.Load(DkGeo::Region()); UE_LOG(LogTemp, Display, TEXT("DK nav loaded=%d edges=%d places=%d in %.2fs"), ok, Nav.Edges.Num(), Nav.Places.Num(), FPlatformTime::Seconds() - t);
	{ // a player's own start place, kept outside the game folder so that it is neither shared nor lost in an update
		const FString Own = FPaths::Combine(FPlatformMisc::GetEnvironmentVariable(TEXT("LOCALAPPDATA")), TEXT("Denmark/personal.ini")); FString S; double e = 0, n = 0; if (FFileHelper::LoadFileToString(S, *Own, FFileHelper::EHashOptions::None, FILEREAD_Silent) && FParse::Value(*S, TEXT("StartE="), e) && FParse::Value(*S, TEXT("StartN="), n) && Nav.Nearest(FVector2D(e, n), FVector2D::ZeroVector, 300, true, true) >= 0) { SpawnEN = FVector2D(e, n); View = DkGeo::ToWorld(e, n, 30); } if (FParse::Value(FCommandLine::Get(), TEXT("DkFrom="), S, false)) { FString x, y; S.Split(TEXT(","), &x, &y); SpawnEN = FVector2D(FCString::Atod(*x), FCString::Atod(*y)); View = DkGeo::ToWorld(SpawnEN.X, SpawnEN.Y, 30); }
	}
	{ // the start address belongs to a street that need not be the nearest one: use the nearest address point's street name
		double b = 30; for (const FDkPlace& P : Nav.Places) if (P.Label.Contains(TEXT(", ")) && (P.EN - SpawnEN).Size() < b) { b = (P.EN - SpawnEN).Size(); FString L = P.Label, R; L.Split(TEXT(", "), &L, &R); int32 i; if (L.FindLastChar(TEXT(' '), i)) SpawnStreet = L.Left(i); }
	}
	for (const TCHAR* N : { TEXT("tree_broad0"), TEXT("tree_broad1"), TEXT("tree_broad2"), TEXT("tree_fruit"), TEXT("tree_conifer"), TEXT("lamp"), TEXT("sign_post"), TEXT("give_way"), TEXT("stop"), TEXT("traffic_signals"), TEXT("bench"), TEXT("bus_stop"), TEXT("bollard"), TEXT("post_box"), TEXT("waste_basket"), TEXT("flagpole"), TEXT("pylon"), TEXT("mast_lamp"), TEXT("mast_lattice"), TEXT("chimney"), TEXT("water_tower") }) Prop(FName(N));
	if (UMaterialInterface* C = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/EngineSky/VolumetricClouds/m_SimpleVolumetricCloud_Inst.m_SimpleVolumetricCloud_Inst"))) { CloudM = UMaterialInstanceDynamic::Create(C, this); Cloud->SetMaterial(CloudM); } SetTime(Hour);
}
void ADkWorld::EndPlay(const EEndPlayReason::Type R) { if (Alive) *Alive = false; while (Running > 0) { FPlatformProcess::Sleep(.01f); FTaskGraphInterface::Get().ProcessThreadUntilIdle(ENamedThreads::GameThread); } Super::EndPlay(R); }

void ADkWorld::SetTime(double H)
{
	Hour = FMath::Fmod(H + 24, 24.0); { const FVector2D g = DkGeo::ToLatLon(DkGeo::ToEN(View), DkGeo::Frame().Zone); Lat = g.X; Lon = g.Y; } if (const FVector q(View.X, View.Y, 0); Atmo && FVector::Dist2D(Atmo->GetComponentLocation(), q) > 500000) Atmo->SetWorldLocation(q); double e, a; DkGeo::Sun(Lat, Lon, Date + FTimespan::FromHours(Hour - UtcOff), e, a); // Danish summer time
	const double E = FMath::DegreesToRadians(e), A = FMath::DegreesToRadians(a); const FVector S(FMath::Cos(E) * FMath::Sin(A), -FMath::Cos(E) * FMath::Cos(A), FMath::Sin(E)); SunL->SetWorldRotation((-S).Rotation()); SunL->SetIntensity(e > -1 ? 9 * SunK : 0);
}
float ADkWorld::Daylight() const { double e, a; DkGeo::Sun(Lat, Lon, Date + FTimespan::FromHours(Hour - UtcOff), e, a); return FMath::SmoothStep(-6.f, 22.f, float(e)) * (1 - .35f * SkyC); }
void ADkWorld::Under(bool b) { bUnder = b; Fog->SetFogHeightFalloff(b ? .001f : .02f); SetSky(SkyC, SkyS, SkyF); }
void ADkWorld::SetSky(float C, float Sight, float Fall)
{
	SkyC = C; SkyS = Sight; SkyF = Fall;
	const float k = 1 - .95f * FMath::SmoothStep(.45f, .98f, C); if (FMath::Abs(k - SunK) > .003f) { SunK = k; SetTime(Hour); } if (CloudM) { const float g = C < .5f ? -.70f + C * 1.1f : -.15f + (C - .5f) * 1.3f; CloudM->SetScalarParameterValue(TEXT("Cloud_GlobalCoverage"), g); CloudM->SetScalarParameterValue(TEXT("Cloud_GlobalDensity"), .008f + .012f * FMath::SmoothStep(.6f, 1.f, C)); }
	if (bUnder) { const float d = Daylight() + .02f; Fog->SetFogDensity(1.15f); Fog->SetFogMaxOpacity(1); Fog->SetStartDistance(0); Fog->SetFogInscatteringColor(FLinearColor(.05f, .21f, .17f) * d); return; }
	const float f = FMath::Clamp(1 - (Sight - 200) / 14800, 0.f, 1.f); Fog->SetFogDensity(FMath::Max(.006f, 26.f / FMath::Max(60.f, Sight))); Fog->SetFogMaxOpacity(FMath::Lerp(.75f, 1.f, f)); Fog->SetStartDistance(FMath::Lerp(15000.f, 0.f, FMath::Min(1.f, f * 1.3f))); const float gr = FMath::SmoothStep(.5f, 1.f, C); Fog->SetFogInscatteringColor(FMath::Lerp(FLinearColor(.50f, .64f, .82f), FLinearColor(.42f, .45f, .48f), gr));
}

int32 ADkWorld::LodAt(double D, int32 Cur) { const double h = 40; if (D < 380 + (Cur == 0 ? h : 0)) return 0; if (D < 1300 + (Cur == 1 ? h : 0)) return 1; if (D < 4500 + (Cur == 2 ? 200 : 0)) return 2; return -1; }

void ADkWorld::Tick(float Dt)
{
	Super::Tick(Dt); if (const APlayerController* PC = GetWorld()->GetFirstPlayerController()) { FRotator r; PC->GetPlayerViewPoint(View, r); if (const APawn* P = PC->GetPawn()) Vel = P->GetVelocity(); }
	Swap(); GrowLawn(); Litter(Dt); if (static double Net = 0; (Net -= Dt) <= 0) { Net = .5; FDkAtlas::Get().Tick(this, DkGeo::ToEN(View), Ahead); } Scan -= Dt; if (Scan > 0) return; Scan = .1;
	const FVector2D C = DkGeo::ToEN(View), A = DkGeo::ToEN(View + Vel * 3.0); const FIntPoint c(FMath::FloorToInt(C.X / 500), FMath::FloorToInt(C.Y / 500)); struct FJob { double Pri; FIntPoint K; int32 Lod; }; TArray<FJob> J;
	auto Dist = [](const FVector2D& P, const FIntPoint& K) { const double dx = FMath::Max3(K.X * 500.0 - P.X, 0.0, P.X - (K.X + 1) * 500.0), dy = FMath::Max3(K.Y * 500.0 - P.Y, 0.0, P.Y - (K.Y + 1) * 500.0); return FMath::Sqrt(dx * dx + dy * dy); };
	TArray<FVector2D> KP; for (const auto& Q : Keep) if (Q.IsValid()) KP.Add(DkGeo::ToEN(Q->GetActorLocation())); auto Held = [&](const FIntPoint& K) { for (const FVector2D& p : KP) if (Dist(p, K) < 120) return true; return false; };
	TSet<FIntPoint> Ks; for (int32 y = -10; y <= 10; y++) for (int32 x = -10; x <= 10; x++) Ks.Add(c + FIntPoint(x, y)); for (const FVector2D& p : KP) for (int32 y = -1; y <= 1; y++) for (int32 x = -1; x <= 1; x++) Ks.Add(FIntPoint(FMath::FloorToInt(p.X / 500) + x, FMath::FloorToInt(p.Y / 500) + y));
	for (const FIntPoint& K : Ks) { const double d = FMath::Min(Dist(C, K), Dist(A, K)); FDkLive* L = Tiles.Find(K); const int32 w = Held(K) ? 0 : LodAt(d, L ? L->Lod : -1); if (w < 0) { if (L) L->Want = L->Lod; continue; } if (!L) L = &Tiles.Add(K); L->Want = w; if (!L->bBusy && !L->bMissing && (L->Lod != w || L->bStale)) J.Add({ d + (L->Lod < 0 ? 0 : 150) + (w == 0 ? -400 : 0), K, w }); }
	for (auto It = Tiles.CreateIterator(); It; ++It) if (!It->Value.bBusy && Dist(C, It->Key) > 4800 && !Held(It->Key)) { Drop(It->Value); It.RemoveCurrent(); }
	J.Sort([](const FJob& a, const FJob& b) { return a.Pri < b.Pri; }); for (const FJob& j : J) { if (Running >= 3) break; Start(j.K, j.Lod); }
}

void ADkWorld::GrowLawn()
{
	constexpr double Cell = 6, Far = 34; constexpr int32 Side = 20; const FVector2D C = DkGeo::ToEN(View); const FIntPoint c(FMath::FloorToInt(C.X / Cell), FMath::FloorToInt(C.Y / Cell)); auto D = [&](const FIntPoint& K) { return (FVector2D((K.X + .5) * Cell, (K.Y + .5) * Cell) - C).Size(); };
	for (auto It = Lawn.CreateIterator(); It; ++It) if (D(It->Key) > Far + 9) { if (It->Value) It->Value->DestroyComponent(); It.RemoveCurrent(); }
	double Gz; if (!Ground(C, Gz) || View.Z / 100 - Gz > 40) return; TArray<TPair<double, FIntPoint>> J; const int32 R = FMath::CeilToInt(Far / Cell); for (int32 y = -R; y <= R; y++) for (int32 x = -R; x <= R; x++) { const FIntPoint K = c + FIntPoint(x, y); const double d = D(K); if (d < Far && !Lawn.Contains(K)) J.Add({ d, K }); }
	J.Sort([](const auto& a, const auto& b) { return a.Key < b.Key; }); const double t0 = FPlatformTime::Seconds();
	for (const auto& j : J)
	{
		if (FPlatformTime::Seconds() - t0 > .0015) break; const FIntPoint K = j.Value; if (!Ready(FVector2D((K.X + .5) * Cell, (K.Y + .5) * Cell))) continue; FRandomStream Rnd(HashCombine(GetTypeHash(K.X), GetTypeHash(K.Y))); TArray<FTransform> X; TArray<float> Data; FCollisionQueryParams Q(NAME_None, true); Q.bReturnFaceIndex = true; for (const auto& k : Keep) if (k.IsValid()) Q.AddIgnoredActor(k.Get());
		for (int32 b = 0; b < Side; b++) for (int32 a = 0; a < Side; a++)
		{
			const FVector2D E((K.X + (a + Rnd.FRand()) / Side) * Cell, (K.Y + (b + Rnd.FRand()) / Side) * Cell); const float yaw = Rnd.FRand() * 360, s = Rnd.FRandRange(.8f, 1.25f), tone = Rnd.FRandRange(.85f, 1.2f); const FIntPoint T(FMath::FloorToInt(E.X / 500), FMath::FloorToInt(E.Y / 500)); const FDkLive* L = Tiles.Find(T); if (!L || !L->Data) continue;
			const float x = E.X - T.X * 500.0, y = E.Y - T.Y * 500.0; FLinearColor Col; const float g = DkGrass(L->Data->Class(x, y) & 63, Col); if (g <= 0) continue; const double z = L->Data->Height(x, y); const FVector W = DkGeo::ToWorld(E.X, E.Y, z); FHitResult H;
			if (!GetWorld()->LineTraceSingleByChannel(H, W + FVector(0, 0, 1500), W - FVector(0, 0, 60), ECC_Visibility, Q) || H.ImpactPoint.Z - W.Z > 1.2 || H.ImpactPoint.Z - W.Z < -32 || H.FaceIndex < 0 || H.FaceIndex >= (H.GetComponent() == L->Ground ? L->GroundTris : FDkDigStore::Bare(H.GetComponent()))) continue; // the ground triangles come first in the collision mesh, so a higher number is a // road, wall or roof on top of the ground here; beside roads the drawn ground lies a little lower
			X.Add(FTransform(FRotator(0, yaw, 0), H.ImpactPoint, FVector(s, s, s * g))); Data.Append({ Col.R * tone, Col.G * tone, Col.B * tone });
		}
		UInstancedStaticMeshComponent* I = nullptr; if (X.Num())
		{
			I = NewObject<UInstancedStaticMeshComponent>(this); I->SetMobility(EComponentMobility::Movable); I->SetStaticMesh(Prop(TEXT("grass"))); I->SetCollisionEnabled(ECollisionEnabled::NoCollision); I->SetCastShadow(false); I->SetVisibleInRayTracing(false); I->bAffectDynamicIndirectLighting = false; I->SetNumCustomDataFloats(3); I->SetupAttachment(RootComponent); I->RegisterComponent();
			I->AddInstances(X, false, true); for (int32 i = 0; i < X.Num(); i++) I->SetCustomData(i, MakeArrayView(&Data[i * 3], 3), i == X.Num() - 1);
		}
		Lawn.Add(K, I);
	}
}

/** Whatever a worker thread creates is kept alive by the engine until told otherwise: without this no tile mesh would ever be freed. */
static void Release(UStaticMesh* M);
void DkRelease(UStaticMesh* M) { Release(M); }
static void Release(UStaticMesh* M) { if (!M) return; M->AtomicallyClearInternalFlags(EInternalObjectFlags::Async); ForEachObjectWithOuter(M, [](UObject* O) { O->AtomicallyClearInternalFlags(EInternalObjectFlags::Async); }, true, RF_NoFlags, EInternalObjectFlags::None); }
void ADkWorld::Start(const FIntPoint& K, int32 Lod)
{
	FDkLive& L = Tiles[K]; L.bBusy = true; L.bStale = false; Running++; const TSet<int32> Skip = Broken.FindRef(K); L.Pending = NewObject<UStaticMesh>(this, NAME_None, RF_Transient); L.Pending->bAllowCPUAccess = false; L.Pending->NeverStream = true; UStaticMesh* M = L.Pending; UStaticMesh* M2 = nullptr; if (Lod == 0) { L.Pending2 = M2 = NewObject<UStaticMesh>(this, NAME_None, RF_Transient); M2->NeverStream = true; } /* nearby buildings in a mesh of their own, quick to redo when one is broken into */ TSharedPtr<FDkTile> D = L.Data; TWeakObjectPtr<ADkWorld> W(this);
	Async(EAsyncExecution::ThreadPool, [W, K, Lod, M, M2, D, Skip, Cut = FDkDigStore::Cut(K), Al = Alive]() mutable
	{
		TSharedPtr<FDkBuilt> B, B2; const double t = FPlatformTime::Seconds(); if (D && !D->bCut && FDkFerryStore::At(K)) D.Reset(); /* the ferries were read after the ground */ if (!D) { D = MakeShared<FDkTile>(); if (!D->Load(K.X, K.Y)) D.Reset(); }
		if (D && *Al) { B = MakeShared<FDkBuilt>(); DkBuildTile(*D, Lod, *B, &Skip, M2 ? 1 : 0, &Cut); DkFillMesh(M, { &B->M }, B->Slots); B->M.Empty(); if (M2) { B2 = MakeShared<FDkBuilt>(); DkBuildTile(*D, 0, *B2, &Skip, 2); if (B2->M.Num()) DkFillMesh(M2, { &B2->M }, B2->Slots); B2->M.Empty(); B->Walls.Append(B2->Walls); B->Tris += B2->Tris; } } const double ms = (FPlatformTime::Seconds() - t) * 1000;
		AsyncTask(ENamedThreads::GameThread, [W, K, Lod, D, B, B2, ms, M, M2]() { if (W.IsValid()) { Release(M); Release(M2); } if (ADkWorld* S = W.Get()) { S->Running--; S->LastBuildMs = ms; S->Finish(K, Lod, D, B, B2); } });
	});
}

UMaterialInterface* ADkWorld::Mat(EDkMat M)
{
	if (auto* F = Mats.Find((uint8)M)) return *F; UMaterialInterface* R = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/Denmark/M_%s.M_%s"), DkMatName(M), DkMatName(M))); if (!R) UE_LOG(LogTemp, Warning, TEXT("DK missing material %s"), DkMatName(M)); Mats.Add((uint8)M, R); return R;
}
UStaticMesh* ADkWorld::Prop(FName N)
{
	if (auto* F = PropMesh.Find(N)) return *F; FDkMeshes A, B; DkBuildProp(N, A); const bool tree = N.ToString().StartsWith(TEXT("tree")); if (tree) DkBuildProp(FName(*(N.ToString() + TEXT("_far"))), B);
	UStaticMesh* M = NewObject<UStaticMesh>(this, NAME_None, RF_Transient); M->NeverStream = true; TArray<EDkMat> S; TArray<const FDkMeshes*> L = { &A }; if (tree) L.Add(&B); for (const FDkMeshes* Q : L) for (const auto& K : *Q) if (K.Value.I.Num()) S.AddUnique(K.Key); for (EDkMat m : S) { FStaticMaterial Q(Mat(m), DkMatName(m)); SLOTNAME(Q, m); Q.UVChannelData = FMeshUVChannelInfo(1.f); M->GetStaticMaterials().Add(Q); } TArray<EDkMat> S2; DkFillMesh(M, L, S2);
	if (tree && M->GetRenderData()) { M->GetRenderData()->ScreenSize[0] = 1.f; M->GetRenderData()->ScreenSize[1] = .16f; } if (const FVector z = DkPostSize(N); !z.IsZero())
	{ // so that it can fall
		M->CreateBodySetup(); UBodySetup* Q = M->GetBodySetup(); Q->RemoveSimpleCollision(); auto Bx = [&](const FVector& C, const FVector& E) { FKBoxElem X(E.X, E.Y, E.Z); X.Center = C; Q->AggGeom.BoxElems.Add(X); }; if (N == TEXT("bench")) Bx(FVector(0, 0, 45), FVector(180, 50, 85)); else Bx(FVector(0, 0, z.Y / 2), FVector(z.X, z.X, z.Y)); if (N == TEXT("lamp")) Bx(FVector(80, 0, 618), FVector(170, 24, 12)); if (N == TEXT("give_way") || N == TEXT("stop")) Bx(FVector(0, 0, 245), FVector(8, 80, 75)); Q->CollisionTraceFlag = CTF_UseSimpleAsComplex;
	} PropMesh.Add(N, M); return M;
}
void ADkWorld::Drop(FDkLive& L) { L.Shell = L.Ground = L.Walls = nullptr; L.Stake = nullptr; L.SoftC = nullptr; L.Soft.Empty(); L.Softs.Empty(); L.bStakes = false; L.Posts.Empty(); for (auto& C : L.Comps) if (C) C->DestroyComponent(); L.Comps.Empty(); L.Mesh = nullptr; L.Lod = -1; L.Tris = 0; }

static UProceduralMeshComponent* NewWalls(UObject* O, const FDkSection& S)
{
	if (!S.I.Num()) return nullptr; UProceduralMeshComponent* P = NewObject<UProceduralMeshComponent>(O); P->bUseAsyncCooking = true; P->bUseComplexAsSimpleCollision = true; P->SetVisibility(false); P->SetCollisionProfileName(TEXT("BlockAll")); return P;
}
static void FillWalls(UProceduralMeshComponent* P, const FDkSection& S) { TArray<FVector> V; V.Reserve(S.P.Num()); for (const FVector3f& p : S.P) V.Add(FVector(p)); P->CreateMeshSection(0, V, S.I, {}, {}, {}, {}, true); }

UStaticMesh* ADkWorld::BoxMesh(const FVector& Cm, EDkMat M, FColor C)
{
	const FName N(*FString::Printf(TEXT("box_%d_%d_%d_%d_%s"), int32(Cm.X * 10 + .5), int32(Cm.Y * 10 + .5), int32(Cm.Z * 10 + .5), int32(M), *C.ToHex())); if (auto* F = PropMesh.Find(N)) return *F;
	FDkMeshes A; A.FindOrAdd(M).Box(FVector3f::ZeroVector, FVector3f(Cm / 200), 0, C, true); UStaticMesh* S = NewObject<UStaticMesh>(this, NAME_None, RF_Transient); S->NeverStream = true; FStaticMaterial Q(Mat(M), DkMatName(M)); SLOTNAME(Q, M); Q.UVChannelData = FMeshUVChannelInfo(1.f); S->GetStaticMaterials().Add(Q); TArray<EDkMat> Sl; DkFillMesh(S, { &A }, Sl);
	S->CreateBodySetup(); UBodySetup* B = S->GetBodySetup(); B->RemoveSimpleCollision(); B->AggGeom.BoxElems.Add(FKBoxElem(Cm.X, Cm.Y, Cm.Z)); B->CollisionTraceFlag = CTF_UseSimpleAsComplex; const float d = M == EDkMat::Wood ? .6f : M == EDkMat::Glass ? 2.5f : Cm.Z > 9 && Cm.X > 40 ? .12f : 1.8f; /* wood, glass, cushions, brick: g/cm3 */ B->DefaultInstance.SetMassOverride(FMath::Max(.05f, float(Cm.X * Cm.Y * Cm.Z / 1000 * d)), true); PropMesh.Add(N, S); return S;
}
UStaticMeshComponent* ADkWorld::AddShell(FDkLive& L, UStaticMesh* M, const FDkBuilt& B, const FVector& Loc, bool bShow)
{
	for (int32 i = 0; i < B.Slots.Num(); i++) { const EDkMat m = B.Slots[i]; FStaticMaterial Q(Mat(m), DkMatName(m)); SLOTNAME(Q, m); Q.UVChannelData = FMeshUVChannelInfo(1.f); M->GetStaticMaterials()[i] = Q; }
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this); C->SetMobility(EComponentMobility::Movable); C->SetStaticMesh(M); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); for (int32 i = 0; i < B.Slots.Num(); i++) C->SetMaterial(i, Mat(B.Slots[i])); C->SetVisibility(bShow); C->SetupAttachment(RootComponent); C->SetWorldLocation(Loc); C->RegisterComponent(); L.Comps.Add(C); return C;
}
void ADkWorld::Open(const FIntPoint& K, int32 Index, const FVector& Near)
{ // rebuild the tile without this building on a worker, and build the breakable one beside it
	FDkLive* L = Tiles.Find(K); if (!L || L->Lod != 0 || L->bBusy || !L->Data || Swaps.ContainsByPredicate([&](const FSwap& s) { return s.K == K; })) return; /* one at a time per tile, so that a newer version is never replaced by an older one */ const uint64 Id = (uint64(uint32(K.X)) << 40) ^ (uint64(uint32(K.Y)) << 16) ^ uint64(Index); if (Opening.Contains(Id)) return; Opening.Add(Id); Broken.FindOrAdd(K).Add(Index); L->bBusy = true; Running++; const TSet<int32> Skip = Broken[K]; L->Pending = NewObject<UStaticMesh>(this, NAME_None, RF_Transient); L->Pending->NeverStream = true; UStaticMesh* M = L->Pending; TSharedPtr<FDkTile> D = L->Data; TWeakObjectPtr<ADkWorld> W(this); const double t = FPlatformTime::Seconds();
	Async(EAsyncExecution::ThreadPool, [W, K, Index, Near, M, D, Skip, t]()
	{
		TSharedPtr<FDkBuilt> B = MakeShared<FDkBuilt>(); DkBuildTile(*D, 0, *B, &Skip, 2); if (B->M.Num()) DkFillMesh(M, { &B->M }, B->Slots); TSharedPtr<FDkHouse> H = MakeShared<FDkHouse>(); const bool ok = DkBuildHouse(*D, Index, *H);
		AsyncTask(ENamedThreads::GameThread, [W, K, Index, Near, M, B, H, ok, t]()
		{
			ADkWorld* S = W.Get(); if (!S) return; Release(M); S->Running--; FDkLive* L = S->Tiles.Find(K); if (!L) return; L->bBusy = false; L->Pending = nullptr; if (!ok || L->Lod != 0) return; const FVector Loc = DkGeo::ToWorld(K.X * 500.0, K.Y * 500.0, 0);
			UStaticMeshComponent* C = S->AddShell(*L, M, *B, Loc, false);
			UProceduralMeshComponent* P = NewWalls(S, B->Walls); if (P) { P->SetupAttachment(S->RootComponent); P->SetWorldLocation(Loc); P->RegisterComponent(); L->Comps.Add(P); FillWalls(P, B->Walls); } S->Swaps.Add({ K, Index, Near, H, C, P, t });
		});
	});
}
void ADkWorld::Swap()
{
	for (int32 i = Fading.Num(); i--;) { const FOldGround& G = Fading[i]; UProceduralMeshComponent* N = G.New.Get(); if (N && FPlatformTime::Seconds() < G.T + 20 && !(N->GetBodySetup() && N->GetBodySetup()->TriMeshGeometries.Num() && N->BodyInstance.IsValidBodyInstance())) continue; if (G.Old.IsValid()) G.Old->DestroyComponent(); Fading.RemoveAt(i); }
	for (int32 i = Swaps.Num() - 1; i >= 0; i--)
	{
		FSwap& s = Swaps[i]; FDkLive* L = Tiles.Find(s.K); if (!L || L->Lod != 0 || !s.Shell.IsValid()) { if (L) L->bStale = true; Broken.FindOrAdd(s.K).Remove(s.Index); Opening.Empty(); Swaps.RemoveAt(i); continue; } if (s.Walls.IsValid() && !(s.Walls->GetBodySetup() && s.Walls->GetBodySetup()->TriMeshGeometries.Num() && s.Walls->BodyInstance.IsValidBodyInstance())) continue;
		for (TObjectPtr<USceneComponent>* O : { &L->Shell, &L->Walls }) if (*O) { L->Comps.Remove(*O); (*O)->DestroyComponent(); } s.Shell->SetVisibility(true); L->Shell = s.Shell.Get(); L->Walls = s.Walls.Get(); const FVector Loc = DkGeo::ToWorld(s.K.X * 500.0, s.K.Y * 500.0, 0);
		const double t = FPlatformTime::Seconds(); ADkHouse* H = GetWorld()->SpawnActor<ADkHouse>(); H->Tile = s.K; H->Index = s.Index; H->Init(s.H, Loc, s.Near); Houses.Add(H); UE_LOG(LogTemp, Display, TEXT("DK house %d opened after %.0f ms (%.0f ms on the game thread), %d furniture, floor %.2f m, ground %.2f m"), s.Index, (FPlatformTime::Seconds() - s.T) * 1000, (FPlatformTime::Seconds() - t) * 1000, s.H->Items.Num(), s.H->Floor, ([&] { double z = 0; Ground(DkGeo::ToEN(s.Near), z); return z; })()); Opening.Empty(); Swaps.RemoveAt(i);
		if (Houses.Num() > MaxOpen) { int32 f = 0; for (int32 h = 1; h < Houses.Num(); h++) if (FVector::DistSquared2D(Houses[h]->Middle(), View) > FVector::DistSquared2D(Houses[f]->Middle(), View)) f = h; ADkHouse* O = Houses[f]; Houses.RemoveAt(f); if (ADkNet* N = ADkNet::Get(this)) N->Healed(O->Bounds()); Broken.FindOrAdd(O->Tile).Remove(O->Index); if (FDkLive* T = Tiles.Find(O->Tile)) T->bStale = true; O->Destroy(); }
	}
}
bool ADkWorld::Room(const FVector& P) const { if (Houses.Num() + Swaps.Num() < MaxOpen) return true; double f = 0; for (const ADkHouse* H : Houses) if (H) f = FMath::Max(f, FVector::Dist2D(H->Middle(), View)); return FVector::Dist2D(P, View) + 5000 < f; }
float ADkWorld::Ram(const FDkRam& R0, float HalfLen, int32& Bodies)
{
	Bodies = 0; FDkRam R = R0; const double v = R.Vel.Size2D() / 100; const float So = Plough(R0, HalfLen); if (So > 0) if (ADkNet* N = ADkNet::Get(this)) N->Broke(R0, HalfLen); if (v < 1) return So; double gz; if (Ground(DkGeo::ToEN(R.Pos), gz) && R.Ground / 100 > gz + 12) return So; /* flying over the roofs */ R.Ahead = HalfLen + float(R.Vel.Size2D()) * .05f + 25; const FVector2D a = DkGeo::ToEN(R.Pos), d(R.Dir.X, -R.Dir.Y), b = a + d * (HalfLen / 100 + 6 + v * 1.8);
	if (v > 4) for (const FVector2D& q : { a, b })
	{ // a house in the way within the next second or so: get its breakable version ready
		const FIntPoint K(FMath::FloorToInt(q.X / 500), FMath::FloorToInt(q.Y / 500)); const FDkLive* L = Tiles.Find(K); if (!L || !L->Data) continue; const FVector2f o(K.X * 500.f, K.Y * 500.f); const FVector2D A(a.X - K.X * 500.0, a.Y - K.Y * 500.0), B(b.X - K.X * 500.0, b.Y - K.Y * 500.0), n(-d.Y, d.X); for (double s : { 0., .85, -.85 }) { float t; const int32 i = DkHitBuilding(*L->Data, FVector2f(A + n * s), FVector2f(B + n * s), t); if (i >= 0) { if (!Broken.FindRef(K).Contains(i)) Open(K, i, R.Pos + R.Dir * (t * (b - a).Size() * 100)); break; } }
	}
	float Kg = So; for (ADkHouse* H : Houses) if (H) { int32 n = 0; Kg += H->Smash(R, v > 5, n); Bodies += n; } if (Kg > So) if (ADkNet* N = ADkNet::Get(this)) N->Broke(R0, HalfLen); return Kg;
}

void ADkWorld::Show(FDkPost& P, bool bUp) { P.bDown = !bUp; if (UHierarchicalInstancedStaticMeshComponent* H = P.H.Get()) { FTransform X = P.X(); if (!bUp) X.SetScale3D(FVector(.001)); H->UpdateInstanceTransform(P.I, X, true, true, true); } }
void ADkWorld::Stakes(FDkLive& L, const FIntPoint& K)
{ // only people on foot are stopped by them
	FDkSection S; const FVector o = DkGeo::ToWorld(K.X * 500.0, K.Y * 500.0, 0); for (const FDkPost& P : L.Posts) if (!P.bDown) { const FVector z = DkPostSize(P.K); const FVector3f p((P.P - o) / 100); const float h = float(z.Y) / 200 * P.S; S.Box(FVector3f(p.X, -p.Y, p.Z + FMath::Min(h, 1.1f)), FVector3f(z.X / 200 + .01f, z.X / 200 + .01f, FMath::Min(h, 1.1f)), 0, FColor::White); }
	for (const FDkSoft& Q : L.Softs) if (!Q.bDown) { const FVector3f a(Q.A.X / 100, -Q.A.Y / 100, Q.A.Z / 100), b(Q.B.X / 100, -Q.B.Y / 100, Q.B.Z / 100), h(0, 0, Q.H / 100); FVector3f n = FVector3f::CrossProduct(FVector3f(0, 0, 1), b - a).GetSafeNormal(); const float w = Q.bFence ? .03f : .36f; for (int32 s = -1; s <= 1; s += 2) S.Quad(a + n * (s * w), b + n * (s * w), b + n * (s * w) + h, a + n * (s * w) + h, n * s, FColor::White); }
	if (!S.I.Num()) { if (L.Stake) L.Stake->ClearAllMeshSections(); return; } if (!L.Stake) { UProceduralMeshComponent* C = NewWalls(this, S); C->SetCollisionResponseToAllChannels(ECR_Ignore); C->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block); C->SetupAttachment(RootComponent); C->SetWorldLocation(o); C->RegisterComponent(); L.Comps.Add(C); L.Stake = C; } FillWalls(L.Stake, S);
}
float ADkWorld::Topple(const FDkRam& R, float HalfLen)
{
	const double v = R.Vel.Size2D(); if (v < 25) return 0; float Kg = 0; const FVector2D e = DkGeo::ToEN(R.Pos); const FIntPoint c(FMath::FloorToInt(e.X / 500), FMath::FloorToInt(e.Y / 500));
	for (int32 dy = -1; dy <= 1; dy++) for (int32 dx = -1; dx <= 1; dx++)
	{
		const FIntPoint K = c + FIntPoint(dx, dy); if (e.X < K.X * 500. - 12 || e.X > K.X * 500. + 512 || e.Y < K.Y * 500. - 12 || e.Y > K.Y * 500. + 512) continue; FDkLive* L = Tiles.Find(K); if (!L || L->Lod != 0) continue; bool any = false;
		for (FDkPost& P : L->Posts) { if (P.bDown) continue; const FVector q = P.P - R.Pos; if (FMath::Abs(q.X) > 1200 || FMath::Abs(q.Y) > 1200) continue; const FVector z = DkPostSize(P.K); const double f = q | R.Dir, s = FMath::Abs(FVector::CrossProduct(R.Dir, q).Z); if (f < -HalfLen || f > HalfLen + z.X / 2 + v * .03 || s > R.Half + z.X / 2 || P.P.Z - R.Ground > 160 || R.Ground - P.P.Z > z.Y * P.S) continue; Kg += z.Z; Struck = P.P; any = true; Fallen.FindOrAdd(K).Add(P.Key()); Show(P, false); if (ADkWorks* O = ADkWorks::Get(this)) O->Fell(K, P.Key(), P.K, P.X(), R); }
		if (any) L->bStakes = true;
	}
	return Kg;
}
void ADkWorld::Flat(FDkLive& L, FDkSoft& Q)
{ // pressed to the ground: a low rest of it stays
	Q.bDown = true; FDkSection& S = L.Soft[Q.Cell]; const FVector3f d = Q.B - Q.A; const float l = FMath::Max(1.f, d.X * d.X + d.Y * d.Y); for (int32 i = Q.V0; i < Q.V1; i++) { FVector3f& p = S.P[i]; const float z = Q.A.Z + d.Z * FMath::Clamp(((p.X - Q.A.X) * d.X + (p.Y - Q.A.Y) * d.Y) / l, 0.f, 1.f); p.Z = z + 10 + (p.Z - z - 10) * (p.Z > z + 10 ? .07f : 1.f); }
}
void ADkWorld::Remesh(FDkLive& Q, const TSet<int32>& Ch)
{
	FDkLive* L = &Q; for (int32 i : Ch) { const FDkSection& S = L->Soft[i]; TArray<FVector> V, N; V.Reserve(S.P.Num()); N.Reserve(S.P.Num()); for (int32 j = 0; j < S.P.Num(); j++) { V.Add(FVector(S.P[j])); N.Add(FVector(S.N[j])); } TArray<FVector2D> U; for (const FVector2f& x : S.UV) U.Add(FVector2D(x)); TArray<FProcMeshTangent> G; for (const FVector3f& x : S.T) G.Add(FProcMeshTangent(FVector(x), false)); L->SoftC->UpdateMeshSection(i, V, N, U, S.C, G); L->bStakes = true; }
}
static FVector2D Foot(const FDkSoft& Q, const FVector& o, float k) { return DkGeo::ToEN(o + FVector(FMath::Lerp(Q.A, Q.B, k))); }
void ADkWorld::Sink(const FIntPoint& K, bool bSeen)
{
	FDkLive* L = Tiles.Find(K); if (!L || L->Lod < 0 || L->Lod > 1) return; const FVector o = DkGeo::ToWorld(K.X * 500.0, K.Y * 500.0, 0); TSet<FIntPoint>& B = Bare.FindOrAdd(K); bool redo = false; for (auto It = B.CreateIterator(); It; ++It) if (!FDkDigStore::Open(FVector2D(It->X + .5, It->Y + .5))) { It.RemoveCurrent(); redo = true; } // filled in again: what grew there is back
	auto Near = [&](const FVector2D& e, FVector2D& to) { FVector2D s(0, 0); for (int32 y = -2; y <= 2; y++) for (int32 x = -2; x <= 2; x++) if (FDkDigStore::Open(e + FVector2D(x, y))) s += FVector2D(x, y); to = s.Size() > .1 ? s.GetSafeNormal() : FVector2D(1, 0).GetRotated(e.X * 57 + e.Y * 131); };
	for (FDkPost& P : L->Posts)
	{
		const FVector2D e = DkGeo::ToEN(P.P); const bool open = FDkDigStore::Open(e); const TPair<FIntPoint, FIntVector> Id(K, P.Key()); if (open && !P.bDown) { Fallen.FindOrAdd(K).Add(P.Key()); SunkPosts.Add(Id); Show(P, false); L->bStakes = true; if (ADkWorks* O = bSeen ? ADkWorks::Get(this) : nullptr) { FVector2D d; Near(e, d); FDkRam R; R.Pos = P.P; R.Dir = FVector(d.X, -d.Y, 0); R.Vel = R.Dir * 60; O->Fell(K, P.Key(), P.K, P.X(), R); } }
		else if (!open && SunkPosts.Contains(Id)) { const ADkWorks* O = ADkWorks::Get(this); if (!P.bDown) SunkPosts.Remove(Id); else if (!O || !O->Has(K, P.Key())) { SunkPosts.Remove(Id); Raise(K, P.Key()); } }
	}
	TSet<int32> Ch; for (FDkSoft& Q : L->Softs) { bool in = false; FVector2D at; for (float k : { .15f, .5f, .85f }) if (!in) in = FDkDigStore::Open(at = Foot(Q, o, k)); if (!in || Q.bDown && !bSeen) continue; if (!Q.bDown) { Q.bDown = true; Fallen.FindOrAdd(K).Add(Q.Key()); } FDkSection& S = L->Soft[Q.Cell]; for (int32 i = Q.V0; i < Q.V1; i++) S.P[i] = Q.A - FVector3f(0, 0, 400); Ch.Add(Q.Cell); } if (Ch.Num() && L->SoftC) Remesh(*L, Ch);
	if (FDkDigStore::Holes(K).Num()) for (auto& C : L->Comps) if (UHierarchicalInstancedStaticMeshComponent* H = Cast<UHierarchicalInstancedStaticMeshComponent>(C)) for (const TCHAR* N : { TEXT("tree_broad0"), TEXT("tree_broad1"), TEXT("tree_broad2"), TEXT("tree_conifer"), TEXT("tree_fruit") }) if (H->GetStaticMesh() == Prop(N))
		for (int32 i = 0; i < H->GetInstanceCount(); i++)
		{
			FTransform X; H->GetInstanceTransform(i, X, true); if (X.GetScale3D().X < .01) continue; const FVector2D e = DkGeo::ToEN(X.GetLocation()); if (!FDkDigStore::Open(e)) continue; FTransform Z = X; Z.SetScale3D(FVector(.001)); H->UpdateInstanceTransform(i, Z, true, true, true); B.Add(FIntPoint(FMath::FloorToInt(e.X), FMath::FloorToInt(e.Y))); if (L->Lod == 0) redo = true; /* its trunk is still in the way */
			if (!bSeen) continue; FVector2D d; Near(e, d); FTree& T = Felled.AddDefaulted_GetRef(); T.Foot = X.GetLocation(); T.Dir = FVector(d.X, -d.Y, 0); T.Yaw = X.Rotator().Yaw; T.S = X.GetScale3D().X; T.Tall = (FString(N).Contains(TEXT("fruit")) ? 360 : 900) * T.S; const ADkDig* G = ADkDig::Get(this); T.Deep = G ? G->Deep(e) * 100 : 100;
			UStaticMeshComponent* Q = NewObject<UStaticMeshComponent>(this); Q->SetMobility(EComponentMobility::Movable); Q->SetStaticMesh(H->GetStaticMesh()); Q->SetCollisionEnabled(ECollisionEnabled::NoCollision); Q->SetupAttachment(RootComponent); Q->SetUsingAbsoluteLocation(true); Q->SetUsingAbsoluteRotation(true); Q->SetWorldTransform(X); Q->RegisterComponent(); T.C = Q; UE_LOG(LogTemp, Display, TEXT("DK fall: %s, %.1f m tall, over a hole %.1f m deep"), N, T.Tall / 100, T.Deep / 100);
		}
	if (redo) L->bStale = true;
}
bool ADkWorld::FindTree(const FVector& P, FVector& At) { double b = 1e18; for (auto& T : Tiles) if (T.Value.Lod == 0) for (auto& C : T.Value.Comps) if (auto* H = Cast<UHierarchicalInstancedStaticMeshComponent>(C)) for (const TCHAR* N : { TEXT("tree_broad0"), TEXT("tree_broad1"), TEXT("tree_broad2"), TEXT("tree_conifer") }) if (H->GetStaticMesh() == Prop(N)) for (int32 i = 0; i < H->GetInstanceCount(); i++) { FTransform X; H->GetInstanceTransform(i, X, true); const double d = FVector::DistSquared2D(X.GetLocation(), P); if (d < b && X.GetScale3D().X > .01) { b = d; At = X.GetLocation(); } } return b < 1e17; }
void ADkWorld::Sinking(float Dt)
{ // a tree turns about its foot, faster and faster, while the foot slides to the bottom of the hole, until its crown is on the ground
	for (int32 i = Felled.Num(); i--;)
	{
		FTree& T = Felled[i]; UStaticMeshComponent* C = T.C.Get(); T.T += Dt; if (!C || T.T > 300 || T.T > 60 && FVector::Dist2D(T.Foot, View) > 40000) { if (C) C->DestroyComponent(); Felled.RemoveAt(i); continue; } if (T.bLies) continue;
		T.V += 500 * Dt; T.Down = FMath::Min(T.Down + T.V * Dt, T.Deep); T.W += 981 * 1.5f / T.Tall * FMath::Sin(T.A) * Dt; T.A += T.W * Dt; const FVector top = T.Foot - FVector(0, 0, T.Down) + T.Dir * T.Tall * .8 * FMath::Sin(T.A) + FVector(0, 0, T.Tall * .8 * FMath::Cos(T.A)); double z; if (T.A > .7f && Ground(DkGeo::ToEN(top), z) && top.Z < z * 100 + T.Tall * .1 || T.A > 1.75f) { if (T.W > .35f) T.W *= -.18f; else { T.bLies = true; UE_LOG(LogTemp, Display, TEXT("DK fall: the tree lies at %.0f degrees after %.1f s"), FMath::RadiansToDegrees(T.A), T.T); } }
		C->SetWorldLocationAndRotation(T.Foot - FVector(0, 0, T.Down), FQuat(FVector::CrossProduct(FVector::UpVector, T.Dir), T.A) * FRotator(0, T.Yaw, 0).Quaternion());
	}
}
float ADkWorld::Plough(const FDkRam& R, float HalfLen)
{
	const double v = R.Vel.Size2D(); if (v < 25) return 0; float Kg = 0; const FVector2D e = DkGeo::ToEN(R.Pos); const FIntPoint c(FMath::FloorToInt(e.X / 500), FMath::FloorToInt(e.Y / 500)); FRandomStream Rnd(FMath::Rand());
	for (int32 dy = -1; dy <= 1; dy++) for (int32 dx = -1; dx <= 1; dx++)
	{
		const FIntPoint K = c + FIntPoint(dx, dy); if (e.X < K.X * 500. - 12 || e.X > K.X * 500. + 512 || e.Y < K.Y * 500. - 12 || e.Y > K.Y * 500. + 512) continue; FDkLive* L = Tiles.Find(K); if (!L || L->Lod != 0 || !L->SoftC) continue; const FVector o = DkGeo::ToWorld(K.X * 500.0, K.Y * 500.0, 0); const FVector3f q(R.Pos - o), D(R.Dir); TSet<int32> Ch;
		for (FDkSoft& Q : L->Softs)
		{
			if (Q.bDown || FMath::Abs(Q.A.X - q.X) > 1100 || FMath::Abs(Q.A.Y - q.Y) > 1100) continue; bool hit = false; for (int32 i = 0; i <= 6 && !hit; i++) { const FVector3f p = FMath::Lerp(Q.A, Q.B, i / 6.f) - q; const double f = p | D, s = FMath::Abs(D.X * p.Y - D.Y * p.X), w = Q.bFence ? 4 : 36; hit = f > -HalfLen && f < HalfLen + w + v * .03 && s < R.Half + 6; }
			if (!hit) continue; const FVector m = o + FVector((Q.A + Q.B) / 2); if (m.Z - R.Ground > 160 || R.Ground - m.Z > Q.H) continue;
			Kg += Q.bFence ? 10 : 16; Fallen.FindOrAdd(K).Add(Q.Key()); Ch.Add(Q.Cell); Flat(*L, Q); Ploughed++; const FVector u = FVector(Q.B - Q.A); if (FVector::DistSquared(m, View) < 1.5e8) for (int32 i = 0; i < (Q.bFence ? 5 : 14); i++)
			{ FBit& B = Bits.AddDefaulted_GetRef(); B.K = Q.bFence; B.P = m + u * Rnd.FRandRange(-.5f, .5f) + FVector(0, 0, Q.H * Rnd.FRandRange(.2f, 1.f)); B.V = R.Vel * Rnd.FRandRange(.25f, .85f) + FVector(Rnd.FRandRange(-1, 1), Rnd.FRandRange(-1, 1), Rnd.FRandRange(.2f, 1.3f)) * FMath::Min(420., 120 + v * .3); B.W = FVector(Rnd.FRandRange(-1, 1), Rnd.FRandRange(-1, 1), Rnd.FRandRange(-1, 1)) * 500; B.R = FRotator(Rnd.FRandRange(-90, 90), Rnd.FRandRange(0, 360), 0); B.S = Rnd.FRandRange(.6f, 1.4f); B.T = 0; }
		}
		Remesh(*L, Ch);
	}
	if (Bits.Num() > 500) Bits.RemoveAt(0, Bits.Num() - 500); if (Kg > 0) UE_LOG(LogTemp, Display, TEXT("DK hedge: %.0f kg, %d pieces so far, %.0f km/h"), Kg, Ploughed, v * .036); return Kg;
}
void ADkWorld::Litter(float Dt)
{ // leaves and slats in the air, then on the ground for a while; and what has fallen stops nobody any more
	Sinking(Dt); static double Next = 0; if ((Next -= Dt) <= 0) { Next = .5; for (auto& T : Tiles) if (T.Value.bStakes && T.Value.Lod == 0) { T.Value.bStakes = false; Stakes(T.Value, T.Key); } }
	if (!Bits.Num() && !(BitC[0] && (BitC[0]->GetInstanceCount() || BitC[1]->GetInstanceCount()))) return;
	if (!BitC[0]) for (int32 i = 0; i < 2; i++) { UInstancedStaticMeshComponent* I = NewObject<UInstancedStaticMeshComponent>(this); I->SetMobility(EComponentMobility::Movable); I->SetStaticMesh(Prop(i ? TEXT("slat") : TEXT("twig"))); I->SetCollisionEnabled(ECollisionEnabled::NoCollision); I->SetVisibleInRayTracing(false); I->SetupAttachment(RootComponent); I->RegisterComponent(); BitC[i] = I; }
	Dt = FMath::Min(Dt, .05f); TArray<FTransform> X[2]; for (int32 i = Bits.Num(); i--;)
	{
		FBit& B = Bits[i]; B.T += Dt; if (B.T > 25) { Bits.RemoveAtSwap(i); continue; } if (!B.V.IsZero()) { B.V.Z -= 981 * Dt; B.V *= FMath::Exp(-(B.K ? .4f : 2.2f) * Dt); B.P += B.V * Dt; B.R += FRotator(B.W.X, B.W.Y, B.W.Z) * Dt; double z; if (Ground(DkGeo::ToEN(B.P), z) && B.P.Z < z * 100 + (B.K ? 3 : 7)) { B.P.Z = z * 100 + (B.K ? 3 : 7); if (B.V.Size() < 160) { B.V = FVector::ZeroVector; if (B.K) B.R = FRotator(0, B.R.Yaw, 0); } else B.V *= FVector(.55, .55, -.2); } }
		X[B.K].Add(FTransform(B.R, B.P, FVector(B.S * FMath::Clamp((25 - B.T) / 3, .01f, 1.f))));
	}
	for (int32 i = 0; i < 2; i++) { if (BitC[i]->GetInstanceCount() != X[i].Num()) { BitC[i]->ClearInstances(); if (X[i].Num()) BitC[i]->AddInstances(X[i], false, true); } else if (X[i].Num()) BitC[i]->BatchUpdateInstancesTransforms(0, X[i], true, true, true); }
}
bool ADkWorld::FindSoft(const FVector& Near, bool bFence, FVector& P, FVector& Across) const
{
	double b = 1e18; for (const auto& T : Tiles) if (T.Value.Lod == 0) { const FVector o = DkGeo::ToWorld(T.Key.X * 500.0, T.Key.Y * 500.0, 0); for (const FDkSoft& Q : T.Value.Softs) if (!Q.bDown && Q.bFence == bFence) { const FVector m = o + FVector((Q.A + Q.B) / 2); const double d = FVector::DistSquared2D(m, Near); if (d < b) { b = d; P = m; Across = FVector::CrossProduct(FVector::UpVector, FVector(Q.B - Q.A)).GetSafeNormal2D(); } } } return b < 1e17;
}
void ADkWorld::Raise(const FIntPoint& K, const FIntVector& Key) { if (TSet<FIntVector>* F = Fallen.Find(K)) F->Remove(Key); if (FDkLive* L = Tiles.Find(K)) { bool any = false; for (FDkPost& P : L->Posts) if (P.bDown && P.Key() == Key) { Show(P, true); any = true; } if (any && L->Lod == 0) L->bStakes = true; } }
bool ADkWorld::Lies(FName N, const FVector& P) const { const FVector2D e = DkGeo::ToEN(P); const TSet<FIntVector>* F = Fallen.Find(FIntPoint(FMath::FloorToInt(e.X / 500), FMath::FloorToInt(e.Y / 500))); if (!F) return false; FDkPost Q; Q.K = N; Q.P = P; return F->Contains(Q.Key()); }
bool ADkWorld::FindPost(FName N, const FVector& Near, double Min, FVector& P, FVector& Along) const
{
	double b = 1e18; for (const auto& T : Tiles) if (T.Value.Lod == 0) for (const FDkPost& p : T.Value.Posts) if (p.K == N && !p.bDown) { const double d = FVector::Dist2D(p.P, Near); if (d < Min || d >= b) continue; const FVector2D e = DkGeo::ToEN(p.P); const int32 i = Nav.Nearest(e, FVector2D::ZeroVector, 15, true, true); if (i < 0 || Nav.Edges[i].Len < 30) continue; const FDkEdge& E = Nav.Edges[i]; double m = 1e18; FVector2D u(1, 0); for (int32 k = 0; k + 1 < E.P.Num(); k++) { const double q = FMath::PointDistToSegment(FVector(e, 0), FVector(E.P[k], 0), FVector(E.P[k + 1], 0)); if (q < m) { m = q; u = (E.P[k + 1] - E.P[k]).GetSafeNormal(); } } b = d; P = p.P; Along = FVector(u.X, -u.Y, 0); } return b < 1e17;
}

void ADkWorld::Finish(const FIntPoint& K, int32 Lod, TSharedPtr<FDkTile> D, TSharedPtr<FDkBuilt> B, TSharedPtr<FDkBuilt> B2)
{
	const double t = FPlatformTime::Seconds(); FDkLive* L = Tiles.Find(K); if (!L) return; L->bBusy = false; UStaticMesh* M = L->Pending; L->Pending = nullptr; UStaticMesh* M2 = L->Pending2; L->Pending2 = nullptr; if (!D || !B) { L->bMissing = true; return; }
	UProceduralMeshComponent* Keep2[2] = { nullptr, nullptr }; static const bool bOld = FParse::Param(FCommandLine::Get(), TEXT("DkOldGround")); if (L->Lod == 0 && !bOld) { TObjectPtr<USceneComponent>* Q[2] = { &L->Ground, &L->Walls }; for (int32 i = 0; i < 2; i++) if (*Q[i]) { Keep2[i] = Cast<UProceduralMeshComponent>(Q[i]->Get()); L->Comps.Remove(*Q[i]); } } // cooking the new ground takes a moment, in which everybody standing here would drop through
	Drop(*L); L->Data = D; L->Lod = Lod; L->Mesh = M; L->Tris = B->Tris; L->Cut = B->Cut; L->GroundTris = B->GroundTris;
	const FVector Loc = DkGeo::ToWorld(K.X * 500.0, K.Y * 500.0, 0); for (int32 i = 0; i < B->Slots.Num(); i++) { const EDkMat m = B->Slots[i]; FStaticMaterial Q(Mat(m), DkMatName(m)); SLOTNAME(Q, m); Q.UVChannelData = FMeshUVChannelInfo(1.f); M->GetStaticMaterials()[i] = Q; }
	auto Add = [&](USceneComponent* C) { C->SetupAttachment(RootComponent); C->SetWorldLocation(Loc); C->RegisterComponent(); L->Comps.Add(C); };
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this); C->SetMobility(EComponentMobility::Movable); C->SetStaticMesh(M); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetCastShadow(Lod < 2); for (int32 i = 0; i < B->Slots.Num(); i++) C->SetMaterial(i, Mat(B->Slots[i])); Add(C); if (M2 && B2 && B2->Slots.Num()) L->Shell = AddShell(*L, M2, *B2, Loc, true);
	for (const auto& I : B->Inst)
	{
		UStaticMesh* P = Prop(I.Key); UHierarchicalInstancedStaticMeshComponent* H = NewObject<UHierarchicalInstancedStaticMeshComponent>(this); H->SetMobility(EComponentMobility::Movable); H->SetStaticMesh(P); H->SetCollisionEnabled(ECollisionEnabled::NoCollision); H->SetCastShadow(Lod == 0); TArray<FTransform> X; X.Reserve(I.Value.Num()); for (const FDkInstance& i : I.Value) X.Add(FTransform(FRotator(0, i.Yaw, 0), FVector(i.P), FVector(i.S))); Add(H); H->AddInstances(X, false); if (Lod < 2 && !DkPostSize(I.Key).IsZero()) { const TSet<FIntVector>* Fa = Fallen.Find(K); for (int32 n = 0; n < I.Value.Num(); n++) { const FDkInstance& i = I.Value[n]; FDkPost Q; Q.K = I.Key; Q.P = Loc + FVector(i.P); Q.Yaw = i.Yaw; Q.S = i.S; Q.I = n; Q.H = H; if (Fa && Fa->Contains(Q.Key())) Show(Q, false); L->Posts.Add(Q); } }
	}
	if (Lod == 0)
	{
		UProceduralMeshComponent* P = NewObject<UProceduralMeshComponent>(this); P->bUseAsyncCooking = true; P->bUseComplexAsSimpleCollision = true; P->SetVisibility(false); P->SetCollisionProfileName(TEXT("BlockAll")); Add(P);
		TArray<FVector> V; V.Reserve(B->Collision.P.Num()); for (const FVector3f& p : B->Collision.P) V.Add(FVector(p)); P->CreateMeshSection(0, V, B->Collision.I, {}, {}, {}, {}, true); L->Ground = P; P->ComponentTags.Add(TEXT("ground")); if (UProceduralMeshComponent* Q = NewWalls(this, B->Walls)) { Add(Q); FillWalls(Q, B->Walls); L->Walls = Q; }
	}
	for (int32 i = 0; i < 2; i++) if (Keep2[i]) Fading.Add({ Keep2[i], Lod == 0 ? Cast<UProceduralMeshComponent>((i ? L->Walls : L->Ground).Get()) : nullptr, FPlatformTime::Seconds() });
	if (Lod == 0 && B->Softs.Num())
	{
		L->Soft = MoveTemp(B->Soft); L->Softs = MoveTemp(B->Softs); if (const TSet<FIntVector>* Fa = Fallen.Find(K)) for (FDkSoft& Q : L->Softs) if (Fa->Contains(Q.Key())) Flat(*L, Q);
		UProceduralMeshComponent* P = NewObject<UProceduralMeshComponent>(this); P->SetCollisionEnabled(ECollisionEnabled::NoCollision); Add(P); L->SoftC = P; for (int32 i = 0; i < L->Soft.Num(); i++) if (const FDkSection& S = L->Soft[i]; S.I.Num())
		{
			TArray<FVector> V, N; TArray<FVector2D> U; TArray<FProcMeshTangent> G; V.Reserve(S.P.Num()); N.Reserve(S.P.Num()); U.Reserve(S.P.Num()); G.Reserve(S.P.Num()); for (int32 j = 0; j < S.P.Num(); j++) { V.Add(FVector(S.P[j])); N.Add(FVector(S.N[j])); U.Add(FVector2D(S.UV[j])); G.Add(FProcMeshTangent(FVector(S.T[j]), false)); }
			P->CreateMeshSection(i, V, S.I, N, U, S.C, G, false); P->SetMaterial(i, Mat(i < FDkBuilt::Cells * FDkBuilt::Cells ? EDkMat::Hedge : EDkMat::Wood));
		}
	}
	Sink(K, false);
	if (Lod == 0) Stakes(*L, K);
	MaxFinishMs = FMath::Max(MaxFinishMs, (FPlatformTime::Seconds() - t) * 1000);
}

bool ADkWorld::Ground(const FVector2D& E, double& Z)
{
	const FIntPoint K(FMath::FloorToInt(E.X / 500), FMath::FloorToInt(E.Y / 500)); FDkLive* L = Tiles.Find(K); TSharedPtr<FDkTile> D = L ? L->Data : nullptr; if (!D) { D = MakeShared<FDkTile>(); if (!D->Load(K.X, K.Y)) return false; if (L) L->Data = D; } Z = D->Height(E.X - K.X * 500.0, E.Y - K.Y * 500.0); return true;
}
bool ADkWorld::IsCut(const FIntPoint& F) const { const FIntPoint K(FMath::FloorToInt(F.X / 25.), FMath::FloorToInt(F.Y / 25.)); const FDkLive* L = Tiles.Find(K); return L && L->Lod == 0 && L->Cut.Contains(F.X - K.X * 25 + 25 * (F.Y - K.Y * 25)); }
void ADkWorld::Mow(const FVector2D& E) { const FIntPoint K(FMath::FloorToInt(E.X / 6), FMath::FloorToInt(E.Y / 6)); if (auto* I = Lawn.Find(K)) { if (*I) (*I)->DestroyComponent(); Lawn.Remove(K); } }
bool ADkWorld::Water(const FVector2D& E, double& Z)
{
	double g; if (!Ground(E, g)) return false; const FIntPoint K(FMath::FloorToInt(E.X / 500), FMath::FloorToInt(E.Y / 500)); const FDkLive* L = Tiles.Find(K); if (!L || !L->Data) return false; const FDkTile& D = *L->Data; const FVector2f p(E.X - K.X * 500.0, E.Y - K.Y * 500.0);
	for (int32 i = 0; i + 2 < D.WI.Num(); i += 3) { const FVector2f &a = D.WV[D.WI[i]], &b = D.WV[D.WI[i + 1]], &c = D.WV[D.WI[i + 2]]; const float d = (b - a) ^ (c - a); if (FMath::Abs(d) < 1e-6f) continue; const float u = ((p - a) ^ (c - a)) / d, v = ((b - a) ^ (p - a)) / d; if (u < 0 || v < 0 || u + v > 1) continue; Z = D.WZ[D.WI[i]] + u * (D.WZ[D.WI[i + 1]] - D.WZ[D.WI[i]]) + v * (D.WZ[D.WI[i + 2]] - D.WZ[D.WI[i]]); return Z > g - .05; } return false;
}
void ADkWorld::Arrived(const TArray<FIntPoint>& T) { for (const FIntPoint& K : T) if (FDkLive* L = Tiles.Find(K)) L->bMissing = false; }
int32 ADkWorld::Edge(const FVector2D& E) const { const FIntPoint K(FMath::FloorToInt(E.X / 500), FMath::FloorToInt(E.Y / 500)); const FDkLive* L = Tiles.Find(K); if (!L || !L->bMissing) return 0; return FDkAtlas::Get().Has(K) == FDkAtlas::ESay::No ? 2 : 1; }
bool ADkWorld::Ready(const FVector2D& E) const { const FDkLive* L = Tiles.Find(FIntPoint(FMath::FloorToInt(E.X / 500), FMath::FloorToInt(E.Y / 500))); if (!L || L->Lod != 0) return L && L->bMissing && Edge(E) == 2; for (const auto& C : L->Comps) if (const auto* P = Cast<UProceduralMeshComponent>(C)) return const_cast<UProceduralMeshComponent*>(P)->GetBodySetup() && P->BodyInstance.IsValidBodyInstance() && const_cast<UProceduralMeshComponent*>(P)->GetBodySetup()->TriMeshGeometries.Num() > 0; return false; }
int32 ADkWorld::Busy() const { int32 n = Running; for (const auto& T : Tiles) n += !T.Value.bMissing && T.Value.Lod != T.Value.Want; return n; }
FString ADkWorld::Stats() const { int32 n[3] = {}, t = 0; for (const auto& T : Tiles) if (T.Value.Lod >= 0) { n[T.Value.Lod]++; t += T.Value.Tris; } return FString::Printf(TEXT("tiles %d/%d/%d  tris %.1fM  busy %d  build %.0f ms  max finish %.1f ms"), n[0], n[1], n[2], t / 1e6, Busy(), LastBuildMs, MaxFinishMs); }
