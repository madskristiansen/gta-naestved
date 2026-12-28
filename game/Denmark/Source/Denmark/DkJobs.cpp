#include "DkJobs.h"
#include "DkCraft.h"
#include "DkGame.h"
#include "DkGeo.h"
#include "DkPawns.h"
#include "DkPeople.h"
#include "DkPolice.h"
#include "DkShops.h"
#include "DkWorld.h"
#include "Dom/JsonObject.h"
#include "EngineUtils.h"
#include "Misc/App.h"
#include "Misc/ConfigCacheIni.h"

static constexpr float JbReach = 27; // metres from the place: the route ends 25 m before it, and some addresses lie on a pedestrian street
static const TCHAR* JbGoods(const FString& K)
{
	static const struct { const TCHAR *K, *G; } T[] = { { TEXT("bakery"), TEXT("en lagkage") }, { TEXT("pastry"), TEXT("en lagkage") }, { TEXT("florist"), TEXT("en buket") }, { TEXT("butcher"), TEXT("en halv gris") }, { TEXT("alcohol"), TEXT("seks flasker vin") }, { TEXT("confectionery"), TEXT("to kilo bland selv") }, { TEXT("bicycle"), TEXT("en ladcykel") }, { TEXT("books"), TEXT("en kasse b\u00f8ger") }, { TEXT("optician"), TEXT("et par briller") }, { TEXT("jewelry"), TEXT("en vielsesring") }, { TEXT("clothes"), TEXT("et j\u00e6s\u00e6t") }, { TEXT("shoes"), TEXT("tr\u00e6sko") }, { TEXT("hairdresser"), TEXT("en paryk") }, { TEXT("supermarket"), TEXT("ugens indk\u00f8b") }, { TEXT("houseware"), TEXT("et kaffestel") }, { TEXT("trade"), TEXT("en sk\u00e6v d\u00f8r") }, { TEXT("hifi"), TEXT("en h\u00f8jttaler") }, { TEXT("greengrocer"), TEXT("en kasse agurker") }, { TEXT("deli"), TEXT("fyrre stykker sm\u00f8rrebr\u00f8d") } };
	for (const auto& t : T) if (K == t.K) return t.G; return TEXT("en pakke");
}
ADkJobs* ADkJobs::Get(const UObject* C) { for (TActorIterator<ADkJobs> I(C->GetWorld()); I; ++I) return *I; return nullptr; }
ADkPlayerController* ADkJobs::PC() const { return Cast<ADkPlayerController>(GetWorld()->GetFirstPlayerController()); }
FString ADkJobs::Kr(int64 K) { FString S = FString::Printf(TEXT("%lld"), FMath::Abs(K)); for (int32 i = S.Len() - 3; i > 0; i -= 3) S.InsertAt(i, TEXT(".")); return (K < 0 ? TEXT("-") : TEXT("")) + S + TEXT(" kr."); }
int32 ADkJobs::Owned() const { int32 n = 0; for (const FPlace& p : Sale) n += p.bMine; return n; }
int32 ADkJobs::Income() const { int32 n = 0; for (const FPlace& p : Sale) if (p.bMine) n += p.Price / 100; return n; }
bool ADkJobs::Owns(const TCHAR* N) const { for (const FPlace& p : Sale) if (p.bMine && p.Name == N) return true; return false; }

void ADkJobs::BeginPlay()
{
	Super::BeginPlay(); TSharedPtr<FJsonObject> J; if (!DkGeo::LoadGzJson(DkGeo::RegionDir() / TEXT("jobs.json.gz"), J)) { UE_LOG(LogTemp, Warning, TEXT("DK jobs: no list for this region")); return; }
	auto P = [](const TSharedPtr<FJsonValue>& v) { const auto& a = v->AsArray(); return FVector2D(a[0]->AsNumber(), a[1]->AsNumber()); }; auto Read = [&](const TCHAR* K, TArray<FPlace>& To) { for (const auto& v : J->GetArrayField(K)) { const auto& o = v->AsObject(); FPlace& p = To.AddDefaulted_GetRef(); o->TryGetStringField(TEXT("name"), p.Name); p.Say = o->GetStringField(TEXT("say")); p.EN = FVector2D(o->GetNumberField(TEXT("x")), o->GetNumberField(TEXT("y"))); p.R = o->GetNumberField(TEXT("r")); o->TryGetNumberField(TEXT("price"), p.Price); } };
	Read(TEXT("buy"), Sale); Read(TEXT("no"), Never); for (const auto& v : J->GetArrayField(TEXT("stops"))) Halts.Add(P(v)); for (const auto& v : J->GetArrayField(TEXT("tour"))) { const auto& a = v->AsArray(); TourName.Add(a[0]->AsString()); Tour.Add(FVector2D(a[1]->AsNumber(), a[2]->AsNumber())); } const auto& a = J->GetArrayField(TEXT("air")); Air = FVector2D(a[0]->AsNumber(), a[1]->AsNumber());
	if (FApp::IsUnattended()) return; FString S; if (GConfig->GetString(TEXT("Denmark"), TEXT("Money"), S, GGameUserSettingsIni)) Money = FCString::Atoi64(*S); if (GConfig->GetString(TEXT("Denmark"), TEXT("Owns"), S, GGameUserSettingsIni)) { TArray<FString> N; S.ParseIntoArray(N, TEXT("|")); for (FPlace& p : Sale) p.bMine = N.Contains(p.Name); }
}
void ADkJobs::Save() const
{
	if (FApp::IsUnattended()) return; FString S; for (const FPlace& p : Sale) if (p.bMine) S += (S.IsEmpty() ? TEXT("") : TEXT("|")) + p.Name; GConfig->SetString(TEXT("Denmark"), TEXT("Money"), *FString::Printf(TEXT("%lld"), Money), GGameUserSettingsIni); GConfig->SetString(TEXT("Denmark"), TEXT("Owns"), *S, GGameUserSettingsIni); GConfig->Flush(false, GGameUserSettingsIni);
}
void ADkJobs::Earn(int64 K) { Money += K; Save(); }
void ADkJobs::Tell(std::initializer_list<FString> L, float Sec) { Box = TArray<FString>(L); BoxT = Sec; for (const FString& s : L) UE_LOG(LogTemp, Display, TEXT("DK jobs box: %s"), *s); }

