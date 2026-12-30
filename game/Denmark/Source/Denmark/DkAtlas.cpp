#include "DkAtlas.h"
#include "DkSigns.h"
#include "DkGeo.h"
#include "DkWorld.h"
#include "Async/Async.h"
#include "Dom/JsonObject.h"
#include "Engine/Texture2D.h"
#include "HAL/FileManager.h"
#include "HttpModule.h"
#include "ImageCore.h"
#include "ImageUtils.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/SecureHash.h"
#include "Serialization/JsonSerializer.h"

static constexpr double AtlasBlock = 5000; static constexpr int64 AtlasRoom = 6ll << 30; // what may stay on the disk
static FIntPoint AtlasAt(const FVector2D& P) { return FIntPoint(FMath::FloorToInt(P.X / AtlasBlock), FMath::FloorToInt(P.Y / AtlasBlock)); }
static FIntPoint AtlasOf(const FIntPoint& T) { return FIntPoint(FMath::FloorToInt(T.X / 10.0), FMath::FloorToInt(T.Y / 10.0)); }
static double AtlasDist(const FIntPoint& B, const FVector2D& P) { const double dx = FMath::Max3(B.X * AtlasBlock - P.X, 0.0, P.X - (B.X + 1) * AtlasBlock), dy = FMath::Max3(B.Y * AtlasBlock - P.Y, 0.0, P.Y - (B.Y + 1) * AtlasBlock); return FMath::Sqrt(dx * dx + dy * dy); }

FDkAtlas& FDkAtlas::Get() { static FDkAtlas A; return A; }
FDkAtlas::~FDkAtlas() { *Alive = false; }
FString FDkAtlas::Dir() { static const FString D = [] { FString P; if (FParse::Value(FCommandLine::Get(), TEXT("DkAtlasDir="), P)) return P; return FPaths::Combine(FPlatformMisc::GetEnvironmentVariable(TEXT("LOCALAPPDATA")), TEXT("Denmark/atlas")); }(); return D; }
FString FDkAtlas::FileOf(const FIntPoint& B, const FEntry& E) const { return Dir() / FString::Printf(TEXT("%d_%d_%d_%s.dkb"), DkGeo::Frame().Zone, B.X, B.Y, *E.Sha.Left(10)); }

bool FDkAtlas::Read(int32 TX, int32 TY, TArray64<uint8>& Out) const
{
	FString F; int64 o = 0; int32 n = 0; { FReadScopeLock L(Lock); const TSharedPtr<FBlock>* B = Blocks.Find(AtlasOf(FIntPoint(TX, TY))); const TPair<int64, int32>* T = B ? (*B)->Tiles.Find(FIntPoint(TX, TY)) : nullptr; if (!T) return false; F = (*B)->File; o = (*B)->Base + T->Key; n = T->Value; }
	TUniquePtr<FArchive> A(IFileManager::Get().CreateFileReader(*F, FILEREAD_Silent)); if (!A || A->TotalSize() < o + n) return false; A->Seek(o); Out.SetNumUninitialized(n); A->Serialize(Out.GetData(), n); return !A->IsError();
}
FDkAtlas::ESay FDkAtlas::Has(const FIntPoint& T) const
{
	FReadScopeLock L(Lock); const FIntPoint b = AtlasOf(T); if (const TSharedPtr<FBlock>* B = Blocks.Find(b)) return (*B)->Tiles.Contains(T) ? ESay::Here : ESay::No; return Known.Contains(b) || !bAsked && !bNone ? ESay::Coming : ESay::No;
}
FString FDkAtlas::Say() const { return FString::Printf(TEXT("atlas: %d known, %d open, %d on the way, %d fetched (%.1f MB), %d failed"), Known.Num(), Blocks.Num(), Busy.Num(), Fetched, Bytes / 1048576.0, Failed); }

