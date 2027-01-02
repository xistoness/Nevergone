// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "Cycle/CycleTypes.h"
#include "Types/ExcursionAptitude.h"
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
	UPROPERTY(EditAnywhere) FName Weapon;
};

// Somewhere in the city worth going to.
USTRUCT(BlueprintType)
struct NEVERGONE_API FCyclePlace
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere) FName Id;

	UPROPERTY(EditAnywhere) FText Name;

	// Where its name is written on the map, on a screen of 1920 by 1080.
	UPROPERTY(EditAnywhere) FVector2D Map = FVector2D::ZeroVector;

	// The chance of trouble for somebody with a Dexterity of 2 who goes without
	// the player.
	UPROPERTY(EditAnywhere) float Difficulty = 0.3f;

	// In the building, when the player goes. The map shows them as heads.
	UPROPERTY(EditAnywhere) int32 Zombies = 3;

	// Told on the map.
	UPROPERTY(EditAnywhere) TArray<FName> Likely;

	// Everything there is to bring home.
	UPROPERTY(EditAnywhere) TMap<FName, int32> Holds;
};

// One of the crates put in a place.
USTRUCT(BlueprintType)
struct NEVERGONE_API FCycleCrate
{
	GENERATED_BODY()

	// The Skill that opens it. 0: anybody.
	UPROPERTY(EditAnywhere) int32 Skill = 0;

	// How much of the place is in it, against the others. The first of what is
	// scarce goes to the ones with most.
	UPROPERTY(EditAnywhere) float Share = 1.0f;

	// How many times the usual chance of something rare besides (LT_Cycle).
	UPROPERTY(EditAnywhere) float Rare = 1.0f;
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
	UPROPERTY(EditAnywhere, Category = "Stock") TMap<FName, int32> StartWeapons;

	// What the group counts apart from the depot, by UWeaponDefinition::Id.
	UPROPERTY(EditAnywhere, Category = "Stock") TArray<FName> Weapons;

	// Things somebody going out can take from the depot, and the Strength that
	// carries one more.
	UPROPERTY(EditAnywhere, Category = "Stock") int32 BackpackLimit = 4;
	UPROPERTY(EditAnywhere, Category = "Stock") int32 BackpackStrength = 4;

	// Units of material one person can put into the barriers in a day, before
	// Strength.
	UPROPERTY(EditAnywhere, Category = "Tasks") int32 RepairUnits = 2;

	// Share of a barrier one unit gives back, for a Strength of 2, and the
	// share of that each point of Strength is worth.
	UPROPERTY(EditAnywhere, Category = "Tasks") float RepairShare = 0.68f;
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

	// --- What each point of an attribute above the usual 2 is worth out there,
	// on the excursion's scale. One below costs as much. ---

	// Dexterity: how much quieter the steps are and how much longer a zombie
	// takes to be sure, and the most either can come to.
	UPROPERTY(EditAnywhere, Category = "Excursion") float StepPerDexterity = 0.04f;
	UPROPERTY(EditAnywhere, Category = "Excursion") float ConfirmPerDexterity = 0.04f;
	UPROPERTY(EditAnywhere, Category = "Excursion") float DexterityMost = 0.4f;

	// Intelligence: how much more there is to find, and how many times that for
	// medicine and what is rare.
	UPROPERTY(EditAnywhere, Category = "Excursion") float FindPerIntelligence = 0.05f;
	UPROPERTY(EditAnywhere, Category = "Excursion") float FindRare = 2.0f;

	// Skill: how much quieter a door is, the most that can come to, and the
	// points that are worth one more strike.
	UPROPERTY(EditAnywhere, Category = "Excursion") float DoorPerSkill = 0.05f;
	UPROPERTY(EditAnywhere, Category = "Excursion") float DoorMost = 0.5f;
	UPROPERTY(EditAnywhere, Category = "Excursion") int32 SkillPerStrike = 3;

	// The six of the map.
	UPROPERTY(EditAnywhere, Category = "City") TArray<FCyclePlace> City;

	// What a place holds is shared by these. A building with less room goes
	// without the last ones.
	UPROPERTY(EditAnywhere, Category = "City") TArray<FCycleCrate> Crates;

	// One head on the map for every so many zombies.
	UPROPERTY(EditAnywhere, Category = "City") int32 ZombiesPerHead = 3;

	// --- Who goes without the player ---

	// Alone: the share of what they can open that comes home, and how much of
	// the way from the least to the most is Strength. The rest is luck.
	UPROPERTY(EditAnywhere, Category = "City") float YieldLeast = 0.6f;
	UPROPERTY(EditAnywhere, Category = "City") float YieldMost = 0.95f;
	UPROPERTY(EditAnywhere, Category = "City") float YieldByStrength = 0.6f;

	// The difficulty left for a Dexterity of 4.
	UPROPERTY(EditAnywhere, Category = "City") float RiskAtFourDexterity = 0.45f;

