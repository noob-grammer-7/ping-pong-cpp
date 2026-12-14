// Ping-Pong: a two-player table game for Windows.
//
// How the program is organised:
//   - main() opens the window and runs a small state machine of screens.
//   - Each screen (main menu, level select, how to play, match) runs its own
//     frame loop and returns the screen to show next. Screens never call each
//     other directly, so going back and forth never grows the call stack.
//   - A frame is always: read input -> update -> draw -> delay(FRAME_MS).

#include "bgi/graphics.h"
#include <cstdlib>
#include <random>
#include <string>
#include <vector>
#include <windows.h> // virtual-key codes (VK_UP, VK_RETURN, ...)

namespace
{

	// ===========================================================================
	// Settings
	// ===========================================================================

	// Window and timing
	const int SCREEN_W = 1024;
	const int SCREEN_H = 768;
	const int FRAME_MS = 16; // about 60 frames per second

	// Colors
	const int BG_COLOR = COLOR(14, 16, 24);
	const int FIELD_COLOR = COLOR(22, 27, 40);
	const int PANEL_COLOR = COLOR(30, 36, 54);
	const int NET_COLOR = COLOR(48, 56, 78);
	const int WALL_COLOR = COLOR(46, 204, 113); // walls, obstacles and menu highlight
	const int TEXT_COLOR = COLOR(236, 240, 245);
	const int MUTED_COLOR = COLOR(130, 140, 165);
	const int BALL_COLOR = COLOR(250, 250, 250);
	const int P1_COLOR = COLOR(235, 77, 75);  // red
	const int P2_COLOR = COLOR(72, 136, 240); // blue

	// Table layout. The score bar sits on top; the table fills the rest.
	const int HUD_H = 64;
	const int WALL = 16;				// thickness of walls and goal lines
	const int FIELD_TOP = HUD_H + WALL; // playable area, inside the walls
	const int FIELD_BOTTOM = SCREEN_H - WALL;
	const int FIELD_LEFT = WALL;
	const int FIELD_RIGHT = SCREEN_W - WALL;
	const int CENTER_X = SCREEN_W / 2;
	const int CENTER_Y = (FIELD_TOP + FIELD_BOTTOM) / 2;

	// Gameplay
	const int PADDLE_W = 16;
	const int PADDLE_H = 96;
	const int PADDLE_SPEED = 9;	  // pixels per frame
	const int PADDLE_MARGIN = 32; // gap between a paddle and its goal line
	const int BALL_SIZE = 16;
	const int BALL_START_SPEED = 7; // pixels per frame
	const int BALL_MAX_SPEED = 14;	// stays below PADDLE_W + BALL_SIZE, so the ball can't skip through a paddle
	const int HITS_PER_SPEEDUP = 2; // the ball gets faster every 2 paddle hits
	const int WINNING_SCORE = 5;
	const int COUNTDOWN_STEP = 50; // frames each countdown number is shown
	const int SERVE_FRAMES = 45;   // pause after a point before the next serve

	// ===========================================================================
	// Basic types
	// ===========================================================================

	struct Rect
	{
		int x, y, w, h;

		int right() const { return x + w; }
		int bottom() const { return y + h; }
		int center_y() const { return y + h / 2; }

		bool overlaps(const Rect &o) const
		{
			return x < o.right() && o.x < right() && y < o.bottom() && o.y < bottom();
		}
	};

	struct Level
	{
		const char *name;
		const char *description;
		std::vector<Rect> obstacles;
	};

	const std::vector<Level> LEVELS = {
		{"Easy", "An open table.", {}},
		{"Moderate", "A block in the middle of the table.", {{CENTER_X - WALL / 2, CENTER_Y - 64, WALL, 128}}},
		{"Hard", "Walls at the top and bottom of the net. Aim for the gap.", {{CENTER_X - WALL / 2, FIELD_TOP, WALL, 160}, {CENTER_X - WALL / 2, FIELD_BOTTOM - 160, WALL, 160}}},
	};

