#if __has_include(<ncurses.h>)
#include <ncurses.h>
#else
#include <curses.h>
#endif
#include <array>
#include <cstdlib>
#include <ctime>
#include <csignal>
#include <chrono>

static void on_signal(int) { endwin(); std::exit(1); }

// Screen indices: borders at 0 and WIDTH / HEIGHT.
// Total drawn cells: (WIDTH+1) x (HEIGHT+1) = 21 x 11.
// Interior playable cells: 1..WIDTH-1 x 1..HEIGHT-1 = 19 x 9.
constexpr int WIDTH  = 20;   // rightmost border column index
constexpr int HEIGHT = 10;   // bottom border row index

constexpr int GW = WIDTH  - 1;   // interior width  (19)
constexpr int GH = HEIGHT - 1;   // interior height (9)

// Grid values: 0=empty, -1=apple, >0=snake (higher = closer to head)
using Grid = std::array<std::array<int, GW>, GH>;

enum class Dir { Up, Down, Left, Right };

static Dir turn_left(Dir d) {
    switch (d) {
        case Dir::Up:    return Dir::Left;
        case Dir::Left:  return Dir::Down;
        case Dir::Down:  return Dir::Right;
        case Dir::Right: return Dir::Up;
    }
    return d;
}
static Dir turn_right(Dir d) {
    switch (d) {
        case Dir::Up:    return Dir::Right;
        case Dir::Right: return Dir::Down;
        case Dir::Down:  return Dir::Left;
        case Dir::Left:  return Dir::Up;
    }
    return d;
}

// Grid-local pos: (0,0) = top-left interior, maps to screen (1,1).
struct Pos { int x, y; };

static Pos step(Pos p, Dir d) {
    switch (d) {
        case Dir::Up:    return {p.x,     p.y - 1};
        case Dir::Down:  return {p.x,     p.y + 1};
        case Dir::Left:  return {p.x - 1, p.y    };
        case Dir::Right: return {p.x + 1, p.y    };
    }
    return p;
}

// True if p is inside the interior (otherwise it's a wall).
static bool in_interior(Pos p) {
    return p.x >= 0 && p.x < GW && p.y >= 0 && p.y < GH;
}

static Pos find_head(const Grid& g) {
    Pos best{0, 0};
    int best_v = 0;
    for (int y = 0; y < GH; ++y)
        for (int x = 0; x < GW; ++x)
            if (g[y][x] > best_v) { best_v = g[y][x]; best = {x, y}; }
    return best;
}

// Spawn apple on a random empty interior cell.
// Returns false if no empty cell exists (board full = win).
static bool spawn_apple(Grid& g) {
    int empties = 0;
    for (auto& row : g) for (int v : row) if (v == 0) ++empties;
    if (empties == 0) return false;

    int pick = std::rand() % empties;
    for (int y = 0; y < GH; ++y)
        for (int x = 0; x < GW; ++x)
            if (g[y][x] == 0 && pick-- == 0) { g[y][x] = -1; return true; }
    return true;   // unreachable
}

// Map arrow key to direction; false if key isn't an arrow.
static bool arrow_to_dir(int key, Dir& out) {
    switch (key) {
        case KEY_UP:    out = Dir::Up;    return true;
        case KEY_DOWN:  out = Dir::Down;  return true;
        case KEY_LEFT:  out = Dir::Left;  return true;
        case KEY_RIGHT: out = Dir::Right; return true;
    }
    return false;
}

// Reject 180° reversal.
static bool is_legal_turn(Dir cur, Dir next) {
    if (cur == Dir::Up    && next == Dir::Down)  return false;
    if (cur == Dir::Down  && next == Dir::Up)    return false;
    if (cur == Dir::Left  && next == Dir::Right) return false;
    if (cur == Dir::Right && next == Dir::Left)  return false;
    return true;
}

