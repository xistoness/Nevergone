# Escolhas feitas sem o Cristopher

Só o que ele poderia querer diferente: regra de jogo, número que muda a sensação, corte, critério de prova alterado. Detalhe de código não entra.

Uma linha por escolha, a mais nova em cima. "Config" é `Content/Night/Data/DA_Night`; os valores de fábrica ficam em `NightConfig.h/.cpp`.

| Escolha | Por quê | Onde mudar |
|---|---|---|
| Sem material para o conserto, o aviso mostra só os números, em vermelho, sem a tecla | A noite não tem mensagens de texto | `ANightHUD::DrawPrompts` |
| O HUD não mostra fôlego nem safeguard: só nome, arma e munição. O safeguard aparece no aviso do depósito e no preparo | É o que a Interface 4 pede ao pé da letra | `ANightHUD::DrawPerson` |
| O grito de quem é agarrado se ouve a até 87 m, mais longe que os tiros, e nunca é cortado quando há sons demais | Precisa se destacar dos outros | `Scripts/night/build_assets.py`, `SA_NightCry` |
| As teclas comuns (andar, correr, agachar, pular, usar, pausar) são as da excursão, nos três modos. A ordem fica no LB à noite e no LT na excursão, porque à noite o LT mira | Um botão só não pode mirar e dar ordem ao mesmo tempo | `CommonControls`; `ANightPlayerController::BuildActions` |
| Menos Saltadores por noite: a parcela cresce 0,9% por noite, não 1,7% (a noite 5 tem 10, não 15) | Agora nenhuma tábua segura um Saltador, e com 15 o robô perdia toda noite 5 | Config, `Growth`, `LeaperShareANight` |
| Antes de todo pulo o Saltador grita e treme agachado por 0,9 s, com uma luz vermelha crescendo no focinho | É o tempo de atirar nele | Config, `LeapWarning`; `NightEffects::Glare` |
| O Saltador que já entrou por cima das tábuas pode agarrar qualquer um lá dentro, não só quem está no posto que ele pulou | As tábuas de pé não o separam mais de ninguém | `ANightGameMode::IsExposed` |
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
| A primeira noite tem 48 zumbis em 4 ondas, sem Demolidor; cada noite soma 22 zumbis e uma onda, mais Demolidores e Saltadores e meio lado atacado a mais | Uma novidade por vez; as noites 1, 3 e 5 duram o que o Briefing pede | Config, `Growth` |
| Cadência igual em qualquer taxa de quadros, sem compensar o dano: a arma fixa superaquece em 7,8 s com Marcus e Nolan e em 15,5 s com Elias | A cadência configurada passa a ser a real | Config, `ShotsPerSecond`, `TurretHeatPerShot` |
| O depósito fica de frente para o sul (portão) | O painel dos pés de cabra tem 160 cm e esconde o estoque de quem olha por trás | `Scripts/night/build_map.py` |
| Quem está encostado na parede de dentro, no caminho da folha da porta, é empurrado para o cômodo (250 cm/s); zumbis não | A folha não pode prender ninguém | `ANightDoor::ClearTheWay` |
| Com o Elias, o cano sobe metade do que sobe com o Marcus sob fogo contínuo (16 s contra 8 s a 9 tiros/s) | Ele superaquece como todos, só mais tarde | Config, `TurretHeatClimb` |
| O limite de tempo de `Scripts/test.sh` foi de 600 para 1200 s | A suíte cresceu com os testes da noite | `Scripts/common.sh` |
| As duas armadilhas ficam coladas nas barricadas do portão sul e da doca | No meio do pátio, quase ninguém pisava nelas | `Scripts/night/build_map.py` |
| Comum aguenta 4 tiros de pistola no corpo ou 1 na cabeça | Mira passa a valer mais do que cadência | Config, `Common`, `Pistol` |
| A arma fixa tem 180 tiros para a noite toda e esquenta | Sem limite, o posto dela resolvia a noite | Config, `Turret` |
| Para detonar, alguém anda até o painel dentro do abrigo, inclusive por ordem | Acionar tira uma pessoa do posto | `build_map.py`, `charge()` |
| O explosivo não danifica barricadas | Menos castigo por usar | `ANightExplosive::Explode` |
| Um botão só de ordem: o que está na mira decide qual das quatro é (zumbi: focar; barricada gasta: reparar; lâmpada do posto: mudar; carga: acionar) | Quatro botões seriam muito no gamepad | `ANightPlayerController` |
| O aliado segura o posto caído por 7 s antes de recuar para outro | Recuando na hora, quase ninguém era agarrado | Config, `AllyHoldSeconds` |
| Aliado usa poucos cartuchos e guarda 16 no depósito para o jogador | Munição rara não some sozinha | Config, `AllyShellReserve` |
| Dentro do abrigo, longe de um posto, só há perigo quando todas as barricadas de posto caíram | "Só quem está no posto caído fica exposto" | `NightRules::IsExposed` |
| O pátio, entre o perímetro e o abrigo, conta como exposto quando há zumbi nele | Dá para sair, por conta e risco | `NightRules::IsExposed` |
| Agarrão sem resposta: 35% de chance de morte, senão mordida | Mordida e morte precisam ser as duas possíveis | Config, `GrabDeathChance` |
| A onda seguinte vem quando sobram 2 zumbis ou depois de 70 s | Um zumbi perdido não segura a noite | Config, `StragglersForLull`, `WavePatience` |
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

A checagem (`Scripts/night-check.sh`) tem noites `Bot` e `NoFire`. Acrescentei três noites `Idle` (o jogador de mãos paradas e os aliados lutando), que precisam durar mais do que as noites sem tiro nenhum. A checagem ignora uma mensagem que não é do jogo: `GetLastError=126`, do engine procurando ferramentas que não estão instaladas.
