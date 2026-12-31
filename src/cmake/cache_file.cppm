// CMakeCache.txt.
export module cmake.cache_file;

import std;

import cmake.text;
import cmake.types;

export namespace cmake {

/// In the order of the file, without cmake's own (INTERNAL) ones: what those say of a variable is in its entry.
[[nodiscard]] std::vector<CacheEntry> parseCache(std::string_view text);
/// All of them, INTERNAL ones too: name and value.
[[nodiscard]] std::map<std::string, std::string, std::less<>> parseCacheValues(std::string_view text);

} // namespace cmake

module :private;

namespace cmake {

namespace {

/// NAME:TYPE=VALUE. A name with a : or a // in it is in quotes, a value with a space at an end in 'these'.
std::optional<CacheEntry> parseEntry(std::string_view line) {
    CacheEntry entry;
    std::string_view rest;
    if (line.starts_with('"')) {
        const std::size_t end = line.find('"', 1);
        if (end == std::string_view::npos) return std::nullopt;
        entry.name = line.substr(1, end - 1);
        rest = line.substr(end + 1);
    } else {
        const std::size_t end = line.find(':');
        if (end == std::string_view::npos) return std::nullopt;
        entry.name = line.substr(0, end);
        rest = line.substr(end);
    }
    const std::size_t equals = rest.find('=');
    if (!rest.starts_with(':') || equals == std::string_view::npos) return std::nullopt;
    entry.type = rest.substr(1, equals - 1);
    std::string_view value = rest.substr(equals + 1);
    if (value.size() >= 2 && value.starts_with('\'') && value.ends_with('\''))
        value = value.substr(1, value.size() - 2);
    entry.value = value;
    return entry;
}

std::vector<CacheEntry> parseAll(std::string_view text) {
    std::vector<CacheEntry> out;
    std::string help;
    for (const std::string_view line : lines(text)) {
        if (line.starts_with("//")) {
            help += line.substr(2); // one text, cut into lines
        } else if (line.empty() || line.starts_with('#')) {
            help.clear();
        } else if (std::optional<CacheEntry> entry = parseEntry(line)) {
            for (std::size_t at = 0; (at = help.find("\\n", at)) != std::string::npos;)
                help.replace(at, 2, "\n");
            entry->help = std::exchange(help, {});
            out.push_back(std::move(*entry));
        }
    }
    return out;
}

} // namespace

std::vector<CacheEntry> parseCache(std::string_view text) {
    constexpr std::string_view advanced = "-ADVANCED", choices = "-STRINGS";
    std::vector<CacheEntry> all = parseAll(text), out;
    std::map<std::string, std::string, std::less<>> internal;
    for (CacheEntry& entry : all) {
        if (entry.type == "INTERNAL")
            internal.insert_or_assign(entry.name, entry.value);
        else
            out.push_back(std::move(entry));
    }
    for (CacheEntry& entry : out) {
        if (const auto found = internal.find(entry.name + std::string{advanced}); found != internal.end())
            entry.advanced = isTrueWord(found->second);
        if (const auto found = internal.find(entry.name + std::string{choices}); found != internal.end())
            for (const auto part : std::views::split(found->second, ';'))
                entry.choices.emplace_back(std::string_view{part});
    }
    return out;
}

std::map<std::string, std::string, std::less<>> parseCacheValues(std::string_view text) {
    std::map<std::string, std::string, std::less<>> out;
    for (CacheEntry& entry : parseAll(text))
        out.insert_or_assign(std::move(entry.name), std::move(entry.value));
    return out;
}

} // namespace cmake
