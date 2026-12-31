-- A part of a view: its title, then a list, or a message in its place.
local app = require "lib.app"
local look = require "lib.look"
local project = require "lib.project"

local s = app.state

local function loading(loader) return loader.slow and "Loading..." or "", "" end

-- What stands in for a value that isn't there yet, or won't be.
local function problem(loader)
    if project.problem() ~= "" then return project.problem(), "" end
    if not loader or loader.shows() then return nil end
    if loader.error then return "That didn't work", loader.error .. "\nF5 tries again." end
    if loader.pending then return loading(loader) end
    return nil
end

---@class PaneOptions
---@field view string
---@field part string  of `view`, as lib/app.lua has them
---@field cursor Cursor
---@field loader? Loader  of what the list shows
---@field model fun(): any
---@field delegate fun(item: any, index: integer): any
---@field itemHeight? number
---@field followBottom? boolean
---@field title fun(): string
---@field note fun(): string  what is at the title's end
---@field message? fun(): string?, string?  a title and a text to show instead of the list, nil for the list
---@field warning? fun(): string  shows below the list, "" for nothing
---@field search? string  with a search field, for what its placeholder says

---@param p PaneOptions
return function(p)
    local function hasKeys() return s.view == p.view and s[p.view] == p.part and not s.searching end
    -- What shows instead of the list: a title and a text, nil for the list.
    local function message()
        local title, text = problem(p.loader)
        if title or not p.message then return title, text end
        return p.message()
    end
    local function hasMessage() return message() ~= nil end

    local list = ListView {
        id = p.view .. "_" .. p.part, height = "fill", spacing = 0, itemHeight = p.itemHeight,
        model = p.model, delegate = p.delegate, followBottom = p.followBottom,
        visible = function() return not hasMessage() end,
    }
    p.cursor.list = list

    local function isSearching() return s.searching and p.search ~= nil end
    local function title()
        local search = p.search and app.search[p.view] or ""
        return " " .. p.title() .. (search ~= "" and (" with \"%s\""):format(search) or "")
    end

    return Column {
        spacing = 0, height = "fill",
        visible = function() return look.shows(p.view, p.part) end,
        width = function() return look.width(p.view, p.part) * look.COLUMN end,
        onPressedChanged = function(_, pressed)
            if pressed and not hasKeys() then app.toPart(p.view, p.part) end
        end,
        p.search and Row {
            spacing = look.COLUMN, visible = isSearching,
            Text { " Search", style = "titleSmall", color = "primary" },
            TextField {
                id = p.view .. "Search", width = "fill", text = bind(app.search, p.view),
                placeholderText = p.search, arrowKeys = true,
                onTextChanged = function() p.cursor.first() end,
                onArrowPressed = function(_, way)
                    local by = ({ up = -1, down = 1 })[way]
                    if by then p.cursor.move(by) end
                end,
                onAccepted = function() s.searching = false end,
                onCanceled = function() app.search[p.view], s.searching = "", false end,
            },
            Text { text = p.note, color = "onSurfaceVariant" },
        } or false,
        Row {
            spacing = 2 * look.COLUMN, visible = function() return not isSearching() end,
            Text { text = title, width = "fill", style = "titleSmall",
                   color = function() return hasKeys() and "primary" or "onSurfaceVariant" end },
            Text { text = p.note, color = "onSurfaceVariant" },
        },
        list,
        Column {
            height = "fill", spacing = 0, justify = "center", align = "center", visible = hasMessage,
            Text { text = function() return (message()) or "" end, style = "titleMedium", wrap = true, align = "center",
                   width = function() return (look.width(p.view, p.part) - 4) * look.COLUMN end },
            Text { text = function() return select(2, message()) or "" end, wrap = true, align = "center",
                   width = function() return (look.width(p.view, p.part) - 4) * look.COLUMN end,
                   color = "onSurfaceVariant" },
        },
        Text { text = function() return p.warning and p.warning() or "" end, color = "error", wrap = true,
               width = function() return look.width(p.view, p.part) * look.COLUMN end,
               visible = function() return p.warning ~= nil and p.warning() ~= "" and not hasMessage() end },
        Text { text = function() return " " .. (p.loader and p.loader.error or "") end, color = "error", width = "fill",
               visible = function() return p.loader ~= nil and p.loader.error ~= nil and p.loader.shows() end },
    }
end