// ------------------------------------------------------------------ places
bool ADkJobs::Snap(const FVector2D& P, FStop& S) const
{ // the road by a place, and the kerb on the side where the place is
	const FDkNav& N = ADkWorld::Get(this)->Nav; FVector2D q; const int32 e = N.Nearest(P, FVector2D::ZeroVector, 150, true, true, &q); if (e < 0) return false; FVector2D d = (P - q).GetSafeNormal(); if (d.IsZero()) d = FVector2D(1, 0); S.EN = q; S.Kerb = q + d * (N.Edges[e].Width / 2 + 1.3); if (S.Name.IsEmpty()) S.Name = N.Edges[e].Name; return true;
}
bool ADkJobs::Address(const FVector2D& From, float Min, float Max, FStop& S) const
{
	const FDkNav& N = ADkWorld::Get(this)->Nav; if (!N.Places.Num()) return false; TArray<FVector2D> R; TArray<int32> E; float m, s;
	for (int32 i = 0, tried = 0; i < 4000 && tried < 6; i++) { const FDkPlace& p = N.Places[FMath::RandRange(0, N.Places.Num() - 1)]; const double d = (p.EN - From).Size(); if (d < Min || d > Max || !p.Label.Contains(TEXT(", "))) continue; tried++; S = FStop(); S.Name = p.Label; { FString a, b; if (S.Name.Split(TEXT(", "), &a, &b)) { while (b.Len() && (FChar::IsDigit(b[0]) || b[0] == TEXT(' '))) b.RightChopInline(1); S.Name = a + TEXT(", ") + b; } } /* without the postcode */ if (Snap(p.EN, S) && N.Route(From, S.EN, R, E, m, s)) return true; } return false;
}
bool ADkJobs::Lead() { return Stops.IsValidIndex(At) && PC()->SetDestination(Stops[At].EN, Stops[At].Name); }

