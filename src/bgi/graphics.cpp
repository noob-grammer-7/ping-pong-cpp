#include "graphics.h"

#include <windows.h>
#include <algorithm>
#include <string>

namespace {

const COLORREF palette[16] = {
	RGB(  0,   0,   0), RGB(  0,   0, 168), RGB(  0, 168,   0), RGB(  0, 168, 168),
	RGB(168,   0,   0), RGB(168,   0, 168), RGB(168,  84,   0), RGB(168, 168, 168),
	RGB( 84,  84,  84), RGB( 84,  84, 252), RGB( 84, 252,  84), RGB( 84, 252, 252),
	RGB(252,  84,  84), RGB(252,  84, 252), RGB(252, 252,  84), RGB(252, 252, 252)
};

const UINT WM_BGI_CLOSE = WM_APP + 1;

HWND     window      = nullptr;
HANDLE   ui_thread   = nullptr;
HANDLE   window_ready = nullptr;
int      width = 0, height = 0;
std::string title;

// back: what the game draws into. front: the last finished frame, shown on screen.
HDC      back_dc  = nullptr, front_dc  = nullptr;
HBITMAP  back_bmp = nullptr, front_bmp = nullptr;
CRITICAL_SECTION front_lock;

int draw_color = WHITE;
int fill_color = WHITE, fill_style = SOLID_FILL;
int line_style = SOLID_LINE, line_thickness = 1;
int font = DEFAULT_FONT, text_dir = HORIZ_DIR, char_size = 1;

COLORREF to_rgb(int color){
	return palette[(color % 16 + 16) % 16];
}

LRESULT CALLBACK window_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp){
	switch(msg){
	case WM_PAINT: {
		PAINTSTRUCT ps;
		HDC dc = BeginPaint(hwnd, &ps);
		EnterCriticalSection(&front_lock);
		BitBlt(dc, 0, 0, width, height, front_dc, 0, 0, SRCCOPY);
		LeaveCriticalSection(&front_lock);
		EndPaint(hwnd, &ps);
		return 0;
	}
	case WM_ERASEBKGND:
		return 1;
	case WM_CLOSE:				// the player closed the window
		ExitProcess(0);
	case WM_BGI_CLOSE:			// closegraph() was called
		DestroyWindow(hwnd);
		return 0;
	case WM_DESTROY:
		PostQuitMessage(0);
		return 0;
	}
	return DefWindowProcA(hwnd, msg, wp, lp);
}

// The window lives on its own thread so the game loop can run without
// pumping Windows messages itself.
DWORD WINAPI ui_thread_main(LPVOID){
	HINSTANCE inst = GetModuleHandleA(nullptr);

	WNDCLASSA wc = {};
	wc.lpfnWndProc   = window_proc;
	wc.hInstance     = inst;
	wc.hCursor       = LoadCursor(nullptr, IDC_ARROW);
	wc.lpszClassName = "BGIWindow";
	RegisterClassA(&wc);

	DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
	RECT r = { 0, 0, width, height };
	AdjustWindowRect(&r, style, FALSE);

	window = CreateWindowA("BGIWindow", title.c_str(), style,
		CW_USEDEFAULT, CW_USEDEFAULT, r.right - r.left, r.bottom - r.top,
		nullptr, nullptr, inst, nullptr);
	ShowWindow(window, SW_SHOW);
	SetForegroundWindow(window);
	SetEvent(window_ready);

	MSG msg;
	while(GetMessageA(&msg, nullptr, 0, 0) > 0){
		TranslateMessage(&msg);
		DispatchMessageA(&msg);
	}
	return 0;
}

// BGI circles use the line thickness but always draw solid, so they pass false.
HPEN make_pen(bool use_line_style = true){
	DWORD style = PS_SOLID;
	if(use_line_style){
		if(line_style == DOTTED_LINE)	style = PS_DOT;
		if(line_style == CENTER_LINE)	style = PS_DASHDOT;
		if(line_style == DASHED_LINE)	style = PS_DASH;
	}

	LOGBRUSH lb = { BS_SOLID, to_rgb(draw_color), 0 };
	return ExtCreatePen(PS_GEOMETRIC | style | PS_ENDCAP_FLAT | PS_JOIN_MITER,
		std::max(1, line_thickness), &lb, 0, nullptr);
}

const char* font_face(int f){
	switch(f){
	case TRIPLEX_FONT:
	case COMPLEX_FONT:
	case EUROPEAN_FONT:		return "Times New Roman";
	case TRIPLEX_SCR_FONT:	return "Georgia";
	case SCRIPT_FONT:		return "Segoe Script";
	case GOTHIC_FONT:		return "Old English Text MT";
	case BOLD_FONT:			return "Arial Black";
	case DEFAULT_FONT:		return "Consolas";
	default:				return "Arial";
	}
}

} // namespace

