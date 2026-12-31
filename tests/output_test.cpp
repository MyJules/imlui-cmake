// What is found in the output of cmake, compilers and ctest.
import std;

import cmake.output;
import cmake.test_files;
import cmake.types;
import cmake_testing;

namespace {

using namespace cmake_testing;
using cmake::Mark;
using cmake::Read;
using cmake::TestResult;

/// All of it, given in pieces of `size` bytes.
Read readAll(std::string_view text, std::size_t size = 7) {
    cmake::OutputReader reader;
    Read all;
    const auto add = [&](Read read) {
        all.lines.append_range(read.lines);
        all.problems.append_range(read.problems);
        all.tests.append_range(read.tests);
        if (!read.progress.empty()) all.progress = read.progress;
    };
    for (std::size_t at = 0; at < text.size(); at += size)
        add(reader.take(text.substr(at, size)));
    add(reader.finish());
    return all;
}

std::string draw(const std::vector<cmake::Problem>& problems) {
    std::string out;
    for (const cmake::Problem& p : problems)
        out += std::format("{}{} {}:{} {}\n", p.error ? 'E' : 'W', p.line, p.file, p.row, p.text);
    return out;
}

std::string marks(const Read& read) {
    std::string out;
    for (const cmake::Line& line : read.lines)
        out += "-$EWN+"[static_cast<int>(line.mark)];
    return out;
}

void testCompilers() {
    const Read read = readAll("[1/3] Building a.cpp.obj\n"
                              "FAILED: a.cpp.obj\n"
                              "C:/p/a.cpp:12:5: error: no 'x' here\n"
                              "   12 | x\n"
                              "C:/p/a.cpp:3:1: note: here\n"
                              "a.cpp(7): warning C4100: unused\r\n"
                              "b.cpp(9,2): error C2065: 'y': undeclared\n"
                              "LINK : fatal error LNK1120: 1 unresolved externals\n"
                              "ld.lld: error: undefined symbol: f()\n"
                              "/usr/bin/ld: a.o: undefined reference to `f'\n"
                              "3 errors: none of these is an error: really\n"
                              "ninja: build stopped: subcommand failed.\n");
    same(draw(read.problems),
         "E3 C:/p/a.cpp:12 no 'x' here\n"
         "W6 a.cpp:7 unused\n"
         "E7 b.cpp:9 'y': undeclared\n"
         "E8 :0 LINK: 1 unresolved externals\n"
         "E9 :0 ld.lld: undefined symbol: f()\n"
         "E10 :0 undefined reference to `f'\n",
         "problems");
    same(marks(read), "-EE-NWEEEE-E", "marks");
    same(read.progress, "1/3", "progress");
}

void testCMake() {
    const Read read = readAll("-- The CXX compiler\n"
                              "CMake Warning at CMakeLists.txt:15 (message):\n"
                              "  Old\n"
                              "\n"
                              "  and more\n"
                              "\n"
                              "\n"
                              "CMake Error at cmake/x.cmake:3 (include):\n"
                              "  include could not find\n"
                              "Call Stack (most recent call first):\n"
                              "  CMakeLists.txt:4 (f)\n"
                              "CMake Error: The source directory is not there\n"
                              "CMake Warning (dev) in CMakeLists.txt:\n"
                              "  No project() command\n"
                              "-- Configuring incomplete, errors occurred!\n");
    same(draw(read.problems),
         "W2 CMakeLists.txt:15 Old\nE8 cmake/x.cmake:3 include could not find\nE12 :0 The source directory is not "
         "there\nW13 CMakeLists.txt:0 No project() command\n",
         "problems");
    same(marks(read), "-WW-W--EE--EWWE", "marks");
}

void testTests() {
    const Read read = readAll("Test project C:/p\n"
                              "    Start 1: good one\n"
                              "1/4 Test #1: good one .........   Passed    0.04 sec\n"
                              "2/4 Test #2: bad ..............***Failed    1.50 sec\n"
                              "3/4 Test #3: skipped ..........***Skipped   0.01 sec\n"
                              "4/4 Test #4: gone .............***Not Run   0.00 sec\n"
                              "50% tests passed, 2 tests failed out of 4\n");
    std::string got;
    for (const cmake::TestRun& test : read.tests)
        got += std::format("{} {} {}|", test.name, static_cast<int>(test.result), test.seconds);
    same(got, "good one 1 0.04|bad 2 1.5|skipped 3 0.01|gone 4 0|", "tests");
    same(draw(read.problems), "E4 :0 The test bad failed\nE6 :0 The test gone didn't run\n", "problems");
    same(read.progress, "4/4", "progress");
}

void testLines() {
    const Read read = readAll("\x1B[31mred\x1B[0m and \x1B]8;;http://x\x1B\\link\n 10%\r 50%\r100%\nno end \xFF");
    same(read.lines.size(), 3, "lines");
    if (read.lines.size() != 3) return;
    same(read.lines[0].text, "red and link", "no colors");
    same(read.lines[1].text, "100%", "the last of what is written over");
    check(read.lines[2].text.starts_with("no end ") && !read.lines[2].text.ends_with("\xFF"),
          "a last line without an end, its text in UTF-8");
    check(read.lines[0].id == 1 && read.lines[2].id == 3, "numbers");

    const Read longOne = readAll(std::string(100'000, 'x') + "\nafter\n", 4096);
    check(longOne.lines.size() == 2 && longOne.lines[0].text.size() == cmake::longestLine + 3 &&
              longOne.lines[1].text == "after",
          "a very long line is cut");
}

void testLog() {
    const auto log = cmake::parseTestLog("Start testing: Jan 01\n"
                                         "----------------------------------------------------------\n"
                                         "1/2 Testing: good\n1/2 Test: good\nCommand: \"x\"\nOutput:\n"
                                         "----------------------------------------------------------\n"
                                         "line\n1/2 Testing: not one\n<end of output>\n"
                                         "Test time =   0.25 sec\n"
                                         "----------------------------------------------------------\nTest Passed.\n"
                                         "2/2 Testing: bad\nOutput:\n"
                                         "----------------------------------------------------------\n"
                                         "0123456789\nmore\n<end of output>\nTest time =   1.00 sec\nTest Failed.\n",
                                         24);
    same(log.size(), 2, "tests");
    if (log.size() != 2) return;
    check(log.at("good").result == TestResult::Passed && log.at("bad").result == TestResult::Failed, "results");
    same(log.at("good").seconds, 0.25, "time");
    check(log.at("good").output.starts_with("line\n1/2 Testing"), "output: " + log.at("good").output);
    same(log.at("bad").output, "0123456789\nmore\n", "output of the other");
}

} // namespace

int main() {
    return runTests({{"compilers", testCompilers},
                     {"cmake", testCMake},
                     {"tests", testTests},
                     {"lines", testLines},
                     {"log", testLog}});
}