// ------------------------------------------------------------------ the jobs
bool ADkJobs::Start(EJob J)
{
	ADkPlayerController* C = PC(); ADkWorld* W = ADkWorld::Get(this); if (!C || !W) return false; const FVector2D Me = C->EN(); Send(); Stops.Reset(); At = Bumps = Got = Pay = 0; Left = Board = -1; Hold = Time = WorstA = 0; bCalled = false; Job = None; auto No = [&](const TCHAR* w) { Tell({ w }, 4); return false; };
	if (J == Parcel)
	{
		TArray<int32> L; if (C->Shops) for (int32 i = 0; i < C->Shops->Num(); i++) { const double d = (C->Shops->At(i) - Me).Size(); if (d > 120 && d < 2500) L.Add(i); } if (!L.Num() && C->Shops) { int32 b = -1; double m = 1e18; for (int32 i = 0; i < C->Shops->Num(); i++) if (const double d = (C->Shops->At(i) - Me).Size(); d < m) { m = d; b = i; } if (b >= 0) L.Add(b); }
		for (int32 k = 0; k < 8 && L.Num(); k++) { const int32 i = L[FMath::RandRange(0, L.Num() - 1)]; FStop A, B; A.Name = C->Shops->NameOf(i); if (!Snap(C->Shops->At(i), A) || !Address(A.EN, 1200, 4500, B)) continue; What = JbGoods(C->Shops->KindOf(i)); Stops = { A, B }; break; }
	}
	else if (J == Taxi) { FStop A, B; if (Address(Me, 150, 1600, A) && Address(A.EN, 1500, 5500, B)) Stops = { A, B }; }
	else if (J == Bus)
	{ // from the nearest stop to one some way on, six times; never back to one already served
		if (!C->Car()) return false; FVector2D P = Me; for (int32 n = 0; n < 6; n++) { TArray<TPair<double, FVector2D>> L; for (const FVector2D& h : Halts) { const double d = (h - P).Size(); if (n ? d < 350 : d < 40) continue; if (Stops.ContainsByPredicate([&](const FStop& s) { return (s.EN - h).Size() < 300; })) continue; L.Add({ d, h }); } L.Sort([](const auto& a, const auto& b) { return a.Key < b.Key; }); bool ok = false; for (int32 k = 0; k < 8 && L.Num() && !ok; k++) { const int32 i = n ? FMath::RandRange(0, FMath::Min(5, L.Num() - 1)) : FMath::Min(k, L.Num() - 1); FStop S; TArray<FVector2D> R; TArray<int32> E; float m, s; if (Snap(L[i].Value, S) && N2(P, S.EN, R, E, m, s)) { Stops.Add(S); P = S.EN; ok = true; } } if (!ok) break; }
		if (Stops.Num() < 3) return No(TEXT("Der er ingen busstoppesteder her")); if (C->Car()->Model != BusModel()) { if (!C->InCar()) { if (FVector::Dist(C->Car()->GetActorLocation(), C->GetPawn()->GetActorLocation()) > 6000) return No(TEXT("Du skal v\u00e6re ved din bil for at k\u00f8re bus")); } if (FMath::Abs(C->Car()->Kmh()) > 6) return No(TEXT("Stop bilen f\u00f8rst")); C->SwapCar(BusModel()); }
	}
	else if (J == Fly) { if (!Tour.Num() || !C->Sites || !C->Sites->Runways.Num()) return No(TEXT("Der er ingen flyveplads her")); for (int32 i = 0; i < Tour.Num(); i++) { FStop S; S.EN = S.Kerb = Tour[i]; S.Name = TourName[i]; Stops.Add(S); } }
	if (!Stops.Num()) return No(TEXT("Der er ikke noget arbejde lige nu. Pr\u00f8v igen")); Job = J; Page = 0; bWas = false;
	if (J == Fly) { if (!C->InCraft()) C->SetDestination(Air, TEXT("Flyvepladsen")); } else if (!Lead()) { Job = None; return No(TEXT("Man kan ikke k\u00f8re dertil herfra. Pr\u00f8v igen")); }
	UE_LOG(LogTemp, Display, TEXT("DK jobs: start %d, %d stops"), int32(J), Stops.Num()); for (const FStop& s : Stops) UE_LOG(LogTemp, Display, TEXT("DK jobs stop: %.0f,%.0f"), s.EN.X, s.EN.Y);
	if (J == Parcel) Tell({ TEXT("Bud"), TEXT("Hent ") + What + TEXT(" hos ") + Stops[0].Name, TEXT("K\u00f8r p\u00e6nt. Bump koster.") }); if (J == Taxi) Tell({ TEXT("Taxa"), TEXT("Hent en kunde p\u00e5 ") + Stops[0].Name, TEXT("Rolig k\u00f8rsel giver drikkepenge.") }); if (J == Bus) Tell({ TEXT("Rutebil"), FString::Printf(TEXT("%d stoppesteder venter"), Stops.Num()), TEXT("Hold stille ved hvert stop, til folk er kommet med.") }); if (J == Fly) Tell({ TEXT("Rundflyvning"), TEXT("Turister vil se byen fra oven"), TEXT("Flyv t\u00e6t forbi hvert sted, og land igen.") }); return true;
}
int32 ADkJobs::BusModel() { for (int32 i = 0; i < FDkModel::Num; i++) if (!FCString::Strcmp(FDkModel::Get(i).Name, TEXT("Bybus"))) return i; return FDkModel::Own; }
bool ADkJobs::N2(const FVector2D& A, const FVector2D& B, TArray<FVector2D>& R, TArray<int32>& E, float& M, float& S) const { return ADkWorld::Get(this)->Nav.Route(A, B, R, E, M, S); }

