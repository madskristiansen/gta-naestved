#pragma once
#include "CoreMinimal.h"
#include "DkGeo.h"
#include "GameFramework/Actor.h"
#include "DkBreak.h"
#include "DkGirl.h"
#include "DkNet.generated.h"

/** Places in packets are floats in cm from a point that all games and the server share (zone 32), whatever Unreal's zero is in this game. Good to a few mm within 40 km of it; a larger world needs packets with a tile in them. */
namespace DkWire { constexpr double E = 676000, N = 6126000; inline FVector Zero() { return FVector((E - DkGeo::Frame().E) * 100, -(N - DkGeo::Frame().N) * 100, 0); } inline FVector Pos(const float* p) { return FVector(p[0], p[1], p[2]) + Zero(); } inline void Set(float* p, const FVector& w) { const FVector v = w - Zero(); p[0] = v.X; p[1] = v.Y; p[2] = v.Z; } }
#pragma pack(push, 1)
/** What one player tells the others, 20 times a second. Unreal axes, cm. */
struct FDkState { uint8 Kind = 0 /*0 on foot, 1 car, 2 plane or boat*/, Flags = 0 /*1 in the air, 2 crouching, 4 headlights 8 away: only the parked car, 16 their car is dented*/, CraftType = 0 /*0 plane 1 motor 2 sail 3 dinghy*/; int16 Craft = -1; float Car[3], CarR[3], CarV[3], Steer = 0, P[3], PV[3], Yaw = 0, C[3], CR[3], CV[3]; uint8 Model = 4, Col[3] = {}; FDkLook Look; uint8 Plate[8] = {}; };
struct FDkHit { uint32 N; float Pos[3], Dir[3], Vel[3], Half, Top, Ground, Len; };
struct FDkAir { float Hour, UtcOff; int32 Day; float Cloud, Rain, Snow, Depth, Wind, From, Gust, Vis, Temp, Humid; int32 Code; };
/** What is in a cell of one metre: metres east, north and up; 0 nothing, 1 to 15 a kind of block, 255 as it was from the start. */ struct FDkCell { int32 X, Y; int16 Z; uint8 What, Spare; };
#pragma pack(pop)

/** Another player as seen here: their car, their figure, and the plane or boat they are in. */
UCLASS() class ADkGuest : public AActor
{
	GENERATED_BODY()
public:
	ADkGuest(); UPROPERTY() TObjectPtr<class UDkDents> Dents; double DentAt = 0; void Take(const FDkState& S); virtual void Tick(float Dt) override; void Leave(); FVector Head() const; FString Name; int32 Id = 0; double Heard = 0; uint32 Seq = 0; FDkState S; bool bAny = false; FColor Colour() const; FTransform Stands() const;
private:
	void Figure(); UPROPERTY() TObjectPtr<class ADkMate> Mate; int32 Body = -1; UPROPERTY() TObjectPtr<class UBoxComponent> CarBox; UPROPERTY() TArray<TObjectPtr<class UStaticMeshComponent>> CarM; UPROPERTY() TArray<TObjectPtr<class USpotLightComponent>> Heads; UPROPERTY() TObjectPtr<class UCapsuleComponent> Cap; UPROPERTY() TObjectPtr<class USkeletalMeshComponent> Man; UPROPERTY() TObjectPtr<class UAnimSequence> Now; UPROPERTY() TObjectPtr<class UBoxComponent> CraftBox; UPROPERTY() TArray<TObjectPtr<class UStaticMeshComponent>> CraftM; int32 Shown = -1, Taken = -1; float Roll = 0, Spin = 0, Swing = 0; double Got = 0; bool bFresh = true; int32 Look = -1; uint32 LookC = 0; FString Plate; UPROPERTY() TArray<TObjectPtr<class UProceduralMeshComponent>> Plates; float MidZ = 56, WheelR = 30.1f; void Dress(); void Move(USceneComponent* C, const float* P, const FRotator& R, const float* V, float Dt); void Free();
};

/** Playing together: one game is the host, the others send it their state over UDP and get everybody else's back. The game joins the world that is open to everybody when it starts, until the player chooses to be alone (ServerAuto); -DkAlone: not this time. */
UCLASS() class ADkNet : public AActor
{
	GENERATED_BODY()
public:
	ADkNet(); virtual void BeginPlay() override; virtual void Tick(float Dt) override; virtual void EndPlay(const EEndPlayReason::Type R) override; static ADkNet* Get(const UObject* C);
	/** Tells the server what we dug or built, up to 16 cells. */ void Dig(const TArray<FDkCell>& C); bool Host(); /** An address, or nothing to look for a game on the local network. */ bool Join(const FString& Address); /** A house that was closed again: its damage has to be done anew when we come back. */ void Healed(const FBox& B); bool Shared() const { return bServer; } FString Address, Code; void Remember(bool bAuto); void Stop(); /** The player chose to go: next time they are put where the world remembers them, not where they are by then. */ void Leave() { bPlaced = false; } void Broke(const FDkRam& R, float Len); bool On() const { return Mode != 0; } /** In a world on a server, or trying to get there. */ bool Seeks() const { return bServer || Again > 0 || Mode == 2 && Address == TEXT("*"); } bool Client() const { return Mode == 2; } FString Status() const; FString MyAddress() const; FString Name; static constexpr int32 Port = 7787, Max = 8, Room = 48; UPROPERTY() TArray<TObjectPtr<ADkGuest>> Guests; bool bApply = false;
private:
	struct FPeer { TSharedPtr<class FInternetAddr> A; int32 Id; double Heard; int32 Sent = 0; }; struct FOld { int32 From; FDkHit H; int32 Left = 5; double At = 0, Until = 0; }; int32 Mode = 0, Me = 0; class FSocket* So = nullptr; TArray<FPeer> Peers; TSharedPtr<class FInternetAddr> To; double Hello = 0, Heard = 0, Began = 0, Next = 0, NextAir = 0, HitAt = 0; uint32 Token = 0, Seq = 0, HitN = 0, Secret = 0; bool bIn = false; FString Said; bool bServer = false, bPlaced = false; uint32 World = 0; TArray<FDkHit> Past; TArray<uint8> Did; TMap<uint32, TPair<FDkHit, bool>> Early; TMap<int32, double> Until; int32 Scan = 0, JoinNo = 0; double NextAck = 0, Again = 0, InAt = 0, StartAt = 0; uint8 MyKey[16] = {}; void Relive(double t); TArray<FOld> Out, Todo, All; TSet<uint64> Seen;
	bool Open(int32 InPort); void Send(uint8 Type, uint8 Id, uint32 N, const void* D, int32 Len, const class FInternetAddr& A); void Spread(uint8 Type, uint8 Id, uint32 N, const void* D, int32 Len, int32 Except = -1); void Read(); void Handle(const uint8* D, int32 Len, const class FInternetAddr& A); ADkGuest* Guest(int32 Id, bool bMake); void Drop(int32 Id); void Hit(int32 From, const FDkHit& H); void Mine(FDkState& S) const; uint32 Key(const class FInternetAddr& A) const;
};
