-- The project and the views; below them what is in use, and how its actions went.
local app = require "lib.app"
local cells = require "lib.cells"
local look = require "lib.look"
local project = require "lib.project"

local s = app.state

local NARROW = 72 -- columns: below it the tabs are their keys alone
local GAP = 2 -- columns between the header's parts
local TABS = { -- { key, title, view }
    { "F2", "Presets", "presets" }, { "F3", "Targets", "targets" }, { "F4", "Tests", "tests" },
    { "F7", "Cache", "cache" }, { "F8", "Output", "output" },
}
local RESULTS = { "configure", "build", "test", "package", "install" }

local function isNarrow() return look.columns() < NARROW end

local function tab(key, title, view)
    local function on() return s.view == view end
    return Row {
        spacing = look.COLUMN, onPressedChanged = function(_, pressed) if pressed then app.show(view) end end,
        Text { key, color = function() return on() and isNarrow() and "primary" or "onSurfaceVariant" end },
        Text { title, color = function() return on() and "primary" or "onSurface" end,
               style = function() return on() and "titleSmall" or "bodyMedium" end,
               visible = function() return not isNarrow() end },
    }
end

local tabs = {
    spacing = GAP * look.COLUMN,
    Text { width = "fill", style = "titleSmall", text = function()
        local info = project.info.value
        return " " .. (info and cells.clean(info.name) or "")
    end },
}
for _, each in ipairs(TABS) do tabs[#tabs + 1] = tab(table.unpack(each)) end
tabs[#tabs + 1] = Spacer { width = 0 }

-- "debug  build/debug  Ninja Debug  configure ok  build failed".
local function used()
    local place = project.place()
    if place.folder == "" then
        return { { project.problem() == "" and project.folders.value and " No build folder yet" or "",
                   color = "onSurfaceVariant" } }
    end
    local build = project.build(place.folder)
    local spans = { { " " .. (place.preset and place.preset.name or place.folder), color = "primary", bold = true } }
    local function add(text, color)
        if text ~= "" then spans[#spans + 1] = { "  " .. text, color = color or "onSurfaceVariant" } end
    end
    if place.preset and not isNarrow() then add(place.folder) end
    local config = project.configNow()
    if build and build.configured then
        add(build.generator .. " " .. (config ~= "" and config or build.buildType))
    end
    if not build or not build.generated then add(build and build.configured and "" or "not configured", "warning") end
    for _, action in ipairs(RESULTS) do
        local result = build and build.exists and project.result(place.folder, action)
        if result then
            add(action)
            local word = result.stopped and "stopped" or result.passed and "ok" or "failed"
            local color = result.stopped and "warning" or result.passed and "success" or look.bad()
            spans[#spans + 1] = { " " .. word, color = color }
        end
    end
    return spans
end

return Column { spacing = 0, Row(tabs), Text { spans = used, width = "fill" } }
