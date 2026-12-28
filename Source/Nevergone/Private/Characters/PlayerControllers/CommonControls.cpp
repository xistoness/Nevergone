// Copyright Xyzto Works

#include "Characters/PlayerControllers/CommonControls.h"

#include "InputAction.h"
#include "InputMappingContext.h"

UInputMappingContext* CommonControls::GetContext()
{
	return LoadObject<UInputMappingContext>(nullptr, TEXT("/Game/Input/IMC_Default.IMC_Default"));
}

UInputAction* CommonControls::Find(const TCHAR* Action)
{
	return LoadObject<UInputAction>(nullptr, *FString::Printf(TEXT("/Game/Input/Actions/%s.%s"), Action, Action));
}

UInputMappingContext* CommonControls::MakePauseContext(UObject& Outer)
{
	UInputMappingContext* Context = NewObject<UInputMappingContext>(&Outer, TEXT("PauseContext"));
	Context->MapKey(Find(TEXT("IA_Pause")), EKeys::Escape);

	return Context;
}
