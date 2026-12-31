-- The cache variables of the build folder in use.
local app = require "lib.app"
local cache = require "lib.cache"
local edits = require "lib.edits"
local format = require "lib.format"
local kept = require "lib.kept"
local look = require "lib.look"
local details = require "views.details"
local pane = require "views.pane"
local pieces = require "views.pieces"
local row = require "views.row"

local list = { view = "cache", part = "list", cursor = cache.cursor }

local function nameWidth() return look.width("cache", "list") * 2 // 5 end

return {
    pane {
        view = "cache", part = "list", cursor = cache.cursor, loader = cache.cache, itemHeight = look.ROW,
        model = cache.rows, search = "Names, values and help texts",
        delegate = function(entry, index)
            local function isChanged() return edits.value(entry.name) ~= nil or edits.isForgotten(entry.name) end
            return row(list, index, {
                pieces.sign("+", isChanged),
                pieces.cut(function() return entry.name end, nameWidth,
                           { color = entry.advanced and "onSurfaceVariant" or nil }),
                Text { width = "fill", spans = function()
                    if not isChanged() then
                        return { { entry.value, color = entry.type == "BOOL" and look.special() or nil } }
                    end
                    return {
                        { entry.isNew and "" or entry.value .. " \u{2192} ", color = "onSurfaceVariant" },
                        { edits.value(entry.name) or "unset", color = "warning" },
                    }
                end },
            })
        end,
        title = function() return "Cache" end,
        note = function()
            if edits.isAny() then return format.count(edits.count(), "change") .. ": c configures" end
            local hidden = cache.hidden()
            return hidden > 0 and ("%d advanced hidden"):format(hidden) or ""
        end,
        message = function()
            if #cache.rows() > 0 then return nil end
            if kept.state.folder == "" then return "No build folder yet", "Choose a preset in Presets (F2)." end
            if app.search.cache ~= "" then return "No match", "Esc ends the search." end
            return "Not configured yet", "c configures; then the variables show."
        end,
    },
    details("cache", "Variable"),
}
