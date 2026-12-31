-- The arguments of the selected program.
local box = require "lib.box"
local kept = require "lib.kept"
local project = require "lib.project"
local requests = require "lib.requests"
local targets = require "lib.targets"
local box_command = require "views.box_command"
local dialog = require "views.dialog"

local function name() return targets.program() and targets.program().name or "" end
local function close() box.close "arguments" end
local function run()
    close()
    targets.run()
end

return dialog("arguments", {
    title = function() return "Run " .. name() end, spacing = 0,
    TextField {
        id = "programArguments", label = "Arguments", placeholderText = "As one types them: --name \"two words\"",
        width = "fill", text = function() return kept.state.arguments[name()] or "" end,
        onTextChanged = function(_, text) kept.put("arguments", name(), text ~= "" and text or nil) end,
        onAccepted = run, onCanceled = close,
    },
    box_command(function()
        if not box.isOpen "arguments" or not targets.program() then return "" end
        return cmake:commandLine(requests.run(project.place(), targets.program()))
    end),
    actions = {
        Button { "Cancel", variant = "text", onClicked = close },
        Button { "Run", id = "runButton", onClicked = run },
    },
})
