#include "DkPlate.h"
#include "DkPawns.h"
#include "Components/StaticMeshComponent.h"
#include "ProceduralMeshComponent.h"
#include "Engine/Texture2D.h"
#include "ImageUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "Misc/Base64.h"
#include "Misc/CommandLine.h"
#include "Misc/Compression.h"
#include "Misc/Parse.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Paths.h"
#include "DkPlateGlyphs.inl"

static const TCHAR* Letters = TEXT("ABCDEFGHIJKLMNOPQRSTUVWXYZ\u00c6\u00d8\u00c50123456789"); static constexpr int32 PW = 504, PH = 120; // a millimetre a pixel
bool FDkPlate::Fits(TCHAR C) { return C && FCString::Strchr(Letters, C) != nullptr; }
FString FDkPlate::Clean(const FString& S) { FString R; for (TCHAR c : S) { if (c == 0xe6 || c == 0xf8 || c == 0xe5) c -= 0x20; else c = FChar::ToUpper(c); if (Fits(c) && R.Len() < Max) R.AppendChar(c); } return R; }
FString FDkPlate::Random(uint32 Seed)
{
	FRandomStream R(int32(Seed * 2654435761u)); static const TCHAR* L = TEXT("ABCDEFGHJKLMNPRSTUVXYZ"); const TCHAR a = R.RandRange(0, 1) ? 'Q' : 'I', b = L[R.RandRange(0, FCString::Strlen(L) - 1)]; const bool f = R.RandRange(0, 1) != 0; FString S; S.AppendChar(f ? a : b); S.AppendChar(f ? b : a); return S + FString::FromInt(R.RandRange(10000, 99999));
}
FString FDkPlate::Spaced(const FString& S) { bool o = S.Len() == 7; for (int32 i = 0; o && i < 7; i++) o = FChar::IsDigit(S[i]) == (i > 1); return o ? S.Left(2) + TEXT(" ") + S.Mid(2, 2) + TEXT(" ") + S.Mid(4) : S; }
static FString Now; static bool bWrote = false;
static void Load() { if (!Now.IsEmpty()) return; FString S; GConfig->GetString(TEXT("Denmark"), TEXT("Plate"), S, GGameUserSettingsIni); GConfig->GetBool(TEXT("Denmark"), TEXT("PlateWritten"), bWrote, GGameUserSettingsIni); bWrote |= FParse::Value(FCommandLine::Get(), TEXT("DkPlate="), S); S = FDkPlate::Clean(S); if (S.IsEmpty()) FDkPlate::Set(FString()); else Now = S; }
FString FDkPlate::Mine() { Load(); return Now; }
bool FDkPlate::Written() { Load(); return bWrote; }
void FDkPlate::Set(const FString& S)
{
	const FString C = Clean(S); bWrote = !C.IsEmpty(); Now = bWrote ? C : Random(FPlatformTime::Cycles() ^ GetTypeHash(FGuid::NewGuid())); if (FApp::IsUnattended()) return; GConfig->SetString(TEXT("Denmark"), TEXT("Plate"), *Now, GGameUserSettingsIni); GConfig->SetBool(TEXT("Denmark"), TEXT("PlateWritten"), bWrote, GGameUserSettingsIni); GConfig->Flush(false, GGameUserSettingsIni);
}
void FDkPlate::Pack(uint8 (&Out)[8], const FString& S) { FMemory::Memzero(Out); for (int32 i = 0; i < FMath::Min(S.Len(), Max); i++) Out[i] = uint8(S[i]); }
bool FDkPlate::Good(const uint8 (&In)[8]) { bool end = false; for (uint8 c : In) { if (!c) end = true; else if (end || !Fits(TCHAR(c))) return false; } return end; }
FString FDkPlate::Unpack(const uint8 (&In)[8]) { FString S; for (uint8 c : In) if (c) S.AppendChar(TCHAR(c)); else break; return S; }

