#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DkPeople.generated.h"

struct FDkLine { FString Text, Da; /* the same in Danish, where Text is not */ TArray<uint8> Pcm; TArray<float> Loud; int32 Rate = 22050; float Len = 0; };
/** Everything people can say, read from data/world/npc (see pipeline/npc_voices.py). */
struct FDkTalk { TMap<FString, TArray<FDkLine>> Say; TArray<TPair<FString, FString>> Ask; TArray<FString> Names; static FDkTalk& Get();
	/** What is said in the country round P: its own language if we have it (pipeline/foreign_voices.py), else Danish. -DkLand=de: as in that country. */ static FDkTalk& At(const FVector& P); /** The lines of a kind there, Danish ones if that language lacks them. */ static const TArray<FDkLine>* Lines(const FVector& P, const FString& K);
private:
	static FDkTalk Read(const FString& Dir);
};

UCLASS() class ADkPerson : public AActor
{
	GENERATED_BODY()
public:
	ADkPerson(); void Setup(int32 InWho, int32 Look, int32 Edge, float At, bool bForward); virtual void Tick(float Dt) override;
	/** Speaks one line of a kind; Pick < 0 chooses at random. */
	void Say(const FString& Kind, int32 Pick = -1); bool Talking() const { return Line != nullptr; } FString Caption() const { return Line ? Line->Text : FString(); } FString Under() const { return Line ? Line->Da : FString(); } FString Name() const;
	/** Ends a pause three times as soon: somebody waits for us. */ void Hurry(float Dt) { Pause = FMath::Max(0.f, Pause - Dt * 2); }
	void Stand(int32 InWho, int32 Look, const FVector& Feet, float InYaw); bool bPost = false, bDown = false; FVector Was = FVector::ZeroVector, Vel = FVector::ZeroVector; float DownT = 0, Smear = 0, Sole = 0, SoleT = 0; void Struck(const FVector& V, const FVector& At); bool bSit = false; /* in a chair, his middle a little over it */ float PostYaw = 0; /* one of the council's crew: goes straight to CrewTo and works there, facing CrewLook */ /** A police officer: runs, goes round what is in the way, hops over low fences. */ bool bCop = false; float CrewV = 135, Blocked = 0; void Uniform(int32 I); bool bCrew = false; FVector CrewTo, CrewLook; const TCHAR* CrewAct = TEXT("idle"); void Wear(class USceneComponent* C); void Dodge(const FVector& From, const FVector& Vel); int32 Who = 0; bool bChat = false; FVector LookAt; int32 Edge = -1;
private:
	UPROPERTY() TObjectPtr<class USkeletalMeshComponent> Mesh; UPROPERTY() TObjectPtr<class UCapsuleComponent> Cap; UPROPERTY() TObjectPtr<class UAudioComponent> Voice; UPROPERTY() TObjectPtr<class UAnimSequence> Now;
	const FDkLine* Line = nullptr; float LineT = 0, S = 0, Yaw = 0, Pause = 0, Pitch = 1, Mouth = 0, Off = 1.05f, Peek = 0; bool Free(const FVector2D& P) const; bool Clear(float s); public: bool bStuck = false; private:  bool bFwd = true; double DodgeT = 0; FVector DodgeV = FVector::ZeroVector; FName Jaw; FString Act = TEXT("idle"); float ActRate = 1; TMap<FString, int32> Last; FRandomStream R; float HopT = 0; FVector Slide(const FVector& L, FVector s); void Anim(const TCHAR* N, float Rate = 1); FVector2D Point(float s, FVector2D* Dir = nullptr) const; void NextEdge();
};

/** Keeps a dozen or so people walking on the pavements around the player. */
UCLASS() class ADkPeople : public AActor
{
	GENERATED_BODY()
public:
	ADkPeople(); virtual void Tick(float Dt) override; ADkPerson* Near(const FVector& P, float MaxCm) const; void Crash(const FVector& P); TArray<FVector> Places() const; /** The same with where each one is going, cm/s. */ TArray<TPair<FVector, FVector>> Walkers() const; void Add(ADkPerson* A) { All.Add(A); } void Remove(ADkPerson* A) { All.Remove(A); } int32 Num() const { return All.Num(); } ADkPerson* Speaker(const FVector& P) const; static ADkPeople* Get(const UObject* O);
private:
	UPROPERTY() TArray<TObjectPtr<ADkPerson>> All; int32 Next = 0; double CrashAt = -100; bool bFirst = true;
};
