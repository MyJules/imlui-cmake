-- The command that a box's button runs, as text in the box.
local cells = require "lib.cells"
local look = require "lib.look"

---@param command fun(): string
return function(command)
    return Text {
        text = function() return command() ~= "" and "$ " .. cells.clean(command()) or "" end, wrap = true,
        width = "fill", color = "onSurfaceVariant", visible = function() return command() ~= "" and look.roomy() end,
    }
end