void ADkJobs::Send() { for (auto& p : Folk) if (p.IsValid()) { if (ADkPeople* A = ADkPeople::Get(this)) A->Remove(p.Get()); p->Destroy(); } Folk.Reset(); }
void ADkJobs::Call(int32 N)
{ // people at the kerb, waiting
	ADkWorld* W = ADkWorld::Get(this); const FStop& S = Stops[At]; double z = 0; if (!W->Ground(S.Kerb, z)) return; bCalled = true; const FVector2D d = (S.EN - S.Kerb).GetSafeNormal(), t(-d.Y, d.X); const float yaw = FMath::RadiansToDegrees(FMath::Atan2(-d.Y, d.X)); FActorSpawnParameters SP; SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	for (int32 i = 0; i < N; i++) { const FVector2D e = S.Kerb + t * ((i - (N - 1) / 2.f) * .9f) - d * (i % 2 * .5f); W->Ground(e, z); const FVector F = DkGeo::ToWorld(e.X, e.Y, z); ADkPerson* A = GetWorld()->SpawnActor<ADkPerson>(F, FRotator::ZeroRotator, SP); if (!A) continue; A->Stand(FMath::Rand(), FMath::Rand(), F, yaw); if (ADkPeople* P = ADkPeople::Get(this)) P->Add(A); Folk.Add(A); }
}
void ADkJobs::Say(const TCHAR* K) { if (Folk.Num() && Folk[0].IsValid() && !Folk[0]->bDown) Folk[0]->Say(K); }
void ADkJobs::Fail(const FString& Why) { UE_LOG(LogTemp, Display, TEXT("DK jobs: failed, %s"), *Why); Job = None; Stops.Reset(); Send(); NoRoute(); Tell({ TEXT("Jobbet er tabt"), Why }, 6); }
void ADkJobs::NoRoute() { ADkPlayerController* C = PC(); C->Route.Reset(); C->DestName.Reset(); C->NextTurn.Reset(); }
void ADkJobs::Finish()
{
	const float cut = FMath::Max(.3f, 1 - Bumps * .12f); const bool late = Job == Parcel && Left < 0; int32 sum = FMath::RoundToInt(Pay * (Job == Bus || Job == Fly ? 1.f : cut) * (late ? .5f : 1.f) / 10) * 10, tip = Job == Taxi && Bumps < 2 ? FMath::RoundToInt(Pay * (Bumps ? .1f : .25f) / 10) * 10 : 0; if (Job == Taxi) { Say(Bumps < 3 ? TEXT("taxa_ok") : TEXT("taxa_bad")); }
	const FString Sub = Job == Parcel ? late ? FString(TEXT("Det var for sent. Halv pris.")) : Bumps ? TEXT("Der er noget, der rasler i pakken.") : TEXT("Leveret uden en ridse.") : Job == Taxi ? tip ? TEXT("Drikkepenge:  ") + Kr(tip) : Bumps > 2 ? FString(TEXT("Kunden g\u00e5r hjem n\u00e6ste gang.")) : FString(TEXT("Ingen drikkepenge. Det bumpede.")) : Job == Bus ? FString::Printf(TEXT("%d passagerer betalte. De fleste i sm\u00e5penge."), Got) : FString(TEXT("Turisterne klappede, da hjulene ramte gr\u00e6sset."));
	UE_LOG(LogTemp, Display, TEXT("DK jobs: done %d, pay %d, tip %d, bumps %d, hardest %.1f m/s2, time %.0f s, left %.0f"), int32(Job), sum, tip, Bumps, WorstA, Time, Left); Earn(sum + tip); Tell({ TEXT("Job udf\u00f8rt"), Sub, TEXT("+ ") + Kr(sum + tip) }, 8); if (Job != Taxi) Send(); Job = None; Stops.Reset(); NoRoute();
}
void ADkJobs::Arrived()
{
	ADkPlayerController* C = PC(); At++; bCalled = false; Hold = 0; if (At >= Stops.Num() && Job != Fly) { Finish(); return; } if (Job == Fly) { if (At >= Stops.Num()) C->SetDestination(Air, TEXT("Flyvepladsen")); C->Toast = At < Stops.Num() ? TEXT("Flot. N\u00e6ste: ") + Stops[At].Name : TEXT("Flyv hjem og land p\u00e5 pladsen"); C->ToastT = 5; return; }
	Lead(); if (Job == Bus) return; const float km = C->RouteM / 1000; Pay = 300 + FMath::RoundToInt(km * (Job == Parcel ? 450 : 520)); if (Job == Parcel) { Left = C->RouteS * .9f + 40; Tell({ TEXT("Bud"), TEXT("Du har ") + What + TEXT(" p\u00e5 bags\u00e6det"), TEXT("K\u00f8r til ") + Stops[At].Name }, 5); }
}

