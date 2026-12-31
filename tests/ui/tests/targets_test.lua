-- Targets: building and running them.
local targets = require "lib.targets"
local steps = require "steps"

local function to(t, name) steps.to(t, targets.cursor, function(target) return target.name == name end) end

test("the targets show with their types, and what is known of one", function(t)
    steps.start(t, 130, 30)
    steps.press(t, "F3")
    for _, text in ipairs { "static library", "utility", "src/CMakeLists.txt:12", "build/debug/bin/app" } do
        steps.says(t, text)
    end
end)

test("Enter builds the selected target, or the marked ones", function(t)
    steps.start(t)
    steps.press(t, "F3", "Down", "Enter")
    expect(steps.ran()):eq("cmake --build --preset debug --target core")
    steps.press(t, "F3", "Home", "Space", "Space")
    expect(steps.command(t)):eq(" $ cmake --build --preset debug --target app core")
    steps.press(t, "Enter")
    expect(steps.ran()):eq("cmake --build --preset debug --target app core")
end)

test("r builds a program and runs it, R with arguments", function(t)
    steps.start(t)
    steps.press(t, "F3")
    to(t, "app")
    steps.press(t, "R")
    local program = steps.ran():match "; (.*)"
    expect(program:gsub("\\", "/")):eq("build/debug/bin/app")
    steps.says(t, "Hello from the app")
    steps.press(t, "F3", "Shift+R")
    t:type("--size 3 \"a b\"")
    steps.settle(t)
    steps.press(t, "Enter")
    expect(steps.ran()):contains("app --size 3 \"a b\"")
    steps.press(t, "F3")
    to(t, "core")
    steps.press(t, "R")
    expect(steps.ran()):eq("")
end)

test("a folder that was configured by hand has to be configured once more to know its targets", function(t)
    steps.start(t)
    steps.kept.preset, steps.kept.folder = "", "build/old"
    steps.settle(t)
    steps.press(t, "F3")
    steps.says(t, "The targets aren't known yet")
end)

test("another configuration of a multi-config generator has other targets", function(t)
    steps.start(t)
    steps.kept.preset, steps.kept.folder = "multi", "build/multi"
    steps.settle(t)
    steps.press(t, "B")
    expect(steps.ran()):eq("cmake --preset multi; cmake --build build/multi")
    expect(steps.line(t, 2)):contains("Ninja Multi-Config Debug")
    steps.press(t, "B")
    expect(steps.ran()):eq("cmake --build build/multi --config Debug")
    steps.kept.config = "Release"
    steps.settle(t)
    steps.press(t, "B", "T", "C")
    expect(steps.ran()):eq("cmake --build build/multi --config Release; cmake --build build/multi --config Release; "
        .. "ctest --test-dir build/multi -C Release --output-on-failure; cmake --preset multi")
    steps.press(t, "F3")
    steps.says(t, "executable")
end)
