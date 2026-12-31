-- Preset files that can't be read.
local steps = require "steps"

test("cmake's words show, and the build folders can still be used", function(t)
    steps.start(t)
    steps.says(t, "JSON Parse Error: line 3")
    steps.says(t, "Build folders 2")
    steps.press(t, "B")
    expect(steps.ran()):eq("cmake --build build/debug")
end)