	enum class Screen
	{
		MainMenu,
		LevelSelect,
		HowToPlay,
		Match,
		Exit
	};

	std::mt19937 rng{std::random_device{}()};

	int random_int(int low, int high)
	{
		return std::uniform_int_distribution<int>(low, high)(rng);
	}

	// ===========================================================================
	// Input
	// ===========================================================================

	// Keeps this frame's and last frame's key states, so menus can react to a
	// single key press (pressed) while paddles react to a key being held (held).
	class Input
	{
		bool now[256] = {};
		bool before[256] = {};

	public:
		// Call once at the start of every frame.
		void update()
		{
			for (int vk = 1; vk < 256; vk++)
			{
				before[vk] = now[vk];
				now[vk] = iskeydown(vk);
			}
		}

		bool held(int vk) const { return now[vk]; }
		bool pressed(int vk) const { return now[vk] && !before[vk]; }
	};

	// ===========================================================================
	// Drawing helpers
	// ===========================================================================

	void fill_rect(int x, int y, int w, int h, int color)
	{
		setfillstyle(SOLID_FILL, color);
		bar(x, y, x + w - 1, y + h - 1);
	}

	void fill_rect(const Rect &r, int color)
	{
		fill_rect(r.x, r.y, r.w, r.h, color);
	}

	// Draws text whose vertical center is at y. align is LEFT_TEXT, CENTER_TEXT or RIGHT_TEXT.
	void draw_text(int x, int y, const std::string &text, int size, int color,
				   bool bold = false, int align = CENTER_TEXT)
	{
		settextstyle(bold ? BOLD_FONT : SANS_SERIF_FONT, HORIZ_DIR, size);
		settextjustify(align, CENTER_TEXT);
		setcolor(color);
		outtextxy(x, y, text.c_str());
	}

	int text_width(const std::string &text, int size, bool bold = false)
	{
		settextstyle(bold ? BOLD_FONT : SANS_SERIF_FONT, HORIZ_DIR, size);
		return textwidth(text.c_str());
	}

	// A filled box with a thin colored border, centered on (cx, cy).
	void draw_panel(int cx, int cy, int w, int h, int border_color)
	{
		fill_rect(cx - w / 2, cy - h / 2, w, h, PANEL_COLOR);
		setcolor(border_color);
		setlinestyle(SOLID_LINE, 0, 2);
		rectangle(cx - w / 2, cy - h / 2, cx + w / 2, cy + h / 2);
	}

	// Key help shown at the bottom of menu screens.
	void draw_footer(const std::string &text)
	{
		draw_text(CENTER_X, SCREEN_H - 40, text, 2, MUTED_COLOR);
	}

	// The game title with a paddle on each side.
	void draw_title(int y)
	{
		const std::string title = "PING PONG";
		int half = text_width(title, 9, true) / 2;

		draw_text(CENTER_X, y, title, 9, TEXT_COLOR, true);
		fill_rect(CENTER_X - half - 56, y - 40, PADDLE_W, 80, P1_COLOR);
		fill_rect(CENTER_X + half + 40, y - 40, PADDLE_W, 80, P2_COLOR);

		setcolor(BALL_COLOR);
		setfillstyle(SOLID_FILL, BALL_COLOR);
		fillellipse(CENTER_X - half - 22, y - 30, 7, 7);
	}

	// ===========================================================================
	// Menus
	// ===========================================================================

	struct MenuItem
	{
		std::string label;
		std::string hint; // shown under the menu while the item is selected
	};

