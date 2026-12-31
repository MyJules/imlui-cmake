-- What the app shows: the view, the part of it that has the keys, the searches. What cmake knows is read to fit it
-- (lib/loader.lua).
local M = {}

-- Each view's parts: Tab goes round them, Escape back to the first one.
M.PARTS = {
    presets = { "list", "details" },
    targets = { "list", "details" },
    tests = { "list", "details" },
    cache = { "list", "details" },
    output = { "lines", "problems" },
}

local s = state {
    view = "presets",
    before = "presets", -- the view that the output was opened from
    -- The part of each view that has the keys:
    presets = "list", targets = "list", tests = "list", cache = "list", output = "lines",
    searching = false, -- while a search is typed
    box = "", -- the one over it all (lib/box.lua)
}
M.state = s

--- What is searched for in each view that has a list.
M.search = state { presets = "", targets = "", tests = "", cache = "" }

--- The place in its view of the part that has the keys.
function M.depth(view)
    for i, part in ipairs(M.PARTS[view]) do
        if part == s[view] then return i end
    end
end

function M.show(view)
    s.searching = false
    if view == "output" and s.view ~= "output" then s.before = s.view end
    s.view = view
end

--- Gives part `part` of view `view` the keys.
function M.toPart(view, part)
    M.show(view)
    s[view] = part
end

--- To the part `by` after the one with the keys, round at the ends.
function M.step(by)
    local parts = M.PARTS[s.view]
    M.toPart(s.view, parts[(M.depth(s.view) - 1 + by) % #parts + 1])
end

--- Whether `text` has what is searched for in `view`.
function M.matches(view, text) return text:lower():find(M.search[view]:lower(), 1, true) ~= nil end

return M
