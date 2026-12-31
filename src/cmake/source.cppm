// Where the data of a project comes from: cmake and its files in the app, made-up data in the screens' tests.
export module cmake.source;

import std;

import cmake.types;

export namespace cmake {

struct Ended {
    int exitCode = 0;
    bool stopped = false;
};

/// Every call is on a worker thread, several at once, and may take long: it returns early once `stop` is requested.
/// Failures throw std::runtime_error with a message for the user.
class Source {
public:
    Source() = default;
    virtual ~Source() = default;
    Source(const Source&) = delete;
    Source& operator=(const Source&) = delete;

    [[nodiscard]] virtual Info info(std::stop_token stop) = 0;
    [[nodiscard]] virtual Presets presets(std::stop_token stop) = 0;
    [[nodiscard]] virtual std::vector<Generator> generators(std::stop_token stop) = 0;
    /// The `known` ones, there or not, and the others that were configured for this project.
    [[nodiscard]] virtual std::vector<BuildFolder> folders(const std::vector<std::string>& known,
                                                           std::stop_token stop) = 0;
    [[nodiscard]] virtual Targets targets(const std::string& folder, const std::string& config,
                                          std::stop_token stop) = 0;
    [[nodiscard]] virtual std::vector<CacheEntry> cache(const std::string& folder, std::stop_token stop) = 0;
    /// With how each went the last time it ran.
    [[nodiscard]] virtual std::vector<TestCase> tests(const std::string& folder, const std::string& config,
                                                      std::stop_token stop) = 0;
    /// Cheap enough to be asked again and again.
    [[nodiscard]] virtual Signs signs(const std::string& folder, std::stop_token stop) = 0;

    /// Runs the request's command, one at a time, and gives `read` its output as it comes. `stop` ends it, with all it
    /// started.
    virtual Ended run(const Request& request, const std::function<void(std::string_view)>& read,
                      std::stop_token stop) = 0;
    /// Deletes a build folder of this project, and refuses any other one.
    virtual void removeFolder(const std::string& folder, std::stop_token stop) = 0;
};

} // namespace cmake
