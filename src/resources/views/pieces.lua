-- What the lists' lines are made of.
local cells = require "lib.cells"
local look = require "lib.look"

local M = {}

--- The mark at the left of a list's current line.
function M.cursor(isCurrent)
    return Text { text = function() return isCurrent() and "\u{258C}" or "" end, width = look.COLUMN,
                  color = "primary" }
end

--- A sign in one column while `shows()`: of what is in use, of a marked row.
function M.sign(sign, shows)
    return Text { text = function() return shows() and sign or "" end, width = look.COLUMN, color = "primary" }
end

--- `text()` cut to `columns()`, its start first.
function M.cut(text, columns, props)
    props.text = function() return cells.firstPart(cells.clean(text()), math.max(1, columns())) end
    props.width = function() return math.max(1, columns()) * look.COLUMN end
    return Text(props)
end

--- A group's heading: a `header` row.
function M.heading(header)
    return Row {
        spacing = look.COLUMN,
        Spacer { width = 0 },
        Text { header.header, style = "titleSmall", color = "onSurfaceVariant" },
        Text { tostring(header.count), color = "outline" },
    }
end

return M
