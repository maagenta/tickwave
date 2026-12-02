#include "Console.hpp"

#include <poll.h>
#include <sys/ioctl.h>
#include <unistd.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <thread>

namespace cli {

namespace {

// The key a Ctrl + letter is (COMMANDS.md §11): the byte the terminal sends is the letter minus 64.
// Ctrl is used because every terminal sends it as it is; Option on a Mac turns the key into another
// character (Option + 0 is `º`) unless the terminal is set to send Escape instead. The letters left
// out are taken: C, Z (the terminal), H, I, J, M (Backspace, Tab, Enter), A, E, K, U, W (the line)
// and D (end of input).
bool ctrlKey(char c, Key& key) {
    switch (c) {
        case 0x0f: key = Key::PlayStop; return true;      // Ctrl + O
        case 0x10: key = Key::PauseResume; return true;   // Ctrl + P
        case 0x14: key = Key::TapTempo; return true;      // Ctrl + T
        case 0x13: key = Key::Silence; return true;       // Ctrl + S
        case 0x06: key = Key::VolumeDown; return true;    // Ctrl + F
        case 0x07: key = Key::VolumeUp; return true;      // Ctrl + G
        case 0x16: key = Key::PercentDown; return true;   // Ctrl + V
        case 0x02: key = Key::PercentUp; return true;     // Ctrl + B
        default: return false;
    }
}

// The key an Escape and a character is. Only `b` and `f`: macOS's Terminal sends them for
// Option + ← and Option + →, and the other Alt + character are not keys.
bool altCharacter(char c, Key& key) {
    switch (c) {
        case 'f': key = Key::TempoUp1; return true;
        case 'b': key = Key::TempoDown1; return true;
        default: return false;
    }
}

// Alt + an arrow, by the letter that ends its sequence.
bool altArrow(char letter, Key& key) {
    switch (letter) {
        case 'A': key = Key::TempoUp5; return true;
        case 'B': key = Key::TempoDown5; return true;
        case 'C': key = Key::TempoUp1; return true;
        case 'D': key = Key::TempoDown1; return true;
        default: return false;
    }
}

}  // namespace

Console::Console() {
    interactive_ = isatty(STDIN_FILENO) && isatty(STDOUT_FILENO) && tcgetattr(STDIN_FILENO, &saved_) == 0;
    if (!interactive_) return;
    // No line buffering and no echo, so a key arrives as it is pressed. Ctrl+C still sends SIGINT.
    // Without IXON, Ctrl+S and Ctrl+Q reach the program instead of stopping the output; without
    // IEXTEN, so do Ctrl+V, Ctrl+O and Ctrl+Y.
    termios raw = saved_;
    raw.c_iflag &= ~static_cast<tcflag_t>(IXON);
    raw.c_lflag &= ~static_cast<tcflag_t>(ICANON | ECHO | IEXTEN);
    raw.c_cc[VMIN] = 0;
    raw.c_cc[VTIME] = 0;
    interactive_ = tcsetattr(STDIN_FILENO, TCSANOW, &raw) == 0;
}

Console::~Console() {
    if (interactive_) tcsetattr(STDIN_FILENO, TCSANOW, &saved_);
}

void Console::write(const std::string& text) const {
    std::fwrite(text.data(), 1, text.size(), stdout);
    std::fflush(stdout);
}

int Console::columns() const {
    winsize size{};
    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &size) == 0 && size.ws_col > 0) return size.ws_col;
    return 80;
}

// The text cut to one line of the terminal, so the status line never wraps.
std::string Console::clip(const std::string& text) const {
    const std::size_t limit = static_cast<std::size_t>(std::max(columns() - 1, 1));
    std::size_t shown = 0;
    std::size_t end = 0;
    while (end < text.size() && shown < limit) {
        ++end;
        while (end < text.size() && (static_cast<unsigned char>(text[end]) & 0xC0) == 0x80) ++end;  // UTF-8
        ++shown;
    }
    return text.substr(0, end);
}

// Where the cursor goes on the prompt line: after the `>` and the visible part of the line.
std::string Console::moveToCursor() const {
    const std::size_t column = 1 + (cursor_ - scroll_);
    return "\r\x1b[" + std::to_string(column) + "C";
}

