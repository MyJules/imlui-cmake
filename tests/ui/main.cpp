// The screens' tests: the app's scripts over a made-up project, of another kind for the tests in plain/, broken/,
// missing/ and empty/; for those in real/ over the real cmake and a small project in a temporary folder.
import std;
import imlui.testing;
import imlui.embedded.cmake_app;
import imlui.embedded.cmake_ui_tests;
import cmake.cmake_program;
import cmake.project;
import cmake.text;
import cmake_testing;
import made_up;

namespace {

/// A project with a program that cmake alone makes, as no compiler has to be there.
void writeProject(const cmake_testing::Folder& folder) {
    folder.write("CMakeLists.txt", R"(cmake_minimum_required(VERSION 3.25)
project(small LANGUAGES NONE)
option(LOUD "Says it louder" OFF)
add_custom_target(hello ALL COMMAND ${CMAKE_COMMAND} -E echo "loud ${LOUD}")
add_custom_target(slow COMMAND ${CMAKE_COMMAND} -E sleep 60)
enable_testing()
add_test(NAME good COMMAND ${CMAKE_COMMAND} -E echo fine)
add_test(NAME bad COMMAND ${CMAKE_COMMAND} -E cat nosuch)
)");
    folder.write("CMakePresets.json", R"({"version": 6,
"configurePresets": [{"name": "dev", "generator": "Ninja", "binaryDir": "${sourceDir}/build/${presetName}"}],
"buildPresets": [{"name": "dev", "configurePreset": "dev"}]})");
}

} // namespace

int main(int argc, char** argv) {
    imlui::testing::UiTests tests{imlui::testing::defaultConfig(argc, argv, imlui::embedded::cmake_app::packages(),
                                                                imlui::embedded::cmake_ui_tests::packages())};
    tests.setUp([](imlui::testing::TestHost& host) {
        if (host.test().starts_with("real/")) {
            static std::optional<cmake_testing::Folder> folder; // gone with the next test's, or at the end
            folder.emplace("screens");
            writeProject(*folder);
            cmake::Project::install(host, std::make_shared<cmake::CMakeProgram>(folder->path),
                                    cmake::textOf(folder->path));
            return;
        }
        using enum made_up::Kind;
        constexpr std::pair<std::string_view, made_up::Kind> folders[] = {
            {"plain/", Plain}, {"broken/", Broken}, {"missing/", Missing}, {"empty/", Empty}};
        auto kind = Full;
        for (const auto& [folder, of] : folders)
            if (host.test().starts_with(folder)) kind = of;
        auto project = std::make_shared<made_up::MadeUp>(kind);
        cmake::Project::install(host, project, "/work/sample");
        host.registerSingleton("fake", std::make_shared<made_up::Fake>(project));
        if (host.test().ends_with("::what was in use the last time is in use again"))
            host.store("projects.lua",
                       "{\n"
                       "    [\"/work/sample\"] = { preset = \"release\", folder = \"build/release\", jobs = 6,\n"
                       "        config = 5, results = { [\"build/debug build\"] = { passed = false, time = 1 } } },\n"
                       "    [\"/work/other\"] = { preset = \"other\", time = 1 },\n"
                       "}\n");
    });
    return tests.run();
}
