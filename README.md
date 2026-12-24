# 🥊 Wager Fight Club

**by KronosQC.** An underground fight club for GTA VI story mode, built on
[ViceHook](https://github.com/0x000NULL/vicehook). Put your cash on the line, beat five fighters with your bare fists,
take the title and defend it while a crowd cheers you on.

Offline story mode only.

## What you get

- **A venue on your map**, marked **Wager Fight Club** with a fist.
- **A ladder of five fighters**, each tougher than the last.
- **Betting with your story-mode cash:** pay an entry fee, win the purse.
- **Title defences** against ever harder challengers once you are champion.
- **A crowd** of eight spectators who cheer during fights.
- **Fight presentation:** countdown, bells, health bars and a win or lose screen, in a GTA VI sunset style.
- **No police:** you cannot get a wanted level during a fight.

## Install

You need ViceHook and a supported game build (tested with ViceHook 0.29.2 under VODKA).

1. Download [dist/WagerFightClub.zip](dist/WagerFightClub.zip).
2. Unzip it into your mods folder. You get `FightClub.asi` and a `FightClub` folder.
3. Restart the game.

`ViceHook.log` should say `Fight Club ...: ready`. No Lua runner or mod menu is needed.

To remove the mod, delete `FightClub.asi` and the `FightClub` folder.

## How to play

1. Go to the fist on your map, on foot and with no wanted level.
2. Use the on-screen prompt (**E**, or **A** on a pad), or press **Page Up**.
3. Fight after the three-second countdown. You start every fight at full health.

| Key | What it does |
|---|---|
| Page Up | Start a fight |
| Page Down | Forfeit a fight, cancel a countdown, or remove the opponent afterwards |

## Rules

- **Fists only.** Drawing a weapon loses the fight.
- **Stay in the ring.** Going more than 10 m from the venue during a fight loses it.
- **Knockout:** an opponent is out at 60% health, you are out at 40%. Each health bar shows what is left before that,
  so an empty bar is a knockout.
- **Lose on the ladder** and you face the same fighter again.

## The ladder

| # | Fighter | Entry fee | Purse |
|---|---|---|---|
| 1 | Rookie Ray | $100 | $250 |
| 2 | Shirtless Sal | $250 | $600 |
| 3 | Rusty | $500 | $1,250 |
| 4 | Big Tony | $1,000 | $2,500 |
| 5 | The Bouncer | $2,000 | $5,000 |

Higher up the ladder, fighters take more punches and hit harder.

### Title defences

Beat The Bouncer and you are champion. Challengers now come to you: The Bouncer first, then the others again. Each
defence costs $2,000 to enter. The challenger gets tougher and the purse grows by $1,000 every time, up to $15,000.
Lose a defence and you lose the title: beat The Bouncer to win it back.

### Each visit is a new run

Going more than 50 m from the venue, or restarting the game, puts you back at Rookie Ray and ends your title reign.
Your lifetime wins, losses, titles and best run of defences are kept in `FightClub\fightclub.ini`. Delete that file to
wipe your record.

## Money

- The entry fee is taken when the fight starts. The purse **includes** your fee.
- If a fight is cancelled (a mission starts, the opponent disappears or plugins reload), the fee is paid back.
- The game's free-roam autosave is held while your money is on the line. Don't save from the pause menu mid-fight.
- Not enough cash? You can still fight for pride, with no fee and no purse.
- The game limits how much cash you can carry, so a large purse may not be paid in full.

The club is closed during story missions.

## Sounds

`FightClub\bell.wav`, `end.wav` and `cheer.wav` were generated for this mod. Replace any of them with your own WAV file
of the same name.

## Build from source

You need Visual Studio 2022 with the C++ tools and its CMake tools. Run `build.bat`. It builds the plugin, runs the
tests against a pretend game (no GTA VI needed) and packs `dist\WagerFightClub.zip`.

To change fighters, fees, purses or rules, edit the values at the top of [src/fightclub.cpp](src/fightclub.cpp). The
venue's default position is `kVenue` in the same place.

### Moving the club (debug)

Add `debug=1` under `[fightclub]` in `FightClub\fightclub.ini`. Then stand on foot where you want the club and press
**Home**. The spot is saved in that file (`venue_x`, `venue_y`, `venue_z`) and written to `ViceHook.log`. Delete those
three lines to go back to the default after a restart.

| Path | What it is |
|---|---|
| `src/` | The plugin |
| `tests/` | Offline tests |
| `sounds/` | The bell and crowd sounds |
| `sdk/` | The parts of ViceHook's SDK the plugin builds against |
| `dist/` | The ready-to-install zip |

## Credits and licence

The mod is MIT licensed ([LICENSE](LICENSE)). `sdk/` is third-party material under its own licences: see
[sdk/NOTICE.md](sdk/NOTICE.md). This project is not connected with or endorsed by Rockstar Games or Take-Two.

portwatch-verify-fvpkpu8xyddx