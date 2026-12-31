// Preset files: what is read, what a preset comes to, and why one can't be used.
import std;

import cmake.preset_files;
import cmake.presets;
import cmake.text;
import cmake.types;
import cmake_testing;
import wrap.process;

namespace {

using namespace cmake_testing;
using cmake::Preset;
using cmake::PresetKind;
using cmake::Presets;

const wrap::Environment environment{{"HOME", "/home/me"}, {"PATH", "/bin"}};

Presets read(const Folder& folder) {
    return cmake::describe(cmake::readPresetFiles(folder.path, environment), folder.path, environment);
}

const Preset& find(const Presets& presets, PresetKind kind, std::string_view name) {
    static const Preset none;
    const auto found =
        std::ranges::find_if(presets.list, [&](const Preset& p) { return p.kind == kind && p.name == name; });
    return found == presets.list.end() ? none : *found;
}

std::string field(const Preset& preset, std::string_view group, std::string_view name) {
    for (const cmake::Field& f : preset.fields)
        if (f.group == group && f.name == name) return f.value;
    return "(none)";
}

void testInheritance() {
    const Folder folder{"presets"};
    folder.write("CMakePresets.json", R"({
        "version": 6,
        "include": ["more/base.json"],
        "configurePresets": [
            {"name": "debug", "inherits": ["base", "extra"], "displayName": "Debug of ${sourceDirName}",
             "description": "For ${hostSystemName}",
             "cacheVariables": {"CMAKE_BUILD_TYPE": "Debug", "GONE": null, "HOME_IS": "$env{HOME}/$env{SUB}",
                                "FLAG": true, "TYPED": {"type": "PATH", "value": "${fileDir}/x"}}},
            {"name": "release", "inherits": "debug", "binaryDir": "out/${presetName}",
             "cacheVariables": {"CMAKE_BUILD_TYPE": "Release"}}
        ],
        "buildPresets": [
            {"name": "debug", "configurePreset": "debug", "jobs": 4, "targets": ["app", "lib"]},
            {"name": "put", "configurePreset": "debug", "targets": "install"},
            {"name": "lost", "configurePreset": "nosuch"}
        ],
        "testPresets": [
            {"name": "debug", "configurePreset": "debug", "configuration": "Debug",
             "filter": {"include": {"label": "fast"}}, "output": {"outputOnFailure": true}}
        ],
        "packagePresets": [
            {"name": "in", "configurePreset": "debug", "generators": ["ZIP"], "packageDirectory": "p"},
            {"name": "beside", "configurePreset": "debug", "packageDirectory": "${sourceDir}/packages"}
        ],
        "workflowPresets": [
            {"name": "all", "steps": [{"type": "configure", "name": "debug"}, {"type": "build", "name": "debug"},
                                      {"type": "package", "name": "beside"}]}
        ]})");
    folder.write("more/base.json", R"({
        "version": 6,
        "configurePresets": [
            {"name": "base", "hidden": true, "generator": "Ninja", "binaryDir": "${sourceDir}/build/${presetName}",
             "environment": {"SUB": "a-$penv{HOME}"}, "cacheVariables": {"GONE": "1", "KEPT": "2"}},
            {"name": "extra", "hidden": true, "generator": "Other", "installDir": "${sourceDir}/../installed",
             "cacheVariables": {"KEPT": "3", "MORE": "4"}}
        ]})");
    const Presets presets = read(folder);
    same(presets.problem, "", "no problem");
    same(cmake::join(presets.files, ","), "CMakePresets.json,more/base.json", "files");
    same(presets.list.size(), 9, "hidden ones are left out");

    const Preset& debug = find(presets, PresetKind::Configure, "debug");
    same(debug.displayName, "Debug of " + cmake::textOf(folder.path.filename()), "display name");
    same(debug.folder, "build/debug", "the build folder has the name of the preset that inherits it");
    same(debug.generator, "Ninja", "the first of those it inherits wins");
    same(cmake::join(debug.inherits, ","), "base,extra", "inherits");
    same(field(debug, "Cache variables", "KEPT"), "2", "a variable of the first one");
    same(field(debug, "Cache variables", "MORE"), "4", "a variable of the second one");
    same(field(debug, "Cache variables", "GONE"), "(none)", "a variable that null takes away");
    same(field(debug, "Cache variables", "FLAG"), "TRUE", "a boolean");
    same(field(debug, "Cache variables", "HOME_IS"), "/home/me/a-/home/me", "environment macros");
    same(field(debug, "Cache variables", "TYPED"), cmake::textOf(folder.path) + "/x", "a typed one");
    check(debug.available && !std::ranges::contains(debug.sets, "GONE"), "available");

    const Preset& release = find(presets, PresetKind::Configure, "release");
    same(release.folder, "out/release", "a relative build folder");
    same(field(release, "Cache variables", "CMAKE_BUILD_TYPE"), "Release", "its own value wins");
    same(release.description, "", "a description isn't inherited");

    const Preset& build = find(presets, PresetKind::Build, "debug");
    same(build.folder, "build/debug", "a build preset has the folder of its configure preset");
    same(field(build, "", "Targets"), "app, lib", "targets");
    same(field(build, "", "Jobs"), "4", "jobs");
    same(field(build, "Environment", "SUB"), "a-/home/me", "and its environment");
    same(find(presets, PresetKind::Build, "put").outside,
         cmake::textOf((folder.path / "../installed").lexically_normal()), "a build that installs");
    same(find(presets, PresetKind::Build, "lost").why, "There is no configure preset nosuch", "a lost one");
    same(field(find(presets, PresetKind::Test, "debug"), "", "filter.include.label"), "fast", "a filter");
    same(find(presets, PresetKind::Package, "in").outside, "", "packages in the build folder");
    same(find(presets, PresetKind::Package, "beside").outside, "packages", "packages beside it");
    const Preset& all = find(presets, PresetKind::Workflow, "all");
    check(all.configurePreset == "debug" && all.folder == "build/debug" && all.outside == "packages", "a workflow");
}

