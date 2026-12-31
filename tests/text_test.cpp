// The pieces that need no files: JSON, paths, the command lines.
import std;

import cmake.cache_file;
import cmake.commands;
import cmake.json;
import cmake.text;
import cmake.types;
import cmake_testing;

namespace {

using namespace cmake_testing;
using cmake::Action;
using cmake::Request;

void testJson() {
    const auto value =
        cmake::json::parse(R"({"a": [1, -2.5, true, null], "b": {"c": "x\n\u00e9\ud83d\ude00"}, "z": ""})");
    same(value["a"].items().size(), 4, "items");
    same(value["a"].items()[0].integer(), 1, "a number");
    check(value["a"].items()[2].isTrue() && value["a"].items()[3].isNull(), "true and null");
    same(value["b"]["c"].text(), "x\né😀", "escapes and a surrogate pair");
    check(value["nosuch"]["deeper"].isNull(), "what isn't there is null");
    same(value.members().size(), 3, "members");
    for (const char* wrong : {"", "{", "[1,]", "{\"a\" 1}", "\"open", "tru", "[1] 2", "\"\\u12\""})
        check(!errorOf([&] { (void)cmake::json::parse(wrong); }).empty(), std::format("not JSON: {}", wrong));
    std::string deep(100'000, '[');
    check(!errorOf([&] { (void)cmake::json::parse(deep); }).empty(), "too deep is an error, not a crash");
}

void testText() {
    same(cmake::trim(" \t a b\r\n"), "a b", "trim");
    same(cmake::lines("a\r\nb\n\nc").size(), 4, "lines");
    check(cmake::isTrueWord("On") && cmake::isTrueWord("1") && !cmake::isTrueWord("OFF"), "true words");
    const fs::path root = fs::temp_directory_path() / "project";
    same(cmake::shownPath(root / "build" / "debug", root), "build/debug", "a path in the project");
    same(cmake::shownPath(root, root), ".", "the project itself");
    check(!cmake::isInside(root.parent_path() / "project2", root), "a name that only starts alike");
    same(cmake::regexEscaped("a.b+c(1)"), "a\\.b\\+c\\(1\\)", "an escaped expression");
}

// `argument` in the quotes that a shell here needs around a $.
std::string inShell(std::string_view argument) {
#if defined(_WIN32)
    return std::format("\"{}\"", argument);
#else
    return std::format("'{}'", argument);
#endif
}

void testCommands() {
    const auto shown = [](const Request& request) { return cmake::shown(cmake::commandOf(request)); };
    same(shown({.action = Action::Configure, .preset = "debug"}), "cmake --preset debug", "a preset");
    same(shown({.action = Action::Configure, .preset = "debug", .folder = "b", .sayFolder = true, .fresh = true}),
         "cmake --preset debug -B b --fresh", "a preset without a folder");
    same(shown({.action = Action::Configure,
                .folder = "build",
                .generator = "Ninja",
                .buildType = "Debug",
                .define = {"A=x y"},
                .forget = {"B"}}),
         "cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug -UB \"-DA=x y\"", "without a preset");
    same(shown({.action = Action::Build,
                .preset = "debug",
                .targets = {"app", "lib"},
                .jobs = 4,
                .cleanFirst = true,
                .verbose = true}),
         "cmake --build --preset debug --target app lib --parallel 4 --clean-first --verbose", "a build");
    same(
        shown(
            {.action = Action::Build, .folder = "build", .generator = "Ninja", .config = "Release", .keepGoing = true}),
        "cmake --build build --config Release -- -k 0", "a build in a folder");
    same(shown({.action = Action::Clean, .folder = "build", .cleanFirst = true}), "cmake --build build --target clean",
         "clean");
    same(shown({.action = Action::Test, .folder = "build", .tests = {"a.b"}}),
         "ctest --test-dir build -R " + inShell("^a\\.b$") + " --output-on-failure", "one test");
    same(shown({.action = Action::Test, .preset = "t", .label = "slow", .onlyFailed = true}),
         "ctest --preset t --rerun-failed -L slow --output-on-failure", "failed ones again");
    same(shown({.action = Action::Install, .folder = "build", .prefix = "out dir", .component = "dev", .strip = true}),
         "cmake --install build --prefix \"out dir\" --component dev --strip", "an install");
    same(shown({.action = Action::Package, .folder = "build", .generator = "ZIP"}),
         "cpack --config build/CPackConfig.cmake -B build/package -G ZIP", "a package");
    same(shown({.action = Action::Workflow, .preset = "all"}), "cmake --workflow --preset all", "a workflow");
    same(cmake::shown(std::vector<Request>{{.action = Action::Configure, .preset = "a"},
                                           {.action = Action::Build, .preset = "a"}}),
         "cmake --preset a && cmake --build --preset a", "two");
    same(cmake::join(cmake::splitArguments(R"(a "b c" --d="e f" "" \"g)"), "|"), "a|b c|--d=e f||\"g", "arguments");
}

void testCache() {
    const auto entries =
        cmake::parseCache("# comment\n\n//The build type,\n// chosen\nCMAKE_BUILD_TYPE:STRING=Debug\r\n"
                          "//Doc\nA=B:PATH=c=d\n\"Q:x\":BOOL=ON\nX:STRING=1\n"
                          "X-ADVANCED:INTERNAL=1\nCMAKE_BUILD_TYPE-STRINGS:INTERNAL=Debug;Release\n"
                          "CMAKE_HOME_DIRECTORY:INTERNAL=C:/p\nbroken\n");
    const auto find = [&](std::string_view name) -> const cmake::CacheEntry& {
        static const cmake::CacheEntry none;
        const auto found = std::ranges::find(entries, name, &cmake::CacheEntry::name);
        return found == entries.end() ? none : *found;
    };
    same(find("CMAKE_BUILD_TYPE").value, "Debug", "a value");
    same(find("CMAKE_BUILD_TYPE").help, "The build type, chosen", "help over two lines");
    same(cmake::join(find("CMAKE_BUILD_TYPE").choices, ","), "Debug,Release", "choices");
    check(find("X").advanced && !find("CMAKE_BUILD_TYPE").advanced, "advanced");
    same(find("Q:x").value, "ON", "a quoted name");
    check(find("CMAKE_HOME_DIRECTORY").name.empty(), "internal ones are left out");
    const auto values = cmake::parseCacheValues("CMAKE_HOME_DIRECTORY:INTERNAL=C:/p\n");
    same(values.at("CMAKE_HOME_DIRECTORY"), "C:/p", "but are among the values");
}

} // namespace

int main() {
    return runTests({{"json", testJson}, {"text", testText}, {"commands", testCommands}, {"cache", testCache}});
}