// The prompt and the status line, drawn from the start of the prompt line, which must be empty
// below. The cursor ends on the prompt, in the line.
void Console::draw() {
    const std::size_t width = static_cast<std::size_t>(std::max(columns() - 2, 1));
    if (cursor_ < scroll_) scroll_ = cursor_;
    if (cursor_ > scroll_ + width) scroll_ = cursor_ - width;
    write("\r\x1b[K>" + input_.substr(scroll_, width) + "\n\r\x1b[K" + clip(status_) + "\x1b[A" + moveToCursor());
    drawn_ = true;
}

void Console::clearLive() {
    if (!drawn_) return;
    write("\r\x1b[J");
    drawn_ = false;
}

void Console::redrawInput() {
    if (!interactive_ || !drawn_) return;  // drawn again with the next refresh()
    const std::size_t width = static_cast<std::size_t>(std::max(columns() - 2, 1));
    if (cursor_ < scroll_) scroll_ = cursor_;
    if (cursor_ > scroll_ + width) scroll_ = cursor_ - width;
    write("\r\x1b[K>" + input_.substr(scroll_, width) + moveToCursor());
}

void Console::print(const std::string& line) {
    if (!interactive_) {
        write(line + "\n");
        return;
    }
    clearLive();
    write(line + "\n");
    draw();
}

void Console::echo(const std::string& command) {
    if (!interactive_) return;
    clearLive();
    write(">" + command + "\n");
}

void Console::setStatus(const std::string& status) {
    if (status == status_) return;
    status_ = status;
    if (!interactive_ || !drawn_) return;
    // The line under the prompt only: the cursor goes down, writes it, and comes back.
    write("\x1b[B\r\x1b[K" + clip(status_) + "\x1b[A" + moveToCursor());
}

void Console::refresh() {
    if (interactive_ && !drawn_) draw();
}

void Console::finish() {
    if (interactive_) clearLive();
}

std::vector<Console::Input> Console::poll(int timeoutMs) {
    std::vector<Input> out;
    if (eof_) {
        std::this_thread::sleep_for(std::chrono::milliseconds(timeoutMs));
        return out;
    }
    pollfd fd{STDIN_FILENO, POLLIN, 0};
    if (::poll(&fd, 1, timeoutMs) <= 0) return out;

    char buffer[256];
    const ssize_t n = ::read(STDIN_FILENO, buffer, sizeof buffer);
    if (n == 0 && !interactive_) {
        eof_ = true;
        if (!input_.empty()) out.push_back({Input::Kind::Line, input_, {}});  // a last line with no newline
        input_.clear();
        return out;
    }
    if (n <= 0) return out;
    bytes_.append(buffer, static_cast<std::size_t>(n));
    feed(out);

    // A lone Escape may be the start of a sequence still on its way: give it a moment.
    if (bytes_ == "\x1b" && ::poll(&fd, 1, 25) <= 0) bytes_.clear();
    return out;
}

