// Minimal BGI-style graphics for Windows, built on GDI.
//
// Implements the part of the classic Borland BGI / WinBGIm API that this game
// uses, so the project builds with any modern MinGW-w64 g++ and needs no
// third-party graphics library. Link with -lgdi32 -luser32.
//
// Drawing goes to an off-screen buffer. The buffer is shown in the window each
// time delay() is called, which gives flicker-free frames.
#pragma once

// ---------------------------------------------------------------------------
// Constants (same names and values as BGI)
// ---------------------------------------------------------------------------

enum colors {
	BLACK, BLUE, GREEN, CYAN, RED, MAGENTA, BROWN, LIGHTGRAY,
	DARKGRAY, LIGHTBLUE, LIGHTGREEN, LIGHTCYAN, LIGHTRED, LIGHTMAGENTA, YELLOW, WHITE
};

// Any 24-bit color, usable wherever a color is expected (as in WinBGIm).
constexpr int COLOR(int r, int g, int b){
	return 0x01000000 | (b << 16) | (g << 8) | r;
}

enum fill_styles { EMPTY_FILL, SOLID_FILL };

enum line_styles { SOLID_LINE, DOTTED_LINE, CENTER_LINE, DASHED_LINE };

enum font_names {
	DEFAULT_FONT, TRIPLEX_FONT, SMALL_FONT, SANS_SERIF_FONT, GOTHIC_FONT, SCRIPT_FONT,
	SIMPLEX_FONT, TRIPLEX_SCR_FONT, COMPLEX_FONT, EUROPEAN_FONT, BOLD_FONT
};

enum text_directions { HORIZ_DIR, VERT_DIR };

// settextjustify(): horizontal uses LEFT/CENTER/RIGHT, vertical uses BOTTOM/CENTER/TOP.
enum text_justify { LEFT_TEXT = 0, CENTER_TEXT = 1, RIGHT_TEXT = 2, BOTTOM_TEXT = 0, TOP_TEXT = 2 };

// ---------------------------------------------------------------------------
// Window
// ---------------------------------------------------------------------------

int  initwindow(int width, int height, const char* title = "Windows BGI");
void closegraph();
void cleardevice();					// fills the screen with the background color
void delay(int milliseconds);		// shows the current frame, then waits

// ---------------------------------------------------------------------------
// Drawing state
// ---------------------------------------------------------------------------

void setcolor(int color);			// outline and text color
void setbkcolor(int color);			// color used by cleardevice()
void setfillstyle(int pattern, int color);
void setlinestyle(int linestyle, unsigned pattern, int thickness);
void settextstyle(int font, int direction, int charsize);	// charsize 1-10
void settextjustify(int horiz, int vert);

// ---------------------------------------------------------------------------
// Drawing
// ---------------------------------------------------------------------------

void bar(int left, int top, int right, int bottom);			// filled, no outline
void rectangle(int left, int top, int right, int bottom);	// outline only
void circle(int x, int y, int radius);						// outline only
void fillellipse(int x, int y, int xradius, int yradius);	// filled and outlined
void outtextxy(int x, int y, const char* text);
int  textwidth(const char* text);		// in pixels, with the current text style
int  textheight(const char* text);

// ---------------------------------------------------------------------------
// Keyboard (extension, not part of BGI)
// ---------------------------------------------------------------------------

// True while the key (a Windows virtual-key code such as VK_UP or 'W') is held
// down and the game window has focus. Key presses in other windows are ignored.
bool iskeydown(int virtual_key);
