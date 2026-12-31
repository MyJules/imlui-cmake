// The Source of the app: the cmake, ctest and cpack programs, and what they leave in the build folders.
export module cmake.cmake_program;

import std;

import cmake.cache_file;
import cmake.commands;
import cmake.file_api;
import cmake.folders;
import cmake.json;
import cmake.preset_files;
import cmake.presets;
import cmake.source;
import cmake.test_files;
import cmake.text;
import cmake.types;
import wrap.process;

export namespace cmake {

class CMakeProgram final : public Source {
public:
    /// `root`: the project's folder, absolute.
    explicit CMakeProgram(fs::path root, wrap::Environment environment = wrap::environment());

    Info info(std::stop_token stop) override;
    Presets presets(std::stop_token stop) override;
    std::vector<Generator> generators(std::stop_token stop) override;
    std::vector<BuildFolder> folders(const std::vector<std::string>& known, std::stop_token stop) override;
    Targets targets(const std::string& folder, const std::string& config, std::stop_token stop) override;
    std::vector<CacheEntry> cache(const std::string& folder, std::stop_token stop) override;
    std::vector<TestCase> tests(const std::string& folder, const std::string& config, std::stop_token stop) override;
    Signs signs(const std::string& folder, std::stop_token stop) override;
    Ended run(const Request& request, const std::function<void(std::string_view)>& read, std::stop_token stop) override;
    void removeFolder(const std::string& folder, std::stop_token stop) override;

private:
    using Results = std::map<std::string, TestCase, std::less<>>;

    /// The path of "cmake", "ctest" or "cpack": the last two are beside the first one.
    [[nodiscard]] fs::path programOf(const std::string& name) const;
    /// Runs one of them to look at something. Throws with what it said when it fails.
    [[nodiscard]] std::string ask(const std::string& program, std::vector<std::string> arguments,
                                  std::stop_token stop) const;
    [[nodiscard]] fs::path at(const std::string& folder) const;
    /// Takes the log of the last run, which a mere listing of the tests replaces.
    std::optional<std::string> keepResults(const std::string& folder);

    const fs::path m_root;
    const wrap::Environment m_environment;
    const std::optional<fs::path> m_cmake;
    std::mutex m_mutex;                       ///< for what follows
    std::map<std::string, Results> m_results; ///< by build folder
};

} // namespace cmake

module :private;

