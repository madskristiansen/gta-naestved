#include "DkUpdate.h"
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
void ADkUpdate::BeginPlay()
{
	Super::BeginPlay(); bAuto = FParse::Param(FCommandLine::Get(), TEXT("DkUpdate")); FString Url = FString(REPO) + TEXT("latest/download/version.json"); if (Version().IsEmpty() || FParse::Param(FCommandLine::Get(), TEXT("unattended")) && !bAuto) return; IFileManager::Get().DeleteDirectory(*Dir(), false, true); auto R = FHttpModule::Get().CreateRequest(); R->SetURL(Url); R->SetVerb(TEXT("GET")); R->SetTimeout(20); TWeakObjectPtr<ADkUpdate> Me(this);
	R->OnProcessRequestComplete().BindLambda([Me](FHttpRequestPtr, FHttpResponsePtr A, bool ok) { if (!Me.IsValid()) return; if (!ok || !A || A->GetResponseCode() != 200) { UE_LOG(LogTemp, Display, TEXT("DK update: no answer (%d)"), A ? A->GetResponseCode() : 0); return; } Me->Got(A->GetContentAsString()); }); R->ProcessRequest();
}
void ADkUpdate::EndPlay(const EEndPlayReason::Type R) { if (Req) { Req->OnProcessRequestComplete().Unbind(); Req->CancelRequest(); } Close(); Super::EndPlay(R); }
void ADkUpdate::Got(const FString& Text)
{
	const auto N = Json(Text), O = Mine(); int32 n = 0, o = 0; const TArray<TSharedPtr<FJsonValue>>* P; if (!N || !O || !N->TryGetNumberField(TEXT("build"), n) || !O->TryGetNumberField(TEXT("build"), o) || !N->TryGetArrayField(TEXT("parts"), P)) return; UE_LOG(LogTemp, Display, TEXT("DK update: this is build %d, newest is %d"), o, n); if (n <= o) return;
	TMap<FString, FString> Have; const TArray<TSharedPtr<FJsonValue>>* Q; if (O->TryGetArrayField(TEXT("parts"), Q)) for (const auto& v : *Q) Have.Add(v->AsObject()->GetStringField(TEXT("name")), v->AsObject()->GetStringField(TEXT("tree")));
	for (const auto& v : *P)
	{ // only parts that changed, and only files from our own releases with plain names
		const auto& p = v->AsObject(); FPart F; FString Tree; if (!p || !p->TryGetStringField(TEXT("name"), F.Name) || !p->TryGetStringField(TEXT("url"), F.Url) || !p->TryGetStringField(TEXT("sha256"), F.Sha) || !p->TryGetStringField(TEXT("tree"), Tree)) return; double s = 0; p->TryGetNumberField(TEXT("size"), s); F.Size = int64(s); for (TCHAR c : F.Name) if (!FChar::IsAlnum(c) && c != '.' && c != '-') return; if (!F.Url.StartsWith(FString(REPO) + TEXT("download/")) || F.Url.Contains(TEXT("..")) || F.Sha.Len() != 64) return; if (Have.FindRef(F.Name) != Tree) { Todo.Add(F); Total += F.Size; }
	}
	NewText = Text; N->TryGetStringField(TEXT("version"), NewVersion); N->TryGetStringField(TEXT("notes"), Notes); UE_LOG(LogTemp, Display, TEXT("DK update: %s offered, %d parts, %.0f MB"), *NewVersion, Todo.Num(), Total / 1e6); Ask(); if (bAuto) Load();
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
	if (!bBusy) { bBusy = true; At = 0; Done = 0; IFileManager::Get().MakeDirectory(*Dir(), true); } if (At >= Todo.Num()) { Finish(); return; } const FPart& P = Todo[At]; FArchive* W = IFileManager::Get().CreateFileWriter(*(Dir() / P.Name)); if (!W) { Fail(TEXT("Kan ikke skrive i spillets mappe.")); return; } TSharedRef<FArchive> S = MakeShareable(W); Req = FHttpModule::Get().CreateRequest(); Req->SetURL(P.Url); Req->SetVerb(TEXT("GET")); Req->SetTimeout(7200); Req->SetResponseBodyReceiveStream(S); TWeakObjectPtr<ADkUpdate> Me(this);
	Req->OnRequestProgress64().BindLambda([Me](FHttpRequestPtr, uint64, uint64 n) { if (Me.IsValid()) Me->Line = FString::Printf(TEXT("Henter %.0f af %.0f MB"), (Me->Done + int64(n)) / 1e6, Me->Total / 1e6); });
	Req->OnProcessRequestComplete().BindLambda([Me, S](FHttpRequestPtr, FHttpResponsePtr A, bool ok) { S->Close(); if (!Me.IsValid()) return; const FPart& p = Me->Todo[Me->At]; if (!ok || !A || A->GetResponseCode() != 200 || IFileManager::Get().FileSize(*(Dir() / p.Name)) != p.Size) { Me->Fail(TEXT("Hentningen mislykkedes. Pr\u00f8v igen senere.")); return; } Me->Done += p.Size; Me->At++; Me->Load(); }); Req->ProcessRequest();
}
void ADkUpdate::Finish()
{
	Line = TEXT("Installerer..."); Req.Reset(); if (!FFileHelper::SaveStringToFile(NewText, *(Dir() / TEXT("version.json")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM)) { Fail(TEXT("Kan ikke skrive i spillets mappe.")); return; } FString Pw = FPlatformMisc::GetEnvironmentVariable(TEXT("SystemRoot")) / TEXT("System32/WindowsPowerShell/v1.0/powershell.exe"); FPaths::MakePlatformFilename(Pw); FString S = Root() / TEXT("Update.ps1"); FPaths::MakePlatformFilename(S);
	FProcHandle H = FPlatformProcess::CreateProc(*Pw, *FString::Printf(TEXT("-NoProfile -ExecutionPolicy Bypass -File \"%s\" -GamePid %u%s"), *S, FPlatformProcess::GetCurrentProcessId(), bAuto ? TEXT(" -NoStart") : TEXT("")), false, true, false, nullptr, 0, nullptr, nullptr /* not detached: Windows PowerShell quits at once without a console */); if (!H.IsValid()) { Fail(TEXT("Opdateringen kunne ikke startes.")); return; } UE_LOG(LogTemp, Display, TEXT("DK update: handing over")); FPlatformMisc::RequestExit(false);
}
