#include "DkWeather.h"
#include "DkGeo.h"
#include "DkWorld.h"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

ADkWeather* ADkWeather::Get(const UObject* C) { for (TActorIterator<ADkWeather> It(C->GetWorld()); It; ++It) return *It; return nullptr; }
ADkWeather::ADkWeather()
{
	PrimaryActorTick.bCanEverTick = true; SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root"))); for (const TCHAR* N : { TEXT("Rain"), TEXT("RainHeavy"), TEXT("Snow") }) Mesh.Add(LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Craft/Import/craft/StaticMeshes/DK_%s.DK_%s"), N, N))); Coll = LoadObject<UMaterialParameterCollection>(nullptr, TEXT("/Game/Denmark/MPC_Weather.MPC_Weather"));
	for (int32 i = 0; i < 27; i++) { UStaticMeshComponent* C = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("Cell%d"), i)); C->SetupAttachment(RootComponent); C->SetUsingAbsoluteLocation(true); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetCastShadow(false); C->SetVisibleInRayTracing(false); C->bAffectDynamicIndirectLighting = false; C->SetVisibility(false); Cells.Add(C); }
}
void ADkWeather::BeginPlay()
{
	Super::BeginPlay(); FString S; Want = Now; if (FParse::Value(FCommandLine::Get(), TEXT("DkWeather="), S)) { const TCHAR* N[] = { TEXT("live"), TEXT("clear"), TEXT("overcast"), TEXT("rain"), TEXT("snow"), TEXT("fog") }; for (int32 i = 0; i < 6; i++) if (S == N[i]) Set(i); }
	if (FParse::Param(FCommandLine::Get(), TEXT("DkClock"))) { FString Q; RealClock(Q); } if (Mode == 0) Fetch();
}
void ADkWeather::Fetch()
{ // asks only for the town's position, nothing about the player
	// a tenth of a degree is the town, not where in it the player is
	Ask = 900; const ADkWorld* W = ADkWorld::Get(this); auto R = FHttpModule::Get().CreateRequest(); R->SetURL(FString::Printf(TEXT("https://api.open-meteo.com/v1/forecast?latitude=%.1f&longitude=%.1f&current=temperature_2m,relative_humidity_2m,precipitation,snowfall,weather_code,cloud_cover,wind_speed_10m,wind_direction_10m,wind_gusts_10m,visibility,snow_depth&wind_speed_unit=ms&timezone=Europe%%2FCopenhagen"), W ? W->Lat : 55.23, W ? W->Lon : 11.76)); R->SetVerb(TEXT("GET")); R->SetTimeout(15); TWeakObjectPtr<ADkWeather> Me(this);
	R->OnProcessRequestComplete().BindLambda([Me](FHttpRequestPtr, FHttpResponsePtr A, bool ok)
	{
		if (!Me.IsValid()) return; ADkWeather& T = *Me; TSharedPtr<FJsonObject> J; const TSharedPtr<FJsonObject>* C = nullptr; if (!ok || !A || A->GetResponseCode() != 200 || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(A->GetContentAsString()), J) || !J->TryGetObjectField(TEXT("current"), C)) { T.Ask = 120; UE_LOG(LogTemp, Display, TEXT("DK weather: no answer, code %d; trying again in 2 minutes"), A ? A->GetResponseCode() : 0); return; }
		auto N = [&](const TCHAR* K, double D) { double v; return (*C)->TryGetNumberField(K, v) ? v : D; }; FDkSky S; S.Temp = N(TEXT("temperature_2m"), 10); S.Humid = N(TEXT("relative_humidity_2m"), 70); S.Code = int32(N(TEXT("weather_code"), 1)); S.Cloud = N(TEXT("cloud_cover"), 35) / 100; S.Wind = N(TEXT("wind_speed_10m"), 4); S.From = N(TEXT("wind_direction_10m"), 250); S.Gust = FMath::Max<float>(S.Wind, N(TEXT("wind_gusts_10m"), 6)); S.Vis = FMath::Clamp(N(TEXT("visibility"), 30000), 60., 60000.); S.Depth = N(TEXT("snow_depth"), 0);
		const bool snow = S.Code >= 71 && S.Code <= 77 || S.Code == 85 || S.Code == 86; const float mm = N(TEXT("precipitation"), 0) * 4 /* the figure covers 15 minutes */; const float least = S.Code >= 51 && S.Code <= 57 ? .3f : S.Code >= 61 && S.Code <= 99 ? 1.f : 0; (snow ? S.Snow : S.Rain) = FMath::Max(mm, least); if (S.Code == 45 || S.Code == 48) S.Vis = FMath::Min(S.Vis, 600.f); double o; if (J->TryGetNumberField(TEXT("utc_offset_seconds"), o)) T.Off = int32(o);
		T.bGot = true; if (T.Mode == 0 && !T.bGuided) T.Want = S; UE_LOG(LogTemp, Display, TEXT("DK weather live: %.1f C, code %d, cloud %.0f%%, rain %.1f snow %.1f mm/h, wind %.1f m/s from %.0f gust %.1f, sight %.0f m, snow depth %.2f m"), S.Temp, S.Code, S.Cloud * 100, S.Rain, S.Snow, S.Wind, S.From, S.Gust, S.Vis, S.Depth);
	}); R->ProcessRequest();
}
void ADkWeather::Set(int32 M)
{
	Mode = M; FDkSky S; switch (M) { case 1: S.Cloud = .05f; S.Code = 0; S.Temp = 22; S.Wind = 3; S.Gust = 4; break; case 2: S.Cloud = 1; S.Code = 3; S.Temp = 9; S.Vis = 15000; break; case 3: S.Cloud = 1; S.Rain = 4; S.Code = 63; S.Temp = 8; S.Vis = 7000; S.Wind = 7; S.Gust = 12; S.Humid = 95; break; case 4: S.Cloud = 1; S.Snow = 2; S.Depth = .06f; S.Code = 73; S.Temp = -2; S.Vis = 2500; break; case 5: S.Cloud = 1; S.Code = 45; S.Vis = 180; S.Temp = 3; S.Wind = 1; S.Gust = 1; S.Humid = 99; break; default: Fetch(); if (bGot) return; } Want = S;
}
void ADkWeather::Shared(bool b) { bShared = b; if (b) { Set(0); bClock = true; Clock = 0; } }
void ADkWeather::Guided(bool b) { bGuided = b; if (!b) Set(Mode); }
void ADkWeather::Guide(const FDkSky& S, const FDateTime& Day, double H, double O) { if (!bGuided) return; Want = S; bClock = false; ADkWorld* W = ADkWorld::Get(this); if (W && (FMath::Abs(W->Hour - H) > .004 || W->Date != Day)) { W->Date = Day; W->UtcOff = O; W->SetTime(H); } }
void ADkWeather::Cycle(FString& Told) { if (bShared) { Told = TEXT("Den f\u00e6lles verden har det rigtige vejr"); return; } if (bGuided) { Told = TEXT("V\u00e6rten bestemmer vejret"); return; } static const TCHAR* N[] = { TEXT("Vejr: som udenfor lige nu"), TEXT("Vejr: klart"), TEXT("Vejr: overskyet"), TEXT("Vejr: regn"), TEXT("Vejr: sne"), TEXT("Vejr: t\u00e5ge") }; Set((Mode + 1) % 6); Told = N[Mode]; }
void ADkWeather::RealClock(FString& Told) { if (bShared) { Told = TEXT("Den f\u00e6lles verden f\u00f8lger det rigtige ur"); return; } if (bGuided) { Told = TEXT("V\u00e6rten bestemmer klokken"); return; } bClock = !bClock; Clock = 0; ADkWorld* W = ADkWorld::Get(this); if (!bClock && W) { W->Date = FDateTime(2026, 6, 14); W->UtcOff = 2; W->SetTime(15); } Told = bClock ? TEXT("Ur: rigtig dato og tid") : TEXT("Ur: sommerdag kl. 15"); }
FString ADkWeather::Text() const { const int32 c = Want.Code; return FString::Printf(TEXT("%.0f\u00b0  %s"), Want.Temp, c == 0 ? TEXT("Klart") : c == 1 ? TEXT("Mest klart") : c == 2 ? TEXT("Delvis skyet") : c == 3 ? TEXT("Overskyet") : c < 50 ? TEXT("T\u00e5ge") : c < 58 ? TEXT("St\u00f8vregn") : c < 66 ? TEXT("Regn") : c < 68 ? TEXT("Isslag") : c < 78 ? TEXT("Sne") : c < 83 ? TEXT("Byger") : c < 90 ? TEXT("Snebyger") : TEXT("Torden")); }
FVector ADkWeather::Wind(double H) const { static float To = 0; static const bool bTo = FParse::Value(FCommandLine::Get(), TEXT("DkWindTo="), To); /* for tests: a fresh breeze of 8 m/s towards this yaw */ if (bTo) return FRotator(0, To, 0).Vector() * 8; const double t = GetWorld()->GetTimeSeconds(), g = FMath::PerlinNoise1D(t * .35) + .5 * FMath::PerlinNoise1D(t * 1.1 + 40), v = FMath::Min(20., (Now.Wind + (Now.Gust - Now.Wind) * FMath::Clamp(g, -.5, 1.)) * FMath::Pow(FMath::Clamp((H + 1.5) / 10, .15, 20.), .15)), a = FMath::DegreesToRadians(Now.From); return FVector(-FMath::Sin(a), FMath::Cos(a), 0) * v; }
void ADkWeather::Drops(float Dt)
{ // a lattice of 10 m cells of drops falls through the world around the camera
	const ADkWorld* Wd = ADkWorld::Get(this); const bool snow = Now.Snow > .05f, on = (snow || Now.Rain > .05f) && Wd && !Wd->bUnder && Wd->View.Z < 250000; /* shops are up there */ if (!on) { if (Cells[0]->IsVisible() || Cells[1]->IsVisible()) for (auto& C : Cells) C->SetVisibility(false); return; } UStaticMesh* M = Mesh[snow ? 2 : Now.Rain > 2 ? 1 : 0]; const APlayerController* PC = GetWorld()->GetFirstPlayerController(); if (!M || !PC) return; FVector E; FRotator r; PC->GetPlayerViewPoint(E, r);
	const double L = 1000, w = snow ? 1 : .45; const FVector W = Wind(3) * 100 * w; Fall = FMath::Fmod(Fall + Dt * (snow ? 130 : 850), L); Px = FMath::Fmod(Px + W.X * Dt, L); Py = FMath::Fmod(Py + W.Y * Dt, L); FHitResult H; FCollisionQueryParams Q; const bool roof = GetWorld()->LineTraceSingleByChannel(H, E, E + FVector(0, 0, 600), ECC_Visibility, Q); const FVector B(FMath::FloorToDouble((E.X - Px) / L), FMath::FloorToDouble((E.Y - Py) / L), FMath::FloorToDouble((E.Z + Fall) / L)); int32 i = 0;
	for (int32 x = -1; x <= 1; x++) for (int32 y = -1; y <= 1; y++) for (int32 z = -1; z <= 1; z++) { UStaticMeshComponent* C = Cells[i++]; if (C->GetStaticMesh() != M) C->SetStaticMesh(M); C->SetWorldLocation(FVector((B.X + x + .5) * L + Px, (B.Y + y + .5) * L + Py, (B.Z + z + .5) * L - Fall)); const bool v = !(roof && !x && !y); if (C->IsVisible() != v) C->SetVisibility(v); }
}
void ADkWeather::Tick(float Dt)
{
	Super::Tick(Dt); ADkWorld* W = ADkWorld::Get(this); if (!W) return; if (Mode == 0 && (Ask -= Dt) <= 0) Fetch(); const float k = bFirst || Mode && GetWorld()->GetTimeSeconds() < 3 || bGot && Mode == 0 && GetWorld()->GetTimeSeconds() < 25 ? 1 : 1 - FMath::Exp(-Dt / 4); auto To = [&](float& a, float b) { a += (b - a) * k; };
	To(Now.Cloud, Want.Cloud); To(Now.Rain, Want.Rain); To(Now.Snow, Want.Snow); To(Now.Wind, Want.Wind); To(Now.Gust, Want.Gust); Now.From = Want.From; Now.Vis = FMath::Exp(FMath::Lerp(FMath::Loge(FMath::Max(50.f, Now.Vis)), FMath::Loge(Want.Vis), k)); const float wet = Now.Rain > .05f ? FMath::Clamp(.55f + Now.Rain * .3f, 0.f, 1.f) : Want.Humid > 96 && Want.Temp < 12 ? .35f : 0, white = FMath::Clamp(Want.Depth / .03f + (Now.Snow > .05f ? .25f : 0), 0.f, 1.f); Wet = k == 1 ? wet : FMath::FInterpConstantTo(Wet, wet, Dt, wet > Wet ? .05f : .003f); White = k == 1 ? white : FMath::FInterpConstantTo(White, white, Dt, .08f);
	W->Hour += Dt / 3600; if (static float Sun = 0; !bClock && (Sun += Dt) > 10) { Sun = 0; W->SetTime(W->Hour); } // time passes, also on the summer day
	Drops(Dt); if (bClock && (Clock -= Dt) <= 0) { Clock = 10; const FDateTime T = FDateTime::UtcNow() + FTimespan::FromSeconds(Off); W->Date = T.GetDate(); W->UtcOff = Off / 3600.0; W->SetTime(T.GetTimeOfDay().GetTotalHours()); }
	if ((Apply -= Dt) > 0) return; Apply = .1f; bFirst = false; W->SetSky(Now.Cloud, Now.Vis, FMath::Max(Now.Rain, Now.Snow)); if (Coll) if (auto* I = GetWorld()->GetParameterCollectionInstance(Coll)) { I->SetScalarParameterValue(TEXT("Wet"), Wet); I->SetScalarParameterValue(TEXT("Snow"), White); }
}
