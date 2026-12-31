// What each preset comes to: with all it inherits, and its macros expanded.
export module cmake.presets;

import std;

import cmake.conditions;
import cmake.json;
import cmake.macros;
import cmake.preset_files;
import cmake.text;
import cmake.types;
import wrap.process;

export namespace cmake {

/// All that aren't hidden.
[[nodiscard]] Presets describe(const PresetFiles& files, const fs::path& root, const wrap::Environment& environment);

/// The names in the output of `cmake --list-presets=all`: those that can be used here.
[[nodiscard]] std::map<PresetKind, std::set<std::string>> parsePresetList(std::string_view text);
/// Has the last word about what is available: cmake's.
void setAvailable(Presets& presets, const std::map<PresetKind, std::set<std::string>>& offered);

} // namespace cmake

module :private;

namespace cmake {

namespace {

/// How a field of a preset is called here; others keep their names.
const std::map<std::string, std::string_view, std::less<>> labels{
    {"generator", "Generator"},
    {"architecture", "Architecture"},
    {"toolset", "Toolset"},
    {"toolchainFile", "Toolchain file"},
    {"binaryDir", "Build folder"},
    {"installDir", "Install folder"},
    {"cmakeExecutable", "CMake program"},
    {"configurePreset", "Configure preset"},
    {"configuration", "Configuration"},
    {"configurations", "Configurations"},
    {"targets", "Targets"},
    {"jobs", "Jobs"},
    {"cleanFirst", "Clean first"},
    {"verbose", "Verbose"},
    {"nativeToolOptions", "Tool's options"},
    {"generators", "Generators"},
    {"packageDirectory", "Package folder"},
    {"packageName", "Package name"},
    {"packageVersion", "Package version"},
    {"configFile", "Config file"},
};
/// Said elsewhere, or of no use to who reads it.
constexpr std::array<std::string_view, 11> left{"name",
                                                "hidden",
                                                "inherits",
                                                "description",
                                                "displayName",
                                                "vendor",
                                                "condition",
                                                "cacheVariables",
                                                "environment",
                                                "steps",
                                                "inheritConfigureEnvironment"};

class Describer {
public:
    Describer(const PresetFiles& files, const fs::path& root, const wrap::Environment& environment)
        : m_files{files}, m_root{root}, m_environment{environment} {}

    Preset describe(const WrittenPreset& written) {
        Preset out;
        out.kind = written.kind;
        out.name = written.fields["name"].text();
        std::string trouble;
        const json::Value fields = m_files.whole(written, trouble);
        // Those that are for a configure preset have its environment, unless they say no.
        const WrittenPreset* configure = nullptr;
        json::Value ofConfigure;
        if (written.kind != PresetKind::Configure && written.kind != PresetKind::Workflow) {
            out.configurePreset = fields["configurePreset"].text();
            configure = m_files.find(PresetKind::Configure, out.configurePreset);
            if (configure) ofConfigure = m_files.whole(*configure, trouble);
        }
        m_scope = scopeOf(written, fields, written.kind == PresetKind::Configure ? fields : ofConfigure);
        if (configure && !isFalse(fields["inheritConfigureEnvironment"])) {
            const MacroScope of = scopeOf(*configure, ofConfigure, ofConfigure);
            for (const auto& [name, value] : of.environment)
                m_scope.environment.try_emplace(name,
                                                value ? std::optional{cmake::expand(*value, of).text} : std::nullopt);
        }
        m_problem.clear();

        out.displayName = expanded(written.fields["displayName"].text());
        out.description = expanded(written.fields["description"].text());
        out.file = shownPath(written.file, m_root);
        out.inherits = namesIn(written.fields["inherits"]);
        out.config = configOf(fields);
        if (written.kind == PresetKind::Configure) {
            out.generator = m_scope.generator;
            if (const std::string folder = expanded(fields["binaryDir"].text()); !folder.empty())
                out.folder = shownPath(pathOf(folder), m_root);
        } else if (configure) {
            const Preset of = describeOnce(*configure);
            out.folder = of.folder;
            out.generator = of.generator;
        }

        out.outside = outsideOf(written.kind, fields, ofConfigure, out.folder);
        addFields(out, fields);
        addVariables(out, fields["cacheVariables"]);
        addSteps(out, fields);
        for (const auto& [name, value] : m_scope.environment)
            out.fields.push_back({"Environment", name, value ? expanded(*value) : "(taken away)"});

        const auto expandText = [this](std::string_view text) { return expanded(text); };
        if (!trouble.empty())
            out.why = trouble;
        else if (!holds(fields["condition"], expandText))
            out.why = "Its condition isn't met on this computer";
        else if (!m_problem.empty())
            out.why = m_problem;
        else if (out.why.empty() && written.kind != PresetKind::Configure && written.kind != PresetKind::Workflow)
            out.why = whyNoConfigure(configure, out.configurePreset);
        out.available = out.why.empty();
        return out;
    }

private:
    static bool isFalse(const json::Value& value) { return value.boolean() && !value.isTrue(); }

