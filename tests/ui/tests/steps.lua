-- Steps the tests share (`local steps = require "steps"`).
local app = require "lib.app"
local cache = require "lib.cache"
local kept = require "lib.kept"
local project = require "lib.project"
local targets = require "lib.targets"
local tests = require "lib.tests"
local work = require "lib.work"

local M = { state = app.state, kept = kept.state }

local LOADERS = { project.info, project.presets, project.folders, project.generators, targets.targets, tests.tests,
                  cache.cache }

--- Until everything asked for is there and drawn. `timeout`: ms, for the real cmake.
function M.settle(t, timeout)
    t:frames(2)
    t:waitUntil(function()
        for _, loader in ipairs(LOADERS) do
            if loader.pending then return false end
        end
        return not work.isRunning()
    end, timeout or 5000, "cmake's answers")
    t:frames(3)
end

--- Starts at `columns` x `rows` with the presets there.
function M.start(t, columns, rows)
    t:resize((columns or 80) * 8, (rows or 24) * 16)
    M.settle(t)
end

--- Presses the keys, and waits after each one for what it asks for.
function M.press(t, ...)
    for _, key in ipairs { ... } do
        t:press(key)
        M.settle(t)
    end
end

--- Presses a key whose command is held, and waits until it has begun.
function M.begin(t, key)
    t:press(key)
    t:waitUntil(function() return work.isRunning() and #cmake:lines(work.state.action) > 1 end, 5000, "it has begun")
    t:frames(3)
end

--- The commands run since the last time: "cmake --preset debug; cmake --build --preset debug".
--- The quotes are always ", also where a shell on Linux needs '.
function M.ran()
    local out = {}
    for _, call in ipairs(fake:calls()) do
        local command = call:match "^run (.*)"
        if command then out[#out + 1] = command end
    end
    return (table.concat(out, "; "):gsub("'", '"'))
end

--- The screen's line `n`, from the end for a negative one.
function M.line(t, n)
    local lines = {}
    for line in (t:screen() .. "\n"):gmatch("(.-)\n") do lines[#lines + 1] = line end
    return lines[n < 0 and #lines + 1 + n or n]
end

--- The line above the keys.
function M.command(t) return M.line(t, -2) end

--- The line with the mark of the current row, without the mark; "" for none.
function M.current(t, list)
    return (t:screen(list):match "\u{258C}([^\n]*)" or ""):match "^%s*(.-)%s*$"
end

--- Goes to the first row of a list for which `is(item)`.
function M.to(t, cursor, is)
    cursor.find(is)
    t:frames(2)
end

--- Whether the screen says `text`.
function M.says(t, text) expect(t:screen()):contains(text) end
function M.saysNot(t, text) expect(t:screen():find(text, 1, true), text):eq(nil) end

return M
