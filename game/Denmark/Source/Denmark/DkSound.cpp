#include "DkSound.h"
#include "DkPawns.h"
#include "Components/AudioComponent.h"
#include "GameFramework/PlayerController.h"
#include "Misc/FileHelper.h"
#include "Sound/SoundWave.h"

void FDkBand::Set(float Hz, float Q, float Rate) { const float w = 2 * PI * FMath::Min(Hz, Rate * .45f) / Rate, a = FMath::Sin(w) / (2 * Q), n = 1 / (1 + a); b0 = a * n; a1 = -2 * FMath::Cos(w) * n; a2 = (1 - a) * n; }
void FDkEngineVoice::Start(float InRate, float InPitch) { Rate = InRate; Pitch = InPitch; Rnd = uint32(InPitch * 77777) | 1; const float A[4] = { 1.f, .86f, .95f, .80f }; for (int32 i = 0; i < 4; i++) Amp[i] = A[i]; const float F[7][2] = { { 72, 1.1f }, { 138, 1.6f }, { 265, 2.2f }, { 520, 2.f }, { 1750, 1.4f }, { 3100, 1.6f }, { 1050, 7.f } }; for (int32 i = 0; i < 7; i++) B[i].Set(F[i][0] * (i < 6 ? InPitch : 1), F[i][1], InRate); }
float FDkEngineVoice::Next(float Rpm, float Load, float Kmh, float Skid, bool bIn)
{
	const float s = 6.f / Rate; R += (Rpm - R) * s * 2; L += (Load - L) * s * 1.5f; K += (Kmh - K) * s; S += (Skid - S) * s * 3; const float n = Noise(); float o = 0;
	if (R > 120)
	{ // two turns of the crank hold four firing strokes, none quite like the other
		Ph += R / 120 / Rate; if (Ph >= 1) Ph -= 1; const int32 c = int32(Ph * 4) & 3; if (c != Cyl) { Cyl = c; const float h = Amp[c] * (1 + .10f * n); Env = h; Clat = h * (.45f + .55f * L) * FMath::Clamp(1.6f - R / 3200, .35f, 1.2f); }
		const float f = R / 30, d = FMath::Exp(-f * 3.4f / Rate), dc = FMath::Exp(-420.f / Rate); Env *= d; Clat *= dc; const float push = Env * (.42f + .58f * L), p = push - .28f * (.42f + .58f * L) + n * push * .10f; const float hi = FMath::Clamp((R - 1200) / 2600, 0.f, 1.f);
		o = 1.9f * B[0].Run(p) + 1.7f * B[1].Run(p) + (1.2f + .7f * hi) * B[2].Run(p) + (.55f + .9f * hi) * B[3].Run(p) + .34f * B[4].Run(n * Clat) + .20f * B[5].Run(n * Clat); Whis += (2600 + R * 1.35f) / Rate; Whis -= int32(Whis); o += FMath::Sin(Whis * 2 * PI) * .0035f * L * hi; o = FMath::Tanh(o * 1.25f) * .62f;
	}
	Road += (n - Road) * .045f; Rum += (Road - Rum) * .05f; const float v = FMath::Clamp(K / 130, 0.f, 1.5f); Wind += (n - Wind) * (.02f + .05f * v); o += (Road - Rum) * .55f * FMath::Min(1.f, v * 1.5f) + Wind * .55f * v * v; if (S > .02f) { Sq += (780 + 160 * S + 40 * Road * 8) / Rate; Sq -= int32(Sq); o += S * (.10f * FMath::Sin(Sq * 2 * PI) + .05f * FMath::Sin(Sq * 4 * PI) + .9f * B[6].Run(n)) * .55f; }
	if (bIn) { Low += (o - Low) * .085f; Low2 += (Low - Low2) * .3f; o = Low2 * 1.15f + o * .10f; } return FMath::Clamp(o, -1.f, 1.f);
}
UDkEngineSound::UDkEngineSound(const FObjectInitializer& O) : Super(O) { bAutoActivate = false; NumChannels = 1; bAllowSpatialization = true; bOverrideAttenuation = true; AttenuationOverrides.bAttenuate = AttenuationOverrides.bSpatialize = true; AttenuationOverrides.AttenuationShapeExtents = FVector(450); AttenuationOverrides.FalloffDistance = 9000; AttenuationOverrides.DistanceAlgorithm = EAttenuationDistanceModel::NaturalSound; AttenuationOverrides.dBAttenuationAtMax = -50; }
bool UDkEngineSound::Init(int32& Rate) { NumChannels = 1; Voice.Start(Rate, Pitch); return true; }
int32 UDkEngineSound::OnGenerateAudio(float* Out, int32 N) { const float r = Rpm, l = Load, k = Kmh, s = Skid; const bool i = bInside; for (int32 q = 0; q < N; q++) Out[q] = Voice.Next(r, l, k, s, i); return N; }
void UDkEngineSound::Demo(const FString& File)
{ // 2 s idle, then three gears, then a slide
	constexpr int32 Rate = 48000, Sec = 14; FDkEngineVoice V; V.Start(Rate, 1); TArray<int16> P; for (int32 i = 0; i < Rate * Sec; i++) { const float t = float(i) / Rate; float r = 830, l = .08f, k = 0, s = 0; if (t > 2 && t < 11) { const float g = FMath::Fmod(t - 2, 3.f) / 3; r = 1500 + 2500 * g; l = 1; k = (t - 2) * 11; } else if (t >= 11 && t < 12.5) { r = 1400; l = 0; k = 80; s = 1; } P.Add(int16(V.Next(r, l, k, s, false) * 30000)); }
	TArray<uint8> D; auto U = [&](uint32 v, int32 n) { for (int32 i = 0; i < n; i++) D.Add(uint8(v >> (8 * i))); }; auto T = [&](const char* c) { for (int32 i = 0; i < 4; i++) D.Add(uint8(c[i])); }; T("RIFF"); U(36 + P.Num() * 2, 4); T("WAVE"); T("fmt "); U(16, 4); U(1, 2); U(1, 2); U(Rate, 4); U(Rate * 2, 4); U(2, 2); U(16, 2); T("data"); U(P.Num() * 2, 4); D.Append(reinterpret_cast<const uint8*>(P.GetData()), P.Num() * 2); FFileHelper::SaveArrayToFile(D, *File);
}
// ------------------------------------------------------------------ radio. All music by Kevin MacLeod (incompetech.com), CC BY 4.0
static const TCHAR* STATION[] = { TEXT("Radio Kartoffel"), TEXT("Radio Fest"), TEXT("Natradioen") };
static const TCHAR* SONG[3][4] = { { TEXT("Meanwhile in Bavaria"), TEXT("Ultra Polka"), TEXT("Bushwick Tarantella"), TEXT("Bama Country") }, { TEXT("Disco con Tutti"), TEXT("Funky Chunk"), TEXT("Disco Medusae"), TEXT("Electro Cabello") }, { TEXT("Bossa Antigua"), TEXT("Casa Bossa Nova"), TEXT("Cold Funk"), TEXT("Disco Lounge") } };
ADkRadio::ADkRadio() { PrimaryActorTick.bCanEverTick = true; Out = CreateDefaultSubobject<UAudioComponent>(TEXT("Out")); SetRootComponent(Out); Out->bAutoActivate = false; Out->bAllowSpatialization = false; Out->SetVolumeMultiplier(.55f); }
static USoundWave* Wave(int32 St, int32 So) { const FString n = FString::Printf(TEXT("r%d%c"), St, TEXT('a') + So); return LoadObject<USoundWave>(nullptr, *FString::Printf(TEXT("/Game/Radio/%s.%s"), *n, *n)); }
void ADkRadio::Tune()
{ // where the station has got to by the clock
	if (!Station) { Out->Stop(); return; } float Len[4], all = 0; for (int32 i = 0; i < 4; i++) { const USoundWave* W = Wave(Station, i); Len[i] = W ? W->Duration : 0; all += Len[i]; } if (all < 10) { UE_LOG(LogTemp, Warning, TEXT("DK radio: no music found")); return; } float t = FMath::Fmod(float(FMath::Fmod(FPlatformTime::Seconds(), 86400.)) + Station * 97, all); for (Song = 0; Song < 3 && t >= Len[Song]; Song++) t -= Len[Song]; Out->SetSound(Wave(Station, Song)); Out->Play(t); Left = Len[Song] - t; Shown = 5; UE_LOG(LogTemp, Display, TEXT("DK radio: %s from %.0f s"), *Label(), t);
}
void ADkRadio::Next() { Station = (Station + 1) % 4; Shown = 4; Tune(); }
bool ADkRadio::Playing() const { return Out->IsPlaying(); }
FString ADkRadio::Label() const { return Station ? FString::Printf(TEXT("%s \u2013 Kevin MacLeod: %s"), STATION[Station - 1], Song >= 0 ? SONG[Station - 1][Song] : TEXT("")) : FString(TEXT("Radio slukket")); }
void ADkRadio::Tick(float Dt)
{
	Super::Tick(Dt); Shown -= Dt; const APlayerController* PC = GetWorld()->GetFirstPlayerController(); const bool in = PC && Cast<ADkCar>(PC->GetPawn()); if (!Station) return; if (!in) { if (Out->IsPlaying()) Out->FadeOut(.4f, 0); Left = 0; return; } if ((Left -= Dt) <= 0) Tune();
}
