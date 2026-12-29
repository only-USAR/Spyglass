# Spyglass

Offline singleplayer for Titanfall (2014). All modes, all maps, everything unlocked, and pilot bots that fill both teams.

[![Raw gameplay on YouTube](https://img.youtube.com/vi/mRoIoWqfYe8/maxresdefault.jpg)](https://youtu.be/mRoIoWqfYe8)

Raw gameplay: a complete campaign match. All other pilots are bots.

## Install

1. Download `Spyglass.zip` from [Releases](../../releases). Unpack it into your Titanfall folder, next to `Titanfall.exe`.
2. Start the EA app, then `Spyglass\Spyglass.exe`.

A small window opens. Choose your name and press **PLAY**. The first start asks to download ten files of [Titanfall Online](#titanfall-online) (41 MB), this happens once. Then press **Play** in the main menu, choose a mode, wait for the countdown.

Windows may warn about an unknown publisher, because the program is not signed: **More info**, then **Run anyway**.

- **Update:** unpack the new version over the old one. Your profile stays.
- **Remove:** delete the folder `Spyglass`. Titanfall itself is never changed.

### Titanfall Online

Titanfall never shipped its match server. Titanfall Online, Nexon's version that was cancelled in 2018, contains one, and Spyglass runs it.

I found it on the [Internet Archive](https://archive.org/details/titanfall-online_202201). The files belong to Nexon and EA and are not part of this package: Spyglass downloads the ten it needs from there and checks them. If that does not work, it asks for a folder with Titanfall Online. Any copy will do.

## Features

- **Modes:** Attrition, Hardpoint Domination, Capture the Flag, Last Titan Standing, Wingman LTS, Marked for Death, Marked for Death Pro, Pilot Hunter, Pilot Skirmish, Frontier Defense, campaign, training, private matches.
- **Maps:** all 24, including the three map packs.
- **Pilot bots** in both teams. They run on walls, use ziplines, abilities, grenades and burn cards, hack Spectres and turrets, call, board and eject from Titans, climb on enemy Titans, capture hardpoints, carry flags and run for the evacuation ship.
- **Seven types of bots**, from sniper to shotgun rusher, each with its own skill and loadout.
- **Difficulty:** easy, normal, hard.
- **Grunts, Spectres and Titans** with their original behaviour.
- **Campaign page:** all nine chapters for the IMC and the Militia, in any order. The game dropped this page in 2014.
- **Choice of the side:** IMC, Militia or any. **Switch Teams** in the match lobby changes it for the next match.
- **Everything unlocked:** level 50, generation 10, all weapons, Titans, insignias, Titan voices and burn cards. The black market is free.
- **Your own profile:** loadouts, statistics and challenges are saved on your PC.
- **Offline:** no connection to the official servers.

## Settings

The start window has four settings. Everything else is in the options menu of the game.

| Setting | Effect |
| --- | --- |
| Pilot name | Your name in the game. Empty: the name of your EA account |
| Difficulty | Skill of the enemy pilots: how well they aim, how fast they turn and react. Your team, Grunts, Spectres and all rules stay the same |
| Language | Texts and voices: English, French, German, Italian, Japanese, Russian, Spanish. Texts only: Korean, Polish, Portuguese, Traditional Chinese |
| Intros | The videos before the main menu |

Without the tick at **Show this window at every start** the game starts directly. Hold Shift while starting to see the window again.

## Start options

For shortcuts. Add them after `Spyglass.exe`: `Spyglass.exe -novid -windowed`. They take precedence over the start window.

| Option | Effect |
| --- | --- |
| `-language french` | Language: `english`, `french`, `german`, `italian`, `japanese`, `korean`, `polish`, `portuguese`, `russian`, `spanish`, `tchinese` |
| `-novid` | No intros |
| `+name Viper` | Your name, without spaces |
| `-windowed` | Runs in a window |
| `-w 1600 -h 900` | Resolution |
| `+map mp_lobby` | Skips the main menu |

Other options of Titanfall are passed on as well.

## Tested

| State | What |
| --- | --- |
| Played | Windows 10, EA app, in English and French: all modes, campaign missions, training, private match |
| Automatic matches | Every mode to its end, all 24 maps, all 18 campaign missions |
| Not tested | Steam version, all regional editions, other languages, Windows 11, gamepad |

Known problems:

- The burn card Spectre Camo does not change how you look.
- At the start of a match a bot may be announced as `[unconnected]`.
- Bots cannot reach 3 of the 74 landing spots of the evacuation ship. About one in three bots gets away.
- Texts added by Spyglass are English only.

## Report a bug

This is the first release, so there will be bugs. Please report them under [Issues](../../issues):

1. What happened, and what you expected.
2. Mode, map, and difficulty.
3. The file `Spyglass\game\spyglass.log`. Copy it before you play again: every start writes a new one.

## Files

| File | Contents |
| --- | --- |
| `Spyglass\game\profile.txt` | Your profile. Keep it if you delete the folder `game` |
| `Spyglass\game\settings.txt` | Your choices in the start window |
| `Spyglass\game\spyglass.log` | Log of the last game, for bug reports |

## Build

Visual Studio 2022 with C++, then `build.cmd`. The result is `out\Spyglass.zip`.

| Folder | Contents |
| --- | --- |
| `server` | `server.dll`: runs the original server inside the game and moves the bots |
| `setup` | `Spyglass.exe`: start window, prepares the folder `game`, starts Titanfall |
| `data` | Scripts of Spyglass, changes to the original scripts (`patches.txt`), files of Titanfall Online (`online.txt`, `import.txt`), node graphs for the twelve maps that came without one |

## Credits

In memory of Vince Zampella, co-founder of Respawn Entertainment.

- Titanfall: Respawn Entertainment and EA
- Match server and its scripts: Titanfall Online by Nexon, Respawn Entertainment and EA, preserved on the Internet Archive

Spyglass is a free fan project, not affiliated with EA, Respawn or Nexon. Titanfall and its logo belong to EA.

Powered by Claude Opus 5.6. [MIT License](LICENSE).