    /// Another preset, without losing the place in this one.
    Preset describeOnce(const WrittenPreset& written) {
        MacroScope scope = std::exchange(m_scope, {});
        std::string problem = std::exchange(m_problem, {});
        Preset out = describe(written);
        m_scope = std::move(scope);
        m_problem = std::move(problem);
        return out;
    }

    std::string whyNoConfigure(const WrittenPreset* configure, const std::string& name) {
        if (!configure) return name.empty() ? "It names no configure preset" : "There is no configure preset " + name;
        return describeOnce(*configure).available ? ""
                                                  : std::format("Its configure preset {} can't be used here", name);
    }

    MacroScope scopeOf(const WrittenPreset& written, const json::Value& fields, const json::Value& ofConfigure) const {
        MacroScope scope;
        scope.root = m_root;
        scope.file = written.file;
        scope.preset = written.fields["name"].text();
        scope.generator = ofConfigure["generator"].text();
        scope.parent = &m_environment;
        for (const auto& [name, value] : fields["environment"].members())
            scope.environment.insert_or_assign(name, value.string() ? std::optional{value.text()} : std::nullopt);
        return scope;
    }

    std::string expanded(std::string_view text) {
        Expanded out = cmake::expand(text, m_scope);
        if (m_problem.empty()) m_problem = std::move(out.problem);
        return std::move(out.text);
    }

    std::string configOf(const json::Value& fields) {
        const json::Array& several = fields["configurations"].items();
        return expanded(several.empty() ? fields["configuration"].text() : several.front().text());
    }

    /// A folder outside of the build folder `folder` that a preset writes to.
    std::string outsideOf(PresetKind kind, const json::Value& fields, const json::Value& ofConfigure,
                          const std::string& folder) {
        const fs::path build = m_root / pathOf(folder);
        if (kind == PresetKind::Package) {
            const std::string packages = expanded(fields["packageDirectory"].text());
            if (packages.empty()) return {};
            const fs::path path = build / pathOf(packages);
            return isInside(path, build) ? "" : shownPath(path, m_root);
        }
        if (kind == PresetKind::Build) {
            const bool installs = std::ranges::any_of(namesIn(fields["targets"]), [](const std::string& target) {
                return target == "install" || target.starts_with("install/") || target == "INSTALL";
            });
            if (!installs) return {};
            const std::string to = expanded(ofConfigure["installDir"].text());
            return to.empty() ? "the install folder" : shownPath(pathOf(to), m_root);
        }
        if (kind == PresetKind::Workflow)
            for (const auto& [type, name] : stepsOf(fields))
                if (const WrittenPreset* const step = type ? m_files.find(*type, name) : nullptr;
                    step && step->kind != PresetKind::Workflow)
                    if (std::string outside = describeOnce(*step).outside; !outside.empty()) return outside;
        return {};
    }

    std::string valueOf(const json::Value& value) {
        if (value.string()) return expanded(value.text());
        if (value.boolean()) return value.isTrue() ? "yes" : "no";
        if (value.array()) {
            std::vector<std::string> items;
            for (const json::Value& item : value.items())
                items.push_back(item.string() ? expanded(item.text()) : json::write(item));
            return join(items, ", ");
        }
        return json::write(value);
    }

    /// What isn't said elsewhere: "Jobs", "filter.include.name".
    void addFields(Preset& out, const json::Value& fields) {
        const auto add = [&](this const auto& self, const std::string& before, const json::Value& of) -> void {
            for (const auto& [name, value] : of.members()) {
                if ((before.empty() && std::ranges::contains(left, name)) || value.isNull()) continue;
                const auto label = labels.find(name);
                const std::string shown =
                    before.empty() && label != labels.end() ? std::string{label->second} : before + name;
                if (value.object() && value.find("value")) // { "value": "x64", "strategy": "external" }
                    out.fields.push_back({"", shown, valueOf(value["value"])});
                else if (value.object())
                    self(before + name + ".", value);
                else if (name == "binaryDir")
                    out.fields.push_back({"", shown, out.folder});
                else
                    out.fields.push_back({"", shown, valueOf(value)});
            }
        };
        add("", fields);
        const auto rank = [](const Field& field) {
            return field.name == "Build folder" ? 0 : field.name == "Generator" ? 1 : 2;
        };
        std::ranges::stable_sort(out.fields, {}, rank);
        if (out.kind != PresetKind::Configure && out.kind != PresetKind::Workflow && !out.folder.empty())
            out.fields.insert(out.fields.begin(), {"", "Build folder", out.folder});
    }

