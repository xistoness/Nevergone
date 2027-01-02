# Como jogar a noite

Dois cliques em `jogar-noite.bat`, na raiz do projeto. Ele pergunta qual noite (1 a 8; Enter é a primeira). Da 6 em diante pergunta também o preparo: `G` começa com o que uma campanha bem jogada tem nessa véspera (6 pessoas, 2 escopetas, barricadas gastas); Enter, com o de sempre, que perde. Depois, com que arma longa o grupo começa: escopetas, rifles, submetralhadoras ou uma de cada. Abre em janela, sem o editor. Na primeira vez pode demorar enquanto o Unreal prepara os materiais.

**Objetivo:** matar todos os zumbis com pelo menos uma pessoa viva. Uma noite vencida dura uns 3 minutos nas duas primeiras, 4 a 5 na terceira, 6 na quarta, 7 a 8 na quinta e perto de 9 da sexta em diante, sem pausa entre as ondas. Não há contador: o céu clareia conforme eles morrem.

## Controles

| Ação | Teclado e mouse | Gamepad (Xbox) |
|---|---|---|
| Andar / câmera | WASD / mouse | Analógicos |
| Correr / agachar | Shift / Ctrl | L3 / R3 |
| Pular | Espaço | A |
| Atirar / mirar | Botão esquerdo / direito | RT / LT |
| Recarregar (vazia, a arma recarrega sozinha) | R | B |
| Trocar de arma | Q ou roda do mouse | Y |
| Próximo sobrevivente | Tab | RB |
| Escolher o sobrevivente | 1, 2, 3 | Direcional: esquerda, cima, direita |
| Usar a arma fixa ou o detonador | E (toque) | X (toque) |
| Reparar ou reerguer barricada | E (segurar) | X (segurar) |
| Dar ordem | C ou botão do meio: segure, aponte, solte | LB: segure, aponte, solte |
| Pausar | Esc ou P | Start |
| Menus | Setas ou WASD, Enter, Esc | Direcional ou analógico, A, B |

## Quem é quem

| | Perfil | Bom em |
|---|---|---|
| 1. Marcus, portão sul | Força | Menos recuo, reparo rápido |
| 2. Nolan, doca | Destreza | Recarrega e anda mais rápido, melhor pontaria como aliado |
| 3. Elias, arma fixa | Perícia | Arma fixa |

Quem você não controla defende o próprio posto sozinho. São cinco postos para três pessoas.

## O que saber

- **Pistola:** munição infinita. Um tiro na cabeça mata o zumbi comum; no corpo, são quatro.
- **Escopeta:** de perto (até 5 m), um tiro no corpo mata o zumbi comum e fere ou mata quem está logo atrás. Os cartuchos vêm de um depósito que os três dividem.
- **Rifle:** para o Demolidor e o Saltador de longe. Um tiro atravessa até quatro na mesma linha; é lento, e de perto não dá conta. Sem luneta: a mira é a de sempre.
- **Submetralhadora:** para muitos de perto. Atira enquanto o botão estiver apertado, gasta o pente em 2,5 s e quase nada faz ao Demolidor.
- Rifle e submetralhadora ainda não existem na campanha: só começam com o grupo pela pergunta do `jogar-noite.bat`. Cada uma tem a própria munição, no mesmo depósito.
- **Barricadas:** as tábuas mostram o dano. Reparar gasta material, e quem repara não atira. Trecho destruído do perímetro não volta; barricada de posto volta, mais devagar e mais cara.
- **Brecha:** a maioria dos zumbis comuns vai atrás de gente assim que tem caminho; quatro em cada dez continuam nos postos de pé. Um posto caído expõe todos na casa, inclusive pelas costas quem está em outro posto. Fechar a brecha manda os de fora de volta às barricadas. Quem está num posto se vira para atirar em quem entrou, e a patrulha corre para a brecha.
- **Agarrão:** acontece com uma brecha aberta ou fora do abrigo. Quem está com um safeguard se solta e o safeguard quebra; ao lado do depósito, `E` (X) pega outro, se houver. Sem ele, a pessoa grita e você tem 2 segundos para matar o zumbi que a segura. Se for quem você controla, o controle passa na hora para o mais próximo. Sem resgate, ela é mordida ou morre; quem já está infectado morre mais.
- **Ordens:** aponte para um zumbi (atirar nele), uma barricada gasta (reparar), a lâmpada de um posto (ir para lá) ou uma carga (detonar). Vai quem estiver mais perto do alvo. Enquanto você segura, o alvo fica marcado com a ordem e o nome de quem vai. Depois, um losango fica no alvo até a ordem acabar: visto verde (feita), traço (cancelada) ou X vermelho (impossível), cada um com o seu som. Sem ordem, cada aliado se move dentro do próprio posto para achar linha de tiro e fugir de agarrão.
- **Demolidor:** enorme, lento, derruba barricadas. Enquanto houver barricada de posto, ignora gente. Depois vem atrás das pessoas: ergue os braços por 1,2 s e bate, e dá para sair andando. Quem é acertado fica no chão por 3 s, e outro golpe ali mata. Para ajudar: matar, explodir uma carga perto ou atirar nele para que ele venha até você. Pede escopeta, arma fixa ou explosivo.
- **Saltador:** corre agachado e rápido, pula o perímetro e também a barricada do posto, direto em quem está nele. Antes de cada pulo para, grita e treme por quase 1 s, com uma luz vermelha: é a hora de atirar. Da noite 3 em diante, alguns vêm em dupla.
- **Patrulha:** quem não tem posto anda até onde a pressão é maior, atira e socorre. Não conserta sem ordem.
- **Defesas:** estacas em frente ao portão sul e à doca; uma arma fixa a oeste, com 180 tiros; duas cargas no pátio, a leste e ao sul, com o detonador dentro do abrigo. A carga também fere a equipe: mata a até 2 m e derruba por 3 s a até 5 m, a não ser com uma parede no meio.
- **HUD:** o traço sob o nome é o fôlego, e só aparece enquanto não está cheio. O escudo ao lado do nome é o safeguard que a pessoa veste.
- **Câmera:** a sensibilidade do mouse, a do controle e o multiplicador ao mirar ficam em Configurações, no menu principal e na pausa.

## O que observar

1. Trocar de pessoa no meio da briga: você sabe na hora onde está e para onde olha?
2. O agarrão: dá para perceber quem foi e chegar em 2 segundos?
3. As ordens com um botão só: saiu a ordem que você queria?
4. Os aliados ajudam demais ou de menos?
5. O céu basta para saber quanto falta?

## Para mexer nos números

Quase tudo está em `Content/Night/Data/DA_Night`: como as noites crescem (`Growth`), vida, dano, depósito, tempo do agarrão, aliados. Rodar `Scripts/night/build_assets.py` recria esse arquivo e apaga mudanças feitas à mão; o que for para ficar vai em `NightConfig.h/.cpp` e, das armas, em `Scripts/night/weapons.py`.

Para conferir depois de mexer: `bash Scripts/night-check.sh`, uns 2 minutos.
