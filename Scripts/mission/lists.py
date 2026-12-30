"""The assets each slice of the cleanup touches (docs/mission/ASSETS.md). A trailing / is a whole folder."""

W = '/Game/Blueprints/Widgets/'
C = '/Game/Blueprints/Characters/'
L = '/Game/Blueprints/Level/'
P = L + 'LevelPrototype/'
PC = '/Game/Blueprints/PlayerControllers/'
G = '/Game/Blueprints/GameMode/'
A = '/Game/Input/Actions/'
D = '/Game/Data/'

DELETE = {
    1: [D + 'QuestData/', W + 'QuestLogWidgets/'],
    2: [W + 'MainMenuWidgets/', W + 'DialogueWidgets/', W + 'PauseMenuWidgets/', G + 'BP_MainMenuGameMode'],
    3: [G + 'BP_TowerFloorGameMode', P + 'Level_02/', P + 'BP_LevelPortal', P + 'Level_01/BP_LP_01',
        '/Game/ThirdPerson/Lvl_ThirdPerson', '/Game/__ExternalActors__/ThirdPerson/', '/Game/__ExternalObjects__/ThirdPerson/',
        '/Game/ThirdPerson/Blueprints/BP_ThirdPersonGameMode', '/Game/ThirdPerson/Blueprints/BP_ThirdPersonPlayerController'],
    4: [C + 'BP_BattleCameraPawn', C + 'BP_EnemyUnitBase', C + 'BP_PlayerUnitBase', C + 'EnemyUnits/', C + 'PlayerUnits/',
        '/Game/Blueprints/AI/AIBehaviorProfile/', '/Game/Blueprints/Actors/BP_AllySpawnZone', '/Game/Blueprints/Actors/BP_EnemySpawnZone',
        P + 'BP_BattleVolume', P + 'BP_FloorEncounterVolume', P + 'Level_01/DA_Floor01_Encounter_A', L + 'BP_PreviewActor', L + 'BP_PreviewBlockActor',
        PC + 'BP_BattlePlayerController', PC + 'BP_BattlePreparationController', PC + 'BP_BattleResultsController', W + 'CombatWidgets/',
        D + 'AbilityDefinition/', D + 'StatusDefinition/', D + 'UnitDefinition/', '/Game/LevelPrototyping/Interactable/TestInteractActor',
        '/Game/Audio/Music/Nevergone_BattleMusic'] + ['/Game/Audio/SFX/Abilities/' + n for n in
        ('Bash', 'Fireball', 'HealingRain', 'Long_Shot', 'Move_Simple', 'Short_Shot', 'Thunder')],
    5: [D + 'ItemDefinition/Equipment/Weapons/ID_Sword'],
    7: [W + 'PartyWidgets/'],
    8: [A + n for n in ('IA_CameraMove', 'IA_CameraRotate', 'IA_CameraZoom', 'IA_DebugForceCombat', 'IA_DebugForceEndCombat', 'IA_DebugKillUnit',
        'IA_EndTurn', 'IA_MoveCommand', 'IA_SelectNextAbility', 'IA_SelectPreviousAbility', 'IA_SelectNextUnit', 'IA_SelectPreviousUnit',
        'IA_QuestLogInput', 'IA_PartyManagerInput', 'IA_SaveGame', 'IA_LoadGame', 'IA_Cancel', 'IA_Confirm')],
}

# Opened, compiled and saved, so that what left the code leaves them too.
RESAVE = {
    1: [PC + 'BP_ExplorationPlayerController', D + 'DialogueData/', C + 'NPC/'],
    2: [PC + 'BP_ExplorationPlayerController', PC + 'BP_BattlePlayerController'],
    4: [C + 'NPC/', '/Game/ThirdPerson/Blueprints/BP_ThirdPersonCharacter', '/Game/Blueprints/GameInstance/BP_MyGameInstance'],
    6: [C + 'NPC/', '/Game/ThirdPerson/Blueprints/BP_ThirdPersonCharacter', '/Game/Blueprints/GameInstance/BP_MyGameInstance'],
    7: [PC + 'BP_ExplorationPlayerController', D + 'ItemDefinition/'],
    8: [PC + 'BP_ExplorationPlayerController'],
    5: [D + 'ItemDefinition/', D + 'DialogueData/', C + 'NPC/', '/Game/ThirdPerson/Blueprints/BP_ThirdPersonCharacter'],
}


def match(package, entry):
    return package.startswith(entry) if entry.endswith('/') else package == entry


def pick(packages, entries):
    return [p for p in packages if any(match(p, e) for e in entries)]


# (level, game mode or None, classes of the actors that leave it)
MAPS = {
    2: [(L + 'MainMenu/Level_MainMenu', '/Script/Nevergone.MenuGameMode', ())],
    3: [(m, G + 'BP_ExcursionGameMode.BP_ExcursionGameMode_C', ()) for m in (P + 'Level_01/Level_01', '/Game/Cycle/BuildingKit/Maps/L_BuildingTest',
        '/Game/Cycle/BuildingKit/Maps/L_BuildingTest_Night', '/Game/Cycle/BuildingKit/Maps/L_BuildingShell')],
}

# (level, classes of the actors saved again)
ACTORS = {n: (P + 'Level_01/Level_01', ('BP_SurvivorNPC_C',)) for n in (4, 6)}

I = W + 'InventoryWidgets/'
# (widget Blueprint, events and widgets whose events leave, widgets that leave)
WIDGETS = {
    5: [(I + 'WBP_InventoryContextMenu', ('UseButton',), ('UseButton',)), (I + 'WBP_Inventory', ('BP_SetCharacterStats',), ('SizeBox_265',)),
        (I + 'WBP_ContainerTransfer', (), ())],
    7: [(I + 'WBP_Inventory', ('BP_RefreshGoldDisplay', 'BP_RefreshCharacterNavigation', 'PrevCharBtn', 'NextCharBtn'),
         ('HorizontalBox_261', 'PrevCharBtn', 'NextCharBtn', 'CharClassText')), (I + 'WBP_ContainerTransfer', (), ('HorizontalBox_109',))],
}
