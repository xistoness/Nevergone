// Copyright Xyzto Works


#include "ActorComponents/InteractableComponent.h"
#include "Interfaces/Interactable.h"
#include "EngineTools/CollisionChannels.h"

#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	// It begins to shine from here, and is all it gets to be from there.
	constexpr double ShineFar = 480.0;
	constexpr double ShineFull = 180.0;

	constexpr int32 ShineSteps = 16;
}

UInteractableComponent::UInteractableComponent()
{
	// As often as somebody running needs it to come up smoothly.
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 0.06f;
}

void UInteractableComponent::Interact(AActor* Interactor)
{
	AActor* Owner = GetOwner();
	if (!Owner) return;
	
	if (!IsValid(Interactor))
		return;
	
	if (Owner->GetClass()->ImplementsInterface(UInteractable::StaticClass()))
	{
		IInteractable::Execute_Interact(Owner, Interactor);
	}
}

bool UInteractableComponent::CanInteractHold(const AActor* Interactor) const
{
	const IInteractable* Interactable = Cast<IInteractable>(GetOwner());

	return Interactable && IsValid(Interactor) && Interactable->CanInteractHold(Interactor);
}

void UInteractableComponent::InteractHold(AActor* Interactor)
{
	IInteractable* Interactable = Cast<IInteractable>(GetOwner());

	if (Interactable && IsValid(Interactor))
	{
		Interactable->InteractHold(Interactor);
	}
}

void UInteractableComponent::SetHighlighted(bool bInHighlighted)
{
	bHighlighted = bInHighlighted;

	UpdateShine();
}

void UInteractableComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	UpdateShine();
}

void UInteractableComponent::UpdateShine()
{
	const AActor* Owner = GetOwner();

	if (!Owner)
	{
		return;
	}

	int32 Now = bHighlighted ? 1 : 0;

	if (const IInteractable* Interactable = bHighlighted ? nullptr : Cast<IInteractable>(Owner); Interactable && Interactable->ShinesNearby())
	{
		if (const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0))
		{
			const double Near = FMath::GetRangePct(ShineFar, ShineFull, FVector::Dist(Player->GetActorLocation(), Owner->GetActorLocation()));

			Now = Near > 0.0 ? 1 + FMath::Clamp(FMath::CeilToInt32(Near * ShineSteps), 1, ShineSteps) : 0;
		}
	}

	if (Now == Shine)
	{
		return;
	}

	Shine = Now;

	Owner->ForEachComponent<UPrimitiveComponent>(false, [this](UPrimitiveComponent* Primitive)
	{
		Primitive->SetCustomDepthStencilValue(Shine);
		Primitive->SetRenderCustomDepth(Shine > 0);
	});
}

void UInteractableComponent::OnRegister()
{
	Super::OnRegister();
	AActor* Owner = GetOwner();
	if (!Owner)
		return;

	TArray<UPrimitiveComponent*> Primitives;
	Owner->GetComponents<UPrimitiveComponent>(Primitives);

	for (UPrimitiveComponent* Primitive : Primitives)
	{
		if (!Primitive)
			continue;

		// Only affect collision-enabled components
		if (Primitive->GetCollisionEnabled() == ECollisionEnabled::NoCollision)
			continue;

		Primitive->SetCollisionResponseToChannel(
			NevergoneCollision::Interactable,
			ECollisionResponse::ECR_Block
		);
	}
}