static const TArray<uint8>& Atlas()
{
	static const TArray<uint8> A = [] { FString B; for (const TCHAR* s : GData) B += s; TArray<uint8> Z, R; R.SetNumZeroed(GW * GH); if (!FBase64::Decode(B, Z) || !FCompression::UncompressMemory(NAME_Zlib, R.GetData(), R.Num(), Z.GetData(), Z.Num())) UE_LOG(LogTemp, Warning, TEXT("DK plate: no letters")); return R; }(); return A;
}
UTexture2D* FDkPlate::Draw(const FString& Text)
{
	TArray<FColor> P; P.SetNumUninitialized(PW * PH); const FColor Red(200, 20, 30), White(245, 245, 242), Blue(0, 51, 153), Ink(16, 16, 16);
	auto Round = [](float x, float y, float x0, float y0, float x1, float y1, float r) { const float dx = FMath::Max3(x0 + r - x, x - (x1 - r), 0.f), dy = FMath::Max3(y0 + r - y, y - (y1 - r), 0.f); return FMath::Clamp(r - FMath::Sqrt(dx * dx + dy * dy) + .5f, 0.f, 1.f); };
	auto Mix = [](FColor a, FColor b, float t) { return FColor(uint8(FMath::Lerp(float(a.R), float(b.R), t)), uint8(FMath::Lerp(float(a.G), float(b.G), t)), uint8(FMath::Lerp(float(a.B), float(b.B), t))); };
	for (int32 y = 0; y < PH; y++) for (int32 x = 0; x < PW; x++) P[y * PW + x] = Mix(Red, x < 46 ? Blue : White, Round(x + .5f, y + .5f, 6, 6, PW - 6, PH - 6, 8));
	const TArray<uint8>& G = Atlas(); auto Write = [&](const FString& S, float cx, float base, float k, float room, FColor C)
	{ // centred at cx; squeezed when it would be wider than the room
		auto At = [](TCHAR c, int32& gx) { const TCHAR* p = FCString::Strchr(Letters, c); const int32 n = p ? int32(p - Letters) : -1; gx = 0; for (int32 i = 0; i < n; i++) gx += GWidth[i]; return n < 0 ? 0 : int32(GWidth[n]); };
		int32 gx; float w = 0; for (TCHAR c : S) w += (c == ' ' ? 22 : At(c, gx)) * k; const float q = FMath::Min(1.f, room / FMath::Max(w, 1.f)); float x0 = cx - w * q / 2;
		for (TCHAR c : S)
		{
			const int32 gw = At(c, gx); const float a = (c == ' ' ? 22 : gw) * k * q; if (gw) for (int32 y = FMath::Max(0, FMath::FloorToInt32(base - GBase * k)); y < FMath::Min(PH, FMath::CeilToInt32(base + (GH - GBase) * k)); y++) for (int32 x = FMath::Max(0, FMath::FloorToInt32(x0)); x < FMath::Min(PW, FMath::CeilToInt32(x0 + a)); x++)
			{ // the mean of 3 x 3 points, for small letters
				float s = 0; for (int32 j = 0; j < 9; j++) { const int32 u = FMath::FloorToInt32((x + (j % 3 + .5f) / 3 - x0) / (k * q)), v = FMath::FloorToInt32((y + (j / 3 + .5f) / 3 - base) / k + GBase); if (u >= 0 && u < gw && v >= 0 && v < GH) s += G[v * GW + gx + u]; } P[y * PW + x] = Mix(P[y * PW + x], C, FMath::Min(1.f, s / (9 * 240.f)));
			}
			x0 += a;
		}
	};
	Write(Spaced(Text), 272, 98, 1, 436, Ink); Write(TEXT("DK"), 26, 102, .27f, 34, FColor::White);
	UTexture2D* T = UTexture2D::CreateTransient(PW, PH, PF_B8G8R8A8); if (!T) return nullptr; T->SRGB = true; T->AddressX = T->AddressY = TA_Clamp; FTexture2DMipMap& M = T->GetPlatformData()->Mips[0]; FMemory::Memcpy(M.BulkData.Lock(LOCK_READ_WRITE), P.GetData(), P.Num() * 4); M.BulkData.Unlock(); T->UpdateResource(); return T;
}
static UTexture2D* OwnPlate() { static UTexture2D* T = [] { const FString F = FPaths::Combine(FPlatformMisc::GetEnvironmentVariable(TEXT("LOCALAPPDATA")), TEXT("Denmark/plate.png")); UTexture2D* t = FPaths::FileExists(F) ? FImageUtils::ImportFileAsTexture2D(F) : nullptr; if (t) t->AddToRoot(); return t; }(); return T; }
void FDkPlate::Mount(UStaticMeshComponent* Body, int32 Model, const FString& S, bool bOwn, TArray<TObjectPtr<UProceduralMeshComponent>>& Keep)
{
	for (UProceduralMeshComponent* K : Keep) if (IsValid(K)) K->DestroyComponent(); Keep.Empty(); if (!Body || !Body->GetStaticMesh() || S.IsEmpty()) return;
	const int32 Slot = Body->GetMaterialIndex(TEXT("Plate")); UTexture2D* T = bOwn && Slot >= 0 && !Written() ? OwnPlate() : nullptr; if (!T) T = Draw(S);
	if (Slot >= 0) { if (UMaterialInstanceDynamic* M = Body->CreateDynamicMaterialInstance(Slot)) M->SetTextureParameterValue(TEXT("Plate"), T); return; }
	struct FAt { float Z, X, Lean, Big = 1; }; /* Big: covers the foreign plate that is part of the model */ static const FAt At[FDkModel::Num][2] = { // front, back: height, how far out (cm), how much further out at the top; measured on the models
		{ { 54, 208.8f, -.21f }, { 70, 202.1f, -.1f } }, { { 50, 231.1f, .09f }, { 82, 228.1f, -.1f } }, { { 44, 274, 0 }, { 70, 261.7f, -.02f } }, { { 44, 575.5f, .05f }, { 70, 568, -.03f } }, { { 50, 232, 0 }, { 70, 232, 0 } }, { { 36, 247.5f, 0 }, { 45, 236, 0 } }, { { 64, 274.6f, 0 }, { 70, 267, .05f } }, { { 42, 170.8f, -.47f }, { 74, 162.8f, -.23f } },
		{ { 50, 229.8f, .1f }, { 74, 225.5f, 0 } }, { { 42, 225, .07f }, { 70, 209.6f, .02f } }, { { 50, 244.3f, 0 }, { 64, 233.5f, 0 } }, { { 64, 244.5f, -.02f }, { 64, 244.5f, .03f } }, { { 46, 201.4f, .19f }, { 80, 207.4f, 0 } }, { { 42, 234.7f, .16f }, { 80, 224.6f, -.42f, 1.09f } }, { { 50, 238.9f, -.09f }, { 55.7f, 236.4f, .1f, 1.09f } }, { { 26, 189.9f, .1f }, { 38, 206.7f, .12f } } };
	UMaterialInterface* B = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Vehicles/CLA/M_Plate.M_Plate")); if (!B) return; UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(B, Body); M->SetTextureParameterValue(TEXT("Plate"), T);
	for (int32 e = 0; e < 2; e++)
	{
		const FAt& a = At[FMath::Clamp(Model, 0, FDkModel::Num - 1)][e]; const float s = e ? -1 : 1; TArray<FVector> V, N; TArray<FVector2D> U; for (int32 i = 0; i < 4; i++) { const float u = i % 2, v = i / 2, z = (6 - 12 * v) * a.Big; V.Add(FVector(s * (a.X + a.Lean * z + .6f), s * (25.2f - 50.4f * u) * a.Big, a.Z + z)); U.Add(FVector2D(u, v)); N.Add(FVector(s, 0, -s * s * a.Lean).GetSafeNormal()); }
		UProceduralMeshComponent* C = NewObject<UProceduralMeshComponent>(Body->GetOwner()); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetupAttachment(Body); C->RegisterComponent(); C->CreateMeshSection_LinearColor(0, V, { 0, 2, 1, 1, 2, 3 }, N, U, TArray<FLinearColor>(), TArray<FProcMeshTangent>(), false); C->SetMaterial(0, M); C->SetCastShadow(false); Keep.Add(C);
	}
}
