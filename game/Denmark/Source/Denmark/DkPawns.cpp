#include "DkPawns.h"
#include "DkPlate.h"
#include "ProceduralMeshComponent.h"
#include "DkGirl.h"
#include "DkCraft.h"
#include "DkPolice.h"
#include "Components/PointLightComponent.h"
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
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/Paths.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "UObject/ConstructorHelpers.h"
#include "Animation/Skeleton.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "PhysicsEngine/SkeletalBodySetup.h"
#include "DkDent.h"

#define DK_C(n) TEXT("/Game/Craft/Import/craft/StaticMeshes/DK_" n ".DK_" n)
#define DK_L(n) TEXT("/Game/Vehicles/CLA/Import/cla/StaticMeshes/CLA_" n ".CLA_" n)
#define DK_P(n) TEXT("/Game/Vehicles/Pack/Import/cars/StaticMeshes/DKC_" n ".DKC_" n)
#define DK_S(n) TEXT("/Game/Vehicles/SportsCar/SM_SportsCar" n ".SM_SportsCar" n)
const FDkModel& FDkModel::Get(int32 K)
{
	static const FDkModel M[Num] = { //                                           half  half  height belt cab x, l   axles       track  r    mesh r w     kg    Nm  idle  max   up    down  final drag
		{ TEXT("Lille bybil"), DK_P("Hatchback"), nullptr, DK_P("HatchbackWheel"), 209.7f, 84.4f, 143.3f, 100.6f, -41.4f, 283.5f, 123.3f, -131.5f, 73.7f, 31.8f, 31.8f, 1, 1150, 160, 800, 6200, 5200, 2000, 4.1f, .32f, 0, 50, 1.15f, FVector(5.3f, -32.1f, 119.3f), false },
		{ TEXT("Stationcar"), DK_P("Kombi"), nullptr, DK_P("KombiWheel"), 232.3f, 95.3f, 146.3f, 99.5f, -58.5f, 311.7f, 141.6f, -137.6f, 74.2f, 32.3f, 32.3f, 1, 1450, 300, 800, 4800, 3900, 1450, 3.7f, .30f, 0, 52, 1, FVector(2.4f, -36.2f, 122.3f), false },
		{ TEXT("Varevogn"),     DK_C("Van"),    nullptr,        DK_C("TWheel"),   268,  97,  224, 118, -50, 390,  172, -162,   85,  34,   31,   1,   2100, 340, 800,  4600, 3800, 1450, 4.2f, .36f, 1, 72,  .85f,  FVector(120, -40, 165), false },
		{ TEXT("Bybus"), DK_P("Bybus"), nullptr, DK_P("BybusWheel"), 580.3f, 126.6f, 287.2f, 105, 12.7f, 1098, 310, -227.7f, 98.7f, 51.5f, 51.5f, 1, 11500, 1250, 600, 2800, 2200, 1050, 5.6f, .60f, 1, 95, .62f, FVector(496.7f, -70, 205), true },
		{ TEXT("Mercedes CLA"), DK_L("Body"),   DK_L("Glass"),  DK_L("Wheel"),    232,  89,  142,  87, -55, 250,  135, -135, 75.5f, 30.1f, 30.1f, 1, 1530, 350, 800,  4800, 3900, 1450, 3.6f, .30f, 0, 52,  1,     FVector(98, -34, 116), true },
		{ TEXT("Sportsvogn"),   DK_S(""),       DK_S("_Glass"), DK_S("_Wheel"),   236, 100,  121,  80, -35, 190,  135, -129,   90,  34,    0,   1,   1420, 700, 900,  7600, 6900, 3000, 4.0f, .30f, 2, 42,  1.35f, FVector(20, -38, 100), false },
		{ TEXT("Pickup"), DK_P("Ladbil"), nullptr, DK_P("LadbilWheel"), 274.5f, 101.6f, 179.9f, 124.3f, 37.6f, 193.5f, 181.9f, -156.7f, 77.3f, 39.8f, 39.8f, 1, 2050, 450, 750, 4400, 3700, 1400, 4.1f, .40f, 2, 66, .9f, FVector(39.3f, -38.6f, 155.9f), false },
		{ TEXT("Mikrobil"), DK_P("Kompakt"), nullptr, DK_P("KompaktWheel"), 172.6f, 77.2f, 139.4f, 83.6f, 3.5f, 302.1f, 103, -117.8f, 60.7f, 25.7f, 25.7f, 1, 920, 105, 850, 6200, 5300, 2100, 4.4f, .33f, 0, 48, 1.25f, FVector(69.5f, -29.3f, 115.4f), false },
		{ TEXT("Sedan"), DK_P("Sedan"), nullptr, DK_P("SedanWheel"), 231, 95, 142.3f, 99.3f, -22.3f, 238, 140, -137.2f, 74, 32.3f, 32.3f, 1, 1480, 250, 800, 6000, 5000, 1900, 3.8f, .30f, 1, 50, 1.05f, FVector(1.7f, -36.1f, 118.3f), false },
		{ TEXT("Coup\u00e9"), DK_P("Coupe"), nullptr, DK_P("CoupeWheel"), 224.7f, 91.9f, 135.4f, 90.2f, -48.8f, 236, 126.2f, -129.6f, 70.3f, 31.8f, 31.8f, 1, 1320, 220, 850, 6800, 5900, 2300, 4.1f, .31f, 1, 47, 1.15f, FVector(-25.8f, -34.9f, 111.4f), false },
		{ TEXT("Minibus"), DK_P("Minibus"), nullptr, DK_P("MinibusWheel"), 244.3f, 91, 186.9f, 119.7f, -34, 373.1f, 157.6f, -143.5f, 75.1f, 33.7f, 33.7f, 1, 1950, 360, 780, 4600, 3800, 1450, 4.0f, .34f, 0, 62, .9f, FVector(67.6f, -34.6f, 162.9f), false },
		{ TEXT("SUV"), DK_P("SUV"), nullptr, DK_P("SUVWheel"), 244.4f, 101.6f, 183.7f, 124.3f, -61.6f, 331.6f, 151.8f, -137.6f, 77.3f, 39.8f, 39.8f, 1, 2300, 560, 700, 5600, 4600, 1700, 3.6f, .37f, 2, 66, .85f, FVector(9.2f, -38.6f, 159.7f), false },
		{ TEXT("Terr\u00e6nbil"), DK_P("Jeep"), nullptr, DK_P("JeepWheel"), 208.8f, 95.9f, 166.4f, 120.6f, -59.5f, 202.7f, 129.5f, -116.5f, 77.9f, 37.9f, 37.9f, 1, 1750, 380, 750, 5200, 4300, 1600, 4.1f, .45f, 2, 64, .92f, FVector(-53.1f, -36.4f, 142.4f), false },
		{ TEXT("Skoda Octavia"), DK_P("Octavia"), nullptr, DK_P("OctaviaWheel"), 234.5f, 92.8f, 146.2f, 101.1f, -39.1f, 284.7f, 143.2f, -123.7f, 75.8f, 33.2f, 33.2f, 1, 1445, 370, 800, 6500, 5300, 1800, 3.6f, .28f, 0, 50, 1.05f, FVector(8.2f, -35.3f, 122.2f), false },
		{ TEXT("VW Passat"), DK_P("Passat"), nullptr, DK_P("PassatWheel"), 238.5f, 95.3f, 148.2f, 101.3f, -30.8f, 288.5f, 149.9f, -128, 77.3f, 35, 35, 1, 1510, 340, 800, 4800, 3900, 1450, 3.6f, .27f, 0, 51, 1, FVector(18.4f, -36.2f, 124.2f), false },
		{ TEXT("Superbil"), DK_P("Sport"), nullptr, DK_P("SportWheel"), 207.4f, 86, 110.2f, 66.1f, 66.8f, 214.2f, 116.9f, -143, 72.7f, 33.6f, 33.6f, 1, 1350, 620, 900, 8200, 7400, 3200, 4.1f, .31f, 2, 40, 1.4f, FVector(78.9f, -32.7f, 86.2f), false } };
	return M[FMath::Clamp(K, 0, Num - 1)];
}
UMaterialInterface* ADkCar::Paint(UObject* O, const FLinearColor& C, UMaterialInterface* Own)
{ UMaterialInterface* P = Own && Own->GetMaterial() && Own->GetMaterial()->GetName() == TEXT("M_CarTex") ? Own : LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Life/M_CarPaint.M_CarPaint")); /* textured models keep their own grille and trim */ if (!P) return nullptr; UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(P, O); D->SetVectorParameterValue(TEXT("Color"), C); D->SetScalarParameterValue(TEXT("Metal"), FMath::Min3(C.R, C.G, C.B) > .6f ? 0.f : .55f); return D; }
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
	Dents = CreateDefaultSubobject<UDkDents>(TEXT("Dents")); M->SetNotifyRigidBodyCollision(true); Body = Part(TEXT("Body"), Bd.Object, NAME_None); Glass = Part(TEXT("Glass"), Gl.Object, NAME_None); const FName B[4] = { TEXT("Phys_Wheel_FL"), TEXT("Phys_Wheel_FR"), TEXT("Phys_Wheel_BL"), TEXT("Phys_Wheel_BR") };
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
void ADkCar::BeginPlay() { Super::BeginPlay(); GetMesh()->SetNotifyRigidBodyCollision(true); /* each body of the rig, once they are there */ Plate(); Dents->Parts({ Body, Glass }); for (int32 i = 0; i < 4; i++) Rest[i] = CLA_WHEEL[i] + FVector(0, 0, i < 2 ? 4.f : 6.3f); PlaceWheels(); }
FString ADkCar::WheelInfo() const { FString S; for (const UChaosVehicleWheel* W : Move()->Wheels) if (W) S += FString::Printf(TEXT("[ground %d travel %.1f torque %.0f] "), int32(!W->IsInAir()), W->GetSuspensionOffset(), W->DebugWheelTorque); return S; }
void ADkCar::Plate() { FDkPlate::Mount(Body, Model, FDkPlate::Mine(), true, Plates); }
void ADkCar::PlaceWheels()
{ // the visible wheels follow the simulated ones: suspension travel, steering and roll
	auto* M = Move(); for (int32 i = 0; i < 4; i++) { FVector P = Rest[i]; float Steer = 0, Roll = 0; if (M->Wheels.IsValidIndex(i) && M->Wheels[i]) { const UChaosVehicleWheel* W = M->Wheels[i]; const float Off = W->GetSuspensionOffset(); P.Z += Off; Steer = W->GetSteerAngle(); Roll = W->GetRotationAngle(); if (FMath::Abs(Off) > WheelOff + 3) { WheelOff = FMath::Abs(Off); UE_LOG(LogTemp, Display, TEXT("DK wheel %d travel %.1f cm at %.0f km/h"), i, Off, Kmh()); } }
		Wheels[i]->SetRelativeLocationAndRotation(P, FQuat(FRotator(0, Steer, 0)) * FQuat(FRotator(Roll, 0, 0)) * FQuat(FRotator(0, (i % 2 != 0) == (Model != 2) ? 180 : 0, 0))); }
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
	if (Siren) { Siren->Stop(); Siren->DestroyComponent(); Siren = nullptr; } for (UActorComponent* e : Extra) if (IsValid(e)) e->DestroyComponent(); Extra.Empty(); BlueM.Empty(); BlueL.Empty(); bPolice = bBlue = false;
	Model = K; Colour = C; const FDkModel& m = Spec(); USkeletalMeshComponent* M = GetMesh(); auto* V = Move(); auto Load = [](const TCHAR* P) { return P ? LoadObject<UStaticMesh>(nullptr, P) : nullptr; };
	Body->EmptyOverrideMaterials(); Body->SetStaticMesh(Load(m.Body)); Glass->EmptyOverrideMaterials(); Glass->SetStaticMesh(Load(m.Glass)); if (K != FDkModel::Own) { const int32 s = Body->GetMaterialIndex(TEXT("Paint")); if (s >= 0) Body->SetMaterial(s, Paint(this, C, Body->GetMaterial(s))); }
	UStaticMesh* W = Load(m.Wheel); const float mr = m.WheelR > 0 ? m.WheelR : W ? W->GetBounds().BoxExtent.Z : 31, s = m.R / mr; const FName Bn[4] = { TEXT("Phys_Wheel_FL"), TEXT("Phys_Wheel_FR"), TEXT("Phys_Wheel_BL"), TEXT("Phys_Wheel_BR") };
	V->SetTargetGear(0, true); /* the new gearbox starts in neutral: if 1st stayed selected here, it would never be sent again and the car would not move */ V->UnregisterComponent(); Outline(K); M->RecreatePhysicsState();
	for (int32 i = 0; i < 4; i++) { Rest[i] = FVector(i < 2 ? m.Front : m.Back, i % 2 ? m.Track : -m.Track, m.R + (i < 2 ? 4.f : 6.3f)); V->WheelSetups[i].AdditionalOffset = Rest[i] - BoneAt(M->GetSkeletalMeshAsset(), Bn[i]); Wheels[i]->SetStaticMesh(W); Wheels[i]->SetRelativeScale3D(FVector(s, m.WheelW, s)); }
	const float k = m.Mass / float(V_MASS), kb = k * m.R / 30.1f * (K == 3 ? .42f : 1.f); UDkWheelFront* F = GetMutableDefault<UDkWheelFront>(); UDkWheelRear* R = GetMutableDefault<UDkWheelRear>(); F->WheelRadius = R->WheelRadius = m.R; const float ks = K == 3 ? 1.9f : 1.f; F->SpringRate = 320 * k * ks; R->SpringRate = 300 * k * ks; F->MaxBrakeTorque = 3200 * kb; R->MaxBrakeTorque = 1700 * kb; R->MaxHandBrakeTorque = 3500 * kb; F->CorneringStiffness = R->CorneringStiffness = 1000 * k; F->bAffectedByEngine = m.Drive != 1; R->bAffectedByEngine = m.Drive != 0; F->MaxSteerAngle = K == 3 ? 46 : 38;
	V->Mass = m.Mass; V->ChassisHeight = m.High - 10; V->ChassisWidth = m.HalfW * 2; V->DragCoefficient = m.Drag; V->CenterOfMassOverride = FVector(m.Drive == 1 ? -m.HalfL * .02f : m.HalfL * .11f, 0, m.ComZ); V->EngineSetup.MaxTorque = m.Nm; V->EngineSetup.MaxRPM = m.MaxRpm; V->EngineSetup.EngineIdleRPM = m.Idle; V->TransmissionSetup.FinalRatio = m.Final; V->TransmissionSetup.ChangeUpRPM = m.Up; V->TransmissionSetup.ChangeDownRPM = m.Down; V->DifferentialSetup.DifferentialType = m.Drive == 0 ? EVehicleDifferential::FrontWheelDrive : m.Drive == 1 ? EVehicleDifferential::RearWheelDrive : EVehicleDifferential::AllWheelDrive;
	V->RegisterComponent(); M->SetSimulatePhysics(true); M->SetNotifyRigidBodyCollision(true); M->WakeAllRigidBodies(); WheelOff = 0; const float big = m.HalfL - 232, tall = FMath::Max(0.f, m.High - 142); Arm->TargetArmLength = 560 + big * 1.35f + tall * 1.3f; Arm->SetRelativeLocation(FVector(0, 0, 90 + tall * .75f)); /* from high enough to see the road over a tall roof */ Arm->SocketOffset = FVector(0, 0, 90 + tall * tall / 60); Chase->SetRelativeRotation(FRotator(-7 - tall * tall / 3200, 0, 0)); Cockpit->SetRelativeLocation(m.Eye); for (int32 i = 0; i < Heads.Num(); i++) Heads[i]->SetRelativeLocation(FVector(m.HalfL - 17, (i ? 1 : -1) * (m.HalfW - 17), K == 3 ? 78 : 62)); Engine->SetRelativeLocation(FVector(m.Front, 0, 60));
	Plate(); Dents->Parts({ Body, Glass }); bLampOut[0] = bLampOut[1] = false;
	const FBox b = Body->GetStaticMesh() ? Body->GetStaticMesh()->GetBoundingBox() : FBox(ForceInit); UE_LOG(LogTemp, Display, TEXT("DK car model %d %s: mesh %s to %s, %d wheels, %.0f kg"), K, m.Name, *b.Min.ToCompactString(), *b.Max.ToCompactString(), V->Wheels.Num(), M->GetMass()); PlaceWheels();
}
void ADkCar::Crash()
{
	ADkWorld* W = ADkWorld::Get(this); USkeletalMeshComponent* M = GetMesh(); if (!W) return; FDkRam R; R.Vel = M->GetPhysicsLinearVelocity(); R.Dir = R.Vel.GetSafeNormal2D(); if (R.Dir.IsNearlyZero()) return; R.Pos = GetActorLocation() + GetActorForwardVector() * -2; R.Ground = GetActorLocation().Z; R.Half = Spec().HalfW + 6; R.Top = Spec().High - 20; int32 n = 0; const double c = FMath::Abs(R.Dir | GetActorForwardVector()); const float hl = (Spec().HalfL + 5) * c + (Spec().HalfW + 3) * (1 - c);
	if (const float Po = W->Topple(R, hl); Po > 0) { const double v = R.Vel.Size(), m = Spec().Mass, w = v * m / (m + Po); M->SetPhysicsLinearVelocity(R.Vel * FMath::Max(.6, FMath::Sqrt(FMath::Max(0., w * w - 2 * 9. * Po * 1e4 / m)) / v)); R.Vel = M->GetPhysicsLinearVelocity(); if (v > 300) { const FVector l = GetActorTransform().InverseTransformPosition(W->Struck); const FVector d = GetActorTransform().InverseTransformVectorNoScale(R.Dir); FVector p = d * (Spec().HalfL - 4); p.Y = FMath::Clamp(l.Y, -Spec().HalfW + 8., Spec().HalfW - 8.); p.Z = 62; Dent(p, -d, 200 + float(v) * .3f); } } // a post gives way: a jolt, not a stop
	const float Kg = W->Ram(R, hl, n); if (Kg > 0) { // the loosened wall has to be set in motion by the car: conservation of momentum, plus the energy it takes to crack it
		const double v0 = R.Vel.Size(), m = Spec().Mass, v1 = v0 * m / (m + .55 * Kg), e = FMath::Max(0., v1 * v1 - 2 * 14. * Kg * 1e4 / m); const double v = FMath::Sqrt(e); M->SetPhysicsLinearVelocity(R.Vel * (v / v0)); Knocked += Kg; WallV += float(v0 - v) * (n ? 1.5f : .15f); if (Kg > 40 && n) if (ADkPeople* A = ADkPeople::Get(this)) A->Crash(GetActorLocation()); UE_LOG(LogTemp, Display, TEXT("DK crash: %.0f kg of wall, %d loose pieces, %.0f -> %.0f km/h"), Kg, n, v0 * .036, v * .036); }
}
void ADkCar::Tick(float Dt)
{
	Super::Tick(Dt); { // engine: runs while somebody sits in the car
		const bool on = GetController() && Fuel > 0; RunT = on ? RunT + Dt : 0; if (on && !Engine->IsPlaying()) Engine->Start(); else if (!on && Engine->IsPlaying()) Engine->Stop();
		if (on) { const FVector v = GetMesh()->GetPhysicsLinearVelocity(); const float side = FMath::Abs(float(v | GetActorRightVector())), k = v.Size() * .036f; float skid = FMath::Clamp((side - 170) / 500, 0.f, 1.f); if (Braking > .9f && k > 45) skid = FMath::Max(skid, .3f); const bool air = GetActorUpVector().Z < .5f; Engine->Feed(RunT < .7f ? 230 + 60 * FMath::Sin(RunT * 60) : FMath::Clamp(Rpm() * (Model == 5 ? .8f : Model == 0 ? .85f : 1.f) * Spec().Sound, 420.f, 6800.f), RunT < .7f ? .7f : FMath::Max(.07f, FMath::Abs(Pedal)), k, air || k < 8 ? 0 : skid, Cockpit->IsActive()); }
	} PlaceWheels(); Crash(); Bend(Dt);
	const double v = FMath::Abs(Kmh()) / 3.6; OdoM += v * Dt; if (Controller) Fuel = FMath::Max(0.f, Fuel - Dt * float(.00022 + v * .00006)); LookIdle += Dt; if (LookIdle > 2.5f && v > 2) { LookYaw = FMath::FInterpTo(LookYaw, 0, Dt, 3); LookPitch = FMath::FInterpTo(LookPitch, 0, Dt, 3); }
	Arm->SetRelativeRotation(FRotator(LookPitch, LookYaw, 0)); Cockpit->SetRelativeRotation(FRotator(LookPitch - 4, FMath::Clamp(LookYaw, -120.f, 120.f), 0));
}
void ADkCar::Drive(float T, float B, float S, bool H) { Pedal = T; Braking = H ? 1 : B; auto* M = Move(); M->SetThrottleInput(Fuel > 0 ? T : 0); M->SetBrakeInput(B); M->SetSteeringInput(S); M->SetHandbrakeInput(H); }
void ADkCar::Look(float Y, float P) { if (Y || P) LookIdle = 0; LookYaw = FMath::UnwindDegrees(LookYaw + Y); LookPitch = FMath::Clamp(LookPitch + P, -50.f, 30.f); }
void ADkCar::NextCamera() { const bool c = Chase->IsActive(); Chase->SetActive(!c); Cockpit->SetActive(c); }
void ADkCar::ToggleLights() { bool on = false; for (auto& L : Heads) on |= L->IsVisible(); for (int32 i = 0; i < Heads.Num(); i++) Heads[i]->SetVisibility(!on && !(i < 2 && bLampOut[i])); }
void ADkCar::NotifyHit(UPrimitiveComponent* My, AActor* Other, UPrimitiveComponent* OtherC, bool bSelf, FVector P, FVector N, FVector Imp, const FHitResult& H)
{ // keeps the hardest contact of the frame; Bend makes the dent
	Super::NotifyHit(My, Other, OtherC, bSelf, P, N, Imp, H); const float dv = float(Imp.Size()) / FMath::Max(1.f, Spec().Mass); { static double t = 0; if (dv > 20 && FPlatformTime::Seconds() > t) { t = FPlatformTime::Seconds() + .2; UE_LOG(LogTemp, Display, TEXT("DK hit: car against %s, %.0f cm/s, normal %s, at %.2f,%.2f height %.2f, %s, %s"), *GetNameSafe(Other), dv, *N.ToCompactString(), DkGeo::ToEN(P).X, DkGeo::ToEN(P).Y, P.Z / 100, *GetActorTransform().InverseTransformPosition(P).ToCompactString(), *GetNameSafe(OtherC)); } } if (dv <= HitV || dv < 100) return; const FTransform X = GetActorTransform(); const FVector l = X.InverseTransformPosition(P); FVector n = X.InverseTransformVectorNoScale(N).GetSafeNormal(); if (FMath::Abs(N.Z) > .7 && l.Z < 60) return; /* the underside on the ground */ if ((n | (FVector(0, 0, 70) - l)) < 0) n = -n; HitV = dv; HitP = FVector(l.X, l.Y * .8, FMath::Max(l.Z, 48.)); HitD = n;
}
void ADkCar::Dent(const FVector& P, const FVector& D, float Dv)
{
	Dents->Blow(P, D, Dv); for (int32 i = 0; i < 2 && i < Heads.Num(); i++) if (!bLampOut[i] && Dents->Blows && Dents->At(Heads[i]->GetRelativeLocation(), 30) > 9) { bLampOut[i] = true; Heads[i]->SetVisibility(false); UE_LOG(LogTemp, Display, TEXT("DK dent: headlight %d is broken"), i); }
}
void ADkCar::Bend(float Dt)
{
	HitT -= Dt; if (HitV > 0 && HitT <= 0) { Dent(HitP, HitD, HitV); HitV = 0; HitT = .12f; WallV = 0; } if (WallV <= 0 || HitT > 0) { if (HitT > 0) HitV = 0; return; }
	static const float Wait = .15f; if (WallV > 150 || HitT < -Wait) { const FVector v = GetActorTransform().InverseTransformVectorNoScale(GetMesh()->GetPhysicsLinearVelocity()).GetSafeNormal2D(); if (WallV > 150 && !v.IsNearlyZero()) { FVector p(v.X * Spec().HalfL, v.Y * Spec().HalfW, 55); if (FMath::Abs(v.X) > .7) p.Y = FMath::FRandRange(-.8f, .8f) * Spec().HalfW; Dent(p, -v, WallV); HitT = .1f; } WallV = 0; }
}
void ADkCar::Mend() { Dents->Mend(); bLampOut[0] = bLampOut[1] = false; }
int32 ADkCar::MendCost() const { return Dents->Blows ? 200 + FMath::RoundToInt(Dents->Harm() * 120) * 50 : 0; }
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
	Super::Tick(Dt); if (!bFirst) { /* in a hole the camera is pressed against the back of the head */ const bool tight = Cam && FVector::Dist(Cam->GetComponentLocation(), GetActorLocation() + FVector(0, 0, 60)) < (GetMesh()->bOwnerNoSee ? 105 : 85); if (GetMesh()->bOwnerNoSee != tight) GetMesh()->SetOwnerNoSee(tight); } AirT = GetCharacterMovement()->IsFalling() ? AirT + Dt : 0; UDkAnim* A = UDkAnim::On(GetMesh()); if (!A) return; A->Belly = Fat; A->Sit = Chair.IsValid() ? 1.f : 0.f; A->Swim = Swim; A->Stroke = Stroke; if (Swim > 0) { A->Twist = 0; A->Play(TEXT("idle"), Dt, .5f); return; } if (Chair.IsValid()) { if (!Cast<ADkCar>(Chair->GetOwner())) { A->Lift = 0; A->Knee = Cast<ADkPlane>(Chair->GetOwner()) ? 22 : 74; } A->Twist = 0; A->Play(TEXT("idle"), Dt); if (const ADkCar* C = Cast<ADkCar>(Chair->GetOwner()); C && !IsHidden()) { DkFeet(GetMesh(), Chair.Get(), C->Spec().High, Dt); DkDuck(GetMesh(), Chair.Get(), C->Spec().High, Size); } return; } if (AirT > .22f) A->Play(TEXT("run"), Dt, .12f); /* a kerb is not a jump */ else if (bIsCrouched) A->Play(TEXT("crouch"), Dt); else A->Gait(GetVelocity().Size2D() / Size, Dt, bBack); A->Twist = -Hip * .75f;
}
void ADkCharacter::Wear(const FDkLook& L)
{
	USkeletalMesh* S = FDkLook::Model(L.Body); if (S && S != GetMesh()->GetSkeletalMeshAsset()) GetMesh()->SetSkeletalMesh(S); Size = L.Size(); Fat = L.Belly / 100.f; GetMesh()->SetRelativeScale3D(FVector(Size)); if (Chair.IsValid()) GetMesh()->SetRelativeLocation(FVector(0, 0, -7 - 83 * Size));
}
void ADkCharacter::Go(const FVector& Want, float Dt)
{ // the body faces where one looks; the hips turn towards the way one goes, and beyond the side one walks backwards
	Dt = FMath::Min(Dt, .05f); const float len = FMath::Min(1.f, float(Want.Size2D())), v = GetVelocity().Size2D(); const bool go = len > .05f; const float look = GetControlRotation().Yaw, yaw = GetActorRotation().Yaw, a = go ? FMath::FindDeltaAngleDegrees(look, float(Want.Rotation().Yaw)) : 0; if (go) bBack = FMath::Abs(a) > (bBack ? 85 : 100); const float hip = !go ? 0 : bBack ? FMath::UnwindDegrees(a + 180) : a; Hip = FMath::FInterpTo(Hip, go ? FMath::Clamp(hip, -70.f, 70.f) : 0, Dt, 9);
	if (go) AddMovementInput(Want.GetSafeNormal2D(), len * (bBack ? .6f : FMath::GetMappedRangeValueClamped(FVector2f(45, 90), FVector2f(1, .8f), FMath::Abs(a)))); if (bFirst) { TurnV = 0; return; }
	const float e = go ? FMath::FindDeltaAngleDegrees(yaw, look + Hip) : 0, top = FMath::GetMappedRangeValueClamped(FVector2f(0, 500), FVector2f(260, 220), v); TurnV = FMath::FInterpTo(TurnV, FMath::Clamp(e * 6, -top, top), Dt, 11); if (!go && FMath::Abs(TurnV) < 1) { TurnV = 0; return; } SetActorRotation(FRotator(0, yaw + TurnV * Dt, 0));
}
void ADkCharacter::Sit(USceneComponent* To, const FTransform& Seat, bool bHold)
{
	bHeld = bHold; Chair = To; GetCharacterMovement()->StopMovementImmediately(); GetCharacterMovement()->DisableMovement(); SetActorEnableCollision(false); bUseControllerRotationYaw = false; AttachToComponent(To, FAttachmentTransformRules::SnapToTargetNotIncludingScale); SetActorRelativeTransform(FTransform(FQuat::Identity, FVector(0, 0, SeatZ)) * Seat); GetMesh()->SetRelativeLocation(FVector(0, 0, -7 - 83 * Size)); /* the hips stay on the seat */ SetActorHiddenInGame(false);
}
void ADkCharacter::Stand(const FVector& At)
{
	bHeld = false; Chair = nullptr; const float y = GetActorRotation().Yaw; DetachFromActor(FDetachmentTransformRules::KeepWorldTransform); SetActorScale3D(FVector(1)); GetMesh()->SetRelativeLocation(FVector(0, 0, -90)); SetActorLocationAndRotation(At, FRotator(0, y, 0), false, nullptr, ETeleportType::TeleportPhysics); bUseControllerRotationYaw = bFirst; SetActorEnableCollision(true); SetActorHiddenInGame(false); GetCharacterMovement()->SetMovementMode(MOVE_Falling);
}
void ADkCharacter::Ride(APawn* P)
{
	if (bHeld) return; if (P == this || !P) { if (Chair.IsValid() || GetAttachParentActor()) Stand(GetActorLocation()); return; } USceneComponent* To = nullptr; FTransform X; bool see = false;
	if (ADkCar* C = Cast<ADkCar>(P)) { To = C->GetMesh(); X = FTransform(C->Spec().Seat(-1)); see = C->Spec().bSee && C->Chase->IsActive(); } else if (ADkCraft* B = Cast<ADkCraft>(P)) { To = B->Body; see = B->SeatOf(0, X) && B->Chase->IsActive(); } if (!To) return; if (Chair.Get() != To || !X.GetLocation().Equals(SeatAt, 1)) { SeatAt = X.GetLocation(); Sit(To, X, false); } /* also when another model takes the car's place */ if (IsHidden() == see) SetActorHiddenInGame(!see);
}
void ADkCharacter::ToggleView() { bFirst = !bFirst; Arm->TargetArmLength = bFirst ? 0 : 320; Arm->SocketOffset = bFirst ? FVector(12, 0, 72) : FVector(0, 45, 60); GetMesh()->SetOwnerNoSee(bFirst); bUseControllerRotationYaw = bFirst; Arm->bEnableCameraLag = !bFirst; }
