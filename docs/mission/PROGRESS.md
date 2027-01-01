# Missão 6 (ordem 19.438): andamento

Para retomar depois de uma interrupção. Cada etapa fecha com um commit que funciona. Só a fase 1; a fase 2 espera o teste do Cristopher.

| Etapa | Estado | Observações |
|---|---|---|
| P pendências da 19.437 | feita | Painel de equipamento fora da mochila, com as casas rápidas no lugar; "Choose slot:" não cobre "Equip"; save herdado removido |
| A animações no CM4/M6 | | |
| B armas como dados | | |
| C rifle e submetralhadora | | |
| D tiro de dia | | |
| Robô que atira e medições | | |
| Revisão por subagente (B e D) | | |

## Notas

- Os `WBP_*` da mochila ainda citam, e por isso ficam: `EEquipmentSlot` e os quatro campos de equipamento do `FEquipmentLoadout`, `OnEquipmentSlotClicked`, `InitAsEquipmentSlot` e `BP_RefreshEquipmentPanel`. Nada no C++ usa.
- `SetSaveIdentifier` fica: `BuildingSubsystem` o preenche. Só um teste o lê.
