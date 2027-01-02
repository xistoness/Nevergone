# Missão 6 (ordem 19.438): andamento

Para retomar depois de uma interrupção. Cada etapa fecha com um commit que funciona. Só a fase 1; a fase 2 espera o teste do Cristopher.

| Etapa | Estado | Observações |
|---|---|---|
| P pendências da 19.437 | feita | Painel de equipamento fora da mochila, com as casas rápidas no lugar; "Choose slot:" não cobre "Equip"; save herdado removido |
| A animações no CM4/M6 | feita | Malha, cinco animações nossas e as dez do pacote tocam sem retarget manual; `jogar-animacoes.bat` |
| B armas como dados | feita | `Weapons/` (comum: dados, regras, segurar, mirar, atirar, recarregar) serve a noite, os aliados e, na D, o dia. Ficou na noite: agarrão, reparo, arma fixa, depósito |
| C rifle e submetralhadora | feita | Só dados em `weapons.py`, malhas, sons e a mão esquerda. Jogar: `jogar-noite.bat` pergunta a arma; imagens: `Scene_Pose` (`Long_*`) |
| D tiro de dia | feita | `UExcursionPistolComponent` (sacar, mirar, atirar) e `UBuildingHordeSubsystem` (o preço). `-BuildingHorde=true` começa com a horda |
| Robô que atira e medições | feita | `Scripts/building-shots.sh`, resultado nas Notas |
| Revisão por subagente (B e D) | feita | Nove achados, todos corrigidos; os cinco maiores eram do corpo e das teclas com a pistola sacada |

## Notas

- Os `WBP_*` da mochila ainda citam, e por isso ficam: `EEquipmentSlot` e os quatro campos de equipamento do `FEquipmentLoadout`, `OnEquipmentSlotClicked`, `InitAsEquipmentSlot` e `BP_RefreshEquipmentPanel`. Nada no C++ usa.
- `SetSaveIdentifier` fica: `BuildingSubsystem` o preenche. Só um teste o lê.
- FBX do rig: o exportador próprio grava dois campos que o leitor do Unreal recusa (`Shading` com o tipo `B`, e nenhum `DefaultAttributeIndex`). O arquivo cru dá "File is corrupted" e, com o primeiro consertado, "has no bones". `Scripts/cycle/fbx_mend.py` conserta uma cópia; o original não é tocado. Consertar no exportador é com quem faz o rig.
- Mordida com a Quinn a 76 cm: a cabeça da zumbi entra no peito dela e os braços fecham na cintura. A animação foi feita para uma vítima da altura da zumbi, que recua; a Quinn é mais alta e fica parada.
- Pacote `FreeZombieVol1`: dez animações (cinco ataques, três tiros levados, duas paradas), todas no lugar, sem movimento de raiz e sem nenhuma caminhada.
- Perseguição do zumbi comum: 450 de dia (`EED_BasicZombie`, `EED_StationaryZombie`, `ZD_Guard`, `ZD_Walker`), 330 ±15% de noite. A corrida nova foi feita para 360.
- Robô que atira (`building-shots.sh`, dez sementes por casa; ele vai ao recipiente principal, atira e corre para a saída, sem se esconder nem atirar de novo; uma pessoa joga melhor). Quantas vezes sai vivo, de 10:

| Prédio | 0 tiros | 1 | 3 | 4 | 6 | | Fica 10 s: 0 | 1 | 3 | 4 | 6 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Ring | 10 | 9 | 9 | 9 | 9 | | 10 | 6 | 8 | 8 | 10 |
| Corridor | 8 | 6 | 8 | 6 | 6 | | 8 | 5 | 3 | 3 | 2 |
| Hall | 10 | 3 | 4 | 6 | 5 | | 10 | 4 | 4 | 1 | 2 |
| Shed | 10 | 10 | 10 | 9 | 8 | | 10 | 7 | 6 | 6 | 6 |
| Workshop | 9 | 9 | 10 | 8 | 8 | | 8 | 8 | 7 | 8 | 9 |
| Homes | 8 | 8 | 8 | 6 | 6 | | 9 | 1 | 4 | 1 | 2 |

- Tempo por quadro com a horda dentro (1080p, semente 7): Ring 7,9 ms contra 7,9 sem ela; Homes 7,6 contra 7,5; a maior diferença num cômodo é 0,3 ms.
- A janela quebrada do kit guarda as travessas do meio, e quem entra passa por elas.
