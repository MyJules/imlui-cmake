// The `cmake` global: a Source's calls as futures, run on the background pool, and the output of what runs.
export module cmake.project;

import std;

import imlui;
import cmake.commands;
import cmake.output;
import cmake.running;
import cmake.source;
import cmake.types;

export namespace cmake {

/// The app's: "0.1.0", the project's version in CMakeLists.txt.
inline constexpr std::string_view appVersion = IMLUI_CMAKE_VERSION;

/// Of a longer output the first lines go; of more errors and warnings only the first ones are listed.
inline constexpr std::size_t mostLines = 20'000, mostProblems = 1'000;

class Project final : public imlui::ScriptObject {
public:
    static void declare(imlui::TypeBuilder<Project>& type);

    /// Registers the Lua global `cmake`. `host`: the imlui::Engine, or a UI test's imlui::testing::TestHost. `root`:
    /// the project's folder.
    template <class Host>
    static std::shared_ptr<Project> install(Host& host, std::shared_ptr<Source> source, std::string root) {
        auto project = std::make_shared<Project>();
        project->m_source = std::move(source);
        project->m_root = std::move(root);
        host.registerSingleton("cmake", project);
        return project;
    }

    imlui::Future<Info> info();
    imlui::Future<Presets> presets();
    imlui::Future<std::vector<Generator>> generators();
    imlui::Future<std::vector<BuildFolder>> folders(std::vector<std::string> known);
    imlui::Future<Targets> targets(std::string folder, std::string config);
    imlui::Future<std::vector<CacheEntry>> cache(std::string folder);
    imlui::Future<std::vector<TestCase>> tests(std::string folder, std::string config);
    imlui::Future<Signs> signs(std::string folder);
    imlui::Future<void> removeFolder(std::string folder);

    [[nodiscard]] std::string commandLine(const std::vector<Request>& requests) const { return shown(requests); }

    imlui::Future<Outcome> run(Action action, std::vector<Request> requests);
    void stop() { m_stop.request_stop(); }

    [[nodiscard]] const imlui::VectorModel<Line>& lines(Action action) { return outputOf(action).lines; }
    [[nodiscard]] const imlui::VectorModel<Problem>& problems(Action action) { return outputOf(action).problems; }

    [[nodiscard]] std::string root() const { return m_root; }
    [[nodiscard]] bool running() const { return m_running; }
    [[nodiscard]] std::string progress() const { return m_progress; }
    [[nodiscard]] std::string version() const { return std::string{appVersion}; }

private:
    struct Output {
        imlui::VectorModel<Line> lines{[](const Line& line) { return line.id; }};
        imlui::VectorModel<Problem> problems;
    };

    Output& outputOf(Action action);
    void setRunning(bool running);
    void setProgress(std::string text);

    std::shared_ptr<Source> m_source;
    std::string m_root;
    std::map<Action, Output> m_outputs;
    std::stop_source m_stop;
    std::string m_progress;
    bool m_running = false;
};

} // namespace cmake

module :private;

