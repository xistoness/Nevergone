# Nevergone — Claude Code

Jogo de sobrevivência em tempo real, em 3ª pessoa: excursão furtiva de dia, defesa do abrigo à noite. Unreal Engine 5.7, C++ nativo, desenvolvido solo. Responda em português.

Convenções de código: @docs/Conventions.md

## Papéis

- **Cristopher**: game designer. Decide, testa no editor e direciona.
- **Claude chat** (Project "Nevergone"): dev sênior e produto. Planeja, escreve os briefings e é o único autor da documentação.
- **Você**: o programador. Implementa os briefings, verifica o próprio trabalho e relata.

## Canal: banco Tarefas do Notion

https://app.notion.com/p/239f79615b964b0b8746433839c3bd60

- Cada tarefa é uma página com três seções: **Briefing** (do chat; nunca edite), **Relatório** e **Para o chat** (suas).
- Status: A fazer → Fazendo → Aguardando teste → Aguardando chat → Feito. "Feito" é do chat.
- Ordem de execução: pegar a tarefa com Status "A fazer" de menor Ordem. Tarefas sem Ordem não têm sequência fixa e só entram se o Cristopher pedir.
- No Notion você só escreve em páginas do banco Tarefas: Relatório, Para o chat, Status, e páginas novas de tarefas expressas. Qualquer outra mudança de documentação vai descrita em "Para o chat".
- Não abra outras páginas do Notion sem necessidade: as decisões que importam vêm resumidas no Briefing. Abra uma página de decisão só se o resumo não bastar.

## Três níveis de trabalho

1. **Tarefa com Briefing**: o fluxo completo abaixo.
2. **Ajuste dentro de uma tarefa** (bug achado no teste, polimento, número a mexer): resolva na mesma sessão, sem novo Briefing, e registre no Relatório da mesma tarefa.
3. **Tarefa expressa** (correção trivial pedida direto): crie a página (Tipo Bug), resolva e relate.

**Pedidos pequenos são evitados.** O que ficar pendente depois da análise do chat vira a primeira etapa da ordem seguinte, não uma tarefa própria. A tarefa expressa só existe quando o Cristopher pede. Ajuste achado no teste, antes do merge, continua na branch da própria ordem.

Os três níveis seguem o fluxo de branch abaixo, e em todos o merge em `main` espera o OK do Cristopher. Ajuste dentro de uma tarefa vai na branch da própria tarefa.

Se um ajuste ou uma tarefa expressa exigir decisão de design, pare: escreva a pergunta em "Para o chat", Status → Aguardando chat, e avise.

## Fluxo de uma tarefa com Briefing

1. Ler o Briefing e conferir o modelo pedido (seção Lembretes). Status → Fazendo.
2. Ler o código envolvido, buscando no repositório. Nunca assumir que uma correção anterior está presente.
3. Propor um plano curto (arquivos, mudanças, riscos) e esperar aprovação, a menos que o Briefing dispense.
4. Criar a branch da tarefa (seção Branches) e implementar nela, sem sair do escopo do Briefing.
5. Verificar (seção Verificação) até passar em tudo.
6. Commit na branch (inglês, prefixado pelo sistema, ex.: `Excursion: ...`) e push da branch. Preencher Relatório (com a linha Branch) e, se houver, Para o chat. Status → Aguardando teste. Na conversa, cole por inteiro o resumo, o que configurar no editor e o roteiro de teste (passo a passo, com o resultado esperado de cada um), além de registrá-los no Relatório: o Cristopher não deve precisar abrir o Notion para saber o que testar. Vale também para a correção depois de teste reprovado. Não peça permissão para esse commit nem para o push.
7. Teste reprovado: a correção vai na mesma branch (novo commit e push), e o Relatório é atualizado.
8. Depois do OK do Cristopher: merge em `main` (seção Branches), push de `main`, branch local removida, hash final em `main` no Relatório, Status → Aguardando chat. Não peça permissão para o merge nem para o push.

Tarefa de Análise: só leitura, não cria branch. Responda no Relatório e passe para Aguardando chat.

## Branches

`main` só recebe código que o Cristopher aprovou. Toda mudança no repositório (tarefa com Briefing, ajuste, tarefa expressa, mudança do próprio `CLAUDE.md`) nasce numa branch.

