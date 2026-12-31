// The real cmake, ctest and cpack on small projects in temporary folders.
import std;

import cmake.cmake_program;
import cmake.output;
import cmake.running;
import cmake.text;
import cmake.types;
import cmake_testing;
import wrap.process;

namespace {

using namespace cmake_testing;
using cmake::Action;
using cmake::CMakeProgram;
using cmake::Outcome;
using cmake::Request;
using cmake::TestResult;

constexpr std::string_view project = R"(cmake_minimum_required(VERSION 3.25)
project(small LANGUAGES NONE)
option(WITH_MORE "More of it" OFF)
set(LEVEL low CACHE STRING "How much")
set_property(CACHE LEVEL PROPERTY STRINGS low high)
add_custom_target(hello ALL COMMAND ${CMAKE_COMMAND} -E echo "level ${LEVEL} more ${WITH_MORE}")
add_custom_target(slow COMMAND ${CMAKE_COMMAND} -E echo started COMMAND ${CMAKE_COMMAND} -E sleep 60)
add_custom_target(broken COMMAND ${CMAKE_COMMAND} -E cat nosuch)
enable_testing()
add_test(NAME good COMMAND ${CMAKE_COMMAND} -E echo fine)
add_test(NAME bad COMMAND ${CMAKE_COMMAND} -E cat nosuch)
set_tests_properties(good PROPERTIES LABELS fast)
install(FILES CMakeLists.txt DESTINATION share COMPONENT docs)
set(CPACK_GENERATOR ZIP)
include(CPack)
)";

struct Ran {
    Outcome outcome;
    std::string text; ///< all the output
    std::vector<cmake::Problem> problems;
    std::vector<cmake::TestRun> tests;
};

Ran run(CMakeProgram& program, const std::vector<Request>& requests, const std::stop_token& stop = {},
        const std::function<void(const cmake::Read&)>& see = {}) {
    Ran out;
    out.outcome = cmake::runAll(
        program, requests,
        [&](const cmake::Read& read) {
            for (const cmake::Line& line : read.lines)
                out.text += line.text + "\n";
            out.problems.append_range(read.problems);
            out.tests.append_range(read.tests);
            if (see) see(read);
        },
        stop);
    return out;
}

const cmake::TestCase& testOf(const std::vector<cmake::TestCase>& tests, std::string_view name) {
    static const cmake::TestCase none;
    const auto found = std::ranges::find(tests, name, &cmake::TestCase::name);
    return found == tests.end() ? none : *found;
}

