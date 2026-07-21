#include <conio.h>
#include <windows.h>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <deque>
#include <iostream>
#include <random>
#include <string>
#include <vector>

#ifndef ENABLE_VIRTUAL_TERMINAL_PROCESSING
#define ENABLE_VIRTUAL_TERMINAL_PROCESSING 0x0004
#endif

namespace {

constexpr int kBoardWidth = 32;
constexpr int kBoardHeight = 18;
constexpr int kInitialLength = 4;
constexpr int kBaseFrameMs = 115;
constexpr int kFastestFrameMs = 45;

struct Point {
    int x = 0;
    int y = 0;

    bool operator==(const Point& other) const {
        return x == other.x && y == other.y;
    }
};

enum class Direction {
    Up,
    Down,
    Left,
    Right,
};

enum class Input {
    None,
    Up,
    Down,
    Left,
    Right,
    Pause,
    Restart,
    Quit,
};

class Terminal {
public:
    Terminal() {
        out_ = GetStdHandle(STD_OUTPUT_HANDLE);
        in_ = GetStdHandle(STD_INPUT_HANDLE);

        GetConsoleMode(in_, &original_input_mode_);
        GetConsoleMode(out_, &original_output_mode_);

        DWORD input_mode = original_input_mode_;
        input_mode &= ~(ENABLE_ECHO_INPUT | ENABLE_LINE_INPUT);
        SetConsoleMode(in_, input_mode);

        DWORD output_mode = original_output_mode_ | ENABLE_VIRTUAL_TERMINAL_PROCESSING;
        SetConsoleMode(out_, output_mode);

        std::cout << "\x1b[?25l";
    }

    ~Terminal() {
        std::cout << "\x1b[?25h\x1b[0m";
        SetConsoleMode(in_, original_input_mode_);
        SetConsoleMode(out_, original_output_mode_);
    }

    void clear() const {
        std::cout << "\x1b[2J\x1b[H";
    }

    void home() const {
        std::cout << "\x1b[H";
    }

private:
    HANDLE in_ = nullptr;
    HANDLE out_ = nullptr;
    DWORD original_input_mode_ = 0;
    DWORD original_output_mode_ = 0;
};

class SnakeGame {
public:
    SnakeGame()
        : rng_(std::random_device{}()) {
        reset();
    }

    void run() {
        Terminal terminal;
        terminal.clear();

        while (!quit_) {
            const auto frame_start = std::chrono::steady_clock::now();

            handle_input(read_input());

            if (!paused_ && !game_over_) {
                update();
            }

            render(terminal);

            const auto frame_ms = std::chrono::milliseconds(current_frame_ms());
            const auto elapsed = std::chrono::steady_clock::now() - frame_start;
            if (elapsed < frame_ms) {
                Sleep(static_cast<DWORD>(
                    std::chrono::duration_cast<std::chrono::milliseconds>(frame_ms - elapsed).count()));
            }
        }
    }

private:
    void reset() {
        snake_.clear();
        const int start_x = kBoardWidth / 2;
        const int start_y = kBoardHeight / 2;

        for (int i = 0; i < kInitialLength; ++i) {
            snake_.push_back({start_x - i, start_y});
        }

        direction_ = Direction::Right;
        pending_direction_ = Direction::Right;
        score_ = 0;
        game_over_ = false;
        paused_ = false;
        spawn_food();
    }

    Input read_input() {
        if (!_kbhit()) {
            return Input::None;
        }

        const int key = _getch();
        if (key == 0 || key == 224) {
            const int arrow = _getch();
            switch (arrow) {
                case 72: return Input::Up;
                case 80: return Input::Down;
                case 75: return Input::Left;
                case 77: return Input::Right;
                default: return Input::None;
            }
        }

        switch (key) {
            case 'w':
            case 'W': return Input::Up;
            case 's':
            case 'S': return Input::Down;
            case 'a':
            case 'A': return Input::Left;
            case 'd':
            case 'D': return Input::Right;
            case 'p':
            case 'P': return Input::Pause;
            case 'r':
            case 'R': return Input::Restart;
            case 'q':
            case 'Q':
            case 27: return Input::Quit;
            default: return Input::None;
        }
    }

    void handle_input(Input input) {
        switch (input) {
            case Input::Up:
                set_direction(Direction::Up);
                break;
            case Input::Down:
                set_direction(Direction::Down);
                break;
            case Input::Left:
                set_direction(Direction::Left);
                break;
            case Input::Right:
                set_direction(Direction::Right);
                break;
            case Input::Pause:
                if (!game_over_) {
                    paused_ = !paused_;
                }
                break;
            case Input::Restart:
                if (game_over_) {
                    reset();
                }
                break;
            case Input::Quit:
                quit_ = true;
                break;
            case Input::None:
                break;
        }
    }

