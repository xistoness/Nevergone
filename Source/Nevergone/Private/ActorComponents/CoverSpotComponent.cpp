// Copyright Xyzto Works

#include "ActorComponents/CoverSpotComponent.h"

#include "GameFramework/Actor.h"

UCoverSpotComponent::UCoverSpotComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

const UCoverSpotComponent* UCoverSpotComponent::Find(const AActor* Actor)
{
	return Actor ? Actor->FindComponentByClass<UCoverSpotComponent>() : nullptr;
}

FVector UCoverSpotComponent::GetSlitLocation(const FCoverSlit& Slit) const
{
	const AActor* Owner = GetOwner();

	return Owner ? Owner->GetActorTransform().TransformPosition(Slit.LocalPosition) : Slit.LocalPosition;
}