// Decodes an escape sequence at bytes_[i], which is Escape. Moves `i` past it. False if it is not
// all there yet.
bool Console::decodeEscape(std::size_t& i, std::vector<Input>& out) {
    if (i + 1 >= bytes_.size()) return false;
    const char next = bytes_[i + 1];
    Input input;
    input.kind = Input::Kind::Key;

    // Escape, Escape, [ …: Alt held with an arrow, as some terminals send it.
    bool alt = false;
    std::size_t j = i + 1;
    if (next == '\x1b') {
        if (i + 2 >= bytes_.size()) return false;
        if (bytes_[i + 2] != '[' && bytes_[i + 2] != 'O') {
            i += 1;  // a stray Escape; the next one starts a sequence of its own
            return true;
        }
        alt = true;
        j = i + 2;
    }

    if (bytes_[j] == '[' || bytes_[j] == 'O') {
        // CSI or SS3: parameters, then a letter or a ~.
        std::size_t k = j + 1;
        while (k < bytes_.size() && ((bytes_[k] >= '0' && bytes_[k] <= '9') || bytes_[k] == ';')) ++k;
        if (k >= bytes_.size()) return false;
        const std::string params = bytes_.substr(j + 1, k - (j + 1));
        const char final = bytes_[k];
        i = k + 1;

        // `1;3` is Alt and `1;9` Meta on the terminals that send them; any other modifier is not ours.
        const auto semicolon = params.find(';');
        const std::string modifier = semicolon == std::string::npos ? "" : params.substr(semicolon + 1);
        const bool altModifier = modifier == "3" || modifier == "9" || modifier == "4";
        if (alt || altModifier) {
            if (altArrow(final, input.key)) out.push_back(input);
            return true;
        }
        if (!modifier.empty()) return true;  // Shift, Ctrl…: nothing

        switch (final) {
            case 'A':  // up: the history
                if (historyPos_ > 0) {
                    if (historyPos_ == history_.size()) stash_ = input_;
                    input_ = history_[--historyPos_];
                    cursor_ = input_.size();
                    redrawInput();
                }
                break;
            case 'B':  // down
                if (historyPos_ < history_.size()) {
                    ++historyPos_;
                    input_ = historyPos_ == history_.size() ? stash_ : history_[historyPos_];
                    cursor_ = input_.size();
                    redrawInput();
                }
                break;
            case 'C':
                if (cursor_ < input_.size()) ++cursor_;
                redrawInput();
                break;
            case 'D':
                if (cursor_ > 0) --cursor_;
                redrawInput();
                break;
            case 'H':
                cursor_ = 0;
                redrawInput();
                break;
            case 'F':
                cursor_ = input_.size();
                redrawInput();
                break;
            case '~':
                if (params == "3" && cursor_ < input_.size()) {
                    input_.erase(cursor_, 1);
                    redrawInput();
                } else if (params == "1" || params == "7") {
                    cursor_ = 0;
                    redrawInput();
                } else if (params == "4" || params == "8") {
                    cursor_ = input_.size();
                    redrawInput();
                }
                break;
            default:
                break;
        }
        return true;
    }

    // Escape and a character: Option + ← or → in macOS's Terminal (`b`, `f`); no other is a key.
    i += 2;
    if (altCharacter(next, input.key)) out.push_back(input);
    return true;
}

void Console::type(char c) {
    input_.insert(cursor_, 1, c);
    ++cursor_;
    redrawInput();
}

void Console::feed(std::vector<Input>& out) {
    std::size_t i = 0;
    while (i < bytes_.size()) {
        const char c = bytes_[i];
        if (c == '\x1b') {
            if (!decodeEscape(i, out)) break;
            continue;
        }
        ++i;
        if (!interactive_) {
            // A pipe: one command per line.
            if (c == '\n') {
                out.push_back({Input::Kind::Line, input_, {}});
                input_.clear();
            } else if (c != '\r') {
                input_ += c;
            }
            continue;
        }
        Key key{};
        if (ctrlKey(c, key)) {
            out.push_back({Input::Kind::Key, "", key});
            continue;
        }
        switch (c) {
            case '\r':
            case '\n':
                clearLive();
                write(">" + input_ + "\n");
                if (!input_.empty() && (history_.empty() || history_.back() != input_)) history_.push_back(input_);
                historyPos_ = history_.size();
                out.push_back({Input::Kind::Line, input_, {}});
                input_.clear();
                cursor_ = scroll_ = 0;
                break;
            case 0x7f:
            case 0x08:
                if (cursor_ > 0) {
                    input_.erase(--cursor_, 1);
                    redrawInput();
                }
                break;
            case 0x04:  // Ctrl+D: end on an empty line, delete otherwise
                if (input_.empty()) {
                    out.push_back({Input::Kind::Quit, "", {}});
                } else if (cursor_ < input_.size()) {
                    input_.erase(cursor_, 1);
                    redrawInput();
                }
                break;
            case 0x01:
                cursor_ = 0;
                redrawInput();
                break;
            case 0x05:
                cursor_ = input_.size();
                redrawInput();
                break;
            case 0x0b:
                input_.erase(cursor_);
                redrawInput();
                break;
            case 0x15:
                input_.erase(0, cursor_);
                cursor_ = 0;
                redrawInput();
                break;
            case 0x17: {  // Ctrl+W: the word before the cursor
                std::size_t start = cursor_;
                while (start > 0 && input_[start - 1] == ' ') --start;
                while (start > 0 && input_[start - 1] != ' ') --start;
                input_.erase(start, cursor_ - start);
                cursor_ = start;
                redrawInput();
                break;
            }
            default:
                if (static_cast<unsigned char>(c) >= 0x20) type(c);
                break;
        }
    }
    bytes_.erase(0, i);
}

}  // namespace cli
