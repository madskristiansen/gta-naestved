#pragma once
#include "CoreMinimal.h"
#include "Components/SynthComponent.h"
#include "GameFramework/Actor.h"
#include "DkSound.generated.h"

struct FDkBand { float b0 = 0, a1 = 0, a2 = 0, x1 = 0, x2 = 0, y1 = 0, y2 = 0; void Set(float Hz, float Q, float Rate); float Run(float x) { const float y = b0 * (x - x2) - a1 * y1 - a2 * y2; x2 = x1; x1 = x; y2 = y1; y1 = y; return y; } };
/** A four-cylinder diesel made from its firing strokes, plus tyre roar, wind and squeal. No recordings. */
struct FDkEngineVoice
{
	void Start(float InRate, float InPitch); float Next(float Rpm, float Load, float Kmh, float Skid, bool bInside); private: float Rate = 48000, Pitch = 1, Ph = 0, Env = 0, Clat = 0, Amp[4], R = 0, L = 0, K = 0, S = 0, Rum = 0, Road = 0, Wind = 0, Whis = 0, Sq = 0, Low = 0, Low2 = 0; int32 Cyl = -1; uint32 Rnd = 22222; FDkBand B[7]; float Noise() { Rnd = Rnd * 1664525u + 1013904223u; return int32(Rnd) / 2147483648.f; }
};
UCLASS() class UDkEngineSound : public USynthComponent
{
	GENERATED_BODY()
public:
	UDkEngineSound(const FObjectInitializer& O); void Feed(float InRpm, float InLoad, float InKmh, float InSkid, bool bIn) { Rpm = InRpm; Load = InLoad; Kmh = InKmh; Skid = InSkid; bInside = bIn; } float Pitch = 1; /** Writes a run from idle through the gears to a file, to listen to and measure. */ static void Demo(const FString& File);
protected:
	virtual bool Init(int32& SampleRate) override; virtual int32 OnGenerateAudio(float* Out, int32 N) override;
private:
	FDkEngineVoice Voice; TAtomic<float> Rpm{ 0 }, Load{ 0 }, Kmh{ 0 }, Skid{ 0 }; TAtomic<bool> bInside{ false };
};
/** The car radio: three stations that keep playing while nobody listens. */
UCLASS() class ADkRadio : public AActor
{
	GENERATED_BODY()
public:
	ADkRadio(); virtual void Tick(float Dt) override; void Next(); FString Label() const; int32 Station = 0; float Shown = 0; bool Playing() const;
private:
	UPROPERTY() TObjectPtr<class UAudioComponent> Out; int32 Song = -1; float Left = 0; void Tune();
};
