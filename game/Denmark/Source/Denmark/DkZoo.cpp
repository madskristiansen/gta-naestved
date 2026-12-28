#include "DkZoo.h"
#include "DkGame.h"
#include "DkGeo.h"
#include "DkGirl.h"
#include "DkPark.h"
#include "DkPawns.h"
#include "DkPeople.h"
#include "DkWorld.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/Font.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/FileHelper.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

using FArr = TArray<TSharedPtr<FJsonValue>>;
static FColor Lin(int32 r, int32 g, int32 b) { FColor C = FLinearColor::FromSRGBColor(FColor(r, g, b)).ToFColor(false); C.A = 0; return C; }
static const TCHAR* WhoIs[] = { TEXT("Tigerungerne"), TEXT("Stinkdyret"), TEXT("N\u00e6sebj\u00f8rnene"), TEXT("Aben"), TEXT("Kamelen") };

ADkZoo* ADkZoo::Get(const UObject* C) { for (TActorIterator<ADkZoo> I(C->GetWorld()); I; ++I) return *I; return nullptr; }
ADkZoo::ADkZoo() { PrimaryActorTick.bCanEverTick = true; SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root"))); }
FVector ADkZoo::Ground(FVector P) const { double z; if (ADkWorld::Get(this)->Ground(DkGeo::ToEN(P), z)) P.Z = z * 100; return P; }
void ADkZoo::BeginPlay()
{
	Super::BeginPlay(); TSharedPtr<FJsonObject> J; if (!DkGeo::LoadGzJson(DkGeo::RegionDir() / TEXT("zoo.json.gz"), J)) return; auto V = [](const TSharedPtr<FJsonValue>& v) { const auto& a = v->AsArray(); return DkGeo::ToWorld(a[0]->AsNumber(), a[1]->AsNumber(), 0); };
	const auto& m = J->GetArrayField(TEXT("mid")); Mid = DkGeo::ToWorld(m[0]->AsNumber(), m[1]->AsNumber(), 11); for (const auto& v : J->GetArrayField(TEXT("walk"))) Walk.Add(V(v)); for (const auto& s : J->GetObjectField(TEXT("spots"))->Values) { const auto& a = s.Value->AsArray(); Spot.Add(FString(*s.Key), FTransform(FRotator(0, -a[2]->AsNumber(), 0), V(s.Value))); }
	for (const auto& v : J->GetArrayField(TEXT("pens"))) { const auto& O = v->AsObject(); FPen& P = Pens.AddDefaulted_GetRef(); P.Name = O->GetStringField(TEXT("name")); P.High = O->GetNumberField(TEXT("high")) * 100; for (const auto& q : O->GetArrayField(TEXT("ring"))) P.Ring.Add(V(q)); for (const auto& q : O->GetArrayField(TEXT("at"))) P.At.Add(V(q)); for (const auto& q : O->GetArrayField(TEXT("who"))) P.Who.Add(q->AsString()); for (const auto& q : O->GetArrayField(TEXT("to"))) { auto& t = P.To.AddDefaulted_GetRef(); for (const auto& i : q->AsArray()) t.Add(i->AsNumber()); } }
}
// ------------------------------------------------------------------ animals
bool ADkZoo::Load()
{
	if (Kinds.Num()) return true; if (!FFileHelper::LoadFileToArray(Raw, *(DkGeo::DataDir() / TEXT("animals/animals.bin"))) || Raw.Num() < 8 || FMemory::Memcmp(Raw.GetData(), "DKA1", 4)) { UE_LOG(LogTemp, Error, TEXT("DK zoo: no animals.bin")); return false; }
	const int32 n = *(const int32*)&Raw[4]; const FUTF8ToTCHAR S((const ANSICHAR*)&Raw[8], n); TArray<TSharedPtr<FJsonValue>> A; if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(FString(S.Length(), S.Get())), A)) return false; Off = 8 + n;
	for (const auto& v : A) { FKind& K = Kinds.AddDefaulted_GetRef(); K.J = v->AsObject(); K.Name = K.J->GetStringField(TEXT("name")); K.J->TryGetStringField(TEXT("kind"), K.Gait); K.Hip = K.J->GetNumberField(TEXT("hip")) * 100; K.Speed = K.J->GetNumberField(TEXT("speed")) * 100; } return true;
}
void ADkZoo::MakeKind(FKind& K)
{
	ADkWorld* W = ADkWorld::Get(this); for (const auto& v : K.J->GetArrayField(TEXT("parts")))
	{
		const auto& O = v->AsObject(); FPart& P = K.Parts.AddDefaulted_GetRef(); P.Name = *O->GetStringField(TEXT("name")); P.Parent = O->GetNumberField(TEXT("parent")); const auto& q = O->GetArrayField(TEXT("pivot")); P.Pivot = FVector(q[0]->AsNumber(), -q[1]->AsNumber(), q[2]->AsNumber()) * 100; const int32 nv = O->GetNumberField(TEXT("nv")), ni = O->GetNumberField(TEXT("ni"));
		auto At = [&](const TCHAR* k) { return Raw.GetData() + Off + int64(O->GetNumberField(k)); }; const FVector3f* p = (const FVector3f*)At(TEXT("p")); const FVector3f* n = (const FVector3f*)At(TEXT("n")); const uint8* c = At(TEXT("c")); const int32* ix = (const int32*)At(TEXT("i")); FDkMeshes M; FDkSection& S = M.Add(EDkMat::Trim); for (int32 i = 0; i < nv; i++) S.Vert(p[i], n[i], FVector2f(p[i].X, p[i].Z), FColor(c[i * 4], c[i * 4 + 1], c[i * 4 + 2], 0), FVector3f(-n[i].Y, n[i].X, .01f).GetSafeNormal()); for (int32 i = 0; i + 2 < ni; i += 3) S.Tri(ix[i], ix[i + 1], ix[i + 2]);
		UStaticMesh* Q = NewObject<UStaticMesh>(this, NAME_None, RF_Transient); Q->NeverStream = true; TArray<EDkMat> Sl = { EDkMat::Trim }; FStaticMaterial Mt(W->Mat(EDkMat::Trim), DkMatName(EDkMat::Trim)); Mt.UVChannelData = FMeshUVChannelInfo(1.f);
#if WITH_EDITORONLY_DATA
		Mt.ImportedMaterialSlotName = DkMatName(EDkMat::Trim);
#endif
		Q->GetStaticMaterials().Add(Mt); DkFillMesh(Q, { &M }, Sl); P.Mesh = Q; Meshes.Add(Q);
	}
}
int32 ADkZoo::Add(const FString& Kind, const FVector& P, float Yaw, const FString& Part)
{
	const int32 k = Kinds.IndexOfByPredicate([&](const FKind& q) { return q.Name == Kind; }); if (k < 0) return -1; const FKind& K = Kinds[k]; FBeast& B = Beasts.AddDefaulted_GetRef(); B.K = k; B.P = B.Goal = Ground(P); B.Yaw = Yaw; B.Role = Part; B.T = FMath::FRandRange(1.f, 9.f); B.Phase = FMath::FRand(); B.Size = FMath::FRandRange(.93f, 1.06f); const float s = B.Size * K.Hip; 
	for (const FPart& p : K.Parts) { UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this); C->SetStaticMesh(p.Mesh); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetMobility(EComponentMobility::Movable); C->SetupAttachment(p.Parent < 0 ? RootComponent.Get() : (USceneComponent*)B.C[p.Parent]); C->SetCullDistance(FMath::Max(9000.f, s * 220)); C->RegisterComponent(); C->SetRelativeLocation(p.Parent < 0 ? p.Pivot : p.Pivot - K.Parts[p.Parent].Pivot); B.C.Add(C); Hold.Add(C); }
	return Beasts.Num() - 1;
}
void ADkZoo::Move(FBeast& B, const FVector& To, float V, float Dt)
{ // walks where the nose points and turns towards the goal
	const FVector d = To - B.P; const double far = d.Size2D(); const float want = d.Rotation().Yaw, turn = FMath::FindDeltaAngleDegrees(B.Yaw, want); if (far < 25) V = 0; else B.Yaw = FRotator::NormalizeAxis(B.Yaw + FMath::Clamp(turn * 4 * Dt, -150 * Dt, 150 * Dt)); B.V = FMath::FInterpTo(B.V, V * FMath::Clamp(1.2f - FMath::Abs(turn) / 80, .12f, 1.f), Dt, 4); B.P += FRotator(0, B.Yaw, 0).Vector() * FMath::Min(double(B.V * Dt), far);
}
void ADkZoo::Pose(FBeast& B, float Dt, bool bNear)
{
	const FKind& K = Kinds[B.K]; const float L = K.Hip * B.Size, v = B.V; const bool hop = K.Gait == TEXT("hop"), bird = K.Gait == TEXT("bird"); B.P = Ground(B.P); const float a = FMath::Clamp(v / (L * 1.7f), 0.f, 1.f) * (bird ? 30 : 25), rate = hop ? (v > 15 ? 1.7f : 0) : v / FMath::Max(8.f, 4 * L * FMath::Sin(FMath::DegreesToRadians(FMath::Max(a, 8.f)))); B.Phase = FMath::Frac(B.Phase + rate * Dt); const double t = GetWorld()->GetTimeSeconds() + B.N * 7.3; auto S = [&](float o) { return FMath::Sin((B.Phase + o) * 2 * PI); };
	const FQuat Y = FRotator(0, B.Yaw, 0).Quaternion(); FRotator Lean(0, B.Yaw, 0); float up = 0; if (bNear && !bird && !hop) { const FVector f = Y.GetForwardVector() * L * .8f; Lean.Pitch = FMath::RadiansToDegrees(FMath::Atan2(Ground(B.P + f).Z - Ground(B.P - f).Z, L * 1.6f)); } if (hop) { const float h = v > 15 ? FMath::Max(0.f, S(0)) : 0; up = h * 34 * FMath::Min(1.f, v / 150); Lean.Pitch = v > 15 ? -14 + 8 * S(.2f) : 0; } else up = FMath::Abs(S(0)) * a * .05f;
	B.Neck = FMath::FInterpTo(B.Neck, B.NeckTo, Dt, 1.6f); FVector Look = GetWorld()->GetFirstPlayerController()->GetPawn() ? GetWorld()->GetFirstPlayerController()->GetPawn()->GetActorLocation() - B.P : FVector::ZeroVector; const float yt = Look.Size2D() < 900 && !B.bGraze ? FMath::Clamp(FMath::FindDeltaAngleDegrees(B.Yaw, Look.Rotation().Yaw), -65.f, 65.f) : 22 * FMath::Sin(t * .37) * FMath::Sin(t * .23); B.Turn = FMath::FInterpTo(B.Turn, B.bGraze ? yt * .3f : yt, Dt, 2.5f); if (B.Pat > 0) B.Pat -= Dt;
	const float pat = FMath::Clamp(B.Pat * 2, 0.f, 1.f); if (pat > 0) Lean.Pitch += 24 * pat; 
	for (int32 i = 0; i < B.C.Num(); i++)
	{
		const FName n = K.Parts[i].Name; FRotator R(0, 0, 0); static const FName Nb("body"), Nn("neck"), Nh("head"), T1("tail"), T2("tail2"), Fl("fl"), Fr("fr"), Hl("hl"), Hr("hr"), Fl2("fl2"), Fr2("fr2"), Hl2("hl2"), Hr2("hr2");
		if (n == Nb) { B.C[i]->SetWorldLocationAndRotation(B.P + FVector(0, 0, K.Parts[i].Pivot.Z * B.Size + up + pat * L * .12f), Lean); B.C[i]->SetWorldScale3D(FVector(B.Size)); continue; } if (!bNear) continue;
		if (n == Nn) R = FRotator(B.Neck + 2.5f * S(.1f) * (a / 25) + (bird ? 7 * S(0) * (a / 30) : 0) - pat * 18, B.Turn * .45f, 0); else if (n == Nh) R = FRotator(-B.Neck * .35f + 3 * FMath::Sin(t * 1.1) * !B.bGraze + (B.bGraze ? 5 * FMath::Sin(t * 5) : 0), B.Turn * .55f, 4 * FMath::Sin(t * .7)); else if (n == T1) R = FRotator(hop ? 10 * S(.5f) * (v > 15) : 4 * FMath::Sin(t * .9), 13 * FMath::Sin(t * 1.3), 0); else if (n == T2) R = FRotator(hop ? 8 * S(.4f) * (v > 15) : 0, 17 * FMath::Sin(t * 1.3 - .9), 0);
		else if (hop) { if (n == Hl || n == Hr) R.Pitch = v > 15 ? -22 + 30 * S(.55f) : 0; else if (n == Hl2 || n == Hr2) R.Pitch = v > 15 ? -30 * FMath::Max(0.f, S(0)) : 0; else if (n == Fl || n == Fr) R.Pitch = 6 * FMath::Sin(t * 1.7); }
		else
		{
			const float o = bird ? (n == Hl || n == Hl2 ? 0 : .5f) : n == Hl || n == Hl2 ? 0 : n == Fl || n == Fl2 ? .25f : n == Hr || n == Hr2 ? .5f : .75f, c = FMath::Max(0.f, FMath::Cos((B.Phase + o) * 2 * PI)); const bool low = n == Fl2 || n == Fr2 || n == Hl2 || n == Hr2; R.Pitch = low ? -c * a * (bird ? 1.5f : 1.45f) : S(o) * a; if (pat > 0 && (n == Fl || n == Fr)) R.Pitch += pat * (n == Fl ? 62 + 16 * FMath::Sin(t * 11) : 30); if (pat > 0 && (n == Hl || n == Hr)) R.Pitch -= 24 * pat;
		}
		B.C[i]->SetRelativeRotation(R);
	}
}
// ------------------------------------------------------------------ what stands there
UStaticMeshComponent* ADkZoo::Put(FDkShape& S, const FTransform& X, float Far) { UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this); UStaticMesh* M = S.Make(this); Meshes.Add(M); C->SetStaticMesh(M); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetMobility(EComponentMobility::Movable); C->SetupAttachment(RootComponent); C->SetCullDistance(Far); C->RegisterComponent(); C->SetWorldTransform(X); Hold.Add(C); return C; }
void ADkZoo::Solid(const FTransform& X, const FVector& H) { UBoxComponent* Q = NewObject<UBoxComponent>(this); Q->SetBoxExtent(H); Q->SetCollisionProfileName(TEXT("BlockAll")); Q->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore); Q->SetupAttachment(RootComponent); Q->RegisterComponent(); Q->SetWorldTransform(X); Hold.Add(Q); }
void ADkZoo::Sign(const FString& S, const FTransform& X, float H, FColor C, USceneComponent* To)
{
	static UMaterialInterface* Tm = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/EngineMaterials/DefaultTextMaterialOpaque.DefaultTextMaterialOpaque")); static UFont* F = LoadObject<UFont>(nullptr, TEXT("/Engine/EngineFonts/RobotoDistanceField.RobotoDistanceField")); UTextRenderComponent* T = NewObject<UTextRenderComponent>(this); if (Tm) T->SetTextMaterial(Tm); if (F) T->SetFont(F); T->SetText(FText::FromString(S)); T->SetWorldSize(H); T->SetTextRenderColor(C); T->SetHorizontalAlignment(EHTA_Center); T->SetVerticalAlignment(EVRTA_TextCenter); T->SetMobility(EComponentMobility::Movable); T->SetupAttachment(To ? To : RootComponent.Get()); T->SetCullDistance(9000); T->RegisterComponent(); if (To) T->SetRelativeTransform(X); else T->SetWorldTransform(X); Hold.Add(T);
}
void ADkZoo::Fence(const FPen& P)
{
	FDkShape S; const FColor Wd = Lin(112, 86, 60), Wr = Lin(140, 146, 150); const int32 n = P.Ring.Num(); FVector o = Ground(P.Ring[0]); const bool wood = P.High < 190; for (int32 i = 0; i < n; i++)
	{
		const FVector a = P.Ring[i], b = P.Ring[(i + 1) % n]; const int32 m = FMath::Max(1, FMath::RoundToInt((b - a).Size2D() / 300)); for (int32 k = 0; k < m; k++)
		{
			const FVector p = Ground(FMath::Lerp(a, b, double(k) / m)), q = Ground(FMath::Lerp(a, b, double(k + 1) / m)); S.Tube(p - o - FVector(0, 0, 30), p - o + FVector(0, 0, P.High + 8), wood ? 6 : 4, wood ? 5.5f : 4, wood ? Wd : Wr, 7, true); if (wood) for (float z : { .30f, .62f, .95f }) S.Tube(p - o + FVector(0, 0, P.High * z), q - o + FVector(0, 0, P.High * z), 4, 4, Wd, 5); else S.Tube(p - o + FVector(0, 0, P.High), q - o + FVector(0, 0, P.High), 2.5f, 2.5f, Wr, 5); for (float z = 14; z < P.High; z += wood ? 24 : 20) S.Tube(p - o + FVector(0, 0, z), q - o + FVector(0, 0, z), .55f, .55f, Wr, 3); if (!wood) for (int32 j = 1; j < 14; j++) { const FVector c = FMath::Lerp(p, q, j / 14.) - o; S.Tube(c, c + FVector(0, 0, P.High), .5f, .5f, Wr, 3); }
			const FVector c = (p + q) / 2, d = q - p; Solid(FTransform(FRotator(0, d.Rotation().Yaw, 0), c + FVector(0, 0, 120)), FVector(d.Size2D() / 2 + 4, 7, 160));
		}
	} Put(S, FTransform(o), 26000);
	// name board at the place nearest to the path
	double best = 1e18; FVector at = o, look = FVector::ForwardVector; for (int32 i = 0; i < n; i++) for (int32 k = 0; k < 20; k++) { const FVector q = FMath::Lerp(P.Ring[i], P.Ring[(i + 1) % n], (k + .5) / 20); for (int32 w = 0; w < Walk.Num(); w++) for (int32 e = 0; e < 8; e++) { const FVector r = FMath::Lerp(Walk[w], Walk[(w + 1) % Walk.Num()], e / 8.); const double d = (r - q).SizeSquared2D(); if (d < best) { best = d; at = q; look = r - q; } } }
	look = look.GetSafeNormal2D(); const FTransform X(look.ToOrientationQuat(), Ground(at + look * 35)); FDkShape B; const float w = FMath::Max(70.f, P.Name.Len() * 5.6f); B.Box(FVector(0, 0, 150), FVector(2, w, 20), Lin(28, 84, 52)); for (int32 s = -1; s <= 1; s += 2) B.Box(FVector(-3, s * w * .7f, 70), FVector(3, 3, 72), Wd); Put(B, X, 15000); Sign(P.Name, FTransform(X.GetRotation(), X.TransformPosition(FVector(2.6f, 0, 150))), 21, FColor(245, 245, 235));
}
void ADkZoo::Things()
{
	const FColor Wd = Lin(128, 98, 66), Gn = Lin(28, 92, 56), Ye = Lin(246, 200, 40), Rd = Lin(196, 40, 36), Wh = Lin(238, 238, 232), Dk = Lin(26, 26, 28), Bl = Lin(52, 104, 158), Gy = Lin(120, 126, 130); auto At = [&](const TCHAR* n) { FTransform X = Spot.FindRef(n); X.SetLocation(Ground(X.GetLocation())); return X; }; auto On = [&](const FTransform& X, const FVector& p) { return FTransform(X.GetRotation(), X.TransformPosition(p)); };
	{ // gate over the path
		const FTransform X = At(TEXT("gate")); FDkShape S; for (int32 s = -1; s <= 1; s += 2) { S.Tube(FVector(0, s * 330, -30), FVector(0, s * 330, 430), 17, 14, Wd, 9, true); S.Ball(FVector(0, s * 330, 440), FVector(20), Ye); Solid(On(X, FVector(0, s * 330, 150)), FVector(16, 16, 200)); } S.Box(FVector(0, 0, 385), FVector(7, 345, 62), Gn); S.Box(FVector(0, 0, 385), FVector(5, 354, 71), Ye); Put(S, X); for (int32 s = -1; s <= 1; s += 2) { const FQuat q = X.GetRotation() * FRotator(0, s > 0 ? 0 : 180, 0).Quaternion(); Sign(TEXT("ZOOPARK"), FTransform(q, X.TransformPosition(FVector(s * 8, 0, 405))), 66, FColor(255, 244, 200)); Sign(TEXT("Under ny ledelse: dyrene"), FTransform(q, X.TransformPosition(FVector(s * 8, 0, 347))), 27, FColor(255, 255, 255)); }
	}
	{ // the inspector and the board for the smiley
		const FTransform X = At(TEXT("inspector")); const FVector b = FVector(-40, 130, 0); FDkShape S; for (int32 s = -1; s <= 1; s += 2) S.Box(b + FVector(0, s * 40, 70), FVector(3, 3, 75), Wd); S.Box(b + FVector(0, 0, 175), FVector(3, 62, 62), Wh); Put(S, X); Solid(On(X, b + FVector(0, 0, 100)), FVector(6, 60, 100)); Sign(TEXT("KONTROLRAPPORT"), On(X, b + FVector(4, 0, 222)), 15, FColor(20, 20, 20)); for (int32 k = 0; k < 2; k++) { FDkShape F; F.Ball(FVector(0, 0, 0), FVector(4, 34, 34), k ? Lin(60, 176, 74) : Ye, FQuat::Identity, 24); for (int32 s = -1; s <= 1; s += 2) F.Ball(FVector(4, s * 12, 10), FVector(2, 4, 6), Dk, FQuat::Identity, 8); TArray<FVector> M; for (int32 i = 0; i <= 12; i++) { const double a = (i / 12. - .5) * (k ? 2.3 : .9); M.Add(FVector(4.2, FMath::Sin(a) * 20, k ? -FMath::Cos(a) * 20 + 4 : -14)); } F.Pipe(M, 1.8f, [&](int32) { return Dk; }, false, 6); Smile[k] = Put(F, On(X, b + FVector(4, 0, 165))); Smile[k]->SetVisibility(k == 0); }
		if (!Man) { Man = GetWorld()->SpawnActor<ADkPerson>(); Man->Stand(6, 3, X.GetLocation(), X.Rotator().Yaw); if (ADkPeople* P = ADkPeople::Get(this)) P->Add(Man); FDkShape C; C.Box(FVector(34, 14, 108), FVector(1.5f, 12, 17), Wd, FRotator(-35, 0, 0).Quaternion()); C.Box(FVector(33, 14, 109.5f), FVector(1, 10, 15), Wh, FRotator(-35, 0, 0).Quaternion()); Put(C, X, 6000); }
	}
	{ // pat a human
		const FTransform X = At(TEXT("cubs")); FDkShape S; for (int32 i = -5; i < 5; i++) { const FColor c = i & 1 ? Wh : Lin(236, 124, 36); S.Quad(FVector(-90, i * 30, 268), FVector(-90, i * 30 + 30, 268), FVector(80, i * 30 + 30, 236), FVector(80, i * 30, 236), c, true); } for (int32 s = -1; s <= 1; s += 2) { S.Tube(FVector(74, s * 145, 0), FVector(74, s * 145, 238), 4, 4, Wh, 7); S.Tube(FVector(-86, s * 145, 0), FVector(-86, s * 145, 268), 4, 4, Wh, 7); } S.Box(FVector(-20, 0, 28), FVector(55, 135, 28), Wd); S.Box(FVector(36, 0, 28), FVector(2, 138, 30), Lin(236, 124, 36)); S.Box(FVector(84, 0, 222), FVector(3, 150, 24), Gn); Put(S, X); Solid(On(X, FVector(-20, 0, 28)), FVector(57, 137, 30)); Sign(TEXT("KLAP ET MENNESKE   1.000 kr."), On(X, FVector(88, 0, 222)), 25, FColor(255, 255, 240)); Sign(TEXT("B\u00f8rn under 100 kg gratis"), On(X, FVector(39, 0, 34)), 14, FColor(20, 20, 20));
	}
	{ // the container
		const FTransform X = At(TEXT("skunk")); FDkShape S; for (int32 i = -15; i < 15; i++) for (int32 s = -1; s <= 1; s += 2) S.Box(FVector(-150 + i * 10 + 5, s * (i & 1 ? 120 : 116), 130), FVector(5, 3, 125), Bl); S.Box(FVector(-150, 0, 256), FVector(152, 122, 4), Bl); S.Box(FVector(-150, 0, 8), FVector(152, 122, 8), Gy); S.Box(FVector(-301, 0, 130), FVector(3, 120, 125), Bl); for (int32 s = -1; s <= 1; s += 2) S.Box(FVector(0, s * 116, 130), FVector(4, 8, 126), Gy); S.Box(FVector(0, 57, 130), FVector(3, 56, 122), Bl); Put(S, X); for (int32 s = -1; s <= 1; s += 2) Solid(On(X, FVector(-150, s * 118, 130)), FVector(150, 6, 128)); Solid(On(X, FVector(0, 57, 130)), FVector(5, 58, 128)); Solid(On(X, FVector(-300, 0, 130)), FVector(5, 118, 128)); FDkShape D; D.Box(FVector(0, 56, 130), FVector(3, 55, 122), Bl); D.Tube(FVector(6, 98, 20), FVector(6, 98, 240), 2, 2, Gy, 6); Door = Put(D, On(X, FVector(0, -113, 0))); Sign(TEXT("SKUNK"), On(X, FVector(4, 57, 190)), 34, FColor(255, 235, 60)); Sign(TEXT("5,7 kg"), On(X, FVector(4, 57, 155)), 24, FColor(255, 255, 255)); Sign(TEXT("M\u00e5 ikke fodres"), On(X, FVector(4, 57, 128)), 13, FColor(255, 255, 255));
	}
	{ // the banana fund
		const FTransform X = At(TEXT("monkey")); FDkShape S; S.Box(FVector(0, 0, 38), FVector(30, 45, 38), Wd); S.Tube(FVector(14, 26, 76), FVector(14, 26, 98), 9, 9, Rd, 14, true); S.Box(FVector(14, 26, 98.5f), FVector(5, 1, .6f), Dk); for (int32 i = 0; i < 6; i++) { TArray<FVector> P; const double a0 = -.5 + i * .2; for (int32 k = 0; k <= 8; k++) { const double a = (k / 8. - .5) * 1.9; P.Add(FVector(-6 + FMath::Cos(a) * 12, -26 + i * 4.2 + a0, 79 + FMath::Sin(a) * 9 + 8)); } S.Pipe(P, 2.2f, [&](int32 k) { return k < 1 || k > 7 ? Dk : Ye; }, false, 7); } S.Box(FVector(-30, 0, 135), FVector(2, 55, 26), Ye); for (int32 s = -1; s <= 1; s += 2) S.Box(FVector(-32, s * 40, 60), FVector(2, 2, 60), Wd); Put(S, X); Solid(On(X, FVector(0, 0, 40)), FVector(32, 47, 42)); Sign(TEXT("BANANFONDEN"), On(X, FVector(-27, 0, 143)), 15, FColor(20, 20, 20)); Sign(TEXT("Tilladelse: s\u00f8ges"), On(X, FVector(-27, 0, 125)), 10, FColor(20, 20, 20));
	}
	{ // the management
		const FTransform X = At(TEXT("camel")); FDkShape S; S.Box(FVector(0, 0, 92), FVector(45, 120, 4), Lin(92, 54, 30)); for (int32 s = -1; s <= 1; s += 2) S.Box(FVector(0, s * 88, 44), FVector(40, 28, 44), Lin(82, 48, 28)); S.Box(FVector(43, 0, 50), FVector(2, 118, 38), Lin(92, 54, 30)); S.Box(FVector(10, -50, 97), FVector(15, 21, 1), Wh); S.Box(FVector(16, 0, 104), FVector(2, 34, 9), Ye); S.Tube(FVector(0, 62, 96), FVector(0, 62, 108), 6, 6, Wh, 12, true); for (int32 i = 0; i < 40; i++) { const double a = i * 2.4, r = 4 + i % 7 * 3.5; S.Tube(FVector(-10 + FMath::Cos(a) * r, 100 + FMath::Sin(a) * r * .5, 97), FVector(-10 + FMath::Cos(a + 1) * r * 1.3, 100 + FMath::Sin(a + 1) * r * .6, 100 + i % 5 * 3), .8f, .4f, Lin(206, 180, 96), 4); } Put(S, X); Solid(On(X, FVector(0, 0, 48)), FVector(46, 121, 50)); Sign(TEXT("DIREKT\u00d8R"), On(X, FVector(18.4f, 0, 104)), 13, FColor(20, 20, 20)); Sign(TEXT("Ingen kommentarer"), On(X, FVector(45.6f, 0, 55)), 17, FColor(255, 240, 200));
	}
	{ // the toilet that is on the run
		FDkShape S; const FColor G = Lin(206, 210, 204); S.Box(FVector(0, 0, 145), FVector(125, 82, 100), G); S.Box(FVector(0, 0, 248), FVector(132, 89, 5), Gy); S.Box(FVector(0, 0, 42), FVector(140, 60, 5), Dk); S.Tube(FVector(140, 0, 42), FVector(215, 0, 40), 4, 4, Dk, 6); for (int32 s = -1; s <= 1; s += 2) { S.Tube(FVector(0, s * 72, 30), FVector(0, s * 88, 30), 30, 30, Dk, 20, true); S.Tube(FVector(0, s * 88, 30), FVector(0, s * 89, 30), 14, 14, G, 14, true); } for (int32 k = -1; k <= 1; k += 2) { S.Box(FVector(k * 58, 83, 140), FVector(38, 2, 88), k < 0 ? Bl : Rd); S.Ball(FVector(k * 58 + 28, 86, 130), FVector(3), Dk); for (int32 h = -1; h <= 1; h += 2) S.Ball(FVector(k * 58 + h * 5, 85.5f, 192), FVector(6.5f, 1.2f, 6.5f), Dk, FQuat::Identity, 10); S.Ball(FVector(k * 58, 85.5f, 184), FVector(7.5f, 1.2f, 9), Dk, FQuat::Identity, 10); } Wagon = Put(S, FTransform(Walk[4])); for (int32 s = -1; s <= 1; s += 2) Sign(TEXT("WC   (ikke vores)"), FTransform(FRotator(0, s * 90, 0), FVector(0, s * 84.f + (s > 0 ? 2 : 0), 228)), 20, FColor(20, 20, 20), Wagon);
	}
	static const FColor Fc[5] = { Lin(230, 50, 60), Lin(250, 210, 40), Lin(50, 160, 230), Lin(80, 200, 90), Lin(220, 90, 200) }; for (int32 i = 0; i < 5; i++) { FDkShape S; FRandomStream R(i + 3); for (int32 k = 0; k < 90; k++) { const FVector p(R.FRandRange(-600, 600), R.FRandRange(-600, 600), R.FRandRange(0, 500)); const FQuat q(FRotator(R.FRandRange(-90, 90), R.FRandRange(0, 360), 0)); S.Quad(p + q.RotateVector(FVector(-3, -2, 0)), p + q.RotateVector(FVector(3, -2, 0)), p + q.RotateVector(FVector(3, 2, 0)), p + q.RotateVector(FVector(-3, 2, 0)), Fc[i], true); } Fleck[i] = Put(S, FTransform(Mid)); Fleck[i]->SetVisibility(false); Fleck[i]->SetCastShadow(false); }
	// who lives here
	int32 k = 0; for (int32 p = 0; p < Pens.Num(); p++) for (const FString& w : Pens[p].Who) { const int32 n = Pens[p].At.Num(), at = (k * 7 + 3) % n, b = Add(w, Pens[p].At[at], (k * 73) % 360); if (b >= 0) { Beasts[b].Pen = p; Beasts[b].From = at; Beasts[b].N = k; } k++; }
	const FTransform Xc = At(TEXT("cubs")), Xs = At(TEXT("skunk")), Xm = At(TEXT("monkey")), Xd = At(TEXT("camel")); Add(TEXT("cub"), Xc.TransformPosition(FVector(-25, -65, 0)), Xc.Rotator().Yaw, TEXT("cub")); Add(TEXT("cub"), Xc.TransformPosition(FVector(-25, 60, 0)), Xc.Rotator().Yaw, TEXT("cub")); Add(TEXT("skunk"), Xs.TransformPosition(FVector(-120, -55, 0)), Xs.Rotator().Yaw, TEXT("skunk")); Add(TEXT("monkey"), Xm.TransformPosition(FVector(-14, 2, 0)), Xm.Rotator().Yaw + 12, TEXT("monkey")); const int32 d = Add(TEXT("camel"), Xd.TransformPosition(FVector(-165, 0, 0)), Xd.Rotator().Yaw, TEXT("camel")); for (int32 i = 0; i < 4; i++) { const int32 b = Add(TEXT("coati"), Walk[4], 0, TEXT("coati")); if (b >= 0) Beasts[b].N = i; }
	if (d >= 0) { FBeast& B = Beasts[d]; B.Size = 1; FDkShape S; TArray<FVector> R; for (int32 i = 0; i < 20; i++) { const double a = i * PI / 10; R.Add(FVector(FMath::Cos(a) * 15, FMath::Sin(a) * 15, 0)); } S.Pipe(R, 2.6f, [&](int32) { return Rd; }, true, 7); S.Box(FVector(17, 0, -5), FVector(3, 5, 5), Rd); S.Box(FVector(19, 0, -30), FVector(1.2f, 7, 22), Rd); UStaticMeshComponent* C = Put(S, FTransform::Identity); C->AttachToComponent(B.C[1], FAttachmentTransformRules::KeepRelativeTransform); C->SetRelativeTransform(FTransform(FRotator(-42, 0, 0), FVector(34, 0, 32), FVector(1.25f))); }
	int32 tri = 0; for (UStaticMesh* M : Meshes) tri += M->GetNumTriangles(0); UE_LOG(LogTemp, Display, TEXT("DK zoo built: %d animals of %d kinds, %d meshes, %d triangles in them, %d parts"), Beasts.Num(), Kinds.Num(), Meshes.Num(), tri, Hold.Num());
}
void ADkZoo::Clear() { if (IsValid(Man)) { if (ADkPeople* P = ADkPeople::Get(this)) P->Remove(Man); Man->Destroy(); } Man = nullptr; for (auto& c : Hold) if (c) c->DestroyComponent(); Hold.Empty(); Meshes.Empty(); Beasts.Empty(); Kinds.Empty(); Raw.Empty(); Wagon = Door = nullptr; for (auto& f : Fleck) f = nullptr; Smile[0] = Smile[1] = nullptr; Trail.Empty(); Step = 0; bBuilt = false; Party = 0; SkunkT = -1; DoorA = 0; UE_LOG(LogTemp, Display, TEXT("DK zoo put away")); }
FTransform ADkZoo::WalkAt(float S) const { for (;;) for (int32 i = 0; i < Walk.Num(); i++) { const FVector a = Walk[i], b = Walk[(i + 1) % Walk.Num()]; const float l = (b - a).Size2D(); if (S < l) return FTransform(FRotator(0, (b - a).Rotation().Yaw, 0), FMath::Lerp(a, b, S / l)); S -= l; } }
// ------------------------------------------------------------------ the cases
FVector ADkZoo::Case(int32 I) const { static const TCHAR* N[] = { TEXT("cubs"), TEXT("skunk"), TEXT(""), TEXT("monkey"), TEXT("camel") }; if (I == 2) return WagonP; const FTransform X = Spot.FindRef(N[I]); return X.GetLocation() + X.GetRotation().GetForwardVector() * 110; }
int32 ADkZoo::Case(const FVector& P) const { if (!bBuilt || Party > 0) return -1; int32 b = -1; double m = 330; for (int32 i = 0; i < 5; i++) { const double d = FVector::Dist2D(P, Case(i)) - (i == 2 ? 90 : 0); if (d < m) { m = d; b = i; } } if (IsValid(Man) && FVector::Dist2D(P, Man->GetActorLocation()) < FMath::Min(m, 270.)) b = 5; return b; }
FString ADkZoo::Prompt(const FVector& P) const { static const TCHAR* T[] = { TEXT("E   Bliv klappet"), TEXT("E   \u00c5bn containeren"), TEXT("E   Stop toiletvognen"), TEXT("E   Giv 20 kr. til Bananfonden"), TEXT("E   Interview direkt\u00f8ren"), TEXT("E   Tal med kontrollanten") }; const int32 i = Case(P); return i < 0 ? FString() : FString(T[i]); }
FString ADkZoo::Status(const FVector& P) const { if (!bBuilt || FVector::Dist2D(P, Mid) > 19000) return FString(); if (Party > 0) return TEXT("Dyrene g\u00e5r med dig rundt"); const int32 n = Count(); return !bTold && !n ? FString(TEXT("Tal med kontrollanten ved indgangen")) : n < 5 ? FString::Printf(TEXT("Sager i zooen: %d af 5"), n) : FString(TEXT("Alle 5 sager er fundet. G\u00e5 til kontrollanten")); }
void ADkZoo::Say(const TCHAR* Kind, const TCHAR* Who) { for (TActorIterator<ADkGirl> G(GetWorld()); G; ++G) { G->Say(Kind, Who); break; } HushT = 7; }
bool ADkZoo::Use(ADkCharacter* C)
{
	auto* PC = Cast<ADkPlayerController>(GetWorld()->GetFirstPlayerController()); const int32 i = PC && C ? Case(C->GetActorLocation()) : -1; if (i < 0) return false; auto Panel = [&](TArray<FString> L) { Box = L; BoxT = 9; }; UE_LOG(LogTemp, Display, TEXT("DK zoo: case %d, %d found before"), i, Count());
	if (i == 5)
	{
		const int32 n = Count(); if (IsValid(Man)) { Man->LookAt = C->GetActorLocation(); Man->Say(TEXT("zoo_ctrl"), n >= 5 ? 2 : bTold ? 1 : 0); } bTold = true; if (n >= 5) { for (bool& f : Found) f = false; bTold = false; Party = 120; Trail.Empty(); if (Smile[0]) { Smile[0]->SetVisibility(false); Smile[1]->SetVisibility(true); } for (auto* f : Fleck) if (f) f->SetVisibility(true); Panel({ TEXT("KONTROLRAPPORT"), TEXT("Klapning: sker nu med samtykke"), TEXT("Skunk: vejet og sluppet fri"), TEXT("Toiletvogn: i brug"), TEXT("Bananfonden: spist"), TEXT("Ledelsen: tygger"), TEXT("Resultat: glad smiley") }); } return true;
	}
	Found[i] = true; static const TCHAR* K[] = { TEXT("zoo_cubs"), TEXT("zoo_skunk"), TEXT("zoo_coati"), TEXT("zoo_monkey"), TEXT("zoo_camel") }; Say(K[i], WhoIs[i]);
	if (i == 0) { for (FBeast& B : Beasts) if (B.Role == TEXT("cub")) B.Pat = 6; Panel({ TEXT("KVITTERING"), TEXT("Klap af 1 menneske: 1.000 kr."), TEXT("Tilladelse: glemt"), TEXT("Kunden var bl\u00f8d") }); }
	if (i == 1) { SkunkT = 0; Panel({ TEXT("FUND I CONTAINER"), TEXT("Skunk, 5,7 kg"), TEXT("Art: stinkdyr"), TEXT("Sigtet for: lugten") }); }
	if (i == 2) { WagonV = 0; Panel({ TEXT("HITTEGODS"), TEXT("1 toiletvogn, k\u00f8reklar"), TEXT("Ejer: ikke os"), TEXT("Optaget") }); }
	if (i == 3) { for (FBeast& B : Beasts) if (B.Role == TEXT("monkey")) B.Pat = 3; Panel({ TEXT("BANANFONDENS REGNSKAB"), TEXT("Indsamlet: 20 kr."), TEXT("Bananer: 20 kr."), TEXT("Til overs: skr\u00e6llen") }); }
	if (i == 4) Panel({ TEXT("PRESSEM\u00d8DE"), TEXT("Sp\u00f8rgsm\u00e5l: 1"), TEXT("Svar: 0"), TEXT("Tyggede p\u00e5 mikrofonen: ja") }); return true;
}
void ADkZoo::Tick(float Dt)
{
	Super::Tick(Dt); auto* PC = Cast<ADkPlayerController>(GetWorld()->GetFirstPlayerController()); ADkWorld* W = ADkWorld::Get(this); if (Mid.IsZero() || !Pens.Num() || !PC || !W || !PC->bStarted || !PC->GetPawn()) return; const FVector V = W->View, Me = PC->GetPawn()->GetActorLocation(); const double far = FVector::Dist2D(V, Mid);
	if (!bBuilt) { if (far > 60000 || !W->Ready(DkGeo::ToEN(Mid)) || !Load()) return; if (Step < Kinds.Num()) { MakeKind(Kinds[Step++]); return; } if (Step < Kinds.Num() + Pens.Num()) { Fence(Pens[Step++ - Kinds.Num()]); return; } Raw.Empty(); Things(); bBuilt = true; return; } if (far > 90000) { Clear(); return; }
	if (far > 45000) return; Dt = FMath::Min(Dt, .05f); const double t = GetWorld()->GetTimeSeconds(); const bool foot = Cast<ADkCharacter>(PC->GetPawn()) != nullptr;
	if (Party > 0)
	{ // everybody who is not behind a fence walks after the visitor
		if (Trail.IsEmpty() || FVector::Dist2D(Trail.Last(), Me) > 40) { Trail.Add(Me); if (Trail.Num() > 120) Trail.RemoveAt(0); } Party -= Dt; if (Party <= 0 || FVector::Dist2D(Me, Mid) > 24000) { Party = 0; for (auto* f : Fleck) if (f) f->SetVisibility(false); for (FBeast& B : Beasts) if (!B.Role.IsEmpty()) B.P = B.Goal; } for (int32 i = 0; i < 5; i++) if (Fleck[i]) { const float z = FMath::Frac(t * .16 + i * .2); Fleck[i]->SetWorldLocationAndRotation(Me + FVector(0, 0, 420 - z * 900), FRotator(0, t * 25 + i * 70, 0)); }
	}
	{ // the toilet: a stroll, or a run when somebody comes near
		const double d = foot ? FVector::Dist2D(Me, WagonP) : 1e9; const float want = Found[2] ? 0 : d < 1100 ? 250 : 85; WagonV = FMath::FInterpTo(WagonV, want, Dt, Found[2] ? 5 : 1.4f); WagonS += WagonV * Dt; const FTransform a = WalkAt(WagonS - 70), b = WalkAt(WagonS + 130); const FVector f = Ground(b.GetLocation()), r = Ground(a.GetLocation()); WagonP = (f + r) / 2; const FRotator q((f - r).Rotation().Pitch, (f - r).Rotation().Yaw, FMath::Sin(t * 9) * WagonV * .006f); if (Wagon) Wagon->SetWorldLocationAndRotation(WagonP + FVector(0, 0, 6), q); WagonYaw = q.Yaw;
	}
	if (SkunkT >= 0) { const float o = SkunkT; SkunkT += Dt; DoorA = FMath::FInterpTo(DoorA, SkunkT < 40 ? 118 : 0, Dt, 3); if (o < 4.2f && SkunkT >= 4.2f && PC->PlayerCameraManager && FVector::Dist2D(Me, Case(1)) < 1500) PC->PlayerCameraManager->StartCameraFade(.48f, 0, 6, FLinearColor(.16f, .30f, .02f)); if (o < 7.5f && SkunkT >= 7.5f) for (TActorIterator<ADkGirl> G(GetWorld()); G; ++G) { G->Say(TEXT("girl_zoo")); break; } if (SkunkT > 60) SkunkT = -1; if (Door) Door->SetWorldRotation(FRotator(0, Spot.FindRef(TEXT("skunk")).Rotator().Yaw - DoorA, 0)); }
	int32 line = 0; for (int32 i = 0; i < Beasts.Num(); i++)
	{
		FBeast& B = Beasts[i]; const FKind& K = Kinds[B.K]; const double d = FVector::Dist2D(V, B.P); const bool near = d < 9000;
		if (Party > 0 && !B.Role.IsEmpty()) { const int32 at = Trail.Num() - 5 - line * 3; line++; if (at >= 0) Move(B, Trail[at], FMath::Clamp((Trail[at] - B.P).Size2D() * .9, 0., 520.), Dt); else B.V = 0; B.NeckTo = 0; B.bGraze = false; }
		else if (B.Role == TEXT("coati")) { const FRotator q(0, WagonYaw, 0); const FVector p = WagonP + q.RotateVector(FVector(B.N < 2 ? 250 : -185, B.N % 2 ? 42 : -42, 0)); const FVector o = B.P; if (FVector::Dist2D(p, o) > 600) B.P = p; else { B.P = FMath::VInterpTo(o, p, Dt, 9); } B.V = WagonV; B.Yaw += FMath::FindDeltaAngleDegrees(B.Yaw, WagonYaw) * FMath::Min(1.f, Dt * 6); }
		else if (B.Role == TEXT("skunk")) { const FTransform X = Spot.FindRef(TEXT("skunk")); if (SkunkT > 1 && SkunkT < 40) Move(B, X.TransformPosition(FVector(150, -40, 0)), SkunkT < 3.6f ? 90 : 0, Dt); else if (SkunkT >= 40) Move(B, B.Goal, 60, Dt); else B.V = 0; if (SkunkT > 3.6f && SkunkT < 7) B.Yaw += FMath::FindDeltaAngleDegrees(B.Yaw, (B.P - Me).Rotation().Yaw) * FMath::Min(1.f, Dt * 5); }
		else if (!B.Role.IsEmpty()) B.V = 0;
		else
		{ // graze, look about, walk to another place
			const FPen& P = Pens[B.Pen]; if (B.To < 0) { B.V = FMath::FInterpTo(B.V, 0, Dt, 5); if ((B.T -= Dt) <= 0 && P.To[B.From].Num()) { B.To = P.To[B.From][FMath::RandRange(0, P.To[B.From].Num() - 1)]; B.bGraze = false; B.NeckTo = 0; } } else { Move(B, P.At[B.To], K.Speed * (K.Gait == TEXT("hop") ? 1.f : .9f), Dt); if (FVector::Dist2D(B.P, P.At[B.To]) < 60) { B.From = B.To; B.To = -1; B.T = FMath::FRandRange(5.f, 18.f); static const TSet<FString> Eat = { TEXT("goat"), TEXT("goat2"), TEXT("donkey"), TEXT("alpaca"), TEXT("alpaca2"), TEXT("camel"), TEXT("pig"), TEXT("emu"), TEXT("rhea") }; B.bGraze = Eat.Contains(K.Name) && FMath::FRand() < .65f; B.NeckTo = B.bGraze ? (K.Name == TEXT("pig") ? -22 : K.Name.StartsWith(TEXT("alpaca")) ? -118 : K.Gait == TEXT("bird") ? -130 : -72) : 0; } }
		}
		const float h = B.Role == TEXT("cub") && Party <= 0 ? 57 : B.Role == TEXT("monkey") && Party <= 0 ? 76 : 0; Pose(B, Dt, near); if (h > 0) B.C[0]->AddWorldOffset(FVector(0, 0, h)); // on the counter
	}
	BoxT -= Dt; HushT -= Dt; if (foot && HushT <= 0 && (Chatter -= Dt) <= 0)
	{ // somebody by the fence has something to say
		Chatter = FMath::FRandRange(14.f, 26.f); const FBeast* N = nullptr; double m = 1000; for (const FBeast& B : Beasts) if (B.Pen >= 0) { const double d = FVector::Dist2D(Me, B.P); if (d < m) { m = d; N = &B; } } if (N) { static const TMap<FString, TTuple<const TCHAR*, const TCHAR*>> S = { { TEXT("goat"), { TEXT("zoo_goat"), TEXT("Geden") } }, { TEXT("goat2"), { TEXT("zoo_goat"), TEXT("Geden") } }, { TEXT("donkey"), { TEXT("zoo_donkey"), TEXT("\u00c6slet") } }, { TEXT("tiger"), { TEXT("zoo_tiger"), TEXT("Tigeren") } }, { TEXT("kangaroo"), { TEXT("zoo_roo"), TEXT("K\u00e6nguruen") } }, { TEXT("alpaca"), { TEXT("zoo_alpaca"), TEXT("Alpakaen") } }, { TEXT("alpaca2"), { TEXT("zoo_alpaca"), TEXT("Alpakaen") } }, { TEXT("emu"), { TEXT("zoo_emu"), TEXT("Emuen") } }, { TEXT("pig"), { TEXT("zoo_pig"), TEXT("Grisen") } } }; if (const auto* q = S.Find(Kinds[N->K].Name)) Say(q->Get<0>(), q->Get<1>()); else Chatter = 3; } else Chatter = 2;
	}
}
void ADkZoo::Test(ADkPlayerController* PC, float Dt)
{ // goes to each case, uses it and takes a picture; then the pens; then the parade
	static int32 I = -1; static float T = 0; ADkCharacter* C = Cast<ADkCharacter>(PC->GetPawn()); if (!C) return; T += Dt; static double Sum = 0; static int32 Fr = 0; if (I >= 0 && T > .5f) { Sum += Dt; Fr++; } C->SetActorHiddenInGame(I > 0 && I < 7 + Pens.Num()); const float o = T - Dt; auto Now = [&](float x) { return o < x && T >= x; }; auto Go = [&](const FVector& p, const FVector& look, float pitch = -8) { C->SetActorLocation(Ground(p) + FVector(0, 0, 110), false, nullptr, ETeleportType::TeleportPhysics); PC->SetControlRotation(FRotator(pitch, (look - p).Rotation().Yaw, 0)); };
	if (I < 0) { if (!bBuilt || T < 10) { if (T > 70) { UE_LOG(LogTemp, Display, TEXT("DK zoo test: NOT built")); FPlatformMisc::RequestExit(false); } return; } I = 0; T = 0; return; }
	if (I == 0) { const FTransform X = Spot.FindRef(TEXT("gate")); if (Now(.1f)) Go(X.TransformPosition(FVector(900, 60, 0)), X.GetLocation(), 0); if (Now(2.5f)) PC->Shot(TEXT("z_0gate")); if (T > 3) { I = 1; T = 0; } return; }
	if (I >= 1 && I <= 6) { const int32 c = I == 1 ? 5 : I - 2; const FVector p = c == 5 ? Man->GetActorLocation() + Man->GetActorForwardVector() * 190 : Case(c) + (c == 2 ? FRotator(0, WagonYaw, 0).RotateVector(FVector(0, 300, 0)) : Spot.FindRef(c == 0 ? TEXT("cubs") : c == 1 ? TEXT("skunk") : c == 3 ? TEXT("monkey") : TEXT("camel")).GetRotation().RotateVector(FVector(110, 90, 0))); const FVector l = c == 5 ? Man->GetActorLocation() : c == 2 ? WagonP : Case(c) - Spot.FindRef(c == 0 ? TEXT("cubs") : c == 1 ? TEXT("skunk") : c == 3 ? TEXT("monkey") : TEXT("camel")).GetRotation().GetForwardVector() * 140; if (Now(.1f)) Go(p, l); if (Now(1)) { const bool ok = Use(C); UE_LOG(LogTemp, Display, TEXT("DK zoo test: case %d %s, found %d, prompt '%s'"), c, ok ? TEXT("ok") : TEXT("FAILED"), Count(), *Prompt(C->GetActorLocation())); } if (Now(c == 1 ? 4.0f : 2.4f)) PC->Shot(FString::Printf(TEXT("z_%d"), I)); if (T > (c == 1 ? 5.5f : 3)) { I++; T = 0; } return; }
	if (I < 7 + Pens.Num()) { const FPen& P = Pens[I - 7]; if (Now(.1f)) { const FBeast* N = nullptr; FVector m(0, 0, 0); for (const FVector& q : P.At) m += q / P.At.Num(); double b = 1e9; for (const FBeast& B : Beasts) if (B.Pen == I - 7 && FVector::Dist2D(B.P, m) < b) { b = FVector::Dist2D(B.P, m); N = &B; } if (N) { const float h = Kinds[N->K].Hip; Go(N->P + FVector(-90 - h * 1.5f, 60 + h * 1.6f, 0), N->P, -6); C->GetCharacterMovement()->DisableMovement(); } } if (Now(1.8f)) PC->Shot(FString::Printf(TEXT("z_p%d"), I - 7)); if (T > 2.2f) { I++; T = 0; C->GetCharacterMovement()->SetMovementMode(MOVE_Walking); } return; }
	if (I == 7 + Pens.Num()) { if (Now(.1f)) Go(Man->GetActorLocation() + Man->GetActorForwardVector() * 190, Man->GetActorLocation()); if (Now(1)) { Use(C); UE_LOG(LogTemp, Display, TEXT("DK zoo test: parade %s"), Party > 0 ? TEXT("starts") : TEXT("FAILED")); } if (Now(2)) PC->Shot(TEXT("z_7smiley")); if (T > 3) { const FVector to = WalkAt(4200).GetLocation(); C->AddMovementInput((to - C->GetActorLocation()).GetSafeNormal2D(), .5f); if (Now(13)) { PC->SetControlRotation(FRotator(-14, (C->GetActorLocation() - to).Rotation().Yaw, 0)); } } if (Now(14)) PC->Shot(TEXT("z_8parade")); if (T > 15) { int32 n = 0; for (const FBeast& B : Beasts) n += !B.Role.IsEmpty() && FVector::Dist2D(B.P, C->GetActorLocation()) < 2500; UE_LOG(LogTemp, Display, TEXT("DK zoo test done, %d animals in the parade within 25 m, %.0f fps"), n, Fr / Sum); FPlatformMisc::RequestExit(false); I = 99; } }
}
