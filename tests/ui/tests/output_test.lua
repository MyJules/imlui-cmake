-- The output: live, its problems, the last one of each action, and stopping.
local actions = require "lib.actions"
local output = require "lib.output"
local steps = require "steps"

local FAILING = "[1/2] Building CXX object a.cpp.o\n" ..
    "/work/sample/src/a.cpp:12:5: error: no member named 'x'\n" ..
    ("   some code\n"):rep(60) ..
    "/work/sample/src/b.cpp:3:1: warning: unused variable 'y' [-Wunused]\n" ..
    "ninja: build stopped: subcommand failed.\n"

test("errors and warnings are listed, and n and N go to them", function(t)
    steps.start(t, 130, 30)
    fake:say("build", FAILING, 1)
    steps.press(t, "B")
    steps.says(t, "Build failed after 0.0 s: 1 error, 1 warning")
    steps.says(t, "E a.cpp:12 no member named 'x'")
    steps.says(t, "W b.cpp:3 unused variable 'y'")
    expect(steps.line(t, 2)):contains("build failed")
    steps.press(t, "N")
    steps.says(t, "\u{258C}/work/sample/src/a.cpp:12:5: error")
    steps.press(t, "N")
    steps.says(t, "\u{258C}/work/sample/src/b.cpp:3:1: warning")
    steps.press(t, "N")
    steps.says(t, "\u{258C}/work/sample/src/a.cpp:12:5: error")
    steps.press(t, "Shift+N")
    expect(output.problemsCursor.index):eq(2)
    steps.press(t, "Shift+Y")
    expect(clipboardText()):eq("/work/sample/src/b.cpp:3: unused variable 'y' [-Wunused]")
    steps.press(t, "Y")
    expect(clipboardText()):eq("cmake --build --preset debug")
end)

