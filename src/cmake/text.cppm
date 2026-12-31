// Small things about text and paths.
export module cmake.text;

import std;

export namespace cmake {

namespace fs = std::filesystem;

[[nodiscard]] std::string_view trim(std::string_view text);
/// The lines of `text`, without their ends; a last one that is empty isn't one.
[[nodiscard]] std::vector<std::string_view> lines(std::string_view text);
[[nodiscard]] std::string join(const std::vector<std::string>& parts, std::string_view between);
/// ASCII letters alone.
[[nodiscard]] std::string lower(std::string_view text);
/// Whether CMake takes `text` for true: ON, YES, TRUE, Y, 1.
[[nodiscard]] bool isTrueWord(std::string_view text);

[[nodiscard]] fs::path pathOf(std::string_view utf8);
/// With / between the folders, in UTF-8.
[[nodiscard]] std::string textOf(const fs::path& path);
/// `path` as it is shown and given to CMake: from `root` on when it is in there, "." for `root` itself.
[[nodiscard]] std::string shownPath(const fs::path& path, const fs::path& root);
/// Whether `path` is `folder` or in it. By their names alone, both absolute.
[[nodiscard]] bool isInside(const fs::path& path, const fs::path& folder);

/// All of a file, std::nullopt when it can't be read.
[[nodiscard]] std::optional<std::string> readFile(const fs::path& path);
/// Another text once the file has changed; "" for none.
[[nodiscard]] std::string stampOf(const fs::path& path);

/// A regular expression, as CMake has them, for exactly `text`.
[[nodiscard]] std::string regexEscaped(std::string_view text);

} // namespace cmake

module :private;

namespace cmake {

std::string_view trim(std::string_view text) {
    constexpr std::string_view blank = " \t\r\n";
    const std::size_t first = text.find_first_not_of(blank);
    if (first == std::string_view::npos) return {};
    return text.substr(first, text.find_last_not_of(blank) - first + 1);
}

std::vector<std::string_view> lines(std::string_view text) {
    std::vector<std::string_view> out;
    while (!text.empty()) {
        const std::size_t end = text.find('\n');
        std::string_view line = text.substr(0, end);
        if (line.ends_with('\r')) line.remove_suffix(1);
        out.push_back(line);
        text = end == std::string_view::npos ? std::string_view{} : text.substr(end + 1);
    }
    return out;
}

std::string join(const std::vector<std::string>& parts, std::string_view between) {
    std::string out;
    for (const std::string& part : parts) {
        if (&part != &parts.front()) out += between;
        out += part;
    }
    return out;
}

std::string lower(std::string_view text) {
    std::string out{text};
    for (char& c : out)
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    return out;
}

bool isTrueWord(std::string_view text) {
    const std::string word = lower(text);
    return word == "1" || word == "on" || word == "yes" || word == "true" || word == "y";
}

fs::path pathOf(std::string_view utf8) { return fs::path{std::u8string{utf8.begin(), utf8.end()}}; }

std::string textOf(const fs::path& path) {
    const std::u8string text = path.generic_u8string();
    return {text.begin(), text.end()};
}

bool isInside(const fs::path& path, const fs::path& folder) {
    const auto same = [](const fs::path& a, const fs::path& b) {
#if defined(_WIN32)
        return lower(textOf(a)) == lower(textOf(b));
#else
        return a == b;
#endif
    };
    const fs::path in = path.lexically_normal(), of = folder.lexically_normal();
    auto at = in.begin();
    for (const fs::path& part : of) {
        if (part.empty()) continue; // after a / at the end
        if (at == in.end() || !same(*at, part)) return false;
        ++at;
    }
    return true;
}

std::string shownPath(const fs::path& path, const fs::path& root) {
    const fs::path whole = (path.is_absolute() ? path : root / path).lexically_normal();
    if (!isInside(whole, root)) return textOf(whole);
    fs::path out;
    auto at = whole.begin();
    for (const fs::path& part : root.lexically_normal())
        if (!part.empty()) ++at;
    for (; at != whole.end(); ++at)
        if (!at->empty()) out /= *at;
    return out.empty() ? "." : textOf(out);
}

std::optional<std::string> readFile(const fs::path& path) {
    std::ifstream file{path, std::ios::binary};
    if (!file) return std::nullopt;
    std::string text{std::istreambuf_iterator<char>{file}, {}};
    if (file.bad()) return std::nullopt;
    return text;
}

std::string stampOf(const fs::path& path) {
    std::error_code ec;
    const auto time = fs::last_write_time(path, ec);
    if (ec) return {};
    const auto size = fs::file_size(path, ec);
    return std::format("{}/{}", time.time_since_epoch().count(), ec ? 0 : size);
}

std::string regexEscaped(std::string_view text) {
    std::string out;
    for (const char c : text) {
        if (std::string_view{"\\^$.[]|()*+?"}.contains(c)) out += '\\';
        out += c;
    }
    return out;
}

} // namespace cmake
