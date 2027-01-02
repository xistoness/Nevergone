# Escolhas feitas sem o Cristopher

Só o que ele poderia querer diferente: regra de jogo, número que muda a sensação, corte, critério de prova alterado. Detalhe de código não entra.

Uma linha por escolha, a mais nova em cima. "Config" é `Content/Night/Data/DA_Night`; os valores de fábrica ficam em `NightConfig.h/.cpp`.

| Escolha | Por quê | Onde mudar |
|---|---|---|
| A mochila da excursão aguenta 10 + 5 por ponto de Força de quem saiu: de 20 a 60 na campanha. Antes era 25 para todos | A Força fica como capacidade da mochila, e só agora é a da pessoa certa | `UInventorySubsystem::GetMaxWeight` |
| O prédio aberto direto (sem campanha) usa atributos médios (4 em cada). A chance de morte na captura muda um pouco só ali | Pedido; na campanha os atributos continuam os da pessoa | `FUnitAttributes`, em `UnitStatsComponent.h` |
| Os quatro slots rápidos e os quatro de equipamento são da mochila, não de uma pessoa, e esvaziam quando uma nova excursão é preparada | Quem sai leva a mochila. O grupo antigo, que era dono deles, saiu | `UInventorySubsystem::ClearLoadout` |
| Equipamento sem trava de classe nem bônus de atributo | Classes e bônus eram do combate por turnos | `UInventorySubsystem::EquipItem` |
| O menu do item na mochila perdeu "Usar" | Só servia às poções; com arremessáveis sempre falhava | `UInventoryContextMenuWidget` |
| A mochila mostra o nome de quem saiu, sem setas de trocar de pessoa, classe nem ouro | Só existe uma pessoa controlada na excursão | `UInventoryWidget`, `WBP_Inventory` |
| Flags de diálogo valem por uma excursão e recomeçam na seguinte | Já era assim: cada excursão apagava o save antigo | `UCycleSubsystem::Travel` |
| Aliado na arma fixa atira em rajadas de 0,6 s a cada 1,3 s, troque ou não de alvo, e para antes de superaquecer (85% do calor) | O ritmo é da arma, não de quem está na mira. Com superaquecimento ela ficava muda por segundos | `NightRules::BurstSeconds`, `BurstEvery`; `NightAlly.cpp`, `AllyHeatLimit` |
| Na arma fixa, o aliado só gasta bala com quem está a menos de 20 m, com um Demolidor, com quem agarra alguém e com o alvo que você mandou focar | 20 m cobrem os dois trechos de tábuas em frente à arma, que ficam a até 19 m. Com 17 m ele deixava os zumbis quebrarem a cerca. Um Saltador mais longe espera chegar perto | Config, `AllyTurretRange` |
| O aliado, com qualquer arma, fica com o alvo até ele morrer ou sair da mira; só troca por um 6 m melhor | Trocar a cada passo zerava o tempo de reação e ele não atirava | Config, `AllyTargetGain` |
| Câmera da arma fixa: 42 cm acima do eixo e 35 cm atrás, com lente de 85°, e 50° ao mirar | O escudo e a caixa de munição ficam no terço de baixo, e o centro livre nos quatro extremos | Config, `TurretLens`, `TurretFov`, `TurretAimFov`, `TurretBlend` |
| Ao mirar, o ombro da câmera recua 6 cm | Aproximar a lente já empurra o corpo para o lado. Com os 24 cm de antes ele saía da tela | Config, `AimShoulder` |
| Junto de uma mureta até uns 25 cm mais alta que a câmera, ela sobe o que falta para passar por cima, e desce devagar depois. Vale na excursão | A mureta puxava a câmera para as costas do personagem | `UExcursionCoverComponent`, `LowWallLift` |
| Encostada numa parede alta do lado do ombro, a câmera vem para trás do personagem, sem perder altura | Ela nunca pode mostrar o outro lado | `UExcursionCoverComponent::UpdateCamera` |
| A arma vazia na mão recarrega sozinha, também ao ser sacada. O aliado continua guardando os 16 cartuchos do jogador | Pedido; a reserva é a regra que já existia | `NightRules::ShouldLoadItself` |
| Noites 1 a 8: 48, 54, 86, 126, 136, 230, 198 e 198 zumbis; depois, mais 6 por noite, 3% mais juntos. Entre dois zumbis, no começo da noite: 3,4, 3,4, 3,2, 3,2, 3,6, 2,62, 3,0 e 3,0 s; no pior momento: 2,4, 2,3, 1,9, 1,85, 2,8, 1,6, 2,08 e 2,08 s | A duração vem do intervalo. Da 6 em diante a noite fica perto de 9 min | Config, `Growth`: `Zombies`, `Intervals`, `WorstIntervals`, `IntervalANight` |
| A noite 7 tem menos zumbis que a 6, e chegando mais devagar | O grupo chega à 7 com menos cartuchos e os postos quase no chão. Na mesma pressão da 6, o robô não venceria | Os mesmos |
| A noite 8 fica sem vitória do robô (0 em 10) com o que a campanha tem na véspera: 24 cartuchos e postos a 5%. Com 45 cartuchos e postos a 28%, ele vence 5 em 10 | Só caberia com 70% da horda, mais leve que a 6. O Briefing manda não criar recurso | `FCycleNumbers::City`, ou os mesmos |
| O preparo "bom" das noites 6, 7 e 8 é a média de campanhas bem jogadas pelo robô na véspera de cada uma | É o que as regras do ciclo dão, não um palpite. Se o ciclo mudar, ele fica velho: medir de novo com `-CycleBot=Good` | Config, `GoodPreps` |
| Depois da primeira brecha, 40% dos Comuns continuam num posto de pé, o que tiver menos zumbis; o resto corre para a brecha. Quem entrar na casa atrás de alguém fica nela. Sorteado para cada um quando nasce | Com menos, os postos sem inimigo continuavam vazios | Config, `InsistShare` |
| Quem insiste no posto ainda larga as tábuas por alguém ao alcance, a menos de 2,5 m do caminho | Ignorar uma pessoa ao lado pareceria defeito | Config, `InsistPreyRange` |
| O Demolidor que ficou fora com a brecha fechada escolhe pelo caminho entre todos os postos de pé, inclusive o que acabou de ser reerguido | É o mais perto dele; proibir esse posto pareceria estranho | `ANightGameMode::FindPostByWay` |
| Posto que cai com o Demolidor ainda a caminho conta como o posto dele: ele entra por ali | Ele já tinha escolhido aquele lado | `ANightZombie::ThinkBrute` |
| Demolidor que já está dentro de casa sem alvo persegue pessoas, em vez de voltar a um posto | Sair para bater na barricada pelo outro lado não faz sentido | `ANightZombie::ThinkBrute` |
| Com um posto escolhido, o Demolidor pode cruzar a casa se esse for o caminho mais curto | A escolha é pelo caminho | `ANightGameMode::FindPostByWay` |
| O golpe do Demolidor não atinge ninguém através de tábuas de pé | Mesma regra do agarrão | `ANightZombie::Strike` |
| O Demolidor também vai atrás de quem está no chão, mas espera se a pessoa estiver sendo agarrada | O golpe seguinte mata; agarrado já tem dono | `ANightGameMode::FindPrey` |
| Ele só desiste das pessoas depois de 2 s sem caminho até ninguém | Uma porta fechando não pode mandá-lo de volta | `ANightZombie::NoWaySeconds` |
| Travado é quem passa 12 s sem chegar 70 cm mais perto do alvo, mesmo andando. Vale para todos os tipos; quem bate numa barricada não conta | Antes só pegava quem ficava parado | Config, `StuckSeconds`; `FNightProgress` |
| O Demolidor atordoado pela carga guarda o posto dele | O posto só muda se cair ou perder o caminho | `ANightZombie::Daze` |
| O Saltador prefere posto com gente, mas pula também o vazio, sem bater nas tábuas | Decisão: ele salta todas as barricadas | `ANightZombie`; `NightRules::PickPost` |
| Metade dos Saltadores da noite 3 em diante vem em dupla, do mesmo lado. Nas mesmas tábuas, o segundo espera 0,54 s para começar o aviso | Dois gritos e duas luzes ao mesmo tempo viram um só | Config, `Growth`: `LeaperPairsFrom`, `LeaperPairShare`; `ANightGameMode::CanWarn` |
| O Saltador fica com as regras de antes: nota gente a até 9 m, e de fora só alcança quem está num posto caído (ou todos, sem nenhum posto de pé) | O Briefing manda não mexer nele; ele entra pulando, não pela brecha | Config, `LeaperChaseRange`; `ANightGameMode::IsExposed` |
| Com zumbi dentro do abrigo, quem conserta tábuas de pé larga o martelo e atira. Quem reergue o posto caído continua | Reerguer é o que fecha a brecha | `UNightAllyComponent::UpdateOrder` |
| O zumbi só troca de pessoa se a outra estiver a menos de 70% do caminho, menos 1 m, e olha isso uma vez por segundo | Sem isso ele vai e volta entre duas pessoas parecidas | `NightRules::ShouldChangePrey`; Config, `PreySeconds` |
| Um zumbi não agarra através de tábuas de pé, mesmo com outra brecha aberta: ele dá a volta | As tábuas ainda precisam valer para quem está atrás delas | `ANightGameMode::IsExposed` |
| Zumbi dentro do abrigo passa na frente até do alvo que você mandou focar. Só quem está agarrando alguém vem antes | Sem isso todos morrem pelas costas | `UNightAllyComponent::PickTarget` |
| Com zumbi dentro do abrigo, o aliado larga a arma fixa e volta depois | Ela não vira para dentro | `UNightAllyComponent::UpdatePost` |
| Zumbis em volta de alguém já agarrado não contam como travados | Eles sumiam dali e reapareciam longe, na frente do jogador | `ANightZombie::UpdateStuck` |
| A carga também mata ou derruba quem está sendo agarrado: perto, mata; longe, nada muda, porque a pessoa já está no chão. Quem levanta dela pode ser morto por um golpe de Demolidor enquanto está caído | Vale a mesma regra de quem cai com um golpe | `UNightSurvivorComponent::TakeBlast` |
| Nenhum aliado detona por conta própria, com ou sem gente perto: só por ordem. O robô não dá a ordem com gente no raio | Já era assim; a regra nova só vale para o robô | `ANightExplosive::IsAnybodyNear` |
| Se restam dois e um deles já começou a se transformar quando o outro morre, a noite acaba em derrota | A transformação que começou não volta atrás; só a que ainda não começou espera | `NightRules::MayTurn` |
| O multiplicador "ao mirar" vale também na excursão, ao mirar um arremesso ou uma ordem. De fábrica: 0,6 | É um controle só para o jogo todo | `AExplorationPlayerController`; Configurações |
| Sensibilidade de fábrica: mouse com metade do giro de antes; analógico a 160°/s na horizontal (era 187) e 100°/s na vertical, com zona morta de 15% e 0,18 s até o giro total; mouse suavizado em 8 ms | Pedido: mais lento que antes, e preciso no centro | `ULookSettings` (`DefaultGame.ini`) |
| O fôlego é um traço de giz sob o nome, e o safeguard um escudo pequeno ao lado dele | Sem texto e no estilo do quadro | `ANightHUD::DrawPerson` |
| O explosivo não danifica barricadas | Já fere a equipe | `ANightExplosive::Explode` |
| Sem material para o conserto, o aviso mostra só os números, em vermelho, sem a tecla | A noite não tem mensagens de texto | `ANightHUD::DrawPrompts` |
| O grito de quem é agarrado se ouve a até 87 m, mais longe que os tiros, e nunca é cortado quando há sons demais | Precisa se destacar dos outros | `Scripts/night/build_assets.py`, `SA_NightCry` |
| As teclas comuns (andar, correr, agachar, pular, usar, pausar) são as da excursão, nos três modos. A ordem fica no LB à noite e no LT na excursão, porque à noite o LT mira | Um botão só não pode mirar e dar ordem ao mesmo tempo | `CommonControls`; `ANightPlayerController::BuildActions` |
| Antes de todo pulo o Saltador grita e treme agachado por 0,9 s, com uma luz vermelha crescendo no focinho | É o tempo de atirar nele | Config, `LeapWarning`; `NightEffects::Glare` |
| Demolidor: segue a pessoa só no primeiro terço do aviso; depois o golpe cai onde ele já olhava (2 m, 55° para cada lado) | Dá para sair andando, para o lado ou para trás | Config, `BlowReach`, `BlowHalfArc`, `BlowWarning` |
| Atirar num Demolidor a até 12 m vira ele para quem atirou, por 4 s, no máximo uma vez nesse tempo. Se já ergueu os braços contra alguém de pé, esse golpe ainda cai | Chamar a atenção é uma das três ajudas, e não pode travar o bicho para sempre | Config, `BruteNoticeRange`, `BruteNoticeSeconds` |
| A carga joga o Demolidor longe e o deixa perdido por 3 s | 750 de dano não matam 1000 de vida, e a carga precisa ajudar quem caiu | Config, `BruteDazedSeconds` |
| Quem cai levanta sozinho depois dos 3 s; se for acertado de novo já de pé, cai de novo, não morre | Só o golpe em quem está no chão mata | `UNightSurvivorComponent::TakeBlow` |
| Na noite avulsa (`jogar-noite.bat`), cada um dos três começa com um safeguard e sobra um no depósito | Antes eram dois para o grupo; agora só protege quem usa | Config, `StartSafeguards` |
| Quem fica sem posto por falta de vaga patrulha | É a mesma coisa que "sem posto" | `ANightGameMode::SpawnSurvivors` |
| A patrulha fica pelo menos 6 s onde está, e só troca por um posto 1,6 vez mais apertado | Sem isso, ela vai e volta entre dois postos parecidos | Config, `PatrolSeconds`, `PatrolMargin` |
| Mordida de novo num infectado: 60% de chance de morte, em vez de morte certa | A regra "mordido de novo morre" saiu (Dia 48); o risco maior fica | Config, `GrabDeathChanceInfected` |
| Os aliados mudam de ponto dentro do próprio posto quando outro é bem melhor (linha de tiro livre, longe de quem agarra); quem tem mais Destreza muda mais e erra menos andando | Eles paravam na frente do tiro dos outros e não fugiam do agarrão | Config, `AllyDodgeRange`, `AllySpotGain`; por perfil, `SpotSeconds`, `WalkSpreadScale` |
| Uma ordem acaba de três jeitos, cada um com sinal e som próprios: feita, cancelada (outra ordem ou alguém fez antes) e impossível (sem material, sem caminho, tempo esgotado) | Pedido do Briefing; os sons são sintetizados | `NightHUD.cpp`, `make_sounds.py` |
| Cadência igual em qualquer taxa de quadros, sem compensar o dano: a arma fixa superaquece em 7,8 s com Marcus e Nolan e em 15,5 s com Elias | A cadência configurada passa a ser a real | Config, `ShotsPerSecond`, `TurretHeatPerShot` |
| O depósito fica de frente para o sul (portão) | O painel dos pés de cabra tem 160 cm e esconde o estoque de quem olha por trás | `Scripts/night/build_map.py` |
| Quem está encostado na parede de dentro, no caminho da folha da porta, é empurrado para o cômodo (250 cm/s); zumbis não | A folha não pode prender ninguém | `ANightDoor::ClearTheWay` |
| Com o Elias, o cano sobe metade do que sobe com o Marcus sob fogo contínuo (16 s contra 8 s a 9 tiros/s) | Ele superaquece como todos, só mais tarde | Config, `TurretHeatClimb` |
| O limite de tempo de `Scripts/test.sh` foi de 600 para 1200 s | A suíte cresceu com os testes da noite | `Scripts/common.sh` |
| As duas armadilhas ficam coladas nas barricadas do portão sul e da doca | No meio do pátio, quase ninguém pisava nelas | `Scripts/night/build_map.py` |
| Comum aguenta 4 tiros de pistola no corpo ou 1 na cabeça | Mira passa a valer mais do que cadência | Config, `Common`; `Scripts/night/weapons.py`, `Pistol` |
| A arma fixa tem 180 tiros para a noite toda e esquenta | Sem limite, o posto dela resolvia a noite | Config, `TurretBelt` e calor; `Scripts/night/weapons.py`, `FixedGun` |
| Para detonar, alguém anda até o painel dentro do abrigo, inclusive por ordem | Acionar tira uma pessoa do posto | `build_map.py`, `charge()` |
| Um botão só de ordem: o que está na mira decide qual das quatro é (zumbi: focar; barricada gasta: reparar; lâmpada do posto: mudar; carga: acionar) | Quatro botões seriam muito no gamepad | `ANightPlayerController` |
| O aliado segura o posto caído por 7 s antes de recuar para outro | Recuando na hora, quase ninguém era agarrado | Config, `AllyHoldSeconds` |
| Aliado usa poucos cartuchos e guarda 16 no depósito para o jogador | Munição rara não some sozinha | `Scripts/night/weapons.py`, `ammo` |
| Uma arma é um data asset; uma tabela em Python os cria. Arma nova que funciona como as que existem entra só por ela | Nenhum número, malha ou som de arma fica no C++ | `Scripts/night/weapons.py`, `UWeaponDefinition` |
| Quando um aliado ou o robô troca para a segunda arma também é dado: contra quem, a que distância, com quantos zumbis em volta | Cada arma serve para uma coisa, e a regra antiga só conhecia a escopeta | `weapons.py`, `ally` e `robot` |
| O rifle tem luneta no modelo, mas mira como as outras armas | O Briefing pede sem luneta; o modelo é o que existe | `NightPlayerController`, `UpdateCamera` |
| Rifle: 140 no corpo, atravessa 4, um tiro a cada 1,3 s, 5 no pente. Submetralhadora: 20, 12 por segundo, 30 no pente. Munição inicial: 30 e 180 | Números propostos, sem calibração | `Scripts/night/weapons.py` |
| A mão esquerda vai a um ponto da arma, com o giro da palma também marcado; solta na recarga, que tem animação própria | Só com o ponto, a palma ficava aberta ao lado da arma ao mirar | `weapons.py`, `left`; `NightAnim.cpp`, `ReachWithLeft` |
| O balcão do depósito mostra as caixas de todas as munições juntas | O balcão tem um modelo de caixa só; a contagem de cada uma está no HUD da arma | `UNightConfig::CountAmmoBoxes` |
| Agarrão sem resposta: 35% de chance de morte, senão mordida | Mordida e morte precisam ser as duas possíveis | Config, `GrabDeathChance` |
| Os três levam pistola e escopeta; a recarga puxa do depósito de qualquer lugar | Buscar munição a pé ficou fora | `UNightSurvivorComponent` |
| Sons de tiro, explosão e grito são sintetizados por script | O projeto não tem esses sons e nada pode vir de fora | `Scripts/night/make_sounds.py` |
| O navmesh é criado quando o mapa abre, não salvo nele | Criar os atores dele por linha de comando derruba o editor | `NightNav.cpp` |
| Módulos `Json`, `JsonUtilities` e `SlateCore` no `Build.cs` | Relatório em JSON e fontes do HUD | `Nevergone.Build.cs` |
| `PythonScriptPlugin` ligado no `.uproject`, só no editor | Criar mapa e assets por script | `Nevergone.uproject` |
| As peças que brilham têm a cor da luz, mais saturada e com brilho baixo | Na cor exata e forte, elas saíam brancas | `Scripts/night/asset_list.py`, `glow` |
| A lente da carga tem a textura escurecida e brilho 0,04 | A luz vermelha ao lado clareava a lente até o rosa | `NightDefences.cpp`, `LensTint`, `LensGlow` |
| A lâmpada do teto não é iluminada pela própria luz nem faz sombra com ela (canal de luz 1) | A centímetros da luz, a cúpula saía branca | `Scripts/night/build_map.py` |
| No anexo, a luz de posto fica a 262 cm, por baixo do telhado | Ele é aberto: não há verga a 250 | `Scripts/night/build_map.py`, `post()` |

## Critérios de prova

A checagem (`Scripts/night-check.sh`) tem noites `Bot` e `NoFire`. O robô joga três noites de cada, da 1 à 5, com limites folgados (60% das noites 1 e 2 e 30% da 3; a 4 e a 5 só são contadas): ela diz que a curva não quebrou, não que está certa. Para medir a curva, `NIGHT_SEEDS=10 bash Scripts/night-check.sh`. Acrescentei três noites `Idle` (o jogador de mãos paradas e os aliados lutando), que precisam durar mais do que as noites sem tiro nenhum. A checagem ignora uma mensagem que não é do jogo: `GetLastError=126`, do engine procurando ferramentas que não estão instaladas.
