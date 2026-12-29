// Copyright Xyzto Works

#include "Cycle/CycleProps.h"

#include "Cycle/CycleConfig.h"
#include "Nevergone.h"

#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"

namespace
{
	constexpr int32 TagCount = 6;
	constexpr int32 VialCount = 10;

	const FLinearColor FireColour(1.0f, 0.42f, 0.14f);
}

ACycleProps::ACycleProps()
{
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

ACycleProps* ACycleProps::Spawn(UWorld& World, const UCycleConfig& Config)
{
	ACycleProps* Props = World.SpawnActor<ACycleProps>();

	Props->Build(Config);

	return Props;
}

UStaticMeshComponent* ACycleProps::AddPart(const UCycleConfig& Config, FName Mesh, const FTransform& Where, bool bSolid)
{
	UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(this);
	Part->SetupAttachment(GetRootComponent());
	// Before the mesh, which enters the component in the navmesh.
	Part->SetCanEverAffectNavigation(bSolid);
	Part->SetCollisionProfileName(bSolid ? TEXT("BlockAll") : TEXT("NoCollision"));
	Part->SetStaticMesh(Config.Mesh(Mesh));
	Part->SetRelativeTransform(Where);
	Part->RegisterComponent();

	return Part;
}

void ACycleProps::AddLight(const UStaticMeshComponent& On, FName Socket, float Candelas, float Radius, const FLinearColor& Colour)
{
	UPointLightComponent* Light = NewObject<UPointLightComponent>(this);
	Light->SetupAttachment(GetRootComponent());
	Light->SetRelativeLocation(On.GetSocketLocation(Socket));
	Light->SetIntensityUnits(ELightUnits::Candelas);
	Light->SetIntensity(Candelas);
	Light->SetAttenuationRadius(Radius);
	Light->SetLightColor(Colour);
	Light->SetCastShadows(false);
	Light->RegisterComponent();
}

void ACycleProps::Build(const UCycleConfig& Config)
{
	Places = Config.Places;

	for (const FCycleProp& Prop : Config.Props)
	{
		UStaticMeshComponent* Part = AddPart(Config, Prop.Mesh, Prop.Where, Prop.bSolid);

		if (Prop.Mesh == TEXT("TaskBoard"))
		{
			Board = Part;
		}
		else if (Prop.Mesh == TEXT("ResearchBench"))
		{
			Bench = Part;

			AddPart(Config, TEXT("Research_Glassware"), Prop.Where, false);
		}
		else if (Prop.Mesh == TEXT("BarrelStove"))
		{
			AddPart(Config, TEXT("BarrelStove_Embers"), Prop.Where, false);
			AddLight(*Part, TEXT("Fire"), 9.0f, 600.0f, FireColour);
		}
		else if (Prop.Mesh == TEXT("Lantern"))
		{
			AddPart(Config, TEXT("Lantern_Glass"), Prop.Where, false);
			AddLight(*Part, TEXT("Light"), 5.0f, 520.0f, FLinearColor(1.0f, 0.66f, 0.34f));
		}
		else if (Prop.Mesh == TEXT("RainBarrel"))
		{
			// Half full, from the bottom of the barrel up.
			AddPart(Config, TEXT("RainBarrel_Water"), FTransform(Part->GetSocketLocation(TEXT("Water")) + FVector(0.0, 0.0, 38.0)), false);
		}
	}

	if (!Board || !Bench)
	{
		UE_LOG(LogNevergone, Error, TEXT("[CycleProps] %s has no task board or no research bench; run Scripts/cycle/build_assets.py"), *GetNameSafe(&Config));
		return;
	}

	for (int32 Index = 0; Index < TagCount; ++Index)
	{
		NameTags.Add(AddPart(Config, FName(*FString::Printf(TEXT("TaskBoard_Tag%d"), Index + 1)), FTransform::Identity, false));
	}

	for (int32 Index = 0; Index < VialCount; ++Index)
	{
		Vials.Add(AddPart(Config, TEXT("Research_Vial"), Bench->GetSocketTransform(FName(*FString::Printf(TEXT("Vial%d"), Index))), false));
	}
}

FVector ACycleProps::GetBoardFront() const
{
	return Board ? Board->GetComponentLocation() + Board->GetForwardVector() * 90.0f : GetActorLocation();
}

void ACycleProps::Show(const FCycleState& State, const FCycleNumbers& Numbers)
{
	TMap<ECycleTask, int32> Rows;

	for (int32 Index = 0; Index < NameTags.Num(); ++Index)
	{
		const bool bUsed = State.Group.IsValidIndex(Index);

		NameTags[Index]->SetVisibility(bUsed);

		if (!bUsed)
		{
			continue;
		}

		const ECycleTask Task = State.Group[Index].Task;

		int32& Row = Rows.FindOrAdd(Task);

		// Four hooks to a column; the rest wait below it.
		const bool bHook = Task != ECycleTask::Rest && Row < 4;

		const FName Socket(*(bHook ? FString::Printf(TEXT("Task%d_%d"), static_cast<int32>(Task), Row) : FString::Printf(TEXT("Rest%d"), Rows.FindOrAdd(ECycleTask::Rest))));

		if (bHook)
		{
			++Row;
		}
		else
		{
			++Rows.FindOrAdd(ECycleTask::Rest);
		}

		NameTags[Index]->SetWorldTransform(Board->GetSocketTransform(Socket));
	}

	const int32 Full = FMath::FloorToInt32(Vials.Num() * State.Research / FMath::Max(1.0f, Numbers.ResearchGoal) + UE_KINDA_SMALL_NUMBER);

	for (int32 Index = 0; Index < Vials.Num(); ++Index)
	{
		Vials[Index]->SetVisibility(Index < Full);
	}
}

int32 ACycleProps::GetShownTags() const
{
	return NameTags.FilterByPredicate([](const UStaticMeshComponent* Tag) { return Tag->IsVisible(); }).Num();
}

int32 ACycleProps::GetShownVials() const
{
	return Vials.FilterByPredicate([](const UStaticMeshComponent* Vial) { return Vial->IsVisible(); }).Num();
}
