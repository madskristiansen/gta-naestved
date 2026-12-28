#pragma once
#include "CoreMinimal.h"
class UStaticMeshComponent; class UProceduralMeshComponent; class UTexture2D;

/** Number plates. A player writes their own, or gets one at random that no Danish car can have. */
struct FDkPlate
{
	static constexpr int32 Max = 7;
	/** Capitals A to Z, the three Danish ones and digits; at most seven. */
	static FString Clean(const FString& S); static bool Fits(TCHAR C);
	/** Two letters, one of them I or Q, and five digits. Ordinary plates never have I or Q, and a plate one pays for may not be two letters followed by digits only. */
	static FString Random(uint32 Seed);
	/** As printed: AB 12 345. */
	static FString Spaced(const FString& S);
	/** What others see on our car. */
	static FString Mine(); static bool Written(); /** Empty: a new one at random. */ static void Set(const FString& S);
	static UTexture2D* Draw(const FString& S);
	/** Puts it on both ends of that model. Keep: the parts it added, which go when the next one comes. bOwn: our own car, which may wear the picture kept on this computer only. */
	static void Mount(UStaticMeshComponent* Body, int32 Model, const FString& S, bool bOwn, TArray<TObjectPtr<UProceduralMeshComponent>>& Keep);
	static void Pack(uint8 (&Out)[8], const FString& S); static bool Good(const uint8 (&In)[8]); static FString Unpack(const uint8 (&In)[8]);
};
