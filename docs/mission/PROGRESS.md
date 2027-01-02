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
| Revisão por subagente (B e D) | | |

## Notas

- Os `WBP_*` da mochila ainda citam, e por isso ficam: `EEquipmentSlot` e os quatro campos de equipamento do `FEquipmentLoadout`, `OnEquipmentSlotClicked`, `InitAsEquipmentSlot` e `BP_RefreshEquipmentPanel`. Nada no C++ usa.
- `SetSaveIdentifier` fica: `BuildingSubsystem` o preenche. Só um teste o lê.
- FBX do rig: o exportador próprio grava dois campos que o leitor do Unreal recusa (`Shading` com o tipo `B`, e nenhum `DefaultAttributeIndex`). O arquivo cru dá "File is corrupted" e, com o primeiro consertado, "has no bones". `Scripts/cycle/fbx_mend.py` conserta uma cópia; o original não é tocado. Consertar no exportador é com quem faz o rig.
- Mordida com a Quinn a 76 cm: a cabeça da zumbi entra no peito dela e os braços fecham na cintura. A animação foi feita para uma vítima da altura da zumbi, que recua; a Quinn é mais alta e fica parada.
- Pacote `FreeZombieVol1`: dez animações (cinco ataques, três tiros levados, duas paradas), todas no lugar, sem movimento de raiz e sem nenhuma caminhada.
- Perseguição do zumbi comum: 450 de dia (`EED_BasicZombie`, `EED_StationaryZombie`, `ZD_Guard`, `ZD_Walker`), 330 ±15% de noite. A corrida nova foi feita para 360.