void ADkJobs::Tick(float Dt)
{
	Super::Tick(Dt); ADkPlayerController* C = PC(); if (!C || !C->bStarted || !C->GetPawn()) return; BoxT = FMath::Max(0.f, BoxT - Dt);
	if (Income()) { if ((Inc += Dt) >= 60) { Inc -= 60; Earn(Income()); } }
	if (C->Police) { if (Fined >= 0 && C->Police->Paid > Fined) { if (Owns(TEXT("Politistationen"))) { C->Toast = TEXT("Du ejer politiet. B\u00f8den er v\u00e6k"); C->ToastT = 6; } else Earn(-(C->Police->Paid - Fined)); } Fined = C->Police->Paid; }
	if (Job == None) { if (Folk.Num() && Folk[0].IsValid() && !Folk[0]->Talking()) Send(); else if (Folk.Num() && Folk[0].IsValid()) Folk[0]->SetActorLocation(C->GetPawn()->GetActorLocation()); return; }
	Time += Dt; const FVector2D Me = C->EN(); if (C->Police && C->Police->Jailed()) { Fail(TEXT("Man kan ikke arbejde fra stationen")); return; }
	if (Job == Fly)
	{
		ADkPlane* P = Cast<ADkPlane>(C->InCraft()); if (!P) { if (At || bCalled) if ((Hold += Dt) > 3) Fail(TEXT("Turisterne sidder stadig i flyet")); return; } if (!bCalled) { bCalled = true; NoRoute(); C->Toast = TEXT("Turisterne er med. F\u00f8rste: ") + Stops[0].Name; C->ToastT = 5; } Hold = 0; if (P->bBroken) { Fail(TEXT("Turisterne vil have pengene tilbage")); return; }
		if (At < Stops.Num()) { if ((Stops[At].EN - Me).Size() < 600 && P->HeightM < 500 && P->OnGround <= 0) { Pay += 700; Arrived(); } } else if ((Air - Me).Size() < 700 && P->OnGround > 0 && P->Kmh() < 8) { Pay += 1500; Finish(); } return;
	}
	ADkCar* Car = C->InCar(); if (Left > 0 && (Left -= Dt) <= 0) { Left = -.5f; C->Toast = TEXT("For sent. Nu er det halv pris"); C->ToastT = 5; }
	if (!Car) { bWas = false; Hold = 0; return; } if (Job == Bus && Car->Model != BusModel()) { Fail(TEXT("Uden bus er der ingen rute")); return; }
	if ((VT += Dt) >= .1f) { const FVector2D v(Car->GetVelocity() / 100); if (bWas && VT < .25f) { const float a = (v - Was).Size() / VT; WorstA = FMath::Max(WorstA, a); if (a > 28 && Time > 2 && At) { Bumps++; UE_LOG(LogTemp, Display, TEXT("DK jobs: bump %d, %.0f m/s2"), Bumps, a); if (Job == Taxi) Say(TEXT("taxa_bump")); else if (Job == Parcel) { C->Toast = TEXT("Det kunne h\u00f8res bagfra"); C->ToastT = 3; } VT = -1.5f; } } Was = v; bWas = true; VT = FMath::Min(VT, 0.f); }
	const bool in = Job == Taxi && At == 1; if (in && Folk.Num() && Folk[0].IsValid()) { Folk[0]->SetActorHiddenInGame(true); Folk[0]->SetActorEnableCollision(false); Folk[0]->SetActorLocation(Car->GetActorLocation()); }
	const double far = (Stops[At].EN - Me).Size(); const float reach = JbReach; if (!bCalled && far < 170 && (Job == Bus && At + 1 < Stops.Num() || Job == Taxi && !At)) Call(Job == Bus ? FMath::RandRange(2, 4) : 1);
	for (auto& p : Folk) if (p.IsValid() && p->bDown) { Fail(Job == Bus ? TEXT("Man k\u00f8rer ikke passagererne over") : TEXT("Man k\u00f8rer ikke kunden over")); return; }
	if (Board >= 0)
	{ // they walk to the door and get in
		const bool stay = FMath::Abs(Car->Kmh()) < 5 && far < reach + 8; if (!stay) { Board = -1; for (auto& p : Folk) if (p.IsValid()) p->bCrew = false; return; } Board += Dt; const FVector Door = Car->GetActorLocation() + Car->GetActorRightVector() * (Car->Spec().HalfW + 45) + Car->GetActorForwardVector() * (Job == Bus ? Car->Spec().HalfL * .7f : -40.f); int32 out = 0; for (auto& p : Folk) if (p.IsValid() && !p->IsHidden()) { if (p->Talking()) { out++; continue; } p->CrewTo = p->CrewLook = Door; p->bCrew = true; if (FVector::Dist2D(p->GetActorLocation(), Door) < 90 || Board > 9) { p->SetActorHiddenInGame(true); p->SetActorEnableCollision(false); } else out++; }
		if (!out && Board > 1.5f) { Board = -1; if (Job == Bus) { const int32 n = FMath::RandRange(3, 9); Got += n; Pay += n * 30 + 220; C->Toast = FString::Printf(TEXT("%d nye passagerer:  + %s"), n, *Kr(n * 30)); C->ToastT = 4; Send(); } Arrived(); } return;
	}
	if (far < reach && FMath::Abs(Car->Kmh()) < 4) { if ((Hold += Dt) > .8f) { Hold = 0; if (Folk.Num() && !in) { Board = 0; if (Job == Taxi) Say(TEXT("taxa_in")); } else { if (Job == Bus) Pay += 220; Arrived(); } } } else Hold = 0;
}