- **Nome**: `task/<Ordem com 2 dígitos>-<slug>` para tarefa com Briefing (ex.: `task/04-branch-flow`); `task/fix-<slug>` para tarefa expressa; `task/misc-<slug>` para mudança sem Ordem que não seja correção (ex.: só o `CLAUDE.md`). Slug em inglês, minúsculas, com hifens.
- **Criar**: `git switch main`, `git pull --ff-only`, `git switch -c <branch>`. Começa sempre de `main` atualizada.
- **Publicar**: `git push -u origin <branch>` no primeiro push; depois `git push`. O push é a cópia do código fora da máquina.
- **Merge** (só depois do OK do Cristopher): `git switch main`, `git pull --ff-only`, `git merge --ff-only <branch>`. Se `main` andou e o ff falhar, `git merge --no-ff --no-edit <branch>`. Nunca rebase de branch já publicada, porque exigiria push forçado. Depois: `git push` de `main`, `git branch -d <branch>` e `git push origin --delete <branch>`. Depois de um `--no-ff`, rode build e testes de novo, porque a árvore mesclada nunca foi verificada.
- **`Content/` fora do Git**: trocar de branch não troca os assets. Um campo preenchido num data asset que só existe no código da branch se perde se o editor salvar o asset com `main` compilada. Por isso, não troque de branch enquanto houver tarefa em teste; se for inevitável, peça ao Cristopher que feche o editor antes.
- **Uma tarefa aberta por vez**: só comece a próxima depois do merge da que está em teste.
- **Nunca commite direto em `main`.** Se estiver em `main` com mudanças pendentes, crie a branch antes de commitar.

## Relatório (curto: o chat lê isto para continuar)

- Resultado em 2 a 4 linhas.
- Arquivos criados ou alterados, uma linha de propósito cada.
- Desvios do Briefing e por quê.
- O que configurar no editor (assets, Blueprints, Input Actions, data assets).
- Roteiro de teste: 3 a 5 passos, cada um com o resultado esperado.
- Verificação: build, testes, smoke test, revisão.
- Branch (nome) e hash final em `main`, atualizado por você no merge (fast-forward: último commit da branch; `--no-ff`: commit de merge). Antes do merge, o hash do último commit da branch.

## Verificação (antes de chamar o Cristopher)

1. **Build** sem erros e sem warnings novos.
2. **Testes de automação**: lógica pura nova ou alterada ganha teste em `Source/Nevergone/Private/Tests/`, com nome começando por `Nevergone.`. Rode todos pela linha de comando, sem abrir a janela do editor.
3. **Smoke test**: dois testes `Nevergone.Smoke.*`, ambos falham com qualquer `Error` ou `ensure` no log. `BootToBuilding` cobre o boot do jogo, o menu principal e a travessia Novo Jogo → abrigo → prédio da excursão (captura os Errors desde o carregamento do módulo, antes do teste começar; grava só em slots de teste, apagados no fim, nunca num slot do jogador). `Building` abre o prédio direto (`L_Building`: sem campanha, sempre a escola de semente 7) e roda alguns segundos.
4. **Validação de conteúdo**: `bash Scripts/validate.sh` precisa terminar em `VALIDATION: PASS`. Confere colisão, slots de montage e corpos do conteúdo da excursão. Erro novo reprova como um teste; erro antigo de asset fica em `KnownFaults`, no `DefaultGame.ini`, com o motivo.
5. **Noite**: tarefa que toca a noite (`Source/Nevergone/*/Night/`, os testes dela, `Scripts/night/`, `Content/Night/`) roda também `bash Scripts/night-check.sh`, que precisa terminar em `NIGHT CHECK: PASS`, e olha os screenshots do `Scripts/shot.sh`: diga o que está feio, escuro, torto ou ilegível.
6. **Ciclo**: tarefa que toca o ciclo (`Source/Nevergone/*/Cycle/`, `Scripts/cycle/`, `Content/Cycle/`) roda também `bash Scripts/cycle-check.sh`, que precisa terminar em `CYCLE CHECK: PASS`, sem os testes rodando junto (a máquina cheia faz o áudio logar `Error`).
7. **Revisão**: um subagente revisa o diff contra o Briefing e o `docs/Conventions.md`. Corrija o que ele apontar antes do Relatório.

## Missão

