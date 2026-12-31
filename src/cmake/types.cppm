// What the app knows about a project: plain values, which scripts get as tables.
export module cmake.types;

import std;

import imlui;

export namespace cmake {

enum class PresetKind { Configure, Build, Test, Package, Workflow };
/// What a command does.
enum class Action { Configure, Build, Clean, Test, Install, Package, Workflow, Run };
/// What a line of the output is.
enum class Mark { Plain, Command, Error, Warning, Note, Good };
enum class TestResult { Unknown, Passed, Failed, Skipped, NotRun };

/// The project's folder and the cmake that is used.
struct Info {
    std::string root;        ///< the folder with the CMakeLists.txt
    std::string name;        ///< the folder's name
    std::string version;     ///< cmake's: "4.1.2"
    std::string problem;     ///< why nothing works: no CMakeLists.txt, no cmake; "" for nothing
    bool hasPresets = false; ///< there is a CMakePresets.json or a CMakeUserPresets.json
    bool operator==(const Info&) const = default;
};

/// A line of what a preset comes to.
struct Field {
    std::string group; ///< "", "Cache variables", "Environment", "Steps"
    std::string name;
    std::string value;
    bool operator==(const Field&) const = default;
};

/// A preset that isn't hidden, with all it inherits, its macros expanded.
struct Preset {
    PresetKind kind = PresetKind::Configure;
    std::string name;
    std::string displayName;
    std::string description;
    std::string file;                  ///< the one it is in, from the project's folder on
    std::vector<std::string> inherits; ///< as the file has them
    std::string configurePreset;       ///< the one it is for; a workflow's first step
    std::string folder;                ///< the build folder, from the project's folder on; "" when none is said
    std::string generator;
    std::string config;            ///< of a build, a test or a package preset: "Release"
    bool available = true;         ///< cmake would take it here
    std::string why;               ///< why it wouldn't
    std::string outside;           ///< a folder outside of the build folder that it writes to; "" for none
    std::vector<std::string> sets; ///< the names of the cache variables it sets
    std::vector<Field> fields;     ///< all it comes to, in the order to show it
    bool operator==(const Preset&) const = default;
};

struct Presets {
    std::vector<Preset> list;
    std::vector<std::string> files; ///< all that were read
    std::string problem;            ///< what is wrong with the files; "" for nothing
    bool operator==(const Presets&) const = default;
};

struct Generator {
    std::string name;
    bool multiConfig = false;           ///< one build folder has all the configurations
    bool found = true;                  ///< its build tool is there, as far as that can be told
    std::vector<std::string> platforms; ///< that -A takes; none for most
    bool operator==(const Generator&) const = default;
};

/// A folder that cmake has configured for this project, or that a preset names.
struct BuildFolder {
    std::string path; ///< from the project's folder on, when it is in there
    bool exists = false;
    bool configured = false; ///< it has a cache
    bool generated = false;  ///< it has build files, so a configure has worked
    std::string generator;
    std::string buildType;
    bool multiConfig = false;
    std::vector<std::string> configs; ///< of a multi-config generator
    std::string prefix;               ///< where an install goes
    bool packs = false;               ///< the project uses CPack
    bool tests = false;               ///< the project has tests
    std::int64_t time = 0;            ///< when it was configured last, Unix seconds; 0 for never
    bool operator==(const BuildFolder&) const = default;
};

struct Target {
    std::string name;
    std::string type;   ///< "executable", "static library", "shared library", "module library", "object library",
                        ///< "interface library", "utility"
    std::string file;   ///< what it makes, from the project's folder on; "" for nothing
    std::string folder; ///< where its CMakeLists.txt is
    std::string place;  ///< where it is defined: "src/CMakeLists.txt:12"
    int sources = 0;    ///< how many source files it has
    std::vector<std::string> needs; ///< the targets that are built before it
    bool runs = false;              ///< it is a program
    bool operator==(const Target&) const = default;
};

struct Targets {
    std::vector<Target> list;
    std::vector<std::string> components; ///< that an install can be of
    bool known = false;                  ///< cmake has told them: it does at a configure once this app has asked for it
    bool operator==(const Targets&) const = default;
};

/// A variable of CMakeCache.txt.
struct CacheEntry {
    std::string name;
    std::string type; ///< "BOOL", "STRING", "PATH", "FILEPATH", "UNINITIALIZED", "STATIC"
    std::string value;
    std::string help;
    bool advanced = false;
    std::vector<std::string> choices; ///< the values the project offers for it
    bool operator==(const CacheEntry&) const = default;
};

struct TestCase {
    std::string name;
    std::vector<std::string> labels;
    std::string command;
    std::string folder; ///< where it runs
    bool disabled = false;
    TestResult result = TestResult::Unknown; ///< of the last run
    double seconds = 0;
    std::string output; ///< of the last run
    bool operator==(const TestCase&) const = default;
};

/// How a test went.
struct TestRun {
    std::string name;
    TestResult result = TestResult::Unknown;
    double seconds = 0;
    bool operator==(const TestRun&) const = default;
};

/// One command. What isn't set isn't said to cmake.
struct Request {
    Action action = Action::Build;
    std::string preset = {};               ///< of the action's kind
    std::string folder = {};               ///< the build folder, from the project's folder on
    bool sayFolder = false;                ///< configure: say `folder` beside the preset, which has none
    bool fresh = false;                    ///< configure: forget the cache first
    std::string generator = {};            ///< configure; or what a package is made with
    std::string platform = {};             ///< configure
    std::string buildType = {};            ///< configure
    std::vector<std::string> define = {};  ///< configure: "NAME=value" or "NAME:TYPE=value"
    std::vector<std::string> forget = {};  ///< configure: names of cache variables
    std::vector<std::string> targets = {}; ///< build; none: the default one
    std::string config = {};               ///< all but configure, of a multi-config generator
    int jobs = 0;                          ///< build, test; 0: the tool's own choice
    bool cleanFirst = false;               ///< build
    bool verbose = false;                  ///< build, test
    bool keepGoing = false;                ///< build: go on after an error, of Ninja and Make
    std::vector<std::string> tests = {};   ///< test: only these
    std::string matching = {};             ///< test: only those whose names match this regular expression
    std::string without = {};              ///< test: not those whose names match this one
    std::string label = {};                ///< test: only those with a label that matches this one
    bool onlyFailed = false;               ///< test: only those that failed the last time
    std::string prefix = {};               ///< install
    std::string component = {};            ///< install
    bool strip = false;                    ///< install
    std::string program = {};              ///< run: from the project's folder on
    std::string arguments = {};            ///< run: as one would type them
    bool operator==(const Request&) const = default;
};

/// A line of a command's output.
struct Line {
    std::int64_t id = 0; ///< its number, from 1 on
    std::string text;
    Mark mark = Mark::Plain;
    bool operator==(const Line&) const = default;
};

/// An error or a warning in the output.
struct Problem {
    std::int64_t line = 0; ///< Line::id
    bool error = true;     ///< else a warning
    std::string text;
    std::string file;      ///< "" for none
    int row = 0;           ///< in the file; 0 for none
    std::string details{}; ///< of a compiler's crash, in lines: what it was doing, its last words, files for a report
    bool operator==(const Problem&) const = default;
};

/// How the commands of one run went.
struct Outcome {
    int exitCode = 0;
    bool passed = false;
    bool stopped = false; ///< by the user
    double seconds = 0;
    int errors = 0;
    int warnings = 0;
    std::string failed; ///< the command that failed; "" for none
    bool operator==(const Outcome&) const = default;
};

/// Texts that are others once something was changed, by whomever.
struct Signs {
    std::string presets;
    std::string folder; ///< the build folder's cache and build files
    bool operator==(const Signs&) const = default;
};

} // namespace cmake

