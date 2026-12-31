-- The box of a new build folder.
local box = require "lib.box"
local line = require "lib.line"
local look = require "lib.look"
local new_folder = require "lib.new_folder"
local box_command = require "views.box_command"
local dialog = require "views.dialog"

local s = new_folder.state

local function close() box.close "folder" end

return dialog("folder", {
    title = "New build folder", spacing = 0,
    Shortcut { "Tab", hint = "next", priority = line.priority "next" }, -- the fields'
    TextField { id = "folderPath", label = "Folder", text = bind(s, "path"), width = "fill",
                onAccepted = new_folder.accept, onCanceled = close },
    ComboBox { id = "folderGenerator", label = "Generator", options = new_folder.generators,
               value = bind(s, "generator"), width = "fill" },
    ComboBox { id = "folderPlatform", label = "Platform", options = new_folder.platforms, value = bind(s, "platform"),
               width = "fill", visible = new_folder.hasPlatforms },
    ComboBox { id = "folderBuildType", label = "Build type", options = new_folder.BUILD_TYPES,
               value = bind(s, "buildType"), width = "fill", visible = new_folder.hasBuildType },
    TextField { id = "folderDefine", label = "Cache variables", placeholderText = "NAME=value OTHER=\"two words\"",
                text = bind(s, "define"), width = "fill", onAccepted = new_folder.accept, onCanceled = close },
    Text { text = new_folder.problem, color = "warning", width = "fill",
           visible = function() return new_folder.problem() ~= "" end },
    Spacer { height = look.ROW, visible = look.roomy },
    box_command(new_folder.command),
    actions = {
        Button { "Cancel", variant = "text", onClicked = close },
        Button { "Configure", id = "folderButton", onClicked = new_folder.accept },
    },
})
