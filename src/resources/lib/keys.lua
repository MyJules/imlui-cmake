-- Every key of the app: what it does, when, and what the line at the bottom and the help say of it. views/keys.lua
-- makes them Shortcuts; a box has the keys of its own.
local actions = require "lib.actions"
local app = require "lib.app"
local cache = require "lib.cache"
local deleting = require "lib.deleting"
local edits = require "lib.edits"
local help = require "lib.help"
local kept = require "lib.kept"
local look = require "lib.look"
local new_folder = require "lib.new_folder"
local output = require "lib.output"
local presets = require "lib.presets"
local project = require "lib.project"
local quitting = require "lib.quitting"
local targets = require "lib.targets"
local tests = require "lib.tests"
local work = require "lib.work"

local s = app.state
local SIDEWAYS = 8 -- columns
local WIDE = 100 -- columns: enough for the theme's key too

local function typing() return s.searching end
local function notTyping() return not s.searching end
--- In this view, and not in its search field.
local function on(view) return function() return s.view == view and not s.searching end end
local onPresets, onTargets, onTests, onCache, onOutput = on "presets", on "targets", on "tests", on "cache", on "output"

-- `does`: a function of lib/cursor.lua.
local function cursor(does, by) return function() actions.cursor()[does](by) end end
local function sideways(by) return function() output.sideways(by) end end
local function part(by) return function() actions.nextPart(by) end end
local function show(view) return function() app.show(view) end end
local function step(by) return function() output.step(by) end end
local function toProblem(by) return function() output.stepProblem(by) end end

-- The hints: what the line says of a key now, nil or false for nothing.

--- `hint` where it is true that `can()`, and nothing runs: then the line has room for the key that stops it.
local function onlyIf(can, hint) return function() return not work.isRunning() and can() and hint end end

local function moves()
    if s.view == "output" and s.output == "lines" or s.view ~= "output" and s[s.view] ~= "list" then return "scroll" end
    return "move"
end
local function enters()
    local main = notTyping() and not work.isRunning() and actions.main()
    return main and main.hint
end
local function backs() return notTyping() and actions.backTo() end
local function searches() return s.view ~= "output" and "search" end
local function themes() return look.columns() >= WIDE and "light or dark" end
local function stops() return work.isRunning() and (work.state.stopping and "stopping..." or "stop") end
local function hasFolder() return kept.state.folder ~= "" end
local function configures()
    if edits.isAny() then return ("configure (%d changed)"):format(edits.count()) end
    return "configure"
end
local function failed() return tests.counts().failed > 0 end
local function hasProblems() return #output.problems() > 0 end
local function hasPackages()
    local build = project.build(kept.state.folder)
    return build ~= nil and build.packs
end
local function isMarkable() return s[s.view] == "list" end
local function uses() return s.presets == "list" and presets.cursor.item() ~= nil end

---@class Key
---@field [integer] string  the chords: any of them, the first one shown
---@field run? fun()  nil: only a hint, for a key that something else takes
---@field when? fun(): boolean  whether it works now
---@field inBoxes? boolean  it works in a box too
---@field hint? string|fun(): string|false|nil  for the line at the bottom: what it does, in a word or two
---@field line? string  its place in that line (lib/line.lua)
---@field typed? string  for the help: the keys, where the first chord as it is typed doesn't say them all
---@field description? string  for the help: what it does. The second one of a pair has none

