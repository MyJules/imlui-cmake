-- The output of an action, and the errors and warnings in it.
local cells = require "lib.cells"
local format = require "lib.format"
local look = require "lib.look"
local output = require "lib.output"
local work = require "lib.work"
local pane = require "views.pane"
local row = require "views.row"

local problems = { view = "output", part = "problems", cursor = output.problemsCursor }

local COLORS = {
    command = "primary", error = look.bad, warning = "warning", note = look.special, good = "success",
}
local function colorOf(mark)
    local color = COLORS[mark]
    return type(color) == "function" and color() or color
end

local function title()
    local action = output.state.action
    if action == "" then return "Output" end
    if work.state.action == action then return work.doing() .. "..." end
    local outcome = work.outcomes[action]
    return outcome and work.said(action, outcome) or output.NAMES[action][2]
end

return {
    pane {
        view = "output", part = "lines", cursor = output.linesCursor, itemHeight = look.ROW, followBottom = true,
        model = output.lines,
        delegate = function(line)
            return Row {
                spacing = 0,
                Text { text = function() return output.state.line == line.id and "\u{258C}" or "" end,
                       width = look.COLUMN, color = "primary" },
                Text {
                    text = function() return cells.from(cells.clean(line.text), output.state.left) end,
                    width = "fill", color = function() return colorOf(line.mark) end,
                    style = line.mark == "command" and "titleSmall" or nil,
                },
            }
        end,
        title = title,
        note = function()
            local dropped = output.dropped()
            return dropped > 0 and ("the first %s left out"):format(format.count(dropped, "line")) or ""
        end,
        message = function()
            if #output.lines() > 0 then return nil end
            return "No output yet", "What an action prints shows here, and is kept until it runs again."
        end,
    },
    pane {
        view = "output", part = "problems", cursor = output.problemsCursor, itemHeight = look.ROW,
        model = output.problems,
        delegate = function(problem, index)
            local place = problem.file:match "[^/\\]*$"
            if problem.row > 0 then place = place .. ":" .. problem.row end
            return row(problems, index, {
                Text { problem.error and "E" or "W", width = look.COLUMN, style = "titleSmall",
                       color = problem.error and look.bad or "warning" },
                Text { place, color = look.special, visible = place ~= "" },
                Text { cells.clean(problem.text), width = "fill" },
            })
        end,
        title = function() return "Errors and warnings" end,
        note = function()
            local count = #output.problems()
            if count == 0 then return "" end
            local outcome = work.outcomes[output.state.action]
            local all = outcome and outcome.errors + outcome.warnings or 0
            return all > count and ("the first %d of %d"):format(count, all) or tostring(count)
        end,
        message = function()
            if #output.problems() > 0 then return nil end
            return "None", ""
        end,
    },
}