void FDkAtlas::Index(const FString& S, bool bKeep)
{
	TSharedPtr<FJsonObject> J; const TSharedPtr<FJsonObject>* B = nullptr; FString u; if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(S), J) || !J || !J->TryGetObjectField(TEXT("blocks"), B)) return;
	const FString Mine = FString::FromInt(DkGeo::Frame().Zone); FWriteScopeLock L(Lock); if (J->TryGetStringField(TEXT("url"), u)) Url = u; Known.Empty();
	for (const auto& e : (*B)->Values) { FString z, r, x, y; if (!FString(*e.Key).Split(TEXT("/"), &z, &r) || z != Mine || !r.Split(TEXT("_"), &x, &y)) continue; const auto& a = e.Value->AsArray(); if (a.Num() < 2) continue; FEntry E; E.Size = int64(a[0]->AsNumber()); E.Sha = a[1]->AsString(); if (a.Num() > 2) E.Tag = a[2]->AsString(); if (a.Num() > 4) { E.Pack = a[3]->AsString(); E.At = int64(a[4]->AsNumber()); } Known.Add(FIntPoint(FCString::Atoi(*x), FCString::Atoi(*y)), E); }
	if (const TArray<TSharedPtr<FJsonValue>>* m = nullptr; J->TryGetArrayField(TEXT("main"), m) && m->Num() > 1) { Main.Size = int64((*m)[0]->AsNumber()); Main.Sha = (*m)[1]->AsString(); if (m->Num() > 2) Main.Tag = (*m)[2]->AsString(); }
	if (const TArray<TSharedPtr<FJsonValue>>* c = nullptr; J->TryGetArrayField(TEXT("chart"), c) && c->Num() > 3 && int32((*c)[3]->AsNumber()) == DkGeo::Frame().Zone)
	{ const FIntVector K(4, 0, 0); FChart R; R.E.Size = int64((*c)[0]->AsNumber()); R.E.Sha = (*c)[1]->AsString(); R.E.Tag = (*c)[2]->AsString(); if (const FChart* o = Charts.Find(K); !o || o->E.Sha != R.E.Sha) { for (auto& o2 : Charts) if (o2.Value.Tex) o2.Value.Tex->RemoveFromRoot(); Charts.Empty(); Charts.Add(K, R); } }
	if (const TSharedPtr<FJsonObject>* g = nullptr; J->TryGetObjectField(TEXT("signs"), g)) { SignFiles.Empty(); SignUrl = Url; for (const auto& e : (*g)->Values) if (const FString k(*e.Key); k == TEXT("url")) SignUrl = e.Value->AsString(); else if (e.Value->Type == EJson::Array && e.Value->AsArray().Num() > 1) { FEntry E; E.Size = int64(e.Value->AsArray()[0]->AsNumber()); E.Sha = e.Value->AsArray()[1]->AsString(); SignFiles.Add(k, E); } }
	if (bKeep) FFileHelper::SaveStringToFile(S, *(Dir() / TEXT("index.json")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM); UE_LOG(LogTemp, Display, TEXT("DK atlas: %d blocks known in zone %s"), Known.Num(), *Mine);
}
void FDkAtlas::Tick(ADkWorld* W, const FVector2D& P, const TArray<FVector2D>& Ahead)
{
	const double t = FPlatformTime::Seconds();
	if (IndexUrl.IsEmpty())
	{
		if (!FParse::Value(FCommandLine::Get(), TEXT("DkAtlas="), IndexUrl)) IndexUrl = TEXT("https://raw.githubusercontent.com/madskristiansen/gta-naestved/main/release/atlas.json"); if (IndexUrl == TEXT("no")) { bNone = true; return; }
		IFileManager::Get().MakeDirectory(*Dir(), true); if (FParse::Param(FCommandLine::Get(), TEXT("DkAtlasFresh")) && !Dir().Contains(TEXT("Local/Denmark"))) IFileManager::Get().DeleteDirectory(*Dir(), false, true), IFileManager::Get().MakeDirectory(*Dir(), true);
		FString S; if (FFileHelper::LoadFileToString(S, *(Dir() / TEXT("index.json")), FFileHelper::EHashOptions::None, FILEREAD_Silent)) Index(S, false); /* last time's, to begin with */ Tidy();
	}
	if (IndexUrl == TEXT("no")) return;
	if (!bAsked && t > Ask)
	{
		Ask = t + 60; auto R = FHttpModule::Get().CreateRequest(); R->SetURL(IndexUrl); R->SetVerb(TEXT("GET")); R->SetTimeout(20);
		R->OnProcessRequestComplete().BindLambda([this, A = Alive](FHttpRequestPtr, FHttpResponsePtr Q, bool ok) { if (!*A) return; if (!ok || !Q || Q->GetResponseCode() != 200) { bNone = true; UE_LOG(LogTemp, Display, TEXT("DK atlas: no index, code %d"), Q ? Q->GetResponseCode() : 0); return; } bAsked = true; Index(Q->GetContentAsString(), true); }); R->ProcessRequest();
	}
	if (!bMain && Main.Size && (bAsked || bNone) /* not by last time's index: it may be another one in a moment */ && !(Later.FindRef(FIntPoint(MAX_int32, 0)) > t)) { bMain = true; FetchMain(W); }
	if (bAsked || bNone) Signs(W, P); TArray<TPair<double, FIntPoint>> J; const FIntPoint c = AtlasAt(P); auto Add = [&](const FIntPoint& B, double d) { if (Known.Contains(B) && !Blocks.Contains(B) && !Busy.Contains(B) && !(Later.FindRef(B) > t) && !J.ContainsByPredicate([&](const auto& j) { return j.Value == B; })) J.Add({ d, B }); };
	for (int32 y = -2; y <= 2; y++) for (int32 x = -2; x <= 2; x++) { const FIntPoint B = c + FIntPoint(x, y); const double d = AtlasDist(B, P); if (d < 7000) Add(B, d); }
	for (int32 i = 0; i < Ahead.Num(); i++) { const FIntPoint a = AtlasAt(Ahead[i]); for (int32 y = -1; y <= 1; y++) for (int32 x = -1; x <= 1; x++) { const FIntPoint B = a + FIntPoint(x, y); const double d = AtlasDist(B, Ahead[i]); if (d < 1500) Add(B, 3000 + i * 1000 + d); } }
	J.Sort([](const auto& a, const auto& b) { return a.Key < b.Key; }); for (const auto& j : J) { if (Busy.Num() >= 3) break; Fetch(j.Value, W); }
}
void FDkAtlas::Fetch(const FIntPoint& B, TWeakObjectPtr<ADkWorld> W)
{
	const FEntry E = Known[B]; const FString F = FileOf(B, E); Busy.Add(B); if (IFileManager::Get().FileSize(*F) == E.Size) { IFileManager::Get().SetTimeStamp(*F, FDateTime::UtcNow()); Open(B, F, W); return; }
	auto R = FHttpModule::Get().CreateRequest(); R->SetURL(Url / E.Tag / (E.Pack.IsEmpty() ? FString::Printf(TEXT("%d_%d_%d.dkb"), DkGeo::Frame().Zone, B.X, B.Y) : E.Pack)); R->SetVerb(TEXT("GET")); if (!E.Pack.IsEmpty()) R->SetHeader(TEXT("Range"), FString::Printf(TEXT("bytes=%lld-%lld"), E.At, E.At + E.Size - 1)); R->SetTimeout(180); const double t0 = FPlatformTime::Seconds();
	R->OnProcessRequestComplete().BindLambda([this, A = Alive, B, E, F, W, t0](FHttpRequestPtr, FHttpResponsePtr Q, bool ok)
	{
		if (!*A) return; const int32 code = Q ? Q->GetResponseCode() : 0; auto Bad = [this, B, code](const TCHAR* Why) { Failed++; Busy.Remove(B); Later.Add(B, FPlatformTime::Seconds() + 30); UE_LOG(LogTemp, Display, TEXT("DK atlas: block %d_%d %s, code %d"), B.X, B.Y, Why, code); }; if (!ok || code != 200 && code != 206) { Bad(TEXT("not there")); return; }
		TSharedPtr<TArray<uint8>> D = MakeShared<TArray<uint8>>(); { const TArray<uint8>& c = Q->GetContent(); if (code == 200 && c.Num() >= E.At + E.Size && c.Num() > E.Size) D->Append(c.GetData() + E.At, int32(E.Size)); /* sent all of it */ else *D = c; } Fetched++; Bytes += D->Num(); UE_LOG(LogTemp, Display, TEXT("DK atlas: block %d_%d, %.1f MB in %.1f s"), B.X, B.Y, D->Num() / 1048576.0, FPlatformTime::Seconds() - t0);
		Async(EAsyncExecution::ThreadPool, [this, A, B, E, F, W, D, Bad]
		{
			uint8 h[20]; FSHA1::HashBuffer(D->GetData(), D->Num(), h); const bool good = BytesToHex(h, 20).Equals(E.Sha, ESearchCase::IgnoreCase) && FFileHelper::SaveArrayToFile(*D, *(F + TEXT(".part"))) && IFileManager::Get().Move(*F, *(F + TEXT(".part")));
			AsyncTask(ENamedThreads::GameThread, [this, A, B, F, W, good, Bad] { if (!*A) return; if (good) Open(B, F, W); else Bad(TEXT("damaged or not saved")); });
		});
	}); R->ProcessRequest();
}
void FDkAtlas::FetchMain(TWeakObjectPtr<ADkWorld> W)
{
	const FString F = Dir() / TEXT("main_") + Main.Sha.Left(10) + TEXT(".json.gz"); if (IFileManager::Get().FileSize(*F) == Main.Size) { OpenMain(F, W); return; } auto R = FHttpModule::Get().CreateRequest(); R->SetURL(Url / Main.Tag / TEXT("main.json.gz")); R->SetVerb(TEXT("GET")); R->SetTimeout(180);
	R->OnProcessRequestComplete().BindLambda([this, A = Alive, F, W](FHttpRequestPtr, FHttpResponsePtr Q, bool ok) { if (!*A) return; uint8 h[20]; if (ok && Q && Q->GetResponseCode() == 200) { FSHA1::HashBuffer(Q->GetContent().GetData(), Q->GetContent().Num(), h); if (BytesToHex(h, 20).Equals(Main.Sha, ESearchCase::IgnoreCase) && FFileHelper::SaveArrayToFile(Q->GetContent(), *F)) { OpenMain(F, W); return; } } bMain = false; Later.Add(FIntPoint(MAX_int32, 0), FPlatformTime::Seconds() + 60); UE_LOG(LogTemp, Display, TEXT("DK atlas: no main roads, code %d"), Q ? Q->GetResponseCode() : 0); }); R->ProcessRequest();
}
void FDkAtlas::Signs(TWeakObjectPtr<ADkWorld> W, const FVector2D& P)
{
	if (DkGeo::Frame().Zone != 32) return; for (const auto& e : SignFiles)
	{
		TArray<FString> k; e.Key.ParseIntoArray(k, TEXT("_")); if (k.Num() < 3 || SignHave.Contains(e.Key) || SignLater.FindRef(e.Key) > FPlatformTime::Seconds()) continue; const double x = FCString::Atoi(*k[0]) * 50000., y = FCString::Atoi(*k[1]) * 50000.; if (P.X < x - 8000 || P.X > x + 58000 || P.Y < y - 8000 || P.Y > y + 58000) continue;
		const FString Key = e.Key, Sha = e.Value.Sha, F = Dir() / TEXT("signs_") + Sha.Left(16) + TEXT(".dkb"); SignHave.Add(Key); if (IFileManager::Get().FileSize(*F) == e.Value.Size) { IFileManager::Get().SetTimeStamp(*F, FDateTime::UtcNow()); OpenSigns(Sha, nullptr, F, W); continue; }
		auto R = FHttpModule::Get().CreateRequest(); R->SetURL(SignUrl / Sha.Left(12) / TEXT("32_") + Key + TEXT(".dkb")); R->SetVerb(TEXT("GET")); R->SetTimeout(60); R->OnProcessRequestComplete().BindLambda([this, A = Alive, Key, Sha, F, W](FHttpRequestPtr, FHttpResponsePtr Q, bool ok) { if (!*A) return; if (ok && Q && Q->GetResponseCode() == 200) { OpenSigns(Sha, MakeShared<TArray<uint8>>(Q->GetContent()), F, W); return; } SignHave.Remove(Key); SignLater.Add(Key, FPlatformTime::Seconds() + 60); UE_LOG(LogTemp, Display, TEXT("DK atlas: no signs %s, code %d"), *Key, Q ? Q->GetResponseCode() : 0); }); R->ProcessRequest();
	}
}
void FDkAtlas::OpenSigns(const FString& Sha, TSharedPtr<TArray<uint8>> D, const FString& F, TWeakObjectPtr<ADkWorld> W)
{
	Async(EAsyncExecution::ThreadPool, [this, A = Alive, Sha, D, F, W]() mutable
	{
		const bool bNew = D.IsValid(); if (!bNew) { D = MakeShared<TArray<uint8>>(); FFileHelper::LoadFileToArray(*D, *F, FILEREAD_Silent); } uint8 h[20]; FSHA1::HashBuffer(D->GetData(), D->Num(), h); TSharedPtr<FJsonObject> J; const bool ok = D->Num() > 8 && BytesToHex(h, 20).Equals(Sha, ESearchCase::IgnoreCase) && !FMemory::Memcmp(D->GetData(), "DKS1", 4) && DkGeo::GzJson(D->GetData() + 8, D->Num() - 8, J); if (!ok) { IFileManager::Get().Delete(*F, false, true, true); UE_LOG(LogTemp, Display, TEXT("DK atlas: signs %s are damaged"), *Sha.Left(12)); return; } if (bNew) FFileHelper::SaveArrayToFile(*D, *F);
		TSharedPtr<TArray<FIntPoint>> T = MakeShared<TArray<FIntPoint>>(); FDkSignStore::Read(J, *T); AsyncTask(ENamedThreads::GameThread, [A, T, W] { if (!*A) return; UE_LOG(LogTemp, Display, TEXT("DK atlas: signs in %d tiles"), T->Num()); if (ADkWorld* S = W.Get()) for (const FIntPoint& K : *T) S->Again(FVector2D(K.X * 500. + 250, K.Y * 500. + 250)); }); // their posts are part of the ground that is there already
	});
}
void FDkAtlas::OpenMain(const FString& F, TWeakObjectPtr<ADkWorld> W)
{
	Async(EAsyncExecution::ThreadPool, [this, A = Alive, F, W] { TSharedPtr<FJsonObject> J; TSharedPtr<FDkNavPart> N = MakeShared<FDkNavPart>(); if (DkGeo::LoadGzJson(F, J)) N->ReadFar(J); AsyncTask(ENamedThreads::GameThread, [this, A, N, W] { if (!*A) return; const double t = FPlatformTime::Seconds(); if (ADkWorld* S = W.Get()) S->Nav.AddFar(*N); UE_LOG(LogTemp, Display, TEXT("DK atlas: %d main roads and %d towns of the large map, joined in %.0f ms"), N->Edges.Num(), N->Places.Num(), (FPlatformTime::Seconds() - t) * 1000); }); });
}
UTexture2D* FDkAtlas::Chart(int32 Z, int32 X, int32 Y)
{ // asked for every frame while the map is open: what is looked at is fetched, and what has not been looked at for longest is let go
	const FIntVector K(Z, X, Y); FChart* C = Charts.Find(K); if (!C) return nullptr; const double t = FPlatformTime::Seconds(); C->Used = t; if (C->Tex || C->bBusy || C->Later > t || ChartBusy >= 6) return C->Tex; C->bBusy = true; ChartBusy++;
	const FString F = Dir() / TEXT("chart_") + C->E.Sha.Left(16) + TEXT(".dkb"), Sha = C->E.Sha; const int64 Size = C->E.Size; if (IFileManager::Get().FileSize(*F) == Size) { IFileManager::Get().SetTimeStamp(*F, FDateTime::UtcNow()); OpenChart(K, Sha, nullptr, F); return nullptr; }
	auto R = FHttpModule::Get().CreateRequest(); R->SetURL(Url / Sha.Left(12) / FString::Printf(TEXT("c%d_%d_%d.dkb"), Z, X, Y)); R->SetVerb(TEXT("GET")); R->SetTimeout(30);
	R->OnProcessRequestComplete().BindLambda([this, A = Alive, K, Sha, F](FHttpRequestPtr, FHttpResponsePtr Q, bool ok) { if (!*A) return; if (ok && Q && Q->GetResponseCode() == 200) { OpenChart(K, Sha, MakeShared<TArray<uint8>>(Q->GetContent()), F); return; } ChartBusy--; if (FChart* c = Charts.Find(K)) { c->bBusy = false; c->Later = FPlatformTime::Seconds() + (Q && Q->GetResponseCode() == 503 ? 2 : 15); } UE_LOG(LogTemp, Display, TEXT("DK atlas: no picture %d %d_%d, code %d"), K.X, K.Y, K.Z, Q ? Q->GetResponseCode() : 0); }); R->ProcessRequest(); return nullptr;
}
void FDkAtlas::OpenChart(const FIntVector& K, const FString& Sha, TSharedPtr<TArray<uint8>> D, const FString& F)
{
	Async(EAsyncExecution::ThreadPool, [this, A = Alive, K, Sha, D, F]() mutable
	{
		const bool bNew = D.IsValid(); if (!bNew) { D = MakeShared<TArray<uint8>>(); FFileHelper::LoadFileToArray(*D, *F, FILEREAD_Silent); } uint8 h[20]; FSHA1::HashBuffer(D->GetData(), D->Num(), h); TSharedPtr<FImage> I = MakeShared<FImage>(); TSharedPtr<FJsonObject> J;
		bool ok = D->Num() > 8 && BytesToHex(h, 20).Equals(Sha, ESearchCase::IgnoreCase) && !FMemory::Memcmp(D->GetData(), "DKC1", 4);
		if (ok) { const int64 n = *reinterpret_cast<const uint32*>(D->GetData() + 4); ok = 8 + n < D->Num() && DkGeo::GzJson(D->GetData() + 8, n, J) && J && FImageUtils::DecompressImage(D->GetData() + 8 + n, D->Num() - 8 - n, *I); if (ok) I->ChangeFormat(ERawImageFormat::BGRA8, EGammaSpace::sRGB); }
		if (ok && bNew) FFileHelper::SaveArrayToFile(*D, *F); if (!ok && !bNew) IFileManager::Get().Delete(*F, false, true, true);
		AsyncTask(ENamedThreads::GameThread, [this, A, K, Sha, I, J, ok]
		{
			if (!*A) return; ChartBusy--; FChart* C = Charts.Find(K); if (!C || C->E.Sha != Sha) return; /* another list since */ C->bBusy = false; if (!ok) { C->Later = FPlatformTime::Seconds() + 15; UE_LOG(LogTemp, Display, TEXT("DK atlas: picture %d %d_%d is damaged"), K.X, K.Y, K.Z); return; }
			UTexture2D* T = FImageUtils::CreateTexture2DFromImage(*I); if (!T) { C->Later = MAX_dbl; return; } T->AddressX = T->AddressY = TA_Clamp; T->Filter = TF_Bilinear; T->NeverStream = true; T->UpdateResource(); T->AddToRoot(); C->Tex = T; C->Used = FPlatformTime::Seconds(); Charted++;
			if (const TSharedPtr<FJsonObject>* S = nullptr; J->TryGetObjectField(TEXT("kids"), S)) for (const auto& e : (*S)->Values) { FString x, y; if (!FString(*e.Key).Split(TEXT("_"), &x, &y)) continue; const auto& a = e.Value->AsArray(); if (a.Num() < 2) continue; const FIntVector k(K.X - 1, FCString::Atoi(*x), FCString::Atoi(*y)); if (Charts.Contains(k)) continue; FChart N; N.E.Size = int64(a[0]->AsNumber()); N.E.Sha = a[1]->AsString(); Charts.Add(k, N); }
			int32 n = 0; for (const auto& e : Charts) n += e.Value.Tex != nullptr; while (n > 60) { FChart* o = nullptr; for (auto& e : Charts) if (e.Value.Tex && (!o || e.Value.Used < o->Used)) o = &e.Value; if (!o || o->Used > FPlatformTime::Seconds() - 1) break; o->Tex->RemoveFromRoot(); o->Tex = nullptr; n--; }
		});
	});
}
void FDkAtlas::Open(const FIntPoint& B, const FString& F, TWeakObjectPtr<ADkWorld> W)
{
	Async(EAsyncExecution::ThreadPool, [this, A = Alive, B, F, W]
	{
		TSharedPtr<FBlock> K = MakeShared<FBlock>(); TSharedPtr<FDkNavPart> N = MakeShared<FDkNavPart>(); bool ok = false; TArray64<uint8> D; const double t = FPlatformTime::Seconds();
		if (FFileHelper::LoadFileToArray(D, *F, FILEREAD_Silent) && D.Num() > 8 && !FMemory::Memcmp(D.GetData(), "DKB1", 4))
		{
			const uint32 n = *reinterpret_cast<const uint32*>(D.GetData() + 4); TSharedPtr<FJsonObject> H; K->File = F; K->Base = 8 + n;
			auto Part = [&](const TCHAR* Q) { TSharedPtr<FJsonObject> O; const TArray<TSharedPtr<FJsonValue>>* a = nullptr; if (H->TryGetArrayField(Q, a) && a->Num() == 2) { const int64 o = K->Base + int64((*a)[0]->AsNumber()), l = int64((*a)[1]->AsNumber()); if (o + l <= D.Num()) DkGeo::GzJson(D.GetData() + o, l, O); } return O; };
			if (K->Base <= D.Num() && DkGeo::GzJson(D.GetData() + 8, n, H)) { for (const auto& e : H->GetObjectField(TEXT("tiles"))->Values) { FString x, y; if (FString(*e.Key).Split(TEXT("_"), &x, &y)) K->Tiles.Add(FIntPoint(FCString::Atoi(*x), FCString::Atoi(*y)), { int64(e.Value->AsArray()[0]->AsNumber()), int32(e.Value->AsArray()[1]->AsNumber()) }); } N->Read(Part(TEXT("nav")), Part(TEXT("find"))); for (const auto& e : K->Tiles) N->Tiles.Add(e.Key); ok = true; }
		}
		const double ms = (FPlatformTime::Seconds() - t) * 1000;
		AsyncTask(ENamedThreads::GameThread, [this, A, B, K, N, W, ok, ms, F]
		{
			if (!*A) return; Busy.Remove(B); if (!ok) { Failed++; Later.Add(B, FPlatformTime::Seconds() + 30); IFileManager::Get().Delete(*F, false, true, true); UE_LOG(LogTemp, Display, TEXT("DK atlas: block %d_%d cannot be read"), B.X, B.Y); return; }
			{ FWriteScopeLock L(Lock); Blocks.Add(B, K); } const double t1 = FPlatformTime::Seconds(); if (ADkWorld* S = W.Get()) { S->Nav.Add(*N); S->Arrived(N->Tiles); } DkGeo::AddTowns(N->Towns);
			UE_LOG(LogTemp, Display, TEXT("DK atlas: block %d_%d open, %d tiles, %d roads, read %.0f ms, joined %.1f ms; %s"), B.X, B.Y, K->Tiles.Num(), N->Edges.Num(), ms, (FPlatformTime::Seconds() - t1) * 1000, *Say());
		});
	});
}
void FDkAtlas::Tidy()
{ // what was not used for longest goes first
	struct FOld { FString F; int64 S; FDateTime T; }; TArray<FOld> L; int64 sum = 0; TArray<FString> N; IFileManager::Get().FindFiles(N, *(Dir() / TEXT("*.dkb")), true, false); for (const FString& n : N) { const FString f = Dir() / n; const FFileStatData d = IFileManager::Get().GetStatData(*f); L.Add({ f, d.FileSize, d.ModificationTime }); sum += d.FileSize; }
	L.Sort([](const FOld& a, const FOld& b) { return a.T < b.T; }); for (const FOld& o : L) { if (sum < AtlasRoom) break; if (IFileManager::Get().Delete(*o.F, false, true, true)) sum -= o.S; }
}
