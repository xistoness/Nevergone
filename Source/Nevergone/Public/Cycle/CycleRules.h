// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "Cycle/CycleTypes.h"
#include "CycleRules.generated.h"

// Somebody the campaign starts with.
USTRUCT(BlueprintType)
struct NEVERGONE_API FCycleStarter
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere) FString Name;
	UPROPERTY(EditAnywhere) int32 Look = 0;
	UPROPERTY(EditAnywhere) int32 Strength = 2;
	UPROPERTY(EditAnywhere) int32 Dexterity = 2;
	UPROPERTY(EditAnywhere) int32 Intelligence = 2;
	UPROPERTY(EditAnywhere) int32 Skill = 2;
	UPROPERTY(EditAnywhere) int32 Resistance = 2;
	UPROPERTY(EditAnywhere) bool bShotgun = false;
};

// Every number of the campaign. All of them are to be tuned.
USTRUCT(BlueprintType)
struct NEVERGONE_API FCycleNumbers
{
	GENERATED_BODY()

	FCycleNumbers();

	UPROPERTY(EditAnywhere, Category = "Group") TArray<FCycleStarter> Starters;
	UPROPERTY(EditAnywhere, Category = "Group") int32 GroupLimit = 6;

	UPROPERTY(EditAnywhere, Category = "Stock") int32 StartMaterial = 12;
	UPROPERTY(EditAnywhere, Category = "Stock") int32 StartShells = 40;
	UPROPERTY(EditAnywhere, Category = "Stock") int32 StartMedicine = 1;
	UPROPERTY(EditAnywhere, Category = "Stock") int32 StartFood = 6;
	UPROPERTY(EditAnywhere, Category = "Stock") int32 StartSafeguards = 2;
	UPROPERTY(EditAnywhere, Category = "Stock") int32 StartShotguns = 2;

	// Things somebody going out can take from the depot, and the Strength that
	// carries one more.
	UPROPERTY(EditAnywhere, Category = "Stock") int32 BackpackLimit = 4;
	UPROPERTY(EditAnywhere, Category = "Stock") int32 BackpackStrength = 4;

	// Units of material one person can put into the barriers in a day, before
	// Strength.
	UPROPERTY(EditAnywhere, Category = "Tasks") int32 RepairUnits = 2;

	// Share of a barrier one unit gives back, for a Strength of 2, and the
	// share of that each point of Strength is worth.
	UPROPERTY(EditAnywhere, Category = "Tasks") float RepairShare = 0.34f;
	UPROPERTY(EditAnywhere, Category = "Tasks") float RepairPerStrength = 0.15f;

	// Days one dose of medicine buys, given by an Intelligence of 2, and what
	// each point adds.
	UPROPERTY(EditAnywhere, Category = "Tasks") float MedicineDays = 1.0f;
	UPROPERTY(EditAnywhere, Category = "Tasks") float MedicinePerIntelligence = 0.25f;

	// Research one point of Intelligence makes in a day, and what fills the
	// bench.
	UPROPERTY(EditAnywhere, Category = "Tasks") float ResearchPerIntelligence = 1.0f;
	UPROPERTY(EditAnywhere, Category = "Tasks") float ResearchGoal = 40.0f;

	UPROPERTY(EditAnywhere, Category = "Defences") int32 TrapCost = 3;
	UPROPERTY(EditAnywhere, Category = "Defences") int32 ChargeCost = 4;

	// An attribute of the campaign on the excursion's own scale, where each
	// point of Strength takes 2% off the chance of dying when caught.
	UPROPERTY(EditAnywhere, Category = "Excursion") float ExcursionAttributeScale = 2.0f;

	// Containers somebody opens on a good day out. Only for the check that
	// plays by itself.
	UPROPERTY(EditAnywhere, Category = "Excursion") int32 UsualContainers = 6;

	// The days a bite gives, both included, and the Resistance worth one more.
	UPROPERTY(EditAnywhere, Category = "Infection") int32 InfectionDaysLeast = 2;
	UPROPERTY(EditAnywhere, Category = "Infection") int32 InfectionDaysMost = 4;
	UPROPERTY(EditAnywhere, Category = "Infection") int32 InfectionResistance = 3;

	// Speed and reload lost while infected. Always the same: a loss that grew
	// would tell how long is left.
	UPROPERTY(EditAnywhere, Category = "Infection") float InfectionMoveLoss = 0.15f;
	UPROPERTY(EditAnywhere, Category = "Infection") float InfectionReloadLoss = 0.2f;

	// Stamina, by day and by night: with no Resistance, and for each point.
	UPROPERTY(EditAnywhere, Category = "Resistance") float Stamina = 100.0f;
	UPROPERTY(EditAnywhere, Category = "Resistance") float StaminaPerResistance = 5.0f;

	UPROPERTY(EditAnywhere, Category = "Food") int32 FoodPerPerson = 1;

	// Days in a row without food that kill.
	UPROPERTY(EditAnywhere, Category = "Food") int32 StarvationDays = 4;
	// The Resistance worth one more of them.
	UPROPERTY(EditAnywhere, Category = "Food") int32 StarvationResistance = 3;

