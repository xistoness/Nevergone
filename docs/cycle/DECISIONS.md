# Escolhas da excursão e do ciclo

O que o Cristopher poderia querer diferente. As mais novas em cima. As da noite ficam em `docs/night/DECISIONS.md`.

| Escolha | Por quê | Onde mudar |
|---|---|---|
| Golpe: gatilho direito no controle, `F` no teclado | O clique do analógico direito, sugerido, já é o agachar. O gatilho direito estava livre e é o de atirar na noite | `Scripts/cycle/build_assets.py`, no `IMC_Strike` |
| Golpe: acerta o zumbi mais próximo à frente do corpo **ou** da câmera | Só pelo corpo, quem corre de costas para o zumbi não consegue golpear para onde olha | `UExcursionStrikeComponent::Reach` e o ângulo ao lado |
| Golpe: exige os 25 de fôlego inteiros | Golpe que sai sem fôlego tira o peso da decisão | `StrikeRules::GetRefusal` |
| Golpe: 0,6 s até o próximo | Sem espera, três golpes saem em um segundo | `UExcursionStrikeComponent`, `RecoverySeconds` |
| Golpe: empurra até 90 cm; num vão de porta não empurra, só atordoa | O zumbi empurrado para dentro do vão fica preso na folha | `UExcursionStrikeComponent`, `PushDistance` |
| Item gasto: o mais gasto sai primeiro, também ao passar para um baú | O jogador nunca precisa escolher unidade, e não sobram dois meio gastos | `ItemWearRules` |
