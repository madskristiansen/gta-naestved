#include "DkUpdate.h"
#include "DkGame.h"
#include "EngineUtils.h"
#include "TimerManager.h"
#include "Dom/JsonObject.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Misc/Compression.h"
#include "Misc/SecureHash.h"
#include "Async/Async.h"
#include "HAL/PlatformFileManager.h"
#include "GenericPlatform/GenericPlatformFile.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

static const TCHAR* REPO = TEXT("https://github.com/madskristiansen/gta-naestved/releases/");
FString ADkUpdate::Root() { return FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / TEXT("..")); }
FString ADkUpdate::Dir() { return Root() / TEXT("Update"); }
static TSharedPtr<FJsonObject> Json(const FString& S) { TSharedPtr<FJsonObject> J; FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(S), J); return J; }
static TSharedPtr<FJsonObject> Mine() { FString S; FFileHelper::LoadFileToString(S, *(FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / TEXT("..")) / TEXT("version.json")), FFileHelper::EHashOptions::None, FILEREAD_Silent); return S.IsEmpty() ? nullptr : Json(S); }
FString ADkUpdate::Version() { static const FString V = [] { const auto J = Mine(); FString v; if (J) J->TryGetStringField(TEXT("version"), v); return v; }(); return V; }
static FString Heard; // the address that came with the last answer
static FString Plain(const TSharedPtr<FJsonObject>& J) { FString s; if (J) J->TryGetStringField(TEXT("server"), s); if (s.Len() > 80) return FString(); for (TCHAR c : s) if (c > 127 || !FChar::IsAlnum(c) && c != '.' && c != '-' && c != ':') return FString(); return s; }
FString ADkUpdate::Server() { static const FString Test = [] { FString s; FParse::Value(FCommandLine::Get(), TEXT("DkWorld="), s); return s; }(); if (!Test.IsEmpty()) return Test; if (!Heard.IsEmpty()) return Heard; static const FString Own = Plain(Mine()); return Own; }
void ADkUpdate::BeginPlay()
{
	Super::BeginPlay(); bAuto = FParse::Param(FCommandLine::Get(), TEXT("DkUpdate")); if (Version().IsEmpty() || FParse::Param(FCommandLine::Get(), TEXT("unattended")) && !bAuto) return; IFileManager::Get().DeleteDirectory(*Dir(), false, true); Check(true); bShow = true; bQuietStart = true; GetWorldTimerManager().SetTimer(Again, FTimerDelegate::CreateWeakLambda(this, [this] { Check(false); }), 1200, true);
}
ADkUpdate* ADkUpdate::Get(const UObject* C) { for (TActorIterator<ADkUpdate> I(C->GetWorld()); I; ++I) return *I; return nullptr; }
void ADkUpdate::Tell(const FString& S) { if (auto* PC = Cast<ADkPlayerController>(GetWorld()->GetFirstPlayerController())) { PC->Toast = S; PC->ToastT = 4; } }
void ADkUpdate::Check(bool bAsk)
{
	if (bBusy || Box || bAsking) return; bQuietStart = false; bShow = bAsk; if (FParse::Value(FCommandLine::Get(), TEXT("DkUpdateDir="), Local)) { FString T; if (FFileHelper::LoadFileToString(T, *(Local / TEXT("version.json")))) Got(T); return; } if (Version().IsEmpty()) { if (bAsk) Tell(TEXT("Denne udgave kan ikke opdateres")); return; } bAsking = true; auto R = FHttpModule::Get().CreateRequest(); R->SetURL(FString(REPO) + TEXT("latest/download/version.json")); R->SetVerb(TEXT("GET")); R->SetTimeout(20); TWeakObjectPtr<ADkUpdate> Me(this);
	R->OnProcessRequestComplete().BindLambda([Me](FHttpRequestPtr, FHttpResponsePtr A, bool ok) { if (!Me.IsValid()) return; Me->bAsking = false; if (!ok || !A || A->GetResponseCode() != 200) { UE_LOG(LogTemp, Display, TEXT("DK update: no answer (%d)"), A ? A->GetResponseCode() : 0); if (Me->bShow && !Me->bQuietStart) Me->Tell(TEXT("Kan ikke f\u00e5 svar om nye versioner")); return; } Me->Got(A->GetContentAsString()); }); R->ProcessRequest();
}
void ADkUpdate::EndPlay(const EEndPlayReason::Type R) { if (Req) { Req->OnProcessRequestComplete().Unbind(); Req->CancelRequest(); } Close(); Super::EndPlay(R); }
void ADkUpdate::Got(const FString& Text)
{
	const auto N = Json(Text), O = Mine(); if (const FString s = Plain(N); !s.IsEmpty()) Heard = s; int32 n = 0, o = 0; const TArray<TSharedPtr<FJsonValue>>* P; if (!N || !O || !N->TryGetNumberField(TEXT("build"), n) || !O->TryGetNumberField(TEXT("build"), o) || !N->TryGetArrayField(TEXT("parts"), P)) return; UE_LOG(LogTemp, Display, TEXT("DK update: this is build %d, newest is %d"), o, n); if (n <= o) { if (bShow && !bQuietStart) Tell(FString::Printf(TEXT("Du har den nyeste version (%s)"), *Version())); return; } Todo.Reset(); Full.Reset(); Total = 0;
	TMap<FString, FString> Have; const TArray<TSharedPtr<FJsonValue>>* Q; if (O->TryGetArrayField(TEXT("parts"), Q)) for (const auto& v : *Q) Have.Add(v->AsObject()->GetStringField(TEXT("name")), v->AsObject()->GetStringField(TEXT("tree")));
	for (const auto& v : *P)
	{ // only parts that changed, and only files from our own releases with plain names
		const auto& p = v->AsObject(); FPart F; FString Tree; if (!p || !p->TryGetStringField(TEXT("name"), F.Name) || !p->TryGetStringField(TEXT("url"), F.Url) || !p->TryGetStringField(TEXT("sha256"), F.Sha) || !p->TryGetStringField(TEXT("tree"), Tree)) return; double s = 0; p->TryGetNumberField(TEXT("size"), s); F.Size = int64(s); for (TCHAR c : F.Name) if (!FChar::IsAlnum(c) && c != '.' && c != '-') return; if (!F.Url.StartsWith(FString(REPO) + TEXT("download/")) || F.Url.Contains(TEXT("..")) || F.Sha.Len() != 64) return; if (Have.FindRef(F.Name) == Tree) continue; Full.Add(F.Name, F);
		if (const TArray<TSharedPtr<FJsonValue>>* H; N->TryGetArrayField(TEXT("patches"), H)) for (const auto& h : *H) { const auto& q = h->AsObject(); FPart G; double z = 0; if (!q || !q->TryGetStringField(TEXT("name"), G.Part) || G.Part != F.Name || !q->TryGetStringField(TEXT("from"), G.From) || G.From != Have.FindRef(F.Name) || !q->TryGetStringField(TEXT("file"), G.Name) || !q->TryGetStringField(TEXT("url"), G.Url) || !q->TryGetNumberField(TEXT("size"), z)) continue; G.Size = int64(z); bool fine = G.Url.StartsWith(FString(REPO) + TEXT("download/")) && !G.Url.Contains(TEXT("..")); for (TCHAR c : G.Name) fine &= FChar::IsAlnum(c) || c == '.' || c == '-'; if (fine && G.Size < F.Size) F = G; }
		Todo.Add(F); Total += F.Size;
	}
	NewText = Text; N->TryGetStringField(TEXT("version"), NewVersion); N->TryGetStringField(TEXT("notes"), Notes); UE_LOG(LogTemp, Display, TEXT("DK update: %s offered, %d parts, %.0f MB"), *NewVersion, Todo.Num(), Total / 1e6); if (bShow) Ask(); if (bAuto) Load();
}
void ADkUpdate::Ask()
{
	if (!GEngine->GameViewport || Box) return; const FSlateFontInfo F = FCoreStyle::GetDefaultFontStyle("Regular", 15), B = FCoreStyle::GetDefaultFontStyle("Bold", 19); TWeakObjectPtr<ADkUpdate> Me(this); auto Btn = [&](const TCHAR* L, TFunction<void()> Do) { return SNew(SButton).ContentPadding(FMargin(18, 9)).Visibility_Lambda([Me] { return Me.IsValid() && Me->bBusy ? EVisibility::Collapsed : EVisibility::Visible; }).OnClicked_Lambda([Do] { Do(); return FReply::Handled(); })[SNew(STextBlock).Font(F).Text(FText::FromString(L))]; }; Line = FString::Printf(TEXT("%.0f MB skal hentes. Spillet genstarter bagefter."), FMath::Max(1., Total / 1e6));
	SAssignNew(Box, SBox).HAlign(HAlign_Center).VAlign(VAlign_Center)[SNew(SBox).WidthOverride(560)[SNew(SBorder).Padding(26).BorderImage(FCoreStyle::Get().GetBrush("GenericWhiteBox")).BorderBackgroundColor(FLinearColor(.02f, .025f, .03f, .96f))[SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()[SNew(STextBlock).Font(B).Text(FText::FromString(FString::Printf(TEXT("Version %s er klar. Vil du opdatere?"), *NewVersion)))]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 14)[SNew(STextBlock).Font(F).AutoWrapText(true).ColorAndOpacity(FLinearColor(.75f, .78f, .82f)).Text(FText::FromString(Notes.Left(500)))]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 16)[SNew(STextBlock).Font(F).Text_Lambda([Me] { return FText::FromString(Me.IsValid() ? Me->Line : FString()); })]
		+ SVerticalBox::Slot().AutoHeight()[SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 12, 0)[Btn(TEXT("Opdat\u00e9r nu"), [Me] { if (Me.IsValid()) Me->Load(); })] + SHorizontalBox::Slot().AutoWidth()[Btn(TEXT("Ikke nu"), [Me] { if (Me.IsValid()) Me->Close(); })]]]]];
	GEngine->GameViewport->AddViewportWidgetContent(Box.ToSharedRef(), 50); if (APlayerController* PC = GetWorld()->GetFirstPlayerController()) { PC->SetInputMode(FInputModeUIOnly()); PC->bShowMouseCursor = true; }
}
void ADkUpdate::Close() { if (!Box) return; if (GEngine && GEngine->GameViewport) GEngine->GameViewport->RemoveViewportWidgetContent(Box.ToSharedRef()); Box.Reset(); if (APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr) { PC->SetInputMode(FInputModeGameOnly()); PC->bShowMouseCursor = false; } }
void ADkUpdate::Fail(const TCHAR* Why) { bBusy = false; Line = Why; UE_LOG(LogTemp, Display, TEXT("DK update failed: %s"), Why); IFileManager::Get().DeleteDirectory(*Dir(), false, true); }
void ADkUpdate::Load()
{
	if (!bBusy) { bBusy = true; At = 0; Done = 0; IFileManager::Get().DeleteDirectory(*Dir(), false, true); IFileManager::Get().MakeDirectory(*Dir(), true); } if (At >= Todo.Num()) { Finish(); return; } const FPart& P = Todo[At]; const FString To = Dir() / P.Name;
	if (!Local.IsEmpty()) { Next(IFileManager::Get().Copy(*To, *(Local / P.Name)) == COPY_OK); return; } // test: a release in a folder
	FArchive* W = IFileManager::Get().CreateFileWriter(*To); if (!W) { Fail(TEXT("Kan ikke skrive i spillets mappe.")); return; } TSharedRef<FArchive> S = MakeShareable(W); Req = FHttpModule::Get().CreateRequest(); Req->SetURL(P.Url); Req->SetVerb(TEXT("GET")); Req->SetTimeout(7200); Req->SetResponseBodyReceiveStream(S); TWeakObjectPtr<ADkUpdate> Me(this);
	Req->OnRequestProgress64().BindLambda([Me](FHttpRequestPtr, uint64, uint64 n) { if (Me.IsValid()) Me->Line = FString::Printf(TEXT("Henter %.0f af %.0f MB"), (Me->Done + int64(n)) / 1e6, Me->Total / 1e6); });
	Req->OnProcessRequestComplete().BindLambda([Me, S](FHttpRequestPtr, FHttpResponsePtr A, bool ok) { S->Close(); if (Me.IsValid()) Me->Next(ok && A && A->GetResponseCode() == 200); }); Req->ProcessRequest();
}
void ADkUpdate::Next(bool bGot)
{
	const FPart p = Todo[At]; const FString F = Dir() / p.Name; bGot = bGot && IFileManager::Get().FileSize(*F) == p.Size;
	auto Whole = [this, p](const FString& Why) { UE_LOG(LogTemp, Display, TEXT("DK update: patch %s not usable (%s), fetching the whole part"), *p.Name, *Why); IFileManager::Get().Delete(*(Dir() / p.Name)); Total += Full[p.Part].Size - p.Size; Todo[At] = Full[p.Part]; Load(); };
	if (!bGot) { if (p.Part.IsEmpty()) Fail(TEXT("Hentningen mislykkedes. Pr\u00f8v igen senere.")); else Whole(TEXT("download")); return; } if (p.Part.IsEmpty()) { Done += p.Size; At++; Load(); return; }
	Line = TEXT("Bygger den nye version..."); TWeakObjectPtr<ADkUpdate> Me(this); const FString R = Root(), To = Dir() / TEXT("new-") + p.Part, New = Dir() / TEXT("new");
	Async(EAsyncExecution::Thread, [=] { const double t = FPlatformTime::Seconds(); const FString Why = Apply(F, R, To); const double s = FPlatformTime::Seconds() - t; AsyncTask(ENamedThreads::GameThread, [=]
	{
		ADkUpdate* U = Me.Get(); if (!U) return; IFileManager& M = IFileManager::Get(); if (!Why.IsEmpty()) { M.DeleteDirectory(*To, false, true); Whole(Why); return; }
		TArray<FString> L; M.FindFilesRecursive(L, *To, TEXT("*"), true, false); for (const FString& f : L) if (!M.Move(*(New / f.RightChop(To.Len() + 1)), *f)) { M.DeleteDirectory(*To, false, true); Whole(TEXT("move")); return; } M.DeleteDirectory(*To, false, true); M.Delete(*F);
		FFileHelper::SaveStringToFile(p.Part + TEXT("|") + p.From + LINE_TERMINATOR, *(Dir() / TEXT("patched.txt")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM, &M, FILEWRITE_Append); UE_LOG(LogTemp, Display, TEXT("DK update: %s built from a %.1f MB patch, %d files, %.1f s"), *p.Part, p.Size / 1e6, L.Num(), s); U->Done += p.Size; U->At++; U->Load();
	}); });
}
FString ADkUpdate::Apply(const FString& Patch, const FString& Root, const FString& To)
{ // format: release/delta.py
	IPlatformFile& PF = FPlatformFileManager::Get().GetPlatformFile(); TUniquePtr<IFileHandle> P(PF.OpenRead(*Patch)); char Id[4]; uint32 z[2]; if (!P || !P->Read((uint8*)Id, 4) || FMemory::Memcmp(Id, "DKP1", 4) || !P->Read((uint8*)z, 8) || z[0] > 64000000 || z[1] > 256000000) return TEXT("not a patch");
	TArray<uint8> C, H; C.SetNumUninitialized(z[0]); H.SetNumUninitialized(z[1]); if (!P->Read(C.GetData(), z[0]) || !FCompression::UncompressMemory(NAME_Zlib, H.GetData(), z[1], C.GetData(), z[0])) return TEXT("header"); const FUTF8ToTCHAR T((const ANSICHAR*)H.GetData(), H.Num()); TSharedPtr<FJsonObject> J = Json(FString(T.Length(), T.Get())); const TArray<TSharedPtr<FJsonValue>>*Old, *Files; if (!J || !J->TryGetArrayField(TEXT("old"), Old) || !J->TryGetArrayField(TEXT("files"), Files)) return TEXT("header text");
	TArray<uint8> B; int32 b = 0; auto Take = [&](uint8* D, int64 n) { while (n > 0) { if (b >= B.Num()) { if (!P->Read((uint8*)z, 8) || z[0] > 2000000 || z[1] > 1048576 || !z[1]) return false; C.SetNumUninitialized(z[0]); B.SetNumUninitialized(z[1]); if (!P->Read(C.GetData(), z[0]) || !FCompression::UncompressMemory(NAME_Zlib, B.GetData(), z[1], C.GetData(), z[0])) return false; b = 0; } const int32 k = int32(FMath::Min<int64>(n, B.Num() - b)); FMemory::Memcpy(D, &B[b], k); D += k; b += k; n -= k; } return true; };
	auto Safe = [](const FString& f) { return !f.IsEmpty() && !f.Contains(TEXT("..")) && !f.Contains(TEXT(":")) && f[0] != '/' && f[0] != '\\'; }; TMap<int32, TUniquePtr<IFileHandle>> Src; TArray<uint8> X, Y; X.SetNumUninitialized(1 << 20); Y.SetNumUninitialized(1 << 20);
	for (const auto& v : *Files)
	{
		const auto& O = v->AsObject(); const FString N = O->GetStringField(TEXT("p")); if (!Safe(N)) return TEXT("name"); const bool add = O->HasField(TEXT("add")); PF.CreateDirectoryTree(*FPaths::GetPath(To / N)); TUniquePtr<IFileHandle> W(PF.OpenWrite(*(To / N))); if (!W) return TEXT("cannot write ") + N; FSHA1 S; const auto& Op = O->GetArrayField(TEXT("ops"));
		for (int32 i = 0; i + 2 < Op.Num(); i += 3)
		{
			const int32 f = int32(Op[i]->AsNumber()); int64 o = int64(Op[i + 1]->AsNumber()), n = int64(Op[i + 2]->AsNumber()); IFileHandle* R = nullptr;
			if (f >= 0) { if (!Src.Contains(f)) { if (!Old->IsValidIndex(f) || !Safe((*Old)[f]->AsString())) return TEXT("old name"); Src.Add(f, TUniquePtr<IFileHandle>(PF.OpenRead(*(Root / (*Old)[f]->AsString()), true))); } R = Src[f].Get(); if (!R || o < 0 || o + n > R->Size() || !R->Seek(o)) return TEXT("missing ") + (*Old)[f]->AsString(); }
			for (; n > 0;) { const int64 k = FMath::Min<int64>(n, X.Num()); if (R && !R->Read(X.GetData(), k)) return TEXT("reading"); if (!R || add) { if (!Take(Y.GetData(), k)) return TEXT("patch data"); if (R) for (int64 q = 0; q < k; q++) X[q] += Y[q]; else FMemory::Memcpy(X.GetData(), Y.GetData(), k); } S.Update(X.GetData(), k); if (!W->Write(X.GetData(), k)) return TEXT("writing"); n -= k; }
		}
		W->Flush(); W.Reset(); S.Final(); uint8 D[20]; S.GetHash(D); if (!BytesToHex(D, 20).Equals(O->GetStringField(TEXT("sha1")), ESearchCase::IgnoreCase)) return TEXT("checksum of ") + N;
	}
	return FString();
}
void ADkUpdate::Finish()
{
	Line = TEXT("Installerer..."); Req.Reset(); if (!FFileHelper::SaveStringToFile(NewText, *(Dir() / TEXT("version.json")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM)) { Fail(TEXT("Kan ikke skrive i spillets mappe.")); return; } FString Pw = FPlatformMisc::GetEnvironmentVariable(TEXT("SystemRoot")) / TEXT("System32/WindowsPowerShell/v1.0/powershell.exe"); FPaths::MakePlatformFilename(Pw); FString S = Root() / TEXT("Update.ps1"); FPaths::MakePlatformFilename(S);
	FProcHandle H = FPlatformProcess::CreateProc(*Pw, *FString::Printf(TEXT("-NoProfile -ExecutionPolicy Bypass -File \"%s\" -GamePid %u%s"), *S, FPlatformProcess::GetCurrentProcessId(), bAuto ? TEXT(" -NoStart") : TEXT("")), false, true, false, nullptr, 0, nullptr, nullptr /* not detached: Windows PowerShell quits at once without a console */); if (!H.IsValid()) { Fail(TEXT("Opdateringen kunne ikke startes.")); return; } UE_LOG(LogTemp, Display, TEXT("DK update: handing over")); FPlatformMisc::RequestExit(false);
}
