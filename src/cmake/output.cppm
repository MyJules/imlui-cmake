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
    /// The last line, if it has no end, and the problems that aren't told yet. After each command.
    [[nodiscard]] Read finish();

private:
    /// A compiler that crashes says so in many lines, which are one problem.
    struct Crash {
        /// How far it is. With only a reason it may still be an ordinary error.
        enum class Stage { Reason, Banner, Stack, Ended };
        Stage stage = Stage::Reason;
        Problem problem;                ///< until it is certain the ordinary error
        std::string tool;               ///< "compiler", "linker"
        std::string source;             ///< what was compiled, "" when that isn't known
        std::string reason;             ///< "Segmentation fault"
        std::string lastWord;           ///< the line with the compiler's own error
        std::vector<std::string> doing; ///< "a.cpp:44:25: current parser token ';'", the innermost last
        std::vector<std::string> files; ///< to reproduce it
        bool isGcc = false;
    };

    void addLine(Read& to, std::string_view bytes);
    void markLine(Read& to, Line& line, std::string_view whole);
    bool isInMessage(Read& to, Line& line);
    void endMessage(Read& to);
    void noteSource(std::string_view whole);
    bool isInCrash(Read& to, Line& line, std::string_view whole);
    bool beginsCrash(Read& to, Line& line);
    void readCrash(Line& line, std::string_view whole);
    Crash& crashAt(Read& to, Line& line, Crash::Stage stage);
    void endCrash(Read& to);

    std::string m_rest; ///< of a line whose end isn't there yet
    std::int64_t m_lines = 0;
    std::optional<Problem> m_message; ///< of cmake's, whose text comes in the lines after its first one
    bool m_hasText = false, m_inMessage = false;
    Mark m_messageMark = Mark::Error;
    std::string m_source; ///< of the object that is built, as far as the output says it
    std::optional<Crash> m_crash;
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

std::string_view fileName(std::string_view path) { return path.substr(path.find_last_of("/\\") + 1); }

/// "src/a.cpp" for a line with the object "src/CMakeFiles/app.dir/a.cpp.obj"; "" for none.
std::string sourceOfObject(std::string_view line) {
    for (const auto part : std::views::split(line, ' ')) {
        std::string_view object{part};
        if (object.ends_with(".obj"))
            object.remove_suffix(4);
        else if (object.ends_with(".o"))
            object.remove_suffix(2);
        else
            continue;
        const std::size_t folder = object.find("CMakeFiles/");
        if (folder == std::string_view::npos) continue;
        constexpr std::string_view end = ".dir/";
        if (const std::size_t at = object.find(end, folder); at != std::string_view::npos)
            return std::string{object.substr(0, folder)} + std::string{object.substr(at + end.size())};
    }
    return {};
}

/// The file of a command's "-c file"; "" for none.
std::string_view compiledFile(std::string_view command) {
    constexpr std::string_view option = " -c ";
    const std::size_t at = command.rfind(option);
    if (at == std::string_view::npos) return {};
    const std::string_view file = trim(command.substr(at + option.size()));
    return file.starts_with('"') ? file.substr(1, file.find('"', 1) - 1) : file.substr(0, file.find(' '));
}

/// The file in the arguments of a stack dump: at the end behind "-x c++" as clang calls itself, or behind "-c"; "" for
/// none.
std::string dumpedFile(std::string_view arguments) {
    arguments = trim(arguments);
    std::string_view file = compiledFile(arguments);
    const bool quoted = arguments.size() > 1 && arguments.ends_with('"');
    if (const std::size_t start = arguments.rfind(quoted ? '"' : ' ', arguments.size() - (quoted ? 2 : 1));
        start != std::string_view::npos) {
        std::string_view before = trim(arguments.substr(0, start));
        before = trim(before.substr(0, before.rfind(' ') + 1)); // without the language
        if (before.ends_with(" -x")) file = arguments.substr(start + 1, arguments.size() - start - (quoted ? 2 : 1));
    }
    std::string out;
    for (std::size_t i = 0; i < file.size(); ++i) {
        if (file[i] == '\\' && i + 1 < file.size()) ++i;
        out += file[i];
    }
    return out;
}