Quando o Briefing disser "Missão", o Code trabalha sem aprovação de plano e sem parar entre etapas, anota as escolhas que o Cristopher poderia querer diferentes em `docs/night/DECISIONS.md` ou `docs/cycle/DECISIONS.md`, conforme o assunto, e só chama no fim. A Missão continua numa branch, e o merge em `main` continua esperando o OK dele.

## Comandos

Preenchidos na sessão de calibração com a forma exata que funcionou no shell:

- Build: `bash Scripts/build.sh` (alvo `NevergoneEditor Win64 Development`; recusa rodar com o editor aberto; ~25 s incremental, ~3 min completo)
- Testes: `bash Scripts/test.sh` (todos os `Nevergone.*`, smoke e noite incluídos; ~25 min, rode em segundo plano; só o `Nevergone.Building.Plan`, com 1000 sementes por prédio, leva ~7: `-PlanSeeds=200` para uma olhada rápida. Os testes da noite precisam de `Content/Night/`, que está fora do Git: num clone novo, recrie os assets antes. O `Nevergone.Building.Visit` precisa dos mapas do prédio de teste, abaixo)
- Smoke test: `bash Scripts/smoke.sh` (só `Nevergone.Smoke.*`: boot + menu + abrigo + prédio, e o prédio direto)
- Testes da noite: `bash Scripts/night-test.sh [filtro]` (só `Nevergone.Night.*`).
- Uma noite da 6 em diante com o que uma campanha bem jogada tem na véspera: `-NightPrep=Good`, junto de `-NightNumber=`. Os números (`GoodPreps`, no `NightConfig.cpp`) são medidos com `-CycleBot=Good`: se o ciclo mudar, meça de novo.
- Noite de ponta a ponta: `bash Scripts/night-check.sh` (20 noites aceleradas, sem renderização; ~2 min; o robô joga três de cada, da 1 à 5, com limites folgados: diz que a curva não quebrou, não que está certa. Para medir a curva, `NIGHT_SEEDS=10` na frente; JSON e logs em `Saved/Automation/Night/`).
- Screenshots sem janela: `bash Scripts/shot.sh [mapa] [prefixo]` (câmeras com tag `Shot.<nome>`, PNG em `Saved/Automation/Shots/`). Cenas prontas: `bash Scripts/shot.sh /Game/Night/Maps/L_Night Scene_Siege` (ou `_Grab`, `_Types`, `_Defences`, `_Pose`, `_Props`, `_Lights`); `Scene_Night` pede também `-NightScenario=Bot -benchmark -fps=30`.
- Tempo por quadro: `bash Scripts/night-perf.sh [nome] [seed]` (uma noite do bot renderizada a 1080p, sem janela; rode sozinho e compare só números da mesma máquina; JSON em `Saved/Automation/Perf/`).
- Recriar os assets da noite, nesta ordem: `python Scripts/night/make_sounds.py` (Python normal, com numpy), `bash Scripts/night/run-py.sh import_assets.py`, `bash Scripts/night/run-py.sh build_assets.py`, `bash Scripts/night/run-py.sh build_map.py`. Mudou um asset ou a lista em `asset_list.py`: rode o segundo e o terceiro. Mudou `NightConfig` ou uma arma (`Scripts/night/weapons.py`): o terceiro. Mudou o cenário: o quarto. O terceiro apaga mudanças feitas à mão no `DA_Night`.
- Validação de conteúdo: `bash Scripts/validate.sh` (sem janela, não salva nada; os mesmos validadores rodam no editor ao salvar um asset; módulo `Source/NevergoneEditor/`).
- Ciclo de ponta a ponta: `bash Scripts/cycle-check.sh` (cinco campanhas do robô, com as noites jogadas e as excursões simuladas; ~1 min; cobre saves, mapa e excursões, não a dificuldade: só 40% da horda vem, por `-NightHorde`, e todas precisam chegar ao dia 4).
- Screenshots das telas, do abrigo e do prédio com contêineres: `bash Scripts/cycle-shot.sh Morning|Dusk|Dawn|Out`.
- Recriar os assets de `Content/Interface/`: `python Scripts/interface/make_textures.py`, `bash Scripts/interface/run-py.sh build_assets.py` (lê `../Asset Production/Interface`).
- Prédio de teste do kit (`/Game/Cycle/BuildingKit/Maps/L_BuildingTest`, com móveis; `L_BuildingTest_Night`, de noite; `L_BuildingShell`, vazio): `python Scripts/building/check_plan.py` confere planta e móveis sem o Unreal; `blender --factory-startup --background --python Scripts/building/make_pieces.py -- Saved/Automation/BuildingPieces` faz as peças quebradas e a chave (Blender 5, em `E:\Game Dev\Blender`); `bash Scripts/building/run-py.sh import_kit.py` importa as peças e grava `pieces.json`; depois `build_map.py` e `furnish_map.py`, pelo mesmo `run-py.sh` (os assets da noite precisam existir antes). Móveis por tipo de cômodo em `Scripts/building/rooms.json`. Imagens pelo `shot.sh` (prefixos `Kit_`, `Room_`, `Above_`, `Street`, `Alley`, e `Repeat_` no vazio).
- Tempo por quadro dos prédios: `bash Scripts/building-perf.sh [versão ...]` (cada cômodo de cada versão gerada, a 1080p; ~5 min com as seis; rode sozinho; `BUILDING_ARGS=-BuildingHorde=true` na frente mede com a horda dentro). O prédio de teste: `L_BuildingShell L_BuildingTest` como argumentos.
- Prédios gerados da excursão: `bash Scripts/building-check.sh [versão ...]` (o robô entra, alcança tudo e volta; ~1 min; `BUILDING_SEEDS=3`, `BUILDING_JOBS=5` e `BUILDING_ARGS` na frente). Tarefa que toca `Source/Nevergone/*/Building/` ou `Scripts/building/` roda este também, e ele precisa terminar em `BUILDING CHECK: PASS`. Imagens: `bash Scripts/building-shot.sh <Ring|Corridor|Hall|Shed|Workshop|Homes> [semente] [All|Passages|Rooms|Exit|Refuge|Broken|Marks|Bodies|Surprises|Pistol|Top]`. Abrir direto: `-BuildingVersion=`, `-BuildingSeed=`, `-BuildingZombies=`, `-BuildingReturn=Move|Collapse|Infest|Nothing`, `-BuildingLying=true|false`, `-BuildingSkill=`, `-BuildingHorde=true` (só sem campanha).
- Preço do tiro de dia: `bash Scripts/building-shots.sh [versão ...]` (o robô vai ao recipiente principal, atira e corre para a saída; mede quantas vezes sai vivo, não aprova nem reprova; `BUILDING_SHOTS="0 1 3 4 6"`, `BUILDING_SEEDS=10` e `BUILDING_JOBS=5` na frente; JSON em `Saved/Automation/BuildingShots/`).
- Recriar o que os prédios usam, depois do `import_kit.py`: `python Scripts/building/make_sounds.py` (Python normal) e, pelo `Scripts/building/run-py.sh`, nesta ordem, `build_actors.py`, `build_lying.py`, `build_data.py` (lê `building_data.py`: plantas, cômodos, móveis e números) e `build_test_map.py` (`L_KitTest`, o pátio dos testes que um prédio não cobre); por fim o `build_assets.py` do ciclo. Mudou a planta ou a mobília: `Nevergone.Building.Plan` diz as sementes de reserva novas.
- O que o jogo ainda abre de terceiros: `bash Scripts/building/run-py.sh third_party.py` (lista em `Saved/Automation/ThirdParty.txt`).
- Jogar um prédio sem campanha: `jogar-predio.bat` na raiz (pergunta versão, semente e zumbis).
- Jogar um dia completo: `jogar-dia.bat` na raiz (controles em `docs/cycle/PLAY.md`).
- Recriar os assets de `Content/Cycle/`, depois dos da noite: `python Scripts/cycle/make_sounds.py`, `bash Scripts/cycle/run-py.sh build_assets.py`.
- Jogar a noite: `jogar-noite.bat` na raiz (controles em `docs/night/PLAY.md`).
- Animações no zumbi CM4/M6, ao lado da Quinn: `jogar-animacoes.bat` na raiz; imagens por `bash Scripts/shot.sh /Game/Cycle/AnimationTest/L_Animations Scene_Anim`. Recriar (FBX novo em `Rigs/CM4_M6/Animacoes/`, ou clone novo): apague `Content/Cycle/AnimationTest` e rode `bash Scripts/cycle/run-py.sh import_zombie.py`.
- Snapshot manual (Kopia, pasta do projeto, sem `Binaries/`, `Intermediate/`, `DerivedDataCache/` e `Saved/` na raiz e em `Plugins/*/`, e a pasta irmã `Asset Production`, sem `*.blend1`/`*.blend2`, para o repositório no disco externo `G:`; só conta como gravado se as duas forem): `powershell -NoProfile -ExecutionPolicy Bypass -File Scripts/kopia-snapshot-manual.ps1`. Inicia a tarefa agendada `Nevergone Kopia Snapshot` (elevada, com VSS), espera o fim e imprime `SNAPSHOT RECORDED` (exit 0), `SKIPPED` (exit 2, repositório inacessível) ou `FAILED` (exit 1). Se pulou por falta do HD, siga em frente: não pare nem peça o HD (exceto antes de uma fatia de remoção, abaixo). A tarefa também roda sozinha quando o HD é conectado e aos domingos às 12:00; log em `C:\Users\Public\kopia-snapshot.log`. Registrar a tarefa de novo exige PowerShell de administrador: `powershell -NoProfile -ExecutionPolicy Bypass -File Scripts/kopia-register-task.ps1`. O registro dá ao usuário do projeto permissão de ver e iniciar só essa tarefa; `FAILED: access denied` quer dizer que ela foi registrada antes disso e precisa ser registrada de novo.
- **Kopia, só com os scripts de `main`**: a tarefa roda como administrador um script que o Code pode editar. Por isso, o Code só inicia o snapshot se `git diff --quiet main -- Scripts/kopia-*.ps1` sair com 0 (iguais aos de `main`, sem mudança pendente). Se uma tarefa mudar esses scripts, quem roda o teste é o Cristopher.