// ------------------------------------------------------------------ buying, and what is shown
int32 ADkJobs::Here() const { const FVector2D P = PC()->EN(); int32 b = -1; double m = 1e18; for (int32 i = 0; i < Sale.Num(); i++) if (const double d = (Sale[i].EN - P).Size(); !Sale[i].bMine && d < Sale[i].R && d < m) { m = d; b = i; } return b; }
void ADkJobs::Buy(int32 I)
{
	FPlace& p = Sale[I]; if (Money < p.Price) { Tell({ TEXT("Banken siger nej"), TEXT("Du mangler ") + Kr(p.Price - Money) }, 4); return; } p.bMine = true; Earn(-p.Price); Page = 0; UE_LOG(LogTemp, Display, TEXT("DK jobs: bought %d for %d, money %lld, income %d"), I, p.Price, Money, Income());
	if (Owned() == Sale.Num()) Tell({ TEXT("Du ejer det hele"), p.Say, TEXT("N\u00e6stved er din. Der er ikke mere at k\u00f8be."), TEXT("Kirkerne ville stadig ikke s\u00e6lge.") }, 20); else Tell({ p.Name + TEXT(" er din"), p.Say, TEXT("Indt\u00e6gt i alt:  ") + Kr(Income()) + TEXT(" i minuttet") }, 9);
}
TArray<int32> ADkJobs::Order() const { TArray<int32> O; for (int32 i = 0; i < Sale.Num(); i++) if (!Sale[i].bMine) O.Add(i); O.Sort([&](int32 a, int32 b) { return Sale[a].Price < Sale[b].Price; }); return O; }
bool ADkJobs::Key(int32 N)
{ // N: 1-9
	if (!Page) return false; if (Page == 2) { const auto O = Order(); if (O.IsValidIndex(N - 1)) { PC()->SetDestination(Sale[O[N - 1]].EN, Sale[O[N - 1]].Name); Page = 0; } return true; }
	if (Working()) { if (N == 1) { Fail(TEXT("Du sagde selv op")); Page = 0; } } else if (N >= 1 && N <= 4) Start(EJob(N)); if (N == 5) Page = 2; if (N == 6) if (const int32 h = Here(); h >= 0) Buy(h); return true;
}
void ADkJobs::Lines(TArray<FString>& L) const
{
	const FVector2D P = PC()->EN(); if (Page == 2) { L.Add(TEXT("Til salg")); const auto O = Order(); for (int32 i = 0; i < O.Num(); i++) { const FPlace& p = Sale[O[i]]; L.Add(FString::Printf(TEXT("%s   %s   %s   (%.1f km)"), i < 9 ? *FString::FromInt(i + 1) : TEXT("  "), *p.Name, *Kr(p.Price), (p.EN - P).Size() / 1000)); } L.Add(O.Num() ? TEXT("Tal: vis vej     J: luk") : TEXT("Du ejer det hele     J: luk")); return; }
	L.Add(TEXT("Arbejde")); if (Working()) L.Add(TEXT("1   Sig jobbet op")); else { L.Add(TEXT("1   Bud: hent og bring")); L.Add(TEXT("2   Taxa")); L.Add(TEXT("3   Rutebil (du f\u00e5r en bus)")); L.Add(TEXT("4   Rundflyvning (fra flyvepladsen)")); } L.Add(TEXT("5   Se, hvad der er til salg")); if (const int32 h = Here(); h >= 0) L.Add(TEXT("6   K\u00f8b ") + Sale[h].Name + TEXT(":  ") + Kr(Sale[h].Price)); for (const FPlace& n : Never) if ((n.EN - P).Size() < n.R) L.Add(n.Say);
	L.Add(FString::Printf(TEXT("Du ejer %d af %d steder.  Indt\u00e6gt:  %s i minuttet"), Owned(), Sale.Num(), *Kr(Income()))); L.Add(TEXT("Tal: v\u00e6lg     J: luk"));
}
void ADkJobs::Status(TArray<FString>& L) const
{
	if (Job == None) return; static const TCHAR* N[] = { TEXT(""), TEXT("Bud"), TEXT("Taxa"), TEXT("Rutebil"), TEXT("Rundflyvning") }; L.Add(N[Job]); const FString To = Stops.IsValidIndex(At) ? Stops[At].Name : TEXT("Flyvepladsen");
	if (Job == Parcel) L.Add((At ? TEXT("Aflever: ") : TEXT("Hent: ")) + To); if (Job == Taxi) L.Add((At ? TEXT("K\u00f8r til: ") : TEXT("Hent kunden: ")) + To); if (Job == Bus) L.Add(FString::Printf(TEXT("Stop %d af %d: %s"), At + 1, Stops.Num(), *To)); if (Job == Fly) L.Add(!bCalled ? TEXT("S\u00e6t dig i et fly p\u00e5 flyvepladsen") : At < Stops.Num() ? FString::Printf(TEXT("Sted %d af %d: %s"), At + 1, Stops.Num(), *To) : FString(TEXT("Land p\u00e5 flyvepladsen")));
	if (Job == Parcel && At) L.Add(Left > 0 ? FString::Printf(TEXT("Tid:  %d:%02d"), int32(Left) / 60, int32(Left) % 60) : TEXT("For sent")); if (Job == Bus || Job == Fly) L.Add(TEXT("Tjent:  ") + Kr(Pay)); else if (At) L.Add(FString::Printf(TEXT("L\u00f8n:  %s     Bump:  %d"), *Kr(Pay), Bumps));
}
FString ADkJobs::Prompt() const { if (Page || Working()) return FString(); const int32 h = Here(); return h < 0 ? FString() : TEXT("J   ") + Sale[h].Name + TEXT(" er til salg:  ") + Kr(Sale[h].Price); }
bool ADkJobs::Target(FVector& P, FString& T) const
{
	if (Job == None) return false; const bool home = Job == Fly && (At >= Stops.Num() || !bCalled); if (!home && !Stops.IsValidIndex(At)) return false; const FVector2D e = home ? Air : Job == Fly ? Stops[At].EN : Stops[At].Kerb; double z = 0; if (!ADkWorld::Get(this)->Ground(e, z)) z = Job == Fly ? 30 : PC()->GetPawn()->GetActorLocation().Z / 100; P = DkGeo::ToWorld(e.X, e.Y, z + (Job == Fly ? 60 : 3.2)); T = home ? FString(TEXT("Flyvepladsen")) : Stops[At].Name; return true;
}

