// Implementation of graphics.h on top of the Windows GDI API.
//
// The window runs on its own thread so the game can use a simple
// "draw, delay, repeat" loop without handling Windows messages itself.
// The game draws into a back buffer; delay() copies it to a front buffer,
// and the window thread paints the front buffer on screen.

#include "graphics.h"

#include <algorithm>
#include <string>
#include <windows.h>

#ifndef CREATE_WAITABLE_TIMER_HIGH_RESOLUTION
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 0x00000002
#endif

namespace
{

	// The 16 classic BGI colors.
	const COLORREF palette[16] = {
		RGB(0, 0, 0), RGB(0, 0, 168), RGB(0, 168, 0), RGB(0, 168, 168),
		RGB(168, 0, 0), RGB(168, 0, 168), RGB(168, 84, 0), RGB(168, 168, 168),
		RGB(84, 84, 84), RGB(84, 84, 252), RGB(84, 252, 84), RGB(84, 252, 252),
		RGB(252, 84, 84), RGB(252, 84, 252), RGB(252, 252, 84), RGB(252, 252, 252)};

	const UINT WM_BGI_CLOSE = WM_APP + 1; // sent by closegraph()

	// Window and buffers
	HWND window = nullptr;
	HANDLE ui_thread = nullptr;
	HANDLE window_ready = nullptr;
	HANDLE frame_timer = nullptr; // high-resolution timer used by delay()
	int width = 0, height = 0;
	std::string title;

	HDC back_dc = nullptr, front_dc = nullptr;
	HBITMAP back_bmp = nullptr, front_bmp = nullptr;
	CRITICAL_SECTION front_lock; // guards front_dc between the two threads

	// Drawing state
	int draw_color = WHITE, bk_color = BLACK;
	int fill_color = WHITE, fill_style = SOLID_FILL;
	int line_style = SOLID_LINE, line_thickness = 1;
	int font = DEFAULT_FONT, text_dir = HORIZ_DIR, char_size = 1;
	int justify_h = LEFT_TEXT, justify_v = TOP_TEXT;

	COLORREF to_rgb(int color)
	{
		if (color & 0x01000000)
			return static_cast<COLORREF>(color & 0x00FFFFFF); // COLOR(r,g,b)
		return palette[(color % 16 + 16) % 16];
	}

	LRESULT CALLBACK window_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
	{
		switch (msg)
		{
		case WM_PAINT:
		{
			PAINTSTRUCT ps;
			HDC dc = BeginPaint(hwnd, &ps);
			EnterCriticalSection(&front_lock);
			BitBlt(dc, 0, 0, width, height, front_dc, 0, 0, SRCCOPY);
			LeaveCriticalSection(&front_lock);
			EndPaint(hwnd, &ps);
			return 0;
		}
		case WM_ERASEBKGND: // the whole window is repainted, so skip erasing
			return 1;
		case WM_CLOSE: // the player closed the window
			ExitProcess(0);
		case WM_BGI_CLOSE:
			DestroyWindow(hwnd);
			return 0;
		case WM_DESTROY:
			PostQuitMessage(0);
			return 0;
		}
		return DefWindowProcA(hwnd, msg, wp, lp);
	}

	DWORD WINAPI ui_thread_main(LPVOID)
	{
		HINSTANCE inst = GetModuleHandleA(nullptr);

		WNDCLASSA wc = {};
		wc.lpfnWndProc = window_proc;
		wc.hInstance = inst;
		wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
		wc.hIcon = LoadIcon(nullptr, IDI_APPLICATION);
		wc.lpszClassName = "BGIWindow";
		RegisterClassA(&wc);

		// Fixed-size window whose client area is exactly width x height.
		DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
		RECT r = {0, 0, width, height};
		AdjustWindowRect(&r, style, FALSE);

		window = CreateWindowA("BGIWindow", title.c_str(), style,
							   CW_USEDEFAULT, CW_USEDEFAULT, r.right - r.left, r.bottom - r.top,
							   nullptr, nullptr, inst, nullptr);
		ShowWindow(window, SW_SHOW);
		SetForegroundWindow(window);
		SetEvent(window_ready);

		MSG msg;
		while (GetMessageA(&msg, nullptr, 0, 0) > 0)
		{
			TranslateMessage(&msg);
			DispatchMessageA(&msg);
		}
		return 0;
	}