	// Shows a vertical menu until the player picks an item with Enter (returns its
	// index) or presses Esc (returns -1, only if can_go_back is true).
	// `selected` keeps the highlight between visits.
	int run_menu(Input &input, const std::string &heading, const std::vector<MenuItem> &items,
				 int &selected, bool can_go_back)
	{
		const int count = static_cast<int>(items.size());
		const int first_y = 340; // center of the first item
		const int spacing = 60;
		const int item_w = 340;
		const int item_h = 48;

		for (;;)
		{
			input.update();

			// Up and Down wrap around the ends of the list.
			if (input.pressed(VK_UP))
				selected = (selected + count - 1) % count;
			if (input.pressed(VK_DOWN))
				selected = (selected + 1) % count;
			if (input.pressed(VK_RETURN))
				return selected;
			if (input.pressed(VK_ESCAPE) && can_go_back)
				return -1;

			cleardevice();
			draw_title(150);
			draw_text(CENTER_X, 250, heading, 2, MUTED_COLOR);

			for (int i = 0; i < count; i++)
			{
				int y = first_y + i * spacing;
				if (i == selected)
				{
					fill_rect(CENTER_X - item_w / 2, y - item_h / 2, item_w, item_h, WALL_COLOR);
					draw_text(CENTER_X, y, items[i].label, 2, BG_COLOR, true);
				}
				else
				{
					draw_text(CENTER_X, y, items[i].label, 2, TEXT_COLOR);
				}
			}

			draw_text(CENTER_X, first_y + count * spacing, items[selected].hint, 2, MUTED_COLOR);
			draw_footer(can_go_back ? "Up / Down   move          Enter   select          Esc   back"
									: "Up / Down   move          Enter   select");
			delay(FRAME_MS);
		}
	}

	Screen main_menu(Input &input, int &level)
	{
		static int selected = 0;
		const std::vector<MenuItem> items = {
			{"Quick play", "Start a match on the Easy table."},
			{"Choose level", "Pick Easy, Moderate or Hard."},
			{"How to play", "Controls and rules."},
			{"Exit", "Close the game."},
		};

		switch (run_menu(input, "A two-player table game", items, selected, false))
		{
		case 0:
			level = 0;
			return Screen::Match;
		case 1:
			return Screen::LevelSelect;
		case 2:
			return Screen::HowToPlay;
		default:
			return Screen::Exit;
		}
	}

	Screen level_select(Input &input, int &level)
	{
		static int selected = 0;
		std::vector<MenuItem> items;
		for (const Level &l : LEVELS)
			items.push_back({l.name, l.description});
		items.push_back({"Back", "Return to the main menu."});

		int choice = run_menu(input, "Choose a level", items, selected, true);
		if (choice < 0 || choice >= static_cast<int>(LEVELS.size()))
			return Screen::MainMenu;

		level = choice;
		return Screen::Match;
	}

	// ===========================================================================
	// How to play
	// ===========================================================================

	void draw_player_card(int cx, const std::string &name, int color,
						  const std::string &side, const std::string &up, const std::string &down)
	{
		const int cy = 330;
		draw_panel(cx, cy, 380, 190, color);
		fill_rect(cx - 160, cy - 48, PADDLE_W, PADDLE_H, color);

		int x = cx - 120;
		draw_text(x, cy - 60, name, 3, color, true, LEFT_TEXT);
		draw_text(x, cy - 24, side, 2, MUTED_COLOR, false, LEFT_TEXT);
		draw_text(x, cy + 14, "Up:  " + up, 2, TEXT_COLOR, false, LEFT_TEXT);
		draw_text(x, cy + 50, "Down:  " + down, 2, TEXT_COLOR, false, LEFT_TEXT);
	}

