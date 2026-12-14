# Ping-Pong-Cpp

A two-player ping pong game for Windows, written in C++.

The game draws with a small BGI-style `graphics.h` that comes with the project, so you don't need to install a graphics library. Any modern MinGW-w64 `g++` can build it.

| Main menu | A match on the Hard table |
|---|---|
| ![Main menu](docs/screenshots/menu.png) | ![A match on the Hard table](docs/screenshots/match.png) |

## Gameplay

Two players share one keyboard. Each player moves a paddle on their own side of the table and defends the goal line behind it. The first player to score 5 points wins.

| Player | Paddle | Up | Down |
|---|---|---|---|
| Player 1 | Red (left) | `W` or `Tab` | `S` or `Left Ctrl` |
| Player 2 | Blue (right) | `Up Arrow` | `Down Arrow` |

| Key | In menus | During a match |
|---|---|---|
| `Up Arrow` / `Down Arrow` | Move the highlight | Move Player 2's paddle |
| `Enter` | Select | Play again (after a match ends) |
| `P` | | Pause or resume |
| `Esc` | Go back | Return to the main menu |

How a match plays:

- A 3-2-1 countdown starts each match.
- After each point, the ball is served towards the player who lost the point.
- Where the ball hits a paddle sets its angle. The middle of the paddle sends it nearly straight, and the ends send it at a steep angle.
- Only the front face of a paddle returns the ball. If the ball has already passed the face and lands on the top or bottom edge, it bounces up or down off the edge, and usually goes on into the goal.
- A paddle that moves into the ball from above or below knocks it away instead of passing through it.
- The ball speeds up every two paddle hits and goes back to its starting speed after each point.
- The score bar at the top shows one dot per point.

### Levels

Pick **Choose level** on the main menu to select a level. **Quick play** starts Easy.

- **Easy**: an open table.
- **Moderate**: a block in the middle of the table.
- **Hard**: walls at the top and bottom of the net. The ball can only cross through the gap between them.

## Requirements

- Windows 10 or 11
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

## Formatting the code

Format C++ files with the C/C++ extension's built-in formatter (clang-format). Open a `.cpp` file and press `Shift+Alt+F`. If VS Code asks which formatter to use, pick **C/C++**.

Prettier can't format these files, because it doesn't support C++.

## Troubleshooting

**`g++` is not recognized**
MinGW-w64's `bin` folder isn't on your `PATH`. Add it, then restart VS Code so it picks up the change.

**`undefined reference to bar(...)`, `delay(...)` or `__imp_SelectObject`**
The build left out `src/bgi/graphics.cpp` or `-lgdi32`. This happens with one-click runners that compile only the open file, such as Code Runner. Use one of the options in [Build and run in VS Code](#build-and-run-in-vs-code) instead.

**The keys do nothing**
The game only reads the keyboard while its window has focus. Click the game window, then try again.

## Project structure

```
ping-pong-cpp/
├── .vscode/              VS Code build, run, debug and IntelliSense settings
├── docs/screenshots/     Images used in this README
├── src/
│   ├── main.cpp          The game: screens, levels, paddles, ball and scoring
│   └── bgi/
│       ├── graphics.h    BGI-style drawing and keyboard functions the game uses
│       └── graphics.cpp  Their implementation, using Windows GDI
├── build/                Output of the VS Code tasks (not tracked by git)
└── src/output/           Output of the C/C++ Compile Run extension (not tracked by git)
```

## How the code works

`src/main.cpp` is split into labelled sections:

- **Settings**: every size, speed and color in one place. To change the winning score, paddle size or ball speed, edit the constants at the top of the file.
- **Levels**: each level is a name, a description and a list of obstacle rectangles. To add a level, add an entry to `LEVELS`. It appears in the level menu automatically.
- **Screens**: `main()` runs a small state machine. Each screen (main menu, level select, how to play, match) runs its own loop and returns the next screen to show. Screens never call each other, so moving between them never builds up the call stack.
- **Match**: the `Match` class holds the paddles, ball and scores. It moves through the phases *countdown → play → point scored → … → game over*. The ball moves one axis at a time, so each collision clearly bounces it either sideways or up and down. The ball never starts a move inside a paddle, so an overlap after a sideways move means it hit the paddle's face, and an overlap after an up-or-down move means it hit the top or bottom edge.
- **Collisions**: three functions handle the paddles:
  - `bounce_off_paddle()` returns a ball that hits the front face and sets its angle from where it hit.
  - The edge check at the end of `move_ball()` bounces a ball up or down off a paddle's top or bottom edge.
  - `push_ball()` moves the ball out of the way when a paddle moves into it. If the ball is pinned against a wall, the paddle stops at the ball.

Every screen draws one frame, then calls `delay(16)`, about 60 frames per second. `delay()` also puts the finished frame on screen, so you never see a half-drawn frame.

## History

The first version of this game was built with Dev-C++ and the WinBGIm graphics library. It has since moved to VS Code and MinGW-w64. WinBGIm only works with old 32-bit compilers, so the project now has its own small `graphics.h` that does the same job.

The game code was later rewritten. The three copied level loops became one game loop, the hard-coded collision checks became rectangle collisions, and the UI was redesigned. Later still, the ball was fixed so it bounces off the top and bottom edges of the paddles instead of passing through them.
