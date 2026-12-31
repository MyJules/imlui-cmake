-- The second part of a view with a list: what is known of the selected row, as `details()` of lib/<view>.lua has it:
-- { title }, { heading }, { text } or { label, value }, the last two with a `color`.
local actions = require "lib.actions"
local cells = require "lib.cells"
local look = require "lib.look"
local pane = require "views.pane"

local LABEL = 18 -- columns; a longer one takes what it needs

---@param view string
---@param title string
return function(view, title)
    local list = actions.LISTS[view]
    local function width() return look.width(view, "details") - 2 end
    local function text(value, color, style, taken)
        return Text { cells.clean(value), wrap = true, color = color, style = style,
                      width = function() return math.max(8, width() - taken) * look.COLUMN end }
    end
    return pane {
        view = view, part = "details", cursor = actions.details[view], model = list.details,
        title = function() return title end,
        note = function() return "" end,
        message = function()
            if #list.details() == 0 then return "", "" end
            return nil
        end,
        delegate = function(row)
            local content
            if row.title then
                content = text(row.title, nil, "titleMedium", 0)
            elseif row.heading then
                content = text(row.heading, "onSurfaceVariant", "titleSmall", 0)
            elseif row.text then
                content = text(row.text, row.color, nil, 0)
            else
                local taken = math.max(LABEL, cells.width(row.label) + 1)
                content = Row {
                    spacing = 0, align = "start",
                    Text { row.label, width = taken * look.COLUMN, color = "onSurfaceVariant" },
                    text(row.value, row.color, nil, taken),
                }
            end
            return Row { spacing = 0, align = "start", Spacer { width = look.COLUMN }, content }
        end,
    }
end