	// Pen in the current color and thickness. Circles always draw solid in BGI.
	HPEN make_pen(bool use_line_style = true)
	{
		DWORD style = PS_SOLID;
		if (use_line_style)
		{
			if (line_style == DOTTED_LINE)
				style = PS_DOT;
			if (line_style == CENTER_LINE)
				style = PS_DASHDOT;
			if (line_style == DASHED_LINE)
				style = PS_DASH;
		}
		LOGBRUSH lb = {BS_SOLID, to_rgb(draw_color), 0};
		return ExtCreatePen(PS_GEOMETRIC | style | PS_ENDCAP_FLAT | PS_JOIN_MITER,
							std::max(1, line_thickness), &lb, 0, nullptr);
	}

	// Windows font for the current BGI text style. BGI fonts are stroked vector
	// fonts that Windows doesn't have, so each one maps to a similar TrueType font.
	HFONT make_font()
	{
		const char *face = "Segoe UI";
		int weight = FW_NORMAL;
		switch (font)
		{
		case TRIPLEX_FONT:
		case COMPLEX_FONT:
		case EUROPEAN_FONT:
			face = "Times New Roman";
			break;
		case TRIPLEX_SCR_FONT:
			face = "Georgia";
			break;
		case SCRIPT_FONT:
			face = "Segoe Script";
			break;
		case GOTHIC_FONT:
			face = "Old English Text MT";
			break;
		case DEFAULT_FONT:
			face = "Consolas";
			break;
		case BOLD_FONT:
			weight = FW_BOLD;
			break;
		default:
			break;
		}
		int angle = (text_dir == VERT_DIR) ? 900 : 0;
		int pixel_height = 8 + 8 * char_size; // charsize 1 = 16 px ... 10 = 88 px
		return CreateFontA(pixel_height, 0, angle, angle, weight, FALSE, FALSE, FALSE,
						   ANSI_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
						   DEFAULT_PITCH, face);
	}

	SIZE measure_text(const char *text)
	{
		SIZE size = {0, 0};
		HFONT f = make_font();
		HGDIOBJ old = SelectObject(back_dc, f);
		GetTextExtentPoint32A(back_dc, text, lstrlenA(text), &size);
		SelectObject(back_dc, old);
		DeleteObject(f);
		return size;
	}

} // namespace

// ---------------------------------------------------------------------------
// Window
// ---------------------------------------------------------------------------

int initwindow(int w, int h, const char *window_title)
{
	width = w;
	height = h;
	title = window_title ? window_title : "";

	InitializeCriticalSection(&front_lock);

	HDC screen = GetDC(nullptr);
	back_dc = CreateCompatibleDC(screen);
	front_dc = CreateCompatibleDC(screen);
	back_bmp = CreateCompatibleBitmap(screen, w, h);
	front_bmp = CreateCompatibleBitmap(screen, w, h);
	ReleaseDC(nullptr, screen);
	SelectObject(back_dc, back_bmp);
	SelectObject(front_dc, front_bmp);
	SetBkMode(back_dc, TRANSPARENT);
	cleardevice();
	delay(0);

	// Sleep() can be off by up to ~15 ms, which makes animation stutter.
	// A high-resolution timer (Windows 10 1803+) waits much more precisely.
	frame_timer = CreateWaitableTimerExW(nullptr, nullptr,
										 CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);

	window_ready = CreateEventA(nullptr, TRUE, FALSE, nullptr);
	ui_thread = CreateThread(nullptr, 0, ui_thread_main, nullptr, 0, nullptr);
	WaitForSingleObject(window_ready, INFINITE);
	return 0;
}

void closegraph()
{
	if (!window)
		return;
	PostMessageA(window, WM_BGI_CLOSE, 0, 0);
	WaitForSingleObject(ui_thread, INFINITE);
	CloseHandle(ui_thread);
	CloseHandle(window_ready);
	if (frame_timer)
		CloseHandle(frame_timer);
	window = nullptr;

	DeleteDC(back_dc);
	DeleteDC(front_dc);
	DeleteObject(back_bmp);
	DeleteObject(front_bmp);
	DeleteCriticalSection(&front_lock);
}

void cleardevice()
{
	RECT r = {0, 0, width, height};
	HBRUSH brush = CreateSolidBrush(to_rgb(bk_color));
	FillRect(back_dc, &r, brush);
	DeleteObject(brush);
}

