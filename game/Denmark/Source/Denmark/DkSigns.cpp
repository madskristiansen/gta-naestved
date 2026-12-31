#include "DkSigns.h"
#include "DkFerry.h"
#include "DkAqua.h"
#include "DkBreak.h"
#include "DkGame.h"
#include "DkGeo.h"
#include "DkMesh.h"
#include "DkWorld.h"
#include "CanvasItem.h"
#include "Dom/JsonObject.h"
#include "Engine/Canvas.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/SlateRenderer.h"
#include "Misc/CommandLine.h"
#include "UnrealClient.h"
#include "Engine/Font.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

// ------------------------------------------------------------------ the customs of each country
/** Colours as RRGGBB: motorways, ways off a motorway, other roads (ground, text, edge), and the sign of a town. After the table in Wikipedia's "Comparison of European road signs" and, for Denmark, the order on road signs (BEK 426 of 2023): blue leads off the motorway, green along it. */
struct FSignStyle { const TCHAR* Land; uint32 Fast, FastT, Off, OffT, Road, RoadT, Edge, Town, TownT, TownEdge; bool bCaps = false, bLeft = false; };
static const FSignStyle& StyleOf(const FString& L)
{
	static const FSignStyle S[] = { { TEXT(""), 0x174688, 0xFFFFFF, 0x174688, 0xFFFFFF, 0xFFFFFF, 0x101010, 0x101010, 0xFFFFFF, 0x101010, 0x101010 },
		{ TEXT("dk"), 0x00875A, 0xFFFFFF, 0x1267B0, 0xFFFFFF, 0xFFFFFF, 0xC8141E, 0xC8141E, 0xFFFFFF, 0x1267B0, 0x1267B0 }, { TEXT("de"), 0x174688, 0xFFFFFF, 0x174688, 0xFFFFFF, 0xEFCA30, 0x101010, 0x101010, 0xEFCA30, 0x101010, 0x101010 }, { TEXT("pl"), 0x152E97, 0xFFFFFF, 0x152E97, 0xFFFFFF, 0x255C31, 0xFFFFFF, 0xFFFFFF, 0x255C31, 0xFFFFFF, 0xFFFFFF }, { TEXT("ua"), 0x00A500, 0xFFFFFF, 0x0D69E1, 0xFFFFFF, 0x0D69E1, 0xFFFFFF, 0xFFFFFF, 0xFFFFFF, 0x101010, 0x101010 },
		{ TEXT("fr"), 0x00008B, 0xFFFFFF, 0x00008B, 0xFFFFFF, 0x00AA4F, 0xFFFFFF, 0xFFFFFF, 0xFFFFFF, 0x101010, 0xC8141E, true }, { TEXT("es"), 0x003F8A, 0xFFFFFF, 0x003F8A, 0xFFFFFF, 0xFFFFFF, 0x101010, 0x101010, 0xFFFFFF, 0x101010, 0xC8141E }, { TEXT("se"), 0x007459, 0xFFFFFF, 0x007459, 0xFFFFFF, 0x16449C, 0xFFFFFF, 0xFFFFFF, 0xF2C200, 0x101010, 0x101010, true }, { TEXT("no"), 0x0046AC, 0xFFFFFF, 0x0046AC, 0xFFFFFF, 0xF2A900, 0x101010, 0x101010, 0xFFFFFF, 0x101010, 0x101010 },
		{ TEXT("fi"), 0x009875, 0xFFFFFF, 0x009875, 0xFFFFFF, 0x005EB9, 0xFFFFFF, 0xFFFFFF, 0xF2C200, 0x101010, 0x101010, true }, { TEXT("nl"), 0x064269, 0xF7FBF5, 0x064269, 0xF7FBF5, 0x064269, 0xF7FBF5, 0xF7FBF5, 0x064269, 0xFFFFFF, 0xFFFFFF }, { TEXT("be"), 0x2D00E5, 0xFFFFFF, 0x2D00E5, 0xFFFFFF, 0x2D00E5, 0xFFFFFF, 0xFFFFFF, 0xFFFFFF, 0x101010, 0x101010 }, { TEXT("lu"), 0x2D00E5, 0xFFFFFF, 0x2D00E5, 0xFFFFFF, 0xEFCA30, 0x101010, 0x101010, 0xEFCA30, 0x101010, 0x101010 },
		{ TEXT("ch"), 0x128044, 0xFFFFFF, 0x128044, 0xFFFFFF, 0x1367BC, 0xFFFFFF, 0xFFFFFF, 0x1367BC, 0xFFFFFF, 0xFFFFFF }, { TEXT("at"), 0x176FC1, 0xFFFFFF, 0x176FC1, 0xFFFFFF, 0xFFFFFF, 0x101010, 0x1267B0, 0xFFFFFF, 0x101010, 0x1267B0 }, { TEXT("it"), 0x08842C, 0xFFFFFF, 0x08842C, 0xFFFFFF, 0x00408B, 0xFFFFFF, 0xFFFFFF, 0xFFFFFF, 0x101010, 0x101010, true }, { TEXT("cz"), 0x018850, 0xFFFFFF, 0x018850, 0xFFFFFF, 0x263B8C, 0xFFFFFF, 0xFFFFFF, 0xFFFFFF, 0x101010, 0x101010 },
		{ TEXT("sk"), 0x008C27, 0xF1F0EA, 0x008C27, 0xF1F0EA, 0x005B8C, 0xF1F0EA, 0xF1F0EA, 0xFFFFFF, 0x101010, 0x101010 }, { TEXT("hu"), 0x0046AC, 0xFFFFFF, 0x0046AC, 0xFFFFFF, 0x008C27, 0xFFFFFF, 0xFFFFFF, 0xFFFFFF, 0x101010, 0x101010 }, { TEXT("si"), 0x009140, 0xFFFFFF, 0x009140, 0xFFFFFF, 0xFEE701, 0x101010, 0x101010, 0xFEE701, 0x101010, 0x101010 }, { TEXT("hr"), 0x009342, 0xFFFFFF, 0x009342, 0xFFFFFF, 0xFFCC33, 0x101010, 0x101010, 0xFFCC33, 0x101010, 0x101010 }, { TEXT("rs"), 0x009342, 0xFFFFFF, 0x009342, 0xFFFFFF, 0xFFCC33, 0x101010, 0x101010, 0xFFCC33, 0x101010, 0x101010 },
		{ TEXT("ro"), 0x00A238, 0xFFFFFF, 0x00A238, 0xFFFFFF, 0x0964C3, 0xFFFFFF, 0xFFFFFF, 0xFFFFFF, 0x101010, 0x101010 }, { TEXT("bg"), 0x008217, 0xFFFFFF, 0x008217, 0xFFFFFF, 0x0D69E1, 0xFFFFFF, 0xFFFFFF, 0xFFFFFF, 0x101010, 0x101010 }, { TEXT("gr"), 0x008217, 0xFFC500, 0x008217, 0xFFC500, 0x16449C, 0xFFC500, 0xFFFFFF, 0xFFFFFF, 0x101010, 0x101010 }, { TEXT("pt"), 0x0033A0, 0xFFFFFF, 0x0033A0, 0xFFFFFF, 0xFFFFFF, 0x101010, 0x101010, 0xFFFFFF, 0x101010, 0x101010 }, { TEXT("lt"), 0x00A500, 0xFFFFFF, 0x0D69E1, 0xFFFFFF, 0x0D69E1, 0xFFFFFF, 0xFFFFFF, 0xFFFFFF, 0x101010, 0x101010 },
		{ TEXT("lv"), 0x034DA2, 0xFFFFFF, 0x034DA2, 0xFFFFFF, 0x034DA2, 0xFFFFFF, 0xFFFFFF, 0xFFFFFF, 0x101010, 0x101010, true }, { TEXT("ee"), 0x00A7D1, 0xFFFFFF, 0x00A7D1, 0xFFFFFF, 0x00A7D1, 0xFFFFFF, 0xFFFFFF, 0xFFFFFF, 0x101010, 0x101010, true }, { TEXT("gb"), 0x0079C1, 0xFFFFFF, 0x0079C1, 0xFFFFFF, 0x00703C, 0xFFFFFF, 0xFFFFFF, 0xFFFFFF, 0x101010, 0x101010, false, true }, { TEXT("ie"), 0x005EB9, 0xFFFFFF, 0x005EB9, 0xFFFFFF, 0x008217, 0xFFFFFF, 0xFFFFFF, 0xFFFFFF, 0x101010, 0x101010, false, true } };
	for (const FSignStyle& s : S) if (L == s.Land) return s; return S[0];
}
static FLinearColor Hex(uint32 c) { return FLinearColor(FColor(uint8(c >> 16), uint8(c >> 8), uint8(c))); }
/** The little field a road number stands in. */
static void Shield(const FString& Land, const FString& R, uint32& Bg, uint32& Fg)
{
	Bg = 0xFFFFFF; Fg = 0x101010; if (R.Len() > 1 && R[0] == 'E' && (FChar::IsDigit(R[1]) || R[1] == ' ')) { Bg = 0x00875A; Fg = 0xFFFFFF; return; } const int32 n = FCString::Atoi(*R); const bool num = R.Len() && FChar::IsDigit(R[0]);
	if (Land == TEXT("dk")) { if (num && n < 100) Bg = 0xF7C600; } else if (Land == TEXT("de")) { if (R.StartsWith(TEXT("A"))) { Bg = 0x174688; Fg = 0xFFFFFF; } else if (R.StartsWith(TEXT("B"))) Bg = 0xF7C600; } else if (Land == TEXT("pl")) { if (R.StartsWith(TEXT("A")) || R.StartsWith(TEXT("S")) || num && n < 100) { Bg = 0xC8141E; Fg = 0xFFFFFF; } else Bg = 0xF7C600; }
	else if (Land == TEXT("fr")) { if (R[0] == 'A' || R[0] == 'N') { Bg = 0xC8141E; Fg = 0xFFFFFF; } else if (R[0] == 'D') Bg = 0xF7C600; } else if (Land == TEXT("es")) { if (R[0] == 'A') { Bg = 0x003F8A; Fg = 0xFFFFFF; } else if (R[0] == 'N') { Bg = 0xC8141E; Fg = 0xFFFFFF; } else Bg = 0xF28B31; }
}

