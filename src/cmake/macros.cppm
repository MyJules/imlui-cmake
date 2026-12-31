// The macros of preset files: ${sourceDir}, ${presetName}, $env{NAME}, $penv{NAME} and the others.
export module cmake.macros;

import std;

import cmake.text;
import wrap.process;

export namespace cmake {

/// "Windows", "Linux", "Darwin": ${hostSystemName}.
[[nodiscard]] std::string_view hostSystem();

/// What the macros of one preset stand for.
struct MacroScope {
    fs::path root;      ///< the project's folder
    fs::path file;      ///< the preset file the preset is in
    std::string preset; ///< its name
    std::string generator;
    /// The preset's own variables, with their macros; std::nullopt for one it takes away.
    std::map<std::string, std::optional<std::string>, std::less<>> environment;
    const wrap::Environment* parent = nullptr; ///< the app's own
};

struct Expanded {
    std::string text;
    std::string problem; ///< "" for none; a macro that can't be expanded stays in the text
};

[[nodiscard]] Expanded expand(std::string_view text, const MacroScope& scope);

/// A variable of the app's own environment.
[[nodiscard]] std::optional<std::string> variable(const wrap::Environment& environment, std::string_view name);

} // namespace cmake

module :private;

namespace cmake {

namespace {

class Expander {
public:
    explicit Expander(const MacroScope& scope) : m_scope{scope} {}

    std::string expand(std::string_view text) {
        std::string out;
        while (true) {
            const std::size_t dollar = text.find('$');
            out += text.substr(0, dollar);
            if (dollar == std::string_view::npos) return out;
            text.remove_prefix(dollar);
            const std::size_t open = text.find('{'), close = text.find('}');
            const std::string_view kind = open == std::string_view::npos ? "" : text.substr(1, open - 1);
            const bool isMacro = close != std::string_view::npos && open < close &&
                                 (kind.empty() || kind == "env" || kind == "penv" || kind == "vendor");
            if (!isMacro) {
                out += '$';
                text.remove_prefix(1);
                continue;
            }
            const std::string_view name = text.substr(open + 1, close - open - 1);
            if (const std::optional<std::string> value = valueOf(kind, name)) {
                out += *value;
            } else {
                out += text.substr(0, close + 1);
                if (problem.empty()) problem = std::format("{} can't be expanded", text.substr(0, close + 1));
            }
            text.remove_prefix(close + 1);
        }
    }

    std::string problem;

private:
    std::optional<std::string> valueOf(std::string_view kind, std::string_view name) {
        if (kind == "vendor") return std::nullopt;
        if (kind == "penv") return ofParent(name);
        if (kind == "env") return ofPreset(name);
        if (name == "sourceDir") return textOf(m_scope.root);
        if (name == "sourceParentDir") return textOf(m_scope.root.parent_path());
        if (name == "sourceDirName") return textOf(m_scope.root.filename());
        if (name == "presetName") return m_scope.preset;
        if (name == "generator") return m_scope.generator;
        if (name == "hostSystemName") return std::string{hostSystem()};
        if (name == "fileDir") return textOf(m_scope.file.parent_path());
        if (name == "dollar") return "$";
#if defined(_WIN32)
        if (name == "pathListSep") return ";";
#else
        if (name == "pathListSep") return ":";
#endif
        return std::nullopt;
    }

    std::string ofParent(std::string_view name) const {
        return m_scope.parent ? variable(*m_scope.parent, name).value_or("") : "";
    }

    std::optional<std::string> ofPreset(std::string_view name) {
        const auto own = m_scope.environment.find(name);
        if (own == m_scope.environment.end() || !own->second) return ofParent(name);
        if (std::ranges::contains(m_open, name)) return std::nullopt; // of itself, by way of another one
        m_open.emplace_back(name);
        std::string value = expand(*own->second);
        m_open.pop_back();
        return value;
    }

    const MacroScope& m_scope;
    std::vector<std::string> m_open; ///< the variables that are being expanded
};

} // namespace

std::string_view hostSystem() {
#if defined(_WIN32)
    return "Windows";
#elif defined(__APPLE__)
    return "Darwin";
#else
    return "Linux";
#endif
}

Expanded expand(std::string_view text, const MacroScope& scope) {
    Expander expander{scope};
    std::string out = expander.expand(text);
    return {std::move(out), std::move(expander.problem)};
}

std::optional<std::string> variable(const wrap::Environment& environment, std::string_view name) {
    for (const auto& [key, value] : environment) {
#if defined(_WIN32)
        if (lower(key) == lower(name)) return value;
#else
        if (key == name) return value;
#endif
    }
    return std::nullopt;
}

} // namespace cmake
