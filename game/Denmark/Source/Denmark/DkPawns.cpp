#include "DkPawns.h"
#include "DkBreak.h"
#include "DkPeople.h"
#include "Animation/AnimSequence.h"
#include "DkAnim.h"
#include "DkWorld.h"
static constexpr double V_MASS = 1530; // CLA 220 d Shooting Brake with driver-ready equipment
static const FVector CLA_WHEEL[4] = { { 135, -75.5, 30.1 }, { 135, 75.5, 30.1 }, { -135, -75.5, 30.1 }, { -135, 75.5, 30.1 } };
#include "Animation/AnimInstance.h"
#include "Camera/CameraComponent.h"
#include "ChaosWheeledVehicleMovementComponent.h"
#include "Components/CapsuleComponent.h"
#include "DkSound.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "ImageUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/Paths.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "UObject/ConstructorHelpers.h"
#include "Animation/Skeleton.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "PhysicsEngine/SkeletalBodySetup.h"

#define DK_C(n) TEXT("/Game/Craft/Import/craft/StaticMeshes/DK_" n ".DK_" n)
#define DK_L(n) TEXT("/Game/Vehicles/CLA/Import/cla/StaticMeshes/CLA_" n ".CLA_" n)
#define DK_S(n) TEXT("/Game/Vehicles/SportsCar/SM_SportsCar" n ".SM_SportsCar" n)
const FDkModel& FDkModel::Get(int32 K)
{
	static const FDkModel M[Num] = { //                                           half  half  height belt cab x, l   axles       track  r    mesh r w     kg    Nm  idle  max   up    down  final drag
		{ TEXT("Lille bybil"),  DK_C("Hatch"),  nullptr,        DK_C("TWheel"),   202,  87,  150,  93, -45, 215,  124, -124,   75,  31,   31,   1,   1150, 160, 800,  6200, 5200, 2000, 4.1f, .32f, 0, 50,  1.15f, FVector(30, -34, 116), false },
		{ TEXT("Stationcar"),   DK_C("Estate"), nullptr,        DK_C("TWheel"),   231,  90,  148,  93, -70, 270,  136, -136,   78,  32,   31,   1,   1450, 300, 800,  4800, 3900, 1450, 3.7f, .30f, 0, 52,  1,     FVector(35, -35, 116), false },
		{ TEXT("Varevogn"),     DK_C("Van"),    nullptr,        DK_C("TWheel"),   268,  97,  224, 118, -50, 390,  172, -162,   85,  34,   31,   1,   2100, 340, 800,  4600, 3800, 1450, 4.2f, .36f, 1, 72,  .85f,  FVector(120, -40, 165), false },
		{ TEXT("Bybus"),        DK_C("Bus"),    nullptr,        DK_C("TWheel"),   596, 127,  302, 105,   0, 1170, 320, -290,  115,  48,   31,   2.2f, 11500, 1250, 600, 2800, 2200, 1050, 5.6f, .60f, 1, 95,  .62f,  FVector(520, -70, 205), false },
		{ TEXT("Mercedes CLA"), DK_L("Body"),   DK_L("Glass"),  DK_L("Wheel"),    232,  89,  142,  87, -55, 250,  135, -135, 75.5f, 30.1f, 30.1f, 1, 1530, 350, 800,  4800, 3900, 1450, 3.6f, .30f, 0, 52,  1,     FVector(98, -34, 116), true },
		{ TEXT("Sportsvogn"),   DK_S(""),       DK_S("_Glass"), DK_S("_Wheel"),   236, 100,  121,  80, -35, 190,  135, -129,   90,  34,    0,   1,   1420, 700, 900,  7600, 6900, 3000, 4.0f, .30f, 2, 42,  1.35f, FVector(20, -38, 100), false },
		{ TEXT("Pickup"),       DK_C("Pickup"), nullptr,        DK_C("TWheel"),   263,  95,  180, 110,  30, 230,  162, -160,   80,  39,   31,   1.25f, 2050, 450, 750, 4400, 3700, 1400, 4.1f, .40f, 2, 66, .9f,   FVector(65, -38, 145), false } };
	return M[FMath::Clamp(K, 0, Num - 1)];
}
UMaterialInterface* ADkCar::Paint(UObject* O, const FLinearColor& C)
{ UMaterialInterface* P = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Life/M_CarPaint.M_CarPaint")); if (!P) return nullptr; UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(P, O); D->SetVectorParameterValue(TEXT("Color"), C); D->SetScalarParameterValue(TEXT("Metal"), FMath::Min3(C.R, C.G, C.B) > .6f ? 0.f : .55f); return D; }
UDkWheelFront::UDkWheelFront() { WheelRadius = 30.1f; WheelWidth = 22.5f; AxleType = EAxleType::Front; bAffectedBySteering = true; MaxSteerAngle = 38; bAffectedByEngine = true; bAffectedByHandbrake = false; bABSEnabled = true; bTractionControlEnabled = true; FrictionForceMultiplier = 2.2f; CorneringStiffness = 1000; MaxBrakeTorque = 3200; SuspensionMaxRaise = 9; SuspensionMaxDrop = 11; SpringRate = 320; SuspensionDampingRatio = .6f; RollbarScaling = .25f; }
UDkWheelRear::UDkWheelRear() { WheelRadius = 30.1f; WheelWidth = 22.5f; AxleType = EAxleType::Rear; bAffectedBySteering = false; MaxSteerAngle = 0; bAffectedByEngine = false; bAffectedByHandbrake = true; bABSEnabled = true; FrictionForceMultiplier = 2.3f; CorneringStiffness = 1000; MaxBrakeTorque = 1700; MaxHandBrakeTorque = 3500; SuspensionMaxRaise = 9; SuspensionMaxDrop = 11; SpringRate = 300; SuspensionDampingRatio = .6f; RollbarScaling = .2f; }

UChaosWheeledVehicleMovementComponent* ADkCar::Move() const { return CastChecked<UChaosWheeledVehicleMovementComponent>(GetVehicleMovement()); }

static FVector BoneAt(const USkeletalMesh* S, FName B)
{ const FReferenceSkeleton& R = S->GetRefSkeleton(); FTransform T = FTransform::Identity; for (int32 i = R.FindBoneIndex(B); i >= 0; i = R.GetParentIndex(i)) T = T * R.GetRefBonePose()[i]; return T.GetLocation(); }
FVector ADkCar::WheelAt(int32 i) { return CLA_WHEEL[i] + FVector(0, 0, i < 2 ? 4.f : 6.3f); }
void ADkCar::Prepare()
{ // the template's collision is a 2.3 m wide sports car: give the rig the CLA's own outline before the first car is made
	static bool bDone = false; USkeletalMesh* S = GetDefault<ADkCar>()->GetMesh()->GetSkeletalMeshAsset(); UPhysicsAsset* A = S ? S->GetPhysicsAsset() : nullptr; if (bDone || !A) return; bDone = true; bool bFirst = true;
	for (USkeletalBodySetup* B : A->SkeletalBodySetups) if (B) { const FKAggregateGeom& G = B->AggGeom; UE_LOG(LogTemp, Display, TEXT("DK car body %s: %d boxes %d hulls %d balls at %s"), *B->BoneName.ToString(), G.BoxElems.Num(), G.ConvexElems.Num(), G.SphereElems.Num(), *BoneAt(S, B->BoneName).ToString());
		if (!bFirst || B->BoneName.ToString().Contains(TEXT("Wheel"))) continue; bFirst = false; B->AggGeom.EmptyElements(); const FVector o = BoneAt(S, B->BoneName);
		for (const TPair<FVector, FVector>& q : { TPair<FVector, FVector>(FVector(-2, 0, 56), FVector(462, 174, 62)), TPair<FVector, FVector>(FVector(-55, 0, 108), FVector(250, 128, 46)) }) { FKBoxElem E(q.Value.X, q.Value.Y, q.Value.Z); E.Center = q.Key - o; B->AggGeom.BoxElems.Add(E); }
		B->InvalidatePhysicsData(); B->CreatePhysicsMeshes(); }
}
ADkCar::ADkCar(const FObjectInitializer& O) : Super(O)
{
	PrimaryActorTick.bCanEverTick = true; static ConstructorHelpers::FObjectFinder<USkeletalMesh> Sk(TEXT("/Game/Vehicles/SportsCar/SKM_SportsCar")); static ConstructorHelpers::FObjectFinder<UStaticMesh> Bd(TEXT("/Game/Vehicles/CLA/Import/cla/StaticMeshes/CLA_Body")), Gl(TEXT("/Game/Vehicles/CLA/Import/cla/StaticMeshes/CLA_Glass")), Wh(TEXT("/Game/Vehicles/CLA/Import/cla/StaticMeshes/CLA_Wheel")); static ConstructorHelpers::FClassFinder<UAnimInstance> An(TEXT("/Game/Vehicles/SportsCar/ABP_SportsCar"));
	USkeletalMeshComponent* M = GetMesh(); M->SetSkeletalMesh(Sk.Object); M->SetAnimInstanceClass(An.Class); M->SetSimulatePhysics(true); M->SetCollisionProfileName(TEXT("Vehicle")); Engine = CreateDefaultSubobject<UDkEngineSound>(TEXT("Engine")); Engine->SetupAttachment(M); Engine->SetRelativeLocation(FVector(140, 0, 60)); M->SetHiddenInGame(true); M->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones; // the template skeleton only carries the physics
	auto Part = [&](const TCHAR* N, UStaticMesh* S, FName Bone) { UStaticMeshComponent* C = CreateDefaultSubobject<UStaticMeshComponent>(N); C->SetStaticMesh(S); C->SetupAttachment(M, Bone); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); return C; };
	Body = Part(TEXT("Body"), Bd.Object, NAME_None); Glass = Part(TEXT("Glass"), Gl.Object, NAME_None); const FName B[4] = { TEXT("Phys_Wheel_FL"), TEXT("Phys_Wheel_FR"), TEXT("Phys_Wheel_BL"), TEXT("Phys_Wheel_BR") };
	UChaosWheeledVehicleMovementComponent* V = Move(); V->WheelSetups.SetNum(4); for (int32 i = 0; i < 4; i++) { V->WheelSetups[i].WheelClass = i < 2 ? UDkWheelFront::StaticClass() : UDkWheelRear::StaticClass(); V->WheelSetups[i].BoneName = B[i]; if (Sk.Object) V->WheelSetups[i].AdditionalOffset = CLA_WHEEL[i] + FVector(0, 0, i < 2 ? 4.f : 6.3f) - BoneAt(Sk.Object, B[i]); UStaticMeshComponent* W = Part(*FString::Printf(TEXT("Wheel%d"), i), Wh.Object, NAME_None); Wheels.Add(W); }
	// CLA 220 d: 2.1 litre diesel, 350 Nm from 1400 to 3400 rpm, 130 kW, front wheel drive, 7 gears with double clutch (ratios are close estimates)
	V->Mass = V_MASS; V->ChassisHeight = 140; V->ChassisWidth = 178; V->DragCoefficient = .30f; V->DownforceCoefficient = .05f; V->bEnableCenterOfMassOverride = true; V->CenterOfMassOverride = FVector(27, 0, 52); V->EngineSetup.MaxTorque = 350; V->EngineSetup.MaxRPM = 4800; V->EngineSetup.EngineIdleRPM = 800; V->EngineSetup.EngineBrakeEffect = .25f; V->EngineSetup.EngineRevUpMOI = 6; V->EngineSetup.EngineRevDownRate = 800;
	FRichCurve* T = V->EngineSetup.TorqueCurve.GetRichCurve(); T->Reset(); for (const FVector2D& k : { FVector2D(0, .3), FVector2D(800, .5), FVector2D(1100, .75), FVector2D(1400, 1), FVector2D(3400, 1), FVector2D(3800, .93), FVector2D(4200, .78), FVector2D(4600, .5), FVector2D(4800, .2) }) T->AddKey(k.X, k.Y);
	V->DifferentialSetup.DifferentialType = EVehicleDifferential::FrontWheelDrive; V->TransmissionSetup.bUseAutomaticGears = true; V->TransmissionSetup.bUseAutoReverse = true; V->TransmissionSetup.FinalRatio = 3.6f; V->TransmissionSetup.ForwardGearRatios = { 3.86f, 2.43f, 1.58f, 1.10f, .82f, .64f, .52f }; V->TransmissionSetup.ReverseGearRatios = { 3.4f }; V->TransmissionSetup.ChangeUpRPM = 3900; V->TransmissionSetup.ChangeDownRPM = 1450; V->TransmissionSetup.GearChangeTime = .12f; V->TransmissionSetup.TransmissionEfficiency = .92f;
	V->SteeringSetup.SteeringType = ESteeringType::Ackermann; V->SteeringSetup.AngleRatio = .7f; FRichCurve* S = V->SteeringSetup.SteeringCurve.GetRichCurve(); S->Reset(); S->AddKey(0, 1); S->AddKey(40, .7f); S->AddKey(90, .35f); S->AddKey(160, .2f);
	Arm = CreateDefaultSubobject<USpringArmComponent>(TEXT("Arm")); Arm->SetupAttachment(M); Arm->TargetArmLength = 560; Arm->SetRelativeLocation(FVector(0, 0, 90)); Arm->SocketOffset = FVector(0, 0, 90); Arm->bInheritPitch = Arm->bInheritRoll = false; Arm->bEnableCameraRotationLag = true; Arm->CameraRotationLagSpeed = 4; Arm->bDoCollisionTest = true; Arm->ProbeChannel = ECC_Camera;
	Chase = CreateDefaultSubobject<UCameraComponent>(TEXT("Chase")); Chase->SetupAttachment(Arm); Chase->FieldOfView = 80; Chase->SetRelativeRotation(FRotator(-7, 0, 0)); Cockpit = CreateDefaultSubobject<UCameraComponent>(TEXT("Cockpit")); Cockpit->SetupAttachment(M); Cockpit->SetRelativeLocation(FVector(98, -34, 116)); Cockpit->FieldOfView = 78; Cockpit->bAutoActivate = false;
	for (int32 s = -1; s <= 1; s += 2) { USpotLightComponent* L = CreateDefaultSubobject<USpotLightComponent>(s < 0 ? TEXT("HeadL") : TEXT("HeadR")); L->SetupAttachment(M); L->SetRelativeLocationAndRotation(FVector(215, s * 72, 62), FRotator(-3, s * 2, 0)); L->SetIntensityUnits(ELightUnits::Candelas); L->SetIntensity(120); L->SetAttenuationRadius(6500); L->SetInnerConeAngle(12); L->SetOuterConeAngle(34); L->SetVisibility(false); Heads.Add(L); }
}
static UTexture2D* OwnPlate() { static UTexture2D* T = [] { const FString F = FPaths::Combine(FPlatformMisc::GetEnvironmentVariable(TEXT("LOCALAPPDATA")), TEXT("Denmark/plate.png")); UTexture2D* t = FPaths::FileExists(F) ? FImageUtils::ImportFileAsTexture2D(F) : nullptr; if (t) t->AddToRoot(); return t; }(); return T; }
void ADkCar::BeginPlay() { Super::BeginPlay(); if (UTexture2D* T = OwnPlate()) { const int32 i = Body->GetMaterialIndex(TEXT("Plate")); if (i >= 0) if (UMaterialInstanceDynamic* M = Body->CreateDynamicMaterialInstance(i)) M->SetTextureParameterValue(TEXT("Plate"), T); UE_LOG(LogTemp, Display, TEXT("DK own number plate in slot %d"), i); } for (int32 i = 0; i < 4; i++) Rest[i] = CLA_WHEEL[i] + FVector(0, 0, i < 2 ? 4.f : 6.3f); PlaceWheels(); }
FString ADkCar::WheelInfo() const { FString S; for (const UChaosVehicleWheel* W : Move()->Wheels) if (W) S += FString::Printf(TEXT("[ground %d travel %.1f torque %.0f] "), int32(!W->IsInAir()), W->GetSuspensionOffset(), W->DebugWheelTorque); return S; }
void ADkCar::PlaceWheels()
{ // the visible wheels follow the simulated ones: suspension travel, steering and roll
	auto* M = Move(); for (int32 i = 0; i < 4; i++) { FVector P = Rest[i]; float Steer = 0, Roll = 0; if (M->Wheels.IsValidIndex(i) && M->Wheels[i]) { const UChaosVehicleWheel* W = M->Wheels[i]; const float Off = W->GetSuspensionOffset(); P.Z += Off; Steer = W->GetSteerAngle(); Roll = W->GetRotationAngle(); if (FMath::Abs(Off) > WheelOff + 3) { WheelOff = FMath::Abs(Off); UE_LOG(LogTemp, Display, TEXT("DK wheel %d travel %.1f cm at %.0f km/h"), i, Off, Kmh()); } }
		Wheels[i]->SetRelativeLocationAndRotation(P, FQuat(FRotator(0, Steer, 0)) * FQuat(FRotator(Roll, 0, 0)) * FQuat(FRotator(0, (i % 2 != 0) == (Model >= 4 && Model < 6) ? 180 : 0, 0))); }
}
void ADkCar::Outline(int32 K)
{ // two boxes: the body up to the windows, and the cabin
	const FDkModel& m = FDkModel::Get(K); USkeletalMesh* S = GetDefault<ADkCar>()->GetMesh()->GetSkeletalMeshAsset(); UPhysicsAsset* A = S ? S->GetPhysicsAsset() : nullptr; if (!A) return;
	for (USkeletalBodySetup* B : A->SkeletalBodySetups) if (B && !B->BoneName.ToString().Contains(TEXT("Wheel")))
	{
		B->AggGeom.EmptyElements(); const FVector o = BoneAt(S, B->BoneName); const float lo = m.R * .85f; auto Box = [&](const FVector& c, const FVector& s) { FKBoxElem E(s.X, s.Y, s.Z); E.Center = c - o; B->AggGeom.BoxElems.Add(E); };
		Box(FVector(-1, 0, (lo + m.Belt) / 2), FVector(m.HalfL * 2 - 2, m.HalfW * 2 - 4, m.Belt - lo)); Box(FVector(m.CabX, 0, (m.Belt + m.High) / 2 - 5), FVector(m.CabL, m.HalfW * 2 - (m.High > 200 ? 14 : 48), m.High - m.Belt - 6)); B->InvalidatePhysicsData(); B->CreatePhysicsMeshes(); return;
	}
}
void ADkCar::Dress(int32 K, const FLinearColor& C)
{
	Model = K; Colour = C; const FDkModel& m = Spec(); USkeletalMeshComponent* M = GetMesh(); auto* V = Move(); auto Load = [](const TCHAR* P) { return P ? LoadObject<UStaticMesh>(nullptr, P) : nullptr; };
	Body->EmptyOverrideMaterials(); Body->SetStaticMesh(Load(m.Body)); Glass->EmptyOverrideMaterials(); Glass->SetStaticMesh(Load(m.Glass)); if (K != FDkModel::Own) { const int32 s = Body->GetMaterialIndex(TEXT("Paint")); if (s >= 0) Body->SetMaterial(s, Paint(this, C)); }
	UStaticMesh* W = Load(m.Wheel); const float mr = m.WheelR > 0 ? m.WheelR : W ? W->GetBounds().BoxExtent.Z : 31, s = m.R / mr; const FName Bn[4] = { TEXT("Phys_Wheel_FL"), TEXT("Phys_Wheel_FR"), TEXT("Phys_Wheel_BL"), TEXT("Phys_Wheel_BR") };
	V->UnregisterComponent(); Outline(K); M->RecreatePhysicsState();
	for (int32 i = 0; i < 4; i++) { Rest[i] = FVector(i < 2 ? m.Front : m.Back, i % 2 ? m.Track : -m.Track, m.R + (i < 2 ? 4.f : 6.3f)); V->WheelSetups[i].AdditionalOffset = Rest[i] - BoneAt(M->GetSkeletalMeshAsset(), Bn[i]); Wheels[i]->SetStaticMesh(W); Wheels[i]->SetRelativeScale3D(FVector(s, m.WheelW, s)); }
	const float k = m.Mass / float(V_MASS), kb = k * m.R / 30.1f * (K == 3 ? .42f : 1.f); UDkWheelFront* F = GetMutableDefault<UDkWheelFront>(); UDkWheelRear* R = GetMutableDefault<UDkWheelRear>(); F->WheelRadius = R->WheelRadius = m.R; const float ks = K == 3 ? 1.9f : 1.f; F->SpringRate = 320 * k * ks; R->SpringRate = 300 * k * ks; F->MaxBrakeTorque = 3200 * kb; R->MaxBrakeTorque = 1700 * kb; R->MaxHandBrakeTorque = 3500 * kb; F->CorneringStiffness = R->CorneringStiffness = 1000 * k; F->bAffectedByEngine = m.Drive != 1; R->bAffectedByEngine = m.Drive != 0; F->MaxSteerAngle = K == 3 ? 46 : 38;
	V->Mass = m.Mass; V->ChassisHeight = m.High - 10; V->ChassisWidth = m.HalfW * 2; V->DragCoefficient = m.Drag; V->CenterOfMassOverride = FVector(m.Drive == 1 ? -m.HalfL * .02f : m.HalfL * .11f, 0, m.ComZ); V->EngineSetup.MaxTorque = m.Nm; V->EngineSetup.MaxRPM = m.MaxRpm; V->EngineSetup.EngineIdleRPM = m.Idle; V->TransmissionSetup.FinalRatio = m.Final; V->TransmissionSetup.ChangeUpRPM = m.Up; V->TransmissionSetup.ChangeDownRPM = m.Down; V->DifferentialSetup.DifferentialType = m.Drive == 0 ? EVehicleDifferential::FrontWheelDrive : m.Drive == 1 ? EVehicleDifferential::RearWheelDrive : EVehicleDifferential::AllWheelDrive;
	V->RegisterComponent(); M->SetSimulatePhysics(true); M->WakeAllRigidBodies(); WheelOff = 0; const float big = m.HalfL - 232, tall = FMath::Max(0.f, m.High - 142); Arm->TargetArmLength = 560 + big * 1.35f + tall * 1.3f; Arm->SetRelativeLocation(FVector(0, 0, 90 + tall * .75f)); Cockpit->SetRelativeLocation(m.Eye); for (int32 i = 0; i < Heads.Num(); i++) Heads[i]->SetRelativeLocation(FVector(m.HalfL - 17, (i ? 1 : -1) * (m.HalfW - 17), K == 3 ? 78 : 62)); Engine->SetRelativeLocation(FVector(m.Front, 0, 60));
	if (UTexture2D* T = OwnPlate()) if (const int32 i = Body->GetMaterialIndex(TEXT("Plate")); K == FDkModel::Own && i >= 0) if (UMaterialInstanceDynamic* D = Body->CreateDynamicMaterialInstance(i)) D->SetTextureParameterValue(TEXT("Plate"), T);
	const FBox b = Body->GetStaticMesh() ? Body->GetStaticMesh()->GetBoundingBox() : FBox(ForceInit); UE_LOG(LogTemp, Display, TEXT("DK car model %d %s: mesh %s to %s, %d wheels, %.0f kg"), K, m.Name, *b.Min.ToCompactString(), *b.Max.ToCompactString(), V->Wheels.Num(), M->GetMass()); PlaceWheels();
}
void ADkCar::Crash()
{
	ADkWorld* W = ADkWorld::Get(this); USkeletalMeshComponent* M = GetMesh(); if (!W) return; FDkRam R; R.Vel = M->GetPhysicsLinearVelocity(); R.Dir = R.Vel.GetSafeNormal2D(); if (R.Dir.IsNearlyZero()) return; R.Pos = GetActorLocation() + GetActorForwardVector() * -2; R.Ground = GetActorLocation().Z; R.Half = Spec().HalfW + 6; R.Top = Spec().High - 20; int32 n = 0; const double c = FMath::Abs(R.Dir | GetActorForwardVector()); const float hl = (Spec().HalfL + 5) * c + (Spec().HalfW + 3) * (1 - c);
	const float Kg = W->Ram(R, hl, n); if (Kg > 0) { // the loosened wall has to be set in motion by the car: conservation of momentum, plus the energy it takes to crack it
		const double v0 = R.Vel.Size(), m = Spec().Mass, v1 = v0 * m / (m + .55 * Kg), e = FMath::Max(0., v1 * v1 - 2 * 14. * Kg * 1e4 / m); const double v = FMath::Sqrt(e); M->SetPhysicsLinearVelocity(R.Vel * (v / v0)); Knocked += Kg; if (Kg > 40) if (ADkPeople* A = ADkPeople::Get(this)) A->Crash(GetActorLocation()); UE_LOG(LogTemp, Display, TEXT("DK crash: %.0f kg of wall, %d loose pieces, %.0f -> %.0f km/h"), Kg, n, v0 * .036, v * .036); }
}
void ADkCar::Tick(float Dt)
{
	Super::Tick(Dt); { // engine: runs while somebody sits in the car
		const bool on = GetController() && Fuel > 0; RunT = on ? RunT + Dt : 0; if (on && !Engine->IsPlaying()) Engine->Start(); else if (!on && Engine->IsPlaying()) Engine->Stop();
		if (on) { const FVector v = GetMesh()->GetPhysicsLinearVelocity(); const float side = FMath::Abs(float(v | GetActorRightVector())), k = v.Size() * .036f; float skid = FMath::Clamp((side - 170) / 500, 0.f, 1.f); if (Braking > .9f && k > 45) skid = FMath::Max(skid, .3f); const bool air = GetActorUpVector().Z < .5f; Engine->Feed(RunT < .7f ? 230 + 60 * FMath::Sin(RunT * 60) : FMath::Clamp(Rpm() * (Model == 5 ? .8f : Model == 0 ? .85f : 1.f) * Spec().Sound, 420.f, 6800.f), RunT < .7f ? .7f : FMath::Max(.07f, FMath::Abs(Pedal)), k, air || k < 8 ? 0 : skid, Cockpit->IsActive()); }
	} PlaceWheels(); Crash();
	const double v = FMath::Abs(Kmh()) / 3.6; OdoM += v * Dt; if (Controller) Fuel = FMath::Max(0.f, Fuel - Dt * float(.00022 + v * .00006)); LookIdle += Dt; if (LookIdle > 2.5f && v > 2) { LookYaw = FMath::FInterpTo(LookYaw, 0, Dt, 3); LookPitch = FMath::FInterpTo(LookPitch, 0, Dt, 3); }
	Arm->SetRelativeRotation(FRotator(LookPitch, LookYaw, 0)); Cockpit->SetRelativeRotation(FRotator(LookPitch - 4, FMath::Clamp(LookYaw, -120.f, 120.f), 0));
}
void ADkCar::Drive(float T, float B, float S, bool H) { Pedal = T; Braking = H ? 1 : B; auto* M = Move(); M->SetThrottleInput(Fuel > 0 ? T : 0); M->SetBrakeInput(B); M->SetSteeringInput(S); M->SetHandbrakeInput(H); }
void ADkCar::Look(float Y, float P) { if (Y || P) LookIdle = 0; LookYaw = FMath::UnwindDegrees(LookYaw + Y); LookPitch = FMath::Clamp(LookPitch + P, -50.f, 30.f); }
void ADkCar::NextCamera() { const bool c = Chase->IsActive(); Chase->SetActive(!c); Cockpit->SetActive(c); }
void ADkCar::ToggleLights() { for (auto& L : Heads) L->SetVisibility(!L->IsVisible()); }
void ADkCar::Upright() { const FRotator R(0, GetActorRotation().Yaw, 0); SetActorLocationAndRotation(GetActorLocation() + FVector(0, 0, 80), R, false, nullptr, ETeleportType::TeleportPhysics); GetMesh()->SetPhysicsLinearVelocity(FVector::ZeroVector); GetMesh()->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector); }
double ADkCar::Kmh() const { return Move()->GetForwardSpeed() * .036; } float ADkCar::Rpm() const { return Move()->GetEngineRotationSpeed(); } int32 ADkCar::Gear() const { return Move()->GetCurrentGear(); }

