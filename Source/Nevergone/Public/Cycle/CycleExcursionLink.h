// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "Cycle/CycleTypes.h"
#include "Types/ExcursionTypes.h"
#include "Weapons/WeaponComponent.h"

class ACharacterBase;
class UInventorySubsystem;
class ULootTable;

// ---------------------------------------------------------------------------
// CycleExcursionLink
//
// The one place that knows both the campaign and the excursion. Everything
// here does nothing while no campaign is out in the city, so the excursion by
// itself stays as it is.
// ---------------------------------------------------------------------------
namespace CycleExcursionLink
{
	// Whether the running level is a campaign's excursion.
	NEVERGONE_API bool IsOut(const UObject* Context);

	// Leaves the inventory with what was packed, and nothing else.
	NEVERGONE_API void FillInventory(UInventorySubsystem& Inventory, const FCycleStock& Backpack);

	// The body the player drives gets the attributes of whoever left.
	NEVERGONE_API void ApplySurvivor(ACharacterBase& Body);

	// How good whoever is out is with the pistol: the same as at night.
	NEVERGONE_API FWeaponHandling GetHandling(const UObject* Context);

	// Whoever is out went out infected.
	NEVERGONE_API bool IsInfected(const UObject* Context);

	// What containers roll, or null outside a campaign.
	NEVERGONE_API ULootTable* FindLoot(const UObject* Context);

	// How many times the usual whoever is out finds. 1 outside a campaign.
	NEVERGONE_API float GetFindScale(const UObject* Context, bool bRare);

	// The same result with the campaign's names in it, for the result screen.
	NEVERGONE_API FExcursionResult Describe(const UObject* Context, const FExcursionResult& Result);

	NEVERGONE_API FCycleExcursionResult ReadResult(const FCycleState& State, const FExcursionResult& Result, const UInventorySubsystem& Inventory);

	// Takes the result to the campaign, which saves it. Called when the excursion
	// ends, not when its screen is confirmed: quitting there undoes nothing.
	NEVERGONE_API void Finish(const UObject* Context, const FExcursionResult& Result);

	// Opens the shelter once the excursion is finished. False outside a campaign:
	// the caller does what it always did.
	NEVERGONE_API bool GoHome(const UObject* Context);
}
