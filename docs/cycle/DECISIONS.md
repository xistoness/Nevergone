# Escolhas da excursão e do ciclo

O que o Cristopher poderia querer diferente. As mais novas em cima. As da noite ficam em `docs/night/DECISIONS.md`.

| Escolha | Por quê | Onde mudar |
|---|---|---|
| O safeguard de quem vai sair passa do corpo para a mochila e ocupa um espaço dela; se voltar inteiro, volta vestido | Lá fora ele é um item da mochila, e assim ninguém precisa vestir de novo todo dia | `CycleRules::SetTask` e `ApplyExcursion` |
| O safeguard inteiro de quem morre à noite volta ao depósito | Os cartuchos da escopeta já voltavam | `CycleRules::ApplyNight` |
| Quem leva a segunda mordida na excursão não volta, e os resgatados que vinham junto se perdem | É a regra da morte lá fora: nada volta. A tela de resultado já diz isso | `CycleExcursionLink::Describe` e `CycleRules::ApplyExcursion` |
| O resultado da excursão e o da noite são salvos quando a parte acaba, não quando a tela é confirmada | Fechar o jogo na tela de resultado desfaria uma morte | `CycleExcursionLink::Finish` e `ACycleNightGameMode::HandBack` |
| Na excursão da campanha, a pausa não abre Save nem Load | São os slots do jogo antigo; carregar um deles misturaria os dois | `UPauseMenuWidget::IsPanelOpen` |
| Na excursão, só a Força muda alguma coisa | A excursão de hoje só lê a Força. Os outros três já chegam ao corpo, sem uso | `CycleExcursionLink::ApplySurvivor` |
| Seguidor: pode se esconder no mesmo balcão que você, a 90 cm ou mais | Num corredor com um balcão só, o contrário o deixaria em pé ao seu lado | `AExcursionSurvivorNPC::IsPlaceTaken` |
| Seguidor: se não achar cover perto, agacha e tenta de novo a cada segundo, enquanto você estiver a até 6 m | Sem repetir, ele ficaria exposto depois que um lugar vagasse | `AExcursionSurvivorController`, `HideRetrySeconds` e `HideMaxLeaderDistance` |
| Resgatado: na segunda vez em diante chega com outro nome e outros atributos | O `Level_01` tem as mesmas pessoas todo dia; sem isso, a mesma pessoa entraria duas vezes | `CycleRules::MakeRescued` |
| Atributo do ciclo vale o dobro na excursão (Força 2 vira 4) | A excursão conta 2% por ponto; sem escala, a Força quase não se sentiria | `ExcursionAttributeScale`, em `FCycleNumbers` |
| Infectado mordido de novo na excursão morre no caminho de volta | A mordida não interrompe a excursão, e a regra diz que a segunda mata | `CycleRules::ApplyExcursion` |
| Chaves e itens de porta ficam no prédio | Só abrem portas de lá, e encheriam o depósito | `CycleExcursionLink::ReadResult` |
| Só vão na mochila coisas úteis lá fora: safeguard, distrações, isca. Limite de 4 | Remédio, comida, cartucho e material são do abrigo | `CycleRules::CanPack` e `BackpackLimit` |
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
