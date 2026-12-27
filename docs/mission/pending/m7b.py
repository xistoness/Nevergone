from ed import sub
P='Source/Nevergone/Public/'; C='Source/Nevergone/Private/'
sub(P+'Night/NightSurvivorComponent.h',[('	int32 GetId() const { return Who.Id; }\n','''	int32 GetId() const { return Who.Id; }

	// Died of the infection, and rose.
	bool HasTurned() const { return bTurned; }

	int32 GetLoadedOf(ENightWeapon Weapon) const { return Loaded[static_cast<int32>(Weapon)]; }
'''),('	bool bHandsEmpty = false;\n','	bool bHandsEmpty = false;\n\n	bool bTurned = false;\n')])
sub(C+'Night/NightSurvivorComponent.cpp',[('	UE_LOG(LogNevergone, Log, TEXT("[NightSurvivorComponent] %s turned")','	bTurned = true;\n\n	UE_LOG(LogNevergone, Log, TEXT("[NightSurvivorComponent] %s turned")')])
sub(P+'Cycle/CycleConfig.h',[('''class UCycleConfig : public UDataAsset''','''class UCycleConfig : public UDataAsset''')] if False else [
('// ---------------------------------------------------------------------------\n// UCycleConfig\n','''// Something the group has in the shelter, over the night's own level.
USTRUCT(BlueprintType)
struct NEVERGONE_API FCycleProp
{
	GENERATED_BODY()

	// A key of UCycleConfig::Meshes.
	UPROPERTY(EditAnywhere, Category = "Cycle") FName Mesh;

	UPROPERTY(EditAnywhere, Category = "Cycle") FTransform Where;

	// Stops people, zombies and their paths.
	UPROPERTY(EditAnywhere, Category = "Cycle") bool bSolid = true;
};

// ---------------------------------------------------------------------------
// UCycleConfig
'''),
('	UPROPERTY(EditAnywhere, Category = "Cycle") TMap<FName, TObjectPtr<UStaticMesh>> Meshes;','	UPROPERTY(EditAnywhere, Category = "Cycle") TArray<FCycleProp> Props;\n\n	// Where each one is in the morning, the player\'s first.\n	UPROPERTY(EditAnywhere, Category = "Cycle") TArray<FTransform> Places;\n\n	UPROPERTY(EditAnywhere, Category = "Cycle") TMap<FName, TObjectPtr<UStaticMesh>> Meshes;')])
sub(P+'World/CycleAssetSettings.h',[('class UInputAction;','class UCycleConfig;\nclass UInputAction;'),('	// --- Excursion: the strike ---\n','	// The campaign\'s numbers and assets.\n	UPROPERTY(Config, EditAnywhere, Category = "Cycle")\n	TSoftObjectPtr<UCycleConfig> Config;\n\n	// --- Excursion: the strike ---\n')])
