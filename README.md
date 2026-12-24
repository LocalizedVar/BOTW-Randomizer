# BOTW Randomizer

A randomizer for The Legend of Zelda: Breath of the Wild (Nintendo Switch, version 1.9.0) that runs inside the game.
Seed and settings are chosen in a menu when a new game is started, and the world is made on the spot. Made for the Eden emulator.

**Closed source.** This repository is private; nothing in it is to be passed on.

## Installing a release

1.  Close Eden.
2.  Unpack the zip file into `%APPDATA%\eden\load\01007EF00011E000\`. There is then a folder `BOTW Randomizer\exefs` with `subsdk9` and `main.npdm`.
3.  Start the game. "Randomizer 1.1.1" is in the bottom right corner. New Game opens the menu.

Needs game version 1.9.0. The DLC (3.0) is optional. A save without randomizer data plays as the original game.

## Names of releases

`[Project]-[Project version]-[Platform]-[BOTW version]-EMU`, for the release and its zip file. The platform and what follows are left out where they don't apply.

-   `Randomizer-1.1.1-SWITCH-1.9.0-EMU`: the randomizer 1.1.1 for Breath of the Wild 1.9.0 on the Switch, run in an emulator.
-   `EMU` says it is for emulators; a version for a real console would end differently.
-   The same rule holds for BOTW-Randomizer, BOTW-ModdingSDK and BOTW-Multiplayer.

## Building

```powershell
py -3.12 -I build.py                            # build\exefs\subsdk9 and main.npdm
py -3.12 -I tests\run.py <romfs> [image folder] # PC tests, must end with ALL OK
```

Needs Python 3.12 and devkitA64; the tests need Visual C++ and a dump of the game's RomFS. No game files are in this repository, and none may be added.

| Folder | What |
|---|---|
| `src/base` | Everything between the randomizer and the console |
| `src/rando` | The randomizer |
| `src/game/addresses.hpp` | The places in the game's program that it uses |
| `datagen` | Makes the tables in `src/rando` from the game's files |
| `tests` | PC tests |
