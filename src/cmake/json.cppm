// JSON as CMake writes and reads it: preset files, the file API's replies, `ctest --show-only=json-v1`.
export module cmake.json;

import std;

export namespace cmake::json {

class Value;
using Array = std::vector<Value>;
using Member = std::pair<std::string, Value>;
/// In the order of the file. Of a name that is there twice find() gives the last one.
using Object = std::vector<Member>;

class Value {
public:
    Value() = default;
    Value(bool value) : m_data{value} {}
    Value(double value) : m_data{value} {}
    Value(std::string value) : m_data{std::move(value)} {}
    Value(const char* value) : m_data{std::string{value}} {}
    Value(Array value) : m_data{std::move(value)} {}
    Value(Object value) : m_data{std::move(value)} {}

    [[nodiscard]] bool isNull() const { return std::holds_alternative<std::monostate>(m_data); }
    [[nodiscard]] const bool* boolean() const { return std::get_if<bool>(&m_data); }
    [[nodiscard]] const double* number() const { return std::get_if<double>(&m_data); }
    [[nodiscard]] const std::string* string() const { return std::get_if<std::string>(&m_data); }
    [[nodiscard]] const Array* array() const { return std::get_if<Array>(&m_data); }
    [[nodiscard]] const Object* object() const { return std::get_if<Object>(&m_data); }
    [[nodiscard]] Object* object() { return std::get_if<Object>(&m_data); }

    /// The member `name`, nullptr when there is none or this is no object.
    [[nodiscard]] const Value* find(std::string_view name) const;
    /// The same, or null: `value["a"]["b"]` is safe on anything.
    const Value& operator[](std::string_view name) const;
    /// The items, none when this is no array.
    [[nodiscard]] const Array& items() const;
    [[nodiscard]] const Object& members() const;
    /// The string, "" when this is none.
    [[nodiscard]] const std::string& text() const;
    [[nodiscard]] bool isTrue() const { return boolean() && *boolean(); }
    /// The number as an integer, or `otherwise`.
    [[nodiscard]] int integer(int otherwise = 0) const;

    /// Puts `value` in the place of the member `name`, or adds it. Makes an object of what is none.
    void set(std::string_view name, Value value);

private:
    std::variant<std::monostate, bool, double, std::string, Array, Object> m_data;
};

/// Throws std::runtime_error with the line of what is wrong. Comments are allowed, as in CMake's preset files.
[[nodiscard]] Value parse(std::string_view text);

/// As one line: a number without a fraction as an integer.
[[nodiscard]] std::string write(const Value& value);

} // namespace cmake::json

module :private;

namespace cmake::json {

namespace {

constexpr int deepest = 200;

class Parser {
public:
    explicit Parser(std::string_view text) : m_text{text} {
        if (m_text.starts_with("\xEF\xBB\xBF")) m_at = 3;
    }

    Value whole() {
        Value value = parseValue(0);
        skip();
        if (m_at < m_text.size()) fail("something after the end");
        return value;
    }

private:
    [[noreturn]] void fail(std::string_view what) const {
        const auto line = 1 + std::ranges::count(m_text.substr(0, m_at), '\n');
        throw std::runtime_error{std::format("line {}: {}", line, what)};
    }

    void skip() {
        while (m_at < m_text.size()) {
            const char c = m_text[m_at];
            if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
                ++m_at;
            } else if (m_text.substr(m_at, 2) == "//") {
                m_at = std::min(m_text.find('\n', m_at), m_text.size());
            } else if (m_text.substr(m_at, 2) == "/*") {
                const std::size_t end = m_text.find("*/", m_at + 2);
                if (end == std::string_view::npos) fail("a comment without its end");
                m_at = end + 2;
            } else {
                return;
            }
        }
    }

    bool take(char c) {
        skip();
        if (m_at >= m_text.size() || m_text[m_at] != c) return false;
        ++m_at;
        return true;
    }

    bool takeWord(std::string_view word) {
        if (!m_text.substr(m_at).starts_with(word)) return false;
        m_at += word.size();
        return true;
    }

    Value parseValue(int depth) {
        if (depth > deepest) fail("too many levels");
        skip();
        if (m_at >= m_text.size()) fail("the end comes too early");
        const char c = m_text[m_at];
        if (c == '{') return parseObject(depth);
        if (c == '[') return parseArray(depth);
        if (c == '"') return Value{parseString()};
        if (takeWord("true")) return Value{true};
        if (takeWord("false")) return Value{false};
        if (takeWord("null")) return Value{};
        double number = 0;
        const char* const end = m_text.data() + m_text.size();
        const auto [after, error] = std::from_chars(m_text.data() + m_at, end, number);
        if (error != std::errc{}) fail("a value was expected");
        m_at = static_cast<std::size_t>(after - m_text.data());
        return Value{number};
    }

    Value parseObject(int depth) {
        ++m_at;
        Object members;
        if (take('}')) return Value{std::move(members)};
        do {
            skip();
            if (m_at >= m_text.size() || m_text[m_at] != '"') fail("a name in quotes was expected");
            std::string name = parseString();
            if (!take(':')) fail("a : was expected");
            members.emplace_back(std::move(name), parseValue(depth + 1));
        } while (take(','));
        if (!take('}')) fail("a , or a } was expected");
        return Value{std::move(members)};
    }

