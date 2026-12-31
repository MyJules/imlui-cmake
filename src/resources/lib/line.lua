-- The order of the line at the bottom, the most useful keys first. A key names its place in it (`line` in
-- lib/keys.lua, and the boxes' keys), and its Shortcut's priority follows from that place.
local ORDER = {
    "now",      -- what can't wait: stop
    "move",     -- the arrows
    "enter",
    "next",     -- Tab, in a box
    "typed",    -- the arrows, while a search is typed
    "help",
    "actions",  -- configure, build, test
    "quit",
    "own",      -- the view's own keys
    "back",     -- Esc
    "more",     -- the other actions
    "copy",
    "options",
    "part",
    "search",
    "sideways",
    "others",   -- the other keys of the view
    "reload",
    "theme",
}

local PRIORITY = {}
for i, name in ipairs(ORDER) do PRIORITY[name] = #ORDER - i end

local M = {}

--- A Shortcut's priority for the place `place`, one of the names above.
function M.priority(place) return assert(PRIORITY[place], place) end

return M
