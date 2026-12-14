# Ping-Pong-Cpp

A two-player ping pong game for Windows, written in C++.

The game draws with a small BGI-style `graphics.h` that comes with the project, so you don't need to install a graphics library. Any modern MinGW-w64 `g++` can build it.

## Gameplay

Two players share one keyboard. Each player moves a paddle on their own side of the table. The first player to score 5 points wins.

| Player | Paddle | Up | Down |
|---|---|---|---|
| Player 1 | Red (left) | `Tab` | `Left Ctrl` |
| Player 2 | Blue (right) | `Up Arrow` | `Down Arrow` |

- Use `Up Arrow`, `Down Arrow` and `Enter` to move through the menus.
- Press `Esc` during a match to go back to the main menu.
- The ball speeds up after repeated paddle hits.

### Levels

Pick **Choose level** on the main menu to select a level. **Quick play** starts Easy.

- **Easy**: an open table.
- **Moderate**: an obstacle in the middle of the table.
- **Hard**: walls in the middle of the table, at the top and bottom. The ball can only pass through the gap between them.

## Requirements

- Windows
- [VS Code](https://code.visualstudio.com/) with the [C/C++ extension](https://marketplace.visualstudio.com/items?itemName=ms-vscode.cpptools). VS Code suggests the extension when you open the folder.
- [MinGW-w64](https://www.mingw-w64.org/) (`g++` and `gdb`), with its `bin` folder on your `PATH`. One easy way to get it is [WinLibs](https://winlibs.com/): unzip it to `C:\mingw64`, then add `C:\mingw64\bin` to `PATH`.

To check that the compiler is set up, open a new terminal and run `g++ --version`.

## Build and run in VS Code

Open the project folder in VS Code (**File → Open Folder**), then pick one:

| To | Do this | Output |
|---|---|---|
| Play | **Terminal → Run Task → run** | `build/ping_pong.exe` |
| Build only | `Ctrl+Shift+B` | `build/ping_pong.exe` |
| Debug with breakpoints | `F5` | `build/ping_pong.exe` |
| Use the [C/C++ Compile Run](https://marketplace.visualstudio.com/items?itemName=danielpinto8zz6.c-cpp-compile-run) extension | Open `src/main.cpp` and press `F6` | `src/output/main.exe` |

The project's `.vscode/settings.json` already gives the C/C++ Compile Run extension the extra file and library it needs.

### Build from a terminal

From the project folder:

```
mkdir build
g++ -std=c++17 -O2 src/main.cpp src/bgi/graphics.cpp -o build/ping_pong.exe -static -mwindows -lgdi32 -luser32
```

- `-static` lets the `.exe` run on other Windows PCs that don't have MinGW installed.
- `-mwindows` stops a console window from opening next to the game.

## Troubleshooting

**`g++` is not recognized**
MinGW-w64's `bin` folder isn't on your `PATH`. Add it, then restart VS Code so it picks up the change.

**`undefined reference to bar(...)`, `delay(...)` or `__imp_SelectObject`**
The build left out `src/bgi/graphics.cpp` or `-lgdi32`. This happens with one-click runners that compile only the open file, such as Code Runner. Use one of the options in [Build and run in VS Code](#build-and-run-in-vs-code) instead.

**The paddles move while I'm typing in another window**
The game reads the keyboard directly, so it sees key presses even when its window isn't in focus. Close or minimize the game before you type somewhere else.

## Project structure

```
ping-pong-cpp/
├── .vscode/              VS Code build, run, debug and IntelliSense settings
├── src/
│   ├── main.cpp          The game: menus, levels, paddles, ball and scoring
│   └── bgi/
│       ├── graphics.h    BGI-style drawing functions the game uses
│       └── graphics.cpp  Their implementation, using Windows GDI
├── build/                Output of the VS Code tasks (not tracked by git)
└── src/output/           Output of the C/C++ Compile Run extension (not tracked by git)
```

## History

The first version of this game was built with Dev-C++ and the WinBGIm graphics library. It has since moved to VS Code and MinGW-w64. WinBGIm only works with old 32-bit compilers, so the project now has its own small `graphics.h` that does the same job.
