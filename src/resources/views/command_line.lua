-- The line above the keys: the command that runs and how far it is, or the one that Enter would run.
local actions = require "lib.actions"
local cells = require "lib.cells"
local format = require "lib.format"
local look = require "lib.look"
local work = require "lib.work"

local function spans()
    local before = ""
    if work.isRunning() then
        local progress = cmake.progress ~= "" and " " .. cmake.progress or ""
        before = (" %s%s, %s "):format(work.state.stopping and "Stopping" or work.doing(), progress,
            format.took(work.state.seconds):gsub("%.0", ""))
    end
    local command = actions.command()
    if command == "" then return { { before, color = "warning" } } end
    local room = look.columns() - cells.width(before) - 3
    return {
        { before, color = "warning" },
        { " $ ", color = "outline" },
        { cells.firstPart(cells.clean(command), math.max(8, room)), color = "onSurfaceVariant" },
    }
end

return Text { id = "commandLine", spans = spans, width = "fill", height = look.ROW }
