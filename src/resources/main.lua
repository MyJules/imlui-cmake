-- A CMake project in the terminal: its presets and build folders, targets, tests, cache variables, and the output of
-- what runs. The `cmake` global is the C++ side (src/cmake/project.cppm). lib/app.lua has what shows, lib/loader.lua
-- asks cmake for it, lib/requests.lua makes the commands and lib/work.lua runs them.
ui.app { org = "imlui", app = "imlui-cmake" } -- the storage folder: before lib/look.lua reads it

local project = require "lib.project"
local screen = require "views.screen"

return ApplicationWindow {
    title = function()
        local info = project.info.value
        return info and "cmake: " .. info.name or "cmake"
    end,
    padding = 0, spacing = 0, scrollable = false,
    screen,
}
