# Como jogar um dia completo

Dois cliques em `jogar-dia.bat`, na raiz do projeto. Abre em janela, sem o editor. `jogar-noite.bat` continua abrindo só a noite.

**Objetivo:** manter o grupo vivo pelo maior número de dias. Quando todos morrem, a campanha acaba e o save é apagado.

## O dia

1. **Manhã.** Você acorda no abrigo. Vá ao quadro de tarefas, na parede sul, e aperte `E` (X no controle). Cada pessoa recebe uma tarefa; quem fica sem nenhuma descansa.
2. **Excursão.** Quem sai leva a mochila que você montar no quadro. O prédio é o de sempre, com os controles da excursão. Tudo o que estiver na mochila na saída vai para o depósito.
3. **Preparação.** De volta ao abrigo, o resumo diz o que o dia rendeu. A pé, monte armadilhas e cargas no pátio (`E`) e escolha arma e posto de cada pessoa: falando com ela, ou pelo nome no quadro, que é onde está quem você controla. O quadro começa a noite.
4. **Noite.** Os controles são os da noite (`docs/night/PLAY.md`). O número do dia é a dificuldade.
5. **Amanhecer.** O resumo diz quem morreu, quem foi mordido, o que foi gasto e o que resta. Começa outro dia.

## Tarefas do quadro

| Tarefa | Faz | Atributo |
|---|---|---|
| Go out | Uma pessoa por dia vai à excursão. Pode não ir ninguém | Força: menos chance de morrer numa captura. Os outros ainda não mudam nada lá |
| Repair | Conserta barricadas com material, as dos postos primeiro | Força |
| Vehicle | Trancada | |
| Treat | Um remédio dá mais um dia ou mais a um infectado | Inteligência |
| Research | Enche os frascos da bancada. Ainda não muda nada no jogo | Inteligência |

## O que saber

- **Infecção:** o prazo é sorteado na mordida, entre 2 e 4 dias, mais um a cada 3 pontos de Resistência, e nenhuma tela o mostra. Cada remédio adia um dia. A pessoa anda e recarrega um pouco pior, sempre igual. Numa noite, sem aviso antes, ela cambaleia e em 5 segundos ataca; o controle passa na hora para outro. Outra mordida só aumenta a chance de morrer na captura.
- **Resistência:** adia a infecção, dá fôlego (100 mais 5 por ponto, de dia e à noite) e um dia a mais sem comida a cada 3 pontos.
- **Mochila:** 4 lugares, ou 5 para quem tem Força 4 ou mais.
- **Comida:** uma por pessoa, a cada amanhecer. Sem ela, a pessoa fica mais lenta; quatro dias seguidos matam, ou mais para quem tem Resistência.
- **Grupo:** até seis. Quem sair do prédio seguindo você entra no grupo, se houver vaga.
- **Morte na excursão:** a pessoa se perde com tudo o que levava.
- **Material:** o mesmo do reparo monta estacas (3) e cargas (4), e a noite também gasta para consertar.
- **Save:** automático no começo da excursão, da preparação, da noite e do dia. Sair no meio volta ao começo daquela parte; sair na tela de resultado não desfaz nada. Na excursão da campanha, o menu de pausa não abre Save nem Load.

## Telas

Teclado: setas ou WASD, `Enter`, `Esc`. Mouse: clique na célula do quadro, ou nas setas `<` e `>` de uma linha. Controle: direcional ou analógico, A e B. `Esc` ou Start pausa.

## Para mexer nos números

`FCycleNumbers`, em `Source/Nevergone/Public/Cycle/CycleRules.h`, guarda os valores de fábrica; `Content/Cycle/DA_Cycle` é o que o jogo lê. Rodar `Scripts/cycle/build_assets.py` recria o `DA_Cycle` e a tabela de saque `LT_Cycle`, e apaga mudanças feitas à mão.

Para conferir depois de mexer: `bash Scripts/cycle-check.sh`, que joga cinco campanhas sozinho.