// ------------------------------------------------------------------ what there is
static FRWLock SignLock; static TMap<FIntPoint, TArray<TSharedPtr<const FDkSign>>> SignMap;
TArray<TSharedPtr<const FDkSign>> FDkSignStore::At(const FIntPoint& T) { FReadScopeLock L(SignLock); return SignMap.FindRef(T); }
void FDkSignStore::Read(const TSharedPtr<FJsonObject>& J, TArray<FIntPoint>& Tiles)
{
	FDkFerryStore::Read(J, Tiles); FDkAquaStore::Read(J, Tiles); const TArray<TSharedPtr<FJsonValue>>* A = nullptr; if (!J || !J->TryGetArrayField(TEXT("s"), A)) return; TMap<FIntPoint, TArray<TSharedPtr<const FDkSign>>> M; auto Strs = [](const TSharedPtr<FJsonValue>& v) { TArray<FString> R; for (const auto& s : v->AsArray()) R.Add(s->AsString()); return R; };
	for (const auto& v : *A)
	{
		const auto& a = v->AsArray(); if (a.Num() < 9) continue; TSharedPtr<FDkSign> S = MakeShared<FDkSign>(); S->EN = FVector2D(a[0]->AsNumber(), a[1]->AsNumber()); S->Dir = float(a[2]->AsNumber()); S->Kind = int32(a[3]->AsNumber()); S->Land = a[4]->AsString(); { static const FString As = [] { FString l; FParse::Value(FCommandLine::Get(), TEXT("DkLand="), l); return l; }(); if (!As.IsEmpty()) S->Land = As; }  S->Num = a[5]->AsString(); S->Name = a[6]->AsString(); S->M = int32(a[8]->AsNumber());
		for (const auto& r : a[7]->AsArray()) { const auto& q = r->AsArray(); if (q.Num() < 4) continue; FDkSign::FRow R; const FString w = q[0]->AsString(); R.Arrow = w.Len() ? w[0] : 'u'; R.Ref = Strs(q[1]); R.To = Strs(q[2]); R.bFast = q[3]->AsNumber() != 0; if (R.To.Num()) S->Rows.Add(R); }
		if (S->Kind < 3 ? !S->Rows.Num() : S->Name.IsEmpty()) continue; if (S->Kind < 2 && !S->Name.IsEmpty() && !S->Rows[0].To.Contains(S->Name)) S->Rows[0].To.Insert(S->Name, 0); M.FindOrAdd(FIntPoint(FMath::FloorToInt(S->EN.X / 500), FMath::FloorToInt(S->EN.Y / 500))).Add(S);
	}
	FWriteScopeLock L(SignLock); for (auto& m : M) { Tiles.Add(m.Key); SignMap.FindOrAdd(m.Key).Append(m.Value); }
}