void testConditions() {
    const Folder folder{"conditions"};
    folder.write("CMakePresets.json", R"({"version": 6, "configurePresets": [
        {"name": "never", "condition": false},
        {"name": "never2", "inherits": "never", "condition": null},
        {"name": "equal", "condition": {"type": "equals", "lhs": "$env{HOME}", "rhs": "/home/me"}},
        {"name": "other", "condition": {"type": "notEquals", "lhs": "$env{HOME}", "rhs": "/home/me"}},
        {"name": "list", "condition": {"type": "inList", "string": "b", "list": ["a", "b"]}},
        {"name": "match", "condition": {"type": "matches", "string": "abc", "regex": "^a.c$"}},
        {"name": "not", "condition": {"type": "not", "condition": {"type": "allOf", "conditions": [
            {"type": "const", "value": true}, {"type": "const", "value": false}]}}},
        {"name": "vendor", "generator": "$vendor{x.y}"}],
      "buildPresets": [{"name": "never", "configurePreset": "never"}]})");
    const Presets presets = read(folder);
    std::string available;
    for (const Preset& preset : presets.list)
        if (preset.available) available += preset.name + " ";
    check(available.starts_with("never2 equal list match not"), "available: " + available);
    same(find(presets, PresetKind::Build, "never").why, "Its configure preset never can't be used here", "of a build");
}

void testBroken() {
    const Folder folder{"broken"};
    same(read(folder).files.size(), 0, "no files");
    folder.write("CMakePresets.json", R"({"version": 6, "include": ["CMakePresets.json", "nosuch.json"],
        "configurePresets": [{"name": "a", "inherits": "b"}, {"name": "b", "inherits": "a"}]})");
    Presets presets = read(folder);
    same(presets.problem, "nosuch.json: it can't be read", "a missing one");
    same(presets.list.size(), 2, "the others are read, once");
    check(presets.list.front().why.starts_with("It inherits itself"), "a circle");
    folder.write("CMakePresets.json", "{\n  \"version\": 6,,\n}");
    presets = read(folder);
    check(presets.problem.starts_with("CMakePresets.json: ") && presets.list.empty(), "no JSON: " + presets.problem);
}

void testList() {
    const auto offered = cmake::parsePresetList("Available configure presets:\n\n  \"debug\"   - Debug\n  \"a b\"\n\n"
                                                "Available test presets:\n\n  \"debug\"\n");
    same(offered.size(), 2, "kinds");
    check(offered.at(PresetKind::Configure).contains("a b") && offered.at(PresetKind::Test).contains("debug"), "names");
    Presets presets;
    presets.list.resize(2);
    presets.list[0].name = presets.list[1].name = "debug";
    presets.list[0].why = "x";
    presets.list[1].kind = PresetKind::Build;
    cmake::setAvailable(presets, offered);
    check(presets.list[0].available && presets.list[0].why.empty(), "cmake offers it");
    check(!presets.list[1].available && !presets.list[1].why.empty(), "and not the other");
}

} // namespace

int main() {
    return runTests(
        {{"inheritance", testInheritance}, {"conditions", testConditions}, {"broken", testBroken}, {"list", testList}});
}