	// Of those in trouble, how many die, and how many more when already bitten.
	// The others are bitten.
	UPROPERTY(EditAnywhere, Category = "City") float DeathShare = 0.35f;
	UPROPERTY(EditAnywhere, Category = "City") float DeathShareInfected = 0.25f;

	// Finding whoever died there before: anybody in a place without zombies, for
	// each point of Intelligence above the usual, and less for each zombie.
	UPROPERTY(EditAnywhere, Category = "City") float BodyOdds = 0.75f;
	UPROPERTY(EditAnywhere, Category = "City") float BodyOddsPerIntelligence = 0.12f;
	UPROPERTY(EditAnywhere, Category = "City") float BodyOddsPerZombie = 0.04f;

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

	NEVERGONE_API const FCyclePlace* FindPlace(FName Place, const FCycleNumbers& Numbers);

	// Somebody has been there and come back: there is nothing left to go for.
	NEVERGONE_API bool IsVisited(const FCycleState& State, FName Place);

	// Sends this person there; whoever was going stays. The first one sent is
	// the one the player goes as. Never to a place already visited.
	NEVERGONE_API bool Send(FCycleState& State, int32 Survivor, FName Place, const FCycleNumbers& Numbers);

	// The player goes as this person, or, again, as nobody.
	NEVERGONE_API bool Control(FCycleState& State, int32 Survivor, const FCycleNumbers& Numbers);

	// Anything but leaving, which needs a place: see Send.
	NEVERGONE_API bool SetTask(FCycleState& State, int32 Survivor, ECycleTask Task, const FCycleNumbers& Numbers);

	// Moves one unit between the depot and the backpack of whoever the player
	// goes as.
	// Material, shells, medicine and food stay: they are for the shelter.
	NEVERGONE_API bool CanPack(FName Item);
	NEVERGONE_API int32 CountPacked(const FCycleState& State);
	// What fits, for whoever leaves.
	NEVERGONE_API int32 GetBackpackLimit(const FCycleState& State, const FCycleNumbers& Numbers);
	NEVERGONE_API bool Pack(FCycleState& State, FName Item, const FCycleNumbers& Numbers);
	NEVERGONE_API bool Unpack(FCycleState& State, FName Item);

	// Ends the morning, and draws what becomes of whoever goes alone. To the
	// excursion when the player goes too, or straight to the preparation, with
	// everybody back and the tasks done.
	NEVERGONE_API bool StartDay(FCycleState& State, const FCycleNumbers& Numbers);

	// --- Excursion ---

	// What this person is good at out there.
	NEVERGONE_API FExcursionAptitude GetAptitude(const FCycleSurvivor& Survivor, const FCycleNumbers& Numbers);

	// How many times what there is somebody finds: of what is common, or of
	// medicine and what is rare.
	NEVERGONE_API float GetFindScale(int32 Intelligence, bool bRare, const FCycleNumbers& Numbers);

	// What this place comes to for somebody of that Intelligence.
	NEVERGONE_API TMap<FName, int32> FindIn(const FCyclePlace& Place, int32 Intelligence, const FCycleNumbers& Numbers, FRandomStream& Random);

	// The share of a place in the crates that open to that Skill.
	NEVERGONE_API float GetOpenShare(int32 Skill, const FCycleNumbers& Numbers);

	// The chance of somebody without the player finding a body there.
	NEVERGONE_API float GetBodyOdds(int32 Intelligence, const FCyclePlace& Place, const FCycleNumbers& Numbers);

	// How it goes for somebody without the player, with the same attributes and
	// the same crates. Before is what is kept of the place, or null.
	NEVERGONE_API FCycleOuting GoAlone(const FCycleSurvivor& Survivor, const FCyclePlace& Place, const FCycleNumbers& Numbers, FRandomStream& Random, const FCycleBuilding* Before = nullptr);

	// 1 to 3.
	NEVERGONE_API int32 CountHeads(const FCyclePlace& Place, const FCycleNumbers& Numbers);

	// What each container of the building holds, the whole of it between them.
	NEVERGONE_API TArray<FCycleStock> ShareOut(const TMap<FName, int32>& Holds, TConstArrayView<FCycleCrate> Crates, FRandomStream& Random);

	// Moves what the place is known for to that one, until it has Part of it.
	NEVERGONE_API void Gather(TArray<FCycleStock>& Shares, int32 Into, TConstArrayView<FName> Likely, float Part);

	// The building of a place today: the same however many times it is asked.
	NEVERGONE_API int32 GetBuildingSeed(const FCycleState& State, FName Place);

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

	// Gives this person the next weapon nobody has, or none after the last.
	// False without one to give.
	NEVERGONE_API bool ChangeWeapon(FCycleState& State, int32 Survivor);
	NEVERGONE_API int32 CountFree(const FCycleState& State, FName Weapon);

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

	// A campaign saved before the map had nobody in a place. Returns whether it
	// changed anything.
	// Brings a campaign of an older UCycleSaveGame::Version up to this one.
	NEVERGONE_API void Upgrade(FCycleState& State);

	NEVERGONE_API bool Mend(FCycleState& State, const FCycleNumbers& Numbers);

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
