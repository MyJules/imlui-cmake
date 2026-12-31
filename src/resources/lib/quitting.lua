-- Quitting: at once, or while something runs after a question, as it is stopped then.
local app = require "lib.app"
local box = require "lib.box"
local question = require "lib.question"
local work = require "lib.work"

local s = state { asking = false }
local M = {}

function M.start()
    if not work.isRunning() or s.asking and box.isOpen "question" then return quit() end
    s.asking = true
    question.ask {
        title = "Quit?", text = work.doing() .. " goes on. Quitting stops it.", first = 1,
        answers = { { text = "Stop it and quit", run = function() quit() end } },
    }
end

watch(app.state, "box", function(open) if open ~= "question" then s.asking = false end end)

return M
