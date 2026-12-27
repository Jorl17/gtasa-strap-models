# Strap Models

The straps of [Weapons on Straps](https://libertycity.net/files/gta-san-andreas/250956-weapons-on-straps-and-in-holster-on-cj.html) get the right light and shadow with [Proper Shaders](https://www.patreon.com/djjr).

An add-on for GTA San Andreas. It is part of [my custom GTA San Andreas mod set](https://github.com/Jorl17/gtasa-mods), the way in which I play the game. That repository lists all the parts.

## What you need

- GTA San Andreas **1.0 US** (`gta_sa.exe`). Other versions have other addresses, and Steam and Rockstar copies must be downgraded first.
- [Mod Loader](https://github.com/thelink2012/modloader) and an [ASI loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader).
- [Weapons on Straps](https://libertycity.net/files/gta-san-andreas/250956-weapons-on-straps-and-in-holster-on-cj.html) 0.9.1, the build of 20 March 2018.
- [SA Proper Shaders](https://www.patreon.com/djjr) 12-26 by Junior_Djjr and Jéssica Natália.
- For two guns of one kind: [gtasa-weapon-reach](https://github.com/Jorl17/gtasa-weapon-reach) 1.2.0.

## Install

1. Install everything under "What you need".
2. Build the add-on, see "Build". There are no ready builds here yet.
3. Close the game and put the `.asi` file and the `.ini` file into a new folder in `modloader`, for example `modloader/Strap Models/`.
4. Start the game. The `.log` file next to the add-on says whether it works. To remove the add-on, delete the files again.

Weapon Reach and Strap Models work together: with both, CJ also has a second holster or sling for two guns of one kind.

I install my own setup with [App Recipes](https://github.com/Jorl17/app-recipes), my personal tool that puts a whole modded game together from a recipe. You do not need it for this add-on.

## How it works

AppRecipes.StrapModels.asi 1.2.0: draws the straps of Weapons on Straps as models, in GTA San Andreas 1.0 US.

Weapons on Straps computes the light on the straps itself and draws them with RwIm3D. Proper Shaders needs the direction of
each surface for its light and its own camera for the shadows of lamps, and RwIm3D gives it neither. The straps then reflect
light at random, and their shadow is far from CJ.

We put the same triangles in a model, with a normal for each vertex, and draw it as the game draws a weapon. The models stay
from frame to frame, and we change their vertices once per frame.

The guns on his body were too bright. The game draws a gun in a hand with a function of its own, and Proper Shaders gives what it
draws there the light around the person. Weapons on Straps draws its guns as any other object, which gets the light of the
street. We make it use the function for a gun in a hand, and use it for the straps too.

When CJ has two guns of one kind, App Recipes Weapon Reach draws the second one on the other side of his body. We draw its holster
or its sling there too, as a mirror image of the leather of the first gun.

The settings are in AppRecipes.StrapModels.ini. Call AppRecipes_ReadSettings after changing it while the game runs.

## Addresses

What we read, call or change in `gta_sa.exe` 1.0 US, with the names from the source:

| Address | Name | |
|---|---|---|
| `0x53E981` | `GAME_PROCESS_CALL` | in Idle: call CGame::Process |
| `0x733670` | `DRAW_HELD_GUN` | the render callback of a gun in a hand. Proper Shaders replaces its start with a jump |
| `0x7491C0` | `DRAW_ATOMIC` | AtomicDefaultRenderCallBack |

## Settings

`AppRecipes.StrapModels.ini` has the settings, each with an explanation.

## Build

`sh build.sh`, with the `bin` folder of [llvm-mingw](https://github.com/mstorsjo/llvm-mingw) (i686) in `PATH`.

Tests: `test_strap_models.c`. The comment at the top of each one says how to run it.

## Licence

GNU General Public License, version 3, see [LICENSE](LICENSE). GTA San Andreas belongs to Rockstar Games, and the other mods to their authors. This project has no connection to them.
