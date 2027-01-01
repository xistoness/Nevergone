# Inventário dos assets de terceiros

Levantado em 30/12/2026, na branch da ordem 19.436 (L4), só leitura. Nada foi apagado nem trocado.

- **Como foi medido:** as dependências dos 6856 pacotes de `/Game`, a partir do que o jogo abre: menu principal, `Level_01` com os 1827 atores dele, `L_Night`, os mapas do prédio de teste, os data assets de `Night`, `Cycle` e `Interface`, e os caminhos citados em `Source/`, `Config/` e `Scripts/`. "Em uso" inclui o que cada asset arrasta (materiais, texturas, esqueleto). Tamanhos em MB no disco, não no jogo empacotado.
- **Nosso:** o que vem de `Asset Production` ou é criado pelos scripts. Por isso `Content/Night`, `Content/Cycle` e `Content/Interface` não aparecem aqui, com as exceções da última seção.
- A excursão da campanha também abre o `Level_01`. "Só o `Level_01`" quer dizer que nem a noite, nem o abrigo, nem o prédio de teste usam.

## Depois da fase 2 (ordem 19.437, 01/01/2027)

O que nada usava foi apagado: 3.901 pacotes, 8,9 GB, com o `Level_01` junto. `SD_Art`, `IndustrialPropsPack`, `BloodPack_SplashesAndWashed…` e `PostProcessing` não existem mais; dos outros pacotes ficou só o que algum asset ou script ainda cita. As contas abaixo são de antes disso.

## Depois da G9 (ordem 19.437, 30/12/2026)

O abrigo, o pátio e os prédios gerados usam só peças nossas. `bash Scripts/building/run-py.sh third_party.py` refaz esta conta a partir do que o jogo abre e escreve em `Saved/Automation/ThirdParty.txt`. Do que não é personagem, animação, som nem música, resta:

| De terceiros | Medida | Onde aparece |
|---|---|---|
| Respingo de sangue, `MI_Splatter_Decal_1` (`BloodPack_SplattersAndFlowings…`, 8 MB em uso) | Decalque quadrado; usado de 60 a 260 cm | Tiros e corpos da noite (`DA_Night`); marcas de corpo e arrasto nos prédios (`DA_Building`) |
| Lona, `SM_Tarp01` (`LevelPrototyping/IndustryPropsPack6`, 41 MB com texturas) | 276 x 316 x 33 cm, 1.904 triângulos | Uma, sobre o palete do pátio, a oeste do abrigo |

- **Céu:** a noite, o dia e os prédios já usavam o Sky Atmosphere do engine. O de `SD_Art` era só do `Level_01`.
- **Relógio, extintor, passarela, mangueira, grade de ventilação, roda, jornal, entulho e objetos pequenos:** só o `Level_01` os usa. Não precisam de substituto.
- **`TorturedSavage`** (27 MB, personagem): preso pelo `BP_CharacterPreviewStudio`, que o `BP_MyGameInstance` cita. É sobra do jogo antigo, mas a referência só sai pelo editor.

O resto deste documento é o levantamento anterior à troca.

## Resumo

| | MB |
|---|---|
| Malhas e materiais em uso | ~3300 |
| Decalques em uso | 8 |
| Sons e música em uso | ~120 |
| Animações e personagens em uso (ficam) | ~1040 |
| Pacotes que nada usa | ~890 |

O resto do tamanho dos pacotes em uso também é sobra: `SD_Art` tem 4105 MB e usa 2267; `UnrealBucket`, 2595 e 423.

## Malhas e materiais

| Pacote | Total | Em uso | O que é usado | Onde |
|---|---|---|---|---|
| `SD_Art` | 4105 | 2267 | Pisos, paredes, portas-painel, colunas, viga, passarela, escada com gaiola, grade de ventilação, céu (16 malhas) | `Level_01` (1612 atores); `L_Night`: só `SM_Wall_Panel_4x2M`, a chapa externa do abrigo (`Scripts/night/build_map.py`) |
| `UnrealBucket` | 2595 | 423 | Prateleira de metal, extintor, cadeira de jantar, console, ferramentas de carpinteiro, moka, pote com planta, secador de mãos; vaso, cantil e relógio de pêndulo (17 malhas) | `Level_01`; `BP_WI_Vase`, `BP_WI_Canteen`, `BP_GrandfatherClock` |
| `FreeFurniturePack` | 663 | 312 | Cama militar (2), sofá, cadeira e mesa velhas; poltrona; porta de armário | `L_Night` (as cinco primeiras, `build_map.py`); `Level_01` (poltrona); `BP_ExitDoor` (porta de armário) |
| `IndustrialPropsPack` | 340 | 127 | Palete, tambores (4 cores), galões (4), cilindros de gás (3), pneu, roda, cone, lampião (16 malhas) | `Level_01`; `L_Night`: palete, tambor, galão verde e lampião |
| `LevelPrototyping` (`IndustryPropsPack6`) | 176 | 135 | Barris, caixas, papelão, entulho, mangueira, jornal, palete, estantes, lona, caixa-d'água (17 malhas) | `Level_01`; `L_Night`: lona e caixa-d'água; `BP_KnockablePropCover` |
| `Fab/Megascans` | 23 | 23 | Carne defumada | `BP_WI_Meat`, a isca |
| `Tools` | 20 | 19 | Martelo | `BP_Hammer`, o safeguard |
| `PostProcessing` | 0,1 | 0,1 | `M_Outline_PP`, o contorno | `Level_01` (origem não registrada) |

