# Missão 5 (ordem 19.437): andamento

Para retomar depois de uma interrupção. Cada etapa fecha com um commit que funciona.

| Etapa | Estado | Observações |
|---|---|---|
| P | feita | `FailedStackFull` volta ao enum: o `WBP_ContainerTransfer` tem um pino com esse valor, e o asset está em `Content/`, proibido |
| G1 kit e portas | fazendo | |
| G2 a planta | | |
| G3 do papel ao mundo | | |
| G4 Anel completo | | |
| G5 robô | | |
| G6 Corredor, Salão, Galpão, Casas | | |
| G7 a volta que muda | | |
| G8 o lugar da morte | | |
| G9 só assets nossos | | |
| G10 `Level_01` fora de uso | | |

## Para o chat

- `EInventoryResult::FailedStackFull` só sai depois que o pino do `WBP_ContainerTransfer` for refeito no editor.
- Os seis itens de "Inventário: painel de equipamento e sobras da 17.6":
  1. Continua: clicar numa casa de equipamento abre um menu vazio; não há desequipar.
  2. A conferir.
  3. Continua: a `EquipmentGrid` tinha 608 widgets no teste, refeitos a cada abertura.
  4. A conferir (menu cortado no alto, em 1280x720).
  5. Continua: `ActiveContextMenuWidget` só é limpo ao fechar.
  6. Resolvido na etapa P: o controle equipa o arremessável na primeira casa rápida livre.
