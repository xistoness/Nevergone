# Sistemas duplicados: o que existe, o que ficou e por quê

O jogo herdado e o ciclo novo faziam sete coisas em dobro. Critérios, nesta ordem: cumpre as Decisões; funciona hoje, com teste; não depende de código que sai na limpeza; adotar custa pouco. Nada foi apagado: o que perdeu está desligado e entra na lista da limpeza.

| Sistema | Herdado | Do ciclo e da noite | Ficou | Motivo |
|---|---|---|---|---|
| Ações e teclas | `IMC_Default` e as `IA_*`, no `AExplorationPlayerController` | Contexto montado em código no `ANightPlayerController` | **As ações do herdado**, para os três modos, em `CommonControls` | A excursão funciona e tem testes; são assets, que dá para remapear |
| Controller | `AExplorationPlayerController`, com telas de missão, grupo e inventário | `ANightPlayerController` e `ACyclePlayerController` | **Um por modo**, com as mesmas ações | O da excursão carrega missão e grupo, que saem na limpeza; o da noite troca de corpo e dá ordens. Juntar agora seria reescrever os dois |
| Andar, pular, agachar, correr | `UExplorationModeComponent` | Já usava o mesmo | **`UExplorationModeComponent`** | Nunca foi duplicado de verdade: só o pulo estava bloqueado na noite |
| Pausa e menus do jogo | `UPauseMenuComponent` e `UPauseMenuWidget` (Save, Load, painéis em Blueprint) | `UCycleMenu` (linhas em código, sem Save nem Load) | **`UCycleMenu`**, hospedado por `UMenuHostComponent` nos três modos | O save é só automático; o herdado oferece Save e Load, e as Configurações dele não respondem ao controle |
| Diálogo | `UDialogueSubsystem`, com escolhas, condições e efeitos | Uma frase fixa na tela da pessoa | **`UDialogueSubsystem`**, desenhado pelo `UCycleMenu` | Já tem o que as conversas ramificadas vão precisar |
| Menu principal e slots | `UMainMenuWidget`, slots `Slot_N` sem limite, lista que carrega cada save | Tela de título com uma campanha só | **`UCycleMenu`**, com 5 slots e índice | "Novo Jogo" do herdado abre a torre; a lista dele carrega os saves inteiros |
| Save | `UMySaveGame`, atores salváveis, contexto de combate | `UCycleSaveGame`: o estado da campanha | **`UCycleSaveGame`** | É o que a campanha usa, com o vai e volta conferido pelo robô a cada parte do dia |
| HUD | Widgets em Blueprint, um por função | Desenho em código | **Desenho em código**, em Slate (`FInterfacePen`) | Um lugar só para fonte, cor e giz; um Blueprint por tela não deixaria conferir isso por script |

## O que o perdedor tinha de melhor, e foi trazido

- **Configurações** do herdado: volumes por categoria, idioma e agachar segurando ou alternando. Agora são linhas da mesma tela, em qualquer modo e com o controle.
- **Tela pausa o mundo** na excursão, com a pausa por cima de uma conversa: mantido.
- **Exibição do slot**: dia, quem está vivo e quando foi salvo, sem abrir cada save.
- **Nós, escolhas e efeitos** do diálogo: as conversas do abrigo já são `UDialogueData`.

## O que continua sendo do herdado

- **Inventário, transferência de contêiner, anel de ferramentas e ícone do arremesso** da excursão: não têm par no ciclo.
- **Batalha por turnos**: usa o próprio `UPauseMenuComponent` e a própria tela. Sai na limpeza.

## Desligado por esta unificação

`UMainMenuWidget` e os painéis dele, `UPauseMenuWidget` e `UPauseMenuComponent` na excursão, `UDialogueWidget`, `USettingsPanelBase` e as abas, `UVolumeSliderWidget`, `ULanguageSelectorWidget`, os slots `Slot_N` do `UMyGameInstance` (`RequestNewGame`, `RequestContinue`, `RequestSaveToSlot`) e a tela de resultado em Blueprint, na campanha.
