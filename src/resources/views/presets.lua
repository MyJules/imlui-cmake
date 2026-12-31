-- The presets of all kinds and the build folders.
local format = require "lib.format"
local look = require "lib.look"
local presets = require "lib.presets"
local project = require "lib.project"
local details = require "views.details"
local pane = require "views.pane"
local pieces = require "views.pieces"
local row = require "views.row"

local list = { view = "presets", part = "list", cursor = presets.cursor }

local STATE = 14 -- columns
local WIDE = 64 -- columns of a list with room for the display names

local function width() return look.width("presets", "list") end
local function isWide() return width() >= WIDE end

-- How the last action of a preset's kind went, or whether its build folder is configured.
local function stateOf(item)
    local path = item.folder and item.folder.path or project.placeOf(item.preset).folder
    local result = item.preset and project.result(path, item.preset.kind)
    if result and result.preset ~= item.preset.name then result = nil end -- another one's
    if item.preset and not item.preset.available then return "can't be used", "outline" end
    local build = project.build(path)
    if result and build and build.exists then
        if result.stopped then return "stopped", "warning" end
        return result.passed and "ok" or "failed", result.passed and "success" or look.bad()
    end
    if item.preset and item.preset.kind ~= "configure" then return "", nil end
    if build and build.generated then return format.ago(build.time), "onSurfaceVariant" end
    if build and build.configured then return "failed", look.bad() end
    return item.folder and "not configured" or "", "onSurfaceVariant"
end

local function note(item)
    if item.folder then
        return item.folder.generator .. (item.folder.buildType ~= "" and " " .. item.folder.buildType or "")
    end
    local preset = item.preset
    if preset.displayName ~= "" then return preset.displayName end
    return preset.kind ~= "configure" and preset.configurePreset ~= "" and "for " .. preset.configurePreset or ""
end

return {
    pane {
        view = "presets", part = "list", cursor = presets.cursor, loader = project.presets, itemHeight = look.ROW,
        model = presets.rows, search = "Names of presets and folders",
        delegate = function(item, index)
            if item.header then return pieces.heading(item) end
            local isOff = item.preset and not item.preset.available
            return row(list, index, {
                pieces.sign("*", function() return presets.isUsed(item) end),
                Text {
                    item.preset and item.preset.name or item.folder.path,
                    width = function() return isWide() and width() * 2 // 5 * look.COLUMN or "fill" end,
                    color = function() return isOff and "outline" or presets.isUsed(item) and "primary" or nil end,
                },
                Text { note(item), width = "fill", color = isOff and "outline" or "onSurfaceVariant",
                       visible = isWide },
                Text { text = function() return (stateOf(item)) end, width = STATE * look.COLUMN, align = "end",
                       color = function() return select(2, stateOf(item)) end },
            })
        end,
        title = function() return "Presets and build folders" end,
        note = function() return "" end,
        warning = function() return project.presets.value and project.presets.value.problem or "" end,
        message = function()
            local value = project.presets.value
            if #presets.rows() > 0 then return nil end
            if value and value.problem ~= "" then return "The preset files can't be read", value.problem end
            if project.folders.pending then return "", "" end
            if project.info.value and project.info.value.hasPresets then return "No match", "Esc ends the search." end
            return "No presets and no build folder yet",
                "n makes a build folder: it asks for the generator, the build type and variables."
        end,
    },
    details("presets", "Details"),
}
