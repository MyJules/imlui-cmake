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

/// How clang ends when it crashes; `stack` are the numbered lines of its dump.
std::string clangCrash(std::string_view stack, std::string_view name) {
    return std::format("PLEASE submit a bug report to https://github.com/llvm/llvm-project/issues/ and include the "
                       "crash backtrace, preprocessed source, and associated run script.\n"
                       "Stack dump:\n{}"
                       "Exception Code: 0xC0000005\n"
                       " #0 0x00007ff7dfc9d9a6 (C:\\LLVM\\bin\\clang++.exe+0x16ad9a6)\n"
                       " #1 0x00007ffc704b9c6c (C:\\WINDOWS\\SYSTEM32\\ntdll.dll+0xc9c6c)\n"
                       "clang++: error: clang frontend command failed due to signal (use -v to see invocation)\n"
                       "clang version 22.1.7 (https://github.com/llvm/llvm-project a255c1e)\n"
                       "Target: x86_64-pc-windows-msvc\n"
                       "Thread model: posix\n"
                       "InstalledDir: C:\\LLVM\\bin\n"
                       "clang++: note: diagnostic msg:\n"
                       "********************\n"
                       "\n"
                       "PLEASE ATTACH THE FOLLOWING FILES TO THE BUG REPORT:\n"
                       "Preprocessed source(s) and associated run script(s) are located at:\n"
                       "clang++: note: diagnostic msg: C:\\Temp\\{}-4d87b8.cpp\n"
                       "clang++: note: diagnostic msg: C:\\Temp\\{}-4d87b8.sh\n"
                       "clang++: note: diagnostic msg:\n"
                       "\n"
                       "********************\n",
                       stack, name, name);
}

void testClangCrash() {
    const Read read = readAll(
        "[1/9] Building CXX object CMakeFiles/t.dir/a.cpp.obj\n"
        "E:/p/a.cpp:1:2: error: before\n"
        "[2/9] Building CXX object src/CMakeFiles/t.dir/Text.test.cpp.obj\n"
        "FAILED: [code=1] src/CMakeFiles/t.dir/Text.test.cpp.obj\n"
        "\"C:\\LLVM\\bin\\clang++.exe\" " +
        std::string(3000, 'x') + " -c E:/p/src/Text.test.cpp\n" +
        clangCrash("0.\tProgram arguments: \"C:\\\\LLVM\\\\bin\\\\clang++.exe\" -cc1 -x c++ E:/p/src/Text.test.cpp\n"
                   "1.\tE:/p/src/Text.test.cpp:44:25: current parser token ';'\n"
                   "2.\tE:/p/src/Text.test.cpp:43:1880: parsing function body 'X::TestBody'\n",
                   "Text") +
        "[3/9] Building CXX object CMakeFiles/t.dir/b.cpp.obj\n"
        "FAILED: [code=1] CMakeFiles/t.dir/b.cpp.obj\n" +
        clangCrash("1.\t<eof> parser at end of file\n"
                   "2.\tE:/p/b.h:7:3: instantiating function definition 'f<int>'\n",
                   "b") +
        "[4/9] Building CXX object CMakeFiles/t.dir/c.cpp.obj\n"
        "E:/p/c.cpp:3:4: warning: after\n"
        "ninja: build stopped: subcommand failed.\n");
    same(draw(read.problems),
         "E2 E:/p/a.cpp:1 before\n"
         "E6 E:/p/src/Text.test.cpp:44 The compiler crashed\n"
         "E31 E:/p/b.h:7 The compiler crashed compiling b.cpp\n"
         "W54 E:/p/c.cpp:3 after\n",
         "one of each crash, and the others");
    if (read.problems.size() != 4) return;
    same(read.problems[1].details,
         "E:/p/src/Text.test.cpp:44:25: current parser token ';'\n"
         "E:/p/src/Text.test.cpp:43:1880: parsing function body 'X::TestBody'\n"
         "clang++: error: clang frontend command failed due to signal (use -v to see invocation)\n"
         "C:\\Temp\\Text-4d87b8.cpp\n"
         "C:\\Temp\\Text-4d87b8.sh",
         "what more there is to copy");
    same(read.problems[0].details, "", "nothing more of an error");
    same(marks(read).substr(5, 13), "E-------E----", "marks");
}

/// Where the stack dump names no place the file comes from what is there: clang's arguments, the command, the object.
void testCrashFiles() {
    const auto fileOf = [](const std::string& text) {
        const Read read = readAll(text);
        return draw(read.problems);
    };
    constexpr std::string_view building = "[1/2] Building CXX object src/CMakeFiles/t.dir/a.cpp.obj\n";
    const std::string crash = clangCrash("1.\t<eof> parser at end of file\n", "a");
    same(fileOf(std::format("{}{}", building, crash)), "E2 src/a.cpp:0 The compiler crashed\n", "the object");
    same(fileOf(std::format("{}clang++ -c \"E:/my p/a.cpp\"\n{}", building, crash)),
         "E3 E:/my p/a.cpp:0 The compiler crashed\n", "the command");
    same(fileOf(std::format("{}python -c print\n{}", building, crash)), "E3 src/a.cpp:0 The compiler crashed\n",
         "another program's -c");
    same(fileOf(clangCrash("0.\tProgram arguments: \"C:\\\\clang.exe\" -cc1 -x c++ \"E:\\\\my p\\\\a.cpp\"\n", "a")),
         "E1 E:\\my p\\a.cpp:0 The compiler crashed\n", "the arguments");
    same(fileOf(clangCrash("0.\tProgram arguments: \"C:\\\\clang++.exe\" -c \"E:\\\\my p\\\\a.cpp\"\n", "a")),
         "E1 E:\\my p\\a.cpp:0 The compiler crashed\n", "the arguments as the build tool gave them");
    same(fileOf(crash), "E1 :0 The compiler crashed\n", "none");
}