int main() {
    std::signal(SIGINT,  on_signal);
    std::signal(SIGTERM, on_signal);

    if (!initscr()) { fprintf(stderr, "no terminal\n"); return 1; }
    cbreak();
    noecho();
    keypad(stdscr, TRUE);
    curs_set(0);

    std::srand(std::time(nullptr));

    Grid grid{};   // all zeros

    // Initial length-2 snake, head facing away from tail.
    Pos head{5, 5};
    Pos tail{4, 5};
    grid[tail.y][tail.x] = 1;
    grid[head.y][head.x] = 2;

    Dir cur_dir  = Dir::Right;   // direction stepped on last tick
    Dir next_dir = cur_dir;      // buffered direction for upcoming tick

    spawn_apple(grid);

    using clock_t_ = std::chrono::steady_clock;
    constexpr auto TICK = std::chrono::milliseconds(120);
    // Prime into the past so the first loop iteration ticks (and draws) immediately.
    auto next_tick = clock_t_::now() - TICK;

    bool running = true;
    bool won     = false;
    int  score   = 0;

    while (running) {
        // ---- 1. Wait for a key OR the next tick deadline ----
        auto now  = clock_t_::now();
        auto wait = std::chrono::duration_cast<std::chrono::milliseconds>(
                        next_tick - now).count();
        timeout(wait > 0 ? static_cast<int>(wait) : 0);

        int key = getch();      // blocks up to `wait`, or returns on key

        timeout(0);             // subsequent drain calls are non-blocking
        while (key != ERR) {
            if (key == 'q' || key == 'Q') { running = false; break; }

            // Relative turns validated against committed direction.
            if (key == 'a' || key == 'A') next_dir = turn_left(cur_dir);
            if (key == 'd' || key == 'D') next_dir = turn_right(cur_dir);

            // Absolute arrows validated against committed direction.
            Dir want;
            if (arrow_to_dir(key, want) && is_legal_turn(cur_dir, want))
                next_dir = want;

            key = getch();
        }
        if (!running) break;

        // Woke early on a keypress: loop back and wait again.
        if (clock_t_::now() < next_tick) continue;

        // ---- 2. Tick ----
        next_tick += TICK;
        // Spiral-of-death guard: don't burst catch-up ticks after a stall.
        if (clock_t_::now() - next_tick > TICK * 3) next_tick = clock_t_::now();

        cur_dir = next_dir;

        Pos cur_head = find_head(grid);
        Pos nh = step(cur_head, cur_dir);

        if (!in_interior(nh)) { running = false; break; }

        int target = grid[nh.y][nh.x];
        bool eating = (target < 0);
        bool hit_snake = (target > 0);

        // Moving into the vacating tail is legal.
        if (hit_snake && target == 1 && !eating) hit_snake = false;
        if (hit_snake) { running = false; break; }

        // Shift body back one (skip on eat tick).
        if (!eating) {
            for (int y = 0; y < GH; ++y)
                for (int x = 0; x < GW; ++x)
                    if (grid[y][x] > 0) --grid[y][x];
        }

        // Insert new head above current max.
        int mx = 0;
        for (auto& row : grid) for (int v : row) if (v > mx) mx = v;
        grid[nh.y][nh.x] = mx + 1;

        if (eating) {
            ++score;
            if (!spawn_apple(grid)) { won = true; running = false; }
        }

        // ---- 3. Redraw (erase, not clear, to avoid flicker) ----
        erase();

        // Border: indices 0..WIDTH and 0..HEIGHT inclusive.
        for (int i = 0; i <= WIDTH; ++i) {
            mvaddch(0,      i, '#');
            mvaddch(HEIGHT, i, '#');
        }
        for (int i = 0; i <= HEIGHT; ++i) {
            mvaddch(i, 0,      '#');
            mvaddch(i, WIDTH,  '#');
        }

        // Interior: grid (x,y) -> screen (x+1, y+1)
        for (int y = 0; y < GH; ++y) {
            for (int x = 0; x < GW; ++x) {
                int v = grid[y][x];
                if (v < 0)       mvaddch(y + 1, x + 1, 'A');  // apple
                else if (v > 0)  mvaddch(y + 1, x + 1, 'o');  // snake
            }
        }

        // Score HUD below the board.
        mvprintw(HEIGHT + 1, 0, "Score: %d   (q to quit)", score);

        refresh();
    }

    // ---- 4. Final message ----
    if (won) {
        mvprintw(HEIGHT / 2, WIDTH / 2 - 4, "YOU WIN!");
    } else {
        mvprintw(HEIGHT / 2, WIDTH / 2 - 5, "GAME OVER");
    }
    mvprintw(HEIGHT / 2 + 1, WIDTH / 2 - 10, "Score: %d   Press any key", score);
    timeout(-1);            // block for the final keypress
    getch();

    endwin();
    return 0;
}