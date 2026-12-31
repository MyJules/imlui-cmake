-- The actions that ask, their boxes and options.
local steps = require "steps"

test("install says where to, and only its button installs", function(t)
    steps.start(t)
    steps.press(t, "I")
    steps.says(t, "Writes files to /usr/local")
    steps.press(t, "Escape")
    expect(steps.state.box):eq("")
    expect(steps.ran()):eq("")
    steps.press(t, "I")
    t:type("build/put here")
    steps.settle(t)
    steps.says(t, "Writes files to build/put here")
    steps.kept.component = "headers"
    steps.press(t, "Enter")
    expect(steps.ran()):eq("cmake --build --preset debug; "
        .. "cmake --install build/debug --prefix \"build/put here\" --component headers")
end)

test("clean asks", function(t)
    steps.start(t)
    steps.press(t, "X")
    steps.says(t, "cmake --build --preset debug --target clean")
    steps.press(t, "Escape")
    expect(steps.ran()):eq("")
    steps.press(t, "X", "Enter")
    expect(steps.ran()):eq("cmake --build --preset debug --target clean")
end)

test("the options are in the commands", function(t)
    steps.start(t)
    steps.press(t, "O")
    t:type("8")
    steps.settle(t)
    t:click { type = "Checkbox", text = "Clean first" }
    t:click { type = "Checkbox", text = "Verbose" }
    t:click { type = "Checkbox", text = "Go on after errors" }
    t:click { type = "Checkbox", text = "Build before test and install" }
    t:frames(2)
    steps.press(t, "Escape")
    steps.press(t, "B")
    expect(steps.ran()):eq("cmake --build --preset debug --parallel 8 --clean-first --verbose -- -k 0")
    steps.kept.matching, steps.kept.without = "parser", "slow"
    steps.press(t, "T")
    expect(steps.ran()):eq("ctest --preset debug -R parser -E slow --parallel 8 --verbose")
end)

test("the packages of a preset that writes elsewhere are asked about", function(t)
    steps.start(t)
    steps.press(t, "P")
    steps.says(t, "writes to packages")
    steps.press(t, "Enter")
    expect(steps.ran()):contains("cpack --preset zip")
    steps.kept.preset, steps.kept.folder = "", "build/old"
    steps.settle(t)
    steps.press(t, "P")
    expect(steps.ran()):contains("cpack --config build/old/CPackConfig.cmake -B build/old/package")
end)

local quits = 0
ui.quit = function() quits = quits + 1 end

test("Ctrl+Q quits, and asks while something runs", function(t)
    steps.start(t)
    fake:hold("run")
    steps.begin(t, "B")
    t:press("Ctrl+Q")
    t:frames(3)
    steps.says(t, "Building goes on. Quitting stops it.")
    expect(quits):eq(0)
    t:press("Escape")
    t:frames(3)
    t:press("Ctrl+Q")
    t:frames(3)
    t:press("Ctrl+Q")
    t:frames(3)
    expect(quits):eq(1)
    fake:release()
    steps.settle(t)
    t:press("Escape")
    t:frames(3)
    t:press("Ctrl+C")
    t:frames(3)
    expect(quits):eq(2)
end)
