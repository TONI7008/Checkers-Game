# Checkers Game — Jeu de Dames

A modern international draughts (10×10 checkers) game built with **Qt 6 / C++**, featuring a frosted-glass interface, a minimax AI opponent, and online play over LAN.

![Preview](Images/preview.png)

## Features

- ♟️ **International draughts rules** — 10×10 board, forced captures, chain captures, king promotion
- 🤖 **AI opponent** — minimax with alpha-beta pruning, difficulty levels 1–9, runs on a background thread
- 🎮 **Game modes** — Player vs Player, Player vs AI (random side draw — sometimes the AI opens, sometimes you do), AI vs AI
- 🌐 **Online mode** — opponent discovery over UDP broadcast, moves exchanged over TCP
- ✨ **Modern UI** — frosted-glass panels with real-time background blur, wood-gradient backdrop, smooth piece animations, animated game-over overlay
- 🏳️ Player cards with piece color swatches, live piece counts and turn indicator

## Requirements

| Dependency | Version |
|------------|---------|
| Qt (Core, Widgets, Concurrent, Svg, Network) | 6.5+ |
| CMake | 3.19+ |
| C++ compiler | C++17 capable (GCC, Clang or MSVC) |
| Ninja (recommended) or Make | — |

## Building from source

First clone the repository:

```bash
git clone https://github.com/TONI7008/Checkers-Game.git
cd Checkers-Game
```

### Linux

Install Qt 6 with the [Qt Online Installer](https://www.qt.io/download-qt-installer) or your package manager:

```bash
# Debian / Ubuntu
sudo apt install qt6-base-dev qt6-svg-dev cmake ninja-build g++

# Fedora
sudo dnf install qt6-qtbase-devel qt6-qtsvg-devel cmake ninja-build gcc-c++

# Arch
sudo pacman -S qt6-base qt6-svg cmake ninja gcc
```

Then configure and build:

```bash
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
# If Qt comes from the Qt Online Installer, point CMake to it:
# cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=~/Qt/6.8.3/gcc_64
cmake --build build
./build/checkers_v2
```

### Windows

1. Install [Qt 6](https://www.qt.io/download-qt-installer) (MSVC 2019/2022 64-bit component) and [CMake](https://cmake.org/download/).
2. From a *Developer Command Prompt* (or *x64 Native Tools*):

```bat
cmake -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=C:\Qt\6.8.3\msvc2022_64
cmake --build build --config Release
```

3. Deploy the Qt runtime next to the executable and run it:

```bat
C:\Qt\6.8.3\msvc2022_64\bin\windeployqt.exe build\checkers_v2.exe
build\checkers_v2.exe
```

### macOS

```bash
brew install qt cmake ninja
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=$(brew --prefix qt)
cmake --build build
open build/checkers_v2.app
```

## How to play

- Pick a mode in the **MODE DE JEU** panel — the active mode stays highlighted, and *Recommencer* restarts it.
- In *Joueur vs IA*, you always play the bottom pieces; a coin flip decides who gets white (white always opens).
- Captures are mandatory; pieces that must capture are highlighted.
- Adjust AI strength anytime with the **Difficulté** slider (1–9).
- For online play, enter an opponent's IP (or leave blank to broadcast on the LAN) and hit *Rechercher un joueur*, then click a discovered player to connect.

## License

This project is licensed under the [MIT License](LICENSE).
