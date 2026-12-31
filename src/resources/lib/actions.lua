-- What the keys and the mouse do.
local app = require "lib.app"
local box = require "lib.box"
local cache = require "lib.cache"
local cursor = require "lib.cursor"
local edits = require "lib.edits"
local kept = require "lib.kept"
local loader = require "lib.loader"
local output = require "lib.output"
local presets = require "lib.presets"
local project = require "lib.project"
local question = require "lib.question"
local requests = require "lib.requests"
local targets = require "lib.targets"
local tests = require "lib.tests"
local work = require "lib.work"

local s = app.state
local M = {}

M.LISTS = { presets = presets, targets = targets, tests = tests, cache = cache }

-- The details' cursors, which move the view.
M.details = {}
for name, list in pairs(M.LISTS) do M.details[name] = cursor.view(function() return #list.details() end) end

--- What the arrows move.
function M.cursor()
    if s.view == "output" then
        return s.output == "lines" and output.linesCursor or output.problemsCursor
    end
    return s[s.view] == "list" and M.LISTS[s.view].cursor or M.details[s.view]
end

---@class Main
---@field hint string  what Enter does, in a word
---@field run fun()
---@field requests? any[]  the commands it runs; nil for none

--- What Enter does now, nil for nothing.
---@return Main?
function M.main()
    if s.view == "output" then
        if s.output == "problems" and output.problemsCursor.item() then
            return { hint = "show", run = output.openProblem }
        end
        return nil
    end
    if s.view == "cache" then
        return cache.cursor.item() and { hint = "change", run = cache.edit } or nil
    end
    return M.LISTS[s.view].main()
end

function M.enter()
    if s.searching then
        s.searching = false
        return
    end
    local main = M.main()
    if main then main.run() end
end

-- Whether there is a build folder to work with, which is said if not.
local function hasPlace()
    if project.problem() ~= "" then return snackbar(project.problem()) and false end
    if kept.state.folder ~= "" then return true end
    snackbar "There is no build folder yet: n makes one"
    return false
end

-- An action on what is in use. `outside`: the kind of preset that may write outside of the build folder.
local function start(action, make, outside)
    return function()
        if not hasPlace() or work.isTaken() then return end
        local place = project.place()
        local wanted = make(place)
        local preset = outside and project.presetFor(place, outside)
        if not preset or preset.outside == "" then return work.start(action, wanted) end
        question.ask {
            title = "Write outside of the build folder?", first = 1,
            text = ("The preset %s writes to %s.\n\n%s"):format(preset.name, preset.outside,
                cmake:commandLine(wanted)),
            answers = { { text = "Run it", run = function() work.start(action, wanted) end } },
        }
    end
end

M.configure = start("configure", requests.configure)
M.build = start("build", requests.build, "build")
M.test = start("test", requests.test)
M.testFailed = start("test", function(place) return requests.test(place, { onlyFailed = true }) end)
M.package = start("package", requests.package, "package")

function M.configureFresh()
    if not hasPlace() or work.isTaken() then return end
    local wanted = requests.configure(project.place(), true)
    question.ask {
        title = "Configure from the start?", first = 1,
        text = ("The cache of %s is deleted first, with every value that was set in it.\n\n%s"):format(
            kept.state.folder, cmake:commandLine(wanted)),
        answers = { { text = "Configure", run = function() work.start("configure", wanted) end } },
    }
end

function M.clean()
    if not hasPlace() or work.isTaken() then return end
    local wanted = requests.clean(project.place())
    question.ask {
        title = "Clean?", first = 1,
        text = ("All that was built in %s is deleted. The next build makes it again.\n\n%s"):format(
            kept.state.folder, cmake:commandLine(wanted)),
        answers = { { text = "Clean", run = function() work.start("clean", wanted) end } },
    }
end

function M.install()
    if not hasPlace() or work.isTaken() then return end
    box.open "install"
    installPrefix:focus()
end

function M.options()
    box.open "options"
    optionJobs:focus()
end

--- The arguments of the selected program.
function M.arguments()
    if not targets.program() then return snackbar "Only a program can be run" end
    box.open "arguments"
    programArguments:focus()
end

--- The commands that show: of what runs, of what Enter would run, of the changed cache, or of what ran last.
function M.command()
    if work.isRunning() then return work.state.command end
    local main = M.main()
    if main and main.requests then return cmake:commandLine(main.requests) end
    if s.view == "cache" and edits.isAny() then return cmake:commandLine(requests.configure(project.place())) end
    if s.view == "output" then
        return work.commands[output.state.action] or ""
    end
    return ""
end

function M.copyCommand()
    local command = M.command()
    if command == "" then return snackbar "No command to copy: select what it would be for" end
    setClipboardText(command)
    snackbar "The command is copied"
end

function M.copyProblem()
    local text = output.problemText()
    if text == "" then return snackbar "No errors and no warnings" end
    setClipboardText(text)
    snackbar "The message is copied"
end

--- What Escape would go back to: a view, or what the line says of it; nil for nothing.
function M.backTo()
    if s.view ~= "output" and s[s.view] == "list" and app.search[s.view] ~= "" then return "end search" end
    if s[s.view] ~= app.PARTS[s.view][1] then return "back" end
    if s.view == "output" then return s.before end
    if s.view ~= "presets" then return "presets" end
    return nil
end

function M.endSearch()
    app.search[s.view] = ""
    s.searching = false
end

--- One step back.
function M.back()
    local to = M.backTo()
    if to == "end search" then return M.endSearch() end
    if to == "back" then return app.step(-1) end
    if to then app.show(to) end
end

function M.nextPart(by)
    app.step(by)
    M.cursor().reveal()
end

function M.search()
    if s.view == "output" then return end
    app.toPart(s.view, "list")
    s.searching = true
    ui.ids[s.view .. "Search"]:focus()
end

function M.reload() loader.reloadAll "everything" end

return M