void testWithoutPresets() {
    const Folder folder{"plain project"};
    folder.write("CMakeLists.txt", project);
    CMakeProgram program{folder.path};
    const cmake::Info info = program.info({});
    check(info.problem.empty() && !info.version.empty() && !info.hasPresets, "cmake " + info.version + info.problem);
    check(program.presets({}).list.empty() && program.presets({}).problem.empty(), "no presets");
    const auto generators = program.generators({});
    check(!generators.empty() && generators.front().name == "Ninja", "generators");
    const std::string signsBefore = program.signs("build", {}).folder;

    const Request configure{.action = Action::Configure,
                            .folder = "build",
                            .generator = "Ninja",
                            .buildType = "Debug",
                            .define = {"LEVEL=very high"}};
    Ran ran = run(program, {configure, {.action = Action::Build, .folder = "build"}});
    check(ran.outcome.passed, ran.text);
    check(ran.text.contains("$ cmake -S . -B build -G Ninja") && ran.text.contains("level very high more OFF"),
          "the output: " + ran.text);
    check(program.signs("build", {}).folder != signsBefore, "the folder's signs are others");

    const auto folders = program.folders({}, {});
    check(folders.size() == 1 && folders[0].generated && folders[0].buildType == "Debug" && folders[0].tests &&
              folders[0].packs,
          "the build folder");
    const cmake::Targets targets = program.targets("build", "", {});
    check(targets.known && std::ranges::contains(targets.list, "hello", &cmake::Target::name), "targets");
    same(cmake::join(targets.components, ","), "docs", "components");
    const auto cache = program.cache("build", {});
    const auto level = std::ranges::find(cache, "LEVEL", &cmake::CacheEntry::name);
    check(level != cache.end() && level->value == "very high" && level->choices.size() == 2 &&
              level->help == "How much",
          "a cache variable");

    // The cache, changed.
    ran = run(program,
              {{.action = Action::Configure, .folder = "build", .define = {"WITH_MORE:BOOL=ON"}, .forget = {"LEVEL"}},
               {.action = Action::Build, .folder = "build", .targets = {"hello"}, .jobs = 2}});
    check(ran.outcome.passed && ran.text.contains("level low more ON"), "a changed cache: " + ran.text);

    // Tests.
    check(testOf(program.tests("build", "", {}), "good").result == TestResult::Unknown, "not run yet");
    ran = run(program, {{.action = Action::Test, .folder = "build"}});
    check(!ran.outcome.passed && ran.outcome.exitCode != 0 && ran.tests.size() == 2, "one fails: " + ran.text);
    check(ran.outcome.errors > 0, "an error for it");
    for (int i = 0; i < 2; ++i) { // also after a listing
        const auto tests = program.tests("build", "", {});
        check(testOf(tests, "good").result == TestResult::Passed && testOf(tests, "bad").result == TestResult::Failed,
              "results");
        check(testOf(tests, "good").output.contains("fine"), "a test's output");
        same(cmake::join(testOf(tests, "good").labels, ","), "fast", "labels");
    }
    CMakeProgram again{folder.path};
    check(testOf(again.tests("build", "", {}), "bad").result == TestResult::Failed, "another start knows them too");
    ran = run(program, {{.action = Action::Test, .folder = "build", .onlyFailed = true}});
    check(ran.tests.size() == 1 && ran.tests[0].name == "bad", "only the failed one: " + ran.text);
    ran = run(program, {{.action = Action::Test, .folder = "build", .tests = {"good"}}});
    check(ran.outcome.passed && ran.tests.size() == 1, "one by name: " + ran.text);
    ran = run(program, {{.action = Action::Test, .folder = "build", .label = "fast"}});
    check(ran.outcome.passed && ran.tests.size() == 1, "by a label: " + ran.text);

    // Install, package, clean, run.
    ran =
        run(program, {{.action = Action::Install, .folder = "build", .prefix = "build/put here", .component = "docs"}});
    check(ran.outcome.passed && fs::exists(folder.path / "build/put here/share/CMakeLists.txt"),
          "install: " + ran.text);
    ran = run(program, {{.action = Action::Package, .folder = "build"}});
    check(ran.outcome.passed && fs::exists(folder.path / "build/package"), "package: " + ran.text);
    ran = run(program, {{.action = Action::Clean, .folder = "build"}});
    check(ran.outcome.passed, "clean: " + ran.text);
    ran = run(program, {{.action = Action::Run, .folder = "build", .program = "build/nosuch"}});
    check(!ran.outcome.passed && !ran.problems.empty(), "a program that isn't there: " + ran.text);

    // Failures, and what comes after one.
    ran = run(program, {{.action = Action::Build, .folder = "build", .targets = {"broken"}},
                        {.action = Action::Build, .folder = "build"}});
    check(!ran.outcome.passed && !ran.text.contains("level") && ran.outcome.failed.contains("broken"),
          "nothing after a failure: " + ran.text);

    program.removeFolder("build", {});
    check(!fs::exists(folder.path / "build") && fs::exists(folder.path / "CMakeLists.txt"), "the folder is removed");
    check(program.tests("build", "", {}).empty() && program.cache("build", {}).empty(), "nothing is left of it");
}

void testStopping() {
    const Folder folder{"stopping"};
    folder.write("CMakeLists.txt", project);
    CMakeProgram program{folder.path};
    std::stop_source stop;
    const auto start = std::chrono::steady_clock::now();
    const Ran ran = run(program,
                        {{.action = Action::Configure, .folder = "build", .generator = "Ninja"},
                         {.action = Action::Build, .folder = "build", .targets = {"slow"}, .verbose = true},
                         {.action = Action::Build, .folder = "build"}},
                        stop.get_token(), [&](const cmake::Read& read) {
                            for (const cmake::Line& line : read.lines)
                                if (line.text.contains("sleep 60") || line.text == "started") stop.request_stop();
                            // Ninja says nothing of a command before it has ended.
                            for (const cmake::Line& line : read.lines)
                                if (line.text.contains("--target slow"))
                                    std::jthread{[stop]() mutable {
                                        std::this_thread::sleep_for(std::chrono::seconds{2});
                                        stop.request_stop();
                                    }}.detach();
                        });
    check(ran.outcome.stopped && !ran.outcome.passed, "stopped: " + ran.text);
    check(std::chrono::steady_clock::now() - start < std::chrono::seconds{40}, "at once");
    program.removeFolder("build", {}); // which a program that still runs would keep on Windows
    check(!fs::exists(folder.path / "build"), "nothing holds the folder");
}