/// What is behind `start` in the line, nullopt where that isn't.
std::optional<std::string_view> behind(std::string_view line, std::string_view start) {
    const std::size_t at = line.find(start);
    return at == std::string_view::npos ? std::nullopt : std::optional{line.substr(at + start.size())};
}

/// What a build tool says around the errors.
bool isBuildToolError(std::string_view line) {
    return line.starts_with("FAILED: ") || line == "-- Configuring incomplete, errors occurred!" ||
           line.starts_with("ninja: build stopped") || (line.starts_with("make") && line.contains("*** "));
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
    endCrash(out);
    m_source.clear();
    return out;
}

void OutputReader::addLine(Read& to, std::string_view bytes) {
    const std::string whole = plain(bytes);
    std::string text = whole;
    if (text.size() > longestLine) {
        std::size_t end = longestLine; // not inside a character
        while (end > 0 && (static_cast<unsigned char>(text[end]) & 0xC0) == 0x80)
            --end;
        text = text.substr(0, end) + "...";
    }
    Line line{.id = ++m_lines, .text = wrap::toUtf8(text), .mark = Mark::Plain};
    markLine(to, line, whole);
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

/// The last one is the best: the build tool names the object, then the command and clang's own arguments the file.
void OutputReader::noteSource(std::string_view whole) {
    if (whole.starts_with("FAILED: ") || (whole.starts_with('[') && !progressIn(whole).empty()))
        m_source = wrap::toUtf8(sourceOfObject(whole));
    if (m_source.empty()) return;
    // Other programs have a -c too.
    if (std::string file = wrap::toUtf8(compiledFile(whole)); fileName(file) == fileName(m_source))
        m_source = std::move(file);
}

/// The crash that a line of this stage belongs to: the one that is read, or a new one that starts here.
OutputReader::Crash& OutputReader::crashAt(Read& to, Line& line, Crash::Stage stage) {
    if (m_crash && m_crash->stage >= stage) endCrash(to);
    if (!m_crash) {
        m_crash.emplace();
        m_crash->problem.line = line.id;
        m_crash->tool = "compiler";
        m_crash->source = m_source;
        line.mark = Mark::Error;
    }
    m_crash->stage = stage;
    return *m_crash;
}

void OutputReader::endCrash(Read& to) {
    if (!m_crash) return;
    Crash crash = *std::exchange(m_crash, std::nullopt);
    Problem& problem = crash.problem;
    if (crash.stage != Crash::Stage::Reason) {
        problem.text = std::format("The {} crashed", crash.tool);
        if (crash.tool == "compiler") {
            if (problem.file.empty())
                problem.file = crash.source;
            else if (!crash.source.empty() && fileName(problem.file) != fileName(crash.source))
                problem.text += std::format(" compiling {}", fileName(crash.source));
        }
        if (!crash.reason.empty()) problem.text += ": " + crash.reason;
        std::vector<std::string> details = std::move(crash.doing);
        if (!crash.lastWord.empty()) details.push_back(std::move(crash.lastWord));
        details.append_range(crash.files);
        problem.details = join(details, "\n");
    }
    to.problems.push_back(std::move(problem));
}

/// Whether a crash begins with the line, or gets to its next stage.
bool OutputReader::beginsCrash(Read& to, Line& line) {
    using enum Crash::Stage;
    const std::string_view text = line.text;
    if (text.starts_with("PLEASE submit a bug report")) {
        crashAt(to, line, Banner);
        return true;
    }
    if (trim(text) == "Stack dump:") {
        crashAt(to, line, Stack);
        return true;
    }
    if (const auto reason = behind(text, "error: unable to execute command: ")) {
        // Between the stack dump and the driver's last error. Without a dump it may be a program that isn't there.
        if (!m_crash || m_crash->stage == Ended || m_crash->stage == Reason) {
            Crash& crash = crashAt(to, line, Reason);
            if (const std::optional<Found> found = compilerProblem(text)) crash.problem.text = found->text;
        }
        m_crash->reason = trim(*reason);
        line.mark = Mark::Error;
        return true;
    }
    if (const auto reason = behind(text, "fatal error: error in backend: ")) {
        Crash& crash = crashAt(to, line, Reason);
        crash.problem.text = text.substr(text.find("error in backend"));
        crash.reason = trim(*reason);
        return true;
    }
    if (const auto said = behind(text, ": error: ")) {
        const std::size_t tool = said->find(" command failed due to signal");
        const bool isFrontend = said->starts_with("clang frontend command failed");
        if (isFrontend || tool != std::string_view::npos) {
            Crash& crash = crashAt(to, line, Ended);
            if (!isFrontend) crash.tool = said->substr(0, tool);
            crash.lastWord = text;
            line.mark = Mark::Error;
            return true;
        }
    }
    constexpr std::string_view internal = "internal compiler error: ";
    if (const std::size_t at = text.find(internal); at == 0 || (at != std::string_view::npos && text[at - 1] == ' ')) {
        std::string_view who = trim(text.substr(0, at));
        if (!who.empty() && !who.ends_with(':')) return false;
        while (who.ends_with(':'))
            who.remove_suffix(1);
        const std::optional<Place> place = placeIn(who);
        line.mark = Mark::Error;
        if (m_crash && m_crash->isGcc && !place) return true; // the driver's word on the crash above
        Crash& crash = crashAt(to, line, Ended);
        crash.isGcc = true;
        crash.reason = trim(text.substr(at + internal.size()));
        crash.lastWord = text;
        if (place) {
            crash.problem.file = place->file;
            crash.problem.row = place->row;
        }
        return true;
    }
    return false;
}

/// What a line within a crash tells of it: an entry of the stack dump, a file to reproduce it.
void OutputReader::readCrash(Line& line, std::string_view whole) {
    const std::string_view text = line.text;
    if (const auto file = behind(text, "note: diagnostic msg:")) {
        line.mark = Mark::Note;
        if (file->find_first_of("/\\") != std::string_view::npos) m_crash->files.emplace_back(trim(*file));
        return;
    }
    if (const auto stored = behind(text, "Preprocessed source stored into ")) {
        m_crash->files.emplace_back(stored->substr(0, stored->find(" file,")));
        return;
    }
    // "1.\t<place>: current parser token ';'", the innermost last.
    const std::size_t dot = text.find(".\t");
    if (m_crash->stage != Crash::Stage::Stack || dot == 0 || dot == std::string_view::npos ||
        text.find_first_not_of("0123456789") != dot)
        return;
    if (const auto arguments = behind(whole, "Program arguments: "); arguments && text.starts_with("0.")) {
        if (std::string file = dumpedFile(*arguments); !file.empty()) m_crash->source = wrap::toUtf8(file);
        return;
    }
    const std::string_view entry = trim(text.substr(dot + 1));
    const std::string_view at = entry.substr(0, entry.find(": "));
    const std::optional<Place> place = placeIn(at.substr(0, at.find(" <Spelling=")));
    constexpr std::size_t mostEntries = 10;
    if (m_crash->doing.size() < mostEntries) m_crash->doing.emplace_back(entry);
    if (!place || !m_crash->problem.file.empty()) return;
    m_crash->problem.file = place->file;
    m_crash->problem.row = place->row;
}

/// Whether the line is one of a crash. One that can't be ends the crash.
bool OutputReader::isInCrash(Read& to, Line& line, std::string_view whole) {
    if (beginsCrash(to, line)) return true;
    if (!m_crash) return false;
    // Make mixes the lines of several compilers: until this one is done, those of others don't end it. Ninja doesn't.
    const bool isDumping = m_crash->stage == Crash::Stage::Banner || m_crash->stage == Crash::Stage::Stack;
    const std::string progress = progressIn(line.text);
    const std::optional<Found> found = compilerProblem(line.text);
    const bool isOther = !progress.empty() || cmakeHeading(line.text) || isBuildToolError(line.text) ||
                         (found && found->mark != Mark::Note);
    if (isOther) {
        if (!isDumping || progress.contains('/')) endCrash(to);
        return false;
    }
    readCrash(line, whole);
    return line.mark != Mark::Plain;
}

void OutputReader::markLine(Read& to, Line& line, std::string_view whole) {
    if (isInMessage(to, line)) return;
    noteSource(whole);
    if (isInCrash(to, line, whole)) return;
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
    if (isBuildToolError(line.text)) line.mark = Mark::Error;
}

} // namespace cmake
