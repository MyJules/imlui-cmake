-- A question in a box.
local box = require "lib.box"

local M = state { title = "", text = "", choices = {}, chosen = 1, answers = {} }

---@class Answer
---@field text string
---@field run fun(choice: integer)

---@class Question
---@field title string
---@field text string
---@field answers Answer[]  one or two, beside Cancel
---@field first? integer  the answer that Enter takes; nil: Cancel
---@field choices? string[]  what to choose one of
---@field chosen? integer  the choice at the start

---@param q Question
function M.ask(q)
    M.title, M.text, M.answers = q.title, q.text, q.answers
    M.choices, M.chosen = q.choices or {}, q.chosen or 1
    box.open "question"
    local first = { questionAnswer1, questionAnswer2 }
    (first[q.first] or questionCancel):focus()
end

function M.answer(i)
    box.close "question"
    M.answers[i].run(M.chosen)
end

return M
