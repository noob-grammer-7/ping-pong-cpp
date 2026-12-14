# Ping-Pong-Cpp

A two-player ping pong game for Windows. It's written in C++ and uses the `graphics.h` (WinBGIm) library.

## Gameplay

Two players share one keyboard. Each player moves a paddle on their own side of the table. The first player to score 5 points wins.

| Player | Paddle | Up | Down |
|---|---|---|---|
| Player 1 | Red (left) | `Tab` | `Left Ctrl` |
| Player 2 | Blue (right) | `Up Arrow` | `Down Arrow` |

- Press `Esc` during a match to go back to the main menu.
- The ball speeds up after repeated paddle hits.

### Levels

Pick **Choose level** on the main menu to select a level. **Quick play** starts Easy.

- **Easy**: an open table.
- **Moderate**: an obstacle in the middle of the table.
- **Hard**: walls in the middle of the table, at the top and bottom. The ball can only pass through the gap between them.

## Requirements

- Windows
- [Dev-C++](https://sourceforge.net/projects/orwelldevcpp/) with its bundled MinGW compiler
- The WinBGIm graphics files (`graphics.h`, `winbgim.h`, `libbgi.a`)

## Setup

1. Download the graphics files from [here](https://studyreadeducate.com/c-graphics-files-for-dev-c-and-codeblocks/).
2. Follow [this tutorial](https://youtu.be/TEMhWt9WwTA) to set up Dev-C++ with the graphics files. It shows where to copy them and how to configure the compiler.
3. Open `Ping_pong.dev` in Dev-C++.
4. Use the **32-bit** compiler profile (for example, *TDM-GCC 4.9.2 32-bit Release*). The `libbgi.a` in the download is 32-bit.
5. Check that the project's linker options (**Project → Project Options → Parameters → Linker**) include:

   ```
   -lbgi -lgdi32 -luser32
   ```

6. Compile and run (`F11`).

> **Note:** Build and run this project in Dev-C++. Other editors, such as VS Code with a standard MinGW-w64, don't come with `graphics.h`, so the project won't compile there unless you set up WinBGIm yourself.

## Project files

| File | Purpose |
|---|---|
| `main.cpp` | All the game code |
| `Ping_pong.dev` | The Dev-C++ project file |
| `Makefile.win` | The Makefile Dev-C++ generates (recreated on each build) |