-- The help's parts, each with its keys.
---@type { title: string, [integer]: Key }[]
local PARTS = {
    {
        title = "Actions, on the preset or build folder in use",
        { "C", run = actions.configure, when = notTyping, line = "actions",
          hint = function() return onlyIf(hasFolder, configures())() end,
          description = "Configure, with the changed cache variables" },
        { "Shift+C", run = actions.configureFresh, when = notTyping,
          description = "Configure from the start: the cache is deleted first. It asks" },
        { "B", run = actions.build, when = notTyping, hint = onlyIf(hasFolder, "build"), line = "actions",
          description = "Build, after a configure where there was none" },
        { "T", run = actions.test, when = notTyping, hint = onlyIf(hasFolder, "test"), line = "actions",
          description = "Build and run the tests that the options let through" },
        { "Shift+T", run = actions.testFailed, when = notTyping, hint = onlyIf(failed, "failed again"),
          line = "more", description = "Run only the tests that failed the last time" },
        { "I", run = actions.install, when = notTyping, hint = onlyIf(hasFolder, "install"), line = "more",
          description = "Install: asks where to" },
        { "P", run = actions.package, when = notTyping, hint = onlyIf(hasPackages, "package"), line = "more",
          description = "Make the packages" },
        { "X", run = actions.clean, when = notTyping, description = "Clean: delete what was built. It asks" },
        { "S", run = work.stop, when = notTyping, hint = stops, line = "now",
          description = "Stop what runs, with all that it started" },
        { "O", run = actions.options, when = notTyping, hint = "options", line = "options",
          description = "Options: jobs, configuration, clean first, verbose, which tests" },
        { "Y", run = actions.copyCommand, when = notTyping, hint = "copy command", line = "copy",
          description = "Copy the command that shows above the keys" },
    },
    {
        title = "Presets",
        { "Enter", when = function() return false end, description = "Run the preset: configure, build, test, "
            .. "package or the whole workflow; take the build folder into use" },
        { "Space", run = presets.use, when = onPresets, hint = onlyIf(uses, "use"), line = "own",
          description = "Take it into use without running it" },
        { "N", run = new_folder.open, when = onPresets, hint = onlyIf(onPresets, "new build folder"), line = "own",
          description = "New build folder without a preset: generator, build type, variables" },
        { "D", run = deleting.start, when = onPresets,
          hint = onlyIf(function() return onPresets() and deleting.folder() ~= nil end, "delete folder"),
          line = "others", description = "Delete the build folder of the selected line. It asks" },
    },
    {
        title = "Targets",
        { "Space", run = targets.marks.toggle, when = onTargets, hint = onlyIf(isMarkable, "mark"), line = "own",
          description = "Mark targets; Enter builds the marked ones, or else the selected one" },
        { "R", run = targets.run, when = onTargets, line = "own",
          hint = onlyIf(function() return targets.program() ~= nil end, "run"),
          description = "Build the program and run it" },
        { "Shift+R", run = actions.arguments, when = onTargets,
          hint = onlyIf(function() return targets.program() ~= nil end, "with arguments"), line = "others",
          description = "Run it with arguments" },
    },
    {
        title = "Tests",
        { "Space", run = tests.marks.toggle, when = onTests, hint = onlyIf(isMarkable, "mark"), line = "own",
          description = "Mark tests; Enter runs the marked ones, or else the selected one" },
        { "L", run = tests.askLabel, when = onTests, hint = onlyIf(onTests, "label"), line = "own",
          description = "Choose a label: t runs only the tests that have it" },
    },
    {
        title = "Cache",
        { "E", run = cache.edit, when = onCache, typed = "Enter, e",
          description = "Change the variable; ON and OFF switch at once. The next configure (c) applies it" },
        { "U", run = cache.unset, when = onCache, hint = onlyIf(onCache, "unset"), line = "own",
          description = "Take the variable out of the cache" },
        { "R", run = cache.revert, when = onCache, hint = onlyIf(cache.isChanged, "revert"), line = "own",
          description = "Forget the change" },
        { "N", run = cache.add, when = onCache, hint = onlyIf(onCache, "new"), line = "others",
          description = "New variable" },
        { "A", run = cache.toggleAdvanced, when = onCache, line = "others",
          hint = onlyIf(onCache, "advanced"), description = "Show the advanced ones too, or hide them" },
    },
    {
        title = "Output",
        { "N", run = toProblem(1), when = onOutput, hint = function() return hasProblems() and "next problem" end,
          line = "enter", typed = "n N", description = "Next and previous error or warning" },
        { "Shift+N", run = toProblem(-1), when = onOutput },
        { "RightBracket", run = step(1), when = notTyping, typed = "] [",
          hint = function() return s.view == "output" and "next output" end, line = "own",
          description = "The last output of the other actions" },
        { "LeftBracket", run = step(-1), when = notTyping },
        { "LeftArrow", "H", run = sideways(-SIDEWAYS), when = onOutput, hint = "sideways", line = "sideways",
          typed = "\u{2190} \u{2192}, h l", description = "Sideways in long lines" },
        { "RightArrow", "L", run = sideways(SIDEWAYS), when = onOutput, hint = "sideways", line = "sideways" },
        { "Shift+Y", run = actions.copyProblem, when = onOutput, description = "Copy the selected error or warning" },
    },
    {
        title = "Moving",
        { "UpArrow", "K", run = cursor("move", -1), when = notTyping, hint = moves, line = "move",
          typed = "\u{2191} \u{2193}, k j", description = "Up and down" },
        { "DownArrow", "J", run = cursor("move", 1), when = notTyping, hint = moves, line = "move" },
        -- The search field takes these itself.
        { "UpArrow", when = typing, hint = "move", line = "typed" },
        { "DownArrow", when = typing, hint = "move", line = "typed" },
        { "Enter", when = typing, hint = "to the list", line = "enter" },
        { "Escape", when = typing, hint = "end search", line = "back" },
        { "PageUp", run = cursor("page", -1), typed = "PgUp PgDn", description = "A screen up and down" },
        { "PageDown", run = cursor("page", 1) },
        { "Home", run = cursor "first", when = notTyping, typed = "Home End", description = "First and last" },
        { "End", run = cursor "last", when = notTyping },
        { "Enter", "KeypadEnter", run = actions.enter, hint = enters, line = "enter",
          description = "Do what the line above the keys says; go to the line of an error" },
        { "Escape", run = actions.back, hint = backs, line = "back",
          description = "One step back; from the output to the view it was opened from" },
        { "Tab", run = part(1), when = notTyping, hint = "next part", line = "part", typed = "Tab Shift+Tab",
          description = "Next and previous part: the list, its details" },
        { "Shift+Tab", run = part(-1), when = notTyping },
        { "Slash", run = actions.search, when = notTyping, hint = searches, line = "search",
          description = "Search the list" },
    },
    {
        title = "Anywhere",
        { "F2", run = show "presets", typed = "F2 F3 F4", description = "Presets, Targets, Tests" },
        { "F3", run = show "targets" },
        { "F4", run = show "tests" },
        { "F7", run = show "cache", typed = "F7 F8", description = "Cache, Output" },
        { "F8", run = show "output" },
        { "1", run = show "presets", when = notTyping, typed = "1 2 3 4 5", description = "The same five views" },
        { "2", run = show "targets", when = notTyping },
        { "3", run = show "tests", when = notTyping },
        { "4", run = show "cache", when = notTyping },
        { "5", run = show "output", when = notTyping },
        { "F5", run = actions.reload, hint = "reload", line = "reload", description = "Read everything again" },
        { "Shift+Slash", run = help.show, when = notTyping, hint = "help", line = "help", typed = "? F1",
          description = "This help" },
        { "F1", run = help.show },
        { "F6", run = look.switchTheme, inBoxes = true, hint = themes, line = "theme", description = "Light or dark" },
        { "Ctrl+Q", "Ctrl+C", run = quitting.start, inBoxes = true, hint = "quit", line = "quit",
          typed = "Ctrl+Q, Ctrl+C", description = "Quit. It asks while something runs" },
    },
}
help.parts = PARTS

local M = {}

--- Every key, in the order of the help.
---@type Key[]
M.all = {}
for _, keys in ipairs(PARTS) do table.move(keys, 1, #keys, #M.all + 1, M.all) end

return M
