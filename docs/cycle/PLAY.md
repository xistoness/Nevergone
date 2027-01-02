# Como jogar um dia completo

Dois cliques em `jogar-dia.bat`, na raiz do projeto. Abre em janela, sem o editor, no menu principal: Continuar, Nova campanha, Campanhas, Configurações e Sair. `jogar-noite.bat` continua abrindo só a noite.

**Objetivo:** manter o grupo vivo pelo maior número de dias. Quando todos morrem, a campanha acaba e o save é apagado.

## O dia

1. **Manhã.** Você acorda no abrigo. Vá ao quadro de tarefas, na parede sul, e aperte `E` (X no controle). Cada pessoa recebe uma tarefa; quem fica sem nenhuma descansa. `F` (Y) dá ou tira um safeguard: o escudo ao lado do nome mostra quem tem.
2. **Mapa.** A coluna Go out abre o mapa da cidade. Ponha cada pessoa num lugar, uma por lugar, e marque com Control quem você joga (começa sendo a primeira que você manda; aperte de novo para não jogar ninguém). O marca-texto diz o que é provável achar; as cabeças, de uma a três, quantos zumbis há. Um lugar de onde alguém voltou fica riscado e não pode ser escolhido de novo; depois do sexto, todos voltam na manhã seguinte. O nome riscado num lugar é de quem morreu lá: esse lugar continua aberto.
3. **Excursão.** Quem você controla leva a mochila montada no quadro. Cada lugar da cidade tem o prédio dele, sorteado para aquela campanha: o mesmo se você voltar por alguém, outro na campanha seguinte. O recurso principal fica longe da entrada, e pegá-lo às vezes muda o caminho da volta. Os outros saem sozinhos, e você só sabe deles na volta. Se você não joga ninguém, o resultado vem direto. A saída é a porta por onde entra a luz do dia, com a placa EXIT (nas casas, só a luz); ela pergunta antes de encerrar. O que estiver na mochila vai para o depósito, menos garrafas, tijolos e iscas, que ficam lá.
4. **Preparação.** De volta ao abrigo, o resumo diz o que o dia rendeu. A pé, monte armadilhas e cargas no pátio (`E`) e escolha arma e posto de cada pessoa: falando com ela, ou pelo nome no quadro, que é onde está quem você controla. O quadro começa a noite.
5. **Noite.** Os controles são os da noite (`docs/night/PLAY.md`). O número do dia é a dificuldade.
6. **Amanhecer.** O resumo diz quem morreu, quem foi mordido, o que foi gasto e o que resta. Começa outro dia.

## Tarefas do quadro

| Tarefa | Faz | Atributo |
|---|---|---|
| Go out | Manda a pessoa a um lugar da cidade. Pode ir ninguém ou todos | Todos os quatro, abaixo |
| Repair | Conserta barricadas com material, as dos postos primeiro | Força |
| Vehicle | Trancada | |
| Treat | Um remédio dá mais um dia ou mais a um infectado | Inteligência |
| Research | Enche os frascos da bancada. Ainda não muda nada no jogo | Inteligência |

## O que saber

