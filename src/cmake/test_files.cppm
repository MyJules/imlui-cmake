// What ctest tells of a project's tests: the list, and the log of the last run.
export module cmake.test_files;

import std;

import cmake.json;
import cmake.text;
import cmake.types;

export namespace cmake {

/// The output of `ctest --show-only=json-v1`. Throws std::runtime_error when it is none.
[[nodiscard]] std::vector<TestCase> parseTestList(std::string_view text, const fs::path& root);

/// Testing/Temporary/LastTest.log: how each test went, and what it printed; of a long output the first `most` bytes.
[[nodiscard]] std::map<std::string, TestCase, std::less<>> parseTestLog(std::string_view text, std::size_t most);

/// "2/3 Test #2: name ....***Failed  0.01 sec", as ctest prints it when a test has ended; std::nullopt for another
/// line.
[[nodiscard]] std::optional<TestRun> parseTestLine(std::string_view line);

} // namespace cmake

module :private;

namespace cmake {

namespace {

std::string commandText(const json::Array& parts, const fs::path& root) {
    std::string out;
    for (const json::Value& part : parts) {
        std::string text = part.text();
        if (out.empty()) text = shownPath(pathOf(text), root);
        out += (out.empty() ? "" : " ") + (text.contains(' ') || text.empty() ? '"' + text + '"' : text);
    }
    return out;
}

std::string_view after(std::string_view text, std::string_view mark) {
    const std::size_t at = text.find(mark);
    return at == std::string_view::npos ? std::string_view{} : text.substr(at + mark.size());
}

double numberIn(std::string_view text) {
    text = trim(text);
    double number = 0;
    std::from_chars(text.data(), text.data() + text.size(), number);
    return number;
}

} // namespace

std::vector<TestCase> parseTestList(std::string_view text, const fs::path& root) {
    // ctest may say something before it, as a warning.
    const std::size_t start = text.find('{');
    const json::Value whole = json::parse(start == std::string_view::npos ? text : text.substr(start));
    std::vector<TestCase> out;
    for (const json::Value& test : whole["tests"].items()) {
        TestCase one;
        one.name = test["name"].text();
        one.command = commandText(test["command"].items(), root);
        for (const json::Value& property : test["properties"].items()) {
            const std::string& name = property["name"].text();
            const json::Value& value = property["value"];
            if (name == "LABELS")
                for (const json::Value& label : value.items())
                    one.labels.push_back(label.text());
            else if (name == "WORKING_DIRECTORY")
                one.folder = shownPath(pathOf(value.text()), root);
            else if (name == "DISABLED")
                one.disabled = value.isTrue();
        }
        out.push_back(std::move(one));
    }
    return out;
}

std::map<std::string, TestCase, std::less<>> parseTestLog(std::string_view text, std::size_t most) {
    constexpr std::string_view rule = "----------------------------------------------------------";
    std::map<std::string, TestCase, std::less<>> out;
    TestCase* test = nullptr;
    bool inOutput = false, began = false;
    for (const std::string_view line : lines(text)) {
        if (inOutput) {
            if (!began && line == rule) {
                began = true;
            } else if (line.ends_with("<end of output>")) {
                inOutput = false;
            } else if (test->output.size() < most) {
                test->output += std::string{line.substr(0, most - test->output.size())} + "\n";
                if (test->output.size() >= most) test->output += "...\n";
            }
            continue;
        }
        const std::size_t slash = line.find('/');
        if (const std::string_view name = after(line, " Testing: ");
            !name.empty() && slash != std::string_view::npos && slash < line.find(' ')) { // "1/2 Testing: name"
            test = &out[std::string{name}];
            *test = {};
            test->name = name;
        } else if (!test) {
            continue;
        } else if (line == "Output:") {
            inOutput = true;
            began = false;
        } else if (line.starts_with("Test time =")) {
            test->seconds = numberIn(line.substr(line.find('=') + 1));
        } else if (line == "Test Passed.") {
            test->result = TestResult::Passed;
        } else if (line == "Test Failed.") {
            test->result = TestResult::Failed;
        } else if (line.starts_with("Test Skipped")) {
            test->result = TestResult::Skipped;
        }
    }
    return out;
}

std::optional<TestRun> parseTestLine(std::string_view line) {
    const std::string_view text = trim(line);
    const std::size_t slash = text.find('/');
    if (slash == 0 || slash == std::string_view::npos || text.find_first_not_of("0123456789") != slash)
        return std::nullopt;
    const std::string_view numbered = after(text, " Test ");
    const std::size_t hash = numbered.find('#'), colon = numbered.find(": ");
    if (hash == std::string_view::npos || colon == std::string_view::npos || hash > colon) return std::nullopt;
    std::string_view rest = numbered.substr(colon + 2);

    constexpr std::array<std::pair<std::string_view, TestResult>, 8> results{{{"***Skipped", TestResult::Skipped},
                                                                              {"***Not Run", TestResult::NotRun},
                                                                              {"***Failed", TestResult::Failed},
                                                                              {"***Timeout", TestResult::Failed},
                                                                              {"***Exception", TestResult::Failed},
                                                                              {"***", TestResult::Failed},
                                                                              {"   Passed ", TestResult::Passed},
                                                                              {" Passed ", TestResult::Passed}}};
    for (const auto& [mark, result] : results) {
        const std::size_t at = rest.rfind(mark);
        if (at == std::string_view::npos) continue;
        TestRun run;
        run.result = result;
        std::string_view seconds = rest.substr(at + mark.size());
        if (const std::size_t end = seconds.rfind(" sec"); end != std::string_view::npos) {
            seconds = trim(seconds.substr(0, end));
            run.seconds = numberIn(seconds.substr(seconds.find_last_of(" \t") + 1));
        }
        // The dots after the name line the results up.
        std::string_view name = trim(rest.substr(0, at));
        const std::size_t space = name.rfind(' ');
        if (space != std::string_view::npos && name.find_first_not_of('.', space + 1) == std::string_view::npos)
            name = trim(name.substr(0, space));
        run.name = name;
        return run;
    }
    return std::nullopt;
}

} // namespace cmake
