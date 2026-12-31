-- The whole screen: the header, the view, the command, the keys, and the boxes over them.
local actions = require "lib.actions"
local all_keys = require "lib.keys"
local app = require "lib.app"
local loader = require "lib.loader"
local look = require "lib.look"
local presets_list = require "lib.presets"
local watching = require "lib.watching"

local arguments_box = require "views.arguments_box"
local cache = require "views.cache"
local command_line = require "views.command_line"
local edit_box = require "views.edit_box"
local folder_box = require "views.folder_box"
local header = require "views.header"
local help_box = require "views.help_box"
local install_box = require "views.install_box"
local keys = require "views.keys"
local options_box = require "views.options_box"
local output = require "views.output"
local presets = require "views.presets"
local problem_box = require "views.problem_box"
local question_box = require "views.question_box"
local targets = require "views.targets"
local tests = require "views.tests"

watching.start()

local shown = ""
onFrame(function() -- after the keys: what they changed is asked for at once
    loader.updateAll()
    for _, list in pairs(actions.LISTS) do list.cursor.keep() end
    presets_list.place()
    local now = app.state.view .. ("%d %d"):format(window.width, window.height)
    if now ~= shown then
        shown = now
        actions.cursor().reveal()
    end
end)

-- A view's two parts beside each other, with a line between them when both show.
local function view(parts)
    return Row {
        spacing = look.COLUMN, height = "fill", align = "start",
        parts[1], Divider { orientation = "vertical", height = "fill", visible = look.isWide }, parts[2],
    }
end
local views = {
    presets = view(presets), targets = view(targets), tests = view(tests), cache = view(cache), output = view(output),
}

local function gap() return Spacer { height = look.ROW, visible = look.roomy } end

return Column {
    height = "fill", spacing = 0,
    Column {
        height = "fill", spacing = 0,
        -- A press that nothing takes takes the keys from the search field.
        onPressedChanged = function(_, pressed) if pressed then app.state.searching = false end end,
        keys(all_keys.all),
        header,
        gap(),
        Loader { item = function() return views[app.state.view] end },
        gap(),
        command_line,
        KeyHints { width = "fill", height = look.ROW },
    },
    folder_box, options_box, install_box, edit_box, arguments_box, question_box, problem_box, help_box,
}
