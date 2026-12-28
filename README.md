# Syphon Filter 3 PC

English | [Español](README_ES.md) | [Русский](README_RU.md)

Version 0.9.2b, Windows 10/11 64-bit.

Youtube:

[![Watch the video](https://img.youtube.com/vi/xkTZhP7I7t4/hqdefault.jpg)](https://www.youtube.com/embed/xkTZhP7I7t4)

This project runs the original PlayStation Syphon Filter 3 (the `SCUS_946.40` executable from the USA disc) and draws it with a native PC renderer. The campaign is the game's own: AI, missions, combat and animations are the originals. What changes is the picture, the controls and what is added around them: multiplayer, maps, weapons, characters and an editor.

You need your own copy of the game (USA disc as `.bin` + `.cue`). The disc image and its models, textures, music and videos are not included here.

| Program | What it is |
|---|---|
| `sf3_nativo.exe` | The game: campaign, mini-games and split-screen 2 players |
| `sf3_multijugador.exe` | Multiplayer mode, up to 6 players over a local or virtual network |
| `sf3_editor.exe` | Map editor |

## What's new in 0.9.2b

- **Invulnerable cheat**: falling from a high place no longer kills you or closes the game. A bottomless pit still does.
- **Weapon wheel**: weapons disabled in the match no longer flash for a moment and block the change.
- **Classic VS**: changing weapon with the mouse wheel no longer splits the match between the two players.
- **Last Man Standing**: Girdeux now goes for the player in front of him, also in the second match in a row and with several players, and aims up at whoever is on the pedestal.
- **Freedom Memorial**: the central pedestal can be climbed with Triangle, as in Syphon Filter 1.
- **New character**: Girdeux with his visor up, next to Anton Girdeux in the list (not available in Last Man Standing).
- **For Multiplayer, everyone needs 0.9.2b and the new `data.pak`.** Do not mix it with 0.9.2: the character list has changed.

## What's new in 0.9.2

**Performance**
- The emulation uses much less CPU: the parts of the game that repeat the most are translated to native code.
- Scenery, characters and effects are lighter to draw. In our snow mission test, CPU work per frame dropped from 5.07 to 3.04 ms.
- Less stutter when a mission starts, during videos and on laptops running on battery.

**Weapons**
- The weapon menu (Select) no longer jumps, leaves gaps, puts icons in the wrong slot or gets stuck.
- Flamethrower rebuilt from the Syphon Filter 2 one: stream, burning floor, sounds and pilot flame (single player only, with the cheats).
- New weapons from Syphon Filter 1: combat shotgun, JYG .357 revolver and Super-G with its original scope.
- Fixes for ammo, HUD icons and several weapons that did no damage or made no sound for other players.

**Added maps**
- The 20 two-player maps from Syphon Filter 2, in Multiplayer, in 2 players and in the editor.
- Georgia Street, the street from the first mission of Syphon Filter 1, for Multiplayer.
- Freedom Memorial (Syphon Filter 1), normal and Insane, for Last Man Standing.
- Names, pictures and loading texts in English, Spanish and Russian.

**Added mechanics**
- Climbing windows, containers, crates and ledges in Georgia Street, and glass doors that break when you run through them.
- Broken glass, destroyed objects and bullet marks look the same on every player's screen.
- A computer-controlled enemy in Last Man Standing: Girdeux, with a flamethrower, an exploding backpack and rage phases.
- Snow and breath in Colorado Rockies, respawn with the camera behind you, and spectator mode.

**Multiplayer mode** (new)
- Up to 6 players: Free for all, Teams, Last Man Standing and Classic VS.
- See below for how to play.

**Split-screen 2 players**
- Now drawn natively, side by side or top and bottom, with any mix of gamepads and keyboards.
- From 10 to 30 maps.

**Map editor** (new)
- Move spawns, crates, weapons and objects, remove walls and add new ones. The map is sent to the other players automatically.

**Cheats**
- Fixed the Invulnerable mode: it now also protects you from explosions, grenades, gas and headshots, which used to kill you anyway.
- New infinite ammo cheat.

**Picture, languages and more**
- Optional CRT filter (monitor scanlines or curved television), more natural snow and sharper videos.
- New Russian translation, with the texts by ViT Co.
- New portraits and fixed textures for the added characters.
- The launcher can browse for the disc. Saves that used to fail can now be loaded.
- The optional data is now just two files: `idiomas.pak` and `data.pak`.

## Features

- Any internal resolution, MSAA/SMAA anti-aliasing and Hor+ widescreen.
- PGXP: no wobbling vertices or warping textures, real depth buffer.
- The game keeps its original speed on its own thread, and the picture is interpolated to the monitor's refresh rate.
- Rebuilt AU300 scope: the X-ray view renders the real scene with the same camera and no lag.
- Scene lighting, muzzle flashes, smoke, blood, glass, sparks, bullet marks, snow, breath and night vision.
- 1:1 mouse aiming, configurable keyboard and gamepad, classic or modern movement.
- Weapon bank: any weapon in any mission with its model, photo and sound (All weapons cheat).
- Text and voice language are chosen separately: English, Spanish and Russian.
- Windows launcher, PC options (F12), memory card saved as files and a high quality main menu.

The full list is in [FEATURES.txt](FEATURES.txt).

## How to play

1. Put the USA disc (`.bin` + `.cue`) in a folder, for example `SYPHON3\`.
2. Copy this project inside it, for example `SYPHON3\SF3_PC\`.
3. Run `bin\sf3_nativo.exe`. It looks for the disc in its own folder and in the folders above; you can also pick it in Settings.

Resolution, language, controls and the rest are set in the launcher. In game, F12 opens the PC options (the cheats are there too), Esc opens the game's pause menu and Alt+Enter switches to full screen.

## Multiplayer mode

There is no server: players connect directly to each other.

- **On the same local network**, the room shows up in the list by itself.
- **From a distance**, everyone installs a virtual network program (Radmin VPN, ZeroTier or Tailscale) and joins the same network. The room shows up in the list, or you can use *Join by IP*.

1. Everyone runs `sf3_multijugador.exe` and allows it in the Windows firewall (UDP port 27960).
2. One player creates the match and picks the mode, map and rules. The others join, choose a character and mark themselves ready.
3. The host starts the match.

| Mode | Players | Description |
|---|---|---|
| Free for all | 2 to 6 | First to reach the chosen score wins |
| Teams | 2 to 6 | With or without friendly fire |
| Last Man Standing | 1 to 6 | Survive Girdeux in Freedom Memorial |
| Classic VS | 2, plus up to 4 spectators | The game's own two-player mode, over the network |

Score, lives, time, armor, ammo, weapons, respawn and headshots can be adjusted. Everyone needs the same version, the USA disc and the same `data.pak`. Each player can use their own language. Tab shows the scoreboard.

## Map editor

Run `bin\sf3_editor.exe`, pick a map and create a multiplayer copy; the original is never touched. It is saved in `mapas_editor\`, next to the program, and `sf3_multijugador.exe` uses it when you are the host. The editor menus are in Spanish.

## Optional data

Some features need data that is not distributed in this repository. Put it next to the exe or in one of the three folders above it. Without it the game still runs, in English and with what is on the disc.

| File | Contents |
|---|---|
| `idiomas.pak` | Spanish and Russian text and voices, Spanish video audio |
| `data.pak` | Weapons, characters, sounds, custom voices, added maps, map pictures and the HD menu video |

`data.pak` replaces `armas.pak`, `personajes.pak` and `m_media.pak` from 0.9.1. Those old files still work if there is no `data.pak`, but they do not have the new maps and weapons.

If you have the loose files, `bin\CREAR_PAKS.bat` creates both packages. A loose file with the same name always wins over the one inside a package.

## Folders

```
bin/                 ready to play: the three programs, SDL2.dll and tools
source/
  apps/sf3_nativo/   game and multiplayer: window, renderer, menus, network, launcher
  apps/sf3_editor/   map editor
  src/, include/     R3000 emulation, SPU/CD, disc and file formats
  decomp/            functions rewritten in C and the game code translator
  third_party/       PsyCross, Dear ImGui, stb_vorbis
  build.ps1          build script
```

## Building

It is built on Windows with [llvm-mingw](https://github.com/mstorsjo/llvm-mingw). You also need the SDL2 development files (mingw), OpenAL Soft, Python 3 and your USA disc:

```powershell
cd source
powershell -ExecutionPolicy Bypass -File build.ps1 -Disc "D:\SF3\Syphon Filter 3 (USA).cue" -LlvmMingw D:\tools\llvm-mingw -Sdl2 D:\tools\SDL2 -OpenAL D:\tools\openal-soft
```

The disc is used the first time to translate the game code to C. That translation is not in the repository: everyone generates it from their own copy. The compiled programs do contain it. `-Only game`, `-Only multiplayer` or `-Only editor` builds just one part.

## Credits

- **ViT Co**, for the Russian translation. Thank you very much!
- PsyCross by the REDRIVER2 Project (MIT), base of the PC renderer
- Dear ImGui by Omar Cornut (MIT), editor interface
- pl_mpeg by Dominic Szablewski (MIT), menu video
- stb_vorbis by Sean Barrett (public domain / MIT)
- SDL2 (zlib)

Syphon Filter is a trademark of Sony Interactive Entertainment. This is a fan project with no relation to Sony or Bend Studio.

Artificial intelligence (AI) was used as a resource to port the game.
