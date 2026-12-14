// Minimal BGI-style graphics for Windows, built on GDI.
//
// Implements only the part of the classic Borland BGI / WinBGIm API that this
// game uses, so the project builds with any modern MinGW-w64 g++ and needs no
// third-party graphics library.
//
// Drawing goes to an off-screen buffer. The buffer is shown in the window each
// time delay() is called, which gives flicker-free frames.
#pragma once

enum colors {
	BLACK, BLUE, GREEN, CYAN, RED, MAGENTA, BROWN, LIGHTGRAY,
	DARKGRAY, LIGHTBLUE, LIGHTGREEN, LIGHTCYAN, LIGHTRED, LIGHTMAGENTA, YELLOW, WHITE
};

enum fill_styles { EMPTY_FILL, SOLID_FILL };

enum line_styles { SOLID_LINE, DOTTED_LINE, CENTER_LINE, DASHED_LINE };

enum font_names {
	DEFAULT_FONT, TRIPLEX_FONT, SMALL_FONT, SANS_SERIF_FONT, GOTHIC_FONT, SCRIPT_FONT,
	SIMPLEX_FONT, TRIPLEX_SCR_FONT, COMPLEX_FONT, EUROPEAN_FONT, BOLD_FONT
};

enum text_directions { HORIZ_DIR, VERT_DIR };

// Window
int  initwindow(int width, int height, const char* title = "Windows BGI");
void closegraph();
void cleardevice();
void delay(int milliseconds);		// shows the current frame, then sleeps

// Drawing state
void setcolor(int color);			// outline and text color
void setfillstyle(int pattern, int color);
void setlinestyle(int linestyle, unsigned pattern, int thickness);
void settextstyle(int font, int direction, int charsize);

// Drawing
void bar(int left, int top, int right, int bottom);			// filled, no outline
void rectangle(int left, int top, int right, int bottom);	// outline only
void circle(int x, int y, int radius);						// outline only
void outtextxy(int x, int y, const char* text);
