-- The cache variables of the build folder in use, and their changes, which the next configure makes (lib/edits.lua).
local app = require "lib.app"
local box = require "lib.box"
local cursor = require "lib.cursor"
local edits = require "lib.edits"
local kept = require "lib.kept"
local loader = require "lib.loader"
local memo = require "lib.memo"
local project = require "lib.project"

local M = {}

local s = state { advanced = false }
M.state = s

M.cache = loader.new {
    key = function()
        local folder = kept.state.folder
        return app.state.view == "cache" and project.build(folder) and folder or nil
    end,
    ask = function() return cmake:cache(kept.state.folder) end,
    done = edits.settle,
}

M.rows = memo(function() return M.cache.value, app.search.cache, s.advanced, edits.state.values end,
    function(entries, _, advanced, values)
        local out, there = {}, {}
        for _, entry in ipairs(entries or {}) do
            there[entry.name] = true
            if (advanced or not entry.advanced or values[entry.name]) and entry.type ~= "STATIC"
                and app.matches("cache", entry.name .. " " .. entry.value .. " " .. entry.help) then
                out[#out + 1] = entry
            end
        end
        for name in pairs(values) do -- new ones
            if not there[name] then
                out[#out + 1] = { name = name, type = "", value = "", help = "", advanced = false, choices = {},
                                  isNew = true }
            end
        end
        table.sort(out, function(a, b) return a.name < b.name end)
        return out
    end)

M.cursor = cursor.row(M.rows, function(item) return item.name end)

--- How many are hidden as they are advanced.
function M.hidden()
    if s.advanced then return 0 end
    local count = 0
    for _, entry in ipairs(M.cache.value or {}) do
        if entry.advanced and entry.type ~= "STATIC" then count = count + 1 end
    end
    return count
end

function M.toggleAdvanced()
    local entry = M.cursor.item()
    s.advanced = not s.advanced
    if entry then M.cursor.find(function(other) return other.name == entry.name end, 1) end
end

--- What a variable will be, or is.
function M.valueOf(entry) return edits.value(entry.name) or entry.value end

--- Whether the preset in use sets it: a configure with the preset alone puts that value back.
function M.isOfPreset(name)
    local preset = project.place().preset
    for _, set in ipairs(preset and preset.sets or {}) do
        if set == name then return true end
    end
    return false
end

local TRUE = { ON = true, YES = true, TRUE = true, Y = true, ["1"] = true }

local function set(entry, value)
    if value == entry.value and not entry.isNew then edits.revert(entry.name) else edits.set(entry.name, value) end
end

--- The box (views/edit_box.lua): of a new variable while `entry` is nil.
M.editing = state { name = "", value = "", entry = false }

--- Switches an ON or OFF, and opens the box for others.
function M.edit()
    local entry = M.cursor.item()
    if not entry then return end
    if entry.type == "BOOL" then return set(entry, TRUE[M.valueOf(entry):upper()] and "OFF" or "ON") end
    M.editing.name, M.editing.value, M.editing.entry = entry.name, M.valueOf(entry), entry
    box.open "edit";
    (#entry.choices > 0 and editChoice or editValue):focus()
end

function M.add()
    if not project.build(kept.state.folder) then return snackbar "Configure first: there is no cache yet" end
    M.editing.name, M.editing.value, M.editing.entry = "", "", false
    box.open "edit"
    editName:focus()
end

--- The box's button.
function M.accept()
    local editing = M.editing
    local name = editing.name:match "^%s*(.-)%s*$"
    if not name:find "^[%w_.+/-]+$" then return snackbar "A name has letters, digits and _ in it" end
    box.close "edit"
    set(editing.entry or { name = name, isNew = true }, editing.value)
    M.cursor.find(function(entry) return entry.name == name end, M.cursor.index)
end

function M.unset()
    local entry = M.cursor.item()
    if not entry then return end
    if entry.isNew then edits.revert(entry.name) else edits.forget(entry.name) end
end

function M.revert()
    local entry = M.cursor.item()
    if entry then edits.revert(entry.name) end
end

--- Whether the selected one has a change.
function M.isChanged()
    local entry = M.cursor.item()
    return entry ~= nil and (edits.value(entry.name) ~= nil or edits.isForgotten(entry.name))
end

M.details = memo(function()
    local entry = M.cursor.item()
    return entry, edits.state.values, edits.state.forgotten, kept.state.preset
end, function(entry)
    if not entry then return {} end
    local rows = { { title = entry.name } }
    local function add(label, value, color)
        rows[#rows + 1] = { label = label, value = value ~= "" and value or "(empty)", color = color }
    end
    if not entry.isNew then add("Value", entry.value) end
    local value = edits.value(entry.name)
    if value then add("Will be", value, "warning") end
    if edits.isForgotten(entry.name) then add("Will be", "unset", "warning") end
    if entry.type ~= "" then add("Type", entry.type) end
    if #entry.choices > 0 then add("Choices", table.concat(entry.choices, ", ")) end
    if entry.advanced then add("Advanced", "yes") end
    if entry.help ~= "" then
        rows[#rows + 1] = { heading = "Help" }
        rows[#rows + 1] = { text = entry.help }
    end
    if M.isOfPreset(entry.name) then
        rows[#rows + 1] = { heading = "Set by the preset" }
        rows[#rows + 1] = { text = "A change lasts until the next configure with the preset, which puts the preset's "
            .. "value back. To keep it, change it in the preset." }
    end
    return rows
end)

return M