namespace cmake {

void Project::declare(imlui::TypeBuilder<Project>& type) {
    type.doc("The project the app was started for. The calls answer with a future, which fails with a message.")
        .method("info", &Project::info)
        .doc("The project's folder and the cmake that is there.")
        .method("presets", &Project::presets)
        .doc("The presets of all kinds that aren't hidden, with what each comes to.")
        .method("generators", &Project::generators)
        .doc("The generators cmake has here, those whose build tool was found first.")
        .method("folders", &Project::folders, {"known"})
        .doc("The build folders: the `known` ones, there or not, and others that were configured for this project.")
        .method("targets", &Project::targets, {"folder", "config"})
        .doc("The targets of a build folder, as its last configure told them; `config` \"\" is the first one.")
        .method("cache", &Project::cache, {"folder"})
        .doc("The variables of a build folder's CMakeCache.txt.")
        .method("tests", &Project::tests, {"folder", "config"})
        .doc("The tests of a build folder, with how each went the last time.")
        .method("signs", &Project::signs, {"folder"})
        .doc("Texts that are others once the presets or the build folder have changed.")
        .method("removeFolder", &Project::removeFolder, {"folder"})
        .doc("Deletes a build folder of this project. Fails for any other folder.")
        .method("commandLine", &Project::commandLine, {"requests"})
        .doc("What `run` would run, as one types it in the project's folder.")
        .method("run", &Project::run, {"action", "requests"})
        .doc("Runs commands, each once the one before has worked, and replaces the action's output by theirs: "
             "`cmake:run(\"build\", { { action = \"build\", preset = \"debug\" } })`. One run at a time.")
        .method("stop", &Project::stop)
        .doc("Ends what runs, with all that it started.")
        .method("lines", &Project::lines, {"action"})
        .doc("The last output of an action.")
        .method("problems", &Project::problems, {"action"})
        .doc("The errors and warnings in it.")
        .property("root", &Project::root)
        .doc("The project's folder.")
        .property("running", &Project::running)
        .property("progress", &Project::progress)
        .doc("How far a build or a test run is: \"12/300\".")
        .property("version", &Project::version)
        .doc("The app's version.")
        .signal("onTestEnded")
        .doc("A test has ended while a run goes on: `onTestEnded(run)`, a CmakeTestRun.");
}

imlui::Future<Info> Project::info() {
    return runAsync([source = m_source](std::stop_token stop) { return source->info(stop); });
}
imlui::Future<Presets> Project::presets() {
    return runAsync([source = m_source](std::stop_token stop) { return source->presets(stop); });
}
imlui::Future<std::vector<Generator>> Project::generators() {
    return runAsync([source = m_source](std::stop_token stop) { return source->generators(stop); });
}
imlui::Future<std::vector<BuildFolder>> Project::folders(std::vector<std::string> known) {
    return runAsync(
        [source = m_source, known = std::move(known)](std::stop_token stop) { return source->folders(known, stop); });
}
imlui::Future<Targets> Project::targets(std::string folder, std::string config) {
    return runAsync([source = m_source, folder = std::move(folder), config = std::move(config)](std::stop_token stop) {
        return source->targets(folder, config, stop);
    });
}
imlui::Future<std::vector<CacheEntry>> Project::cache(std::string folder) {
    return runAsync(
        [source = m_source, folder = std::move(folder)](std::stop_token stop) { return source->cache(folder, stop); });
}
imlui::Future<std::vector<TestCase>> Project::tests(std::string folder, std::string config) {
    return runAsync([source = m_source, folder = std::move(folder), config = std::move(config)](std::stop_token stop) {
        return source->tests(folder, config, stop);
    });
}
imlui::Future<Signs> Project::signs(std::string folder) {
    return runAsync(
        [source = m_source, folder = std::move(folder)](std::stop_token stop) { return source->signs(folder, stop); });
}
imlui::Future<void> Project::removeFolder(std::string folder) {
    return runAsync(
        [source = m_source, folder = std::move(folder)](std::stop_token stop) { source->removeFolder(folder, stop); });
}

Project::Output& Project::outputOf(Action action) {
    const auto [at, added] = m_outputs.try_emplace(action);
    if (added) at->second.lines.setMaxRows(mostLines);
    return at->second;
}

void Project::setRunning(bool running) {
    m_running = running;
    notify("running");
}

void Project::setProgress(std::string text) {
    if (m_progress == text) return;
    m_progress = std::move(text);
    notify("progress");
}

imlui::Future<Outcome> Project::run(Action action, std::vector<Request> requests) {
    if (m_running) throw std::logic_error{"something runs already"};
    Output& output = outputOf(action);
    output.lines.clear();
    output.problems.clear();
    m_stop = std::stop_source{};
    setProgress({});
    setRunning(true);
    auto work = [this, source = m_source, requests = std::move(requests), lines = output.lines.appender(),
                 problems = output.problems.appender(), project = handle(),
                 ending = m_stop](std::stop_token quitting) mutable {
        const std::stop_callback both{quitting, [&] { ending.request_stop(); }};
        std::size_t listed = 0;
        const auto tell = [&](Read read) {
            lines.appendRows(std::move(read.lines));
            if (read.problems.size() > mostProblems - listed) read.problems.resize(mostProblems - listed);
            listed += read.problems.size();
            problems.appendRows(std::move(read.problems));
            if (read.progress.empty() && read.tests.empty()) return;
            project.post([this, progress = std::move(read.progress), tests = std::move(read.tests)] {
                if (!progress.empty()) setProgress(progress);
                for (const TestRun& test : tests)
                    emit("onTestEnded", test);
            });
        };
        return runAll(*source, requests, tell, ending.get_token());
    };
    return runAsyncThen(std::move(work), [this](Outcome outcome) {
        setRunning(false);
        return outcome;
    });
}

} // namespace cmake