- **Infecção:** o prazo é sorteado na mordida, entre 2 e 4 dias, mais um a cada 3 pontos de Resistência, e nenhuma tela o mostra. Cada remédio adia um dia. A pessoa anda e recarrega um pouco pior, sempre igual. Numa noite, sem aviso antes, ela cambaleia e em 5 segundos ataca; o controle passa na hora para outro. Outra mordida só aumenta a chance de morrer na captura.
- **Resistência:** adia a infecção, dá fôlego (100 mais 5 por ponto, de dia e à noite) e um dia a mais sem comida a cada 3 pontos.
- **Mochila:** 4 lugares, ou 5 para quem tem Força 4 ou mais.
- **Comida:** uma por pessoa, a cada amanhecer. Sem ela, a pessoa fica mais lenta; quatro dias seguidos matam, ou mais para quem tem Resistência.
- **Atributos lá fora, jogando:** Destreza deixa os passos mais silenciosos e faz o zumbi demorar mais para ter certeza de que viu alguém. Inteligência acha mais nos caixotes, remédio e raros principalmente. Perícia faz o item de golpe durar mais, mexe nas portas com menos barulho e abre caixotes trancados. Força diminui a chance de morrer numa captura, e Resistência dá fôlego.
- **Caixotes trancados:** dois por lugar, com cintas de metal e cadeado. Uma cinta pede Perícia 3; duas, Perícia 4. Sem ela, a tampa só chacoalha, e a tela diz quanto falta. Do grupo inicial, só Elias (4) abre os dois; Marcus e Nolan (2), nenhum. O melhor do lugar está neles.
- **Quem sai sozinho:** traz boa parte do que consegue abrir, ou volta mordido, ou não volta. Destreza diminui o risco, Força e Inteligência aumentam o que volta, e Perícia alcança a parte trancada. Um safeguard, dado no quadro, quebra no lugar de uma mordida ou morte. Não leva mochila, não resgata ninguém, e quem não volta perde tudo. O sorteio é feito e salvo na saída.
- **Grupo:** até seis. Quem sair do prédio seguindo você entra no grupo, se houver vaga.
- **Morte na excursão:** o corpo fica onde caiu, com tudo o que levava, menos garrafas, tijolos e iscas. Voltando lá, o prédio está como ficou, e o corpo se vasculha como um caixote. Quem é mandado sozinho pode não achar.
- **Barulho:** correr se ouve a uns 13 m, andar a 8, agachado nada. Mover-se em cobertura não faz barulho; chegar nela correndo faz. Latas, vasos e baldes ficam no caminho, e derrubar um chama zumbis dos cômodos vizinhos: desvie, ou passe agachado, que nada cai.
- **Vista:** o zumbi que vê você primeiro para e encara. Leva uns dois segundos para ter certeza, mais se você está longe ou agachado: saia da vista antes disso.
- **Quem procurar:** quem pode entrar no grupo está escondido, nunca na primeira sala. Barricada e janelas tapadas querem dizer que alguém se fechou ali; se a porta estiver trancada, a chave está noutra sala do prédio. Chegue perto com calma e a pessoa vem falar com você.
- **Quem segue você:** ande contra a pessoa e ela abre passagem, até num vão de porta.
- **Pistola:** todos saem com uma, fora da mochila, com munição infinita. `Q` (Y no controle) saca e guarda. Sacada, valem as teclas da noite: botão esquerdo (RT) atira, direito (LT) mira, `R` (B) recarrega; vazia, recarrega sozinha. Com ela sacada, o arremesso pelo teclado (`R`) pede guardá-la antes; no controle, LB continua arremessando.
- **Pistola e cobertura:** escondido, ela não atira. Segurar a mira espia, e dali sai o tiro; atirar deixa você à vista até voltar para trás da cobertura. Por uma fresta só se olha.
- **O preço do tiro:** todos os zumbis do prédio ouvem e vão ver onde foi. Da rua entram mais, pelas janelas: um pelo primeiro tiro, dois pelo segundo, três e quatro pelos seguintes, tenha acertado ou não. Do quinto em diante eles não param de chegar; um uivo lá fora avisa. Vêm para o lugar do tiro, não para você: atire e saia dali.
- **Ferramentas:** cada prédio tem garrafas, tijolos e iscas em cima de caixas, da entrada ao fundo. A isca chama a 14 m. Os dois aparelhos (rádio ou gerador) ficam onde há por onde sair: ligue, esconda-se e dê a volta.
- **Corpos no chão:** há vários em cada prédio, e às vezes um deles não está morto. Olhe as costas e ouça: ele respira.
- **O que dá para usar:** o que se pega, liga ou vasculha ganha um contorno claro quando você chega perto.
- **Material:** o mesmo do reparo monta estacas (3) e cargas (4), e a noite também gasta para consertar.
- **Save:** automático no começo da excursão, da preparação, da noite e do dia. Sair no meio volta ao começo daquela parte; sair na tela de resultado não desfaz nada. Na excursão da campanha, o menu de pausa não abre Save nem Load.

## Telas

Teclado: setas ou WASD, `Enter`, `Esc`. `Q` e `F` são os dois botões extras que aparecem no rodapé. Mouse: clique na célula do quadro, no lugar ou na fita do mapa, ou nas setas `<` e `>` de uma linha. Controle: direcional ou analógico, A e B, X e Y. `Esc` ou Start pausa.

## Um prédio só, sem campanha

`jogar-predio.bat` pergunta o prédio, a semente (Enter sorteia uma, e ela aparece na janela), quantos zumbis, e se quer forçar a mudança da volta ou o zumbi deitado, ou começar com a horda já a caminho. A pistola vai sempre junto. Abre direto na excursão, com atributos médios. A mesma semente levanta sempre o mesmo prédio.

## Para mexer nos números

`FCycleNumbers`, em `Source/Nevergone/Public/Cycle/CycleRules.h`, guarda os valores de fábrica; `Content/Cycle/DA_Cycle` é o que o jogo lê. Rodar `Scripts/cycle/build_assets.py` recria o `DA_Cycle` e a tabela de saque `LT_Cycle`, e apaga mudanças feitas à mão.

Para conferir depois de mexer: `bash Scripts/cycle-check.sh`, que joga cinco campanhas sozinho.