void testOtherCrashes() {
    // On Linux; killed from outside there is no stack dump.
    same(draw(readAll("[1/2] Building CXX object CMakeFiles/t.dir/a.cpp.o\n"
                      "PLEASE submit a bug report to https://github.com/llvm/llvm-project/issues/\n"
                      "Stack dump:\n"
                      "0.\tProgram arguments: /usr/bin/clang++ -cc1 -x c++ /p/a.cpp\n"
                      "1.\t/p/a.cpp:5:1 <Spelling=/p/m.h:2:3>: current parser token '}'\n"
                      " #0 0x0000 llvm::sys::PrintStackTrace(llvm::raw_ostream&, int) (/usr/bin/clang+0x1)\n"
                      "clang++: error: unable to execute command: Segmentation fault (core dumped)\n"
                      "clang++: error: clang frontend command failed due to signal (use -v to see invocation)\n"
                      "[2/2] Building CXX object CMakeFiles/t.dir/b.cpp.o\n"
                      "clang++: error: unable to execute command: Killed\n"
                      "clang++: error: clang frontend command failed due to signal (use -v to see invocation)\n")
                  .problems),
         "E2 /p/a.cpp:5 The compiler crashed: Segmentation fault (core dumped)\n"
         "E10 b.cpp:0 The compiler crashed: Killed\n",
         "clang on Linux");
    same(draw(readAll("fatal error: error in backend: Cannot select: x\n"
                      "PLEASE submit a bug report to https://github.com/llvm/llvm-project/issues/\n"
                      "Stack dump:\n"
                      "clang++: error: clang frontend command failed with exit code 70 (use -v to see invocation)\n")
                  .problems),
         "E1 :0 The compiler crashed: Cannot select: x\n", "clang's backend");
    same(draw(readAll("clang++: error: unable to execute command: program not executable\n"
                      "clang++: error: linker command failed with exit code 1 (use -v to see invocation)\n"
                      "clang++: error: linker command failed due to signal (use -v to see invocation)\n")
                  .problems),
         "E1 :0 clang++: unable to execute command: program not executable\n"
         "E2 :0 clang++: linker command failed with exit code 1 (use -v to see invocation)\n"
         "E3 :0 The linker crashed\n",
         "a linker that fails, and one that crashes");

    const Read gcc =
        readAll("[1/3] Building CXX object CMakeFiles/t.dir/a.cpp.o\n"
                "/p/a.cpp: In function 'int f()':\n"
                "/p/a.cpp:12:5: internal compiler error: Segmentation fault\n"
                "   12 |     x;\n"
                "0x7f crash_signal\n"
                "\t../../gcc/toplev.cc:314\n"
                "Please submit a full bug report, with preprocessed source (by using -freport-bug).\n"
                "See <https://gcc.gnu.org/bugs/> for instructions.\n"
                "Preprocessed source stored into /tmp/ccX.out file, please attach this to your bugreport.\n"
                "[2/3] Building CXX object CMakeFiles/t.dir/b.cpp.o\n"
                "g++: internal compiler error: Killed signal terminated program cc1plus\n"
                "Please submit a full bug report, with preprocessed source (by using -freport-bug).\n"
                "[3/3] Building CXX object CMakeFiles/t.dir/c.cpp.o\n"
                "/p/c.cpp:1:1: error: after\n");
    same(draw(gcc.problems),
         "E3 /p/a.cpp:12 The compiler crashed: Segmentation fault\n"
         "E11 b.cpp:0 The compiler crashed: Killed signal terminated program cc1plus\n"
         "E14 /p/c.cpp:1 after\n",
         "gcc");
    if (!gcc.problems.empty())
        same(gcc.problems[0].details, "/p/a.cpp:12:5: internal compiler error: Segmentation fault\n/tmp/ccX.out",
             "what more there is of gcc's");

    same(draw(readAll("E:\\p\\a.cpp(44): fatal error C1001: Internal compiler error.\n"
                      "(compiler file 'msc1.cpp', line 1603)\n"
                      " To work around this problem, try simplifying or changing the program near the locations.\n"
                      "INTERNAL COMPILER ERROR in 'C:\\VC\\cl.exe'\n")
                  .problems),
         "E1 E:\\p\\a.cpp:44 Internal compiler error.\n", "msvc");
}

/// Make runs several at once, whose lines come between those of the crash.
void testCrashAmongOthers() {
    same(draw(readAll("[ 10%] Building CXX object CMakeFiles/t.dir/a.cpp.o\n"
                      "PLEASE submit a bug report to https://github.com/llvm/llvm-project/issues/\n"
                      "Stack dump:\n"
                      "[ 20%] Building CXX object CMakeFiles/t.dir/b.cpp.o\n"
                      "/p/b.cpp:3:1: error: another\n"
                      "1.\t/p/a.cpp:5:1: current parser token '}'\n"
                      "clang++: error: clang frontend command failed due to signal (use -v to see invocation)\n"
                      "make[2]: *** [CMakeFiles/t.dir/a.cpp.o] Error 1\n"
                      "/p/c.cpp:4:1: error: last\n")
                  .problems),
         "E5 /p/b.cpp:3 another\nE2 /p/a.cpp:5 The compiler crashed\nE9 /p/c.cpp:4 last\n", "problems");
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
                     {"clang's crash", testClangCrash},
                     {"a crash's file", testCrashFiles},
                     {"other crashes", testOtherCrashes},
                     {"a crash among others", testCrashAmongOthers},
                     {"cmake", testCMake},
                     {"tests", testTests},
                     {"lines", testLines},
                     {"log", testLog}});
}
