// Nisser: small folk who live in gardens and woods. Every one is made from a number of its own, so no two are alike.
#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DkMesh.h"
#include "DkNisse.generated.h"

/** What one of them is like. The same number always gives the same one, in every game. */
struct FDkNisse
{
	enum EAge { Child, Young, Grown, Old }; uint32 Seed = 0; int32 Age = Grown; bool bGirl = false; float Tall = .6f; /* metres without the hat */ FString Name;
	float Wide = 1, Belly = .3f, Head = 1, Nose = .2f, NoseL = 1, Cheek = 1, Jaw = 0, Chin = 0, Eye = 1, EyeGap = 1, Ear = 1, EarTip = .3f, Smile = .5f, Brow = 1, Leg = 1; FLinearColor Skin, Hair, Iris;
	int32 HatKind = 0, HatPat = 0, Tip = 0, Brim = 0, Beard = 0, HairKind = 0, Coat = 0, CoatPat = 0, Leg0 = 0, Holds = 0; float HatL = 1, HatBend = .4f, HatTurn = 0, BeardL = 1, BeardW = 1, Hem = 1; bool bGlasses = false, bFreckles = false, bScarf = false, bApron = false; FLinearColor Hat, Hat2, Coat1, Coat2, Trouser, Boot, Belt, Scarf;
	/** Family: the hats of those who live together are of different colours. */ static FDkNisse Make(uint32 Seed, int32 Place = 0, int32 Role = -1); /** A name of two words, at most 20 letters; Girl: 1 yes, 0 no, -1 either. */ static FString Called(uint32 Seed, int32 Girl = -1); /** What the companion of a player is called: everybody works out the same. */ static FString MateOf(const FString& Owner, int32 Kind);
};

UCLASS() class ADkNisse : public AActor
{
	GENERATED_BODY()
public:
	ADkNisse(); void Setup(const FDkNisse& K, const FVector& Home, float Yaw); /** One more piece of the body; true when all are there. */ bool Grow(); virtual void Tick(float Dt) override; void Say(const TCHAR* Kind); FString Caption() const; float Said() const { return SaidT; } FDkNisse N; FVector Home = FVector::ZeroVector; uint64 Cell = 0; bool bPose = false; float MakeMs = 0; int32 Tris = 0;
private:
	UPROPERTY() TObjectPtr<class USkeletalMeshComponent> Bones; UPROPERTY() TObjectPtr<class UAudioComponent> Voice; UPROPERTY() TArray<TObjectPtr<UObject>> Hold; TArray<FTransform> G; float Size = .4f, SaidT = 0, T = 0, Yaw = 0, Sole = 0, SoleT = 0, Fear = 0, Hop = 0, LookT = 0; int32 Piece = 0, Act = 0, Busy = 0; const struct FDkLine* Line = nullptr; FVector Goal, From; FRandomStream R;
	int32 Bone(const TCHAR* End, int32 Side = 0) const; FVector At(int32 B) const { return G.IsValidIndex(B) ? G[B].GetLocation() : FVector::ZeroVector; } void Put(FDkMeshes& M, int32 B); bool Free(const FVector2D& P) const;
};

/** Puts them where they live, a few families around the player. */
UCLASS() class ADkNisser : public AActor
{
	GENERATED_BODY()
public:
	ADkNisser() { PrimaryActorTick.bCanEverTick = true; } virtual void Tick(float Dt) override; static ADkNisser* Get(const UObject* C); ADkNisse* Near(const FVector& P, float MaxCm) const; const ADkNisse* Speaker(const FVector& P) const; void Talk(ADkNisse* A); void Test(class ADkPlayerController* PC, float Dt); UPROPERTY() TArray<TObjectPtr<ADkNisse>> All;
private:
	double SeeT = 0; float Quiet = 6, TestT = 0; int32 TestI = 0; TSet<uint64> Nobody; bool Place(const FIntPoint& C, FVector2D& P) const;
};