    void set_direction(Direction next) {
        if (game_over_ || paused_ || is_opposite(direction_, next)) {
            return;
        }

        pending_direction_ = next;
    }

    bool is_opposite(Direction current, Direction next) const {
        return (current == Direction::Up && next == Direction::Down) ||
               (current == Direction::Down && next == Direction::Up) ||
               (current == Direction::Left && next == Direction::Right) ||
               (current == Direction::Right && next == Direction::Left);
    }

    void update() {
        direction_ = pending_direction_;

        Point next = snake_.front();
        switch (direction_) {
            case Direction::Up: --next.y; break;
            case Direction::Down: ++next.y; break;
            case Direction::Left: --next.x; break;
            case Direction::Right: ++next.x; break;
        }

        const bool ate_food = next == food_;
        Point tail = snake_.back();

        if (hit_wall(next) || hit_self(next, ate_food ? nullptr : &tail)) {
            game_over_ = true;
            return;
        }

        snake_.push_front(next);

        if (ate_food) {
            ++score_;
            spawn_food();
        } else {
            snake_.pop_back();
        }
    }

    bool hit_wall(Point point) const {
        return point.x < 0 || point.x >= kBoardWidth || point.y < 0 || point.y >= kBoardHeight;
    }

    bool hit_self(Point point, const Point* ignored_tail) const {
        return std::any_of(snake_.begin(), snake_.end(), [&](const Point& segment) {
            if (ignored_tail != nullptr && segment == *ignored_tail) {
                return false;
            }
            return segment == point;
        });
    }

    void spawn_food() {
        std::vector<Point> empty_cells;
        empty_cells.reserve(kBoardWidth * kBoardHeight - static_cast<int>(snake_.size()));

        for (int y = 0; y < kBoardHeight; ++y) {
            for (int x = 0; x < kBoardWidth; ++x) {
                Point candidate{x, y};
                if (std::find(snake_.begin(), snake_.end(), candidate) == snake_.end()) {
                    empty_cells.push_back(candidate);
                }
            }
        }

        if (empty_cells.empty()) {
            game_over_ = true;
            return;
        }

        std::uniform_int_distribution<std::size_t> dist(0, empty_cells.size() - 1);
        food_ = empty_cells[dist(rng_)];
    }

    int current_frame_ms() const {
        return std::max(kFastestFrameMs, kBaseFrameMs - score_ * 3);
    }

    void render(const Terminal& terminal) const {
        terminal.home();

        std::vector<std::string> board(kBoardHeight, std::string(kBoardWidth, ' '));
        board[food_.y][food_.x] = '*';

        for (std::size_t i = 0; i < snake_.size(); ++i) {
            const Point& segment = snake_[i];
            board[segment.y][segment.x] = i == 0 ? '@' : 'O';
        }

        std::cout << "Snake | Score: " << score_
                  << " | Speed: " << current_frame_ms() << "ms"
                  << " | WASD/arrows move, P pause, Q quit\n";

        std::cout << '+';
        for (int x = 0; x < kBoardWidth; ++x) {
            std::cout << '-';
        }
        std::cout << "+\n";

        for (const std::string& row : board) {
            std::cout << '|';
            for (char cell : row) {
                switch (cell) {
                    case '@': std::cout << "\x1b[92m@\x1b[0m"; break;
                    case 'O': std::cout << "\x1b[32mO\x1b[0m"; break;
                    case '*': std::cout << "\x1b[91m*\x1b[0m"; break;
                    default: std::cout << ' '; break;
                }
            }
            std::cout << "|\n";
        }

        std::cout << '+';
        for (int x = 0; x < kBoardWidth; ++x) {
            std::cout << '-';
        }
        std::cout << "+\n";

        if (game_over_) {
            std::cout << "Game over. Press R to restart or Q to quit.          \n";
        } else if (paused_) {
            std::cout << "Paused. Press P to resume.                         \n";
        } else {
            std::cout << "                                                     \n";
        }

        std::cout.flush();
    }

    std::deque<Point> snake_;
    Point food_;
    Direction direction_ = Direction::Right;
    Direction pending_direction_ = Direction::Right;
    int score_ = 0;
    bool paused_ = false;
    bool game_over_ = false;
    bool quit_ = false;
    std::mt19937 rng_;
};

}  // namespace

int main() {
    SnakeGame game;
    game.run();
    return 0;
}
