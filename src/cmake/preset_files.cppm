// CMakePresets.json, CMakeUserPresets.json and what they include: the presets as they are written, and with what they
// inherit.
export module cmake.preset_files;

import std;

import cmake.json;
import cmake.macros;
import cmake.text;
import cmake.types;
import wrap.process;

export namespace cmake {

struct WrittenPreset {
    PresetKind kind = PresetKind::Configure;
    json::Value fields; ///< its own alone
    fs::path file;
};

struct PresetFiles {
    std::vector<WrittenPreset> presets; ///< in the order of the files, hidden ones too
    std::vector<fs::path> files;
    std::string problem; ///< the first thing that is wrong, "" for nothing; the presets are what could be read

    /// nullptr for none.
    [[nodiscard]] const WrittenPreset* find(PresetKind kind, std::string_view name) const;
    /// The preset's fields and those it inherits; what goes wrong is added to `trouble`.
    [[nodiscard]] json::Value whole(const WrittenPreset& preset, std::string& trouble) const;
};

[[nodiscard]] PresetFiles readPresetFiles(const fs::path& root, const wrap::Environment& environment);

/// The names in "inherits", which is one or a list.
[[nodiscard]] std::vector<std::string> namesIn(const json::Value& value);

/// The files a project may have.
[[nodiscard]] std::array<fs::path, 2> presetFilesOf(const fs::path& root);

} // namespace cmake

module :private;

namespace cmake {

namespace {

constexpr std::array<std::pair<std::string_view, PresetKind>, 5> lists{{{"configurePresets", PresetKind::Configure},
                                                                        {"buildPresets", PresetKind::Build},
                                                                        {"testPresets", PresetKind::Test},
                                                                        {"packagePresets", PresetKind::Package},
                                                                        {"workflowPresets", PresetKind::Workflow}}};

class Reader {
public:
    Reader(const fs::path& root, const wrap::Environment& environment, PresetFiles& out)
        : m_root{root}, m_environment{environment}, m_out{out} {}

    void read(const fs::path& path) {
        const fs::path file = path.lexically_normal();
        if (std::ranges::contains(m_out.files, file)) return; // one that several include, or itself
        const std::optional<std::string> text = readFile(file);
        if (!text) return fail(file, "it can't be read");
        m_out.files.push_back(file);
        json::Value whole;
        try {
            whole = json::parse(*text);
        } catch (const std::runtime_error& error) {
            return fail(file, error.what());
        }
        for (const json::Value& include : whole["include"].items()) {
            const MacroScope scope{.root = m_root,
                                   .file = file,
                                   .preset = {},
                                   .generator = {},
                                   .environment = {},
                                   .parent = &m_environment};
            const Expanded name = expand(include.text(), scope);
            if (!name.problem.empty()) fail(file, name.problem);
            read(file.parent_path() / pathOf(name.text));
        }
        for (const auto& [name, kind] : lists)
            for (const json::Value& preset : whole[name].items())
                m_out.presets.push_back({kind, preset, file});
    }

private:
    void fail(const fs::path& file, std::string_view why) {
        if (m_out.problem.empty()) m_out.problem = std::format("{}: {}", shownPath(file, m_root), why);
    }

    const fs::path& m_root;
    const wrap::Environment& m_environment;
    PresetFiles& m_out;
};

/// Not passed on to those that inherit.
constexpr std::array<std::string_view, 6> own{"name", "hidden", "inherits", "description", "displayName", "vendor"};
/// Passed on part by part, not as a whole.
constexpr std::array<std::string_view, 5> merged{"cacheVariables", "environment", "output", "filter", "execution"};

/// Adds what `from` has and `to` hasn't.
void addMissing(json::Value& to, const json::Value& from, bool isPreset) {
    for (const auto& [name, value] : from.members()) {
        if (isPreset && std::ranges::contains(own, name)) continue;
        const json::Value* const there = to.find(name);
        if (!there) {
            to.set(name, value);
            continue;
        }
        const bool isMerged = !isPreset || std::ranges::contains(merged, name);
        if (!isMerged || !there->object() || !value.object() || value.find("type")) continue;
        json::Value both = *there;
        addMissing(both, value, false);
        to.set(name, std::move(both));
    }
}

} // namespace

std::vector<std::string> namesIn(const json::Value& value) {
    if (value.string()) return {value.text()};
    std::vector<std::string> out;
    for (const json::Value& name : value.items())
        out.push_back(name.text());
    return out;
}

const WrittenPreset* PresetFiles::find(PresetKind kind, std::string_view name) const {
    const auto found = std::ranges::find_if(
        presets, [&](const WrittenPreset& p) { return p.kind == kind && p.fields["name"].text() == name; });
    return found == presets.end() ? nullptr : &*found;
}

json::Value PresetFiles::whole(const WrittenPreset& preset, std::string& trouble) const {
    std::vector<const WrittenPreset*> open;
    const auto say = [&](std::string text) {
        if (trouble.empty()) trouble = std::move(text);
    };
    const auto resolve = [&](this const auto& self, const WrittenPreset& one) -> json::Value {
        json::Value fields = one.fields;
        open.push_back(&one);
        for (const std::string& name : namesIn(one.fields["inherits"])) {
            const WrittenPreset* const parent = find(one.kind, name);
            if (!parent)
                say(std::format("It inherits {}, which isn't there", name));
            else if (std::ranges::contains(open, parent))
                say(std::format("It inherits itself, by way of {}", name));
            else
                addMissing(fields, self(*parent), true);
        }
        open.pop_back();
        return fields;
    };
    return resolve(preset);
}

std::array<fs::path, 2> presetFilesOf(const fs::path& root) {
    return {root / "CMakePresets.json", root / "CMakeUserPresets.json"};
}

PresetFiles readPresetFiles(const fs::path& root, const wrap::Environment& environment) {
    PresetFiles out;
    Reader reader{root, environment, out};
    for (const fs::path& file : presetFilesOf(root)) {
        std::error_code ec;
        if (fs::exists(file, ec)) reader.read(file);
    }
    return out;
}

} // namespace cmake