int initwindow(int w, int h, const char* window_title){
	width  = w;
	height = h;
	title  = window_title ? window_title : "";

	InitializeCriticalSection(&front_lock);

	HDC screen = GetDC(nullptr);
	back_dc   = CreateCompatibleDC(screen);
	front_dc  = CreateCompatibleDC(screen);
	back_bmp  = CreateCompatibleBitmap(screen, w, h);
	front_bmp = CreateCompatibleBitmap(screen, w, h);
	ReleaseDC(nullptr, screen);
	SelectObject(back_dc, back_bmp);
	SelectObject(front_dc, front_bmp);
	SetBkMode(back_dc, TRANSPARENT);
	cleardevice();
	delay(0);

	window_ready = CreateEventA(nullptr, TRUE, FALSE, nullptr);
	ui_thread = CreateThread(nullptr, 0, ui_thread_main, nullptr, 0, nullptr);
	WaitForSingleObject(window_ready, INFINITE);
	return 0;
}

void closegraph(){
	if(!window)	return;
	PostMessageA(window, WM_BGI_CLOSE, 0, 0);
	WaitForSingleObject(ui_thread, INFINITE);
	CloseHandle(ui_thread);
	CloseHandle(window_ready);
	window = nullptr;

	DeleteDC(back_dc);
	DeleteDC(front_dc);
	DeleteObject(back_bmp);
	DeleteObject(front_bmp);
	DeleteCriticalSection(&front_lock);
}

void cleardevice(){
	RECT r = { 0, 0, width, height };
	HBRUSH brush = CreateSolidBrush(to_rgb(BLACK));
	FillRect(back_dc, &r, brush);
	DeleteObject(brush);
}

void delay(int ms){
	if(back_dc){
		EnterCriticalSection(&front_lock);
		BitBlt(front_dc, 0, 0, width, height, back_dc, 0, 0, SRCCOPY);
		LeaveCriticalSection(&front_lock);
		if(window)	InvalidateRect(window, nullptr, FALSE);
	}
	if(ms > 0)	Sleep(ms);
}

void setcolor(int color)						{ draw_color = color; }
void setfillstyle(int pattern, int color)		{ fill_style = pattern; fill_color = color; }
void setlinestyle(int style, unsigned, int thickness){ line_style = style; line_thickness = thickness; }
void settextstyle(int f, int dir, int size)		{ font = f; text_dir = dir; char_size = std::max(1, size); }

void bar(int left, int top, int right, int bottom){
	if(fill_style == EMPTY_FILL)	return;
	RECT r = { std::min(left, right), std::min(top, bottom),
	           std::max(left, right) + 1, std::max(top, bottom) + 1 };
	HBRUSH brush = CreateSolidBrush(to_rgb(fill_color));
	FillRect(back_dc, &r, brush);
	DeleteObject(brush);
}

void rectangle(int left, int top, int right, int bottom){
	HPEN pen = make_pen();
	HGDIOBJ old_pen   = SelectObject(back_dc, pen);
	HGDIOBJ old_brush = SelectObject(back_dc, GetStockObject(NULL_BRUSH));
	Rectangle(back_dc, left, top, right + 1, bottom + 1);
	SelectObject(back_dc, old_brush);
	SelectObject(back_dc, old_pen);
	DeleteObject(pen);
}

void circle(int x, int y, int radius){
	HPEN pen = make_pen(false);
	HGDIOBJ old_pen   = SelectObject(back_dc, pen);
	HGDIOBJ old_brush = SelectObject(back_dc, GetStockObject(NULL_BRUSH));
	Ellipse(back_dc, x - radius, y - radius, x + radius + 1, y + radius + 1);
	SelectObject(back_dc, old_brush);
	SelectObject(back_dc, old_pen);
	DeleteObject(pen);
}

void outtextxy(int x, int y, const char* text){
	int angle = (text_dir == VERT_DIR) ? 900 : 0;
	HFONT f = CreateFontA(char_size * 11, 0, angle, angle, FW_NORMAL, FALSE, FALSE, FALSE,
		ANSI_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY,
		DEFAULT_PITCH, font_face(font));
	HGDIOBJ old = SelectObject(back_dc, f);
	SetTextColor(back_dc, to_rgb(draw_color));
	SetTextAlign(back_dc, TA_LEFT | TA_TOP);
	TextOutA(back_dc, x, y, text, lstrlenA(text));
	SelectObject(back_dc, old);
	DeleteObject(f);
}
