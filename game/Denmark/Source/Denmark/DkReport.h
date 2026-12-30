#pragma once
#include "CoreMinimal.h"

/** A report of what is wrong (F8): the picture on the screen, where it is, what the player writes and photographs of the real place. Lies as a folder on the player's own machine; nothing is sent. */
struct FDkReport
{
	FString Dir, Shot, Say, Street, Town, Version; FVector2D EN, Aim; double Heading = 0, Hour = 0; FString Thing; TArray<FString> Photos; bool bShot = false;
	/** Begins one: names the folder and asks for the picture. */ static TSharedRef<FDkReport> Begin(class ADkPlayerController* PC);
	/** Writes it all. False when the folder cannot be written. */ bool Save(); static FString Root();
	/** The computer's own window for choosing pictures, on a thread of its own; Done is called on the game thread. */ static void Pick(TFunction<void(TArray<FString>)> Done); static bool Good(const FString& File);
};
