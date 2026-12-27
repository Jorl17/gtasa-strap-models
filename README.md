# Strap Models

Gives the straps, holsters and guns on CJ's body the right light and shadow when you use [Weapons on Straps](https://libertycity.net/files/gta-san-andreas/250956-weapons-on-straps-and-in-holster-on-cj.html) with [SA Proper Shaders](https://www.patreon.com/djjr). Without this add-on, the straps reflect light at random, their shadow is far away from CJ, and the guns are too bright.

This is one part of [my custom GTA San Andreas mod set](https://github.com/Jorl17/gtasa-mods), the way in which I play the game.

## What you need

- GTA San Andreas **1.0 US** (`gta_sa.exe`). If you have the Steam or the Rockstar version, downgrade it to 1.0 US first.
- [Mod Loader](https://github.com/thelink2012/modloader) and an [ASI loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader).
- [Weapons on Straps](https://libertycity.net/files/gta-san-andreas/250956-weapons-on-straps-and-in-holster-on-cj.html) 0.9.1, the build of 20 March 2018.
- [SA Proper Shaders](https://www.patreon.com/djjr) 12-26 by Junior_Djjr and Jéssica Natália.
- Optional: [Weapon Reach](https://github.com/Jorl17/gtasa-weapon-reach) 1.2.0, for the holster or sling of a second gun.
- [llvm-mingw](https://github.com/mstorsjo/llvm-mingw), to build the add-on. There is no finished file to download yet.

## Install

1. Install everything under "What you need".
2. Download this repository and build the add-on, see [Build and tests](#build-and-tests). You get the file `AppRecipes.StrapModels.asi`.
3. Close the game. Make a new folder in `modloader`, for example `modloader/Strap Models`, and copy `AppRecipes.StrapModels.asi` and `AppRecipes.StrapModels.ini` into it.
4. Start the game and load a save. Then open `AppRecipes.StrapModels.log`, which is in the same folder. A line that starts with `1.2.0 on` means that the add-on works.

To remove the add-on, delete that folder.

I normally install my whole game with [App Recipes](https://github.com/Jorl17/app-recipes), my personal installer. You do not need it here.

## Settings

The settings are in `AppRecipes.StrapModels.ini`:

- `Enabled`: 0 leaves the straps as [Weapons on Straps](https://libertycity.net/files/gta-san-andreas/250956-weapons-on-straps-and-in-holster-on-cj.html) draws them.
- `LightOfPerson`: 1 gives the guns and straps the same light as a gun in the hand. 0 uses the light of the street, which is too bright. This setting is read only when the game starts.

## How it works

**The straps.** [Weapons on Straps](https://libertycity.net/files/gta-san-andreas/250956-weapons-on-straps-and-in-holster-on-cj.html) calculates the light on the straps itself and draws them with RwIm3D, the function of the game for simple triangles. [Proper Shaders](https://www.patreon.com/djjr) needs the direction of each surface for its light, and its own camera for the shadows of lamps. With RwIm3D neither is there.

We put the same triangles into a model, with a direction for each point, and draw it as the game draws a weapon. The models stay from frame to frame, and we only change their points.

**The guns.** The game has a separate function that draws the gun in a hand, and [Proper Shaders](https://www.patreon.com/djjr) uses the light around the person for everything that is drawn there. [Weapons on Straps](https://libertycity.net/files/gta-san-andreas/250956-weapons-on-straps-and-in-holster-on-cj.html) draws its guns as ordinary objects, which get the light of the street. We make it use the function for a gun in a hand, and use the same function for the straps.

**Two guns of one kind.** With [Weapon Reach](https://github.com/Jorl17/gtasa-weapon-reach), the second gun is on the other side of the body. We draw a mirrored copy of the holster or sling for it.

We change [Weapons on Straps](https://libertycity.net/files/gta-san-andreas/250956-weapons-on-straps-and-in-holster-on-cj.html) only in memory, and only in the build that is listed above. A plugin that changes our settings while the game runs can call the exported function `AppRecipes_ReadSettings` afterwards.

### Addresses in gta_sa.exe 1.0 US

We read, call or change these addresses:

| Address | Name in the source | What it is |
|---|---|---|
| `0x53E981` | `GAME_PROCESS_CALL` | in Idle: call CGame::Process |
| `0x733670` | `DRAW_HELD_GUN` | the render callback of a gun in a hand. [Proper Shaders](https://www.patreon.com/djjr) replaces its start with a jump |
| `0x7491C0` | `DRAW_ATOMIC` | AtomicDefaultRenderCallBack |

### Offsets in G6BackGun.asi (Weapons on Straps 0.9.1)

The offsets count from the start of the loaded file:

| Address | Name in the source | What it is |
|---|---|---|
| `0x6C13` | `STRAPS_START_CALL` | the call before the first strap is drawn |
| `0x6FB9` | `STRIP_CALL` | where the address of RwIm3DTransform is loaded for the straps |
| `0x70CD` | `LIST_CALLS` | the same for buckles and holsters |
| `0x71F3` | `LIST_CALLS` | the same for buckles and holsters |
| `0xC8EE` | `GUN_CALLS` | where the address of the drawing function is loaded, for a gun with one part |
| `0xC97A` | `GUN_CALLS` | the same for a gun with several parts |

## Build and tests

Put the `bin` folder of [llvm-mingw](https://github.com/mstorsjo/llvm-mingw) in `PATH` and run this in a shell such as [Git Bash](https://git-scm.com/downloads):

    sh build.sh

The test runs the model functions of your own `gta_sa.exe` with your own `G6BackGun.asi` from [Weapons on Straps](https://libertycity.net/files/gta-san-andreas/250956-weapons-on-straps-and-in-holster-on-cj.html), without a window and without starting the game:

    test_strap_models.exe <gta_sa.exe> <G6BackGun.asi>

## Licence

GNU General Public License, version 3, see [LICENSE](LICENSE). GTA San Andreas belongs to Rockstar Games, and the other mods belong to their authors. This project has no connection to them.
