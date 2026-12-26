# Escolhas feitas sem o Cristopher

Só o que ele poderia querer diferente: regra de jogo, número que muda a sensação, corte, critério de prova alterado. Detalhe de código não entra.

Uma linha por escolha, a mais nova em cima. "Config" é `Content/Night/Data/DA_Night`; os valores de fábrica ficam em `NightConfig.h/.cpp`.

| Etapa | Escolha | Por quê | Onde mudar |
|---|---|---|---|
| E7 | O limite de tempo de `Scripts/test.sh` foi de 600 para 1200 s | A suíte cresceu com os testes da noite | `Scripts/common.sh` |
| E7 | 120 zumbis em 7 ondas; calmarias de 24 a 36 s | O bot vencia em 7 min; assim vence em cerca de 9 | Config, `Waves` |
| E7 | As duas armadilhas ficam coladas nas barricadas do portão sul e da doca | No meio do pátio, quase ninguém pisava nelas | `Scripts/night/build_map.py` |
| E7 | Comum aguenta 4 tiros de pistola no corpo ou 1 na cabeça | Mira passa a valer mais do que cadência | Config, `Common`, `Pistol` |
| E6 | Demolidor sem barricada para quebrar anda de posto em posto e derruba o que for reerguido | Ele ignora gente, então parava encostado em alguém | `ANightZombie::Roam` |
| E6 | A arma fixa tem 180 tiros para a noite toda e esquenta | Sem limite, o posto dela resolvia a noite | Config, `Turret` |
| E6 | Para detonar, alguém anda até o painel dentro do abrigo, inclusive por ordem | Acionar tira uma pessoa do posto | `build_map.py`, `charge()` |
| E6 | O explosivo não danifica barricadas | Menos castigo por usar | `ANightExplosive::Explode` |
| E5 | Um botão só de ordem: o que está na mira decide qual das quatro é (zumbi: focar; barricada gasta: reparar; lâmpada do posto: mudar; carga: acionar) | Quatro botões seriam muito no gamepad | `ANightPlayerController` |
| E5 | O aliado segura o posto caído por 7 s antes de recuar para outro | Recuando na hora, quase ninguém era agarrado | Config, `AllyHoldSeconds` |
| E5 | Aliado usa poucos cartuchos e guarda 16 no depósito para o jogador | Munição rara não some sozinha | Config, `AllyShellReserve` |
| E4 | O safeguard é usado sozinho, do depósito comum, no primeiro agarrão que aparecer | Sem inventário nem botão a mais | `ANightGameMode` |
| E4 | Dentro do abrigo, longe de um posto, só há perigo quando todas as barricadas de posto caíram | "Só quem está no posto caído fica exposto" | `NightRules::IsExposed` |
| E4 | O pátio, entre o perímetro e o abrigo, conta como exposto quando há zumbi nele | Dá para sair, por conta e risco | `NightRules::IsExposed` |
| E4 | Agarrão sem resposta: 35% de chance de morte, senão mordida | A missão deixa os dois possíveis | Config, `GrabDeathChance` |
| E3 | A onda seguinte vem quando sobram 2 zumbis ou depois de 70 s | Um zumbi perdido não segura a noite | Config, `StragglersForLull`, `WavePatience` |
| E2 | Os três levam pistola e escopeta; a recarga puxa do depósito de qualquer lugar | Buscar munição a pé ficou fora | `UNightSurvivorComponent` |
| E2 | Sons de tiro, explosão e grito são sintetizados por script | O projeto não tem esses sons e nada pode vir de fora | `Scripts/night/make_sounds.py` |
| E2 | A escopeta e a arma fixa são formas simples | Não há malha delas no projeto | `NightSurvivorComponent.cpp`, `NightDefences.cpp` |
| E1 | O navmesh é criado quando o mapa abre, não salvo nele | Criar os atores dele por linha de comando derruba o editor | `NightNav.cpp` |
| E1 | Módulos `Json`, `JsonUtilities` e `SlateCore` no `Build.cs` | Relatório em JSON e fontes do HUD | `Nevergone.Build.cs` |
| E0 | `PythonScriptPlugin` ligado no `.uproject`, só no editor | Criar mapa e assets por script | `Nevergone.uproject` |

## Critérios de prova

Nenhum critério da seção 6 foi afrouxado. Acrescentei três noites `Idle` (o jogador de mãos paradas e os aliados lutando), que precisam durar mais do que as noites sem tiro nenhum. A checagem ignora uma mensagem que não é do jogo: `GetLastError=126`, do engine procurando ferramentas que não estão instaladas.
