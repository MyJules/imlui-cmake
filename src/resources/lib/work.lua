-- Runs commands: one action at a time. Its output shows, and then all that it may have changed is read again.
local app = require "lib.app"
local box = require "lib.box"
local edits = require "lib.edits"
local format = require "lib.format"
local kept = require "lib.kept"
local loader = require "lib.loader"
local output = require "lib.output"
local problem = require "lib.problem"
local project = require "lib.project"

local TICK = 1000 -- ms: how often the time that has passed shows

local s = state { action = "", command = "", began = 0, seconds = 0, stopping = false }
local M = { state = s }

function M.isRunning() return s.action ~= "" end
--- "Building", "" for nothing.
function M.doing() return s.action ~= "" and output.NAMES[s.action][1] or "" end

--- Whether nothing new may start now, which is said then.
function M.isTaken()
    if not M.isRunning() then return false end
    snackbar(("%s: wait for it, or stop it with s"):format(M.doing()))
    return true
end

local function tick()
    if not M.isRunning() then return end
    s.seconds = math.floor(ui.time() - s.began)
    setTimeout(tick, TICK)
end

-- Notes how each of the commands went. Those after one that failed didn't run.
local function note(requests, outcome)
    for _, request in ipairs(requests) do
        local failed = outcome.failed ~= "" and cmake:commandLine({ request }) == outcome.failed
        kept.put("results", request.folder .. " " .. request.action, {
            passed = not failed, stopped = failed and outcome.stopped, time = os.time(),
            preset = request.preset,
        })
        if request.action == "configure" and not failed and request.folder == kept.state.folder then edits.clear() end
        if failed then return end
    end
end

--- "Build failed after 3.2 s: 2 errors".
function M.said(action, outcome)
    local how = outcome.stopped and "was stopped after" or outcome.passed and "passed in" or "failed after"
    local problems = format.problems(outcome.errors, outcome.warnings)
    return ("%s %s %s%s"):format(output.NAMES[action][2], how, format.took(outcome.seconds),
        problems ~= "" and ": " .. problems or "")
end

-- Of each action, since the app was started: how it went the last time, and its commands.
M.outcomes, M.commands = state {}, state {}

--- Runs the commands `requests` for `action`, and shows their output.
---@param o? { done: fun(outcome: any) }
function M.start(action, requests, o)
    if M.isTaken() then return end
    if project.problem() ~= "" then return snackbar(project.problem()) end
    output.show(action)
    app.toPart("output", "lines")
    M.outcomes[action] = nil
    s.action, s.command, s.stopping = action, cmake:commandLine(requests), false
    M.commands[action] = s.command
    s.began, s.seconds = ui.time(), 0
    setTimeout(tick, TICK)
    local function finish()
        s.action = ""
        loader.reloadAll()
    end
    cmake:run(action, requests):next(function(outcome)
        M.outcomes[action] = outcome
        note(requests, outcome)
        finish()
        local isShown = app.state.view == "output" and output.state.action == action and not box.isAnyOpen()
        if not isShown then snackbar(M.said(action, outcome)) end
        if o and o.done then o.done(outcome) end
    end, function(message)
        finish()
        problem.show("It didn't run", tostring(message))
    end)
end

function M.stop()
    if not M.isRunning() then return end
    s.stopping = true
    cmake:stop()
end

return M
