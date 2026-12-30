#pragma once
#include "CoreMinimal.h"
#include "ProceduralMeshComponent.h"
#include "DkDent.generated.h"

/** The bodywork of a car as sheet metal: the first hard blow swaps the ready-made model for a copy of our own, and each blow presses it in where it landed. Sizes in cm, in the car's own space. */
UCLASS() class UDkDents : public UActorComponent
{
	GENERATED_BODY()
public:
	/** The parts that can be dented, usually the body and the glass. */ void Parts(const TArray<class UStaticMeshComponent*>& P);
	/** A blow at P towards D that changed the speed by Dv (cm/s). */ void Blow(const FVector& P, const FVector& D, float Dv);
	/** For cars that are not driven by the player: a contact in the world, N the way the metal is pushed. The hardest of a moment makes the dent. */ void Feel(const FVector& P, FVector N, float Dv); UDkDents(); virtual void TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* F) override;
	/** As new again. */ void Mend(); /** 0 as new, 1 a wreck. */ float Harm() const { return FMath::Min(1.f, Sum / 160); } /** How far the metal has moved near P. */ float At(const FVector& P, float R) const; int32 Blows = 0;
private:
	struct FPart { TWeakObjectPtr<class UStaticMeshComponent> From; TWeakObjectPtr<UProceduralMeshComponent> C; struct FSec { TArray<FVector> P, P0, N; TArray<FVector2D> U; TArray<FProcMeshTangent> T; }; TArray<FSec> S; }; TArray<FPart> All; FVector HitP = FVector::ZeroVector, HitD = FVector::ZeroVector; float HitV = 0, Rest = 0; float Sum = 0; bool Copy(FPart& F); UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> Keep;
};