## Decalques e efeitos

| Pacote | Total | Em uso | O que é usado | Onde |
|---|---|---|---|---|
| `BloodPack_SplattersAndFlowings…` | 724 | 8 | `MI_Splatter_Decal_1` | `DA_Night` (`Scripts/night/build_assets.py`) |

Não há partícula nem Niagara de terceiros em uso. Os efeitos da noite são feitos com materiais nossos.

## Ícones e imagens de interface

Nenhum de terceiros. Os 42 de `Content/Images` têm o arquivo de origem em `Asset Production/Images`, e as texturas de `Content/Interface` vêm de `Asset Production/Interface` e dos scripts.

De `Content/Images`, 9 estão em uso, na excursão e nos itens dela:

- `Icon_Weapon`, `Icon_Armor`, `Icon_Belt`, `Icon_Necklace`, `Icon_Item`: `WBP_Inventory`.
- `Icon_Sword`: `WBP_EquipmentSlot` e `ID_Hammer`.
- `Stun`: `WBP_ItemSlot`.
- `Charm`: `ID_ScentBait`.
- `Bob_Idle`, retrato: `DD_NPC_Bob`, a conversa do `BP_SurvivorNPC`.

Os outros 33 (ícones de habilidades, de status e de quests, dois retratos) nada usa: são sobra nossa do jogo antigo.

## Sons e música

Ficam como estão, por decisão do Briefing. A lista é só registro.

| Pacote | Total | Em uso | O que é usado | Onde |
|---|---|---|---|---|
| `DarkAmbientSoundtracks` | 628 | 77 | `Wind` e `Claustrophobia` | `BP_ExcursionGameMode` (vento); `build_assets.py` da noite duplica a segunda como `Music_Night` |
| `Essential_Foosteps_SK` | 50 | 1 | Passos em concreto e metal | `ND_Footstep_Walk`, `ND_Footstep_Zombie` |
| `Footsteps_Volume_02` | 6 | 0,3 | Passos em grama, lama, água funda e madeira | `ND_Footstep_Walk`, `ND_Footstep_Zombie` |
| `Audio/Music` | 39 | 39 | `Nevergone_MainMenuMusic` (12) e `Nevergone_ExplorationMusic` (27) | A primeira toca no menu (`CycleAssetSettings.h`). A segunda ninguém toca: o `build_assets.py` da noite só copia dela a classe de som. Não estão em `Asset Production`: origem a confirmar |

**Atenção:** os efeitos de `Content/Audio/SFX` vêm de `Asset Production/Audio`, então contam como nossos pela regra. Mas ali há arquivos com nome no formato do Freesound (`144003__arrigd__zombie-roar-7.wav`, por exemplo), e a base dos zumbis, do relógio e das portas parece vir deles. Falta conferir a licença e a atribuição de cada um.

## Animações (ficam com os personagens)

| Pacote | Total | Em uso | O que é usado | Onde |
|---|---|---|---|---|
| `Characters/Mannequins` | 132 | 100 | `ABP_Unarmed`, andar, correr, pular, pistola, rifle, morte; esqueleto e rigs do UE5. `Cover/InCover` é um blend space montado no projeto | Sobrevivente, `ABP_NightSurvivor`, `DA_Night`, `AM_VictimDeath` |
| `GameAnimsPack` | 388 | 386 | 3 animações: `CrossJab`, `Death_Reaction`, `Idle`. O resto é o manequim de demonstração que elas arrastam | `DA_Night`, `InCover` |
| `Free_Interaction_Animation` | 153 | 152 | 1 animação: `OpenDoor_Push_L`, com o manequim dela | `AM_HoldDoor` |
| `MC_Sample` | 167 | 45 | 1 animação: `Stand_Wave_02_LHand`, com o manequim dela | `AM_VictimSafeguard` |
| `SampleAnimationPack` | 500 | 13 | 1 animação: `Rifle_Idle_01` | `DA_Night` |
| `FreeAnimationLibrary` | 196 | 3 | 5 animações de agachar | `R_CrouchWalk`, `InCover` |
| `RamsterZ_FreeAnims_Volume1` | 51 | 0,8 | 1 animação: `Stealth_Idle` | `R_CrouchWalk` |
| `AnimStarterPack` | 26 | 0,5 | `Death_1` e o esqueleto. `R_CrouchWalk` é um blend space montado no projeto | `DA_Night`, `ABP_Unarmed`, `ABP_NightSurvivor` |
| `DeadBodies_Poses_nikoff` | 155 | 0,3 | 1 pose: `Pose_Lie_04` | `AM_VictimDevour` |

