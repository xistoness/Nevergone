# Escolhas da excursão e do ciclo

O que o Cristopher poderia querer diferente. As mais novas em cima. As da noite ficam em `docs/night/DECISIONS.md`.

| Escolha | Por quê | Onde mudar |
|---|---|---|
| O zumbi tem certeza em 1,9 s o que anda e 2,7 s o parado (eram 2,5 e 3,5), e até 1,6 vez isso no limite da visão (era o dobro). Agachado continua uma vez e meia | Terceiro teste do Cristopher: dava para entrar na vista e correr para longe. É um corte de um quarto, não a volta ao que era | `ZOMBIES`, em `building_data.py` |
| Andar alcança 8 m e correr, 13,5 m (eram 5,4 e 9). Agachado continua mudo | Com o agachado sem som, andar e correr precisam custar mais. Os passos que você ouve subiram junto | `WalkLoudness` e `RunLoudness`, em `AnimNotify_Footstep.cpp` |
| Rádio e gerador só ficam em passagem ou em sala de duas portas afastadas (4,5 m ou mais), nunca na sala de entrada, com um lugar para se esconder perto e um caminho que não passa por eles | Em sala fechada, ligar um era chamar os zumbis para cima de si. Prédio em que isso não dá certo é sorteado de novo | `HasTwoDoors`, `HasWaysFrom` e `Check`, em `BuildingPlanner.cpp` |
| A isca chama a 14 m (eram 6) | Era preciso jogar em cima do zumbi | `BAIT_RADIUS`, em `building_data.py` |
| Cada prédio tem de 5 a 9 zumbis mortos no chão, metade na pose do que se levanta e todos com o mesmo sangue. Só respirar entrega qual é | O único corpo do prédio era sempre o que se levantava | `DEAD`, em `building_data.py`; `ABuildingDead` |
| Cinco garrafas, quatro tijolos e três iscas por prédio, espalhados da entrada ao fundo; nada garantido na primeira sala. De 9 a 13 caixotes, e um pouco de material e comida a mais neles, fora da conta do lugar: quem sai sozinho não traz esse extra | Pedido no terceiro teste | `LOOSE` e `containers`, em `building_data.py`; `LT_Cycle` |
| Todo conjunto de móveis tem frente: carteira olha para a lousa, monitor para a cadeira, caixa para o freguês. O que tem frente precisa de espaço livre diante dela | Carteiras contra a parede e o monitor da recepção virado para o balcão | `view` e `faces`, em `building_data.py`; `HasView`, em `BuildingPlanner.cpp` |
| Cobertura de meia altura no meio das salas: fila de arquivos, balcão, mureta, mesa tombada, pilha de caixas ou caixotes, sofás. Sempre dá para dar a volta nela. Em média, oito salas em dez têm alguma | A cobertura só existia junto às paredes, fora do caminho dos zumbis | Conjuntos com `middle`, em `building_data.py`; `HasWayRound` |
| De 8 a 16 objetos derrubáveis por prédio, no caminho entre uma porta e outra, onde é mais estreito; o tombo se ouve a 27 m em aberto, e à metade disso a cada parede ou porta fechada. Nunca fecham a passagem, e agachado nada cai. Quem segue o jogador só derruba correndo | Encostados na parede, ninguém esbarrava | `KNOCK_ODDS` e `KNOCK_LOUDNESS`, em `building_data.py`; `PutKnocks` |
| O que se pega, liga ou vasculha ganha um contorno claro a menos de 4,8 m, mais forte de perto, e o que está na mira brilha mais. Não aparece através de parede, e some do caixote esvaziado e do aparelho ligado | "Está difícil de ler o que é interactível" | `ShineFar` e `ShineFull`, em `InteractableComponent.cpp`; `M_KitGlow`, em `build_data.py` |
| Toda sala e todo corredor têm pelo menos 6 m nos dois sentidos, com menos móveis | Segundo teste do Cristopher: ainda era apertado. Ele alcança a 100 cm do centro, então 4,5 m deixavam pouca folga. Substitui os 450 de antes, e os 300 e 150 do Briefing | `cols`, `rows` e zonas, em `building_data.py`; `Narrowest`, em `BuildingPlanner.cpp`; `Lane`, em `UBuildingConfig` |
| Quem entra chega numa sala vazia: nenhum zumbi nela, nenhuma ronda passa por ela, e nenhum vê a entrada a menos de 15 m. Delegacia, mercado e oficina ganharam uma antessala | Na delegacia se aparecia ao lado de um zumbi, e não havia o que fazer | Zona `H`, em `building_data.py`; `IsFarFromStart` e `Check`, em `BuildingPlanner.cpp` |
| Os zumbis dos prédios não farejam mais a pessoa, só a isca | Farejavam a 3 m através da parede e perseguiam na hora, sem aviso: parecia que ouviam quem estava agachado ou em cobertura | `ZOMBIES`, em `building_data.py` |
| Nos caixotes, garrafa 25%, tijolo 12% e isca 20% | Eram 10%, 5% e 8% | `LT_Cycle`, em `Scripts/cycle/build_assets.py` |
| O número de zumbis pedido no `jogar-predio.bat` vale como está, até zero; com zero, nenhum entra depois nem se levanta. Na campanha vale o mínimo de cada prédio | Antes o mínimo do prédio vencia o pedido | `bExact`, em `FBuildingOrder` |
| Os testes que pedem uma peça que nenhum prédio garante (porta trancada, fila de caçambas, alguém a resgatar) usam um pátio pequeno, o `L_KitTest` | O Briefing permite um mapa pequeno com o kit | `Scripts/building/build_test_map.py` |
| Nada desaba sobre um corpo ou um objeto no chão, e um corpo sem lugar certo nunca cai sobre o zumbi deitado | O que a pessoa levava ficaria debaixo do entulho | `UBuildingReturnSubsystem::IsClear`; `UCyclePlaceSubsystem::PutBodies` |
| No abrigo, macas no lugar das camas de ferro e lixeiras de metal no lugar dos tambores azuis; fora dele, carretéis | Não temos cama militar nem tambor que não seja o da carga explosiva, e tambor quer dizer que explode | `Scripts/night/build_map.py` |
| Quem morre leva a espingarda junto: sai da conta do abrigo e só volta se alguém achar o corpo | O Briefing diz que o corpo guarda tudo, inclusive a arma. Perder alguém armado pesa na noite seguinte | `ComeBack` e `PutAway`, em `CycleRules.cpp` |
| O mapa da cidade mostra, riscado, o nome de quem ficou em cada lugar | O grupo sabe para onde a pessoa foi; sem isso, só a memória do jogador diria aonde voltar | `FCycleSpot::Lost` |
| Mandar alguém sozinho atrás de um corpo: 75% de achar com Inteligência média e nenhum zumbi, 12 pontos por ponto de Inteligência, 4 a menos por zumbi, entre 5% e 95% | Provisório, como as outras chances de quem vai sozinho | `BodyOdds` e vizinhos, em `FCycleNumbers` |
| Quem busca um corpo traz tudo o que estava nele, mesmo acima do que consegue carregar | Um corpo achado pela metade se perderia sem o jogador poder escolher | `EndOutings`, em `CycleRules.cpp` |
| A volta dos lugares não espera pelo lugar que guarda um corpo: os outros renascem e aquele continua | Se esperasse, um corpo abandonado travaria a cidade | `RenewCity`, em `CycleRules.cpp` |
| Zumbi que estava a menos de 10 m da entrada, ou na sala dela, quando a pessoa morreu volta para o posto dele | Quem chega não pode ser pego ao aparecer | `ZombieFromStart`, em `BuildingLeft.cpp` |
| Quem se tentava resgatar e morreu ali vira só mancha no chão | Os modelos de corpo do Cristopher ainda não chegaram, e o corpo que se vasculha é só o de gente do grupo | `FBuildingLeft::Read` |
| A volta muda uns 2 s depois de tirar algo do recurso principal, e espera a hora boa: longe (7 m) e fora da vista. Quem corre direto para a saída pode escapar dela | Nada pode acontecer em cima de alguém; esperar é melhor que forçar | `Surprises`, em `building_data.py` |
| O desabamento é o único que pode ser visto acontecendo, e não faz barulho para os zumbis | É o mais assustador dos três; chamar zumbi seria castigo sem escolha | `UBuildingReturnSubsystem::LookForPassage` |
| Passagem que pode cair tem rachaduras no teto, e só existe onde não há porta ao lado. Nas Casas não há nenhuma: lá a volta muda sempre por um zumbi que troca de lugar | O entulho fecharia a folha da porta; as Casas não têm corredor | `PutCollapses`, em `BuildingPlanner.cpp` |
| Zumbi que troca de lugar aparece de costas para quem volta; corredor infestado ganha dois a mais | Dá para vê-lo antes de ser visto | `LookForMove`; `infest`, em `building_data.py` |
| O zumbi deitado levanta em 2,4 s (a queda dele ao contrário) e só respira: costas que sobem e um som que se ouve a 6 m | O sinal é do corpo dele, sem texto. Acorda com alguém em pé a 2,6 m ou com ruído | `lying`, em `building_data.py`; `build_lying.py` |
| Toda planta continua atravessável com todas as portas abertas, contando para que lado cada folha gira vindo da entrada | Porta aberta é parede: sem isso, um móvel e uma folha fechavam o único caminho | `BuildingPlanner::Check` e `BlockLeaves` |
| O corredor de serviço da farmácia tem estantes e caixas esparsas | Vazio, parecia inacabado | `Service`, em `building_data.py` |
| Casas com mais janelas e menos tábuas que os outros prédios | Cômodos pequenos ficavam escuros demais; a penumbra é só visual | `Homes`, em `building_data.py` |
| Lanterna do prédio mais fraca e uniforme, sempre acesa como antes | Na força do Blueprint, ela pintava de branco qualquer zumbi à frente | `Torch`, no `DA_Building` (`Scripts/building/build_data.py`) |
| Nenhuma música dentro do prédio: vento, água nos cômodos molhados e um rangido a cada 15 a 40 s, sempre a 5 m ou mais | A página das versões pede ambiente sem música constante; o rangido vem do alto, para não se confundir com passo | `UBuildingSubsystem::PutAir` e `Creak`; `AExcursionGameMode::BeginPlay` |
| Entre as gôndolas do mercado continua estreito (uns 170) | Há sempre outra fileira ao lado, e é o esconderijo do Galpão | `Gondolas`, em `building_data.py` |
| Contêiner que se pode vasculhar está fechado; o móvel igual a ele que não se pode está aberto e vazio | Diz sem texto onde vale a pena ir | `emptied`, em `building_data.py` |
| O recurso principal fica no caixote sem tranca mais longe da entrada, com zumbi no caminho, e guarda metade do que o lugar tem de mais conhecido | O Briefing pede só que obrigue a passar por zumbi; trancado, quem tem pouca Perícia não teria o que buscar | `MainPart`, em `CyclePlaceSubsystem.cpp` |
| Oficina é uma sexta versão, com a planta do Galpão e tema próprio | Mercado e oficina no mesmo galpão pareceriam o mesmo lugar | `Workshop`, em `building_data.py` |
| Buraco em parede serve só para quem agacha | É um atalho do jogador; o zumbi dá a volta | `Wall_Broken` |
| Num salão aberto, um zumbi pode ser visto da entrada, se estiver a 15 m ou mais | No Galpão não há parede que o esconda | `BuildingPlanner::Check` |
| Objeto derrubável nunca fecha um caminho, e os zumbis passam em volta dele | Ele barra o corpo até cair, e um zumbi parado contra um vaso parece defeito | `BlockForKnock`, em `BuildingPlanner.cpp` |
| Dentro do prédio, a penumbra vem do próprio céu, sem lâmpada nenhuma; nada fica preto | De dia e sem energia, não há lâmpada acesa. Nenhuma luz com sombra a mais por cômodo | `Air`, em `Scripts/building/build_data.py` |
| Todo prédio tem alguém a resgatar, numa sala sem zumbi | O Briefing põe o sobrevivente entre os pontos da planta, sem dizer com que frequência | `PutMarks`, em `BuildingPlanner.cpp` |
| Lá fora se acha o nosso martelo no lugar do safeguard de terceiros, e garrafa e tijolo no lugar do cantil (15%) | Só assets nossos | `LT_Cycle`, em `Scripts/cycle/build_assets.py` |
| Os pontos de atributo contam a partir da média (2 no quadro, 4 lá fora); abaixo dela, a pessoa é um pouco pior | Assim a média joga exatamente como antes, e a excursão aberta direto também | `CycleRules::GetAptitude` |
| Atributo 5 fica longe dos tetos: passos 24% mais silenciosos e zumbi 24% mais lento para confirmar (teto 40%), porta 30% (teto 50%), 30% mais itens, 2 golpes a mais | A escala dobrada não corta ninguém cedo; os tetos só valeriam com atributo acima de 7 | `StepPerDexterity` e vizinhos, em `FCycleNumbers` |
| Destreza também baixa o volume do passo que você ouve, e encurta o alcance do barulho | O jogador percebe pelo ouvido que aquela pessoa é leve | `UExcursionNoiseSubsystem::EmitNoise`, `LoudnessScale` |
| Bater a folha em alguém no vão faz o mesmo barulho para qualquer Perícia | É um acidente, não um jeito de mexer na porta | `ADoor::StartJolt` |
| Inteligência conta em dobro para remédio, safeguard e os achados extras dos caixotes | Era o "peso maior para remédio e raros" | `FindRare`, em `FCycleNumbers` |
| Os níveis dos caixotes são Perícia 3 (uma cinta de metal) e 4 (duas). Do grupo inicial, só Elias (4) abre os dois; Marcus e Nolan (2) não abrem nenhum | "Metade do grupo" não existe com 2, 2 e 4 sem mexer no elenco: um em três é o mais perto. Nível 2 abriria para todos | `Crates`, em `FCycleNumbers` |
| O caixote trancado tira do bolo do lugar: quem não abre deixa lá 41% dos recursos | O total de um lugar continua o mesmo; o melhor fica atrás da cinta | `Share`, em `FCycleCrate` |
| Forçar a tampa faz som, mas nenhum zumbi escuta | O Briefing pede som e movimento, não um castigo por tentar | `AContainerActor::TryLock` |
| Um caixote aberto por quem sabe fica aberto | O cadeado foi aberto, não quebrado, e ninguém o fecha de novo | `AContainerActor::TryLock` |
| Lugar visitado sai das opções na hora em que a pessoa volta, mesmo mordida; os seis voltam juntos na manhã seguinte ao último | "Só gasta se alguém volta" | `CycleRules`, `ComeBack`; a volta é só a função `RenewCity` e a chamada dela em `ApplyNight` |
| Quem sai sozinho traz de 60% a 95% do que consegue abrir (antes, 40% a 70% do lugar todo) | Com os caixotes trancados contando, os números antigos deixariam a pessoa média com quase nada | `YieldLeast` e `YieldMost` |
| O safeguard de quem sai sozinho é dado no quadro, com `F` (Y no controle), e aparece como um escudo ao lado do nome | Não havia como dar um a quem o jogador não controla | `UCycleMenu::Press` |
| Com safeguard, quem sai sozinho nunca volta mordido nem morre naquele dia: ele quebra no lugar | A excursão automática sorteia um encontro só | `CycleRules::GoAlone` |
| O robô ganhou um plano `Good`: campanha bem jogada, com as noites de verdade. Ele é capturado em 15% das excursões jogadas, resgata alguém em metade delas e manda até dois sozinhos, sempre com safeguard | Serve para medir o que se tem na véspera de uma noite; as duas porcentagens são suposições | `UCycleBotSubsystem`, `AssignWell` e `Imagine` |
| Escopeta não vai na excursão automática | Continua sendo da noite, como na jogada | |
| A tela de resultado lá fora não diz se há vaga para o resgatado; o abrigo diz | Depende de quem mais voltou, e a tela entregaria uma morte antes da hora | `CycleExcursionLink::Describe` |
| O primeiro que você manda para fora já fica como o controlado; mandar só gente sozinha pede tirar a marca | É o caso comum, e assim o quadro de antes continua com um passo só | `CycleRules::Send` |
| Quem volta sozinho mordido traz o que achou; quem morre não traz nada | A mordida já é o preço | `CycleRules::GoAlone` |
| Quem morre lá fora leva junto o safeguard que vestia | O Briefing: o que a pessoa levava se perde | `CycleRules`, `ComeBack` |
| As cabeças do mapa saem da quantidade de zumbis (uma a cada 3), não da dificuldade | O desenho diz a mesma coisa que a pessoa vai encontrar jogando | `ZombiesPerHead`, em `FCycleNumbers` |
| Safeguard, garrafa, tijolo e isca podem aparecer nos caixotes de qualquer lugar (10%, 25%, 12% e 20%; mais nos trancados e com Inteligência), só jogando | É mais um motivo para ir você mesmo | `LT_Cycle` |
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
| Seguidor: pode se esconder no mesmo balcão que você, a 90 cm ou mais | Num corredor com um balcão só, o contrário o deixaria em pé ao seu lado | `AExcursionSurvivorNPC::IsPlaceTaken` |
| Seguidor: se não achar cover perto, agacha e tenta de novo a cada segundo, enquanto você estiver a até 6 m | Sem repetir, ele ficaria exposto depois que um lugar vagasse | `AExcursionSurvivorController`, `HideRetrySeconds` e `HideMaxLeaderDistance` |
| Resgatado: na segunda vez em diante chega com outro nome e outros atributos | Todo prédio usa os mesmos moldes de pessoa; sem isso, a mesma pessoa entraria duas vezes | `CycleRules::MakeRescued` |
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
