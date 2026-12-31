// A project that isn't there: the same presets, targets and tests every time, commands that only say something, and
// answers a test can hold back or make fail (`fake`).
export module made_up;

import std;

import imlui;
import cmake.commands;
import cmake.source;
import cmake.types;

export namespace made_up {

/// Full: with presets. Plain: without any, nothing configured. Broken: preset files that can't be read. Missing: no
/// CMakeLists.txt. Empty: a project without targets, tests and packages.
enum class Kind { Full, Plain, Broken, Missing, Empty };

class MadeUp final : public cmake::Source {
public:
    explicit MadeUp(Kind kind);

    cmake::Info info(std::stop_token stop) override;
    cmake::Presets presets(std::stop_token stop) override;
    std::vector<cmake::Generator> generators(std::stop_token stop) override;
    std::vector<cmake::BuildFolder> folders(const std::vector<std::string>& known, std::stop_token stop) override;
    cmake::Targets targets(const std::string& folder, const std::string& config, std::stop_token stop) override;
    std::vector<cmake::CacheEntry> cache(const std::string& folder, std::stop_token stop) override;
    std::vector<cmake::TestCase> tests(const std::string& folder, const std::string& config,
                                       std::stop_token stop) override;
    cmake::Signs signs(const std::string& folder, std::stop_token stop) override;
    cmake::Ended run(const cmake::Request& request, const std::function<void(std::string_view)>& read,
                     std::stop_token stop) override;
    void removeFolder(const std::string& folder, std::stop_token stop) override;

private:
    friend class Fake;
    /// Notes the call, then waits while it is held and fails if it is to.
    void answer(const std::string& call, std::stop_token stop);
    void configure(const cmake::Request& request);

    struct Said {
        std::string text;
        int exitCode = 0;
    };

    const Kind m_kind;
    std::mutex m_mutex;
    std::condition_variable_any m_released;
    std::vector<std::string> m_calls;
    std::optional<std::string> m_held, m_failing; ///< the calls that start with it
    std::string m_failure;
    int m_edits = 0; ///< of the preset files, by someone else
    std::map<std::string, cmake::BuildFolder> m_folders;
    std::map<std::string, std::string> m_cache; ///< the values of build/debug
    std::map<std::string, Said> m_said;         ///< by action
    std::map<std::string, cmake::TestResult> m_results;
};

/// The Lua global `fake`.
class Fake final : public imlui::ScriptObject {
public:
    explicit Fake(std::shared_ptr<MadeUp> project = {}) : m_project{std::move(project)} {}
    static void declare(imlui::TypeBuilder<Fake>& type);

    std::vector<std::string> calls();
    void hold(std::string start);
    void release();
    void fail(std::string start, std::string message);
    void mend();
    void say(cmake::Action action, std::string text, int exitCode);
    void sayLines(cmake::Action action, int count);
    void editPresets();

private:
    std::shared_ptr<MadeUp> m_project;
};

} // namespace made_up

module :private;

