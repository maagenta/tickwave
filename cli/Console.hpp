#ifndef TICKWAVE_CLI_CONSOLE_HPP
#define TICKWAVE_CLI_CONSOLE_HPP

// The terminal: a prompt where lines are typed, a status line under it that is rewritten while
// the metronome plays, and the Alt keys (COMMANDS.md §11). macOS and Linux: it uses termios and
// ANSI escapes.
//
//     >mute.randomBars.percent 30        the prompt, with the line being typed
//     Playing · Bar 3 · Beat 2 · 120 BPM the status line
//
// What is printed goes above the two lines, which are drawn again below it. When the input is not
// a terminal (a pipe, a file) there is no prompt and no status line: it reads one command per
// line and prints plain lines, so the CLI can be scripted.

#include "Session.hpp"

#include <string>
#include <vector>

#include <termios.h>

namespace cli {

class Console {
public:
    Console();
    ~Console();
    Console(const Console&) = delete;
    Console& operator=(const Console&) = delete;

    // A prompt and a status line: input and output are both a terminal.
    bool interactive() const { return interactive_; }
    // The input is not a terminal and has ended. The metronome goes on: it plays until Ctrl+C or
    // its timer, as it does when launched with no input at all.
    bool eof() const { return eof_; }

    struct Input {
        enum class Kind { Line, Key, Quit } kind = Kind::Line;
        std::string line;  // Line: the command, as typed
        Key key{};         // Key: which one
    };

    // Waits up to `timeoutMs` for the user, and returns what they did.
    std::vector<Input> poll(int timeoutMs);

    // A line above the prompt.
    void print(const std::string& line);
    // What a key types: the command, shown at the prompt as if typed and entered. The line that was
    // being typed is kept and comes back under it.
    void echo(const std::string& command);
    void setStatus(const std::string& status);
    // Draws the prompt again if something left it undrawn.
    void refresh();
    // Takes the prompt and the status line off the screen.
    void finish();

private:
    void feed(std::vector<Input>& out);
    bool decodeEscape(std::size_t& i, std::vector<Input>& out);
    void type(char c);
    void draw();
    void clearLive();
    void redrawInput();
    void write(const std::string& text) const;
    int columns() const;
    std::string clip(const std::string& text) const;
    std::string moveToCursor() const;

    bool interactive_ = false;
    bool eof_ = false;
    termios saved_{};

    std::string bytes_;   // read and not decoded yet: an escape sequence may arrive in pieces
    std::string input_;   // the line being typed
    std::size_t cursor_ = 0;
    std::size_t scroll_ = 0;
    std::vector<std::string> history_;
    std::size_t historyPos_ = 0;
    std::string stash_;   // the line being typed, while the arrows walk through the history
    std::string status_;
    bool drawn_ = false;
};

}  // namespace cli

#endif  // TICKWAVE_CLI_CONSOLE_HPP
