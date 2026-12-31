// CMake's file API: the app leaves a query in the build folder, and a configure answers it with the targets.
export module cmake.file_api;

import std;

import cmake.json;
import cmake.text;
import cmake.types;

export namespace cmake {

/// Leaves the query in the build folder `build`, which is made for it. Throws std::runtime_error when it can't.
void writeQuery(const fs::path& build);

/// The answer of the last configure, for the configuration `config`: the first one when it is "" or not there.
/// `known` is false when there is no answer.
[[nodiscard]] Targets readTargets(const fs::path& root, const fs::path& build, std::string_view config,
                                  const std::stop_token& stop);

/// Another text once there is a new answer.
[[nodiscard]] std::string answerStamp(const fs::path& build);

} // namespace cmake

module :private;

namespace cmake {

namespace {

const fs::path api = fs::path{".cmake"} / "api" / "v1";
constexpr std::string_view query = R"({"requests": [{"kind": "codemodel", "version": 2}]})"
                                   "\n";

/// The newest index-*.json: the names are in the order of their times.
fs::path indexOf(const fs::path& build) {
    fs::path newest;
    std::error_code ec;
    for (const fs::directory_entry& entry : fs::directory_iterator{build / api / "reply", ec}) {
        const std::string name = textOf(entry.path().filename());
        if (name.starts_with("index-") && name.ends_with(".json") && name > textOf(newest.filename()))
            newest = entry.path();
    }
    return newest;
}

json::Value readJson(const fs::path& path) {
    const std::optional<std::string> text = readFile(path);
    if (!text) return {};
    try {
        return json::parse(*text);
    } catch (const std::runtime_error&) {
        return {}; // cmake is writing it, or was stopped as it did
    }
}

std::string typeName(std::string_view type) {
    std::string out = lower(type); // "STATIC_LIBRARY"
    std::ranges::replace(out, '_', ' ');
    return out;
}

/// "src/CMakeLists.txt:12".
std::string placeOf(const json::Value& target) {
    const json::Value& graph = target["backtraceGraph"];
    const json::Array& nodes = graph["nodes"].items();
    const int at = target["backtrace"].integer(-1);
    if (at < 0 || std::cmp_greater_equal(at, nodes.size())) return {};
    const json::Value& node = nodes[static_cast<std::size_t>(at)];
    const json::Array& files = graph["files"].items();
    const int file = node["file"].integer(-1);
    if (file < 0 || std::cmp_greater_equal(file, files.size())) return {};
    const std::string& name = files[static_cast<std::size_t>(file)].text();
    return node["line"].number() ? std::format("{}:{}", name, node["line"].integer()) : name;
}

Target targetOf(const json::Value& json, const std::map<std::string, std::string, std::less<>>& names,
                const fs::path& root, const fs::path& build) {
    Target out;
    out.name = json["name"].text();
    out.type = typeName(json["type"].text());
    out.runs = out.type == "executable";
    const std::string& onDisk = json["nameOnDisk"].text();
    for (const json::Value& artifact : json["artifacts"].items()) {
        const fs::path path = pathOf(artifact["path"].text());
        if (textOf(path.filename()) != onDisk) continue; // a .pdb, an import library
        out.file = shownPath(build / path, root);
        break;
    }
    out.folder = json["paths"]["source"].text();
    out.place = placeOf(json);
    out.sources = static_cast<int>(json["sources"].items().size());
    for (const json::Value& needed : json["dependencies"].items())
        if (const auto name = names.find(needed["id"].text()); name != names.end()) out.needs.push_back(name->second);
    std::ranges::sort(out.needs);
    return out;
}

} // namespace

void writeQuery(const fs::path& build) {
    const fs::path folder = build / api / "query" / "client-imlui-cmake", file = folder / "query.json";
    if (readFile(file) == query) return;
    std::error_code ec;
    fs::create_directories(folder, ec);
    std::ofstream out{file, std::ios::binary};
    out << query;
    out.close();
    if (!out) throw std::runtime_error{std::format("Can't write to the build folder {}", textOf(build))};
}

Targets readTargets(const fs::path& root, const fs::path& build, std::string_view config, const std::stop_token& stop) {
    Targets out;
    const fs::path index = indexOf(build), reply = index.parent_path();
    if (index.empty()) return out;
    const json::Value whole = readJson(index);
    std::string model;
    for (const json::Value& object : whole["objects"].items())
        if (object["kind"].text() == "codemodel") model = object["jsonFile"].text();
    if (model.empty()) return out;
    const json::Value codemodel = readJson(reply / pathOf(model));
    const json::Array& configurations = codemodel["configurations"].items();
    if (configurations.empty()) return out;
    const auto wanted =
        std::ranges::find_if(configurations, [&](const json::Value& one) { return one["name"].text() == config; });
    const json::Value& configuration = wanted == configurations.end() ? configurations.front() : *wanted;

    std::map<std::string, std::string, std::less<>> names; // by id, without those that every project gets
    for (const json::Value& target : configuration["targets"].items())
        names.emplace(target["id"].text(), target["name"].text());
    for (const json::Value& target : configuration["targets"].items()) {
        if (stop.stop_requested()) return out;
        const json::Value details = readJson(reply / pathOf(target["jsonFile"].text()));
        if (details.isNull()) return out; // another configure has replaced it
        if (details["isGeneratorProvided"].isTrue()) continue;
        out.list.push_back(targetOf(details, names, root, build));
    }
    std::ranges::sort(out.list, {}, &Target::name);

    std::set<std::string> components;
    for (const json::Value& directory : configuration["directories"].items())
        if (const std::string& file = directory["jsonFile"].text(); !file.empty())
            for (const json::Value details = readJson(reply / pathOf(file));
                 const json::Value& installer : details["installers"].items())
                if (const std::string& name = installer["component"].text(); !name.empty()) components.insert(name);
    out.components.assign(components.begin(), components.end());
    out.known = true;
    return out;
}

std::string answerStamp(const fs::path& build) { return textOf(indexOf(build).filename()); }

} // namespace cmake