    void addVariables(Preset& out, const json::Value& variables) {
        for (const auto& [name, value] : variables.members()) {
            if (value.isNull()) continue; // one that a preset it inherits sets, and this one doesn't
            out.sets.push_back(name);
            std::string shown;
            if (value.boolean())
                shown = value.isTrue() ? "TRUE" : "FALSE";
            else if (const json::Value& of = value["value"]; value.object())
                shown = of.boolean() ? of.isTrue() ? "TRUE" : "FALSE" : valueOf(of);
            else
                shown = valueOf(value);
            out.fields.push_back({"Cache variables", name, std::move(shown)});
        }
    }

    static std::vector<std::pair<std::optional<PresetKind>, std::string>> stepsOf(const json::Value& fields) {
        const std::map<std::string, PresetKind, std::less<>> kinds{{"configure", PresetKind::Configure},
                                                                   {"build", PresetKind::Build},
                                                                   {"test", PresetKind::Test},
                                                                   {"package", PresetKind::Package}};
        std::vector<std::pair<std::optional<PresetKind>, std::string>> out;
        for (const json::Value& step : fields["steps"].items()) {
            const auto kind = kinds.find(step["type"].text());
            out.emplace_back(kind == kinds.end() ? std::nullopt : std::optional{kind->second}, step["name"].text());
        }
        return out;
    }

    void addSteps(Preset& out, const json::Value& fields) {
        for (const json::Value& step : fields["steps"].items())
            out.fields.push_back({"Steps", step["type"].text(), step["name"].text()});
        if (out.kind != PresetKind::Workflow) return;
        for (const auto& [kind, name] : stepsOf(fields)) {
            const WrittenPreset* const step = kind ? m_files.find(*kind, name) : nullptr;
            if (!step) {
                if (out.why.empty()) out.why = std::format("Its step {} isn't there", name);
                continue;
            }
            const Preset of = describeOnce(*step);
            if (of.kind == PresetKind::Configure) {
                out.configurePreset = name;
                out.folder = of.folder;
                out.generator = of.generator;
            }
            if (!of.available && out.why.empty()) out.why = std::format("Its step {} can't be used here", name);
        }
    }

    const PresetFiles& m_files;
    const fs::path& m_root;
    const wrap::Environment& m_environment;
    MacroScope m_scope; ///< of the preset that is described now
    std::string m_problem;
};

} // namespace

Presets describe(const PresetFiles& files, const fs::path& root, const wrap::Environment& environment) {
    Presets out;
    out.problem = files.problem;
    for (const fs::path& file : files.files)
        out.files.push_back(shownPath(file, root));
    Describer describer{files, root, environment};
    for (const WrittenPreset& preset : files.presets)
        if (!preset.fields["hidden"].isTrue()) out.list.push_back(describer.describe(preset));
    return out;
}

std::map<PresetKind, std::set<std::string>> parsePresetList(std::string_view text) {
    constexpr std::array<std::pair<std::string_view, PresetKind>, 5> headings{
        {{"Available configure presets:", PresetKind::Configure},
         {"Available build presets:", PresetKind::Build},
         {"Available test presets:", PresetKind::Test},
         {"Available package presets:", PresetKind::Package},
         {"Available workflow presets:", PresetKind::Workflow}}};
    std::map<PresetKind, std::set<std::string>> out;
    std::optional<PresetKind> kind;
    for (const std::string_view line : lines(text)) {
        const auto heading = std::ranges::find(headings, line, &std::pair<std::string_view, PresetKind>::first);
        if (heading != headings.end()) kind = heading->second;
        const std::size_t open = line.find('"'), close = line.find('"', open + 1);
        if (kind && line.starts_with("  \"") && close != std::string_view::npos)
            out[*kind].emplace(line.substr(open + 1, close - open - 1));
    }
    return out;
}

void setAvailable(Presets& presets, const std::map<PresetKind, std::set<std::string>>& offered) {
    for (Preset& preset : presets.list) {
        const auto kind = offered.find(preset.kind);
        preset.available = kind != offered.end() && kind->second.contains(preset.name);
        if (preset.available)
            preset.why.clear();
        else if (preset.why.empty())
            preset.why = "cmake doesn't offer it here";
    }
}

} // namespace cmake
