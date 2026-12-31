-- The output that shows: the last one of an action.
local app = require "lib.app"
local cursor = require "lib.cursor"
local look = require "lib.look"

local ORDER = { "configure", "build", "clean", "test", "install", "package", "workflow", "run" }

local s = state { action = "", left = 0, line = 0 } -- the first column that shows; the id of the marked line
local M = { state = s }

--- { doing, noun } of an action, for titles.
M.NAMES = {
    configure = { "Configuring", "Configure" }, build = { "Building", "Build" }, clean = { "Cleaning", "Clean" },
    test = { "Testing", "Tests" }, install = { "Installing", "Install" }, package = { "Packaging", "Package" },
    workflow = { "Running the workflow", "Workflow" }, run = { "Running the program", "Program" },
}

local NOTHING = {}
function M.lines() return s.action ~= "" and cmake:lines(s.action) or NOTHING end
function M.problems() return s.action ~= "" and cmake:problems(s.action) or NOTHING end

M.linesCursor = cursor.view(function() return #M.lines() end)
M.problemsCursor = cursor.row(M.problems)

--- How many lines at the start were too many to keep.
function M.dropped()
    local first = M.lines()[1]
    return first and first.id - 1 or 0
end

function M.show(action) s.action, s.left, s.line = action, 0, 0 end

--- The output of the next action that has one, or of the one before with `by` -1.
function M.step(by)
    local at = 1
    for i, action in ipairs(ORDER) do
        if action == s.action then at = i end
    end
    for i = 1, #ORDER do
        local action = ORDER[(at - 1 + by * i) % #ORDER + 1]
        if #cmake:lines(action) > 0 then
            if action ~= s.action then M.show(action) end
            return app.show "output"
        end
    end
end

function M.sideways(by) s.left = math.max(0, s.left + by) end

--- Shows the line of the selected problem.
function M.openProblem()
    local problem = M.problemsCursor.item()
    if not problem then return end
    if not look.isWide() then app.toPart("output", "lines") end
    s.line, s.left = problem.line, 0
    local index = problem.line - M.dropped()
    if index < 1 then return snackbar "Its line is among those that were too many to keep" end
    if M.linesCursor.list then M.linesCursor.list:positionViewAtIndex(index, "center") end
end

--- To the next problem, or the one before with `by` -1.
function M.stepProblem(by)
    local count = #M.problems()
    if count == 0 then return snackbar "No errors and no warnings" end
    local c = M.problemsCursor
    if s.line > 0 then c.to((c.index - 1 + by) % count + 1) else c.to(by > 0 and 1 or count) end
    M.openProblem()
end

--- The selected problem as text: "src/a.cpp:12: no x here", and what more there is of a compiler's crash.
function M.problemText()
    local problem = M.problemsCursor.item()
    if not problem then return "" end
    local place = problem.file
    if problem.row > 0 then place = place .. ":" .. problem.row end
    return (place ~= "" and place .. ": " or "") .. problem.text ..
        (problem.details ~= "" and "\n" .. problem.details or "")
end

return M