	Screen how_to_play(Input &input)
	{
		const std::vector<std::string> rules = {
			"The first player to score " + std::to_string(WINNING_SCORE) + " points wins.",
			"You score when the ball reaches the other player's goal line.",
			"Where the ball hits your paddle changes its angle.",
			"The ball speeds up as a rally goes on.",
			"During a match, press P to pause and Esc to go back to the menu.",
		};

		for (;;)
		{
			input.update();
			if (input.pressed(VK_RETURN) || input.pressed(VK_ESCAPE))
				return Screen::MainMenu;

			cleardevice();
			draw_text(CENTER_X, 110, "HOW TO PLAY", 6, TEXT_COLOR, true);

			draw_player_card(CENTER_X - 200, "PLAYER 1", P1_COLOR, "Red paddle, left side", "W  or  Tab", "S  or  Left Ctrl");
			draw_player_card(CENTER_X + 200, "PLAYER 2", P2_COLOR, "Blue paddle, right side", "Up Arrow", "Down Arrow");

			draw_text(CENTER_X - 390, 470, "RULES", 2, WALL_COLOR, true, LEFT_TEXT);
			for (size_t i = 0; i < rules.size(); i++)
				draw_text(CENTER_X - 390, 510 + static_cast<int>(i) * 34, "-   " + rules[i], 2, TEXT_COLOR, false, LEFT_TEXT);

			draw_footer("Enter or Esc   back");
			delay(FRAME_MS);
		}
	}

	// ===========================================================================
	// Match
	// ===========================================================================

	class Match
	{
	public:
		explicit Match(const Level &level) : level(level) { restart(); }

		// Advances the match by one frame. Returns false when the player leaves
		// for the main menu.
		bool update(const Input &input);
		void draw() const;

	private:
		enum class Phase
		{
			Countdown,
			Serve,
			Play,
			Paused,
			GameOver
		};

		const Level &level;
		Phase phase = Phase::Countdown;
		int timer = 0; // frames left in Countdown or Serve

		Rect left_paddle{};
		Rect right_paddle{};
		Rect ball{};
		int vx = 0, vy = 0; // ball velocity, pixels per frame
		int speed = BALL_START_SPEED;
		int hits = 0; // paddle hits in the current rally

		int left_score = 0, right_score = 0;
		int last_scorer = 0; // 1 or 2; 0 before the first point

		void restart();
		void place_ball_for_serve();
		void serve(int direction); // -1 = towards player 1, +1 = towards player 2
		void move_paddles(const Input &input);
		void move_ball();
		void bounce_off_paddle(const Rect &paddle, int direction);
		void bounce_off_side(const Rect &paddle);
		void push_ball(Rect &paddle, int dy);
		void point_to(int player);
	};

	void Match::restart()
	{
		left_paddle = {FIELD_LEFT + PADDLE_MARGIN, CENTER_Y - PADDLE_H / 2, PADDLE_W, PADDLE_H};
		right_paddle = {FIELD_RIGHT - PADDLE_MARGIN - PADDLE_W, CENTER_Y - PADDLE_H / 2, PADDLE_W, PADDLE_H};
		left_score = right_score = 0;
		last_scorer = 0;
		place_ball_for_serve();
		phase = Phase::Countdown;
		timer = 3 * COUNTDOWN_STEP;
	}

	// Puts the ball in the middle of the table, or just above the middle if an
	// obstacle is in the way (the Moderate level has a block in the center).
	void Match::place_ball_for_serve()
	{
		for (int offset : {0, -160, 160})
		{
			ball = {CENTER_X - BALL_SIZE / 2, CENTER_Y + offset - BALL_SIZE / 2, BALL_SIZE, BALL_SIZE};
			bool blocked = false;
			for (const Rect &r : level.obstacles)
				if (ball.overlaps(r))
					blocked = true;
			if (!blocked)
				return;
		}
	}

	void Match::serve(int direction)
	{
		speed = BALL_START_SPEED;
		hits = 0;
		vx = direction * speed;
		vy = random_int(3, 5) * (random_int(0, 1) ? 1 : -1);
		phase = Phase::Play;
	}

	bool Match::update(const Input &input)
	{
		if (input.pressed(VK_ESCAPE))
			return false;

		switch (phase)
		{
		case Phase::Countdown:
			if (--timer <= 0)
				serve(random_int(0, 1) ? 1 : -1);
			break;

		case Phase::Serve:
			move_paddles(input);
			// The ball goes towards the player who just lost the point.
			if (--timer <= 0)
				serve(last_scorer == 1 ? 1 : -1);
			if (input.pressed('P'))
				phase = Phase::Paused;
			break;

		case Phase::Play:
			move_paddles(input);
			move_ball();
			if (input.pressed('P'))
				phase = Phase::Paused;
			break;

		case Phase::Paused:
			if (input.pressed('P'))
				phase = (timer > 0) ? Phase::Serve : Phase::Play;
			break;

		case Phase::GameOver:
			if (input.pressed(VK_RETURN))
				restart();
			break;
		}
		return true;
	}

