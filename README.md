# SHIFT: Two Realities

A 2D puzzle-platformer made for **Game Off 2026** (theme: **SHIFT**), written in C++ with SFML.

The world is split in two by a platform. Above it is a bright, normal world. Below it is a dark, upside-down nightmare world where gravity points up and monsters patrol. You can **shift** between the two at any moment, mirroring your position across the middle line. Reach the door in the sunny world to finish each level.

## How to play

| Key | Action |
|---|---|
| A / D or Left / Right | Move |
| Space, W or Up | Jump |
| Shift | Swap between the two worlds |
| Enter | Start the game |
| Esc | Back to the title screen |

### Rules

- **Reach the door** in the sunny (top) world.
- **The nightmare bar** fills while you are in the dark (bottom) world and drains while you are in the sunny world. If it fills completely, you die.
- **Monsters** only hurt you in the dark world. **Spikes** hurt you in whichever world they are in.
- **A shift is blocked** if a solid wall occupies the spot you would land in.
- **Gold pads open gold walls.** Step on a pad to open every gold wall with the same number. Pads and walls can be in either world, and they reset when you die.
- Shifting in mid-air continues your jump mirrored, so you can fly over low obstacles.

There are **19 levels**.

## Download and play (Windows)

Download `SHIFT_Windows.zip` from the itch.io page, unzip it, and run `Shift_game.exe`. Keep the `assets` folder next to the exe.

itch.io page: *add your link here*

## Build from source

Requirements: a C++17 compiler, CMake 3.16 or newer, and SFML 3 (Graphics, Window, System, Audio).

This project was built on Windows 10 with MSYS2 UCRT64, GCC 14.2 and SFML 3.1.0.

```powershell
$env:Path = "C:\msys64\ucrt64\bin;" + $env:Path
git clone <this repository>
cd Shift_game
cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build
.\build\Shift_game.exe
```

The build copies the `assets` folder next to the executable automatically.

## Project layout

```
src/main.cpp      all of the game code
assets/           images, sounds, music and the font
CMakeLists.txt    build configuration
```

## Credits

Game design and code: *add your name here*.

Built with [SFML](https://www.sfml-dev.org/) (zlib license).

### Font

**Press Start 2P** by CodeMan38, licensed under the SIL Open Font License 1.1. The license text is in `assets/OFL.txt`.

### Music

- **"Starlings and wind.wav"** by SiriusParsec, [freesound.org/s/532091](https://freesound.org/s/532091/), licensed under [Creative Commons 0](https://creativecommons.org/publicdomain/zero/1.0/). Used as the calm music for the sunny world.
- **"Horror-Suspense Drone - Anguished Souls"** by Hybrid_V, [freesound.org/s/320951](https://freesound.org/s/320951/), licensed under [Attribution 4.0 (CC BY 4.0)](https://creativecommons.org/licenses/by/4.0/). Trimmed to make a loop, and used as the nightmare music for the dark world.

### Other assets

The sound effects and the pixel-art sprites were created with scripts during development.