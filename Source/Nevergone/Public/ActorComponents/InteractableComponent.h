// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "InteractableComponent.generated.h"


UCLASS( ClassGroup=(Custom), meta=(BlueprintSpawnableComponent) )
class NEVERGONE_API UInteractableComponent : public UActorComponent
{
	GENERATED_BODY()

public:	
	UInteractableComponent();
	
	void Interact(AActor* Interactor);

	// Forwarded to the owner's IInteractable hold hooks (C++ owners only).
	bool CanInteractHold(const AActor* Interactor) const;

	void InteractHold(AActor* Interactor);
	
	// Aimed at: it shines at its most.
	void SetHighlighted(bool bInHighlighted);

	// The stencil of the owner: 0 for none, 1 aimed at, and 2 to 17 as the player
	// comes nearer. M_KitGlow (Scripts/building/build_data.py) draws it.
	int32 GetShine() const { return Shine; }

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:
	virtual void OnRegister() override;

private:

	void UpdateShine();

	bool bHighlighted = false;

	int32 Shine = 0;
};
