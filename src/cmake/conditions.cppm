// The conditions of presets.
export module cmake.conditions;

import std;

import cmake.json;

export namespace cmake {

/// Whether the condition holds. `expand`: a text of it without its macros. A kind that isn't known holds: cmake says
/// what it thinks of it.
[[nodiscard]] bool holds(const json::Value& condition, const std::function<std::string(std::string_view)>& expand);

} // namespace cmake

module :private;

namespace cmake {

bool holds(const json::Value& condition, const std::function<std::string(std::string_view)>& expand) {
    if (condition.boolean()) return condition.isTrue();
    if (!condition.object()) return true;
    const std::string& type = condition["type"].text();
    const auto text = [&](std::string_view name) { return expand(condition[name].text()); };
    const auto each = [&](const json::Value& one) { return holds(one, expand); };

    if (type == "const") return condition["value"].isTrue();
    if (type == "equals") return text("lhs") == text("rhs");
    if (type == "notEquals") return text("lhs") != text("rhs");
    if (type == "inList" || type == "notInList") {
        const std::string wanted = text("string");
        const bool isIn = std::ranges::any_of(condition["list"].items(),
                                              [&](const json::Value& item) { return expand(item.text()) == wanted; });
        return isIn == (type == "inList");
    }
    if (type == "matches" || type == "notMatches") {
        try {
            return std::regex_search(text("string"), std::regex{text("regex")}) == (type == "matches");
        } catch (const std::regex_error&) {
            return true;
        }
    }
    if (type == "anyOf") return std::ranges::any_of(condition["conditions"].items(), each);
    if (type == "allOf") return std::ranges::all_of(condition["conditions"].items(), each);
    if (type == "not") return !each(condition["condition"]);
    return true;
}

} // namespace cmake