void testWithPresets() {
    const Folder folder{"with presets"};
    folder.write("CMakeLists.txt", project);
    folder.write("CMakePresets.json", R"({"version": 6,
        "configurePresets": [
            {"name": "base", "hidden": true, "generator": "Ninja", "binaryDir": "${sourceDir}/build/${presetName}",
             "environment": {"PART": "b"},
             "cacheVariables": {"LEVEL": "a$env{PART}-${presetName}-${sourceDirName}", "WITH_MORE": true,
                                "WHERE": {"type": "PATH", "value": "${fileDir}/x"}}},
            {"name": "debug", "displayName": "Debug", "inherits": "base"},
            {"name": "never", "inherits": "base", "condition": false},
            {"name": "nowhere", "generator": "Ninja"}],
        "buildPresets": [{"name": "debug", "configurePreset": "debug", "targets": "hello"}],
        "testPresets": [{"name": "debug", "configurePreset": "debug", "filter": {"include": {"label": "fast"}}}],
        "packagePresets": [{"name": "zip", "configurePreset": "debug", "generators": ["ZIP"]}],
        "workflowPresets": [{"name": "all", "steps": [{"type": "configure", "name": "debug"},
            {"type": "build", "name": "debug"}, {"type": "test", "name": "debug"}, {"type": "package", "name": "zip"}]}]})");
    CMakeProgram program{folder.path};
    const cmake::Presets presets = program.presets({});
    same(presets.problem, "", "no problem");
    std::string names;
    for (const cmake::Preset& preset : presets.list)
        names += preset.name + (preset.available ? " " : "! ");
    same(names, "debug never! nowhere debug debug zip all ", "presets");

    Ran ran = run(program, {{.action = Action::Configure, .preset = "debug", .folder = "build/debug"},
                            {.action = Action::Build, .preset = "debug"},
                            {.action = Action::Test, .preset = "debug", .folder = "build/debug"},
                            {.action = Action::Package, .preset = "zip"}});
    check(ran.outcome.passed, "each kind: " + ran.text);
    check(program.targets("build/debug", "", {}).known, "targets");
    // The app's word about the variables is cmake's.
    const auto cache = program.cache("build/debug", {});
    for (const cmake::Field& field : presets.list.front().fields) {
        if (field.group != "Cache variables") continue;
        const auto entry = std::ranges::find(cache, field.name, &cmake::CacheEntry::name);
        check(entry != cache.end() && entry->value == field.value,
              std::format("{}: '{}' here, '{}' in the cache", field.name, field.value,
                          entry == cache.end() ? "(none)" : entry->value));
    }
    ran = run(program, {{.action = Action::Workflow, .preset = "all", .folder = "build/debug"}});
    check(ran.outcome.passed, "a workflow: " + ran.text);
    ran = run(program, {{.action = Action::Configure, .preset = "nowhere", .folder = "build/n", .sayFolder = true}});
    check(ran.outcome.passed && fs::exists(folder.path / "build/n/CMakeCache.txt"), "a folder beside: " + ran.text);
    ran = run(program, {{.action = Action::Configure, .preset = "debug", .folder = "build/debug", .fresh = true}});
    check(ran.outcome.passed && program.targets("build/debug", "", {}).known, "fresh: " + ran.text);
    ran = run(program, {{.action = Action::Configure, .preset = "never"}});
    check(!ran.outcome.passed && ran.outcome.errors > 0, "one that can't be used: " + ran.text);

    folder.write("CMakePresets.json", R"({"version": 6, "configurePresets": [{"name": "a", "inherits": "b"}]})");
    const cmake::Presets broken = program.presets({});
    check(!broken.problem.empty() && broken.list.size() == 1 && !broken.list.front().available,
          "cmake says what is wrong: " + broken.problem);
}

void testNoCMake() {
    const Folder folder{"nothing"};
    CMakeProgram program{folder.path, {{"PATH", cmake::textOf(folder.path)}}};
    check(!program.info({}).problem.empty(), "no CMakeLists.txt");
    folder.write("CMakeLists.txt", project);
    same(program.info({}).problem, "cmake isn't installed, or isn't in PATH", "no cmake");
    const Ran ran = run(program, {{.action = Action::Build, .folder = "build"}});
    check(!ran.outcome.passed && ran.problems.size() == 1, "a run says it: " + ran.text);
}

} // namespace

int main() {
    return runTests({{"without presets", testWithoutPresets},
                     {"stopping", testStopping},
                     {"with presets", testWithPresets},
                     {"no cmake", testNoCMake}});
}
