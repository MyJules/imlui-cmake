-- The look: the theme, the help, and every view at every size.
local help = require "lib.help"
local steps = require "steps"

test("F6 switches the theme and remembers it", function(t)
    steps.start(t)
    expect(isDark()):eq(true)
    steps.press(t, "F6")
    expect(isDark()):eq(false)
    expect(ui.storage.read("look.lua")):eq("light")
end)

test("the help has every key, and shows each line whole", function(t)
    for _, columns in ipairs { 100, 60 } do
        steps.start(t, columns, 20)
        steps.press(t, "Shift+Slash")
        steps.says(t, "Keys \u{00B7} imlui cmake " .. cmake.version)
        local seen = ""
        for _ = 1, #help.rows() do
            seen = seen .. t:screen()
            t:press("DownArrow")
            t:frames(2)
        end
        for _, part in ipairs(help.parts) do
            expect(seen):contains(part.title)
            for _, key in ipairs(part) do
                if key.description then expect(seen:find(help.typed(key) .. " ", 1, true), help.typed(key)):truthy() end
            end
        end
        steps.press(t, "Escape")
        expect(steps.state.box):eq("")
    end
end)

test("no line is wider than the screen, and the keys show at every size", function(t)
    for _, size in ipairs { { 160, 50 }, { 100, 30 }, { 80, 24 }, { 60, 16 }, { 50, 14 } } do
        steps.start(t, table.unpack(size))
        for _, key in ipairs { "F2", "F3", "F4", "F7", "F8" } do
            steps.press(t, key)
            expect(steps.line(t, 1)):contains(key)
            expect(steps.line(t, -1), key .. " at " .. size[1]):contains("? help")
            expect(steps.line(t, 2)):contains("debug")
        end
        for _, key in ipairs { "O", "I", "N" } do
            steps.press(t, "F2", key)
            steps.says(t, "\u{2514}\u{2500}") -- the box's lower edge
            steps.press(t, "Escape")
            expect(steps.state.box):eq("")
        end
    end
end)

test("the digits show the views too", function(t)
    steps.start(t)
    for i, view in ipairs { "presets", "targets", "tests", "cache", "output" } do
        steps.press(t, tostring(i))
        expect(steps.state.view):eq(view)
    end
    steps.press(t, "Escape", "Escape")
    expect(steps.state.view):eq("presets")
end)
