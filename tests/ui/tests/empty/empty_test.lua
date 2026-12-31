-- A project without targets, tests and packages.
local steps = require "steps"

test("each view says that there is nothing", function(t)
    steps.start(t)
    steps.press(t, "F3")
    steps.says(t, "The project has no targets")
    steps.press(t, "F4")
    steps.says(t, "The project has no tests")
    steps.press(t, "F8")
    steps.says(t, "No output yet")
    steps.saysNot(t, "p package")
end)