// ------------------------------------------------------------------ size and place
static float Wide(const FString& S) { float w = 0; for (TCHAR c : S) w += FCString::Strchr(TEXT("iljI .,1tfr'"), c) ? .30f : FCString::Strchr(TEXT("mwMWO\u00d8"), c) ? .74f : .53f; return w; } // in heights of the letters
FVector3f FDkSign::Size() const
{
	const float l = Line(); if (Kind == 3 && Land == TEXT("eu")) return FVector3f(1.9f, 1.35f, 1.8f); if (Kind == 3) return FVector3f(FMath::Max(1.35f, Wide(Name) * .30f + .35f), Land == TEXT("dk") ? 1.f : .62f, 1.7f); float w = 0, h = 0; for (const FRow& R : Rows) { float t = 0, r = 0; for (const FString& s : R.To) t = FMath::Max(t, Wide(s) * l * .82f); for (const FString& s : R.Ref) r += Wide(s) * l * .66f + l * .55f; w = FMath::Max(w, Kind < 2 ? FMath::Max(t + l * (Kind ? 1.f : 2.4f), r + Wide(Num) * l + l * (Kind ? 4.2f : 1.6f)) : t + r + l * 2.1f); h += l * R.To.Num() + l * .4f; }
	if (Kind < 2) { h += l * 1.25f; w = FMath::Max(w, 5.5f * l); } return FVector3f(FMath::Min(w, Kind < 2 ? 7.f : 4.f), h, Kind < 2 ? 1.6f : 1.5f);
}
bool FDkSign::Spot(const FDkTile& T, FVector2f& Mid) const
{
	const FVector3f z = Size(); const float a = FMath::DegreesToRadians(Dir), sd = StyleOf(Land).bLeft ? -1 : 1; const FVector2f o(EN.X - T.X * 500.0, EN.Y - T.Y * 500.0), r(FMath::Sin(a) * sd, -FMath::Cos(a) * sd), d(FMath::Cos(a), FMath::Sin(a));
	for (float g = Kind < 2 ? 2.2f : .9f; g < 11; g += .5f)
	{
		bool ok = true; for (float k = 0; k <= 1.001f && ok; k += .25f) for (float s = -1; s <= 1 && ok; s += 1) { const FVector2f p = o + r * (g - .3f + (z.X + .6f) * k) + d * s; ok = p.X > 0 && p.Y > 0 && p.X < 500 && p.Y < 500 && T.Class(p.X, p.Y) < 40 && T.Class(p.X, p.Y) != 5 /* paved */ && T.Class(p.X, p.Y) != 11 /* water */; } if (!ok) continue; float t; if (DkHitBuilding(T, o + r * g, o + r * (g + z.X), t) >= 0) return false; Mid = o + r * (g + z.X / 2); return DkHitBuilding(T, o - d * 45.f - r * 2.f, Mid + r * (z.X * .4f), t) < 0; // nothing between it and the driver
	} return false;
}
void FDkSign::Legs(const FVector2f& C, FVector2f (&P)[2]) const { const float a = FMath::DegreesToRadians(Dir), k = Size().X * .32f; const FVector2f r(FMath::Sin(a), -FMath::Cos(a)); P[0] = C - r * k; P[1] = C + r * k; }

