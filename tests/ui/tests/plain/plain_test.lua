-- A project without presets that was never configured.
local steps = require "steps"

test("it says what to do, and n makes a build folder", function(t)
    steps.start(t)
    steps.says(t, "No presets and no build folder yet")
    steps.press(t, "B")
    steps.says(t, "There is no build folder yet: n makes one")
    expect(steps.ran()):eq("")
    for _, key in ipairs { "F3", "F4", "F7" } do
        steps.press(t, key)
        steps.says(t, "No build folder yet")
    end
    steps.press(t, "F2", "N", "Enter")
    expect(steps.ran()):eq("cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug")
    steps.press(t, "B", "T")
    expect(steps.ran()):eq("cmake --build build; cmake --build build; ctest --test-dir build --output-on-failure")
    steps.press(t, "F2")
    steps.says(t, "Build folders 1")
    -- The next one gets another name.
    steps.press(t, "N")
    steps.says(t, "\u{258C}build2")
end)