namespace cmake {

namespace {

constexpr std::string_view missing = "cmake isn't installed, or isn't in PATH";
constexpr std::size_t mostTestOutput = 64 * 1024; // bytes kept of what one test printed

/// The last words of a program that failed.
std::string complaint(const wrap::Output& output) {
    const std::string_view said = trim(output.err.empty() ? std::string_view{output.out} : output.err);
    return said.empty() ? std::format("exit code {}", output.exitCode) : wrap::toUtf8(said);
}

} // namespace

CMakeProgram::CMakeProgram(fs::path root, wrap::Environment environment)
    : m_root{std::move(root)}, m_environment{std::move(environment)},
      m_cmake{wrap::findProgram("cmake", m_environment)} {}

fs::path CMakeProgram::at(const std::string& folder) const { return (m_root / pathOf(folder)).lexically_normal(); }

fs::path CMakeProgram::programOf(const std::string& name) const {
    if (!m_cmake) throw std::runtime_error{std::string{missing}};
    if (name == "cmake") return *m_cmake;
    fs::path beside = m_cmake->parent_path() / name;
    beside += m_cmake->extension();
    std::error_code ec;
    if (fs::exists(beside, ec)) return beside;
    if (const std::optional<fs::path> found = wrap::findProgram(name, m_environment)) return *found;
    throw std::runtime_error{std::format("{} isn't installed, or isn't in PATH", name)};
}

std::string CMakeProgram::ask(const std::string& program, std::vector<std::string> arguments,
                              std::stop_token stop) const {
    const wrap::Output output = wrap::run(
        {.file = programOf(program), .arguments = std::move(arguments), .folder = m_root, .environment = m_environment},
        stop);
    if (output.exitCode != 0) throw std::runtime_error{complaint(output)};
    return output.out;
}

Info CMakeProgram::info(std::stop_token stop) {
    Info out;
    out.root = textOf(m_root);
    out.name = textOf(m_root.has_filename() ? m_root.filename() : m_root.parent_path().filename());
    std::error_code ec;
    out.hasPresets =
        std::ranges::any_of(presetFilesOf(m_root), [&](const fs::path& file) { return fs::exists(file, ec); });
    if (!fs::exists(m_root / "CMakeLists.txt", ec)) {
        out.problem = "There is no CMakeLists.txt in this folder";
        return out;
    }
    if (!m_cmake) {
        out.problem = missing;
        return out;
    }
    // "cmake version 4.1.2"
    const std::string said = ask("cmake", {"--version"}, stop);
    const std::string_view first = trim(std::string_view{said}.substr(0, said.find('\n')));
    out.version = first.substr(first.rfind(' ') + 1);
    return out;
}

Presets CMakeProgram::presets(std::stop_token stop) {
    const PresetFiles files = readPresetFiles(m_root, m_environment);
    if (files.files.empty() && files.problem.empty()) return {};
    Presets out = describe(files, m_root, m_environment);
    try {
        setAvailable(out, parsePresetList(ask("cmake", {"--list-presets=all"}, stop)));
        out.problem.clear();
    } catch (const std::runtime_error& error) {
        out.problem = error.what(); // cmake's words say best what is wrong with the files
        for (Preset& preset : out.list)
            if (preset.available) {
                preset.available = false;
                preset.why = "cmake doesn't take the preset files as they are";
            }
    }
    return out;
}

std::vector<Generator> CMakeProgram::generators(std::stop_token stop) {
    const json::Value capabilities = json::parse(ask("cmake", {"-E", "capabilities"}, stop));
    std::vector<Generator> out;
    for (const json::Value& one : capabilities["generators"].items()) {
        Generator generator;
        generator.name = one["name"].text();
        generator.multiConfig = isMultiConfig(generator.name);
        for (const json::Value& platform : one["supportedPlatforms"].items())
            generator.platforms.push_back(platform.text());
        const std::string& name = generator.name;
        const char* const tool = name.starts_with("Ninja")       ? "ninja"
                                 : name == "MinGW Makefiles"     ? "mingw32-make"
                                 : name == "NMake Makefiles"     ? "nmake"
                                 : name == "NMake Makefiles JOM" ? "jom"
                                 : name == "Watcom WMake"        ? "wmake"
                                 : name == "FASTBuild"           ? "fbuild"
                                 : name == "Borland Makefiles"   ? "make"
                                 : name.ends_with("Makefiles")   ? "make"
                                                                 : nullptr;
        if (tool) generator.found = wrap::findProgram(tool, m_environment).has_value();
        out.push_back(std::move(generator));
    }
    // Those that can be used first, Ninja at the top.
    std::ranges::stable_sort(out, std::ranges::greater{}, [](const Generator& g) {
        return std::tuple{g.found, g.name == "Ninja", g.name == "Ninja Multi-Config"};
    });
    return out;
}

std::vector<BuildFolder> CMakeProgram::folders(const std::vector<std::string>& known, std::stop_token stop) {
    return findFolders(m_root, known, stop);
}

Targets CMakeProgram::targets(const std::string& folder, const std::string& config, std::stop_token stop) {
    return readTargets(m_root, at(folder), config, stop);
}

std::vector<CacheEntry> CMakeProgram::cache(const std::string& folder, std::stop_token) {
    const std::optional<std::string> text = readFile(at(folder) / "CMakeCache.txt");
    return text ? parseCache(*text) : std::vector<CacheEntry>{};
}

std::optional<std::string> CMakeProgram::keepResults(const std::string& folder) {
    std::optional<std::string> log = readFile(at(folder) / "Testing" / "Temporary" / "LastTest.log");
    if (!log) return std::nullopt;
    Results results = parseTestLog(*log, mostTestOutput);
    if (results.empty()) return std::nullopt;
    const std::scoped_lock lock{m_mutex};
    for (auto& [name, test] : results) {
        test.output = wrap::toUtf8(test.output);
        m_results[folder].insert_or_assign(name, std::move(test));
    }
    return log;
}

std::vector<TestCase> CMakeProgram::tests(const std::string& folder, const std::string& config, std::stop_token stop) {
    std::error_code ec;
    if (!fs::exists(at(folder) / "CTestTestfile.cmake", ec)) return {};
    const std::optional<std::string> log = keepResults(folder);
    std::vector<std::string> arguments{"--test-dir", folder, "--show-only=json-v1"};
    if (!config.empty()) arguments.append_range(std::vector<std::string>{"-C", config});
    const std::string list = ask("ctest", std::move(arguments), stop);
    if (log) { // ctest has put an empty one in its place
        std::ofstream file{at(folder) / "Testing" / "Temporary" / "LastTest.log", std::ios::binary};
        file << *log;
    }
    std::vector<TestCase> out = parseTestList(list, m_root);
    const std::scoped_lock lock{m_mutex};
    const Results& results = m_results[folder];
    for (TestCase& test : out)
        if (const auto found = results.find(test.name); found != results.end()) {
            test.result = found->second.result;
            test.seconds = found->second.seconds;
            test.output = found->second.output;
        }
    return out;
}

Signs CMakeProgram::signs(const std::string& folder, std::stop_token) {
    Signs out;
    for (const fs::path& file : readPresetFiles(m_root, m_environment).files)
        out.presets += stampOf(file) + ";";
    if (folder.empty()) return out;
    const fs::path build = at(folder);
    for (const char* file : {"CMakeCache.txt", "build.ninja", "Makefile", "CTestTestfile.cmake"})
        out.folder += stampOf(build / file) + ";";
    out.folder += answerStamp(build);
    return out;
}

Ended CMakeProgram::run(const Request& request, const std::function<void(std::string_view)>& read,
                        std::stop_token stop) {
    if ((request.action == Action::Configure || request.action == Action::Workflow) && !request.folder.empty())
        writeQuery(at(request.folder));
    Command command = commandOf(request);
    const bool isOwn = request.action == Action::Run;
    const wrap::Output output = wrap::run({.file = isOwn ? at(request.program) : programOf(command.program),
                                           .arguments = std::move(command.arguments),
                                           .folder = m_root,
                                           .environment = m_environment,
                                           .read =
                                               [&](std::string_view bytes) {
                                                   read(bytes);
                                                   return true;
                                               },
                                           .together = true},
                                          stop);
    if (request.action == Action::Test) keepResults(request.folder);
    return {output.exitCode, output.stopped};
}

void CMakeProgram::removeFolder(const std::string& folder, std::stop_token) {
    cmake::removeFolder(m_root, at(folder));
    const std::scoped_lock lock{m_mutex};
    m_results.erase(folder);
}

} // namespace cmake
