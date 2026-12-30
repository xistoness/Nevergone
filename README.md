# Nevergone

A real-time, third-person survival game made in **Unreal Engine 5.7 (C++)**, solo, by [Cristopher / Xyzto Works](https://github.com/xistoness).

By day, somebody of the group goes into the city and searches a building without being seen. By night, the shelter holds against the horde. The campaign lasts as long as somebody is alive.

## A day

1. **Morning.** At the board of the shelter, each survivor gets a task: go out, repair, treat or research.
2. **Excursion.** Stealth in third person: noise, scent, cover, doors that can be held shut, things to throw, and no weapon that wins a fight. Zombies suspect before they are sure, and a capture may kill.
3. **Preparation.** Traps, charges, weapons and posts.
4. **Night.** Waves against the barricades, with allies who take orders. Whoever is bitten may turn.

People who die stay dead.

## Code

Two modules under `Source/`: `Nevergone`, the whole game, and `NevergoneEditor`, the content validators. Blueprints only hold assets and values.

| Folder | What is in it |
|---|---|
| `Cycle` | The campaign: its rules as functions over plain data, saves, board, map and menus |
| `Night` | The siege: horde, barricades, allies, weapons |
| `ActorComponents`, `World`, `Characters` | The excursion: perception, noise, scent, cover, capture, followers |
| `Tests` | Automation tests, all named `Nevergone.*` |

Assets are not in this repository, only the scripts that build ours (`Scripts/`). The project does not open into a playable game from a clone alone.

## Commands

From the root of the project, in Git Bash:

- `bash Scripts/build.sh` builds the editor target.
- `bash Scripts/test.sh` runs every test without a window.
- `bash Scripts/night-check.sh` and `bash Scripts/cycle-check.sh` have a bot play whole nights and campaigns.

`jogar-dia.bat` opens the game on its main menu; `jogar-noite.bat`, a night on its own. Notes on playing are in `docs/cycle/PLAY.md` and `docs/night/PLAY.md` (in Portuguese).
