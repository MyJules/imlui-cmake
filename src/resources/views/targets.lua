-- The targets of the build folder in use.
local look = require "lib.look"
local kept = require "lib.kept"
local project = require "lib.project"
local targets = require "lib.targets"
local app = require "lib.app"
local details = require "views.details"
local pane = require "views.pane"
local pieces = require "views.pieces"
local row = require "views.row"

local list = { view = "targets", part = "list", cursor = targets.cursor }

local TYPE = 17 -- columns
local WIDE = 70 -- columns of a list with room for the folder
local function width() return look.width("targets", "list") end

return {
    pane {
        view = "targets", part = "list", cursor = targets.cursor, loader = targets.targets, itemHeight = look.ROW,
        model = targets.rows, search = "Names, types and folders",
        delegate = function(target, index)
            return row(list, index, {
                pieces.sign("+", function() return targets.marks.isMarked(target.name) end),
                Text { target.name, width = "fill", style = target.runs and "titleSmall" or nil },
                Text { target.type, width = TYPE * look.COLUMN,
                       color = target.runs and look.special or "onSurfaceVariant" },
                Text { target.folder, width = function() return width() // 3 * look.COLUMN end,
                       color = "onSurfaceVariant", visible = function() return width() >= WIDE end },
            })
        end,
        title = function() return "Targets" end,
        note = function() return #targets.rows() > 0 and tostring(#targets.rows()) or "" end,
        message = function()
            if #targets.rows() > 0 then return nil end
            if kept.state.folder == "" then return "No build folder yet", "Choose a preset in Presets (F2)." end
            if app.search.targets ~= "" then return "No match", "Esc ends the search." end
            local build = project.build(kept.state.folder)
            if not build or not build.configured then
                return "Not configured yet", "c configures; then the targets show."
            end
            if targets.targets.value and targets.targets.value.known then return "The project has no targets", "" end
            return "The targets aren't known yet", "cmake tells them when it configures: c does it."
        end,
    },
    details("targets", "Target"),
}