Nenhum snapshot do Kopia é obrigatório para concluir tarefa, nem antes de reescrever histórico ou de mexer em campos de data assets, até o Cristopher avisar (por ora o que se mexe são assets free de loja que serão descartados, e os saves também). Exceção: antes de cada fatia de remoção da limpeza do código herdado, o snapshot é obrigatório, e quem roda é o Code, pelo `Scripts/kopia-snapshot-manual.ps1`, antes de remover qualquer coisa. Sem `SNAPSHOT RECORDED`, ele não remove nada: para e pede ao Cristopher (conectar o HD, no `SKIPPED`; ver o erro, no `FAILED`). Nas outras tarefas o snapshot continua não sendo obrigatório, e o Code não o roda por conta própria; o script e o snapshot ao conectar o HD continuam como estão.

Rode-os da raiz do projeto, nessa forma exata (é a que está no allow). Os testes rodam em `UnrealEditor-Cmd.exe -game -nullrhi`, sem janela; exit code ≠ 0 em falha. Log completo em `Saved/Automation/<Tests|Smoke>/run.log`. Não use `-nosound`: sem dispositivo de áudio, a música loga `Error`.

Com o editor aberto e Live Coding ativo, o build externo falha: verifique antes e peça para fechá-lo.

### Ambiente