// ------------------------------------------------------------------ the boards
ADkSigns::ADkSigns() { PrimaryActorTick.bCanEverTick = true; RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root")); }
UTextureRenderTarget2D* ADkSigns::Draw(const FDkSign& S)
{
	const FVector3f z = S.Size(); const float px = FMath::Min(S.Kind < 2 ? 150.f : 220.f, 1000 / z.X); const int32 W = FMath::RoundToInt(z.X * px), H = FMath::RoundToInt(z.Y * px); UTextureRenderTarget2D* T = NewObject<UTextureRenderTarget2D>(this); T->RenderTargetFormat = RTF_RGBA8_SRGB; T->ClearColor = FLinearColor::White; T->bAutoGenerateMips = true; T->MipsSamplerFilter = TF_Trilinear; T->Filter = TF_Trilinear; T->AddressX = T->AddressY = TA_Clamp; T->InitAutoFormat(W, H); T->UpdateResourceImmediate(true);
	UCanvas* C = nullptr; FVector2D Sz; FDrawToRenderTargetContext X; UKismetRenderingLibrary::BeginDrawCanvasToRenderTarget(this, T, C, Sz, X); if (!C) return T; const FSignStyle& Y = StyleOf(S.Land); static UFont* F = LoadObject<UFont>(nullptr, TEXT("/Engine/EngineFonts/Roboto.Roboto"));
	auto Box = [&](float x, float y, float w, float h, uint32 c) { FCanvasTileItem I(FVector2D(x, y), FVector2D(w, h), Hex(c)); I.BlendMode = SE_BLEND_Opaque; C->DrawItem(I); }; auto Tri = [&](FVector2D a, FVector2D b, FVector2D c, uint32 k) { FCanvasTriangleItem I(a, b, c, GWhiteTexture); I.SetColor(Hex(k)); I.BlendMode = SE_BLEND_Opaque; C->DrawItem(I); };
	auto Txt = [&](const FString& s0, float x, float y, float h, uint32 c, float room, bool mid = false) { const FString s = Y.bCaps && !mid ? s0.ToUpper() : s0; const FSlateFontInfo Fi(F, FMath::Max(6, FMath::RoundToInt(h * .72f)), FName("Bold")); float w = 0, th = 0; C->TextSize(F, s, w, th); FCanvasTextItem I(FVector2D::ZeroVector, FText::FromString(s), Fi, Hex(c)); FVector2D q; { const auto M = FSlateApplication::Get().GetRenderer()->GetFontMeasureService(); q = FVector2D(M->Measure(s, Fi)); } const float k = FMath::Min(1.f, room / FMath::Max(1.f, float(q.X))); I.Scale = FVector2D(k, 1); I.Position = FVector2D(mid ? x + (room - q.X * k) / 2 : x, y + (h - q.Y) / 2); I.BlendMode = SE_BLEND_Translucent; C->DrawItem(I); return float(q.X * k); };
	auto Frame = [&](float x, float y, float w, float h, uint32 bg, uint32 e, float t) { Box(x, y, w, h, bg); Box(x + t, y + t, w - 2 * t, h - 2 * t, e); Box(x + 2 * t, y + 2 * t, w - 4 * t, h - 4 * t, bg); };
	auto Arrow = [&](TCHAR a, float x, float y, float s, uint32 c) { const float an = a == 'u' ? 0 : a == 'l' ? -90 : a == 'r' ? 90 : 45; const FVector2D m(x + s / 2, y + s / 2); auto P = [&](float u, float v) { return m + FVector2D(u, v).GetRotated(an) * s; }; Tri(P(0, -.48f), P(.3f, -.08f), P(-.3f, -.08f), c); Tri(P(-.085f, -.1f), P(.085f, -.1f), P(.085f, .46f), c); Tri(P(-.085f, -.1f), P(.085f, .46f), P(-.085f, .46f), c); };
	auto Refs = [&](const TArray<FString>& R, float right, float y, float l) { float x = right; for (int32 i = R.Num(); i--;) { uint32 b, f; Shield(S.Land, R[i], b, f); const float w = Wide(R[i]) * l * .66f + l * .4f; x -= w; Box(x, y + l * .1f, w, l * .8f, f); Box(x + l * .04f, y + l * .14f, w - l * .08f, l * .72f, b); Txt(R[i], x + l * .1f, y + l * .1f, l * .8f, f, w - l * .2f, true); x -= l * .15f; } return x; };
	const float l = S.Line() * px, e = FMath::Max(2.f, l * .055f);
	if (S.Kind == 3 && S.Land == TEXT("eu"))
	{ // a country begins: twelve stars and its name
		Frame(0, 0, W, H, 0x003399, 0xFFFFFF, FMath::Max(2.f, H * .015f)); const FVector2D m(W / 2.f, H / 2.f); const float R = H * .36f, q = H * .052f; for (int32 i = 0; i < 12; i++) { const FVector2D o = m + FVector2D(0, -R).GetRotated(i * 30); for (int32 k = 0; k < 5; k++) { const FVector2D t = FVector2D(0, -q).GetRotated(k * 72), a = FVector2D(0, -q * .4f).GetRotated(k * 72 - 36), b = FVector2D(0, -q * .4f).GetRotated(k * 72 + 36); Tri(o + t, o + b, o + a, 0xFFCC00); Tri(o, o + a, o + b, 0xFFCC00); } }
		Txt(S.Name.ToUpper(), W * .12f, m.Y - H * .1f, H * .2f, 0xFFFFFF, W * .76f, true);
	}
	else if (S.Kind == 3)
	{
		Frame(0, 0, W, H, Y.Town, Y.TownEdge, FMath::Max(2.f, H * .025f)); float top = 0; if (S.Land == TEXT("dk")) { top = H * .5f; const float b = H * .52f, u = H * .1f; float x = W / 2 - u * 5.5f; const float hs[] = { 1.6f, 2.4f, 1.8f, 3.6f, 2.0f, 2.6f, 1.6f }, ws[] = { 1.6f, 1.4f, 1.8f, 1.1f, 1.9f, 1.4f, 1.8f }; for (int32 i = 0; i < 7; i++) { const float w = ws[i] * u, h = hs[i] * u * .72f; Box(x, b - h, w + 1, h, Y.TownT); Tri(FVector2D(x, b - h + 1), FVector2D(x + w / 2, b - h - u * (i == 3 ? 1.5f : .6f)), FVector2D(x + w, b - h + 1), Y.TownT); x += w; } }
		Txt(S.Name, W * .06f, top + (H - top) * .16f, (H - top) * .62f, Y.TownT, W * .88f, true);
	}
	else if (S.Kind < 2)
	{
		const FDkSign::FRow& R = S.Rows[0]; const uint32 bg = R.bFast ? Y.Fast : Y.Off, fg = R.bFast ? Y.FastT : Y.OffT; Frame(0, 0, W, H, bg, fg, e); float y = l * .3f, x = l * .45f; if (!S.Num.IsEmpty()) { const float w = Wide(S.Num) * l * .8f + l * .5f; Box(x, y, w, l * .95f, 0xFFFFFF); Txt(S.Num, x, y, l * .95f, 0x101010, w, true); x += w + l * .3f; } float rw = 0; for (const FString& q : R.Ref) rw += Wide(q) * l * .66f + l * .55f; Refs(R.Ref, x + rw - l * .15f, y, l * .98f); x = l * .45f; if (S.Kind == 1) { const FString m = FString::Printf(TEXT("%d m"), S.M); const float w = Wide(m) * l * .82f; Txt(m, W - l * .5f - w, y, l * .95f, fg, w * 1.05f); }
		y += l * 1.2f; for (const FString& q : R.To) { Txt(q, x, y, l, fg, W - l * (S.Kind ? .4f : 1.7f) - x); y += l; } if (!S.Kind) Arrow(Y.bLeft ? 'q' : 'e', W - l * 1.55f, H - l * 1.75f, l * 1.3f, fg);
	}
	else
	{
		float y = 0; for (const FDkSign::FRow& R : S.Rows) { const float h = l * R.To.Num() + l * .4f; const uint32 bg = R.bFast ? Y.Fast : Y.Road, fg = R.bFast ? Y.FastT : Y.RoadT; Frame(0, y, W, h, bg, R.bFast ? Y.FastT : Y.Edge, e); const bool right = R.Arrow == 'r'; const float s = l * 1.1f, x = right ? l * .35f : l * 1.65f, end = W - (right ? l * 1.65f : l * .35f); Arrow(R.Arrow, right ? W - l * .3f - s : l * .3f, y + (h - s) / 2, s, fg); const float r = Refs(R.Ref, end, y + l * .2f, l); for (int32 i = 0; i < R.To.Num(); i++) Txt(R.To[i], x, y + l * (.2f + i), l, fg, (i ? end : r) - x - l * .05f); y += h; }
	}
	UKismetRenderingLibrary::EndDrawCanvasToRenderTarget(this, X); T->UpdateResourceImmediate(false); /* the smaller sizes, for seeing it from afar */ return T;
}
void ADkSigns::Drop(const FDkSign* S) { const uint64 k = uint64(S); if (auto* M = Mesh.Find(k)) if (*M) (*M)->DestroyComponent(); if (auto* P = Pic.Find(k)) if (*P) (*P)->ReleaseResource(); Mesh.Remove(k); Pic.Remove(k); Boards.Remove(S); }
void ADkSigns::Tick(float Dt)
{
	Super::Tick(Dt); ADkWorld* W = ADkWorld::Get(this); if (!W || (Next -= Dt) > 0) return; Next = .1; const FVector2D c = DkGeo::ToEN(W->View); const FIntPoint t(FMath::FloorToInt(c.X / 500), FMath::FloorToInt(c.Y / 500)); auto Far = [](const FDkSign& S) { return S.Kind < 2 ? 420. : 190.; };
	TArray<const FDkSign*> Go; for (auto& b : Boards)
	{
		if (FVector2D::Distance(b.Value.S->EN, c) > Far(*b.Value.S) + 40 || !W->Data(FIntPoint(FMath::FloorToInt(b.Value.S->EN.X / 500), FMath::FloorToInt(b.Value.S->EN.Y / 500)))) { Go.Add(b.Key); continue; }
		const bool d0 = W->Lies(TEXT("sign_post"), b.Value.Leg), d1 = W->Lies(TEXT("sign_post"), b.Value.Leg2), d = d0 || d1; if (d != b.Value.bDown) { b.Value.bDown = d; if (d && !(d0 && d1)) { /* one post does not carry it: the other goes too */ const FVector L = d0 ? b.Value.Leg2 : b.Value.Leg; FDkRam R; R.Dir = b.Value.R.Vector(); R.Vel = R.Dir * 200; R.Pos = L + FVector(0, 0, 60); R.Ground = float(L.Z); R.Half = 20; W->Topple(R, 30); } FVector q = (b.Value.Leg + b.Value.Leg2) / 2 + b.Value.R.RotateVector(FVector(b.Value.S->Size().Z * 100 + b.Value.S->Size().Y * 50, 0, 0)); if (double gz; W->Ground(DkGeo::ToEN(q), gz)) q.Z = gz * 100 + 9; if (auto* M = Mesh.Find(uint64(b.Key))) if (*M) (*M)->SetWorldLocationAndRotation(d ? q : b.Value.P, d ? (FRotationMatrix::MakeFromXZ(FVector(0, 0, 1), -b.Value.R.Vector())).Rotator() : b.Value.R); }
	}
	for (const FDkSign* S : Go) Drop(S); TSharedPtr<const FDkSign> Best; double bd = 1e9; FVector2f BM; for (int32 y = -1; y <= 1; y++) for (int32 x = -1; x <= 1; x++) { const FIntPoint K = t + FIntPoint(x, y); const TSharedPtr<FDkTile> D = W->Data(K); if (D) for (const auto& S : FDkSignStore::At(K)) { const double d = FVector2D::Distance(S->EN, c); if (d > Far(*S) || d >= bd || Boards.Contains(S.Get())) continue; FVector2f m; if (!S->Spot(*D, m)) continue; Best = S; bd = d; BM = m; } }
	if (!Best || Boards.Num() > 60) return; const FIntPoint K(FMath::FloorToInt(Best->EN.X / 500), FMath::FloorToInt(Best->EN.Y / 500)); const TSharedPtr<FDkTile> D = W->Data(K); const FVector3f z = Best->Size(); FVector2f L[2]; Best->Legs(BM, L); const FVector Loc = DkGeo::ToWorld(K.X * 500.0, K.Y * 500.0, 0); auto At = [&](const FVector2f& p) { return Loc + FVector(FVector3f(p.X * 100, -p.Y * 100, D->Height(p.X, p.Y) * 100)); };
	FBoard B; B.S = Best; B.Leg = At(L[0]); B.Leg2 = At(L[1]); B.P = At(BM); B.P.Z = FMath::Max(At(L[0]).Z, At(L[1]).Z) + (z.Z + z.Y / 2) * 100; B.R = FRotator(0, -Best->Dir, 0); UTextureRenderTarget2D* T = Draw(*Best); UProceduralMeshComponent* M = NewObject<UProceduralMeshComponent>(this); M->SetCollisionEnabled(ECollisionEnabled::NoCollision); M->SetupAttachment(RootComponent); M->RegisterComponent(); const float w = z.X * 50, h = z.Y * 50; // x is the way we drive: the face looks back along it
	M->CreateMeshSection_LinearColor(0, { FVector(-6, -w, h), FVector(-6, w, h), FVector(-6, -w, -h), FVector(-6, w, -h) }, { 0, 2, 1, 1, 2, 3 }, { FVector(-1, 0, 0), FVector(-1, 0, 0), FVector(-1, 0, 0), FVector(-1, 0, 0) }, { FVector2D(0, 0), FVector2D(1, 0), FVector2D(0, 1), FVector2D(1, 1) }, TArray<FLinearColor>(), TArray<FProcMeshTangent>(), false);
	const FVector n(1, 0, 0); M->CreateMeshSection(1, { FVector(-5.5f, -w, h), FVector(-5.5f, w, h), FVector(-5.5f, -w, -h), FVector(-5.5f, w, -h) }, { 0, 1, 2, 1, 3, 2 }, { n, n, n, n }, { FVector2D(0, 0), FVector2D(1, 0), FVector2D(0, 1), FVector2D(1, 1) }, { FColor(110, 114, 116), FColor(110, 114, 116), FColor(110, 114, 116), FColor(110, 114, 116) }, {}, false);
	if (UMaterialInterface* Pl = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Vehicles/CLA/M_Plate.M_Plate"))) { UMaterialInstanceDynamic* I = UMaterialInstanceDynamic::Create(Pl, this); I->SetTextureParameterValue(TEXT("Plate"), T); M->SetMaterial(0, I); } M->SetMaterial(1, W->Mat(EDkMat::Trim)); M->SetWorldLocationAndRotation(B.P, B.R); Mesh.Add(uint64(Best.Get()), M); Pic.Add(uint64(Best.Get()), T); Boards.Add(Best.Get(), B);
}
void ADkSigns::Test(ADkPlayerController* PC, float Dt)
{ // stands 14 or 22 m before the nearest boards, one after another, then says how many there are
	static float t = 0; static int32 k = 0; static bool bShot = false, bLook = false; t += Dt; if (k > 7) return; static AActor* Cam = nullptr; if (t < 25 && !k) return; if (!Cam) { Cam = GetWorld()->SpawnActor<AActor>(); USceneComponent* R = NewObject<USceneComponent>(Cam); Cam->SetRootComponent(R); R->RegisterComponent(); UE_LOG(LogTemp, Display, TEXT("DK signs: %d boards near here"), Boards.Num()); ADkWorld* V = ADkWorld::Get(this); const FVector2D c = DkGeo::ToEN(V->View); for (int32 j = -1; j < 2; j++) for (int32 i = -1; i < 2; i++) { const FIntPoint K(FMath::FloorToInt(c.X / 500) + i, FMath::FloorToInt(c.Y / 500) + j); const TSharedPtr<FDkTile> D = V->Data(K); for (const auto& S : FDkSignStore::At(K)) { FVector2f m; UE_LOG(LogTemp, Display, TEXT("DK signs: kind %d %s %s at %.0f,%.0f, %.0f m away, class %d: %s"), S->Kind, *S->Num, *S->Name, S->EN.X, S->EN.Y, FVector2D::Distance(S->EN, c), D ? D->Class(S->EN.X - K.X * 500., S->EN.Y - K.Y * 500.) : -1, !D ? TEXT("no ground") : S->Spot(*D, m) ? TEXT("stands") : TEXT("no room")); } } }
	static TSet<const FDkSign*> Seen; ADkWorld* W = ADkWorld::Get(this); if (!bLook) { const FBoard* B = nullptr; for (const auto& b : Boards) if (!Seen.Contains(b.Key) && (!B || FVector::Dist(b.Value.P, W->View) < FVector::Dist(B->P, W->View))) B = &b.Value; if (!B) { /* go to the next one and give it time to be put up */ static float Wait = 12; static TSet<const FDkSign*> Been; if ((Wait += Dt) < 8) return; const FVector2D c = DkGeo::ToEN(W->View); const FIntPoint K0(FMath::FloorToInt(c.X / 500), FMath::FloorToInt(c.Y / 500)); const FDkSign* N = nullptr; FVector P = FVector::ZeroVector; double nd = 1e9; for (int32 j = -1; j < 2; j++) for (int32 i = -1; i < 2; i++) { const FIntPoint K = K0 + FIntPoint(i, j); const TSharedPtr<FDkTile> D = W->Data(K); if (D) for (const auto& S : FDkSignStore::At(K)) { FVector2f m; const double d = FVector2D::Distance(S->EN, c); if (d >= nd || Seen.Contains(S.Get()) || Been.Contains(S.Get()) || !S->Spot(*D, m)) continue; N = S.Get(); nd = d; P = DkGeo::ToWorld(S->EN.X, S->EN.Y, D->Height(S->EN.X - K.X * 500., S->EN.Y - K.Y * 500.) + 4); } } if (N) { Been.Add(N); Wait = 0; Cam->SetActorLocation(P); PC->SetViewTarget(Cam); return; } UE_LOG(LogTemp, Display, TEXT("DK signs: no more")); k = 8; return; } Seen.Add(B->S.Get()); const FVector f = B->R.Vector(); const FVector r = FRotator(0, B->R.Yaw + 90, 0).Vector(); const FVector p = B->P - f * (B->S->Kind < 2 ? 1100 : 550) - r * 120; Cam->SetActorLocationAndRotation(p, (B->P - p).Rotation()); PC->SetViewTarget(Cam); bLook = true; bShot = false; t = 100; UE_LOG(LogTemp, Display, TEXT("DK signs: kind %d '%s' %s, %.1f x %.1f m"), B->S->Kind, *B->S->Name, *B->S->Num, B->S->Size().X, B->S->Size().Y); return; }
	if (!bShot && t > 102.5f) { bShot = true; FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("DkTest/sign%d.png"), k), true, false); } if (static bool bHit = false; k == 1 && t > 103 && !bHit) { bHit = true; for (const auto& b : Boards) if (FVector::Dist(b.Value.P, Cam->GetActorLocation()) < 2000 && Seen.Contains(b.Key)) { FDkRam R; R.Dir = b.Value.R.Vector(); R.Vel = R.Dir * 1500; R.Pos = b.Value.Leg - R.Dir * 100 + FVector(0, 0, 60); R.Ground = float(b.Value.Leg.Z); R.Half = 90; UE_LOG(LogTemp, Display, TEXT("DK signs: hit, %.0f kg"), W->Topple(R, 220)); break; } bShot = false; t = 100; } else if (t > 103.5f) { k++; bLook = false; if (k > 7) UE_LOG(LogTemp, Display, TEXT("DK signs: test done")); }
}
