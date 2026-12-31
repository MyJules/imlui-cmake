-- The box of a cache variable: its new value; of a new one its name too.
local box = require "lib.box"
local cache = require "lib.cache"
local cells = require "lib.cells"
local line = require "lib.line"
local look = require "lib.look"
local dialog = require "views.dialog"

local s = cache.editing

local function hasChoices() return s.entry and #s.entry.choices > 0 end
local function help() return s.entry and cells.clean(s.entry.help) or "" end

local function close() box.close "edit" end

return dialog("edit", {
    title = function() return s.entry and s.entry.name or "New cache variable" end, spacing = 0,
    Shortcut { "Tab", hint = "next", priority = line.priority "next" },
    Text { text = help, wrap = true, width = "fill", color = "onSurfaceVariant",
           visible = function() return help() ~= "" and look.roomy() end },
    TextField { id = "editName", label = "Name", text = bind(s, "name"), width = "fill",
                onAccepted = cache.accept, onCanceled = close,
                visible = function() return not s.entry end },
    ComboBox { id = "editChoice", label = "Choices", width = "fill", visible = hasChoices, value = bind(s, "value"),
               options = function() return hasChoices() and s.entry.choices or {} end },
    TextField { id = "editValue", label = "Value", text = bind(s, "value"), width = "fill",
                onAccepted = cache.accept, onCanceled = close },
    Text { "It is applied by the next configure (c).", color = "onSurfaceVariant" },
    actions = {
        Button { "Cancel", variant = "text", onClicked = close },
        Button { "OK", id = "editButton", onClicked = cache.accept },
    },
})
