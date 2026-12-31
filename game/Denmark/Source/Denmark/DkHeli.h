// A small helicopter, and the craft that players have made themselves: planes, helicopters and boats with a number of their own.
#pragma once
#include "CoreMinimal.h"
#include "DkCraft.h"
#include "DkHeli.generated.h"

/** Two seats, one rotor. The keys ask for speed and height, a pilot in the machine tilts the rotor; let go and it hangs still. */
UCLASS() class ADkHeli : public ADkCraft
{
	GENERATED_BODY()
public:
	ADkHeli(); virtual void BeginPlay() override; virtual void Tick(float Dt) override; virtual void Home() override; virtual FString Prompt() const override; virtual bool CanLeave(FVector& At, FString& Why) override; virtual void Hud(TArray<FString>& L) const override; virtual bool SeatOf(int32 I, FTransform& X) const override { X = FTransform(FVector(28, I ? 32 : -32, -28)); return true; }
	float Turn = 0, HeightM = 0; bool bDown = true; /* stands on its skids */ void Break(const TCHAR* Why, float Speed);
	/** The body and the rotor, made here from formulas. */ static UStaticMesh* Shape(const UObject* C, bool bRotor);
private:
	UPROPERTY() TObjectPtr<class UStaticMeshComponent> Rotor; float Spin = 0; FVector Want = FVector::ZeroVector; virtual void Simulate(float Dt) override;
};

/** Craft made by players have the numbers 2000 to 3999, 400 for each kind, so that everybody can tell from the number what it is. */
namespace DkMade { enum { Plane, Heli, Motor, Sail, Dinghy, Kinds }; inline int32 KindOf(int32 Id) { return Id >= 2000 && Id < 4000 ? (Id - 2000) / 400 : -1; } int32 Free(const class ADkSites* S, int32 Kind); class ADkCraft* Make(UWorld* W, int32 Id, const FVector& At, const FRotator& R); }
