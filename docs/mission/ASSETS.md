# 19.436: assets por fatia

Lista final da L0, refeita em 29/12 com as dependências de todos os 7072 pacotes de `/Game`. A lista que o script usa é `Scripts/mission/lists.py`: ele não apaga nada fora dela e se recusa se algo que fica ainda usar um dos assets. As fatias 0 e 6 não mexem em assets.

## Correções em relação à N8 e à Análise

- `SFX/Abilities/Punch` e `Slash` **ficam**: são os sons de duas `NoiseDefinition` da excursão (`ND_CoverEntry`, `ND_Enemy_Capture`). Os outros sete saem.
- `BP_MainMenuGameMode` **sai** (a Análise dizia que ficava): só existia para abrir o `WBP_MainMenuWidget`, e o jogo já não o usava.
- O componente de pausa da batalha sai na fatia 2, e não na 4: a tela de pausa e a do menu antigo dividem os mesmos painéis.
- `Lvl_ThirdPerson` sai na 3 com os seus atores externos, que são quase todos os 98 pacotes da fatia.
- Nenhum asset usa StateTree, MetaSound, GameplayAbilities ou GameplayTasks: os módulos e plugins podem sair.

## Fatia 1: Quests e afinidade

Apagar (5):

- `Data/QuestData/`
- `Blueprints/Widgets/QuestLogWidgets/`

Só abrir, compilar e salvar: `BP_ExplorationPlayerController`, `DD_NPC_*`, os NPCs.

## Fatia 2: Telas antigas

Apagar (18):

- `Blueprints/Widgets/MainMenuWidgets/`
- `Blueprints/Widgets/DialogueWidgets/`
- `Blueprints/Widgets/PauseMenuWidgets/`
- `Blueprints/GameMode/BP_MainMenuGameMode`

Só abrir, compilar e salvar: `BP_ExplorationPlayerController`, `BP_BattlePlayerController` (sai na 4). `Level_MainMenu` passa a usar `AMenuGameMode`, que já é quem roda nele: o `BP_MainMenuGameMode` só abria a tela antiga e não rodava mais.

## Fatia 3: GameMode, Level_02 e portais

Apagar (98):

- `Blueprints/GameMode/BP_TowerFloorGameMode`
- `Blueprints/Level/LevelPrototype/Level_02/`
- `Blueprints/Level/LevelPrototype/BP_LevelPortal`
- `Blueprints/Level/LevelPrototype/Level_01/BP_LP_01`
- `ThirdPerson/Lvl_ThirdPerson`
- `__ExternalActors__/ThirdPerson/`
- `__ExternalObjects__/ThirdPerson/`
- `ThirdPerson/Blueprints/BP_ThirdPersonGameMode`
- `ThirdPerson/Blueprints/BP_ThirdPersonPlayerController`

Criar `BP_ExcursionGameMode`, com os valores do `BP_TowerFloorGameMode` (corpo, controller e música). `Level_01` e os três mapas do prédio de teste (`Content/Cycle/`) passam a usá-lo.

## Fatia 4: Combate por turnos e GAS

Apagar (75):

- `Blueprints/Characters/BP_BattleCameraPawn`
- `Blueprints/Characters/BP_EnemyUnitBase`
- `Blueprints/Characters/BP_PlayerUnitBase`
- `Blueprints/Characters/EnemyUnits/`
- `Blueprints/Characters/PlayerUnits/`
- `Blueprints/AI/AIBehaviorProfile/`
- `Blueprints/Actors/BP_AllySpawnZone`
- `Blueprints/Actors/BP_EnemySpawnZone`
- `Blueprints/Level/LevelPrototype/BP_BattleVolume`
- `Blueprints/Level/LevelPrototype/BP_FloorEncounterVolume`
- `Blueprints/Level/LevelPrototype/Level_01/DA_Floor01_Encounter_A`
- `Blueprints/Level/BP_PreviewActor`
- `Blueprints/Level/BP_PreviewBlockActor`
- `Blueprints/PlayerControllers/BP_BattlePlayerController`
- `Blueprints/PlayerControllers/BP_BattlePreparationController`
- `Blueprints/PlayerControllers/BP_BattleResultsController`
- `Blueprints/Widgets/CombatWidgets/`
- `Data/AbilityDefinition/`
- `Data/StatusDefinition/`
- `Data/UnitDefinition/`
- `LevelPrototyping/Interactable/TestInteractActor`
- `Audio/Music/Nevergone_BattleMusic`
- `Audio/SFX/Abilities/Bash`
- `Audio/SFX/Abilities/Fireball`
- `Audio/SFX/Abilities/HealingRain`
- `Audio/SFX/Abilities/Long_Shot`
- `Audio/SFX/Abilities/Move_Simple`
- `Audio/SFX/Abilities/Short_Shot`
- `Audio/SFX/Abilities/Thunder`

Só abrir, compilar e salvar: `BP_ThirdPersonCharacter`, os NPCs, portas, contêineres, itens do mundo, `BP_MyGameInstance` e o que mais ainda citar as classes removidas.

## Fatia 5: HP, AP e uso de item

Apagar (1):

- `Data/ItemDefinition/Equipment/Weapons/ID_Sword`

Só abrir, compilar e salvar: `ID_*`, `WBP_Inventory` e o que tiver atributos.

## Fatia 7: Party manager, ouro e tela de grupo

Apagar (2):

- `Blueprints/Widgets/PartyWidgets/`

Só abrir, compilar e salvar: `BP_ExplorationPlayerController`. `WBP_Inventory` e `WBP_ContainerTransfer` também perdem os nós de ouro, HP e troca de personagem dos seus grafos.

## Fatia 8: Input Actions

Apagar (18):

- `Input/Actions/IA_CameraMove`
- `Input/Actions/IA_CameraRotate`
- `Input/Actions/IA_CameraZoom`
- `Input/Actions/IA_DebugForceCombat`
- `Input/Actions/IA_DebugForceEndCombat`
- `Input/Actions/IA_DebugKillUnit`
- `Input/Actions/IA_EndTurn`
- `Input/Actions/IA_MoveCommand`
- `Input/Actions/IA_SelectNextAbility`
- `Input/Actions/IA_SelectPreviousAbility`
- `Input/Actions/IA_SelectNextUnit`
- `Input/Actions/IA_SelectPreviousUnit`
- `Input/Actions/IA_QuestLogInput`
- `Input/Actions/IA_PartyManagerInput`
- `Input/Actions/IA_SaveGame`
- `Input/Actions/IA_LoadGame`
- `Input/Actions/IA_Cancel`
- `Input/Actions/IA_Confirm`

`IMC_Default` perde as teclas das ações que saem; `BP_ExplorationPlayerController`, os dois campos.

## Ficam, sem ninguém que os use depois da limpeza

Só o que saiu os usava, ou já ninguém usava, e a N8 não os cita. Vão para "Para o chat": ícones de habilidade e de status (`Debuffs/Stun` é usado pelo inventário), `Icon_BulletList`, `Icon_Leader`, `Icon_QuestState_*`, fontes `F_Cinzel` e `F_Crimson_Text`, `RichTextStyles`, materiais `MAT_*` e malhas das unidades de combate, `CrossedSwords`, `MI_ThirdPersonColWay`, `IA_Look`, `IMC_MouseLook`, a interface de toque do modelo da Epic, `BP_Survivor`, `Nevergone_ExplorationMusic`.
