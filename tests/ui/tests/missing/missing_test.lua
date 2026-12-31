-- A folder without a CMakeLists.txt.
local steps = require "steps"

test("it is said, and nothing runs", function(t)
    steps.start(t)
    for _, key in ipairs { "F2", "F3", "F4", "F7" } do
        steps.press(t, key)
        steps.says(t, "There is no CMakeLists.txt in this folder")
    end
    steps.press(t, "C", "B", "T", "I", "P", "X")
    expect(steps.ran()):eq("")
    expect(steps.state.box):eq("")
end)