export template <>
struct imlui::EnumNames<cmake::PresetKind> {
    static constexpr std::string_view name = "CmakePresetKind";
    static constexpr std::pair<cmake::PresetKind, std::string_view> values[] = {
        {cmake::PresetKind::Configure, "configure"},
        {cmake::PresetKind::Build, "build"},
        {cmake::PresetKind::Test, "test"},
        {cmake::PresetKind::Package, "package"},
        {cmake::PresetKind::Workflow, "workflow"}};
};
export template <>
struct imlui::EnumNames<cmake::Action> {
    static constexpr std::string_view name = "CmakeAction";
    static constexpr std::pair<cmake::Action, std::string_view> values[] = {
        {cmake::Action::Configure, "configure"}, {cmake::Action::Build, "build"},
        {cmake::Action::Clean, "clean"},         {cmake::Action::Test, "test"},
        {cmake::Action::Install, "install"},     {cmake::Action::Package, "package"},
        {cmake::Action::Workflow, "workflow"},   {cmake::Action::Run, "run"}};
};
export template <>
struct imlui::EnumNames<cmake::Mark> {
    static constexpr std::string_view name = "CmakeOutputMark";
    static constexpr std::pair<cmake::Mark, std::string_view> values[] = {
        {cmake::Mark::Plain, "plain"},     {cmake::Mark::Command, "command"}, {cmake::Mark::Error, "error"},
        {cmake::Mark::Warning, "warning"}, {cmake::Mark::Note, "note"},       {cmake::Mark::Good, "good"}};
};
export template <>
struct imlui::EnumNames<cmake::TestResult> {
    static constexpr std::string_view name = "CmakeTestResult";
    static constexpr std::pair<cmake::TestResult, std::string_view> values[] = {{cmake::TestResult::Unknown, "unknown"},
                                                                                {cmake::TestResult::Passed, "passed"},
                                                                                {cmake::TestResult::Failed, "failed"},
                                                                                {cmake::TestResult::Skipped, "skipped"},
                                                                                {cmake::TestResult::NotRun, "notRun"}};
};
export template <>
struct imlui::LuaFields<cmake::Info> {
    static constexpr std::string_view name = "CmakeInfo";
    static constexpr std::tuple fields{
        imlui::field("root", &cmake::Info::root), imlui::field("name", &cmake::Info::name),
        imlui::field("version", &cmake::Info::version), imlui::field("problem", &cmake::Info::problem),
        imlui::field("hasPresets", &cmake::Info::hasPresets)};
};
export template <>
struct imlui::LuaFields<cmake::Field> {
    static constexpr std::string_view name = "CmakeField";
    static constexpr std::tuple fields{imlui::field("group", &cmake::Field::group),
                                       imlui::field("name", &cmake::Field::name),
                                       imlui::field("value", &cmake::Field::value)};
};
export template <>
struct imlui::LuaFields<cmake::Preset> {
    static constexpr std::string_view name = "CmakePreset";
    static constexpr std::tuple fields{imlui::field("kind", &cmake::Preset::kind),
                                       imlui::field("name", &cmake::Preset::name),
                                       imlui::field("displayName", &cmake::Preset::displayName),
                                       imlui::field("description", &cmake::Preset::description),
                                       imlui::field("file", &cmake::Preset::file),
                                       imlui::field("inherits", &cmake::Preset::inherits),
                                       imlui::field("configurePreset", &cmake::Preset::configurePreset),
                                       imlui::field("folder", &cmake::Preset::folder),
                                       imlui::field("generator", &cmake::Preset::generator),
                                       imlui::field("config", &cmake::Preset::config),
                                       imlui::field("available", &cmake::Preset::available),
                                       imlui::field("why", &cmake::Preset::why),
                                       imlui::field("outside", &cmake::Preset::outside),
                                       imlui::field("sets", &cmake::Preset::sets),
                                       imlui::field("fields", &cmake::Preset::fields)};
};
export template <>
struct imlui::LuaFields<cmake::Presets> {
    static constexpr std::string_view name = "CmakePresets";
    static constexpr std::tuple fields{imlui::field("list", &cmake::Presets::list),
                                       imlui::field("files", &cmake::Presets::files),
                                       imlui::field("problem", &cmake::Presets::problem)};
};
export template <>
struct imlui::LuaFields<cmake::Generator> {
    static constexpr std::string_view name = "CmakeGenerator";
    static constexpr std::tuple fields{
        imlui::field("name", &cmake::Generator::name), imlui::field("multiConfig", &cmake::Generator::multiConfig),
        imlui::field("found", &cmake::Generator::found), imlui::field("platforms", &cmake::Generator::platforms)};
};
export template <>
struct imlui::LuaFields<cmake::BuildFolder> {
    static constexpr std::string_view name = "CmakeBuildFolder";
    static constexpr std::tuple fields{imlui::field("path", &cmake::BuildFolder::path),
                                       imlui::field("exists", &cmake::BuildFolder::exists),
                                       imlui::field("configured", &cmake::BuildFolder::configured),
                                       imlui::field("generated", &cmake::BuildFolder::generated),
                                       imlui::field("generator", &cmake::BuildFolder::generator),
                                       imlui::field("buildType", &cmake::BuildFolder::buildType),
                                       imlui::field("multiConfig", &cmake::BuildFolder::multiConfig),
                                       imlui::field("configs", &cmake::BuildFolder::configs),
                                       imlui::field("prefix", &cmake::BuildFolder::prefix),
                                       imlui::field("packs", &cmake::BuildFolder::packs),
                                       imlui::field("tests", &cmake::BuildFolder::tests),
                                       imlui::field("time", &cmake::BuildFolder::time)};
};
export template <>
struct imlui::LuaFields<cmake::Target> {
    static constexpr std::string_view name = "CmakeTarget";
    static constexpr std::tuple fields{
        imlui::field("name", &cmake::Target::name),   imlui::field("type", &cmake::Target::type),
        imlui::field("file", &cmake::Target::file),   imlui::field("folder", &cmake::Target::folder),
        imlui::field("place", &cmake::Target::place), imlui::field("sources", &cmake::Target::sources),
        imlui::field("needs", &cmake::Target::needs), imlui::field("runs", &cmake::Target::runs)};
};
export template <>
struct imlui::LuaFields<cmake::Targets> {
    static constexpr std::string_view name = "CmakeTargets";
    static constexpr std::tuple fields{imlui::field("list", &cmake::Targets::list),
                                       imlui::field("components", &cmake::Targets::components),
                                       imlui::field("known", &cmake::Targets::known)};
};
export template <>
struct imlui::LuaFields<cmake::CacheEntry> {
    static constexpr std::string_view name = "CmakeCacheEntry";
    static constexpr std::tuple fields{
        imlui::field("name", &cmake::CacheEntry::name),         imlui::field("type", &cmake::CacheEntry::type),
        imlui::field("value", &cmake::CacheEntry::value),       imlui::field("help", &cmake::CacheEntry::help),
        imlui::field("advanced", &cmake::CacheEntry::advanced), imlui::field("choices", &cmake::CacheEntry::choices)};
};
export template <>
struct imlui::LuaFields<cmake::TestCase> {
    static constexpr std::string_view name = "CmakeTestCase";
    static constexpr std::tuple fields{
        imlui::field("name", &cmake::TestCase::name),         imlui::field("labels", &cmake::TestCase::labels),
        imlui::field("command", &cmake::TestCase::command),   imlui::field("folder", &cmake::TestCase::folder),
        imlui::field("disabled", &cmake::TestCase::disabled), imlui::field("result", &cmake::TestCase::result),
        imlui::field("seconds", &cmake::TestCase::seconds),   imlui::field("output", &cmake::TestCase::output)};
};
export template <>
struct imlui::LuaFields<cmake::TestRun> {
    static constexpr std::string_view name = "CmakeTestRun";
    static constexpr std::tuple fields{imlui::field("name", &cmake::TestRun::name),
                                       imlui::field("result", &cmake::TestRun::result),
                                       imlui::field("seconds", &cmake::TestRun::seconds)};
};
export template <>
struct imlui::LuaFields<cmake::Request> {
    static constexpr std::string_view name = "CmakeRequest";
    static constexpr std::tuple fields{imlui::field("action", &cmake::Request::action),
                                       imlui::field("preset", &cmake::Request::preset),
                                       imlui::field("folder", &cmake::Request::folder),
                                       imlui::field("sayFolder", &cmake::Request::sayFolder),
                                       imlui::field("fresh", &cmake::Request::fresh),
                                       imlui::field("generator", &cmake::Request::generator),
                                       imlui::field("platform", &cmake::Request::platform),
                                       imlui::field("buildType", &cmake::Request::buildType),
                                       imlui::field("define", &cmake::Request::define),
                                       imlui::field("forget", &cmake::Request::forget),
                                       imlui::field("targets", &cmake::Request::targets),
                                       imlui::field("config", &cmake::Request::config),
                                       imlui::field("jobs", &cmake::Request::jobs),
                                       imlui::field("cleanFirst", &cmake::Request::cleanFirst),
                                       imlui::field("verbose", &cmake::Request::verbose),
                                       imlui::field("keepGoing", &cmake::Request::keepGoing),
                                       imlui::field("tests", &cmake::Request::tests),
                                       imlui::field("matching", &cmake::Request::matching),
                                       imlui::field("without", &cmake::Request::without),
                                       imlui::field("label", &cmake::Request::label),
                                       imlui::field("onlyFailed", &cmake::Request::onlyFailed),
                                       imlui::field("prefix", &cmake::Request::prefix),
                                       imlui::field("component", &cmake::Request::component),
                                       imlui::field("strip", &cmake::Request::strip),
                                       imlui::field("program", &cmake::Request::program),
                                       imlui::field("arguments", &cmake::Request::arguments)};
};
export template <>
struct imlui::LuaFields<cmake::Line> {
    static constexpr std::string_view name = "CmakeLine";
    static constexpr std::tuple fields{imlui::field("id", &cmake::Line::id), imlui::field("text", &cmake::Line::text),
                                       imlui::field("mark", &cmake::Line::mark)};
};
export template <>
struct imlui::LuaFields<cmake::Problem> {
    static constexpr std::string_view name = "CmakeProblem";
    static constexpr std::tuple fields{
        imlui::field("line", &cmake::Problem::line), imlui::field("error", &cmake::Problem::error),
        imlui::field("text", &cmake::Problem::text), imlui::field("file", &cmake::Problem::file),
        imlui::field("row", &cmake::Problem::row),   imlui::field("details", &cmake::Problem::details)};
};
export template <>
struct imlui::LuaFields<cmake::Outcome> {
    static constexpr std::string_view name = "CmakeOutcome";
    static constexpr std::tuple fields{
        imlui::field("exitCode", &cmake::Outcome::exitCode), imlui::field("passed", &cmake::Outcome::passed),
        imlui::field("stopped", &cmake::Outcome::stopped),   imlui::field("seconds", &cmake::Outcome::seconds),
        imlui::field("errors", &cmake::Outcome::errors),     imlui::field("warnings", &cmake::Outcome::warnings),
        imlui::field("failed", &cmake::Outcome::failed)};
};
export template <>
struct imlui::LuaFields<cmake::Signs> {
    static constexpr std::string_view name = "CmakeSigns";
    static constexpr std::tuple fields{imlui::field("presets", &cmake::Signs::presets),
                                       imlui::field("folder", &cmake::Signs::folder)};
};
