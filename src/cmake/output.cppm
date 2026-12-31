// A command's output as it comes: cut into lines, each told what it is, and the errors and warnings in it.
export module cmake.output;

import std;

import cmake.test_files;
import cmake.text;
import cmake.types;
import wrap.process;

export namespace cmake {

/// Of a longer line the rest is left out.
constexpr std::size_t longestLine = 2000;

/// How far a build or a test run is: "12/300"; "" for a line that doesn't say.
[[nodiscard]] std::string progressIn(std::string_view line);

struct Read {
    std::vector<Line> lines;
    std::vector<Problem> problems;
    std::vector<TestRun> tests;
    std::string progress; ///< the last one said, "" for none
};

class OutputReader {
public:
    /// The command itself, as a line before its output.
    [[nodiscard]] Read command(std::string_view text);
    [[nodiscard]] Read take(std::string_view bytes);
    /// The last line, if it has no end, and the last problem. After each command.
    [[nodiscard]] Read finish();

private:
    void addLine(Read& to, std::string_view bytes);
    void markLine(Read& to, Line& line);
    bool isInMessage(Read& to, Line& line);
    void endMessage(Read& to);

    std::string m_rest; ///< of a line whose end isn't there yet
    std::int64_t m_lines = 0;
    std::optional<Problem> m_message; ///< of cmake's, whose text comes in the lines after its first one
    bool m_hasText = false, m_inMessage = false;
    Mark m_messageMark = Mark::Error;
};

} // namespace cmake

module :private;