Trocar o esqueleto de demonstração de `GameAnimsPack`, `Free_Interaction_Animation` e `MC_Sample` pelo do sobrevivente liberaria cerca de 550 MB sem perder as cinco animações.

## Personagens (ficam)

| Pacote | Total | Em uso | O que é usado | Onde |
|---|---|---|---|---|
| `Man` | 366 | 228 | `SK_Man_Full_03` e `_04`, com o esqueleto UE4 | `BP_ThirdPersonCharacter`, `DA_Night`, montages da vítima |
| `Urban_Nomad` | 101 | 93 | A malha e o esqueleto | `BP_SurvivorNPC`, `DA_Night` |
| `Fab/Zombie_Number_3_-_Animated` | 23 | 20 | `zom_3`, com 9 animações | `BP_ExplorationEnemyCharacter`, `ABP_Zombie`, montages do inimigo, `DA_Night` |
| `ThirdPerson` | 0,1 | 0,1 | `BP_ThirdPersonCharacter`, do modelo da Epic, alterado no projeto | O corpo do sobrevivente na excursão e na noite |

## Pacotes que nada usa

| Pacote | MB |
|---|---|
| `BloodPack_SplashesAndWashed…` | 886 |

`Fonts` (Cinzel e Crimson Text, 1,4 MB) também não é usada, mas os arquivos vêm de `Asset Production`.

## Só o `Level_01` usa

Sai junto com o mapa, quando a geração de prédios o substituir. Inclui o que só os Blueprints da excursão usam.

| Pacote | MB |
|---|---|
| `SD_Art`: tudo menos a chapa do abrigo | 1814 |
| `UnrealBucket`: tudo menos o vaso | 398 |
| `Free_Interaction_Animation` | 152 |
| `FreeFurniturePack`: poltrona e porta de armário | 129 |
| `IndustrialPropsPack`: 12 das 16 malhas | 93 |
| `LevelPrototyping`: 14 das 17 malhas | 56 |
| `MC_Sample` | 45 |
| `Tools` | 19 |

Nota: os arremessáveis também são itens da campanha (`Scripts/cycle/build_assets.py`). Por isso a carne da isca e o vaso não entram nessa conta.

## O que já tem substituto nosso, e o que não tem

Comparado pelo nome com as malhas de `Asset Production/3D Assets`, sem olhar se o estilo e a medida servem.

| De terceiros | Nosso |
|---|---|
| Paredes, pisos, colunas, viga | Kit `Environment/Building` |
| Porta-painel, porta de armário | `RoomDoors`, `SteelDoor` |
| Escada com gaiola | `SM_Ladder` |
| Chapa externa do abrigo | Superfície `Corrugated`, falta a peça |
| Camas, sofá, poltrona, mesa, cadeiras | `Cot`, `CellBunk`, `Bed`, `Sofa`, `Armchair`, `DiningTable`, `WoodChair` |
| Prateleiras e estantes | `MetalShelf`, `Rack_*`, `Gondola` |
| Palete, pneu, cilindro, caixas, papelão | `Yard_*`, `CardBox_*`, `BoxPallet` |
| Tambores | `Charge_Drum`, `Yard_Bin` |
| Galões | `Supply_Fuel` |
| Caixa-d'água | `Tank`, `RainBarrel` |
| Lampião, cone | `Lantern`, `TrafficCone` |
| Martelo, isca, cantil e vaso de arremesso | `Melee_Hammer`, `Throw_Bait`, `Throw_Bottle` |

**Sem substituto nosso:**

- **Malhas:** céu, relógio de pêndulo (é um dispositivo de jogo), extintor, passarela com guarda-corpo, lona, mangueira, grade de ventilação, roda de metal solta, jornal e entulho de papelão, e os objetos pequenos (ferramentas de carpinteiro, secador de mãos, moka, console, pote com planta).
- **Decalque:** respingo de sangue. Os nossos quinze não têm nenhum.
- **Música:** a da noite e a do menu.
- **Sons:** o vento da excursão e todos os passos, em seis tipos de chão.

## De terceiros dentro das nossas pastas

Apagar o pacote de origem não tira estes:

- `Content/Night/Audio/Music_Night`: cópia de `Claustrophobia`, do `DarkAmbientSoundtracks`.
- `Content/Night/Anim/ABP_NightSurvivor`: cópia do `ABP_Unarmed`, da Epic.
- `Content/Interface/Fonts`: Reenie Beanie e Barlow Condensed, com a licença em `Asset Production/Interface`.