	void Match::move_paddles(const Input &input)
	{
		struct Control
		{
			Rect &paddle;
			bool up;
			bool down;
		};
		Control controls[] = {
			{left_paddle, input.held('W') || input.held(VK_TAB), input.held('S') || input.held(VK_LCONTROL)},
			{right_paddle, input.held(VK_UP), input.held(VK_DOWN)},
		};

		for (Control &c : controls)
		{
			int dy = 0;
			if (c.up)
				dy -= PADDLE_SPEED;
			if (c.down)
				dy += PADDLE_SPEED;

			c.paddle.y += dy;
			if (c.paddle.y < FIELD_TOP)
				c.paddle.y = FIELD_TOP;
			if (c.paddle.bottom() > FIELD_BOTTOM)
				c.paddle.y = FIELD_BOTTOM - c.paddle.h;

			if (dy != 0 && phase == Phase::Play && c.paddle.overlaps(ball))
				push_ball(c.paddle, dy);
		}
	}

	// A paddle that moves into the side of the ball pushes it out of the way and
	// knocks it in the direction the paddle is moving. If the ball is pinned
	// against a wall, the paddle stops at the ball instead of going through it.
	void Match::push_ball(Rect &paddle, int dy)
	{
		if (dy < 0)
		{
			ball.y = paddle.y - BALL_SIZE;
			vy = -std::abs(vy);
			if (ball.y < FIELD_TOP)
			{
				ball.y = FIELD_TOP;
				paddle.y = ball.bottom();
			}
		}
		else
		{
			ball.y = paddle.bottom();
			vy = std::abs(vy);
			if (ball.bottom() > FIELD_BOTTOM)
			{
				ball.y = FIELD_BOTTOM - BALL_SIZE;
				paddle.y = ball.y - paddle.h;
			}
		}
	}

	// Moves the ball one axis at a time, so it is always clear which side of a
	// wall or paddle it hit: an x collision bounces it sideways, a y collision
	// bounces it up or down.
	void Match::move_ball()
	{
		// --- Horizontal movement: paddles, obstacles and goals ---
		int old_x = ball.x;
		ball.x += vx;

		// The ball never starts a move inside a paddle, so if it overlaps one
		// now it ran into the paddle's front face (or, in theory, its back).
		// Only the front face returns the ball: a ball that has already gone
		// past the face can't be "saved" from behind.
		if (ball.overlaps(left_paddle))
		{
			if (old_x >= left_paddle.right())
				bounce_off_paddle(left_paddle, +1);
			else
				bounce_off_side(left_paddle);
		}
		if (ball.overlaps(right_paddle))
		{
			if (old_x + BALL_SIZE <= right_paddle.x)
				bounce_off_paddle(right_paddle, -1);
			else
				bounce_off_side(right_paddle);
		}

		for (const Rect &r : level.obstacles)
		{
			if (ball.overlaps(r))
			{
				ball.x = (vx > 0) ? r.x - BALL_SIZE : r.right();
				vx = -vx;
			}
		}

		if (ball.x <= FIELD_LEFT)
		{
			point_to(2);
			return;
		}
		if (ball.right() >= FIELD_RIGHT)
		{
			point_to(1);
			return;
		}

		// --- Vertical movement: top/bottom walls and obstacles ---
		ball.y += vy;

		if (ball.y < FIELD_TOP)
		{
			ball.y = FIELD_TOP;
			vy = -vy;
		}
		if (ball.bottom() > FIELD_BOTTOM)
		{
			ball.y = FIELD_BOTTOM - BALL_SIZE;
			vy = -vy;
		}

		for (const Rect &r : level.obstacles)
		{
			if (ball.overlaps(r))
			{
				ball.y = (vy > 0) ? r.y - BALL_SIZE : r.bottom();
				vy = -vy;
			}
		}

		// The top and bottom edges of the paddles. A ball that has already gone
		// past a paddle's face and lands on its edge bounces up or down off it
		// (and usually goes on into the goal) instead of passing through it.
		for (const Rect *p : {&left_paddle, &right_paddle})
		{
			if (ball.overlaps(*p))
			{
				ball.y = (vy > 0) ? p->y - BALL_SIZE : p->bottom();
				vy = -vy;
			}
		}
	}