    Value parseArray(int depth) {
        ++m_at;
        Array items;
        if (take(']')) return Value{std::move(items)};
        do
            items.push_back(parseValue(depth + 1));
        while (take(','));
        if (!take(']')) fail("a , or a ] was expected");
        return Value{std::move(items)};
    }

    unsigned parseHex() {
        unsigned code = 0;
        const std::string_view digits = m_text.substr(m_at, 4);
        const auto [after, error] = std::from_chars(digits.data(), digits.data() + digits.size(), code, 16);
        if (error != std::errc{} || digits.size() < 4 || after != digits.data() + 4) fail("a bad \\u");
        m_at += 4;
        return code;
    }

    static void append(std::string& out, unsigned code) {
        const auto byte = [&](unsigned bits) { out += static_cast<char>(bits); };
        if (code < 0x80) {
            byte(code);
        } else if (code < 0x800) {
            byte(0xC0 | code >> 6);
            byte(0x80 | (code & 0x3F));
        } else if (code < 0x10000) {
            byte(0xE0 | code >> 12);
            byte(0x80 | (code >> 6 & 0x3F));
            byte(0x80 | (code & 0x3F));
        } else {
            byte(0xF0 | code >> 18);
            byte(0x80 | (code >> 12 & 0x3F));
            byte(0x80 | (code >> 6 & 0x3F));
            byte(0x80 | (code & 0x3F));
        }
    }

    void parseEscape(std::string& out) {
        constexpr std::string_view letters = "\"\\/bfnrt", meanings = "\"\\/\b\f\n\r\t";
        const char c = m_at < m_text.size() ? m_text[m_at++] : '\0';
        if (const std::size_t i = letters.find(c); i != std::string_view::npos) {
            out += meanings[i];
            return;
        }
        if (c != 'u') fail("a bad escape");
        unsigned code = parseHex();
        if (code >= 0xD800 && code < 0xDC00 && takeWord("\\u")) {
            const unsigned low = parseHex();
            code = low >= 0xDC00 && low < 0xE000 ? 0x10000 + ((code - 0xD800) << 10) + (low - 0xDC00) : 0xFFFD;
        } else if (code >= 0xD800 && code < 0xE000) {
            code = 0xFFFD;
        }
        append(out, code);
    }

    std::string parseString() {
        ++m_at;
        std::string out;
        while (true) {
            const std::size_t end = m_text.find_first_of("\"\\", m_at);
            if (end == std::string_view::npos) fail("a text without its end");
            out += m_text.substr(m_at, end - m_at);
            m_at = end + 1;
            if (m_text[end] == '"') return out;
            parseEscape(out);
        }
    }

    std::string_view m_text;
    std::size_t m_at = 0;
};

const Value nothing;
const Array noItems;
const Object noMembers;
const std::string noText;

std::string inQuotes(std::string_view text) {
    std::string out = "\"";
    for (const char c : text) {
        if (c == '"' || c == '\\')
            (out += '\\') += c;
        else if (static_cast<unsigned char>(c) < 0x20)
            out += std::format("\\u{:04x}", static_cast<unsigned>(c));
        else
            out += c;
    }
    return out + '"';
}

} // namespace

const Value* Value::find(std::string_view name) const {
    const Object& all = members();
    const auto found = std::ranges::find(all.rbegin(), all.rend(), name, &Member::first);
    return found == all.rend() ? nullptr : &found->second;
}

const Value& Value::operator[](std::string_view name) const {
    const Value* const value = find(name);
    return value ? *value : nothing;
}

const Array& Value::items() const { return array() ? *array() : noItems; }
const Object& Value::members() const { return object() ? *object() : noMembers; }
const std::string& Value::text() const { return string() ? *string() : noText; }

int Value::integer(int otherwise) const {
    constexpr double most = std::numeric_limits<int>::max();
    return number() && std::abs(*number()) <= most ? static_cast<int>(*number()) : otherwise;
}

void Value::set(std::string_view name, Value value) {
    if (!object()) m_data = Object{};
    Object& all = *object();
    if (const auto found = std::ranges::find(all, name, &Member::first); found != all.end())
        found->second = std::move(value);
    else
        all.emplace_back(name, std::move(value));
}

Value parse(std::string_view text) { return Parser{text}.whole(); }

std::string write(const Value& value) {
    if (value.isNull()) return "null";
    if (value.boolean()) return value.isTrue() ? "true" : "false";
    if (value.number()) {
        const double number = *value.number();
        constexpr double exact = 1e15;
        return std::abs(number) < exact && number == std::trunc(number)
                   ? std::format("{}", static_cast<std::int64_t>(number))
                   : std::format("{}", number);
    }
    if (value.string()) return inQuotes(value.text());
    std::string out;
    if (value.array()) {
        for (const Value& item : value.items())
            out += (out.empty() ? "" : ", ") + write(item);
        return "[" + out + "]";
    }
    for (const auto& [name, member] : value.members())
        out += (out.empty() ? "" : ", ") + inQuotes(name) + ": " + write(member);
    return "{" + out + "}";
}

} // namespace cmake::json