void delay(int ms)
{
	// Present the finished frame.
	if (back_dc)
	{
		EnterCriticalSection(&front_lock);
		BitBlt(front_dc, 0, 0, width, height, back_dc, 0, 0, SRCCOPY);
		LeaveCriticalSection(&front_lock);
		if (window)
			InvalidateRect(window, nullptr, FALSE);
	}
	if (ms <= 0)
		return;

	if (frame_timer)
	{
		LARGE_INTEGER due;
		due.QuadPart = -10000LL * ms; // relative time, in 100 ns units
		if (SetWaitableTimer(frame_timer, &due, 0, nullptr, nullptr, FALSE))
		{
			WaitForSingleObject(frame_timer, INFINITE);
			return;
		}
	}
	Sleep(ms);
}

// ---------------------------------------------------------------------------
// Drawing state
// ---------------------------------------------------------------------------

void setcolor(int color) { draw_color = color; }
void setbkcolor(int color) { bk_color = color; }
void setfillstyle(int pattern, int color)
{
	fill_style = pattern;
	fill_color = color;
}
void setlinestyle(int style, unsigned, int thickness)
{
	line_style = style;
	line_thickness = thickness;
}
void settextstyle(int f, int dir, int size)
{
	font = f;
	text_dir = dir;
	char_size = std::max(1, size);
}
void settextjustify(int horiz, int vert)
{
	justify_h = horiz;
	justify_v = vert;
}

// ---------------------------------------------------------------------------
// Drawing
// ---------------------------------------------------------------------------

void bar(int left, int top, int right, int bottom)
{
	if (fill_style == EMPTY_FILL)
		return;
	// BGI coordinates are inclusive; Windows rectangles exclude the right/bottom edge.
	RECT r = {std::min(left, right), std::min(top, bottom),
			  std::max(left, right) + 1, std::max(top, bottom) + 1};
	HBRUSH brush = CreateSolidBrush(to_rgb(fill_color));
	FillRect(back_dc, &r, brush);
	DeleteObject(brush);
}

void rectangle(int left, int top, int right, int bottom)
{
	HPEN pen = make_pen();
	HGDIOBJ old_pen = SelectObject(back_dc, pen);
	HGDIOBJ old_brush = SelectObject(back_dc, GetStockObject(NULL_BRUSH));
	Rectangle(back_dc, left, top, right + 1, bottom + 1);
	SelectObject(back_dc, old_brush);
	SelectObject(back_dc, old_pen);
	DeleteObject(pen);
}

void circle(int x, int y, int radius)
{
	HPEN pen = make_pen(false);
	HGDIOBJ old_pen = SelectObject(back_dc, pen);
	HGDIOBJ old_brush = SelectObject(back_dc, GetStockObject(NULL_BRUSH));
	Ellipse(back_dc, x - radius, y - radius, x + radius + 1, y + radius + 1);
	SelectObject(back_dc, old_brush);
	SelectObject(back_dc, old_pen);
	DeleteObject(pen);
}

void fillellipse(int x, int y, int xradius, int yradius)
{
	HPEN pen = make_pen(false);
	HBRUSH brush = CreateSolidBrush(to_rgb(fill_color));
	HGDIOBJ old_pen = SelectObject(back_dc, pen);
	HGDIOBJ old_brush = SelectObject(back_dc, brush);
	Ellipse(back_dc, x - xradius, y - yradius, x + xradius + 1, y + yradius + 1);
	SelectObject(back_dc, old_brush);
	SelectObject(back_dc, old_pen);
	DeleteObject(brush);
	DeleteObject(pen);
}

void outtextxy(int x, int y, const char *text)
{
	UINT align = TA_TOP;
	if (justify_h == CENTER_TEXT)
		align |= TA_CENTER;
	else if (justify_h == RIGHT_TEXT)
		align |= TA_RIGHT;
	else
		align |= TA_LEFT;

	if (justify_v == BOTTOM_TEXT)
		y -= textheight(text);
	else if (justify_v == CENTER_TEXT)
		y -= textheight(text) / 2;

	HFONT f = make_font();
	HGDIOBJ old = SelectObject(back_dc, f);
	SetTextColor(back_dc, to_rgb(draw_color));
	SetTextAlign(back_dc, align);
	TextOutA(back_dc, x, y, text, lstrlenA(text));
	SelectObject(back_dc, old);
	DeleteObject(f);
}

int textwidth(const char *text) { return measure_text(text).cx; }
int textheight(const char *text) { return measure_text(text).cy; }

// ---------------------------------------------------------------------------
// Keyboard
// ---------------------------------------------------------------------------

bool iskeydown(int vk)
{
	if (!window || GetForegroundWindow() != window)
		return false;
	return (GetAsyncKeyState(vk) & 0x8000) != 0; // high bit = key is held down
}
