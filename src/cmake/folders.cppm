// The build folders of a project.
export module cmake.folders;

import std;

import cmake.cache_file;
import cmake.file_api;
import cmake.text;
import cmake.types;

export namespace cmake {

/// What is in the build folder `path`, which needn't be there.
[[nodiscard]] BuildFolder readFolder(const fs::path& root, const fs::path& path);

/// The `known` ones, and those in the project's folder that were configured for it: right in it, or two folders deeper
/// in one that is called as build folders are.
[[nodiscard]] std::vector<BuildFolder> findFolders(const fs::path& root, const std::vector<std::string>& known,
                                                   const std::stop_token& stop);

/// Deletes a build folder. Throws std::runtime_error before it touches anything when `path` isn't one of this project,
/// or has more in it than a build's files: the project itself, a repository.
void removeFolder(const fs::path& root, const fs::path& path);

[[nodiscard]] bool isMultiConfig(std::string_view generator);

} // namespace cmake

module :private;

namespace cmake {

namespace {

bool isThere(const fs::path& path) {
    std::error_code ec;
    return fs::exists(path, ec);
}

/// Seconds since 1970, 0 for no file.
std::int64_t timeOf(const fs::path& path) {
    std::error_code ec;
    const fs::file_time_type time = fs::last_write_time(path, ec);
    if (ec) return 0;
    const auto ago = std::chrono::duration_cast<std::chrono::seconds>(fs::file_time_type::clock::now() - time);
    const auto now = std::chrono::system_clock::now().time_since_epoch();
    return (std::chrono::duration_cast<std::chrono::seconds>(now) - ago).count();
}

std::string valueOf(const std::map<std::string, std::string, std::less<>>& cache, std::string_view name) {
    const auto found = cache.find(name);
    return found == cache.end() ? "" : found->second;
}

bool isSame(const fs::path& a, const fs::path& b) {
    std::error_code ec;
    return fs::equivalent(a, b, ec) || (isInside(a, b) && isInside(b, a));
}

/// Whether the folder's cache is of this project.
bool isOurs(const fs::path& root, const fs::path& path) {
    const std::optional<std::string> text = readFile(path / "CMakeCache.txt");
    if (!text) return false;
    const std::string home = valueOf(parseCacheValues(*text), "CMAKE_HOME_DIRECTORY");
    return !home.empty() && isSame(pathOf(home), root);
}

/// The folders in `path`, without links and hidden ones.
std::vector<fs::path> foldersIn(const fs::path& path) {
    std::vector<fs::path> out;
    std::error_code ec;
    for (const fs::directory_entry& entry : fs::directory_iterator{path, ec}) {
        std::error_code ignored;
        if (entry.is_directory(ignored) && !entry.is_symlink(ignored) &&
            !textOf(entry.path().filename()).starts_with('.'))
            out.push_back(entry.path());
    }
    std::ranges::sort(out);
    return out;
}

bool isCalledBuild(const fs::path& path) {
    const std::string name = lower(textOf(path.filename()));
    return name.contains("build") || name == "out" || name == "bin";
}

} // namespace

bool isMultiConfig(std::string_view generator) {
    return generator.starts_with("Visual Studio") || generator == "Xcode" || generator == "Ninja Multi-Config";
}

BuildFolder readFolder(const fs::path& root, const fs::path& path) {
    BuildFolder out;
    out.path = shownPath(path, root);
    out.exists = isThere(path);
    const std::optional<std::string> text = out.exists ? readFile(path / "CMakeCache.txt") : std::nullopt;
    if (!text) return out;
    const auto cache = parseCacheValues(*text);
    out.generator = valueOf(cache, "CMAKE_GENERATOR");
    out.configured = !out.generator.empty();
    out.multiConfig = isMultiConfig(out.generator);
    if (out.multiConfig) {
        std::string configs = valueOf(cache, "CMAKE_CONFIGURATION_TYPES");
        if (configs.empty()) configs = "Debug;Release;MinSizeRel;RelWithDebInfo";
        for (const auto part : std::views::split(configs, ';'))
            out.configs.emplace_back(std::string_view{part});
    } else {
        out.buildType = valueOf(cache, "CMAKE_BUILD_TYPE");
    }
    out.prefix = valueOf(cache, "CMAKE_INSTALL_PREFIX");
    for (const char* file : {"CMakeFiles/TargetDirectories.txt", "build.ninja", "Makefile"}) {
        const std::int64_t time = timeOf(path / file);
        out.generated = out.generated || time > 0;
        out.time = std::max(out.time, time);
    }
    out.packs = isThere(path / "CPackConfig.cmake");
    out.tests = isThere(path / "CTestTestfile.cmake");
    return out;
}

std::vector<BuildFolder> findFolders(const fs::path& root, const std::vector<std::string>& known,
                                     const std::stop_token& stop) {
    std::vector<fs::path> found;
    const auto add = [&](const fs::path& path) {
        if (std::ranges::none_of(found, [&](const fs::path& there) { return isSame(there, path); }))
            found.push_back(path);
    };
    for (const std::string& path : known)
        add((root / pathOf(path)).lexically_normal());
    const auto look = [&](this const auto& self, const fs::path& in, int deeper) -> void {
        for (const fs::path& folder : foldersIn(in)) {
            if (stop.stop_requested()) return;
            if (isOurs(root, folder))
                add(folder);
            else if (deeper > 0 && (in != root || isCalledBuild(folder)))
                self(folder, deeper - 1);
        }
    };
    look(root, 2);
    std::vector<BuildFolder> out;
    for (const fs::path& path : found)
        out.push_back(readFolder(root, path));
    return out;
}

void removeFolder(const fs::path& root, const fs::path& path) {
    const std::string name = shownPath(path, root);
    if (isInside(root, path) || isSame(root, path))
        throw std::runtime_error{std::format("{} has the project itself in it", name)};
    std::error_code ec;
    if (fs::is_symlink(path, ec)) throw std::runtime_error{std::format("{} is a link", name)};
    if (!isOurs(root, path)) throw std::runtime_error{std::format("{} isn't a build folder of this project", name)};
    for (const char* own : {".git", "CMakeLists.txt"})
        if (isThere(path / own))
            throw std::runtime_error{std::format("{} has more in it than a build's files: {}", name, own)};
    fs::remove_all(path, ec);
    if (ec) throw std::runtime_error{std::format("Not all of {} could be deleted: {}", name, ec.message())};
}

} // namespace cmake
