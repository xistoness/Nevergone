# Missão 5 (ordem 19.437): andamento

Para retomar depois de uma interrupção. Cada etapa fecha com um commit que funciona.

| Etapa | Estado | Observações |
|---|---|---|
| P | feita | `FailedStackFull` volta ao enum: o `WBP_ContainerTransfer` tem um pino com esse valor, e o asset está em `Content/`, proibido |
| G1 kit e portas | feita | Suíte 174 de 174, `validate.sh` e `cycle-check.sh` passaram com G1 e G2, antes do código do G3 |
| G2 a planta | feita | 1000 sementes por versão, nenhuma inválida entregue, nenhuma pela reserva |
| G3 do papel ao mundo | feita | 720 de 720 montagens boas; 0,1 a 0,3 s para erguer |
| G4 Anel completo | feita | Sobrevivente, corpos, rachaduras, luz e som no mundo; lanterna que não queima; sem música; cobertura nas paredes do kit testada (`Nevergone.Building.Cover`) |
| G5 robô | feita | `bash Scripts/building-check.sh`: 18 caminhadas em ~50 s, tudo alcançado, nenhum enrosco. Achou um defeito do jogo: porta aberta deixava de ter passagem |
| G6 Corredor, Salão, Galpão, Casas | feita | As seis plantas (oficina é a sexta) saem do mesmo código, então fecharam num commit só. `BUILDING_SEEDS=10 bash Scripts/building-check.sh`: 60 de 60 prédios atravessados, também com todas as portas abertas. Nenhuma das 6000 sementes foi para a reserva |
| G7 a volta que muda | feita | Os três tipos e o zumbi deitado, testados no mundo (`Nevergone.Building.Surprise.*`) e com o robô: `BUILDING_ARGS="-BuildingReturn=Collapse" BUILDING_SEEDS=4 bash Scripts/building-check.sh`, também com `Move` e `Infest`. Direto: `-BuildingReturn=Move\|Collapse\|Infest\|Nothing`, `-BuildingLying=true\|false` |
| G8 o lugar da morte | feita | O prédio guarda como ficou (`FBuildingLeft`), o corpo é um contêiner (`ABuildingBody`). Testes: `Nevergone.Cycle.Rules.TheDeadStayWithTheirThings` e `Nevergone.Cycle.Level.DieAndReturn` (campanha sorteada a cada vez). Commit junto com a G7: os mesmos arquivos |
| G9 só assets nossos | feita | Restam o respingo de sangue e a lona (`docs/assets/THIRD_PARTY.md`). O céu já era o do engine. A regra das trocas de lugar dos aliados, no `judge.py`, passou a somar as três noites: reprovava por acaso, também no cenário antigo |
| G10 `Level_01` fora de uso | feita | Testes, smokes, editor e scripts abrem o `L_Building` (semente fixa) ou o `L_KitTest` (pátio pequeno). Nada em `Source/`, `Config/` e `Scripts/`, nem outro asset, aponta para o `Level_01` |
| Revisão por subagente | feita | G2, G3, G7, G8 e testes migrados. Corrigido: zumbi que mudou de posto voltava à ronda na visita seguinte; desabamento sobre corpo; corpo sobre o zumbi deitado; reserva no lugar de prédio já visitado repetia o saque; o que se deixava num corpo contava como ainda no caixote; ordem de sorteio que dependia do compilador |
| Primeiro teste do Cristopher | feita | Seis reclamações, todas em `docs/cycle/DECISIONS.md` (as linhas de cima). Causa do "detectam pelo som agachado": o faro de 3 m através da parede |
| Terceiro teste do Cristopher | feita | Onze pedidos; dez feitos aqui (linhas de cima do `docs/cycle/DECISIONS.md`). Armas de dia ficam para a ordem seguinte: o Briefing as deixa de fora. Achado junto: escrivaninha, cama e sala de TV nunca cabiam em lugar nenhum, porque as peças do conjunto fechavam umas às outras. A revisão por subagente e a suíte acharam mais: derrubável que caía com a pessoa agachada, mureta que a checagem de passagem não via, corpo com 1 cm na primeira vez que a pose era usada |
| Quarto teste do Cristopher | feita | Cinco pontos (linhas de cima do `docs/cycle/DECISIONS.md`): móveis contra a parede, seguidor que abre passagem, peças quebradas refeitas, sobrevivente escondido ou trancado, prédios com o dobro do piso e cobertura nos salões |
| Quinto teste do Cristopher | feita | Aprovado, com cinco ajustes (linhas de cima do `docs/cycle/DECISIONS.md`): arremessável só existe na excursão, muretas soltas trocadas por móveis com uso, tranca que diz a Perícia, saída que pergunta e se distingue, sem o desenho da casa. A revisão achou arremessável voltando pelo corpo de quem morreu |
| Fase 2, a remoção | feita | 01/01/2027, com snapshot e o OK do Cristopher: 3.901 pacotes, 8,9 GB. `Content/` ficou com 3,8 GB. Nenhuma referência nova quebrada; todas as verificações repetidas |

