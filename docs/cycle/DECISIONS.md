# Escolhas da excursão e do ciclo

O que o Cristopher poderia querer diferente. As mais novas em cima. As da noite ficam em `docs/night/DECISIONS.md`.

| Escolha | Por quê | Onde mudar |
|---|---|---|
| Quem anda sozinho (zumbi, seguidor) passa raspando pelos caixotes em vez de bater neles; só o jogador é barrado | A malha de navegação do `Level_01` é fixa e não conhece os caixotes: sem isso, eles travariam ali | `UCyclePlaceSubsystem::Try` |
| A tela de resultado lá fora não diz se há vaga para o resgatado; o abrigo diz | Depende de quem mais voltou, e a tela entregaria uma morte antes da hora | `CycleExcursionLink::Describe` |
| O primeiro que você manda para fora já fica como o controlado; mandar só gente sozinha pede tirar a marca | É o caso comum, e assim o quadro de antes continua com um passo só | `CycleRules::Send` |
| Quem volta sozinho mordido traz o que achou; quem morre não traz nada | A mordida já é o preço | `CycleRules::GoAlone` |
| Quem sai sozinho não usa o safeguard; se morrer, ele volta ao depósito | A excursão automática não gasta itens | `CycleRules`, `EndOutings` |
| As cabeças do mapa saem da quantidade de zumbis (uma a cada 3), não da dificuldade | O desenho diz a mesma coisa que a pessoa vai encontrar jogando | `ZombiesPerHead`, em `FCycleNumbers` |
| Em todo lugar o prédio tem 6 caixotes, encostados em paredes sorteadas por lugar e dia, e juntos têm tudo o que o lugar tem | O `Level_01` não tem mais nenhum contêiner, e ele não muda nesta missão | `Containers`, em `FCycleNumbers`; `UCyclePlaceSubsystem` |
| Safeguard, cantil e isca podem aparecer nos caixotes de qualquer lugar (10%, 15% e 8%), só jogando | É mais um motivo para ir você mesmo | `LT_Cycle` |
| Os recursos de um lugar voltam inteiros no dia seguinte | O esgotamento da cidade ficou fora do escopo | `FCyclePlace::Holds` |
| Trocar quem sai por alguém mais fraco devolve ao depósito o que não cabe | A mochila é de quem sai | `CycleRules::SetTask` |
| O remédio trata quem foi mordido há mais tempo, não quem está mais perto do fim | A escolha denunciaria o prazo | `CycleRules`, tarefa Heal |
| Inteligência alta ainda rende um pouco mais que um dia por remédio (0,25 por ponto acima de 2) | Já era assim, e nenhuma tela mostra | `FCycleNumbers` |
| A perda por infecção é sempre a mesma: 15% de velocidade e 20% de recarga | Uma perda crescente diria quanto falta | `InfectionMoveLoss` e `InfectionReloadLoss` |
| Quem está se transformando quando a noite acaba conta como perdido, e a noite não acaba em vitória com alguém no meio disso | Sem isso, a pessoa amanheceria viva | `ANightGameMode::CheckEnd` e `CycleNightLink::ReadResult` |
| Já ter saído infectado conta como uma mordida anterior na chance de morte da captura (+25 pontos) | É a regra da segunda mordida, no único lugar que sobrou para ela | `UExcursionEncounterSubsystem::ComputeDeathChance` |
| O safeguard de quem vai sair passa do corpo para a mochila e ocupa um espaço dela; se voltar inteiro, volta vestido | Lá fora ele é um item da mochila, e assim ninguém precisa vestir de novo todo dia | `CycleRules::SetTask` e `ApplyExcursion` |
| O safeguard inteiro de quem morre à noite volta ao depósito | Os cartuchos da escopeta já voltavam | `CycleRules::ApplyNight` |
| O resultado da excursão e o da noite são salvos quando a parte acaba, não quando a tela é confirmada | Fechar o jogo na tela de resultado desfaria uma morte | `CycleExcursionLink::Finish` e `ACycleNightGameMode::HandBack` |
| Na excursão da campanha, a pausa não abre Save nem Load | São os slots do jogo antigo; carregar um deles misturaria os dois | `UPauseMenuWidget::IsPanelOpen` |
| Na excursão, só a Força muda alguma coisa | A excursão de hoje só lê a Força. Os outros três já chegam ao corpo, sem uso | `CycleExcursionLink::ApplySurvivor` |
| Seguidor: pode se esconder no mesmo balcão que você, a 90 cm ou mais | Num corredor com um balcão só, o contrário o deixaria em pé ao seu lado | `AExcursionSurvivorNPC::IsPlaceTaken` |
| Seguidor: se não achar cover perto, agacha e tenta de novo a cada segundo, enquanto você estiver a até 6 m | Sem repetir, ele ficaria exposto depois que um lugar vagasse | `AExcursionSurvivorController`, `HideRetrySeconds` e `HideMaxLeaderDistance` |
| Resgatado: na segunda vez em diante chega com outro nome e outros atributos | O `Level_01` tem as mesmas pessoas todo dia; sem isso, a mesma pessoa entraria duas vezes | `CycleRules::MakeRescued` |
| Atributo do ciclo vale o dobro na excursão (Força 2 vira 4) | A excursão conta 2% por ponto; sem escala, a Força quase não se sentiria | `ExcursionAttributeScale`, em `FCycleNumbers` |
| Chaves e itens de porta ficam no prédio | Só abrem portas de lá, e encheriam o depósito | `CycleExcursionLink::ReadResult` |
| Só vão na mochila coisas úteis lá fora: safeguard, distrações, isca. Cabem 4, ou 5 com Força 4 ou mais | Remédio, comida, cartucho e material são do abrigo | `CycleRules::CanPack`, `BackpackLimit` e `BackpackStrength` |
| Quem voltou não faz tarefa no mesmo dia; quem foi resgatado também não | Sair é a tarefa do dia | `CycleRules::ApplyExcursion` |
| Desmontar uma defesa sem uso devolve o material; usada, não | Permite mudar de ideia sem virar estoque | `CycleRules::Unmount` |
| A bancada enche os frascos com 40 pontos de pesquisa, sem efeito | A tela diz que não muda nada ainda | `ResearchGoal` |
| Nas telas, os textos estão em inglês, como os da noite | O resto do jogo é escrito em inglês e traduzido depois | `UCycleMenu` |
| O controle da pessoa certa: na noite você começa com o primeiro do grupo; na excursão, com quem saiu | É a ordem do quadro | `CycleNightLink::MakeSetup` |
| Golpe: gatilho direito no controle, `F` no teclado | O clique do analógico direito, sugerido, já é o agachar. O gatilho direito estava livre e é o de atirar na noite | `Scripts/cycle/build_assets.py`, no `IMC_Strike` |
| Golpe: acerta o zumbi mais próximo à frente do corpo **ou** da câmera | Só pelo corpo, quem corre de costas para o zumbi não consegue golpear para onde olha | `UExcursionStrikeComponent::Reach` e o ângulo ao lado |
| Golpe: exige os 25 de fôlego inteiros | Golpe que sai sem fôlego tira o peso da decisão | `StrikeRules::GetRefusal` |
| Golpe: 0,6 s até o próximo | Sem espera, três golpes saem em um segundo | `UExcursionStrikeComponent`, `RecoverySeconds` |
| Golpe: empurra até 90 cm; num vão de porta não empurra, só atordoa | O zumbi empurrado para dentro do vão fica preso na folha | `UExcursionStrikeComponent`, `PushDistance` |
| Item gasto: o mais gasto sai primeiro, também ao passar para um baú | O jogador nunca precisa escolher unidade, e não sobram dois meio gastos | `ItemWearRules` |
