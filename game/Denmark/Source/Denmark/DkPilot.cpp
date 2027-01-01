#include "DkPilot.h"
#include "DkGame.h"
#include "DkGeo.h"
#include "DkLife.h"
#include "DkPawns.h"
#include "DkPolice.h"
#include "DkWorld.h"
#include "GameFramework/CharacterMovementComponent.h"

void FDkPilot::Off(ADkPlayerController* PC, const FString& Why) { if (!bOn) return; bOn = false; if (ADkCar* C = PC->InCar()) C->Drive(0, bEnd ? 1 : 0, 0, bEnd); if (!Why.IsEmpty()) { PC->Toast = Why; PC->ToastT = 4; } UE_LOG(LogTemp, Display, TEXT("DK pilot off: %s"), *Why); }
void FDkPilot::Toggle(ADkPlayerController* PC)
{
	if (bOn) { bEnd = false; Off(PC, TEXT("Autopilot fra. Du k\u00f8rer selv")); return; } const int32 b = Backs, p = Passes; *this = FDkPilot(); Backs = b; Passes = p; bRoute = PC->Route.Num() > 1; if (!bRoute && !Join(PC)) { PC->Toast = TEXT("Autopilot: k\u00f8r ud p\u00e5 en vej f\u00f8rst"); PC->ToastT = 4; return; }
	if (bRoute && PC->Route.Num() > 1)
	{ // a road that is not joined to the rest of the map (its ends have not been fetched or made): the route begins on another road, and between here and there may be a farm
		double far = 1e18; const FVector2D me = PC->EN(); for (int32 i = 0; i + 1 < PC->Route.Num(); i++) far = FMath::Min(far, FVector2D::Distance(me, FMath::ClosestPointOnSegment2D(me, PC->Route[i], PC->Route[i + 1])));
		if (far > 45) { PC->Toast = FString::Printf(TEXT("Ruten begynder %.0f m herfra. K\u00f8r derhen, s\u00e5 tager autopiloten over"), far); PC->ToastT = 6; UE_LOG(LogTemp, Display, TEXT("DK pilot: the route begins %.0f m away, not switched on"), far); return; }
	}
	bOn = true; Last = PC->EN(); PC->Toast = bRoute ? TEXT("Autopilot til: ") + PC->DestName : FString(TEXT("Autopilot til. Den f\u00f8lger vejen. V\u00e6lg et sted med T eller M, s\u00e5 k\u00f8rer den derhen")); PC->ToastT = 5; UE_LOG(LogTemp, Display, TEXT("DK pilot on, %s"), bRoute ? TEXT("with a route") : TEXT("along the road"));
}
bool FDkPilot::Join(ADkPlayerController* PC)
{ // the road under us, in the direction we face
	const FDkNav& N = ADkWorld::Get(PC)->Nav; const FVector2D P = PC->EN(), F = PC->Heading(); Edge = N.Nearest(P, F, 30, true, false, nullptr, nullptr, FString(), 1); if (Edge < 0) return false; const FDkEdge& E = N.Edges[Edge]; double m = 1e18; FVector2D u(1, 0); for (int32 i = 0; i + 1 < E.P.Num(); i++) { const double d = FMath::PointDistToSegment(FVector(P, 0), FVector(E.P[i], 0), FVector(E.P[i + 1], 0)); if (d < m) { m = d; u = E.P[i + 1] - E.P[i]; } }
	bFwd = E.OneWay ? E.OneWay > 0 : (u | F) >= 0; Path = E.P; if (!bFwd) Algo::Reverse(Path); At = 0; return Path.Num() > 1;
}
void FDkPilot::Extend(ADkPlayerController* PC)
{ // straight on at every junction, the bigger road if in doubt; at the end of the road the way is over
	const FDkNav& N = ADkWorld::Get(PC)->Nav; if (Edge < 0) return; const FDkEdge& E = N.Edges[Edge]; const int32 n = bFwd ? E.B : E.A; const FVector2D d = (Path.Last() - Path[Path.Num() - 2]).GetSafeNormal(); int32 Best = -1; double bs = -1e9; for (int32 e : N.Out[n])
	{
		const FDkEdge& Q = N.Edges[e]; if (e == Edge || !Q.bCar || Q.P.Num() < 2 || Q.Cls == TEXT("track") || Q.Cls == TEXT("service") && E.Cls != TEXT("service")) continue; const bool f = Q.A == n; if (Q.OneWay && (Q.OneWay > 0) != f) continue; const FVector2D q = (f ? Q.P[1] - Q.P[0] : Q.P[Q.P.Num() - 2] - Q.P.Last()).GetSafeNormal(); const double c = d | q; if (c < -.8) continue; const double s = c + (Q.Name == E.Name && !E.Name.IsEmpty() ? .6 : 0) + Q.Speed / 200. + (Q.bMain ? .4 : -.4) - (E.bRoundabout && Q.bRoundabout ? .9 : 0) - (N.Out[f ? Q.B : Q.A].Num() < 2 ? 1.2 : 0); /* not into a dead end */ if (s > bs) { bs = s; Best = e; }
	}
	if (Best < 0) { Edge = -1; return; } const FDkEdge& Q = N.Edges[Best]; bFwd = Q.A == n; Edge = Best; if (At > 60) { Path.RemoveAt(0, At - 5); At = 5; } for (int32 i = 1; i < Q.P.Num(); i++) Path.Add(bFwd ? Q.P[i] : Q.P[Q.P.Num() - 1 - i]);
}
double FDkPilot::Left(const FVector2D& P) const { if (Path.Num() < 2) return 0; double l = (Path[At + 1] - P).Size(); for (int32 i = At + 1; i + 1 < Path.Num(); i++) l += (Path[i + 1] - Path[i]).Size(); return l; }
FVector2D FDkPilot::Point(const FVector2D& P, double L, FVector2D* D) const
{ // on the middle line of the road, L metres on from the place beside us
	const FVector2D a = Path[At], b = Path[At + 1], u = (b - a).GetSafeNormal(); FVector2D q = a + u * FMath::Clamp((P - a) | u, 0., (b - a).Size()); FVector2D d = u; for (int32 i = At + 1; i < Path.Num(); i++) { const double s = (Path[i] - q).Size(); if (s > .01) d = (Path[i] - q) / s; if (L <= s) { if (D) *D = d; return q + d * L; } L -= s; q = Path[i]; } if (D) *D = d; return q + d * L;
}
void FDkPilot::Drive(ADkPlayerController* PC, ADkCar* C, float Dt)
{
	ADkWorld* W = ADkWorld::Get(PC); const FVector2D P = PC->EN(), F = PC->Heading(); const double kmh = C->Kmh(), v = FMath::Abs(kmh) / 3.6;
	if (bEnd || bRoute && PC->Route.Num() < 2)
	{ // there: to the side and stop
		bEnd = true; Want = 0; Lane = FMath::FInterpTo(Lane, 2.4f, Dt, 1); FVector2D st = Path.Num() > 1 ? Point(P, 7 + v * .5) : P + F * 10; if (Path.Num() > 1) { FVector2D d; Point(P, 7 + v * .5, &d); st += FVector2D(d.Y, -d.X) * Lane; } const FVector2D t = st - P; C->Drive(0, v > 1 ? FMath::Clamp(v / 14, .25, .8) : 1, FMath::Clamp(FMath::Atan2(-(F.X * t.Y - F.Y * t.X), F | t) * 1.5, -1., 1.), v < .6); if (v < .6) Off(PC, bRoute ? FString(TEXT("Du er fremme. Autopilot fra")) : FString(TEXT("Vejen ender her. Autopilot fra"))); return;
	}
	if (!bRoute && PC->Route.Num() > 1) bRoute = true; if (bRoute) { const int32 a = FMath::Clamp(PC->RouteAt - 20, 0, PC->Route.Num() - 2), n = FMath::Min(420, PC->Route.Num() - a); Path = TArray<FVector2D>(PC->Route.GetData() + a, n); At = FMath::Clamp(PC->RouteAt - a, 0, n - 2); } /* what lies near, a route may be 2000 km long */
	else
	{
		double m = 1e18; int32 b = At; for (int32 i = At; i < FMath::Min(Path.Num() - 1, At + 30); i++) { const double d = FMath::PointDistToSegment(FVector(P, 0), FVector(Path[i], 0), FVector(Path[i + 1], 0)); if (d < m) { m = d; b = i; } } At = b; if (m > 40 && !Join(PC)) { Off(PC, TEXT("Autopilot fra: ingen vej her")); return; } for (int32 k = 0; k < 6 && Edge >= 0 && Left(P) < 160; k++) Extend(PC); if (Edge < 0 && Left(P) < 14 + v) { bEnd = true; return; }
	}
	if (ADkPolice* O = PC->Police; O && (O->Wanted > 0 || Law > 0 && O->BoxT > 5))
	{ // wanted for something from before: to the side, take the fine, and on again without anybody at the wheel
		if (Law <= 0) { PC->Toast = TEXT("Autopiloten holder ind for politiet og k\u00f8rer selv videre bagefter"); PC->ToastT = 5; UE_LOG(LogTemp, Display, TEXT("DK pilot: stops for the police")); } if ((Law += Dt) > 120 && O->Wanted > 0) O->Forget(); /* they cannot get here */
		Want = 0; Still = Stand = 0; Lane = FMath::FInterpTo(Lane, 2.4f, Dt, 1); FVector2D d, st = Point(P, 7 + v * .5, &d); st += FVector2D(d.Y, -d.X) * Lane; const FVector2D t = st - P; C->Drive(0, v > .8 ? FMath::Clamp(v / 14, .25, .8) : 0, v > .8 ? FMath::Clamp(FMath::Atan2(-(F.X * t.Y - F.Y * t.X), F | t) * 1.5, -1., 1.) : 0., v < 1); /* at rest the hand brake alone: the brake would mean backwards */ return;
	}
	if (Law > 0) { UE_LOG(LogTemp, Display, TEXT("DK pilot: on again after %.0f s with the police"), Law); Law = 0; PC->Toast = TEXT("Autopiloten k\u00f8rer videre"); PC->ToastT = 4; }
	// the lane: right of the middle, as wide as the road allows
	const int32 e = W->Nav.Nearest(P, F, 20, true, false); if (e >= 0) { const FDkEdge& E = W->Nav.Edges[e]; Lane = FMath::FInterpTo(Lane, E.OneWay ? E.Right() : FMath::Clamp(E.Width / 4, 1.05f, 2.f), Dt, 1.2f); }
	auto Way = [&](double L, double Off, FVector2D* D = nullptr) { FVector2D d; const FVector2D q = Point(P, L, &d); if (D) *D = d; return q + FVector2D(d.Y, -d.X) * Off; };
	Meet = FMath::Max(0.f, Meet - Dt); const double off = Lane + Aside + (Meet > 0 ? .4 : 0); double lim = FMath::Max(PC->Limit, 20) / 3.6 * .97; if (PC->EdgeStop > 0) lim = 0; const double rem = bRoute ? PC->RemainM : 1e9; if (rem < 120) lim = FMath::Min(lim, FMath::Sqrt(16 + 2 * 1.6 * FMath::Max(0., rem - 25)));
	for (double L = 3; L < 20 + v * 5; L += 4) { FVector2D a, b; Point(P, L - 3 + .01, &a); Point(P, L + 5, &b); const double t = FMath::Abs(FMath::Atan2(a.X * b.Y - a.Y * b.X, a | b)); if (t < .06) continue; const double vb = FMath::Max(3.4, FMath::Sqrt(2.3 * 8 / t)); lim = FMath::Min(lim, FMath::Sqrt(vb * vb + 2 * 2.2 * FMath::Max(0., L - 7))); } // bends
	// others: whoever is in the lane, whoever will be there when we are, closed barriers
	const double nose = C->Spec().HalfL / 100, half = C->Spec().HalfW / 100, reach = 14 + v * 3.4; Gap = 1e4f; double ahead = 0; bYield = bGate = false; bool fixed = false; const ADkTraffic* Tr = PC->Traffic; double room = 1e4; bool queue = false; /* what stands still before a closed barrier waits as we do */
	if (Tr) for (const auto& t : Tr->Things)
	{
		if (t.A == C || !t.Level(C->GetActorLocation().Z) || FVector2D::DistSquared(t.P, P) > FMath::Square(reach + 40)) continue; const bool gate = !t.A && t.R > 2; const double sp = t.V.Size(), wide = t.R < 1 ? .55 : gate ? t.R : .95;
		for (double L = 0; L < reach + 30; L += 1.5)
		{
			FVector2D d; const FVector2D q = Way(L, off, &d); const double x = (t.P - q) | d; if (x < -.76 || x > .76) continue; const FVector2D n(-d.Y, d.X); const double y = (t.P - q) | n, along = t.V | d; const double g = L + x - nose - (gate ? .6 : t.R); if (L + x < nose * .5) break;
			if (FMath::Abs(y) < half + wide + .25 && L < (gate ? reach + 30 : reach)) { if (gate && g < -1) break; if (gate) queue = true; if (g < Gap) { Gap = FMath::Max(0., g); ahead = FMath::Max(0., along); fixed = sp < .4 && !gate; bGate = gate; } }
			if (along < -1.5 && FMath::Abs(y) < half + wide + .75 && L < reach) { Meet = .7f; lim = FMath::Min(lim, FMath::Max(6.5, v - 6 * Dt)); } /* somebody comes towards us on a narrow road: over to the right, slower */
			if (FMath::Abs(y - half * 2 - 1.5) < half + wide + .2 && along < 1) room = FMath::Min(room, L + x + (along < -1 ? along * 5 : 0)); // the other lane: is there space to go round something
			break;
		}
		if (t.R < 1) for (double s = 0; s < 3.7; s += .6)
		{ // people: also those who are about to step out
			const FVector2D p = t.P + t.V * s; bool in = false; for (double L = 0; L < reach + 4; L += 1.5) { FVector2D d; const FVector2D q = Way(L, off, &d); const double x = (p - q) | d; if (x < -.76 || x > .76) continue; if (L + x < nose * .8) break; const double y = FMath::Abs((p - q) | FVector2D(-d.Y, d.X)); if (y < half + .95 && s < L / FMath::Max(v, 1.) + 1.6) { in = true; const double g = FMath::Max(0., L + x - nose - t.R - .8); if (g < Gap) { Gap = g; ahead = 0; fixed = false; } } else if (y < half + 1.3 && L < 5 + v * 1.7) lim = FMath::Min(lim, 8.3); break; } if (in) break;
		}
		if (sp > 1.2 && t.A) for (double s = .6; s < 3.6; s += .4)
		{ // crossing our way: paths meet at about the same time
			const FVector2D q = t.P + t.V * s; const double L = v * s; if (L > reach) break; if (v * s < 2.5 && v > 1.5) continue; /* already out there: get across */ FVector2D d; const FVector2D w = Way(L + nose, off, &d); if (FMath::Abs(t.V.GetSafeNormal() | d) > .8 || (w - q).Size() > t.R + 1.9 || ((t.P - P) | F) < 1) continue; if (Creep <= 0) { const double g = FMath::Max(0., L - 5.); if (g < Gap) { Gap = g; ahead = 0; fixed = false; bYield = true; } } break;
		}
	}
	// whoever stands right before the bonnet: in a bend the way leads past them, but the car itself does not
	if (Tr && Back <= 0) for (const auto& t : Tr->Things) if (t.R < 1 && t.Level(C->GetActorLocation().Z)) for (double s = 0; s < 1.3; s += .4)
	{
		const FVector2D d = t.P + t.V * s - P; const double x = d | F, y = d.X * F.Y - d.Y * F.X; if (x < nose * .6 || x > nose + 1.6 + v * .7 || FMath::Abs(y) > half + t.R + .35) continue;
		const double g = FMath::Max(0., x - nose - t.R - .5); if (g < Gap) { Gap = g; ahead = 0; fixed = t.V.Size() < .4; bYield = false; } break;
	}
	// a roundabout: whoever is in it goes first
	Ring -= v * Dt; if ((RingT -= Dt) < 0) { RingT = .3f; Ring = 1e4f; auto Is = [&](double L) { FVector2D d; const FVector2D q = Point(P, L, &d); const int32 r = W->Nav.Nearest(q, d, 3, true, false); return r >= 0 && W->Nav.Edges[r].bRoundabout; }; if (!Is(.01)) for (double L = 2; L < 45; L += 1.5) if (Is(L)) { Ring = L; break; } }
	if (Ring < 45)
	{
		lim = FMath::Min(lim, FMath::Sqrt(16 + 2 * 2. * FMath::Max(0., Ring - nose - 3))); const double stop = Ring - nose - 3.2; if (Tr && stop > -1.8 && Creep <= 0) for (const auto& t : Tr->Things) if (t.Level(C->GetActorLocation().Z))
		{
			const double sp = t.V.Size(); if (!t.A || t.A == C || sp < 1 || ((t.P - P) | F) < 1) continue; const FVector2D q = Point(P, Ring + 2); const double d0 = (t.P - q).Size(); if (d0 > 32) continue; bool comes = false; for (double s = .3; s < 3.4 && !comes; s += .3) { const double r = (t.P + t.V * s - q).Size(); comes = r < 6 && r < d0; } if (comes && FMath::Max(0., stop) < Gap) { Gap = FMath::Max(0., stop) + 2.6; if (stop < .5) Gap = 1; ahead = 0; fixed = false; bYield = true; break; }
		}
	}
	Creep -= Dt; if (bYield && v < .6) { if ((Waited += Dt) > (Ring < 45 ? 12 : 5)) { Waited = 0; Creep = 3; } } else if (!bYield) Waited = 0;
	double want = lim; if (Gap < 200) want = FMath::Min(want, Gap < (fixed && AsideM <= 0 ? 4.6 : 1.8) ? 0 : FMath::Sqrt(ahead * ahead + 2 * 2.6 * FMath::Max(0., Gap - (fixed ? 5. : 2.6))));
	{ // wedged between others: say so instead of standing there for good, but have patience in the queue for a barrier
		bool bar = bGate; if (Tr) for (const auto& t : Tr->Things) bar |= !t.A && t.R > 2 && FVector2D::DistSquared(t.P, P) < 62500; Stand = v > 1 || bar ? 0 : Stand + Dt; if (Stand > 45) { Off(PC, TEXT("Autopiloten kan ikke komme videre her. Nu er det dig")); C->Drive(0, 0, 0, true); return; }
	}
	// something that does not move: round it when the other lane is free
	if (Aside == 0 && fixed && Gap < 9 && v < 1 && !queue) { if ((Still += Dt) > 3 && Gap < 3) { bool behind = false; for (const auto& t : Tr->Things) if (t.Level(C->GetActorLocation().Z) && (t.A != C)) { const FVector2D d = t.P - P; const double x = d | F; behind |= x < 0 && x > -nose - 4.5 - t.R && FMath::Abs(d.X * F.Y - d.Y * F.X) < half + t.R + .3; } if (!behind) { Still = 1.5f; Back = 1.8f; BackSteer = 0; Backs++; } } else if (Still > 3 && room > (PC->Limit > 60 ? 90 : 32)) { AsideM = Gap + 13; Still = 0; Passes++; UE_LOG(LogTemp, Display, TEXT("DK pilot goes round something %.0f m ahead"), Gap); } } else if (v > 1) Still = 0;
	AsideM -= v * Dt; const float side = AsideM > 0 ? -(half * 2 + 1.5f) : 0; Aside = FMath::FInterpConstantTo(Aside, side, Dt, FMath::Max(.6f, float(v) * .7f)); if (AsideM > 0) { want = FMath::Min(want, 4.); if (Gap < 9 && fixed && FMath::Abs(Aside - side) > .3f) want = FMath::Max(want, 1.4); }
	Want = want * 3.6f; const double look = FMath::Clamp(4.5 + v * .62, 5., 21.); const FVector2D T = Way(look, off) - P; FVector2D d0; const FVector2D c0 = Way(.01, off, &d0); const double err = (P - c0) | FVector2D(-d0.Y, d0.X); /* m to the left of where we should be */ const double ang = FMath::Atan2(-(F.X * T.Y - F.Y * T.X), F | T) + FMath::Clamp(err * .06, -.12, .12); Steer = FMath::FInterpConstantTo(Steer, float(FMath::Clamp(ang * 1.7, -1., 1.)), Dt, 4.f);
	if (Back > 0)
	{ // backwards, but not over anybody
		Back -= Dt; bool free = true; if (Tr) for (const auto& t : Tr->Things) if (t.Level(C->GetActorLocation().Z) && (t.A != C)) for (double s = 0; s < 1.3; s += .6) { const FVector2D d = t.P + t.V * s - P; const double x = d | F; if (x < 0 && x > -nose - 2.6 - t.R && FMath::Abs(d.X * F.Y - d.Y * F.X) < half + t.R + .5) free = false; } if (free) C->Drive(0, .6f, BackSteer, false); else C->Drive(0, 0, 0, true); return;
	} if (FMath::Abs(ang) > 1) want = FMath::Min(want, 3.);
	const double dv = want - v; if (Gap < v * v / 11 + .8 && v > 1.5) C->Drive(0, 1, Steer, false); /* everything on the brake */ else if (want < .3) C->Drive(0, kmh > 1 ? FMath::Clamp(v / 4, .3, 1.) : 0, Steer, v < .5); else C->Drive(dv > 0 ? FMath::Clamp(dv / 3.4, .12, .75) : 0, dv < -.4 && kmh > 2 ? FMath::Clamp(-dv / 2.4, .08, 1.) : 0, Steer, false);
	Tried = want > 1.2 && v < .5 ? Tried + Dt : 0; if (Tried > 3) { Tried = 0; Backs++; if ((P - StuckAt).Size() > 20) { StuckAt = P; Stucks = 0; } if (++Stucks > 5) { Off(PC, TEXT("Autopiloten kan ikke komme videre her. Nu er det dig")); C->Drive(0, 0, 0, true); return; } if (Stucks % 3 == 0) { if (!PC->ToRoad()) C->Upright(); return; } Back = 2; BackSteer = -FMath::Sign(ang) * .8f; } // stands against something it does not know: back out like a driver
}
FString FDkPilot::Status() const { return !bOn ? FString() : Law > 0 ? FString(TEXT("AUTOPILOT   holder ind for politiet")) : bGate ? FString(TEXT("AUTOPILOT   venter ved bommen")) : bYield ? FString(TEXT("AUTOPILOT   holder tilbage")) : Gap < 14 ? FString(TEXT("AUTOPILOT   holder afstand")) : FString(TEXT("AUTOPILOT")); }
void FDkPilot::Test(ADkPlayerController* PC, float Dt)
{ // -DkPilot [-DkGoal=E,N] [-DkBlock] [-DkPress] [-DkLaw: two accidents, then wanted]: drives there, or two minutes along the road; counts what goes wrong
	static float Long = [] { float l = 420; FParse::Value(FCommandLine::Get(), TEXT("DkLong="), l); return l; }(); static float T = 0, over = 0, off = 0, L = 0, S = 0; static int32 I = 0, n = 0; static double Way = 0; static FVector2D O; T += Dt; ADkTraffic* Tr = PC->Traffic; if (I == 0) { if (T < 6) return; if (!PC->InCar()) { PC->ToRoad(); PC->Me->SetActorHiddenInGame(true); PC->Me->SetActorEnableCollision(false); PC->Me->GetCharacterMovement()->DisableMovement(); PC->Possess(PC->MyCar); T = 3; return; } float To[2] = { 0, 0 }; FString D; if (FParse::Value(FCommandLine::Get(), TEXT("-DkGoal="), D, false)) { FString a, b; D.Split(TEXT(","), &a, &b); PC->SetDestination(FVector2D(FCString::Atod(*a), FCString::Atod(*b)), TEXT("pr\u00f8ven")); } if (FParse::Param(FCommandLine::Get(), TEXT("DkPress"))) { bHand = true; return; } Toggle(PC); if (FParse::Param(FCommandLine::Get(), TEXT("DkBlock")) && Tr) { FVector2D d; if (Path.Num() < 2) { Path = PC->Route; At = 0; } const FVector2D q = Point(PC->EN(), 70, &d) + FVector2D(d.Y, -d.X) * 1.5; double z = 0; ADkWorld::Get(PC)->Ground(q, z); Tr->Park(7, FLinearColor(.35f, .01f, .012f), FTransform(FRotator(0, FMath::RadiansToDegrees(FMath::Atan2(-d.Y, d.X)), 0), DkGeo::ToWorld(q.X, q.Y, z))); } /* a car left in our lane */ if (!bOn) { UE_LOG(LogTemp, Display, TEXT("DK pilot would not start")); FPlatformMisc::RequestExit(false); } I = 1; T = 0; O = PC->EN(); return; }
	ADkCar* C = PC->InCar(); if (!C) return; const FVector2D P = PC->EN(); Way += (P - O).Size(); O = P; const float k = FMath::Abs(C->Kmh()); if (k > PC->Limit + 5) over += Dt; float d = 0; ADkWorld::Get(PC)->Nav.Nearest(P, PC->Heading(), 60, true, false, nullptr, &d); if (d > 5) off += Dt; if (k < 1) S += Dt;
	static float halt = 0, hold = 3; static FString hs; FParse::Value(FCommandLine::Get(), TEXT("-DkHold="), hold); static const bool bHalt = FParse::Value(FCommandLine::Get(), TEXT("-DkHalt="), hs, false); if (bHalt && halt < hold) { FString a, b; hs.Split(TEXT(","), &a, &b); if (halt > 0 || (P - FVector2D(FCString::Atod(*a), FCString::Atod(*b))).Size() < 1.5) { halt += Dt; C->Drive(0, k > 2 ? 1 : 0, Steer, k < 3); if (halt >= hold) UE_LOG(LogTemp, Display, TEXT("DK pilot halted at %.1f,%.1f, put back: %d, now %.1f high"), P.X, P.Y, FParse::Param(FCommandLine::Get(), TEXT("DkPut")) ? PC->ToRoad() : -1, C->GetActorLocation().Z / 100); return; } }
	static const bool bLawT = FParse::Param(FCommandLine::Get(), TEXT("DkLaw")); if (bLawT && PC->Police && bOn) { static int32 k0 = 0; if (k0 == 0 && T > 15) { k0 = 1; PC->Police->Report(ADkPolice::Crash); PC->Police->Report(ADkPolice::Person); } if (k0 == 1 && T > 32) { k0 = 2; UE_LOG(LogTemp, Display, TEXT("DK pilot law: wanted %d after two accidents"), PC->Police->Wanted); PC->Police->Wanted = 1; } }
	const bool was = bOn; if (bOn) Drive(PC, C, Dt); else C->Drive(0, 1, 0, true); const bool end = was && !bOn || I == 2; if ((L += Dt) > 5 || was && !bOn) { L = 0; UE_LOG(LogTemp, Display, TEXT("DK pilot t=%.0f %.0f,%.0f,%.1f %s %.0f km/h (may %.0f, limit %d) gap %.0f %s, %.1f m from the middle, driven %.0f m, left %.0f m, hits %d, backs %d, passed %d, too fast %.0f s, off the road %.0f s, still %.0f s"), T, P.X, P.Y, C->GetActorLocation().Z / 100, *PC->Street, k, Want, PC->Limit, FMath::Min(Gap, 999.f), *Status(), d, Way, PC->RemainM, Tr ? Tr->Hits : 0, Backs, Passes, over, off, S); }
	if (PC->Route.Num()) { const bool m = n == 2 && T > 64; /* one picture of the large map with the way on it */ if (m != PC->bMap && (m || n == 3)) { PC->bMap = m; PC->MapC = PC->EN(); PC->MapScale = 9000; } }
	if (T > 8 + n * (PC->Route.Num() && !FParse::Param(FCommandLine::Get(), TEXT("DkShut")) ? 32 : 12) && n < 7) PC->Shot(FString::Printf(TEXT("a_%d"), n++)); if (T > (PC->Route.Num() ? Long : 120) || end && I == 1) { if (I == 1) { UE_LOG(LogTemp, Display, TEXT("DK pilot test done")); PC->Shot(TEXT("a_end")); I = 2; T = 1000; L = -9; } else if (T > 1002) { FPlatformMisc::RequestExit(false); I = 3; } }
}
void FDkPilot::Keys(ADkPlayerController* PC, float Dt)
{ // -DkPilot -DkPress: the same keys as a player has, through the same door
	struct FPress { float T; FKey K; float Len; bool bWant; }; static const FPress S[] = { { 1, EKeys::X, .1f, true }, { 9, EKeys::A, .2f, false }, { 11, EKeys::X, .1f, true }, { 14, EKeys::X, .1f, false }, { 16, EKeys::X, .1f, true }, { 19, EKeys::W, .3f, false }, { 21, EKeys::X, .1f, true }, { 24, EKeys::SpaceBar, .3f, false } }; static float T = 0; const float w = T; T += Dt;
	for (const FPress& p : S)
	{
		if (w < p.T && T >= p.T) PC->InputKey(FInputKeyEventArgs::CreateSimulated(p.K, IE_Pressed, 1.f)); if (w < p.T + p.Len && T >= p.T + p.Len) PC->InputKey(FInputKeyEventArgs::CreateSimulated(p.K, IE_Released, 0.f));
		if (w < p.T + 1 && T >= p.T + 1) UE_LOG(LogTemp, Display, TEXT("DK pilot key %s: autopilot %s, %s, %.0f km/h"), *p.K.ToString(), bOn ? TEXT("on") : TEXT("off"), bOn == p.bWant ? TEXT("right") : TEXT("WRONG"), PC->InCar() ? PC->InCar()->Kmh() : 0.f);
	}
	if (T > 27) { UE_LOG(LogTemp, Display, TEXT("DK pilot keys done")); FPlatformMisc::RequestExit(false); }
}
