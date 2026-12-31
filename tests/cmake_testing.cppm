// What the tests of the cmake side share: checks that print what failed, and projects made in temporary folders.
export module cmake_testing;

import std;

import cmake.text;

export namespace cmake_testing {

namespace fs = std::filesystem;

int failures = 0, checks = 0;

void check(bool ok, std::string_view what, std::source_location where = std::source_location::current()) {
    ++checks;
    if (ok) return;
    ++failures;
    std::cerr << std::format("FAIL line {}: {}\n", where.line(), what);
}

template <class T>
void same(const T& got, const std::type_identity_t<T>& wanted, std::string_view what,
          std::source_location where = std::source_location::current()) {
    check(got == wanted, std::format("{}: got '{}', not '{}'", what, got, wanted), where);
}

/// A folder that is removed with its files.
struct Folder {
    fs::path path;
    explicit Folder(std::string_view name) {
        static std::random_device random;
        path = fs::canonical(fs::temp_directory_path()) /
               cmake::pathOf(std::format("imlui_cmake {} {:08x}", name, random()));
        fs::create_directories(path);
    }
    ~Folder() {
        std::error_code ec;
        fs::remove_all(path, ec);
    }
    Folder(const Folder&) = delete;
    Folder& operator=(const Folder&) = delete;

    void write(std::string_view name, std::string_view text) const {
        const fs::path file = path / cmake::pathOf(name);
        fs::create_directories(file.parent_path());
        std::ofstream{file, std::ios::binary} << text;
    }
};

/// What `call` throws, or "".
std::string errorOf(const std::function<void()>& call) {
    try {
        call();
    } catch (const std::exception& error) {
        return error.what();
    }
    return {};
}

using Tests = std::initializer_list<std::pair<std::string_view, void (*)()>>;

/// Runs each, and returns the exit code.
int runTests(Tests tests) {
    for (const auto& [name, test] : tests)
        if (const std::string error = errorOf(test); !error.empty())
            check(false, std::format("{} threw: {}", name, error));
    std::cout << std::format("{} of {} checks passed\n", checks - failures, checks);
    return failures == 0 ? 0 : 1;
}

} // namespace cmake_testing
