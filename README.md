# BOTW Randomizer

A randomizer for The Legend of Zelda: Breath of the Wild (Nintendo Switch) that runs inside the game.
Seed and settings are chosen in a menu when a new game is started, and the world is made on the spot. Made for the Eden emulator.

**Closed source.** This repository is private; nothing in it is to be passed on.

## Installing a release

1.  Close Eden.
2.  Unpack the zip file into `%APPDATA%\eden\load\01007EF00011E000\`. There is then a folder `BOTW Randomizer\exefs` with `subsdk9`.
    If there is a `BOTW Randomizer` folder from before, delete it first.
    **1.2.0 and older** also have a `main.npdm` there, with which the game often stopped while starting: delete that one file. Later versions don't have it.
3.  Start the game. "Randomizer" and the version are in the bottom right corner. New Game opens the menu.

Works with game versions 1.9.0, 1.8.2, 1.8.1, 1.6.0 and 1.0.0; the same files find out which one is running. The DLC (3.0) is optional; 1.0.0 can't use it.
The same seed gives another world on 1.0.0, because the game has fewer items there. A save without randomizer data plays as the original game.

## Things to know while playing

What has been released is under [Releases](https://github.com/LocalizedVar/BOTW-Randomizer/releases).

New in 1.4.0:

-   **Run Length** (Progression & Logic): how much it takes to win. **Regions with Key Items**: Link's Abilities, and what else he has to find to win, are in eight, five or three
    regions and on the Great Plateau; the Hints page says which. Divine Beasts and memories stay where they are, all over Hyrule.
-   **Hints > Regions**: pay to learn whether a region has anything you still need. Where memories are, it doesn't tell; while you need some, it says so.
-   The preset **Mystery** rolls most settings from the seed and doesn't tell what came out. There is no spoiler log until Ganon is defeated.
-   A **summary** once Ganon is defeated: the time, when what was found, how much was searched, and the settings. It is on the title screen, on the Hints page and in
    `BOTW Randomizer\Summaries` on the SD card.
-   **Food Effects** and **Armor Effects** (Randomization): ingredients and pieces of armor trade what they do for Link. Dishes and elixirs follow, and so do upgrades of the
    armor. The game's descriptions still tell of the usual effect; the icons, the name of a dish and the spoiler log are right. What helps against cold, heat and fire stays,
    and so does the extra of a whole set.

Since 1.3.0:

-   **Starting Abilities** (Progression & Logic) counts when all of Link's Abilities have to be learned again. *Simple*: he starts with climbing and jumping.
    *Extreme*: he starts with sprinting and crouching only, and one of two chests he can walk to has climbing. Getting out takes a clip. A message at the start says which it is.
-   **Export Preset** shows the settings as a short code, **Import Preset** takes one. Neither has the seed in it. The file of a saved preset has its code in the first line.
-   The **spoiler log** (`BOTW Randomizer\Spoiler Logs` on the SD card) has the part `[ROUTE]`: one way through the world up to Calamity Ganon, only with what this run needs,
    in an order in which each step can be done. It is on the safe side: a good player may get by with less.
-   The **debug menu** (Debug, then D-Pad Up + A while playing) has the same route in pages, with what is done, and a list of every item that says which places were searched already.
    Loose items lie there again after a Blood Moon, so they count as not searched again; what grows isn't counted.

## Names of releases

`[Project]-[Project version]-[Platform]-[BOTW version]-EMU`, for the release and its zip file. The platform and what follows are left out where they don't apply, the BOTW version also when one build works with several.

-   `Randomizer-1.2.0-SWITCH-EMU`: the randomizer 1.2.0 on the Switch, run in an emulator, for every version of the game named above.
-   `Randomizer-1.1.1-SWITCH-1.9.0-EMU`: the randomizer 1.1.1, only for Breath of the Wild 1.9.0.
-   `EMU` says it is for emulators; a version for a real console would end differently.
-   The same rule holds for BOTW-Randomizer, BOTW-ModdingSDK and BOTW-Multiplayer.

## Building

```powershell
py -3.12 -I build.py                            # build\exefs\subsdk9
py -3.12 -I tests\run.py <romfs> [image folder] # PC tests, must end with ALL OK
```

Needs Python 3.12, devkitA64 and [BOTW-ModdingSDK](https://github.com/LocalizedVar/BOTW-ModdingSDK), next to this repository or one folder further up, or where `$BOTW_MODDING_SDK` says.
The tests also need Visual C++ and a dump of the game's RomFS. No game files are in this repository, and none may be added.

| Folder | What |
|---|---|
| `src/rando` | The randomizer. What stands between it and the console, and the addresses in the game, are in the SDK |
| `datagen` | Makes the tables in `src/rando` from the game's files |
| `tests` | PC tests |
| `tools` | For finding places in the program of another version of the game; `functions.md` says what the functions do that were found by their names in 1.5.0 |