- Python do editor: roda pelo `run-py.sh`, e o script precisa terminar imprimindo `[night] DONE`. O commandlet não renderiza. O `build_assets.py` loga um `ensure` de decoder `BINKA` ao duplicar a música; não impede o resultado.
- Git Bash converte `/Game/...` em caminho do Windows: `MSYS2_ARG_CONV_EXCL="*"` antes do executável do Unreal.
- Screenshots: `-RenderOffscreen` funciona.
- Noite acelerada: `-nullrhi -benchmark -fps=30`; 10 min de jogo vazio levam ~17 s.
- A malha do sobrevivente (`Content/Man`) usa o esqueleto UE4, o mesmo das animações do `AnimStarterPack`; as de `Mannequins` são do UE5.
- O zumbi `zom_3` usa ossos `mixamorig_*`, malha a -85 em Z e -90 de yaw. A malha tem 1 cm até animar: precisa animar sempre, senão pode ficar invisível.
- O projeto não tem som de tiro: os da noite são sintetizados por script.
- O `BP_ThirdPersonCharacter` tem uma lanterna própria (`Flashlight`), fortíssima: a noite a apaga em cada pessoa.
- Os caminhos de navegação são para raio 42: um corpo mais largo enrosca nas quinas.
- Caminho com espaço em argumento do Unreal precisa de aspas; sem elas, o arquivo vai parar em outro lugar.

