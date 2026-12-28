#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DkWeather.generated.h"

struct FDkSky { float Cloud = .35f, Rain = 0, Snow = 0, Depth = 0, Wind = 4, From = 250, Gust = 6, Vis = 30000, Temp = 15, Humid = 70; int32 Code = 1; };

/** The weather outside right now, from Open-Meteo (open-meteo.com, CC BY 4.0), or a chosen one. Moves clouds, sun, fog, rain, snow, wet ground and wind towards it. */
UCLASS() class ADkWeather : public AActor
{
	GENERATED_BODY()
public:
	ADkWeather(); virtual void BeginPlay() override; virtual void Tick(float Dt) override; static ADkWeather* Get(const UObject* C);
	/** Air movement in m/s, Unreal axes, at a height over the ground. */ FVector Wind(double HeightM) const; FString Text() const; void Cycle(FString& Told); void RealClock(FString& Told); void Guided(bool b); /** Everybody in the shared world has the real weather and the real clock. */ void Shared(bool b); void Guide(const FDkSky& S, const FDateTime& Day, double Hour, double Off); const FDkSky& Aim() const { return Want; } bool Live() const { return Mode == 0 && bGot; }
private:
	FDkSky Now, Want; int32 Mode = 0; bool bGot = false, bFirst = true, bClock = false, bGuided = false, bShared = false; float Ask = 0, Wet = 0, White = 0, Clock = 0, Apply = 0; double Fall = 0, Px = 0, Py = 0; int32 Off = 3600; void Fetch(); void Set(int32 M); void Drops(float Dt);
	UPROPERTY() TArray<TObjectPtr<class UStaticMeshComponent>> Cells; UPROPERTY() TArray<TObjectPtr<class UStaticMesh>> Mesh; UPROPERTY() TObjectPtr<class UMaterialParameterCollection> Coll;
};
