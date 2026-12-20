// Copyright Xyzto Works

#include "ActorComponents/CoverSpotComponent.h"

UCoverSpotComponent::UCoverSpotComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

const UCoverSpotComponent* UCoverSpotComponent::Find(const AActor* Actor)
{
	return Actor ? Actor->FindComponentByClass<UCoverSpotComponent>() : nullptr;
}