	// Pushes the ball back out of a paddle it ran into without hitting the front
	// face, and reverses its horizontal direction.
	void Match::bounce_off_side(const Rect &paddle)
	{
		ball.x = (vx > 0) ? paddle.x - BALL_SIZE : paddle.right();
		vx = -vx;
	}

	// Sends the ball back the other way. Hitting the ball with the middle of the
	// paddle sends it nearly straight; the ends send it at a steep angle.
	void Match::bounce_off_paddle(const Rect &paddle, int direction)
	{
		ball.x = (direction > 0) ? paddle.right() : paddle.x - BALL_SIZE;

		hits++;
		if (hits % HITS_PER_SPEEDUP == 0 && speed < BALL_MAX_SPEED)
			speed++;

		// -1.0 (top edge of the paddle) ... +1.0 (bottom edge)
		double offset = double(ball.center_y() - paddle.center_y()) / (PADDLE_H / 2 + BALL_SIZE / 2);
		vx = direction * speed;
		vy = static_cast<int>(offset * speed);
		if (vy == 0)
			vy = (offset < 0) ? -1 : 1; // never perfectly flat, to avoid endless rallies
	}

	void Match::point_to(int player)
	{
		int &score = (player == 1) ? left_score : right_score;
		score++;
		last_scorer = player;

		if (score >= WINNING_SCORE)
		{
			phase = Phase::GameOver;
			return;
		}
		place_ball_for_serve();
		phase = Phase::Serve;
		timer = SERVE_FRAMES;
	}

	// --- Drawing ---------------------------------------------------------------

	// One player's side of the score bar: name, then a dot per point.
	void draw_score(int score, int color, const std::string &name, bool left_side)
	{
		const int y = HUD_H / 2;
		int name_w = text_width(name, 2, true);
		int dots_x = left_side ? 32 + name_w + 24 : SCREEN_W - 32 - name_w - 24;
		int step = left_side ? 22 : -22;

		draw_text(left_side ? 32 : SCREEN_W - 32, y, name, 2, color, true, left_side ? LEFT_TEXT : RIGHT_TEXT);

		for (int i = 0; i < WINNING_SCORE; i++)
		{
			int x = dots_x + i * step;
			if (i < score)
			{
				setcolor(color);
				setfillstyle(SOLID_FILL, color);
				fillellipse(x, y, 7, 7);
			}
			else
			{
				setcolor(NET_COLOR);
				setlinestyle(SOLID_LINE, 0, 2);
				circle(x, y, 6);
			}
		}
	}

