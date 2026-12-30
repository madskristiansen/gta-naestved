#include "DkReport.h"
#include "DkGame.h"
#include "DkGeo.h"
#include "DkPawns.h"
#include "DkUpdate.h"
#include "DkWorld.h"
#include "Async/Async.h"
#include "Dom/JsonObject.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformProcess.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "Styling/CoreStyle.h"
#include "UnrealClient.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SMultiLineEditableTextBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"
#if PLATFORM_WINDOWS
#include "Windows/AllowWindowsPlatformTypes.h"
#include <commdlg.h>
#include "Windows/HideWindowsPlatformTypes.h"
#pragma comment(lib, "comdlg32.lib")
#endif

FString FDkReport::Root() { return FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Rapporter")); }
bool FDkReport::Good(const FString& F) { const FString e = FPaths::GetExtension(F).ToLower(); const int64 n = IFileManager::Get().FileSize(*F); return (e == TEXT("jpg") || e == TEXT("jpeg") || e == TEXT("png") || e == TEXT("webp") || e == TEXT("heic") || e == TEXT("bmp")) && n > 0 && n < 60 * 1024 * 1024; }

TSharedRef<FDkReport> FDkReport::Begin(ADkPlayerController* PC)
{
	TSharedRef<FDkReport> R = MakeShared<FDkReport>(); ADkWorld* W = ADkWorld::Get(PC); FVector P; FRotator L; PC->GetPlayerViewPoint(P, L); R->EN = PC->EN(); R->Aim = R->EN; R->Heading = FRotator::ClampAxis(L.Yaw + 90); R->Hour = W ? W->Hour : 0; R->Street = PC->Street; R->Town = DkGeo::Town(R->EN); R->Version = ADkUpdate::Version();
	FCollisionQueryParams Q; if (PC->GetPawn()) Q.AddIgnoredActor(PC->GetPawn()); FHitResult H; if (PC->GetWorld()->LineTraceSingleByChannel(H, P, P + L.Vector() * 60000, ECC_Visibility, Q)) { R->Aim = DkGeo::ToEN(H.ImpactPoint); R->Thing = FString::Printf(TEXT("%s, %.0f m"), *GetNameSafe(H.GetActor() ? H.GetActor()->GetClass() : nullptr), H.Distance / 100); }
	R->Dir = Root() / FDateTime::Now().ToString(TEXT("%Y-%m-%d_%H.%M.%S")); R->Shot = R->Dir / TEXT("spillet.png"); IFileManager::Get().MakeDirectory(*R->Dir, true); FScreenshotRequest::RequestScreenshot(R->Shot, false, false); return R;
}

bool FDkReport::Save()
{
	const int32 Z = DkGeo::Frame().Zone; const FVector2D a = DkGeo::ToLatLon(EN, Z), b = DkGeo::ToLatLon(Aim, Z); TArray<TSharedPtr<FJsonValue>> Ph; int32 n = 0;
	for (const FString& F : Photos) { const FString N = FString::Printf(TEXT("virkelighed_%d.%s"), ++n, *FPaths::GetExtension(F).ToLower()); if (IFileManager::Get().Copy(*(Dir / N), *F) == COPY_OK) Ph.Add(MakeShared<FJsonValueString>(N)); else UE_LOG(LogTemp, Display, TEXT("DK report: a photo could not be copied")); }
	const TSharedRef<FJsonObject> J = MakeShared<FJsonObject>(); J->SetNumberField(TEXT("v"), 1); J->SetStringField(TEXT("game"), Version); J->SetStringField(TEXT("text"), Say); J->SetStringField(TEXT("street"), Street); J->SetStringField(TEXT("town"), Town); J->SetNumberField(TEXT("zone"), Z); J->SetNumberField(TEXT("heading"), FMath::RoundToDouble(Heading)); J->SetNumberField(TEXT("hour"), FMath::RoundToDouble(Hour * 100) / 100); J->SetStringField(TEXT("ahead"), Thing);
	auto Two = [](double x, double y) { return TArray<TSharedPtr<FJsonValue>>{ MakeShared<FJsonValueNumber>(x), MakeShared<FJsonValueNumber>(y) }; }; J->SetArrayField(TEXT("en"), Two(FMath::RoundToDouble(EN.X * 10) / 10, FMath::RoundToDouble(EN.Y * 10) / 10)); J->SetArrayField(TEXT("aim"), Two(FMath::RoundToDouble(Aim.X * 10) / 10, FMath::RoundToDouble(Aim.Y * 10) / 10)); J->SetArrayField(TEXT("latlon"), Two(a.X, a.Y)); J->SetArrayField(TEXT("photos"), Ph);
	FString O; FJsonSerializer::Serialize(J, TJsonWriterFactory<>::Create(&O)); const FString T = FString::Printf(TEXT("%s\r\n\r\nSted: %s, %s\r\nKort: https://www.openstreetmap.org/?mlat=%.6f&mlon=%.6f#map=19/%.6f/%.6f\r\nDet, der blev kigget p\u00e5: %.6f, %.6f\r\nSpillets version: %s\r\nBilleder fra virkeligheden: %d\r\n"), *Say, *Street, *Town, a.X, a.Y, a.X, a.Y, b.X, b.Y, *Version, Ph.Num());
	const bool ok = FFileHelper::SaveStringToFile(O, *(Dir / TEXT("rapport.json")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM) && FFileHelper::SaveStringToFile(T, *(Dir / TEXT("rapport.txt")), FFileHelper::EEncodingOptions::ForceUTF8); UE_LOG(LogTemp, Display, TEXT("DK report: %s, picture %lld bytes, %d of %d photos, %s"), ok ? TEXT("saved") : TEXT("NOT saved"), IFileManager::Get().FileSize(*Shot), Ph.Num(), Photos.Num(), *FPaths::GetCleanFilename(Dir)); return ok;
}

void FDkReport::Pick(TFunction<void(TArray<FString>)> Done)
{
#if PLATFORM_WINDOWS
	Async(EAsyncExecution::Thread, [Done]
	{
		TArray<TCHAR> B; B.SetNumZeroed(32768); OPENFILENAMEW O; FMemory::Memzero(O); O.lStructSize = sizeof(O); O.lpstrFilter = L"Billeder\0*.jpg;*.jpeg;*.png;*.webp;*.heic;*.bmp\0\0"; O.lpstrFile = B.GetData(); O.nMaxFile = B.Num(); O.lpstrTitle = L"V\u00e6lg billeder fra virkeligheden"; O.Flags = OFN_EXPLORER | OFN_ALLOWMULTISELECT | OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR | OFN_HIDEREADONLY; O.hwndOwner = ::GetForegroundWindow();
		TArray<FString> R; if (::GetOpenFileNameW(&O)) { const TCHAR* p = B.GetData(); const FString D = p; p += D.Len() + 1; if (!*p) R.Add(D); /* a single one: its whole path; several: the folder, then the names */ for (; *p; p += FCString::Strlen(p) + 1) R.Add(D / p); }
		AsyncTask(ENamedThreads::GameThread, [Done, R] { Done(R); });
	});
#else
	Done({});
#endif
}

void ADkPlayerController::OpenReport() { if (SearchW || Flaw) return; Flaw = FDkReport::Begin(this); ReportT = 0; }
void ADkPlayerController::ReportTick(float Dt)
{ // the panel comes when the picture has been taken, so that it is not in it
	if (!Flaw || SearchW) return; ReportT += Dt; if (IFileManager::Get().FileSize(*Flaw->Shot) <= 0 && ReportT < 3) return; const TSharedRef<FDkReport> R = Flaw.ToSharedRef(); const FSlateFontInfo F = FCoreStyle::GetDefaultFontStyle("Regular", 15), S = FCoreStyle::GetDefaultFontStyle("Regular", 12); TSharedPtr<SMultiLineEditableTextBox> Box; TWeakObjectPtr<ADkPlayerController> W(this);
	auto Btn = [&](const TCHAR* L, TFunction<void()> Do) { return SNew(SButton).ContentPadding(FMargin(14, 8)).OnClicked_Lambda([Do] { Do(); return FReply::Handled(); })[SNew(STextBlock).Font(F).Text(FText::FromString(L))]; }; auto Cap = [&](const FString& L, const FSlateFontInfo& f) { return SNew(STextBlock).Font(f).AutoWrapText(true).ColorAndOpacity(FLinearColor(.7f, .74f, .78f)).Text(FText::FromString(L)); };
	const TSharedRef<SVerticalBox> V = SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight()[SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold", 18)).Text(FText::FromString(TEXT("Fejlrapport")))] + SVerticalBox::Slot().AutoHeight().Padding(0, 4, 0, 12)[Cap(FString::Printf(TEXT("%s, %s. Billedet af spillet er taget."), *R->Street, *R->Town), S)]
		+ SVerticalBox::Slot().AutoHeight()[Cap(TEXT("Hvad er galt, eller hvad er anderledes i virkeligheden?"), F)] + SVerticalBox::Slot().AutoHeight().Padding(0, 4, 0, 12)[SNew(SBox).HeightOverride(130)[SAssignNew(Box, SMultiLineEditableTextBox).Font(F).AutoWrapText(true).Text(FText::FromString(R->Say)).OnTextChanged_Lambda([R](const FText& T) { R->Say = T.ToString().Left(4000); })]];
	V->AddSlot().AutoHeight()[Btn(TEXT("Vedh\u00e6ft billeder fra virkeligheden"), [R] { FDkReport::Pick([R](TArray<FString> P) { for (const FString& p : P) if (FDkReport::Good(p) && R->Photos.Num() < 10) R->Photos.AddUnique(p); }); })];
	V->AddSlot().AutoHeight().Padding(0, 6, 0, 12)[SNew(STextBlock).Font(S).AutoWrapText(true).Text_Lambda([R] { FString T; for (const FString& p : R->Photos) T += (T.IsEmpty() ? TEXT("") : TEXT(", ")) + FPaths::GetCleanFilename(p); return FText::FromString(T.IsEmpty() ? FString(TEXT("Ingen billeder endnu (h\u00f8jst 10)")) : T); })];
	auto End = [W] { if (ADkPlayerController* C = W.Get()) { C->CloseSearch(); C->Flaw.Reset(); } };
	V->AddSlot().AutoHeight()[SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth()[Btn(TEXT("Gem rapport"), [R, W, End] { const bool ok = R->Save(); End(); if (ADkPlayerController* C = W.Get()) { C->Toast = ok ? TEXT("Rapporten er gemt p\u00e5 din computer") : TEXT("Rapporten kunne ikke gemmes"); C->ToastT = 5; } })] + SHorizontalBox::Slot().AutoWidth().Padding(8, 0, 0, 0)[Btn(TEXT("Vis mappen"), [] { IFileManager::Get().MakeDirectory(*FDkReport::Root(), true); FPlatformProcess::ExploreFolder(*FDkReport::Root()); })] + SHorizontalBox::Slot().AutoWidth().Padding(8, 0, 0, 0)[Btn(TEXT("Fortryd"), [R, End] { /* only what this report itself made */ IFileManager::Get().Delete(*R->Shot, false, false, true); IFileManager::Get().DeleteDirectory(*R->Dir, false, false); End(); })]];
	V->AddSlot().AutoHeight().Padding(0, 12, 0, 0)[Cap(TEXT("Rapporten bliver p\u00e5 din computer. Intet bliver sendt."), S)];
	SAssignNew(SearchW, SBox).HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(0, 100)[SNew(SBox).WidthOverride(620)[SNew(SBorder).Padding(20).BorderImage(FCoreStyle::Get().GetBrush("GenericWhiteBox")).BorderBackgroundColor(FLinearColor(.02f, .025f, .03f, .94f))[V]]];
	GEngine->GameViewport->AddViewportWidgetContent(SearchW.ToSharedRef(), 10); FInputModeUIOnly M; M.SetWidgetToFocus(Box); SetInputMode(M); bShowMouseCursor = true; UE_LOG(LogTemp, Display, TEXT("DK report: open after %.2f s"), ReportT);
}
void ADkPlayerController::ReportTest(float Dt)
{ // -DkReport[=a picture to attach]: the key, the panel, a text, a picture, save
	static float t = 0; static int32 k = 0; t += Dt; auto Pic = [](const TCHAR* n) { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("DkTest/report_%s.png"), n), true, false); };
	if (k == 0 && t > 14) { InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::F8, IE_Pressed, 1.f)); k = 1; t = 0; } if (k == 1 && SearchW && Flaw && t > 2) { FString P; FParse::Value(FCommandLine::Get(), TEXT("DkReport="), P); Flaw->Say = TEXT("Pr\u00f8ve: huset har en anden farve"); if (FDkReport::Good(P)) Flaw->Photos.Add(P); k = 2; t = 0; }
	if (k == 2 && t > 1) { Pic(TEXT("panel")); k = 3; t = 0; } if (k == 3 && t > 2) { const bool ok = Flaw->Save(); CloseSearch(); Flaw.Reset(); UE_LOG(LogTemp, Display, TEXT("DK report test: %s"), ok ? TEXT("done") : TEXT("FAILED")); k = 4; }
}