test("a compiler's crash is one error, with its file", function(t)
    steps.start(t, 130, 40)
    fake:say("build", "[1/2] Building CXX object CMakeFiles/app.dir/a.cpp.o\n" ..
        "PLEASE submit a bug report to https://github.com/llvm/llvm-project/issues/\n" ..
        "Stack dump:\n" ..
        "1.\t/work/a.cpp:44:25: current parser token ';'\n" ..
        (" #0 0x00007ff7dfc9d9a6 (/usr/bin/clang++.exe+0x16ad9a6)\n"):rep(60) ..
        "clang++: error: clang frontend command failed due to signal (use -v to see invocation)\n" ..
        "clang++: note: diagnostic msg: /tmp/a-4d87b8.cpp\n" ..
        "clang++: note: diagnostic msg: /tmp/a-4d87b8.sh\n" ..
        "ninja: build stopped: subcommand failed.\n", 1)
    steps.press(t, "B")
    steps.says(t, "Build failed after 0.0 s: 1 error")
    steps.says(t, "E a.cpp:44 The compiler crashed")
    expect(#output.problems()):eq(1)
    steps.press(t, "N")
    steps.says(t, "\u{258C}PLEASE submit a bug report")
    steps.press(t, "Shift+Y")
    expect(clipboardText()):eq("/work/a.cpp:44: The compiler crashed\n/work/a.cpp:44:25: current parser token ';'\n" ..
        "clang++: error: clang frontend command failed due to signal (use -v to see invocation)\n" ..
        "/tmp/a-4d87b8.cpp\n/tmp/a-4d87b8.sh")
end)

test("on a small screen Tab shows the problems, and Enter goes to the line", function(t)
    steps.start(t, 70, 20)
    fake:say("build", FAILING, 1)
    steps.press(t, "B", "Tab")
    steps.says(t, "Errors and warnings")
    steps.press(t, "Down", "Enter")
    steps.says(t, "\u{258C}/work/sample/src/b.cpp:3:1: warning")
    expect(steps.state.output):eq("lines")
    steps.press(t, "Right", "Right")
    steps.says(t, "\u{258C}/b.cpp:3")
    steps.press(t, "Left", "Left")
end)

test("the output comes live, and s stops the command", function(t)
    steps.start(t)
    fake:hold("run cmake --build")
    steps.begin(t, "B")
    steps.says(t, "Building...")
    steps.says(t, "[2/3] Building CXX object b.cpp.o")
    steps.saysNot(t, "Linking app")
    expect(steps.command(t)):contains("Building 2/3")
    expect(steps.command(t)):contains("$ cmake --build --preset debug")
    -- One at a time.
    t:press("C")
    t:frames(3)
    steps.says(t, "Building: wait for it, or stop it with s")
    t:press("S")
    steps.settle(t)
    steps.says(t, "Build was stopped after")
    expect(steps.line(t, 2)):contains("build stopped")
    fake:release()
    steps.press(t, "B")
    steps.says(t, "Build passed in")
end)

test("the end is said where the output doesn't show", function(t)
    steps.start(t)
    fake:hold("run cmake --build")
    steps.begin(t, "B")
    t:press("F3")
    t:frames(3)
    fake:release()
    steps.settle(t)
    steps.says(t, "Build passed in")
end)

test("each action keeps its last output, and [ and ] go round them", function(t)
    steps.start(t)
    steps.press(t, "C", "B", "RightBracket")
    steps.says(t, "Configure passed")
    steps.press(t, "RightBracket")
    steps.says(t, "Linking app")
    steps.press(t, "F3", "LeftBracket")
    steps.says(t, "-- Generating done")
end)

test("of a very long output the first lines are left out, which is said", function(t)
    steps.start(t)
    fake:sayLines("build", 25000)
    steps.press(t, "B")
    steps.says(t, "the first 5001 lines left out")
    steps.says(t, "line 25000")
    expect(#output.lines()):eq(20000)
    steps.press(t, "Home")
    steps.says(t, "line 5001")
end)

test("of very many warnings the first ones are listed", function(t)
    steps.start(t, 130, 30)
    fake:say("build", ("a.c:1: warning: again\n"):rep(1200), 0)
    steps.press(t, "B")
    steps.says(t, "1200 warnings")
    steps.says(t, "the first 1000 of 1200")
end)

test("Escape goes back to where the output was opened from", function(t)
    steps.start(t, 130, 30)
    local opened = {
        presets = { "F2", "B" }, targets = { "F3", "B" }, tests = { "F4", "T" }, cache = { "F7", "C" },
    }
    for view, keys in pairs(opened) do
        for _, opens in ipairs { keys[2], "F8", "RightBracket" } do
            steps.press(t, keys[1])
            local cursor = actions.LISTS[view].cursor
            steps.press(t, "Home", "Down", "Down")
            local index = cursor.index
            expect(index > 1):eq(true)
            steps.press(t, opens)
            expect(steps.state.view):eq "output"
            expect(steps.line(t, -1)):contains("Esc " .. view)
            steps.press(t, "Escape")
            expect(steps.state.view):eq(view)
            expect(cursor.index):eq(index)
        end
    end
end)

test("Escape in the output goes back one part first, then to the same details", function(t)
    steps.start(t, 130, 30)
    steps.press(t, "F4", "Tab", "F8", "Tab", "Escape")
    expect(steps.state.view):eq "output"
    steps.press(t, "Escape")
    expect(steps.state.view):eq "tests"
    expect(steps.state.tests):eq "details"
end)

test("the view that Escape goes back to is scrolled as it was", function(t)
    steps.start(t, 70, 14)
    local cursor = actions.LISTS.presets.cursor
    steps.press(t, "End", "Up", "Up")
    local first, index = cursor.list.firstVisibleIndex, cursor.index
    expect(first > 1):eq(true)
    steps.press(t, "B", "Escape")
    expect(steps.state.view):eq "presets"
    expect(cursor.index):eq(index)
    expect(cursor.list.firstVisibleIndex):eq(first)
end)

test("leaving the output with a view's own key is no way back", function(t)
    steps.start(t, 130, 30)
    steps.press(t, "F4", "F8", "F8", "Escape")
    expect(steps.state.view):eq "tests"
    steps.press(t, "F8", "F7", "Escape")
    expect(steps.state.view):eq "presets"
    steps.press(t, "F8", "F3", "F8", "Escape")
    expect(steps.state.view):eq "targets"
    -- A command started from the output itself.
    steps.press(t, "F8", "B", "Escape")
    expect(steps.state.view):eq "targets"
end)

test("a command that can't be run says why in the output", function(t)
    steps.start(t)
    fake:fail("run", "ctest isn't installed, or isn't in PATH")
    steps.press(t, "B")
    steps.says(t, "ctest isn't installed")
    steps.says(t, "Build failed")
end)

test("nothing after a command that failed", function(t)
    steps.start(t)
    fake:say("build", "x.c:1: error: no\n", 1)
    steps.press(t, "T")
    expect(steps.ran()):eq("cmake --build --preset debug")
    steps.says(t, "Tests failed after")
    expect(steps.line(t, 2)):contains("build failed")
    expect(steps.line(t, 2):find "test"):eq(nil)
end)
