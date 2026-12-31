-- The app over the real cmake.
local app = require "lib.app"
local steps = require "steps"
local targets = require "lib.targets"
local work = require "lib.work"

local LONG = 60000 -- ms

local function press(t, ...)
    for _, key in ipairs { ... } do
        t:press(key)
        steps.settle(t, LONG)
    end
end

test("from a new project to its tests, a changed variable and the end of the build folder", function(t)
    t:resize(130 * 8, 36 * 16)
    steps.settle(t, LONG)
    expect(steps.line(t, 2)):contains("dev  build/dev  not configured")

    press(t, "B")
    steps.says(t, "$ cmake --preset dev")
    steps.says(t, "loud OFF")
    steps.says(t, "Build passed in")
    expect(steps.line(t, 2)):contains("Ninja")
    expect(steps.line(t, 2)):contains("configure ok  build ok")

    press(t, "F3")
    steps.says(t, "hello")
    steps.says(t, "utility")

    press(t, "F4")
    steps.says(t, "of 2")
    press(t, "T")
    steps.says(t, "Tests failed after")
    press(t, "F4")
    steps.says(t, "1 failed, 1 passed, of 2")

    press(t, "F7", "Slash")
    t:type("LOUD")
    steps.settle(t, LONG)
    press(t, "Enter", "Enter", "C")
    steps.says(t, "$ cmake --preset dev -DLOUD=ON")
    press(t, "B")
    steps.says(t, "loud ON")

    press(t, "F2", "D", "Tab", "Enter")
    t:waitUntil(function() return steps.line(t, 2):find("not configured", 1, true) end, LONG, "it is deleted")
end)

test("a build is stopped with all that it started", function(t)
    t:resize(130 * 8, 36 * 16)
    steps.settle(t, LONG)
    press(t, "C", "F3")
    targets.cursor.find(function(target) return target.name == "slow" end)
    t:press("Enter")
    t:waitUntil(function() return work.isRunning() end, LONG, "it runs")
    t:frames(30)
    t:press("S")
    steps.settle(t, 20000)
    expect(app.state.view):eq("output")
    steps.says(t, "Build was stopped after")
end)
