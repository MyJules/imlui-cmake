// The command line of a request: what is run, and what the user would type for the same.
export module cmake.commands;

import std;

import cmake.text;
import cmake.types;

export namespace cmake {

struct Command {
    std::string program; ///< "cmake", "ctest", "cpack", or a program's path
    std::vector<std::string> arguments;
    bool operator==(const Command&) const = default;
};

/// To run in the project's folder.
[[nodiscard]] Command commandOf(const Request& request);

/// As one types it in the project's folder: in cmd, PowerShell and a POSIX shell alike, as far as that goes.
[[nodiscard]] std::string shown(const Command& command);
/// Several, one after the other as long as they work: "cmake --preset a && cmake --build --preset a".
[[nodiscard]] std::string shown(const std::vector<Request>& requests);

/// Arguments as one types them: apart by spaces, with "quotes" around one that has some.
[[nodiscard]] std::vector<std::string> splitArguments(std::string_view text);

} // namespace cmake

module :private;

namespace cmake {

namespace {

using Arguments = std::vector<std::string>;

void add(Arguments& to, std::string name, const std::string& value) {
    if (value.empty()) return;
    to.push_back(std::move(name));
    to.push_back(value);
}

void addJobs(Arguments& to, int jobs) {
    if (jobs > 0) add(to, "--parallel", std::to_string(jobs));
}

Command configure(const Request& r) {
    Arguments out;
    if (!r.preset.empty()) {
        add(out, "--preset", r.preset);
        if (r.sayFolder) add(out, "-B", r.folder);
    } else {
        out = {"-S", ".", "-B", r.folder};
    }
    if (r.fresh) out.emplace_back("--fresh");
    add(out, "-G", r.generator);
    add(out, "-A", r.platform);
    if (!r.buildType.empty()) out.push_back("-DCMAKE_BUILD_TYPE=" + r.buildType);
    for (const std::string& name : r.forget)
        out.push_back("-U" + name);
    for (const std::string& variable : r.define)
        out.push_back("-D" + variable);
    return {"cmake", std::move(out)};
}

Command build(const Request& r, bool clean) {
    Arguments out{"--build"};
    if (r.preset.empty())
        out.push_back(r.folder);
    else
        add(out, "--preset", r.preset);
    add(out, "--config", r.config);
    if (clean) {
        add(out, "--target", "clean");
        return {"cmake", std::move(out)};
    }
    if (!r.targets.empty()) {
        out.emplace_back("--target");
        out.append_range(r.targets);
    }
    addJobs(out, r.jobs);
    if (r.cleanFirst) out.emplace_back("--clean-first");
    if (r.verbose) out.emplace_back("--verbose");
    if (r.keepGoing) {
        if (r.generator.starts_with("Ninja")) out.append_range(Arguments{"--", "-k", "0"});
        if (r.generator.ends_with("Makefiles")) out.append_range(Arguments{"--", "-k"});
    }
    return {"cmake", std::move(out)};
}

Command test(const Request& r) {
    Arguments out;
    if (r.preset.empty())
        add(out, "--test-dir", r.folder);
    else
        add(out, "--preset", r.preset);
    add(out, "-C", r.config);
    if (r.onlyFailed) out.emplace_back("--rerun-failed");
    if (!r.tests.empty()) {
        std::string names;
        for (const std::string& name : r.tests)
            names += (names.empty() ? "" : "|") + regexEscaped(name);
        add(out, "-R", r.tests.size() == 1 ? "^" + names + "$" : "^(" + names + ")$");
    } else {
        add(out, "-R", r.matching);
    }
    add(out, "-E", r.without);
    add(out, "-L", r.label);
    addJobs(out, r.jobs);
    out.emplace_back(r.verbose ? "--verbose" : "--output-on-failure");
    return {"ctest", std::move(out)};
}

Command install(const Request& r) {
    Arguments out{"--install", r.folder};
    add(out, "--config", r.config);
    add(out, "--prefix", r.prefix);
    add(out, "--component", r.component);
    if (r.strip) out.emplace_back("--strip");
    return {"cmake", std::move(out)};
}

Command package(const Request& r) {
    Arguments out;
    if (r.preset.empty())
        out = {"--config", r.folder + "/CPackConfig.cmake", "-B", r.folder + "/package"};
    else
        add(out, "--preset", r.preset);
    add(out, "-C", r.config);
    add(out, "-G", r.generator);
    return {"cpack", std::move(out)};
}

Command workflow(const Request& r) {
    Arguments out{"--workflow", "--preset", r.preset};
    if (r.fresh) out.emplace_back("--fresh");
    return {"cmake", std::move(out)};
}

Command run(const Request& r) {
    std::string program = r.program;
#if defined(_WIN32)
    std::ranges::replace(program, '/', '\\'); // cmd takes what is before a / for the program
#else
    if (!program.contains('/')) program = "./" + program;
#endif
    return {std::move(program), splitArguments(r.arguments)};
}

std::string quoted(const std::string& argument) {
    constexpr std::string_view plain = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-+=:/.\\";
    // PowerShell cuts -DX=1.2 in two at the point.
    const bool isCut = argument.starts_with('-') && argument.contains('.');
    if (!argument.empty() && !isCut && argument.find_first_not_of(plain) == std::string::npos) return argument;
#if defined(_WIN32)
    constexpr char quote = '"';
#else
    const char quote = argument.find_first_of("$`\\\"!") == std::string::npos ? '"' : '\'';
#endif
    std::string out{quote};
    for (const char c : argument) {
        if (c != quote)
            out += c;
        else
            out += quote == '"' ? "\\\"" : "'\\''";
    }
    return out + quote;
}

} // namespace

Command commandOf(const Request& r) {
    switch (r.action) {
        using enum Action;
    case Configure: return configure(r);
    case Build: return build(r, false);
    case Clean: return build(r, true);
    case Test: return test(r);
    case Install: return install(r);
    case Package: return package(r);
    case Workflow: return workflow(r);
    case Run: return run(r);
    }
    std::unreachable();
}

std::string shown(const Command& command) {
    std::string out = quoted(command.program);
    for (const std::string& argument : command.arguments)
        out += " " + quoted(argument);
    return out;
}

std::string shown(const std::vector<Request>& requests) {
    std::string out;
    for (const Request& request : requests)
        out += (out.empty() ? "" : " && ") + shown(commandOf(request));
    return out;
}

std::vector<std::string> splitArguments(std::string_view text) {
    std::vector<std::string> out;
    bool inArgument = false, inQuotes = false;
    for (std::size_t i = 0; i < text.size(); ++i) {
        const char c = text[i];
        if (!inQuotes && (c == ' ' || c == '\t')) {
            inArgument = false;
            continue;
        }
        if (!inArgument) out.emplace_back();
        inArgument = true;
        if (c == '"')
            inQuotes = !inQuotes;
        else if (c == '\\' && i + 1 < text.size() && text[i + 1] == '"')
            out.back() += text[++i];
        else
            out.back() += c;
    }
    return out;
}

} // namespace cmake