namespace made_up {

namespace {

constexpr std::int64_t now = 1'768'478'400; // the tests' clock

std::string nameOf(cmake::Action action) {
    for (const auto& [value, name] : imlui::EnumNames<cmake::Action>::values)
        if (value == action) return std::string{name};
    return {};
}

cmake::Preset preset(cmake::PresetKind kind, std::string name, std::string configure, std::string folder) {
    cmake::Preset out;
    out.kind = kind;
    out.name = std::move(name);
    out.configurePreset = std::move(configure);
    out.folder = std::move(folder);
    out.file = "CMakePresets.json";
    if (!out.folder.empty()) out.fields.push_back({"", "Build folder", out.folder});
    return out;
}

std::vector<cmake::Preset> samplePresets() {
    using enum cmake::PresetKind;
    std::vector<cmake::Preset> out{
        preset(Configure, "debug", "", "build/debug"),
        preset(Configure, "release", "", "build/release"),
        preset(Configure, "multi", "", "build/multi"),
        preset(Configure, "arm", "", "build/arm"),
        preset(Configure, "loose", "", ""),
        preset(Build, "debug", "debug", "build/debug"),
        preset(Build, "docs", "debug", "build/debug"),
        preset(Build, "release", "release", "build/release"),
        preset(Test, "debug", "debug", "build/debug"),
        preset(Package, "zip", "debug", "build/debug"),
        preset(Workflow, "ci", "debug", "build/debug"),
    };
    out[0].displayName = "Debug with Ninja";
    out[0].description = "For everyday work";
    out[0].inherits = {"base"};
    out[0].sets = {"CMAKE_BUILD_TYPE", "WITH_TOOLS"};
    out[0].fields.append_range(std::vector<cmake::Field>{{"", "Generator", "Ninja"},
                                                         {"Cache variables", "CMAKE_BUILD_TYPE", "Debug"},
                                                         {"Cache variables", "WITH_TOOLS", "ON"},
                                                         {"Environment", "CC", "clang"}});
    out[1].displayName = "Release with Ninja";
    out[2].displayName = "All configurations";
    out[3].displayName = "Arm board";
    out[3].available = false;
    out[3].why = "Its condition isn't met on this computer";
    out[6].fields.push_back({"", "Targets", "docs"});
    out[9].outside = "packages";
    out[10].fields.append_range(std::vector<cmake::Field>{
        {"Steps", "configure", "debug"}, {"Steps", "build", "debug"}, {"Steps", "test", "debug"}});
    return out;
}

cmake::BuildFolder configured(std::string path, std::string generator, std::string buildType) {
    cmake::BuildFolder out;
    out.path = std::move(path);
    out.exists = out.configured = out.generated = true;
    out.generator = std::move(generator);
    out.multiConfig = out.generator.contains("Multi") || out.generator.starts_with("Visual Studio");
    if (out.multiConfig)
        out.configs = {"Debug", "Release"};
    else
        out.buildType = std::move(buildType);
    out.prefix = "/usr/local";
    out.packs = out.tests = true;
    out.time = now - 300;
    return out;
}

std::string defaultOutput(cmake::Action action) {
    switch (action) {
        using enum cmake::Action;
    case Configure:
        return "-- Configuring done (0.4s)\n-- Generating done (0.1s)\n-- Build files have been written to: build\n";
    case Build: return "[1/3] Building CXX object a.cpp.o\n[2/3] Building CXX object b.cpp.o\n[3/3] Linking app\n";
    case Clean: return "[1/1] Cleaning all built files...\nCleaning... 3 files.\n";
    case Test:
        return "    Start 1: parser.numbers\n1/3 Test #1: parser.numbers ....   Passed    0.02 sec\n"
               "    Start 2: parser.strings\n2/3 Test #2: parser.strings ....***Failed    0.31 sec\n"
               "    Start 3: slow.everything\n3/3 Test #3: slow.everything ...   Passed   12.50 sec\n"
               "67% tests passed, 1 tests failed out of 3\n";
    case Install: return "-- Installing: /usr/local/bin/app\n";
    case Package: return "CPack: - package: packages/sample.zip generated.\n";
    case Workflow: return "Executing workflow step 1 of 3: configure preset \"debug\"\n";
    case Run: return "Hello from the app\n";
    }
    return {};
}

} // namespace

MadeUp::MadeUp(Kind kind) : m_kind{kind}, m_cache{{"WITH_TOOLS", "ON"}, {"LEVEL", "low"}, {"OUTPUT_NAME", "app"}} {
    if (kind == Kind::Full || kind == Kind::Broken || kind == Kind::Empty) {
        m_folders["build/debug"] = configured("build/debug", "Ninja", "Debug");
        m_folders["build/old"] = configured("build/old", "Unix Makefiles", "Release");
        m_folders["build/old"].time = now - 90 * 86'400;
    }
    if (kind == Kind::Empty)
        for (auto& [path, folder] : m_folders)
            folder.packs = folder.tests = false;
}

void MadeUp::answer(const std::string& call, std::stop_token stop) {
    std::unique_lock lock{m_mutex};
    m_calls.push_back(call);
    m_released.wait(lock, stop, [&] { return !m_held || !call.starts_with(*m_held); });
    if (stop.stop_requested()) throw std::runtime_error{"stopped"};
    if (m_failing && call.starts_with(*m_failing)) throw std::runtime_error{m_failure};
}

cmake::Info MadeUp::info(std::stop_token stop) {
    answer("info", stop);
    cmake::Info out;
    out.root = "/work/sample";
    out.name = "sample";
    out.version = "4.1.2";
    out.hasPresets = m_kind == Kind::Full || m_kind == Kind::Broken;
    if (m_kind == Kind::Missing) out.problem = "There is no CMakeLists.txt in this folder";
    return out;
}

cmake::Presets MadeUp::presets(std::stop_token stop) {
    answer("presets", stop);
    cmake::Presets out;
    if (m_kind == Kind::Broken) out.problem = "Could not read presets from /work/sample: JSON Parse Error: line 3";
    if (m_kind != Kind::Full) return out;
    out.files = {"CMakePresets.json"};
    out.list = samplePresets();
    const std::scoped_lock lock{m_mutex};
    if (m_edits > 0)
        out.list.insert(out.list.begin(), preset(cmake::PresetKind::Configure, "added", "", "build/added"));
    return out;
}

std::vector<cmake::Generator> MadeUp::generators(std::stop_token stop) {
    answer("generators", stop);
    return {{"Ninja", false, true, {}},
            {"Ninja Multi-Config", true, true, {}},
            {"Visual Studio 17 2022", true, true, {"x64", "ARM64"}},
            {"Unix Makefiles", false, false, {}}};
}

std::vector<cmake::BuildFolder> MadeUp::folders(const std::vector<std::string>& known, std::stop_token stop) {
    answer("folders", stop);
    std::vector<cmake::BuildFolder> out;
    const std::scoped_lock lock{m_mutex};
    for (const std::string& path : known) {
        const auto there = m_folders.find(path);
        out.push_back(there == m_folders.end() ? cmake::BuildFolder{} : there->second);
        out.back().path = path;
    }
    for (const auto& [path, folder] : m_folders)
        if (!std::ranges::contains(known, path)) out.push_back(folder);
    return out;
}

cmake::Targets MadeUp::targets(const std::string& folder, const std::string& config, std::stop_token stop) {
    answer(std::format("targets {} {}", folder, config), stop);
    cmake::Targets out;
    if (folder == "build/old") return out;
    out.known = m_folders.contains(folder);
    if (!out.known || m_kind == Kind::Empty) return out;
    out.list = {
        {"app", "executable", folder + "/bin/app", "src", "src/CMakeLists.txt:12", 4, {"core"}, true},
        {"core", "static library", folder + "/libcore.a", "src/core", "src/core/CMakeLists.txt:1", 21, {}, false},
        {"docs", "utility", "", ".", "CMakeLists.txt:30", 0, {}, false}};
    out.components = {"headers", "programs"};
    return out;
}

std::vector<cmake::CacheEntry> MadeUp::cache(const std::string& folder, std::stop_token stop) {
    answer("cache " + folder, stop);
    const std::scoped_lock lock{m_mutex};
    if (!m_folders.contains(folder)) return {};
    std::vector<cmake::CacheEntry> out{
        {"CMAKE_AR", "FILEPATH", "/usr/bin/ar", "Path to a program.", true, {}},
        {"CMAKE_BUILD_TYPE", "STRING", "Debug", "Choose the type of build.", false, {}},
        {"sample_SOURCE_DIR", "STATIC", "/work/sample", "Value Computed by CMake", false, {}},
    };
    const auto add = [&](const std::string& name, std::string type, std::string help,
                         std::vector<std::string> choices) {
        if (const auto value = m_cache.find(name); value != m_cache.end())
            out.push_back({name, std::move(type), value->second, std::move(help), false, std::move(choices)});
    };
    add("LEVEL", "STRING", "How much it says", {"low", "high"});
    add("OUTPUT_NAME", "STRING", "The program's name", {});
    add("WITH_TOOLS", "BOOL", "Build the tools too", {});
    for (const auto& [name, value] : m_cache)
        if (!std::ranges::contains(out, name, &cmake::CacheEntry::name))
            out.push_back(
                {name, "UNINITIALIZED", value, "No help, variable specified on the command line.", false, {}});
    return out;
}

std::vector<cmake::TestCase> MadeUp::tests(const std::string& folder, const std::string& config, std::stop_token stop) {
    answer(std::format("tests {} {}", folder, config), stop);
    const std::scoped_lock lock{m_mutex};
    std::vector<cmake::TestCase> out;
    for (const auto& [name, label] :
         {std::pair{"parser.numbers", "fast"}, {"parser.strings", "fast"}, {"slow.everything", "slow"}}) {
        cmake::TestCase test;
        test.name = name;
        test.labels = {label};
        test.command = std::format("{}/bin/tests {}", folder, name);
        test.folder = folder;
        if (const auto result = m_results.find(name); result != m_results.end()) {
            test.result = result->second;
            test.seconds = 0.25;
            test.output = std::format("running {}\nline 2 of it\n", name);
        }
        out.push_back(std::move(test));
    }
    return out;
}

cmake::Signs MadeUp::signs(const std::string&, std::stop_token) {
    const std::scoped_lock lock{m_mutex};
    return {std::to_string(m_edits), ""};
}

void MadeUp::configure(const cmake::Request& request) {
    const std::string generator = request.preset == "multi"    ? "Ninja Multi-Config"
                                  : !request.generator.empty() ? request.generator
                                                               : "Ninja";
    if (!m_folders.contains(request.folder))
        m_folders[request.folder] =
            configured(request.folder, generator, request.preset == "release" ? "Release" : "Debug");
    for (const std::string& variable : request.define) {
        const std::size_t equals = variable.find('=');
        m_cache[variable.substr(0, equals)] = variable.substr(equals + 1);
    }
    for (const std::string& name : request.forget)
        m_cache.erase(name);
}

cmake::Ended MadeUp::run(const cmake::Request& request, const std::function<void(std::string_view)>& read,
                         std::stop_token stop) {
    const std::string action = nameOf(request.action);
    Said said;
    {
        const std::scoped_lock lock{m_mutex};
        const auto wanted = m_said.find(action);
        said = wanted == m_said.end()
                   ? Said{defaultOutput(request.action), request.action == cmake::Action::Test ? 8 : 0}
                   : wanted->second;
    }
    // The first half comes at once, the rest when it isn't held.
    const std::size_t half = said.text.find('\n', said.text.size() / 2);
    const std::size_t cut = half == std::string::npos ? said.text.size() : half + 1;
    read(std::string_view{said.text}.substr(0, cut));
    try {
        answer("run " + cmake::shown(cmake::commandOf(request)), stop);
    } catch (const std::runtime_error&) {
        if (stop.stop_requested()) return {1, true};
        throw;
    }
    read(std::string_view{said.text}.substr(cut));
    const std::scoped_lock lock{m_mutex};
    if (said.exitCode == 0 && request.action == cmake::Action::Configure) configure(request);
    if (request.action == cmake::Action::Test)
        m_results = {{"parser.numbers", cmake::TestResult::Passed},
                     {"parser.strings", cmake::TestResult::Failed},
                     {"slow.everything", cmake::TestResult::Passed}};
    return {said.exitCode, false};
}

void MadeUp::removeFolder(const std::string& folder, std::stop_token stop) {
    answer("removeFolder " + folder, stop);
    const std::scoped_lock lock{m_mutex};
    m_folders.erase(folder);
}

void Fake::declare(imlui::TypeBuilder<Fake>& type) {
    type.doc("What a test does with the made-up project.")
        .method("calls", &Fake::calls)
        .doc("The calls since the last time.")
        .method("hold", &Fake::hold, {"start"})
        .doc("Calls that start with this wait until release(). A command has said the first half of its output then.")
        .method("release", &Fake::release)
        .method("fail", &Fake::fail, {"start", "message"})
        .method("mend", &Fake::mend)
        .method("say", &Fake::say, {"action", "text", "exitCode"})
        .doc("What the commands of an action print from now on, and how they end.")
        .method("sayLines", &Fake::sayLines, {"action", "count"})
        .doc("The same with many lines: \"line 1\" and so on.")
        .method("editPresets", &Fake::editPresets)
        .doc("Someone adds the configure preset \"added\".");
}

std::vector<std::string> Fake::calls() {
    const std::scoped_lock lock{m_project->m_mutex};
    return std::exchange(m_project->m_calls, {});
}
void Fake::hold(std::string start) {
    const std::scoped_lock lock{m_project->m_mutex};
    m_project->m_held = std::move(start);
}
void Fake::release() {
    {
        const std::scoped_lock lock{m_project->m_mutex};
        m_project->m_held.reset();
    }
    m_project->m_released.notify_all();
}
void Fake::fail(std::string start, std::string message) {
    const std::scoped_lock lock{m_project->m_mutex};
    m_project->m_failing = std::move(start);
    m_project->m_failure = std::move(message);
}
void Fake::mend() {
    const std::scoped_lock lock{m_project->m_mutex};
    m_project->m_failing.reset();
}
void Fake::say(cmake::Action action, std::string text, int exitCode) {
    const std::scoped_lock lock{m_project->m_mutex};
    m_project->m_said[nameOf(action)] = {std::move(text), exitCode};
}
void Fake::sayLines(cmake::Action action, int count) {
    std::string text;
    for (int i = 1; i <= count; ++i)
        text += std::format("line {}\n", i);
    say(action, std::move(text), 0);
}
void Fake::editPresets() {
    const std::scoped_lock lock{m_project->m_mutex};
    ++m_project->m_edits;
}

} // namespace made_up