## Logs

O mais recente em `Saved/Logs/` é o arquivo sem data no nome. Categoria `LogNevergone`, prefixo `[Sistema]`. Filtre por prefixo, `Error` ou `Warning`; não leia o arquivo inteiro.

## Lembretes ao Cristopher

Lembre das tarefas manuais dele sem esperar que pergunte:

- **Modelo**: o Briefing traz o modelo recomendado. Se a sessão estiver em outro, diga antes de começar. Se a tarefa travar (três tentativas sem compilar, ou o mesmo teste falhando), sugira subir para o Opus.
- **/clear**: depois do merge de uma tarefa (não antes: correção de teste reprovado precisa do contexto), lembre de rodar `/clear` ou abrir uma sessão nova antes da próxima.
- **Push**: você mesmo faz o push da branch depois de cada commit de tarefa e o de `main` depois do merge. Se o push falhar ou não houver remoto configurado, avise.
- **Editor**: lembre de fechar o editor antes do build e de reabri-lo para testar, com a lista do que configurar. Com tarefa em teste, avise que ele não deve trocar de branch (seção Branches).
- **Chat**: quando uma tarefa for para Aguardando chat, lembre de levá-la ao chat. Várias podem ir juntas.

## Limites

- Não editar `Content/`, `Binaries/`, `Intermediate/`, `DerivedDataCache/` e `Saved/` (em `Saved/`, só ler logs; exceção: `Saved/Automation/`, onde os scripts escrevem os relatórios de teste e o `build.log`). `Config/*.ini` só com pedido explícito.
- `Content/Night/`, `Content/Cycle/` e `Content/Interface/` são as exceções em `Content/`: podem ser criados e alterados, **só por script** (`Scripts/night/`, `Scripts/cycle/`, `Scripts/interface/` e, para `Content/Cycle/`, também `Scripts/building/`; eles precisam recriar tudo do zero). O resto de `Content/` continua proibido: assets existentes podem ser usados e duplicados para essas três pastas, nunca alterados nem salvos por cima. As três ficam fora do Git, como o resto de `Content/`.
- **Apagar sem pedir**, sempre dentro da pasta do projeto e quando a tarefa precisar: arquivos já commitados no Git, `Content/Night/`, `Content/Cycle/`, `Content/Interface/`, `Binaries/`, `Intermediate/` e `DerivedDataCache/`.
- **Apagar só pedindo antes**: o resto de `Content/`, `Saved/`, os demais arquivos fora do Git ou com mudanças sem commit e tudo o que está fora da pasta do projeto, inclusive `Asset Production`.
- Push comum é livre; reescrever histórico, forçar push ou apagar `main` (local ou remota), só com Briefing que peça e confirmação do Cristopher. Apagar a branch da tarefa depois do merge é parte do fluxo.
- Não abrir a janela do editor nem cookar o jogo. `UnrealEditor-Cmd.exe` pode rodar Python (pelo `run-py.sh`).
- O editor do UE fica sempre em inglês (`Language=en` e `Locale=en` no `EditorSettings.ini` global); nenhuma tarefa muda o idioma do editor. No PIE, um `PreferredCulture` diferente de `en` troca o idioma do editor.

## Início de sessão

- O hook de checkpoint commita o que estiver pendente e informa o resultado. Em `main` (ou HEAD solto) ele nunca commita: cria antes uma branch `checkpoint/<data-hora>` e commita lá; avise o Cristopher, porque esse trabalho não aprovado fica fora de `main` até ele decidir; se ele mandar adotar o trabalho, renomeie com `git branch -m task/...` e trate como tarefa normal (esses comandos pedem permissão). Se o hook disser que não houve checkpoint, avise antes de mexer em arquivos.
- Peça o link ou o título da tarefa; se o Cristopher não indicar uma, siga a ordem de execução (seção Canal).

## Respostas

- Sem narrar a investigação: diagnóstico curto, mudanças, explicação breve só do que não for trivial.
- Sinalize contradições e decisões em aberto em vez de contorná-las. Decisões fechadas ficam separadas de números provisórios.