	UPROPERTY(EditAnywhere, Category = "Food") float HungerMoveLoss = 0.06f;
	UPROPERTY(EditAnywhere, Category = "Food") float HungerReloadLoss = 0.1f;

	// Nobody gets slower than this share of their pace.
	UPROPERTY(EditAnywhere, Category = "Food") float LeastPace = 0.45f;
};

// ---------------------------------------------------------------------------
// CycleRules
//
// Everything that happens to a campaign, as functions over its state: no
// world, no assets, no clock. A change that is not allowed does nothing and
// returns false.
// ---------------------------------------------------------------------------
namespace CycleRules
{
	NEVERGONE_API FCycleState NewCampaign(const FCycleNumbers& Numbers, int32 Luck = 0);

	// --- Morning ---

	// Whether anybody can be given this task now.
	NEVERGONE_API bool IsTaskOpen(ECycleTask Task);

	// Only one person leaves: sending another brings the first back to rest.
	NEVERGONE_API bool SetTask(FCycleState& State, int32 Survivor, ECycleTask Task, const FCycleNumbers& Numbers);

	// Moves one unit between the depot and the backpack of whoever leaves.
	// Material, shells, medicine and food stay: they are for the shelter.
	NEVERGONE_API bool CanPack(FName Item);
	NEVERGONE_API int32 CountPacked(const FCycleState& State);
	// What fits, for whoever leaves.
	NEVERGONE_API int32 GetBackpackLimit(const FCycleState& State, const FCycleNumbers& Numbers);
	NEVERGONE_API bool Pack(FCycleState& State, FName Item, const FCycleNumbers& Numbers);
	NEVERGONE_API bool Unpack(FCycleState& State, FName Item);

	// Ends the morning: to the excursion when somebody leaves, straight to the
	// preparation with the tasks done when nobody does.
	NEVERGONE_API bool StartDay(FCycleState& State, const FCycleNumbers& Numbers);

	// --- Excursion ---

	// The people behind those names. One the campaign has already met, or with
	// no name, is somebody else: the level has the same people in it every
	// day. The same name always has the same attributes.
	NEVERGONE_API TArray<FCycleRescued> MakeRescued(const FCycleState& State, const TArray<FString>& Names);

	NEVERGONE_API bool ApplyExcursion(FCycleState& State, const FCycleExcursionResult& Result, const FCycleNumbers& Numbers);

	// --- Preparation ---

	NEVERGONE_API int32 MountCost(ECycleMount Kind, const FCycleNumbers& Numbers);
	NEVERGONE_API bool Mount(FCycleState& State, FName Point, ECycleMount Kind, int32 Uses, const FCycleNumbers& Numbers);

	// Only one that was not used yet gives its material back.
	NEVERGONE_API bool Unmount(FCycleState& State, FName Point, int32 FullUses, const FCycleNumbers& Numbers);

	// Gives this person a shotgun or takes it back. False without one to give.
	NEVERGONE_API bool ToggleShotgun(FCycleState& State, int32 Survivor);
	NEVERGONE_API int32 CountFreeShotguns(const FCycleState& State);

	// Puts a safeguard of the depot on this person or takes it back, at the
	// board or before the night. Whoever is going out has it in the backpack.
	NEVERGONE_API bool ToggleSafeguard(FCycleState& State, int32 Survivor, const FCycleNumbers& Numbers);
	NEVERGONE_API bool HasSafeguard(const FCycleState& State, const FCycleSurvivor& Survivor);

	// Whoever was at that post goes where this person was. None: on patrol.
	NEVERGONE_API bool SetPost(FCycleState& State, int32 Survivor, FName Post);

	NEVERGONE_API bool StartNight(FCycleState& State);

	// --- Night and dawn ---

	// The infection takes this person tonight.
	NEVERGONE_API bool TurnsTonight(const FCycleSurvivor& Survivor);

	// What is left of somebody's walk and of their reload, 1 when well.
	NEVERGONE_API float GetPace(const FCycleSurvivor& Survivor, const FCycleNumbers& Numbers);
	NEVERGONE_API float GetHandling(const FCycleSurvivor& Survivor, const FCycleNumbers& Numbers);

	// The night's losses, then the dawn: food, hunger, the infection going on,
	// and the next morning. With nobody left, the campaign is over.
	NEVERGONE_API bool ApplyNight(FCycleState& State, const FCycleNightResult& Result, const FCycleNumbers& Numbers);

	// --- Shared ---

	// How strong a thing an attribute scales is: 1 at 2, AtFour at 4, straight
	// on both sides.
	NEVERGONE_API float ScaleByAttribute(int32 Attribute, float AtFour);

	// Infects, and draws how long there is. Nothing on somebody infected already.
	NEVERGONE_API void Bite(FCycleState& State, int32 Survivor, const FCycleNumbers& Numbers);

	NEVERGONE_API float GetStamina(int32 Resistance, const FCycleNumbers& Numbers);

	// Days in a row without food that kill this person.
	NEVERGONE_API int32 GetStarvationDays(const FCycleSurvivor& Survivor, const FCycleNumbers& Numbers);

	// The next draw, from 0 to 1.
	NEVERGONE_API float Draw(FCycleState& State);
}
