#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "DkNav.h"
#include "DkGirl.h"
#include "DkPilot.h"
#include "DkGame.generated.h"

class ADkRadio; class ADkMast; class ADkTraffic; class ADkShops; class ADkWeather; class ADkCraft; class ADkSites; class ADkPerson; class ADkPeople; class ADkCar; class ADkCharacter; class ADkWorld;

UCLASS() class ADkGameMode : public AGameModeBase { GENERATED_BODY() public: ADkGameMode(); virtual void InitGame(const FString& M, const FString& O, FString& E) override; };

UCLASS() class ADkPlayerController : public APlayerController
{
	GENERATED_BODY()
public: FDkLook Look;
	virtual void BeginPlay() override; virtual void PlayerTick(float Dt) override;
	/** Current street, updated with hysteresis so it does not flicker at junctions. */
	FString Street; int32 StreetEdge = -1, Limit = 0; bool bMap = false, bDebug = false; float MapScale = 3000; FVector2D MapC;
	TArray<FVector2D> Route; TArray<double> RouteLeft; /* metres from each point to the end */ FVector2D DestEN = FVector2D::ZeroVector; bool bRouteFar = false; int32 RouteNet = 0; TArray<int32> RouteEdges; FString DestName; float RouteM = 0, RouteS = 0, RemainM = 0; int32 RouteAt = 0; FString NextTurn; float NextTurnM = 0; FString Toast; float ToastT = 0;
	bool bPhoto = false, bPhotoTest = false, bPhotoSaved = false; int32 PhotoN = 0; double PhotoT = 0; static constexpr int32 PhotoAll = 400;
	/** Back to where the shared world remembers us, with our car. */ void Restore(const struct FDkState& S); /** A public place to begin in the open world, away from the player's own start place, which is often home. */ bool Newcomer(struct FDkState& S) const; bool bRestore = false; TSharedPtr<struct FDkState> Waits; float StartT = 0; void Shot(const FString& N); void ToRunway(class ADkPlane* P); void Net(float Dt); void FixTest(float Dt); void HoleTest(float Dt); FVector Safe = FVector::ZeroVector; float SafeT = 0; bool SetDestination(const FVector2D& EN, const FString& Name, bool bQuiet = false); FVector2D EN() const; FVector2D Heading() const; ADkCar* InCar() const; ADkCraft* InCraft() const; UPROPERTY() TObjectPtr<ADkSites> Sites; UPROPERTY() TObjectPtr<class ADkDive> Dive; friend struct FDkPilot; FDkPilot Pilot; /** The player on foot, also while they drive. */ ADkCharacter* Body() const { return Me; } UPROPERTY() TObjectPtr<ADkCraft> NearCraft; UPROPERTY() TObjectPtr<ADkWeather> Weather; UPROPERTY() TObjectPtr<ADkShops> Shops; UPROPERTY() TObjectPtr<ADkMast> Mast; UPROPERTY() TObjectPtr<class ADkPark> Park; UPROPERTY() TObjectPtr<class ADkZoo> Zoo; UPROPERTY() TObjectPtr<ADkRadio> Radio; UPROPERTY() TObjectPtr<ADkTraffic> Traffic; UPROPERTY() TObjectPtr<class ADkTrains> Trains; UPROPERTY() TObjectPtr<class ADkSigns> Signs; UPROPERTY() TObjectPtr<class ADkShips> Ships; UPROPERTY() TObjectPtr<class ADkFerries> Ferries; friend class ADkFerries; UPROPERTY() TObjectPtr<class ADkAquas> Aqua; friend class ADkAquas; UPROPERTY() TObjectPtr<class ADkPolice> Police; UPROPERTY() TObjectPtr<class ADkJobs> Jobs; /** Next model in the garage, or a certain one. */ void SwapCar(int32 K = -1); /** The car, with us in it, on the road nearest to a place. */ void ToStation(const FVector2D& EN); bool bRun = false; float Fell = 0; void EnterExit(); ADkCar* Car() const { return MyCar; } UPROPERTY() TObjectPtr<ADkPeople> People; UPROPERTY() TObjectPtr<ADkPerson> Chat; void Talk(float Dt); void Ask(int32 I); void TalkTest(float Dt); bool bTalkTest = false; float TalkT = 0; int32 TalkI = 0; bool bStarted = false;
private:
	UPROPERTY() TObjectPtr<ADkCar> MyCar; UPROPERTY() TObjectPtr<ADkCharacter> Me; FString Cand; float CandT = 0, Steer = 0, RerouteT = 0; TSharedPtr<class SWidget> SearchW; /** F8: a report of what is wrong, see DkReport.h. */ TSharedPtr<struct FDkReport> Flaw; float ReportT = 0; void OpenReport(); void ReportTick(float Dt); void ReportTest(float Dt);
	void RestoreTick(float Dt); float RestoreT = 0, MoveT = 0; FTransform RCar, RMan; int32 RModel = 4; FLinearColor RCol; bool bRDrive = false; /** Puts the car in its lane on the nearest free stretch of road. */ bool ToRoad(); bool TakeCar(); void CarTest(float Dt); void StuckTest(float Dt); void WatchStuck(float Dt, bool bPush); float StuckS = 0; void Begin(); void UpdateStreet(float Dt); void UpdateRoute(float Dt); void Horizon(float Dt); float HorizonT = 0; int32 FarTold = 0; float EdgeStop = 0; /* > 0: the ground ahead is missing, the autopilot stops too */ void OpenSearch(); void OpenNet(); void OpenLook(); void Wear(); void LookTest(float Dt); void CloseSearch(); void Autotest(float Dt); void KeyTest(float Dt); static bool DentTest(ADkPlayerController* PC, class ADkCar* C, float Dt); static bool HedgeTest(ADkPlayerController* PC, class ADkCar* C, float Dt); void CrashTest(float Dt); void SprintTest(float Dt); void FlyTest(float Dt); void ShopTest(float Dt); void LifeTest(float Dt); bool bLife = false; float LifeT = 0; int32 LifeI = 0; bool bShopTest = false, bWalk = false; float WalkT = 0; FString ShopWant; int32 ShI = 0; float ShT = 0; void Photo(); void PhotoTick(); bool bFly = false; float FlyT = 0; int32 FlyI = 0; FVector FlyA; bool bSprint = false; float SprT = 0, SprM = 0; int32 SprI = 0; float CrashKmh = 0, CrashT = 0; int32 CrashI = 0; bool bKeys = false; float KeyT = 0; int32 KeyI = 0; 
	int32 TestI = 0; float TestT = 0, TestLog = 0; TArray<FString> Shots; FVector2D DriveTo; bool bDrive = false, bTest = false; double FrameSum = 0, FrameMax = 0; int32 Frames = 0, Slow = 0; float Stuck = 0, Rev = 0, RevSteer = 0; int32 Tries = 0, Reverses = 0; double TryAt = 0; int32 Resets = 0; double Driven = 0;
};

UCLASS() class ADkHud : public AHUD { GENERATED_BODY() public: virtual void DrawHUD() override; private: void Map(float X, float Y, float W, float H, const FVector2D& C, float Metres, bool bFull); void Txt(const FString& S, float X, float Y, float Size, FLinearColor C, bool bCentre = false, bool bBold = false); };
