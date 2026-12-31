-- The tests of the build folder in use, and how they went.
local app = require "lib.app"
local cursor = require "lib.cursor"
local format = require "lib.format"
local kept = require "lib.kept"
local loader = require "lib.loader"
local marks = require "lib.marks"
local memo = require "lib.memo"
local project = require "lib.project"
local question = require "lib.question"
local requests = require "lib.requests"
local work = require "lib.work"

local MOST_OUTPUT = 2000 -- lines of a test's output that show

local M = {}

local live = state { runs = {} } -- by name: how it went in the run that goes on, before the list is read again

M.tests = loader.new {
    key = function()
        local build = project.build(kept.state.folder)
        if app.state.view ~= "tests" or not build or not build.tests then return nil end
        return kept.state.folder .. "\0" .. project.configNow()
    end,
    ask = function() return cmake:tests(kept.state.folder, project.configNow()) end,
    done = function() live.runs = {} end,
}

connect(cmake, "onTestEnded", function(run)
    local runs = {}
    for name, one in pairs(raw(live).runs) do runs[name] = one end
    runs[run.name] = run
    live.runs = runs
end)

function M.all() return M.tests.value or {} end

M.rows = memo(function() return M.tests.value, app.search.tests end, function()
    local out = {}
    for _, test in ipairs(M.all()) do
        if app.matches("tests", test.name .. " " .. table.concat(test.labels, " ")) then out[#out + 1] = test end
    end
    return out
end)

M.cursor = cursor.row(M.rows, function(item) return item.name end)
M.marks = marks.new(M.cursor, function() return M.tests.valueKey end)

--- How a test went: { result, seconds }.
function M.runOf(test) return live.runs[test.name] or test end

--- How many tests went each way: { passed = 2, failed = 1, ... }.
function M.counts()
    local out = { passed = 0, failed = 0, skipped = 0, notRun = 0, unknown = 0 }
    for _, test in ipairs(M.all()) do
        local result = M.runOf(test).result
        out[result] = out[result] + 1
    end
    return out
end

--- What Enter does (lib/actions.lua): runs the marked tests, or the selected one.
---@return Main?
function M.main()
    local names = M.marks.names()
    if #names == 0 then return nil end
    local wanted = requests.test(project.place(), { tests = names })
    return { hint = "run", requests = wanted, run = function() work.start("test", wanted) end }
end

--- Asks for a label: only tests with it are run by `t` then.
function M.askLabel()
    local seen, labels = {}, {}
    for _, test in ipairs(M.all()) do
        for _, label in ipairs(test.labels) do
            if not seen[label] then labels[#labels + 1], seen[label] = label, true end
        end
    end
    if #labels == 0 then return snackbar "The tests have no labels" end
    table.sort(labels)
    table.insert(labels, 1, "All tests")
    local chosen = 1
    for i, label in ipairs(labels) do
        if i > 1 and "^" .. label .. "$" == kept.state.label then chosen = i end
    end
    question.ask {
        title = "Tests with a label", text = "Which tests t runs. The options (o) have it too.", choices = labels,
        chosen = chosen, first = 1,
        answers = { { text = "Use", run = function(choice)
            kept.state.label = choice > 1 and "^" .. labels[choice] .. "$" or ""
        end } },
    }
end

M.WORDS = {
    passed = "passed", failed = "failed", skipped = "skipped", notRun = "not run", unknown = "",
}

M.details = memo(function()
    local test = M.cursor.item()
    return test, test and M.runOf(test)
end, function(test, run)
    if not test then return {} end
    local rows = { { title = test.name } }
    local function add(label, value)
        if value ~= "" then rows[#rows + 1] = { label = label, value = value } end
    end
    add("Last run", run.result ~= "unknown" and M.WORDS[run.result] .. ", " .. format.took(run.seconds) or "never")
    if test.disabled then add("Disabled", "yes") end
    add("Labels", table.concat(test.labels, ", "))
    add("Command", test.command)
    add("Runs in", test.folder)
    if test.output ~= "" then
        rows[#rows + 1] = { heading = "Output" }
        local count = 0
        for line in test.output:gmatch "([^\n]*)\n" do
            count = count + 1
            if count > MOST_OUTPUT then
                rows[#rows + 1] = { text = "The rest is in Testing/Temporary/LastTest.log", color = "warning" }
                break
            end
            rows[#rows + 1] = { text = line }
        end
    end
    return rows
end)

return M
