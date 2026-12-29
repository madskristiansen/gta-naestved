#include "DkBirds.h"
#include "DkGame.h"
#include "DkGeo.h"
#include "DkMesh.h"
#include "DkPawns.h"
#include "DkCraft.h"
#include "DkWorld.h"
#include "Camera/CameraActor.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/AudioComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/FileHelper.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Sound/SoundWaveProcedural.h"

ADkBirds* ADkBirds::Get(const UObject* C) { for (TActorIterator<ADkBirds> I(C->GetWorld()); I; ++I) return *I; return nullptr; }
ADkBirds::ADkBirds() { PrimaryActorTick.bCanEverTick = true; SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root"))); }
int32 ADkBirds::KindOf(const TCHAR* N) const { return Kinds.IndexOfByPredicate([&](const FKind& k) { return k.Name == N; }); }
bool ADkBirds::Load()
{ // every part of every kind is one instanced mesh, so a hundred birds cost some fifty draw calls
	if (Loaded) return Loaded > 0; Loaded = -1; const FString D = DkGeo::DataDir() / TEXT("animals"); TArray<uint8> Raw; if (!FFileHelper::LoadFileToArray(Raw, *(D / TEXT("birds.bin")), FILEREAD_Silent) || Raw.Num() < 8 || FMemory::Memcmp(Raw.GetData(), "DKA1", 4)) { UE_LOG(LogTemp, Warning, TEXT("DK birds: no birds.bin")); return false; }
	const int32 n = *(const int32*)&Raw[4]; const FUTF8ToTCHAR S((const ANSICHAR*)&Raw[8], n); TArray<TSharedPtr<FJsonValue>> A; if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(FString(S.Length(), S.Get())), A)) return false; const int64 Off = 8 + n; ADkWorld* W = ADkWorld::Get(this);
	for (const auto& v : A)
	{
		const auto& J = v->AsObject(); FKind& K = Kinds.AddDefaulted_GetRef(); K.Name = J->GetStringField(TEXT("name")); K.Stand = J->GetNumberField(TEXT("stand")) * 100; K.Floats = J->GetNumberField(TEXT("floats")) * 100; TArray<FVector> Piv;
		for (const auto& pv : J->GetArrayField(TEXT("parts")))
		{
			const auto& O = pv->AsObject(); FPart& P = K.Parts.AddDefaulted_GetRef(); P.Name = *O->GetStringField(TEXT("name")); P.Parent = O->GetNumberField(TEXT("parent")); const auto& q = O->GetArrayField(TEXT("pivot")); Piv.Add(FVector(q[0]->AsNumber(), -q[1]->AsNumber(), q[2]->AsNumber()) * 100); P.At = P.Parent < 0 ? Piv.Last() : Piv.Last() - Piv[P.Parent];
			const int32 nv = O->GetNumberField(TEXT("nv")), ni = O->GetNumberField(TEXT("ni")); auto At = [&](const TCHAR* k) { return Raw.GetData() + Off + int64(O->GetNumberField(k)); }; const FVector3f* p = (const FVector3f*)At(TEXT("p")); const FVector3f* nn = (const FVector3f*)At(TEXT("n")); const uint8* c = At(TEXT("c")); const int32* ix = (const int32*)At(TEXT("i"));
			FDkMeshes M; FDkSection& Q = M.Add(EDkMat::Trim); for (int32 i = 0; i < nv; i++) Q.Vert(p[i], nn[i], FVector2f(p[i].X, p[i].Z), FColor(c[i * 4], c[i * 4 + 1], c[i * 4 + 2], 0), FVector3f(-nn[i].Y, nn[i].X, .01f).GetSafeNormal()); for (int32 i = 0; i + 2 < ni; i += 3) Q.Tri(ix[i], ix[i + 1], ix[i + 2]);
			UStaticMesh* Me = NewObject<UStaticMesh>(this, NAME_None, RF_Transient); Me->NeverStream = true; TArray<EDkMat> Sl = { EDkMat::Trim }; FStaticMaterial Mt(W->Mat(EDkMat::Trim), DkMatName(EDkMat::Trim)); Mt.UVChannelData = FMeshUVChannelInfo(1.f);
#if WITH_EDITORONLY_DATA
			Mt.ImportedMaterialSlotName = DkMatName(EDkMat::Trim);
#endif
			Me->GetStaticMaterials().Add(Mt); DkFillMesh(Me, { &M }, Sl); Hold.Add(Me); auto* C = NewObject<UInstancedStaticMeshComponent>(this); C->SetStaticMesh(Me); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetMobility(EComponentMobility::Movable); C->SetupAttachment(RootComponent); C->SetCastShadow(P.Name != TEXT("legs")); C->RegisterComponent(); Hold.Add(C); P.C = C;
		}
	}
	TArray<FString> F; IFileManager::Get().FindFiles(F, *(D / TEXT("*.wav")), true, false); for (const FString& f : F) { TArray<uint8> B; if (FFileHelper::LoadFileToArray(B, *(D / f)) && B.Num() > 48) { B.RemoveAt(0, 44); B.SetNum(B.Num() & ~1); Wav.Add(FPaths::GetBaseFilename(f), MoveTemp(B)); } }
	for (int32 i = 0; i < 4; i++) { auto* V = NewObject<UAudioComponent>(this); V->bAutoActivate = false; V->bOverrideAttenuation = true; V->AttenuationOverrides.bSpatialize = V->AttenuationOverrides.bAttenuate = true; V->AttenuationOverrides.AttenuationShapeExtents = FVector(400); V->AttenuationOverrides.FalloffDistance = 9000; V->SetupAttachment(RootComponent); V->RegisterComponent(); Voice.Add(V); }
	UE_LOG(LogTemp, Display, TEXT("DK birds: %d kinds, %d calls"), Kinds.Num(), Wav.Num()); Loaded = 1; return true;
}
void ADkBirds::Call(const TCHAR* N, const FVector& P, float Loud)
{
	TArray<FString> K; for (const auto& w : Wav) if (w.Key.StartsWith(N)) K.Add(w.Key); if (!K.Num() || Quiet > 0) return; const TArray<uint8>& B = Wav[K[FMath::RandRange(0, K.Num() - 1)]]; UAudioComponent* V = Voice[NextV++ % Voice.Num()]; if (V->IsPlaying()) V->Stop();
	auto* W = NewObject<USoundWaveProcedural>(this); W->SetSampleRate(32000); W->NumChannels = 1; W->Duration = INDEFINITELY_LOOPING_DURATION; W->SoundGroup = SOUNDGROUP_Default; W->bLooping = false; W->QueueAudio(B.GetData(), B.Num()); V->SetWorldLocation(P); V->SetSound(W); V->SetPitchMultiplier(FMath::FRandRange(.93f, 1.08f)); V->SetVolumeMultiplier(Loud * .55f); V->Play(); Quiet = .25f;
}
// ------------------------------------------------------------------ where they are
bool ADkBirds::Wet(const FVector2D& E, float R, double& Z) const { ADkWorld* W = ADkWorld::Get(this); double g, q; if (!W->Water(E, Z) || !W->Ground(E, g) || Z - g < .35) return false; for (int32 i = 0; i < 4 && R > 0; i++) if (!W->Water(E + FVector2D(i == 0 ? R : i == 1 ? -R : 0, i == 2 ? R : i == 3 ? -R : 0), q)) return false; return true; }
bool ADkBirds::Perch(const FVector& From, float Min, float Max, FVector& P, bool& bRoof) const
{ // a roof or a piece of ground that is no road
	ADkWorld* W = ADkWorld::Get(this); for (int32 i = 0; i < 6; i++)
	{
		const float a = FMath::FRand() * UE_TWO_PI, r = FMath::FRandRange(Min, Max); const FVector2D E = DkGeo::ToEN(From) + FVector2D(FMath::Cos(a), FMath::Sin(a)) * r; double g, wl; if (!W->Ready(E) || !W->Ground(E, g) || W->Water(E, wl)) continue; FHitResult H; const FVector q = DkGeo::ToWorld(E.X, E.Y, g);
		if (!GetWorld()->LineTraceSingleByObjectType(H, q + FVector(0, 0, 4000), q - FVector(0, 0, 100), FCollisionObjectQueryParams(ECC_WorldStatic)) || H.ImpactNormal.Z < .62f) continue; bRoof = H.ImpactPoint.Z > q.Z + 220; if (!bRoof && (H.ImpactNormal.Z < .9f || W->Nav.Nearest(E, FVector2D::ZeroVector, 6, true, false) >= 0)) continue; P = H.ImpactPoint; return true;
	}
	return false;
}
void ADkBirds::Add(int32 K, FFlock& F, const FVector& P, EDo Do)
{
	if (K < 0 || Birds.Num() > 90) return; FBird& B = Birds.AddDefaulted_GetRef(); B.K = K; B.Flock = F.Id; B.P = B.Goal = P; B.Do = Do; B.Yaw = FMath::FRand() * 360; B.Size = FMath::FRandRange(.94f, 1.06f); B.Seed = FMath::FRand() * 100; B.T = FMath::FRandRange(.5f, 6.f); B.Beat = FMath::FRand(); B.Flap = Do == Air ? 1 : 0; B.Z = P.Z;
}
void ADkBirds::Fill(const FVector& View)
{
	ADkWorld* W = ADkWorld::Get(this); double e, a; DkGeo::Sun(55.2, 11.76, W->Date + FTimespan::FromHours(W->Hour - W->UtcOff), e, a); bDay = e > -4; int32 n[4] = {}; for (const FFlock& F : Flocks) n[F.Kind]++;
	Flocks.RemoveAll([&](const FFlock& F) { for (const FBird& B : Birds) if (B.Flock == F.Id) return false; return true; }); const FVector2D C = DkGeo::ToEN(View); const float Near = bFirst ? 18 : 60; double g = 0; W->Ground(C, g); if (View.Z / 100 - g > 160) return; /* high up in a plane nobody sees a sparrow */
	auto Flock = [&](uint8 Kind, const FVector& M) -> FFlock& { FFlock& F = Flocks.AddDefaulted_GetRef(); F.Id = NextId++; F.Kind = Kind; F.Mid = M; F.Call = FMath::FRandRange(1.f, 9.f); return F; };
	if (n[0] < 6) for (int32 i = 0; i < 10; i++)
	{
		const float t = FMath::FRand() * UE_TWO_PI, r = FMath::FRandRange(Near, 190.f); const FVector2D E = C + FVector2D(FMath::Cos(t), FMath::Sin(t)) * r; double z; if (!Wet(E, 4, z)) continue; const FVector M = DkGeo::ToWorld(E.X, E.Y, z); bool close = false; for (const FFlock& F : Flocks) if (F.Kind == 0 && FVector::Dist2D(F.Mid, M) < 2600) close = true; if (close) continue;
		FFlock& F = Flock(0, M); const bool swans = FMath::FRand() < .38f; const int32 N = swans ? 2 : FMath::RandRange(3, 8); for (int32 k = 0; k < N; k++) { const FVector2D q = E + FVector2D(FMath::FRandRange(-3.f, 3.f), FMath::FRandRange(-3.f, 3.f)); double zq; if (Wet(q, 0, zq)) Add(KindOf(swans ? TEXT("swan") : k % 2 ? TEXT("hen") : TEXT("drake")), F, DkGeo::ToWorld(q.X, q.Y, zq), Swim); } break;
	}
	if (!bDay) return;
	if (n[1] < 2) for (const FFlock& Q : TArray<FFlock>(Flocks)) if (Q.Kind == 0 && FMath::FRand() < .5f) { const FVector M = Q.Mid + FVector(FMath::FRandRange(-3000.f, 3000.f), FMath::FRandRange(-3000.f, 3000.f), 0); FFlock& F = Flock(1, M); for (int32 k = FMath::RandRange(3, 6); k--;) { Add(KindOf(TEXT("gull")), F, M + FVector(FMath::FRandRange(-2500.f, 2500.f), FMath::FRandRange(-2500.f, 2500.f), FMath::FRandRange(900.f, 2600.f)), Air); if (Birds.Num()) Birds.Last().Off = FVector(FMath::FRandRange(1200.f, 3500.f), FMath::FRandRange(900.f, 2800.f), FMath::RandBool() ? 1 : -1); } break; }
	if (n[2] < 5) { FVector P; bool roof; if (Perch(View, bFirst ? 12 : 35, 130, P, roof))
	{
		const FVector2D E = DkGeo::ToEN(P); const bool town = W->Nav.Nearest(E, FVector2D::ZeroVector, 45, true, true) >= 0; const float r = FMath::FRand(); const TCHAR* K = roof ? (r < .45f ? TEXT("pigeon") : r < .75f ? TEXT("crow") : TEXT("gull")) : town ? (r < .4f ? TEXT("sparrow") : r < .75f ? TEXT("pigeon") : TEXT("crow")) : r < .7f ? TEXT("crow") : TEXT("sparrow"); const bool tiny = K[0] == 's'; FFlock& F = Flock(2, P);
		const int32 N = roof ? FMath::RandRange(1, 4) : tiny ? FMath::RandRange(4, 9) : FMath::RandRange(2, 7); for (int32 k = 0; k < N; k++) { const float s = tiny ? 130 : 240; const FVector q = P + FVector(FMath::FRandRange(-s, s), FMath::FRandRange(-s, s), 0); FHitResult H; if (GetWorld()->LineTraceSingleByObjectType(H, q + FVector(0, 0, 250), q - FVector(0, 0, 250), FCollisionObjectQueryParams(ECC_WorldStatic)) && !H.bStartPenetrating && H.ImpactNormal.Z > .6f) Add(KindOf(K), F, H.ImpactPoint, Land); }
	} }
	if (Pass <= 0 && !n[3])
	{ // geese on their way, in a wedge right over the viewer
		Pass = FMath::FRandRange(100.f, 240.f); const float y = FMath::FRand() * 360; const FVector d = FRotator(0, y, 0).Vector(), s(-d.Y, d.X, 0), M = FVector(View.X, View.Y, g * 100 + FMath::FRandRange(4500.f, 7500.f)) - d * 34000 + s * FMath::FRandRange(-3000.f, 3000.f); FFlock& F = Flock(3, M); F.Call = 4; const int32 N = FMath::RandRange(7, 15); for (int32 k = 0; k < N; k++) { const int32 row = (k + 1) / 2; Add(KindOf(TEXT("goose")), F, M - d * row * 190 + s * row * 165 * (k % 2 ? 1 : -1) + FVector(0, 0, FMath::FRandRange(-30.f, 30.f)), Air); FBird& B = Birds.Last(); B.Yaw = y; B.V = 1650; B.Goal = B.P + d * 90000; }
	}
	bFirst = false;
}
// ------------------------------------------------------------------ what they do
void ADkBirds::Scare(FBird& B, const FVector& From, bool bLoud)
{
	const FVector d = (B.P - From).GetSafeNormal2D(); const bool swan = Kinds[B.K].Name == TEXT("swan"); if (swan) { B.Goal = B.P + d * 1500; B.V = 160; B.T = 5; return; } if (B.Do == Air) return; const bool water = B.Do == Swim; B.Do = Air; B.bLand = false; B.Dip = B.DipTo = 0; Fled++; B.T = FMath::FRandRange(4.f, 9.f); B.bWater = water; B.Yaw = d.Rotation().Yaw + FMath::FRandRange(-50.f, 50.f); B.V = 250; B.Goal = B.P + FRotator(0, B.Yaw, 0).Vector() * FMath::FRandRange(5000.f, 9000.f) + FVector(0, 0, FMath::FRandRange(900.f, 2200.f));
	if (bLoud) Call(TEXT("wings"), B.P, .9f);
}
void ADkBirds::Move(FBird& B, FFlock& F, float Dt)
{
	const FKind& K = Kinds[B.K]; ADkWorld* W = ADkWorld::Get(this); B.T -= Dt; const double t = GetWorld()->GetTimeSeconds() + B.Seed; const bool swan = K.Name == TEXT("swan"), tiny = K.Name == TEXT("sparrow");
	if (B.Do == Swim)
	{
		if (B.T <= 0)
		{
			B.T = FMath::FRandRange(3.f, 11.f); B.DipTo = 0; double z; const float r = FMath::FRand(); if (!bDay) B.Goal = B.P; else if (r < .3f) { B.DipTo = 1; B.T = FMath::FRandRange(2.f, 4.5f); B.Goal = B.P; } else if (r < .85f) for (int32 i = 0; i < 4; i++) { const FVector q = F.Mid + FVector(FMath::FRandRange(-700.f, 700.f), FMath::FRandRange(-700.f, 700.f), 0); if (Wet(DkGeo::ToEN(q), 1.5f, z)) { B.Goal = q; break; } }
		}
		const FVector d = B.Goal - B.P; const float far = d.Size2D(), want = far < 40 ? 0 : FMath::Clamp(far * .5f, 15.f, B.V > 90 ? 160.f : swan ? 48.f : 40.f); B.V = FMath::FInterpTo(B.V, want, Dt, 1.2f); if (far > 40) B.Yaw += FMath::Clamp(FMath::FindDeltaAngleDegrees(B.Yaw, float(d.Rotation().Yaw)) * 1.6f, -70.f, 70.f) * Dt; const FVector q = B.P + FRotator(0, B.Yaw, 0).Vector() * B.V * Dt;
		if (FMath::Fmod(t, .5) < Dt || B.V > 90) { double z; if (Wet(DkGeo::ToEN(q + (q - B.P).GetSafeNormal() * 60), 0, z)) B.Z = z * 100; else { B.Goal = B.P - FRotator(0, B.Yaw, 0).Vector() * 300; B.V = 0; } } if (B.V > .5f) B.P = q; B.P.Z = B.Z + 1.2f * FMath::Sin(t * 1.7); B.Dip = FMath::FInterpTo(B.Dip, B.DipTo, Dt, 2.2f); B.Pitch = swan ? B.Dip * -6 : B.Dip * -78 + 2 * FMath::Sin(t * 1.3); B.Roll = 2 * FMath::Sin(t * 1.1); B.Flap = FMath::FInterpTo(B.Flap, 0, Dt, 6); return;
	}
	if (B.Do == Land)
	{ // hop or walk a little, peck, look about
		if (B.T <= 0) { B.T = FMath::FRandRange(.8f, 4.f); const float r = FMath::FRand(); B.DipTo = r < .45f && K.Name != TEXT("gull") ? 1 : 0; if (r > .6f) { const FVector q = B.P + FRotator(0, B.Yaw + FMath::FRandRange(-90.f, 90.f), 0).Vector() * FMath::FRandRange(30.f, 160.f); FHitResult H; if (GetWorld()->LineTraceSingleByObjectType(H, q + FVector(0, 0, 60), q - FVector(0, 0, 60), FCollisionObjectQueryParams(ECC_WorldStatic)) && !H.bStartPenetrating && H.ImpactNormal.Z > .7f && FVector::Dist2D(q, F.Mid) < 700) B.Goal = H.ImpactPoint; } }
		const FVector d = B.Goal - B.P; const float far = d.Size2D(); B.V = far > 6 ? (tiny ? 60 : 35) : 0; if (far > 6) { B.Yaw += FMath::Clamp(FMath::FindDeltaAngleDegrees(B.Yaw, float(d.Rotation().Yaw)) * 6, -300.f, 300.f) * Dt; B.P += d * FMath::Min(1.f, B.V * Dt / far); } B.Dip = FMath::FInterpTo(B.Dip, far > 6 ? 0 : B.DipTo, Dt, 7); B.Pitch = -B.Dip * 38 - (B.DipTo > 0 && B.Dip > .8f ? 9 * FMath::Max(0.f, float(FMath::Sin(t * 13))) : 0); B.Roll = 0; B.Flap = FMath::FInterpTo(B.Flap, 0, Dt, 9); return;
	}
	const bool gull = F.Kind == 1, geese = F.Kind == 3; float cruise = geese ? 1650 : gull ? 850 : tiny ? 900 : 1250; FVector To = B.Goal;
	if (gull) { const double a = t * .22 * B.Off.Z * 1500 / FMath::Max(900., B.Off.X); To = F.Mid + FVector(FMath::Cos(a + B.Off.Z * .5) * B.Off.X, FMath::Sin(a + B.Off.Z * .5) * B.Off.X, B.Off.Y + 250 * FMath::Sin(t * .31)); }
	else if (!geese && !B.bLand && B.T <= 0)
	{ // somewhere to come down again
		B.T = 3; if (B.bWater) { const FVector2D E = DkGeo::ToEN(B.P) + FVector2D(FMath::FRandRange(-70.f, 70.f), FMath::FRandRange(-70.f, 70.f)); double z; if (Wet(E, 3, z)) { B.Goal = DkGeo::ToWorld(E.X, E.Y, z); B.bLand = true; F.Mid = B.Goal; } } else { FVector P; bool roof; if (Perch(B.P, 15, 70, P, roof)) { B.Goal = P; B.bLand = true; F.Mid = P; } }
		if (!B.bLand) B.Goal = B.P + FRotator(0, B.Yaw + FMath::FRandRange(-60.f, 60.f), 0).Vector() * 5000;
	}
	if (B.bLand) { const float far = FVector::Dist2D(B.Goal, B.P); To.Z = B.Goal.Z + FMath::Min(2200.f, FMath::Max(0.f, far - 60) * .42f); cruise = FMath::Clamp(far * .9f, 130.f, cruise); if (FVector::Dist(B.P, B.Goal) < 45) { B.P = B.Goal; B.Z = B.P.Z; B.Do = B.bWater ? Swim : Land; B.bLand = false; B.T = 2; B.V = 0; return; } }
	const FVector d = To - B.P; const float turn = FMath::FindDeltaAngleDegrees(B.Yaw, float(d.Rotation().Yaw)), rate = FMath::Clamp(turn * 1.8f, -1.f * (B.bLand ? 220 : 75), B.bLand ? 220.f : 75.f); B.Yaw += rate * Dt; B.V = FMath::FInterpTo(B.V, cruise, Dt, 1.3f); const float vz = FMath::Clamp(float(d.Z) * .8f, -500.f, 420.f); B.P += FRotator(0, B.Yaw, 0).Vector() * B.V * Dt + FVector(0, 0, vz * Dt);
	double g; if (W->Ground(DkGeo::ToEN(B.P), g) && B.P.Z < g * 100 + 5) B.P.Z = g * 100 + 5; B.Pitch = FMath::FInterpTo(B.Pitch, FMath::Clamp(vz * .04f, -18.f, 16.f) + (B.bLand && cruise < 400 ? 22 : 0), Dt, 4); B.Roll = FMath::FInterpTo(B.Roll, rate * .5f, Dt, 3); const float glide = gull ? FMath::SmoothStep(-.2f, .5f, float(FMath::Sin(t * .7))) : 0; B.Flap = FMath::FInterpTo(B.Flap, vz > 120 ? 1 : 1 - .85f * glide, Dt, 4);
	const float hz = geese ? 3.6f : gull ? 2.6f : tiny ? 11 : K.Name == TEXT("crow") ? 3.4f : 6; B.Beat = FMath::Frac(B.Beat + hz * Dt * (vz > 150 ? 1.25f : 1));
}
void ADkBirds::Draw()
{
	static const FName Bd("body"), Nk("neck"), Hd("head"), Lg("legs"), Wl("wl"), Wr("wr"), Wl2("wl2"), Wr2("wr2"); const double now = GetWorld()->GetTimeSeconds();
	for (int32 k = 0; k < Kinds.Num(); k++)
	{
		FKind& K = Kinds[k]; TArray<const FBird*> L; for (const FBird& B : Birds) if (B.K == k) L.Add(&B); if (!L.Num() && !K.N) continue; TArray<TArray<FTransform>> X; X.SetNum(K.Parts.Num()); const bool swan = K.Name == TEXT("swan");
		for (const FBird* b : L)
		{
			const FBird& B = *b; TArray<FTransform, TInlineAllocator<10>> G; const double t = now + B.Seed; const bool air = B.Do == Air; const float lift = air ? 0 : B.Do == Swim ? K.Floats * (1 - .6f * B.Dip * !swan) : K.Stand, s = FMath::Sin(B.Beat * UE_TWO_PI), s2 = FMath::Sin(B.Beat * UE_TWO_PI - .9f), up = air ? B.Flap * s * 34 + 7 : 0, up2 = air ? B.Flap * s2 * 30 - 5 : 0; const float look = 24 * FMath::Sin(t * .6) * FMath::Sin(t * .37), out = air ? 1.f : 0.f, sleep = !bDay && B.Do == Swim ? 1.f : 0.f;
			for (int32 i = 0; i < K.Parts.Num(); i++)
			{
				const FPart& P = K.Parts[i]; FQuat R = FQuat::Identity; float sc = 1; const bool wing = P.Name == Wl || P.Name == Wr || P.Name == Wl2 || P.Name == Wr2;
				if (P.Name == Bd) { G.Add(FTransform(FRotator(B.Pitch, B.Yaw, B.Roll), B.P + FVector(0, 0, lift * B.Size - up * .12f * out), FVector(B.Size))); X[i].Add(G.Last()); continue; }
				if (P.Name == Nk) R = FRotator(out * (swan || K.Name == TEXT("goose") ? -62 : -26) - (swan ? B.Dip * 105 : 0) - sleep * 25, look * .4f + sleep * 150, 0).Quaternion(); else if (P.Name == Hd) R = FRotator(out * (swan || K.Name == TEXT("goose") ? 58 : 22) + (swan ? B.Dip * 25 : 0) + (B.Do == Land && B.V > 0 ? 5 * FMath::Sin(t * 16) : 0), look * .7f, 0).Quaternion();
				else if (P.Name == Lg) sc = B.Do == Land || B.bLand && B.V < 400 ? 1 : .001f; else if (wing) { const float side = P.Name == Wr || P.Name == Wr2 ? 1.f : -1.f; const bool tip = P.Name == Wl2 || P.Name == Wr2; R = FQuat(FVector::XAxisVector, FMath::DegreesToRadians(side * (tip ? up2 : up))); if (!tip && B.Flap < .02f && !air) sc = .001f; }
				G.Add(FTransform(R, P.At, FVector(sc)) * G[P.Parent]); X[i].Add(G.Last());
			}
		}
		for (int32 i = 0; i < K.Parts.Num(); i++) { auto* C = K.Parts[i].C; if (K.N != L.Num()) { C->ClearInstances(); C->AddInstances(X[i], false, true); } else C->BatchUpdateInstancesTransforms(0, X[i], true, true, false); } K.N = L.Num();
	}
}
void ADkBirds::Tick(float Dt)
{
	Super::Tick(Dt); auto* PC = Cast<ADkPlayerController>(GetWorld()->GetFirstPlayerController()); if (!PC || !PC->bStarted || !PC->GetPawn() || !Load()) return; Dt = FMath::Min(Dt, .1f); FVector View; FRotator VR; PC->GetPlayerViewPoint(View, VR); Pass -= Dt; Quiet -= Dt; if ((Look -= Dt) <= 0) { Look = bFirst ? .05f : .4f; if (ADkWorld::Get(this)->Ready(DkGeo::ToEN(View))) { if (bFirst) for (int32 i = 0; i < 10; i++) { bFirst = true; Fill(View); } else Fill(View); } }
	const APawn* Pw = PC->GetPawn(); const FVector P = Pw->GetActorLocation(); const float v = Pw->GetVelocity().Size(); const bool foot = Pw->IsA<ADkCharacter>(); const float R = foot ? (v > 300 ? 750 : v > 40 ? 330 : 120) : v < 60 ? 260 : 550 + v * .55f;
	for (FFlock& F : Flocks)
	{
		FBird* One = nullptr; bool up = false; for (FBird& B : Birds) if (B.Flock == F.Id) { One = &B; const float r = B.Do == Swim && foot ? R * .75f : R; if (B.Do != Air && FVector::DistSquared(B.P, P) < r * r) { up = true; Scare(B, P, true); } }
		if (up && F.Kind != 1) for (FBird& B : Birds) if (B.Flock == F.Id && B.Do != Air && FMath::FRand() < .8f) Scare(B, P, false); if (!One) continue;
		if (F.Kind == 0 && foot && v < 60 && bDay && !up) { const float d = FVector::Dist2D(F.Mid, P); if (d < 2200 && d > 500) for (FBird& B : Birds) if (B.Flock == F.Id && B.Do == Swim && B.T < .1f) { double z; const FVector q = P + (B.P - P).GetSafeNormal2D() * FMath::FRandRange(260.f, 520.f); if (Wet(DkGeo::ToEN(q), 0, z)) { B.Goal = q; B.T = 6; } } } // somebody who stands still by the water may have bread
		if ((F.Call -= Dt) < 0)
		{
			const FString& N = Kinds[One->K].Name; F.Call = N == TEXT("goose") ? FMath::FRandRange(1.5f, 3.f) : N == TEXT("sparrow") ? FMath::FRandRange(3.f, 9.f) : FMath::FRandRange(8.f, 26.f); if (FVector::Dist(One->P, View) < 9500 && (bDay || FMath::FRand() < .1f)) { if (N == TEXT("swan")) { if (FVector::Dist2D(One->P, P) < 1100) Call(FVector::Dist2D(One->P, P) < 600 ? TEXT("swan_0") : TEXT("swan_1"), One->P); } else Call(*N, One->P, N == TEXT("goose") ? 1.5f : N == TEXT("sparrow") ? .5f : 1); }
		}
	}
	for (FBird& B : Birds) if (FFlock* F = Flocks.FindByPredicate([&](const FFlock& q) { return q.Id == B.Flock; })) Move(B, *F, Dt);
	Birds.RemoveAll([&](const FBird& B) { const double d = FVector::Dist2D(B.P, View); const FFlock* F = Flocks.FindByPredicate([&](const FFlock& q) { return q.Id == B.Flock; }); return !F || d > (F->Kind == 3 ? 45000 : F->Kind == 2 ? 19000 : 28000) || !bDay && F->Kind != 0 && d > 6000; }); Draw();
}
void ADkBirds::Test(ADkPlayerController* PC, float Dt)
{ // -DkBirds: looks at each sort from close by, then walks into them
	static float T = 0; static int32 I = 0; const float o = T; T += Dt; auto Now = [&](float x) { return o < x && T >= x; }; static double Sum = 0; static int32 Fr = 0; if (T > 12) { Sum += Dt; Fr++; } static AActor* Cam = nullptr; if (T < 12) return; static const TCHAR* N[] = { TEXT("swan"), TEXT("drake"), TEXT("gull"), TEXT("crow"), TEXT("pigeon"), TEXT("sparrow"), TEXT("goose") };
	const float s = 12 + I * 3; if (I < 7) { if (I == 6 && Now(s)) { Pass = 0; Look = 0; } const FBird* Q = nullptr; double b = 1e12; for (const FBird& B : Birds) if (B.K == KindOf(N[I]) && FVector::Dist(B.P, PC->PlayerCameraManager->GetCameraLocation()) < b) { b = FVector::Dist(B.P, PC->PlayerCameraManager->GetCameraLocation()); Q = &B; } if (!Cam) { Cam = GetWorld()->SpawnActor<ACameraActor>(); PC->SetViewTarget(Cam); } if (Q) { const float d = I == 6 ? 900 : I == 0 ? 330 : I == 5 ? 75 : I == 2 ? 260 : 170; const FVector at = Q->P + FRotator(0, Q->Yaw + 55, 0).Vector() * d + FVector(0, 0, I == 6 ? -500 : d * .28f); Cam->SetActorLocationAndRotation(at, (Q->P + FVector(0, 0, I == 0 ? 28 : 6) - at).Rotation()); } if (Now(s + 1.5f)) { UE_LOG(LogTemp, Display, TEXT("DK birds: %s %s"), N[I], Q ? TEXT("seen") : TEXT("NOT THERE")); if (Q) PC->Shot(FString::Printf(TEXT("d_%d"), I)); } if (T > s + 2.6f) { I++; } return; }
	if (I == 7) { I = 8; PC->SetViewTarget(PC->GetPawn()); const FBird* Q = nullptr; for (const FBird& B : Birds) { double g; if (B.Do == Land && ADkWorld::Get(this)->Ground(DkGeo::ToEN(B.P), g) && B.P.Z < g * 100 + 60) Q = &B; } UE_LOG(LogTemp, Display, TEXT("DK birds: walks into %s"), Q ? *Kinds[Q->K].Name : TEXT("nobody")); Fled = 0; T = 100; if (Q) { PC->GetPawn()->SetActorLocation(Q->P + FVector(-450, 0, 110), false, nullptr, ETeleportType::TeleportPhysics); PC->SetControlRotation(FRotator(-8, 0, 0)); } return; } if (T > 100 && T < 103) if (auto* C = Cast<ACharacter>(PC->GetPawn())) { C->GetCharacterMovement()->MaxWalkSpeed = 300; C->AddMovementInput(FVector(1, 0, 0), 1); }
	if (Now(101.6f)) PC->Shot(TEXT("d_7")); if (Now(104)) { int32 n[3] = {}; for (const FBird& B : Birds) n[B.Do]++; UE_LOG(LogTemp, Display, TEXT("DK birds: %d flew up; %d on water, %d on land, %d in the air, %d flocks, %.0f fps"), Fled, n[0], n[1], n[2], Flocks.Num(), Fr / Sum); FPlatformMisc::RequestExit(false); }
}
