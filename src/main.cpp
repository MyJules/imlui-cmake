import std;

import imlui;
import imlui.embedded.cmake_app;
import imlui.platform.process;
import cmake.cmake_program;
import cmake.project;
import wrap.console;

namespace {

namespace fs = std::filesystem;

constexpr std::string_view usage = "Usage:\n"
                                   "  imlui_cmake             the CMake project in the current folder\n"
                                   "  imlui_cmake ~/code/app  the one in this folder\n"
                                   "  imlui_cmake --version   the version; --help or -h, this text\n"
                                   "  imlui_cmake -- -odd     a folder whose name starts with -\n";

/// imlui's own options that a value follows (imlui::defaultConfig()): neither of the two is the folder.
constexpr std::string_view imluiOptions[] = {"--lua-defs", "--backend", "--screenshot", "--screenshot-after"};

struct CommandLine {
    bool help = false, version = false;
    std::optional<fs::path> folder; ///< as it was given
    /// imlui would take an argument for a script that replaces the app: one whose name ends with ".lua", even a folder.
    bool script = false;
    std::vector<std::string> imlui; ///< its own options, with their values, as they were given in argv
    std::string mistake;            ///< what is wrong with it, "" for nothing: an option it doesn't know, a second path
};

std::string text(const fs::path& path) {
    const std::u8string name = path.u8string();
    return {name.begin(), name.end()};
}

bool is(const fs::path& argument, std::string_view text) { return argument.native() == fs::path{text}.native(); }

bool startsWith(const fs::path& argument, std::string_view text) {
    return argument.native().starts_with(fs::path{text}.native());
}

bool endsWithLua(const fs::path& argument) {
    const std::u8string extension = argument.extension().u8string();
    std::string lower;
    for (const char8_t c : extension)
        lower += c >= u8'A' && c <= u8'Z' ? static_cast<char>(c - u8'A' + 'a') : static_cast<char>(c);
    return lower == ".lua";
}

/// `arguments`: the OS's, lossless (imlui::platform::processArguments()); `argv` the same as main() has them.
CommandLine parse(const std::vector<fs::path>& arguments, int argc, char** argv) {
    CommandLine line;
    const bool same = std::cmp_equal(arguments.size(), argc);
    bool plain = false; // after "--"
    for (std::size_t i = 1; i < arguments.size(); ++i) {
        const fs::path& argument = arguments[i];
        if (plain || !argument.native().starts_with('-')) {
            if (!plain && endsWithLua(argument)) line.script = true;
            if (line.folder && line.mistake.empty())
                line.mistake = std::format("one folder at a time, not {} and {}", text(*line.folder), text(argument));
            if (!line.folder) line.folder = argument;
        } else if (is(argument, "--")) {
            plain = true;
        } else if (is(argument, "--help") || is(argument, "-h")) {
            line.help = true;
        } else if (is(argument, "--version")) {
            line.version = true;
        } else {
            bool known = false;
            for (const std::string_view option : imluiOptions) {
                const bool apart = is(argument, option);
                if (!apart && !startsWith(argument, std::string{option} + "=")) continue;
                known = true;
                if (same) line.imlui.emplace_back(argv[i]);
                if (apart && i + 1 < arguments.size() && same) line.imlui.emplace_back(argv[i + 1]);
                if (apart) ++i;
                break;
            }
            if (!known && line.mistake.empty()) line.mistake = "there is no option " + text(argument);
        }
    }
    return line;
}

/// imlui's config without the arguments for the app, of which imlui would take one for a script.
imlui::EngineConfig configWithoutArguments(const CommandLine& line, char** argv) {
    std::string program = argv[0];
    // imlui then finds its files beside the program by this name, which has to be whole.
    if (const auto path = imlui::platform::executablePath()) {
        try {
            program = path->string();
        } catch (const std::exception&) {
            // A name that the code page lacks: argv[0] is all there is.
        }
    }
    std::vector<std::string> kept{program};
    kept.insert(kept.end(), line.imlui.begin(), line.imlui.end());
    std::vector<char*> pointers;
    for (std::string& argument : kept)
        pointers.push_back(argument.data());
    pointers.push_back(nullptr);
    return imlui::defaultConfig(static_cast<int>(kept.size()), pointers.data(), imlui::embedded::cmake_app::packages());
}

/// Why `path` can't be opened, as it is no folder; "" when it may be. What else is wrong the app says itself.
std::string notAFolder(const fs::path& given, const fs::path& path) {
    std::error_code ec;
    const fs::file_type type = fs::status(path, ec).type();
    if (type == fs::file_type::not_found) return std::format("imlui cmake: there is no folder {}", text(given));
    if (type != fs::file_type::directory && type != fs::file_type::none && type != fs::file_type::unknown)
        return std::format("imlui cmake: {} is a file, not a folder", text(given));
    return {};
}

/// Says `message` in the terminal. A console window that Windows opened for the app would close at once with it.
void say(std::string_view message) {
    std::println(std::cerr, "{}", message); // on Windows `<<` would garble all but ASCII
}

void waitIfAlone() {
    if (!wrap::hasOwnConsole()) return;
    std::println(std::cerr, "Press a key to close this window.");
    wrap::waitForKey();
}

} // namespace

int main(int argc, char** argv) {
    const CommandLine line = parse(imlui::platform::processArguments(argc, argv).args, argc, argv);
    if (!line.mistake.empty()) {
        say(std::format("imlui cmake: {}\n\n{}", line.mistake,
                        usage.substr(0, usage.size() - 1))); // say() ends the line
        waitIfAlone();
        return 2;
    }
    if (line.help) {
        std::print("{}", usage);
        return 0;
    }
    if (line.version) {
        std::println("imlui cmake {}", cmake::appVersion);
        return 0;
    }
    const fs::path given = line.folder.value_or(".");
    std::error_code ec;
    const fs::path absolute = fs::absolute(given, ec).lexically_normal();
    const fs::path shown = ec ? given : absolute;
    if (const std::string problem = notAFolder(given, shown); !problem.empty()) {
        say(problem);
        waitIfAlone();
        return 1;
    }

    imlui::EngineConfig config = line.script ? configWithoutArguments(line, argv)
                                             : imlui::defaultConfig(argc, argv, imlui::embedded::cmake_app::packages());
    imlui::Engine engine{std::move(config)};
    cmake::Project::install(engine, std::make_shared<cmake::CMakeProgram>(shown), text(shown));
    return engine.run();
}