## Notas

- Correções do kit de 30/12 importadas. Salas e corredores têm pelo menos 600 desde o primeiro teste do Cristopher (`docs/cycle/DECISIONS.md`).
- G3 conferido no mundo com 120 sementes por versão (`Nevergone.Building.World.*` com `-BuildingSeeds=120`): 720 de 720. A suíte roda quatro por versão.
- Ordem para recriar os dados: `make_pieces.py` (Blender), `import_kit.py`, `build_actors.py`, `build_lying.py`, `build_data.py` (em `Scripts/building/`), depois `Scripts/cycle/build_assets.py`.
- Para olhar rápido a planta: `-PlanSeeds=200` no teste `Nevergone.Building.Plan` (o normal são 1000; com menos de 200, os limites de proporção são ditos e não julgados).
- Mudou a planta ou a mobília: `Nevergone.Building.Plan` diz a semente de reserva nova, que vai em `reserve`, no `building_data.py`.
- `Nevergone.Building.Plan` ocupa todos os núcleos: junto de outras instâncias, o áudio delas loga `Error` (fila do `LogAudioMixer`) e elas reprovam. Rodar sozinho. O mesmo vale para o `cycle-check.sh`.
- Imagens de um prédio: `bash Scripts/building-shot.sh <versão> [semente] [All|Passages|Rooms|Exit|Refuge|Broken|Marks|Bodies|Surprises|Top]`, em `Saved/Automation/Shots/<versão>_<semente>`.
- Um link de navegação se prende à área mais barata a 30 cm, não à mais próxima. `UNavArea_DoorLeaf` custa 1,01 por isso: ao preço das outras, o link acabava no chão que a folha aberta tira dos caminhos. O teste é o `Nevergone.Building.Doors`.
- O prédio congela a navegação depois de montado (`ANightNavBounds::Freeze`): refazer um ladrilho desfaria o que as portas mudaram nele.
- `ANightNavBounds::Freeze` também solta o gerador: com ele vivo, ladrilhos refeitos perdiam o chão que as folhas abertas tinham tirado, e o robô enroscava em portas.
- Paredes, pisos e tetos do kit são importados sem Nanite: em triângulos do tamanho de uma parede, ele borrava a textura perto da câmera. Não é defeito do kit.
- Nas Casas, o robô às vezes fecha a porta atrás de si para sair (coluna `closed`), como um jogador faria.
- Sem empacotar, uma malha recém-carregada ainda está sendo compilada, e a navegação a ignora: o gerador ficava fora dos caminhos. `MakePaths` espera a compilação antes de construir.
- Três paletes empilhados tortos (45 cm) são escada para a navegação e parede para um corpo. A pilha tem dois.
- Fase 2: os dois scripts que fizeram a lista e a apagaram (`removal_list.py`, `remove_listed.py`) saíram no último commit e estão no histórico da branch. Ainda faltam 148 referências de assets de terceiros (demos do manequim e afins), que já faltavam antes.

## Para o chat

- `EInventoryResult::FailedStackFull` só sai depois que o pino do `WBP_ContainerTransfer` for refeito no editor.
- Os seis itens de "Inventário: painel de equipamento e sobras da 17.6":
  1. Continua: clicar numa casa de equipamento abre um menu vazio; não há desequipar.
  2. Continua: conferido em imagem, o cursor entra no painel sem destaque.
  3. Continua: a `EquipmentGrid` tinha 608 widgets no teste, refeitos a cada abertura.
  4. Resolvido: o menu não sai mais da tela (cortava também em 1920x1080, e escondia "Equipar"). O título "Choose slot:" ainda fica por cima de "EQUIP", no Blueprint.
  5. Continua: `ActiveContextMenuWidget` só é limpo ao fechar.
  6. Resolvido na etapa P: o controle equipa o arremessável na primeira casa rápida livre.