// ------------------------------------------------------------------ test: -DkJobs
bool ADkJobs::Test(ADkPlayerController* C, float Dt)
{ // each job from end to end; the parcel is really driven, for the others the car is put down at each stop
	static int32 I = 0, Pic = 0; static float T = 0, Lg = 0; static int64 Had = 0; static int32 Was_ = -1; T += Dt; auto Next = [&](int32 To = -1) { I = To < 0 ? I + 1 : To; T = 0; }; auto Say_ = [&](const TCHAR* w) { UE_LOG(LogTemp, Display, TEXT("DK jobs test: %s (step %d, t %.0f, money %lld)"), w, I, T, Money); }; auto Snap_ = [&](const TCHAR* w) { C->Shot(FString::Printf(TEXT("job_%02d_%s"), Pic++, w)); }; ADkCar* Car = C->InCar();
	static const int32 From = [] { int32 f = 0; FParse::Value(FCommandLine::Get(), TEXT("DkJobFrom="), f); return f; }(); if ((Lg += Dt) > 10) { Lg = 0; UE_LOG(LogTemp, Display, TEXT("DK jobs test: step %d t %.0f, job %d at %d, %.0f m away, %.0f km/h, board %.1f, folk %d"), I, T, int32(Job), At, Stops.IsValidIndex(At) ? (Stops[At].EN - C->EN()).Size() : -1., Car ? Car->Kmh() : 0., Board, Folk.Num()); }
	static const int32 To = [] { int32 f = 99; FParse::Value(FCommandLine::Get(), TEXT("DkJobTo="), f); return f; }(); if (I > To) { Say_(TEXT("part done")); FPlatformMisc::RequestExit(false); I = 99; return false; }
	if (I == 0) { if (T < 9) return false; C->ToStation(C->EN()); Next(From ? From : 1); if (C->Police && I < 4) C->Police->SetActorTickEnabled(false); /* the test driver looks out for nobody */ return false; }
	if (I == 1) { if (T > 5 && T - Dt <= 5) Toggle(); if (T > 6 && T - Dt <= 6) Snap_(TEXT("menu")); if (T > 7 && T - Dt <= 7) { Key(5); } if (T > 8 && T - Dt <= 8) Snap_(TEXT("sale")); if (T > 9) { Page = 0; Had = Money; Say_(Start(Parcel) ? TEXT("parcel taken") : TEXT("NO parcel")); Next(); } return false; }
	if (I == 2 || I == 3)
	{ // drives there by itself
		if (Job != Parcel) { Say_(Money > Had ? TEXT("parcel paid") : TEXT("parcel NOT paid")); Snap_(TEXT("paid")); Next(4); return false; } if (I == 2 && At == 1) { Say_(TEXT("parcel fetched")); Snap_(TEXT("fetched")); Next(); } if (I == 3 && T > 12 && T - Dt <= 12) Snap_(TEXT("driving")); if (T > 420) { Say_(TEXT("TOO LONG")); Fail(TEXT("test")); Next(4); return false; } if (C->Route.Num() < 2) { if (Car) Car->Drive(0, Car->Kmh() > 2 ? 1 : 0, 0, Car->Kmh() < 5); return false; } return true;
	}
	if (I == 4) { if (Car) Car->Drive(0, 1, 0, true); if (T < 5) return false; Had = Money; Say_(Start(Taxi) ? TEXT("taxi taken") : TEXT("NO taxi")); Was_ = -1; Next(); return false; }
	if (I == 5 || I == 7)
	{ // taxi, then bus: put down at each stop, slightly short of it so that they can be seen
		if (Job == None) { Say_(Money > Had ? TEXT("paid") : TEXT("NOT paid")); Snap_(TEXT("paid")); Next(); return false; } if (Was_ != At) { Was_ = At; T = 0; C->ToStation(Stops[At].EN); } if (T > 16 && Board < 0 && (Stops[At].EN - C->EN()).Size() > JbReach && C->Route.Num() > 1 && T < 65) return true; /* put down too far off: drives the rest */ if (Car) Car->Drive(0, Car->Kmh() > 2 ? 1 : 0, 0, true); if (Board > .9f && Board - Dt <= .9f) Snap_(TEXT("board")); if (T > 70) { Say_(TEXT("STUCK")); Fail(TEXT("test")); Next(); } return false;
	}
	if (I == 6) { if (Car) Car->Drive(0, 1, 0, true); if (T < 9) return false; Had = Money; Say_(Start(Bus) ? TEXT("bus taken") : TEXT("NO bus")); Was_ = -1; Next(); return false; }
	if (I == 8)
	{
		static ADkPlane* P = nullptr; static bool bAsked = false; if (T < 6) return false; if (!bAsked) { bAsked = true; Had = Money; Say_(Start(Fly) ? TEXT("round trip taken") : TEXT("NO round trip")); Was_ = -1; C->ToStation(Air); T = 6; return false; }
		if (!P) { if (Car) Car->Drive(0, 0, 0, true); if (T > 14) P = C->Sites->FirstPlane(); if (P) { C->Possess(P); P->Enter(); T = 6; } else if (T > 50) { Say_(TEXT("NO plane at the airfield")); Fail(TEXT("test")); Next(); } return false; }
		if (Job == None) { Say_(Money > Had ? TEXT("round trip paid") : TEXT("round trip NOT paid")); C->Possess(C->Car()); P->Leave(); Next(); return false; } if (T < 9) return false; if (Was_ != At) { Was_ = At; T = 9; const bool home = At >= Stops.Num(); const FVector2D e = home ? Air : Stops[At].EN - FVector2D(900, 0); double z = 0; ADkWorld::Get(this)->Ground(e, z); P->Place(home ? P->HomeAt.GetLocation() + FVector(0, 0, 20) : DkGeo::ToWorld(e.X, e.Y, z + 260), home ? P->HomeAt.Rotator() : FRotator::ZeroRotator, home ? FVector::ZeroVector : FVector(5200, 0, 0)); } if (T > 10 && T - Dt <= 10 && At == 1) Snap_(TEXT("fly")); if (T > 60) { Say_(TEXT("STUCK in the air")); Fail(TEXT("test")); } return false;
	}
	if (I == 9) { if (T - Dt <= 0) { const auto O = Order(); C->ToStation(Sale[O[0]].EN); Money = 100; } if (Car) Car->Drive(0, 1, 0, true); if (T > 12 && T - Dt <= 12) { Snap_(TEXT("forsale")); Say_(Here() >= 0 ? TEXT("offered") : TEXT("NOT offered")); Page = 1; Key(6); Say_(Owned() ? TEXT("bought WITHOUT money") : TEXT("refused without money")); } if (T > 13 && T - Dt <= 13) { Money = 25000; Key(6); Say_(Owned() == 1 ? TEXT("bought") : TEXT("NOT bought")); } if (T > 14 && T - Dt <= 14) Snap_(TEXT("bought")); if (T > 15 && T - Dt <= 15) { Had = Money; Inc = 0; } if (T > 77) { Say_(Money == Had + Income() && Money > Had ? TEXT("income came") : TEXT("income WRONG")); Next(); } return false; }
	if (I == 10) { if (T - Dt <= 0) { for (int32 i = 0; i + 1 < Sale.Num(); i++) Sale[i].bMine = true; C->ToStation(Sale.Last().EN); Money = 1200000; } if (T > 12 && T - Dt <= 12) { Page = 1; Key(6); Say_(Owned() == Sale.Num() ? TEXT("owns it all") : TEXT("does NOT own it all")); } if (T > 13 && T - Dt <= 13) Snap_(TEXT("all")); if (T > 15) { Say_(TEXT("done")); FPlatformMisc::RequestExit(false); Next(); } }
	return false;
}
