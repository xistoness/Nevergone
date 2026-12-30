# Missão 5 (ordem 19.437): andamento

Para retomar depois de uma interrupção. Cada etapa fecha com um commit que funciona.

| Etapa | Estado | Observações |
|---|---|---|
| P | feita | `FailedStackFull` volta ao enum: o `WBP_ContainerTransfer` tem um pino com esse valor, e o asset está em `Content/`, proibido |
| G1 kit e portas | feita | Suíte 174 de 174, `validate.sh` e `cycle-check.sh` passaram com G1 e G2, antes do código do G3 |
| G2 a planta | feita | 1000 sementes por versão, nenhuma inválida entregue, nenhuma pela reserva |
| G3 do papel ao mundo | fazendo | O código compila e está no commit, sem verificação. Ver "Retomar o G3" |
| G4 Anel completo | | |
| G5 robô | | |
| G6 Corredor, Salão, Galpão, Casas | | |
| G7 a volta que muda | | |
| G8 o lugar da morte | | |
| G9 só assets nossos | | |
| G10 `Level_01` fora de uso | | |

## Retomar o G3

**Primeiro passo:** o Cristopher avisou em 30/12/2026 que as correções do kit para a G1 e a G2 estão prontas. Conferir no Briefing quais peças, reimportar (`import_kit.py`, que regrava `pieces.json`, depois `build_actors.py` e `build_data.py`), rever `building_data.py` se alguma medida mudou e repetir a verificação de G1 e G2.

O commit do G3 em andamento **não é uma etapa fechada**: as excursões da campanha já abrem `L_Building`, e os testes que esperam `Level_01` numa excursão ainda não foram migrados.

- Escrito: `UBuildingSubsystem` (ergue a planta, navmesh de 5 cm travado, conferência no mundo), `UCyclePlaceSubsystem` refeito, planta salva em `FCycleState::Buildings`, tela de carregamento em `ULoadingScreenWidget`, `SetRound` nos zumbis, `ADoor::SetUp`.
- Visto uma vez, sem imagem: a Escola abriu como Anel (804 peças, 21 portas, 0,67 s para erguer, 1,73 s do pedido ao nível aberto), sem falha na conferência do mundo. `Nevergone.Cycle.Level.ThereAndBack` reprova em "Stuck at step 1" (provável causa: o teste espera `Level_01`; a confirmar); `LastNight` passa.
- Falta: fazer `Nevergone.Cycle.Level` e `Nevergone.Smoke.BootToLevel01` passarem com o prédio, testes próprios do G3 (cada versão no mundo, continuar na entrada abre o mesmo prédio), imagens, tempo do clique ao controle, revisão por subagente (G2 e G3).
- Os blocos de sobrevivente, corpos e luzes de dentro (marcas `Survivor`, `Body`) ainda não vão ao mundo: são do G4.
- Ordem para recriar os dados: `import_kit.py`, `build_actors.py`, `build_data.py` (em `Scripts/building/`), depois `Scripts/cycle/build_assets.py`.
- `Nevergone.Building.Plan` ocupa todos os núcleos: junto de outras instâncias, o áudio delas loga `Error` (fila do `LogAudioMixer`) e elas reprovam. Rodar sozinho. O mesmo vale para o `cycle-check.sh`.
- `night-check.sh` ainda não rodou nesta missão.
- Pasta órfã a apagar por script: `Content/Cycle/BuildingKit/Openings` (só ela mesma se referencia).

## Para o chat

- `EInventoryResult::FailedStackFull` só sai depois que o pino do `WBP_ContainerTransfer` for refeito no editor.
- Os seis itens de "Inventário: painel de equipamento e sobras da 17.6":
  1. Continua: clicar numa casa de equipamento abre um menu vazio; não há desequipar.
  2. A conferir.
  3. Continua: a `EquipmentGrid` tinha 608 widgets no teste, refeitos a cada abertura.
  4. A conferir (menu cortado no alto, em 1280x720).
  5. Continua: `ActiveContextMenuWidget` só é limpo ao fechar.
  6. Resolvido na etapa P: o controle equipa o arremessável na primeira casa rápida livre.