	void Match::draw() const
	{
		cleardevice();

		// Score bar
		draw_score(left_score, P1_COLOR, "PLAYER 1", true);
		draw_score(right_score, P2_COLOR, "PLAYER 2", false);
		draw_text(CENTER_X, 22, level.name, 2, TEXT_COLOR, true);
		draw_text(CENTER_X, 46, "P  pause      Esc  menu", 1, MUTED_COLOR);

		// Table: surface, net, walls, goal lines (in the color of the player who defends them)
		fill_rect(0, HUD_H, SCREEN_W, SCREEN_H - HUD_H, FIELD_COLOR);
		for (int y = FIELD_TOP + 8; y < FIELD_BOTTOM; y += 32)
			fill_rect(CENTER_X - 2, y, 4, 16, NET_COLOR);
		fill_rect(0, HUD_H, SCREEN_W, WALL, WALL_COLOR);
		fill_rect(0, FIELD_BOTTOM, SCREEN_W, WALL, WALL_COLOR);
		fill_rect(0, FIELD_TOP, WALL, FIELD_BOTTOM - FIELD_TOP, P1_COLOR);
		fill_rect(FIELD_RIGHT, FIELD_TOP, WALL, FIELD_BOTTOM - FIELD_TOP, P2_COLOR);
		for (const Rect &r : level.obstacles)
			fill_rect(r, WALL_COLOR);

		// Paddles and ball
		fill_rect(left_paddle, P1_COLOR);
		fill_rect(right_paddle, P2_COLOR);
		if (phase != Phase::GameOver)
		{
			setcolor(BALL_COLOR);
			setfillstyle(SOLID_FILL, BALL_COLOR);
			fillellipse(ball.x + BALL_SIZE / 2, ball.center_y(), BALL_SIZE / 2, BALL_SIZE / 2);
		}

		// Overlays
		switch (phase)
		{
		case Phase::Countdown:
			draw_panel(CENTER_X, CENTER_Y, 220, 180, WALL_COLOR);
			draw_text(CENTER_X, CENTER_Y - 50, "GET READY", 1, MUTED_COLOR, true);
			draw_text(CENTER_X, CENTER_Y + 14, std::to_string(timer / COUNTDOWN_STEP + 1), 10, TEXT_COLOR, true);
			break;

		case Phase::Serve:
			draw_text(CENTER_X, FIELD_TOP + 40, last_scorer == 1 ? "Point to Player 1" : "Point to Player 2",
					  2, last_scorer == 1 ? P1_COLOR : P2_COLOR, true);
			break;

		case Phase::Paused:
			draw_panel(CENTER_X, CENTER_Y, 400, 160, WALL_COLOR);
			draw_text(CENTER_X, CENTER_Y - 24, "PAUSED", 5, TEXT_COLOR, true);
			draw_text(CENTER_X, CENTER_Y + 40, "P  resume        Esc  main menu", 2, MUTED_COLOR);
			break;

		case Phase::GameOver:
		{
			int color = (last_scorer == 1) ? P1_COLOR : P2_COLOR;
			draw_panel(CENTER_X, CENTER_Y, 520, 240, color);
			draw_text(CENTER_X, CENTER_Y - 60, last_scorer == 1 ? "PLAYER 1 WINS" : "PLAYER 2 WINS", 5, color, true);
			draw_text(CENTER_X, CENTER_Y + 4, std::to_string(left_score) + "  -  " + std::to_string(right_score),
					  4, TEXT_COLOR, true);
			draw_text(CENTER_X, CENTER_Y + 74, "Enter  play again        Esc  main menu", 2, MUTED_COLOR);
			break;
		}

		case Phase::Play:
			break;
		}
	}

	Screen play_match(Input &input, int level)
	{
		Match match(LEVELS[level]);
		for (;;)
		{
			input.update();
			if (!match.update(input))
				return Screen::MainMenu;
			match.draw();
			delay(FRAME_MS);
		}
	}

} // namespace

// ===========================================================================
// Entry point
// ===========================================================================

int main()
{
	initwindow(SCREEN_W, SCREEN_H, "Ping-Pong");
	setbkcolor(BG_COLOR);

	Input input;
	Screen screen = Screen::MainMenu;
	int level = 0; // index into LEVELS

	while (screen != Screen::Exit)
	{
		switch (screen)
		{
		case Screen::MainMenu:
			screen = main_menu(input, level);
			break;
		case Screen::LevelSelect:
			screen = level_select(input, level);
			break;
		case Screen::HowToPlay:
			screen = how_to_play(input);
			break;
		case Screen::Match:
			screen = play_match(input, level);
			break;
		case Screen::Exit:
			break;
		}
	}

	closegraph();
	return 0;
}
