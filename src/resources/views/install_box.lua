-- The box of an install: where to, and what of it.
local box = require "lib.box"
local kept = require "lib.kept"
local line = require "lib.line"
local look = require "lib.look"
local project = require "lib.project"
local requests = require "lib.requests"
local targets = require "lib.targets"
local work = require "lib.work"
local box_command = require "views.box_command"
local dialog = require "views.dialog"

local s = kept.state

local function wanted() return requests.install(project.place()) end
local function close() box.close "install" end
local function install()
    close()
    work.start("install", wanted())
end

local function default()
    local build = project.build(s.folder)
    return build and build.prefix or ""
end

local function components()
    local out = { { "Everything", value = "" } }
    for _, component in ipairs(targets.components()) do out[#out + 1] = component end
    return out
end

return dialog("install", {
    title = "Install", spacing = 0,
    Shortcut { "Tab", hint = "next", priority = line.priority "next" },
    Text { text = function()
        local to = s.prefix ~= "" and s.prefix or default()
        return to ~= "" and "Writes files to " .. to or "Writes files to the project's install folder"
    end, wrap = true, width = "fill", color = "warning" },
    TextField { id = "installPrefix", label = "Folder", text = bind(s, "prefix"), width = "fill",
                placeholderText = default, onAccepted = install, onCanceled = close },
    ComboBox { label = "Component", options = components, value = bind(s, "component"), width = "fill",
               visible = function() return #components() > 1 end },
    Checkbox { "Strip the programs", checked = bind(s, "strip") },
    Spacer { height = look.ROW, visible = look.roomy },
    box_command(function() return box.isOpen "install" and cmake:commandLine(wanted()) or "" end),
    actions = {
        Button { "Cancel", variant = "text", onClicked = close },
        Button { "Install", id = "installButton", onClicked = install },
    },
})
