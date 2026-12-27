# Missão 19.428: andamento

Para continuar: leia a página da tarefa (Ordem 19.428 no banco Tarefas) e este arquivo. Branch: `task/19.428-full-day-mission`.

| Etapa | Estado |
|---|---|
| M0 Preparação | feita |
| M1 Pistola e refletores | feita |
| M2 Muro e pátio | feita e revisada |
| M3 Noite: cadência, crescimento, aliados, ordens | feita e revisada |
| M4 Golpe | feita; da revisão, só o bloqueio foi corrigido (lista abaixo) |
| M5 Seguidor no cover | escrita e compila; um teste falha; fora da árvore, em `pending/m5` |
| M6 Ciclo e save | escrita, nunca compilada, em `pending/m6new` |
| M7 Abrigo de dia | escrita, nunca compilada, em `pending/m7new`, `m7a.py`, `m7b.py`, `assets.py` |
| M8 Excursão no ciclo | escrita, nunca compilada, em `pending/m8new`, `m8.py` |
| M9 Noite no ciclo | escrita junto da M7 (`CycleNightLink`, `CycleNightGameMode`), nunca compilada |
| M10 Validação | módulo escrito, nunca compilado, em `pending/m10new`; faltam as ligações |
| M11 Análise | a fazer (página 4426b268999881cab6f4e9cb020bda07) |

## Próximo passo

1. Fechar a revisão da M4 (abaixo).
2. M5: `git apply docs/mission/pending/m5/m5.patch`, copiar `FollowerCoverTest.cpp.txt` para `Source/Nevergone/Private/Tests/FollowerCoverTest.cpp`. Falha `Nevergone.Excursion.FollowerCover.Level`, "The new order's cover" (linha 145). O `NightShelter.DoorNeverTraps` falhou junto, por um `Error` "GameMode EndPlay called!" logado quando o teste novo deixa o `Level_01`: o teste precisa sair do nível antes de acabar.
3. M6 a M9, nesta ordem: aplicar `m7a.py`, copiar `m6new`, `m7new` e `m8new` para `Source/Nevergone/{Public,Private}`, aplicar `m7b.py` e `m8.py`, compilar. `assets.py` altera `asset_list.py` e o `build_assets.py` do ciclo; depois rodar `import_assets.py` da noite, os `build_assets.py` e a noite. Acrescentar `Config=/Game/Cycle/DA_Cycle.DA_Cycle` à seção `CycleAssetSettings` do `DefaultGame.ini`.
4. Faltam escrever: `jogar-dia.bat`, `Scripts/cycle-check.sh` (o robô é o `UCycleBotSubsystem`: `-CycleBot=Story|Random -CycleSeed= -CycleDays= -CycleReport=`, com `-NightScenario=Bot`), `docs/cycle/PLAY.md`, cenas de screenshot do abrigo, e no resumo do amanhecer o que a noite gastou.
5. M10: copiar `m10new/N` para `Source/Nevergone` e `m10new/NevergoneEditor` para `Source/`; registrar o módulo no `.uproject` e no `NevergoneEditor.Target.cs`; trocar a regra do `SmokeLevel01Test` pela `ExcursionContentRules`; pôr `HoldDeathPose` no `BecomeCorpse` sem physics asset; getters de montage; `Scripts/validate.sh`; seção de settings; `Conventions.md` e `CLAUDE.md`.

Os `.py` usam o `ed.py` da mesma pasta e rodam da raiz: `PYTHONPATH=docs/mission/pending python docs/mission/pending/<arquivo>.py`. `ptest.sh` roda todos os testes em quatro grupos ao mesmo tempo.

## Revisão da M4: em aberto

- Média: o martelo posto num slot de consumível e tirado volta novo (`InventorySubsystem`, `EquipConsumable`/`UnequipConsumable` perdem o desgaste). Recusar o item com `Item.Safeguard` muda comportamento atual; a outra saída é guardar o desgaste no slot.
- Média, só lida: zumbi golpeado no meio de um vão de porta pode perder o caminho ao se recuperar (`TickStagger`, `ResumeMove`). Testar no meio de uma porta aberta.
- Baixa: ao morrer, `ExcursionSubsystem` tira do inventário a unidade mais gasta, não a achada. O reinício conserta; o ciclo não reinicia, mas nele o morto perde tudo.
- Baixa: `CanStateBeStaggered` sem teste; comentário fora do lugar em `InventorySubsystem.h`; `GetStaminaCost`, `GetReach` e dois includes sem uso.
- Para o Relatório: a recuperação é `Staggered -> Chase`, então o zumbi grita e chama outros.

## Para o Relatório final

- M1: antes, média de 9,92 ms por quadro e 1% mais lento de 29,07/29,81/33,55 ms. Limites: +0,5 ms e +2 ms. Depois, numa noite do mesmo tamanho: média de 8,87 ms e 1% de 27,74/28,08/27,73 ms.
- M2: na reimportação, só `Trap_Stake_C` e `Trap_Stake_C_Used` mudaram de tamanho; 66 malhas conferem com os manuais.
- M3, segundos até superaquecer (Marcus/Nolan/Elias): 144 fps 7,7/7,7/15,4; 60 fps 7,8/7,8/15,5; 30 fps 7,7/7,7/15,5.
- M3, só os aliados, na mesma noite 3: antes 5,4/3,9/4,7 min; andando 5,8/6,2/5,9 min; depois da revisão 5,0/4,0/5,2.
- M3, duração com o bot: noite 1, 4,7 min; noite 3, 7,2; noite 5, 10,6.
- M4: o clique do analógico direito já é o agachar; o golpe ficou no gatilho direito e no `F`.
- Existe uma branch local `checkpoint/20261227-1250`, fora de `main`, não inspecionada.