ADkCharacter::ADkCharacter()
{
	PrimaryActorTick.bCanEverTick = true; static ConstructorHelpers::FObjectFinder<USkeletalMesh> Sk(TEXT("/Game/People/SK_p02"));
	GetCapsuleComponent()->InitCapsuleSize(34, 90); GetMesh()->SetSkeletalMesh(Sk.Object); GetMesh()->SetAnimationMode(EAnimationMode::AnimationSingleNode); GetMesh()->SetRelativeLocationAndRotation(FVector(0, 0, -90), FRotator(0, -90, 0)); bUseControllerRotationYaw = false;
	auto* M = GetCharacterMovement(); M->bOrientRotationToMovement = false; M->GroundFriction = 5; M->MaxWalkSpeed = 160; M->JumpZVelocity = 420; M->MaxAcceleration = 750; M->BrakingDecelerationWalking = 700; M->BrakingFrictionFactor = 1; M->MaxStepHeight = 40; M->NavAgentProps.bCanCrouch = true; M->MaxWalkSpeedCrouched = 100;
	Arm = CreateDefaultSubobject<USpringArmComponent>(TEXT("Arm")); Arm->SetupAttachment(RootComponent); Arm->TargetArmLength = 320; Arm->SocketOffset = FVector(0, 45, 60); Arm->bUsePawnControlRotation = true; Arm->bEnableCameraLag = true; Arm->CameraLagSpeed = 14; Arm->CameraLagMaxDistance = 40; Cam = CreateDefaultSubobject<UCameraComponent>(TEXT("Cam")); Cam->SetupAttachment(Arm); Cam->FieldOfView = 80;
}
void ADkCharacter::Tick(float Dt)
{
	Super::Tick(Dt); AirT = GetCharacterMovement()->IsFalling() ? AirT + Dt : 0; UDkAnim* A = UDkAnim::On(GetMesh()); if (!A) return; A->Belly = .55f; if (AirT > .22f) A->Play(TEXT("run"), Dt, .12f); /* a kerb is not a jump */ else if (bIsCrouched) A->Play(TEXT("crouch"), Dt); else A->Gait(GetVelocity().Size2D(), Dt);
}
void ADkCharacter::Go(const FVector& Want, float Dt)
{
	Dt = FMath::Min(Dt, .05f); 	const float len = FMath::Min(1.f, float(Want.Size2D())); const float v = GetVelocity().Size2D(); if (bFirst) { TurnV = 0; if (len > .05f) AddMovementInput(Want.GetSafeNormal2D(), len); return; } const float yaw = GetActorRotation().Yaw, e = len > .05f ? FMath::FindDeltaAngleDegrees(yaw, float(Want.Rotation().Yaw)) : 0, top = FMath::GetMappedRangeValueClamped(FVector2f(0, 500), FVector2f(230, 170), v);
	TurnV = FMath::FInterpTo(TurnV, FMath::Clamp(e * 4.5f, -top, top), Dt, 9); if (len <= .05f && FMath::Abs(TurnV) < 1) { TurnV = 0; return; } const float n = yaw + TurnV * Dt; SetActorRotation(FRotator(0, n, 0)); if (len > .05f) AddMovementInput(FRotator(0, n, 0).Vector(), len * FMath::GetMappedRangeValueClamped(FVector2f(50, 130), FVector2f(1, .12f), FMath::Abs(e)));
}
void ADkCharacter::ToggleView() { bFirst = !bFirst; Arm->TargetArmLength = bFirst ? 0 : 320; Arm->SocketOffset = bFirst ? FVector(12, 0, 72) : FVector(0, 45, 60); GetMesh()->SetOwnerNoSee(bFirst); bUseControllerRotationYaw = bFirst; Arm->bEnableCameraLag = !bFirst; }
