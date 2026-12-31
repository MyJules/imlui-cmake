// What is read from build folders, and which of them are deleted.
import std;

import cmake.file_api;
import cmake.folders;
import cmake.test_files;
import cmake.text;
import cmake.types;
import cmake_testing;

namespace {

using namespace cmake_testing;

std::string cacheOf(const fs::path& root, std::string_view more = "") {
    return std::format("CMAKE_GENERATOR:INTERNAL=Ninja\nCMAKE_BUILD_TYPE:STRING=Debug\n"
                       "CMAKE_HOME_DIRECTORY:INTERNAL={}\n{}",
                       cmake::textOf(root), more);
}

void testTargets() {
    const Folder folder{"api"};
    const fs::path build = folder.path / "build";
    check(!cmake::readTargets(folder.path, build, "", {}).known, "nothing yet");
    cmake::writeQuery(build);
    check(fs::exists(build / ".cmake/api/v1/query/client-imlui-cmake/query.json"), "the query");
    const auto reply = [&](std::string_view name, std::string_view text) {
        folder.write(std::format("build/.cmake/api/v1/reply/{}", name), text);
    };
    reply("index-1.json", R"({"objects": []})");
    reply("index-2.json", R"({"objects": [{"kind": "cache", "jsonFile": "c.json"},
                                          {"kind": "codemodel", "jsonFile": "model.json"}]})");
    reply("model.json", R"({"configurations": [
        {"name": "Debug", "directories": [{"source": "."}, {"source": "src", "jsonFile": "dir.json"}],
         "targets": [{"id": "app::1", "name": "app", "jsonFile": "app.json"},
                     {"id": "lib::1", "name": "lib", "jsonFile": "lib.json"},
                     {"id": "all::1", "name": "ALL_BUILD", "jsonFile": "all.json"}]},
        {"name": "Release", "targets": []}]})");
    reply("dir.json", R"({"installers": [{"component": "dev"}, {"component": "app"}, {"component": "dev"}]})");
    reply("app.json", R"({"name": "app", "type": "EXECUTABLE", "nameOnDisk": "app.exe",
        "artifacts": [{"path": "bin/app.pdb"}, {"path": "bin/app.exe"}], "paths": {"source": "src"},
        "backtrace": 1, "backtraceGraph": {"files": ["src/CMakeLists.txt"], "nodes": [{"file": 0}, {"file": 0, "line": 7}]},
        "dependencies": [{"id": "lib::1"}, {"id": "gone::1"}], "sources": [{}, {}]})");
    reply("lib.json", R"({"name": "lib", "type": "STATIC_LIBRARY"})");
    reply("all.json", R"({"name": "ALL_BUILD", "type": "UTILITY", "isGeneratorProvided": true})");
    const cmake::Targets targets = cmake::readTargets(folder.path, build, "", {});
    check(targets.known && targets.list.size() == 2, "targets");
    if (targets.list.size() != 2) return;
    const cmake::Target& app = targets.list[0];
    same(app.file, "build/bin/app.exe", "the program's file");
    same(app.place, "src/CMakeLists.txt:7", "its place");
    check(app.runs && app.type == "executable" && app.sources == 2, "a program");
    same(cmake::join(app.needs, ","), "lib", "what it needs");
    same(targets.list[1].type, "static library", "a library");
    same(cmake::join(targets.components, ","), "app,dev", "components");
    check(cmake::readTargets(folder.path, build, "Release", {}).list.empty(), "another configuration");
}

void testTestList() {
    const auto tests = cmake::parseTestList(R"(a warning
        {"tests": [{"name": "one", "command": ["C:/p/one.exe", "a b"], "properties": [
            {"name": "LABELS", "value": ["fast", "x"]}, {"name": "DISABLED", "value": true},
            {"name": "WORKING_DIRECTORY", "value": "C:/p/build"}]}, {"name": "two"}]})",
                                            cmake::pathOf("C:/p"));
    same(tests.size(), 2, "tests");
    same(cmake::join(tests[0].labels, ","), "fast,x", "labels");
    check(tests[0].disabled && tests[0].command.ends_with("one.exe \"a b\""), "command: " + tests[0].command);
    check(!errorOf([] { (void)cmake::parseTestList("no", {}); }).empty(), "no list");
}

void testFolders() {
    const Folder folder{"folders"};
    folder.write("CMakeLists.txt", "");
    folder.write("build/debug/CMakeCache.txt", cacheOf(folder.path));
    folder.write("build/debug/build.ninja", "");
    folder.write("cmake-build/CMakeCache.txt",
                 "CMAKE_GENERATOR:INTERNAL=Ninja Multi-Config\nCMAKE_CONFIGURATION_TYPES:STRING=Debug;Release\n"
                 "CMAKE_HOME_DIRECTORY:INTERNAL=" +
                     cmake::textOf(folder.path) + "\n");
    folder.write("build/other/CMakeCache.txt", cacheOf(folder.path.parent_path()));
    folder.write("src/deep/CMakeCache.txt", cacheOf(folder.path));
    const auto folders = cmake::findFolders(folder.path, {"build/release", "build/debug"}, {});
    std::string got;
    for (const cmake::BuildFolder& one : folders)
        got +=
            std::format("{} {}{}{} {}|", one.path, one.configured ? 'c' : '-', one.generated ? 'g' : '-',
                        one.multiConfig ? 'm' : '-', one.multiConfig ? cmake::join(one.configs, ",") : one.buildType);
    same(got, "build/release --- |build/debug cg- Debug|cmake-build c-m Debug,Release|", "folders");
}

void testRemoving() {
    const Folder folder{"removing"};
    const auto remove = [&](const fs::path& path) { return errorOf([&] { cmake::removeFolder(folder.path, path); }); };
    folder.write("CMakeLists.txt", "");
    folder.write("src/a.cpp", "");
    folder.write("inside/project/build/CMakeCache.txt", "");
    folder.write("build/CMakeCache.txt", cacheOf(folder.path));
    folder.write("build/x/y", "");
    folder.write("CMakeCache.txt", cacheOf(folder.path));
    check(!remove(folder.path).empty(), "never the project");
    check(!remove(folder.path.parent_path()).empty(), "nor a folder around it");
    check(!remove(folder.path / "src").empty(), "nor one without a cache");
    check(!remove(folder.path / "nosuch").empty(), "nor one that isn't there");
    folder.write("other/CMakeCache.txt", cacheOf(folder.path / "inside"));
    check(!remove(folder.path / "other").empty(), "nor one of another project");
    folder.write("mixed/CMakeCache.txt", cacheOf(folder.path));
    folder.write("mixed/.git/HEAD", "");
    check(!remove(folder.path / "mixed").empty(), "nor one with a repository");
    check(fs::exists(folder.path / "src/a.cpp") && fs::exists(folder.path / "mixed/.git/HEAD"), "all is there");

    // What a link in it leads to stays.
    std::error_code ec;
    fs::create_directory_symlink(folder.path / "src", folder.path / "build/link", ec);
    same(remove(folder.path / "build"), "", "a build folder");
    check(!fs::exists(folder.path / "build") && fs::exists(folder.path / "src/a.cpp"), "is gone, and only it");
}

} // namespace

int main() {
    return runTests(
        {{"targets", testTargets}, {"test list", testTestList}, {"folders", testFolders}, {"removing", testRemoving}});
}