namespace cmake {

namespace {

/// Without a terminal's colors and other sequences; of what a \r writes over only the last.
std::string plain(std::string_view line) {
    if (line.ends_with('\r')) line.remove_suffix(1);
    if (const std::size_t back = line.rfind('\r'); back != std::string_view::npos) line.remove_prefix(back + 1);
    std::string out;
    for (std::size_t i = 0; i < line.size(); ++i) {
        if (line[i] != '\x1B') {
            out += line[i];
            continue;
        }
        const char kind = i + 1 < line.size() ? line[++i] : '\0';
        if (kind == '[') // up to its letter
            while (i + 1 < line.size() && (line[++i] < '@' || line[i] > '~')) {}
        else if (kind == ']') // up to a bell, or to ESC and a backslash
            while (i + 1 < line.size() && line[++i] != '\a')
                if (line[i] == '\x1B' && i + 1 < line.size()) {
                    ++i;
                    break;
                }
    }
    return out;
}

/// The place in "src/a.cpp:12:5", "src/a.cpp(12,5)", "src/a.cpp(12)".
struct Place {
    std::string file;
    int row = 0;
};

int leadingNumber(std::string_view text) {
    int number = 0;
    std::from_chars(text.data(), text.data() + text.size(), number);
    return number;
}

std::optional<Place> placeIn(std::string_view text) {
    text = trim(text);
    if (text.ends_with(')')) {
        const std::size_t open = text.rfind('(');
        if (open == std::string_view::npos || open == 0) return std::nullopt;
        const int row = leadingNumber(text.substr(open + 1));
        return row > 0 ? std::optional{Place{std::string{text.substr(0, open)}, row}} : std::nullopt;
    }
    // Numbers from the end on, at most two: the colon of C:/ isn't before one.
    int row = 0;
    for (int i = 0; i < 2; ++i) {
        const std::size_t colon = text.rfind(':');
        if (colon == std::string_view::npos || colon + 1 == text.size() ||
            text.find_first_not_of("0123456789", colon + 1) != std::string_view::npos)
            break;
        row = leadingNumber(text.substr(colon + 1));
        text = text.substr(0, colon);
    }
    return row > 0 && !text.empty() ? std::optional{Place{std::string{text}, row}} : std::nullopt;
}

struct Found {
    Mark mark = Mark::Error;
    std::string text;
    Place place;
};

/// Of compilers and linkers: "<place>: error: text", "<place>: error C2065: text", "LINK : fatal error LNK1120: text".
std::optional<Found> compilerProblem(std::string_view line) {
    struct Word {
        std::string_view text;
        Mark mark;
    };
    constexpr std::array<Word, 4> words{
        {{"fatal error", Mark::Error}, {"error", Mark::Error}, {"warning", Mark::Warning}, {"note", Mark::Note}}};
    for (const auto& [word, mark] : words) {
        for (std::size_t at = line.find(word); at != std::string_view::npos; at = line.find(word, at + 1)) {
            const std::string_view before = line.substr(0, at), behind = line.substr(at + word.size());
            if (!before.empty() && !before.ends_with(": ")) continue;
            // "error:", or "error C2065:": a word of letters and digits between them.
            const std::size_t colon = behind.find(':');
            if (colon == std::string_view::npos) continue;
            const std::string_view code = behind.substr(0, colon);
            const bool isCode =
                code.size() > 2 && code.starts_with(' ') && std::ranges::all_of(code.substr(1), [](char c) {
                    return (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
                });
            if (!code.empty() && !isCode) continue;
            std::string_view who = trim(before);
            while (who.ends_with(':'))
                who = trim(who.substr(0, who.size() - 1));
            Found found{.mark = mark, .text = {}, .place = {}};
            const std::string_view text = trim(behind.substr(colon + 1));
            const std::optional<Place> place = placeIn(who);
            if (place) found.place = *place;
            // Without a place, who says it: "ld.lld", "ninja".
            found.text = place || who.empty() ? std::string{text} : std::format("{}: {}", who, text);
            return found;
        }
    }
    if (const std::size_t at = line.find("undefined reference to "); at != std::string_view::npos)
        return Found{.mark = Mark::Error, .text = std::string{line.substr(at)}, .place = {}};
    return std::nullopt;
}

struct Heading {
    Mark mark;
    Place place;
    std::string text; ///< "" when it is in the lines after it
};

/// "CMake Error at CMakeLists.txt:12 (message):", "CMake Warning (dev) at ...", "CMake Error: text".
std::optional<Heading> cmakeHeading(std::string_view line) {
    constexpr std::array<std::pair<std::string_view, Mark>, 8> starts{{{"CMake Error", Mark::Error},
                                                                       {"CMake Internal Error", Mark::Error},
                                                                       {"CMake Deprecation Error", Mark::Error},
                                                                       {"CPack Error", Mark::Error},
                                                                       {"CTest Error", Mark::Error},
                                                                       {"CMake Warning", Mark::Warning},
                                                                       {"CMake Deprecation Warning", Mark::Warning},
                                                                       {"CPack Warning", Mark::Warning}}};
    for (const auto& [start, mark] : starts) {
        if (!line.starts_with(start)) continue;
        std::string_view rest = line.substr(start.size());
        const std::size_t colon = rest.rfind(':');
        if (!rest.starts_with(':') && !rest.starts_with(' ')) continue;
        Heading out{.mark = mark, .place = {}, .text = {}};
        if (rest.starts_with(": ")) {
            out.text = trim(rest.substr(2));
            return out;
        }
        if (const std::size_t at = rest.find(" at "); at != std::string_view::npos) {
            // "CMakeLists.txt:12 (message):"
            std::string_view place = rest.substr(at + 4);
            if (const std::size_t open = place.rfind(" ("); open != std::string_view::npos)
                place = place.substr(0, open);
            while (place.ends_with(':'))
                place.remove_suffix(1);
            if (const std::optional<Place> found = placeIn(place)) out.place = *found;
        } else if (const std::size_t in = rest.find(" in "); in != std::string_view::npos && colon + 1 == rest.size()) {
            out.place.file = trim(rest.substr(in + 4, colon - in - 4));
        }
        return out;
    }
    return std::nullopt;
}

} // namespace

std::string progressIn(std::string_view line) {
    line = trim(line);
    if (line.starts_with('[')) { // Ninja's "[12/300]", Make's "[ 12%]"
        const std::size_t end = line.find(']');
        if (end == std::string_view::npos) return {};
        const std::string_view inside = trim(line.substr(1, end - 1));
        const bool isCount = inside.contains('/') || inside.ends_with('%');
        return isCount && inside.find_first_not_of("0123456789/%") == std::string_view::npos ? std::string{inside} : "";
    }
    if (parseTestLine(line)) return std::string{line.substr(0, line.find(' '))};
    return {};
}

Read OutputReader::command(std::string_view text) {
    Read out;
    out.lines.push_back({++m_lines, "$ " + std::string{text}, Mark::Command});
    return out;
}

Read OutputReader::take(std::string_view bytes) {
    Read out;
    while (true) {
        const std::size_t end = bytes.find('\n');
        const std::string_view piece = bytes.substr(0, end);
        // What is longer than a line may be isn't kept, but for a \r and what follows, a few times over.
        if (m_rest.size() < 4 * longestLine) m_rest += piece.substr(0, 4 * longestLine);
        if (end == std::string_view::npos) return out;
        addLine(out, m_rest);
        m_rest.clear();
        bytes.remove_prefix(end + 1);
    }
}

Read OutputReader::finish() {
    Read out;
    if (!m_rest.empty()) addLine(out, std::exchange(m_rest, {}));
    endMessage(out);
    return out;
}

void OutputReader::addLine(Read& to, std::string_view bytes) {
    std::string text = plain(bytes);
    if (text.size() > longestLine) {
        std::size_t end = longestLine; // not inside a character
        while (end > 0 && (static_cast<unsigned char>(text[end]) & 0xC0) == 0x80)
            --end;
        text = text.substr(0, end) + "...";
    }
    Line line{.id = ++m_lines, .text = wrap::toUtf8(text), .mark = Mark::Plain};
    markLine(to, line);
    if (std::string progress = progressIn(line.text); !progress.empty()) to.progress = std::move(progress);
    to.lines.push_back(std::move(line));
}

void OutputReader::endMessage(Read& to) {
    m_inMessage = false;
    if (m_message) to.problems.push_back(*std::exchange(m_message, std::nullopt));
}

/// Whether the line belongs to cmake's message above it: its text is indented, with empty lines between.
bool OutputReader::isInMessage(Read& to, Line& line) {
    if (!m_inMessage) return false;
    if (!line.text.empty() && !line.text.starts_with("  ")) {
        endMessage(to);
        return false;
    }
    line.mark = line.text.empty() ? Mark::Plain : m_messageMark;
    const std::string_view text = trim(line.text);
    if (m_message && !text.empty() && !m_hasText) {
        m_message->text = text;
        m_hasText = true;
        to.problems.push_back(*std::exchange(m_message, std::nullopt));
    }
    return true;
}

void OutputReader::markLine(Read& to, Line& line) {
    if (isInMessage(to, line)) return;
    if (const std::optional<Heading> heading = cmakeHeading(line.text)) {
        line.mark = m_messageMark = heading->mark;
        m_message = Problem{.line = line.id,
                            .error = heading->mark == Mark::Error,
                            .text = heading->text,
                            .file = heading->place.file,
                            .row = heading->place.row};
        m_inMessage = true;
        m_hasText = !heading->text.empty();
        if (m_hasText) to.problems.push_back(*std::exchange(m_message, std::nullopt));
        return;
    }
    if (std::optional<TestRun> test = parseTestLine(line.text)) {
        const bool failed = test->result == TestResult::Failed || test->result == TestResult::NotRun;
        line.mark = failed ? Mark::Error : test->result == TestResult::Passed ? Mark::Good : Mark::Warning;
        if (failed)
            to.problems.push_back({.line = line.id,
                                   .error = true,
                                   .text = std::format("The test {} {}", test->name,
                                                       test->result == TestResult::Failed ? "failed" : "didn't run"),
                                   .file = {},
                                   .row = 0});
        to.tests.push_back(std::move(*test));
        return;
    }
    if (std::optional<Found> found = compilerProblem(line.text)) {
        line.mark = found->mark;
        if (found->mark != Mark::Note)
            to.problems.push_back({.line = line.id,
                                   .error = found->mark == Mark::Error,
                                   .text = std::move(found->text),
                                   .file = std::move(found->place.file),
                                   .row = found->place.row});
        return;
    }
    // What a build tool says around it.
    if (line.text.starts_with("FAILED: ") || line.text == "-- Configuring incomplete, errors occurred!" ||
        line.text.starts_with("ninja: build stopped") || (line.text.starts_with("make") && line.text.contains("*** ")))
        line.mark = Mark::Error;
}

} // namespace cmake
