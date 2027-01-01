# BOTW Randomizer

A randomizer for The Legend of Zelda: Breath of the Wild (Nintendo Switch), made for the emulators Eden and Ryubing. It runs inside the game: you choose a seed
and settings in a menu when you start a new game, and the world is made on the spot. Chests, shrines, abilities, enemies, shops and much more can be shuffled.

Works with game versions 1.9.0, 1.8.2, 1.8.1, 1.6.0 and 1.0.0. The DLC is optional.

## Installing

1.  Download the zip file of the latest version from [Releases](https://github.com/LocalizedVar/BOTW-Randomizer/releases):
    `SWITCH-EMU` for Eden, `SWITCH-RYUBING` for Ryubing. Don't use the one for Ryubing in Eden.
2.  Close the emulator. If you have an older version, delete its `BOTW Randomizer` folder first.
3.  Unpack the zip file into `%APPDATA%\eden\load\01007EF00011E000\`. There is then a folder `BOTW Randomizer\exefs` with the file `subsdk9`.
    For Ryubing it is `%APPDATA%\Ryujinx\mods\contents\01007ef00011e000\`, and there is also a file `main.npdm`.
4.  Switch off other mods that have a `subsdk9`: only one can run.
5.  Start the game. "Randomizer" and the version are in the bottom right corner. **New Game** opens the menu.

## SDK

Built with [BOTW-ModdingSDK](https://github.com/LocalizedVar/BOTW-ModdingSDK).
